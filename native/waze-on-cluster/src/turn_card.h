// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: the HUD's turn arrow (render_hud_card,
// hud_card_place) and the kinds' names (maneuver_kind_name).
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
/* Where the arrow goes on a HUD of tw x th pixels (cluster-render's hud
 * target, its size in the renderer's hello), whatever size and place the
 * HUD map has: its top-left corner, its size and the scale it is drawn at
 * (render_hud_card). The F Series HUD's scene (480x240 in slot 0x373) is
 * seen only about x 22-446, y 54-199, BMW's speed limit, its bar and the
 * speed always drawn over its left part; the right part, x 228-440 and y
 * 60-193, is free: the arrow at 258,62, 176x72 (to within about 15 px until
 * a photo of the car's HUD checks it). The 800x480 HUD shows about its
 * middle 680x300 (at 60,90): the arrow 4/3 as large, 235x96 at 496,108. Any
 * other size: as large as on the F Series HUD, 8 % of the HUD's width and
 * height in from its top right corner; false where it does not fit. */
struct HudCardPlace {
    int x = 0, y = 0;
    unsigned w = 0, h = 0;   /* 0 x 0: none */
    float scale = 1;

    bool operator==(const HudCardPlace &o) const
    {
        return x == o.x && y == o.y && w == o.w && h == o.h && scale == o.scale;
    }
    bool operator!=(const HudCardPlace &o) const { return !(*this == o); }
};
bool hud_card_place(uint32_t tw, uint32_t th, HudCardPlace *out);
/* The arrow's size at a scale: kHudCardW x kHudCardH times it, rounded. */
void hud_card_size(float scale, unsigned *w, unsigned *h);
void render_hud_card(const Maneuver &m, std::vector<uint8_t> *rgba, float scale = 1);

}  // namespace woc

#endif
