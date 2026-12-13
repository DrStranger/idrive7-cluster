/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
#include "hud_probe.h"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sstream>

#include "log.h"

namespace crs {

namespace {

const size_t kMaxFile = 64 * 1024;

std::string id_text(uint64_t v)
{
    if (!v)
        return "*";
    char b[24];
    std::snprintf(b, sizeof b, "0x%llx", (unsigned long long)v);
    return b;
}

/* "*" or a whole hex or decimal number above 0. */
bool id_value(const std::string &s, uint64_t *v)
{
    if (s == "*") {
        *v = 0;
        return true;
    }
    if (s.empty() || s[0] < '0' || s[0] > '9')
        return false;
    char *end = nullptr;
    errno = 0;
    *v = std::strtoull(s.c_str(), &end, 0);
    return errno == 0 && *end == '\0' && *v != 0;
}

/* One line of printable text. */
std::string one_line(const std::string &s)
{
    std::string out;
    for (char c : s)
        out += (unsigned char)c < 0x20 || c == 0x7f ? ' ' : c;
    return out.substr(0, 300);
}

bool read_file(const std::string &path, std::string *text, int *err)
{
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        *err = errno;
        return false;
    }
    text->clear();
    char buf[4096];
    for (;;) {
        const ssize_t r = ::read(fd, buf, sizeof buf);
        if (r < 0 && errno == EINTR)
            continue;
        if (r < 0) {
            *err = errno;
            ::close(fd);
            return false;
        }
        if (r == 0)
            break;
        text->append(buf, (size_t)r);
        if (text->size() > kMaxFile) {
            *err = EFBIG;
            ::close(fd);
            return false;
        }
    }
    ::close(fd);
    return true;
}

bool write_file(const std::string &path, const std::string &text, int *err)
{
    const std::string tmp = path + ".tmp";
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        *err = errno;
        return false;
    }
    size_t off = 0;
    while (off < text.size()) {
        const ssize_t w = ::write(fd, text.data() + off, text.size() - off);
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0) {
            *err = w < 0 ? errno : EIO;
            ::close(fd);
            ::unlink(tmp.c_str());
            return false;
        }
        off += (size_t)w;
    }
    /* On the flash before the rename: a power loss leaves the old file or
     * the new one, never a torn one. */
    if (::fsync(fd) != 0) {
        *err = errno;
        ::close(fd);
        ::unlink(tmp.c_str());
        return false;
    }
    if (::close(fd) != 0 || ::rename(tmp.c_str(), path.c_str()) != 0) {
        *err = errno;
        ::unlink(tmp.c_str());
        return false;
    }
    const size_t slash = path.rfind('/');
    if (slash != std::string::npos) {
        const int dir = ::open(slash ? path.substr(0, slash).c_str() : "/", O_RDONLY | O_CLOEXEC);
        if (dir >= 0) {
            ::fsync(dir);
            ::close(dir);
        }
    }
    return true;
}

}  // namespace

std::string HudProbeEntry::text() const
{
    std::string s = std::string(run ? "run" : "deny") + " slot=" + id_text(slot) + " scene=" + id_text(scene) +
                    " utc=" + (utc.empty() ? std::string("?") : utc);
    if (!run)
        s += " why=" + one_line(why);
    return s;
}

bool parse_hud_probe_line(const std::string &line, HudProbeEntry *e)
{
    HudProbeEntry r;
    std::string rest = line;
    while (!rest.empty() && (rest.back() == '\r' || rest.back() == ' '))
        rest.pop_back();
    const size_t why = rest.find(" why=");
    if (why != std::string::npos) {
        r.why = rest.substr(why + 5);
        rest = rest.substr(0, why);
    }
    std::istringstream in(rest);
    std::string kind, tok;
    in >> kind;
    if (kind != "run" && kind != "deny")
        return false;
    r.run = kind == "run";
    bool slot = false, scene = false;
    while (in >> tok) {
        const size_t eq = tok.find('=');
        if (eq == std::string::npos)
            return false;
        const std::string k = tok.substr(0, eq), v = tok.substr(eq + 1);
        if (k == "slot") {
            if (!id_value(v, &r.slot))
                return false;
            slot = true;
        } else if (k == "scene") {
            if (!id_value(v, &r.scene))
                return false;
            scene = true;
        } else if (k == "utc") {
            r.utc = v;
        }
    }
    /* A run line names its pair: no * there. */
    if (!slot || !scene || (r.run && (!r.slot || !r.scene)))
        return false;
    *e = r;
    return true;
}

HudProbeFiles hud_probe_files()
{
    HudProbeFiles f;
    f.read = read_file;
    f.write = write_file;
    return f;
}

std::string utc_now()
{
    const time_t t = time(nullptr);
    struct tm tm;
    char b[32] = "?";
    if (gmtime_r(&t, &tm))
        std::strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return b;
}

bool HudProbeMemory::load(const std::string &path, std::vector<HudProbeEntry> *unfinished)
{
    path_ = path;
    entries_.clear();
    if (path.empty()) {
        broken_ = "the probe memory has no file";
        return false;
    }
    broken_.clear();
    std::string text;
    int err = 0;
    if (!files.read(path, &text, &err)) {
        if (err == ENOENT)
            return true;
        broken_ = "the probe memory cannot be read: " + std::string(strerror(err));
        log_warn("hud probe: %s: %s; every probe refused until cluster-render restarts", path.c_str(), broken_.c_str());
        return false;
    }
    std::istringstream in(text);
    std::string line;
    bool runs = false;
    while (std::getline(in, line)) {
        if (line.find_first_not_of(" \t\r") == std::string::npos)
            continue;
        HudProbeEntry e;
        if (!parse_hud_probe_line(line, &e)) {
            log_warn("hud probe: %s: a line not read, left out: %.200s", path.c_str(), line.c_str());
            continue;
        }
        if (e.run) {
            e.run = false;
            e.why = "unfinished: cluster-render stopped during the probe (a crash or a power loss)";
            runs = true;
            if (unfinished)
                unfinished->push_back(e);
        }
        entries_.push_back(e);
    }
    return !runs || save();
}

const HudProbeEntry *HudProbeMemory::denied(uint64_t slot, uint64_t scene) const
{
    for (const HudProbeEntry &e : entries_)
        if (!e.run && (!e.slot || e.slot == slot) && (!e.scene || e.scene == scene))
            return &e;
    return nullptr;
}

bool HudProbeMemory::run(uint64_t slot, uint64_t scene)
{
    if (!broken_.empty())
        return false;
    for (size_t i = entries_.size(); i-- > 0;)
        if (entries_[i].run)
            entries_.erase(entries_.begin() + i);
    HudProbeEntry e;
    e.run = true;
    e.slot = slot;
    e.scene = scene;
    e.utc = utc_now();
    entries_.push_back(e);
    return save();
}

bool HudProbeMemory::finish(const std::vector<HudProbeEntry> &deny)
{
    for (size_t i = entries_.size(); i-- > 0;)
        if (entries_[i].run)
            entries_.erase(entries_.begin() + i);
    for (HudProbeEntry e : deny) {
        e.run = false;
        if (e.utc.empty())
            e.utc = utc_now();
        entries_.push_back(e);
    }
    if (!broken_.empty())
        return false;
    return save();
}

bool HudProbeMemory::save()
{
    std::string text;
    for (const HudProbeEntry &e : entries_)
        text += e.text() + "\n";
    int err = 0;
    if (files.write(path_, text, &err))
        return true;
    broken_ = "the probe memory cannot be written: " + std::string(strerror(err));
    log_warn("hud probe: %s: %s; every probe refused until cluster-render restarts", path_.c_str(), broken_.c_str());
    return false;
}

}  // namespace crs
