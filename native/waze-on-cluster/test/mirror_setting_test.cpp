// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-15, DrStranger: the map crops (presets, map by the guiding, CropAuto's times), the fine-tune (zoom and
// shift: anchors, limits, held inside the screen, kept), the one-time move of an earlier crop to map.
// 2026-12-15, DrStranger: a step that moves neither rect (the screen's edge) not taken.
// 2026-12-16, DrStranger: map_free on Google's 3D view (its car and street name inside, the logo, Search and the
// buttons outside, at each zoom), its zoom around its car, the one-time reset of its fine-tune (mirror_crop_rev 3).
/* Host test of the copy's settings (mirror_setting.h):
 * - the presets: map_route 822,284,968,412, map_free 396,176,1280,544,
 *   map_cards 158,12,1638,696, each even, inside the screen, within 0.3 %
 *   of Track's 678:288; map (the default) map_route while guiding, else
 *   map_free; map_route in a 1280x480 stream 548,190,646,274, map_free
 *   264,118,854,362, no warning; in Google's 3D view without a route the
 *   car (991..1075 x 549..633) inside map_free at every zoom 0..+5, its
 *   street name (935..1130 x 651..698) at 0 and +1, Google's logo, the
 *   Search bubble and the buttons (x >= 1800) never;
 * - the other crops: dock_left in a 1280x480 stream is
 *   1280x480:86,0,1088,480 and 128,0,1632,720 in a 1920x720 one, stretched
 *   3.9 % in the window; dock_right 106,0,1088,480; full warned of once for
 *   its shape (-11.7 %); one's own X,Y,W,H only with even numbers inside
 *   the screen;
 * - map's choice (CropAuto): to the route at once, back 5 s after the
 *   guiding stops (not before), a switch held until 10 s after the last
 *   remake, flapping never switching;
 * - the fine-tune: zoom +1 the rect 0.9 times around the car for map_route
 *   (the car where it was in it), around the free map's car (1034,590) for
 *   map_free, around the centre otherwise; -1 1/0.9
 *   times; held to -5..5; shifts of 32 and 24 px held to -10..10; reset
 *   leaves the zoom; the rect held inside the screen with its shape (within
 *   0.3 %), every number even; zoom 0 and no shift: the preset as it is;
 *   kept in the state file and read back, values that do not read 0; a
 *   step that moves neither rect (full at zoom 0, map_free past -3, a
 *   shift past the screen's edge) not taken, nothing written, the first
 *   step back moving the picture; "0" and "reset" always taken;
 * - an earlier version's crop (dock_left, dock_right, full, no
 *   mirror_crop_rev) moved to map exactly once, logged; a crop chosen after
 *   that kept (full with mirror_crop_rev 2 too); one's own and the new
 *   presets never moved;
 * - a fine-tune of map or map_free kept before mirror_crop_rev 3 (the free
 *   map's earlier place) set back to 0 once, logged once, mirror_crop_rev 3
 *   written, its steps taken after it; with map_cards or full kept; a
 *   state file with only the fine-tune reset once, mirror_crop_rev written
 *   with any fine-tune so a later one is kept;
 * - the state file written and read back, keys not chosen following the
 *   configuration, values that do not read logged and the default, fps 5,
 *   10 or 15 only;
 * - the test never written, ending after its minutes, at a mode chosen, or
 *   with "0"; its minutes left rounded up;
 * - the crash marker: this boot's found and kept, another boot's removed,
 *   written once and removed once. */
#include <sys/stat.h>
#include <unistd.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "log.h"
#include "mirror_setting.h"

using namespace woc;

static int failures;

static void ok(const std::string &name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name.c_str());
    if (!cond) failures++;
}

static std::string slurp(const std::string &path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static bool exists(const std::string &path)
{
    return access(path.c_str(), F_OK) == 0;
}

/* Warnings logged since *seq that contain text. */
static int warnings(uint64_t *seq, const std::string &text)
{
    std::vector<std::string> lines;
    cld::log_lines_since(seq, &lines);
    int n = 0;
    for (const std::string &l : lines)
        if (l.find(text) != std::string::npos)
            n++;
    return n;
}

static std::string crop_text(const MirrorSetting &s, uint32_t w, uint32_t h, double *off = nullptr, bool route = false)
{
    SourceCrop c;
    if (s.crop_for(w, h, &c, off, route))
        return "refused";
    return source_crop_text(c);
}

static std::string rect_text(const ScreenRect &r)
{
    return screen_rect_text(r);
}

/* even, inside the 1920x720 screen, at least 16x16 */
static bool sound(const ScreenRect &r)
{
    return (r.x | r.y | r.w | r.h) % 2 == 0 && r.w >= 16 && r.h >= 16 && r.x + r.w <= 1920 && r.y + r.h <= 720;
}

/* the box x0..x1 x y0..y1 (screen pixels, both ends in it) wholly inside r */
static bool box_in(const ScreenRect &r, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    return x0 >= r.x && x1 < r.x + r.w && y0 >= r.y && y1 < r.y + r.h;
}

/* any pixel of the box x0..x1 x y0..y1 inside r */
static bool box_meets(const ScreenRect &r, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    return x1 >= r.x && x0 < r.x + r.w && y1 >= r.y && y0 < r.y + r.h;
}

/* how far r's shape is from w:h, in percent */
static double shape_off(const ScreenRect &r, double w, double h)
{
    return std::fabs((double)r.w / r.h / (w / h) - 1) * 100;
}

int main()
{
    char tmpl[] = "/tmp/woc-mirror-setting-XXXXXX";
    const std::string dir = mkdtemp(tmpl) ? tmpl : "/tmp";
    const std::string path = dir + "/mirror.state.conf";
    uint64_t seq = 0;
    std::vector<std::string> drop;
    cld::log_lines_since(&seq, &drop);

    /* the presets */
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("default: off, map, 10 frames a second, no fine-tune",
           s.mode() == MirrorMode::Off && s.crop() == "map" && s.fps() == 10 && !std::string(s.mode_name(0)).compare("off") &&
               s.zoom() == 0 && s.dx() == 0 && s.dy() == 0);
        ScreenRect r;
        ok("map_route 822,284,968,412", MirrorSetting::crop_rect("map_route", false, &r) && rect_text(r) == "822,284,968,412");
        ok("map_free 396,176,1280,544", MirrorSetting::crop_rect("map_free", true, &r) && rect_text(r) == "396,176,1280,544");
        ok("map_cards 158,12,1638,696", MirrorSetting::crop_rect("map_cards", false, &r) && rect_text(r) == "158,12,1638,696");
        bool all = true;
        for (const char *name : {"map_route", "map_free", "map_cards", "full", "dock_left", "dock_right"}) {
            all = all && MirrorSetting::crop_rect(name, false, &r) && sound(r);
            ok(std::string(name) + ": even, inside the screen", MirrorSetting::crop_rect(name, false, &r) && sound(r));
        }
        for (const char *name : {"map_route", "map_free", "map_cards"}) {
            MirrorSetting::crop_rect(name, false, &r);
            ok(std::string(name) + ": within 0.3 % of 678:288 (" + std::to_string(shape_off(r, 678, 288)) + " %)",
               shape_off(r, 678, 288) < 0.3);
        }
        ok("the car inside map_route, 54 % across and 72 % down",
           MirrorSetting::crop_rect("map_route", false, &r) && std::fabs((1348.0 - r.x) / r.w - 0.54) < 0.01 &&
               std::fabs((582.0 - r.y) / r.h - 0.72) < 0.01);
        ok("map: map_route while guiding, map_free otherwise",
           rect_text(s.rect(true)) == "822,284,968,412" && rect_text(s.rect(false)) == "396,176,1280,544" &&
               MirrorSetting::crop_rect("map", true, &r) && rect_text(r) == "822,284,968,412" &&
               MirrorSetting::crop_rect("map", false, &r) && rect_text(r) == "396,176,1280,544");
        ok("map's choice in words: route, free", std::string(s.crop_now(true)) == "route" && std::string(s.crop_now(false)) == "free");
        ok("... the snapshot's words", s.context(true) == "route 822,284,968,412" && s.context(false) == "free 396,176,1280,544");
        double off = 99;
        ok("map in 1280x480, guiding: 548,190,646,274, its shape the window's (no warning)",
           crop_text(s, 1280, 480, &off, true) == "1280x480:548,190,646,274" && std::fabs(off) < 1 &&
               warnings(&seq, "mirror: the crop") == 0);
        ok("map in 1280x480, not guiding: 264,118,854,362, no warning",
           crop_text(s, 1280, 480, &off, false) == "1280x480:264,118,854,362" && std::fabs(off) < 1 &&
               warnings(&seq, "mirror: the crop") == 0);
        ok("map_cards chosen: kept, no choice in words, its name for the snapshot",
           s.set_crop("map_cards") && s.crop() == "map_cards" && std::string(s.crop_now(true)).empty() &&
               s.context(true) == "map_cards 158,12,1638,696" && rect_text(s.rect(true)) == rect_text(s.rect(false)));
        ok("map_route and map_free chosen: as they are, guiding or not",
           s.set_crop("map_route") && rect_text(s.rect(false)) == "822,284,968,412" && s.set_crop("map_free") &&
               rect_text(s.rect(true)) == "396,176,1280,544" && std::string(s.crop_now(true)).empty());
    }

    /* map_free on Google's 3D view without a route (36.webp, 1920x720): the
     * car and its street name in, the logo, Search and the buttons out */
    {
        const ScreenRect free0(396, 176, 1280, 544);
        bool car_in = true, label_in = true, out = true;
        std::string seen;
        for (int z = 0; z <= 5; z++) {
            const ScreenRect f = MirrorSetting::fine_tune(free0, MirrorSetting::kFreeCarX, MirrorSetting::kFreeCarY, z, 0, 0);
            seen += (z ? " " : "") + rect_text(f);
            car_in = car_in && box_in(f, 991, 549, 1075, 633);
            if (z <= 1)
                label_in = label_in && box_in(f, 935, 651, 1130, 698);
            out = out && !box_meets(f, 159, 661, 392, 709) && !box_meets(f, 156, 12, 383, 119) && f.x + f.w <= 1800;
        }
        ok("the car (991..1075 x 549..633) inside map_free at zoom 0..+5 (" + seen + ")", car_in);
        ok("... its street name (935..1130 x 651..698) at zoom 0 and +1", label_in);
        ok("... Google's logo (159..392 x 661..709), the Search bubble (156..383 x 12..119) and the buttons (x >= 1800) "
           "outside at every zoom",
           out);
        ok("... the car 50 % across and 76 % down at zoom 0", std::fabs((1033.0 - free0.x) / free0.w - 0.5) < 0.01 &&
                                                                std::fabs((591.0 - free0.y) / free0.h - 0.76) < 0.01);
        ok("... the free map's car 1034,590", MirrorSetting::kFreeCarX == 1034 && MirrorSetting::kFreeCarY == 590);
    }

    /* the other crops */
    unlink(path.c_str());
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        double off = 99;
        ok("dock_left in 1280x480: 86,0,1088,480, stretched 3.9 % in Track's window",
           crop_text(s, 1280, 480, &off) == "1280x480:86,0,1088,480" && off > 3.8 && off < 3.9 &&
               warnings(&seq, "stretched across by 3.9 % in a 678x288 window") == 1);
        ok("dock_left in 1920x720: 128,0,1632,720", crop_text(s, 1920, 720) == "1920x720:128,0,1632,720");
        ok("dock_right", s.set_crop("dock_right") && crop_text(s, 1280, 480) == "1280x480:106,0,1088,480");
        ok("full", s.set_crop("full") && crop_text(s, 1280, 480, &off) == "1280x480:0,0,1280,480" && off < -11.6 &&
                       off > -11.8);
        ok("full: one warning of its shape", warnings(&seq, "squeezed across by 11.7 %") == 1);
        crop_text(s, 1280, 480);
        ok("... not again for the same stream", warnings(&seq, "squeezed") == 0);
        crop_text(s, 1600, 600);
        ok("... once for another stream size", warnings(&seq, "squeezed") == 1);
        ok("the snapshot's words: the preset's name", s.context(false) == "full 0,0,1920,720");
        ok("map again: no warning", s.set_crop("map") && crop_text(s, 1280, 480) == "1280x480:264,118,854,362" &&
                                         warnings(&seq, "mirror: the crop") == 0);
        ok("one's own X,Y,W,H, even, inside 1920x720", s.set_crop("200,40,1632,640") && s.crop() == "200,40,1632,640" &&
                                                           s.context(true) == "own 200,40,1632,640");
        SourceCrop c;
        ok("... scaled to the stream, even, inside it",
           !s.crop_for(1280, 480, &c) && (c.x | c.y | c.w | c.h) % 2 == 0 && c.x + c.w <= 1280 && c.y + c.h <= 480);
        ok("an odd number: refused, nothing changed", !s.set_crop("201,40,1632,640") && s.crop() == "200,40,1632,640");
        ok("past the screen: refused", !s.set_crop("400,0,1632,720") && !s.set_crop("0,8,1920,720"));
        ok("too small, too few numbers, signs, other words: refused",
           !s.set_crop("0,0,8,8") && !s.set_crop("0,0,1920") && !s.set_crop("0,-0,1920,720") && !s.set_crop("dock") &&
               !s.set_crop("") && !s.set_crop("0,0,1920,720,1") && !s.set_crop("map_") && !s.set_crop("Map"));
        ok("a stream too small for the rect: refused, no crop", s.set_crop("0,0,16,16") && crop_text(s, 1280, 480) == "refused");
        s.set_crop("dock_left");
    }

    /* map's choice (CropAuto), by the clock it is given */
    {
        CropAuto a;
        ok("at first: the free map", !a.route() && !a.tick(false, 1000, -1) && !a.route());
        ok("guiding: the route's part at once", a.tick(true, 2000, -1) && a.route());
        ok("... no switch while it guides", !a.tick(true, 3000, 2000) && a.route());
        ok("the guiding stops at 20 s: still the route's at 24.999 s",
           !a.tick(false, 20000, 2000) && !a.tick(false, 24999, 2000) && a.route());
        ok("... the free map's at 25 s (5 s after)", a.tick(false, 25000, 2000) && !a.route());
        /* the remake for it at 25 s */
        ok("guiding again 3 s after that remake: held (10 s between remakes)", !a.tick(true, 28000, 25000) && !a.route());
        ok("... still at 34.999 s", !a.tick(true, 34999, 25000) && !a.route());
        ok("... the route's at 35 s", a.tick(true, 35000, 25000) && a.route());
        /* flapping: the guiding off and on within 5 s, again and again */
        bool switched = false;
        for (int64_t t = 36000; t <= 120000; t += 2000)
            switched = a.tick((t / 2000) % 2 == 0, t, 35000) || switched;
        ok("the guiding off and on every 2 s for 84 s: never back to the free map", !switched && a.route());
        ok("off for good: free 5 s later (the last remake long before)",
           !a.tick(false, 121000, 35000) && !a.tick(false, 125999, 35000) && a.tick(false, 126000, 35000) && !a.route());
        CropAuto b;
        ok("the guiding off within 10 s of a remake: free only 10 s after it",
           b.tick(true, 0, -1) && !b.tick(false, 1000, 0) && !b.tick(false, 9999, 0) && b.route() &&
               b.tick(false, 10000, 0) && !b.route());
        CropAuto c;
        ok("no producer (no remake to space): both ways at the times alone",
           c.tick(true, 0, -1) && c.route() && !c.tick(false, 100, -1) && c.tick(false, 5100, -1) && !c.route() &&
               c.tick(true, 5200, -1) && c.route());
        ok("the times: 5 s, 10 s", CropAuto::kFreeAfterMs == 5000 && CropAuto::kGapMs == 10000);
    }

    /* the fine-tune */
    unlink(path.c_str());
    {
        MirrorSetting s("off", "map", 10, path, 15);
        const ScreenRect route0 = s.rect(true), free0 = s.rect(false);
        ok("zoom +1", s.set_zoom("+1") && s.zoom() == 1);
        const ScreenRect r1 = s.rect(true), f1 = s.rect(false);
        ok("... the route's part 0.9 times as large (" + rect_text(r1) + "), even, inside, its shape kept",
           sound(r1) && std::fabs((double)r1.w / route0.w - 0.9) < 0.01 && std::fabs((double)r1.h / route0.h - 0.9) < 0.01 &&
               shape_off(r1, route0.w, route0.h) < 0.3);
        ok("... around the car: where it was in it, within 2 px",
           std::fabs(1348 - (r1.x + (1348.0 - route0.x) / route0.w * r1.w)) <= 2 &&
               std::fabs(582 - (r1.y + (582.0 - route0.y) / route0.h * r1.h)) <= 2);
        ok("... the free map's around its car 1034,590, within 2 px (" + rect_text(f1) + ")",
           sound(f1) && rect_text(f1) == "462,218,1148,488" && std::fabs((double)f1.w / free0.w - 0.9) < 0.01 &&
               std::fabs(1034 - (f1.x + (1034.0 - free0.x) / free0.w * f1.w)) <= 2 &&
               std::fabs(590 - (f1.y + (590.0 - free0.y) / free0.h * f1.h)) <= 2 && shape_off(f1, free0.w, free0.h) < 0.3);
        ok("... map_free chosen: around its car too", s.set_crop("map_free") && rect_text(s.rect(true)) == rect_text(f1));
        ok("... map_cards chosen: around its centre", s.set_crop("map_cards") &&
                                                         std::fabs(s.rect(true).x + s.rect(true).w / 2.0 - (158 + 1638 / 2.0)) <= 2 &&
                                                         std::fabs(s.rect(true).y + s.rect(true).h / 2.0 - (12 + 696 / 2.0)) <= 2);
        ok("... map_route chosen: around the car too", s.set_crop("map_route") && rect_text(s.rect(false)) == rect_text(r1));
        s.set_crop("map");
        ok("zoom -1 twice: 1/0.9 times as large", s.set_zoom("-1") && s.set_zoom("-1") && s.zoom() == -1 &&
                                                       std::fabs((double)s.rect(false).w / free0.w - 1 / 0.9) < 0.01 &&
                                                       sound(s.rect(false)) && sound(s.rect(true)));
        for (int i = 0; i < 9; i++)
            s.set_zoom("-1");
        const ScreenRect fmax = s.rect(false), rmax = s.rect(true);
        ok("zoom held at -5, the rect held inside the screen with its shape (" + rect_text(fmax) + ", " + rect_text(rmax) + ")",
           s.zoom() == -5 && sound(fmax) && sound(rmax) && shape_off(fmax, 1280, 544) < 0.3 &&
               shape_off(rmax, 968, 412) < 0.3 && fmax.w <= 1920 && fmax.h <= 720);
        for (int i = 0; i < 12; i++)
            s.set_zoom("+1");
        const ScreenRect fmin = s.rect(false);
        ok("zoom held at +5: 0.59 times (" + rect_text(fmin) + ")",
           s.zoom() == 5 && sound(fmin) && std::fabs((double)fmin.w / free0.w - 0.59049) < 0.01 &&
               shape_off(fmin, 1280, 544) < 0.3);
        ok("zoom: other values refused", !s.set_zoom("+2") && !s.set_zoom("") && !s.set_zoom("up") && !s.set_zoom("1.5") &&
                                             s.zoom() == 5);
        ok("zoom 0: the presets as they are", s.set_zoom("0") && s.zoom() == 0 && s.rect(true) == route0 &&
                                                  s.rect(false) == free0);
        ok("shift up: dy -1, the part copied 24 px higher",
           s.set_shift("up") && s.dy() == -1 && s.dx() == 0 && s.rect(false).y == free0.y - 24 &&
               s.rect(false).x == free0.x && s.rect(false).w == free0.w && s.rect(false).h == free0.h);
        ok("shift right twice: dx +2, 64 px to the right", s.set_shift("right") && s.set_shift("right") && s.dx() == 2 &&
                                                               s.rect(false).x == free0.x + 64);
        ok("shift left and down (dy 1: the free map's at the bottom already, the route's 24 px lower)",
           s.set_shift("left") && s.set_shift("down") && s.set_shift("down") && s.dx() == 1 && s.dy() == 1 &&
               s.rect(false).x == free0.x + 32 && s.rect(false).y == free0.y && s.rect(true).y == route0.y + 24);
        for (int i = 0; i < 15; i++)
            s.set_shift("down");
        ok("shifts down held where both rects meet the bottom (dy 1: the free map's at 0, the route's since 1) (" +
               rect_text(s.rect(false)) + ")",
           s.dy() == 1 && sound(s.rect(false)) && s.rect(false).y + s.rect(false).h == 720 && s.rect(false).h == free0.h &&
               s.rect(true).y + s.rect(true).h == 720);
        for (int i = 0; i < 25; i++)
            s.set_shift("left");
        ok("... -10, at the left edge", s.dx() == -10 && s.rect(false).x == 76 && sound(s.rect(false)));
        ok("shift: other values refused", !s.set_shift("") && !s.set_shift("Up") && !s.set_shift("0") && s.dx() == -10);
        s.set_zoom("+1");
        ok("reset: no shift, the zoom kept", s.set_shift("reset") && s.dx() == 0 && s.dy() == 0 && s.zoom() == 1 &&
                                                 s.rect(true) == r1);
        ok("kept in the state file",
           slurp(path) == "mirror_crop = map\nmirror_crop_rev = 3\nmirror_zoom = 1\nmirror_dx = 0\nmirror_dy = 0\n");
        s.set_shift("up");
        s.set_crop("full");
        ok("full: the fine-tune too, held inside the screen (" + rect_text(s.rect(false)) + ")",
           sound(s.rect(false)) && s.rect(false).w == 1728 && s.rect(false).h == 648 && s.rect(false).y == 12);
        s.set_zoom("0");
        ok("... zoom 0: the whole screen, a shift held to it", rect_text(s.rect(false)) == "0,0,1920,720");
        ok("ScreenRect fine-tuned alone: base as it is with nothing",
           MirrorSetting::fine_tune(route0, MirrorSetting::kCarX, MirrorSetting::kCarY, 0, 0, 0) == route0 &&
               rect_text(MirrorSetting::fine_tune(ScreenRect(0, 0, 1920, 720), 960, 360, -3, 4, -4)) == "0,0,1920,720");
    }
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("after a restart: the fine-tune read back", s.zoom() == 0 && s.dx() == 0 && s.dy() == -1 && s.crop() == "full");
    }

    /* a step that moves nothing: not taken */
    unlink(path.c_str());
    {
        MirrorSetting s("off", "full", 10, path, 15);
        bool held = false;
        const char *ways[] = {"up", "down", "left", "right"};
        bool all = s.set_zoom("-1", &held) && held;
        for (const char *w : ways) {
            held = false;
            all = s.set_shift(w, &held) && held && all;
        }
        ok("full at zoom 0: smaller and every shift not taken (held), nothing changed, nothing written",
           all && s.zoom() == 0 && s.dx() == 0 && s.dy() == 0 && !exists(path) && rect_text(s.rect(false)) == "0,0,1920,720");
        ok("... larger taken (held false)", s.set_zoom("+1", &held) && !held && s.zoom() == 1 &&
                                                rect_text(s.rect(false)) == "96,36,1728,648");
        ok("... then smaller taken: the whole screen again", s.set_zoom("-1", &held) && !held && s.zoom() == 0 &&
                                                                 rect_text(s.rect(false)) == "0,0,1920,720");
        for (int i = 0; i < 5; i++)
            s.set_zoom("-1");
        ok("... five times smaller after it: still 0", s.zoom() == 0);
        const std::string written = slurp(path);
        ok("... reset and 0 taken though nothing moves (not held)",
           s.set_shift("reset", &held) && !held && s.set_zoom("0", &held) && !held && slurp(path) == written);
        ok("... larger once: the first step moves it at once", s.set_zoom("+1") && s.zoom() == 1 &&
                                                                    rect_text(s.rect(false)) == "96,36,1728,648");
        for (int i = 0; i < 6; i++)
            s.set_shift("up");
        ok("... up from zoom 1: held at the top after 2 (36 px: 24, then 12)", s.dy() == -2 && s.rect(false).y == 0);
        ok("... the first step down moves it", s.set_shift("down", &held) && !held && s.dy() == -1 && s.rect(false).y == 12);
    }
    unlink(path.c_str());
    {
        MirrorSetting s("off", "map_free", 10, path, 15);
        std::vector<std::string> seen;
        for (int i = 0; i < 5; i++) {
            s.set_zoom("-1");
            seen.push_back(rect_text(s.rect(false)));
        }
        ok("map_free smaller: held at -3, where it fills the screen's height (" + seen.back() + ")",
           s.zoom() == -3 && seen[2] == "190,0,1694,720" && seen[3] == seen[2] && seen[4] == seen[2]);
        bool held = true;
        ok("... the first step larger moves it", s.set_zoom("+1", &held) && !held && s.zoom() == -2 &&
                                                     rect_text(s.rect(false)) != "190,0,1694,720");
        ok("... the state file says -2", slurp(path).find("mirror_zoom = -2\n") != std::string::npos);
        s.set_zoom("0");
        for (int i = 0; i < 10; i++)
            s.set_shift("up");
        ok("map_free up: held at -8 (y 0; 176 px over 24 px steps)", s.dy() == -8 && s.rect(false).y == 0);
        ok("... the first step down moves it", s.set_shift("down") && s.dy() == -7 && s.rect(false).y == 8);
    }
    unlink(path.c_str());
    {
        MirrorSetting s("off", "map", 10, path, 15);
        bool held = true;
        ok("map: a step that moves only one of its rects taken (dy 1: the route's at the bottom, the free map's there "
           "already)",
           s.set_shift("down", &held) && !held && s.dy() == 1 && s.rect(true).y + s.rect(true).h == 720 &&
               s.rect(false).y == 176);
        ok("... the step that moves neither not taken", s.set_shift("down", &held) && held && s.dy() == 1 &&
                                                            s.set_shift("down") && s.dy() == 1);
        ok("moves(): the same numbers move nothing; another zoom does",
           !s.moves(s.zoom(), s.dx(), s.dy()) && s.moves(1, s.dx(), s.dy()));
    }
    std::ofstream(path) << "mirror_zoom = 9\nmirror_dx = -11\nmirror_dy = x\n";
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("fine-tune values that do not read: 0, each logged", s.zoom() == 0 && s.dx() == 0 && s.dy() == 0 &&
                                                                    warnings(&seq, "must be a whole number") == 3);
    }
    std::ofstream(path) << "mirror_crop_rev = 3\nmirror_zoom = -5\nmirror_dx = 10\nmirror_dy = -10\n";
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("... the limits read", s.zoom() == -5 && s.dx() == 10 && s.dy() == -10 && sound(s.rect(true)));
    }

    /* an earlier version's crop: map, once */
    for (const char *was : {"full", "dock_left", "dock_right"}) {
        std::ofstream(path) << "mirror = carplay\nmirror_crop = " << was << "\nmirror_fps = 5\n";
        {
            MirrorSetting s("off", "dock_right", 10, path, 15);
            ok(std::string("a state file with ") + was + " and no mirror_crop_rev: map, written with rev 3, logged",
               s.crop() == "map" && s.mode() == MirrorMode::CarPlay && s.fps() == 5 &&
                   slurp(path) == "mirror = carplay\nmirror_crop = map\nmirror_crop_rev = 3\nmirror_fps = 5\n" &&
                   warnings(&seq, std::string("the crop ") + was + " of an earlier version is map now") == 1);
        }
        {
            MirrorSetting s("off", "dock_right", 10, path, 15);
            ok("... once: not again at the next start", s.crop() == "map" && warnings(&seq, "of an earlier version") == 0);
            ok(std::string("... ") + was + " chosen after it: kept", s.set_crop(was) &&
                                                                     slurp(path).find("mirror_crop_rev = 3\n") != std::string::npos);
        }
        {
            MirrorSetting s("off", "map", 10, path, 15);
            ok(std::string("... and kept at the next start: ") + was, s.crop() == was && warnings(&seq, "of an earlier version") == 0);
        }
    }
    for (const char *kept : {"200,40,1632,640", "map_cards", "map_free"}) {
        std::ofstream(path) << "mirror_crop = " << kept << "\n";
        MirrorSetting s("off", "map", 10, path, 15);
        ok(std::string("a state file with ") + kept + " and no mirror_crop_rev: kept, not moved",
           s.crop() == kept && warnings(&seq, "of an earlier version") == 0 && slurp(path) == std::string("mirror_crop = ") + kept + "\n");
    }
    std::ofstream(path) << "mirror = carplay\n";
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("no crop in the state file: the configuration's, not moved (the shipped one is map)",
           s.crop() == "dock_left" && warnings(&seq, "of an earlier version") == 0 && slurp(path) == "mirror = carplay\n");
    }
    unlink(path.c_str());

    /* a fine-tune of the free map's earlier place (before mirror_crop_rev 3): 0, once */
    const std::string reset_line = "the free map's part is 396,176,1280,544 now (Google's 3D view; was 396,88,1280,544)";
    std::ofstream(path) << "mirror = carplay\nmirror_crop = map\nmirror_crop_rev = 2\nmirror_dy = 4\n";
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("map, rev 2, dy 4: the fine-tune 0, rev 3 written, logged once",
           s.crop() == "map" && s.zoom() == 0 && s.dx() == 0 && s.dy() == 0 && s.mode() == MirrorMode::CarPlay &&
               slurp(path) == "mirror = carplay\nmirror_crop = map\nmirror_crop_rev = 3\nmirror_zoom = 0\nmirror_dx = 0\n"
                              "mirror_dy = 0\n" &&
               warnings(&seq, reset_line + ": zoom 0, shift 0,4 set back to 0, once: mirror_crop_rev 3 written") == 1 &&
               rect_text(s.rect(false)) == "396,176,1280,544");
        bool held = true;
        ok("... up (the app's Higher) taken after it: 24 px higher", s.set_shift("up", &held) && !held && s.dy() == -1 &&
                                                            rect_text(s.rect(false)) == "396,152,1280,544");
    }
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("... a second start: nothing logged, the step after it kept", s.dy() == -1 && warnings(&seq, "mirror: ") == 0 &&
                                                                              slurp(path).find("mirror_crop_rev = 3\n") != std::string::npos);
    }
    std::ofstream(path) << "mirror_crop = map_free\nmirror_crop_rev = 2\nmirror_zoom = -1\nmirror_dx = 2\n";
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("map_free, rev 2, zoom -1, dx 2: 0 too, logged",
           s.crop() == "map_free" && s.zoom() == 0 && s.dx() == 0 && s.dy() == 0 &&
               warnings(&seq, reset_line + ": zoom -1, shift 2,0 set back to 0") == 1 &&
               slurp(path) == "mirror_crop = map_free\nmirror_crop_rev = 3\nmirror_zoom = 0\nmirror_dx = 0\nmirror_dy = 0\n");
    }
    for (const char *kept : {"full", "map_cards", "map_route"}) {
        const std::string text = std::string("mirror_crop = ") + kept + "\nmirror_crop_rev = 2\nmirror_zoom = 1\n";
        std::ofstream(path) << text;
        MirrorSetting s("off", "map", 10, path, 15);
        ok(std::string(kept) + ", rev 2, zoom 1: kept, the crop and the fine-tune, nothing written or logged",
           s.crop() == kept && s.zoom() == 1 && slurp(path) == text && warnings(&seq, "mirror: ") == 0);
    }
    std::ofstream(path) << "mirror_crop = map\nmirror_crop_rev = 3\nmirror_dy = 4\n";
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("map, rev 3, dy 4: kept (chosen for this place)", s.dy() == 4 && warnings(&seq, "mirror: ") == 0);
    }
    std::ofstream(path) << "mirror_crop = map\nmirror_crop_rev = 2\n";
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("map, rev 2, no fine-tune: nothing to set back, nothing written or logged",
           slurp(path) == "mirror_crop = map\nmirror_crop_rev = 2\n" && warnings(&seq, "mirror: ") == 0);
    }
    std::ofstream(path) << "mirror_zoom = 1\n";
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("only mirror_zoom = 1 (the configuration's map): 0, rev 3 written with it, logged",
           s.crop() == "map" && s.zoom() == 0 &&
               slurp(path) == "mirror_crop_rev = 3\nmirror_zoom = 0\nmirror_dx = 0\nmirror_dy = 0\n" &&
               warnings(&seq, reset_line + ": zoom 1, shift 0,0") == 1);
        ok("... a zoom chosen after it: written with rev 3", s.set_zoom("+1") && s.zoom() == 1 &&
                                                                  slurp(path) == "mirror_crop_rev = 3\nmirror_zoom = 1\nmirror_dx = 0\n"
                                                                                 "mirror_dy = 0\n");
    }
    {
        MirrorSetting s("off", "map", 10, path, 15);
        ok("... kept at the next start, nothing logged", s.zoom() == 1 && warnings(&seq, "mirror: ") == 0);
    }
    std::ofstream(path) << "mirror_dx = -2\n";
    {
        MirrorSetting s("off", "map_cards", 10, path, 15);
        ok("only mirror_dx with the configuration's map_cards: kept", s.dx() == -2 && warnings(&seq, "mirror: ") == 0 &&
                                                                          slurp(path) == "mirror_dx = -2\n");
    }
    unlink(path.c_str());

    /* the state file */
    unlink(path.c_str());
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("nothing saved yet: no file", !exists(path));
        ok("carplay chosen: saved", s.set_mode("carplay") && s.mode() == MirrorMode::CarPlay &&
                                        slurp(path) == "mirror = carplay\n");
        ok("fps 15 chosen: saved with the mode", s.set_fps("15") && s.fps() == 15 &&
                                                     slurp(path) == "mirror = carplay\nmirror_fps = 15\n");
        ok("fps only 5, 10 or 15", !s.set_fps("12") && !s.set_fps("") && !s.set_fps("10 ") && s.fps() == 15 &&
                                       s.set_fps("5") && s.fps() == 5);
        ok("a mode other than off or carplay: refused", !s.set_mode("always") && !s.set_mode("test") &&
                                                            s.mode() == MirrorMode::CarPlay);
        ok("crop chosen: saved, with this version's mark", s.set_crop("dock_right") &&
                                     slurp(path) == "mirror = carplay\nmirror_crop = dock_right\nmirror_crop_rev = 3\nmirror_fps = 5\n");
    }
    {
        MirrorSetting s("off", "full", 10, path, 15);
        ok("after a restart: the choices over the configuration",
           s.mode() == MirrorMode::CarPlay && s.crop() == "dock_right" && s.fps() == 5);
    }
    std::ofstream(path) << "mirror_fps = 15\n";
    {
        MirrorSetting s("carplay", "dock_right", 10, path, 15);
        ok("keys not chosen follow the configuration", s.mode() == MirrorMode::CarPlay && s.crop() == "dock_right" &&
                                                           s.fps() == 15);
    }
    std::ofstream(path) << "mirror = always\nmirror_crop = 1,2,3\nmirror_fps = 12\n";
    {
        MirrorSetting s("carplay", "dock_right", 15, path, 15);
        ok("saved values that do not read: off, map, 10",
           s.mode() == MirrorMode::Off && s.crop() == "map" && s.fps() == 10);
        ok("... each logged", warnings(&seq, path + ": mirror") == 3);
    }
    unlink(path.c_str());
    {
        MirrorSetting s("sometimes", "left", 7, path, 15);
        ok("configuration values that do not read: off, map, 10, logged",
           s.mode() == MirrorMode::Off && s.crop() == "map" && s.fps() == 10 && warnings(&seq, "settings: mirror") == 3);
    }
    {
        std::ofstream(path) << "mirror = carplay\n";
        chmod(path.c_str(), 0);
        if (access(path.c_str(), R_OK) != 0) {   /* root reads it anyway */
            MirrorSetting s("carplay", "dock_left", 10, path, 15);
            ok("a state file that cannot be read: off", s.mode() == MirrorMode::Off);
        }
        chmod(path.c_str(), 0644);
        unlink(path.c_str());
    }
    {
        const std::string none = dir + "/no-such-dir/mirror.state.conf";
        MirrorSetting s("off", "dock_left", 10, none, 15);
        ok("a state file that cannot be written: the choice in effect all the same",
           s.set_mode("carplay") && s.mode() == MirrorMode::CarPlay && warnings(&seq, "cannot write") == 1);
    }

    /* the test */
    unlink(path.c_str());
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("no test: the mode", !s.testing(0) && s.mode_now(0) == MirrorMode::Off && s.test_left_min(0) == 0);
        ok("a test of 15 minutes", s.set_test("15", 1000) && s.testing(1000) && s.mode_now(1000) == MirrorMode::Test &&
                                       !std::string(s.mode_name(1000)).compare("test") && s.test_left_min(1000) == 15);
        ok("... never written", !exists(path));
        ok("... 14 minutes and a second left: 15", s.test_left_min(1000 + 59000) == 15);
        ok("... 14 minutes left: 14", s.test_left_min(1000 + 60000) == 14);
        ok("... the last second: 1", s.test_left_min(1000 + 15 * 60000 - 1) == 1 && s.testing(1000 + 15 * 60000 - 1));
        ok("... over after 15 minutes: the mode again", !s.testing(1000 + 15 * 60000) &&
                                                            s.mode_now(1000 + 15 * 60000) == MirrorMode::Off &&
                                                            s.test_left_min(1000 + 15 * 60000) == 0);
        ok("\"0\" ends it", s.set_test("15", 0) && s.set_test("0", 1000) && !s.testing(1000));
        ok("other values refused", !s.set_test("", 0) && !s.set_test("x", 0) && !s.set_test("61", 0) &&
                                       !s.set_test("-1", 0) && !s.set_test("150", 0) && !s.testing(0));
        ok("more minutes than mirror_test_min: mirror_test_min", s.set_test("60", 0) && s.test_left_min(0) == 15);
        ok("a mode chosen ends it", s.set_mode("carplay") && !s.testing(1) && s.mode_now(1) == MirrorMode::CarPlay);
        s.set_test("15", 0);
        ok("the file holds the mode, not the test", slurp(path) == "mirror = carplay\n");
    }
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("after a restart: no test", !s.testing(0) && s.mode_now(0) == MirrorMode::CarPlay);
    }
    {
        MirrorSetting s("off", "dock_left", 10, path, 5);
        ok("mirror_test_min 5: a test of 5 minutes", s.set_test("15", 0) && s.test_left_min(0) == 5);
    }

    /* the crash marker */
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        const std::string marker = dir + "/mirror.running";
        ok("the marker beside the state file", s.marker_path() == marker);
        unlink(marker.c_str());
        ok("no marker: no crash", !s.crashed_this_boot("boot-a"));
        s.mark_running("boot-a");
        ok("the grabber starts: the marker with the boot's id", slurp(marker) == "boot-a\n");
        unlink(marker.c_str());
        s.mark_running("boot-a");
        ok("... written once until cleared", !exists(marker));
        s.clear_running();
        s.mark_running("boot-a");
        ok("cleared, then written again", slurp(marker) == "boot-a\n");
        s.clear_running();
        ok("the grabber stops: removed", !exists(marker));
        s.mark_running("boot-a");
    }
    {
        /* the render died with the marker there */
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("this boot's marker: crashed", s.crashed_this_boot("boot-a"));
        ok("... and kept", exists(s.marker_path()));
    }
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("... still a crash at the next start in the same boot", s.crashed_this_boot("boot-a"));
        s.clear_running();
        ok("a mode chosen again: removed", !exists(s.marker_path()));
        ok("... no crash after it", !MirrorSetting("off", "dock_left", 10, path, 15).crashed_this_boot("boot-a"));
    }
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        s.mark_running("boot-a");
    }
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("another boot's marker: no crash", !s.crashed_this_boot("boot-b"));
        ok("... and removed", !exists(s.marker_path()));
        s.mark_running("boot-b");
    }
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("the boot's id not known: a marker counts as this boot's", s.crashed_this_boot(""));
        s.clear_running();
    }
    {
        std::ofstream(dir + "/boot_id") << "0f5e3c2a-1b2c-4d5e-8f90-123456789abc\n";
        ok("the boot's id read, trimmed", MirrorSetting::read_boot_id(dir + "/boot_id") == "0f5e3c2a-1b2c-4d5e-8f90-123456789abc");
        ok("... none: empty", MirrorSetting::read_boot_id(dir + "/no-boot-id").empty());
        unlink((dir + "/boot_id").c_str());
    }

    unlink(path.c_str());
    rmdir(dir.c_str());
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
