/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* Host test of a host's contour in the compositor (contour.h, compositor.h
 * "host"), on the fake renderer. Every flush of the panel is looked at as
 * the display would show it: a video of the hosted producer drawn whole in
 * one of them, or missing from one it was in, counts.
 * - the first flush of a hosted video has the contour, in the exact atlas,
 *   in packed blocks when it pans, and with packed blocks only;
 * - a new contour, a hole put in and taken out: the same quads, only their
 *   uniforms, at the next flush, nothing written again;
 * - a contour begun and ended under a video that is drawn: other quads over
 *   the same buffers in one flush, no frame without the picture;
 * - the host ended, its client gone, or a host without a contour in its
 *   place: a video still where the last host put it keeps that contour,
 *   until it is in the new host's rect; neither a host that waits nor a
 *   hidden one changes that;
 * - its move into that rect held back, as another video's is: with the
 *   contour as long as it is where it was;
 * - marked, where no host has shown the target yet (the service started
 *   again, and the producer's client sent its layers again): not drawn, and
 *   the target not taken for it, until a host has it;
 * - the scene lost and published again: its first flush has it;
 * - the edge on the picture too, and no edge where its shader is refused;
 * - a masked video covers nothing: the video under it is written whole;
 * - never drawn by the composite, also when it was before, and not drawn at
 *   all while it cannot leave it;
 * - a band in which the picture lies under what is below it: from the first
 *   flush, changed, begun and ended by uniforms alone, in packed blocks, on
 *   an edge, after its host; the quads of a contour blended premultiplied
 *   and no others;
 * - shaders, uniforms or blending the display refuses: not drawn, and drawn
 *   once it takes them;
 * - a turned video; one that is not the hosted producer's: untouched, with
 *   the shader it always had;
 * - the picture enlarged smoothly (video_filter.h): from the first flush, in
 *   a pan too; begun and ended in one flush over the same buffers; for that
 *   alone, and never without a contour; the display refusing the shaders, or
 *   a quad of one at any step: the plain one with the contour, in the same
 *   flush; turned off while drawn, and for a scene the display is without:
 *   not in the next it gets; and where no host asks, every flush as it was. */
#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "../kit/block_pack.h"
#include "../kit/yuv_atlas.h"
#include "../src/compositor.h"
#include "contour_ref.h"
#include "fake_graph.h"
#include "video_filter.h"

using namespace crs;

namespace {

int failures;

void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

struct QuietPort : Port {
    bool available() const override { return true; }
    void request(const TargetSpec &) override {}
    void release(const TargetSpec &) override {}
    void take_over(const TargetSpec &, uint64_t) override {}
    void refresh_slots() override {}
};

const uint32_t W = 1088, H = 480;
const uint64_t kTheme = 1, kProducer = 2, kOther = 3, kTheme2 = 4;
const char *const kFill = "#version 100\nprecision mediump float;\nvoid main() { gl_FragColor = vec4(0.0); }";

const uint32_t SW = 640, SH = 320;   /* another client's video */

std::vector<uint8_t> frame(int seed, uint32_t w = W, uint32_t h = H)
{
    std::vector<uint8_t> f((size_t)w * (h + h / 2));
    for (uint32_t y = 0; y < h + h / 2; y++)
        for (uint32_t x = 0; x < w; x++)
            f[(size_t)y * w + x] = (uint8_t)(y < h ? ((x + y) / 8 + seed * 7) & 0xff : 128);
    return f;
}

Rect R(int x, int y, uint32_t w, uint32_t h)
{
    Rect r;
    r.x = x; r.y = y; r.w = w; r.h = h;
    return r;
}

const Rect kPlace = R(144, 0, 1632, 720);   /* the phone's 1088x480, half as large again */

Contour outline(const std::string &holes = "", float feather = 60)
{
    Contour c;
    std::string err;
    if (!contour_points("144,330 190,240 300,155 515,108 705,93 1215,93 1405,108 1620,155 1730,240 1776,330 1776,420 "
                        "1700,560 1560,650 360,650 220,560 144,420", &c, &err) ||
        !contour_holes(holes, &c, &err))
        std::printf("     %s\n", err.c_str());
    c.round = 40;
    c.feather = feather;
    c.hole_feather = 20;
    return c;
}

struct Rig {
    QuietPort port;
    FakeGpu gpu;
    SlotManager slots{&port, nullptr};
    std::unique_ptr<Compositor> comp;
    int64_t now = 50000;
    int map = 0, panel = 1;
    std::string err;

    /* The panel's flushes since clear(): with the hosted video (other
     * clients' are smaller in these tests) drawn whole;
     * with one drawn with a contour; with none drawn; with a contour's quad
     * that lacks a uniform, whose place is not where the quad is or that is
     * not blended as its shader writes, or another video's quad not blended
     * at source alpha. And of those with a contour, enlarged smoothly. */
    int whole = 0, masked = 0, none = 0, bad = 0, smooth = 0;
    std::vector<int> quads;   /* the videos' quads the last one showed */
    void clear() { whole = masked = none = bad = smooth = 0; }

    explicit Rig(uint32_t videos = 2, uint64_t budget = 0)
    {
        TargetSpec m;
        m.name = "map"; m.slot = 0x100; m.scene_id = 0x010004f0; m.width = W; m.height = H; m.linger_ms = 2000;
        TargetSpec p;
        p.name = "panel"; p.slot = 0x203; p.scene_id = 0x01000400; p.width = 1920; p.height = 720; p.linger_ms = 2000;
        slots.add(m);
        slots.add(p);
        GovernorConfig gc;
        gc.max_bps = budget;
        gc.floor_bps = budget / 3;
        CompositorLimits lim;
        lim.videos = videos;
        lim.pixel_bytes = 64u << 20;
        comp.reset(new Compositor(&gpu, &slots, gc, 250, lim));
        slots.set_scenes(comp.get());
        if (!comp->init(&err))
            std::printf("init: %s\n", err.c_str());
        gpu.watch = [this](const FakeGraph &g) { look(g); };
    }
    bool contoured(int effect) const { return gpu.effects.at(effect).find("contour_pixel") != std::string::npos; }
    bool smoothed(int effect) const
    {
        const std::string &fs = gpu.effects.at(effect);
        return fs == contour_shader(kSmoothAtlasFragmentShader) || fs == contour_shader(kSmoothBlockFragmentShader);
    }
    void look(const FakeGraph &g)
    {
        if (g.name != "panel")
            return;
        quads.clear();
        bool w = false, m = false, s = false;
        for (const auto &kv : g.shown.quads) {
            const FakeQuad &q = kv.second;
            if (!q.textures.count("u_image") || !q.visible || q.uniforms.at("u_opacity")[0] <= 0)
                continue;
            const FakeBuffer &b = g.shown.buffers.at(q.textures.at("u_image"));
            if (q.uniforms.count("u_view") || (b.f == TexFormat::R8 ? b.w != W : b.w != crk::block_texels_w(W)))
                continue;   /* the composite's, another client's */
            quads.push_back(kv.first);
            (contoured(q.effect) ? m : w) = true;
            s = s || smoothed(q.effect);
            bad += !(q.look.blending() == blend_state(contoured(q.effect) ? Blend::Premultiplied : Blend::Alpha));
            if (!contoured(q.effect))
                continue;
            const ContourPlace p(q.r, q.turn);
            for (const char *u : {"u_ct_edge", "u_ct_corner", "u_ct_hole", "u_ct_look", "u_ct_under", "u_ct_at", "u_ct_axes"})
                bad += !q.uniforms.count(u);
            if (q.uniforms.count("u_ct_at") && q.uniforms.count("u_ct_axes"))
                bad += q.uniforms.at("u_ct_at") != std::vector<float>(p.at, p.at + 4) ||
                       q.uniforms.at("u_ct_axes") != std::vector<float>(p.axes, p.axes + 4);
        }
        whole += w;
        masked += m;
        smooth += s;
        none += !w && !m;
    }
    void step(int64_t ms = 10)
    {
        now += ms;
        comp->arrange(now);
        slots.tick(now);
        comp->render(now);
    }
    void run(int64_t ms)
    {
        for (int64_t t = 0; t < ms; t += 10)
            step();
    }
    FakeGraph *g() { return gpu.graph("panel"); }
    LayerParams params(Klass k, Rect r)
    {
        LayerParams p;
        p.klass = k;
        p.rect = r;
        return p;
    }
    /* A theme's layer over the whole panel, and the panel shown. */
    uint32_t theme(uint64_t owner, Klass k = Klass::Overlay)
    {
        const uint32_t id = comp->add_effect(owner, panel, params(k, R(0, 0, 1920, 720)), "", kFill, 0, now, &err);
        step();
        slots.on_shown(0x01000400, now);
        step();
        return id;
    }
    bool host(uint64_t owner, const Contour &c, Rect r = kPlace, bool shown = true, VideoEdge edge = VideoEdge())
    {
        comp->contours();   /* as the hello does */
        Host h;
        h.rect = r;
        h.src = R(0, 0, W, H);
        h.shown = shown;
        h.contour = c;
        h.edge = edge;
        return comp->host_layers(owner, panel, map, h, &err);
    }
    /* The producer's video hosted at r, its first frame offered. */
    uint32_t video(Rect r = kPlace, VideoParams vp = VideoParams(), uint64_t owner = kProducer, bool marked = true)
    {
        LayerParams p = params(Klass::Content, r);
        if (marked)
            p.hosted = "map";
        const uint32_t id = comp->add_video(owner, panel, p, vp, now, &err);
        if (!id)
            std::printf("     add_video: %s\n", err.c_str());
        else
            v(id, owner)->offer(frame(1).data(), now);
        return id;
    }
    VideoLayer *v(uint32_t id, uint64_t owner = kProducer)
    {
        return static_cast<VideoLayer *>(comp->layer(owner, id));
    }
    /* What the last flush shows of the video at a point of the panel, were
     * it white: how much it covers there, and in *lit how bright it is
     * there by itself; 0 where no quad of it is. */
    float alpha(float x, float y, float *lit = nullptr)
    {
        float a = 0, light = 0;
        for (int id : quads) {
            const FakeQuad &q = g()->shown.quads.at(id);
            if (x < q.r.x || y < q.r.y || x >= (float)q.r.x + q.r.w || y >= (float)q.r.y + q.r.h)
                continue;
            float px[4] = {1, 1, 1, q.uniforms.at("u_opacity")[0]};
            if (contoured(q.effect)) {
                ContourUniforms u;
                std::copy(q.uniforms.at("u_ct_edge").begin(), q.uniforms.at("u_ct_edge").end(), u.edge);
                std::copy(q.uniforms.at("u_ct_corner").begin(), q.uniforms.at("u_ct_corner").end(), u.corner);
                std::copy(q.uniforms.at("u_ct_hole").begin(), q.uniforms.at("u_ct_hole").end(), u.hole);
                std::copy(q.uniforms.at("u_ct_look").begin(), q.uniforms.at("u_ct_look").end(), u.look);
                std::copy(q.uniforms.at("u_ct_under").begin(), q.uniforms.at("u_ct_under").end(), u.under);
                const float white[4] = {1, 1, 1, px[3]};
                shader_pixel(u, x, y, white, 0, px);
            }
            a = 1 - (1 - a) * (1 - px[3]);
            light = px[0] + light * (1 - px[3]);
        }
        if (lit)
            *lit = light;
        return a;
    }
    /* Shown inside the outline and not at the panel's corners of it. */
    bool cut() { return alpha(960.5f, 300.5f) == 1 && alpha(160.5f, 20.5f) == 0 && alpha(1700.5f, 700.5f) == 0; }
    LayerState state(uint32_t id) { return comp->state(id, &err); }
};

void first_frames()
{
    for (int kind = 0; kind < 2; kind++) {
        Rig r;
        r.theme(kTheme);
        ok("a host with a contour taken", r.host(kTheme, outline()));
        r.step();
        VideoParams vp;
        vp.always_packed = kind == 1;
        vp.fps = 0;
        const uint32_t id = r.video(kPlace, vp);
        r.run(100);
        ok(kind ? "packed blocks only: shown with the contour, and in no flush without it"
                : "the exact atlas: shown with the contour, and in no flush without it",
           r.state(id) == LayerState::Shown && r.masked > 0 && !r.whole && !r.bad && r.cut());
        if (kind)
            continue;
        /* A pan the budget cannot write whole goes as packed blocks. */
        Rig p(2, 2000000);
        p.theme(kTheme);
        p.host(kTheme, outline());
        p.step();
        const uint32_t pan = p.video();
        p.run(3000);
        bool packed = false, both = false;
        for (int i = 2; i < 60; i++) {
            p.v(pan)->offer(frame(i).data(), p.now);
            p.run(40);
            for (int q : p.quads) {
                const FakeBuffer &b = p.g()->shown.buffers.at(p.g()->shown.quads.at(q).textures.at("u_image"));
                packed = packed || b.f == TexFormat::RGBA8;
                both = both || (packed && b.f == TexFormat::R8);
            }
        }
        p.run(2000);
        for (int q : p.quads)
            both = both || (packed && p.g()->shown.buffers.at(p.g()->shown.quads.at(q).textures.at("u_image")).f ==
                                          TexFormat::R8);
        ok("a pan: packed blocks and the exact atlas again, both with the contour",
           packed && both && p.masked > 10 && !p.whole && !p.bad && p.cut());

        /* The contour going and coming in a pan: each time the same picture,
         * from whichever of the packed buffers has it. */
        std::vector<int> drawn;
        int same = 0, turns = 0;
        auto pictures = [&] {
            std::vector<int> out;
            for (int q : p.quads)
                out.push_back(p.g()->shown.quads.at(q).textures.at("u_image"));
            return out;
        };
        std::vector<int> seen;
        for (int i = 60; i < 140; i++) {
            p.v(pan)->offer(frame(i).data(), p.now);
            p.run(40);
            drawn = pictures();
            p.host(kTheme, i % 2 ? outline() : Contour());
            p.step(0);
            same += pictures() == drawn && p.quads.size() == 1;
            turns++;
            for (int b : drawn)
                if (std::find(seen.begin(), seen.end(), b) == seen.end())
                    seen.push_back(b);
        }
        ok("the contour going and coming in a pan: the same buffer drawn, of all three", same == turns && seen.size() == 3);
    }
}

void live()
{
    Rig r;
    r.theme(kTheme);
    r.host(kTheme, outline());
    r.step();
    const uint32_t id = r.video();
    r.run(200);
    const std::vector<int> quads = r.quads;
    const uint64_t writes = r.g()->writes, serial = r.v(id)->write_stats().frames;
    std::vector<uint64_t> flushes = {r.g()->flushes};
    r.clear();
    ok("the plate's place is the map's", r.alpha(960.5f, 580.5f) == 1);
    r.host(kTheme, outline("700,572,520,128"));
    r.step();
    ok("a hole: at the next flush, on the same quads, nothing written",
       r.g()->flushes == flushes[0] + 1 && r.quads == quads && r.alpha(960.5f, 580.5f) == 0 && r.cut() &&
           r.g()->writes == writes);
    r.host(kTheme, outline());
    r.step();
    ok("taken out: likewise", r.g()->flushes == flushes[0] + 2 && r.quads == quads && r.alpha(960.5f, 580.5f) == 1);
    for (int i = 0; i < 40; i++) {
        r.host(kTheme, outline("", (float)(20 + i)));
        r.step();
    }
    ok("forty more, one a tick: a flush each, never without the picture or its contour",
       r.g()->flushes == flushes[0] + 42 && r.quads == quads && !r.none && !r.whole && !r.bad &&
           r.v(id)->write_stats().frames == serial);
    const uint64_t still = r.g()->flushes;
    r.host(kTheme, outline("", 59));
    r.run(100);
    ok("the same contour again: no flush", r.g()->flushes == still);

    /* Off and on under a picture that is drawn. */
    r.clear();
    r.host(kTheme, Contour());
    r.step();
    ok("the contour ended: the picture whole in one flush, on the same buffers, nothing written",
       r.whole == 1 && !r.none && r.g()->writes == writes && r.alpha(160.5f, 20.5f) == 1 && r.quads != quads);
    r.host(kTheme, outline());
    r.step();
    ok("begun again: likewise",
       r.masked == 1 && !r.none && !r.bad && r.g()->writes == writes && r.cut() && r.g()->shown.quads.size() == 2);
    r.v(id)->offer(frame(9).data(), r.now);
    r.run(200);
    ok("and new frames go on", r.v(id)->write_stats().frames == serial + 1 && r.state(id) == LayerState::Shown);
}

void after_the_host()
{
    /* The producer follows its host a moment later. */
    for (int how = 0; how < 3; how++) {
        Rig r;
        const uint32_t layer = r.theme(kTheme);
        r.theme(kOther, Klass::Alert);
        r.host(kTheme, outline());
        r.step();
        const uint32_t id = r.video();
        r.run(200);
        r.clear();
        if (how == 0)
            r.comp->unhost_layers(kTheme, r.map);
        else if (how == 1)
            r.comp->remove_owner(kTheme);
        else
            r.comp->remove(kTheme, layer);
        r.step();
        r.v(id)->offer(frame(3).data(), r.now);
        r.run(500);
        ok(how == 0   ? "unhosted: the video still there keeps the contour"
           : how == 1 ? "the theme's client gone: likewise"
                      : "the theme's layer gone, so its host waits: likewise",
           !r.whole && !r.none && r.cut());
        /* made again in the same place, as by a producer that has not heard */
        r.comp->remove(kProducer, id);
        const uint32_t late = r.video();
        r.run(100);
        ok("a video made there late has it too", late && !r.whole && r.cut());
    }

    /* Another theme, without a contour, elsewhere. */
    Rig r;
    r.theme(kTheme);
    r.host(kTheme, outline());
    r.step();
    uint32_t id = r.video();
    r.run(200);
    r.clear();
    const Rect other = R(400, 100, W, H);
    r.theme(kTheme2, Klass::Alert);
    r.host(kTheme2, Contour(), other);
    r.run(100);
    ok("another theme hosts without one: the video still at the first theme's rect keeps it", !r.whole && r.cut());
    r.comp->remove(kProducer, id);
    r.v(id = r.video(other));
    r.run(100);
    ok("in the new theme's rect: whole", r.whole && r.alpha(401.5f, 101.5f) == 1 && r.state(id) == LayerState::Shown);
    r.comp->unhost_layers(kTheme2, r.map);
    r.clear();
    r.step();
    r.v(id)->offer(frame(4).data(), r.now);
    r.run(100);
    ok("that theme's host ended, the first one's live again: its contour, wherever the video is",
       !r.whole && r.masked && r.alpha(401.5f, 101.5f) == 0);
    r.comp->remove_owner(kTheme);
    r.run(50);
    r.host(kTheme2, Contour(), other);
    r.run(100);
    r.clear();
    r.comp->unhost_layers(kTheme2, r.map);
    r.v(id)->offer(frame(6).data(), r.now);
    r.run(100);
    ok("the first theme gone, hosted by the other, that host ended: whole as that one had it, the old contour forgotten",
       r.whole && !r.masked && r.alpha(401.5f, 101.5f) == 1);
    r.comp->remove_owner(kTheme2);
    r.run(50);
    ok("a video no host has placed: as it always was", [&] {
        const uint32_t own = r.video(R(0, 0, W, H), VideoParams(), kOther, false);
        r.run(100);
        r.clear();
        r.v(own, kOther)->offer(frame(5).data(), r.now);
        r.run(100);
        return own && r.whole > 0 && r.alpha(1.5f, 1.5f) == 1;
    }());
}

/* A producer that makes its next video before it drops the last one. */
void two_videos()
{
    const Rect other = R(700, 200, W, H);
    Rig r(3);
    r.theme(kTheme);
    r.host(kTheme, outline());
    r.step();
    const uint32_t old = r.video();
    r.run(200);
    r.theme(kTheme2, Klass::Alert);
    r.host(kTheme2, Contour(), other);
    r.step();
    r.video(other);
    r.run(200);
    int at_old = 0;
    std::function<void(const FakeGraph &)> look = r.gpu.watch;
    r.gpu.watch = [&](const FakeGraph &g) {
        look(g);
        if (g.name == "panel")
            for (int q : r.quads)
                at_old += !r.contoured(g.shown.quads.at(q).effect) && g.shown.quads.at(q).r == kPlace;
    };
    r.v(old)->offer(frame(5).data(), r.now);
    r.host(kTheme2, Contour(), R(690, 190, W + 20, H + 20));
    r.run(200);
    ok("a second video in the rect of a host without a contour: the first one, where it was, keeps the last host's",
       r.whole && !at_old);
}

/* A hosted video there before any host: the service is a new one, and the
 * producer's client sent it its layers again. */
void before_the_host()
{
    Rig r;
    const uint32_t id = r.video();
    r.run(300);
    ok("no host yet: the video waits, and the target is not taken for it",
       r.state(id) == LayerState::Waiting && r.err == "no host of map on panel yet" && !r.g());
    r.theme(kTheme);
    r.clear();
    r.v(id)->offer(frame(2).data(), r.now);
    r.run(500);
    ok("a theme's layer, still no host: likewise", !r.whole && !r.masked && r.quads.empty() && r.state(id) == LayerState::Waiting);
    Contour c = outline();
    r.host(kTheme, c, kPlace, false);
    r.run(100);
    ok("a host that shows it nowhere: likewise", !r.whole && !r.masked && r.state(id) == LayerState::Waiting);
    r.host(kTheme, c);
    r.step();
    r.step();
    ok("its host: drawn at once, with the contour", r.masked && !r.whole && !r.bad && r.cut() &&
                                                        r.state(id) == LayerState::Shown);
    r.clear();
    r.comp->remove_owner(kTheme);
    r.run(100);
    ok("and as ever from then on: the host gone, the contour kept", !r.whole && !r.none && r.cut());

    /* The first host is another theme's, with no contour, elsewhere. */
    const Rect other = R(400, 100, W, H);
    Rig n;
    n.theme(kTheme2);
    const uint32_t old = n.video();
    n.host(kTheme2, Contour(), other);
    n.run(200);
    ok("a host without a contour, the video not in its rect: not drawn whole over the target",
       !n.whole && !n.masked && n.state(old) == LayerState::Waiting);
    LayerParams p = n.v(old)->params;
    p.rect = other;
    n.v(old)->params = p;
    n.comp->changed(n.v(old));
    n.run(50);
    ok("moved there: whole", n.whole && n.state(old) == LayerState::Shown && n.alpha(401.5f, 101.5f) == 1);
    n.host(kTheme2, Contour(), R(500, 120, 900, 400));
    n.clear();
    n.v(old)->offer(frame(3).data(), n.now);
    n.run(100);
    ok("that host moved, the video not yet: drawn as it always was", n.whole && !n.none);

    Rig own;
    LayerParams at_home = own.params(Klass::Content, R(0, 0, W, H));
    at_home.hosted = "map";
    const uint32_t home = own.comp->add_video(kProducer, own.map, at_home, VideoParams(), own.now, &own.err);
    own.v(home)->offer(frame(1).data(), own.now);
    own.step();
    ok("marked on the target itself: no host needed", home && own.gpu.graph("map") && own.state(home) != LayerState::Stalled &&
                                                          own.err.find("no host") == std::string::npos);
    Rig eight;
    eight.gpu.no_contours = true;
    eight.theme(kTheme);
    const uint32_t there = eight.video();
    eight.run(100);
    ok("a display without contours (iDrive 8): as it always was", eight.whole && eight.state(there) == LayerState::Shown);
}

/* What is no host in force: the video still there keeps the last one's. */
void not_in_force()
{
    const Contour first = outline("700,572,520,128"), others = outline("400,250,200,200");
    auto kept = [](Rig &r) { return !r.whole && !r.none && r.cut() && r.alpha(960.5f, 640.5f) == 0 && r.alpha(500.5f, 350.5f) == 1; };
    {
        Rig r;
        r.theme(kTheme);
        r.host(kTheme, first);
        r.step();
        r.video();
        r.run(200);
        r.host(kTheme2, others);   /* no layer of its own over it */
        r.run(50);
        r.clear();
        r.comp->unhost_layers(kTheme, r.map);
        r.run(100);
        ok("another client's host that waits: not its contour", kept(r));
    }
    Rig r;
    r.theme(kTheme);
    r.host(kTheme, first);
    r.step();
    r.video();
    r.run(200);
    r.clear();
    r.host(kTheme, others, kPlace, false);
    r.run(100);
    ok("the host hidden, with another contour: the video still there keeps the one it had", kept(r));
    r.host(kTheme, Contour(), kPlace, false);
    r.run(100);
    ok("hidden, with none: likewise", kept(r));
    Host h;
    h.rect = kPlace;
    h.src = R(0, 0, W, H);
    h.shown = false;
    h.hide = true;
    r.comp->host_layers(kTheme, r.panel, r.map, h, &r.err);
    r.run(100);
    ok("hosted and hidden (hide), so live: likewise", kept(r) && r.comp->layer_hosts().begin()->second.live);
    h.contour = others;
    r.comp->host_layers(kTheme, r.panel, r.map, h, &r.err);
    r.run(100);
    ok("the same with another contour: likewise", kept(r));
}

void again()
{
    Rig r;
    r.theme(kTheme);
    r.host(kTheme, outline("700,572,520,128"));
    r.step();
    const uint32_t id = r.video();
    r.run(200);
    const int scenes = r.gpu.scenes;
    r.clear();
    r.slots.on_lost(0x01000400, "fetch removed", r.now);
    r.run(30);
    r.comp->unpublish(r.slots.targets()[r.panel]);
    r.comp->publish(r.slots.targets()[r.panel], &r.err);
    r.v(id)->offer(frame(6).data(), r.now);
    r.run(3000);
    r.slots.on_shown(0x01000400, r.now);
    r.run(200);
    ok("the scene published again: the contour and its hole in its first flush",
       r.gpu.scenes > scenes && r.masked && !r.whole && !r.bad && r.cut() && r.alpha(960.5f, 580.5f) == 0 &&
           r.state(id) == LayerState::Shown);
}

void edges()
{
    VideoEdge e;
    e.top = 0;
    e.bottom = 60;
    e.fade = 20;
    e.dim = 90;
    e.blur = 6;
    const Rect place = R(144, 40, 1632, 600);
    {
        Rig r;
        r.theme(kTheme);
        r.host(kTheme, outline(), place, true, e);
        r.step();
        r.video(place);
        r.run(200);
        ok("an edge and a contour: both of the picture's quads have it", r.quads.size() == 2 && !r.whole && !r.bad &&
                                                                             r.alpha(960.5f, 645.5f) < 0.2f &&
                                                                             r.alpha(960.5f, 645.5f) > 0);
        r.clear();
        r.host(kTheme, outline("900,560,200,100"), place, true, e);
        r.step();
        ok("a hole: in both", r.alpha(960.5f, 645.5f) == 0 && r.alpha(960.5f, 620.5f) == 0 && !r.none && !r.whole && !r.bad);
        r.host(kTheme, outline(), place);
        r.step();
        ok("the edge ended: the picture with its contour", r.quads.size() == 1 && !r.whole && !r.none);
        r.host(kTheme, Contour(), place, true, e);
        r.step();
        ok("the edge without a contour: the shaders it always had", r.quads.size() == 2 && r.whole == 1 && !r.none);
    }
    Rig r;
    r.gpu.reject = "a * u_opacity), d)";   /* the edges' variants only */
    r.theme(kTheme);
    r.host(kTheme, outline(), place, true, e);
    r.step();
    r.video(place);
    r.run(200);
    ok("the edge's shader refused: the picture with its contour, no edge", r.quads.size() == 1 && !r.whole && r.masked);
}

Contour banded(float under, float cover = 0.35f, float light = 0.5f, const std::string &holes = "")
{
    Contour c = outline(holes, 22);
    c.under = under;
    c.cover = cover;
    c.light = light;
    return c;
}

void bands()
{
    auto near = [](float a, float b) { return std::fabs(a - b) < 0.02f; };
    const float x = 960.5f, in = 93 + 22.5f;   /* 22 px in from the outline's flat top: past the feather */
    const float t = 22.5f / 92, C = 0.35f + 0.65f * t * t * (3 - 2 * t), L = 0.5f + 0.5f * t * t * (3 - 2 * t);
    float lit = 0;
    Rig r;
    r.theme(kTheme);
    r.host(kTheme, banded(92));
    r.step();
    const uint32_t id = r.video();
    r.run(200);
    ok("a band: in every flush from the first, the picture under what is below it at the outline, over it inside",
       r.state(id) == LayerState::Shown && r.masked && !r.whole && !r.bad && near(r.alpha(x, in, &lit), C) &&
           near(lit, L) && r.alpha(x, 300.5f, &lit) == 1 && lit == 1 && r.alpha(x, 92.5f, &lit) == 0 && lit == 0);

    const std::vector<int> quads = r.quads;
    const uint64_t writes = r.g()->writes, flushes = r.g()->flushes;
    const int styled = r.g()->shown.quads.at(quads.at(0)).styles;
    r.clear();
    int as_said = 0;
    for (int i = 0; i < 40; i++) {
        /* wider and narrower, none at every fifth */
        const Contour c = banded(i % 5 ? (float)(10 + i * 5) : 0, i / 40.0f, 1 - i / 40.0f);
        r.host(kTheme, c);
        r.step();
        const Written w = Reference(c).written(x, in, std::vector<double>{1, 1, 1}.data());
        as_said += near(r.alpha(x, in, &lit), (float)w.a) && near(lit, (float)w.rgb[0]);
    }
    ok("forty others and none, one a tick: a flush each, on the same quads, only their uniforms",
       r.g()->flushes == flushes + 40 && r.quads == quads && r.g()->writes == writes && as_said == 40 &&
           r.g()->shown.quads.at(quads.at(0)).styles == styled && !r.whole && !r.none && !r.bad);
    r.host(kTheme, banded(0, 0.35f, 0.5f));
    r.step();
    const uint64_t still = r.g()->flushes;
    r.host(kTheme, outline("", 22));
    r.run(100);
    ok("a width of 0 is no band, whatever its cover and light: the same contour, no flush", r.g()->flushes == still);
    r.host(kTheme, banded(92, 0.35f, 0.5f, "700,80,520,128"));
    r.step();
    ok("a hole in the band: nothing of the picture", r.alpha(x, in, &lit) == 0 && lit == 0 && r.quads == quads && !r.none);
    r.host(kTheme, banded(92));
    r.step();
    r.clear();
    r.comp->remove_owner(kTheme);
    r.v(id)->offer(frame(3).data(), r.now);
    r.run(300);
    ok("the theme gone: the video still there keeps its band", !r.whole && !r.none && !r.bad && near(r.alpha(x, in), C));
    r.theme(kTheme2);
    r.host(kTheme2, Contour());
    r.run(50);
    ok("then hosted without a contour: whole, at source alpha again", r.whole && !r.bad && r.alpha(160.5f, 20.5f) == 1);

    /* Packed blocks, and an edge: 60 px past the picture's bottom at 640,
     * its first 20 over it. */
    VideoEdge e;
    e.bottom = 60;
    e.fade = 20;
    e.dim = 90;
    const Rect place = R(144, 40, 1632, 600);
    Rig p;
    p.theme(kTheme);
    p.host(kTheme, banded(92), place, true, e);
    p.step();
    VideoParams packed;
    packed.always_packed = true;
    packed.fps = 0;
    p.video(place, packed);
    p.run(200);
    const float at = 645.5f, s = (650 - at) / 22, u = (650 - at) / 92;
    const float w = s * s * (3 - 2 * s), c = 0.35f + 0.65f * u * u * (3 - 2 * u);
    ok("packed blocks and an edge: the band on both", p.quads.size() == 2 && p.masked && !p.whole && !p.bad &&
                                                         std::fabs(p.alpha(x, at) - w * c) < 0.005f && p.alpha(x, 300.5f) == 1);
}

/* Another client's video under the hosted one, within its place. */
uint32_t under(Rig &r)
{
    VideoParams vp;
    vp.w = SW;
    vp.h = SH;
    const uint32_t id = r.comp->add_video(kOther, r.panel, r.params(Klass::Ambient, R(480, 160, SW, SH)), vp, r.now, &r.err);
    r.v(id, kOther)->offer(frame(1, SW, SH).data(), r.now);
    return id;
}

void covering()
{
    const Rect at = R(400, 100, W, H);
    Rig r;
    r.theme(kTheme);
    const uint32_t low = under(r);
    r.host(kTheme, Contour(), at);
    r.step();
    r.video(at);
    r.run(200);
    ok("no contour: the hosted video hides the one under it", r.v(low, kOther)->hidden_mask() != nullptr);
    r.v(low, kOther)->offer(frame(20, SW, SH).data(), r.now);
    r.run(200);
    std::vector<uint8_t> newest = frame(20, SW, SH);
    crk::round_levels(newest.data(), frame(20, SW, SH).data(), newest.size(), 2);
    auto written = [&] {
        for (const auto &kv : r.g()->shown.buffers)
            if (kv.second.f == TexFormat::R8 && kv.second.px == newest)
                return true;
        return false;
    };
    const bool stale = !written();
    r.clear();
    r.host(kTheme, outline(), at);
    r.step();
    ok("a contour: it covers nothing, and what it uncovers is written in the flush that shows it",
       stale && r.v(low, kOther)->hidden_mask() == nullptr && written() && r.masked == 1 && !r.whole);
    r.host(kTheme, banded(92, 1, 1), at);
    r.run(50);
    ok("nor with a band that covers all it may", r.v(low, kOther)->hidden_mask() == nullptr && r.masked && !r.whole);
}

void composites()
{
    /* Room for two videos: three on the panel are drawn by its composite,
     * so none of them can have a contour there. */
    Rig r;
    r.theme(kTheme);
    r.host(kTheme, outline(), R(400, 100, W, H));
    r.step();
    const uint32_t id = r.video(R(400, 100, W, H));
    r.run(100);
    VideoParams small;
    small.w = 320;
    small.h = 160;
    uint32_t a = r.comp->add_video(kOther, r.panel, r.params(Klass::Content, R(0, 0, 320, 160)), small, r.now, &r.err);
    r.v(a, kOther)->offer(frame(2).data(), r.now);
    uint32_t b = r.comp->add_video(kOther, r.panel, r.params(Klass::Content, R(0, 200, 320, 160)), small, r.now, &r.err);
    ok("two more videos: composed together, the hosted one by itself with its contour",
       a && b && r.comp->composite(r.panel) && r.comp->composite(r.panel)->sources() == 2 &&
           !r.comp->composite(r.panel)->has(id));
    r.v(b, kOther)->offer(frame(3).data(), r.now);
    r.run(100);
    ok("in no flush without it", !r.whole && r.masked && r.state(id) == LayerState::Shown);

    /* Composed while its host has none; then it begins. */
    Rig s;
    s.theme(kTheme);
    s.host(kTheme, Contour(), R(400, 100, W, H));
    s.step();
    const uint32_t hosted = s.video(R(400, 100, W, H));
    s.run(100);
    a = s.comp->add_video(kOther, s.panel, s.params(Klass::Content, R(0, 0, 320, 160)), small, s.now, &s.err);
    s.v(a, kOther)->offer(frame(2).data(), s.now);
    s.run(100);
    b = s.comp->add_video(kOther, s.panel, s.params(Klass::Content, R(0, 200, 320, 160)), small, s.now, &s.err);
    s.v(b, kOther)->offer(frame(3).data(), s.now);
    s.run(1500);
    ok("three videos without a contour: one composite", s.comp->composite(s.panel) && s.comp->composite(s.panel)->has(hosted));
    auto composed = [&](Rig &rig) {   /* the composite's quads shown where only the hosted video is */
        int n = 0;
        for (const auto &kv : rig.g()->shown.quads)
            n += kv.second.uniforms.count("u_view") && kv.second.visible && kv.second.uniforms.at("u_opacity")[0] > 0 &&
                 kv.second.r.x == 400;
        return n;
    };
    ok("the hosted one among them", composed(s) > 0);
    s.clear();
    s.host(kTheme, outline(), R(400, 100, W, H));
    s.step();
    ok("its host's contour begins: out of the composite in the next flush", composed(s) == 0 && !s.whole);
    s.run(200);
    ok("and drawn by itself with it",
       s.state(hosted) == LayerState::Shown && s.masked && !s.whole && s.alpha(960.5f, 300.5f) == 1 && s.alpha(405.5f, 105.5f) == 0);

    /* The same right after a video joined, when a change of who is composed
     * for a turn or an odd x would wait (Compositor::kRemakeMs). */
    Rig n;
    n.theme(kTheme);
    n.host(kTheme, Contour(), R(400, 100, W, H));
    n.step();
    const uint32_t soon = n.video(R(400, 100, W, H));
    n.run(100);
    a = n.comp->add_video(kOther, n.panel, n.params(Klass::Content, R(0, 0, 320, 160)), small, n.now, &n.err);
    n.v(a, kOther)->offer(frame(2).data(), n.now);
    n.run(100);
    b = n.comp->add_video(kOther, n.panel, n.params(Klass::Content, R(0, 200, 320, 160)), small, n.now, &n.err);
    n.v(b, kOther)->offer(frame(3).data(), n.now);
    n.run(100);
    const bool joined = n.comp->composite(n.panel) && n.comp->composite(n.panel)->has(soon);
    n.clear();
    n.host(kTheme, outline(), R(400, 100, W, H));
    n.run(100);
    ok("begun right after a video joined the composite: no wait", joined && n.masked && !n.whole &&
                                                                      n.state(soon) == LayerState::Shown);

    /* No room to leave it: one of the other two cannot be composed either. */
    Rig f;
    f.theme(kTheme);
    f.host(kTheme, Contour(), R(400, 100, W, H));
    f.step();
    const uint32_t stuck = f.video(R(400, 100, W, H));
    f.run(100);
    a = f.comp->add_video(kOther, f.panel, f.params(Klass::Content, R(0, 0, 320, 160)), small, f.now, &f.err);
    f.v(a, kOther)->offer(frame(2).data(), f.now);
    b = f.comp->add_video(kOther, f.panel, f.params(Klass::Content, R(1, 200, 320, 160)), small, f.now, &f.err);
    f.v(b, kOther)->offer(frame(3).data(), f.now);
    f.run(1500);
    const bool in = f.comp->composite(f.panel) && f.comp->composite(f.panel)->has(stuck) && composed(f) > 0;
    f.clear();
    f.host(kTheme, outline(), R(400, 100, W, H));
    f.step();
    f.run(300);
    ok("no buffer for it outside the composite: not drawn, and its client told why",
       in && composed(f) == 0 && !f.whole && !f.masked && f.state(stuck) == LayerState::Waiting &&
           f.err.find("video buffers") != std::string::npos);
    f.comp->remove(kOther, b);
    f.run(300);
    ok("once there is: drawn with its contour", f.state(stuck) == LayerState::Shown && f.masked && !f.whole);
}

void refusals()
{
    Rig r;
    r.gpu.reject = "contour_pixel";
    r.theme(kTheme);
    ok("the display refuses the shaders: no contours", !r.comp->contours() && r.comp->has_contours());
    r.host(kTheme, outline());   /* the service refuses the op; were it let in: */
    r.step();
    const uint32_t id = r.video();
    r.run(200);
    ok("a video that would have one is not drawn", !r.whole && !r.masked && r.state(id) == LayerState::Error);

    Rig u;
    u.gpu.unknown_uniform = "u_ct_corner";
    u.theme(kTheme);
    u.host(kTheme, outline());
    u.step();
    const uint32_t v = u.video();
    u.run(200);
    ok("a uniform refused: likewise", !u.whole && !u.masked && u.state(v) == LayerState::Error);

    Rig l;
    l.theme(kTheme);
    l.host(kTheme, Contour());
    l.step();
    const uint32_t drawn = l.video();
    l.run(200);
    l.g()->unknown_uniform = "u_ct_edge";
    l.clear();
    l.host(kTheme, outline());
    l.step();
    ok("refused under a picture that is drawn: gone in that flush", !l.whole && !l.masked && l.none == 1);
    l.run(100);
    ok("its client told", l.state(drawn) == LayerState::Error && l.err.find("contour") != std::string::npos);
    l.g()->unknown_uniform.clear();
    l.clear();
    l.host(kTheme, outline("700,572,520,128"));
    l.run(100);
    ok("the next one taken: drawn with it", l.state(drawn) == LayerState::Shown && l.masked && !l.whole && l.cut());
    l.g()->unknown_uniform = "u_ct_hole";
    l.clear();
    l.host(kTheme, outline("1,1,5,5"));
    l.step();
    int left = 0;   /* a quad with some of the contour's uniforms, or no picture yet */
    for (const auto &kv : l.g()->shown.quads)
        left += l.contoured(kv.second.effect);
    ok("a change of it refused: not left with half of the new one", !l.whole && !l.masked && !left);

    /* the band's uniform, and the blending its shaders write for */
    Rig b;
    b.theme(kTheme);
    b.host(kTheme, banded(92));
    b.step();
    const uint32_t under = b.video();
    b.run(200);
    b.g()->unknown_uniform = "u_ct_under";
    b.clear();
    b.host(kTheme, banded(60));
    b.step();
    ok("a change of the band refused: gone in that flush", !b.whole && !b.masked && b.none == 1);
    b.g()->unknown_uniform.clear();
    b.host(kTheme, banded(61));
    b.run(100);
    ok("the next one taken: drawn with it", b.state(under) == LayerState::Shown && b.masked && !b.whole && !b.bad);
    Rig s;
    s.gpu.refuse_styles = true;
    s.theme(kTheme);
    s.host(kTheme, banded(92));
    s.step();
    const uint32_t unblended = s.video();
    s.run(200);
    ok("its blending refused: not drawn, never by the look it came with",
       !s.whole && !s.masked && s.state(unblended) == LayerState::Error);
    Rig d;
    d.theme(kTheme);
    d.host(kTheme, Contour());
    d.step();
    const uint32_t whole = d.video();
    d.run(200);
    d.g()->refuse_styles = true;
    d.clear();
    d.host(kTheme, banded(92));
    d.step();
    ok("refused under a picture that is drawn: gone in that flush", !d.whole && !d.masked && d.none == 1);
    d.g()->refuse_styles = false;
    d.host(kTheme, banded(91));
    d.run(100);
    ok("the next one taken: drawn with it", d.state(whole) == LayerState::Shown && d.masked && !d.whole && !d.bad);

    Rig e;
    e.gpu.no_contours = true;
    ok("a display without them (iDrive 8): none", !e.comp->has_contours() && !e.comp->contours());
}

void turned()
{
    Rig r;
    r.theme(kTheme);
    r.host(kTheme, outline());
    r.step();
    const uint32_t id = r.video();
    r.run(100);
    LayerParams p = r.v(id)->params;
    p.rotate = 10;
    p.sx = 0.9f;
    r.v(id)->params = p;
    r.comp->changed(r.v(id));
    r.run(50);
    p.rect = R(200, 10, 1500, 660);
    r.v(id)->params = p;
    r.comp->changed(r.v(id));
    r.run(50);
    ok("turned, scaled and moved: the contour placed for where the quad is", !r.whole && r.masked && !r.bad &&
                                                                                 r.g()->shown.quads.at(r.quads.at(0)).turn.rotate == 10);
}

/* A change held back until what it uncovers can be written (compositor.h
 * defer_uncover) is drawn as it was, with a contour from the flush after its
 * host got one. */
void held()
{
    const Rect at = R(400, 100, W, H), to = R(700, 200, W, H);
    Rig r(2, 1000000);
    r.theme(kTheme);
    const uint32_t low = under(r);
    r.host(kTheme, Contour(), at);
    r.step();
    const uint32_t id = r.video(at);
    r.run(2000);
    /* The one under changes unseen, the hosted one spends the budget past
     * its end; then it moves off the one under. */
    for (int i = 0; i < 1000 && !r.comp->held_layers(r.panel); i++) {
        if (i % 40 == 0) {
            r.v(low, kOther)->offer(frame(i, SW, SH).data(), r.now);
            r.v(id)->offer(frame(i + 1).data(), r.now);
        }
        if (r.comp->pacer().allowance() <= 0 && i % 7 == 0) {
            LayerParams p = r.v(id)->params;
            p.rect = p.rect == at ? to : at;
            r.v(id)->params = p;
            r.comp->changed(r.v(id));
        }
        r.step(1);
    }
    const bool waits = r.comp->held_layers(r.panel) == 1 && !(r.v(id)->drawn_params().rect == r.v(id)->params.rect);
    r.clear();
    r.host(kTheme, outline(), at);
    r.run(4000);
    ok("a move held back: with the contour where it was and where it goes",
       waits && !r.whole && r.masked && !r.bad && !r.none && r.v(id)->drawn_params().rect == r.v(id)->params.rect);
}

/* The hosted video waits too when another's change does and is to be drawn
 * where the hosted one goes from. Its host has given way meanwhile to one
 * without a contour, where the video goes to. */
void held_with_another()
{
    const Rect at = R(400, 100, W, H), to = R(700, 200, W, H), off = R(420, 120, SW, SH);
    Rig r(3, 1000000);
    r.theme(kTheme);
    const uint32_t low = under(r);
    VideoParams small;
    small.w = SW;
    small.h = SH;
    const uint32_t cover = r.comp->add_video(kOther, r.panel, r.params(Klass::Content, R(480, 160, SW, SH)), small, r.now, &r.err);
    r.v(cover, kOther)->offer(frame(2, SW, SH).data(), r.now);
    r.host(kTheme, outline(), at);
    r.step();
    const uint32_t id = r.video(at);
    r.run(2000);
    int old_place = 0, new_place = 0;   /* flushes with it whole */
    std::function<void(const FakeGraph &)> look = r.gpu.watch;
    r.gpu.watch = [&](const FakeGraph &g) {
        look(g);
        if (g.name == "panel")
            for (int q : r.quads)
                if (!r.contoured(g.shown.quads.at(q).effect))
                    (g.shown.quads.at(q).r == to ? new_place : old_place)++;
    };
    auto move = [&](uint32_t v, uint64_t owner, const Rect &rect) {
        LayerParams p = r.v(v, owner)->params;
        p.rect = rect;
        r.v(v, owner)->params = p;
        r.comp->changed(r.v(v, owner));
    };
    /* the one under the other changes unseen, the hosted one spends the budget */
    for (int i = 0; i < 400 && r.comp->pacer().allowance() > 0; i++) {
        r.v(low, kOther)->offer(frame(i + 3, SW, SH).data(), r.now);
        r.v(id)->offer(frame(i + 3).data(), r.now);
        r.step(1);
    }
    r.clear();
    move(cover, kOther, off);
    move(id, kProducer, to);
    r.host(kTheme, Contour(), to);
    r.step(1);
    const bool waits = r.comp->held_layers(r.panel) == 2 && r.v(id)->drawn_params().rect == at;
    r.run(4000);
    ok("a move held back into the rect of a host without a contour: with the last one's where it is, whole only there",
       waits && !old_place && new_place && !r.none && r.v(id)->drawn_params().rect == to && r.alpha(701.5f, 201.5f) == 1);
}

Contour smoothly(Contour c = outline())
{
    c.filter = true;
    return c;
}

/* What the display has of g, in words: every quad with its shader, its
 * place, its look and its uniforms, and what the buffers hold. */
std::string told(const FakeGpu &gpu, const FakeGraph &g)
{
    std::string s = g.name + " " + std::to_string(g.writes);
    auto num = [&s](double v) {
        char b[32];
        std::snprintf(b, sizeof b, " %.9g", v);
        s += b;
    };
    for (const auto &kv : g.shown.quads) {
        const FakeQuad &q = kv.second;
        s += "\nquad " + std::to_string(kv.first) + " " + std::to_string(std::hash<std::string>()(gpu.effects.at(q.effect)));
        for (double v : {(double)q.r.x, (double)q.r.y, (double)q.r.w, (double)q.r.h, (double)q.visible, (double)q.order,
                         (double)q.styles, (double)q.turn.rotate})
            num(v);
        for (const auto &t : q.textures)
            s += " " + t.first + "=" + std::to_string(t.second);
        for (const auto &u : q.uniforms) {
            s += " " + u.first + "=";
            for (float v : u.second)
                num(v);
        }
    }
    for (const auto &kv : g.shown.buffers)
        s += "\nbuffer " + std::to_string(kv.first) + " " +
             std::to_string(std::hash<std::string>()(std::string(kv.second.px.begin(), kv.second.px.end())));
    return s;
}

/* A host with filter: its picture drawn smoothly wherever the display lets
 * it be, and always with its contour. */
void smoothed()
{
    for (int kind = 0; kind < 2; kind++) {
        Rig r;
        r.theme(kTheme);
        ok("the display takes the smooth shaders", r.comp->smooths());
        r.host(kTheme, smoothly());
        r.step();
        VideoParams vp;
        vp.always_packed = kind == 1;
        vp.fps = 0;
        const uint32_t id = r.video(kPlace, vp);
        r.run(100);
        ok(kind ? "smoothly, packed blocks only: in every flush from the first, with the contour"
                : "smoothly, the exact atlas: in every flush from the first, with the contour",
           r.state(id) == LayerState::Shown && r.smooth > 0 && r.smooth == r.masked && !r.whole && !r.bad && r.cut() &&
               r.comp->smooth_on(r.panel) && !r.comp->smooth_on(r.map) && !r.comp->smooth_refused());
    }
    Rig p(2, 2000000);
    p.theme(kTheme);
    p.comp->smooths();
    p.host(kTheme, smoothly(banded(92)));
    p.step();
    const uint32_t pan = p.video();
    p.run(3000);
    int atlas = 0, packed = 0, turns = 0;
    auto shown = [&] {
        std::vector<int> out;
        for (int q : p.quads)
            out.push_back(p.g()->shown.quads.at(q).textures.at("u_image"));
        return out;
    };
    p.clear();
    for (int i = 2; i < 80; i++) {
        p.v(pan)->offer(frame(i).data(), p.now);
        p.run(i % 20 ? 40 : 2000);
        for (int b : shown())
            (p.g()->shown.buffers.at(b).f == TexFormat::R8 ? atlas : packed)++;
    }
    ok("a pan: packed blocks and the exact atlas, both smoothly and with the contour",
       atlas && packed > 40 && p.smooth == p.masked && !p.whole && !p.none && !p.bad && p.cut());

    /* Begun and ended in a pan, and under a still picture. */
    p.clear();
    int same = 0;
    for (int i = 80; i < 160; i++) {
        p.v(pan)->offer(frame(i).data(), p.now);
        p.run(40);
        const std::vector<int> drawn = shown();
        const int before = p.smooth;
        p.host(kTheme, i % 2 ? smoothly(banded(92)) : banded(92));
        p.step(0);
        same += shown() == drawn && p.quads.size() == 1 && (p.smooth > before) == (i % 2 == 1);
        turns++;
    }
    ok("begun and ended in a pan: the same buffer drawn, each time in one flush, none without the contour or empty",
       same == turns && !p.whole && !p.none && !p.bad);
    Rig r;
    r.theme(kTheme);
    r.comp->smooths();
    r.host(kTheme, outline("700,572,520,128"));
    r.step();
    const uint32_t id = r.video();
    r.run(200);
    const uint64_t writes = r.g()->writes, flushes = r.g()->flushes;
    const std::vector<int> quads = r.quads;
    const std::map<int, FakeBuffer> had = r.g()->shown.buffers;
    r.clear();
    r.host(kTheme, smoothly(outline("700,572,520,128")));
    r.step();
    const bool on = r.smooth == 1 && r.masked == 1 && r.quads != quads && r.cut() && r.alpha(960.5f, 580.5f) == 0;
    r.host(kTheme, outline("700,572,520,128"));
    r.step();
    ok("0, 1, 0 under a still picture: a flush each, the same buffers, nothing written, none without the contour or empty",
       on && r.g()->flushes == flushes + 2 && r.g()->writes == writes && r.smooth == 1 && r.masked == 2 && !r.whole &&
           !r.none && !r.bad && r.g()->shown.buffers.size() == had.size() &&
           r.g()->shown.buffers.begin()->first == had.begin()->first && r.cut() && r.alpha(960.5f, 580.5f) == 0);
    r.host(kTheme, smoothly());
    r.step();
    const std::vector<int> smooth_quads = r.quads;
    for (int i = 0; i < 20; i++) {
        r.host(kTheme, smoothly(outline(i % 2 ? "" : "700,572,520,128", 30)));
        r.step();
    }
    ok("a hole put in and taken out: the same quads, only their uniforms", r.quads == smooth_quads && !r.whole && !r.none && !r.bad);
    r.clear();
    r.host(kTheme, smoothly(Contour()));
    r.step();
    ok("with no contour it counts for nothing: whole, by the shader it always had",
       r.whole == 1 && !r.smooth && !r.none && !r.comp->smooth_on(r.panel));
    r.host(kTheme, smoothly());
    r.step();
    r.clear();
    r.comp->remove_owner(kTheme);
    r.v(id)->offer(frame(3).data(), r.now);
    r.run(200);
    ok("the theme gone: the video still there drawn as its last host had it", r.smooth && r.smooth == r.masked && !r.whole && !r.none);

    /* An edge under it stays as it was. */
    VideoEdge e;
    e.bottom = 60;
    e.fade = 20;
    e.dim = 90;
    Rig d;
    d.theme(kTheme);
    d.comp->smooths();
    d.host(kTheme, smoothly(), R(144, 40, 1632, 600), true, e);
    d.step();
    d.video(R(144, 40, 1632, 600));
    d.run(200);
    int plain = 0;
    for (int q : d.quads)
        plain += !d.smoothed(d.g()->shown.quads.at(q).effect);
    ok("with an edge: the picture smoothly, the edge as ever", d.quads.size() == 2 && plain == 1 && !d.whole && !d.bad);
}

void smooth_refusals()
{
    /* The shaders, one or both. */
    for (const char *no : {"luma(", "texel("}) {
        Rig r;
        r.gpu.reject = no;
        r.theme(kTheme);
        std::string why;
        ok("the display refuses one of the smooth shaders: neither is used, and contours are as ever",
           !r.comp->smooths(&why) && !why.empty() && r.comp->contours());
        bool left = false;
        for (const auto &kv : r.gpu.effects)
            left = left || r.smoothed(kv.first);
        r.host(kTheme, smoothly());
        r.step();
        const uint32_t id = r.video();
        r.run(200);
        ok("and a host that asks has the plain picture with its contour",
           !left && r.state(id) == LayerState::Shown && r.masked && !r.smooth && !r.whole && !r.bad && r.cut());
    }
    Rig n;
    n.gpu.reject = "contour_pixel";
    std::string why;
    ok("no contours, no smooth pictures", !n.comp->smooths(&why) && why == "no contours");

    /* A quad of one, refused at each of its calls: when the video is first
     * drawn, under a drawn picture, and when it first pans. */
    for (const char *call : {"quad", "style", "u_ct_edge", "u_ct_under", "texture", "u_size", "u_opacity"}) {
        Rig f;
        f.comp->smooths();
        f.gpu.refuse_shader = "luma(";
        f.gpu.refuse_call = call;
        f.theme(kTheme);
        f.host(kTheme, smoothly());
        f.step();
        const uint32_t first = f.video();
        f.run(200);
        const bool drawn = f.state(first) == LayerState::Shown && f.masked && !f.smooth && !f.whole && !f.bad && f.cut();

        Rig u;
        u.comp->smooths();
        u.theme(kTheme);
        u.host(kTheme, outline());
        u.step();
        const uint32_t under = u.video();
        u.run(200);
        u.gpu.refuse_shader = "luma(";
        u.gpu.refuse_call = call;
        u.clear();
        u.host(kTheme, smoothly());
        u.step();
        const bool one = u.masked == 1 && !u.none && !u.whole && !u.bad && !u.smooth && u.cut() && u.comp->smooth_refused();

        Rig p(2, 2000000);
        p.comp->smooths();
        p.theme(kTheme);
        p.host(kTheme, smoothly());
        p.step();
        const uint32_t pan = p.video();
        p.run(3000);
        const bool before = p.smooth && p.smooth == p.masked;
        p.gpu.refuse_shader = "texel(";
        p.gpu.refuse_call = call;
        p.clear();
        int packed = 0;
        for (int i = 2; i < 40; i++) {
            p.v(pan)->offer(frame(i).data(), p.now);
            p.run(40);
            for (int q : p.quads)
                packed += p.g()->shown.buffers.at(p.g()->shown.quads.at(q).textures.at("u_image")).f == TexFormat::RGBA8;
        }
        const std::string name = std::string("a smooth quad refused at ") + call +
                                 ": the plain one in the same flush, first drawn, under a picture and in a pan";
        ok(name.c_str(), drawn && one && u.state(under) == LayerState::Shown && before && packed > 10 && !p.none && !p.whole &&
                             !p.bad && p.cut() && p.comp->smooth_refused() && !p.comp->smooth_on(p.panel) &&
                             p.state(pan) == LayerState::Shown);
        p.gpu.refuse_shader.clear();
        p.clear();
        p.v(pan)->offer(frame(50).data(), p.now);
        p.run(2000);
        if (p.smooth || !p.masked)
            ok("and none is tried again", false);
    }
}

void smooth_off()
{
    Rig r;
    r.theme(kTheme);
    r.comp->smooths();
    r.host(kTheme, smoothly());
    r.step();
    const uint32_t id = r.video();
    r.run(200);
    const uint64_t writes = r.g()->writes;
    r.clear();
    r.comp->set_smoothing(false);
    r.step();
    ok("turned off under a picture: the plain one in the next flush, nothing written",
       r.masked == 1 && !r.smooth && !r.whole && !r.none && !r.bad && r.g()->writes == writes && r.cut() &&
           !r.comp->smooth_on(r.panel));
    r.host(kTheme, smoothly(outline("700,572,520,128")));
    r.v(id)->offer(frame(4).data(), r.now);
    r.run(200);
    ok("whatever its host says from then on", !r.smooth && !r.whole && !r.none && r.alpha(960.5f, 580.5f) == 0);
    r.clear();
    r.comp->set_smoothing(true);
    r.step();
    ok("turned on again: likewise", r.smooth == 1 && r.masked == 1 && !r.none);
    const TargetSpec &panel = r.slots.targets()[r.panel];
    ok("a scene that is shown is kept", !r.comp->outdated(panel));

    /* The display has it and loses it; turned off meanwhile, the scene that
     * is published still is the smooth one, as last flushed. */
    r.slots.on_lost(0x01000400, "fetch removed", r.now);
    const bool kept = !r.comp->outdated(panel);
    r.comp->set_smoothing(false);
    const int scenes = r.gpu.scenes;
    ok("a scene the display lost, then turned off: published anew before it has it again", kept && r.comp->outdated(panel));
    r.clear();
    r.v(id)->offer(frame(6).data(), r.now);
    r.run(3000);
    r.slots.on_shown(0x01000400, r.now);
    r.run(200);
    ok("and drawn plainly with its contour from its first flush",
       r.gpu.scenes == scenes + 1 && r.masked && !r.smooth && !r.whole && !r.bad && r.cut() && r.state(id) == LayerState::Shown &&
           !r.comp->outdated(panel));
}

/* Where no host asks for it, what the display gets is what it always got:
 * the same flushes whether or not the shaders were made. */
void smooth_unasked()
{
    std::string flushes[2];
    for (int with = 0; with < 2; with++) {
        Rig r(2, 2000000);
        r.gpu.watch = [&](const FakeGraph &g) { flushes[with] += told(r.gpu, g) + "\n"; };
        r.comp->contours();
        if (with)
            r.comp->smooths();
        r.theme(kTheme);
        r.host(kTheme, banded(92));
        r.step();
        const uint32_t id = r.video();
        r.run(1500);
        for (int i = 2; i < 30; i++) {
            r.v(id)->offer(frame(i).data(), r.now);
            r.run(i % 10 ? 40 : 1500);
            if (i % 7 == 0)
                r.host(kTheme, i % 2 ? outline("700,572,520,128") : i % 4 ? Contour() : banded(60));
        }
        if (with)
            r.comp->set_smoothing(false);
        r.run(500);
        r.comp->remove_owner(kTheme);
        r.run(500);
    }
    ok("no host asks: every flush byte for byte as without the shaders", flushes[0].size() > 10000 && flushes[0] == flushes[1]);
}

}  // namespace

int main()
{
    first_frames();
    live();
    after_the_host();
    two_videos();
    before_the_host();
    not_in_force();
    again();
    edges();
    bands();
    covering();
    composites();
    refusals();
    turned();
    held();
    held_with_another();
    smoothed();
    smooth_refusals();
    smooth_off();
    smooth_unasked();
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures != 0;
}
