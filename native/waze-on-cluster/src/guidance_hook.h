// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-19, DrStranger: what each phone's guidance says beyond the card
// (carplay_facts, PhoneGuidance::facts: the metres to the next manoeuvre, its angle and the side traffic keeps to,
// the route's state, the manoeuvre after it), for the status line's turn fields of format 2; choose_turn, the card's
// manoeuvre and those facts each pass, the phone's or the route box's.
/* The phone's own route guidance, as libwocpatch's hooks in carplay and
 * aapd send it (preload/wocpatch.c, "The phone's guidance"): one datagram
 * each time the phone's navigation passes it on, decoded here into the turn
 * card's manoeuvres. guidance_link.h receives the datagrams.
 *
 * A datagram is "WOCG", version 1, its kind, two bytes 0, then, little-
 * endian (a string a u16 length and its bytes):
 *
 *   1  CarPlay's RouteGuidanceUpdate (iAP2): u16 which fields came (bit 0
 *      routeGuidanceState, 1 maneuverState, 2 distanceToNextManeuver, 3 its
 *      display string, 4 its units, 5 currentRoadName, 6
 *      routeGuidanceManeuverCount, 7 routeGuidanceManeuverCurrentList), u8
 *      the state, u8 maneuverState, u32 the distance in metres, u8 the
 *      units, u16 the count, string the distance as shown, string the road,
 *      u16 n and n u16 indices of the current list.
 *   2  CarPlay's RouteGuidanceManeuverInformation: u16 which fields came
 *      (bit 0 maneuverType, 1 afterManeuverRoadName, 2 maneuverDescription,
 *      3 distanceBetweenManeuver, 4 its display string, 5 its units, 6
 *      drivingSide, 7 junctionType, 8 junctionElementExitAngle), u16 its
 *      index, u8 the type, u8 drivingSide, u8 junctionType, s16 the exit angle, u32 the distance, u8 the units,
 *      strings the distance as shown, the road and the description, u8 n
 *      and n s16 junction angles.
 *   3  A ProjectedModeGuiding (0xFB35) request aapd sends: u16 its method
 *      (9 setGuidanceState, 11 addEventsOnRoute, 13 updateEventsOnRoute), u8
 *      the interface's major version, u8 0, u32 the payload's length and
 *      the payload as vsomeip sends it.
 *
 * CarPlay's manoeuvres are the current list's, in order, each from its
 * RouteGuidanceManeuverInformation; the first one's distance is the
 * update's distance to the next manoeuvre, each later one's its distance
 * from the one before. Android Auto's are the events of the last
 * addEventsOnRoute or updateEventsOnRoute (route_box.h), each with its own
 * distance; setGuidanceState inactive (0) empties them.
 *
 * Beyond the card, for the status line (turn_card.h TurnFacts): CarPlay's
 * metres to the next manoeuvre are the update's distanceToNextManeuver
 * (its field bit 2), kept over updates without it, gone with the list (no
 * route, arrived, its process gone, or a list that replaces or empties its
 * first manoeuvre with no metres of its own in the same update), and timed
 * by the datagram that brought them; the first manoeuvre's junctionElementExitAngle
 * and drivingSide; the route's state, routeGuidanceState 1 and 6 guiding, 3,
 * 4 and 5 finding the route again; the list's second manoeuvre with its
 * distanceBetweenManeuver (bit 3). Android Auto's are its events' as the
 * route box's (route_box_facts), timed by their datagram, guiding while
 * there is a list. */
#ifndef WOC_GUIDANCE_HOOK_H
#define WOC_GUIDANCE_HOOK_H

#include <stddef.h>
#include <stdint.h>

#include <map>
#include <string>
#include <vector>

#include "turn_card.h"

namespace woc {

class GuidedCard;

const int kHookCarPlayUpdate = 1, kHookCarPlayManeuver = 2, kHookSomeip = 3;

struct CarPlayUpdate {
    uint16_t fields = 0;
    uint8_t state = 0;            /* routeGuidanceState: 0 no route, 1 set, 2 arrived, 3 loading, 4 locating, 5 rerouting, 6 proceed to route */
    uint8_t maneuver_state = 0;
    uint32_t distance = 0;        /* metres to the next manoeuvre */
    uint8_t units = 0;            /* 0 km, 1 miles, 2 m, 3 yards, 4 feet */
    uint16_t count = 0;
    std::string distance_text;    /* as the phone shows it: "300", "1.5" */
    std::string road;
    std::vector<uint16_t> list;   /* the current list's indices */
};

struct CarPlayManeuver {
    uint16_t fields = 0;
    uint16_t index = 0;
    uint8_t type = 0;             /* iAP2 ManeuverType */
    uint8_t side = 0;             /* drivingSide: 0 traffic keeps right, 1 left */
    uint8_t junction = 0;         /* junctionType: 0 intersection, 1 roundabout */
    int16_t exit_angle = 0;       /* degrees from straight ahead, the right positive */
    uint32_t distance = 0;
    uint8_t units = 0;
    std::string distance_text, road, description;
    std::vector<int16_t> angles;
};

struct SomeipCall {
    uint16_t method = 0;
    uint8_t version = 0;
    std::vector<uint8_t> payload;
};

/* One datagram; false (and the kind 0) for one that is not a version 1
 * datagram of a known kind laid out whole. */
bool decode_hook(const uint8_t *p, size_t n, int *kind, CarPlayUpdate *u, CarPlayManeuver *m, SomeipCall *c);

/* CarPlay's manoeuvre as the card draws it, the way carplay converts it for
 * BMW's navigation; Maneuver::Other where the card has no arrow for it. */
Maneuver carplay_maneuver(const CarPlayManeuver &m);
/* A distance as the card shows it: "300 m", "1.5 km"; "" for a blank one. */
std::string carplay_distance(const std::string &text, uint8_t units);
/* What CarPlay's manoeuvre says beyond the card: its kind as
 * carplay_maneuver's, but a roundabout where traffic keeps left too (with an
 * exit angle, or a U-turn round it); the angle of the road it leads to, its
 * junctionElementExitAngle from -179 to 180 (a U-turn round a roundabout
 * without one: 180); the side traffic keeps to, its drivingSide (0 right, 1
 * left). No metres, no state, no next: the update's (PhoneGuidance::facts). */
TurnFacts carplay_facts(const CarPlayManeuver &m);

/* What the hooks said, each phone's on its own. */
class PhoneGuidance {
public:
    enum Source { CarPlay = 0, AndroidAuto = 1 };

    /* A datagram from the process pid at now (ms); false if it was not one. */
    bool on_datagram(const uint8_t *p, size_t n, int pid, int64_t now);
    /* The process that sent a source's last datagram is gone: it says
     * nothing from now on. */
    void gone(Source s)
    {
        src_[s] = State();
        if (s == CarPlay) {
            update_ = CarPlayUpdate();
            maneuvers_.clear();
        }
    }

    /* Whether a source speaks for the card: its process sent a datagram
     * and said a route is set (CarPlay's routeGuidanceState neither no
     * route nor arrived; Android Auto: a list of events since its
     * guidance state was last inactive). */
    bool active(Source s) const { return src_[s].pid > 0 && src_[s].guiding; }
    int pid(Source s) const { return src_[s].pid; }
    /* The source whose manoeuvre the card shows for guidingProvider
     * provider: 1 CarPlay's, 2 Android Auto's, each only while it is
     * active. -1: none (any other provider, or not known), the card falls
     * back to the navigation's route box. */
    int pick(int provider) const;
    /* A source's manoeuvres, the next first (none while it guides nowhere). */
    const std::vector<Maneuver> &list(Source s) const { return src_[s].list; }
    /* What it says of the next one beyond the card (above); kind None while
     * its list is empty. */
    const TurnFacts &facts(Source s) const { return src_[s].facts; }

private:
    struct State {
        int pid = 0;
        bool guiding = false;
        int64_t at = 0;
        std::vector<Maneuver> list;
        TurnFacts facts;   /* of list's first */
    };
    void rebuild_carplay();

    State src_[2];
    CarPlayUpdate update_;
    bool metres_known_ = false;   /* update_.distance came and holds (another pid: not) */
    int64_t metres_at_ = 0;       /* the datagram that brought it */
    std::map<uint16_t, CarPlayManeuver> maneuvers_;
};

/* The card's manoeuvre at now and what the navigation says of it beyond the
 * card, each pass (guidance_link.h take): the phone's own while its hook
 * speaks for the card (phone.pick for the box's guidingProvider), its
 * list's first and PhoneGuidance::facts; else the route box's, as the card
 * holds it (guided_card.h shown, shown_facts with the route's state). The
 * source: PhoneGuidance::CarPlay or AndroidAuto, -1 the route box. Without
 * a manoeuvre (kind None) the facts are none too. */
int choose_turn(const PhoneGuidance &phone, const GuidedCard &card, int64_t now, Maneuver *m, TurnFacts *f);

}  // namespace woc

#endif
