/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* Making a shader's masked variant from its own source follows zhangyang's
 * gauge mask in upstream pull request #179 (robertnisipeanu/idrive-apps). */
#include "contour.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace crs {

namespace {

/* Far from every target pixel, and small enough that a distance
 * interpolated over a quad keeps its precision. */
const float kFar = 1e4f;
/* Corners that turn by less than this (as a sine) lie on a straight line. */
const double kStraight = 1e-3;
/* The coordinates taken: a target is at most 1920x720, an outline may run
 * past it. */
const double kLow = -4096, kHigh = 8192;

struct V2 {
    double x, y;
};

double cross(const V2 &a, const V2 &b) { return a.x * b.y - a.y * b.x; }
double dot(const V2 &a, const V2 &b) { return a.x * b.x + a.y * b.y; }
V2 from(const ContourPoint &a, const ContourPoint &b) { return V2{(double)b.x - a.x, (double)b.y - a.y}; }
double length(const V2 &v) { return std::sqrt(dot(v, v)); }

/* The numbers of one word, "a,b,..", exactly n of them, plain decimals. */
bool numbers(const std::string &word, size_t n, double *out)
{
    if (word.find_first_not_of("0123456789+-.,") != std::string::npos)
        return false;
    const char *p = word.c_str();
    for (size_t i = 0; i < n; i++) {
        char *end = nullptr;
        out[i] = std::strtod(p, &end);
        if (end == p || *end != (i + 1 < n ? ',' : '\0') || !(out[i] >= kLow && out[i] <= kHigh))
            return false;
        p = end + 1;
    }
    return true;
}

/* The words of text, at most max + 1 of them (one more: too many). */
std::vector<std::string> words(const std::string &text, size_t max)
{
    std::vector<std::string> out;
    for (size_t at = 0; out.size() <= max;) {
        at = text.find_first_not_of(' ', at);
        if (at == std::string::npos)
            break;
        const size_t end = std::min(text.find(' ', at), text.size());
        out.push_back(text.substr(at, end - at));
        at = end;
    }
    return out;
}

/* A word as an error names it. */
std::string quoted(const std::string &w)
{
    std::string out;
    for (char c : w.substr(0, 40))
        out += c >= ' ' && c <= '~' ? c : '?';
    return "\"" + out + (w.size() > 40 ? "...\"" : "\"");
}

/* A line whose inside is where nx * x + ny * y + c < 0, its normal of
 * length 1. */
struct Line {
    double nx, ny, c;
};

/* The lines of a convex outline that turns towards positive cross
 * products, each moved in by r, that still bound something: an edge
 * shorter than the move takes off is gone, and its neighbours meet. Fewer
 * than three: nothing is left. */
std::vector<Line> moved_in(const std::vector<ContourPoint> &pts, double r)
{
    std::vector<Line> all, left;
    const size_t n = pts.size();
    for (size_t i = 0; i < n; i++) {
        const V2 e = from(pts[i], pts[(i + 1) % n]);
        const double len = length(e);
        const double nx = e.y / len, ny = -e.x / len;
        all.push_back(Line{nx, ny, r - nx * pts[i].x - ny * pts[i].y});
    }
    for (const Line &l : all) {
        /* l's points o + t * (-ny, nx), cut by every other line */
        const V2 o{-l.nx * l.c, -l.ny * l.c}, along{-l.ny, l.nx};
        double lo = -1e6, hi = 1e6;
        for (const Line &k : all) {
            const double at = k.nx * o.x + k.ny * o.y + k.c, slope = k.nx * along.x + k.ny * along.y;
            if (&k == &l)
                continue;
            if (std::fabs(slope) < 1e-9)
                hi = at > 0 ? lo : hi;   /* side by side: all of l is in k, or none */
            else if (slope > 0)
                hi = std::min(hi, -at / slope);
            else
                lo = std::max(lo, -at / slope);
        }
        if (hi - lo > 1e-6)
            left.push_back(l);
    }
    return left;
}

}  // namespace

bool contour_points(const std::string &text, Contour *c, std::string *err)
{
    const std::vector<std::string> w = words(text, Contour::kMaxPoints);
    if (w.empty()) {
        c->points.clear();
        return true;
    }
    const std::string takes = "takes " + std::to_string(Contour::kMinPoints) + " to " +
                              std::to_string(Contour::kMaxPoints) + " points x,y";
    if (w.size() < Contour::kMinPoints || w.size() > Contour::kMaxPoints) {
        *err = takes + ", not " + (w.size() > Contour::kMaxPoints ? "more" : std::to_string(w.size()));
        return false;
    }
    std::vector<ContourPoint> p;
    for (const std::string &one : w) {
        double v[2];
        if (!numbers(one, 2, v)) {
            *err = takes + ", each from " + std::to_string((int)kLow) + " to " + std::to_string((int)kHigh) + ", not " +
                   quoted(one);
            return false;
        }
        p.push_back(ContourPoint{(float)v[0], (float)v[1]});
    }
    /* A point given twice, and one on the straight line between its
     * neighbours, bound nothing: what is left are the corners. */
    for (size_t i = 0; i < p.size() && p.size() >= Contour::kMinPoints;) {
        const size_t n = p.size();
        const V2 in = from(p[(i + n - 1) % n], p[i]), out = from(p[i], p[(i + 1) % n]);
        if (length(in) < 1e-2 ||
            (std::fabs(cross(in, out)) <= kStraight * length(in) * length(out) && dot(in, out) > 0)) {
            p.erase(p.begin() + i);
            i = 0;
        } else {
            i++;
        }
    }
    double area = 0, turned = 0;
    for (size_t i = 0; i < p.size(); i++) {
        const ContourPoint &a = p[i], &b = p[(i + 1) % p.size()];
        area += (double)a.x * b.y - (double)a.y * b.x;
    }
    if (p.size() < Contour::kMinPoints || std::fabs(area) < 2) {
        *err = "encloses nothing";
        return false;
    }
    if (area < 0)
        std::reverse(p.begin(), p.end());
    for (size_t i = 0; i < p.size(); i++) {
        const size_t n = p.size();
        const V2 in = from(p[(i + n - 1) % n], p[i]), out = from(p[i], p[(i + 1) % n]);
        const double by = std::atan2(cross(in, out), dot(in, out));
        turned += by;
        if (by <= 0 || by > 3.14159 - kStraight) {
            char why[80];
            std::snprintf(why, sizeof why, "must be convex: it %s at %g,%g", by <= 0 ? "is not" : "runs back on itself",
                          p[i].x, p[i].y);
            *err = why;
            return false;
        }
    }
    if (turned > 6.5) {   /* once round is 2 pi: a star turns one way too, twice round */
        *err = "must be convex: its edges cross";
        return false;
    }
    c->points.swap(p);
    return true;
}

bool contour_holes(const std::string &text, Contour *c, std::string *err)
{
    const std::vector<std::string> w = words(text, Contour::kMaxHoles);
    if (w.size() > Contour::kMaxHoles) {
        *err = "takes at most " + std::to_string(Contour::kMaxHoles) + " holes x,y,w,h";
        return false;
    }
    std::vector<ContourHole> out;
    for (const std::string &one : w) {
        double v[4];
        if (!numbers(one, 4, v) || v[2] <= 0 || v[3] <= 0) {
            *err = "takes holes x,y,w,h, w and h above 0, not " + quoted(one);
            return false;
        }
        out.push_back(ContourHole{(float)v[0], (float)v[1], (float)v[2], (float)v[3]});
    }
    c->holes.swap(out);
    return true;
}

std::string contour_text(const Contour &c)
{
    char b[96];
    std::string text;
    if (!c.points.empty()) {
        std::snprintf(b, sizeof b, "%zu corners (round %g, feather %g", c.points.size(), c.round, c.feather);
        text = b;
        if (c.band()) {
            std::snprintf(b, sizeof b, ", under %g at cover %g and light %g", c.under, c.cover, c.light);
            text += b;
        }
        text += ")";
    }
    if (!c.holes.empty()) {
        std::snprintf(b, sizeof b, "%s%zu hole%s (feather %g)", text.empty() ? "" : ", ", c.holes.size(),
                      c.holes.size() == 1 ? "" : "s", c.hole_feather);
        text += b;
    }
    if (c.on() && c.filter)
        text += ", smoothly enlarged";
    return text;
}

void ContourUniforms::set(const Contour &c)
{
    for (size_t i = 0; i < kEdges; i++) {
        edge[i] = edge[kEdges + i] = 0;
        edge[2 * kEdges + i] = -kFar;
        corner[i] = corner[kEdges + i] = 0;
    }
    double round = 0;
    if (!c.points.empty()) {
        round = c.round;
        if (moved_in(c.points, round / Contour::kFits).size() < 3) {
            double fits = 0, over = round / Contour::kFits;
            for (int i = 0; i < 40; i++) {
                const double mid = (fits + over) / 2;
                (moved_in(c.points, mid).size() < 3 ? over : fits) = mid;
            }
            round = fits * Contour::kFits;
        }
        const std::vector<Line> l = moved_in(c.points, round);
        const size_t n = l.size();
        for (size_t i = 0; i <= n && i < kEdges; i++) {
            const Line &a = l[i % n];
            edge[i] = (float)a.nx;
            edge[kEdges + i] = (float)a.ny;
            edge[2 * kEdges + i] = (float)a.c;
            if (i == n)
                break;   /* the first again, after the last: no corner of its own */
            const Line &b = l[(i + 1) % n];
            const V2 na{a.nx, a.ny}, nb{b.nx, b.ny};
            const double s = std::max(std::fabs(cross(na, nb)), kStraight);
            corner[i] = (float)(1 / s);
            corner[kEdges + i] = (float)(dot(na, nb) / s);
        }
    }
    for (size_t i = 0; i < Contour::kMaxHoles; i++) {
        const bool used = i < c.holes.size();
        const ContourHole h = used ? c.holes[i] : ContourHole();
        hole[i] = used ? h.x + h.w / 2 : -kFar;
        hole[Contour::kMaxHoles + i] = used ? h.y + h.h / 2 : -kFar;
        hole[2 * Contour::kMaxHoles + i] = h.w / 2;
        hole[3 * Contour::kMaxHoles + i] = h.h / 2;
    }
    look[0] = (float)round;
    look[1] = 1.0f / std::max(1.0f, c.feather);
    look[2] = c.holes.empty() ? 0 : 1.0f / std::max(1.0f, c.hole_feather);
    look[3] = c.band() ? 1.0f / std::max(1.0f, c.under) : 0;
    under[0] = c.band() ? c.cover : 1;
    under[1] = c.band() ? c.light : 1;
}

ContourPlace::ContourPlace(const Rect &r, const Turn &t)
{
    /* graph.h Turn: scaled, then turned clockwise on screen about the
     * pivot, from the rect's top-left; y runs down. */
    const double a = t.rotate * 3.14159265358979323846 / 180, s = std::sin(a), k = std::cos(a);
    auto turned = [&](double x, double y, float *out) {
        out[0] = (float)(x * t.sx * k - y * t.sy * s);
        out[1] = (float)(x * t.sx * s + y * t.sy * k);
    };
    turned(-t.px, -t.py, at);
    at[0] += (float)r.x + t.px;
    at[1] += (float)r.y + t.py;
    at[2] = at[3] = 0;
    turned(r.w, 0, axes);
    turned(0, r.h, axes + 2);
}

/* kQuadVertexShader (compositor.h) and, at each corner, where it is on the
 * target (v_ct_p) and its 16 signed distances (v_ct_a to v_ct_d). */
const char *const kContourVertexShader = R"(#version 100
precision highp float;
attribute vec2 a_position;
uniform mat4 u_mvp;
uniform vec4 u_ct_at;
uniform vec4 u_ct_axes;
uniform vec4 u_ct_edge[12];
varying vec2 v_uv;
varying vec2 v_ct_p;
varying vec4 v_ct_a;
varying vec4 v_ct_b;
varying vec4 v_ct_c;
varying vec4 v_ct_d;
void main() {
    v_uv = vec2(a_position.x, 1.0 - a_position.y);
    gl_Position = u_mvp * vec4(a_position, 0.0, 1.0);
    vec2 p = u_ct_at.xy + v_uv.x * u_ct_axes.xy + v_uv.y * u_ct_axes.zw;
    v_ct_p = p;
    v_ct_a = u_ct_edge[0] * p.x + u_ct_edge[4] * p.y + u_ct_edge[8];
    v_ct_b = u_ct_edge[1] * p.x + u_ct_edge[5] * p.y + u_ct_edge[9];
    v_ct_c = u_ct_edge[2] * p.x + u_ct_edge[6] * p.y + u_ct_edge[10];
    v_ct_d = u_ct_edge[3] * p.x + u_ct_edge[7] * p.y + u_ct_edge[11];
})";

namespace {

/* contour.h's picture. contour_corners() is the greatest D^2 of four
 * corners, a their edges' distances and b the next edges'; only pixels
 * outside the inner polygon, the outline's rim, work it out, and only a
 * contour with holes the distance to them.
 *
 * contour_pixel() takes a pixel as the shader without a contour writes it,
 * straight alpha, and returns it as contour.h says. past is below 0 where an
 * edge fades in over the picture's own rows: there both are drawn, and the
 * picture gives way by the edge's alpha only, so the edge brings no more
 * colour than that (else the rows would be brighter than either).
 *
 * The distances need highp; what is made of them are parts of 1, for which
 * mediump is enough (contour_test: under a level of 255). */
const char *const kContourPixel = R"(uniform vec4 u_ct_corner[8];
uniform vec4 u_ct_hole[4];
uniform vec4 u_ct_look;
uniform mediump vec2 u_ct_under;
varying vec2 v_ct_p;
varying vec4 v_ct_a;
varying vec4 v_ct_b;
varying vec4 v_ct_c;
varying vec4 v_ct_d;
float contour_most(vec4 v) { return max(max(v.x, v.y), max(v.z, v.w)); }
vec4 contour_corners(vec4 a, vec4 b, vec4 by_sin, vec4 by_tan) {
    vec4 m = max(a, b);
    vec4 t = max(min(a, b) * by_sin - m * by_tan, 0.0);
    m = max(m, 0.0);
    return m * m + t * t;
}
mediump vec4 contour_pixel(mediump vec4 c, float past) {
    float d = contour_most(max(max(v_ct_a, v_ct_b), max(v_ct_c, v_ct_d)));
    if (d > 0.0) {
        vec4 m = contour_corners(v_ct_a, vec4(v_ct_a.yzw, v_ct_b.x), u_ct_corner[0], u_ct_corner[4]);
        m = max(m, contour_corners(v_ct_b, vec4(v_ct_b.yzw, v_ct_c.x), u_ct_corner[1], u_ct_corner[5]));
        m = max(m, contour_corners(v_ct_c, vec4(v_ct_c.yzw, v_ct_d.x), u_ct_corner[2], u_ct_corner[6]));
        m = max(m, contour_corners(v_ct_d, vec4(v_ct_d.yzw, v_ct_a.x), u_ct_corner[3], u_ct_corner[7]));
        d = sqrt(contour_most(m));
    }
    vec2 t = clamp((u_ct_look.x - d) * u_ct_look.yw, 0.0, 1.0);
    t *= t * (3.0 - 2.0 * t);
    float w = t.x;
    if (u_ct_look.z > 0.0) {
        vec4 hx = max(abs(v_ct_p.x - u_ct_hole[0]) - u_ct_hole[2], 0.0);
        vec4 hy = max(abs(v_ct_p.y - u_ct_hole[1]) - u_ct_hole[3], 0.0);
        float k = clamp(sqrt(-contour_most(-(hx * hx + hy * hy))) * u_ct_look.z, 0.0, 1.0);
        w *= k * k * (3.0 - 2.0 * k);
    }
    mediump float by = w * c.a;
    mediump vec2 most = u_ct_under + (1.0 - u_ct_under) * t.y;
    mediump float peak = max(max(c.r, c.g), max(max(c.b, most.y), 0.004));
    mediump float lit = most.y / peak;
    return vec4(c.rgb * (past < 0.0 ? lit * most.x : lit), most.x) * by;
}
)";

}  // namespace

std::string contour_shader(const char *fs)
{
    const std::string main = "void main()", out = "gl_FragColor = ", colour = out + "vec4(", end = "u_opacity);\n}";
    std::string s(fs);
    const size_t body = s.find(main), last = s.rfind(colour), semicolon = s.size() - 3;
    if (body == std::string::npos || last == std::string::npos || last < body || s.size() < end.size() ||
        s.compare(s.size() - end.size(), end.size(), end) != 0 || s.find(';', last) != semicolon ||
        s.find("precision highp float;") > body)
        return std::string();
    /* d: an edge shader's distance past the picture (video_layer.cpp) */
    s.insert(semicolon, s.find("uniform vec4 u_edge;") < body ? ", d)" : ", 0.0)");
    s.insert(last + out.size(), "contour_pixel(");
    s.insert(body, kContourPixel);
    return s;
}

bool contour_blend(Graph *g, int quad)
{
    PartLook look = quad_look();
    look.blend = Blend::Premultiplied;
    return g->style(quad, look);
}

bool contour_quad(Graph *g, int quad, const ContourUniforms &u)
{
    return g->uniform_array(quad, "u_ct_edge", UniformType::Vec4, u.edge, 12) &&
           g->uniform_array(quad, "u_ct_corner", UniformType::Vec4, u.corner, 8) &&
           g->uniform_array(quad, "u_ct_hole", UniformType::Vec4, u.hole, 4) &&
           g->uniform(quad, "u_ct_look", u.look, 4) && g->uniform(quad, "u_ct_under", u.under, 2);
}

bool contour_place(Graph *g, int quad, const ContourPlace &p)
{
    return g->uniform(quad, "u_ct_at", p.at, 4) && g->uniform(quad, "u_ct_axes", p.axes, 4);
}

}  // namespace crs
