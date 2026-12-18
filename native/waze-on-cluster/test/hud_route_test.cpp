// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* Host test of the HUD map's gate by the navigation's guiding (hud_route.h),
 * on numbers for time:
 * R1 hud_map_when always: never in play; R2 the guiding not known: no map
 * for 60 s, then 3 s of route_soon and the map; R3 no navigation link: the
 * map after 3 s; R4 no route: never a map; R5 a route: 3 s of route_soon,
 * then the map; R6 a guiding that ends within its 3 s: never the map; R7
 * the guiding's end: the map kept 30 s; R8 guiding again within them: the
 * map never leaves; R9 a guiding not known keeps the map; R10 no route,
 * then not known: Wait, its 60 s; R11 Hold, then not known: On; R12-R13
 * always to route with the map up: no blink, or off at once without a
 * route; R14 the HUD turned on in route during a route: 3 s, then the map;
 * R15 route to always: the map at once; R16 the HUD off in route: closed
 * (nothing made for a HUD turned on before route_soon); R17 changed exactly
 * where open or why changed, R18 a note exactly at each change of state,
 * its words, over every tick of R2-R16; R20 a guiding that bounces: the
 * map stays; R21 hud_route_pass: the gate's step, then the feeds told in
 * the same pass; R22 hud_route_write_now; R23 wake_in_ms.
 * S1-S8: the setting (HudRouteSetting): the configuration's, the app's
 * choice kept in its state file and taken over it, a value other than
 * always or route refused, a state file that does not read or cannot be
 * written. */
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "hud_route.h"
#include "log.h"

using namespace woc;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

static bool same(const char *a, const char *b)
{
    return a && b && std::strcmp(a, b) == 0;
}

/* One tick of a gate, with what the tick before it said. */
struct Rec {
    int64_t now;
    bool route, hud, link;
    int guiding;
    HudRoute::State from, to;
    bool had;              /* open and the HUD on, the tick before */
    bool prev_open;
    const char *prev_why;
    HudRoute::Out o;
};

/* A gate and every tick of it. */
struct Gate {
    HudRoute g;
    bool open = true, hud = false;   /* before the first tick: as the gate takes it */
    const char *why = "";
    std::vector<Rec> tape;
    HudRoute::Out tick(int64_t now, bool route, bool hud_on, bool link, int guiding)
    {
        Rec r;
        r.now = now;
        r.route = route;
        r.hud = hud_on;
        r.link = link;
        r.guiding = guiding;
        r.from = g.state();
        r.had = open && hud;
        r.prev_open = open;
        r.prev_why = why;
        r.o = g.tick(now, route, hud_on, link, guiding);
        r.to = g.state();
        open = r.o.open;
        why = r.o.why;
        hud = hud_on;
        tape.push_back(r);
        return r.o;
    }
    HudRoute::State state() const { return g.state(); }
};

/* Every tick of R2-R16, for R17 and R18. */
static std::vector<Rec> all;
static void keep(const Gate &g)
{
    all.insert(all.end(), g.tape.begin(), g.tape.end());
}

static const char *const kNoLink = "no navigation link: the map as with hud_map_when always, in 3 s";
static const char *const kGuides = "the navigation guides: the map in 3 s";
static const char *const kNoRoute = "no route: off until a navigation guides";

/* The note a change of state from -> to carries with these inputs, as the
 * gate's tables give it (link false: the guiding not known). */
static const char *expected_note(const Rec &r)
{
    const int guiding = r.link ? r.guiding : -1;
    using S = HudRoute;
    if (r.to == S::Off)
        return r.route ? nullptr : "always (hud_map_when always)";
    if (r.from == S::Off) {
        if (r.had)
            return !r.link ? "only while a navigation guides: on, the navigation's guiding cannot be read"
                   : guiding == 1 ? "only while a navigation guides: on, a route runs"
                   : guiding < 0  ? "only while a navigation guides: on, guiding not known yet"
                                  : "only while a navigation guides: no route, off";
        return !r.link ? kNoLink : guiding == 1 ? kGuides : guiding == 0 ? kNoRoute
                                                         : "guiding not known yet: no map until it is (60 s at most)";
    }
    if ((r.from == S::Wait || r.from == S::None) && r.to == S::Soon)
        return !r.link ? kNoLink : guiding == 1 ? kGuides
                                                : "guiding not known for 60 s: the map as with hud_map_when always, in 3 s";
    if (r.from == S::Wait && r.to == S::None)
        return kNoRoute;
    if (r.from == S::None && r.to == S::Wait)
        return "guiding not known: no map until it is (60 s at most)";
    if (r.from == S::Soon && r.to == S::None)
        return "the guiding ended within 3 s: still off";
    if (r.from == S::Soon && r.to == S::On)
        return "on";
    if (r.from == S::On && r.to == S::Hold)
        return "the guiding ended: the map kept 30 s";
    if (r.from == S::Hold && r.to == S::On)
        return "guiding again (or not known): on";
    if (r.from == S::Hold && r.to == S::None)
        return "no route for 30 s: off until a navigation guides";
    return "(no such change in the tables)";
}

/* The feeds hud_route_pass tells (R21): each call kept, with how many times
 * hud_on() had been asked by then. */
struct FakeFeeds {
    bool hud = true;
    int asked = 0;
    struct Call {
        bool route, open;
        std::string why, reason;
        int asked;
    };
    std::vector<Call> calls;
    bool hud_on()
    {
        asked++;
        return hud;
    }
    void set_hud_route(bool route, bool open, const std::string &why, const std::string &reason)
    {
        calls.push_back(Call{route, open, why, reason, asked});
    }
};

static std::string read_file(const std::string &path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

/* Whether a line with this text was logged since *seq. */
static bool logged(uint64_t *seq, const std::string &text)
{
    std::vector<std::string> lines;
    cld::log_lines_since(seq, &lines);
    for (const std::string &l : lines)
        if (l.find(text) != std::string::npos)
            return true;
    return false;
}

static void gate()
{
    using S = HudRoute;
    {   /* R1 */
        Gate a;
        const int guidings[] = {1, 0, -1};
        bool good = true;
        for (int64_t t = 0; t <= 120000; t += 10) {
            const S::Out o = a.tick(t, false, true, (t / 1000) % 2 == 0, guidings[(t / 7000) % 3]);
            good = good && a.state() == S::Off && o.open && !*o.why && !*o.reason && !o.changed && !o.note;
        }
        ok("R1 hud_map_when always: Off and open, no why, never a change or a note, whatever the guiding and link",
           good);
    }
    {   /* R2 */
        Gate a;
        S::Out o = a.tick(0, true, true, true, -1);
        const bool first = a.state() == S::Wait && !o.open && same(o.why, "route_wait") && o.changed && o.note &&
                           same(o.reason, "the navigation's guiding not known yet: the HUD map waits for it, 60 s at most");
        bool waits = true;
        for (int64_t t = 1; t <= 59999; t++) {
            o = a.tick(t, true, true, true, -1);
            waits = waits && a.state() == S::Wait && !o.open && !o.changed;
        }
        o = a.tick(60000, true, true, true, -1);
        const bool soon = a.state() == S::Soon && !o.open && same(o.why, "route_soon") && o.changed &&
                          same(o.reason, "a navigation guides: the HUD map in 3 s");
        bool closed = true;
        for (int64_t t = 60001; t <= 62999; t++)
            closed = closed && !a.tick(t, true, true, true, -1).open;
        o = a.tick(63000, true, true, true, -1);
        ok("R2 route, the guiding not known: Wait (route_wait) to 59999, Soon at 60000, closed to 62999, the map at 63000",
           first && waits && soon && closed && a.state() == S::On && o.open && !*o.why && !*o.reason && o.changed);
        keep(a);
    }
    {   /* R3 */
        Gate a;
        S::Out o = a.tick(0, true, true, false, -1);
        const bool soon = a.state() == S::Soon && !o.open && same(o.why, "route_soon") && same(o.note, kNoLink);
        bool closed = true;
        for (int64_t t = 1; t <= 2999; t++)
            closed = closed && !a.tick(t, true, true, false, -1).open;
        o = a.tick(3000, true, true, false, -1);
        const bool first = soon && closed && o.open && a.state() == S::On;
        keep(a);
        /* the link lost while the guiding is not known yet (Wait) */
        Gate b;
        for (int64_t t = 0; t < 1000; t++)
            b.tick(t, true, true, true, -1);
        o = b.tick(1000, true, true, false, -1);
        const bool lost = b.state() == S::Soon && same(o.note, kNoLink);
        for (int64_t t = 1001; t <= 3999; t++)
            closed = closed && !b.tick(t, true, true, false, -1).open;
        o = b.tick(4000, true, true, false, -1);
        ok("R3 no navigation link: the map after 3 s (open at 3000, not at 2999); the link lost in Wait the same",
           first && lost && closed && o.open);
        keep(b);
    }
    {   /* R4 */
        Gate a;
        for (int64_t t = 0; t < 5000; t += 10)
            a.tick(t, true, true, true, -1);
        S::Out o = a.tick(5000, true, true, true, 0);
        const bool none = a.state() == S::None && same(o.why, "no_route") && o.changed &&
                          same(o.reason, "no route: the HUD map shows only while a navigation guides (hud_map_when route)");
        bool never = true;
        for (const Rec &r : a.tape)
            never = never && !r.o.open;
        for (int64_t t = 5010; t <= 600000; t += 10)
            never = never && !a.tick(t, true, true, true, 0).open && a.state() == S::None;
        /* then the link lost: as with always, after 3 s */
        o = a.tick(600010, true, true, false, -1);
        const bool lost = a.state() == S::Soon && same(o.note, kNoLink);
        for (int64_t t = 600020; t < 603010; t += 10)
            a.tick(t, true, true, false, -1);
        ok("R4 not known, then no route at 5000: None (no_route), never the map in 10 min; the link lost: Soon",
           none && never && lost && a.tick(603010, true, true, false, -1).open);
        keep(a);
    }
    {   /* R5 */
        Gate a;
        S::Out o = a.tick(0, true, true, true, 0);
        const bool none = a.state() == S::None && same(o.note, kNoRoute);
        for (int64_t t = 1; t < 1000; t++)
            a.tick(t, true, true, true, 0);
        o = a.tick(1000, true, true, true, 1);
        const bool soon = a.state() == S::Soon && same(o.why, "route_soon") && !o.open && same(o.note, kGuides);
        bool closed = true;
        for (int64_t t = 1001; t <= 3999; t++)
            closed = closed && !a.tick(t, true, true, true, 1).open;
        o = a.tick(4000, true, true, true, 1);
        ok("R5 no route, then a route at t: Soon (route_soon), closed to t+2999, the map at t+3000",
           none && soon && closed && o.open && a.state() == S::On);
        keep(a);
    }
    {   /* R6 */
        Gate a;
        bool never = true;
        for (int64_t t = 0; t < 2000; t++)
            never = never && !a.tick(t, true, true, true, 1).open;
        const S::Out o = a.tick(2000, true, true, true, 0);
        const bool none = a.state() == S::None && same(o.note, "the guiding ended within 3 s: still off");
        for (int64_t t = 2001; t <= 20000; t++)
            never = never && !a.tick(t, true, true, true, 0).open;
        ok("R6 a route that ends within its 3 s (at t+2000): None, the map never shown", none && never);
        keep(a);
    }
    {   /* R7 */
        Gate a;
        for (int64_t t = 0; t < 5000; t++)
            a.tick(t, true, true, true, 1);
        const bool on = a.state() == S::On;
        S::Out o = a.tick(5000, true, true, true, 0);
        const bool hold = a.state() == S::Hold && o.open && same(o.note, "the guiding ended: the map kept 30 s");
        bool kept = true;
        for (int64_t t = 5001; t <= 34999; t++)
            kept = kept && a.tick(t, true, true, true, 0).open;
        o = a.tick(35000, true, true, true, 0);
        ok("R7 the guiding's end at t: Hold, the map kept to t+29999, gone at t+30000 (no_route)",
           on && hold && kept && !o.open && same(o.why, "no_route") && a.state() == S::None &&
               same(o.note, "no route for 30 s: off until a navigation guides"));
        keep(a);
    }
    {   /* R8 */
        Gate a;
        for (int64_t t = 0; t < 5000; t++)
            a.tick(t, true, true, true, 1);
        for (int64_t t = 5000; t < 34000; t++)
            a.tick(t, true, true, true, 0);
        const bool hold = a.state() == S::Hold;
        const S::Out o = a.tick(34000, true, true, true, 1);
        bool open = true;
        for (const Rec &r : a.tape)
            if (r.now >= 3000)
                open = open && r.o.open;
        for (int64_t t = 34001; t <= 100000; t++)
            open = open && a.tick(t, true, true, true, 1).open;
        ok("R8 Hold, guiding again at t+29000: On, not a closed step", hold && a.state() == S::On && o.open &&
                                                                         same(o.note, "guiding again (or not known): on") &&
                                                                         open);
        keep(a);
    }
    {   /* R9 */
        Gate a;
        for (int64_t t = 0; t <= 3000; t++)
            a.tick(t, true, true, true, 1);
        bool on = a.state() == S::On;
        for (int64_t t = 3010; t <= 603000; t += 10)
            on = on && a.tick(t, true, true, true, -1).open && a.state() == S::On;
        const S::Out o = a.tick(603010, true, true, true, 0);
        ok("R9 the map up, the guiding not known for 10 min: On, open; then no route: Hold",
           on && a.state() == S::Hold && o.open);
        keep(a);
    }
    {   /* R10 */
        Gate a;
        for (int64_t t = 0; t < 1000; t++)
            a.tick(t, true, true, true, 0);
        S::Out o = a.tick(1000, true, true, true, -1);
        const bool wait = a.state() == S::Wait && same(o.why, "route_wait") && !o.open &&
                          same(o.note, "guiding not known: no map until it is (60 s at most)");
        for (int64_t t = 1001; t < 2000; t++)
            a.tick(t, true, true, true, -1);
        o = a.tick(2000, true, true, true, 0);
        const bool none = a.state() == S::None && same(o.why, "no_route") && o.changed && same(o.note, kNoRoute);
        for (int64_t t = 2001; t < 3000; t++)
            a.tick(t, true, true, true, 0);
        a.tick(3000, true, true, true, -1);
        const bool wait2 = a.state() == S::Wait;
        bool closed = true;
        for (int64_t t = 3001; t <= 62999; t++)
            closed = closed && !a.tick(t, true, true, true, -1).open && a.state() == S::Wait;
        a.tick(63000, true, true, true, -1);
        const bool soon = a.state() == S::Soon;
        for (int64_t t = 63001; t <= 65999; t++)
            closed = closed && !a.tick(t, true, true, true, -1).open;
        o = a.tick(66000, true, true, true, -1);
        ok("R10 None, then not known: Wait; no route again: None; not known 60 s: Soon, the map 63 s after",
           wait && none && wait2 && closed && soon && o.open && a.state() == S::On);
        keep(a);
    }
    {   /* R11 */
        Gate a;
        for (int64_t t = 0; t < 5000; t++)
            a.tick(t, true, true, true, 1);
        for (int64_t t = 5000; t < 6000; t++)
            a.tick(t, true, true, true, 0);
        const bool hold = a.state() == S::Hold;
        const S::Out o = a.tick(6000, true, true, true, -1);
        ok("R11 Hold, the guiding not known: On", hold && a.state() == S::On && o.open);
        keep(a);
    }
    {   /* R12 */
        bool good = true;
        const struct { bool link; int guiding; const char *note; } in[] = {
            {true, 1, "only while a navigation guides: on, a route runs"},
            {true, -1, "only while a navigation guides: on, guiding not known yet"},
            {false, 0, "only while a navigation guides: on, the navigation's guiding cannot be read"}};
        for (const auto &c : in) {
            Gate a;
            for (int64_t t = 0; t < 1000; t += 10)
                good = good && a.tick(t, false, true, c.link, c.guiding).open;
            const S::Out o = a.tick(1000, true, true, c.link, c.guiding);
            good = good && a.state() == S::On && o.open && !o.changed && same(o.note, c.note);
            for (int64_t t = 1010; t <= 10000; t += 10)
                good = good && a.tick(t, true, true, c.link, c.guiding).open;
            keep(a);
        }
        ok("R12 always to route with the map up, a route / not known / no link: On on the same step, no change, no blink",
           good);
    }
    {   /* R13 */
        Gate a;
        for (int64_t t = 0; t < 1000; t += 10)
            a.tick(t, false, true, true, 0);
        const S::Out o = a.tick(1000, true, true, true, 0);
        ok("R13 always to route with the map up, no route: None on the same step, closed, a change",
           a.state() == S::None && !o.open && same(o.why, "no_route") && o.changed &&
               same(o.note, "only while a navigation guides: no route, off"));
        keep(a);
    }
    {   /* R14 */
        Gate a;
        S::Out o = a.tick(0, true, false, true, 1);
        const bool off = a.state() == S::Off && !o.open && o.changed && !o.note;
        bool closed = true;
        for (int64_t t = 1; t < 1000; t++)
            closed = closed && !a.tick(t, true, false, true, 1).open;
        o = a.tick(1000, true, true, true, 1);
        const bool soon = a.state() == S::Soon && !o.open && same(o.note, kGuides);
        for (int64_t t = 1001; t <= 3999; t++)
            closed = closed && !a.tick(t, true, true, true, 1).open;
        o = a.tick(4000, true, true, true, 1);
        ok("R14 route, the HUD turned on during a route: Soon, closed 3 s, then the map",
           off && soon && closed && o.open && a.state() == S::On);
        keep(a);
    }
    {   /* R15 */
        Gate a;
        for (int64_t t = 0; t < 1000; t += 10)
            a.tick(t, true, true, true, 0);
        const S::Out o = a.tick(1000, false, true, true, 0);
        ok("R15 route to always from None: Off, open at once, its note",
           a.state() == S::Off && o.open && !*o.why && o.changed && same(o.note, "always (hud_map_when always)"));
        keep(a);
    }
    {   /* R16 */
        Gate a;
        for (int64_t t = 0; t < 5000; t += 10)
            a.tick(t, true, true, true, 1);
        const bool on = a.state() == S::On;
        S::Out o = a.tick(5000, true, false, true, 1);
        const bool off = a.state() == S::Off && !o.open && !*o.why && o.changed && !o.note;
        bool closed = true;
        for (int64_t t = 5010; t < 6000; t += 10)
            closed = closed && !a.tick(t, true, false, true, 1).open;
        o = a.tick(6000, false, false, true, 1);
        ok("R16 route, the HUD off: Off, closed, no note; then always with the HUD off: Off, open",
           on && off && closed && a.state() == S::Off && o.open && o.changed && !o.note);
        keep(a);
    }

    /* R17, R18: every tick of R2-R16 */
    {
        bool changed = true, why_alone = false;
        for (const Rec &r : all) {
            const bool want = r.o.open != r.prev_open || std::strcmp(r.o.why, r.prev_why) != 0;
            changed = changed && r.o.changed == want;
            why_alone = why_alone || (r.o.changed && r.o.open == r.prev_open);
        }
        char name[200];
        std::snprintf(name, sizeof name,
                      "R17 changed exactly where open or why changed (%zu ticks of R2-R16; why alone too, as Wait to None)",
                      all.size());
        ok(name, changed && why_alone);
        bool notes = true;
        std::set<std::string> seen;
        for (const Rec &r : all) {
            if (r.from != r.to)
                notes = notes && (expected_note(r) ? same(r.o.note, expected_note(r)) : !r.o.note);
            else
                notes = notes && !r.o.note;
            if (r.o.note)
                seen.insert(r.o.note);
        }
        std::snprintf(name, sizeof name,
                      "R18 a note exactly at each change of state (none into Off with the HUD off), the tables' words; all %zu "
                      "of them seen",
                      seen.size());
        ok(name, notes && seen.size() == 16);
    }

    {   /* R20 */
        Gate a;
        bool open = true, was_on = false;
        for (int64_t t = 0; t <= 600000; t += 10) {
            const S::Out o = a.tick(t, true, true, true, (t / 5000) % 2 == 0 ? 1 : 0);
            was_on = was_on || a.state() == S::On;
            if (was_on)
                open = open && o.open;
        }
        ok("R20 a guiding that bounces 1/0 every 5 s for 10 min: after the first On, never a closed step",
           was_on && open);
    }
    {   /* R21 */
        HudRoute gate, ref;
        FakeFeeds feeds;
        bool each = true, soon_on = false;
        int passes = 0;
        const auto pass = [&](int64_t now, bool route, bool hud, bool link, int guiding) {
            feeds.hud = hud;
            const size_t before = feeds.calls.size();
            const int asked = feeds.asked;
            const HudRoute::State was = gate.state();
            const HudRoute::Out o = hud_route_pass(gate, feeds, now, route, link, guiding);
            const HudRoute::Out r = ref.tick(now, route, hud, link, guiding);
            passes++;
            const bool one = feeds.calls.size() == before + 1;
            const FakeFeeds::Call &c = feeds.calls.back();
            each = each && one && c.route == route && c.open == r.open && c.why == r.why && c.reason == r.reason &&
                   c.asked == asked + 1 && feeds.asked == asked + 1 && o.open == r.open && same(o.why, r.why) &&
                   o.changed == r.changed;
            if (was == HudRoute::Soon && gate.state() == HudRoute::On)
                soon_on = one && c.route && c.open && c.why.empty() && c.reason.empty();
        };
        for (int64_t t = 0; t < 1000; t += 50)
            pass(t, false, true, true, 0);
        for (int64_t t = 1000; t < 2000; t += 50)
            pass(t, true, true, true, 0);
        for (int64_t t = 2000; t < 7000; t += 50)
            pass(t, true, true, true, 1);
        for (int64_t t = 7000; t < 40000; t += 50)
            pass(t, true, true, true, 0);
        for (int64_t t = 40000; t < 41000; t += 50)
            pass(t, true, false, true, 0);
        for (int64_t t = 41000; t < 42000; t += 50)
            pass(t, false, false, true, 0);
        ok("R21 hud_route_pass: hud_on() asked, the gate's step, then one set_hud_route(route, open, why, reason) with "
           "that pass's route and Out; Soon to On tells (route, open, \"\", \"\") in the same pass",
           each && soon_on && passes > 0);
    }
    ok("R22 hud_route_write_now: written at once only for a change and a line not written last",
       hud_route_write_now(true, "a", "b") && !hud_route_write_now(true, "a", "a") && !hud_route_write_now(false, "a", "b"));
    {   /* R23 */
        HudRoute s;
        s.tick(1000, true, true, true, 1);
        const bool soon = s.state() == HudRoute::Soon && s.wake_in_ms(2000) == 2000 && s.wake_in_ms(4500) == 0;
        HudRoute h;
        for (int64_t t = 0; t <= 4000; t += 100)
            h.tick(t, true, true, true, 1);
        h.tick(5000, true, true, true, 0);
        const bool hold = h.state() == HudRoute::Hold && h.wake_in_ms(5000 + 29000) == 1000;
        HudRoute w;
        w.tick(7000, true, true, true, -1);
        const bool wait = w.state() == HudRoute::Wait && w.wake_in_ms(7000) == 60000;
        HudRoute off, none, on;
        off.tick(0, false, true, true, 1);
        none.tick(0, true, true, true, 0);
        for (int64_t t = 0; t <= 4000; t += 100)
            on.tick(t, true, true, true, 1);
        const bool rest = off.state() == HudRoute::Off && off.wake_in_ms(10) == -1 && none.state() == HudRoute::None &&
                          none.wake_in_ms(10) == -1 && on.state() == HudRoute::On && on.wake_in_ms(5000) == -1;
        ok("R23 wake_in_ms: Soon's, Hold's and Wait's time left (0 when due); -1 in Off, None and On",
           soon && hold && wait && rest);
    }
}

static void setting()
{
    const std::string path = "/tmp/woc-hud-route-test-" + std::to_string(getpid()) + ".conf";
    unlink(path.c_str());
    uint64_t seq = 0;
    std::vector<std::string> skip;
    cld::log_lines_since(&seq, &skip);
    {
        HudRouteSetting s("always", path);
        ok("S1 the configuration's always, no state file: always", !s.route() && same(s.name(), "always"));
    }
    {
        HudRouteSetting s("route", path);
        ok("S2 the configuration's route: route", s.route() && same(s.name(), "route"));
    }
    {
        HudRouteSetting s("x", path);
        ok("S3 the configuration's x: always, with a warning",
           !s.route() && logged(&seq, "settings: hud_map_when must be always or route, not \"x\": always"));
    }
    {
        HudRouteSetting s("always", path);
        const bool set = s.set("route") && s.route();
        struct stat st;
        const bool mode = stat(path.c_str(), &st) == 0 && (st.st_mode & 0777) == 0644;
        const bool text = read_file(path) == "hud_map_when = route\n";
        const bool again = HudRouteSetting("always", path).route();
        const bool back = s.set("always") && !s.route() && read_file(path) == "hud_map_when = always\n" &&
                          !HudRouteSetting("route", path).route();
        s.set("route");
        ok("S4 set(\"route\"): the file exactly \"hud_map_when = route\\n\", 0644; taken over the configuration's at the "
           "next start; always the same way",
           set && mode && text && again && back && access((path + ".tmp").c_str(), F_OK) != 0);
    }
    {
        HudRouteSetting s("always", path);
        const std::string before = read_file(path);
        const bool refused = !s.set("1") && !s.set("") && !s.set("ROUTE") && !s.set("route ") && !s.set("always\n");
        ok("S5 set(\"1\"), set(\"\"), set(\"ROUTE\"): refused, the choice and the file as they were",
           refused && s.route() && read_file(path) == before && before == "hud_map_when = route\n");
    }
    unlink(path.c_str());
    mkdir(path.c_str(), 0755);
    ok("S6 a folder where the state file is: the configuration's",
       !HudRouteSetting("always", path).route() && HudRouteSetting("route", path).route());
    rmdir(path.c_str());
    std::ofstream(path) << "hud_map_when = maybe\n";
    const bool maybe = !HudRouteSetting("always", path).route() && HudRouteSetting("route", path).route() &&
                       logged(&seq, "hud_map_when must be always or route, not \"maybe\": the configuration's always");
    std::ofstream(path) << "garbage\n";
    const bool garbage = !HudRouteSetting("always", path).route() && logged(&seq, "no hud_map_when in it");
    std::ofstream(path) << "hud_map_when = route\n";
    chmod(path.c_str(), 0);
    bool unread = true;
    if (access(path.c_str(), R_OK) != 0)   /* root reads it anyway */
        unread = !HudRouteSetting("always", path).route() && logged(&seq, "cannot read it: the configuration's always");
    ok("S7 a state file with hud_map_when = maybe, without it, or that cannot be read: the configuration's, a warning",
       maybe && garbage && unread);
    unlink(path.c_str());
    const std::string dir = "/tmp/woc-hud-route-test-" + std::to_string(getpid()) + "-ro";
    mkdir(dir.c_str(), 0555);
    chmod(dir.c_str(), 0555);
    const std::string in = dir + "/hud-route.state.conf";
    if (access(dir.c_str(), W_OK) != 0) {   /* not as root */
        HudRouteSetting s("always", in);
        const bool set = s.set("route");
        ok("S8 a state folder that cannot be written: set(\"route\") taken, in effect until the service stops, no .tmp "
           "left, a warning",
           set && s.route() && access(in.c_str(), F_OK) != 0 && access((in + ".tmp").c_str(), F_OK) != 0 &&
               logged(&seq, "hud map: cannot write " + in + "; the choice (route) lasts until the service stops"));
    } else {
        std::printf("skip S8 (root writes the folder anyway)\n");
    }
    rmdir(dir.c_str());
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    umask(022);
    gate();
    setting();
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
