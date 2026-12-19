// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-19, DrStranger: the box's facts beyond the card held with its
// manoeuvre (shown_facts) and the route's state (route_state), for the status line's turn fields of format 2; a
// notification's events set as one (set_box_events).
/* The turn card's manoeuvre from the navigation (guidance_link.h): the route
 * box's, held a while when the box empties while the navigation still
 * guides.
 *
 * The box empties on its own while the navigation guides: for about 1 s at
 * each recalculation, and right after a route starts, where a drive's box
 * (2026-11-21) showed the way out ("towards ...", no distance) for a few ms
 * and then nothing for 47 s, until the first turn was 20 m away, the
 * central display's box too, while CarPlay kept that instruction on the
 * phone. Whether the navigation guides comes from the Guidance service
 * (0xFB1A): its guidanceState (event 0x8002: 0 inactive, 1 calculating the
 * route, 2 active), for BMW's own route, and its guidingProvider (event
 * 0x8015: 0 none, 1 CarPlay, 2 Android Auto, 3 CarLife, 4 other), for a
 * phone's guidance that the navigation shows, which a drive with CarPlay had
 * at 1 from each route's start, through those empty boxes, and at 0 on
 * arriving or when the route was cancelled. The navigation guides while
 * either says so, and does not once those known say it does not. While it
 * guides the card keeps
 *  - an instruction with no distance (the way out);
 *  - one with a distance for kGraceMs, so a recalculation does not blink
 *    it and one already passed does not stay.
 * Not guiding, or neither known (no such event came), an empty box is no
 * card at once.
 *
 * What the box says beyond the card (route_box_facts) goes and is held with
 * its manoeuvre, its metres timed by the notification that brought them;
 * the route's state is the Guidance service's now: guidanceState 2 guiding,
 * 1 finding the route (calculating); otherwise a guidingProvider (a phone's
 * route the box shows) guiding; else not known. */
#ifndef WOC_GUIDED_CARD_H
#define WOC_GUIDED_CARD_H

#include <stdint.h>

#include <vector>

#include "route_box.h"
#include "turn_card.h"

namespace woc {

class GuidedCard {
public:
    static const int64_t kGraceMs = 2500;

    /* The route box's manoeuvre at now, and what the box says of it beyond
     * the card (route_box_facts); kind none: the box is empty. */
    void set_box(const Maneuver &m, int64_t now, const TurnFacts &f = TurnFacts())
    {
        box_ = m;
        box_facts_ = f;
        if (m.kind != Maneuver::None) {
            last_ = m;
            last_facts_ = f;
            empty_since_ = -1;
        } else if (empty_since_ < 0) {
            empty_since_ = now;
        }
    }
    /* A notification's events for the cluster's screen (route_box.h) at
     * now: the card's manoeuvre (route_box_maneuver) and what the box says
     * of it beyond the card (route_box_facts, its metres timed now), set
     * together. false: the list mid-rebuild, the box keeps what it had. */
    bool set_box_events(const std::vector<RouteBoxEvent> &events, int64_t now)
    {
        Maneuver m;
        if (!route_box_maneuver(events, &m))
            return false;
        set_box(m, now, route_box_facts(events, now));
        return true;
    }
    /* No box at all (its service gone): nothing shown, nothing held. */
    void clear_box()
    {
        box_ = last_ = Maneuver();
        empty_since_ = -1;
    }
    /* guidanceState (0xFB1A 0x8002) and guidingProvider (0xFB1A 0x8015)
     * as they come; -1: not known (the Guidance service gone). Once the
     * navigation does not guide (arrived, the route cancelled) the
     * manoeuvre held is forgotten; while it guides it is kept, as the box's
     * first one may come a few ms before. */
    void set_state(int state)
    {
        state_ = state;
        follow();
    }
    void set_provider(int provider)
    {
        provider_ = provider;
        follow();
    }
    int state() const { return state_; }
    int provider() const { return provider_; }
    /* 1 guiding, 0 not, -1 not known */
    int guiding() const
    {
        if (state_ == 1 || state_ == 2 || provider_ > 0)
            return 1;
        return state_ < 0 && provider_ < 0 ? -1 : 0;
    }

    /* The manoeuvre the card shows at now. */
    Maneuver shown(int64_t now) const
    {
        if (box_.kind != Maneuver::None)
            return box_;
        if (guiding() != 1 || last_.kind == Maneuver::None)
            return Maneuver();
        if (last_.distance.empty())   /* the way out: while the navigation guides */
            return last_;
        if (empty_since_ >= 0 && now - empty_since_ < kGraceMs)
            return last_;
        return Maneuver();
    }
    /* What the box said beyond the card of the manoeuvre shown at now,
     * with the route's state; kind None and nothing else with no
     * manoeuvre. */
    TurnFacts shown_facts(int64_t now) const
    {
        TurnFacts f;
        if (box_.kind != Maneuver::None)
            f = box_facts_;
        else if (shown(now).kind != Maneuver::None)
            f = last_facts_;   /* held */
        else
            return TurnFacts();
        f.state = route_state();
        return f;
    }
    /* The route's state, as the Guidance service says it now (above). */
    TurnFacts::State route_state() const
    {
        if (state_ == 2)
            return TurnFacts::Guiding;
        if (state_ == 1)
            return TurnFacts::Rerouting;
        return provider_ > 0 ? TurnFacts::Guiding : TurnFacts::StateUnknown;
    }

private:
    void follow()
    {
        if (guiding() == 0)
            last_ = Maneuver();
    }

    Maneuver box_, last_;   /* last_: the box's last manoeuvre */
    TurnFacts box_facts_, last_facts_;   /* each its manoeuvre's: shown only with it */
    int64_t empty_since_ = -1;
    int state_ = -1, provider_ = -1;   /* -1 not known */
};

}  // namespace woc

#endif
