// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* Host test of the copy's gate (mirror_gate.h), a table of its states:
 * - mode off: neither the grabber nor pictures wanted, state off;
 * - carplay with another screen or one not known: waiting (other, unknown);
 *   the map not in a theme's window: waiting (not_hosted); the cluster's
 *   map off: waiting (cluster_off);
 * - opening: the grabber wanted at once; active only with a picture shown
 *   taken at least settle_ms after it opened (999 ms is too soon), and only
 *   while the grabber runs;
 * - closing: inactive in the same tick, the grabber wanted for hold_ms
 *   while it runs; opening again within the hold: no new start needed;
 *   never held with the mode off;
 * - a still screen with the grabber alive for 30 s: stays active;
 * - a black picture: inactive (waiting, blank); the grabber backing off or
 *   failed: retrying or failed with its why;
 * - a test skips the screen but not not_hosted; held after a crash: failed
 *   (crash) until it is released, whatever the mode;
 * - the names of the status words. */
#include <cstdio>
#include <cstring>
#include <string>

#include "mirror_gate.h"

using namespace woc;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

/* Everything for the copy to show, but the picture. */
static MirrorGate::Input open_input()
{
    MirrorGate::Input in;
    in.mode = MirrorMode::CarPlay;
    in.screen = MirrorScreen::CarPlay;
    in.cluster_on = true;
    in.hosted_shown = true;
    in.grab = GrabState::Idle;
    return in;
}

static bool is(const MirrorGate &g, MirrorState s, MirrorWhy w)
{
    return g.state() == s && g.why() == w;
}

int main()
{
    {
        MirrorGate g;
        MirrorGate::Input in = open_input();
        in.mode = MirrorMode::Off;
        g.tick(in, 0);
        ok("off: no grabber, no pictures, not active, state off",
           !g.want_grabber() && !g.want_pictures() && !g.active() && is(g, MirrorState::Off, MirrorWhy::None));
    }
    {
        MirrorGate g;
        MirrorGate::Input in = open_input();
        in.screen = MirrorScreen::Other;
        g.tick(in, 0);
        ok("carplay, another screen: waiting (other), no grabber",
           is(g, MirrorState::Waiting, MirrorWhy::Other) && !g.want_grabber() && !g.want_pictures());
        in.screen = MirrorScreen::Unknown;
        g.tick(in, 100);
        ok("carplay, the screen not known: waiting (unknown), never copied blind",
           is(g, MirrorState::Waiting, MirrorWhy::Unknown) && !g.want_grabber() && !g.needed());
        in.screen = MirrorScreen::CarPlay;
        in.hosted_shown = false;
        g.tick(in, 200);
        ok("no theme window: waiting (not_hosted)", is(g, MirrorState::Waiting, MirrorWhy::NotHosted) && !g.want_grabber());
        in.cluster_on = false;
        g.tick(in, 300);
        ok("the cluster's map off: waiting (cluster_off)", is(g, MirrorState::Waiting, MirrorWhy::ClusterOff) && !g.want_grabber());
    }
    {
        MirrorGate g;
        MirrorGate::Input in = open_input();
        ok("opening: the grabber wanted at once, pictures too", g.tick(in, 10000) == 0 && g.want_grabber() &&
                                                                     g.want_pictures() && g.opened_ms() == 10000 &&
                                                                     is(g, MirrorState::Starting, MirrorWhy::None));
        in.grab = GrabState::Starting;
        g.tick(in, 10100);
        ok("the grabber starting: starting", is(g, MirrorState::Starting, MirrorWhy::None) && !g.active());
        in.grab = GrabState::Running;
        in.picture = Picture::Shown;
        in.taken_ms = 10999;
        g.tick(in, 10999);
        ok("a picture 999 ms after opening: not yet", !g.active() && is(g, MirrorState::Starting, MirrorWhy::None));
        in.picture = Picture::None;
        in.taken_ms = 11000;
        g.tick(in, 11000);
        ok("a picture not shown yet (none): not active", !g.active());
        in.picture = Picture::Shown;
        ok("a picture shown 1000 ms after: active, showing", g.tick(in, 11000) == 1 && g.active() &&
                                                                 is(g, MirrorState::Showing, MirrorWhy::None));
        in.grab = GrabState::Starting;
        ok("the grabber not running (starting): not active", g.tick(in, 11100) == -1 && !g.active());
        in.grab = GrabState::Running;
        ok("running again: active", g.tick(in, 11200) == 1);

        /* a still screen: no picture taken for 30 s, the grabber alive */
        g.tick(in, 41200);
        ok("a still screen for 30 s, the grabber running: still active", g.active() && g.want_grabber());

        /* closing */
        in.screen = MirrorScreen::Other;
        ok("closing: inactive in the same tick", g.tick(in, 50000) == -1 && !g.active() && g.off_why() == MirrorWhy::Other);
        ok("... the grabber still wanted (hold), no pictures", g.want_grabber() && !g.want_pictures() &&
                                                                is(g, MirrorState::Waiting, MirrorWhy::Other));
        g.tick(in, 59999);
        ok("... for just under 10 s", g.want_grabber());
        g.tick(in, 60000);
        ok("... not after 10 s", !g.want_grabber());

        /* opening again within the hold: the same grabber, a new settle */
        MirrorGate h;
        in.screen = MirrorScreen::CarPlay;
        in.taken_ms = 100;
        h.tick(in, 0);
        in.taken_ms = 1000;
        h.tick(in, 1000);
        ok("(another gate active)", h.active());
        in.screen = MirrorScreen::Other;
        h.tick(in, 2000);
        in.screen = MirrorScreen::CarPlay;
        h.tick(in, 5000);
        ok("opening again within the hold: the grabber wanted throughout, no new start",
           h.want_grabber() && h.opened_ms() == 5000);
        ok("... the picture before the new opening does not count", !h.active());
        in.taken_ms = 6000;
        h.tick(in, 6000);
        ok("... one taken 1000 ms after it does", h.active());
        in.grab = GrabState::Idle;
        in.screen = MirrorScreen::Other;
        h.tick(in, 7000);
        ok("no hold for a grabber that does not run", !h.want_grabber());
    }
    {
        MirrorGate g;
        MirrorGate::Input in = open_input();
        in.grab = GrabState::Running;
        in.picture = Picture::Shown;
        in.taken_ms = 2000;
        g.tick(in, 0);
        g.tick(in, 2000);
        ok("(active)", g.active());
        in.mode = MirrorMode::Off;
        ok("the mode turned off: inactive, no hold", g.tick(in, 3000) == -1 && !g.want_grabber() &&
                                                       g.off_why() == MirrorWhy::None && is(g, MirrorState::Off, MirrorWhy::None));
    }
    {
        MirrorGate g;
        MirrorGate::Input in = open_input();
        in.grab = GrabState::Running;
        in.picture = Picture::Shown;
        in.taken_ms = 2000;
        g.tick(in, 0);
        g.tick(in, 2000);
        in.picture = Picture::Blank;
        ok("black for blank_ms: inactive, waiting (blank)", g.tick(in, 3000) == -1 && g.off_why() == MirrorWhy::Blank &&
                                                                is(g, MirrorState::Waiting, MirrorWhy::Blank) && g.want_grabber());
        in.picture = Picture::Shown;
        in.taken_ms = 3500;
        ok("a picture again: active", g.tick(in, 3500) == 1);
        in.grab = GrabState::Backoff;
        in.grab_why = MirrorWhy::Exited;
        ok("the grabber exited: inactive, retrying (exited)", g.tick(in, 4000) == -1 && g.off_why() == MirrorWhy::Exited &&
                                                                  is(g, MirrorState::Retrying, MirrorWhy::Exited));
        in.grab_why = MirrorWhy::Decoder;
        g.tick(in, 4100);
        ok("... decoder", is(g, MirrorState::Retrying, MirrorWhy::Decoder) && g.want_grabber());
        in.grab = GrabState::Failed;
        in.grab_why = MirrorWhy::TooMany;
        g.tick(in, 4200);
        ok("failed: failed (too_many)", is(g, MirrorState::Failed, MirrorWhy::TooMany) && !g.active());
        in.screen = MirrorScreen::Other;
        g.tick(in, 4300);
        ok("... said over waiting", is(g, MirrorState::Failed, MirrorWhy::TooMany));
        in.grab_why = MirrorWhy::NoAccess;
        g.tick(in, 4400);
        ok("failed (no_access)", is(g, MirrorState::Failed, MirrorWhy::NoAccess));
    }
    {
        MirrorGate g;
        MirrorGate::Input in = open_input();
        in.mode = MirrorMode::Test;
        in.screen = MirrorScreen::Unknown;
        g.tick(in, 0);
        ok("a test: the screen skipped (unknown)", g.needed() && g.want_grabber() && is(g, MirrorState::Starting, MirrorWhy::None));
        in.screen = MirrorScreen::Other;
        g.tick(in, 100);
        ok("... BMW's screen too", g.needed());
        in.hosted_shown = false;
        g.tick(in, 200);
        ok("... not not_hosted", !g.needed() && is(g, MirrorState::Waiting, MirrorWhy::NotHosted));
        in.hosted_shown = true;
        in.cluster_on = false;
        g.tick(in, 300);
        ok("... nor cluster_off", !g.needed() && is(g, MirrorState::Waiting, MirrorWhy::ClusterOff));
    }
    {
        MirrorGate g;
        MirrorGate::Input in = open_input();
        in.held = MirrorWhy::Crash;
        in.grab = GrabState::Running;   /* not to be held for */
        g.tick(in, 0);
        ok("held after a crash: failed (crash), nothing wanted",
           is(g, MirrorState::Failed, MirrorWhy::Crash) && !g.want_grabber() && !g.want_pictures());
        in.mode = MirrorMode::Test;
        g.tick(in, 100);
        ok("... in a test too", is(g, MirrorState::Failed, MirrorWhy::Crash) && !g.want_grabber());
        in.held = MirrorWhy::Resources;
        g.tick(in, 200);
        ok("held for resources: failed (resources)", is(g, MirrorState::Failed, MirrorWhy::Resources));
        in.held = MirrorWhy::None;
        in.mode = MirrorMode::CarPlay;
        g.tick(in, 300);
        ok("released (a command): wanted again", g.want_grabber() && g.needed());
    }

    ok("names: modes", !std::strcmp(mirror_mode_name(MirrorMode::Off), "off") &&
                           !std::strcmp(mirror_mode_name(MirrorMode::CarPlay), "carplay") &&
                           !std::strcmp(mirror_mode_name(MirrorMode::Test), "test"));
    ok("names: screens", !std::strcmp(mirror_screen_name(MirrorScreen::CarPlay), "carplay") &&
                             !std::strcmp(mirror_screen_name(MirrorScreen::Other), "other") &&
                             !std::strcmp(mirror_screen_name(MirrorScreen::Unknown), "unknown"));
    std::string all;
    for (MirrorState s : {MirrorState::Off, MirrorState::Waiting, MirrorState::Starting, MirrorState::Showing,
                          MirrorState::Retrying, MirrorState::Failed})
        all += std::string(mirror_state_name(s)) + " ";
    ok("names: states", all == "off waiting starting showing retrying failed ");
    all.clear();
    for (MirrorWhy w : {MirrorWhy::None, MirrorWhy::Other, MirrorWhy::Unknown, MirrorWhy::NotHosted, MirrorWhy::ClusterOff,
                        MirrorWhy::NoGrabber, MirrorWhy::NoAccess, MirrorWhy::NoWayland, MirrorWhy::Exited,
                        MirrorWhy::NoFrames, MirrorWhy::Decoder, MirrorWhy::Blank, MirrorWhy::Crash, MirrorWhy::TooMany,
                        MirrorWhy::Resources})
        all += std::string(mirror_why_name(w)) + " ";
    ok("names: reasons", all == " other unknown not_hosted cluster_off no_grabber no_access no_wayland exited no_frames "
                                "decoder blank crash too_many resources ");

    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
