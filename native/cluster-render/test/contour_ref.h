/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* A contour's alpha (src/contour.h) worked out twice for the tests.
 *
 * reference_alpha(): from the definition alone, on geometry: the outline
 * clipped by each of its edges moved in by the radius, the distance to what
 * is left over all of its sides, the distance to each hole. It shares no
 * code and no formula for corners with src/contour.cpp.
 *
 * shader_alpha(): the shaders' own arithmetic, in floats, from the uniforms
 * the service sends, for tests without a GL (contour_gl_check draws the
 * shaders themselves). */
#ifndef CRS_CONTOUR_REF_H
#define CRS_CONTOUR_REF_H

#include <algorithm>
#include <cmath>
#include <vector>

#include "contour.h"

struct RefPoint {
    double x, y;
};

/* The convex polygon p cut by the line through a and b moved to its inside
 * by r; p and the line turn towards positive cross products. */
inline std::vector<RefPoint> cut_by(const std::vector<RefPoint> &p, RefPoint a, RefPoint b, double r)
{
    const double len = std::hypot(b.x - a.x, b.y - a.y), ux = (b.x - a.x) / len, uy = (b.y - a.y) / len;
    auto depth = [&](const RefPoint &q) { return ux * (q.y - a.y) - uy * (q.x - a.x) - r; };
    std::vector<RefPoint> out;
    for (size_t i = 0; i < p.size(); i++) {
        const RefPoint &q = p[i], &s = p[(i + 1) % p.size()];
        const double dq = depth(q), ds = depth(s);
        if (dq >= 0)
            out.push_back(q);
        if ((dq > 0 && ds < 0) || (dq < 0 && ds > 0))
            out.push_back(RefPoint{q.x + (s.x - q.x) * dq / (dq - ds), q.y + (s.y - q.y) * dq / (dq - ds)});
    }
    return out;
}

inline std::vector<RefPoint> shrunk(const std::vector<RefPoint> &p, double r)
{
    std::vector<RefPoint> out = p;
    for (size_t i = 0; i < p.size() && !out.empty(); i++)
        out = cut_by(out, p[i], p[(i + 1) % p.size()], r);
    double area = 0;
    for (size_t i = 0; i < out.size(); i++)
        area += out[i].x * out[(i + 1) % out.size()].y - out[i].y * out[(i + 1) % out.size()].x;
    return area > 1e-9 ? out : std::vector<RefPoint>();
}

inline double smooth(double t)
{
    t = std::max(0.0, std::min(1.0, t));
    return t * t * (3 - 2 * t);
}

struct Reference {
    std::vector<RefPoint> inner;   /* the outline moved in by round */
    double round = 0;
    bool outline = false;
    crs::Contour c;

    explicit Reference(const crs::Contour &contour) : c(contour)
    {
        std::vector<RefPoint> p;
        for (const crs::ContourPoint &q : c.points)
            p.push_back(RefPoint{q.x, q.y});
        double area = 0;
        for (size_t i = 0; i < p.size(); i++)
            area += p[i].x * p[(i + 1) % p.size()].y - p[i].y * p[(i + 1) % p.size()].x;
        if (area < 0)
            std::reverse(p.begin(), p.end());
        outline = !p.empty();
        if (!outline)
            return;
        double fits = 0, over = 1e4;   /* the largest circle that fits */
        for (int i = 0; i < 80; i++) {
            const double mid = (fits + over) / 2;
            (shrunk(p, mid).empty() ? over : fits) = mid;
        }
        inner = shrunk(p, round = std::min((double)c.round, 0.99 * fits));
    }

    /* Inside the rounded outline: how deep; outside: below 0. */
    double depth(double x, double y) const
    {
        double nearest = 1e9;
        bool in = true;
        for (size_t i = 0; i < inner.size(); i++) {
            const RefPoint &a = inner[i], &b = inner[(i + 1) % inner.size()];
            const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
            in = in && dx * (y - a.y) - dy * (x - a.x) >= 0;
            const double t = l2 > 0 ? std::max(0.0, std::min(1.0, ((x - a.x) * dx + (y - a.y) * dy) / l2)) : 0;
            nearest = std::min(nearest, std::hypot(x - a.x - t * dx, y - a.y - t * dy));
        }
        return round + (in ? nearest : -nearest);
    }

    double alpha(double x, double y) const
    {
        double near = 1e9;
        for (const crs::ContourHole &h : c.holes) {
            const double dx = std::max({h.x - x, x - h.x - h.w, 0.0}), dy = std::max({h.y - y, y - h.y - h.h, 0.0});
            near = std::min(near, std::hypot(dx, dy));
        }
        return (outline ? smooth(depth(x, y) / std::max(1.0f, c.feather)) : 1) *
               smooth(near / std::max(1.0f, c.hole_feather));
    }
};

inline float shader_alpha(const crs::ContourUniforms &u, float x, float y)
{
    float a[17];
    for (int i = 0; i < 16; i++)
        a[i] = u.edge[i] * x + u.edge[16 + i] * y + u.edge[32 + i];
    a[16] = a[0];
    float d = *std::max_element(a, a + 16);
    if (d > 0) {
        float most = 0;
        for (int i = 0; i < 16; i++) {
            float m = std::max(a[i], a[i + 1]);
            const float t = std::max(std::min(a[i], a[i + 1]) * u.corner[i] - m * u.corner[16 + i], 0.0f);
            m = std::max(m, 0.0f);
            most = std::max(most, m * m + t * t);
        }
        d = std::sqrt(most);
    }
    const float t = std::max(0.0f, std::min(1.0f, (u.look[0] - d) * u.look[1]));
    float h2 = 1e12f;
    for (int i = 0; i < 4; i++) {
        const float hx = std::max(std::fabs(x - u.hole[i]) - u.hole[8 + i], 0.0f);
        const float hy = std::max(std::fabs(y - u.hole[4 + i]) - u.hole[12 + i], 0.0f);
        h2 = std::min(h2, hx * hx + hy * hy);
    }
    const float k = std::max(0.0f, std::min(1.0f, std::sqrt(h2) * u.look[2]));
    return t * t * (3 - 2 * t) * k * k * (3 - 2 * k);
}

#endif
