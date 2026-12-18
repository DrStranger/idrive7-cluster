// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* The HUD map only while a navigation guides (hud_map_when = route): the
 * gate in front of the HUD's feed (HudRoute, applied by
 * MapFeeds::set_hud_route), one pass of it as main.cpp's loop runs it
 * (hud_route_pass), and the app's choice the render keeps
 * (HudRouteSetting, hud_route_state_file).
 *
 * "Guides" is GuidanceLink::guiding() (guided_card.h), the one input: 1
 * while the BMW navigation calculates or guides, or a phone's navigation
 * guides (guidingProvider); 0 while what is known says none; -1 while
 * nothing is known. Neither the phone's stream nor a speed camera of
 * hud_extras.json is an input: a camera never opens the gate (the app that
 * writes the file draws it in its own HUD layout while the gate is closed,
 * and writes it for the render only while the render's map is up).
 *
 * The gate's states:
 *  - Off: not in play. With hud_map_when always it is open: the HUD
 *    setting alone decides, as before. With route and the HUD off it is
 *    closed, so a HUD turned on makes nothing before the gate has said
 *    route_soon.
 *  - Wait (route_wait): the guiding not known yet (the render just
 *    started, the Guidance service gone): no map, for kWaitMs at most, then
 *    as with always, through Soon.
 *  - None (no_route): no route: no map.
 *  - Soon (route_soon): a navigation guides: still no map for kSoonMs, then
 *    On; a guiding that ends meanwhile never shows the map.
 *  - On: the map; a guiding not known keeps it.
 *  - Hold: the guiding ended: the map kept kHoldMs (a stopover, a
 *    recalculation, CarPlay coming back after a restart), then None.
 * Into route with the map already up (open and the HUD on the step before)
 * the gate goes straight to On, or None if no route is known; without it,
 * through Soon (or None, Wait). With no navigation link (it cannot start,
 * or guidance = 0) the guiding counts as not known: the map comes as with
 * always, after Soon.
 *
 * What an app that draws on the HUD without a route is promised: while the
 * status says no_route or route_wait the render has nothing on the HUD
 * (no map, no card), and nothing of it comes before route_soon has stood
 * kSoonMs; at a route's end the map and its card leave before no_route is
 * said. Appearing takes kSoonMs of guiding that did not end; leaving,
 * kHoldMs without; at most one blink every kSoonMs + kHoldMs. */
#ifndef WOC_HUD_ROUTE_H
#define WOC_HUD_ROUTE_H

#include <stdint.h>

#include <cstring>
#include <string>

namespace woc {

class HudRoute {
public:
    static const int64_t kSoonMs = 3000;    /* route_soon before the map */
    static const int64_t kHoldMs = 30000;   /* the map kept after the guiding ends */
    static const int64_t kWaitMs = 60000;   /* guiding not known: no map this long, then the map */
    enum State { Off, Wait, None, Soon, On, Hold };
    struct Out {
        bool open;            /* the HUD's feed may be there (MapFeeds ANDs the HUD setting) */
        const char *why;      /* "" | "route_wait" | "no_route" | "route_soon" */
        const char *reason;   /* English, hud_reason while closed; "" open */
        bool changed;         /* open or why changed since the last tick */
        const char *note;     /* a log line's words at a change of state, else nullptr */
    };

    explicit HudRoute(int64_t soon_ms = kSoonMs, int64_t hold_ms = kHoldMs, int64_t wait_ms = kWaitMs)
        : soon_ms_(soon_ms), hold_ms_(hold_ms), wait_ms_(wait_ms)
    {
    }

    /* Each pass: route (hud_map_when route), hud (the HUD setting), link (the
     * navigation link started or not tried yet; false: it cannot start, or
     * guidance = 0), guiding (GuidanceLink::guiding(): 1, 0, -1). */
    Out tick(int64_t now, bool route, bool hud, bool link, int guiding)
    {
        if (!link)
            guiding = -1;   /* nothing to read it from */
        const bool had = open_ && hud_;
        const char *note = nullptr;
        if (!route || !hud) {
            if (state_ != Off)
                note = to(Off, now, route ? nullptr : "always (hud_map_when always)");
        } else if (state_ == Off) {
            note = enter(now, had, link, guiding);
        } else {
            note = step(now, link, guiding);
        }
        Out o;
        o.open = state_ == Off ? !route : state_ == On || state_ == Hold;
        o.why = why_of(state_);
        o.reason = reason_of(state_);
        o.changed = o.open != open_ || std::strcmp(o.why, why_) != 0;
        o.note = note;
        open_ = o.open;
        why_ = o.why;
        hud_ = hud;
        return o;
    }

    State state() const { return state_; }

    /* Until the gate's next step is due without a change of its inputs
     * (Soon's, Hold's or Wait's time up, 0 at the latest), so the loop
     * sleeps no longer; -1: none. */
    int64_t wake_in_ms(int64_t now) const
    {
        const int64_t until = state_ == Soon ? t_ + soon_ms_ : state_ == Hold ? t_ + hold_ms_
                              : state_ == Wait ? t_ + wait_ms_ : -1;
        if (until < 0)
            return -1;
        return until > now ? until - now : 0;
    }

private:
    const char *to(State s, int64_t now, const char *note)
    {
        state_ = s;
        t_ = now;
        return note;
    }

    /* Into route with the HUD on, from Off. */
    const char *enter(int64_t now, bool had, bool link, int guiding)
    {
        if (had) {
            if (!link)
                return to(On, now, "only while a navigation guides: on, the navigation's guiding cannot be read");
            if (guiding == 1)
                return to(On, now, "only while a navigation guides: on, a route runs");
            if (guiding < 0)
                return to(On, now, "only while a navigation guides: on, guiding not known yet");
            return to(None, now, "only while a navigation guides: no route, off");
        }
        if (!link)
            return to(Soon, now, "no navigation link: the map as with hud_map_when always, in 3 s");
        if (guiding == 1)
            return to(Soon, now, "the navigation guides: the map in 3 s");
        if (guiding == 0)
            return to(None, now, "no route: off until a navigation guides");
        return to(Wait, now, "guiding not known yet: no map until it is (60 s at most)");
    }

    /* In route with the HUD on: the first change that holds, if any. */
    const char *step(int64_t now, bool link, int guiding)
    {
        switch (state_) {
        case Wait:
            if (!link)
                return to(Soon, now, "no navigation link: the map as with hud_map_when always, in 3 s");
            if (guiding == 1)
                return to(Soon, now, "the navigation guides: the map in 3 s");
            if (guiding == 0)
                return to(None, now, "no route: off until a navigation guides");
            if (now - t_ >= wait_ms_)
                return to(Soon, now, "guiding not known for 60 s: the map as with hud_map_when always, in 3 s");
            break;
        case None:
            if (!link)
                return to(Soon, now, "no navigation link: the map as with hud_map_when always, in 3 s");
            if (guiding == 1)
                return to(Soon, now, "the navigation guides: the map in 3 s");
            if (guiding < 0)
                return to(Wait, now, "guiding not known: no map until it is (60 s at most)");
            break;
        case Soon:
            if (guiding == 0)
                return to(None, now, "the guiding ended within 3 s: still off");
            if (now - t_ >= soon_ms_)
                return to(On, now, "on");
            break;
        case On:
            if (guiding == 0)
                return to(Hold, now, "the guiding ended: the map kept 30 s");
            break;
        case Hold:
            if (guiding != 0)
                return to(On, now, "guiding again (or not known): on");
            if (now - t_ >= hold_ms_)
                return to(None, now, "no route for 30 s: off until a navigation guides");
            break;
        case Off:
            break;
        }
        return nullptr;
    }

    static const char *why_of(State s)
    {
        return s == Wait ? "route_wait" : s == None ? "no_route" : s == Soon ? "route_soon" : "";
    }

    static const char *reason_of(State s)
    {
        return s == Wait   ? "the navigation's guiding not known yet: the HUD map waits for it, 60 s at most"
               : s == None ? "no route: the HUD map shows only while a navigation guides (hud_map_when route)"
               : s == Soon ? "a navigation guides: the HUD map in 3 s"
                           : "";
    }

    int64_t soon_ms_, hold_ms_, wait_ms_;
    State state_ = Off;
    int64_t t_ = 0;              /* when the state began */
    /* the last tick's open and why, and the HUD setting then; before the
     * first, as hud_map_when always with the HUD off, so the first tick in
     * route is a change and one in always is not */
    bool open_ = true;
    const char *why_ = "";
    bool hud_ = false;
};

/* One pass of main.cpp's loop for the gate, in its order: the gate's step, then the feeds told at once (a closing gate
 * drops the HUD feed and its card before any status line is made). Feeds: MapFeeds, or a test's fake with hud_on() and
 * set_hud_route(route, open, why, reason). */
template <class Feeds>
HudRoute::Out hud_route_pass(HudRoute &gate, Feeds &feeds, int64_t now, bool route, bool link, int guiding)
{
    const HudRoute::Out o = gate.tick(now, route, feeds.hud_on(), link, guiding);
    feeds.set_hud_route(route, o.open, o.why, o.reason);
    return o;
}

/* status.json written now, outside the second's block: the gate changed and the line is not the one written last. */
inline bool hud_route_write_now(bool changed, const std::string &status, const std::string &last)
{
    return changed && status != last;
}

/* The HUD map whenever the HUD is on ("always") or only while a navigation
 * guides ("route"): hud_map_when in the configuration, unless the app's
 * choice is saved in the state file, which its command writes
 * ({"cmd":"hud_map","when":"always"|"route"} on the control socket). The
 * configuration's value other than always or route counts as always, with
 * a warning; a state file that does not read, has no hud_map_when or
 * another value leaves the configuration's, with a warning. */
class HudRouteSetting {
public:
    /* conf: hud_map_when's value; state_path: the app's choice. */
    HudRouteSetting(const std::string &conf, const std::string &state_path);
    bool route() const { return route_; }   /* only while a navigation guides */
    const char *name() const { return route_ ? "route" : "always"; }
    /* The app's choice, "always" or "route"; false for any other value,
     * nothing changed. Saved whole by rename (0644); a file that cannot be
     * written leaves the choice in effect until the service stops. */
    bool set(const std::string &value);

private:
    std::string path_;
    bool route_ = false;
};

}  // namespace woc

#endif
