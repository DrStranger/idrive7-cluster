// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* The status line's turn fields (control.h, README.md "Turn fields"): the
 * navigation's next manoeuvre as the turn card gets it (guidance_link.h:
 * the phone's own guidance from its hook, else the BMW navigation's route
 * box), for another app that draws its own turn sign (a Cat Clusters
 * theme reads them from status.json). Never the app's example
 * (card_choice.h), never a road name:
 *
 *   "turn"           its kind as the control socket names it (turn_card.h,
 *                    maneuver_kind_name), "none" without one
 *   "turn_exit_deg"  a roundabout's exit, degrees clockwise from straight
 *                    ahead (0 for any other kind, and none)
 *   "turn_dist"      the distance as shown ("200 m", "1,5 km"), "" none
 *   "turn_src"       whose it is: "carplay" or "aa" (a phone's hook), "bmw"
 *                    (the route box), "" none
 *   "turn_age_ms"    ms since it was last set or confirmed, -1 none: the
 *                    main loop confirms it each pass while the navigation
 *                    link still holds it (a few ms while the render runs),
 *                    so a status written long ago says so to its reader.
 *
 * Format 2 adds, after them, what the navigation says beyond the card
 * (turn_card.h TurnFacts); the five above keep their meaning and values:
 *
 *   "turn_v"         the format: 2 (a line without it is format 1)
 *   "turn_kind"      the kind as "turn" names it, but "roundabout" for a
 *                    roundabout where traffic keeps left ("turn" "other")
 *   "turn_m"         metres to it, -1 not known
 *   "turn_m_exact"   1: the phone's own metres (CarPlay); 0: read from the
 *                    distance shown, or none
 *   "turn_m_age_ms"  ms since the render had those metres, -1 none
 *   "turn_angle"     the road it leads to, degrees clockwise from straight
 *                    ahead (-179..180), any kind; a roundabout's exit (its
 *                    "turn_exit_deg" where that one is set); null not known
 *   "turn_side"      the side traffic keeps to: "right", "left", "" not known
 *   "route_state"    "guiding", "rerouting" (finding the route again), ""
 *                    not known: CarPlay's routeGuidanceState; the route
 *                    box's guidanceState, else its guidingProvider;
 *                    Android Auto's guiding while it has a list of events,
 *                    never rerouting
 *   "turn2"          the manoeuvre after it, as "turn_kind" names it, "none"
 *   "turn2_gap_m"    metres from the next manoeuvre to that one, -1 not known
 *
 * Without a manoeuvre each has its value for none. A later format only adds
 * fields after these and raises "turn_v".
 *
 * Every field in every status line of the render, in this order. */
#ifndef WOC_TURN_STATUS_H
#define WOC_TURN_STATUS_H

#include <stdint.h>

#include <string>

#include "turn_card.h"

namespace woc {

const int kTurnFormat = 2;

class TurnStatus {
public:
    /* The navigation's manoeuvre at now (kind None: none). */
    void set(const Maneuver &m, int64_t now)
    {
        m_ = m;
        at_ = now;
    }
    /* Still the navigation's at now (each pass of the main loop). */
    void confirm(int64_t now)
    {
        if (m_.kind != Maneuver::None)
            at_ = now;
    }
    /* What the navigation says of it beyond the card (GuidanceLink::take),
     * each pass; none of it is said without a manoeuvre. A kind None in f:
     * the card's own kind. */
    void set_facts(const TurnFacts &f) { f_ = f; }
    const Maneuver &maneuver() const { return m_; }

    /* The fields, each after a comma, at now: source as GuidanceLink::source()
     * says (0 CarPlay, 1 Android Auto, else the route box); escape writes a
     * JSON string (control.h json_escape). */
    std::string fields(int source, int64_t now, std::string (*escape)(const std::string &)) const
    {
        const bool none = m_.kind == Maneuver::None;
        const char *src = none ? "" : source == 0 ? "carplay" : source == 1 ? "aa" : "bmw";
        const long long age = none ? -1 : now >= at_ ? (long long)(now - at_) : 0;
        return std::string(",\"turn\":") + escape(maneuver_kind_name(m_.kind)) +
               ",\"turn_exit_deg\":" + std::to_string(none || m_.kind != Maneuver::Roundabout ? 0 : m_.exit_deg) +
               ",\"turn_dist\":" + escape(none ? std::string() : m_.distance) + ",\"turn_src\":" + escape(src) +
               ",\"turn_age_ms\":" + std::to_string(age) + facts_fields(now, escape);
    }

private:
    /* Format 2's fields (above), at now. */
    std::string facts_fields(int64_t now, std::string (*escape)(const std::string &)) const
    {
        const bool none = m_.kind == Maneuver::None;
        const TurnFacts f = none ? TurnFacts() : f_;
        const Maneuver::Kind kind = none ? Maneuver::None : f.kind != Maneuver::None ? f.kind : m_.kind;
        const bool metres = f.metres >= 0;
        const long long metres_age = !metres ? -1 : now >= f.metres_at ? (long long)(now - f.metres_at) : 0;
        /* a roundabout's exit as turn_exit_deg has it, whatever else came */
        std::string angle = "null";
        if (!none && m_.kind == Maneuver::Roundabout)
            angle = std::to_string(m_.exit_deg);
        else if (f.has_angle)
            angle = std::to_string(f.angle);
        const char *side = f.side == TurnFacts::KeepsRight ? "right" : f.side == TurnFacts::KeepsLeft ? "left" : "";
        const char *state = f.state == TurnFacts::Guiding ? "guiding" : f.state == TurnFacts::Rerouting ? "rerouting" : "";
        const bool next = f.next != Maneuver::None;
        return ",\"turn_v\":" + std::to_string(kTurnFormat) + ",\"turn_kind\":" + escape(maneuver_kind_name(kind)) +
               ",\"turn_m\":" + std::to_string(metres ? (long long)f.metres : -1LL) +
               ",\"turn_m_exact\":" + (metres && f.exact ? "1" : "0") +
               ",\"turn_m_age_ms\":" + std::to_string(metres_age) + ",\"turn_angle\":" + angle +
               ",\"turn_side\":" + escape(side) + ",\"route_state\":" + escape(state) +
               ",\"turn2\":" + escape(maneuver_kind_name(f.next)) +
               ",\"turn2_gap_m\":" + std::to_string(next && f.next_gap >= 0 ? (long long)f.next_gap : -1LL);
    }

    Maneuver m_;
    TurnFacts f_;
    int64_t at_ = 0;
};

/* One pass of main.cpp's loop for the turn: the navigation's manoeuvre
 * handed on when it changed, and what it says of it beyond the card each
 * pass, both from the one take(). Link: GuidanceLink (take also subscribes
 * once due), or a test's fake with take(Maneuver *, TurnFacts *); Out:
 * main.cpp's server, or a fake with set_guided(m) and set_turn_facts(f). */
template <class Link, class Out>
void turn_pass(Link &link, Out &out)
{
    Maneuver m;
    TurnFacts f;
    if (link.take(&m, &f))
        out.set_guided(m);
    out.set_turn_facts(f);
}

}  // namespace woc

#endif
