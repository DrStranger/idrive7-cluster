// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: the HUD's turn arrow (render_hud_card,
// hud_card_place) and the kinds' names (maneuver_kind_name). 2026-12-18, DrStranger: a speed camera under the HUD's
// arrow (HudCam, the tall HUD card: render_hud_card with a camera, hud_card_size_tall, hud_card_place's tall,
// hud_cam_lines, hud_cam_dist). 2026-12-19, DrStranger: what the navigation says of a manoeuvre beyond what the
// card draws (TurnFacts), for the status line's turn fields of format 2; nothing drawn changes.
/* The turn card: the next manoeuvre (an arrow, the distance to it and the
 * road it leads to) as a small RGBA picture drawn over the cluster map
 * (MapFeed::set_card), below the phone's own UI or over the top of it, as
 * turn_card_setting.h says.
 *
 * The card is kTurnCardW x kTurnCardH, straight alpha: a dark rounded plate,
 * the arrow in its left square, the distance on the first line and the road
 * on the second. With an arrival time, a segment of its own at the right,
 * after a thin grey divider: the time in the distance's bold over the time
 * left in grey; the text left of it ends before the divider. Below the
 * arrow it is compact, kTurnCardCompactH high: the arrow smaller and the
 * distance and road side by side on one line, the segment at its end (the
 * time left after the time only where some of the road still fits). The
 * arrows are drawn as BMW's own are: a heavy white way to go, the roads not
 * taken grey, a right-hand kind the mirror of its left-hand one. The text
 * is antialiased Roboto (card_font.h), accents and all; a line that does
 * not fit ends in an ellipsis. */
#ifndef WOC_TURN_CARD_H
#define WOC_TURN_CARD_H

#include <stdint.h>
#include <string>
#include <vector>

namespace woc {

const unsigned kTurnCardW = 360, kTurnCardH = 56, kTurnCardCompactH = 34;
/* Where the card goes in the 1088x480 map, by its top-left corner: centred
 * on the part the cluster shows in full (x 306-782). On photos of a car's
 * cluster (iDrive 7, Google Maps over CarPlay, 2026-11-21) the map shows
 * from its top row down to about y 453 in the middle, the phone's position
 * arrow's circle spans about y 336-386 and the street name the phone writes
 * under it about y 389-415. Bottom is the compact card, between that name
 * and where the cluster's frame ends the map: a two-line card there (at
 * 392) covered the name, and at 344 the arrow. Top is near the map's top
 * edge: at the top of the phone's safe area (y 72) some 70 rows of map
 * showed above the card. */
const int kTurnCardX = 364, kTurnCardBottomY = 418, kTurnCardTopY = 16;

struct Maneuver {
    enum Kind {
        None,   /* no manoeuvre: no card */
        Straight,
        SlightLeft,
        Left,
        SharpLeft,
        SlightRight,
        Right,
        SharpRight,
        UTurn,        /* back over the left, as where traffic keeps right */
        UTurnRight,   /* back over the right, as where traffic keeps left */
        KeepLeft,     /* a fork's left branch, the right one grey */
        KeepRight,
        ExitLeft,     /* off a motorway to the left, the motorway grey */
        ExitRight,
        Roundabout,   /* the ring, and its exit at exit_deg */
        Arrive,       /* the destination: a flag */
        ArriveLeft,   /* the destination on the left of the road */
        ArriveRight,
        Other,  /* a manoeuvre whose arrow is not known (route_box.h): a plain mark */
    };
    Kind kind = None;
    /* Roundabout: where its exit leads, in degrees clockwise from straight
     * ahead (-90 left, 0 straight on, 90 right, 180 back), driven round
     * anticlockwise as where traffic keeps right */
    int exit_deg = 0;
    std::string distance;   /* as shown: "200 m" */
    std::string road;       /* the road after the manoeuvre, or its description */
    std::string arrival;    /* the arrival time at the destination, "HH:MM"; "" none */
    std::string remaining;  /* the time left to it, "12 min", "1 h 05"; only with arrival */

    bool operator==(const Maneuver &o) const
    {
        return kind == o.kind && exit_deg == o.exit_deg && distance == o.distance && road == o.road &&
               arrival == o.arrival && remaining == o.remaining;
    }
    bool operator!=(const Maneuver &o) const { return !(*this == o); }
};

/* What the navigation says of its next manoeuvre beyond what the card
 * draws, for the status line's turn fields (turn_status.h) and nothing
 * else: never drawn, never part of a Maneuver, so the card and the HUD's
 * arrow change only as before.
 *
 *   kind       the card's kind, except a roundabout where traffic keeps
 *              left: the card draws that one as the plain mark (Other), here
 *              it is a Roundabout
 *   metres     to it, -1 not known; exact: the phone's own count (CarPlay's
 *              distance to the next manoeuvre), else read from the distance
 *              as shown; metres_at: when they came (steady clock, ms)
 *   angle      the road it leads to, degrees clockwise from straight ahead,
 *              -179..180 (has_angle false: not known); a roundabout's: its
 *              exit's
 *   side       the side traffic keeps to there
 *   state      the route: guiding, or finding it again (recalculating,
 *              loading, locating)
 *   next       the manoeuvre after it, named as kind (None: none known),
 *              next_gap the metres from this one to it, -1 not known */
struct TurnFacts {
    enum Side { SideUnknown, KeepsRight, KeepsLeft };
    enum State { StateUnknown, Guiding, Rerouting };
    Maneuver::Kind kind = Maneuver::None;
    int64_t metres = -1;
    bool exact = false;
    int64_t metres_at = 0;
    bool has_angle = false;
    int angle = 0;
    Side side = SideUnknown;
    State state = StateUnknown;
    Maneuver::Kind next = Maneuver::None;
    int64_t next_gap = -1;

    bool operator==(const TurnFacts &o) const
    {
        return kind == o.kind && metres == o.metres && exact == o.exact && metres_at == o.metres_at &&
               has_angle == o.has_angle && angle == o.angle && side == o.side && state == o.state && next == o.next &&
               next_gap == o.next_gap;
    }
    bool operator!=(const TurnFacts &o) const { return !(*this == o); }
};

/* The kind by its name on the control socket ("straight", "slight_left",
 * "left", "sharp_left", "slight_right", "right", "sharp_right", "uturn",
 * "uturn_right", "keep_left", "keep_right", "exit_left", "exit_right",
 * "roundabout", "arrive", "arrive_left", "arrive_right", "other", "none");
 * false for another name. */
bool maneuver_kind(const std::string &name, Maneuver::Kind *out);
/* A kind's name on the control socket, as maneuver_kind() reads it ("none"
 * for None). */
const char *maneuver_kind_name(Maneuver::Kind kind);

/* The card for m as kTurnCardW * kTurnCardH * 4 bytes of RGBA; compact,
 * kTurnCardW * kTurnCardCompactH, all on one line. */
void render_turn_card(const Maneuver &m, std::vector<uint8_t> *rgba, bool compact = false);

/* The HUD's turn arrow, drawn over the HUD map (MapFeeds): at scale 1
 * kHudCardW x kHudCardH of RGBA on an opaque black plate (a HUD shows black
 * as clear glass: the plate only keeps the map's lines from under the
 * arrow and the digits), the arrow kHudArrow px high in its left square,
 * the distance's number in kHudDigitPx digits right of it and its unit
 * ("200 m": "200" and "m") in the distance's own size after it on the same
 * line, or below the number where both do not fit side by side; a number
 * wider than its room drawn smaller to fit. A roundabout's arrow shows its
 * exit; a kind whose arrow is not known (Other) a dot. No road, no arrival
 * time. Kind None: all transparent. */
const unsigned kHudCardW = 176, kHudCardH = 72, kHudArrow = 64, kHudDigitPx = 34;

/* A speed camera another app asks the HUD to show (hud_extras.h: Cat
 * Clusters' hud_extras.json), drawn under the HUD's arrow: Point, a fixed
 * place ahead (m to it); AvgAhead, an average-speed section's start ahead
 * (m to it); Avg, inside the section (avg the average so far, m what is
 * left of it, 0 when not known); ZoneAhead, a zone's start or the edge of
 * its circle ahead (m to it); Zone, inside the zone (m what is left of a
 * stretch, 0 for a circle or a spot of mobile cameras). m 0 never means
 * "here": it means no distance. type: fixed, red_light, average_section,
 * mobile_zone or zone; lim the limit in km/h (0 not known); tone how far
 * over the limit the car is, n (not over), a (over), r (over by more than
 * the driver's margin), with over its km/h. */
struct HudCam {
    enum Kind { None, Point, AvgAhead, Avg, ZoneAhead, Zone };
    Kind kind = None;
    std::string type;
    unsigned lim = 0, m = 0, avg = 0, over = 0;
    char tone = 'n';

    bool operator==(const HudCam &o) const
    {
        return kind == o.kind && type == o.type && lim == o.lim && m == o.m && avg == o.avg && over == o.over &&
               tone == o.tone;
    }
    bool operator!=(const HudCam &o) const { return !(*this == o); }
};

/* The tall HUD card: kHudCardW x kHudCardTallH at scale 1, the arrow's
 * card in its top kHudCardH rows exactly as without a camera, a gap, and
 * the camera's plate in kHudCamH rows from kHudCamY. It is the HUD card's
 * one shape wherever it fits, with or without a camera, so a camera that
 * comes or goes changes only pixels and never the layer (the arrow never
 * blinks): without an arrow its top is transparent, without a camera its
 * bottom. The plate, on opaque black: a red ring with the limit in white
 * digits at the left (no limit: in white, a traffic light for red_light,
 * a stretch of road for zone, a camera otherwise); right of it line 1, the
 * distance ("350 m", "1.2 km") or inside a section its average ("123
 * km/h"), in the tone's colour (n white, a amber, r red), none for m 0
 * outside a section; and line 2 in grey, what it is (AVG, ZONE, MOBILE for
 * mobile_zone, with a section's distance left after AVG), and how far over
 * the limit (+12) in the tone's colour at a point and inside a zone. */
const unsigned kHudCardTallH = 128, kHudCamY = 76, kHudCamH = 52;

/* Where the HUD card goes on a HUD of tw x th pixels (cluster-render's hud
 * target, its size in the renderer's hello), whatever size and place the
 * HUD map has: its top-left corner, its size, the scale it is drawn at and
 * whether it is the tall card. The F Series HUD's scene (480x240 in slot
 * 0x373) is seen only about x 22-446, y 54-199, BMW's speed limit, its bar
 * and the speed always drawn over its left part; the right part, x 228-440
 * and y 60-193, is free: the card at 258,62, tall 176x128 (its bottom at
 * 190; to within about 15 px until a photo of the car's HUD checks it).
 * The 800x480 HUD shows about its middle 680x300 (at 60,90): the card 4/3
 * as large, 235x171 at 496,108. Any other size: as large as on the F Series
 * HUD, 8 % of the HUD's width and height in from its top right corner. The
 * tall card where it fits; else the arrow's alone (tall false: no room for
 * a camera); false where neither fits. */
struct HudCardPlace {
    int x = 0, y = 0;
    unsigned w = 0, h = 0;   /* 0 x 0: none */
    float scale = 1;
    bool tall = false;       /* the tall card, with room for a camera */

    bool operator==(const HudCardPlace &o) const
    {
        return x == o.x && y == o.y && w == o.w && h == o.h && scale == o.scale && tall == o.tall;
    }
    bool operator!=(const HudCardPlace &o) const { return !(*this == o); }
};
bool hud_card_place(uint32_t tw, uint32_t th, HudCardPlace *out);
/* The arrow's card's size at a scale: kHudCardW x kHudCardH times it,
 * rounded; the tall card's, kHudCardW x kHudCardTallH times it. */
void hud_card_size(float scale, unsigned *w, unsigned *h);
void hud_card_size_tall(float scale, unsigned *w, unsigned *h);
/* The arrow's card alone (hud_card_size). */
void render_hud_card(const Maneuver &m, std::vector<uint8_t> *rgba, float scale = 1);
/* The tall card (hud_card_size_tall): m's arrow (kind None: none) over c's
 * plate (kind None: none); both None, all transparent. */
void render_hud_card(const Maneuver &m, const HudCam &c, std::vector<uint8_t> *rgba, float scale = 1);

/* A camera's distance on the HUD: under 1000 m whole metres ("350 m"),
 * under 9950 m kilometres to a tenth with a point ("1.2 km"), else whole
 * kilometres ("10 km"). */
std::string hud_cam_dist(unsigned m);
/* The plate's text for c: line 1's number and unit (both "" for none), and
 * line 2's grey words and its part in the tone's colour ("+12", "" for
 * none). */
struct HudCamLines {
    std::string number, unit, words, over;
};
HudCamLines hud_cam_lines(const HudCam &c);

}  // namespace woc

#endif
