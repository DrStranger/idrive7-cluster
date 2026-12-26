/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* Host test of a host's contour by itself (contour.h; what the compositor
 * and the service do with one: compositor_test, service_test):
 * - outlines and holes read and refused, each refusal with its words: either
 *   winding, points given twice or on a straight line, too few or too many,
 *   not convex, crossing itself, enclosing nothing, not numbers;
 * - the alpha of the shaders' arithmetic against a reference worked out
 *   from the definition (contour_ref.h), over a full instrument panel's
 *   outline, triangles, boxes, 16 edges, near-straight corners, every
 *   radius up to far past the largest that fits, and holes;
 * - what the numbers promise: 0 on the outline and outside it, 1 from the
 *   feather in, rounding that leaves straight sides where they are and never
 *   makes the picture vanish;
 * - the band in which the picture lies under what is below it: its colour
 *   and alpha against the reference over covers, lights and colours; what it
 *   leaves of what is below; no band, or none left of it past its end, the
 *   picture at source alpha to the last bit; the shaders' mediump part in
 *   the least precision mediump may have;
 * - a quad's place on the target, turned and scaled as the renderer does;
 * - the shaders with a contour made from the six without (the kit's, the
 *   edges' and those that enlarge smoothly), which stay byte for byte what
 *   they were, and one of another form refused. */
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "block_pack.h"
#include "contour_ref.h"
#include "video_filter.h"
#include "video_layer.h"
#include "yuv_atlas.h"

using namespace crs;

namespace {

int failures = 0;

void ok(const char *what, bool good)
{
    std::printf("%s %s\n", good ? "ok  " : "FAIL", what);
    failures += !good;
}

Contour of(const std::string &points, float round = 0, float feather = 0, const std::string &holes = "",
           float hole_feather = 0, float under = 0, float cover = 0, float light = 1)
{
    Contour c;
    std::string err;
    if (!contour_points(points, &c, &err) || !contour_holes(holes, &c, &err))
        std::printf("     %s: %s\n", points.c_str(), err.c_str());
    c.round = round;
    c.feather = feather;
    c.hole_feather = hole_feather;
    c.under = under;
    c.cover = cover;
    c.light = light;
    return c;
}

/* Why points (or holes) are refused; empty: taken. A refusal leaves the
 * contour as it was. */
std::string why(const std::string &text, bool holes = false)
{
    Contour c = of("0,0 10,0 0,10", 0, 0, "1,2,3,4"), was = c;
    std::string err;
    if (holes ? contour_holes(text, &c, &err) : contour_points(text, &c, &err))
        return std::string();
    return c == was ? err : "changed: " + err;
}

/* Two contours draw the same alpha over 600x400. */
bool same_alpha(const Contour &a, const Contour &b)
{
    ContourUniforms ua, ub;
    ua.set(a);
    ub.set(b);
    for (float y = 0.5f; y < 400; y += 3)
        for (float x = 0.5f; x < 600; x += 3)
            if (std::fabs(shader_alpha(ua, x, y) - shader_alpha(ub, x, y)) > 1e-3f)
                return false;
    return true;
}

/* An instrument panel's shape: 16 corners. */
const char *const kPanel = "144,330 190,240 300,155 515,108 705,93 1215,93 1405,108 1620,155 1730,240 1776,330 "
                           "1776,420 1700,560 1560,650 360,650 220,560 144,420";

/* A circle in 16 edges. */
const char *const kCircle = "300,0 415,23 512,88 577,185 600,300 577,415 512,512 415,577 "
                            "300,600 185,577 88,512 23,415 0,300 23,185 88,88 185,23";

void parsing()
{
    const Contour none = of("");
    ok("an empty outline: no contour", !none.on() && of("   ").points.empty() && none == Contour());
    const Contour c = of("100,50 500,50 500,300 100,300");
    ok("four points taken", c.on() && c.points.size() == 4);
    ok("given the other way round: the same outline",
       of("100,300 500,300 500,50 100,50").points.size() == 4 &&
           same_alpha(of("100,300 500,300 500,50 100,50", 30, 40), of("100,50 500,50 500,300 100,300", 30, 40)));
    ok("a point given twice, the first again at the end and points on straight sides: the corners only",
       of("100,50 100,50 300,50 500,50 500,300 100,300 100,175 100,50").points.size() == 4);
    ok("spaces before, between and after, signs and decimals", of("  -4,-2.5  +30.25,-2.5   13,40 ").points.size() == 3);
    ok("16 points taken", of(kPanel).points.size() == 16);
    const std::string takes = "takes 3 to 16 points x,y";
    ok("two points refused", why("0,0 10,10") == takes + ", not 2");
    ok("17 points refused", why(std::string(kPanel) + " 144,400") == takes + ", not more");
    const std::string each = takes + ", each from -4096 to 8192, not ";
    ok("not numbers refused, by the word",
       why("0,0 10,0 x,5") == each + "\"x,5\"" && why("0,0 10,0 5") == each + "\"5\"" &&
           why("0,0 10,0 5,5,5") == each + "\"5,5,5\"" && why("0,0 10,0 5,") == each + "\"5,\"" &&
           why("0;0 10,0 5,5") == each + "\"0;0\"" && why("0,0 10,0 nan,5") == each + "\"nan,5\"" &&
           why("0,0 10,0 1e3,5") == each + "\"1e3,5\"" && why("0,0 10,0 5,0x5") == each + "\"5,0x5\"" &&
           why("0,0\t10,0 5,5 1,1") == each + "\"0,0?10,0\"" && why("0,0 10,0 5,8193") == each + "\"5,8193\"");
    ok("a long word cut", why("0,0 10,0 " + std::string(200, '7')).size() < 120);
    ok("not convex refused, where", why("0,0 100,0 50,40 100,100 0,100") == "must be convex: it is not at 50,40");
    ok("a dent as small as a pixel refused, one that is none taken",
       !why("0,0 50,1 100,0 100,100 0,100").empty() && why("0,0 50,0.01 100,0 100,100 0,100").empty());
    ok("two edges that cross refused", !why("0,0 100,100 100,0 0,100").empty());
    ok("a star, which turns one way, refused", why("50,0 80,90 0,35 100,35 20,90") == "must be convex: its edges cross");
    ok("a point the outline runs back from refused", !why("0,0 100,0 50,0 50,40").empty());
    ok("a line, and one point three times: nothing enclosed",
       why("0,0 50,50 100,100") == "encloses nothing" && why("5,5 5,5 5,5") == "encloses nothing");

    ok("no holes", of("", 0, 0, "").holes.empty() && !of("", 0, 0, " ").on());
    ok("four holes taken; holes alone are a contour",
       of("", 0, 0, "1,2,3,4 5,6,7,8 9,10,11,12 700,572,520,128").holes.size() == 4 && of("", 0, 0, "1,2,3,4").on());
    ok("a fifth hole refused", why("1,1,1,1 2,2,2,2 3,3,3,3 4,4,4,4 5,5,5,5", true) == "takes at most 4 holes x,y,w,h");
    const std::string hole = "takes holes x,y,w,h, w and h above 0, not ";
    ok("a hole of no size, or not four numbers, refused",
       why("1,1,0,5", true) == hole + "\"1,1,0,5\"" && why("1,1,5,-1", true) == hole + "\"1,1,5,-1\"" &&
           why("1,1,5", true) == hole + "\"1,1,5\"" && why("1,1,5,5,5", true) == hole + "\"1,1,5,5,5\"");
    ok("two that draw the same are equal; without an outline or holes the rest does not count",
       of("", 5, 6, "", 7) == Contour() && of(kPanel, 5, 6) == of(kPanel, 5, 6) && of(kPanel, 5, 6) != of(kPanel, 5, 7) &&
           of(kPanel, 5, 6, "1,1,5,5") != of(kPanel, 5, 6));
    ok("in words", contour_text(of(kPanel, 40, 60, "700,572,520,128", 12)) ==
                       "16 corners (round 40, feather 60), 1 hole (feather 12)");
    const std::string hole1 = "700,572,520,128";
    ok("a band in words, none where there is no outline or no width",
       contour_text(of(kPanel, 40, 22, "", 0, 92, 0.35f, 0.5f)) ==
               "16 corners (round 40, feather 22, under 92 at cover 0.35 and light 0.5)" &&
           contour_text(of(kPanel, 40, 22, "", 0, 0, 0.35f, 0.5f)) == "16 corners (round 40, feather 22)" &&
           contour_text(of("", 0, 0, hole1, 12, 92, 0.35f, 0.5f)) == "1 hole (feather 12)");
    auto smoothly = [](Contour c) { c.filter = true; return c; };
    ok("enlarged smoothly: another contour than the same without, and said so; nothing where there is no contour",
       smoothly(of(kPanel, 5, 6)) != of(kPanel, 5, 6) && smoothly(of(kPanel, 5, 6)) == smoothly(of(kPanel, 5, 6)) &&
           smoothly(of("", 0, 0, hole1, 7)) != of("", 0, 0, hole1, 7) && smoothly(of("")) == Contour() && !smoothly(of("")).on() &&
           contour_text(smoothly(of(kPanel, 40, 22, hole1, 12))) ==
               "16 corners (round 40, feather 22), 1 hole (feather 12), smoothly enlarged" &&
           contour_text(smoothly(of(""))).empty());
    const Contour band = of(kPanel, 5, 6, hole1, 7, 92, 0.35f, 0.5f);
    ok("a band makes no contour of nothing; with one, each of its three counts",
       !of("", 0, 0, "", 0, 92, 0.35f, 0.5f).on() && band == of(kPanel, 5, 6, hole1, 7, 92, 0.35f, 0.5f) &&
           band != of(kPanel, 5, 6, hole1, 7) && band != of(kPanel, 5, 6, hole1, 7, 91, 0.35f, 0.5f) &&
           band != of(kPanel, 5, 6, hole1, 7, 92, 0.3f, 0.5f) && band != of(kPanel, 5, 6, hole1, 7, 92, 0.35f, 0.6f));
    ok("cover and light without a band, or a band without an outline, draw the same as none",
       of(kPanel, 5, 6) == of(kPanel, 5, 6, "", 0, 0, 0.35f, 0.5f) &&
           of("", 0, 0, hole1, 7) == of("", 0, 0, hole1, 7, 92, 0.35f, 0.5f));
}

/* The greatest difference between the shaders' alpha and the reference's
 * over the area around the outline, sampled every step px. */
double worst(const Contour &c, double x0, double y0, double x1, double y1, double step)
{
    ContourUniforms u;
    u.set(c);
    const Reference ref(c);
    double most = 0, at_x = 0, at_y = 0;
    for (double y = y0 + 0.5; y < y1; y += step)
        for (double x = x0 + 0.5; x < x1; x += step) {
            const double d = std::fabs(shader_alpha(u, (float)x, (float)y) - ref.alpha(x, y));
            if (!(d <= most))
                most = d, at_x = x, at_y = y;
        }
    if (most > 0.004)
        std::printf("     %.4f at %g,%g\n", most, at_x, at_y);
    return most;
}

void alphas()
{
    double most = 0;
    for (float round : {0.f, 10.f, 40.f, 90.f, 200.f, 400.f})
        for (float feather : {0.f, 30.f, 60.f, 240.f})
            most = std::max(most, worst(of(kPanel, round, feather), 0, 0, 1920, 720, 7));
    std::printf("     the panel's outline: at most %.5f from the reference\n", most);
    ok("the panel's outline, every radius and feather: the reference's alpha", most < 0.004);

    most = worst(of(kPanel, 60, 60, "700,572,520,128 160,300,100,40", 20), 0, 0, 1920, 720, 5);
    ok("with holes", most < 0.004);

    const char *const shapes[] = {
        "100,50 500,50 500,300 100,300",                            /* a box: right angles */
        "50,50 700,80 90,400",                                      /* a triangle: corners past a right angle */
        "100,0 200,0 300,100 300,200 200,300 100,300 0,200 0,100",  /* an octagon */
        "0,0 400,0 401,300 200,300.6 0,300",                        /* corners almost straight */
        kCircle,
        "0,0 1000,0 1000,40 0,40",                                  /* long and low */
        "0,0 600,10 0,20",                                          /* a sliver */
    };
    most = 0;
    int taken = 0;
    for (const char *s : shapes) {
        taken += of(s).on();
        for (float round : {0.f, 3.f, 19.f, 60.f, 160.f, 400.f})
            for (float feather : {0.f, 12.f, 100.f}) {
                const double d = worst(of(s, round, feather), -20, -20, 1020, 620, 3);
                if (d > 0.012)
                    std::printf("     %s round %g feather %g: %.4f\n", s, round, feather, d);
                most = std::max(most, d);
            }
    }
    std::printf("     %d shapes: at most %.5f from the reference\n", taken, most);
    ok("boxes, triangles, a sliver, a circle, a near-straight corner: the reference's alpha", taken == 7 && most < 0.012);

    /* Random convex outlines: points on ellipses, at random angles. */
    std::srand(12);
    auto rnd = [](double lo, double hi) { return lo + (hi - lo) * std::rand() / RAND_MAX; };
    most = 0;
    int n = 0;
    for (int i = 0; i < 300; i++) {
        const double cx = rnd(300, 1500), cy = rnd(200, 500), rx = rnd(30, 900), ry = rnd(30, 350);
        const int points = 3 + std::rand() % 14;
        std::vector<double> t;
        for (int k = 0; k < points; k++)
            t.push_back(rnd(0, 6.2831853));
        std::sort(t.begin(), t.end());
        std::string s;
        for (double a : t) {
            char b[64];
            std::snprintf(b, sizeof b, "%.2f,%.2f ", cx + rx * std::cos(a), cy + ry * std::sin(a));
            s += b;
        }
        if (!why(s).empty())
            continue;   /* its points too close together to be convex to 0.01 px */
        n++;
        const Contour c = of(s, (float)rnd(0, 200), (float)rnd(0, 120));
        const double d = worst(c, cx - rx - 10, cy - ry - 10, cx + rx + 10, cy + ry + 10, 11);
        if (d > 0.02)
            std::printf("     %s round %g feather %g: %.4f\n", s.c_str(), c.round, c.feather, d);
        most = std::max(most, d);
    }
    std::printf("     %d random outlines: at most %.5f from the reference\n", n, most);
    ok("random convex outlines: the reference's alpha", n > 200 && most < 0.02);
}

void promises()
{
    ContourUniforms u;
    const Contour box = of("100,50 500,50 500,300 100,300", 40, 60);
    u.set(box);
    ok("0 on the outline and outside it",
       shader_alpha(u, 100, 175) == 0 && shader_alpha(u, 300, 50) < 1e-6 && shader_alpha(u, 300, 49) == 0 &&
           shader_alpha(u, 1900, 700) == 0 && shader_alpha(u, 0, 0) == 0);
    ok("1 from the feather in, half of it half way", shader_alpha(u, 300, 110) > 0.9999f &&
                                                         std::fabs(shader_alpha(u, 300, 80) - 0.5f) < 1e-3f);
    ok("a corner cut by its arc: 0 past it, more a little further in",
       shader_alpha(u, 109, 59) == 0 && shader_alpha(u, 140, 90) > 0.3f);
    Contour sharp = box;
    sharp.round = 0;
    u.set(sharp);
    ok("round 0: the corner stays, faded like the sides", shader_alpha(u, 109, 59) > 0.03f);
    Contour hard = sharp;
    hard.feather = 0;
    u.set(hard);
    ok("feather 0: one pixel", shader_alpha(u, 100.5f, 175) == 0.5f && shader_alpha(u, 101, 175) == 1);

    /* Rounding moves no straight side, and between two edges almost in line
     * it cuts next to nothing (a smooth maximum that adds edges up would
     * pull the whole outline in). */
    double moved = 0;
    const Contour panel0 = of(kPanel, 0, 60), panel60 = of(kPanel, 60, 60);
    ContourUniforms a, b;
    a.set(panel0);
    b.set(panel60);
    for (float x = 240; x < 1700; x += 10)   /* 10 px in from the top's flat middle and its shallow corners */
        if (x > 720 && x < 1200)
            moved = std::max(moved, (double)std::fabs(shader_alpha(a, x, 113) - shader_alpha(b, x, 113)));
    ok("a radius of 60 leaves the straight top where it was", moved < 1e-4);
    ok("and takes little off a corner that turns by a few degrees",
       std::fabs(shader_alpha(a, 705, 123) - shader_alpha(b, 705, 123)) < 0.02);

    double centre = 1;
    for (float round = 0; round <= 400; round += 25) {
        Contour c = of("100,50 500,50 500,300 100,300", round, 20);
        u.set(c);
        centre = std::min(centre, (double)shader_alpha(u, 300, 175));
    }
    ok("no radius makes the picture vanish: past the largest circle that fits, that one", centre == 1);

    const Contour holed = of(kPanel, 40, 60, "700,572,520,128", 20);
    u.set(holed);
    ok("0 all over a hole, 1 from its feather out, half way half",
       shader_alpha(u, 700.5f, 572.5f) == 0 && shader_alpha(u, 960, 590) == 0 && shader_alpha(u, 960, 551) > 0.999f &&
           std::fabs(shader_alpha(u, 960, 562) - 0.5f) < 0.01f);
    const Contour only = of("", 0, 0, "700,572,520,128", 20);
    u.set(only);
    ok("holes alone: the picture whole but for them",
       shader_alpha(u, 0.5f, 0.5f) == 1 && shader_alpha(u, 1919.5f, 719.5f) == 1 && shader_alpha(u, 900, 600) == 0);
}

const float kColours[][3] = {{1, 1, 1}, {0, 0, 0}, {0.94f, 0.95f, 0.96f}, {0.12f, 0.16f, 0.22f}, {0.1f, 0.4f, 1},
                             {1, 0.45f, 0}, {0.5f, 0.5f, 0.5f}, {0.002f, 0.001f, 0}};

/* The greatest difference, in levels of 255, between the shaders' pixels
 * and the reference's over the area around the outline. */
double worst_pixel(const Contour &c, float opacity, float past, double step, float (*m)(float) = exactly)
{
    ContourUniforms u;
    u.set(c);
    const Reference ref(c);
    double most = 0;
    for (double y = 0.5; y < 720; y += step)
        for (double x = 0.5; x < 1920; x += step)
            for (const float *rgb : kColours) {
                const float in[4] = {rgb[0], rgb[1], rgb[2], opacity};
                const double is[3] = {rgb[0], rgb[1], rgb[2]};
                float out[4];
                shader_pixel(u, (float)x, (float)y, in, past, out, m);
                const Written w = ref.written(x, y, is, opacity, past < 0);
                most = std::max(most, std::fabs(out[3] - w.a) * 255);
                for (int i = 0; i < 3; i++)
                    most = std::max(most, std::fabs(out[i] - w.rgb[i]) * 255);
            }
    return most;
}

void bands()
{
    double most = 0;
    int n = 0;
    for (float under : {1.f, 30.f, 92.f, 240.f})
        for (float cover : {0.f, 0.35f, 1.f})
            for (float light : {0.f, 0.5f, 1.f})
                for (float feather : {0.f, 22.f, 120.f}) {
                    const Contour c = of(kPanel, 40, feather, n % 2 ? "700,572,520,128" : "", 20, under, cover, light);
                    const double d = worst_pixel(c, n % 3 ? 1 : 0.4f, n % 5 ? 0 : -1, 23);
                    if (d > 1)
                        std::printf("     under %g cover %g light %g feather %g: %.2f\n", under, cover, light, feather, d);
                    most = std::max(most, d);
                    n++;
                }
    std::printf("     %d bands: at most %.3f levels of 255 from the reference\n", n, most);
    ok("the band: the reference's colour and alpha", n == 108 && most < 1);

    /* What the fields say, on the straight left side of a box. */
    const char *const box = "100,50 900,50 900,650 100,650";
    ContourUniforms u;
    u.set(of(box, 0, 1, "", 0, 100, 0.35f, 0.5f));
    auto at = [&](float x, float r, float g, float b, float a = 1) {
        const float in[4] = {r, g, b, a};
        std::vector<float> out(4);
        shader_pixel(u, x, 350, in, 0, out.data());
        return out;
    };
    auto is = [](const std::vector<float> &p, double r, double g, double b, double a, double by = 0.004) {
        return std::fabs(p[0] - r) < by && std::fabs(p[1] - g) < by && std::fabs(p[2] - b) < by && std::fabs(p[3] - a) < by;
    };
    ok("just inside the outline: a white picture at the band's light, with the band's cover",
       is(at(101, 1, 1, 1), 0.5, 0.5, 0.5, 0.35));
    ok("half way in: half way up to 1, both", is(at(150, 1, 1, 1), 0.75, 0.75, 0.75, 0.675));
    ok("from the band's width in: the picture over what is below", is(at(200, 1, 1, 1), 1, 1, 1, 1, 1e-6));
    ok("a darker picture is not changed, only its cover", is(at(101, 0.2f, 0.3f, 0.45f), 0.2, 0.3, 0.45, 0.35));
    ok("a bright colour is dimmed, its hue kept", is(at(101, 1, 0.4f, 0), 0.5, 0.2, 0, 0.35));
    ok("black stays black, and covers no more", is(at(101, 0, 0, 0), 0, 0, 0, 0.35) && at(101, 0, 0, 0)[0] == 0);
    ok("on the outline and outside: nothing, of colour as of alpha",
       is(at(100, 1, 1, 1), 0, 0, 0, 0, 1e-6) && is(at(40, 1, 1, 1), 0, 0, 0, 0, 1e-6));
    ok("the picture's opacity takes both", is(at(101, 1, 1, 1, 0.4f), 0.2, 0.2, 0.2, 0.14));
    u.set(of(box, 0, 1, "300,300,50,100", 0, 400, 0.35f, 0.5f));
    ok("a hole in the band: nothing of the picture there", is(at(320, 1, 1, 1), 0, 0, 0, 0, 1e-6));
    u.set(of(box, 0, 1, "", 0, 100, 0, 1));
    ok("the fields left out: the picture as bright as it is, its cover from 0", is(at(101, 1, 1, 1), 1, 1, 1, 0));

    /* A white number of the display's own under a white picture at the
     * outline: as seen where the display adds the picture's colour, and
     * where it takes it by the alpha once more. */
    u.set(of(box, 0, 1, "", 0, 100, 0.35f, 0.5f));
    const std::vector<float> w = at(101, 1, 1, 1);
    const double number = std::min(1.0, w[0] + 1.0 * (1 - w[3])), ground = w[0];
    const double number2 = w[0] * w[3] + 1.0 * (1 - w[3]), ground2 = w[0] * w[3];
    ok("a white number under a white picture, its colour added: white on grey", number == 1 && ground < 0.504);
    ok("taken by its alpha once more: still bright, and not on black", number2 > 0.8 && ground2 > 0.17);

    /* No band is the contour as it was: straight alpha, by the bit. */
    int same = 0, all = 0;
    const Contour none[] = {of(kPanel, 40, 60), of(kPanel, 40, 60, "700,572,520,128", 20), of(kPanel, 0, 0),
                            of(kPanel, 40, 60, "", 0, 0, 0.35f, 0.5f), of("", 0, 0, "700,572,520,128", 20, 92, 0.35f, 0.5f)};
    for (const Contour &c : none) {
        u.set(c);
        for (float y = 0.5f; y < 720; y += 13)
            for (float x = 0.5f; x < 1920; x += 13)
                for (const float *rgb : kColours) {
                    const float in[4] = {rgb[0], rgb[1], rgb[2], 0.8f};
                    float out[4];
                    shader_pixel(u, x, y, in, x > 900 ? -1 : 0, out);
                    all++;
                    same += out[0] == rgb[0] * out[3] && out[1] == rgb[1] * out[3] && out[2] == rgb[2] * out[3];
                }
    }
    ok("no band: the colour by its alpha and nothing else, an edge's too, to the last bit", all > 300000 && same == all);

    /* GLSL ES promises mediump 10 bits: what that costs. */
    double coarse = 0;
    for (float light : {0.f, 0.5f, 1.f})
        for (float past : {0.f, -1.f})
            coarse = std::max(coarse, worst_pixel(of(kPanel, 40, 22, "", 0, 92, 0.35f, light), 1, past, 11, mediump10));
    const double coarse0 = worst_pixel(of(kPanel, 40, 60), 1, 0, 11, mediump10);
    std::printf("     mediump of 10 bits: at most %.3f levels of 255 from the reference, %.3f with no band\n", coarse, coarse0);
    ok("in the least precise mediump there may be: under a level of 255", coarse < 1 && coarse0 < 1);
}

void places()
{
    auto at = [](const ContourPlace &p, double u, double v) {
        return RefPoint{p.at[0] + u * p.axes[0] + v * p.axes[2], p.at[1] + u * p.axes[1] + v * p.axes[3]};
    };
    auto is = [&](const ContourPlace &p, double u, double v, double x, double y) {
        const RefPoint q = at(p, u, v);
        return std::hypot(q.x - x, q.y - y) < 1e-3;
    };
    const Rect r{144, 10, 400, 200};
    Turn none;
    ok("a quad's corners on the target",
       is(ContourPlace(r, none), 0, 0, 144, 10) && is(ContourPlace(r, none), 1, 1, 544, 210));
    Turn quarter;
    quarter.rotate = 90;
    quarter.px = 200;
    quarter.py = 100;
    /* clockwise on screen: its top-left goes to the top right */
    ok("turned a quarter clockwise about its centre",
       is(ContourPlace(r, quarter), 0, 0, 444, -90) && is(ContourPlace(r, quarter), 1, 0, 444, 310) &&
           is(ContourPlace(r, quarter), 0.5, 0.5, 344, 110));
    Turn twice;
    twice.sx = 2;
    twice.sy = 0.5;
    ok("scaled about its top-left", is(ContourPlace(r, twice), 0, 0, 144, 10) && is(ContourPlace(r, twice), 1, 1, 944, 110));
}

void shaders()
{
    const char *const plain[] = {crk::kAtlasFragmentShader, crk::kBlockFragmentShader, kEdgeAtlasFragmentShader,
                                 kEdgeBlockFragmentShader, kSmoothAtlasFragmentShader, kSmoothBlockFragmentShader};
    bool made = true, only = true;
    int edges = 0;
    for (const char *fs : plain) {
        const std::string p = fs, w = contour_shader(fs), call = "gl_FragColor = contour_pixel(vec4(";
        const bool edge = w.find("u_opacity), d);\n}") != std::string::npos;
        made = made && w.find(call) != std::string::npos && p.find("contour") == std::string::npos &&
               (edge || w.find("u_opacity), 0.0);\n}") != std::string::npos);
        edges += edge && p.find("float d = mix(u_edge.y, u_edge.z, v_uv.y);") != std::string::npos;
        /* taken out again, the shader it was made from is left */
        const size_t from = w.find("uniform vec4 u_ct_corner"), to = w.find("void main()");
        std::string back = w;
        if (from != std::string::npos && to != std::string::npos && from < to)
            back.erase(from, to - from);
        const std::string past = edge ? ", d)" : ", 0.0)";
        const size_t end = back.rfind(past), begin = back.find("contour_pixel(");
        if (end != std::string::npos && begin != std::string::npos) {
            back.erase(end, past.size());
            back.erase(begin, std::string("contour_pixel(").size());
        }
        only = only && back == p;
    }
    ok("each of the six shaders has a variant with a contour, the edges' told how far past the picture they are",
       made && edges == 2);
    ok("which is that shader and the contour, nothing else", only);
    ok("a shader of another form is refused, not left without one",
       contour_shader("void main() { gl_FragColor = vec4(1.0); }").empty() && contour_shader("").empty() &&
           contour_shader("void main()").empty() &&
           contour_shader("precision mediump float;\nvoid main() {\n    gl_FragColor = vec4(c, u_opacity);\n}").empty() &&
           contour_shader("precision highp float;\nvoid main() {\n    gl_FragColor = vec4(c, u_opacity);\n    "
                          "gl_FragColor.a = 1.0;\n}")
               .empty() &&
           contour_shader("precision highp float;\nvoid main() {\n    gl_FragColor = vec4(c, u_opacity);\n    "
                          "gl_FragColor.a *= vec2(u_opacity, u_opacity);\n}")
               .empty() &&
           !contour_shader("precision highp float;\nvoid main() {\n    gl_FragColor = vec4(c, u_opacity);\n}").empty());
}

}  // namespace

int main()
{
    parsing();
    alphas();
    promises();
    bands();
    places();
    shaders();
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures != 0;
}
