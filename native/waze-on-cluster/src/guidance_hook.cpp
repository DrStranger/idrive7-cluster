// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-19, DrStranger: carplay_facts and each source's facts (the metres
// to the next manoeuvre kept and timed, its angle and side, the route's state, the manoeuvre after it); choose_turn.
#include "guidance_hook.h"

#include <cstring>

#include "guided_card.h"
#include "route_box.h"

namespace woc {

namespace {

/* At most this many CarPlay manoeuvres kept by index, and in a list. */
const size_t kMaxManeuvers = 256, kMaxList = 64;

struct Reader {
    const uint8_t *p;
    size_t n, at;
    bool bad;

    bool take(size_t k) { if (bad || k > n - at) { bad = true; return false; } return true; }
    uint8_t u8() { if (!take(1)) return 0; return p[at++]; }
    uint16_t u16() { if (!take(2)) return 0; uint16_t v = (uint16_t)(p[at] | p[at + 1] << 8); at += 2; return v; }
    uint32_t u32()
    {
        if (!take(4))
            return 0;
        uint32_t v = (uint32_t)p[at] | (uint32_t)p[at + 1] << 8 | (uint32_t)p[at + 2] << 16 | (uint32_t)p[at + 3] << 24;
        at += 4;
        return v;
    }
    std::string str()
    {
        const uint16_t k = u16();
        if (k > 255 || !take(k))
            return bad = true, std::string();
        std::string s(reinterpret_cast<const char *>(p + at), k);
        at += k;
        return s;
    }
};

uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | (uint32_t)p[3]; }

bool blank(const std::string &s) { return s.find_first_not_of(' ') == std::string::npos; }

/* iAP2 ManeuverType */
enum {
    kNoTurn = 0, kLeft = 1, kRight = 2, kStraight = 3, kUTurn = 4, kFollowRoad = 5, kEnterRoundabout = 6,
    kExitRoundabout = 7, kOffRamp = 8, kOnRamp = 9, kArriveEndOfNavigation = 10, kStartRoute = 11,
    kArrive = 12, kKeepLeft = 13, kKeepRight = 14, kEnterFerry = 15, kExitFerry = 16, kChangeFerry = 17,
    kStartRouteWithUTurn = 18, kUTurnAtRoundabout = 19, kLeftAtEnd = 20, kRightAtEnd = 21, kOffRampLeft = 22,
    kOffRampRight = 23, kArriveLeft = 24, kArriveRight = 25, kUTurnWhenPossible = 26, kArriveEndOfDirections = 27,
    kRoundaboutExit1 = 28, kRoundaboutExit19 = 46, kSharpLeft = 47, kSharpRight = 48, kSlightLeft = 49,
    kSlightRight = 50, kChangeHighway = 51, kChangeHighwayLeft = 52, kChangeHighwayRight = 53,
};

const uint16_t kHasType = 1, kHasRoad = 2, kHasDescription = 4, kHasDistance = 8, kHasDistanceText = 16, kHasUnits = 32,
               kHasSide = 64, kHasExitAngle = 256;
const uint16_t kUpdateState = 1, kUpdateDistance = 4, kUpdateDistanceText = 8, kUpdateUnits = 16, kUpdateList = 128;

/* An angle in degrees from -179 to 180. */
int half_turn(int a)
{
    a %= 360;
    return a > 180 ? a - 360 : a <= -180 ? a + 360 : a;
}

/* A roundabout's exit, or a U-turn round one. */
bool roundabout_type(uint8_t type)
{
    return type == kUTurnAtRoundabout || (type >= kRoundaboutExit1 && type <= kRoundaboutExit19);
}

/* The first index of a list, -1 for an empty one. */
int first_of(const std::vector<uint16_t> &list)
{
    return list.empty() ? -1 : list.front();
}

/* routeGuidanceState: 1 route set and 6 proceed to the route guide, 3
 * loading, 4 locating and 5 rerouting find it again; others say nothing. */
TurnFacts::State route_state(const CarPlayUpdate &u)
{
    if (!(u.fields & kUpdateState))
        return TurnFacts::StateUnknown;
    if (u.state == 1 || u.state == 6)
        return TurnFacts::Guiding;
    if (u.state >= 3 && u.state <= 5)
        return TurnFacts::Rerouting;
    return TurnFacts::StateUnknown;
}

}  // namespace

bool decode_hook(const uint8_t *p, size_t n, int *kind, CarPlayUpdate *u, CarPlayManeuver *m, SomeipCall *c)
{
    *kind = 0;
    if (!p || n < 8 || std::memcmp(p, "WOCG", 4) != 0 || p[4] != 1 || p[6] || p[7])
        return false;
    Reader r{p, n, 8, false};
    const int k = p[5];
    if (k == kHookCarPlayUpdate) {
        CarPlayUpdate v;
        v.fields = r.u16();
        v.state = r.u8();
        v.maneuver_state = r.u8();
        v.distance = r.u32();
        v.units = r.u8();
        v.count = r.u16();
        v.distance_text = r.str();
        v.road = r.str();
        const uint16_t len = r.u16();
        if (len > kMaxList)
            return false;
        for (uint16_t i = 0; i < len && !r.bad; i++)
            v.list.push_back(r.u16());
        if (r.bad || r.at != n)
            return false;
        *u = v;
    } else if (k == kHookCarPlayManeuver) {
        CarPlayManeuver v;
        v.fields = r.u16();
        v.index = r.u16();
        v.type = r.u8();
        v.side = r.u8();
        v.junction = r.u8();
        v.exit_angle = (int16_t)r.u16();
        v.distance = r.u32();
        v.units = r.u8();
        v.distance_text = r.str();
        v.road = r.str();
        v.description = r.str();
        const uint8_t len = r.u8();
        if (len > 16)
            return false;
        for (uint8_t i = 0; i < len && !r.bad; i++)
            v.angles.push_back((int16_t)r.u16());
        if (r.bad || r.at != n)
            return false;
        *m = v;
    } else if (k == kHookSomeip) {
        SomeipCall v;
        v.method = r.u16();
        v.version = r.u8();
        r.u8();
        const uint32_t len = r.u32();
        if (r.bad || len != n - r.at)
            return false;
        v.payload.assign(p + r.at, p + n);
        *c = v;
    } else {
        return false;
    }
    *kind = k;
    return true;
}

std::string carplay_distance(const std::string &text, uint8_t units)
{
    if (blank(text))
        return std::string();
    static const char *const names[] = {"km", "mi", "m", "yd", "ft"};
    return units < 5 ? road_text(text) + " " + names[units] : road_text(text);
}

Maneuver carplay_maneuver(const CarPlayManeuver &c)
{
    Maneuver m;
    const bool left_traffic = (c.fields & kHasSide) && c.side == 1;
    switch (c.type) {
    case kNoTurn:
    case kStraight:
    case kFollowRoad:
    case kEnterRoundabout:
    case kExitRoundabout:
    case kStartRoute: m.kind = Maneuver::Straight; break;
    case kLeft:
    case kLeftAtEnd: m.kind = Maneuver::Left; break;
    case kRight:
    case kRightAtEnd: m.kind = Maneuver::Right; break;
    case kSharpLeft: m.kind = Maneuver::SharpLeft; break;
    case kSharpRight: m.kind = Maneuver::SharpRight; break;
    case kSlightLeft: m.kind = Maneuver::SlightLeft; break;
    case kSlightRight: m.kind = Maneuver::SlightRight; break;
    case kUTurn:
    case kStartRouteWithUTurn:
    case kUTurnWhenPossible: m.kind = left_traffic ? Maneuver::UTurnRight : Maneuver::UTurn; break;
    case kKeepLeft:
    case kChangeHighwayLeft: m.kind = Maneuver::KeepLeft; break;
    case kKeepRight:
    case kChangeHighwayRight: m.kind = Maneuver::KeepRight; break;
    case kOffRampLeft: m.kind = Maneuver::ExitLeft; break;
    case kOffRampRight: m.kind = Maneuver::ExitRight; break;
    case kOffRamp: m.kind = left_traffic ? Maneuver::ExitLeft : Maneuver::ExitRight; break;
    case kArriveEndOfNavigation:
    case kArrive:
    case kArriveEndOfDirections: m.kind = Maneuver::Arrive; break;
    case kArriveLeft: m.kind = Maneuver::ArriveLeft; break;
    case kArriveRight: m.kind = Maneuver::ArriveRight; break;
    default:
        if (roundabout_type(c.type)) {
            /* drawn anticlockwise: where traffic keeps right only */
            if (left_traffic) {
                m.kind = Maneuver::Other;
            } else if (c.fields & kHasExitAngle) {
                m.kind = Maneuver::Roundabout;
                m.exit_deg = half_turn(c.exit_angle);
            } else if (c.type == kUTurnAtRoundabout) {
                m.kind = Maneuver::Roundabout;
                m.exit_deg = 180;
            } else {
                m.kind = Maneuver::Other;
            }
        } else {
            m.kind = Maneuver::Other;   /* on and off ferries, motorway entries, a change of motorway */
        }
    }
    if (!(c.fields & kHasType))
        m.kind = Maneuver::Other;
    const std::string road = (c.fields & kHasRoad) && !blank(c.road) ? c.road : (c.fields & kHasDescription) ? c.description : "";
    m.road = road_text(road);
    if (c.fields & kHasDistanceText)
        m.distance = carplay_distance(c.distance_text, (c.fields & kHasUnits) ? c.units : 0xFF);
    return m;
}

TurnFacts carplay_facts(const CarPlayManeuver &c)
{
    TurnFacts f;
    f.kind = carplay_maneuver(c).kind;
    const bool ring = (c.fields & kHasType) && roundabout_type(c.type);
    if (c.fields & kHasExitAngle) {
        f.has_angle = true;
        f.angle = half_turn(c.exit_angle);
    } else if (ring && c.type == kUTurnAtRoundabout) {
        f.has_angle = true;
        f.angle = 180;
    }
    /* where traffic keeps left too, which the card draws as the plain mark */
    if (ring && f.has_angle)
        f.kind = Maneuver::Roundabout;
    if (c.fields & kHasSide)
        f.side = c.side == 0 ? TurnFacts::KeepsRight : c.side == 1 ? TurnFacts::KeepsLeft : TurnFacts::SideUnknown;
    return f;
}

bool PhoneGuidance::on_datagram(const uint8_t *p, size_t n, int pid, int64_t now)
{
    int kind = 0;
    CarPlayUpdate u;
    CarPlayManeuver m;
    SomeipCall c;
    if (!decode_hook(p, n, &kind, &u, &m, &c))
        return false;
    if (kind == kHookCarPlayUpdate || kind == kHookCarPlayManeuver) {
        State &s = src_[CarPlay];
        if (s.pid != pid) {   /* another carplay: nothing of the last one's */
            maneuvers_.clear();
            update_ = CarPlayUpdate();
            metres_known_ = false;
        }
        s.pid = pid;
        s.at = now;
        if (kind == kHookCarPlayUpdate) {
            /* fields an update leaves out keep their last value */
            if (u.fields & kUpdateState)
                update_.state = u.state;
            if (u.fields & kUpdateDistanceText)
                update_.distance_text = u.distance_text;
            if (u.fields & kUpdateUnits)
                update_.units = u.units;
            /* the metres go with the list: one that replaces its first
             * manoeuvre (or empties it) and brings none of its own */
            if ((u.fields & kUpdateList) && !(u.fields & kUpdateDistance) && first_of(update_.list) >= 0 &&
                first_of(u.list) != first_of(update_.list))
                metres_known_ = false;
            if (u.fields & kUpdateList)
                update_.list = u.list;
            if (u.fields & kUpdateDistance) {
                update_.distance = u.distance;
                metres_known_ = true;
                metres_at_ = now;
            }
            update_.fields |= u.fields;
            if (update_.state == 0 || update_.state == 2) {   /* no route, or arrived */
                maneuvers_.clear();
                metres_known_ = false;
            }
        } else if (maneuvers_.size() < kMaxManeuvers || maneuvers_.count(m.index)) {
            maneuvers_[m.index] = m;
        }
        s.guiding = (update_.fields & kUpdateState) && update_.state != 0 && update_.state != 2;
        rebuild_carplay();
        return true;
    }
    State &s = src_[AndroidAuto];
    s.pid = pid;
    s.at = now;
    if (c.method == 9) {   /* setGuidanceState: u32 the state (0 inactive), u32 the provider */
        if (c.payload.size() >= 4 && be32(c.payload.data()) == 0) {
            s.guiding = false;
            s.list.clear();
            s.facts = TurnFacts();
        }
    } else if (c.method == 11 || c.method == 13) {
        std::vector<RouteBoxEvent> events;
        if (parse_event_list(c.payload.data(), c.payload.size(), &events)) {
            s.list.clear();
            std::vector<RouteBoxEvent> shown;   /* the list's, empty slots left out */
            for (const RouteBoxEvent &e : events) {
                const Maneuver x = event_maneuver(e);
                if (x.kind != Maneuver::None) {
                    s.list.push_back(x);
                    shown.push_back(e);
                }
            }
            s.guiding = true;
            s.facts = route_box_facts(shown, now);
            if (s.facts.kind != Maneuver::None)
                s.facts.state = TurnFacts::Guiding;   /* while its list is set */
        }
    }
    return true;
}

void PhoneGuidance::rebuild_carplay()
{
    State &s = src_[CarPlay];
    s.list.clear();
    s.facts = TurnFacts();
    if (!s.guiding)
        return;
    const CarPlayManeuver *first = nullptr, *second = nullptr;
    for (size_t i = 0; i < update_.list.size(); i++) {
        const auto it = maneuvers_.find(update_.list[i]);
        if (it == maneuvers_.end())
            break;   /* not described yet: the list ends before it */
        Maneuver m = carplay_maneuver(it->second);
        if (i == 0)
            m.distance = (update_.fields & kUpdateDistanceText)
                             ? carplay_distance(update_.distance_text, (update_.fields & kUpdateUnits) ? update_.units : 0xFF)
                             : std::string();
        s.list.push_back(m);
        if (i == 0)
            first = &it->second;
        else if (i == 1)
            second = &it->second;
    }
    if (!first)
        return;
    TurnFacts f = carplay_facts(*first);
    if (metres_known_) {
        f.metres = update_.distance;
        f.exact = true;
        f.metres_at = metres_at_;
    }
    f.state = route_state(update_);
    if (second) {
        f.next = carplay_facts(*second).kind;
        if (second->fields & kHasDistance)
            f.next_gap = second->distance;
    }
    s.facts = f;
}

int PhoneGuidance::pick(int provider) const
{
    if (provider == 1)
        return active(CarPlay) ? CarPlay : -1;
    if (provider == 2)
        return active(AndroidAuto) ? AndroidAuto : -1;
    return -1;
}

int choose_turn(const PhoneGuidance &phone, const GuidedCard &card, int64_t now, Maneuver *m, TurnFacts *f)
{
    const int source = phone.pick(card.provider());
    if (source >= 0) {
        const PhoneGuidance::Source s = (PhoneGuidance::Source)source;
        const std::vector<Maneuver> &list = phone.list(s);
        *m = list.empty() ? Maneuver() : list.front();
        *f = phone.facts(s);   /* none while its list is empty */
    } else {
        *m = card.shown(now);
        *f = card.shown_facts(now);
    }
    return source;
}

}  // namespace woc
