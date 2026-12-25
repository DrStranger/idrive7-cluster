/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* A host's contour (src/contour.h) drawn by a GLES context on the host
 * (gl_host.h) with the service's own shaders and uniforms, over a panel of
 * 1920x720 that shows something else, blended as the service's quads are:
 * the exact atlas, the packed blocks and the edge of each, compared pixel by
 * pixel with the same shader without a contour laid over the panel by the
 * reference's alpha (contour_ref.h). So the shaders compile, their alpha is
 * the reference's, the picture's colours are what they are without one up to
 * the last pixel of the fade, and what lies under is covered once. Skipped,
 * and says so, where the host has no EGL; failed instead with CR_REQUIRE_GL
 * set (CI). */
#include <cmath>
#include <cstring>
#include <vector>

#include "block_pack.h"
#include "compositor.h"
#include "contour_ref.h"
#include "gl_host.h"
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

/* q drawn with c (null: without) over a panel all of back; empty when a
 * shader does not compile. */
Pixels draw(const Quad &q, const Contour *c, const float back[4], float opacity)
{
    const std::string fs = c ? contour_shader(q.plain) : std::string(q.plain);
    const unsigned prog = program(c ? kContourVertexShader : kQuadVertexShader, fs);
    if (!prog)
        return Pixels();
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
    const float size[2] = {(float)VW, (float)VH};
    set("u_size", size, 2, 1);
    set("u_opacity", &opacity, 1, 1);
    if (q.edge) {   /* the picture's bottom rows on past it, 60 px, fading in over 30 */
        const float edge[4] = {VH - 3 + 0.5f, -30, 60, 30}, look[2] = {90, 6};
        set("u_edge", edge, 4, 1);
        set("u_look", look, 2, 1);
    }
    if (c) {
        ContourUniforms u;
        u.set(*c);
        const ContourPlace p(q.rect, q.turn);
        set("u_ct_edge", u.edge, 4, 12);
        set("u_ct_corner", u.corner, 4, 8);
        set("u_ct_hole", u.hole, 4, 4);
        set("u_ct_look", u.look, 4, 1);
        set("u_ct_at", p.at, 4, 1);
        set("u_ct_axes", p.axes, 4, 1);
    }
    gl<void (*)(int, int, int, int)>("glViewport")(0, 0, W, H);
    gl<void (*)(float, float, float, float)>("glClearColor")(back[0], back[1], back[2], back[3]);
    gl<void (*)(unsigned)>("glClear")(GL_COLOR_BUFFER_BIT);
    gl<void (*)(unsigned)>("glEnable")(GL_BLEND);
    gl<void (*)(unsigned, unsigned, unsigned, unsigned)>("glBlendFuncSeparate")(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
                                                                                GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    gl<void (*)(unsigned, unsigned)>("glBindTexture")(GL_TEXTURE_2D, q.texture);
    const float at[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    gl<void (*)(unsigned, int, unsigned, unsigned char, int, const void *)>("glVertexAttribPointer")(0, 2, GL_FLOAT, 0,
                                                                                                    0, at);
    gl<void (*)(unsigned)>("glEnableVertexAttribArray")(0);
    gl<void (*)(unsigned, int, int)>("glDrawArrays")(GL_TRIANGLE_STRIP, 0, 4);
    Pixels px((size_t)W * H * 4), out(px.size());
    gl<void (*)(unsigned, int)>("glPixelStorei")(GL_PACK_ALIGNMENT, 1);
    gl<void (*)(int, int, int, int, unsigned, unsigned, void *)>("glReadPixels")(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE,
                                                                                  px.data());
    for (int y = 0; y < H; y++)
        std::memcpy(&out[(size_t)y * W * 4], &px[(size_t)(H - 1 - y) * W * 4], (size_t)W * 4);
    return out;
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

/* q with c over the panel is q alone laid over it by the reference's alpha
 * times opacity, to 2 levels of 255 in every channel. */
bool as_reference(const char *what, const Quad &q, const Contour &c, float opacity)
{
    const float black[4] = {0, 0, 0, 0}, back[4] = {40 / 255.0f, 200 / 255.0f, 90 / 255.0f, 1};
    const Pixels alone = draw(q, nullptr, black, 1), over = draw(q, &c, back, opacity),
                 clear = draw(q, &c, black, opacity);
    if (alone.empty() || over.empty() || clear.empty())
        return false;
    const Reference ref(c);
    double colour = 0, alpha = 0;
    long shown = 0, faded = 0, hidden = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const uint8_t *a = &alone[((size_t)y * W + x) * 4], *o = &over[((size_t)y * W + x) * 4],
                          *k = &clear[((size_t)y * W + x) * 4];
            /* a[3]: 255 where the quad is (an edge's fade: less, and its colour with it) */
            const double by = a[3] / 255.0 * ref.alpha(x + 0.5, y + 0.5) * opacity;
            alpha = std::max(alpha, std::fabs(k[3] - by * 255));
            shown += by > 0.996;
            faded += by > 0.004 && by <= 0.996;
            hidden += a[3] && by <= 0.004;
            if (a[3] < 255 && a[3] > 0)
                continue;
            for (int i = 0; i < 3; i++)
                colour = std::max(colour, std::fabs(o[i] - (back[i] * 255 * (1 - by) + a[i] * by)));
        }
    std::printf("     %s: %ld px shown, %ld faded, %ld cut off; alpha within %.2f and colour within %.2f of 255\n", what,
                shown, faded, hidden, alpha, colour);
    return alpha <= 2 && colour <= 2 && faded && hidden;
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
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures != 0;
}
