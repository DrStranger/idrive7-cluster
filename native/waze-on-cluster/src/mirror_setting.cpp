// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
#include "mirror_setting.h"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include "log.h"

namespace woc {

const uint32_t MirrorSetting::kScreenW;
const uint32_t MirrorSetting::kScreenH;
const uint32_t MirrorSetting::kTexW;
const uint32_t MirrorSetting::kTexH;
const unsigned MirrorSetting::kDefaultFps;

namespace {

const char kModeKey[] = "mirror";
const char kCropKey[] = "mirror_crop";
const char kFpsKey[] = "mirror_fps";
const char kDefaultCrop[] = "dock_left";

struct Rect {
    uint32_t x, y, w, h;
};

bool known_mode(const std::string &value, MirrorMode *out)
{
    if (value == "off")
        *out = MirrorMode::Off;
    else if (value == "carplay")
        *out = MirrorMode::CarPlay;
    else
        return false;
    return true;
}

/* A preset's rect, or X,Y,W,H of one's own: even numbers inside the
 * 1920x720 screen, at least 16x16. *canonical: the value as it is kept. */
bool known_crop(const std::string &value, Rect *out, std::string *canonical)
{
    if (value == "dock_left")
        *out = Rect{128, 0, 1632, 720};
    else if (value == "dock_right")
        *out = Rect{160, 0, 1632, 720};
    else if (value == "full")
        *out = Rect{0, 0, MirrorSetting::kScreenW, MirrorSetting::kScreenH};
    else {
        unsigned x, y, w, h;
        char tail;
        if (value.empty() || value.size() > 24 || value.find_first_not_of("0123456789,") != std::string::npos ||
            std::sscanf(value.c_str(), "%u,%u,%u,%u%c", &x, &y, &w, &h, &tail) != 4)
            return false;
        if ((x | y | w | h) & 1 || w < 16 || h < 16 || (uint64_t)x + w > MirrorSetting::kScreenW ||
            (uint64_t)y + h > MirrorSetting::kScreenH)
            return false;
        *out = Rect{x, y, w, h};
        char b[48];
        std::snprintf(b, sizeof b, "%u,%u,%u,%u", x, y, w, h);
        if (canonical)
            *canonical = b;
        return true;
    }
    if (canonical)
        *canonical = value;
    return true;
}

bool known_fps(const std::string &value, unsigned *out)
{
    if (value == "5" || value == "10" || value == "15") {
        *out = (unsigned)std::strtoul(value.c_str(), nullptr, 10);
        return true;
    }
    return false;
}

std::string trimmed(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
        a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
        b--;
    return s.substr(a, b - a);
}

/* text into path through path.tmp and a rename; with sync, fsync'd first. */
bool write_whole(const std::string &path, const std::string &text, bool sync)
{
    const std::string tmp = path + ".tmp";
    const int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    const bool whole = fd >= 0 && write(fd, text.data(), text.size()) == (ssize_t)text.size() && (!sync || fsync(fd) == 0);
    if (fd >= 0)
        close(fd);
    if (!whole || rename(tmp.c_str(), path.c_str()) != 0) {
        unlink(tmp.c_str());
        return false;
    }
    return true;
}

}  // namespace

MirrorSetting::MirrorSetting(const std::string &conf_mode, const std::string &conf_crop, unsigned conf_fps,
                             const std::string &state_path, unsigned test_min)
    : path_(state_path), test_min_(test_min ? test_min : 15)
{
    const size_t slash = path_.rfind('/');
    marker_ = (slash == std::string::npos ? std::string() : path_.substr(0, slash + 1)) + "mirror.running";

    if (!known_mode(conf_mode, &mode_)) {
        log_warn("settings: %s must be off or carplay, not \"%s\": off", kModeKey, conf_mode.c_str());
        mode_ = MirrorMode::Off;
    }
    Rect r;
    if (!known_crop(conf_crop, &r, &crop_)) {
        log_warn("settings: %s must be dock_left, dock_right, full or X,Y,W,H (even, inside 1920x720), not \"%s\": %s",
                 kCropKey, conf_crop.c_str(), kDefaultCrop);
        crop_ = kDefaultCrop;
    }
    if (!known_fps(std::to_string(conf_fps), &fps_)) {
        log_warn("settings: %s must be 5, 10 or 15, not %u: %u", kFpsKey, conf_fps, kDefaultFps);
        fps_ = kDefaultFps;
    }

    if (access(path_.c_str(), F_OK) != 0)
        return;
    std::ifstream f(path_);
    if (!f) {
        log_warn("%s: cannot read it: the copy of the centre screen is off", path_.c_str());
        mode_ = MirrorMode::Off;
        return;
    }
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));
        if (key == kModeKey) {
            mode_saved_ = true;
            if (!known_mode(value, &mode_)) {
                log_warn("%s: %s must be off or carplay, not \"%s\": off", path_.c_str(), kModeKey, value.c_str());
                mode_ = MirrorMode::Off;
            }
        } else if (key == kCropKey) {
            crop_saved_ = true;
            if (!known_crop(value, &r, &crop_)) {
                log_warn("%s: %s must be dock_left, dock_right, full or X,Y,W,H, not \"%s\": %s", path_.c_str(), kCropKey,
                         value.c_str(), kDefaultCrop);
                crop_ = kDefaultCrop;
            }
        } else if (key == kFpsKey) {
            fps_saved_ = true;
            if (!known_fps(value, &fps_)) {
                log_warn("%s: %s must be 5, 10 or 15, not \"%s\": %u", path_.c_str(), kFpsKey, value.c_str(), kDefaultFps);
                fps_ = kDefaultFps;
            }
        }
    }
}

void MirrorSetting::save()
{
    std::string text;
    if (mode_saved_)
        text += std::string(kModeKey) + " = " + mirror_mode_name(mode_) + "\n";
    if (crop_saved_)
        text += std::string(kCropKey) + " = " + crop_ + "\n";
    if (fps_saved_)
        text += std::string(kFpsKey) + " = " + std::to_string(fps_) + "\n";
    if (!write_whole(path_, text, true))
        log_warn("mirror: cannot write %s; the choice (%s, %s, %u frames a second) lasts until the service stops",
                 path_.c_str(), mirror_mode_name(mode_), crop_.c_str(), fps_);
}

bool MirrorSetting::set_mode(const std::string &value)
{
    MirrorMode m;
    if (!known_mode(value, &m))
        return false;
    mode_ = m;
    mode_saved_ = true;
    stop_test();
    save();
    return true;
}

bool MirrorSetting::set_crop(const std::string &value)
{
    Rect r;
    std::string canonical;
    if (!known_crop(value, &r, &canonical))
        return false;
    crop_ = canonical;
    crop_saved_ = true;
    save();
    return true;
}

bool MirrorSetting::set_fps(const std::string &value)
{
    unsigned fps;
    if (!known_fps(value, &fps))
        return false;
    fps_ = fps;
    fps_saved_ = true;
    save();
    return true;
}

bool MirrorSetting::set_test(const std::string &value, int64_t now_ms)
{
    if (value == "0") {
        if (test_until_ms_ >= 0)
            log_info("mirror: the test ends; the copy is %s", mirror_mode_name(mode_));
        stop_test();
        return true;
    }
    if (value.empty() || value.size() > 2 || value.find_first_not_of("0123456789") != std::string::npos)
        return false;
    const unsigned min = (unsigned)std::strtoul(value.c_str(), nullptr, 10);
    if (min < 1 || min > 60)
        return false;
    start_test(now_ms, min);
    return true;
}

void MirrorSetting::start_test(int64_t now_ms, unsigned minutes)
{
    if (minutes == 0 || minutes > test_min_)
        minutes = test_min_;
    test_until_ms_ = now_ms + (int64_t)minutes * 60000;
    log_info("mirror: a test for %u minutes: the copy shows whatever is on the centre screen", minutes);
}

unsigned MirrorSetting::test_left_min(int64_t now_ms) const
{
    if (!testing(now_ms))
        return 0;
    return (unsigned)((test_until_ms_ - now_ms + 59999) / 60000);
}

const char *MirrorSetting::crop_for(uint32_t stream_w, uint32_t stream_h, SourceCrop *out, double *off_pct,
                                    uint32_t tex_w, uint32_t tex_h) const
{
    Rect r;
    if (!known_crop(crop_, &r, nullptr))
        known_crop(kDefaultCrop, &r, nullptr);
    if (off_pct)
        *off_pct = 0;
    if (const char *why = scale_source_crop(kScreenW, kScreenH, r.x, r.y, r.w, r.h, stream_w, stream_h, out))
        return why;
    const double off = aspect_off_pct(*out, tex_w, tex_h);
    if (off_pct)
        *off_pct = off;
    if (std::fabs(off) > 1.0) {
        const std::string key = crop_ + " " + std::to_string(stream_w) + "x" + std::to_string(stream_h);
        if (warned_.insert(key).second)
            log_warn("mirror: the crop %s (%s) is %s across by %.1f %% in the %ux%u map", crop_.c_str(),
                     source_crop_text(*out).c_str(), off > 0 ? "stretched" : "squeezed", std::fabs(off), tex_w, tex_h);
    }
    return nullptr;
}

std::string MirrorSetting::read_boot_id(const std::string &path)
{
    std::ifstream f(path);
    std::string line;
    std::getline(f, line);
    return trimmed(line);
}

bool MirrorSetting::crashed_this_boot(const std::string &boot_id)
{
    std::ifstream f(marker_);
    if (!f) {
        marked_ = 0;
        return false;
    }
    std::string line;
    std::getline(f, line);
    const std::string id = trimmed(line);
    if (boot_id.empty() || id == boot_id) {
        marked_ = 1;
        log_warn("mirror: %s is there from this boot: the render stopped during a copy; the copy stays off until "
                 "it is chosen again", marker_.c_str());
        return true;
    }
    unlink(marker_.c_str());
    marked_ = 0;
    log_info("mirror: %s of another boot removed", marker_.c_str());
    return false;
}

void MirrorSetting::mark_running(const std::string &boot_id)
{
    if (marked_ == 1)
        return;
    marked_ = 1;
    if (!write_whole(marker_, boot_id + "\n", false))
        log_warn("mirror: cannot write %s: %s; a crash during the copy would not be told", marker_.c_str(),
                 std::strerror(errno));
}

void MirrorSetting::clear_running()
{
    if (marked_ == 0)
        return;
    marked_ = 0;
    if (unlink(marker_.c_str()) != 0 && errno != ENOENT)
        log_warn("mirror: cannot remove %s: %s", marker_.c_str(), std::strerror(errno));
}

}  // namespace woc
