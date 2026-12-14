// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* Host test of the copy's settings (mirror_setting.h):
 * - the crops: dock_left in a 1280x480 stream is 1280x480:86,0,1088,480
 *   and 128,0,1632,720 in a 1920x720 one; dock_right 106,0,1088,480; full
 *   warned of once for its shape (-15 %); one's own X,Y,W,H only with even
 *   numbers inside the screen;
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

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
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

static std::string crop_text(const MirrorSetting &s, uint32_t w, uint32_t h, double *off = nullptr)
{
    SourceCrop c;
    if (s.crop_for(w, h, &c, off))
        return "refused";
    return source_crop_text(c);
}

int main()
{
    char tmpl[] = "/tmp/woc-mirror-setting-XXXXXX";
    const std::string dir = mkdtemp(tmpl) ? tmpl : "/tmp";
    const std::string path = dir + "/mirror.state.conf";
    uint64_t seq = 0;
    std::vector<std::string> drop;
    cld::log_lines_since(&seq, &drop);

    /* the crops */
    {
        MirrorSetting s("off", "dock_left", 10, path, 15);
        ok("default: off, dock_left, 10 frames a second", s.mode() == MirrorMode::Off && s.crop() == "dock_left" &&
                                                             s.fps() == 10 && !std::string(s.mode_name(0)).compare("off"));
        double off = 99;
        ok("dock_left in 1280x480: 86,0,1088,480, the map's shape",
           crop_text(s, 1280, 480, &off) == "1280x480:86,0,1088,480" && off == 0);
        ok("dock_left in 1920x720: 128,0,1632,720", crop_text(s, 1920, 720) == "1920x720:128,0,1632,720");
        ok("dock_right", s.set_crop("dock_right") && crop_text(s, 1280, 480) == "1280x480:106,0,1088,480");
        ok("full", s.set_crop("full") && crop_text(s, 1280, 480, &off) == "1280x480:0,0,1280,480" && off < -14.9 &&
                       off > -15.1);
        ok("full: one warning of its shape", warnings(&seq, "squeezed across by 15.0 %") == 1);
        crop_text(s, 1280, 480);
        ok("... not again for the same stream", warnings(&seq, "squeezed") == 0);
        crop_text(s, 1600, 600);
        ok("... once for another stream size", warnings(&seq, "squeezed") == 1);
        ok("dock_left again: no warning", s.set_crop("dock_left") && crop_text(s, 1280, 480) == "1280x480:86,0,1088,480" &&
                                              warnings(&seq, "mirror: the crop") == 0);
        ok("one's own X,Y,W,H, even, inside 1920x720", s.set_crop("200,40,1632,640") && s.crop() == "200,40,1632,640");
        SourceCrop c;
        ok("... scaled to the stream, even, inside it",
           !s.crop_for(1280, 480, &c) && (c.x | c.y | c.w | c.h) % 2 == 0 && c.x + c.w <= 1280 && c.y + c.h <= 480);
        ok("an odd number: refused, nothing changed", !s.set_crop("201,40,1632,640") && s.crop() == "200,40,1632,640");
        ok("past the screen: refused", !s.set_crop("400,0,1632,720") && !s.set_crop("0,8,1920,720"));
        ok("too small, too few numbers, signs, other words: refused",
           !s.set_crop("0,0,8,8") && !s.set_crop("0,0,1920") && !s.set_crop("0,-0,1920,720") && !s.set_crop("dock") &&
               !s.set_crop("") && !s.set_crop("0,0,1920,720,1"));
        ok("a stream too small for the rect: refused, no crop", s.set_crop("0,0,16,16") && crop_text(s, 1280, 480) == "refused");
        s.set_crop("dock_left");
    }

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
        ok("crop chosen: saved", s.set_crop("dock_right") &&
                                     slurp(path) == "mirror = carplay\nmirror_crop = dock_right\nmirror_fps = 5\n");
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
        ok("saved values that do not read: off, dock_left, 10",
           s.mode() == MirrorMode::Off && s.crop() == "dock_left" && s.fps() == 10);
        ok("... each logged", warnings(&seq, path + ": mirror") == 3);
    }
    unlink(path.c_str());
    {
        MirrorSetting s("sometimes", "left", 7, path, 15);
        ok("configuration values that do not read: off, dock_left, 10, logged",
           s.mode() == MirrorMode::Off && s.crop() == "dock_left" && s.fps() == 10 && warnings(&seq, "settings: mirror") == 3);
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
