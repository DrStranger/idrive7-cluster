// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-19, DrStranger: what the box says beyond the card (B1-B9: an
// event's metres, a roundabout's exit and side where traffic keeps left or right, the next event and the metres
// between, held with the card, the route's state by the Guidance service; B10: a notification's events set on the
// card as one, set_box_events).
/* Host test of the navigation's route box (route_box.h), on payloads laid
 * out byte for byte as a car sent them (made-up roads): a screen's events
 * in order, empty slots included, and the other screens' left out; a
 * payload without the cluster's screen saying nothing of it, and one with
 * it and empty slots only saying there is no manoeuvre; each turn's
 * direction, a fork's side, a roundabout's exit and the destination's side
 * as the card's arrow, and the plain mark for a kind or direction not known;
 * the distance's text and unit, metres and kilometres; a
 * text's length never taken for its direction; the list mid-rebuild
 * keeping the card; cut, garbled and
 * implausible input read without a fault and without inventing events; the
 * card held through the box's empty spells while the navigation guides, as
 * its guidanceState or guidingProvider says, for CarPlay, Android Auto and
 * BMW's own route (guided_card.h). Beyond the card (B1-B9, turn_card.h
 * TurnFacts): the metres a distance says by its unit, a decimal comma or
 * point; a roundabout's exit and the side traffic keeps to, a ring where it
 * keeps left too (the card's plain mark); the next non-empty event and the
 * metres between; held and timed with the card's manoeuvre; the route's
 * state from guidanceState and guidingProvider; a notification's payload
 * set on the card end to end, its facts with its manoeuvre (B10). */
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "guided_card.h"
#include "event_payload.h"
#include "route_box.h"

using namespace woc;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

using namespace woc_test;

namespace {

bool parse(const Payload &p, const std::string &screen, std::vector<RouteBoxEvent> *e)
{
    return parse_route_box(p.b.data(), p.b.size(), screen, e);
}

}  // namespace

int main()
{
    std::vector<RouteBoxEvent> e;
    Maneuver m;

    ok("an empty slot is the 37 bytes a car sends, a turn's head its 60 after the text",
       empty_slot().b.size() == 8 + 37 && turn("0", 4, "R. Exemplo", 7).b.size() == 8 + 144);
    ok("and as a car sends them, a fork 60 after the text, a roundabout 59",
       fork("0", 4, "R. Exemplo", 2).b.size() == 8 + 144 && roundabout("0", 4, "R. Exemplo", 270, 3).b.size() == 8 + 143);
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), turn(" ", 0, "Rua Seguinte", 2, 1),
                                           empty_slot()});
        const bool named = parse(p, kClusterRouteBox, &e);
        ok("the cluster's screen: named, its three slots in order", named && e.size() == 3 &&
                                                                       e[0].kind == kRouteBoxTurn &&
                                                                       e[2].kind == kRouteBoxEmpty);
        ok("the next turn: its distance, unit, text and direction",
           e.size() == 3 && e[0].distance == "300" && e[0].unit == 4 && e[0].text == "Rua Exemplo" && e[0].direction == 5);
        ok("the one after it: a blank distance, its own direction",
           e.size() == 3 && e[1].distance == " " && e[1].unit == 0 && e[1].text == "Rua Seguinte" && e[1].direction == 2);
        ok("the card: a right, 300 m, the road",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Right && m.distance == "300 m" && m.road == "Rua Exemplo");
    }
    {
        /* a 15-letter road: the direction is not read from its string's
         * length field (31) */
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {turn("80", 4, "Rua Quinze Ltrs", 2)});
        parse(p, kClusterRouteBox, &e);
        ok("a text's length is not its direction: a 15-letter road on the left is a left",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Left);
    }
    {
        const Maneuver::Kind want[] = {Maneuver::Straight,    Maneuver::Left,       Maneuver::SlightLeft,
                                       Maneuver::SharpLeft,   Maneuver::Right,      Maneuver::SlightRight,
                                       Maneuver::SharpRight,  Maneuver::UTurn,      Maneuver::UTurn};
        bool all = true;
        for (uint32_t d = 1; d <= 9; d++) {
            Payload p;
            p.u32(0).screen(kClusterRouteBox, {turn("100", 4, "Rua Exemplo", d)});
            parse(p, kClusterRouteBox, &e);
            all = all && route_box_maneuver(e, &m) && m.kind == want[d - 1] && event_known(kRouteBoxTurn, d);
        }
        ok("turn directions 1 to 9: straight, left, slight left, sharp left, right, slight right, sharp right, "
           "U-turn, and 9 the U-turn a drive where traffic keeps right had",
           all);
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {destination("100", 4, "Casa de Teste", 2), empty_slot(), empty_slot()});
        parse(p, kClusterRouteBox, &e);
        ok("the destination ahead: the flag, its distance and name",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Arrive && m.distance == "100 m" && m.road == "Casa de Teste");
        ok("the destination's sides",
           kind_of_event(kRouteBoxDestination, 1) == Maneuver::ArriveLeft &&
               kind_of_event(kRouteBoxDestination, 3) == Maneuver::ArriveRight &&
               event_known(kRouteBoxDestination, 3) && !event_known(kRouteBoxDestination, 9) &&
               kind_of_event(kRouteBoxDestination, 9) == Maneuver::Arrive);
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {turn("", 0, "rumo a Rua Exemplo", 1), turn(" ", 0, "Av. Seguinte", 5, 1)});
        parse(p, kClusterRouteBox, &e);
        ok("\"towards\" with no distance: straight on, no distance",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Straight && m.distance.empty());
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {fork("1,5", 1, "em dire\xC3\xA7\xC3\xA3o a Cidade Exemplo", 2), empty_slot()});
        parse(p, kClusterRouteBox, &e);
        ok("a fork's 2: keep right, its kilometres",
           route_box_maneuver(e, &m) && m.kind == Maneuver::KeepRight && m.distance == "1,5 km" &&
               m.road == "em dire\xC3\xA7\xC3\xA3o a Cidade Exemplo");
        Payload two;
        two.u32(0).screen(kClusterRouteBox, {fork("1,5", 1, "em dire\xC3\xA7\xC3\xA3o a Cidade A  Cidade B", 2)});
        parse(two, kClusterRouteBox, &e);
        ok("two names two spaces apart: joined by a middle dot on the card, the event's text as sent",
           route_box_maneuver(e, &m) && m.road == "em dire\xC3\xA7\xC3\xA3o a Cidade A \xC2\xB7 Cidade B" &&
               e[0].text == "em dire\xC3\xA7\xC3\xA3o a Cidade A  Cidade B");
        const struct { const char *sent, *shown; } roads[] = {
            {"  Rua Exemplo ", "Rua Exemplo"}, {"A   B", "A \xC2\xB7 B"}, {"Ponte  Av. Exemplo  Centro", "Ponte \xC2\xB7 Av. Exemplo \xC2\xB7 Centro"},
            {"   ", ""}, {"Rua de Uma Palavra So", "Rua de Uma Palavra So"}};
        bool all = true;
        for (const auto &r : roads) {
            Payload q;
            q.u32(0).screen(kClusterRouteBox, {turn("100", 4, r.sent, 5)});
            parse(q, kClusterRouteBox, &e);
            all = all && route_box_maneuver(e, &m) && m.road == r.shown;
        }
        ok("the road's ends' spaces dropped, a run of spaces one dot, single spaces kept", all);
        ok("a fork's 1 keep left, 1 and 2 known, others the plain mark",
           kind_of_event(kRouteBoxFork, 1) == Maneuver::KeepLeft && event_known(kRouteBoxFork, 1) &&
               event_known(kRouteBoxFork, 2) && kind_of_event(kRouteBoxFork, 3) == Maneuver::Other &&
               !event_known(kRouteBoxFork, 3));
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {roundabout("200", 4, "Rua Exemplo", 270, 3), turn(" ", 0, "Rua Seguinte", 5, 1)});
        parse(p, kClusterRouteBox, &e);
        ok("a roundabout: its exit's angle and number, the u32 after them, not taken for a direction",
           e.size() == 2 && e[0].exit_angle == 270 && e[0].exit_number == 3 && e[0].direction == 2 &&
               e[1].direction == 5 && e[1].text == "Rua Seguinte");
        ok("by the third exit at 270: the ring, its exit to the left (-90), the road and distance",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Roundabout && m.exit_deg == -90 && m.road == "Rua Exemplo" &&
               m.distance == "200 m" && event_known(kRouteBoxRoundabout, 2));
        const struct { uint16_t angle; uint8_t exit; int deg; } exits[] = {{360, 2, 0}, {90, 1, 90}, {180, 0, 180},
                                                                           {225, 4, -135}, {1, 1, 1}};
        bool all = true;
        for (const auto &x : exits) {
            Payload q;
            q.u32(0).screen(kClusterRouteBox, {roundabout("50", 4, "Rua Exemplo", x.angle, x.exit)});
            parse(q, kClusterRouteBox, &e);
            all = all && route_box_maneuver(e, &m) && m.kind == Maneuver::Roundabout && m.exit_deg == x.deg;
        }
        ok("its exits: 360 straight on (0), 90 right, 180 a U-turn round it, 225 back left (-135), 1", all);
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {roundabout("50", 4, "Rua Exemplo", 270, 3, 1)});
        parse(p, kClusterRouteBox, &e);
        ok("a roundabout not as where traffic keeps right: the plain mark, not known",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Other && !event_known(kRouteBoxRoundabout, 1));
        Payload z;
        z.u32(0).screen(kClusterRouteBox, {roundabout("50", 4, "Rua Exemplo", 0, 1)});
        parse(z, kClusterRouteBox, &e);
        ok("a roundabout with no angle (0): the plain mark", route_box_maneuver(e, &m) && m.kind == Maneuver::Other);
        Payload big;
        big.u32(0).screen(kClusterRouteBox, {roundabout("50", 4, "Rua Exemplo", 400, 1)});
        parse(big, kClusterRouteBox, &e);
        ok("an angle past 360: the plain mark", route_box_maneuver(e, &m) && m.kind == Maneuver::Other);
        /* its own 4, 1 missing: the angle not trusted */
        Payload d = head("50", 4, "Rua Exemplo", 2);
        d.u8(0x01).u8(0x0E).u8(3).u32(2).u32(9).u32(9).zeros(4);
        Payload q;
        q.u32(0).screen(kClusterRouteBox, {event(kRouteBoxRoundabout, d)});
        parse(q, kClusterRouteBox, &e);
        ok("a roundabout without its marks after the exit: no angle, the plain mark",
           e.size() == 1 && e[0].exit_angle == 0 && e[0].direction == 0 && route_box_maneuver(e, &m) &&
               m.kind == Maneuver::Other);
        Payload whole;
        whole.u32(0).screen(kClusterRouteBox, {roundabout("200", 4, "Rua Exemplo", 360, 2), fork(" ", 0, "Rua Seguinte", 1, 1)});
        bool fine = true;
        for (size_t n = 0; n <= whole.b.size(); n++) {
            parse_route_box(whole.b.data(), n, kClusterRouteBox, &e);
            fine = fine && e.size() <= 2 && (e.empty() || e[0].exit_angle == 0 || e[0].exit_angle == 360);
        }
        ok("a roundabout and a fork: every length read without a fault", fine);
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {event(3, head("200", 4, "Esta\xC3\xA7\xC3\xA3o Exemplo", 2))});
        parse(p, kClusterRouteBox, &e);
        ok("a kind not known yet: the plain mark, its text as sent, accents and all",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Other && m.road == "Esta\xC3\xA7\xC3\xA3o Exemplo" &&
               m.distance == "200 m" && !event_known(3, 0));
        ok("a direction not known yet: the plain mark",
           kind_of_event(kRouteBoxTurn, 10) == Maneuver::Other && !event_known(kRouteBoxTurn, 10) &&
               !event_known(kRouteBoxTurn, 0));
    }
    {
        Payload p;
        p.u32(0)
            .screen("CID.WidgetRB.Big", {turn("", 0, "Rumo a Rua Exemplo", 1)})
            .screen(kClusterRouteBox, {turn("60", 4, "Rua Diagonal", 7)})
            .screen("HUD.RB.All", {});
        parse(p, kClusterRouteBox, &e);
        ok("three screens: only the cluster's event", e.size() == 1 && e[0].text == "Rua Diagonal" && e[0].direction == 7);
        parse(p, "CID.WidgetRB.Big", &e);
        ok("and the central display's, asked for, only its own", e.size() == 1 && e[0].text == "Rumo a Rua Exemplo");
        const bool hud = parse(p, "HUD.RB.All", &e);
        ok("a screen named with no events: none, no card", hud && e.empty() && route_box_maneuver(e, &m) &&
                                                               m.kind == Maneuver::None);
    }
    {
        Payload p;
        p.u32(0).screen("CID.WidgetRB.Big", {turn("200", 4, "Rua Exemplo", 5)});
        ok("no cluster screen in the payload: it says nothing of it", !parse(p, kClusterRouteBox, &e) && e.empty());
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {empty_slot(), empty_slot(), empty_slot()});
        ok("empty slots only: no manoeuvre",
           parse(p, kClusterRouteBox, &e) && e.size() == 3 && route_box_maneuver(e, &m) && m.kind == Maneuver::None);
        Payload q;
        q.u32(0).screen(kClusterRouteBox, {empty_slot(), turn(" ", 0, "Rua Seguinte", 5, 1), empty_slot()});
        parse(q, kClusterRouteBox, &e);
        Maneuver kept;
        kept.kind = Maneuver::Left;
        ok("the first slot empty and a later one not (the list mid-rebuild): the card keeps its own",
           !route_box_maneuver(e, &kept) && kept.kind == Maneuver::Left);
    }
    {
        /* the group after the text missing: no direction read */
        Payload d = head("300", 4, "Rua Exemplo", 2);
        d.b.resize(d.b.size() - 28);
        d.zeros(28);
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {event(kRouteBoxTurn, d.u32(5).u32(4).u32(1).zeros(8))});
        parse(p, kClusterRouteBox, &e);
        ok("a turn without its marks after the text: no direction, the plain mark",
           e.size() == 1 && e[0].direction == 0 && route_box_maneuver(e, &m) && m.kind == Maneuver::Other);
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), turn("90", 4, "Rua Seguinte", 2, 1)});
        /* cut in the middle of the second event */
        Payload cut = p;
        cut.b.resize(p.b.size() - 40);
        parse(cut, kClusterRouteBox, &e);
        ok("cut short: the event before the cut, nothing invented",
           e.size() == 1 && e[0].text == "Rua Exemplo" && e[0].direction == 5);
        bool fine = true;
        for (size_t n = 0; n <= p.b.size(); n++) {
            parse_route_box(p.b.data(), n, kClusterRouteBox, &e);
            fine = fine && e.size() <= 2 && (e.empty() || e[0].text.empty() || e[0].text == "Rua Exemplo");
        }
        ok("every length of it read without a fault", fine);
        /* an event's length past the screen's bytes */
        Payload bad;
        bad.u32(0).str(kClusterRouteBox).u32(2).u32(0).u32(0).u8(1).u32(20).u32(0x7FFFFFF0).u32(2).zeros(12);
        ok("an event longer than its screen: none", parse(bad, kClusterRouteBox, &e) && e.empty());
        std::vector<uint8_t> noise(4096);
        uint32_t x = 12345;
        for (uint8_t &c : noise) {
            x = x * 1103515245u + 12345u;
            c = (uint8_t)(x >> 16);
        }
        ok("noise: nothing", !parse_route_box(noise.data(), noise.size(), kClusterRouteBox, &e) && e.empty());
        ok("nothing at all: nothing", !parse_route_box(nullptr, 0, kClusterRouteBox, &e) && e.empty());
    }

    /* the card while the navigation guides (guided_card.h) */
    {
        Maneuver out, right;
        out.kind = Maneuver::Straight;   /* the way out: no distance */
        out.road = "em dire\xC3\xA7\xC3\xA3o a Rua Exemplo";
        right.kind = Maneuver::Right;
        right.distance = "20 m";
        right.road = "Rua Seguinte";
        GuidedCard g;
        g.set_box(out, 1000);
        g.set_box(Maneuver(), 1022);
        ok("guiding not known: an empty box is no card at once", g.shown(1022).kind == Maneuver::None);
        GuidedCard c;
        c.set_provider(1);   /* CarPlay's guidance */
        c.set_box(out, 1000);
        ok("guiding: the box's manoeuvre", c.shown(1000) == out);
        c.set_box(Maneuver(), 1022);
        ok("the box empty after the way out (no distance): held while guiding, 47 s on too",
           c.shown(1022) == out && c.shown(1022 + 47000) == out);
        c.set_box(right, 48000);
        ok("the first turn once the box has it", c.shown(48000) == right);
        c.set_box(Maneuver(), 50000);
        ok("one with a distance, the box empty while guiding: held a moment (a recalculation)",
           c.shown(50000 + GuidedCard::kGraceMs - 1) == right);
        ok("then gone (passed)", c.shown(50000 + GuidedCard::kGraceMs).kind == Maneuver::None);
        c.set_box(right, 51000);
        ok("a box again within the moment: no gap", c.shown(51000) == right);
        c.set_box(out, 60000);
        c.set_box(Maneuver(), 60010);
        c.set_provider(0);
        ok("CarPlay's guidance ended (arrived, cancelled): no card at once", c.shown(60010).kind == Maneuver::None);
        c.set_provider(1);
        ok("on again for another route, the box still empty: nothing from before",
           c.shown(70000).kind == Maneuver::None);
        GuidedCard d;
        d.set_box(out, 1000);
        d.set_provider(1);
        d.set_box(Maneuver(), 1022);
        ok("guiding on a few ms after the box's first: the way out held", d.shown(5000) == out);
        d.set_state(-1);
        d.set_provider(-1);
        ok("the Guidance service gone: not known again, an empty box no card", d.shown(5000).kind == Maneuver::None);
        GuidedCard e;
        e.set_provider(1);
        e.set_box(out, 1000);
        e.clear_box();
        ok("the route box's service gone while guiding: the way out not held", e.guiding() == 1 && e.shown(1001).kind == Maneuver::None &&
                                                                                e.shown(60000).kind == Maneuver::None);
        e.set_box(right, 70000);
        ok("its service back: the box's manoeuvre", e.shown(70000) == right);

        /* BMW's own navigation: guidanceState, the provider none */
        GuidedCard b;
        b.set_provider(0);
        b.set_state(1);
        b.set_box(out, 1000);
        b.set_box(Maneuver(), 1022);
        ok("BMW's route calculating, the provider none: guiding, the way out held",
           b.guiding() == 1 && b.shown(1022 + 47000) == out);
        b.set_state(2);
        b.set_box(right, 48000);
        b.set_box(Maneuver(), 50000);
        ok("BMW's route active: a turn held a moment", b.shown(50000 + GuidedCard::kGraceMs - 1) == right);
        b.set_state(0);
        ok("BMW's route inactive, the provider none: not guiding, no card",
           b.guiding() == 0 && b.shown(50001).kind == Maneuver::None);

        /* a phone's guidance while BMW's own is inactive */
        GuidedCard a;
        a.set_state(0);
        ok("guidanceState inactive alone: not guiding", a.guiding() == 0);
        a.set_provider(2);   /* Android Auto */
        a.set_box(out, 1000);
        a.set_box(Maneuver(), 1022);
        ok("Android Auto's guidance, guidanceState inactive: guiding, the way out held",
           a.guiding() == 1 && a.shown(5000) == out);
        a.set_provider(0);
        ok("Android Auto's guidance ended: not guiding, nothing held", a.guiding() == 0 && a.shown(5000).kind == Maneuver::None);
        a.set_state(-1);
        ok("guidanceState not known, the provider none: not guiding", a.guiding() == 0);
        a.set_provider(-1);
        ok("neither known: not known", a.guiding() == -1);
    }

    ok("distance: metres for unit 4, kilometres for 1, none when blank",
       route_box_distance("300", 4) == "300 m" && route_box_distance("1,5", 1) == "1,5 km" &&
           route_box_distance(" ", 0).empty() && route_box_distance("", 4).empty() &&
           route_box_distance("1,2", 7) == "1,2");
    ok("units 0, 1 and 4 known, 7 not", unit_known(0) && unit_known(1) && unit_known(4) && !unit_known(7));
    ok("an empty slot: no arrow, known", kind_of_event(kRouteBoxEmpty, 0) == Maneuver::None &&
                                             event_known(kRouteBoxEmpty, 0));

    /* beyond the card (turn_card.h TurnFacts) */
    ok("B1 metres: \"1,5\" km 1500, \"300\" m 300, unit 0 none",
       route_box_metres("1,5", 1) == 1500 && route_box_metres("300", 4) == 300 && route_box_metres("300", 0) == -1);
    ok("B1 metres: a point too, spaces around, tenths and hundredths, rounded",
       route_box_metres("1.5", 1) == 1500 && route_box_metres(" 0,8 ", 1) == 800 && route_box_metres("1,25", 1) == 1250 &&
           route_box_metres("0,0005", 1) == 1 && route_box_metres("0,0004", 1) == 0 && route_box_metres("12,4", 4) == 12 &&
           route_box_metres("12,5", 4) == 13 && route_box_metres("0", 4) == 0);
    ok("B1 metres: none for a blank, a word, two separators, a sign, a unit not known, too many digits",
       route_box_metres("", 4) == -1 && route_box_metres("   ", 4) == -1 && route_box_metres("abc", 4) == -1 &&
           route_box_metres("1,2,3", 1) == -1 && route_box_metres("-3", 4) == -1 && route_box_metres(",", 4) == -1 &&
           route_box_metres("1 2", 4) == -1 && route_box_metres("12", 7) == -1 && route_box_metres("1234567890", 4) == -1 &&
           route_box_metres("300 m", 4) == -1);
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), turn("450", 4, "Rua Seguinte", 2, 1),
                                           empty_slot()});
        parse(p, kClusterRouteBox, &e);
        const TurnFacts f = route_box_facts(e, 5000);
        ok("B2 a right in 300 m, a left at 450: its metres, timed, not exact; no angle, no side, no state; the next a "
           "left 150 m after it",
           f.kind == Maneuver::Right && f.metres == 300 && f.metres_at == 5000 && !f.exact && !f.has_angle &&
               f.side == TurnFacts::SideUnknown && f.state == TurnFacts::StateUnknown && f.next == Maneuver::Left &&
               f.next_gap == 150);
        Payload q;
        q.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), empty_slot(), turn("1,2", 1, "Rua", 6, 1)});
        parse(q, kClusterRouteBox, &e);
        ok("B3 the second non-empty event, an empty slot between: a slight right 900 m on",
           route_box_facts(e, 0).next == Maneuver::SlightRight && route_box_facts(e, 0).next_gap == 900);
        Payload r;
        r.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), turn(" ", 0, "Rua Seguinte", 2, 1)});
        parse(r, kClusterRouteBox, &e);
        ok("B3 the next without a distance (as a car sends it): the next, no gap",
           route_box_facts(e, 0).next == Maneuver::Left && route_box_facts(e, 0).next_gap == -1);
        Payload back;
        back.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), turn("200", 4, "Rua Seguinte", 2, 1)});
        parse(back, kClusterRouteBox, &e);
        ok("B3 the next nearer than the first: no gap", route_box_facts(e, 0).next_gap == -1);
        Payload way;
        way.u32(0).screen(kClusterRouteBox, {turn("", 0, "rumo a Rua Exemplo", 1), turn("450", 4, "Rua Seguinte", 2, 1)});
        parse(way, kClusterRouteBox, &e);
        ok("B3 the way out, no distance: no metres, no gap", route_box_facts(e, 0).kind == Maneuver::Straight &&
                                                               route_box_facts(e, 0).metres == -1 &&
                                                               route_box_facts(e, 0).next_gap == -1);
        Payload one;
        one.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), empty_slot(), empty_slot()});
        parse(one, kClusterRouteBox, &e);
        ok("B3 nothing after it: no next", route_box_facts(e, 0).next == Maneuver::None && route_box_facts(e, 0).next_gap == -1);
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {roundabout("200", 4, "Rua Exemplo", 270, 3, 1), turn(" ", 0, "Rua", 5, 1)});
        parse(p, kClusterRouteBox, &e);
        const TurnFacts f = route_box_facts(e, 0);
        ok("B4 a roundabout where traffic keeps left (not 2): the card's plain mark; here the ring, its exit at -90, "
           "the left, its metres",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Other && m.exit_deg == 0 && f.kind == Maneuver::Roundabout &&
               f.has_angle && f.angle == -90 && f.side == TurnFacts::KeepsLeft && f.metres == 200 && f.next == Maneuver::Right);
        Payload q;
        q.u32(0).screen(kClusterRouteBox, {roundabout("1,2", 1, "Rua Exemplo", 90, 1)});
        parse(q, kClusterRouteBox, &e);
        const TurnFacts g = route_box_facts(e, 0);
        ok("B4 where traffic keeps right: the ring as the card's, its exit as the card's, the right",
           route_box_maneuver(e, &m) && m.kind == Maneuver::Roundabout && g.kind == Maneuver::Roundabout &&
               g.angle == m.exit_deg && g.angle == 90 && g.side == TurnFacts::KeepsRight && g.metres == 1200);
        Payload u;
        u.u32(0).screen(kClusterRouteBox, {roundabout("50", 4, "Rua Exemplo", 180, 0, 1)});
        parse(u, kClusterRouteBox, &e);
        ok("B4 a U-turn round it where traffic keeps left: 180", route_box_facts(e, 0).kind == Maneuver::Roundabout &&
                                                                    route_box_facts(e, 0).angle == 180);
        Payload z;
        z.u32(0).screen(kClusterRouteBox, {roundabout("50", 4, "Rua Exemplo", 0, 1, 1)});
        parse(z, kClusterRouteBox, &e);
        ok("B4 a roundabout without an angle: the plain mark here too, no angle, no side",
           route_box_facts(e, 0).kind == Maneuver::Other && !route_box_facts(e, 0).has_angle &&
               route_box_facts(e, 0).side == TurnFacts::SideUnknown);
    }
    {
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {empty_slot(), turn(" ", 0, "Rua Seguinte", 5, 1)});
        parse(p, kClusterRouteBox, &e);
        Payload q;
        q.u32(0).screen(kClusterRouteBox, {empty_slot(), empty_slot()});
        std::vector<RouteBoxEvent> none;
        parse(q, kClusterRouteBox, &none);
        ok("B5 the first slot empty, or empty slots only, or no events: none",
           route_box_facts(e, 0).kind == Maneuver::None && route_box_facts(none, 0).kind == Maneuver::None &&
           route_box_facts(std::vector<RouteBoxEvent>(), 0).kind == Maneuver::None);
    }
    {
        Maneuver right;
        right.kind = Maneuver::Right;
        right.distance = "20 m";
        TurnFacts rf;
        rf.kind = Maneuver::Right;
        rf.metres = 20;
        rf.metres_at = 48000;
        GuidedCard c;
        c.set_provider(1);
        c.set_box(right, 48000, rf);
        TurnFacts want = rf;
        want.state = TurnFacts::Guiding;
        ok("B6 the box's facts with its manoeuvre, the route guiding (CarPlay's, guidanceState not known)",
           c.shown_facts(48000) == want);
        c.set_box(Maneuver(), 50000);
        ok("B7 the box empty: its facts held with the card, the metres' time the notification's",
           c.shown_facts(50000 + GuidedCard::kGraceMs - 1) == want);
        ok("B7 then gone with it", c.shown_facts(50000 + GuidedCard::kGraceMs).kind == Maneuver::None &&
                                       c.shown_facts(50000 + GuidedCard::kGraceMs).state == TurnFacts::StateUnknown);
        c.set_box(right, 51000, rf);
        c.set_state(1);
        ok("B8 guidanceState 1 (calculating): rerouting", c.route_state() == TurnFacts::Rerouting &&
                                                           c.shown_facts(51000).state == TurnFacts::Rerouting);
        c.set_state(2);
        ok("B8 guidanceState 2: guiding", c.route_state() == TurnFacts::Guiding);
        c.set_state(0);
        ok("B8 guidanceState inactive, a phone's guidance the box shows: guiding", c.route_state() == TurnFacts::Guiding);
        c.set_provider(0);
        ok("B8 neither: not known", c.route_state() == TurnFacts::StateUnknown &&
                                                   c.shown_facts(51000).state == TurnFacts::StateUnknown);
        c.set_state(-1);
        c.set_provider(-1);
        ok("B8 neither known: not known", c.route_state() == TurnFacts::StateUnknown);
        GuidedCard d;
        d.set_provider(1);
        d.set_box(right, 1000, rf);
        d.clear_box();
        ok("B9 the box's service gone: no facts", d.shown_facts(1000).kind == Maneuver::None);
        d.set_box(right, 2000);
        ok("B9 a box without facts: none of the last ones'", d.shown_facts(2000).kind == Maneuver::None &&
                                                              d.shown_facts(2000).metres == -1 &&
                                                              d.shown_facts(2000).state == TurnFacts::Guiding);
    }
    {
        /* B10: a notification's events on the card as one (set_box_events), as guidance_link.cpp sets them */
        Payload p;
        p.u32(0).screen(kClusterRouteBox, {turn("300", 4, "Rua Exemplo", 5), turn("450", 4, "Rua Seguinte", 2, 1),
                                           empty_slot()});
        parse(p, kClusterRouteBox, &e);
        GuidedCard c;
        c.set_state(2);
        const bool set = c.set_box_events(e, 48000);
        const TurnFacts f = c.shown_facts(48000);
        ok("B10 a payload on the card: its manoeuvre, and its facts with it, the metres timed by the notification",
           set && c.shown(48000).kind == Maneuver::Right && c.shown(48000).distance == "300 m" &&
               f.kind == Maneuver::Right && f.metres == 300 && !f.exact && f.metres_at == 48000 &&
               f.next == Maneuver::Left && f.next_gap == 150 && f.state == TurnFacts::Guiding);
        Payload r;
        r.u32(0).screen(kClusterRouteBox, {empty_slot(), turn(" ", 0, "Rua Seguinte", 2, 1)});
        parse(r, kClusterRouteBox, &e);
        const bool rebuild = c.set_box_events(e, 49000);
        const int64_t later = 49000 + GuidedCard::kGraceMs + 1000;
        ok("B10 the list mid-rebuild: not set, the box keeps its manoeuvre and its facts, past the hold too",
           !rebuild && c.shown(later).kind == Maneuver::Right && c.shown_facts(later) == f);
        Payload q;
        q.u32(0).screen(kClusterRouteBox, {empty_slot(), empty_slot()});
        parse(q, kClusterRouteBox, &e);
        const bool emptied = c.set_box_events(e, 50000);
        ok("B10 empty slots only: the box empty, its facts held with the card, then gone with it",
           emptied && c.shown_facts(50000 + GuidedCard::kGraceMs - 1) == f &&
               c.shown_facts(50000 + GuidedCard::kGraceMs).kind == Maneuver::None);
    }

    std::printf("%s\n", failures ? "FAILED" : "all ok");
    return failures ? 1 : 0;
}
