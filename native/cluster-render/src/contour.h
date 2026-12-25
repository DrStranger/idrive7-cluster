/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* A host's contour (PROTOCOL.md "A host's contour"): the hosted picture shown only
 * inside a convex outline on the target it is hosted on, fading out towards
 * it, with holes the picture leaves clear.
 *
 * The picture's alpha at a point p of the target, in its pixels, is
 *
 *   smooth(-d / feather) * smooth(h / hole_feather),
 *   smooth(t) = t * t * (3 - 2 * t), t held to 0..1,
 *
 * d the signed distance from p to the outline, its corners rounded by arcs
 * of radius round (negative inside), h the distance from p to the nearest
 * hole (0 in it); a feather below 1 is 1 px. The colour is untouched
 * (straight alpha), so what lies under is covered once, by that alpha.
 *
 * Rounded, the outline is every circle of radius round that fits in the
 * polygon, taken together (round held to 99% of the largest that fits, so
 * no radius makes the picture vanish): the polygon with each edge moved in by
 * round, grown back by round. With a_i the signed distance to edge i so
 * moved in, d is max(a_i) - round inside that inner polygon and D - round
 * outside, D the distance to it. D is the greatest distance to the corner
 * of two neighbouring edges i and j that turn by phi between them,
 *
 *   D^2 = m^2 + max(0, (n - m * cos phi) / sin phi)^2,
 *   m = max(0, a_i, a_j), n = min(a_i, a_j),
 *
 * so the shader needs no search: 16 distances, which are linear over the
 * quad and so come interpolated from its vertices, four at a time.
 *
 * The four shaders that draw a video (its atlas and its packed blocks, and
 * the edge of each) each have a variant with this alpha, made from the
 * shader's own source (contour_shader()); a video with no contour is drawn
 * by the shaders as they are. */
#ifndef CRS_CONTOUR_H
#define CRS_CONTOUR_H

#include <stdint.h>
#include <string>
#include <vector>

#include "graph.h"

namespace crs {

struct ContourPoint {
    float x = 0, y = 0;
    bool operator==(const ContourPoint &o) const { return x == o.x && y == o.y; }
};

struct ContourHole {
    float x = 0, y = 0, w = 0, h = 0;
    bool operator==(const ContourHole &o) const { return x == o.x && y == o.y && w == o.w && h == o.h; }
};

struct Contour {
    static const size_t kMinPoints = 3, kMaxPoints = 16, kMaxHoles = 4;
    static constexpr double kMaxRound = 400, kMaxFeather = 240, kMaxHoleFeather = 80;
    /* round is at most this much of the largest circle inside the outline. */
    static constexpr double kFits = 0.99;

    /* The outline, its corners only (none on a straight line between its
     * neighbours), turning one way whatever way it was given. */
    std::vector<ContourPoint> points;
    std::vector<ContourHole> holes;
    float round = 0, feather = 0, hole_feather = 0;

    /* Something is cut off: an outline, or holes alone. */
    bool on() const { return !points.empty() || !holes.empty(); }
    /* Two that draw the same: neither on, or alike in every field. */
    bool operator==(const Contour &o) const
    {
        return on() == o.on() && (!on() || (points == o.points && holes == o.holes && round == o.round &&
                                            feather == o.feather && hole_feather == o.hole_feather));
    }
    bool operator!=(const Contour &o) const { return !(*this == o); }
};

/* "x,y x,y ...", kMinPoints to kMaxPoints corners of a convex outline,
 * either way round, into c->points; a text with nothing in it: none. False
 * with *err (the reason, without the field's name), *c as it was, when it is
 * not that. */
bool contour_points(const std::string &text, Contour *c, std::string *err);
/* "x,y,w,h ...", at most kMaxHoles, into c->holes, as contour_points(). */
bool contour_holes(const std::string &text, Contour *c, std::string *err);
/* c in words, for the status and the log. */
std::string contour_text(const Contour &c);

/* A contour as its shaders take it. An edge or hole not used is far away. */
struct ContourUniforms {
    static const size_t kEdges = Contour::kMaxPoints;
    /* a_i = x[i] * p.x + y[i] * p.y + c[i], in fours: x of edges 0-3, 4-7,
     * 8-11, 12-15, then y, then c. The first edge follows the last one. */
    float edge[3 * kEdges];
    /* 1 / sin phi and cos phi / sin phi of each edge's corner with the next,
     * in fours as edge. */
    float corner[2 * kEdges];
    float hole[4 * Contour::kMaxHoles];   /* centre x of each, centre y, half its width, half its height */
    float look[4];                        /* round, 1 / feather, 1 / hole_feather, 0 */

    void set(const Contour &c);
};

/* Where a quad's v_uv lies on the target: its top-left there (at x, y) and
 * its top and left sides as vectors (axes), turned and scaled as it is. */
struct ContourPlace {
    float at[4], axes[4];
    ContourPlace(const Rect &r, const Turn &t);
};

/* The vertex shader of a quad with a contour, and the fragment shader fs of
 * one without made into one with; empty when fs is not of the form the four
 * have (an alpha that ends in u_opacity, the last thing it does). */
extern const char *const kContourVertexShader;
std::string contour_shader(const char *fs);
/* A quad of these shaders given its contour's uniforms, or only its place
 * again; false when the renderer refused one. */
bool contour_quad(Graph *g, int quad, const ContourUniforms &u);
bool contour_place(Graph *g, int quad, const ContourPlace &p);

/* The effects of the four variants, 0: not made. */
struct ContourEffects {
    int atlas = 0, block = 0, edge_atlas = 0, edge_block = 0;
    bool operator==(const ContourEffects &o) const
    {
        return atlas == o.atlas && block == o.block && edge_atlas == o.edge_atlas && edge_block == o.edge_block;
    }
};

}  // namespace crs

#endif
