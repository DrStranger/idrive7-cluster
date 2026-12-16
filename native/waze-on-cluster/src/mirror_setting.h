// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-15, DrStranger: the map-only crops (map, map_route, map_free, map_cards; map the default, chosen by
// CarPlay's guiding: CropAuto), the fine-tune (mirror_zoom, mirror_dx, mirror_dy), the one-time move of an
// earlier version's crop to map (mirror_crop_rev), the shape measured against Track's window.
// 2026-12-15, DrStranger: a fine-tune step that moves neither rect (the screen's edge) is not taken.
// 2026-12-16, DrStranger: map_free measured on Google's 3D view (396,176,1280,544), its zoom around its car
// (kFreeCarX/Y), a fine-tune of the free map's old place set back to 0 once (mirror_crop_rev 3).
/* The copy of the centre screen's settings (mirror_gate.h): the mode (off
 * or carplay), the crop and its fine-tune, the grabber's frames a second,
 * the 15-minute test, and the marker that tells a render that died during
 * a copy.
 *
 * The app's choices come over the control socket ({"cmd":"mirror","mode"|
 * "crop"|"fps"|"test"|"zoom"|"shift":...}, control.h) and are kept in the
 * state file, one "key = value" line each (mirror, mirror_crop,
 * mirror_crop_rev, mirror_fps, mirror_zoom, mirror_dx, mirror_dy), written
 * whole and renamed into place, as the turn card's (turn_card_setting.h); a
 * key not chosen in the app follows the configuration (the fine-tune: 0). A
 * value that does not read, in the configuration or the state file, is
 * logged and the default (off, map, 10, 0) is used; a state file that
 * cannot be written leaves the choice in effect until the service stops.
 * The test is never written: it ends after its minutes, at the next mode
 * chosen, or when the service stops.
 *
 * The crop is a rect of the 1920x720 centre screen, made for the shape of
 * Cat Clusters Track's window, 678x288 (2.354:1; MapFeed stretches the
 * decoded 1088x480 over a window within 5 % of its shape, whole_place):
 * - map (the default): map_route while CarPlay guides (the navigation's
 *   guidingProvider is CarPlay), map_free otherwise; CropAuto says which;
 * - map_route 822,284,968,412: Google Maps' 3D view with a route, the car
 *   at 1348,582 (54 % across, 72 % down), no dock, card or button;
 * - map_free 396,176,1280,544: the same without a route, the car at about
 *   1034,590 (50 % across, 76 % down) with the street's name under it,
 *   clear of the Search bubble, Google's logo and the buttons (on the flat
 *   view the car is 34 % down);
 * - map_cards 158,12,1638,696: all but the dock and the buttons, Google's
 *   cards kept;
 * - full 0,0,1920,720 (squeezed across by 11.7 % in the window, to check);
 * - dock_left 128,0,1632,720 (CarPlay's dock on the left, a left-hand-drive
 *   car), dock_right 160,0,1632,720;
 * - X,Y,W,H of one's own (even numbers inside the screen, at least 16x16;
 *   from a command only).
 * NOT MEASURED on the F40 beyond photos (+-8 px): the presets' edges and
 * the car; the snapshot of the centre screen (snapshot.h) is for that.
 *
 * The fine-tune applies to whichever rect the crop resolves to (rect()):
 * mirror_zoom -5..5, each step up scales it by 0.9 (the map larger in the
 * window), each step down by 1/0.9, around its anchor: the car (1348,582)
 * for map_route (and map while it is), the car of the map without a route
 * (1034,590) for map_free (and map while it is), the rect's centre
 * otherwise; then
 * mirror_dx and mirror_dy move it by 32 and 24 px a step, -10..10 each
 * (up: dy -1, the part copied 24 px higher on the screen); then it is held
 * inside the screen, its shape kept, every number even. "0" zoom and
 * "reset" shift put them back. A step that would move neither rect the
 * crop can resolve to (map: the route's and the free map's) is not taken:
 * at the screen's edge (or the end of the scale) the numbers stay where
 * the picture stopped, so the status says what is seen and the first step
 * back moves it.
 *
 * Releases before 0.16.9 kept dock_left (their default), dock_right or
 * full and no mirror_crop_rev: such a state file (mirror_crop_rev below
 * kCropMapRev, 2) is moved to map once, at start, with mirror_crop_rev
 * written and a log line; a crop chosen after that is kept, whatever it
 * is. Before mirror_crop_rev 3 map_free was 396,88,1280,544 (the flat
 * view): a fine-tune kept with map or map_free (from the state file or the
 * configuration) and a mirror_crop_rev below 3 was made for that place, so
 * it is set back to 0 once, at start, with mirror_crop_rev 3 written and a
 * log line. mirror_crop_rev is written with the crop and with the
 * fine-tune, so neither happens again.
 *
 * crop_for() scales the rect to the stream the grabber sends (1280x480:
 * map_route 548,190,646,274, VPP scaling it to 1088x480).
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

/* A rect of the 1920x720 centre screen. */
struct ScreenRect {
    uint32_t x = 0, y = 0, w = 0, h = 0;
    ScreenRect() {}
    ScreenRect(uint32_t x_, uint32_t y_, uint32_t w_, uint32_t h_) : x(x_), y(y_), w(w_), h(h_) {}
    bool operator==(const ScreenRect &o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
    bool operator!=(const ScreenRect &o) const { return !(*this == o); }
};
/* "X,Y,W,H" */
std::string screen_rect_text(const ScreenRect &r);

/* map's choice (MirrorSetting): the route's part while CarPlay guides, at
 * once; the free map's kFreeAfterMs after it stops guiding; a switch at
 * least kGapMs after the copy's producer was last made again for a crop
 * (a remake restarts the grabber), held until then. No clock of its own:
 * the caller (Mirror::tick) gives the time. */
class CropAuto {
public:
    static const int64_t kFreeAfterMs = 5000;
    static const int64_t kGapMs = 10000;

    /* guiding: CarPlay guides now (false while not known); remade_ms: the
     * last remake for a crop, -1 for none or when a switch costs nothing
     * (no producer: none made yet). True when route() changed. */
    bool tick(bool guiding, int64_t now_ms, int64_t remade_ms)
    {
        if (guiding)
            off_since_ms_ = -1;
        else if (off_since_ms_ < 0)
            off_since_ms_ = now_ms;
        const bool want = guiding || (route_ && now_ms - off_since_ms_ < kFreeAfterMs);
        if (want == route_)
            return false;
        if (remade_ms >= 0 && now_ms - remade_ms < kGapMs)
            return false;   /* held: at least kGapMs between remakes */
        route_ = want;
        return true;
    }
    /* The route's part (map_route), else the free map's (map_free). */
    bool route() const { return route_; }

private:
    bool route_ = false;
    int64_t off_since_ms_ = -1;   /* not guiding since; -1: guiding */
};

class MirrorSetting {
public:
    static const uint32_t kScreenW = 1920, kScreenH = 720;   /* the centre screen */
    static const uint32_t kTexW = 1088, kTexH = 480;         /* the copy's decode size */
    static const uint32_t kViewW = 678, kViewH = 288;        /* Track's window: the shape the crops are made for */
    static const uint32_t kCarX = 1348, kCarY = 582;         /* the car in map_route */
    static const uint32_t kFreeCarX = 1034, kFreeCarY = 590; /* the car in map_free (3D, no route) */
    static const int kZoomMax = 5, kShiftMax = 10;           /* mirror_zoom -5..5, mirror_dx and mirror_dy -10..10 */
    static const uint32_t kStepX = 32, kStepY = 24;          /* a shift's step */
    static const int kCropRev = 3;                           /* mirror_crop_rev written with the crop or fine-tune */
    static const int kCropMapRev = 2;                        /* below it: dock_left, dock_right, full moved to map */
    static const int kCropFreeRev = 3;                       /* below it: map's or map_free's fine-tune set to 0 */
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
    /* "map", "map_route", "map_free", "map_cards", "full", "dock_left",
     * "dock_right" or "X,Y,W,H" (status: mirror_crop). */
    const std::string &crop() const { return crop_; }
    unsigned fps() const { return fps_; }
    /* The fine-tune: mirror_zoom -5..5, mirror_dx and mirror_dy -10..10. */
    int zoom() const { return zoom_; }
    int dx() const { return dx_; }
    int dy() const { return dy_; }

    /* The rect the crop resolves to, fine-tuned (status: mirror_rect);
     * route: map's choice (CropAuto::route). */
    ScreenRect rect(bool route) const;
    /* map's choice in words, "route" or "free"; "" for any other crop
     * (status: mirror_crop_now). */
    const char *crop_now(bool route) const;
    /* What the copy shows for the snapshot's words: "route", "free", the
     * preset's name or "own", and rect(route): "route 822,284,968,412". */
    std::string context(bool route) const;
    /* A preset's rect, or X,Y,W,H of one's own, map as map_route (route) or
     * map_free; false for a value not known. */
    static bool crop_rect(const std::string &value, bool route, ScreenRect *out);
    /* base fine-tuned: scaled by 0.9^zoom around the anchor (kept where it
     * is in the rect; one outside base: base's centre), moved by dx and dy
     * steps, held inside the screen with its shape, every number even (zoom
     * 0, no shift: base as it is). */
    static ScreenRect fine_tune(const ScreenRect &base, uint32_t anchor_x, uint32_t anchor_y, int zoom, int dx, int dy);

    /* The app's choices; false for a value not known, nothing changed.
     * mode: "off" or "carplay" (it ends a test); crop: map, map_route,
     * map_free, map_cards, full, dock_left, dock_right or X,Y,W,H; fps:
     * "5", "10" or "15"; zoom: "+1", "-1" (each held to -5..5) or "0";
     * shift: "up", "down", "left", "right" (each held to -10..10) or
     * "reset" (dx and dy 0, the zoom kept). A step (+1, -1, a way) that
     * moves neither rect (moves()) is not taken: true, nothing changed or
     * written, *held (when not null) true; "0" and "reset" always are. */
    bool set_mode(const std::string &value);
    bool set_crop(const std::string &value);
    bool set_fps(const std::string &value);
    bool set_zoom(const std::string &value, bool *held = nullptr);
    bool set_shift(const std::string &value, bool *held = nullptr);
    /* Whether this fine-tune would give another rect than now, for the
     * route's part or the free map's (the same rect for a crop but map). */
    bool moves(int zoom, int dx, int dy) const;
    /* "0" ends a test; a number of minutes from 1 to 60 starts one of that
     * many, at most test_min (the app sends "15"). */
    bool set_test(const std::string &value, int64_t now_ms);
    void start_test(int64_t now_ms, unsigned minutes = 0);   /* 0: test_min */
    void stop_test() { test_until_ms_ = -1; }
    bool testing(int64_t now_ms) const { return test_until_ms_ >= 0 && now_ms < test_until_ms_; }
    /* Minutes left in a test, rounded up; 0 for none (mirror_test_min). */
    unsigned test_left_min(int64_t now_ms) const;

    /* The crop for a stream of stream_w x stream_h: rect(route) scaled from
     * the 1920x720 screen, even numbers inside the stream
     * (scale_source_crop). Returns why it cannot be used there (then *out
     * is no crop: the whole picture), or null. *off_pct (when not null) gets
     * aspect_off_pct against view_w x view_h, the window it is shown in;
     * past 1 % one warning is logged, the first time for that rect and
     * stream size. */
    const char *crop_for(uint32_t stream_w, uint32_t stream_h, SourceCrop *out, double *off_pct = nullptr,
                         bool route = false, uint32_t view_w = kViewW, uint32_t view_h = kViewH) const;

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
    /* rect(route) with this fine-tune */
    ScreenRect tuned(bool route, int zoom, int dx, int dy) const;

    std::string path_, marker_;
    MirrorMode mode_ = MirrorMode::Off;
    std::string crop_ = "map";
    unsigned fps_ = kDefaultFps;
    int zoom_ = 0, dx_ = 0, dy_ = 0;
    int crop_rev_ = 0;   /* mirror_crop_rev as read; 0: none */
    bool mode_saved_ = false, crop_saved_ = false, fps_saved_ = false, tune_saved_ = false;
    unsigned test_min_ = 15;
    int64_t test_until_ms_ = -1;
    int marked_ = -1;   /* the marker: -1 not known, 0 none, 1 written */
    mutable std::set<std::string> warned_;   /* crop and stream sizes warned of */
};

}  // namespace woc

#endif
