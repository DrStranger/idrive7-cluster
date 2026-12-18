// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
#include "hud_extras.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "control.h"
#include "log.h"

namespace woc {

const int64_t HudExtras::kReadMs, HudExtras::kFutureMs, HudExtras::kTtlMs, HudExtras::kTtlMinMs, HudExtras::kTtlMaxMs;
const size_t HudExtras::kMaxBytes;

namespace {

/* A whole number of at most 12 digits, a minus before it allowed; false
 * for anything else (a fraction, a sign alone, spaces, a word). */
bool whole(const std::string &s, int64_t *out)
{
    size_t i = s.size() > 1 && s[0] == '-' ? 1 : 0;
    if (s.size() <= i || s.size() - i > 12)
        return false;
    int64_t v = 0;
    for (; i < s.size(); i++) {
        if (s[i] < '0' || s[i] > '9')
            return false;
        v = v * 10 + (s[i] - '0');
    }
    *out = s[0] == '-' ? -v : v;
    return true;
}

/* The key's whole value within lo..hi, else fallback (missing, not a
 * whole number, out of range). */
unsigned in_range(const std::map<std::string, std::string> &kv, const char *key, int64_t lo, int64_t hi,
                  unsigned fallback, bool *ok = nullptr)
{
    const auto it = kv.find(key);
    int64_t v = 0;
    const bool good = it != kv.end() && whole(it->second, &v) && v >= lo && v <= hi;
    if (ok)
        *ok = good;
    return good ? (unsigned)v : fallback;
}

const struct {
    const char *name;
    HudCam::Kind kind;
} kCams[] = {{"point", HudCam::Point},
             {"avg_ahead", HudCam::AvgAhead},
             {"avg", HudCam::Avg},
             {"zone_ahead", HudCam::ZoneAhead},
             {"zone", HudCam::Zone}};

const char *const kTypes[] = {"fixed", "red_light", "average_section", "mobile_zone", "zone"};

/* The whole of a regular file of at most HudExtras::kMaxBytes into *text;
 * false with *why for anything else (never blocks: fd is O_NONBLOCK, and
 * only a regular file is read). */
bool slurp(int fd, std::string *text, std::string *why)
{
    struct stat st;
    if (fstat(fd, &st) != 0) {
        *why = std::string("fstat: ") + std::strerror(errno);
        return false;
    }
    if (!S_ISREG(st.st_mode)) {
        *why = "not a regular file";
        return false;
    }
    if (st.st_size > (off_t)HudExtras::kMaxBytes) {
        *why = "larger than 1024 bytes";
        return false;
    }
    /* one more than the most it may hold, to tell a file grown since */
    char buf[HudExtras::kMaxBytes + 1];
    size_t got = 0;
    for (;;) {
        const ssize_t n = ::read(fd, buf + got, sizeof buf - got);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0) {
            *why = std::string("read: ") + std::strerror(errno);
            return false;
        }
        if (n == 0)
            break;
        got += (size_t)n;
        if (got == sizeof buf)
            break;
    }
    if (got > HudExtras::kMaxBytes) {
        *why = "larger than 1024 bytes";
        return false;
    }
    text->assign(buf, got);
    return true;
}

}  // namespace

HudExtras::HudExtras(std::string path) : path_(std::move(path)) {}

const HudCam &HudExtras::cam() const
{
    static const HudCam none;
    return std::strcmp(state_, "ok") == 0 ? cam_ : none;
}

void HudExtras::read_cam(const std::map<std::string, std::string> &kv)
{
    cam_ = HudCam();
    const auto c = kv.find("cam");
    if (c == kv.end() || c->second.empty())
        return;
    HudCam::Kind kind = HudCam::None;
    for (const auto &k : kCams)
        if (c->second == k.name)
            kind = k.kind;
    if (kind == HudCam::None) {
        /* a kind this version does not know: no camera, said once for
         * each such value (and never the value itself) */
        if (std::find(unknown_.begin(), unknown_.end(), c->second) == unknown_.end() && unknown_.size() < 8) {
            unknown_.push_back(c->second);
            log_info("hud extras: a camera of a kind not known (%zu bytes): none drawn", c->second.size());
        }
        return;
    }
    /* the distance: 0 (none: a zone's circle, a spot of mobile cameras)
     * up to 99999 m; out of range, no camera at all */
    bool m_ok = false;
    const unsigned m = in_range(kv, "cam_m", 0, 99999, 0, &m_ok);
    if (!m_ok)
        return;
    cam_.kind = kind;
    cam_.m = m;
    cam_.type = "fixed";
    const auto t = kv.find("cam_type");
    for (const char *type : kTypes)
        if (t != kv.end() && t->second == type)
            cam_.type = type;
    cam_.lim = in_range(kv, "cam_lim", 5, 250, 0);
    cam_.avg = in_range(kv, "cam_avg", 0, 400, 0);
    cam_.over = in_range(kv, "cam_over", 0, 250, 0);
    const auto tone = kv.find("cam_tone");
    const bool listed = tone != kv.end() && (tone->second == "n" || tone->second == "a" || tone->second == "r");
    cam_.tone = listed ? tone->second[0] : 'n';
}

void HudExtras::read(int64_t now_ms)
{
    read_ms_ = now_ms;
    read_once_ = true;
    file_ = Bad;
    why_.clear();
    cam_ = HudCam();
    if (path_.empty()) {
        file_ = Absent;
        why_ = "no hud_extras_path";
        return;
    }
    opens_++;
    const int fd = open(path_.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        const int e = errno;
        if (e == ENOENT || e == ENOTDIR) {
            file_ = Absent;
            why_ = "no file";
        } else {
            why_ = e == ELOOP ? "a link" : std::string("open: ") + std::strerror(e);
        }
        return;
    }
    std::string text;
    const bool got = slurp(fd, &text, &why_);
    close(fd);
    if (!got)
        return;
    /* a line end after the object is not part of it */
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ' || text.back() == '\t'))
        text.pop_back();
    std::map<std::string, std::string> kv;
    if (!parse_flat_json(text, &kv)) {
        why_ = "not a flat JSON object";
        return;
    }
    const auto ver = kv.find("v");
    if (ver == kv.end() || ver->second != "1") {
        why_ = ver == kv.end() ? "no v" : "v not 1";
        return;
    }
    int64_t t = 0, ttl = kTtlMs;
    const auto tm = kv.find("t_mono");
    if (tm == kv.end() || !whole(tm->second, &t)) {
        why_ = "t_mono not a whole number";
        return;
    }
    const auto tt = kv.find("ttl_ms");
    if (tt != kv.end()) {
        if (!whole(tt->second, &ttl)) {
            why_ = "ttl_ms not a whole number";
            return;
        }
        ttl = ttl < kTtlMinMs ? kTtlMinMs : ttl > kTtlMaxMs ? kTtlMaxMs : ttl;
    }
    file_ = Read;
    t_mono_ = t;
    ttl_ms_ = ttl;
    read_cam(kv);
}

const char *HudExtras::state(int64_t now_ms)
{
    if (!read_once_ || now_ms - read_ms_ >= kReadMs || now_ms < read_ms_) {
        read(now_ms);
    } else if (std::strcmp(state_, "ok") == 0 && file_ == Read && now_ms - t_mono_ > ttl_ms_ &&
               (!edge_once_ || now_ms - edge_ms_ >= kReadMs || now_ms < edge_ms_)) {
        /* the one read goes stale now, before the next read is due: read
         * it once more, in case it was written again since (stale only if
         * not); at most once every kReadMs on top of the reads above */
        edge_once_ = true;
        edge_ms_ = now_ms;
        read(now_ms);
    }
    const char *s = "absent";
    std::string why = why_;
    if (file_ == Bad) {
        s = "bad";
    } else if (file_ == Read) {
        const int64_t age = now_ms - t_mono_;
        if (age < -kFutureMs) {
            s = "bad";
            why = "t_mono ahead of this clock";
        } else {
            s = age > ttl_ms_ ? "stale" : "ok";
        }
    }
    state_ = s;
    if (logged_ != s) {
        logged_ = s;
        if (std::strcmp(s, "bad") == 0 || std::strcmp(s, "absent") == 0)
            log_info("hud extras: %s (%s)", s, why.c_str());
        else
            log_info("hud extras: %s", s);
    }
    return s;
}

}  // namespace woc
