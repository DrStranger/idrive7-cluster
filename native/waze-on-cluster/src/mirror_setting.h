// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* The copy of the centre screen's settings (mirror_gate.h): the mode (off
 * or carplay), the crop, the grabber's frames a second, the 15-minute test,
 * and the marker that tells a render that died during a copy.
 *
 * The app's choices come over the control socket ({"cmd":"mirror","mode"|
 * "crop"|"fps"|"test":...}, control.h) and are kept in the state file,
 * one "key = value" line each (mirror, mirror_crop, mirror_fps), written
 * whole and renamed into place, as the turn card's (turn_card_setting.h);
 * a key not chosen in the app follows the configuration. A value that does
 * not read, in the configuration or the state file, is logged and the
 * default (off, dock_left, 10) is used; a state file that cannot be
 * written leaves the choice in effect until the service stops. The test is
 * never written: it ends after its minutes, at the next mode chosen, or
 * when the service stops.
 *
 * The crop is a rect of the 1920x720 centre screen: dock_left (the
 * default: CarPlay's dock on the left, a left-hand-drive car) 128,0,1632,720,
 * dock_right 160,0,1632,720, full 0,0,1920,720 (squeezed across by 15 %,
 * to check), or X,Y,W,H of one's own (even numbers inside the screen, at
 * least 16x16; from a command only). crop_for() scales it to the stream the
 * grabber sends (1280x480: 86,0,1088,480, VPP at 1:1). NOT MEASURED on the
 * F40: the dock's width comes from other cars' left-docked layouts.
 *
 * The crash marker, mirror.running beside the state file, holds the boot's
 * id (/proc/sys/kernel/random/boot_id) while a grabber runs: written when
 * it starts, removed when it stops and at a clean exit. Found at start with
 * this boot's id, the render died during a copy in this boot: the copy
 * stays failed (crash) until a mode is chosen again; another boot's marker
 * is removed. At most one such crash a boot. */
#ifndef WOC_MIRROR_SETTING_H
#define WOC_MIRROR_SETTING_H

#include <stdint.h>

#include <set>
#include <string>

#include "mirror_gate.h"
#include "source_crop.h"

namespace woc {

class MirrorSetting {
public:
    static const uint32_t kScreenW = 1920, kScreenH = 720;   /* the centre screen */
    static const uint32_t kTexW = 1088, kTexH = 480;         /* the copy's decode size */
    static const unsigned kDefaultFps = 10;

    /* conf_mode: mirror (off or carplay); conf_crop: mirror_crop; conf_fps:
     * mirror_fps (5, 10 or 15); state_path: mirror_state_file; test_min:
     * mirror_test_min, a test's minutes. */
    MirrorSetting(const std::string &conf_mode, const std::string &conf_crop, unsigned conf_fps,
                  const std::string &state_path, unsigned test_min);

    /* The mode chosen: Off or CarPlay. */
    MirrorMode mode() const { return mode_; }
    /* The mode in effect: Test while a test runs, else mode(). */
    MirrorMode mode_now(int64_t now_ms) const { return testing(now_ms) ? MirrorMode::Test : mode_; }
    /* mode_now()'s name: "off", "carplay" or "test" (status: mirror). */
    const char *mode_name(int64_t now_ms) const { return mirror_mode_name(mode_now(now_ms)); }
    /* "dock_left", "dock_right", "full" or "X,Y,W,H" (status: mirror_crop). */
    const std::string &crop() const { return crop_; }
    unsigned fps() const { return fps_; }

    /* The app's choices; false for a value not known, nothing changed.
     * mode: "off" or "carplay" (it ends a test); crop: dock_left,
     * dock_right, full or X,Y,W,H; fps: "5", "10" or "15". */
    bool set_mode(const std::string &value);
    bool set_crop(const std::string &value);
    bool set_fps(const std::string &value);
    /* "0" ends a test; a number of minutes from 1 to 60 starts one of that
     * many, at most test_min (the app sends "15"). */
    bool set_test(const std::string &value, int64_t now_ms);
    void start_test(int64_t now_ms, unsigned minutes = 0);   /* 0: test_min */
    void stop_test() { test_until_ms_ = -1; }
    bool testing(int64_t now_ms) const { return test_until_ms_ >= 0 && now_ms < test_until_ms_; }
    /* Minutes left in a test, rounded up; 0 for none (mirror_test_min). */
    unsigned test_left_min(int64_t now_ms) const;

    /* The crop for a stream of stream_w x stream_h: crop()'s rect scaled
     * from the 1920x720 screen, even numbers inside the stream
     * (scale_source_crop). Returns why it cannot be used there (then *out
     * is no crop: the whole picture), or null. *off_pct (when not null) gets
     * aspect_off_pct against tex_w x tex_h; past 1 % one warning is logged,
     * the first time for that crop and stream size. */
    const char *crop_for(uint32_t stream_w, uint32_t stream_h, SourceCrop *out, double *off_pct = nullptr,
                         uint32_t tex_w = kTexW, uint32_t tex_h = kTexH) const;

    /* The boot's id, "" when it cannot be read. */
    static std::string read_boot_id(const std::string &path = "/proc/sys/kernel/random/boot_id");
    /* At start: whether a marker of this boot (boot_id; "" reads as this
     * boot) is there, kept until clear_running(); another boot's is
     * removed. */
    bool crashed_this_boot(const std::string &boot_id);
    /* The grabber starts: the marker written with boot_id, once until
     * clear_running(). */
    void mark_running(const std::string &boot_id);
    /* The grabber stopped, a mode was chosen again, or a clean exit: the
     * marker removed (once). */
    void clear_running();
    const std::string &marker_path() const { return marker_; }
    const std::string &state_path() const { return path_; }

private:
    void save();

    std::string path_, marker_;
    MirrorMode mode_ = MirrorMode::Off;
    std::string crop_ = "dock_left";
    unsigned fps_ = kDefaultFps;
    bool mode_saved_ = false, crop_saved_ = false, fps_saved_ = false;
    unsigned test_min_ = 15;
    int64_t test_until_ms_ = -1;
    int marked_ = -1;   /* the marker: -1 not known, 0 none, 1 written */
    mutable std::set<std::string> warned_;   /* crop and stream sizes warned of */
};

}  // namespace woc

#endif
