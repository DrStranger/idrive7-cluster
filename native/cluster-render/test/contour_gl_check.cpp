/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* A host's contour (src/contour.h) drawn by a GLES context on the host
 * (gl_host.h) with the service's own shaders and uniforms, blended as the
 * service's quads are: the exact atlas, the packed blocks and the edge of
 * each, without a band and with one, compared pixel by pixel with what the
 * reference (contour_ref.h) makes of the same shader drawn without a
 * contour. So the shaders compile, and the picture's colour and alpha are
 * the reference's up to the last pixel of the fade.
 *
 * What the KOMBI does with the scene is not known, so each is looked at in
 * the three ways a display may have it, over a panel of 1920x720 that shows
 * something else: drawn straight into that panel's buffer; drawn into a
 * buffer of its own, then laid over the panel with its colour added
 * (premultiplied), or with its colour by its alpha once more (straight).
 *
 * Without a band the picture is the one source alpha blending gives, which
 * is how a contour was drawn before there was a band: compared byte by byte.
 *
 * The shaders that enlarge a picture smoothly (src/video_filter.h) go through
 * all of the picture's cases too. By themselves they are compared with their
 * CPU twins over a map's size on a panel (1088x360 on 1700x562), and a line
 * one pixel wide has to come out as wide wherever it lies.
 *
 * CR_PICTURES names a folder for pictures (PPM) of the band in each way.
 * Skipped, and says so, where the host has no EGL; failed instead with
 * CR_REQUIRE_GL set (CI). */
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "block_pack.h"
#include "compositor.h"
#include "contour_ref.h"
#include "gl_host.h"
#include "video_filter.h"
#include "video_layer.h"
#include "yuv_atlas.h"

using namespace crs;

namespace {

const int W = 1920, H = 720;               /* the panel */
const uint32_t VW = 1088, VH = 480;        /* the video */
const unsigned GL_NEAREST = 0x2600, GL_SRC_ALPHA = 0x0302, GL_TRIANGLE_STRIP = 0x0005;

/* What a quad is drawn with. */
struct Quad {
    const char *plain;            /* its shader without a contour */
    unsigned texture;
    Rect rect;
    bool edge;
    Turn turn;
    uint32_t vh = VH;             /* the video's height */
};

typedef std::vector<uint8_t> Pixels;   /* W x H RGBA, rows from the top */

unsigned framebuffer()
{
    const unsigned target = texture(W, H, GL_RGBA, nullptr);
    unsigned fbo = 0;
    gl<void (*)(int, unsigned *)>("glGenFramebuffers")(1, &fbo);
    gl<void (*)(unsigned, unsigned)>("glBindFramebuffer")(GL_FRAMEBUFFER, fbo);
    gl<void (*)(unsigned, unsigned, unsigned, unsigned, int)>("glFramebufferTexture2D")(
        GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    return gl<unsigned (*)(unsigned)>("glCheckFramebufferStatus")(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE ? fbo : 0;
}

/* The unit square onto r of the panel, turned by t as the renderer does: x
 * and y of the square (y up) in clip space. */
void mvp(const Rect &r, const Turn &t, float *m)
{
    const ContourPlace p(r, t);
    /* the target's y runs down, the square's up: its (0, 1) is the quad's top-left */
    const float sx = 2.0f / W, sy = -2.0f / H;
    const float out[16] = {p.axes[0] * sx, p.axes[1] * sy, 0, 0, -p.axes[2] * sx, -p.axes[3] * sy, 0, 0, 0, 0, 1, 0,
                           (p.at[0] + p.axes[2]) * sx - 1, (p.at[1] + p.axes[3]) * sy + 1, 0, 1};
    std::memcpy(m, out, sizeof out);
}

void blending(unsigned colour)
{
    gl<void (*)(unsigned)>("glEnable")(GL_BLEND);
    gl<void (*)(unsigned, unsigned, unsigned, unsigned)>("glBlendFuncSeparate")(colour, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                                                                                GL_ONE_MINUS_SRC_ALPHA);
}

void unit_quad()
{
    const float at[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    gl<void (*)(unsigned, int, unsigned, unsigned char, int, const void *)>("glVertexAttribPointer")(0, 2, GL_FLOAT, 0,
                                                                                                    0, at);
    gl<void (*)(unsigned)>("glEnableVertexAttribArray")(0);
    gl<void (*)(unsigned, int, int)>("glDrawArrays")(GL_TRIANGLE_STRIP, 0, 4);
}

/* The panel cleared to nothing. */
void clear()
{
    gl<void (*)(int, int, int, int)>("glViewport")(0, 0, W, H);
    gl<void (*)(float, float, float, float)>("glClearColor")(0, 0, 0, 0);
    gl<void (*)(unsigned)>("glClear")(GL_COLOR_BUFFER_BIT);
}

/* How a quad is drawn: Plain, its shader without a contour, written over
 * what is there (its own colour and alpha); Service, as the service draws it
 * with one; SourceAlpha, with the contour's alpha by itself and the colour
 * left to the blending, as a contour was drawn before there was a band. */
enum class As { Plain, Service, SourceAlpha };

/* q drawn with c on what the panel has; false when a shader does not
 * compile. */
bool paint(const Quad &q, As as, const Contour &c, float opacity)
{
    std::string fs = as == As::Plain ? std::string(q.plain) : contour_shader(q.plain);
    if (as == As::SourceAlpha) {
        const std::string call = "gl_FragColor = contour_pixel(", past = q.edge ? ", d);" : ", 0.0);";
        const size_t at = fs.rfind(call), end = fs.rfind(past);
        if (at == std::string::npos || end == std::string::npos || end < at)
            return false;
        fs.replace(end, past.size(), "; gl_FragColor.a = contour_pixel(gl_FragColor" + past.substr(0, past.size() - 1) + ".a;");
        fs.replace(at, call.size(), "gl_FragColor = ");
    }
    const unsigned prog = program(as == As::Plain ? kQuadVertexShader : kContourVertexShader, fs);
    if (!prog)
        return false;
    gl<void (*)(unsigned)>("glUseProgram")(prog);
    auto loc = [&](const char *name) {
        return gl<int (*)(unsigned, const char *)>("glGetUniformLocation")(prog, name);
    };
    auto set = [&](const char *name, const float *v, int width, int n) {
        const char *const by[] = {"", "glUniform1fv", "glUniform2fv", "", "glUniform4fv"};
        gl<void (*)(int, int, const float *)>(by[width])(loc(name), n, v);
    };
    float m[16];
    mvp(q.rect, q.turn, m);
    gl<void (*)(int, int, unsigned char, const float *)>("glUniformMatrix4fv")(loc("u_mvp"), 1, 0, m);
    gl<void (*)(int, int)>("glUniform1i")(loc("u_image"), 0);
    const float size[2] = {(float)VW, (float)q.vh};
    set("u_size", size, 2, 1);
    set("u_opacity", &opacity, 1, 1);
    if (q.edge) {   /* the picture's bottom rows on past it, 60 px, fading in over 30 */
        const float edge[4] = {VH - 3 + 0.5f, -30, 60, 30}, look[2] = {90, 6};
        set("u_edge", edge, 4, 1);
        set("u_look", look, 2, 1);
    }
    if (as != As::Plain) {
        ContourUniforms u;
        u.set(c);
        const ContourPlace p(q.rect, q.turn);
        set("u_ct_edge", u.edge, 4, 12);
        set("u_ct_corner", u.corner, 4, 8);
        set("u_ct_hole", u.hole, 4, 4);
        set("u_ct_look", u.look, 4, 1);
        set("u_ct_under", u.under, 2, 1);
        set("u_ct_at", p.at, 4, 1);
        set("u_ct_axes", p.axes, 4, 1);
    }
    if (as == As::Plain)
        gl<void (*)(unsigned)>("glDisable")(GL_BLEND);
    else
        blending(as == As::Service ? GL_ONE : GL_SRC_ALPHA);
    gl<void (*)(unsigned, unsigned)>("glBindTexture")(GL_TEXTURE_2D, q.texture);
    unit_quad();
    return true;
}

/* A picture as large as the panel (rows from the top) laid over it: colour
 * times by, and 1 - its alpha of what is there. */
void lay(const Pixels &px, unsigned by)
{
    static const unsigned prog = program(kQuadVertexShader, "#version 100\nprecision mediump float;\nuniform sampler2D u_image;\n"
                                                            "varying vec2 v_uv;\nvoid main() {\n"
                                                            "    gl_FragColor = texture2D(u_image, v_uv);\n}");
    const unsigned t = texture(W, H, GL_RGBA, px.data());
    auto param = gl<void (*)(unsigned, unsigned, int)>("glTexParameteri");
    param(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (int)GL_NEAREST);
    param(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (int)GL_NEAREST);
    gl<void (*)(unsigned)>("glUseProgram")(prog);
    float m[16];
    mvp(Rect{0, 0, (uint32_t)W, (uint32_t)H}, Turn(), m);
    gl<void (*)(int, int, unsigned char, const float *)>("glUniformMatrix4fv")(
        gl<int (*)(unsigned, const char *)>("glGetUniformLocation")(prog, "u_mvp"), 1, 0, m);
    blending(by);
    unit_quad();
    gl<void (*)(int, const unsigned *)>("glDeleteTextures")(1, &t);
}

Pixels read()
{
    Pixels px((size_t)W * H * 4), out(px.size());
    gl<void (*)(unsigned, int)>("glPixelStorei")(GL_PACK_ALIGNMENT, 1);
    gl<void (*)(int, int, int, int, unsigned, unsigned, void *)>("glReadPixels")(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE,
                                                                                  px.data());
    for (int y = 0; y < H; y++)
        std::memcpy(&out[(size_t)y * W * 4], &px[(size_t)(H - 1 - y) * W * 4], (size_t)W * 4);
    return out;
}

/* What the panel shows without the service: a dial's kinds of pixels side
 * by side, white as its numbers, its glow, and near black. */
const Pixels &dial()
{
    static Pixels px;
    if (px.empty())
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const uint8_t kinds[3][3] = {{255, 255, 255}, {196, 62, 12}, {6, 7, 10}};
                const uint8_t *k = kinds[(x / 22 + y / 18) % 3];
                px.insert(px.end(), {k[0], k[1], k[2], 255});
            }
    return px;
}

/* A display's three ways to have the scene over the dial. */
enum class Way { Direct, Premultiplied, Straight };
const char *const kWays[] = {"direct", "premultiplied", "straight"};

/* q with c over the dial in that way; empty when a shader does not compile. */
Pixels seen(const Quad &q, const Contour &c, float opacity, Way way)
{
    clear();
    if (way == Way::Direct)
        lay(dial(), GL_ONE);
    if (!paint(q, As::Service, c, opacity))
        return Pixels();
    Pixels px = read();
    if (way == Way::Direct)
        return px;
    clear();
    lay(dial(), GL_ONE);
    lay(px, way == Way::Straight ? GL_SRC_ALPHA : GL_ONE);
    return read();
}

/* The panel's outline, its corners rounded, a warning's plate clear. */
Contour panel()
{
    Contour c;
    std::string err;
    if (!contour_points("144,330 190,240 300,155 515,108 705,93 1215,93 1405,108 1620,155 1730,240 1776,330 1776,420 "
                        "1700,560 1560,650 360,650 220,560 144,420", &c, &err) ||
        !contour_holes("700,572,520,128 1500,300,80,60", &c, &err))
        std::printf("     %s\n", err.c_str());
    c.round = 40;
    c.feather = 60;
    c.hole_feather = 20;
    return c;
}

/* The same with a band as BMW's numbers need one. */
Contour banded(Contour c)
{
    c.under = 92;
    c.cover = 0.35f;
    c.light = 0.5f;
    return c;
}

/* q with c is, in a buffer of its own and seen in each way over the dial,
 * what the reference makes of q's own pixels: to 2 levels of 255 in every
 * channel (3 where a buffer of 8 bits is in between). */
bool as_reference(const char *what, const Quad &q, const Contour &c, float opacity)
{
    clear();
    if (!paint(q, As::Plain, c, 1))
        return false;
    const Pixels plain = read();
    clear();
    if (!paint(q, As::Service, c, opacity))
        return false;
    const Pixels own = read(), ways[] = {seen(q, c, opacity, Way::Direct), seen(q, c, opacity, Way::Premultiplied),
                                         seen(q, c, opacity, Way::Straight)};
    const Reference ref(c);
    double off = 0, by_way[3] = {0, 0, 0};
    long shown = 0, faded = 0, hidden = 0, banded = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const size_t at = ((size_t)y * W + x) * 4;
            const double rgb[3] = {plain[at] / 255.0, plain[at + 1] / 255.0, plain[at + 2] / 255.0};
            /* the quad's own alpha: 1, less where an edge fades in, 0 where it is not */
            const double a = plain[at + 3] / 255.0;
            const Written w = ref.written(x + 0.5, y + 0.5, rgb, a * opacity, q.edge && a < 1);
            shown += w.a > 0.996;
            faded += w.a > 0.004 && w.a <= 0.996;
            hidden += plain[at + 3] && w.a <= 0.004;
            banded += c.band() && ref.weight(x + 0.5, y + 0.5) > 0.996 && ref.in_band(x + 0.5, y + 0.5, 0) < 0.996;
            off = std::max(off, std::fabs(own[at + 3] - w.a * 255));
            for (int i = 0; i < 3; i++) {
                const double below = dial()[at + i] * (1 - w.a);
                off = std::max(off, std::fabs(own[at + i] - w.rgb[i] * 255));
                by_way[0] = std::max(by_way[0], std::fabs(ways[0][at + i] - std::min(255.0, w.rgb[i] * 255 + below)));
                by_way[1] = std::max(by_way[1], std::fabs(ways[1][at + i] - std::min(255.0, w.rgb[i] * 255 + below)));
                by_way[2] = std::max(by_way[2], std::fabs(ways[2][at + i] - (w.rgb[i] * w.a * 255 + below)));
            }
        }
    std::printf("     %s: %ld px shown, %ld faded, %ld cut off, %ld in the band alone; of 255 off by at most %.2f, seen "
                "direct %.2f, premultiplied %.2f, straight %.2f\n",
                what, shown, faded, hidden, banded, off, by_way[0], by_way[1], by_way[2]);
    return off <= 2 && by_way[0] <= 2 && by_way[1] <= 3 && by_way[2] <= 3 && faded && hidden && (banded > 0) == c.band();
}

/* q with c, which has no band, is what source alpha blending gives: over
 * the dial and by itself, byte for byte but for the last one's rounding. */
bool as_source_alpha(const char *what, const Quad &q, const Contour &c, float opacity)
{
    long other = 0, all = 0;
    int most = 0;
    for (int over = 0; over < 2; over++) {
        Pixels px[2];
        for (int i = 0; i < 2; i++) {
            clear();
            if (over)
                lay(dial(), GL_ONE);
            if (!paint(q, i ? As::SourceAlpha : As::Service, c, opacity))
                return false;
            px[i] = read();
        }
        for (size_t i = 0; i < px[0].size(); i++) {
            const int d = std::abs(px[0][i] - px[1][i]);
            other += d != 0;
            all++;
            most = std::max(most, d);
        }
    }
    std::printf("     %s: %ld of %ld bytes other than by source alpha, by at most %d\n", what, other, all, most);
    return most <= 1;
}

/* q, a picture without a contour, is what its CPU twin makes of data at
 * every pixel: under 0.1 levels off in the mean, and 99.9% of them by 2 at
 * most (a GPU places what it samples to 1/256 of a texel). */
bool as_twin(const char *what, const Quad &q, const uint8_t *data,
             void (*twin)(const uint8_t *, uint32_t, uint32_t, double, double, double[3]))
{
    clear();
    if (!paint(q, As::Plain, Contour(), 1))
        return false;
    const Pixels px = read();
    double sum = 0, most = 0;
    long far = 0, n = 0;
    for (int y = 0; y < (int)q.rect.h; y++)
        for (int x = 0; x < (int)q.rect.w; x++, n++) {
            double rgb[3], worst = 0;
            twin(data, VW, q.vh, (x + 0.5) / q.rect.w, (y + 0.5) / q.rect.h, rgb);
            const uint8_t *at = &px[((size_t)(y + q.rect.y) * W + x + q.rect.x) * 4];
            for (int i = 0; i < 3; i++) {
                const double off = std::fabs(at[i] - std::floor(rgb[i] + 0.5));
                sum += off / 3;
                worst = std::max(worst, off);
            }
            far += worst > 2;
            most = std::max(most, worst);
        }
    std::printf("     %s: %ld px, off by %.4f in the mean, by more than 2 at %.3f%%, by at most %.0f\n", what, n, sum / n,
                100.0 * far / n, most);
    return sum / n < 0.1 && far * 1000 <= n;
}

/* How wide the lines of q's picture, one pixel each, are drawn: the least
 * and the most, in px of the panel. The lines are hi on lo, every 17th pixel
 * down the picture or across it, so they lie on every pixel of a block. */
void line_widths(const Quad &q, bool across, int lo, int hi, double *least, double *most)
{
    *least = 1e9;
    *most = 0;
    clear();
    if (!paint(q, As::Plain, Contour(), 1))
        return;
    const Pixels px = read();
    const double scale = across ? (double)q.rect.h / q.vh : (double)q.rect.w / VW;
    const int lines = (int)(across ? q.vh : VW) / 17;
    for (int l = 0; l < lines; l++) {
        const int mid = (int)((17 * l + 8.5) * scale), half = (int)(8 * scale);
        double wide = 0;
        for (int i = std::max(0, mid - half); i <= mid + half; i++) {
            const int x = q.rect.x + (across ? (int)q.rect.w / 2 : i), y = q.rect.y + (across ? i : (int)q.rect.h / 2);
            wide += (double)(px[((size_t)y * W + x) * 4 + 1] - lo) / (hi - lo);
        }
        *least = std::min(*least, wide);
        *most = std::max(*most, wide);
    }
}

/* A picture of VW x vh in the atlas and packed, each in a texture. */
struct Picture {
    std::vector<uint8_t> atlas, blocks;
    unsigned atlas_tex, block_tex;
    template <typename Yuv> Picture(uint32_t vh, Yuv yuv) : atlas((size_t)VW * crk::atlas_height(vh)), blocks(crk::block_bytes(VW, vh))
    {
        for (uint32_t y = 0; y < vh; y++)
            for (uint32_t x = 0; x < VW; x++)
                atlas[(size_t)y * VW + x] = (uint8_t)yuv(x, y, 0);
        for (uint32_t y = 0; y < vh / 2; y++)
            for (uint32_t x = 0; x < VW; x++)
                atlas[(size_t)(vh + y) * VW + x] = (uint8_t)yuv(x % (VW / 2) * 2, y * 2, x < VW / 2 ? 1 : 2);
        crk::pack_blocks(atlas.data(), VW, vh, blocks.data(), 1);
        atlas_tex = texture((int)VW, (int)crk::atlas_height(vh), GL_LUMINANCE, atlas.data());
        block_tex = texture((int)crk::block_texels_w(VW), (int)crk::block_texels_h(vh), GL_RGBA, blocks.data());
        auto param = gl<void (*)(unsigned, unsigned, int)>("glTexParameteri");
        param(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (int)GL_NEAREST);
        param(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (int)GL_NEAREST);
    }
};

/* A map's kinds of detail: dark ground, two shades of land, water, bright
 * roads of every slope and width, a coloured route, small bright marks. */
int map_yuv(uint32_t x, uint32_t y, int plane)
{
    const int ground[3] = {38, 134, 122}, land[3] = {52, 122, 124}, water[3] = {44, 150, 110}, road[3] = {176, 128, 128},
              route[3] = {128, 190, 74}, mark[3] = {240, 128, 128};
    const int *c = (x / 90 + y / 70) % 3 == 0 ? land : (x / 130 + 2 * (y / 85)) % 5 == 0 ? water : ground;
    for (int r = 0; r < 9; r++) {
        const double slope = 0.23 * (r - 4), away = std::fabs(y - (40 * r + slope * ((double)x - 544))) / std::sqrt(1 + slope * slope);
        if (away < 0.6 + 0.5 * (r % 4))
            c = road;
    }
    if (std::fabs(x - (300 + 0.9 * y)) < 7)
        c = route;
    if (x % 97 < 24 && y % 61 < 9 && ((x * 7 + (y % 61) * 5) / 3) % 4 < 2)
        c = mark;
    return c[plane];
}

/* The shaders that enlarge a picture smoothly: with a contour as the kit's
 * are, by themselves as their twins, and what they are for. */
void smooth(const Quad &exact, const Quad &packed, const Contour &c)
{
    Quad atlas = exact, blocks = packed;
    atlas.plain = kSmoothAtlasFragmentShader;
    blocks.plain = kSmoothBlockFragmentShader;
    const Contour band = banded(c);
    ok("smooth GL: the atlas", as_reference("atlas", atlas, c, 1));
    ok("smooth GL: the packed blocks", as_reference("blocks", blocks, c, 1));
    ok("smooth GL: while its target fades", as_reference("atlas at 0.4", atlas, c, 0.4f));
    ok("smooth GL: a band: the atlas", as_reference("atlas", atlas, band, 1));
    ok("smooth GL: a band: the packed blocks", as_reference("blocks", blocks, band, 1));
    ok("smooth GL: a band: while its target fades", as_reference("blocks at 0.4", blocks, band, 0.4f));
    ok("smooth GL: no band: the atlas at source alpha", as_source_alpha("atlas", atlas, c, 1));
    ok("smooth GL: no band: the packed blocks at source alpha", as_source_alpha("blocks", blocks, c, 1));
    Contour holes = c;
    holes.points.clear();
    ok("smooth GL: holes alone", as_reference("holes", blocks, holes, 1));
    for (Quad *q : {&atlas, &blocks}) {
        q->turn.rotate = 20;
        q->turn.sx = 0.8f;
        q->turn.px = q->rect.w / 2.0f;
        q->turn.py = q->rect.h / 2.0f;
        ok("smooth GL: a turned and scaled video, its band with it", as_reference("turned", *q, band, 1));
        q->turn = Turn();
    }

    const uint32_t vh = 360;
    const Picture map(vh, map_yuv);
    atlas.rect = blocks.rect = Rect{110, 75, 1700, 562};
    atlas.vh = blocks.vh = vh;
    atlas.texture = map.atlas_tex;
    blocks.texture = map.block_tex;
    ok("smooth GL: the atlas as its CPU twin", as_twin("atlas", atlas, map.atlas.data(), smooth_atlas_rgb));
    ok("smooth GL: the packed blocks as their CPU twin", as_twin("blocks", blocks, map.blocks.data(), smooth_block_rgb));

    for (int across = 0; across < 2; across++) {
        const Picture soft(vh, [&](uint32_t x, uint32_t y, int plane) {
            return plane ? 128 : (across ? y : x) % 17 == 8 ? 192 : 64;
        });
        const Picture hard(vh, [&](uint32_t x, uint32_t y, int plane) {
            return plane ? 128 : (across ? y : x) % 17 == 8 ? 255 : 0;
        });
        atlas.texture = soft.atlas_tex;
        blocks.texture = hard.block_tex;
        Quad nearest = blocks;
        nearest.plain = crk::kBlockFragmentShader;
        double least[3], most[3];
        line_widths(atlas, across, 64, 192, &least[0], &most[0]);
        line_widths(blocks, across, 0, 255, &least[1], &most[1]);
        line_widths(nearest, across, 0, 255, &least[2], &most[2]);
        std::printf("     lines of one pixel %s are %.2f to %.2f px wide, packed %.2f to %.2f, and %.2f to %.2f by the kit's "
                    "shader\n", across ? "across" : "down", least[0], most[0], least[1], most[1], least[2], most[2]);
        ok(across ? "smooth GL: a line across is as wide in any place" : "smooth GL: a line down is as wide in any place",
           least[0] > 1.3 && most[0] - least[0] < 0.3);
        ok(across ? "smooth GL: and packed: across" : "smooth GL: and packed: down",
           least[1] > 1.3 && most[1] - least[1] < 0.3);
        ok("smooth GL: which the kit's packed shader fails", most[2] - least[2] > 0.9);
    }
}

bool picture(const std::string &path, const Pixels &px)
{
    std::FILE *f = std::fopen(path.c_str(), "wb");
    if (!f)
        return false;
    std::fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (size_t i = 0; i < px.size(); i += 4)
        std::fwrite(&px[i], 1, 3, f);
    return std::fclose(f) == 0;
}

}  // namespace

int main()
{
    std::string why;
    if (!context(&why)) {
        if (std::getenv("CR_REQUIRE_GL")) {
            std::printf("FAIL contour GL: %s, and CR_REQUIRE_GL is set\n", why.c_str());
            return 1;
        }
        std::printf("skip contour_gl_check: %s: the contour's shaders are not drawn on this host\n", why.c_str());
        return 0;
    }
    /* A video of strong colours side by side, so its chroma changes all
     * along the contour, and its packed blocks. */
    std::vector<uint8_t> atlas((size_t)VW * crk::atlas_height(VH)), blocks(crk::block_bytes(VW, VH));
    for (uint32_t y = 0; y < VH; y++)
        for (uint32_t x = 0; x < VW; x++)
            atlas[(size_t)y * VW + x] = (uint8_t)(60 + (x * 7 + y * 3) % 160);
    for (uint32_t y = 0; y < VH / 2; y++)
        for (uint32_t x = 0; x < VW; x++)
            atlas[(size_t)(VH + y) * VW + x] = (uint8_t)(((x / 16 + y / 16) & 1) ? 70 : 190);
    crk::pack_blocks(atlas.data(), VW, VH, blocks.data(), 1);
    const unsigned atlas_tex = texture((int)VW, (int)crk::atlas_height(VH), GL_LUMINANCE, atlas.data());
    const unsigned block_tex =
        texture((int)crk::block_texels_w(VW), (int)crk::block_texels_h(VH), GL_RGBA, blocks.data());
    auto param = gl<void (*)(unsigned, unsigned, int)>("glTexParameteri");
    param(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (int)GL_NEAREST);
    param(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (int)GL_NEAREST);
    ok("contour GL: a panel to draw on", framebuffer() != 0);

    /* The phone's 1088x480 enlarged to 1632x720. */
    const Rect big{144, 0, 1632, 720}, below{144, 560, 1632, 90};
    const Quad exact{crk::kAtlasFragmentShader, atlas_tex, big, false, Turn()};
    const Quad packed{crk::kBlockFragmentShader, block_tex, big, false, Turn()};
    const Contour c = panel();
    ok("contour GL: the exact atlas", as_reference("atlas", exact, c, 1));
    ok("contour GL: the packed blocks", as_reference("blocks", packed, c, 1));
    ok("contour GL: the atlas's edge",
       as_reference("edge", {kEdgeAtlasFragmentShader, atlas_tex, below, true, Turn()}, c, 1));
    ok("contour GL: the packed blocks' edge",
       as_reference("packed edge", {kEdgeBlockFragmentShader, block_tex, below, true, Turn()}, c, 1));
    ok("contour GL: while its target fades", as_reference("atlas at 0.4", exact, c, 0.4f));

    const Quad edge{kEdgeAtlasFragmentShader, atlas_tex, below, true, Turn()};
    const Quad packed_edge{kEdgeBlockFragmentShader, block_tex, below, true, Turn()};
    const Contour band = banded(c);
    ok("contour GL: a band: the exact atlas", as_reference("atlas", exact, band, 1));
    ok("contour GL: a band: the packed blocks", as_reference("blocks", packed, band, 1));
    ok("contour GL: a band: the atlas's edge", as_reference("edge", edge, band, 1));
    ok("contour GL: a band: the packed blocks' edge", as_reference("packed edge", packed_edge, band, 1));
    ok("contour GL: a band: while its target fades", as_reference("atlas at 0.4", exact, band, 0.4f));
    Contour lit = band;
    lit.cover = 0;
    lit.light = 1;
    ok("contour GL: a band by its width alone", as_reference("cover 0, light 1", exact, lit, 1));
    lit.under = 240;
    lit.cover = 1;
    lit.light = 0;
    ok("contour GL: the widest, all cover and no light", as_reference("cover 1, light 0", exact, lit, 1));

    ok("contour GL: no band: the atlas as before", as_source_alpha("atlas", exact, c, 1));
    ok("contour GL: no band: the packed blocks as before", as_source_alpha("blocks", packed, c, 1));
    ok("contour GL: no band: the atlas's edge as before", as_source_alpha("edge", edge, c, 1));
    ok("contour GL: no band: the packed blocks' edge as before", as_source_alpha("packed edge", packed_edge, c, 1));
    ok("contour GL: no band: as before while its target fades", as_source_alpha("atlas at 0.4", exact, c, 0.4f));
    if (const char *to = std::getenv("CR_PICTURES"))
        for (Way way : {Way::Direct, Way::Premultiplied, Way::Straight})
            ok("contour GL: a picture written",
               picture(std::string(to) + "/contour-band-" + kWays[(int)way] + ".ppm", seen(exact, band, 1, way)));

    Contour sharp = c;
    sharp.round = sharp.feather = sharp.hole_feather = 0;
    ok("contour GL: no feather, no radius", as_reference("sharp", exact, sharp, 1));
    Contour holes = c;
    holes.points.clear();
    ok("contour GL: holes alone", as_reference("holes", exact, holes, 1));
    Contour three;
    std::string err;
    contour_points("300,600 960,60 1700,640", &three, &err);
    three.round = 120;
    three.feather = 240;
    ok("contour GL: a triangle, its corners past a right angle", as_reference("triangle", exact, three, 1));
    Quad turned = exact;
    turned.turn.rotate = 20;
    turned.turn.sx = 0.8f;
    turned.turn.px = big.w / 2.0f;
    turned.turn.py = big.h / 2.0f;
    ok("contour GL: a turned and scaled video: the contour stays where it is on the panel",
       as_reference("turned", turned, c, 1));
    ok("contour GL: and its band with it", as_reference("turned", turned, band, 1));
    smooth(exact, packed, c);
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures != 0;
}
