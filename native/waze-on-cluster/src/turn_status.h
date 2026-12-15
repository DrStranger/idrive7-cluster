// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* The status line's turn fields (control.h, README.md "Turn card"): the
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
 * Every field in every status line of the render, in this order. */
#ifndef WOC_TURN_STATUS_H
#define WOC_TURN_STATUS_H

#include <stdint.h>

#include <string>

#include "turn_card.h"

namespace woc {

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
               ",\"turn_age_ms\":" + std::to_string(age);
    }

private:
    Maneuver m_;
    int64_t at_ = 0;
};

}  // namespace woc

#endif
