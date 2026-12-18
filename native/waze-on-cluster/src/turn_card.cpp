// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: the HUD's turn arrow (render_hud_card,
// hud_card_place: an opaque black plate, the arrow, the distance in large digits, its text scaled from the
// distance's font) and the kinds' names (maneuver_kind_name). 2026-12-18, DrStranger: a speed camera under the HUD's
// arrow: the tall HUD card (the arrow's rows as before, a plate with the camera's limit in a red ring, its distance
// or average in the tone's colour and its words), its place and size (hud_card_place's tall, hud_card_size_tall),
// its text (hud_cam_lines, hud_cam_dist).
#include "turn_card.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "card_font.h"

namespace woc {

namespace {

const float kPi = 3.14159265f;

struct Canvas {
    std::vector<uint8_t> *px;
    unsigned w;   /* columns: kTurnCardW, or the HUD arrow's */
    unsigned h;   /* rows: kTurnCardH, or kTurnCardCompactH, or the HUD arrow's */

    /* colour over what is there, at coverage a (0-1). */
    void blend(int x, int y, uint8_t r, uint8_t g, uint8_t b, float a)
    {
        if (x < 0 || y < 0 || x >= (int)w || y >= (int)h || a <= 0)
            return;
        if (a > 1)
            a = 1;
        uint8_t *p = &(*px)[((size_t)y * w + x) * 4];
        const float da = p[3] / 255.0f, oa = a + da * (1 - a);
        const uint8_t c[3] = {r, g, b};
        for (int i = 0; i < 3; i++)
            p[i] = (uint8_t)std::lround((c[i] * a + p[i] * da * (1 - a)) / oa);
        p[3] = (uint8_t)std::lround(oa * 255);
    }
};

struct Pt {
    float x, y;
};

float dist(Pt a, Pt b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

float seg_dist(float px, float py, Pt a, Pt b)
{
    const float vx = b.x - a.x, vy = b.y - a.y, wx = px - a.x, wy = py - a.y;
    const float len2 = vx * vx + vy * vy;
    float t = len2 > 0 ? (wx * vx + wy * vy) / len2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    const float dx = px - (a.x + t * vx), dy = py - (a.y + t * vy);
    return std::sqrt(dx * dx + dy * dy);
}

/* Coverage of an edge at signed distance d inside (positive) it. */
float edge(float d)
{
    return d <= -0.5f ? 0 : d >= 0.5f ? 1 : d + 0.5f;
}

/* A compass bearing (degrees clockwise from up) as a unit vector, y down. */
Pt bearing(float deg)
{
    return {std::sin(deg * kPi / 180), -std::cos(deg * kPi / 180)};
}

/* An icon in a 48x48 square, as for traffic on the right: strokes (round
 * capped), arrow heads, arcs, rectangles and discs, each white (the way to
 * go) or grey (a road not taken). */
struct Icon {
    struct Stroke {
        std::vector<Pt> pts;
        float half;
        bool grey;
    };
    struct Head {
        Pt tip, a, b;
    };
    struct Arc {
        Pt c;
        float r, half;
        float from, to;   /* bearings: the arc covers from..to clockwise */
        bool grey;
    };
    struct Box {
        float x0, y0, x1, y1;
        bool grey;
    };
    struct Disc {
        Pt c;
        float r;
    };
    std::vector<Stroke> strokes;
    std::vector<Head> heads;
    std::vector<Arc> arcs;
    std::vector<Box> boxes;
    std::vector<Disc> discs;
};

const float kHalf = 3.7f;      /* half the shaft's width */
const float kHeadLen = 12.5f;  /* base to tip */
const float kHeadHalf = 9.5f;  /* half the head's base */

/* pts as one path, each corner rounded into a curve of radius r (at most
 * half of either side). */
std::vector<Pt> rounded(const std::vector<Pt> &p, float r)
{
    std::vector<Pt> out;
    if (p.empty())
        return out;
    out.push_back(p[0]);
    for (size_t i = 1; i + 1 < p.size(); i++) {
        const Pt a = p[i - 1], b = p[i], c = p[i + 1];
        const float l1 = dist(a, b), l2 = dist(b, c);
        if (l1 <= 0 || l2 <= 0)
            continue;
        const float r1 = r < l1 / 2 ? r : l1 / 2, r2 = r < l2 / 2 ? r : l2 / 2;
        const Pt s = {b.x - (b.x - a.x) / l1 * r1, b.y - (b.y - a.y) / l1 * r1};
        const Pt e = {b.x + (c.x - b.x) / l2 * r2, b.y + (c.y - b.y) / l2 * r2};
        for (int k = 0; k <= 10; k++) {
            const float t = k / 10.0f, u = 1 - t;
            out.push_back({u * u * s.x + 2 * u * t * b.x + t * t * e.x, u * u * s.y + 2 * u * t * b.y + t * t * e.y});
        }
    }
    out.push_back(p.back());
    return out;
}

/* A white shaft along pts (corners rounded by r) and a head past its end. */
void arrow(Icon *ic, const std::vector<Pt> &pts, float r)
{
    const std::vector<Pt> path = rounded(pts, r);
    ic->strokes.push_back({path, kHalf, false});
    const Pt b = path.back(), a = path[path.size() - 2];
    const float l = dist(a, b);
    const Pt u = {(b.x - a.x) / l, (b.y - a.y) / l};
    ic->heads.push_back({{b.x + u.x * kHeadLen, b.y + u.y * kHeadLen},
                         {b.x - u.y * kHeadHalf, b.y + u.x * kHeadHalf},
                         {b.x + u.y * kHeadHalf, b.y - u.x * kHeadHalf}});
}

/* The roundabout: the ring grey, the way round it white from its foot
 * anticlockwise to the exit, the exit's arm and head along bearing exit. */
void roundabout(Icon *ic, int exit_deg)
{
    const Pt c = {24, 25};
    const float r = 10, ring = 2.6f;
    float e = (float)exit_deg;
    if (e > 180 || e <= -180)
        e = std::fmod(std::fmod(e + 180, 360.0f) + 360, 360.0f) - 180;
    /* the exit kept clear of the way in: the sharpest right at 140, back
     * (anticlockwise, all but round) down to the left of it */
    if (e > 140)
        e = e >= 165 ? -135 : 140;
    if (e < -135)
        e = -135;
    ic->arcs.push_back({c, r, ring, 0, 360, true});
    ic->strokes.push_back({{{24, 47}, {24, c.y + r}}, kHalf, false});
    /* anticlockwise from the foot (bearing 180) down to e */
    ic->arcs.push_back({c, r, ring, e, 180, false});
    const Pt u = bearing(e);
    const Pt s = {c.x + u.x * r, c.y + u.y * r}, b = {c.x + u.x * (r + 3), c.y + u.y * (r + 3)};
    ic->strokes.push_back({{s, b}, kHalf, false});
    ic->heads.push_back({{b.x + u.x * (kHeadLen - 2), b.y + u.y * (kHeadLen - 2)},
                         {b.x - u.y * (kHeadHalf - 1), b.y + u.x * (kHeadHalf - 1)},
                         {b.x + u.y * (kHeadHalf - 1), b.y - u.x * (kHeadHalf - 1)}});
}

/* The destination: a chequered flag on its pole, the pole at x. */
void flag(Icon *ic, float x)
{
    ic->strokes.push_back({{{x, 46}, {x, 6}}, 2.0f, false});
    const float x0 = x + 2, y0 = 6, cw = 5, ch = 5;
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 4; col++)
            ic->boxes.push_back({x0 + col * cw, y0 + row * ch, x0 + (col + 1) * cw, y0 + (row + 1) * ch,
                                 (row + col) % 2 == 1});
}

/* The icon of m as for traffic on the right, and whether it is drawn
 * mirrored (a left-hand kind: its right-hand one). */
Icon icon_of(const Maneuver &m, bool *mirror)
{
    Icon ic;
    *mirror = false;
    switch (m.kind) {
    case Maneuver::SlightLeft:
    case Maneuver::Left:
    case Maneuver::SharpLeft:
    case Maneuver::KeepLeft:
    case Maneuver::ExitLeft:
    case Maneuver::UTurnRight:
    case Maneuver::ArriveLeft:
        *mirror = true;
        break;
    default:
        break;
    }
    switch (m.kind) {
    case Maneuver::Straight: arrow(&ic, {{24, 47}, {24, 15}}, 0); break;
    case Maneuver::SlightLeft:
    case Maneuver::SlightRight: arrow(&ic, {{18, 47}, {18, 31}, {29, 20}}, 9); break;
    case Maneuver::Left:
    case Maneuver::Right: arrow(&ic, {{17, 47}, {17, 23}, {31, 23}}, 9); break;
    case Maneuver::SharpLeft:
    case Maneuver::SharpRight: arrow(&ic, {{14, 47}, {14, 13}, {30, 27}}, 10); break;
    /* back over the left; mirrored, over the right */
    case Maneuver::UTurn:
    case Maneuver::UTurnRight: arrow(&ic, {{32, 47}, {32, 12}, {15, 12}, {15, 27}}, 8); break;
    case Maneuver::KeepLeft:
    case Maneuver::KeepRight:
        ic.strokes.push_back({rounded({{20, 47}, {20, 33}, {14, 22}, {14, 4}}, 7), kHalf, true});
        arrow(&ic, {{20, 47}, {20, 33}, {30, 23}, {30, 15}}, 8);
        break;
    case Maneuver::ExitLeft:
    case Maneuver::ExitRight:
        ic.strokes.push_back({{{19, 47}, {19, 3}}, kHalf, true});
        arrow(&ic, {{19, 47}, {19, 30}, {29, 20}}, 9);
        break;
    case Maneuver::Roundabout: roundabout(&ic, m.exit_deg); break;
    case Maneuver::Arrive: flag(&ic, 15); break;
    /* the flag at the road's side: mirrored, on the left */
    case Maneuver::ArriveLeft:
    case Maneuver::ArriveRight:
        ic.strokes.push_back({{{12, 47}, {12, 4}}, kHalf, true});
        flag(&ic, 24);
        break;
    case Maneuver::Other:
        /* no direction to tell: a dot in the middle, no stroke */
        ic.discs.push_back({{24, 24}, 7});
        break;
    case Maneuver::None: break;
    }
    return ic;
}

/* inside distance of p to a triangle (positive inside) */
float tri_in(float fx, float fy, const Pt t[3])
{
    /* the winding decides which side is in */
    const float area = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[1].y - t[0].y) * (t[2].x - t[0].x);
    float in = 1e9f;
    for (int i = 0; i < 3; i++) {
        const Pt p = t[i], q = t[(i + 1) % 3];
        const float ex = q.x - p.x, ey = q.y - p.y, el = std::sqrt(ex * ex + ey * ey);
        float s = ((fx - p.x) * ey - (fy - p.y) * ex) / el;
        if (area > 0)
            s = -s;
        in = s < in ? s : in;
    }
    return in;
}

/* the arc's signed inside distance at (fx, fy), in the icon's units: the
 * ring's band within from..to, round capped at both ends */
float arc_in(float fx, float fy, const Icon::Arc &a)
{
    const float dx = fx - a.c.x, dy = fy - a.c.y;
    float b = std::atan2(dx, -dy) * 180 / kPi;   /* bearing of the pixel */
    float span = a.to - a.from;
    if (span >= 360)
        return a.half - std::fabs(std::sqrt(dx * dx + dy * dy) - a.r);
    while (b < a.from)
        b += 360;
    while (b >= a.from + 360)
        b -= 360;
    if (b <= a.from + span)
        return a.half - std::fabs(std::sqrt(dx * dx + dy * dy) - a.r);
    const Pt p0 = {a.c.x + bearing(a.from).x * a.r, a.c.y + bearing(a.from).y * a.r};
    const Pt p1 = {a.c.x + bearing(a.to).x * a.r, a.c.y + bearing(a.to).y * a.r};
    const float d0 = dist({fx, fy}, p0), d1 = dist({fx, fy}, p1);
    return a.half - (d0 < d1 ? d0 : d1);
}

/* m's icon, drawn size x size pixels (48: the icon's own units) at ox, oy:
 * each pixel's centre taken back to the 48x48 drawing, and each edge's
 * distance to pixels again, so a smaller icon stays as smooth. */
void draw_icon(Canvas *c, const Maneuver &m, int ox, int oy, int size)
{
    bool mirror = false;
    const Icon ic = icon_of(m, &mirror);
    const float k = size / 48.0f;   /* pixels per unit of the drawing */
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            /* the pixel's centre, in the right-hand drawing */
            const float ux = (x + 0.5f) / k, fy = (y + 0.5f) / k;
            const float fx = mirror ? 48 - ux : ux;
            float white = 0, grey = 0;
            for (const Icon::Stroke &s : ic.strokes) {
                float d = 1e9f;
                for (size_t i = 0; i + 1 < s.pts.size(); i++) {
                    const float sd = seg_dist(fx, fy, s.pts[i], s.pts[i + 1]);
                    d = sd < d ? sd : d;
                }
                const float cov = edge((s.half - d) * k);
                float &dst = s.grey ? grey : white;
                dst = cov > dst ? cov : dst;
            }
            for (const Icon::Head &h : ic.heads) {
                const Pt t[3] = {h.tip, h.a, h.b};
                const float cov = edge(tri_in(fx, fy, t) * k);
                white = cov > white ? cov : white;
            }
            for (const Icon::Arc &a : ic.arcs) {
                const float cov = edge(arc_in(fx, fy, a) * k);
                float &dst = a.grey ? grey : white;
                dst = cov > dst ? cov : dst;
            }
            for (const Icon::Box &b : ic.boxes) {
                float in = fx - b.x0;
                in = b.x1 - fx < in ? b.x1 - fx : in;
                in = fy - b.y0 < in ? fy - b.y0 : in;
                in = b.y1 - fy < in ? b.y1 - fy : in;
                const float cov = edge(in * k);
                float &dst = b.grey ? grey : white;
                dst = cov > dst ? cov : dst;
            }
            for (const Icon::Disc &d : ic.discs) {
                const float cov = edge((d.r - dist({fx, fy}, d.c)) * k);
                white = cov > white ? cov : white;
            }
            /* grey under white: a road not taken shows only where the way
             * to go does not */
            if (grey > 0)
                c->blend(ox + x, oy + y, 118, 126, 140, grey);
            if (white > 0)
                c->blend(ox + x, oy + y, 255, 255, 255, white);
        }
    }
}

/* runs with the pen at x, the baseline at y */
void draw_line(Canvas *c, const std::vector<CardRun> &runs, int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    for (const CardRun &run : runs) {
        const CardGlyph &gl = *run.g;
        const int gx = x + (run.x16 + 8) / 16 + gl.x, gy = y + run.dy + gl.y;
        for (int py = 0; py < gl.h; py++)
            for (int px = 0; px < gl.w; px++) {
                const uint8_t a = card_glyph_px(*run.f, gl, px, py);
                if (a)
                    c->blend(gx + px, gy + py, r, g, b, a / 255.0f);
            }
    }
}

/* runs drawn k times their font's size, the pen at x, the baseline at y
 * (both in pixels of the canvas, fractions kept): each pixel's centre taken
 * back into the glyph's picture and its coverage read there between its
 * four nearest pixels. Larger (k > 1), the edge's ramp, about a pixel of
 * the glyph's, is made a pixel of the canvas's again; smaller, each pixel
 * the mean of 3 x 3 such reads. At k 1, draw_line's own pixels. */
void draw_line_scaled(Canvas *c, const std::vector<CardRun> &runs, float x, float y, float k, uint8_t r, uint8_t g,
                      uint8_t b)
{
    if (k == 1.0f) {
        draw_line(c, runs, (int)std::lround(x), (int)std::lround(y), r, g, b);
        return;
    }
    const int sub = k < 1 ? 3 : 1;
    for (const CardRun &run : runs) {
        const CardGlyph &gl = *run.g;
        if (!gl.w || !gl.h)
            continue;
        const float left = x + (run.x16 / 16.0f + gl.x) * k, top = y + (run.dy + gl.y) * k;
        /* coverage 0-1 of the glyph's picture at (u, v), its pixels' centres at whole numbers */
        auto at = [&](float u, float v) {
            const int u0 = (int)std::floor(u), v0 = (int)std::floor(v);
            const float fu = u - u0, fv = v - v0;
            float sum = 0;
            for (int dy = 0; dy < 2; dy++)
                for (int dx = 0; dx < 2; dx++) {
                    const float wgt = (dx ? fu : 1 - fu) * (dy ? fv : 1 - fv);
                    if (wgt > 0)
                        sum += wgt * card_glyph_px(*run.f, gl, u0 + dx, v0 + dy) / 255.0f;
                }
            return sum;
        };
        const int x0 = (int)std::floor(left) - 1, x1 = (int)std::ceil(left + gl.w * k) + 1;
        const int y0 = (int)std::floor(top) - 1, y1 = (int)std::ceil(top + gl.h * k) + 1;
        for (int py = y0; py < y1; py++)
            for (int px = x0; px < x1; px++) {
                float a = 0;
                for (int sy = 0; sy < sub; sy++)
                    for (int sx = 0; sx < sub; sx++) {
                        const float cx = px + (sx + 0.5f) / sub, cy = py + (sy + 0.5f) / sub;
                        a += at((cx - left) / k - 0.5f, (cy - top) / k - 0.5f);
                    }
                a /= sub * sub;
                if (k > 1)
                    a = (a - 0.5f) * k + 0.5f;
                if (a > 0)
                    c->blend(px, py, r, g, b, a > 1 ? 1 : a);
            }
    }
}

const struct {
    const char *name;
    Maneuver::Kind kind;
} kKinds[] = {{"none", Maneuver::None},
              {"straight", Maneuver::Straight},
              {"slight_left", Maneuver::SlightLeft},
              {"left", Maneuver::Left},
              {"sharp_left", Maneuver::SharpLeft},
              {"slight_right", Maneuver::SlightRight},
              {"right", Maneuver::Right},
              {"sharp_right", Maneuver::SharpRight},
              {"uturn", Maneuver::UTurn},
              {"uturn_right", Maneuver::UTurnRight},
              {"keep_left", Maneuver::KeepLeft},
              {"keep_right", Maneuver::KeepRight},
              {"exit_left", Maneuver::ExitLeft},
              {"exit_right", Maneuver::ExitRight},
              {"roundabout", Maneuver::Roundabout},
              {"arrive", Maneuver::Arrive},
              {"arrive_left", Maneuver::ArriveLeft},
              {"arrive_right", Maneuver::ArriveRight},
              {"other", Maneuver::Other}};

}  // namespace

bool maneuver_kind(const std::string &name, Maneuver::Kind *out)
{
    for (const auto &k : kKinds)
        if (name == k.name) {
            *out = k.kind;
            return true;
        }
    return false;
}

const char *maneuver_kind_name(Maneuver::Kind kind)
{
    for (const auto &k : kKinds)
        if (kind == k.kind)
            return k.name;
    return "none";
}

void render_turn_card(const Maneuver &m, std::vector<uint8_t> *rgba, bool compact)
{
    const unsigned h = compact ? kTurnCardCompactH : kTurnCardH;
    rgba->assign((size_t)kTurnCardW * h * 4, 0);
    if (m.kind == Maneuver::None)
        return;
    Canvas c{rgba, kTurnCardW, h};
    /* the plate: dark, a little see-through, its corners rounded */
    const float rad = compact ? 10 : 12;
    for (int y = 0; y < (int)h; y++)
        for (int x = 0; x < (int)kTurnCardW; x++) {
            const float fx = x + 0.5f, fy = y + 0.5f;
            const float cx = fx < rad ? rad : fx > kTurnCardW - rad ? kTurnCardW - rad : fx;
            const float cy = fy < rad ? rad : fy > h - rad ? h - rad : fy;
            const float d = std::sqrt((fx - cx) * (fx - cx) + (fy - cy) * (fy - cy));
            c.blend(x, y, 16, 20, 28, edge(rad - d) * 0.88f);
        }
    const CardFont &df = card_font_distance(), &rf = card_font_road();
    /* The arrival time's segment at the right end, after a thin divider:
     * the time in the distance's bold, the time left in grey (on the
     * second line; on the compact card after the time, where it fits). The
     * text left of the divider ends before it. No arrival time: no segment. */
    const int text_end = (int)kTurnCardW - 12, gap = 10;
    int arrival_w = 0, left_w = 0;
    const std::vector<CardRun> arrival = card_line(df, m.arrival, 100, &arrival_w);
    std::vector<CardRun> left = arrival.empty() ? std::vector<CardRun>() : card_line(rf, m.remaining, 100, &left_w);
    auto divider = [&](int x, int y0, int y1) {
        for (int y = y0; y < y1; y++)
            c.blend(x, y, 96, 102, 112, 1);
    };
    if (compact) {
        /* one line: the arrow smaller, then the distance in bold and the
         * road after it, on one baseline */
        draw_icon(&c, m, 6, 3, 28);
        const int tx = 42, base = 25;
        int dw = 0, rw = 0;
        card_line(df, m.distance, 999, &dw);
        card_line(rf, m.road, 999, &rw);
        /* the time left only where the distance and some of the road (60 px,
         * or the whole of a shorter one) still fit */
        int seg_x = text_end - arrival_w - (left.empty() ? 0 : 8 + left_w);
        if (!left.empty() && tx + dw + gap + (rw < 60 ? rw : 60) > seg_x - 2 * gap) {
            left.clear();
            seg_x = text_end - arrival_w;
        }
        const int room_end = arrival.empty() ? text_end : seg_x - 2 * gap;
        const std::vector<CardRun> dist = card_line(df, m.distance, room_end - tx, &dw);
        draw_line(&c, dist, tx, base, 255, 255, 255);
        const int rx = dist.empty() ? tx : tx + dw + gap;
        if (arrival.empty() || room_end - rx >= 16) {   /* room for a letter and the ellipsis */
            const std::vector<CardRun> road = card_line(rf, m.road, room_end - rx, nullptr);
            draw_line(&c, road, rx, base, 200, 208, 220);
        }
        if (!arrival.empty()) {
            divider(seg_x - gap, 7, 28);
            draw_line(&c, arrival, seg_x, base, 255, 255, 255);
            if (!left.empty())
                draw_line(&c, left, text_end - left_w, base, 176, 182, 190);
        }
        return;
    }
    draw_icon(&c, m, 6, 4, 48);
    /* the text right of the arrow: the distance in bold on top, the road
     * below; the distance alone in the middle */
    const int tx = 62;
    const int seg_w = arrival_w > left_w ? arrival_w : left_w;
    const int div_x = text_end - seg_w - 12, room_end = arrival.empty() ? text_end : div_x - gap;
    const std::vector<CardRun> road = card_line(rf, m.road, room_end - tx, nullptr);
    const int base = road.empty() ? 37 : 27;
    const std::vector<CardRun> dist = card_line(df, m.distance, room_end - tx, nullptr);
    draw_line(&c, dist, tx, base, 255, 255, 255);
    if (!road.empty())
        draw_line(&c, road, tx, 48, 200, 208, 220);
    if (!arrival.empty()) {
        divider(div_x, 10, (int)kTurnCardH - 10);
        draw_line(&c, arrival, text_end - arrival_w, left.empty() ? 37 : 27, 255, 255, 255);
        if (!left.empty())
            draw_line(&c, left, text_end - left_w, 48, 176, 182, 190);
    }
}

bool hud_card_place(uint32_t tw, uint32_t th, HudCardPlace *out)
{
    /* the tall card where it fits, else the arrow's alone */
    for (int tall = 1; tall >= 0; tall--) {
        HudCardPlace p;
        p.tall = tall == 1;
        if (tw == 480 && th == 240) {
            p.x = 258;
            p.y = 62;
        } else if (tw == 800 && th == 480) {
            p.scale = 4.0f / 3;
            p.x = 496;
            p.y = 108;
        } else {
            hud_card_size(p.scale, &p.w, &p.h);
            p.x = (int)tw - (int)p.w - (int)std::lround(tw * 0.08);
            p.y = (int)std::lround(th * 0.08);
        }
        if (p.tall)
            hud_card_size_tall(p.scale, &p.w, &p.h);
        else
            hud_card_size(p.scale, &p.w, &p.h);
        if (!tw || !th || p.x < 0 || p.y < 0 || p.x + p.w > tw || p.y + p.h > th)
            continue;
        *out = p;
        return true;
    }
    return false;
}

void hud_card_size(float scale, unsigned *w, unsigned *h)
{
    *w = (unsigned)std::lround(kHudCardW * scale);
    *h = (unsigned)std::lround(kHudCardH * scale);
}

void hud_card_size_tall(float scale, unsigned *w, unsigned *h)
{
    *w = (unsigned)std::lround(kHudCardW * scale);
    *h = (unsigned)std::lround(kHudCardTallH * scale);
}

void render_hud_card(const Maneuver &m, std::vector<uint8_t> *rgba, float scale)
{
    if (!(scale > 0.25f && scale < 8))
        scale = 1;
    unsigned w = 0, h = 0;
    hud_card_size(scale, &w, &h);
    rgba->assign((size_t)w * h * 4, 0);
    if (m.kind == Maneuver::None)
        return;
    /* the plate: opaque black, clear glass on the HUD */
    for (size_t i = 3; i < rgba->size(); i += 4)
        (*rgba)[i] = 255;
    Canvas c{rgba, w, h};
    const float s = scale;
    draw_icon(&c, m, (int)std::lround(4 * s), (int)std::lround(4 * s), (int)std::lround(kHudArrow * s));
    /* the distance: its number and its unit, at the last space ("1,5 km",
     * "200 m"); a distance without one is all number */
    std::string number = m.distance, unit;
    const std::string::size_type sp = number.find_last_of(' ');
    if (sp != std::string::npos) {
        unit = number.substr(sp + 1);
        number.erase(sp);
        while (!number.empty() && number.back() == ' ')
            number.pop_back();
    }
    if (number.empty())
        number.swap(unit);
    if (number.empty())
        return;
    const CardFont &df = card_font_distance();
    const float tx = 72 * s, room = 100 * s, gap = 6 * s;
    int nw = 0, uw = 0;
    const std::vector<CardRun> num = card_line(df, number, 10000, &nw);
    std::vector<CardRun> un = card_line(df, unit, 10000, &uw);
    /* the digits' height in the distance's font, and a tall letter's for its unit */
    const CardGlyph *zero = card_glyph(df, '0'), *tall = card_glyph(df, 'k');
    const float digit_h = zero ? zero->h : df.ascent, unit_h = tall ? tall->h : df.ascent;
    float nk = (float)kHudDigitPx / df.px * s;
    if (nw * nk > room)
        nk = room / nw;
    const float uk = s;
    const bool side = un.empty() || nw * nk + gap + uw * uk <= room;
    if (side) {
        /* the digits in the middle of the arrow's height */
        const float base = (4 + kHudArrow / 2.0f) * s + digit_h * nk / 2;
        draw_line_scaled(&c, num, tx, base, nk, 255, 255, 255);
        if (!un.empty())
            draw_line_scaled(&c, un, tx + nw * nk + gap, base, uk, 214, 220, 230);
        return;
    }
    /* the unit below the number, the two in the middle of the arrow's height */
    if (uw * uk > room)
        un = card_line(df, unit, (int)(room / uk), &uw);
    const float block = digit_h * nk + gap + unit_h * uk;
    const float top = (4 + kHudArrow / 2.0f) * s - block / 2;
    draw_line_scaled(&c, num, tx, top + digit_h * nk, nk, 255, 255, 255);
    draw_line_scaled(&c, un, tx, top + block, uk, 214, 220, 230);
}

std::string hud_cam_dist(unsigned m)
{
    char t[24];
    if (m < 1000)
        std::snprintf(t, sizeof t, "%u m", m);
    else if (m < 9950)
        std::snprintf(t, sizeof t, "%u.%u km", (m + 50) / 1000, (m + 50) / 100 % 10);
    else
        std::snprintf(t, sizeof t, "%u km", (m + 500) / 1000);
    return t;
}

HudCamLines hud_cam_lines(const HudCam &c)
{
    HudCamLines l;
    if (c.kind == HudCam::None)
        return l;
    /* line 1: the distance, inside a section its average; m 0 is no distance */
    if (c.kind == HudCam::Avg) {
        if (c.avg) {
            l.number = std::to_string(c.avg);
            l.unit = "km/h";
        }
    } else if (c.m) {
        const std::string d = hud_cam_dist(c.m);
        const std::string::size_type sp = d.find(' ');
        l.number = d.substr(0, sp);
        l.unit = d.substr(sp + 1);
    }
    /* line 2: what it is, and by how much the car is over at a point and in a zone */
    const bool zone = c.kind == HudCam::ZoneAhead || c.kind == HudCam::Zone;
    if (c.kind == HudCam::AvgAhead)
        l.words = "AVG";
    else if (c.kind == HudCam::Avg)
        l.words = c.m ? "AVG " + hud_cam_dist(c.m) : "AVG";
    else if (zone)
        l.words = c.type == "mobile_zone" ? "MOBILE" : "ZONE";
    if ((c.kind == HudCam::Point || c.kind == HudCam::Zone) && (c.tone == 'a' || c.tone == 'r') && c.over)
        l.over = "+" + std::to_string(c.over);
    return l;
}

namespace {

/* the tone's colour: n white, a amber, r red */
void tone_rgb(char tone, uint8_t rgb[3])
{
    rgb[0] = 255;
    rgb[1] = tone == 'a' ? 176 : tone == 'r' ? 72 : 255;
    rgb[2] = tone == 'a' ? 0 : tone == 'r' ? 56 : 255;
}

/* The camera's plate on c at scale s, its top at y0 (in the canvas): the
 * plate's own units are those of scale 1, (u, v) drawn at (u s, y0 + v s). */
void draw_hud_cam(Canvas *c, const HudCam &cam, float s, int y0)
{
    for (int y = y0; y < (int)c->h; y++)
        for (int x = 0; x < (int)c->w; x++)
            (*c->px)[((size_t)y * c->w + x) * 4 + 3] = 255;   /* opaque black */
    /* each pixel of the box (u0, v0)-(u1, v1) of the plate's units, its
     * coverage from in(fu, fv), the pixel's centre in those units */
    auto paint = [&](float u0, float v0, float u1, float v1, uint8_t r, uint8_t g, uint8_t b, auto in) {
        const int x0 = (int)std::floor(u0 * s) - 1, x1 = (int)std::ceil(u1 * s) + 1;
        const int ya = y0 + (int)std::floor(v0 * s) - 1, yb = y0 + (int)std::ceil(v1 * s) + 1;
        for (int y = ya; y < yb; y++)
            for (int x = x0; x < x1; x++) {
                const float fu = (x + 0.5f) / s, fv = (y - y0 + 0.5f) / s;
                const float a = in(fu, fv);
                if (a > 0)
                    c->blend(x, y, r, g, b, a > 1 ? 1 : a);
            }
    };
    /* a ring of outer radius ro and rim w at (cu, cv) */
    auto ring = [&](float cu, float cv, float ro, float w, uint8_t r, uint8_t g, uint8_t b) {
        paint(cu - ro, cv - ro, cu + ro, cv + ro, r, g, b, [&](float fu, float fv) {
            const float d = std::sqrt((fu - cu) * (fu - cu) + (fv - cv) * (fv - cv));
            const float out = edge((ro - d) * s), in = edge((d - (ro - w)) * s);
            return out < in ? out : in;
        });
    };
    /* a box filled, (u0, v0)-(u1, v1) */
    auto box = [&](float u0, float v0, float u1, float v1) {
        paint(u0, v0, u1, v1, 255, 255, 255, [&](float fu, float fv) {
            float in = fu - u0;
            in = u1 - fu < in ? u1 - fu : in;
            in = fv - v0 < in ? fv - v0 : in;
            in = v1 - fv < in ? v1 - fv : in;
            return edge(in * s);
        });
    };
    const float cu = 30, cv = 26;
    const CardFont &df = card_font_distance(), &rf = card_font_road();
    const CardGlyph *zero = card_glyph(df, '0');
    const float digit_h = zero && zero->h ? zero->h : df.ascent;
    if (cam.lim) {
        /* the limit in white inside a red ring: its digits 22 px high, 18
         * with three, narrower than the ring's inside */
        ring(cu, cv, 24, 5, 232, 36, 36);
        int nw = 0;
        const std::string lim = std::to_string(cam.lim);
        const std::vector<CardRun> num = card_line(df, lim, 10000, &nw);
        float k = (lim.size() > 2 ? 18 : 22) / digit_h;
        if (nw * k > 34)
            k = 34.0f / nw;
        draw_line_scaled(c, num, (cu - nw * k / 2) * s, y0 + (cv + digit_h * k / 2) * s, k * s, 255, 255, 255);
    } else if (cam.type == "red_light") {
        /* a traffic light: three rings */
        for (float v : {15.0f, 26.0f, 37.0f})
            ring(cu, v, 4, 1.5f, 255, 255, 255);
    } else if (cam.type == "zone") {
        /* a stretch of road, not a camera: two posts and the way between them */
        box(18, 17, 21, 35);
        box(39, 17, 42, 35);
        box(21, 25, 39, 28);
    } else {
        /* a camera: its body and its lens */
        paint(19, 19, 41, 33, 255, 255, 255, [&](float fu, float fv) {
            float out = fu - 19;
            out = 41 - fu < out ? 41 - fu : out;
            out = fv - 19 < out ? fv - 19 : out;
            out = 33 - fv < out ? 33 - fv : out;
            const float in = 2 - out;   /* within the rim: less than 2 in from its outer edge */
            const float a = edge(out * s), b = edge(in * s);
            return a < b ? a : b;
        });
        ring(cu, cv, 4, 2, 255, 255, 255);
    }
    const HudCamLines l = hud_cam_lines(cam);
    uint8_t tone[3];
    tone_rgb(cam.tone, tone);
    const float tx = 62, room = 110;
    if (!l.number.empty()) {
        /* line 1: the number in 28 px of the distance's font, its unit 0.6 of
         * that 6 px after it, the two made smaller together to fit */
        int nw = 0, uw = 0;
        const std::vector<CardRun> num = card_line(df, l.number, 10000, &nw);
        const std::vector<CardRun> un = card_line(df, l.unit, 10000, &uw);
        float nk = 28.0f / df.px, gap = un.empty() ? 0 : 6;
        float width = nw * nk + gap + uw * nk * 0.6f;
        if (width > room) {
            nk *= room / width;
            gap *= room / width;
        }
        draw_line_scaled(c, num, tx * s, y0 + 30 * s, nk * s, tone[0], tone[1], tone[2]);
        if (!un.empty())
            draw_line_scaled(c, un, (tx + nw * nk + gap) * s, y0 + 30 * s, nk * 0.6f * s, tone[0], tone[1], tone[2]);
    }
    /* line 2: the words in grey, how far over in the tone's colour */
    const float rk = 16.0f / rf.px;
    float x = tx;
    if (!l.words.empty()) {
        int ww = 0;
        const std::vector<CardRun> words = card_line(rf, l.words, (int)(room / rk), &ww);
        draw_line_scaled(c, words, x * s, y0 + 48 * s, rk * s, 214, 220, 230);
        x += ww * rk + 5;
    }
    if (!l.over.empty()) {
        const std::vector<CardRun> over = card_line(rf, l.over, (int)((tx + room - x) / rk), nullptr);
        draw_line_scaled(c, over, x * s, y0 + 48 * s, rk * s, tone[0], tone[1], tone[2]);
    }
}

}  // namespace

void render_hud_card(const Maneuver &m, const HudCam &cam, std::vector<uint8_t> *rgba, float scale)
{
    if (!(scale > 0.25f && scale < 8))
        scale = 1;
    unsigned w = 0, h = 0;
    hud_card_size_tall(scale, &w, &h);
    rgba->assign((size_t)w * h * 4, 0);
    /* the arrow's card as it is alone, in the top rows */
    if (m.kind != Maneuver::None) {
        std::vector<uint8_t> arrow;
        render_hud_card(m, &arrow, scale);
        unsigned aw = 0, ah = 0;
        hud_card_size(scale, &aw, &ah);
        if (aw == w && arrow.size() == (size_t)aw * ah * 4 && ah <= h)
            std::memcpy(rgba->data(), arrow.data(), arrow.size());
    }
    if (cam.kind == HudCam::None)
        return;
    Canvas c{rgba, w, h};
    draw_hud_cam(&c, cam, scale, (int)std::lround(kHudCamY * scale));
}

}  // namespace woc
