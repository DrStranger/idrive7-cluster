/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
#include "host_filter.h"

#include <fcntl.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "ceiling_memory.h"
#include "log.h"

namespace crs {

HostFilterCalls host_filter_calls = {
    [](int fd) { return ::fsync(fd); },
    [](const char *dir, uint64_t *bytes) {
        struct statvfs v;
        if (::statvfs(dir, &v) != 0)
            return -1;
        *bytes = (uint64_t)v.f_bavail * v.f_frsize;
        return 0;
    },
};

namespace {

const size_t kMaxFile = 4096;
const int kMostLosses = 1000000;

/* The start of the file at path; false when it cannot be read. */
bool read_start(const std::string &path, std::string *out)
{
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    char buf[kMaxFile];
    size_t n = 0;
    ssize_t r;
    while (n < sizeof buf && ((r = ::read(fd, buf + n, sizeof buf - n)) > 0 || (r < 0 && errno == EINTR)))
        n += r > 0 ? (size_t)r : 0;
    ::close(fd);
    out->assign(buf, n);
    return true;
}

std::string dir_of(const std::string &path)
{
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? "." : path.substr(0, std::max<size_t>(slash, 1));
}

/* Why no file could be written beside path now, nothing written to find out;
 * empty: one could. */
std::string unwritable(const std::string &path)
{
    const std::string dir = dir_of(path);
    uint64_t bytes = 0;
    if (::access(dir.c_str(), W_OK | X_OK) != 0 || host_filter_calls.free_bytes(dir.c_str(), &bytes) != 0)
        return dir + ": " + strerror(errno);
    return bytes < HostFilter::kRoom ? dir + ": " + strerror(ENOSPC) : "";
}

const char *or_unknown(const std::string &s) { return s.empty() ? "unknown" : s.c_str(); }

std::string times(int n) { return std::to_string(n) + (n == 1 ? " time" : " times"); }

}  // namespace

bool parse_host_filter(const std::string &text, HostFilterRecord *out)
{
    HostFilterRecord r;
    std::istringstream in(text);
    std::string line;
    bool have = false;
    while (std::getline(in, line)) {
        const size_t sp = line.find(' ');
        const std::string key = line.substr(0, sp), value = sp == std::string::npos ? "" : line.substr(sp + 1);
        if (key == "losses") {
            char *end = nullptr;
            const long v = std::strtol(value.c_str(), &end, 10);
            if (value.empty() || *end || v < 0)
                return false;
            r.losses = (int)std::min<long>(v, kMostLosses);
            have = true;
        } else if (key == "away") {
            r.away = value != "0";
        } else if (key == "firmware") {
            r.firmware = value;
        } else if (key == "version") {
            r.version = value;
        }
    }
    if (!have)
        return false;
    *out = r;
    return true;
}

std::string format_host_filter(const HostFilterRecord &r)
{
    std::string s = "losses " + std::to_string(r.losses) + "\n";
    if (r.away)
        s += "away 1\n";
    if (!r.firmware.empty())
        s += "firmware " + r.firmware + "\n";
    if (!r.version.empty())
        s += "version " + r.version + "\n";
    return s;
}

HostFilter::HostFilter(const HostFilterSettings &s) : s_(s)
{
    std::string text;
    if (!s_.path.empty() && read_start(s_.path, &text) && !parse_host_filter(text, &rec_))
        log_warn("host filter: %s is malformed: no loss counted", s_.path.c_str());
    if (rec_.losses && (rec_.version != s_.version ||
                        (!s_.firmware.empty() && !rec_.firmware.empty() && s_.firmware != rec_.firmware))) {
        log_info("host filter: %d counted with firmware %s and version %s forgotten: firmware %s, version %s now",
                 rec_.losses, or_unknown(rec_.firmware), or_unknown(rec_.version), or_unknown(s_.firmware),
                 or_unknown(s_.version));
        rec_ = HostFilterRecord();
        save("forgotten");
    }
    const std::string lost = s_.path.empty() ? "" : unwritable(s_.path);
    if (!s_.on)
        off_ = "host_filter = 0";
    else if (rec_.losses >= kLosses)
        off_ = "the display went away " + times(rec_.losses) + " with it on, counted in " + s_.path;
    else if (rec_.away)
        off_ = "the display went away with it on, and cluster-render started again before it was back";
    else if (!lost.empty())
        off_ = "a loss of the display could not be kept in " + lost;
    if (rec_.losses)
        log_info("host filter: the display went away %s with it on (firmware %s, version %s)", times(rec_.losses).c_str(),
                 or_unknown(rec_.firmware), or_unknown(rec_.version));
    if (s_.on && !offered())
        log_warn("host filter: %s: off until cluster-render starts again, pictures drawn as without it", off_.c_str());
    if (rec_.away) {
        rec_.away = false;
        save("the run after a loss");
    }
}

void HostFilter::pass(int64_t now_ms, int64_t boot_ms)
{
    const int64_t slept = now_ms_ >= 0 && boot_ms >= 0 && boot_ms_ >= 0 ? (boot_ms - boot_ms_) - (now_ms - now_ms_) : 0;
    now_ms_ = now_ms;
    boot_ms_ = boot_ms;
    if (away_ && suspect_ && away_ms() >= s_.ignition_ms)
        no_loss();
    if (slept <= 1000)
        return;
    woke_ms_ = now_ms;
    drawn_ms_.clear();
    if (slept >= s_.ignition_ms && !away_ && !removed_.empty()) {
        removed_.clear();
        gen_++;
    }
}

void HostFilter::drawn(int target, int64_t mapped_ms)
{
    if (woke_ms_ >= 0 && mapped_ms < woke_ms_ && now_ms_ - woke_ms_ < kWokeMs)
        return;
    drawn_ms_[target] = now_ms_;
}

void HostFilter::removed(int target, const std::string &name)
{
    auto at = drawn_ms_.find(target);
    if (!on() || at == drawn_ms_.end() || !lately(at->second))
        return;
    removed_ = "the display removed " + name + " with it on";
    gen_++;
    log_warn("host filter: %s: off until the next ignition cycle, pictures drawn as without it", removed_.c_str());
}

void HostFilter::gone()
{
    if (away_)
        return;
    away_ = true;
    gone_ms_ = now_ms_;
    gone_boot_ms_ = boot_ms_;
    suspect_ = false;
    for (const auto &kv : drawn_ms_)
        suspect_ = suspect_ || lately(kv.second);
    if (!suspect_)
        return;
    before_ = rec_;
    rec_.losses = std::min(rec_.losses + 1, kMostLosses);
    rec_.away = true;
    rec_.firmware = s_.firmware;
    rec_.version = s_.version;
    save("a loss", true);
}

int64_t HostFilter::away_ms() const
{
    const int64_t away = now_ms_ - gone_ms_;
    return boot_ms_ >= 0 && gone_boot_ms_ >= 0 ? std::max(away, boot_ms_ - gone_boot_ms_) : away;
}

void HostFilter::no_loss()
{
    suspect_ = false;
    rec_ = before_;
    save("an ignition cycle");
}

void HostFilter::back()
{
    if (!away_)
        return;
    away_ = false;
    const int64_t away = away_ms();
    drawn_ms_.clear();
    if (away >= s_.ignition_ms) {   /* a loss taken back by pass() already */
        if (!removed_.empty()) {
            removed_.clear();
            gen_++;
        }
        return;
    }
    if (!suspect_)
        return;
    suspect_ = false;
    rec_.away = false;
    if (off_.empty())
        off_ = "the display went away for " + std::to_string(away / 1000) + " s with it on";
    gen_++;
    log_warn("host filter: the display went away for %lld s with a smooth picture on it: off until cluster-render starts "
             "again, pictures drawn as without it (%d of %d such losses keep it off, firmware %s, version %s)",
             (long long)(away / 1000), rec_.losses, kLosses, or_unknown(rec_.firmware), or_unknown(rec_.version));
    save("a loss");   /* and once more, should the first have failed */
}

void HostFilter::refused(const std::string &why)
{
    if (!offered())
        return;
    off_ = why;
    gen_++;
    log_warn("host filter: %s: off until cluster-render starts again, pictures drawn as without it", why.c_str());
}

void HostFilter::save(const char *why, bool sync)
{
    if (s_.path.empty())
        return;
    const CeilingFileCalls &c = ceiling_file_calls;
    int err = 0;
    if (!rec_.losses) {
        if (c.unlink_file(s_.path.c_str()) != 0 && errno != ENOENT)
            err = errno;
    } else {
        const std::string tmp = s_.path + ".tmp", text = format_host_filter(rec_);
        const int fd = c.open_file(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (fd < 0) {
            err = errno;
        } else {
            errno = 0;
            if (c.write_file(fd, text.data(), text.size()) != (ssize_t)text.size())
                err = errno ? errno : EIO;
            if (sync && !err)
                host_filter_calls.sync(fd);
            if (c.close_file(fd) != 0 && !err)
                err = errno;
            if (!err && c.rename_file(tmp.c_str(), s_.path.c_str()) != 0)
                err = errno;
            if (err)
                c.unlink_file(tmp.c_str());
        }
        const int dir = sync && !err ? ::open(dir_of(s_.path).c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC) : -1;
        if (dir >= 0) {
            host_filter_calls.sync(dir);
            ::close(dir);
        }
    }
    if (!err || err == EROFS || err == ENOSPC || warned_)
        return;
    warned_ = true;
    log_warn("host filter: %s: not written (%s): %s", s_.path.c_str(), why, strerror(err));
}

std::string HostFilter::status_text() const
{
    const std::string &why = off_.empty() ? removed_ : off_;
    return "host filter: " + (why.empty() ? std::string("on") : "off (" + why + ")") + "\n";
}

}  // namespace crs
