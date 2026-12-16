// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-15, DrStranger: the map-only crops and map's choice, the fine-tune (zoom, shift), the one-time move of
// an earlier version's crop to map (mirror_crop_rev), the shape measured against Track's window.
// 2026-12-15, DrStranger: a zoom or shift step that moves neither rect (the screen's edge) is not taken.
// 2026-12-16, DrStranger: map_free 396,176,1280,544 (Google's 3D view), its zoom around its car, a fine-tune of
// its old place set back to 0 once (mirror_crop_rev 3, written with the fine-tune too).
#include "mirror_setting.h"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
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
const uint32_t MirrorSetting::kViewW;
const uint32_t MirrorSetting::kViewH;
const uint32_t MirrorSetting::kCarX;
const uint32_t MirrorSetting::kCarY;
const uint32_t MirrorSetting::kFreeCarX;
const uint32_t MirrorSetting::kFreeCarY;
const int MirrorSetting::kZoomMax;
const int MirrorSetting::kShiftMax;
const uint32_t MirrorSetting::kStepX;
const uint32_t MirrorSetting::kStepY;
const int MirrorSetting::kCropRev;
const int MirrorSetting::kCropMapRev;
const int MirrorSetting::kCropFreeRev;
const unsigned MirrorSetting::kDefaultFps;
const int64_t CropAuto::kFreeAfterMs;
const int64_t CropAuto::kGapMs;

std::string screen_rect_text(const ScreenRect &r)
{
    char b[48];
    std::snprintf(b, sizeof b, "%u,%u,%u,%u", (unsigned)r.x, (unsigned)r.y, (unsigned)r.w, (unsigned)r.h);
    return b;
}

namespace {

const char kModeKey[] = "mirror";
const char kCropKey[] = "mirror_crop";
const char kCropRevKey[] = "mirror_crop_rev";
const char kFpsKey[] = "mirror_fps";
const char kZoomKey[] = "mirror_zoom";
const char kDxKey[] = "mirror_dx";
const char kDyKey[] = "mirror_dy";
const char kDefaultCrop[] = "map";
const char kCropWords[] = "map, map_route, map_free, map_cards, full, dock_left, dock_right or X,Y,W,H";

typedef ScreenRect Rect;

/* The presets, in 1920x720 screen pixels (mirror_setting.h). map_free
 * before mirror_crop_rev 3: kMapFreeWas (Google's flat view). */
const Rect kMapRoute(822, 284, 968, 412), kMapFree(396, 176, 1280, 544), kMapCards(158, 12, 1638, 696);
const Rect kMapFreeWas(396, 88, 1280, 544);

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

/* A preset's rect (map: map_route while route, else map_free), or X,Y,W,H
 * of one's own: even numbers inside the 1920x720 screen, at least 16x16.
 * *canonical: the value as it is kept. */
bool known_crop(const std::string &value, Rect *out, std::string *canonical, bool route = false)
{
    if (value == "map")
        *out = route ? kMapRoute : kMapFree;
    else if (value == "map_route")
        *out = kMapRoute;
    else if (value == "map_free")
        *out = kMapFree;
    else if (value == "map_cards")
        *out = kMapCards;
    else if (value == "dock_left")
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

/* A whole number from -max to max as the state file has it ("-3", "0", "4"). */
bool known_step(const std::string &value, int max, int *out)
{
    if (value.empty() || value.size() > 4 || value.find_first_not_of("-0123456789") != std::string::npos)
        return false;
    char *end = nullptr;
    const long v = std::strtol(value.c_str(), &end, 10);
    if (*end || v < -max || v > max)
        return false;
    *out = (int)v;
    return true;
}

/* v to the nearest even number (v >= 0) */
uint32_t even(double v)
{
    return v <= 0 ? 0 : 2 * (uint32_t)std::floor(v / 2 + 0.5);
}

int clamp_int(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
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
        log_warn("settings: %s must be %s (even, inside 1920x720), not \"%s\": %s", kCropKey, kCropWords,
                 conf_crop.c_str(), kDefaultCrop);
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
                log_warn("%s: %s must be %s, not \"%s\": %s", path_.c_str(), kCropKey, kCropWords, value.c_str(),
                         kDefaultCrop);
                crop_ = kDefaultCrop;
            }
        } else if (key == kCropRevKey) {
            if (!known_step(value, 1000, &crop_rev_) || crop_rev_ < 0) {
                log_warn("%s: %s must be a number, not \"%s\"", path_.c_str(), kCropRevKey, value.c_str());
                crop_rev_ = 0;
            }
        } else if (key == kFpsKey) {
            fps_saved_ = true;
            if (!known_fps(value, &fps_)) {
                log_warn("%s: %s must be 5, 10 or 15, not \"%s\": %u", path_.c_str(), kFpsKey, value.c_str(), kDefaultFps);
                fps_ = kDefaultFps;
            }
        } else if (key == kZoomKey || key == kDxKey || key == kDyKey) {
            tune_saved_ = true;
            const int max = key == kZoomKey ? kZoomMax : kShiftMax;
            int *to = key == kZoomKey ? &zoom_ : key == kDxKey ? &dx_ : &dy_;
            if (!known_step(value, max, to)) {
                log_warn("%s: %s must be a whole number from -%d to %d, not \"%s\": 0", path_.c_str(), key.c_str(), max, max,
                         value.c_str());
                *to = 0;
            }
        }
    }

    const int rev = crop_rev_;   /* as read: save() below writes kCropRev */
    /* an earlier version's crop (its default dock_left, dock_right or full,
     * no mirror_crop_rev): map, once */
    if (crop_saved_ && rev < kCropMapRev && (crop_ == "dock_left" || crop_ == "dock_right" || crop_ == "full")) {
        const std::string was = crop_;
        crop_ = "map";
        save();
        log_info("mirror: %s: the crop %s of an earlier version is map now (only the map, the route's part while "
                 "CarPlay guides), once: %s %d written; a crop chosen from now on is kept",
                 path_.c_str(), was.c_str(), kCropRevKey, kCropRev);
    }
    /* a fine-tune of the free map's earlier place (Google's flat view):
     * moved with it, so back to 0, once */
    if (rev < kCropFreeRev && (crop_ == "map" || crop_ == "map_free") && (zoom_ != 0 || dx_ != 0 || dy_ != 0)) {
        const int z = zoom_, x = dx_, y = dy_;
        zoom_ = dx_ = dy_ = 0;
        tune_saved_ = true;
        save();
        log_info("mirror: %s: the free map's part is %s now (Google's 3D view; was %s): zoom %d, shift %d,%d set back "
                 "to 0, once: %s %d written",
                 path_.c_str(), screen_rect_text(kMapFree).c_str(), screen_rect_text(kMapFreeWas).c_str(), z, x, y,
                 kCropRevKey, kCropRev);
    }
}

void MirrorSetting::save()
{
    std::string text;
    if (mode_saved_)
        text += std::string(kModeKey) + " = " + mirror_mode_name(mode_) + "\n";
    if (crop_saved_)
        text += std::string(kCropKey) + " = " + crop_ + "\n";
    if (crop_saved_ || tune_saved_) {
        /* this version's mark with the crop or the fine-tune: neither moved
         * nor set back again */
        text += std::string(kCropRevKey) + " = " + std::to_string(kCropRev) + "\n";
        crop_rev_ = kCropRev;
    }
    if (fps_saved_)
        text += std::string(kFpsKey) + " = " + std::to_string(fps_) + "\n";
    if (tune_saved_) {
        text += std::string(kZoomKey) + " = " + std::to_string(zoom_) + "\n";
        text += std::string(kDxKey) + " = " + std::to_string(dx_) + "\n";
        text += std::string(kDyKey) + " = " + std::to_string(dy_) + "\n";
    }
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

bool MirrorSetting::set_zoom(const std::string &value, bool *held)
{
    if (held)
        *held = false;
    int z;
    if (value == "+1" || value == "1")
        z = zoom_ + 1;
    else if (value == "-1")
        z = zoom_ - 1;
    else if (value == "0")
        z = 0;
    else
        return false;
    z = clamp_int(z, -kZoomMax, kZoomMax);
    /* a step the picture would not show (the screen's edge, the scale's
     * end): not counted, so the number says what is seen */
    if (value != "0" && !moves(z, dx_, dy_)) {
        if (held)
            *held = true;
        return true;
    }
    zoom_ = z;
    tune_saved_ = true;
    save();
    return true;
}

bool MirrorSetting::set_shift(const std::string &value, bool *held)
{
    if (held)
        *held = false;
    int x = dx_, y = dy_;
    if (value == "up")
        y--;
    else if (value == "down")
        y++;
    else if (value == "left")
        x--;
    else if (value == "right")
        x++;
    else if (value == "reset")
        x = y = 0;
    else
        return false;
    x = clamp_int(x, -kShiftMax, kShiftMax);
    y = clamp_int(y, -kShiftMax, kShiftMax);
    if (value != "reset" && !moves(zoom_, x, y)) {
        if (held)
            *held = true;
        return true;
    }
    dx_ = x;
    dy_ = y;
    tune_saved_ = true;
    save();
    return true;
}

bool MirrorSetting::moves(int zoom, int dx, int dy) const
{
    for (const bool route : {false, true})
        if (tuned(route, zoom, dx, dy) != tuned(route, zoom_, dx_, dy_))
            return true;
    return false;
}

bool MirrorSetting::crop_rect(const std::string &value, bool route, ScreenRect *out)
{
    return known_crop(value, out, nullptr, route);
}

ScreenRect MirrorSetting::fine_tune(const ScreenRect &base, uint32_t anchor_x, uint32_t anchor_y, int zoom, int dx, int dy)
{
    if (!base.w || !base.h)
        return base;
    zoom = clamp_int(zoom, -kZoomMax, kZoomMax);
    dx = clamp_int(dx, -kShiftMax, kShiftMax);
    dy = clamp_int(dy, -kShiftMax, kShiftMax);
    if (zoom == 0 && dx == 0 && dy == 0)
        return base;
    const double aspect = (double)base.w / base.h;
    /* the anchor, and where it is in the rect: kept there */
    const bool inside = anchor_x >= base.x && anchor_x < base.x + base.w && anchor_y >= base.y && anchor_y < base.y + base.h;
    const double ax = inside ? anchor_x : base.x + base.w / 2.0, ay = inside ? anchor_y : base.y + base.h / 2.0;
    const double fx = (ax - base.x) / base.w, fy = (ay - base.y) / base.h;
    /* the size: scaled, at most the screen, at least 16x16, its shape kept:
     * of the even widths within 8 px of it, the one whose even height gives
     * the shape nearest base's */
    uint32_t W = base.w, H = base.h;
    if (zoom != 0) {
        double w = base.w * std::pow(0.9, zoom);
        if (w > kScreenW)
            w = kScreenW;
        if (w / aspect > kScreenH)
            w = kScreenH * aspect;
        if (w < 16)
            w = 16;
        if (w / aspect < 16)
            w = 16 * aspect;
        double best = -1;
        for (int k = -4; k <= 4; k++) {
            const int64_t cw = (int64_t)even(w) + 2 * k;
            if (cw < 16 || cw > (int64_t)kScreenW)
                continue;
            const uint32_t ch = even((double)cw / aspect);
            if (ch < 16 || ch > kScreenH)
                continue;
            const double err = std::fabs((double)cw / ch / aspect - 1) + std::fabs((double)cw - w) / w / 100;
            if (best < 0 || err < best) {
                best = err;
                W = (uint32_t)cw;
                H = ch;
            }
        }
        if (best < 0) {   /* none fits (a rect too thin): as near as the screen allows */
            W = std::min(std::max(even(w), 16u), kScreenW);
            H = std::min(std::max(even(W / aspect), 16u), kScreenH);
        }
    }
    /* the place: the anchor where it was, then the shift, held inside the screen */
    double x = ax - fx * W + (double)dx * kStepX, y = ay - fy * H + (double)dy * kStepY;
    x = std::max(0.0, std::min(x, (double)(kScreenW - W)));
    y = std::max(0.0, std::min(y, (double)(kScreenH - H)));
    uint32_t X = even(x), Y = even(y);
    if (X + W > kScreenW)
        X = kScreenW - W;
    if (Y + H > kScreenH)
        Y = kScreenH - H;
    return ScreenRect(X, Y, W, H);
}

ScreenRect MirrorSetting::tuned(bool route, int zoom, int dx, int dy) const
{
    Rect r;
    if (!known_crop(crop_, &r, nullptr, route))
        known_crop(kDefaultCrop, &r, nullptr, route);
    /* the anchor: the route's car, the free map's car, else the centre */
    uint32_t ax = r.x + r.w / 2, ay = r.y + r.h / 2;
    if (crop_ == "map_route" || (crop_ == "map" && route)) {
        ax = kCarX;
        ay = kCarY;
    } else if (crop_ == "map_free" || crop_ == "map") {
        ax = kFreeCarX;
        ay = kFreeCarY;
    }
    return fine_tune(r, ax, ay, zoom, dx, dy);
}

ScreenRect MirrorSetting::rect(bool route) const
{
    return tuned(route, zoom_, dx_, dy_);
}

const char *MirrorSetting::crop_now(bool route) const
{
    if (crop_ != "map")
        return "";
    return route ? "route" : "free";
}

std::string MirrorSetting::context(bool route) const
{
    std::string name = crop_now(route);
    if (name.empty())
        name = crop_.find(',') != std::string::npos ? "own" : crop_;
    return name + " " + screen_rect_text(rect(route));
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

const char *MirrorSetting::crop_for(uint32_t stream_w, uint32_t stream_h, SourceCrop *out, double *off_pct, bool route,
                                    uint32_t view_w, uint32_t view_h) const
{
    const Rect r = rect(route);
    if (off_pct)
        *off_pct = 0;
    if (const char *why = scale_source_crop(kScreenW, kScreenH, r.x, r.y, r.w, r.h, stream_w, stream_h, out))
        return why;
    const double off = aspect_off_pct(*out, view_w, view_h);
    if (off_pct)
        *off_pct = off;
    if (std::fabs(off) > 1.0) {
        const std::string key = screen_rect_text(r) + " " + std::to_string(stream_w) + "x" + std::to_string(stream_h);
        if (warned_.insert(key).second)
            log_warn("mirror: the crop %s (%s) is %s across by %.1f %% in a %ux%u window", crop_.c_str(),
                     source_crop_text(*out).c_str(), off > 0 ? "stretched" : "squeezed", std::fabs(off), view_w, view_h);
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
