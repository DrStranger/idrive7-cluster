// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the HUD map's widest size by the
// HUD's size (100 % on 480x240, 85 % on the others). 2026-12-14, DrStranger: the whole frame in a host
// (whole_in_host) and MapFeeds' two sources, the phone's map and the centre screen's copy (cluster_sources).
// 2026-12-15, DrStranger: the HUD's turn arrow (hud_turn_arrow, hud_arrow_with_copy, hud_arrow_refused).
// 2026-12-16, DrStranger: why the HUD map is not shown (hud_why, hud_why_shared, hud_why_with_copy) and the
// status logged at a change of the HUD's (status log). 2026-12-18, DrStranger: the speed camera under the HUD's arrow
// (hud_cam_plate, M1-M8: the tall card, one layer, only what changed, hud_cam, no_room by the HUD's size); the HUD
// card the tall one in hud_turn_arrow and hud_arrow_refused; the status line itself (status_line, M9).
// 2026-12-18, DrStranger: the HUD map only while a navigation guides (hud_route, HR1-HR12: the gate before the HUD's
// feed and its card, hud_route_pass, the status's hud_map_when). 2026-12-19, DrStranger: the turn fields of format 2
// in the status line (M10).
/* Host test of the map feed (map_feed.h) against the shared cluster renderer
 * (cluster-render, the CR tree) on fake display backends, over its socket:
 * - the map is a contending content layer on the map target, covering the
 *   1088x480 slot; before a frame the app sees idle, with the first frames
 *   the slot is asked for (starting) and the map shown with the frames as
 *   they were decoded;
 * - the stock map taking the slot shows as starting with that reason; the
 *   contending map asks again, parks behind it, takes it over and is shown,
 *   the stock map parked behind it;
 * - frames stopping: idle after stall_ms, the slot released;
 * - the renderer restarting: starting while it is gone, an error once it
 *   stays gone 15 s, then the map again with the next frames;
 * - a lowered shared upload cap shows on the status line, with its reason in
 *   the status, and leaves the line once it is back at the ceiling;
 * - frames offered faster than they can be written are newest-wins;
 * - the stream not live: the layer hidden, idle, the slot released and the
 *   stock map back; live again: shown with the frames; frozen: hidden, the
 *   status says so; no longer frozen: shown again;
 * - before the stream is live the layer is made hidden;
 * - the stream's pictures through the change sampler and freeze watch, as
 *   the service runs them: a stream blank from its start (the car's burst,
 *   then a pause) never asks for the slot, the stock map stays and the app
 *   is told it waits for the phone's map; the first non-blank frame, with no frame
 *   after it, takes the slot over and shows that frame; blank spells
 *   shorter than blank_ms between pictures keep the map up without asking
 *   for the slot again; a picture blank for blank_ms gives the slot back to
 *   the stock map, and the next picture takes it again; a stream blank at
 *   full rate from its start is frozen, the stock map showing; live
 *   through a recent frame (no connection to read), a static map's frame
 *   every 10 s takes the slot over each time it makes the stream live;
 *   a frame of the ended stream decoded after it ended, seconds before the
 *   next stream is live, does not take the slot for it, while one decoded
 *   just before it is live does; the stream ending is logged once, whatever
 *   frames still come;
 * - the status is logged when its state, reason or target changes, not for
 *   the frame rate, the page or the upload cap;
 * - BMW's turn box (the layer's guide_hold): hidden by default, the hold of
 *   its slot following the map; the switch off releases it and the box
 *   shows, the map still showing; on again, held; off from the start,
 *   never held; the status never says the hold is disabled;
 * - only what the renderer needs goes: a picture repeated (as the producer
 *   hands over a picture the same as the last) keeps a static map showing
 *   past stall_ms; nothing reaches the renderer while the layer is hidden,
 *   and shown again it draws the newest picture first; after the renderer
 *   restarts, and on another target, repeats alone bring the picture;
 * - MapFeeds: the HUD off, on beside the cluster (scaled, at most hud_fps),
 *   beside the cluster's map on panel, its size and place, kept shown over
 *   BMW's pop-ups or giving way to them, alone, neither; a still map's repeats keep
 *   both layers, or the HUD alone, shown past stall_ms with no frame whole
 *   and none scaled, and moving again the HUD scales at most hud_fps while
 *   the cluster keeps its rate; a feed made beside the other starts from its
 *   picture;
 * - Off (neither), from the cluster alone and from both: the map's and the
 *   HUD's slots and the turn box's hold released, the stock map and box
 *   shown again, nothing asked of the renderer while off; the cluster, or
 *   both, again: the next frame shown, the hold back;
 * - hosted by another app's scene (hosting): the map in its scene at the
 *   host's rect with the host's part of the picture, its own slot released;
 *   hidden by the host, no layer and nothing sent; shown again; the host
 *   gone, back on its own target; no part asked of the decoder (by default);
 *   a host whose place cannot be drawn (its part misses the map, its rect
 *   too small): on its own target instead;
 * - unseen (unseen_map): parked behind the stock map no frame reaches the
 *   renderer, a repeat a second keeps the layer (every quarter of stall_ms
 *   at the smallest), never stalling it; seen again, the newest picture is
 *   the first written, never one sent as the slot was taken or held, then
 *   every frame; under an
 *   exclusive alert, still written, seen; hidden by a scene host, unseen;
 *   MapFeeds unseen only while every feed is (the HUD giving way to BMW's
 *   lists, also once resized), each unseen feed sending and scaling once a second beside a
 *   seen one;
 * - hosted by a theme's layers, no scene (layers_hosting): in the panel at
 *   the host's rect, its layer marked as the hosted map and so under the
 *   theme's layers; back on its own target while
 *   they are hidden, with shown 0 and once the theme is gone; with shown 0
 *   and hide, hidden: no layer, unseen;
 * - the cluster's map hosted (hosted_wake): a frame with the scaling worker
 *   wakes the service's loop to take it, and its part is drawn;
 * - hosted with hosted_vpp_scale (vpp_hosting): the host's part asked of the
 *   decoder at the size it is shown at, a whole frame meanwhile scaled by
 *   the worker, a VPP-made one sent as it is, one of another part dropped,
 *   the host's move asking for its new part, the panel taken (unseen:
 *   parts held, the loop not woken for them) and back (the newest part),
 *   the host gone, none;
 * - always_packed (always_packed_map): 0, the layer without always_packed and a still
 *   map exact; 1, every update packed, a still map's too, never exact; with
 *   hosted_vpp_scale the VPP-made part packed; a host's part not a multiple
 *   of 4 high as with 0, shown; cluster-render upgraded or downgraded under
 *   the feed, the layer made again for it (renderer_changed), and for fresh_ms
 *   (renderer_fresh_changed);
 * - the HUD's size changing in the hello (cluster-render's HUD found to be
 *   the F Series one): the layer made again inside the new size, and left
 *   as it is when a hello has the same size (renderer_hud_resized);
 * - the whole frame in a host (whole_in_host, the centre screen's copy): in
 *   a Track-like window (678x288) the whole frame scaled into the same
 *   layer, the newest picture at once, and back to the slot's 290,66 part
 *   1:1 on the same layer again; in a host larger than the frame, a layer
 *   of the frame's own size; the host gone, no layer anywhere and nothing
 *   on the map's own slot;
 * - MapFeeds' two sources (cluster_sources): the copy's frames aside while
 *   the cluster shows the phone's; switched, the copy's picture whole in
 *   the window at once, on the same layer; the phone's frames and repeats
 *   never on the cluster then, on the HUD only (kUnseenFps without it);
 *   back, the phone's picture put aside first, its repeats after it; with
 *   none, the layer hidden until its first frame; the HUD never given an id
 *   with kMirrorIdBit or a picture of the copy, as it and the cluster are
 *   turned off and on, a HUD made just before the switch, or one with
 *   nothing of the phone's yet; the host gone, the phone's at once and
 *   never the copy on the map's own slot; no part for the decoder, no turn
 *   card, the status's and the report's source;
 * - the HUD's turn arrow (hud_turn_arrow): an image layer over the HUD map
 *   at its own place for the HUD's size (800x480: the tall card, 235x171 at 496,108), the
 *   arrow drawn for it, that never asks for or holds the slot or keeps the
 *   HUD over pop-ups, its guide_hold the map's; where it was whatever the
 *   HUD map's size and place; its pixels replaced on the same layer; none
 *   without a manoeuvre (no_route), with the setting off (off), while the
 *   map's picture is blank, its video stalled or the HUD off (no_map), back
 *   with them; with the cluster's map in a theme's window and the copy on
 *   the cluster (hud_arrow_with_copy): no card in the window or on the map
 *   slot, the arrow on the HUD all along, following the phone's stream and
 *   not the copy's; the renderer refusing it (hud_arrow_refused): none,
 *   no_map, asked again with the next manoeuvre, a refusal of one dropped
 *   since not the HUD map's, on the F Series HUD (480x240) at 258,62,
 *   176x128, and made again for another HUD size in a later hello;
 * - the speed camera under the HUD's arrow (hud_cam_plate, M1-M8): alone
 *   over the F Series HUD's map, the tall card at 258,62 176x128, hud_cam
 *   on, hud_card no_route, with the arrow's setting off too; the camera and
 *   the arrow one layer, a camera coming, changing or going and the arrow's
 *   distance changing sent as the rows that changed, never a new layer; the
 *   HUD map hidden, no layer, no_map, back with it; the camera gone, no
 *   layer, none; hud_card on only with the arrow drawn; Cat Clusters' file
 *   no longer written, gone within a pass after its ttl_ms, stale; the
 *   cluster's turn card as it was; a HUD where the tall card does not fit,
 *   the HUD map shown: no_room with or without a camera in the file (the
 *   arrow alone in the arrow's card), the map hidden: no_map with a camera,
 *   the reader's state without; the status line of each of these (M9):
 *   "hud_cam" once, right after "hud_card", before the turn fields;
 * - why the HUD map is not shown (hud_why): each code from its condition
 *   against a renderer whose events the test writes (shown "", off,
 *   disabled, no_renderer, refused, no_phone_stream, stream_lost with the
 *   stream's detail in hud_reason, no_picture, blank, frozen, slot_stock,
 *   slot_foreign, under_alert, waiting with the layer's reason, stalled,
 *   shared with hud_others from the renderer's status text, which the HUD's
 *   feed asks for without a cluster feed); against the real renderer
 *   (hud_why_shared) another app's layer shown on the HUD: shared, named,
 *   gone again: ""; the copy on the cluster with the phone's stream lost
 *   (hud_why_with_copy): the cluster showing the copy, the HUD stream_lost
 *   with the detail of a start missed or of a decoder that gave up; the
 *   status logged at a change of the HUD's state or why alone, at once,
 *   with its plain line, and between shown and shared at most once in
 *   kStreamMs; not for the HUD's reason alone;
 * - the HUD map only while a navigation guides (hud_route, HR1-HR12): with
 *   the gate closed no HUD feed and nothing on the HUD, a speed camera and
 *   a manoeuvre neither (hud_why route_wait, no_route; hud_card and hud_cam
 *   no_map); open, the map; closed again, its layer and its card's gone in
 *   the call, hud_max_pct the last connected feed's (not one that never
 *   connected); the HUD off: off; the cluster's map untouched all along;
 *   opened again, the newest picture; as before without the gate; the
 *   gate's pass (hud_route_pass) from Hold: the feed gone before the first
 *   status says no_route; the HUD turned on in route makes no feed before
 *   the gate's pass; hud_map_when in the status line right after
 *   hud_keep_shown; a camera on every pass for 10 minutes without a route:
 *   never a feed. */
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

/* cluster-render's service and fakes, from its tree (-I$(CR)) */
#include "src/service.h"
#include "src/video_layer.h"
#include "block_pack.h"
#include "cluster_render/protocol.h"
#include "test/fake_graph.h"
#include "test/fake_port.h"
#include "../src/map_feed.h"
#include "src/log.h"
#include "../src/map_feeds.h"
#include "../src/atlas_scale.h"
#include "../src/hud_extras.h"
#include "../src/hud_route.h"
#include "../src/control.h"
#include "../src/turn_status.h"

using namespace woc;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

static int rigs;
static const uint64_t kBox = 0x01000310, kGuide = 0x010004f1;

/* The feed's worker is still scaling a frame, or has one to take. */
template <class Feed> static bool scaling(const Feed &feed, int64_t)
{
    return feed.scaling_busy();
}

struct Rig {
    std::string path = "/tmp/woc-feed-test-" + std::to_string(getpid()) + "-" + std::to_string(++rigs) + ".sock";
    crs::FakeGpu gpu;
    crs::FakePort port;
    crs::ServiceConfig sc;
    std::unique_ptr<crs::Service> svc;
    std::unique_ptr<MapFeed> feed;
    int64_t now = 200000;
    std::vector<uint8_t> spare;   /* the buffer handed to the feed, as the producer's */
    /* watched: the frames' pictures drive the stream state, as in the
     * service's loop; otherwise the stream is live with a picture */
    bool watched;
    /* watched and > 0: live while a frame came within this long, as the
     * service decides without the stream's connection; 0: live while live
     * is set, as the stream's connection says */
    int64_t live_stall_ms = 0;
    bool live = true;
    /* frames the same as the last offered go as repeats, as the producer
     * hands them over */
    bool repeats = false;
    /* set: the frames are this part, made by VPP (hosted_vpp_scale) */
    OutputPart part;
    std::vector<uint8_t> offered;
    int64_t last_frame_ms = -1;
    FreezeWatch watch{FreezeConfig()};
    ChangeSampler sampler{1088, 480};
    cr::Client *other = nullptr;   /* another app of the renderer, polled with the feed */

    /* w: watched (above); hold: with the guide hold of the turn box's slot
     * following the map, as cluster-render.conf ships it; guide_hold: the
     * feed's setting; hud: the HUD target too. */
    explicit Rig(bool w = false, unsigned stall_ms = 6000, bool hold = false, bool guide_hold = true, bool hud = false,
                 unsigned hud_w = 800, unsigned hud_h = 480)
        : watched(w)
    {
        crs::TargetSpec m, p, g, u;
        m.name = "map"; m.slot = 0x100; m.scene_id = 0x010004f0; m.width = 1088; m.height = 480; m.linger_ms = 1500;
        m.take_over_stock = true;   /* as cluster-render.conf ships it */
        p.name = "panel"; p.slot = 0x203; p.scene_id = 0x010004f8; p.width = 1920; p.height = 720; p.linger_ms = 3000;
        g.name = "guide_0x105"; g.slot = 0x105; g.scene_id = kGuide; g.width = g.height = 16; g.linger_ms = 0;
        g.take_over_stock = true; g.follows = "map"; g.take_over_contents = {kBox};
        u.name = "hud"; u.slot = 0x323; u.scene_id = 0x01000400; u.width = hud_w; u.height = hud_h; u.linger_ms = 3000;
        u.yield_slots = {0x321, 0x322};   /* as cluster-render.conf ships it */
        u.yield_ms = 1500;
        sc.targets = {m, p};
        if (hud)
            sc.targets.push_back(u);
        if (hold)
            sc.targets.push_back(g);
        sc.socket_path = path;
        sc.backend = "fake";
        start();
        FeedConfig fc;
        fc.socket = path;
        fc.video.level_bits = 0;
        fc.video.stall_ms = stall_ms;
        fc.guide_hold = guide_hold;
        feed.reset(new MapFeed(fc));
        watch.live(true, now);
        feed->set_stream(true, false, watched ? watch.picture(now) : Picture::Shown);
    }
    void start()
    {
        svc.reset(new crs::Service(&gpu, &port, sc));
        port.m = &svc->slots();
        port.pending.clear();
        std::string err;
        if (!svc->start(&err))
            std::printf("start: %s\n", err.c_str());
    }
    /* Simulated time; each step runs the socket exchange until idle, and
     * until the scaling worker (its own thread, in real time) has nothing
     * left for the feed to take, as the service's loop wakes for it. */
    void pump(int64_t ms, const std::vector<uint8_t> *frame = nullptr, int64_t frame_every = 65)
    {
        for (int64_t t = 0; t < ms; t += 5) {
            now += 5;
            if (frame && t % frame_every == 0) {
                if (repeats && offered == *frame) {
                    feed->repeat((uint64_t)now, now);
                } else {
                    spare.assign(frame->begin(), frame->end());
                    if (part.set())
                        feed->offer_part(&spare, (uint64_t)now, part, now);
                    else
                        feed->offer(&spare, (uint64_t)now, now);
                    offered = *frame;
                }
                if (watched) {
                    const bool changed = sampler.changed(frame->data());
                    watch.frame(now, changed, sampler.blank());
                    last_frame_ms = now;
                }
            }
            if (watched) {
                const bool on = live_stall_ms ? last_frame_ms >= 0 && now - last_frame_ms <= live_stall_ms : live;
                watch.live(on, now);
                feed->set_stream(on, watch.frozen(now), watch.picture(now));
            }
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                size_t first = 0;
                if (svc)
                    first = svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                if (svc) {
                    port.tick(now);
                    svc->after_poll(fds, first, now);
                }
                const bool pending = feed->wants_write() || (other && other->wants_write());
                feed->poll(now);
                if (other)
                    other->poll(now);
                /* at most 2 s of real time a step for the worker */
                const bool wait = scaling(*feed, now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                if (round > 0 && n <= 0 && !pending && !wait)
                    break;
            }
        }
    }
    FeedStatus st() { return feed->status("decode"); }
    /* The map status of content in the turn box's slot; -1: not mapped. */
    int in_box_slot(uint64_t content) const
    {
        const crs::SlotInfo *s = port.row(0x105, content);
        return s ? (int)s->map_status : -1;
    }
    const crs::Layer *map_layer()
    {
        for (const crs::Layer *l : svc->compositor().layers())
            return l;
        return nullptr;
    }
    /* The map layer's frames the renderer has counted: written, unchanged,
     * within the threshold, superseded. */
    unsigned long long received()
    {
        unsigned long long n[4] = {};
        if (const crs::Layer *l = map_layer())
            std::sscanf(l->stats().c_str(), "%llu sent, %llu unchanged, %llu within threshold, %llu superseded", &n[0],
                        &n[1], &n[2], &n[3]);
        return n[0] + n[1] + n[2] + n[3];
    }
    /* Whether the target's scene draws the map, and with this atlas. */
    bool drawing(const char *target, const std::vector<uint8_t> &f, bool *with)
    {
        crs::FakeGraph *g = gpu.graph(target);
        *with = false;
        if (!g || g->drawn().empty())
            return false;
        for (const auto &kv : g->shown.buffers)
            *with = *with || (kv.second.f == crs::TexFormat::R8 && kv.second.px == f);
        return true;
    }
};

static std::vector<uint8_t> atlas(int seed)
{
    std::vector<uint8_t> f(1088 * 720);
    for (size_t i = 0; i < f.size(); i++)
        f[i] = (uint8_t)(i < 1088 * 480 ? (i / 5 + seed * 17) & 0xff : 128);
    return f;
}

/* The app's switch for BMW's turn box: on by default, the hold following
 * the map and the box taken over; off, the hold released and the box
 * shown, the map still showing; on again, held. */
static void guide_hold()
{
    const std::vector<uint8_t> f = atlas(7);
    Rig h(false, 6000, true);
    h.port.stock_map(0x105, kBox);
    h.pump(1500, &f);
    ok("turn box: hidden by default, the hold shown in its slot with the box parked behind it",
       h.st().state == "showing" && h.st().guide_hold && h.in_box_slot(kGuide) == 1 && h.in_box_slot(kBox) == 3);
    h.feed->set_guide_hold(false);
    h.pump(500, &f);
    const size_t taken = h.port.taken_over.size();
    ok("turn box: the switch off releases the hold, the box shown, the map still showing, the status says so",
       h.in_box_slot(kGuide) == -1 && h.in_box_slot(kBox) == 1 && h.st().state == "showing" && !h.st().guide_hold);
    h.pump(5000, &f);
    ok("turn box: off, no take-over and no hold", h.port.taken_over.size() == taken && h.in_box_slot(kGuide) == -1);
    h.feed->set_guide_hold(true);
    h.pump(500, &f);
    ok("turn box: on again, held, the box taken over",
       h.in_box_slot(kGuide) == 1 && h.in_box_slot(kBox) == 3 && h.port.taken_over.back() == kBox);

    Rig off(false, 6000, true, false);
    off.port.stock_map(0x105, kBox);
    off.pump(3000, &f);
    ok("turn box: set off before the map is made, never held",
       off.st().state == "showing" && off.in_box_slot(kGuide) == -1 && off.in_box_slot(kBox) == 1);
    ok("turn box: the hold not disabled, the status says so", !h.st().guide_disabled);

}

/* The app's Off (MapFeeds on neither), as the app sends it: from the cluster
 * alone the cluster off; from both each off. Off releases the map's slot and
 * the turn box's hold, so the stock map and box show again, and the HUD's
 * slot; nothing is asked of the renderer while off. A display chosen again
 * shows the next frame, the hold back with it. */
static void show_off()
{
    const std::vector<uint8_t> f1 = atlas(11), f2 = atlas(12), f3 = atlas(13);
    const uint64_t kStock = 0x01000101, kMap = 0x010004f0, kHud = 0x01000400;
    Rig b(false, 6000, true, true, true);
    b.feed.reset();
    b.start();
    b.port.stock_map(0x100, kStock);
    b.port.stock_map(0x105, kBox);
    FeedConfig fc;
    fc.socket = b.path;
    fc.video.level_bits = 0;
    fc.guide_hold = true;
    MapFeeds feeds(fc, true, false, 10);
    feeds.set_stream(true, false, Picture::Shown);
    std::vector<uint8_t> spare;
    bool asked = false;
    const auto pump = [&](int64_t ms, const std::vector<uint8_t> *frame) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (frame && t % 65 == 0 && feeds.wants_frames()) {   /* the service offers only then */
                spare.assign(frame->begin(), frame->end());
                spare[(size_t)(t / 65) % 1088] ^= 0x80;
                feeds.offer(&spare, (uint64_t)b.now, b.now);
            }
            for (int round = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = (feeds.cluster() && feeds.cluster()->wants_write()) || (feeds.hud_feed() && feeds.hud_feed()->wants_write());
                const bool busy = scaling(feeds, b.now);
                if (busy)
                    usleep(1000);
                feeds.poll(b.now);
                for (int i = 0; i < 4; i++)
                    asked = asked || b.svc->slots().requested(i);
                if (round > 0 && n <= 0 && !pending && !busy)
                    break;
            }
        }
    };
    const auto status_of = [&](uint64_t slot, uint64_t content) -> int {
        const crs::SlotInfo *r = b.port.row(slot, content);
        return r ? (int)r->map_status : -1;
    };
    const auto layers = [&]() { return b.svc->compositor().layers().size(); };
    const auto shown = [&](const char *target, const std::vector<uint8_t> &like) {
        crs::FakeGraph *g = b.gpu.graph(target);
        bool on = false;
        if (g)
            for (const auto &kv : g->shown.buffers)
                on = on || (kv.second.f == crs::TexFormat::R8 && kv.second.px.size() == like.size() &&
                            std::equal(kv.second.px.begin() + 1088, kv.second.px.end(), like.begin() + 1088));
        return on;
    };
    const auto map_up = [&]() {
        return status_of(0x100, kMap) == 1 && status_of(0x100, kStock) == 3 && status_of(0x105, kGuide) == 1 &&
               status_of(0x105, kBox) == 3;
    };
    const auto stock_back = [&]() {
        return status_of(0x100, kMap) == -1 && status_of(0x100, kStock) == 1 && status_of(0x105, kGuide) == -1 &&
               status_of(0x105, kBox) == 1 && status_of(0x323, kHud) == -1;
    };

    pump(2000, &f1);
    ok("Off: the cluster's map up first, the stock map and box parked behind it and the hold",
       map_up() && shown("map", f1) && feeds.status("decode").state == "showing");

    /* Off from the cluster alone: the app sends the cluster off */
    feeds.set_cluster(false);
    pump(5000, &f2);
    FeedStatus st = feeds.status("decode");
    ok("Off from the cluster: no feed or layer, nothing wanted, the map's slot and the hold released, the stock map and box back",
       !feeds.cluster() && !feeds.hud_feed() && layers() == 0 && !feeds.wants_frames() && stock_back() && st.state == "off" &&
           st.hud_state == "off" && !st.cluster && !st.hud);
    const int requests = b.port.requests;
    asked = false;
    pump(10000, &f2);
    ok("Off: nothing asked of the renderer for 10 s, no layer, the stock map and box still shown",
       b.port.requests == requests && !asked && layers() == 0 && stock_back());

    /* Cluster again: the next frame, the hold back */
    feeds.set_cluster(true);
    pump(2000, &f3);
    ok("Off then Cluster: the map with the next frame, the stock map and box parked again, the hold back",
       map_up() && shown("map", f3) && feeds.status("decode").state == "showing");

    /* Off from both: the app sends the cluster off, then the HUD off */
    feeds.set_hud(true);
    pump(2000, &f1);
    ok("Off: both up first, the HUD's scene in its slot", map_up() && status_of(0x323, kHud) == 1 &&
                                                         feeds.status("decode").hud_state == "showing");
    feeds.set_cluster(false);
    feeds.set_hud(false);
    pump(5000, &f2);
    st = feeds.status("decode");
    ok("Off from both: no feed or layer, the map's and the HUD's slots and the hold released, the stock map and box back",
       !feeds.cluster() && !feeds.hud_feed() && layers() == 0 && !feeds.wants_frames() && stock_back() && st.state == "off" &&
           st.hud_state == "off");
    feeds.set_hud(true);
    feeds.set_cluster(true);
    pump(2000, &f3);
    ok("Off then both: both back with the next frame", map_up() && status_of(0x323, kHud) == 1 && shown("map", f3) &&
                                                         feeds.status("decode").hud_state == "showing");
}

/* Only what the renderer needs goes over its socket. */
static void only_what_is_needed()
{
    const std::vector<uint8_t> f1 = atlas(1), f2 = atlas(2);
    Rig r(false, 6000);
    r.repeats = true;
    r.pump(1500, &f1);
    bool drawn = false;
    r.drawing("map", f1, &drawn);
    ok("repeats: the first frame whole, shown", r.st().state == "showing" && drawn);
    const unsigned long long first = r.received();
    bool steady = true;
    for (int s = 0; s < 10; s++) {
        r.pump(1000, &f1);
        steady = steady && r.st().state == "showing";
    }
    ok("repeats: a static map's repeated picture keeps it showing past stall_ms, each repeat counted",
       steady && r.map_layer()->params.visible && r.received() >= first + 150);
    int fps = 0;
    std::sscanf(r.st().page.c_str(), "map \xe2\x80\x94 %d frames/s", &fps);
    ok("repeats: the frame rate counts them, a frame each 65 ms", fps == 15 || fps == 16);

    r.feed->set_stream(false, false, Picture::Shown);
    r.pump(100, &f1);
    const unsigned long long hidden = r.received();
    r.pump(3000, &f2);
    ok("hidden: nothing reaches the renderer, frames or repeats", r.received() == hidden && r.st().state == "idle");
    r.feed->set_stream(true, false, Picture::Shown);
    bool first_drawn = false, newest_first = false;
    for (int step = 0; step < 300 && !first_drawn; step++) {
        r.pump(5);
        first_drawn = r.drawing("map", f2, &newest_first);
    }
    ok("shown again: the newest picture is what it draws first", first_drawn && newest_first);
    r.pump(1500, &f2);
    ok("shown again: showing", r.st().state == "showing");

    r.svc.reset();
    r.pump(100, &f2);
    r.start();
    r.pump(3000, &f2);
    r.drawing("map", f2, &drawn);
    ok("the renderer restarted: repeats alone bring the picture back", r.st().state == "showing" && drawn);
}

/* The w x h part at x, y of a 1088x480 atlas, as an atlas of its own. */
static std::vector<uint8_t> crop_of(const std::vector<uint8_t> &f, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    std::vector<uint8_t> c((size_t)w * (h + h / 2));
    for (uint32_t r = 0; r < h; r++)
        std::copy_n(&f[(size_t)(y + r) * 1088 + x], w, &c[(size_t)r * w]);
    for (uint32_t r = 0; r < h / 2; r++)
        for (uint32_t p = 0; p < 2; p++)
            std::copy_n(&f[(size_t)(480 + y / 2 + r) * 1088 + p * 544 + x / 2], w / 2, &c[(size_t)(h + r) * w + p * w / 2]);
    return c;
}

/* A scene with layers on the panel hosting the map (cluster-render
 * PROTOCOL.md "host"): the map's layer moves into it, at the host's rect,
 * its frames the host's part of the picture, the map's own slot released;
 * hidden by the host, no layer at all and nothing sent, idle with the
 * reason; shown again, the newest picture's part; the host gone, the map on
 * its own target again. */
static void hosting()
{
    char tmpl[] = "/tmp/woc-hosting-XXXXXX";
    const std::string root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
    const std::string file = root + "/design.scene";
    std::ofstream(file) << "scene 0x010004f8\nnode plate -\npass main\n";
    chmod(file.c_str(), 0644);
    const std::vector<uint8_t> f = atlas(3), f2 = atlas(4);
    Rig r;
    r.sc.targets[1].scene_files = true;
    r.sc.scene_files.root = root;
    r.sc.scene_files.owner = getuid();
    r.start();
    r.pump(2000, &f);
    ok("hosting: the map shown on its own target", r.st().state == "showing" && r.st().target == "map" && !r.st().hosted);

    cr::Client design("design", r.path);
    r.other = &design;
    cr::SceneOptions so;
    so.target = "panel";
    so.file = file;
    so.sha256 = {crs::sha256_file(file)};
    so.layers = true;
    const uint32_t sc = design.scene(so);
    r.pump(500, &f);
    cr::Host h;
    h.target = "map";
    h.x = 700; h.y = 160; h.w = 560; h.h = 400;
    h.src_x = 264; h.src_y = 40; h.src_w = 560; h.src_h = 400;
    design.host(sc, h);
    r.pump(2500, &f);
    bool with = false;
    const int map_i = r.svc->slots().index("map");
    ok("hosted: the map in the panel's scene over the file, its frames the host's 560x400 part, the map's slot released",
       r.st().state == "showing" && r.st().target == "panel" && r.st().hosted && r.drawing("panel", crop_of(f, 264, 40, 560, 400), &with) &&
           with && r.gpu.graph("panel")->over_file && r.svc->compositor().layers().size() == 1 &&
           r.svc->slots().status(map_i).state == crs::TargetState::Idle);
    ok("hosted, hosted_vpp_scale off (the default): no part asked of the decoder, the part scaled by the worker",
       !r.feed->part().set() && r.feed->scaled_frames() > 0);

    h.shown = false;
    design.host(sc, h);
    r.pump(1000, &f2);
    ok("hidden by the host: no layer, nothing sent, idle with the reason",
       r.svc->compositor().layers().empty() && r.st().state == "idle" && r.st().reason == MapFeed::kHostHidden &&
           r.svc->slots().status(map_i).state == crs::TargetState::Idle);
    ok("hidden by the host: unseen (map_feed.h)", r.feed->unseen());
    h.shown = true;
    design.host(sc, h);
    r.pump(1500);
    ok("shown again by the host: seen", !r.feed->unseen());
    ok("shown again: the newest picture's part first", r.st().state == "showing" &&
                                                         r.drawing("panel", crop_of(f2, 264, 40, 560, 400), &with) && with);

    design.drop(sc);
    r.pump(2000, &f2);
    ok("the host gone: the map on its own target again",
       r.st().state == "showing" && r.st().target == "map" && !r.st().hosted && r.drawing("map", f2, &with) && with);

    /* A map smaller than the host's src (map_rect: half size, centred):
     * the host stretches src over its rect, so the map lands as that much
     * of the rect, at its place in src, not over the whole rect. */
    FeedConfig fc;
    fc.socket = r.path;
    fc.video.level_bits = 0;
    fc.rect = MapRect{272, 120, 544, 240};
    r.feed.reset(new MapFeed(fc));
    r.feed->set_stream(true, false, Picture::Shown);
    const uint32_t sc2 = design.scene(so);
    r.pump(500, &f);
    cr::Host whole;
    whole.target = "map";
    whole.x = 700; whole.y = 160; whole.w = 544; whole.h = 240;   /* the map target, half size, no src: all of it */
    design.host(sc2, whole);
    r.pump(2500, &f);
    const crs::Layer *placed = r.map_layer();
    ok("a map smaller than the host's src: the half-size map at its place in the rect (836,220 272x120), "
       "its frame scaled to that",
       r.st().hosted && placed && placed->params.rect.x == 836 && placed->params.rect.y == 220 &&
           placed->params.rect.w == 272 && placed->params.rect.h == 120 &&
           r.drawing("panel", f, &with));

    /* A host whose place cannot be drawn: the map stays on its own target,
     * never nowhere. */
    cr::Host missing = whole;
    missing.src_x = 0; missing.src_y = 0; missing.src_w = 200; missing.src_h = 100;   /* outside the half-size map */
    design.host(sc2, missing);
    r.pump(2500, &f);
    ok("a host's part that misses the map: the map on its own target instead",
       r.st().state == "showing" && r.st().target == "map" && !r.st().hosted && r.drawing("map", f, &with));
    cr::Host tiny = whole;
    tiny.w = 40; tiny.h = 20;
    design.host(sc2, tiny);
    r.pump(2500, &f);
    ok("a host's rect too small for the map: the map on its own target instead",
       r.st().state == "showing" && r.st().target == "map" && !r.st().hosted && r.drawing("map", f, &with));
    design.host(sc2, whole);
    r.pump(2500, &f);
    ok("a host that can be drawn again: hosted again", r.st().hosted && r.st().target == "panel");
    design.drop(sc2);
    r.pump(500, &f);
    r.other = nullptr;
    const int removed = std::system(("rm -rf " + root).c_str());
    (void)removed;
}

/* A theme drawing the panel with layers only hosting the map, no scene
 * (cluster-render PROTOCOL.md "Hosting from layers"): the map moves into the
 * panel at the host's rect, with the host's part, its own slot released,
 * and, its layer marked as the hosted map, is drawn under the theme's
 * layers though made after them; every theme layer hidden: back on its own
 * target; shown: hosted again; the theme gone: back on its own target.
 * Nothing in the feed knows the host has no scene. */
static void layers_hosting()
{
    const std::vector<uint8_t> f = atlas(5);
    Rig r;
    r.pump(2000, &f);
    ok("layer host: the map shown on its own target", r.st().state == "showing" && r.st().target == "map" &&
                                                          !r.st().hosted);
    std::unique_ptr<cr::Client> theme(new cr::Client("theme", r.path));
    r.other = theme.get();
    r.pump(100, &f);
    const cr::EffectOptions fx{"#version 100\nvoid main(){gl_FragColor=vec4(0.0);}", "", 0};
    cr::LayerOptions bg, frame;
    bg.target = frame.target = "panel";
    frame.x = 690; frame.y = 150; frame.w = 580; frame.h = 420;
    const uint32_t bg_ref = theme->effect(bg, fx), frame_ref = theme->effect(frame, fx);
    r.pump(1500, &f);
    cr::Host h;
    h.into = "panel";
    h.target = "map";
    h.x = 700; h.y = 160; h.w = 560; h.h = 400;
    h.src_x = 264; h.src_y = 40; h.src_w = 560; h.src_h = 400;
    theme->host(h);
    r.pump(2500, &f);
    bool with = false;
    const int map_i = r.svc->slots().index("map");
    crs::FakeGraph *g = r.gpu.graph("panel");
    const std::vector<int> stack = g ? g->visible() : std::vector<int>();
    const bool under = stack.size() == 3 && g->shown.quads.at(stack[0]).r.x == 700 &&
                       g->shown.quads.at(stack[0]).r.w == 560 && g->shown.quads.at(stack[1]).r.w == 1920 &&
                       g->shown.quads.at(stack[2]).r.w == 580;
    ok("layer host: the map in the panel at the host's rect with its part, under the theme's background and frame, "
       "the map's slot released",
       r.st().state == "showing" && r.st().target == "panel" && r.st().hosted &&
           r.drawing("panel", crop_of(f, 264, 40, 560, 400), &with) && with && under &&
           r.svc->slots().status(map_i).state == crs::TargetState::Idle);

    bg.visible = frame.visible = false;
    theme->set(bg_ref, bg);
    theme->set(frame_ref, frame);
    r.pump(2500, &f);
    ok("layer host: every theme layer hidden: the map on its own target again",
       r.st().state == "showing" && r.st().target == "map" && !r.st().hosted && r.drawing("map", f, &with) && with);
    bg.visible = frame.visible = true;
    theme->set(bg_ref, bg);
    theme->set(frame_ref, frame);
    r.pump(2500, &f);
    ok("layer host: shown again: hosted again", r.st().target == "panel" && r.st().hosted);

    /* The theme on a page without the map: shown 0. Without hide, the map
     * on its own target, under the panel; with hide, hidden: no layer at
     * all, unseen. */
    const auto videos = [&r]() {
        int n = 0;
        for (const crs::Layer *l : r.svc->compositor().layers())
            n += std::string(l->kind()) == "video";
        return n;
    };
    cr::Host nowhere = h;
    nowhere.shown = false;
    theme->host(nowhere);
    r.pump(2500, &f);
    ok("layer host: shown 0 without hide: the map on its own target, seen",
       r.st().state == "showing" && r.st().target == "map" && !r.st().hosted && !r.feed->unseen());
    nowhere.hide = true;
    theme->host(nowhere);
    r.pump(2500, &f);
    ok("layer host: shown 0 with hide: hidden, no layer anywhere, the map's slot released, unseen",
       r.st().state == "idle" && r.st().reason == MapFeed::kHostHidden && r.feed->unseen() && videos() == 0 &&
           r.svc->slots().status(map_i).state == crs::TargetState::Idle);
    const std::vector<uint8_t> f2 = atlas(6);
    r.pump(500, &f2);
    theme->host(h);
    r.pump(2500);
    ok("layer host: shown 1 again: hosted, the newest picture's part, seen",
       r.st().state == "showing" && r.st().target == "panel" && !r.feed->unseen() &&
           r.drawing("panel", crop_of(f2, 264, 40, 560, 400), &with) && with);

    r.other = nullptr;
    theme.reset();
    r.pump(2500, &f);
    ok("layer host: the theme gone: the map on its own target again",
       r.st().state == "showing" && r.st().target == "map" && !r.st().hosted && r.drawing("map", f, &with) && with);
}

/* The cluster's map hosted (MapFeeds, as the service runs it): its worker
 * scales the host's part, so the service's loop is woken (wake_in_ms) to
 * take the scaled frame and draws it without waiting for another frame. */
static void hosted_wake()
{
    char tmpl[] = "/tmp/woc-hosted-wake-XXXXXX";
    const std::string root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
    const std::string file = root + "/design.scene";
    std::ofstream(file) << "scene 0x010004f8\nnode plate -\npass main\n";
    chmod(file.c_str(), 0644);
    const std::vector<uint8_t> f = atlas(5), f2 = atlas(6);
    Rig r;
    r.feed.reset();
    r.sc.targets[1].scene_files = true;
    r.sc.scene_files.root = root;
    r.sc.scene_files.owner = getuid();
    r.start();
    FeedConfig fc;
    fc.socket = r.path;
    fc.video.level_bits = 0;
    MapFeeds feeds(fc, true, false, 10);
    feeds.set_stream(true, false, Picture::Shown);
    cr::Client design("design", r.path);
    std::vector<uint8_t> spare;
    /* as the service's loop: woken for the feeds' wake_in_ms (real time,
     * at most 2 s a step) */
    const auto pump = [&](int64_t ms, const std::vector<uint8_t> *frame) {
        for (int64_t t = 0; t < ms; t += 5) {
            r.now += 5;
            if (frame && t % 65 == 0) {
                spare = *frame;
                feeds.offer(&spare, (uint64_t)r.now, r.now);
            }
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = r.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                r.port.tick(r.now);
                r.svc->after_poll(fds, first, r.now);
                const bool pending = feeds.cluster()->wants_write() || design.wants_write();
                feeds.poll(r.now);
                design.poll(r.now);
                const bool wait = scaling(feeds, r.now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                if (round > 0 && n <= 0 && !pending && !wait)
                    break;
            }
        }
    };
    pump(1000, &f);
    cr::SceneOptions so;
    so.target = "panel";
    so.file = file;
    so.sha256 = {crs::sha256_file(file)};
    so.layers = true;
    const uint32_t sc = design.scene(so);
    pump(500, &f);
    cr::Host h;
    h.target = "map";
    h.x = 700; h.y = 160; h.w = 560; h.h = 400;
    h.src_x = 264; h.src_y = 40; h.src_w = 560; h.src_h = 400;
    design.host(sc, h);
    pump(2500, &f);
    ok("hosted cluster map: shown in the host's scene", feeds.status("decode").state == "showing" &&
                                                          feeds.status("decode").hosted);
    pump(200, nullptr);   /* the worker's last frame taken, the next one due */
    spare = f2;
    feeds.offer(&spare, (uint64_t)r.now, r.now);
    ok("hosted cluster map: a frame with its worker signals its scale_fd without 5 ms polling",
       scaling(*feeds.cluster(), r.now) && feeds.cluster()->scale_fd() >= 0 &&
           feeds.wake_in_ms(r.now) != MapFeed::kScaleWaitMs);
    pump(500, nullptr);
    bool with = false;
    ok("hosted cluster map: that frame's part drawn", r.drawing("panel", crop_of(f2, 264, 40, 560, 400), &with) && with);
    design.drop(sc);
    pump(500, &f2);
    const int removed = std::system(("rm -rf " + root).c_str());
    (void)removed;
}

/* hosted_vpp_scale on (FeedConfig::vpp_scale): hosted, the feed asks the
 * decoder for the host's part at the size it is shown at; whole frames that
 * come meanwhile go through the worker, a frame of the part goes as it is,
 * one of another part is dropped; the host's move asks for its new part, and
 * the host gone, for none, the whole frame on the map's own target. */
static void vpp_hosting()
{
    char tmpl[] = "/tmp/woc-vpp-hosting-XXXXXX";
    const std::string root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
    const std::string file = root + "/design.scene";
    std::ofstream(file) << "scene 0x010004f8\nnode plate -\npass main\n";
    chmod(file.c_str(), 0644);
    const std::vector<uint8_t> f = atlas(5), f2 = atlas(6), f3 = atlas(7);
    Rig r;
    r.sc.targets[1].scene_files = true;
    r.sc.scene_files.root = root;
    r.sc.scene_files.owner = getuid();
    r.start();
    FeedConfig fc;
    fc.socket = r.path;
    fc.video.level_bits = 0;
    fc.vpp_scale = true;
    r.feed.reset(new MapFeed(fc));
    r.feed->set_stream(true, false, Picture::Shown);
    r.pump(2000, &f);
    ok("vpp: on its own target, no part asked for", r.st().target == "map" && !r.feed->part().set());

    cr::Client design("design", r.path);
    r.other = &design;
    cr::SceneOptions so;
    so.target = "panel";
    so.file = file;
    so.sha256 = {crs::sha256_file(file)};
    so.layers = true;
    const uint32_t sc = design.scene(so);
    r.pump(500, &f);
    cr::Host h;
    h.target = "map";
    h.x = 700; h.y = 160; h.w = 560; h.h = 400;
    h.src_x = 264; h.src_y = 40; h.src_w = 560; h.src_h = 400;
    design.host(sc, h);
    r.pump(2500, &f);
    bool with = false;
    const OutputPart want{264, 40, 560, 400, 560, 400};
    ok("vpp: hosted, the host's part asked for at the size it is shown at", r.st().hosted && r.feed->part() == want);
    ok("vpp: a whole frame meanwhile scaled by the worker",
       r.drawing("panel", crop_of(f, 264, 40, 560, 400), &with) && with && r.feed->scaled_frames() > 0);

    const std::vector<uint8_t> p2 = crop_of(f2, 264, 40, 560, 400), p3 = crop_of(f3, 264, 40, 560, 400);
    r.part = want;
    r.pump(200, &p2);   /* a whole frame the worker still had, done and taken */
    const uint64_t scaled = r.feed->scaled_frames();
    r.pump(1300, &p2);
    ok("vpp: a frame of the part sent as it is, not through the worker",
       r.st().state == "showing" && r.drawing("panel", p2, &with) && with && r.feed->scaled_frames() == scaled);
    OutputPart other = want;
    other.x = 200;
    r.part = other;
    r.pump(1000, &p3);
    ok("vpp: a frame of another part dropped", r.drawing("panel", p2, &with) && with);

    h.src_x = 200;
    design.host(sc, h);
    r.pump(500);
    ok("vpp: the host moved, its new part asked for", r.feed->part() == other);
    r.pump(1000, &p3);
    ok("vpp: the new part's frames shown", r.drawing("panel", p3, &with) && with && r.feed->scaled_frames() == scaled);

    /* The stock HMI takes the panel: unseen; the part's frames held, none
     * sent, the loop not woken for them; the panel back, the newest part. */
    const std::vector<uint8_t> p4 = crop_of(f2, 200, 40, 560, 400);
    r.port.steal(r.sc.targets[1], 0x01000201);
    r.pump(1000, &p3);
    int spins = 0;
    for (int step = 0; step < 200; step++) {
        r.pump(5, &p4, 5);
        spins += r.feed->wake_in_ms(r.now) <= 5;
    }
    ok("vpp: the panel taken: unseen, the part's frames held, the loop not woken for them",
       r.feed->unseen() && r.drawing("panel", p3, &with) && with && spins <= 3);
    /* back with the producer's newest picture on its way: the part at hand
     * waits for it and is never written */
    r.feed->set_picture_coming(true);
    r.port.stock_unmap(0x203, 0x01000201);
    for (int step = 0; step < 600 && r.st().state != "showing"; step++)
        r.pump(5);
    r.feed->set_picture_coming(false);
    r.pump(50);
    const bool waited = r.drawing("panel", p3, &with) && with;
    const std::vector<uint8_t> p5 = crop_of(f, 200, 40, 560, 400);
    bool older = false;
    r.pump(5, &p5, 5);
    for (int step = 0; step < 40; step++) {
        r.pump(5);
        r.drawing("panel", p4, &with);
        older = older || with;
    }
    ok("vpp: the panel back, the producer's picture on its way: the part at hand waits, the newest written first",
       !r.feed->unseen() && waited && !older && r.drawing("panel", p5, &with) && with);

    design.drop(sc);
    r.part = OutputPart();
    r.pump(2000, &f2);
    ok("vpp: the host gone, no part asked for, the whole frame on the map's own target",
       !r.feed->part().set() && r.st().target == "map" && !r.st().hosted && r.drawing("map", f2, &with) && with);
    r.other = nullptr;
    const int removed = std::system(("rm -rf " + root).c_str());
    (void)removed;
}

/* Whether the target's scene shows f (a w x h atlas) packed, and in *exact
 * whether it shows an exact atlas. */
static bool shows_packed(Rig &r, const char *target, const std::vector<uint8_t> &f, uint32_t w, uint32_t h, bool *exact)
{
    crs::FakeGraph *g = r.gpu.graph(target);
    *exact = false;
    if (!g || g->drawn().empty())
        return false;
    std::vector<uint8_t> want(crk::block_bytes(w, h));
    crk::pack_blocks(f.data(), w, h, want.data(), 1);
    bool with = false;
    for (const auto &q : g->shown.quads) {
        auto t = q.second.textures.find("u_image");
        if (!q.second.visible || t == q.second.textures.end())
            continue;
        auto b = g->shown.buffers.find(t->second);
        if (b == g->shown.buffers.end())
            continue;
        if (b->second.f == crs::TexFormat::R8)
            *exact = true;
        else if (b->second.px == want)
            with = true;
    }
    return with;
}

/* The map layer's video settings as the renderer took them; null: none. */
static const crs::VideoParams *map_video(Rig &r)
{
    const crs::Layer *l = r.map_layer();
    return l && std::string(l->kind()) == "video" ? &static_cast<const crs::VideoLayer *>(l)->video() : nullptr;
}

/* The cluster and the HUD both on, a moving map, the cap at 2500 KB/s (as a
 * car remembers it): the HUD's moving frames go packed while the
 * cluster's writes wait, so the HUD keeps its 10 a second and the cluster most of the
 * rest; the HUD alone goes exact, past the cap too. */
static void hud_and_cluster_share()
{
    Rig b(false, 6000, false, true, true);
    b.feed.reset();
    b.sc.targets[2].share = true;
    b.sc.budget.max_bps = 2500 * 1024;
    b.start();
    FeedConfig fc;
    fc.socket = b.path;
    fc.video.level_bits = 0;
    fc.hud_width_pct = 70;   /* 560x244 on the 800x480 HUD */
    MapFeeds feeds(fc, true, true, 10);
    feeds.set_stream(true, false, Picture::Shown);
    std::vector<uint8_t> spare;
    int seed = 0;
    /* a new picture every 33 ms, each unlike the last in every byte, its
     * colour planes too */
    const auto pump = [&](int64_t ms) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (t % 33 < 5) {
                spare.resize(1088 * 720);
                seed++;
                for (size_t i = 0; i < spare.size(); i++)
                    spare[i] = (uint8_t)((i / 5 + seed * 17) & 0xff);
                feeds.offer(&spare, (uint64_t)b.now, b.now);
            }
            for (int round = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = (feeds.cluster() && feeds.cluster()->wants_write()) ||
                                     (feeds.hud_feed() && feeds.hud_feed()->wants_write());
                const bool busy = scaling(feeds, b.now);
                if (busy)
                    usleep(1000);
                feeds.poll(b.now);
                if (round > 0 && n <= 0 && !pending && !busy)
                    break;
            }
        }
    };
    const auto video = [&](int target) -> const crs::VideoLayer * {
        for (const crs::Layer *x : b.svc->compositor().layers())
            if (x->target() == target && std::string(x->kind()) == "video")
                return static_cast<const crs::VideoLayer *>(x);
        return nullptr;
    };
    /* the layer's frames sent and of them packed */
    const auto counts = [&](int target, unsigned long long *packed) {
        unsigned long long sent = 0;
        *packed = 0;
        if (const crs::VideoLayer *l = video(target)) {
            const std::string s = l->stats();
            std::sscanf(s.c_str(), "%llu sent", &sent);
            const size_t at = s.find(" rects, ");
            if (at != std::string::npos)
                std::sscanf(s.c_str() + at + 8, "%llu packed", packed);
        }
        return sent;
    };
    pump(3000);
    unsigned long long cp0, hp0;
    const unsigned long long c0 = counts(0, &cp0), h0 = counts(2, &hp0);
    pump(10000);
    unsigned long long cp1, hp1;
    const unsigned long long c1 = counts(0, &cp1), h1 = counts(2, &hp1);
    const crs::VideoLayer *hud = video(2);
    char name[240];
    std::snprintf(name, sizeof name,
                  "both, moving, cap 2500 KB/s: the HUD's frames packed while the cluster waits (%llu of %llu "
                  "in 10 s), the HUD at 10 a second, the cluster at %llu a second",
                  hp1 - hp0, h1 - h0, (c1 - c0) / 10);
    ok(name, hud && hud->video().pan_blocks && hp1 - hp0 >= (h1 - h0) / 2 && h1 - h0 >= 90 && (c1 - c0) / 10 >= 7);

    feeds.set_cluster(false);
    pump(3000);
    unsigned long long hp2, hp3;
    const unsigned long long h2 = counts(2, &hp2);
    pump(10000);
    const unsigned long long h3 = counts(2, &hp3);
    std::snprintf(name, sizeof name, "the HUD alone, moving: the whole budget, its frames exact (%llu of %llu packed)",
                  hp3 - hp2, h3 - h2);
    ok(name, h3 - h2 >= 90 && hp3 - hp2 <= (h3 - h2) / 10);

    /* the largest HUD map (85%, 680x300): more than the cap at 10 a second,
     * still exact, as many as the budget takes */
    feeds.set_hud_width(85);
    pump(3000);
    unsigned long long hp4, hp5;
    const unsigned long long h4 = counts(2, &hp4);
    pump(10000);
    const unsigned long long h5 = counts(2, &hp5);
    std::snprintf(name, sizeof name,
                  "the HUD alone at 85%%, moving, past the cap: its frames exact (%llu of %llu packed)", hp5 - hp4,
                  h5 - h4);
    ok(name, h5 - h4 >= 60 && hp5 == hp4);
}

/* always_packed: 0 (the default), the layer without always_packed, a still map
 * exact; 1, every update packed, the still map's too, never the exact atlas
 * or back to it; with hosted_vpp_scale, the VPP-made part packed; a host's
 * part not a multiple of 4 high goes as with 0, and shows. */
static void always_packed_map()
{
    const std::vector<uint8_t> f1 = atlas(11), f2 = atlas(12);
    bool exact = false, with = false;
    {
        Rig r;
        r.pump(2000, &f1);
        const crs::VideoParams *vp = map_video(r);
        ok("always_packed 0: the layer without it, pan_blocks as set, the still map exact",
           vp && !vp->always_packed && vp->pan_blocks && r.st().state == "showing" && r.drawing("map", f1, &with) &&
               with && !shows_packed(r, "map", f1, 1088, 480, &exact) && exact);
    }
    {
        Rig r;
        FeedConfig fc;
        fc.socket = r.path;
        fc.video.level_bits = 0;
        fc.always_packed = true;
        r.feed.reset(new MapFeed(fc));
        r.feed->set_stream(true, false, Picture::Shown);
        r.pump(1000, &f1);
        r.pump(1000, &f2);   /* one change, then a still map */
        crs::FakeGraph *g = r.gpu.graph("map");
        const uint64_t still0 = g ? g->flushed_bytes : 0;
        r.pump(2000, &f2);
        const crs::VideoParams *vp = map_video(r);
        const std::string s = r.map_layer() ? r.map_layer()->stats() : std::string();
        ok("always_packed 1: the layer with it", vp && vp->always_packed && vp->pan_blocks);
        ok("always_packed 1: a still map sends nothing", g && g->flushed_bytes == still0);
        ok("always_packed 1: the still map packed, the exact atlas never shown",
           r.st().state == "showing" && shows_packed(r, "map", f2, 1088, 480, &exact) && !exact);
        ok("always_packed 1: every write packed, none exact or back to exact",
           s.find(" 0 whole, 0 partial, 0 rects, ") != std::string::npos && s.find("rects, 0 packed") == std::string::npos &&
               s.find(" 0 back to exact") != std::string::npos);
    }
    char tmpl[] = "/tmp/woc-packed-XXXXXX";
    const std::string root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
    const std::string file = root + "/design.scene";
    std::ofstream(file) << "scene 0x010004f8\nnode plate -\npass main\n";
    chmod(file.c_str(), 0644);
    {
        Rig r;
        r.sc.targets[1].scene_files = true;
        r.sc.scene_files.root = root;
        r.sc.scene_files.owner = getuid();
        r.start();
        FeedConfig fc;
        fc.socket = r.path;
        fc.video.level_bits = 0;
        fc.always_packed = true;
        fc.vpp_scale = true;
        r.feed.reset(new MapFeed(fc));
        r.feed->set_stream(true, false, Picture::Shown);
        r.pump(1000, &f1);
        cr::Client design("design", r.path);
        r.other = &design;
        cr::SceneOptions so;
        so.target = "panel";
        so.file = file;
        so.sha256 = {crs::sha256_file(file)};
        so.layers = true;
        const uint32_t sc = design.scene(so);
        r.pump(500, &f1);
        cr::Host h;
        h.target = "map";
        h.x = 700; h.y = 160; h.w = 560; h.h = 400;
        h.src_x = 264; h.src_y = 40; h.src_w = 560; h.src_h = 400;
        design.host(sc, h);
        r.pump(1500, &f1);
        r.part = OutputPart{264, 40, 560, 400, 560, 400};
        const std::vector<uint8_t> p2 = crop_of(f2, 264, 40, 560, 400);
        r.pump(1500, &p2);
        const crs::VideoParams *vp = map_video(r);
        ok("always_packed with hosted_vpp_scale: the VPP-made part packed, never exact",
           vp && vp->always_packed && r.st().hosted && shows_packed(r, "panel", p2, 560, 400, &exact) && !exact);

        /* The host moves the map: a new layer, its first write the whole
         * packed part once, then nothing while the part stands still. */
        crs::FakeGraph *pg = r.gpu.graph("panel");
        const uint64_t moved0 = pg ? pg->flushed_bytes : 0;
        h.src_x = 200;
        design.host(sc, h);
        r.part = OutputPart{200, 40, 560, 400, 560, 400};
        const std::vector<uint8_t> p3 = crop_of(f2, 200, 40, 560, 400);
        r.pump(1500, &p3);
        const uint64_t moved = pg ? pg->flushed_bytes - moved0 : 0;
        char name[200];
        std::snprintf(name, sizeof name, "always_packed: the host moved, the new part's whole packed frame once (%llu B), "
                      "then nothing", (unsigned long long)moved);
        ok(name, moved == crk::block_bytes(560, 400) && shows_packed(r, "panel", p3, 560, 400, &exact) && !exact);
        h.src_x = 264;

        h.h = 430;
        h.src_h = 430;
        design.host(sc, h);
        r.part = OutputPart();
        r.pump(2000, &f1);
        vp = map_video(r);
        ok("always_packed: a host's part 430 high (not a multiple of 4) as with 0, and shown",
           vp && !vp->always_packed && r.st().state == "showing" && r.st().hosted &&
               r.drawing("panel", crop_of(f1, 264, 40, 560, 430), &with) && with);
        design.drop(sc);
        r.pump(500, &f1);
        r.other = nullptr;
    }
    const int removed = std::system(("rm -rf " + root).c_str());
    (void)removed;
}

/* A cluster-render from before always_packed: its hello without it (with
 * packed, a newer one's, with it); every JSON message a client sends on the
 * current connection kept. */
struct OldRenderer {
    std::string path = "/tmp/woc-old-render-" + std::to_string(getpid()) + ".sock";
    int lfd = -1, cfd = -1;
    std::string in;
    std::vector<std::string> ops;
    /* each frame message: its layer's ref and its rects (none: the whole picture) */
    std::vector<std::pair<uint32_t, std::vector<cr::FrameRect>>> frames;
    bool packed = false, fresh = false;
    std::string targets = "map:1088x480,panel:1920x720";   /* its hello's */
    /* layer_events: each video layer reported shown as it is made;
     * refuse_images: each image layer refused (an error event) */
    bool layer_events = false, refuse_images = false;
    /* answer_status: a status request answered with status_text; accepting:
     * a connection taken */
    bool answer_status = false, accepting = true;
    std::string status_text;

    OldRenderer()
    {
        unlink(path.c_str());
        lfd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
        sockaddr_un a{};
        a.sun_family = AF_UNIX;
        std::snprintf(a.sun_path, sizeof a.sun_path, "%s", path.c_str());
        if (bind(lfd, (const sockaddr *)&a, sizeof a) != 0 || listen(lfd, 4) != 0)
            std::printf("old renderer: %s not listening\n", path.c_str());
    }
    ~OldRenderer()
    {
        if (cfd >= 0)
            close(cfd);
        close(lfd);
        unlink(path.c_str());
    }
    /* An event to the client, its fields as JSON values (cr::json_quote'd). */
    void send(const std::vector<std::pair<std::string, std::string>> &kv)
    {
        const std::string h = cr::encode(cr::kJson, cr::json_object(kv));
        if (cfd < 0 || write(cfd, h.data(), h.size()) != (ssize_t)h.size())
            std::printf("old renderer: event not written\n");
    }
    void poll()
    {
        if (cfd < 0 && accepting)
            cfd = accept4(lfd, nullptr, nullptr, SOCK_NONBLOCK);
        if (cfd < 0)
            return;
        char buf[65536];
        ssize_t n;
        while ((n = read(cfd, buf, sizeof buf)) > 0)
            in.append(buf, (size_t)n);
        size_t off = 0;
        for (;;) {
            size_t used = 0, len = 0;
            uint8_t type = 0;
            const char *body = nullptr;
            bool bad = false;
            if (!cr::next_message(in.data() + off, in.size() - off, &used, &type, &body, &len, &bad))
                break;
            off += used;
            if (type == cr::kFrame) {
                cr::FrameHeader fh;
                if (cr::parse_frame(body, len, &fh))
                    frames.push_back({fh.ref, fh.rects});
                continue;
            }
            if (type != cr::kJson)
                continue;
            ops.emplace_back(body, len);
            cr::Json j;
            if (cr::parse_json(ops.back(), &j) && j["op"] == "hello") {
                std::vector<std::pair<std::string, std::string>> kv = {
                    {"ev", cr::json_quote("hello")}, {"proto", "1"}, {"backend", cr::json_quote("id7")},
                    {"targets", cr::json_quote(targets)}, {"repeat", "1"}};
                if (packed)
                    kv.push_back({"always_packed", "1"});
                if (fresh)
                    kv.push_back({"fresh_ms", "1"});
                const std::string h = cr::encode(cr::kJson, cr::json_object(kv));
                if (write(cfd, h.data(), h.size()) != (ssize_t)h.size())
                    std::printf("old renderer: hello not written\n");
            } else if (answer_status && j["op"] == "status") {
                send({{"ev", cr::json_quote("status")}, {"text", cr::json_quote(status_text)}});
            } else if ((layer_events || refuse_images) && j["op"] == "layer" && !j["kind"].empty()) {
                std::string e;
                if (j["kind"] == "image" && refuse_images)
                    e = cr::json_object({{"ev", cr::json_quote("error")}, {"op", cr::json_quote("layer")},
                                         {"ref", j["ref"]}, {"reason", cr::json_quote("too many layers")}});
                else if (j["kind"] == "video" && layer_events)
                    e = cr::json_object({{"ev", cr::json_quote("layer")}, {"ref", j["ref"]},
                                         {"state", cr::json_quote("shown")}, {"reason", cr::json_quote("")}});
                if (!e.empty()) {
                    const std::string h = cr::encode(cr::kJson, e);
                    if (write(cfd, h.data(), h.size()) != (ssize_t)h.size())
                        std::printf("old renderer: event not written\n");
                }
            }
        }
        in.erase(0, off);
    }
    /* the last layer op of a kind ("" any) */
    std::string layer_op(const char *kind) const
    {
        const std::string k = std::string("\"kind\":\"") + kind + "\"";
        for (auto o = ops.rbegin(); o != ops.rend(); ++o)
            if (o->find("\"layer\"") != std::string::npos && o->find(k) != std::string::npos)
                return *o;
        return std::string();
    }
    /* the last layer op */
    std::string layer_op() const
    {
        for (auto o = ops.rbegin(); o != ops.rend(); ++o)
            if (o->find("\"layer\"") != std::string::npos && o->find("\"kind\"") != std::string::npos)
                return *o;
        return std::string();
    }
    /* The connection ends (the service restarted, as an upgrade does). */
    void hang_up()
    {
        close(cfd);
        cfd = -1;
        in.clear();
        ops.clear();
        frames.clear();
    }
};

/* Compatibility: the map's layer to a cluster-render whose hello does not
 * take always_packed carries no always_packed field, set or not (with it
 * set, logged once, the map as pan_blocks decides); and by default the
 * field is never sent, so a cluster-render of any age gets the layer it
 * always did. */
static void old_renderer()
{
    for (int packed = 0; packed < 2; packed++) {
        OldRenderer old;
        FeedConfig fc;
        fc.socket = old.path;
        fc.always_packed = packed == 1;
        MapFeed feed(fc);
        feed.set_stream(true, false, Picture::Shown);
        int64_t now = 100000;
        for (int i = 0; i < 400 && old.layer_op().empty(); i++) {
            now += 5;
            old.poll();
            feed.poll(now);
            old.poll();
        }
        const std::string op = old.layer_op();
        ok(packed ? "an older cluster-render: always_packed 1 sends the layer without always_packed"
                  : "always_packed 0: the layer without always_packed",
           !op.empty() && op.find("always_packed") == std::string::npos && op.find("pan_blocks") != std::string::npos);
    }
}

/* always_packed follows each connection's hello: cluster-render upgraded
 * (or downgraded) under a running feed gets the map's layer made again for
 * what it takes, with the one log line when it no longer takes it. */
static void renderer_changed()
{
    for (int up = 0; up < 2; up++) {
        OldRenderer r;
        r.packed = !up;
        FeedConfig fc;
        fc.socket = r.path;
        fc.always_packed = true;
        MapFeed feed(fc);
        feed.set_stream(true, false, Picture::Shown);
        int64_t now = 100000;
        auto run = [&] {
            for (int i = 0; i < 400; i++) {
                now += 5;
                r.poll();
                feed.poll(now);
                r.poll();
            }
        };
        run();
        const bool before = r.layer_op().find("always_packed") != std::string::npos;
        uint64_t seq = 0;
        std::vector<std::string> lines;
        cld::log_lines_since(&seq, &lines);
        lines.clear();
        r.packed = up;
        r.hang_up();
        run();
        const std::string op = r.layer_op();
        cld::log_lines_since(&seq, &lines);
        int logged = 0;
        for (const std::string &line : lines)
            logged += line.find("render: always_packed:") != std::string::npos;
        if (up)
            ok("always_packed: an older cluster-render upgraded under the feed: the layer with always_packed after the "
               "reconnect",
               !before && op.find("\"always_packed\"") != std::string::npos && logged == 0);
        else
            ok("always_packed: cluster-render downgraded under the feed: the layer without always_packed after the "
               "reconnect, logged once",
               before && !op.empty() && op.find("always_packed") == std::string::npos && logged == 1);
    }
}

/* cluster-render upgraded or downgraded under the feed (fresh_ms): after
 * the reconnect the layer made again with fresh_ms, or without it. */
static void renderer_fresh_changed()
{
    for (int up = 0; up < 2; up++) {
        OldRenderer r;
        r.fresh = !up;
        FeedConfig fc;
        fc.socket = r.path;
        MapFeed feed(fc);
        feed.set_stream(true, false, Picture::Shown);
        int64_t now = 100000;
        auto run = [&] {
            for (int i = 0; i < 400; i++) {
                now += 5;
                r.poll();
                feed.poll(now);
                r.poll();
            }
        };
        run();
        const bool before = r.layer_op().find("\"fresh_ms\"") != std::string::npos;
        r.fresh = up;
        r.hang_up();
        run();
        const std::string op = r.layer_op();
        const bool after = op.find("\"fresh_ms\"") != std::string::npos;
        if (up)
            ok("fresh_ms: an older cluster-render upgraded under the feed: the layer with fresh_ms after the reconnect",
               !before && after);
        else
            ok("fresh_ms: cluster-render downgraded under the feed: the layer without fresh_ms after the reconnect",
               before && !op.empty() && !after);
    }
}

/* cluster-render's HUD found to be the F Series one: the HUD feed's
 * connection closed, its next hello with hud:480x240 instead of 800x480:
 * the layer made again inside 480x240; a hello with the same size again
 * leaves it as it is. On 480x240 the map has room to move. */
static void renderer_hud_resized()
{
    OldRenderer r;
    r.targets = "map:1088x480,panel:1920x720,hud:800x480";
    FeedConfig fc;
    fc.socket = r.path;
    fc.target = "hud";
    MapFeed feed(fc);
    feed.set_stream(true, false, Picture::Shown);
    int64_t now = 100000;
    auto run = [&] {
        for (int i = 0; i < 400; i++) {
            now += 5;
            r.poll();
            feed.poll(now);
            r.poll();
        }
    };
    /* the layer op's rect: x + w and y + h */
    auto extent = [](const std::string &op, unsigned *right, unsigned *bottom) {
        cr::Json j;
        if (op.empty() || !cr::parse_json(op, &j))
            return false;
        *right = (unsigned)(std::strtoul(j["x"].c_str(), nullptr, 10) + std::strtoul(j["w"].c_str(), nullptr, 10));
        *bottom = (unsigned)(std::strtoul(j["y"].c_str(), nullptr, 10) + std::strtoul(j["h"].c_str(), nullptr, 10));
        return true;
    };
    run();
    unsigned right = 0, bottom = 0;
    const bool first = extent(r.layer_op(), &right, &bottom);
    ok("HUD resized: the layer first made for 800x480, the kit's fitted box (452x200 at 173,140)",
       first && right == 625 && bottom == 340);
    r.targets = "map:1088x480,panel:1920x720,hud:480x240";
    r.hang_up();
    run();
    const bool second = extent(r.layer_op(), &right, &bottom);
    ok("HUD resized: after the reconnect made again inside 480x240", second && right <= 480 && bottom <= 240);
    ok("HUD resized: 480x240's default box 57 % wide, centred with room around it (273x120 at 103,60, shown "
       "272x120)",
       second && right == 375 && bottom == 180);
    feed.set_hud_offset(-30, 20);
    ok("HUD resized: the map moves on 480x240", feed.hud_offset_x() == -30 && feed.hud_offset_y() == 20);
    feed.set_hud_offset(-800, 800);
    ok("HUD resized: held inside 480x240 (103 left, 60 down at most)",
       feed.hud_offset_x() == -103 && feed.hud_offset_y() == 60);
    feed.set_hud_offset(0, 0);
    const size_t layers = std::count_if(r.ops.begin(), r.ops.end(), [](const std::string &o) {
        return o.find("\"layer\"") != std::string::npos && o.find("\"kind\"") != std::string::npos;
    });
    r.hang_up();
    run();
    const size_t again = std::count_if(r.ops.begin(), r.ops.end(), [](const std::string &o) {
        return o.find("\"layer\"") != std::string::npos && o.find("\"kind\"") != std::string::npos;
    });
    ok("HUD resized: the same size in the next hello: the layer sent once, as it was",
       again == 1 && extent(r.layer_op(), &right, &bottom) && right <= 480 && bottom <= 240 && layers >= 1);
    r.targets = "map:1088x480,panel:1920x720,hud:800x480";
    r.hang_up();
    run();
    ok("HUD resized back to 800x480: the kit's fitted box as before (452x200 at 173,140)",
       extent(r.layer_op(), &right, &bottom) && right == 625 && bottom == 340);
    r.targets = "map:1088x480,panel:1920x720,hud:353x203";
    r.hang_up();
    run();
    ok("HUD of another size (353x203): the kit's fitted box, the whole width (352x156 at 0,23)",
       extent(r.layer_op(), &right, &bottom) && right == 352 && bottom == 179);

    /* the widest size by the HUD's: the whole width on the F Series HUD, 85 % on the others */
    const auto layers_now = [&] {
        return std::count_if(r.ops.begin(), r.ops.end(), [](const std::string &o) {
            return o.find("\"layer\"") != std::string::npos && o.find("\"kind\"") != std::string::npos;
        });
    };
    feed.set_hud_width(100);
    run();
    ok("100 % asked on 353x203: held to 85 % (300x132 at 26,35), reported so",
       extent(r.layer_op(), &right, &bottom) && right == 326 && bottom == 167 &&
           feed.status("decode").hud_width_pct == 85 && feed.status("decode").hud_max_pct == 85);
    ok("100 % asked on 353x203: the status says 100 % as asked", feed.status("decode").hud_width_asked == 100);
    r.targets = "map:1088x480,panel:1920x720,hud:480x240";
    r.hang_up();
    run();
    ok("100 % on 480x240: the whole width (480x212 at 0,14), reported as asked",
       extent(r.layer_op(), &right, &bottom) && right == 480 && bottom == 226 &&
           feed.status("decode").hud_width_pct == 100 && feed.status("decode").hud_max_pct == 100);
    feed.set_hud_offset(800, 800);
    ok("100 % on 480x240: no room sideways, 14 px down at most", feed.hud_offset_x() == 0 && feed.hud_offset_y() == 14);
    feed.set_hud_offset(36, 0);
    ok("100 % on 480x240: a map moved 36 px right stays where the whole width puts it", feed.hud_offset_x() == 0 &&
       feed.status("decode").hud_offset_x == 0);
    ok("100 % on 480x240: the status says the 36 px as asked", feed.status("decode").hud_x_asked == 36 &&
       feed.status("decode").hud_y_asked == 0);
    feed.set_hud_width(85);
    run();
    ok("85 % on 480x240 again: 408x180, the 36 px asked kept for it (at 72,30)",
       feed.hud_offset_x() == 36 && extent(r.layer_op(), &right, &bottom) && right == 480 && bottom == 210 &&
           feed.status("decode").hud_width_pct == 85 && feed.status("decode").hud_max_pct == 100);
    feed.set_hud_offset(0, 0);
    feed.set_hud_width(90);
    run();
    ok("90 % on 480x240: 432x188 at 24,25", extent(r.layer_op(), &right, &bottom) && right == 456 && bottom == 213);
    r.targets = "map:1088x480,panel:1920x720,hud:800x480";
    r.hang_up();
    run();
    ok("90 % asked on 800x480: held to 85 % (680x300 at 60,90), reported so",
       extent(r.layer_op(), &right, &bottom) && right == 740 && bottom == 390 &&
           feed.status("decode").hud_width_pct == 85 && feed.status("decode").hud_max_pct == 85);
    const auto before = layers_now();
    feed.set_hud_width(100);
    run();
    ok("100 % on 800x480: held to the same 85 %, the layer kept", layers_now() == before &&
       feed.status("decode").hud_width_pct == 85);
    feed.set_hud_width(85);
    run();
    feed.set_hud_width(95);
    run();
    ok("85 % and 95 % on 800x480: the same map, the layer kept", layers_now() == before);
    feed.set_hud_width(100);   /* kept as asked, though the map stays */
    run();
    r.targets = "map:1088x480,panel:1920x720,hud:480x240";
    r.hang_up();
    run();
    ok("480x240 again: the 100 % asked on 800x480 now the whole width", extent(r.layer_op(), &right, &bottom) && right == 480 && bottom == 226);
    feed.set_hud_width(0);

    /* no renderer yet: the HUD's size, and so its widest, not known; the size as asked */
    FeedConfig lone_fc = fc;
    lone_fc.socket = r.path + ".none";
    lone_fc.hud_width_pct = 100;
    MapFeed lone(lone_fc);
    lone.poll(now);
    ok("no renderer: the widest not known (no hud_max_pct), the size reported as asked (100 %)",
       lone.status("decode").hud_max_pct == 0 && lone.status("decode").hud_width_pct == 100);
}

/* An exclusive alert of another app over a target: every layer under it
 * suspended, still written by the renderer. */
static uint32_t alert_over(cr::Client *c, const char *target)
{
    cr::LayerOptions lo;
    lo.target = target;
    lo.klass = "alert";
    lo.exclusive = true;
    lo.w = lo.h = 64;
    cr::ImageOptions io;
    io.w = io.h = 64;
    const uint32_t a = c->image(lo, io);
    const std::vector<uint8_t> px(64 * 64 * 4, 255);
    c->pixels(a, {}, px.data(), px.size());
    return a;
}

/* Unseen (map_feed.h): the stock map taking the slot, the map parked behind
 * it (no take-over), is not seen; its frames reach the renderer at most once
 * a second, enough that it never stalls, the app told the stock map holds
 * the slot; the stock map gone, the map seen again draws the newest picture
 * first, at once, and takes every frame again. Under another app's
 * exclusive alert, which the renderer keeps writing it under, it is seen.
 * Hidden by a scene host: unseen too (hosting above). MapFeeds: unseen only
 * while every feed that takes frames is: the cluster's parked with the
 * HUD's shown is seen; the HUD giving way to BMW's lists as well, unseen;
 * the cluster's alone, unseen; each feed, unseen, scales and sends at most
 * once a second while the other takes its frames at its rate. */
static void unseen_map()
{
    const uint64_t kStock = 0x01000101;
    const std::vector<uint8_t> f1 = atlas(21), f2 = atlas(22);
    Rig r(false, 6000);
    r.sc.targets[0].take_over_stock = false;
    r.start();
    r.pump(1500, &f1);
    ok("unseen: shown, seen", r.st().state == "showing" && !r.feed->unseen());
    cr::Client app("alerting", r.path);
    r.other = &app;
    const uint32_t a = alert_over(&app, "map");
    r.pump(1000, &f1);
    const unsigned long long under = r.received();
    r.pump(2000, &f1);
    ok("under another app's exclusive alert, still written: seen, every frame reaches the renderer",
       r.st().reason == "under an alert on the cluster" && !r.feed->unseen() && r.received() - under >= 28);
    app.drop(a);
    r.pump(1000, &f1);
    r.other = nullptr;

    r.port.steal(r.sc.targets[0], kStock);
    r.pump(1000, &f1);
    ok("unseen: parked behind the stock map, not seen, the app told why",
       r.feed->unseen() && r.st().state == "starting" && r.st().reason == "the stock map holds the slot");
    const unsigned long long before = r.received();
    r.pump(8000, &f1);   /* 123 frames, at a frame each 65 ms */
    const unsigned long long sent = r.received() - before;
    ok("unseen: no frame, a repeat a second reaches the renderer", sent >= 4 && sent <= 9);
    ok("unseen: past stall_ms, still fed: parked, not stalled",
       r.feed->unseen() && r.st().reason == "the stock map holds the slot");
    r.port.stock_unmap(0x100, kStock);
    for (int step = 0; step < 400 && r.st().state != "showing"; step++)
        r.pump(5);
    r.pump(500, &f1);

    /* The first write when it is seen again: a frame sent as the slot is
     * taken (before the feed knows) is never written, nor the pictures held
     * meanwhile; the newest is, at once. */
    const std::vector<uint8_t> f_pend = atlas(23), f_mid = atlas(24), f_new = atlas(25);
    r.port.steal(r.sc.targets[0], kStock);
    r.spare.assign(f_pend.begin(), f_pend.end());
    r.feed->offer(&r.spare, (uint64_t)r.now, r.now);
    r.pump(1000, &f_mid);
    r.spare.assign(f_new.begin(), f_new.end());
    r.feed->offer(&r.spare, (uint64_t)r.now, r.now);
    bool stale = false;
    const auto drawn = [&r](const std::vector<uint8_t> &f) {
        bool w = false;
        r.drawing("map", f, &w);
        return w;
    };
    ok("unseen: the frames sent and held while parked never written",
       r.feed->unseen() && !drawn(f_pend) && !drawn(f_mid));
    r.port.stock_unmap(0x100, kStock);
    int steps = 0;
    for (; steps < 400 && r.st().state != "showing"; steps++) {
        r.pump(5);
        stale = stale || drawn(f_pend) || drawn(f_mid);
    }
    bool fresh = false;
    for (int step = 0; step < 20 && !fresh; step++) {
        r.pump(5);
        stale = stale || drawn(f_pend) || drawn(f_mid);
        fresh = drawn(f_new);
    }
    ok("seen again: the first picture written is the newest, within 100 ms, never an older one",
       steps < 400 && fresh && !stale && !r.feed->unseen());
    /* Seen again with the producer's picture on its way that never comes:
     * the picture at hand after kAwaitMs. */
    const std::vector<uint8_t> f_hand = atlas(26);
    r.port.steal(r.sc.targets[0], kStock);
    r.pump(1000, &f1);
    r.spare.assign(f_hand.begin(), f_hand.end());
    r.feed->offer(&r.spare, (uint64_t)r.now, r.now);
    r.feed->set_picture_coming(true);
    r.port.stock_unmap(0x100, kStock);
    for (int step = 0; step < 400 && r.st().state != "showing"; step++)
        r.pump(5);
    r.pump(100);
    const bool held_back = !drawn(f_hand);
    r.pump(200);
    r.feed->set_picture_coming(false);
    ok("seen again, the producer's picture on its way never comes: the picture at hand after kAwaitMs",
       held_back && drawn(f_hand));
    const unsigned long long again = r.received();
    r.pump(2000, &f1);
    ok("seen again: every frame reaches the renderer", r.received() - again >= 28 && r.st().state == "showing");

    /* The smallest stall_ms (idle_ms 1000): parked for 5 s (asking for the
     * slot again now and then), kept by repeats, never stalled. */
    {
        Rig q(false, 1000);
        q.sc.targets[0].take_over_stock = false;
        q.start();
        q.pump(1500, &f1);
        q.port.steal(q.sc.targets[0], kStock);
        q.pump(500, &f1);
        bool kept = true;
        int unseen_steps = 0, repeated = 0;
        for (int step = 0; step < 50; step++) {
            const bool was = q.feed->unseen();
            const unsigned long long n = q.received();
            q.pump(100, &f1);
            kept = kept && q.st().state == "starting";
            if (was && q.feed->unseen()) {
                unseen_steps++;
                repeated += q.received() != n;
            }
        }
        ok("unseen, stall_ms 1000: parked 5 s, never stalled, unseen most of it, a repeat every quarter of stall_ms",
           kept && unseen_steps >= 30 && repeated * 100 >= unseen_steps * 30);
    }

    /* MapFeeds, the cluster's and the HUD's */
    Rig b(false, 6000, false, true, true);
    b.feed.reset();
    b.sc.targets[0].take_over_stock = false;
    b.start();
    FeedConfig fc;
    fc.socket = b.path;
    fc.video.level_bits = 0;
    MapFeeds feeds(fc, true, true, 10);
    feeds.set_stream(true, false, Picture::Shown);
    std::vector<uint8_t> spare;
    unsigned seq = 0;
    const auto pump = [&](int64_t ms) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (t % 65 == 0) {
                spare.assign(f1.begin(), f1.end());
                spare[(seq++) % 1088] ^= 0x80;   /* a moving map: each frame another picture */
                feeds.offer(&spare, (uint64_t)b.now, b.now);
            }
            for (int round = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = (feeds.cluster() && feeds.cluster()->wants_write()) ||
                                     (feeds.hud_feed() && feeds.hud_feed()->wants_write());
                const bool busy = scaling(feeds, b.now);
                if (busy)
                    usleep(1000);
                feeds.poll(b.now);
                if (round > 0 && n <= 0 && !pending && !busy)
                    break;
            }
        }
    };
    const auto frames_on = [&](const char *target) {
        unsigned long long sum = 0;
        for (const crs::Layer *l : b.svc->compositor().layers()) {
            if (b.svc->slots().targets()[l->target()].name != target || std::string(l->kind()) != "video")
                continue;
            unsigned long long n[4] = {};
            std::sscanf(l->stats().c_str(), "%llu sent, %llu unchanged, %llu within threshold, %llu superseded",
                        &n[0], &n[1], &n[2], &n[3]);
            sum += n[0] + n[1] + n[2] + n[3];
        }
        return sum;
    };
    pump(2000);
    ok("MapFeeds: both shown, seen", !feeds.unseen() && feeds.status("d").state == "showing" &&
                                         feeds.status("d").hud_state == "showing");
    b.port.steal(b.sc.targets[0], kStock);
    pump(1000);
    unsigned long long m0 = frames_on("map"), h0 = frames_on("hud");
    pump(4000);
    const unsigned long long map_sent = frames_on("map") - m0, hud_sent = frames_on("hud") - h0;
    ok("MapFeeds: the cluster's parked, the HUD's shown: seen",
       !feeds.unseen() && feeds.cluster()->unseen() && !feeds.hud_feed()->unseen());
    ok("MapFeeds: the unseen cluster's a repeat a second, the HUD's frames at hud_fps",
       map_sent >= 2 && map_sent <= 6 && hud_sent >= 30);
    b.port.stock_map(0x322, 0x01000322);   /* BMW's list on the HUD: it gives way */
    pump(1000);
    m0 = frames_on("map");
    h0 = frames_on("hud");
    pump(4000);
    ok("MapFeeds: the HUD giving way to BMW's list too: unseen", feeds.unseen() && feeds.hud_feed()->unseen());
    const unsigned long long hud_unseen = frames_on("hud") - h0;
    ok("MapFeeds: the unseen HUD scales nothing, a repeat a second", hud_unseen >= 2 && hud_unseen <= 6);
    feeds.set_hud_width(60);   /* a new layer at the new size, its target's state unchanged */
    pump(1000);
    h0 = frames_on("hud");
    pump(3000);
    ok("MapFeeds: the HUD resized while giving way: its new layer unseen, once a second",
       feeds.hud_feed()->unseen() && frames_on("hud") - h0 >= 2 && frames_on("hud") - h0 <= 5);
    b.port.stock_unmap(0x322, 0x01000322);
    pump(3000);
    ok("MapFeeds: the list gone, the HUD back: seen", !feeds.unseen() && !feeds.hud_feed()->unseen() &&
                                                       feeds.status("d").hud_state == "showing");
    feeds.set_hud(false);
    pump(500);
    ok("MapFeeds: the cluster's alone, parked: unseen", feeds.unseen());
    b.port.stock_unmap(0x100, kStock);
    pump(1000);
    ok("MapFeeds: the stock map gone: seen, showing", !feeds.unseen() && feeds.status("d").state == "showing");
    feeds.set_cluster(false);
    ok("MapFeeds: neither: not unseen (no pictures at all)", !feeds.unseen() && !feeds.wants_frames());
}

/* A phone's picture, dark (luma 16..115), and a copy of the centre screen,
 * bright (luma 200..239), both with a grey chroma (128): anything scaled
 * from either is told apart by its brightness. */
static std::vector<uint8_t> phone_atlas(int seed)
{
    std::vector<uint8_t> f(1088 * 720, 128);
    for (size_t i = 0; i < 1088 * 480; i++)
        f[i] = (uint8_t)(16 + (i / 7 + (size_t)seed * 13) % 100);
    return f;
}

static std::vector<uint8_t> copy_atlas(int seed)
{
    std::vector<uint8_t> f(1088 * 720, 128);
    for (size_t i = 0; i < 1088 * 480; i++)
        f[i] = (uint8_t)(200 + (i / 9 + (size_t)seed * 7) % 40);
    return f;
}

/* Whether an atlas has any of the copy's luma (190 or more), every 13th
 * byte looked at: the copy's pictures are bright all over, the chroma and
 * the phone's never are. */
static bool bright(const std::vector<uint8_t> &px)
{
    for (size_t i = 0; i < px.size(); i += 13)
        if (px[i] >= 190)
            return true;
    return false;
}

/* The w x h part at x, y of a 1088x480 atlas scaled to dw x dh, exact, as
 * a hosted feed's worker makes it. */
static std::vector<uint8_t> scaled_part(const std::vector<uint8_t> &f, uint32_t dw, uint32_t dh, uint32_t x, uint32_t y,
                                        uint32_t w, uint32_t h)
{
    AtlasScaler s;
    std::vector<uint8_t> out;
    if (s.configure(1088, 480, dw, dh, 0, x, y, w, h))
        s.scale(f.data(), &out);
    return out;
}

/* Each exact atlas the target's scene draws (its visible quads' images). */
template <class Fn> static void each_drawn(crs::FakeGpu &gpu, const char *target, Fn fn)
{
    crs::FakeGraph *g = gpu.graph(target);
    if (!g || g->drawn().empty())
        return;
    for (const auto &q : g->shown.quads) {
        auto t = q.second.textures.find("u_image");
        if (!q.second.visible || t == q.second.textures.end())
            continue;
        auto b = g->shown.buffers.find(t->second);
        if (b != g->shown.buffers.end() && b->second.f == crs::TexFormat::R8)
            fn(b->second.px);
    }
}

static bool draws(crs::FakeGpu &gpu, const char *target, const std::vector<uint8_t> &px)
{
    bool with = false;
    each_drawn(gpu, target, [&](const std::vector<uint8_t> &d) { with = with || (!px.empty() && d == px); });
    return with;
}

static bool draws_bright(crs::FakeGpu &gpu, const char *target)
{
    bool any = false;
    each_drawn(gpu, target, [&](const std::vector<uint8_t> &d) { any = any || bright(d); });
    return any;
}

/* The video layer on the target, if the renderer has one. */
static const crs::Layer *video_on(Rig &r, const char *target)
{
    for (const crs::Layer *l : r.svc->compositor().layers())
        if (r.svc->slots().targets()[l->target()].name == target && std::string(l->kind()) == "video")
            return l;
    return nullptr;
}

/* The frames the renderer counted for the video layer on the target. */
static unsigned long long frames_on(Rig &r, const char *target)
{
    unsigned long long n[4] = {};
    if (const crs::Layer *l = video_on(r, target))
        std::sscanf(l->stats().c_str(), "%llu sent, %llu unchanged, %llu within threshold, %llu superseded", &n[0],
                    &n[1], &n[2], &n[3]);
    return n[0] + n[1] + n[2] + n[3];
}

/* A Track-like window of a theme on the panel (Cat Clusters: 678x288 at
 * 706,186), hosting the map slot's part under it 1:1 (290,66). */
static cr::Host track_host()
{
    cr::Host h;
    h.target = "map";
    h.x = 706; h.y = 186; h.w = 678; h.h = 288;
    h.src_x = 290; h.src_y = 66; h.src_w = 678; h.src_h = 288;
    return h;
}

/* The map slot's part under the Track-like window, and the whole frame in
 * it: both 676x288 (the window's 678 to a multiple of 4). */
static std::vector<uint8_t> track_part(const std::vector<uint8_t> &f)
{
    return scaled_part(f, 676, 288, 290, 66, 678, 288);
}

static std::vector<uint8_t> track_whole(const std::vector<uint8_t> &f)
{
    return scaled_part(f, 676, 288, 0, 0, 1088, 480);
}

/* MapFeed::set_whole_in_host (the centre screen's copy) in a Track-like
 * host: the whole frame scaled into the same layer (no new one, the
 * newest picture scaled again for it), back to the slot's part 1:1, again
 * the same layer; in a host larger than the frame, a layer of the frame's
 * own size; with no host to take it, no layer anywhere, nothing on the
 * map's own slot, until the part comes back. */
static void whole_in_host()
{
    char tmpl[] = "/tmp/woc-whole-XXXXXX";
    const std::string root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
    const std::string file = root + "/design.scene";
    std::ofstream(file) << "scene 0x010004f8\nnode plate -\npass main\n";
    chmod(file.c_str(), 0644);
    const std::vector<uint8_t> f = phone_atlas(1), f2 = copy_atlas(2), f3 = phone_atlas(3);
    Rig r;
    r.sc.targets[1].scene_files = true;
    r.sc.scene_files.root = root;
    r.sc.scene_files.owner = getuid();
    r.start();
    r.pump(1500, &f);
    cr::Client design("design", r.path);
    r.other = &design;
    cr::SceneOptions so;
    so.target = "panel";
    so.file = file;
    so.sha256 = {crs::sha256_file(file)};
    so.layers = true;
    const uint32_t sc = design.scene(so);
    r.pump(500, &f);
    const cr::Host h = track_host();
    design.host(sc, h);
    r.pump(2500, &f);
    const crs::Layer *l = r.map_layer();
    const uint32_t ref = l ? l->id() : 0;
    const auto in_window = [&](const crs::Layer *x) {
        return x && x->params.rect.x == 706 && x->params.rect.y == 186 && x->params.rect.w == 678 &&
               x->params.rect.h == 288 && map_video(r) && map_video(r)->w == 676 && map_video(r)->h == 288;
    };
    ok("whole in a host: in the Track-like window (678x288), the map slot's 290,66 part 1:1, as 676x288",
       r.st().hosted && in_window(l) && draws(r.gpu, "panel", track_part(f)) && !r.feed->whole_in_host());

    r.feed->set_whole_in_host(true);
    r.pump(500);
    l = r.map_layer();
    ok("whole in a host: the newest picture whole in the window at once, on the same layer, its rect and size kept",
       l && l->id() == ref && in_window(l) && draws(r.gpu, "panel", track_whole(f)) && r.feed->whole_in_host() &&
           r.st().state == "showing" && r.st().hosted && !r.feed->part().set());
    r.pump(1500, &f2);
    l = r.map_layer();
    ok("whole in a host: the next frames whole, the same layer",
       l && l->id() == ref && draws(r.gpu, "panel", track_whole(f2)) && r.st().state == "showing");
    r.feed->set_whole_in_host(false);
    r.pump(500);
    l = r.map_layer();
    ok("back to the host's part: the same layer, the newest picture's 290,66 part 1:1 again",
       l && l->id() == ref && in_window(l) && draws(r.gpu, "panel", track_part(f2)));
    r.pump(1500, &f3);
    ok("back to the host's part: the next frames' part", draws(r.gpu, "panel", track_part(f3)) &&
                                                             r.map_layer() && r.map_layer()->id() == ref);

    /* a window twice Track's (1356x576): the part as before, the whole
     * frame at its own size, 1088x480, so a layer of another size */
    cr::Host big = h;
    big.x = 282; big.y = 72; big.w = 1356; big.h = 576;
    design.host(sc, big);
    r.pump(1500, &f3);
    l = r.map_layer();
    const uint32_t big_ref = l ? l->id() : 0;
    ok("a larger host (1356x576): the part as 676x288",
       l && map_video(r) && map_video(r)->w == 676 && map_video(r)->h == 288 && l->params.rect.w == 1356);
    r.feed->set_whole_in_host(true);
    r.pump(500);
    l = r.map_layer();
    const uint32_t whole_ref = l ? l->id() : 0;
    ok("whole in a larger host: a new layer, the whole frame at its own 1088x480 over the host's rect",
       l && l->id() != big_ref && map_video(r) && map_video(r)->w == 1088 && map_video(r)->h == 480 &&
           l->params.rect.x == 282 && l->params.rect.y == 72 && l->params.rect.w == 1356 && l->params.rect.h == 576 &&
           draws(r.gpu, "panel", scaled_part(f3, 1088, 480, 0, 0, 1088, 480)));
    r.feed->set_whole_in_host(false);
    r.pump(500);
    ok("back to the part in the larger host: a new layer again, 676x288",
       r.map_layer() && r.map_layer()->id() != whole_ref && map_video(r) && map_video(r)->w == 676 &&
           draws(r.gpu, "panel", track_part(f3)));

    /* windows of another shape than the frame's: the whole frame at its
     * own shape, centred, not stretched (m's 776x288, 19 % wider; mview's
     * 600x500, half as wide); the part as before */
    cr::Host wide = h;
    wide.x = 572; wide.w = 776;
    design.host(sc, wide);
    r.pump(1500, &f3);
    r.feed->set_whole_in_host(true);
    r.pump(500, &f3);
    l = r.map_layer();
    ok("whole in a wider window (776x288): the frame at its own shape, 652x288 centred at 634,186, not stretched",
       l && l->params.rect.x == 634 && l->params.rect.y == 186 && l->params.rect.w == 652 && l->params.rect.h == 288 &&
           map_video(r) && map_video(r)->w == 652 && map_video(r)->h == 288 &&
           draws(r.gpu, "panel", scaled_part(f3, 652, 288, 0, 0, 1088, 480)));
    cr::Host tall = h;
    tall.x = 660; tall.y = 110; tall.w = 600; tall.h = 500;
    design.host(sc, tall);
    r.pump(1500, &f3);
    l = r.map_layer();
    ok("whole in a taller window (600x500): 600x264 centred at 660,228",
       l && l->params.rect.x == 660 && l->params.rect.y == 228 && l->params.rect.w == 600 && l->params.rect.h == 264 &&
           map_video(r) && map_video(r)->w == 600 && map_video(r)->h == 264 &&
           draws(r.gpu, "panel", scaled_part(f3, 600, 264, 0, 0, 1088, 480)));
    const auto same = [](const MapRect &a, const MapRect &b) {
        return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
    };
    double off = 0;
    ok("whole_place: Track's window (3.9 % wider) and gt3's (2 %) filled, stretched",
       same(whole_place(MapRect{706, 186, 678, 288}, 1088, 480, &off), MapRect{706, 186, 678, 288}) && off > 3.8 &&
           off < 3.9 && same(whole_place(MapRect{430, 131, 1060, 458}, 1088, 480), MapRect{430, 131, 1060, 458}));
    r.feed->set_whole_in_host(false);
    r.pump(500, &f3);

    /* whole, and the host goes: no layer anywhere, the map's own slot
     * never shows the whole frame */
    design.host(sc, h);
    r.pump(1500, &f3);
    r.feed->set_whole_in_host(true);
    r.pump(500, &f2);
    const auto videos = [&r]() {
        int n = 0;
        for (const crs::Layer *x : r.svc->compositor().layers())
            n += std::string(x->kind()) == "video";
        return n;
    };
    design.drop(sc);
    bool on_map = false;
    for (int step = 0; step < 300; step++) {
        r.pump(5, &f2);
        on_map = on_map || draws_bright(r.gpu, "map");
    }
    ok("whole, the host gone: no layer anywhere, nothing on the map's own slot, unseen",
       videos() == 0 && !on_map && !r.st().hosted && r.feed->unseen() && r.st().state == "idle");
    r.feed->set_whole_in_host(false);
    r.pump(1500, &f3);
    ok("the host's part again with no host: the map on its own slot with the next frames",
       r.st().state == "showing" && r.st().target == "map" && draws(r.gpu, "map", f3) && !r.feed->unseen());
    r.other = nullptr;
    const int removed = std::system(("rm -rf " + root).c_str());
    (void)removed;
}

/* MapFeeds with two sources (the phone's map and the centre screen's copy)
 * in a Track-like host, the producers as the service runs them (a frame
 * the same as the last a repeat): the copy's frames aside while the
 * cluster shows the phone's; switched, the copy's whole in the window at
 * once on the same layer, the phone's on the HUD only (at kUnseenFps
 * without it), its frames and repeats never on the cluster; back, the
 * phone's picture put aside first, with only its repeats after it; with
 * none, the layer hidden until its first frame; the HUD never given the
 * copy (an id with kMirrorIdBit, or a bright picture), as it is turned on
 * and off, the cluster too, and a HUD made just before the switch; the
 * host gone, the phone's at once; no part for the decoder, no turn card,
 * the status's and the report's source. */
static void cluster_sources()
{
    char tmpl[] = "/tmp/woc-sources-XXXXXX";
    const std::string root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
    const std::string file = root + "/design.scene";
    std::ofstream(file) << "scene 0x010004f8\nnode plate -\npass main\n";
    chmod(file.c_str(), 0644);
    const std::vector<uint8_t> p1 = phone_atlas(1), p2 = phone_atlas(2), p3 = phone_atlas(3), p4 = phone_atlas(4);
    const std::vector<uint8_t> c1 = copy_atlas(1), c2 = copy_atlas(2), c3 = copy_atlas(3), c5 = copy_atlas(5);
    Rig b(false, 6000, false, true, true);
    b.feed.reset();
    b.sc.targets[1].scene_files = true;
    b.sc.scene_files.root = root;
    b.sc.scene_files.owner = getuid();
    b.start();
    FeedConfig fc;
    fc.socket = b.path;
    fc.video.level_bits = 0;
    std::unique_ptr<MapFeeds> feeds(new MapFeeds(fc, true, false, 10));
    feeds->set_stream(true, false, Picture::Shown);
    feeds->set_stream(Source::Mirror, true, false, Picture::Shown);
    cr::Client design("design", b.path);
    std::vector<uint8_t> pspare, cspare, poffered, coffered;
    bool hud_clean = true, map_clean = true, watch_map = false;
    /* the phone's frames every 65 ms, the copy's every 100 ms, the same ids
     * for both (each producer's own count); vary: each frame another
     * picture, a pixel changed (a moving map) */
    const auto pump = [&](int64_t ms, const std::vector<uint8_t> *phone, const std::vector<uint8_t> *copy,
                          bool vary = false) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (feeds && phone && t % 65 == 0) {
                pspare.assign(phone->begin(), phone->end());
                if (vary)
                    pspare[(size_t)(b.now / 5) % (1088 * 480)] ^= 0x20;
                if (pspare == poffered) {
                    feeds->repeat((uint64_t)b.now, b.now);
                } else {
                    poffered = pspare;
                    feeds->offer(&pspare, (uint64_t)b.now, b.now);
                }
            }
            if (feeds && copy && t % 100 == 0) {
                cspare.assign(copy->begin(), copy->end());
                if (vary)
                    cspare[(size_t)(b.now / 5) % (1088 * 480)] ^= 0x04;
                if (cspare == coffered) {
                    feeds->repeat(Source::Mirror, (uint64_t)b.now, b.now);
                } else {
                    coffered = cspare;
                    feeds->offer(Source::Mirror, &cspare, (uint64_t)b.now, b.now);
                }
            }
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = (feeds && feeds->cluster() && feeds->cluster()->wants_write()) ||
                                     (feeds && feeds->hud_feed() && feeds->hud_feed()->wants_write()) ||
                                     design.wants_write();
                const bool wait = feeds && scaling(*feeds, b.now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                if (feeds)
                    feeds->poll(b.now);
                design.poll(b.now);
                if (round > 0 && n <= 0 && !pending && !wait)
                    break;
            }
            if (feeds && feeds->hud_feed() && (feeds->hud_feed()->id_bits() & kMirrorIdBit))
                hud_clean = false;
            if (draws_bright(b.gpu, "hud"))
                hud_clean = false;
            if (watch_map && draws_bright(b.gpu, "map"))
                map_clean = false;
        }
    };
    const auto st = [&]() { return feeds->status("decode", "Stream lost"); };
    const auto window_bright = [&]() { return draws_bright(b.gpu, "panel"); };
    /* the HUD shows a picture, of the phone's */
    const auto hud_phone = [&]() {
        bool any = false, lit = false;
        each_drawn(b.gpu, "hud", [&](const std::vector<uint8_t> &d) {
            any = true;
            lit = lit || bright(d);
        });
        return any && !lit && feeds->hud_feed() && feeds->status("d").hud_state == "showing";
    };
    /* what the HUD makes of the phone's picture, as its first (AtlasScaler) */
    const auto hud_first = [](const std::vector<uint8_t> &f) {
        AtlasScaler s;
        std::vector<uint8_t> out;
        s.configure(1088, 480, 452, 200, 2);
        s.set_corner_radius(200 / 12);
        s.set_black_background(true);
        s.scale(f.data(), &out);
        return out;
    };

    /* ---- the phone's on the cluster, in the window ---- */
    pump(1000, &p1, nullptr);
    cr::SceneOptions so;
    so.target = "panel";
    so.file = file;
    so.sha256 = {crs::sha256_file(file)};
    so.layers = true;
    const uint32_t sc = design.scene(so);
    pump(500, &p1, nullptr);
    const cr::Host h = track_host();
    design.host(sc, h);
    pump(2500, &p1, nullptr);
    const crs::Layer *win = video_on(b, "panel");
    const uint32_t win_id = win ? win->id() : 0;
    ok("sources: the phone's map on the cluster, in the Track-like window its 290,66 part; the status's source phone",
       feeds->cluster_source() == Source::Phone && feeds->cluster_hosted_shown() && st().hosted &&
           st().source == "phone" && st().state == "showing" && draws(b.gpu, "panel", track_part(p1)) &&
           feeds->card_has_map() && st().reason == "Stream lost");

    /* ---- the copy's frames while the cluster shows the phone's ---- */
    pump(1500, &p1, &c1);
    ok("the copy's frames while the cluster shows the phone's: put aside, the window still the phone's, no copy's id "
       "on the cluster",
       draws(b.gpu, "panel", track_part(p1)) && !window_bright() && !(feeds->cluster()->id_bits() & kMirrorIdBit) &&
           feeds->report().find("source: phone; aside for a switch: mirror\n") != std::string::npos);
    ok("the copy's pictures wanted by the cluster's feed, seen as the window is; the phone's seen",
       feeds->wants_frames(Source::Mirror) && !feeds->unseen(Source::Mirror) && !feeds->unseen() &&
           !feeds->unseen(Source::Phone));

    /* ---- the copy on the cluster ---- */
    ok("set_cluster_source(Mirror) while hosted: taken", feeds->set_cluster_source(Source::Mirror, b.now));
    pump(300, &p1, &c1);   /* only repeats of either */
    win = video_on(b, "panel");
    ok("phone -> copy: the copy's picture put aside, whole in the window at once, on the same layer, though only "
       "repeats came after it",
       draws(b.gpu, "panel", track_whole(c1)) && win && win->id() == win_id && win->params.rect.w == 678 &&
           win->params.rect.h == 288);
    ok("the copy on the cluster: the status's source mirror, still showing, hosted, without the phone's stream's "
       "reason; no turn card, no part; the report says so",
       st().source == "mirror" && st().state == "showing" && st().hosted && st().reason.empty() &&
           !feeds->card_has_map() && !feeds->part().set() &&
           feeds->report().find("source: mirror; aside for a switch: phone\n") != std::string::npos &&
           feeds->cluster_source() == Source::Mirror);
    ok("the copy's ids carry kMirrorIdBit on the cluster's feed", (feeds->cluster()->id_bits() & kMirrorIdBit) != 0);
    ok("the phone's pictures still wanted but unseen without the HUD (kUnseenFps, for its standby); the copy's seen",
       feeds->wants_frames() && feeds->unseen() && feeds->unseen(Source::Phone) && !feeds->unseen(Source::Mirror));
    pump(2000, &p2, &c5, true);
    ok("both moving: the copy's frames in the window, the phone's aside", window_bright() && st().state == "showing");
    pump(500, &p2, &c2);
    unsigned long long w0 = frames_on(b, "panel");
    pump(3000, &p3, &c2);   /* the phone's new picture, then its repeats; the copy's repeats */
    unsigned long long sent = frames_on(b, "panel") - w0;
    char name[240];
    std::snprintf(name, sizeof name,
                  "the phone's frames and repeats never reach the cluster while it shows the copy: only the copy's, "
                  "10 a second (%llu in 3 s)",
                  sent);
    ok(name, sent >= 25 && sent <= 35 && draws(b.gpu, "panel", track_whole(c2)));

    /* ---- the HUD while the copy is on the cluster ---- */
    feeds->set_hud(true);
    pump(2000, &p3, &c2);
    ok("the HUD on while the copy is on the cluster: from the phone's picture put aside (scaled to 452x200), "
       "though only its repeats came; never the copy",
       hud_phone() && draws(b.gpu, "hud", hud_first(p3)) && hud_clean && window_bright());
    uint64_t s0 = feeds->hud_feed()->scaled_frames();
    pump(2000, &p4, &c2, true);
    uint64_t scaled = feeds->hud_feed()->scaled_frames() - s0;
    std::snprintf(name, sizeof name,
                  "the HUD takes the phone's moving map itself, at most 10 a second (%llu in 2 s); seen, so the "
                  "phone's pictures at their rate",
                  (unsigned long long)scaled);
    ok(name, scaled >= 15 && scaled <= 21 && !feeds->unseen() && !feeds->unseen(Source::Phone) && hud_clean &&
                 window_bright());
    pump(500, &p1, &c2);
    w0 = frames_on(b, "panel");
    const unsigned long long h0 = frames_on(b, "hud");
    pump(3000, &p1, &c2);
    sent = frames_on(b, "panel") - w0;
    const unsigned long long hud_sent = frames_on(b, "hud") - h0;
    std::snprintf(name, sizeof name,
                  "a still map: the phone's repeats on the HUD only (%llu in 3 s), the window the copy's (%llu)",
                  hud_sent, sent);
    ok(name, hud_sent >= 40 && sent >= 25 && sent <= 35 && hud_phone() && hud_clean);

    /* ---- the cluster off and on while the copy is its source ---- */
    feeds->set_cluster(false);
    pump(1500, &p1, &c2);
    ok("the cluster off while it shows the copy: the HUD's map the phone's as it was, nothing of the copy anywhere",
       !feeds->cluster() && feeds->cluster_source() == Source::Mirror && hud_phone() && hud_clean &&
           !video_on(b, "panel") && feeds->wants_frames() && !feeds->wants_frames(Source::Mirror));
    watch_map = true;
    feeds->set_cluster(true);
    pump(2500, &p1, &c2);
    ok("the cluster on again, the copy its source: not hosted at first, so the phone's at once (the copy never on the "
       "map's own slot), then the phone's part in the window",
       feeds->cluster_source() == Source::Phone && map_clean && draws(b.gpu, "panel", track_part(p1)) &&
           st().hosted && hud_phone() && hud_clean);
    ok("and the copy's picture kept aside for its next turn",
       feeds->report().find("source: phone; aside for a switch: mirror\n") != std::string::npos);
    watch_map = false;
    ok("set_cluster_source(Mirror) again, hosted: taken", feeds->set_cluster_source(Source::Mirror, b.now));
    pump(300, &p1, &c2);
    win = video_on(b, "panel");   /* the cluster's feed made again: its layer too */
    const uint32_t win2_id = win ? win->id() : 0;
    ok("the copy's picture in the window at once again", draws(b.gpu, "panel", track_whole(c2)) && hud_clean);

    /* ---- the HUD off and on while the copy is on the cluster ---- */
    feeds->set_hud(false);
    pump(500, &p1, &c2);
    feeds->set_hud(true);
    pump(2000, &p1, &c2);
    ok("the HUD off and on again while the copy is on the cluster: back with the phone's picture, never the copy",
       hud_phone() && draws(b.gpu, "hud", hud_first(p1)) && hud_clean && window_bright());

    /* ---- back to the phone's ---- */
    pump(500, &p2, &c2);   /* the phone's new picture, aside, then its repeats */
    ok("set_cluster_source(Phone): taken", feeds->set_cluster_source(Source::Phone, b.now));
    bool back = false, copy_after = false;
    for (int step = 0; step < 60; step++) {
        pump(5, &p2, nullptr);   /* its repeats only */
        if (draws(b.gpu, "panel", track_part(p2)))
            back = true;
        else if (back && window_bright())
            copy_after = true;
    }
    win = video_on(b, "panel");
    ok("copy -> phone: the phone's picture put aside first, its part in the window though only its repeats came "
       "after it, on the same layer, the copy never again",
       back && !copy_after && draws(b.gpu, "panel", track_part(p2)) && win && win->id() == win2_id &&
           st().source == "phone" && feeds->card_has_map() && st().reason == "Stream lost");
    ok("the HUD went on with the phone's as it was", hud_phone() && hud_clean);

    /* ---- a HUD made just before the switch: it waits for the cluster's
     * picture, and takes the phone's ---- */
    feeds->set_hud(false);
    pump(300, &p2, &c2);
    feeds->set_hud(true);
    ok("a HUD made just before the copy goes on the cluster: the switch taken",
       feeds->set_cluster_source(Source::Mirror, b.now));
    pump(2000, &p2, &c3);
    ok("that HUD shows the phone's picture, never the cluster's copy; the window the copy's newest",
       hud_phone() && draws(b.gpu, "hud", hud_first(p2)) && hud_clean && draws(b.gpu, "panel", track_whole(c3)));

    /* ---- the host gone while the copy is on the cluster: kept for
     * kHostGraceMs (a theme's rebuild), then the phone's ---- */
    watch_map = true;
    design.drop(sc);
    pump(2000, &p2, &c3);
    const auto videos = [&b]() {
        int n = 0;
        for (const crs::Layer *x : b.svc->compositor().layers())
            n += std::string(x->kind()) == "video" && b.svc->slots().targets()[x->target()].name != "hud";
        return n;
    };
    ok("the host gone while the copy is on the cluster: the copy still its source for a while, with no layer "
       "anywhere and nothing of it on the map's own slot; to the gate still hosted, the status still showing",
       feeds->cluster_source() == Source::Mirror && map_clean && videos() == 0 && feeds->cluster_hosted_shown() &&
           st().state == "showing" && st().source == "mirror" && !st().hosted && hud_clean);
    pump(MapFeeds::kHostGraceMs - 2000 + 500, &p2, &c3);
    ok("the host still gone after kHostGraceMs: the phone's at once, on the map's own slot, never the copy there",
       feeds->cluster_source() == Source::Phone && map_clean && st().target == "map" && !st().hosted &&
           draws(b.gpu, "map", p2) && st().source == "phone" && !feeds->cluster_hosted_shown());
    ok("set_cluster_source(Mirror) with the cluster's feed not hosted: refused, the phone's kept",
       !feeds->set_cluster_source(Source::Mirror, b.now) && feeds->cluster_source() == Source::Phone);
    pump(500, &p2, &c3);
    ok("and nothing of the copy on the map's own slot", map_clean && draws(b.gpu, "map", p2));
    ok("through all of it the HUD never had the copy: no id with kMirrorIdBit, no bright picture", hud_clean);
    watch_map = false;

    /* ---- nothing of the phone's yet, hosted_vpp_scale ---- */
    feeds.reset();
    pump(500, nullptr, nullptr);
    FeedConfig vfc = fc;
    vfc.vpp_scale = true;
    feeds.reset(new MapFeeds(vfc, true, false, 10));
    feeds->set_stream(true, false, Picture::Shown);
    feeds->set_stream(Source::Mirror, true, false, Picture::Shown);
    poffered.clear();
    coffered.clear();
    const uint32_t sc2 = design.scene(so);
    pump(500, nullptr, nullptr);
    design.host(sc2, h);
    pump(2000, nullptr, nullptr);
    cspare = c1;
    feeds->offer(Source::Mirror, &cspare, 7, b.now);   /* one frame of the copy's, no repeat */
    pump(500, nullptr, nullptr);
    ok("hosted_vpp_scale, the phone's on the cluster: the window's part asked of its decoder",
       feeds->part() == OutputPart{290, 66, 678, 288, 676, 288});
    ok("the copy on the cluster with nothing of the phone's yet: taken",
       feeds->set_cluster_source(Source::Mirror, b.now));
    ok("the copy's frame given to the cluster's feed with kMirrorIdBit in its id, the only id it has had",
       feeds->cluster()->id_bits() == (7 | kMirrorIdBit));
    pump(500, nullptr, &c1);
    ok("the copy on the cluster: no part asked of the phone's decoder, the copy whole in the window",
       !feeds->part().set() && draws(b.gpu, "panel", track_whole(c1)) && st().state == "showing");
    ok("back to the phone's with no picture of it: taken", feeds->set_cluster_source(Source::Phone, b.now));
    w0 = frames_on(b, "panel");
    bool lit = false;
    for (int step = 0; step < 100; step++) {
        feeds->repeat((uint64_t)b.now + 1, b.now);   /* the phone's repeats, with no picture of its own */
        pump(5, nullptr, nullptr);
        lit = lit || window_bright();
    }
    win = video_on(b, "panel");
    ok("copy -> phone with no picture of the phone's: the window's layer hidden, its repeats kept from it, the copy "
       "never shown again, the app told idle",
       !lit && win && !win->params.visible && frames_on(b, "panel") - w0 <= 1 && st().state == "idle" &&
           feeds->report().find("the cluster waits for its source's first frame") != std::string::npos &&
           feeds->part().set());
    pump(1500, &p3, nullptr);
    ok("the phone's first frame: shown with it, its part in the window (scaled by the worker until the decoder makes "
       "the part)",
       draws(b.gpu, "panel", track_part(p3)) && st().state == "showing" &&
           feeds->report().find("waits for its source") == std::string::npos);
    design.drop(sc2);
    pump(500, &p3, nullptr);

    /* ---- a HUD with nothing of the phone's yet, waiting for the
     * cluster's picture, as the copy goes on the cluster: it never takes
     * the cluster's (feed_hud closed) ---- */
    feeds.reset(new MapFeeds(fc, true, true, 10));
    feeds->set_stream(true, false, Picture::Shown);
    feeds->set_stream(Source::Mirror, true, false, Picture::Shown);
    poffered.clear();
    coffered.clear();
    hud_clean = true;
    const uint32_t sc3 = design.scene(so);
    pump(500, nullptr, nullptr);
    design.host(sc3, h);
    pump(2000, nullptr, &c1);
    ok("a HUD with nothing of the phone's yet: the copy on the cluster taken",
       feeds->hud_feed() && feeds->hud_feed()->picture_elsewhere() && feeds->set_cluster_source(Source::Mirror, b.now));
    pump(2000, nullptr, &c2);
    ok("that HUD never takes the cluster's picture, the copy's, while it has nothing of the phone's",
       hud_clean && draws(b.gpu, "panel", track_whole(c2)) && feeds->status("d").hud_state != "off");
    pump(1500, &p3, &c2);
    ok("its first picture the phone's first frame", hud_phone() && hud_clean && window_bright());
    design.drop(sc3);
    pump(500, &p3, nullptr);
    feeds.reset();
    const int removed = std::system(("rm -rf " + root).c_str());
    (void)removed;
}

/* MapFeeds with both sources in a Track-like window, as cluster_sources
 * has them: a scene's host, or a theme's host from layers (layers; the
 * theme's background and frame dropped and made again as a rebuild does,
 * rebuild()). The phone's frames every 65 ms (a repeat when the same; its
 * VPP-made part while the cluster asks for one, with vpp), or its repeats
 * only (phone_repeats); the copy's every 100 ms. Watched every step: the
 * HUD never given the copy (no id with kMirrorIdBit, nothing bright), nor
 * the map's own slot (map_lit). */
struct Two {
    std::string root;
    Rig b{false, 6000, false, true, true};
    std::unique_ptr<MapFeeds> feeds;
    std::unique_ptr<cr::Client> design;
    uint32_t sc = 0, bg = 0, frame = 0;
    cr::LayerOptions bg_lo, frame_lo;
    const cr::EffectOptions fx{"#version 100\nvoid main(){gl_FragColor=vec4(0.0);}", "", 0};
    bool layers;
    std::vector<uint8_t> pspare, cspare, poffered, coffered;
    bool hud_lit = false, hud_bit = false, map_lit = false;

    Two(bool vpp, bool hud, bool with_layers) : layers(with_layers)
    {
        char tmpl[] = "/tmp/woc-two-XXXXXX";
        root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
        std::ofstream(root + "/design.scene") << "scene 0x010004f8\nnode plate -\npass main\n";
        chmod((root + "/design.scene").c_str(), 0644);
        b.feed.reset();
        b.sc.targets[1].scene_files = true;
        b.sc.scene_files.root = root;
        b.sc.scene_files.owner = getuid();
        b.start();
        FeedConfig fc;
        fc.socket = b.path;
        fc.video.level_bits = 0;
        fc.vpp_scale = vpp;
        feeds.reset(new MapFeeds(fc, true, hud, 10));
        feeds->set_stream(true, false, Picture::Shown);
        feeds->set_stream(Source::Mirror, true, false, Picture::Shown);
        design.reset(new cr::Client(layers ? "theme" : "design", b.path));
        pump(500, nullptr, nullptr);
        cr::Host h = track_host();
        if (layers) {
            bg_lo.target = frame_lo.target = "panel";
            frame_lo.x = 696; frame_lo.y = 176; frame_lo.w = 698; frame_lo.h = 308;
            theme_layers(true);
            pump(500, nullptr, nullptr);
            h.into = "panel";
            design->host(h);
        } else {
            cr::SceneOptions so;
            so.target = "panel";
            so.file = root + "/design.scene";
            so.sha256 = {crs::sha256_file(so.file)};
            so.layers = true;
            sc = design->scene(so);
            pump(500, nullptr, nullptr);
            design->host(sc, h);
        }
    }
    ~Two()
    {
        feeds.reset();
        design.reset();
        const int removed = std::system(("rm -rf " + root).c_str());
        (void)removed;
    }
    /* the theme's background and frame over the window, made or dropped */
    void theme_layers(bool on)
    {
        if (on) {
            bg = design->effect(bg_lo, fx);
            frame = design->effect(frame_lo, fx);
        } else {
            design->drop(bg);
            design->drop(frame);
            bg = frame = 0;
        }
    }
    void pump(int64_t ms, const std::vector<uint8_t> *phone, const std::vector<uint8_t> *copy,
              bool phone_repeats = false)
    {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (feeds && t % 65 == 0) {
                if (phone_repeats) {
                    feeds->repeat((uint64_t)b.now, b.now);
                } else if (phone && feeds->part().set()) {
                    const OutputPart pt = feeds->part();
                    pspare = scaled_part(*phone, pt.dw, pt.dh, pt.x, pt.y, pt.w, pt.h);
                    feeds->offer_part(&pspare, (uint64_t)b.now, pt, b.now);
                    poffered.clear();
                } else if (phone) {
                    pspare.assign(phone->begin(), phone->end());
                    if (pspare == poffered) {
                        feeds->repeat((uint64_t)b.now, b.now);
                    } else {
                        poffered = pspare;
                        feeds->offer(&pspare, (uint64_t)b.now, b.now);
                    }
                }
            }
            if (feeds && copy && t % 100 == 0) {
                cspare.assign(copy->begin(), copy->end());
                if (cspare == coffered) {
                    feeds->repeat(Source::Mirror, (uint64_t)b.now, b.now);
                } else {
                    coffered = cspare;
                    feeds->offer(Source::Mirror, &cspare, (uint64_t)b.now, b.now);
                }
            }
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = (feeds && feeds->cluster() && feeds->cluster()->wants_write()) ||
                                     (feeds && feeds->hud_feed() && feeds->hud_feed()->wants_write()) ||
                                     design->wants_write();
                const bool wait = feeds && scaling(*feeds, b.now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                if (feeds)
                    feeds->poll(b.now);
                design->poll(b.now);
                if (round > 0 && n <= 0 && !pending && !wait)
                    break;
            }
            if (feeds && feeds->hud_feed() && (feeds->hud_feed()->id_bits() & kMirrorIdBit))
                hud_bit = true;
            hud_lit = hud_lit || draws_bright(b.gpu, "hud");
            map_lit = map_lit || draws_bright(b.gpu, "map");
        }
    }
    FeedStatus st() { return feeds->status("decode"); }
    bool waits() { return feeds->report().find("the cluster waits for its source's first frame") != std::string::npos; }
    bool aside_phone()
    {
        const std::string r = feeds->report();
        return r.find("aside for a switch: phone") != std::string::npos;
    }
    /* the HUD shows a picture, none of it bright */
    bool hud_phone()
    {
        bool any = false, lit = false;
        each_drawn(b.gpu, "hud", [&](const std::vector<uint8_t> &d) {
            any = true;
            lit = lit || bright(d);
        });
        return any && !lit;
    }
};

/* Back to the phone's with nothing of it aside (need_whole_: its stream
 * live, no frame of it yet, or none put aside): the cluster's feed keeps
 * nothing of the copy's, so a HUD waiting for the cluster's picture, or
 * one turned on then, never gets it, under the phone's id or any other,
 * while only the phone's repeats come; the phone's first frame then on
 * both. */
static void copy_back_no_standby()
{
    const std::vector<uint8_t> p1 = phone_atlas(1), c1 = copy_atlas(1), c2 = copy_atlas(2);
    for (int hud_after = 0; hud_after < 2; hud_after++) {
        Two t(false, !hud_after, false);
        const std::string v = hud_after ? " (the HUD on after the switch back)" : " (the HUD waiting at the switch)";
        t.pump(2000, nullptr, &c1);
        ok(("no standby" + v + ": the copy on the cluster taken").c_str(),
           t.feeds->set_cluster_source(Source::Mirror, t.b.now));
        t.pump(2000, nullptr, &c2);
        ok(("no standby" + v + ": back to the phone's taken, the cluster waiting for its first frame").c_str(),
           t.feeds->set_cluster_source(Source::Phone, t.b.now) && t.waits());
        if (hud_after)
            t.feeds->set_hud(true);
        t.pump(2000, nullptr, nullptr, true);
        ok(("no standby" + v + ": the HUD never given the copy's picture while the phone's repeats come").c_str(),
           !t.hud_lit && !t.hud_bit && !draws_bright(t.b.gpu, "panel") && t.waits());
        t.pump(2000, &p1, nullptr);
        ok(("no standby" + v + ": the phone's first frame on the HUD and in the window, never the copy").c_str(),
           !t.hud_lit && !t.hud_bit && t.hud_phone() && draws(t.b.gpu, "panel", track_part(p1)) && !t.waits());
    }
}

/* Copy -> phone with nothing of the phone's (need_whole_), then the copy
 * again: the phone's standby is not the copy's picture the cluster still
 * had; back to the phone's with its repeats only: the window hidden, never
 * the copy as the phone's; a HUD made meanwhile never the copy either. */
static void copy_standby_clean()
{
    const std::vector<uint8_t> p1 = phone_atlas(1), c1 = copy_atlas(1), c2 = copy_atlas(2);
    Two t(false, false, false);
    t.feeds->set_stream(false, false, Picture::None);   /* the phone's stream not live: no picture */
    t.pump(1000, nullptr, &c1);
    ok("standby: the copy on the cluster", t.feeds->set_cluster_source(Source::Mirror, t.b.now));
    t.pump(1500, nullptr, &c2);
    ok("standby: back to the phone's with none of it", t.feeds->set_cluster_source(Source::Phone, t.b.now) && t.waits());
    t.pump(500, nullptr, nullptr);
    ok("standby: the copy again: taken", t.feeds->set_cluster_source(Source::Mirror, t.b.now));
    ok("standby: the copy's picture never put aside as the phone's", !t.aside_phone());
    t.pump(1500, nullptr, &c2);
    t.feeds->set_hud(true);
    t.feeds->set_stream(true, false, Picture::Shown);   /* live, a still map: its repeats only */
    t.pump(1000, nullptr, &c2, true);
    ok("standby: a HUD made then never gets the copy", !t.hud_lit && !t.hud_bit);
    ok("standby: back to the phone's again: taken, waiting for its first frame",
       t.feeds->set_cluster_source(Source::Phone, t.b.now) && t.waits());
    bool lit = false;
    for (int i = 0; i < 100; i++) {
        t.pump(5, nullptr, nullptr, true);
        lit = lit || draws_bright(t.b.gpu, "panel");
    }
    ok("standby: the window, the phone's now, never shows the copy; the HUD neither", !lit && !t.hud_lit && !t.hud_bit);
    t.pump(1500, &p1, nullptr);
    ok("standby: the phone's first frame in the window", draws(t.b.gpu, "panel", track_part(p1)) && !t.waits());
}

/* hosted_vpp_scale, the HUD off: the window's part of the phone's map made
 * by its decoder; the copy on for a while with no frame of the phone's (a
 * still map): that part put aside, and given back at the switch back, so
 * the phone's map is in the window at once though only its repeats come;
 * a HUD turned on during the copy never takes the part as a whole frame. */
static void vpp_standby()
{
    const std::vector<uint8_t> p1 = phone_atlas(1), p2 = phone_atlas(2), c1 = copy_atlas(1);
    Two t(true, false, false);
    t.pump(2000, &p1, nullptr);
    ok("vpp standby: the window's part asked of the phone's decoder, its part in the window",
       t.feeds->part() == OutputPart{290, 66, 678, 288, 676, 288} && draws(t.b.gpu, "panel", track_part(p1)));
    t.pump(1000, &p1, &c1);
    ok("vpp standby: the copy on the cluster", t.feeds->set_cluster_source(Source::Mirror, t.b.now));
    ok("vpp standby: the phone's VPP-made part put aside", t.aside_phone());
    t.pump(3000, nullptr, &c1);   /* nothing of the phone's: a still map */
    ok("vpp standby: the copy in the window, no part asked meanwhile",
       draws(t.b.gpu, "panel", track_whole(c1)) && !t.feeds->part().set());
    ok("vpp standby: back to the phone's", t.feeds->set_cluster_source(Source::Phone, t.b.now));
    bool back = false, lit_after = false;
    for (int i = 0; i < 60; i++) {
        t.pump(5, nullptr, nullptr, true);   /* its repeats only */
        if (draws(t.b.gpu, "panel", track_part(p1)))
            back = true;
        else if (back && draws_bright(t.b.gpu, "panel"))
            lit_after = true;
    }
    const crs::Layer *win = video_on(t.b, "panel");
    ok("vpp standby: the phone's part in the window at once, though only its repeats came; the copy never again",
       back && !lit_after && win && win->params.visible && !t.waits() && t.st().state == "showing" &&
           t.feeds->part() == OutputPart{290, 66, 678, 288, 676, 288});
    t.pump(1000, &p2, nullptr);
    ok("vpp standby: the phone's next part after it", draws(t.b.gpu, "panel", track_part(p2)));
    /* the HUD on while the copy is on, the phone's standby a part */
    t.pump(500, &p2, &c1);
    ok("vpp standby: the copy on again", t.feeds->set_cluster_source(Source::Mirror, t.b.now) && t.aside_phone());
    t.feeds->set_hud(true);
    t.pump(1500, nullptr, &c1);
    ok("vpp standby: a HUD turned on meanwhile does not take the part as a whole frame (nothing, never the copy)",
       !t.hud_lit && !t.hud_bit && !t.hud_phone());
    t.pump(1500, &p2, &c1);
    ok("vpp standby: its first picture the phone's next whole frame", t.hud_phone() && !t.hud_lit && !t.hud_bit);
}

/* A theme hosting the window from its layers (Cat Clusters) rebuilds: its
 * layers dropped and made again, the host gone for a moment. The copy on
 * the cluster stays its source with no layer meanwhile, the status still
 * showing (so the theme keeps its window open) and the gate told it is
 * still hosted; back in the window when the layers are; gone for longer
 * than kHostGraceMs, the phone's map at once, on its own slot, never the
 * copy there. */
static void copy_host_rebuild()
{
    const std::vector<uint8_t> p1 = phone_atlas(1), c1 = copy_atlas(1), c2 = copy_atlas(2);
    Two t(false, false, true);
    t.pump(2000, &p1, &c1);
    ok("rebuild: a theme's layers host the window, the phone's part in it",
       t.st().hosted && t.st().target == "panel" && draws(t.b.gpu, "panel", track_part(p1)));
    ok("rebuild: the copy on the cluster", t.feeds->set_cluster_source(Source::Mirror, t.b.now));
    t.pump(1000, &p1, &c1);
    ok("rebuild: the copy whole in the window", draws(t.b.gpu, "panel", track_whole(c1)) && t.st().state == "showing");
    t.theme_layers(false);
    bool kept = true;
    for (int i = 0; i < 60; i++) {   /* 300 ms */
        t.pump(5, &p1, &c2);
        kept = kept && t.feeds->cluster_source() == Source::Mirror && t.feeds->cluster_hosted_shown() &&
               t.st().state == "showing" && t.st().source == "mirror";
    }
    ok("rebuild: the theme's layers gone, the host with them: the copy still the source, hosted to the gate, the "
       "status showing (not hosted), nothing on the map's own slot",
       kept && !t.st().hosted && !t.map_lit && !video_on(t.b, "map"));
    t.theme_layers(true);
    t.pump(1000, &p1, &c2);
    ok("rebuild: the layers made again: the copy in the window again, its newest, the source never changed",
       t.feeds->cluster_source() == Source::Mirror && t.st().hosted && draws(t.b.gpu, "panel", track_whole(c2)) &&
           t.st().state == "showing" && !t.map_lit);
    t.theme_layers(false);
    t.pump(MapFeeds::kHostGraceMs - 500, &p1, &c2);
    ok("rebuild: gone again, still kept just before kHostGraceMs",
       t.feeds->cluster_source() == Source::Mirror && t.feeds->cluster_hosted_shown() && !t.map_lit);
    t.pump(1000, &p1, &c2);
    ok("rebuild: gone for longer: the phone's map at once, on its own slot; never the copy there",
       t.feeds->cluster_source() == Source::Phone && !t.feeds->cluster_hosted_shown() && t.st().target == "map" &&
           t.st().source == "phone" && draws(t.b.gpu, "map", p1) && !t.map_lit);
    ok("rebuild: the HUD never had the copy", !t.hud_lit && !t.hud_bit);
}

/* The image layer of the turn card, if the renderer has one. */
static const crs::Layer *card_layer(Rig *r)
{
    for (const crs::Layer *l : r->svc->compositor().layers())
        if (std::string(l->kind()) == "image")
            return l;
    return nullptr;
}

/* The turn card (MapFeed::set_card): an image layer over the map at its
 * place in the picture, which never asks for the slot, holds it or holds
 * BMW's turn box; no layer while the map is hidden or its video stalled,
 * so a stalled video releases the slot with the card set; gone when
 * cleared; the map's own state as it was throughout. */
static void turn_card()
{
    const std::vector<uint8_t> f = atlas(21);
    Rig r;
    r.pump(1500, &f);
    Maneuver m;
    m.kind = Maneuver::Left;
    m.distance = "200 m";
    m.road = "Av. Brasil";
    std::vector<uint8_t> card;
    render_turn_card(m, &card);
    r.feed->set_card(&card, kTurnCardW, kTurnCardH, kTurnCardX, kTurnCardBottomY);
    r.pump(500, &f);
    const crs::Layer *c = card_layer(&r);
    ok("turn card: an image layer over the map, 360x56 where it was put, shown, the map still showing",
       c && c->params.visible && c->params.rect.x == kTurnCardX && c->params.rect.y == kTurnCardBottomY &&
           c->params.rect.w == 360 && c->params.rect.h == 56 && c->params.z == 1 && r.st().state == "showing" &&
           r.feed->card_drawn());
    ok("turn card: it neither asks for nor holds the slot, BMW's turn box or the target over pop-ups",
       c && !c->params.contend && c->params.guide_hold && c->params.yield);
    crs::FakeGraph *g = r.gpu.graph("map");
    bool pixels = false;
    if (g)
        for (const auto &kv : g->shown.buffers)
            pixels = pixels || kv.second.px == card;
    ok("turn card: its pixels in the map's scene", pixels);
    m.distance = "150 m";
    std::vector<uint8_t> next;
    render_turn_card(m, &next);
    r.feed->set_card(&next, kTurnCardW, kTurnCardH, kTurnCardX, kTurnCardBottomY);
    r.pump(1000, &f);
    pixels = false;
    for (const auto &kv : g->shown.buffers)
        pixels = pixels || kv.second.px == next;
    ok("turn card: another distance replaces the pixels, the same layer", pixels && card_layer(&r) == c);
    r.feed->set_card(&next, kTurnCardW, kTurnCardH, kTurnCardX, kTurnCardTopY);
    r.pump(300, &f);
    c = card_layer(&r);
    ok("turn card: moved to the top", c && c->params.rect.y == kTurnCardTopY && c->params.visible);
    /* below the arrow the compact one: another shape, a new layer */
    std::vector<uint8_t> low;
    render_turn_card(m, &low, true);
    r.feed->set_card(&low, kTurnCardW, kTurnCardCompactH, kTurnCardX, kTurnCardBottomY);
    r.pump(300, &f);
    c = card_layer(&r);
    ok("turn card: the compact one below the arrow, its own height, shown",
       c && c->params.rect.y == kTurnCardBottomY && c->params.rect.h == (int)kTurnCardCompactH && c->params.visible);
    r.feed->set_card(&next, kTurnCardW, kTurnCardH, kTurnCardX, kTurnCardTopY);
    r.pump(300, &f);
    c = card_layer(&r);
    ok("turn card: and back at the top, two lines again",
       c && c->params.rect.y == kTurnCardTopY && c->params.rect.h == 56 && c->params.visible);
    r.feed->set_stream(true, false, Picture::Blank);
    r.pump(300, &f);
    ok("turn card: no layer while the map is hidden", !card_layer(&r) && !r.feed->card_drawn() && r.st().state == "idle");
    r.feed->set_stream(true, false, Picture::Shown);
    r.pump(1500, &f);
    c = card_layer(&r);
    ok("turn card: shown again with the map", c && c->params.visible && r.st().state == "showing");
    /* The video stalls (no frame for stall_ms) with the card set: the card
     * goes, so nothing keeps the slot, which the map releases after its
     * linger; frames again bring both back. */
    const int releases = r.port.releases;
    r.pump(6100);
    ok("turn card: the video stalled: no card layer, the map idle", !card_layer(&r) && !r.feed->card_drawn() && r.st().state == "idle");
    r.pump(2000);
    ok("turn card: the video stalled: the slot released", r.port.releases > releases && r.st().state == "idle");
    r.pump(2500, &f);
    c = card_layer(&r);
    ok("turn card: frames again: the map and its card back", c && c->params.visible && r.st().state == "showing" && r.feed->card_drawn());
    r.feed->set_card(nullptr, 0, 0, 0, 0);
    r.pump(300, &f);
    ok("turn card: cleared, no layer, the map still showing",
       !card_layer(&r) && !r.feed->card_drawn() && r.st().state == "showing");
}


/* The image layer on the target, if the renderer has one. */
static const crs::Layer *image_on(Rig &r, const char *target)
{
    for (const crs::Layer *l : r.svc->compositor().layers())
        if (r.svc->slots().targets()[l->target()].name == target && std::string(l->kind()) == "image")
            return l;
    return nullptr;
}

/* The target's scene has these RGBA pixels. */
static bool has_pixels(Rig &r, const char *target, const std::vector<uint8_t> &px)
{
    crs::FakeGraph *g = r.gpu.graph(target);
    bool with = false;
    if (g)
        for (const auto &kv : g->shown.buffers)
            with = with || kv.second.px == px;
    return with;
}

/* The HUD's turn arrow (MapFeeds::set_hud_card) over the HUD map alone on
 * the 800x480 HUD: at its own place whatever the map's size and place,
 * only while the map is shown and live and a manoeuvre is there. */
static void hud_turn_arrow()
{
    const std::vector<uint8_t> f = phone_atlas(5);
    Rig b(false, 6000, false, true, true);
    b.feed.reset();
    FeedConfig fc;
    fc.socket = b.path;
    fc.video.level_bits = 0;
    fc.video.stall_ms = 6000;
    MapFeeds feeds(fc, false, true, 10);
    feeds.set_stream(true, false, Picture::Shown);
    std::vector<uint8_t> spare;
    bool frames = true;
    const auto pump = [&](int64_t ms) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (frames && t % 65 == 0) {
                spare.assign(f.begin(), f.end());
                feeds.offer(&spare, (uint64_t)b.now, b.now);
            }
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = feeds.hud_feed() && feeds.hud_feed()->wants_write();
                const bool wait = scaling(feeds, b.now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                feeds.poll(b.now);
                if (round > 0 && n <= 0 && !pending && !wait)
                    break;
            }
        }
    };
    const auto st = [&]() { return feeds.status("decode"); };
    pump(2000);
    ok("hud arrow: the HUD map alone showing, no manoeuvre: no arrow, the status no_route, the setting on",
       st().hud_state == "showing" && !image_on(b, "hud") && st().hud_card == "no_route" && st().hud_turn_card);
    Maneuver m;
    m.kind = Maneuver::Left;
    m.distance = "200 m";
    m.road = "Rua Exemplo";
    feeds.set_maneuver(m);
    pump(300);
    const crs::Layer *c = image_on(b, "hud");
    const crs::Layer *map = video_on(b, "hud");
    ok("hud arrow: an image layer on the HUD, the tall card 235x171 at 496,108 (the 800x480 HUD's place), over the "
       "map, shown",
       c && map && c->params.visible && c->params.rect.x == 496 && c->params.rect.y == 108 && c->params.rect.w == 235 &&
           c->params.rect.h == 171 && c->params.z == map->params.z + 1 && st().hud_state == "showing" &&
           feeds.hud_feed()->card_drawn() && st().hud_card == "on" && st().hud_cam == "absent");
    ok("hud arrow: it neither asks for nor holds the slot or keeps the HUD over pop-ups, its guide_hold the map's",
       c && map && !c->params.contend && c->params.yield && c->params.guide_hold == map->params.guide_hold);
    std::vector<uint8_t> want;
    render_hud_card(m, HudCam(), &want, 4.0f / 3);
    ok("hud arrow: its pixels the arrow drawn for the 800x480 HUD (4/3), no camera under it",
       has_pixels(b, "hud", want));
    ok("hud arrow: never on the cluster's targets", !image_on(b, "map") && !image_on(b, "panel"));
    const int mx = map ? map->params.rect.x : -1, mw = map ? (int)map->params.rect.w : -1;
    feeds.set_hud_width(85);
    pump(300);
    feeds.set_hud_offset(40, -30);
    pump(300);
    c = image_on(b, "hud");
    map = video_on(b, "hud");
    ok("hud arrow: the HUD map made 85 % wide and moved, the arrow where it was",
       c && map && (map->params.rect.x != mx || (int)map->params.rect.w != mw) && c->params.rect.x == 496 &&
           c->params.rect.y == 108 && c->params.visible && st().hud_card == "on");
    m.distance = "150 m";
    feeds.set_maneuver(m);
    pump(300);
    render_hud_card(m, HudCam(), &want, 4.0f / 3);
    ok("hud arrow: another distance replaces its pixels, the same layer", image_on(b, "hud") == c &&
                                                                         has_pixels(b, "hud", want));
    feeds.set_hud_card(false);
    pump(300);
    ok("hud arrow: the setting off: none, the status off", !image_on(b, "hud") && st().hud_card == "off" &&
                                                             !st().hud_turn_card && st().hud_state == "showing");
    feeds.set_hud_card(true);
    pump(300);
    ok("hud arrow: on again: back", image_on(b, "hud") && st().hud_card == "on" && st().hud_turn_card);
    feeds.set_stream(true, false, Picture::Blank);
    pump(300);
    ok("hud arrow: the map's picture blank (the map hidden): none, no_map", !image_on(b, "hud") &&
                                                                            st().hud_card == "no_map");
    feeds.set_stream(true, false, Picture::Shown);
    pump(1500);
    c = image_on(b, "hud");
    ok("hud arrow: shown again with the map", c && c->params.visible && c->params.rect.x == 496 && st().hud_card == "on");
    frames = false;
    pump(6100);
    ok("hud arrow: the HUD map's video stalled: none, no_map", !image_on(b, "hud") && !feeds.hud_feed()->card_drawn() &&
                                                                st().hud_card == "no_map");
    frames = true;
    pump(2500);
    ok("hud arrow: frames again: the map and its arrow back", image_on(b, "hud") && st().hud_state == "showing" &&
                                                                 st().hud_card == "on");
    feeds.set_maneuver(Maneuver());
    pump(300);
    ok("hud arrow: no manoeuvre any more: none, no_route", !image_on(b, "hud") && st().hud_card == "no_route");
    feeds.set_stream(true, false, Picture::Blank);
    pump(300);
    ok("hud arrow: no manoeuvre and the map hidden: no_map", !image_on(b, "hud") && st().hud_card == "no_map");
    feeds.set_stream(true, false, Picture::Shown);
    pump(1500);
    feeds.set_maneuver(m);
    feeds.set_hud(false);
    pump(300);
    ok("hud arrow: the HUD off: no layer at all, no_map, the setting kept", !image_on(b, "hud") &&
                                                                          st().hud_card == "no_map" && st().hud_turn_card);
    feeds.set_hud(true);
    pump(2500);
    c = image_on(b, "hud");
    ok("hud arrow: the HUD on again: its arrow with it, at its place", c && c->params.rect.x == 496 &&
                                                                       c->params.rect.y == 108 && st().hud_card == "on");
}

/* The HUD's arrow with the cluster's map in a theme's window: no card in
 * the window (the cluster's card is never drawn hosted), the arrow on the
 * HUD with the phone's map and with the copy on the cluster, following the
 * phone's stream. */
static void hud_arrow_with_copy()
{
    const std::vector<uint8_t> p1 = phone_atlas(1), c1 = copy_atlas(1);
    Two t(false, true, false);
    t.pump(2500, &p1, &c1);
    t.feeds->set_turn_card(true, true);
    Maneuver m;
    m.kind = Maneuver::Right;
    m.distance = "300 m";
    t.feeds->set_maneuver(m);
    t.pump(500, &p1, &c1);
    ok("hud arrow, hosted: the phone's map in the window, no card there or on the map slot; the arrow on the HUD",
       t.feeds->cluster_source() == Source::Phone && t.st().hosted && !image_on(t.b, "panel") &&
           !image_on(t.b, "map") && image_on(t.b, "hud") && t.st().hud_card == "on");
    t.feeds->set_cluster_source(Source::Mirror, t.b.now);
    t.pump(1500, &p1, &c1);
    const crs::Layer *c = image_on(t.b, "hud");
    ok("hud arrow: the copy on the cluster, the HUD the phone's: its arrow stays, nothing in the window",
       t.feeds->cluster_source() == Source::Mirror && c && c->params.visible && t.st().hud_card == "on" &&
           !image_on(t.b, "panel") && !image_on(t.b, "map") && t.hud_phone() && !t.hud_lit);
    t.feeds->set_stream(Source::Phone, false, false, Picture::None);
    t.pump(500, nullptr, &c1);
    ok("hud arrow: the phone's stream not live, the copy still on the cluster: none, no_map",
       !image_on(t.b, "hud") && t.st().hud_card == "no_map" && t.feeds->cluster_source() == Source::Mirror);
    t.feeds->set_stream(Source::Phone, true, false, Picture::Shown);
    t.pump(2500, &p1, &c1);
    ok("hud arrow: the phone's stream live again: the arrow back over the HUD's map",
       image_on(t.b, "hud") && t.st().hud_card == "on" && !t.hud_lit && !t.hud_bit);
}

/* The renderer refusing the arrow's layer: none, no_map; the next
 * manoeuvre asks again. On the F Series HUD (480x240) at 258,62, 176x72;
 * a later hello with the 800x480 HUD: drawn and placed again for it. */
static void hud_arrow_refused()
{
    OldRenderer r;
    r.targets = "map:1088x480,panel:1920x720,hud:480x240";
    r.layer_events = true;
    r.refuse_images = true;
    FeedConfig fc;
    fc.socket = r.path;
    MapFeeds feeds(fc, false, true, 10);
    feeds.set_stream(true, false, Picture::Shown);
    int64_t now = 100000;
    auto run = [&] {
        for (int i = 0; i < 200; i++) {
            now += 5;
            r.poll();
            feeds.poll(now);
            r.poll();
        }
    };
    /* the layer op's rect */
    auto rect = [](const std::string &op, long *x, long *y, long *w, long *h) {
        cr::Json j;
        if (op.empty() || !cr::parse_json(op, &j))
            return false;
        *x = std::strtol(j["x"].c_str(), nullptr, 10);
        *y = std::strtol(j["y"].c_str(), nullptr, 10);
        *w = std::strtol(j["w"].c_str(), nullptr, 10);
        *h = std::strtol(j["h"].c_str(), nullptr, 10);
        return true;
    };
    run();
    Maneuver m;
    m.kind = Maneuver::SlightRight;
    m.distance = "1,5 km";
    feeds.set_maneuver(m);
    run();
    long x = 0, y = 0, w = 0, h = 0;
    const bool asked = rect(r.layer_op("image"), &x, &y, &w, &h);
    ok("hud arrow on the F Series HUD: asked for at 258,62, the tall card 176x128",
       asked && x == 258 && y == 62 && w == 176 && h == 128);
    ok("hud arrow refused: no layer, no_map, the HUD map as it was",
       !feeds.hud_feed()->card_drawn() && feeds.status("d").hud_card == "no_map" &&
           !r.layer_op("video").empty());
    r.refuse_images = false;
    const size_t ops = r.ops.size();
    run();
    ok("hud arrow refused: not asked again by itself", std::count_if(r.ops.begin() + ops, r.ops.end(), [](const std::string &o) {
                                                            return o.find("\"kind\":\"image\"") != std::string::npos;
                                                        }) == 0);
    m.distance = "1,4 km";
    feeds.set_maneuver(m);
    run();
    ok("hud arrow: the next manoeuvre asks again, drawn", feeds.hud_feed()->card_drawn() &&
                                                            feeds.status("d").hud_card == "on" &&
                                                            rect(r.layer_op("image"), &x, &y, &w, &h) && x == 258 &&
                                                            y == 62);
    /* refused after it was dropped (the setting off before the renderer
     * answered): not the HUD map's refusal */
    r.refuse_images = true;
    feeds.set_hud_card(false);
    run();
    feeds.set_hud_card(true);
    feeds.set_hud_card(false);
    run();
    ok("hud arrow: refused once dropped: the HUD map not taken as refused, still showing",
       feeds.status("d").hud_state == "showing" && feeds.status("d").hud_card == "off" &&
           !feeds.hud_feed()->card_drawn());
    r.refuse_images = false;
    feeds.set_hud_card(true);
    run();
    ok("hud arrow: on again: drawn", feeds.hud_feed()->card_drawn() && feeds.status("d").hud_card == "on");
    r.targets = "map:1088x480,panel:1920x720,hud:800x480";
    r.hang_up();
    run();
    run();
    ok("hud arrow: a hello with the 800x480 HUD: drawn and placed again for it (235x171 at 496,108)",
       rect(r.layer_op("image"), &x, &y, &w, &h) && x == 496 && y == 108 && w == 235 && h == 171 &&
           feeds.hud_feed()->card_drawn());
}

/* The image layers on the target. */
static unsigned images_on(Rig &r, const char *target)
{
    unsigned n = 0;
    for (const crs::Layer *l : r.svc->compositor().layers())
        n += r.svc->slots().targets()[l->target()].name == target && std::string(l->kind()) == "image";
    return n;
}

/* The speed camera under the HUD's arrow (MapFeeds::set_hud_cam) on the F
 * Series HUD (480x240): M1, M3-M7 against the renderer's service, M2 there
 * and against a renderer whose messages the test reads (the rows sent), M8
 * (a HUD where the tall card does not fit) against that one too. */
static void hud_cam_plate()
{
    const std::vector<uint8_t> f = phone_atlas(7);
    Rig b(false, 6000, false, true, true, 480, 240);
    b.feed.reset();
    FeedConfig fc;
    fc.socket = b.path;
    fc.video.level_bits = 0;
    fc.video.stall_ms = 6000;
    MapFeeds feeds(fc, false, true, 10);
    feeds.set_stream(true, false, Picture::Shown);
    std::vector<uint8_t> spare;
    /* set: the camera from this reader each pass, as the main loop does */
    std::unique_ptr<HudExtras> extras;
    const auto pump = [&](int64_t ms) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (t % 65 == 0) {
                spare.assign(f.begin(), f.end());
                feeds.offer(&spare, (uint64_t)b.now, b.now);
            }
            if (extras) {
                const char *xs = extras->state(b.now);
                feeds.set_hud_cam(extras->cam(), xs);
            }
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = feeds.hud_feed() && feeds.hud_feed()->wants_write();
                const bool wait = scaling(feeds, b.now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                feeds.poll(b.now);
                if (round > 0 && n <= 0 && !pending && !wait)
                    break;
            }
        }
    };
    const auto st = [&]() { return feeds.status("decode"); };
    /* statuses of each hud_cam, for the status line (M9) */
    std::vector<FeedStatus> lines;
    const auto at = [](const crs::Layer *l, int x, int y, int w, int h) {
        return l && l->params.visible && l->params.rect.x == x && l->params.rect.y == y && (int)l->params.rect.w == w &&
               (int)l->params.rect.h == h;
    };
    pump(2000);
    feeds.set_hud_cam(HudCam(), "ok");
    pump(100);
    ok("M1 the F Series HUD's map shown, a fresh file without a camera, no manoeuvre: no card, hud_cam none, "
       "hud_card no_route",
       st().hud_state == "showing" && !image_on(b, "hud") && st().hud_cam == "none" && st().hud_card == "no_route");
    lines.push_back(st());
    HudCam cam;
    cam.kind = HudCam::Point;
    cam.type = "fixed";
    cam.lim = 60;
    cam.m = 350;
    feeds.set_hud_cam(cam, "ok");
    pump(300);
    const crs::Layer *c = image_on(b, "hud");
    const crs::Layer *map = video_on(b, "hud");
    std::vector<uint8_t> want;
    render_hud_card(Maneuver(), cam, &want);
    ok("M1 a camera alone: the tall card 176x128 at 258,62 over the map, the camera drawn; hud_cam on, "
       "hud_card no_route",
       at(c, 258, 62, 176, 128) && map && c->params.z == map->params.z + 1 && has_pixels(b, "hud", want) &&
           st().hud_cam == "on" && st().hud_card == "no_route" && images_on(b, "hud") == 1);
    lines.push_back(st());
    feeds.set_hud_card(false);
    pump(300);
    ok("M1 the arrow's setting off: the camera stays, hud_cam on, hud_card off",
       at(image_on(b, "hud"), 258, 62, 176, 128) && st().hud_cam == "on" && st().hud_card == "off");
    feeds.set_hud_card(true);
    pump(300);

    /* M2: the arrow and the camera, one layer, never made again */
    c = image_on(b, "hud");
    const uint32_t id = c ? c->id() : 0;
    Maneuver m;
    m.kind = Maneuver::Right;
    m.distance = "200 m";
    feeds.set_maneuver(m);
    pump(300);
    render_hud_card(m, cam, &want);
    c = image_on(b, "hud");
    ok("M2 a manoeuvre with the camera: one layer, the same as the camera's alone, both drawn; hud_card on, hud_cam on",
       at(c, 258, 62, 176, 128) && c->id() == id && images_on(b, "hud") == 1 && has_pixels(b, "hud", want) &&
           st().hud_card == "on" && st().hud_cam == "on");
    bool same = true, pixels = true;
    cam.m = 300;
    cam.tone = 'a';
    cam.over = 7;
    feeds.set_hud_cam(cam, "ok");
    pump(300);
    render_hud_card(m, cam, &want);
    pixels = pixels && has_pixels(b, "hud", want);
    same = same && image_on(b, "hud") && image_on(b, "hud")->id() == id;
    m.distance = "150 m";
    feeds.set_maneuver(m);
    pump(300);
    render_hud_card(m, cam, &want);
    pixels = pixels && has_pixels(b, "hud", want);
    same = same && image_on(b, "hud") && image_on(b, "hud")->id() == id;
    feeds.set_hud_cam(HudCam(), "ok");
    pump(300);
    render_hud_card(m, HudCam(), &want);
    pixels = pixels && has_pixels(b, "hud", want);
    same = same && image_on(b, "hud") && image_on(b, "hud")->id() == id && st().hud_cam == "none";
    feeds.set_hud_cam(cam, "ok");
    pump(300);
    render_hud_card(m, cam, &want);
    pixels = pixels && has_pixels(b, "hud", want);
    same = same && image_on(b, "hud") && image_on(b, "hud")->id() == id && images_on(b, "hud") == 1;
    ok("M2 the camera's distance and tone, the arrow's distance, the camera going and coming back: the same layer, "
       "its pixels each time",
       same && pixels);

    /* M3: the HUD map hidden */
    feeds.set_stream(true, false, Picture::Blank);
    pump(300);
    ok("M3 the HUD map hidden (its picture blank): no layer, hud_cam no_map, hud_card no_map",
       !image_on(b, "hud") && st().hud_cam == "no_map" && st().hud_card == "no_map");
    lines.push_back(st());
    feeds.set_stream(true, false, Picture::Shown);
    pump(1500);
    ok("M3 shown again: the card back with the camera", at(image_on(b, "hud"), 258, 62, 176, 128) &&
                                                          has_pixels(b, "hud", want) && st().hud_cam == "on");

    /* M4, M5 */
    feeds.set_maneuver(Maneuver());
    pump(300);
    render_hud_card(Maneuver(), cam, &want);
    ok("M5 the manoeuvre gone, the camera there: its card drawn, hud_card no_route (not on), hud_cam on",
       at(image_on(b, "hud"), 258, 62, 176, 128) && has_pixels(b, "hud", want) && feeds.hud_feed()->card_drawn() &&
           st().hud_card == "no_route" && st().hud_cam == "on");
    feeds.set_maneuver(m);
    pump(300);
    ok("M5 a manoeuvre again: hud_card on", st().hud_card == "on" && st().hud_cam == "on");
    lines.push_back(st());
    feeds.set_maneuver(Maneuver());
    feeds.set_hud_cam(HudCam(), "ok");
    pump(300);
    ok("M4 the camera gone, no arrow: no layer, hud_cam none, hud_card no_route",
       !image_on(b, "hud") && st().hud_cam == "none" && st().hud_card == "no_route");

    /* M6: Cat Clusters' file no longer written */
    const std::string path = "/tmp/woc-feed-test-" + std::to_string(getpid()) + "-hud_extras.json";
    const int64_t t0 = b.now;
    std::ofstream(path) << "{\"v\":1,\"t_mono\":" << t0
                        << ",\"ttl_ms\":1500,\"seq\":1,\"ind\":\"\",\"autoh\":\"\",\"acc\":\"\",\"acc_set\":\"\","
                           "\"cam\":\"zone\",\"cam_type\":\"zone\",\"cam_lim\":50,\"cam_m\":0,\"cam_avg\":0,"
                           "\"cam_over\":0,\"cam_tone\":\"n\"}";
    extras.reset(new HudExtras(path));
    pump(300);
    const bool drawn = image_on(b, "hud") && st().hud_cam == "on";
    pump(t0 + 1500 - b.now);
    const bool kept = image_on(b, "hud") && st().hud_cam == "on";
    pump(5);
    ok("M6 the file no longer written: the camera drawn up to its ttl_ms (1500), gone within a pass after, stale",
       drawn && kept && !image_on(b, "hud") && st().hud_cam == "stale");
    lines.push_back(st());
    unlink(path.c_str());
    pump(300);
    ok("M6 the file gone: absent", st().hud_cam == "absent" && !image_on(b, "hud"));
    lines.push_back(st());
    extras.reset();

    /* M7: the cluster's turn card has no camera */
    {
        Rig k(false, 6000, false, true, true, 480, 240);
        k.feed.reset();
        FeedConfig kc;
        kc.socket = k.path;
        kc.video.level_bits = 0;
        MapFeeds both(kc, true, true, 10);
        both.set_stream(true, false, Picture::Shown);
        both.set_turn_card(true, true);
        Maneuver n;
        n.kind = Maneuver::Left;
        n.distance = "300 m";
        n.road = "Rua Exemplo";
        both.set_maneuver(n);
        both.set_hud_cam(cam, "ok");
        const std::vector<uint8_t> a = atlas(9);
        for (int64_t t = 0; t < 2500; t += 5) {
            k.now += 5;
            if (t % 65 == 0) {
                spare.assign(a.begin(), a.end());
                both.offer(&spare, (uint64_t)k.now, k.now);
            }
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = k.svc->poll_fds(&fds);
                const int n2 = ::poll(fds.data(), fds.size(), 0);
                k.port.tick(k.now);
                k.svc->after_poll(fds, first, k.now);
                const bool pending = (both.cluster() && both.cluster()->wants_write()) ||
                                     (both.hud_feed() && both.hud_feed()->wants_write());
                const bool wait = scaling(both, k.now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                both.poll(k.now);
                if (round > 0 && n2 <= 0 && !pending && !wait)
                    break;
            }
        }
        std::vector<uint8_t> card, tall;
        render_turn_card(n, &card);
        render_hud_card(n, cam, &tall);
        const crs::Layer *cl = image_on(k, "map");
        ok("M7 the cluster's turn card as it was (360x56, no camera on it); the camera under the HUD's arrow",
           cl && cl->params.rect.w == 360 && cl->params.rect.h == 56 && has_pixels(k, "map", card) &&
               at(image_on(k, "hud"), 258, 62, 176, 128) && has_pixels(k, "hud", tall) &&
               both.status("d").hud_cam == "on");
    }

    /* M2's rows and M8, against a renderer whose messages are read */
    {
        OldRenderer r;
        r.targets = "map:1088x480,panel:1920x720,hud:480x240";
        r.layer_events = true;
        FeedConfig oc;
        oc.socket = r.path;
        MapFeeds o(oc, false, true, 10);
        o.set_stream(true, false, Picture::Shown);
        int64_t now = 100000;
        auto run = [&] {
            for (int i = 0; i < 200; i++) {
                now += 5;
                r.poll();
                o.poll(now);
                r.poll();
            }
        };
        run();
        HudCam p = cam;
        p.m = 500;
        p.tone = 'n';
        o.set_hud_cam(p, "ok");
        Maneuver n;
        n.kind = Maneuver::Left;
        n.distance = "400 m";
        o.set_maneuver(n);
        run();
        const auto images = [&] {
            return std::count_if(r.ops.begin(), r.ops.end(), [](const std::string &op) {
                return op.find("\"layer\"") != std::string::npos && op.find("\"kind\":\"image\"") != std::string::npos;
            });
        };
        cr::Json j;
        const std::string op = r.layer_op("image");
        const uint32_t ref =
            !op.empty() && cr::parse_json(op, &j) ? (uint32_t)std::strtoul(j["ref"].c_str(), nullptr, 10) : 0;
        /* the rows of each frame of the card's layer since from: all inside y0..y1 and none whole */
        const auto rows = [&](size_t from, unsigned y0, unsigned y1) {
            bool any = false, inside = true;
            for (size_t i = from; i < r.frames.size(); i++)
                if (r.frames[i].first == ref) {
                    any = true;
                    inside = inside && !r.frames[i].second.empty();
                    for (const cr::FrameRect &fr : r.frames[i].second)
                        inside = inside && fr.y >= y0 && fr.y + fr.h <= y1 && fr.w <= 176;
                }
            return any && inside;
        };
        ok("M2 one image layer for the arrow and the camera", ref && images() == 1);
        size_t from = r.frames.size();
        p.m = 450;
        o.set_hud_cam(p, "ok");
        run();
        const bool plate_rows = rows(from, kHudCamY, kHudCardTallH);
        from = r.frames.size();
        n.distance = "300 m";
        o.set_maneuver(n);
        run();
        const bool arrow_rows = rows(from, 0, kHudCardH);
        from = r.frames.size();
        o.set_hud_cam(HudCam(), "ok");
        run();
        const bool gone_rows = rows(from, kHudCamY, kHudCardTallH);
        from = r.frames.size();
        o.set_hud_cam(p, "ok");
        run();
        const bool back_rows = rows(from, kHudCamY, kHudCardTallH);
        ok("M2 only the rows that changed go: the camera's distance, going and coming in the plate's rows, the arrow's "
           "in the arrow's; never a new layer",
           plate_rows && arrow_rows && gone_rows && back_rows && images() == 1);

        /* M8: a HUD where the tall card does not fit (400x100: only the arrow's) */
        r.targets = "map:1088x480,panel:1920x720,hud:400x100";
        r.hang_up();
        o.set_maneuver(Maneuver());
        o.set_hud_cam(HudCam(), "ok");
        run();
        run();
        const FeedStatus s1 = o.status("d");
        o.set_hud_cam(p, "ok");
        run();
        const FeedStatus s2 = o.status("d");
        const bool no_plate = !o.hud_feed()->card_drawn();
        o.set_maneuver(n);
        run();
        long x = 0, y = 0, w = 0, h = 0;
        cr::Json k;
        const std::string low = r.layer_op("image");
        if (!low.empty() && cr::parse_json(low, &k)) {
            x = std::strtol(k["x"].c_str(), nullptr, 10);
            y = std::strtol(k["y"].c_str(), nullptr, 10);
            w = std::strtol(k["w"].c_str(), nullptr, 10);
            h = std::strtol(k["h"].c_str(), nullptr, 10);
        }
        const FeedStatus s3 = o.status("d");
        ok("M8 no room for the tall card, the HUD map shown: no_room without a camera in the file, and with one "
           "(nothing drawn for it alone)",
           s1.hud_state == "showing" && s1.hud_cam == "no_room" && s2.hud_cam == "no_room" && no_plate);
        ok("M8 no room: the arrow alone in the arrow's card (176x72), hud_card on, hud_cam no_room",
           x == 400 - 176 - 32 && y == 8 && w == 176 && h == 72 && o.hud_feed()->card_drawn() && s3.hud_card == "on" &&
               s3.hud_cam == "no_room");
        o.set_stream(true, false, Picture::Blank);
        run();
        const FeedStatus s4 = o.status("d");
        o.set_hud_cam(HudCam(), "stale");
        run();
        const FeedStatus s5 = o.status("d");
        o.set_hud_cam(HudCam(), "ok");
        run();
        const FeedStatus s6 = o.status("d");
        ok("M8 the HUD map hidden: no_map with a camera, else the reader's state (stale, none)",
           s4.hud_cam == "no_map" && s5.hud_cam == "stale" && s6.hud_cam == "none");
        lines.insert(lines.end(), {s1, s2, s3, s4, s5, s6});
    }

    /* M9: the status line itself (status_line, the one main.cpp sends) for
     * each of them: "hud_cam" once, right after "hud_card", before the turn
     * fields */
    {
        bool all = lines.size() == 12;
        std::set<std::string> seen;
        TurnStatus turn;
        for (const FeedStatus &s : lines) {
            const std::string line = status_line(s, "bottom", "", std::string(),
                                                 ",\"snapshot\":\"none\",\"snapshot_detail\":\"\"",
                                                 turn.fields(-1, 1000, json_escape));
            std::map<std::string, std::string> j;
            const std::string pair = ",\"hud_card\":" + json_escape(s.hud_card) + ",\"hud_cam\":" +
                                     json_escape(s.hud_cam) + ",\"turn\":";
            all = all && parse_flat_json(line, &j) && j["hud_cam"] == s.hud_cam && j["hud_card"] == s.hud_card &&
                  line.find(pair) != std::string::npos && line.find("\"hud_cam\"") == line.rfind("\"hud_cam\"");
            seen.insert(s.hud_cam);
        }
        ok("M9 the status line: \"hud_cam\" once, right after \"hud_card\", before the turn fields, as the status "
           "has it (on, none, no_map, no_room, stale, absent)",
           all && seen == std::set<std::string>({"on", "none", "no_map", "no_room", "stale", "absent"}));
    }

    /* M10: the turn fields of format 2 (turn_status.h) in the status line,
     * right after turn_age_ms and before the snapshot's, each once, read
     * back by parse_flat_json (turn_angle's null too) */
    {
        const std::string snap = ",\"snapshot\":\"none\",\"snapshot_detail\":\"\"";
        TurnStatus turn;
        const std::string none = status_line(lines[0], "bottom", "", std::string(), snap, turn.fields(-1, 1000, json_escape));
        Maneuver g;
        g.kind = Maneuver::Left;
        g.distance = "300 m";
        g.road = "Rua Exemplo";
        turn.set(g, 1000);
        TurnFacts f;
        f.kind = Maneuver::Left;
        f.metres = 287;
        f.exact = true;
        f.metres_at = 584;
        f.has_angle = true;
        f.angle = -92;
        f.side = TurnFacts::KeepsRight;
        f.state = TurnFacts::Guiding;
        f.next = Maneuver::Right;
        f.next_gap = 140;
        turn.set_facts(f);
        const std::string left = status_line(lines[0], "bottom", "", std::string(), snap, turn.fields(0, 1004, json_escape));
        std::map<std::string, std::string> jn, jl;
        const auto once = [](const std::string &l, const std::string &part) {
            const size_t at = l.find(part);
            return at != std::string::npos && l.find(part, at + 1) == std::string::npos;
        };
        const std::string v2 = ",\"turn_age_ms\":4,\"turn_v\":2,\"turn_kind\":\"left\",\"turn_m\":287,\"turn_m_exact\":1,"
                               "\"turn_m_age_ms\":420,\"turn_angle\":-92,\"turn_side\":\"right\",\"route_state\":\"guiding\","
                               "\"turn2\":\"right\",\"turn2_gap_m\":140";
        const size_t at = left.find(v2);
        ok("M10 the status line: CarPlay's left, format 2's fields right after turn_age_ms, in order, before the "
           "snapshot's, each once",
           at != std::string::npos && left.find("\"snapshot\"") > at && once(left, "\"turn_v\"") &&
               once(left, "\"turn_m\"") && once(left, "\"turn2\"") && left.find("Rua Exemplo") == std::string::npos);
        ok("M10 parse_flat_json reads them back, the none line's turn_angle as null",
           parse_flat_json(left, &jl) && jl["turn_v"] == "2" && jl["turn_m"] == "287" && jl["turn_angle"] == "-92" &&
               jl["turn2_gap_m"] == "140" && jl["route_state"] == "guiding" && parse_flat_json(none, &jn) &&
               jn["turn_v"] == "2" && jn["turn_kind"] == "none" && jn["turn_angle"] == "null" && jn["turn_m"] == "-1" &&
               jn["turn_side"].empty() && jn["turn2"] == "none" &&
               none.find(",\"turn_age_ms\":-1,\"turn_v\":2,") != std::string::npos);
    }
}

/* Why the HUD map is not shown (FeedStatus::hud_why, hud_reason,
 * hud_others), each code from its condition, the HUD alone (no cluster
 * feed), against a renderer whose events the test writes. */
static void hud_why()
{
    OldRenderer r;
    r.targets = "map:1088x480,panel:1920x720,hud:480x240";
    r.layer_events = true;
    r.answer_status = true;
    FeedConfig fc;
    fc.socket = r.path;
    MapFeeds feeds(fc, false, true, 10);
    feeds.set_stream(true, false, Picture::Shown);
    int64_t now = 100000;
    auto run = [&] {
        for (int i = 0; i < 100; i++) {
            now += 5;
            r.poll();
            feeds.poll(now);
            r.poll();
        }
    };
    auto st = [&]() { return feeds.status("d"); };
    run();
    cr::Json j;
    cr::parse_json(r.layer_op("video"), &j);
    const std::string ref = j["ref"];
    auto layer = [&](const char *state, const char *reason) {
        r.send({{"ev", cr::json_quote("layer")}, {"ref", ref}, {"state", cr::json_quote(state)},
                {"reason", cr::json_quote(reason)}});
        run();
    };
    auto target = [&](const char *state, const char *holder, bool disabled) {
        r.send({{"ev", cr::json_quote("target")}, {"target", cr::json_quote("hud")}, {"state", cr::json_quote(state)},
                {"holder", cr::json_quote(holder)}, {"reason", cr::json_quote("")},
                {"disabled", cr::json_quote(disabled ? "1" : "0")}});
        run();
    };
    ok("hud why: the HUD map shown: \"\", no reason, no other app", !ref.empty() && st().hud_state == "showing" &&
                                                                     st().hud_why.empty() && st().hud_reason.empty() &&
                                                                     st().hud_others.empty());
    const size_t asked = std::count_if(r.ops.begin(), r.ops.end(), [](const std::string &o) {
        return o.find("\"op\":\"status\"") != std::string::npos;
    });
    r.status_text = "target hud: slot 0x373 scene 0x1000400 480x240: shown (ours)\n"
                    "layer 3 video of waze-on-cluster on hud, content z 0, yield 0: shown\n"
                    "layer 6 image of cat_clusters_hud on hud, overlay z 10: shown\n"
                    "layer 7 effect of cat_clusters_hud on hud, content z 2: shown - over the map\n"
                    "layer 8 effect of cat_clusters on panel, content z 0: shown\n"
                    "layer 9 image of other_hud on hud, content z 1: hidden\n";
    feeds.request_report();
    run();
    ok("hud why: no cluster feed: the HUD's feed asks the renderer for its status text",
       std::count_if(r.ops.begin(), r.ops.end(), [](const std::string &o) {
           return o.find("\"op\":\"status\"") != std::string::npos;
       }) == (long)asked + 1);
    ok("hud why: another app's layers shown on the HUD (a Cat Clusters HUD theme): shared, named once",
       st().hud_state == "showing" && st().hud_why == "shared" && st().hud_others == "cat_clusters_hud");
    feeds.set_stream(true, false, Picture::Blank);
    ok("hud why: ... the map not shown meanwhile: its own why, the other app still named",
       st().hud_why == "blank" && st().hud_others == "cat_clusters_hud");
    feeds.set_stream(true, false, Picture::Shown);
    r.status_text = "layer 3 video of waze-on-cluster on hud, content z 0: shown\n"
                    "layer 6 image of cat_clusters_hud on hud, overlay z 10: hidden\n";
    feeds.request_report();
    run();
    ok("hud why: that app's layers hidden again: \"\", no other app", st().hud_why.empty() && st().hud_others.empty());
    target("waiting", "stock", false);
    layer("waiting", "");
    ok("hud why: the slot held by BMW's own content: slot_stock", st().hud_state == "starting" &&
                                                                   st().hud_why == "slot_stock" &&
                                                                   st().hud_reason == "the stock map holds the slot");
    target("waiting", "foreign", false);
    ok("hud why: held by another app: slot_foreign", st().hud_why == "slot_foreign");
    target("waiting", "", false);
    layer("waiting", "the slot is locked");
    ok("hud why: waiting for another reason: waiting, the layer's reason",
       st().hud_why == "waiting" && st().hud_reason == "the slot is locked");
    layer("suspended", "under an exclusive layer");
    ok("hud why: under an exclusive layer (Cat Clusters' HUD probe): under_alert", st().hud_why == "under_alert");
    layer("stalled", "");
    ok("hud why: the layer stalled: stalled", st().hud_state == "idle" && st().hud_why == "stalled");
    layer("error", "the display refused the scene");
    ok("hud why: the layer in error: refused, its reason",
       st().hud_why == "refused" && st().hud_reason == "the display refused the scene");
    target("shown", "", true);
    layer("shown", "");
    ok("hud why: the hud target disabled by cluster-render: disabled", st().hud_state == "disabled" &&
                                                                        st().hud_why == "disabled" &&
                                                                        !st().hud_reason.empty());
    target("shown", "", false);
    ok("hud why: enabled and shown again: \"\"", st().hud_state == "showing" && st().hud_why.empty());
    feeds.set_stream(true, false, Picture::Blank);
    ok("hud why: the phone's picture blank: blank, waiting for the phone's map",
       st().hud_state == "idle" && st().hud_why == "blank" && st().hud_reason == MapFeed::kWaiting);
    feeds.set_stream(true, false, Picture::None);
    ok("hud why: live, nothing decoded yet: no_picture", st().hud_why == "no_picture" && st().hud_reason.empty());
    const FeedStatus lost = feeds.status("d", "Stream lost", "the stream arrives with nothing decoded since 10:53:34");
    ok("hud why: live, nothing decoded, the stream lost (a start missed): stream_lost, the detail in its reason",
       lost.hud_why == "stream_lost" &&
           lost.hud_reason == "Stream lost: the stream arrives with nothing decoded since 10:53:34");
    const FeedStatus gave_up =
        feeds.status("d", "Stream lost", "the decoder gave up its sequence at 00:18:02 and waits for a keyframe");
    ok("hud why: ... the decoder gave up its sequence: stream_lost, told apart by the detail",
       gave_up.hud_why == "stream_lost" &&
           gave_up.hud_reason == "Stream lost: the decoder gave up its sequence at 00:18:02 and waits for a keyframe");
    ok("hud why: ... no detail: the reason alone", feeds.status("d", "Stream lost").hud_reason == "Stream lost");
    feeds.set_stream(true, true, Picture::Shown);
    ok("hud why: frozen: frozen", st().hud_state == "frozen" && st().hud_why == "frozen");
    feeds.set_stream(false, false, Picture::None);
    ok("hud why: the phone's stream not live (no alternate screen, no frames): no_phone_stream",
       st().hud_state == "idle" && st().hud_why == "no_phone_stream");
    feeds.set_stream(true, false, Picture::Shown);
    ok("hud why: live again: \"\"", st().hud_why.empty());
    r.accepting = false;
    r.hang_up();
    run();
    ok("hud why: the renderer gone: no_renderer", st().hud_why == "no_renderer" &&
                                                   st().hud_reason == "waiting for the cluster renderer" &&
                                                   st().hud_others.empty());
    r.accepting = true;
    run();
    run();
    j = cr::Json();
    cr::parse_json(r.layer_op("video"), &j);
    ok("hud why: the renderer back: \"\"", st().hud_state == "showing" && st().hud_why.empty());
    r.send({{"ev", cr::json_quote("error")}, {"op", cr::json_quote("layer")}, {"ref", j["ref"]},
            {"reason", cr::json_quote("too many layers")}});
    run();
    ok("hud why: the renderer refused the HUD's layer: refused, its reason",
       st().hud_state == "error" && st().hud_why == "refused" && st().hud_reason == "too many layers");
    feeds.set_hud(false);
    ok("hud why: the HUD off (Show on, a driver profile): off, no reason", st().hud_state == "off" &&
                                                                            st().hud_why == "off" &&
                                                                            st().hud_reason.empty());
    MapFeeds both(fc, true, false, 10);
    ok("hud why: the cluster alone: off", both.status("d").hud_why == "off");

    /* the renderer's status text, line by line */
    ok("apps_shown_on: each app once, in order, ours and other targets' and hidden ones left out",
       apps_shown_on("layer 1 video of waze-on-cluster on hud, content z 0: shown\n"
                     "layer 2 image of b_app on hud, overlay z 3, guide_hold 0, yield 0: shown - why\n"
                     "layer 3 image of a_app on hud, content z 1: shown\n"
                     "layer 4 image of b_app on hud, content z 2: shown\n"
                     "layer 5 image of c_app on hudx, content z 2: shown\n"
                     "layer 6 image of d_app on panel, content z 2: shown\n"
                     "layer 7 image of e_app on hud, content z 2: waiting\n"
                     "layer 8 image of f_app on hud, content z 2: shownx\n"
                     "scene 9 of g_app hud: shown\n"
                     "  layer 10 image of h_app on hud, content z 2: shown\n",
                     "hud") == "b_app, a_app" &&
           apps_shown_on("", "hud").empty() && apps_shown_on("layer 1 image of x on hud, content z 0: shown", "hud") == "x");
    /* an app's own name (the client's, any text) that holds " on hud, ":
     * the layer's target is the one its tail follows */
    const std::string odd = "layer 3 image of x on hud, y on map, content z 0: shown\n"
                            "layer 5 video of waze-on-cluster on hud, content z 0: shown\n";
    ok("apps_shown_on: an app named \"x on hud, y\" with a layer on the cluster: not on the HUD, named whole on map",
       apps_shown_on(odd, "hud").empty() && apps_shown_on(odd, "map") == "x on hud, y" &&
           apps_shown_on(odd, "panel").empty());
    ok("apps_shown_on: a name that reads as a whole tail (\"x on hud, overlay z 1: shown\"): the tail at the end counts",
       apps_shown_on("layer 3 image of x on hud, overlay z 1: shown on panel, content z 0: shown", "hud").empty() &&
           apps_shown_on("layer 3 image of x on hud, overlay z 1: shown on panel, content z 0: shown", "panel") ==
               "x on hud, overlay z 1: shown");
    ok("apps_shown_on: a line that reads two ways (the name or the reason as a tail too): left out",
       apps_shown_on("layer 3 image of x on hud, overlay z 1: shown - on panel, content z 0: shown", "hud").empty() &&
           apps_shown_on("layer 3 image of x on hud, overlay z 1: shown - on panel, content z 0: shown", "panel").empty() &&
           apps_shown_on("layer 3 image of a on panel, content z 0: error - b on hud, overlay z 1: shown", "hud").empty());
    ok("apps_shown_on: \" on \" in a name, a negative z, the baseline's Cat Clusters theme: named",
       apps_shown_on("layer 4 image of maps on top on hud, ambient z -2: shown\n"
                     "layer 6 image of cat_clusters_hud on hud, overlay z 10: shown\n",
                     "hud") == "maps on top, cat_clusters_hud");
}

/* Every layer the renderer has on the target. */
static unsigned layers_on(Rig &r, const char *target)
{
    unsigned n = 0;
    for (const crs::Layer *l : r.svc->compositor().layers())
        n += r.svc->slots().targets()[l->target()].name == target;
    return n;
}

/* The renderer's service alone, until it has nothing left to read: a
 * connection a feed closed is seen and its layers go, no feed polled. */
static void service_round(Rig &b)
{
    for (int round = 0; round < 50; round++) {
        std::vector<pollfd> fds;
        const size_t first = b.svc->poll_fds(&fds);
        const int n = ::poll(fds.data(), fds.size(), 0);
        b.port.tick(b.now);
        b.svc->after_poll(fds, first, b.now);
        if (n <= 0)
            break;
    }
}

/* Simulated time on b for feeds, in main.cpp's order: a frame every 65 ms
 * (frame set), the gate's pass every 50 ms (pass(now)), then the renderer's
 * service and the feeds polled until idle. */
template <class Pass>
static void gate_pump(Rig &b, MapFeeds &feeds, int64_t ms, const std::vector<uint8_t> *frame, Pass pass)
{
    std::vector<uint8_t> spare;
    for (int64_t t = 0; t < ms; t += 5) {
        b.now += 5;
        if (frame && t % 65 == 0) {
            spare.assign(frame->begin(), frame->end());
            feeds.offer(&spare, (uint64_t)b.now, b.now);
        }
        if (t % 50 == 0)
            pass(b.now);
        for (int round = 0, waits = 0; round < 400; round++) {
            std::vector<pollfd> fds;
            const size_t first = b.svc->poll_fds(&fds);
            const int n = ::poll(fds.data(), fds.size(), 0);
            b.port.tick(b.now);
            b.svc->after_poll(fds, first, b.now);
            const bool pending = (feeds.cluster() && feeds.cluster()->wants_write()) ||
                                 (feeds.hud_feed() && feeds.hud_feed()->wants_write());
            const bool wait = scaling(feeds, b.now) && waits < 2000;
            if (wait) {
                usleep(1000);
                waits++;
                round--;
            }
            feeds.poll(b.now);
            if (round > 0 && n <= 0 && !pending && !wait)
                break;
        }
    }
}

/* Whether a log line since *seq starts with text. */
static bool logged_from(uint64_t *seq, const char *text)
{
    std::vector<std::string> lines;
    cld::log_lines_since(seq, &lines);
    bool any = false;
    for (const std::string &l : lines)
        any = any || l.compare(0, std::strlen(text), text) == 0;
    return any;
}

/* The HUD map only while a navigation guides (hud_route.h) on the F Series
 * HUD (480x240), against the renderer's service: MapFeeds' gate
 * (set_hud_route) HR1-HR7, HR10; the gate's pass as main.cpp runs it
 * (hud_route_pass with a HudRoute) HR8, HR9, HR11, HR12. */
static void hud_route()
{
    const std::vector<uint8_t> f = phone_atlas(8);
    const auto none = [](int64_t) {};
    FeedConfig fc;
    fc.video.level_bits = 0;
    fc.video.stall_ms = 6000;
    fc.hud_width_pct = 70;
    HudCam cam;
    cam.kind = HudCam::Point;
    cam.type = "fixed";
    cam.lim = 60;
    cam.m = 350;
    Maneuver m;
    m.kind = Maneuver::Right;
    m.distance = "200 m";
    uint64_t seq = 0;
    logged_from(&seq, "");

    Rig b(false, 6000, false, true, true, 480, 240);
    b.feed.reset();
    fc.socket = b.path;
    MapFeeds feeds(fc, false, true, 10, true);
    feeds.set_stream(true, false, Picture::Shown);
    const auto st = [&]() { return feeds.status("d"); };
    gate_pump(b, feeds, 2000, &f, none);
    FeedStatus s = st();
    ok("HR1 hud_map_when route, the gate closed from the start (2 s): no HUD feed, nothing on the HUD, hud_why "
       "route_wait, hud_card no_map, no frames wanted",
       !feeds.hud_feed() && layers_on(b, "hud") == 0 && s.hud && s.hud_state == "off" && s.hud_why == "route_wait" &&
           s.hud_card == "no_map" && s.hud_map_when == "route" && !feeds.wants_frames());
    feeds.set_hud_cam(cam, "ok");
    feeds.set_maneuver(m);
    gate_pump(b, feeds, 1000, &f, none);
    s = st();
    const bool with_cam = !feeds.hud_feed() && layers_on(b, "hud") == 0 && s.hud_card == "no_map" && s.hud_cam == "no_map";
    feeds.set_hud_cam(HudCam(), "ok");
    feeds.set_maneuver(Maneuver());
    ok("HR1 ... with a speed camera and a manoeuvre too: nothing on the HUD (no map, no card), hud_card no_map, hud_cam "
       "no_map; the camera gone: none",
       with_cam && st().hud_cam == "none");

    feeds.set_hud_route(true, true, "", "");
    gate_pump(b, feeds, 2000, &f, none);
    s = st();
    const crs::Layer *v = video_on(b, "hud");
    ok("HR2 the gate open: the HUD's feed, its map shown, hud_why \"\", hud_max_pct 100",
       feeds.hud_feed() && v && v->params.visible && s.hud_state == "showing" && s.hud_why.empty() &&
           s.hud_max_pct == 100);

    feeds.set_hud_route(true, false, "no_route", "r");
    const bool gone = !feeds.hud_feed();
    service_round(b);
    s = st();
    ok("HR3 the gate closed (no_route): the feed gone in the call, its layer dropped at once; hud_why no_route, "
       "hud_reason r, hud_max_pct 100 kept, hud_width_pct as asked",
       gone && layers_on(b, "hud") == 0 && s.hud_state == "off" && s.hud_why == "no_route" && s.hud_reason == "r" &&
           s.hud_max_pct == 100 && s.hud_width_pct == 70);

    feeds.set_hud(false);
    s = st();
    const bool off = s.hud_why == "off" && s.hud_reason.empty() && s.hud_max_pct == 0;
    feeds.set_hud(true);
    gate_pump(b, feeds, 500, &f, none);
    s = st();
    ok("HR4 the HUD off with the gate closed: hud_why off, no reason, no hud_max_pct; on again: no_route, no feed",
       off && s.hud_why == "no_route" && s.hud_reason == "r" && !feeds.hud_feed() && layers_on(b, "hud") == 0);

    {   /* HR5, HR6: the cluster's map beside it */
        Rig c(false, 6000, false, true, true, 480, 240);
        c.feed.reset();
        FeedConfig cc = fc;
        cc.socket = c.path;
        MapFeeds both(cc, true, true, 10, true);
        both.set_stream(true, false, Picture::Shown);
        gate_pump(c, both, 2000, &f, none);
        const crs::Layer *m0 = video_on(c, "map");
        const uint32_t id = m0 ? m0->id() : 0;
        unsigned long long frames = frames_on(c, "map");
        bool kept = id != 0 && !both.hud_feed();
        const auto still = [&]() {
            gate_pump(c, both, 1000, &f, none);
            const crs::Layer *l = video_on(c, "map");
            const unsigned long long n = frames_on(c, "map");
            kept = kept && l && l->id() == id && l->params.visible && n > frames;
            frames = n;
        };
        still();
        both.set_hud_route(true, true, "", "");
        still();
        kept = kept && both.hud_feed() && video_on(c, "hud");
        both.set_hud_route(true, false, "no_route", "r");
        service_round(c);
        kept = kept && layers_on(c, "hud") == 0;
        still();
        both.set_hud(false);
        still();
        both.set_hud(true);
        still();
        ok("HR5 with the cluster's map: through the gate closed, open, closed, the HUD off and on, the cluster's layer "
           "the same one all along, shown, its frames going",
           kept && !both.hud_feed());

        const std::vector<uint8_t> newest = copy_atlas(4);
        gate_pump(c, both, 5, &newest, none);
        gate_pump(c, both, 500, nullptr, none);
        const bool dark = !draws_bright(c.gpu, "hud");
        both.set_hud_route(true, true, "", "");
        gate_pump(c, both, 1500, nullptr, none);
        ok("HR6 the gate open again, no frame since: the HUD's feed starts from the newest picture",
           dark && both.hud_feed() && video_on(c, "hud") && frames_on(c, "hud") > 0 && draws_bright(c.gpu, "hud"));
    }

    {   /* HR7 */
        Rig c(false, 6000, false, true, true, 480, 240);
        c.feed.reset();
        FeedConfig cc = fc;
        cc.socket = c.path;
        MapFeeds old(cc, false, true, 10);
        old.set_stream(true, false, Picture::Shown);
        const bool at_once = !!old.hud_feed();
        gate_pump(c, old, 2000, &f, none);
        old.set_hud_cam(cam, "ok");
        gate_pump(c, old, 300, &f, none);
        const crs::Layer *k = image_on(c, "hud");
        const FeedStatus o = old.status("d");
        ok("HR7 MapFeeds as before (no gate): the HUD's feed at once, the tall card with a camera alone at 258,62, hud_cam "
           "on, hud_card no_route, hud_map_when always",
           at_once && k && k->params.visible && k->params.rect.x == 258 && k->params.rect.y == 62 &&
               k->params.rect.w == 176 && k->params.rect.h == 128 && o.hud_state == "showing" && o.hud_why.empty() &&
               o.hud_cam == "on" && o.hud_card == "no_route" && o.hud_map_when == "always");
    }

    /* HR8: a HudRoute in Hold, the pass that closes it */
    HudRoute gate;
    int guiding = 1;
    bool closing = false, gone_then = false, why_then = false, nothing_then = false;
    const auto pass = [&](int64_t now) {
        const HudRoute::State was = gate.state();
        hud_route_pass(gate, feeds, now, true, true, guiding);
        if (was == HudRoute::Hold && gate.state() == HudRoute::None) {
            closing = true;
            gone_then = !feeds.hud_feed();
            why_then = feeds.status("d").hud_why == "no_route";
            service_round(b);
            nothing_then = layers_on(b, "hud") == 0;
        }
    };
    gate_pump(b, feeds, 5000, &f, pass);
    const bool on = gate.state() == HudRoute::On && feeds.hud_feed() && video_on(b, "hud") && st().hud_why.empty();
    guiding = 0;
    gate_pump(b, feeds, 29000, &f, pass);
    const bool held = gate.state() == HudRoute::Hold && feeds.hud_feed() && video_on(b, "hud");
    gate_pump(b, feeds, 2000, &f, pass);
    ok("HR8 the gate's pass (hud_route_pass) from Hold at its 30 s: the feed gone in the call, the first status after "
       "it no_route, nothing on the HUD before any status line",
       on && held && closing && gone_then && why_then && nothing_then);

    /* HR9: the HUD turned on in route before the gate's next pass */
    feeds.set_hud(false);
    const HudRoute::Out o9 = hud_route_pass(gate, feeds, b.now, true, true, 1);
    const bool closed_off = gate.state() == HudRoute::Off && !o9.open;
    logged_from(&seq, "");
    feeds.set_hud(true);
    const bool not_made = !feeds.hud_feed();
    service_round(b);
    const bool empty = layers_on(b, "hud") == 0 && !logged_from(&seq, "hud: on");
    b.now += 50;
    hud_route_pass(gate, feeds, b.now, true, true, 1);
    s = st();
    ok("HR9 route, the HUD off: Off and closed; the HUD on before the next pass: no feed made (nothing on the HUD, no "
       "\"hud: on\"); that pass: Soon, route_soon, hud_max_pct 100 kept",
       closed_off && not_made && empty && gate.state() == HudRoute::Soon && s.hud_why == "route_soon" &&
           s.hud_max_pct == 100 && !feeds.hud_feed());
    /* a feed closed before it connected leaves the last widest as it was */
    b.svc.reset();
    feeds.set_hud_route(true, true, "", "");
    for (int i = 0; i < 20; i++)
        feeds.poll(b.now += 5);
    const bool unconnected = feeds.hud_feed() && !feeds.hud_feed()->connected() && feeds.hud_feed()->hud_max() == 0;
    feeds.set_hud_route(true, false, "no_route", "r");
    ok("HR9 a HUD feed closed before it connected: hud_max_pct still the last connected one's (100)",
       unconnected && !feeds.hud_feed() && st().hud_max_pct == 100);
    b.start();

    {   /* HR10: the status line */
        TurnStatus turn;
        const auto line = [&](const FeedStatus &x) {
            return status_line(x, "top", "", std::string(), ",\"snapshot\":\"none\",\"snapshot_detail\":\"\"",
                               turn.fields(-1, 1000, json_escape));
        };
        const auto once = [](const std::string &l, const std::string &part) {
            const size_t at = l.find(part);
            return at != std::string::npos && l.find(part, at + 1) == std::string::npos;
        };
        const auto field = [](const std::string &l) {
            std::map<std::string, std::string> j;
            return parse_flat_json(l, &j) ? j["hud_map_when"] : std::string("(not parsed)");
        };
        hud_route_pass(gate, feeds, b.now, true, true, 1);
        const std::string route = line(st());
        MapFeeds plain(fc, false, false, 10);
        const std::string always = line(plain.status("d"));
        HudRoute g2;
        hud_route_pass(g2, feeds, b.now, false, true, 1);
        const std::string back = line(st());
        ok("HR10 the status line: \"hud_map_when\" once, right after \"hud_keep_shown\", before \"turn_card\": route after "
           "a pass in route, always by default and after a pass in always; parse_flat_json reads it back",
           once(route, ",\"hud_keep_shown\":0,\"hud_map_when\":\"route\",\"turn_card\":") &&
               once(route, "\"hud_map_when\"") && field(route) == "route" &&
               once(always, ",\"hud_keep_shown\":0,\"hud_map_when\":\"always\",\"turn_card\":") &&
               field(always) == "always" && once(back, ",\"hud_map_when\":\"always\",") && field(back) == "always");
    }

    {   /* HR11: the card with the gate */
        Rig c(false, 6000, false, true, true, 480, 240);
        c.feed.reset();
        FeedConfig cc = fc;
        cc.socket = c.path;
        MapFeeds one(cc, false, true, 10, true);
        one.set_stream(true, false, Picture::Shown);
        HudRoute g;
        int gd = 1;
        bool shut = false, feed_gone = false, no_route = false, cam_no_map = false, bare = false;
        const auto p11 = [&](int64_t now) {
            one.set_hud_cam(cam, "ok");   /* each pass, as the loop does, before the gate */
            const HudRoute::State was = g.state();
            hud_route_pass(g, one, now, true, true, gd);
            if (was == HudRoute::Hold && g.state() == HudRoute::None) {
                shut = true;
                feed_gone = !one.hud_feed();
                const FeedStatus x = one.status("d");
                no_route = x.hud_why == "no_route";
                cam_no_map = x.hud_cam == "no_map";
                service_round(c);
                bare = layers_on(c, "hud") == 0;
            }
        };
        gate_pump(c, one, 5000, &f, p11);
        const crs::Layer *k = image_on(c, "hud");
        const FeedStatus x = one.status("d");
        const bool card = k && k->params.rect.x == 258 && k->params.rect.y == 62 && k->params.rect.w == 176 &&
                          k->params.rect.h == 128 && video_on(c, "hud") && images_on(c, "hud") == 1 &&
                          layers_on(c, "hud") == 2 && x.hud_cam == "on" && x.hud_card == "no_route";
        gd = 0;
        gate_pump(c, one, 31000, &f, p11);
        ok("HR11 a camera alone, the gate open: the map and one card 176x128 at 258,62, hud_cam on, hud_card no_route; "
           "the pass that closes it (Hold to None): map and card gone in the call, the first status no_route, hud_cam "
           "no_map",
           card && shut && feed_gone && no_route && cam_no_map && bare);
    }

    {   /* HR12: a camera never opens the gate */
        Rig c(false, 6000, false, true, true, 480, 240);
        c.feed.reset();
        FeedConfig cc = fc;
        cc.socket = c.path;
        MapFeeds one(cc, false, true, 10, true);
        one.set_stream(true, false, Picture::Shown);
        HudRoute g;
        logged_from(&seq, "");
        bool never = true, hud_on = false;
        HudCam near = cam;
        std::vector<uint8_t> spare;
        for (int64_t t = 0; t < 600000; t += 250) {
            c.now += 250;
            spare.assign(f.begin(), f.end());
            one.offer(&spare, (uint64_t)c.now, c.now);
            near.m = 50 + (unsigned)((t / 250) % 400);
            one.set_hud_cam(near, "ok");
            hud_route_pass(g, one, c.now, true, true, 0);
            one.poll(c.now);
            service_round(c);
            never = never && !one.hud_feed() && layers_on(c, "hud") == 0 && g.state() == HudRoute::None;
            hud_on = hud_on || logged_from(&seq, "hud: on");
        }
        hud_on = hud_on || logged_from(&seq, "hud: on");
        ok("HR12 route, no route, a speed camera on every pass for 10 min: never a HUD feed, nothing on the HUD, no "
           "\"hud: on\"",
           never && !hud_on && one.status("d").hud_why == "no_route" && one.status("d").hud_cam == "no_map");
    }
}

/* The same against the real renderer: another app's effect layer shown on
 * the HUD beside the map, as a Cat Clusters HUD theme: shared, named; gone
 * again: "". */
static void hud_why_shared()
{
    const std::vector<uint8_t> f = phone_atlas(6);
    Rig b(false, 6000, false, true, true);
    b.feed.reset();
    FeedConfig fc;
    fc.socket = b.path;
    fc.video.level_bits = 0;
    MapFeeds feeds(fc, false, true, 10);
    feeds.set_stream(true, false, Picture::Shown);
    cr::Client theme("cat_clusters_hud", b.path);
    std::vector<uint8_t> spare;
    const auto pump = [&](int64_t ms) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (t % 65 == 0) {
                spare.assign(f.begin(), f.end());
                feeds.offer(&spare, (uint64_t)b.now, b.now);
            }
            if (t % 500 == 0)
                feeds.request_report();
            for (int round = 0, waits = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = (feeds.hud_feed() && feeds.hud_feed()->wants_write()) || theme.wants_write();
                const bool wait = scaling(feeds, b.now) && waits < 2000;
                if (wait) {
                    usleep(1000);
                    waits++;
                    round--;
                }
                feeds.poll(b.now);
                theme.poll(b.now);
                if (round > 0 && n <= 0 && !pending && !wait)
                    break;
            }
        }
    };
    pump(2000);
    ok("hud why, renderer: the HUD map alone: shown, \"\"",
       feeds.status("d").hud_state == "showing" && feeds.status("d").hud_why.empty() &&
           feeds.hud_feed()->report().find("of waze-on-cluster on hud") != std::string::npos);
    cr::LayerOptions lo;
    lo.target = "hud";
    lo.klass = "overlay";
    lo.z = 10;
    const uint32_t fx = theme.effect(lo, cr::EffectOptions{"#version 100\nvoid main(){gl_FragColor=vec4(0.0);}", "", 0});
    pump(1500);
    ok("hud why, renderer: a Cat Clusters HUD theme's layer shown on the HUD: shared, named",
       feeds.status("d").hud_state == "showing" && feeds.status("d").hud_why == "shared" &&
           feeds.status("d").hud_others == "cat_clusters_hud");
    theme.drop(fx);
    pump(1500);
    ok("hud why, renderer: its layer gone: \"\" again", feeds.status("d").hud_why.empty() &&
                                                         feeds.status("d").hud_others.empty());
    /* a client whose name holds " on hud, " (the renderer keeps any name),
     * its layer on the cluster's map: the HUD map still alone */
    cr::Client odd("x on hud, y", b.path);
    const auto pump_odd = [&](int64_t ms) {
        for (int64_t t = 0; t < ms; t += 250) {
            pump(250);
            for (int i = 0; i < 20; i++) {
                odd.poll(b.now);
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                ::poll(fds.data(), fds.size(), 0);
                b.svc->after_poll(fds, first, b.now);
            }
        }
    };
    lo.target = "map";
    lo.z = 0;
    lo.klass = "content";
    const uint32_t ox = odd.effect(lo, cr::EffectOptions{"#version 100\nvoid main(){gl_FragColor=vec4(0.0);}", "", 0});
    pump_odd(2000);
    const std::string rep = feeds.hud_feed()->report();
    ok("hud why, renderer: an app named \"x on hud, y\" shows a layer on the map: the HUD map alone, \"\"",
       ox && rep.find("of x on hud, y on map, content z 0: shown") != std::string::npos &&
           feeds.status("d").hud_state == "showing" && feeds.status("d").hud_why.empty() &&
           feeds.status("d").hud_others.empty());
}

/* The owner's night: the copy on the cluster, in a theme's window, while
 * the phone's stream is lost (woc started in the middle of it, the
 * phone's only keyframe missed): the cluster shows the copy, the HUD says
 * why it has no map. */
static void hud_why_with_copy()
{
    const std::vector<uint8_t> p1 = phone_atlas(1), c1 = copy_atlas(1);
    Two t(false, true, false);
    t.pump(2500, &p1, &c1);
    t.feeds->set_cluster_source(Source::Mirror, t.b.now);
    t.pump(1500, &p1, &c1);
    ok("hud why, the copy on the cluster: the HUD the phone's, shown: \"\"",
       t.st().state == "showing" && t.st().source == "mirror" && t.st().hud_state == "showing" && t.st().hud_why.empty());
    t.feeds->set_stream(Source::Phone, true, false, Picture::None);
    t.pump(500, nullptr, &c1);
    const FeedStatus s = t.feeds->status("decode", "Stream lost", "the stream arrives with nothing decoded since 00:17:55");
    ok("hud why: the copy showing on the cluster, the phone's stream lost: the HUD stream_lost with its detail, the "
       "cluster's line without the phone's reason",
       s.state == "showing" && s.source == "mirror" && s.reason.empty() && s.hud_state == "idle" &&
           s.hud_why == "stream_lost" && s.hud_reason == "Stream lost: the stream arrives with nothing decoded since 00:17:55");
    StatusLog sl;
    std::string line;
    FeedStatus before = t.st();
    before.hud_why = "";
    before.hud_state = "showing";
    sl.due(before, t.b.now, &line);
    ok("hud why: that change of the HUD's alone is logged, with its plain line",
       sl.due(s, t.b.now + 100, &line) &&
           line == "hud: the map not shown: stream_lost (Stream lost: the stream arrives with nothing decoded since 00:17:55)");
    t.feeds->set_stream(Source::Phone, true, false, Picture::Shown);
    t.pump(2500, &p1, &c1);
    ok("hud why: the phone's stream back (a new CarPlay session): the HUD shown again, the copy still on the cluster",
       t.st().hud_why.empty() && t.st().hud_state == "showing" && t.st().source == "mirror");
}

/* The HUD's layer settling: the phone's first picture (the layer hidden,
 * then asked to show) and each step of the HUD's size (the layer made
 * again) are reported, in the pass that does it, as no_picture, not as
 * stalled, and logged only if they last; a stall of a layer once shown is
 * still stalled. */
static void hud_why_settling()
{
    const std::vector<uint8_t> p1 = phone_atlas(1), c1 = copy_atlas(1);
    Two t(false, true, false);
    t.pump(1500, &p1, &c1);
    StatusLog sl;
    std::string line;
    int lines = 0;
    const auto logged = [&](const FeedStatus &s) {
        const bool due = sl.due(s, t.b.now, &line);
        lines += due;
        return due;
    };
    ok("hud settling: the HUD map shown, logged", t.st().hud_why.empty() && logged(t.st()) &&
                                                      line == "hud: the map shown");
    t.feeds->set_stream(Source::Phone, true, false, Picture::None);
    t.pump(1000, nullptr, &c1);
    FeedStatus s = t.st();
    ok("hud settling: the phone live, no picture: no_picture, not settling, logged",
       s.hud_why == "no_picture" && !s.hud_settling && logged(s) && line == "hud: the map not shown: no_picture");
    t.feeds->set_stream(Source::Phone, true, false, Picture::Shown);
    s = t.st();
    ok("hud settling: the phone's first picture, the same pass: no_picture settling, not stalled",
       s.hud_state == "idle" && s.hud_why == "no_picture" && s.hud_settling && !logged(s));
    int ms = 0;
    for (; ms < 300 && !t.st().hud_why.empty(); ms += 5)
        t.pump(5, &p1, &c1);
    s = t.st();
    ok("hud settling: then shown, logged once", s.hud_why.empty() && !s.hud_settling && ms < 300 && logged(s) &&
                                                   line == "hud: the map shown");
    lines = 0;
    bool stalled = false, held = true;
    for (unsigned pct : {60u, 65u, 70u, 75u}) {
        t.feeds->set_hud_width(pct);
        s = t.st();
        held = held && s.hud_why == "no_picture" && s.hud_settling;
        logged(s);   /* as main.cpp: the status in the pass that remade the layer */
        for (int i = 0; i < 60; i++) {
            t.pump(5, &p1, &c1);
            s = t.st();
            stalled = stalled || s.hud_why == "stalled";
            logged(s);
        }
    }
    ok("hud settling: each step of the HUD's size: no_picture settling in its pass, never stalled, nothing logged",
       held && !stalled && lines == 0 && t.st().hud_why.empty() && t.st().hud_width_pct == 75);
    t.pump(8000, nullptr, &c1);
    s = t.st();
    ok("hud settling: no frames for the layer once shown: stalled, logged at once",
       s.hud_why == "stalled" && !s.hud_settling && logged(s) && line == "hud: the map not shown: stalled");

    StatusLog hl;
    FeedStatus hs;
    hs.state = "showing";
    hs.target = "map";
    hs.hud_state = "showing";
    hs.hud_why = "";
    const int64_t t0 = 1000000;
    hl.due(hs, t0, &line);
    hs.hud_state = "idle";
    hs.hud_why = "no_picture";
    hs.hud_settling = true;
    ok("status log: the HUD's layer settling: waits kSettleMs, then logged",
       !hl.due(hs, t0 + 100, &line) && !hl.due(hs, t0 + 1000, &line) && hl.due(hs, t0 + 1100, &line) &&
           line == "hud: the map not shown: no_picture");
    hs.hud_state = "showing";
    hs.hud_why = "";
    hs.hud_settling = false;
    hl.due(hs, t0 + 1200, &line);
    hs.hud_state = "idle";
    hs.hud_why = "no_picture";
    hs.hud_settling = true;
    hl.due(hs, t0 + 2000, &line);
    hs.hud_settling = false;
    ok("status log: settling, then the same why not settling: logged at once",
       hl.due(hs, t0 + 2100, &line) && line == "hud: the map not shown: no_picture");
    hs.hud_state = "showing";
    hs.hud_why = "";
    hl.due(hs, t0 + 2200, &line);
    hs.hud_state = "idle";
    hs.hud_why = "no_picture";
    hs.hud_settling = true;
    hs.state = "idle";
    ok("status log: settling with a change of the cluster's state: logged at once",
       hl.due(hs, t0 + 2300, &line) && line == "hud: the map not shown: no_picture");
}

int main()
{
    signal(SIGPIPE, SIG_IGN);
    setvbuf(stdout, nullptr, _IONBF, 0);
    hosting();
    layers_hosting();
    hosted_wake();
    vpp_hosting();
    always_packed_map();
    old_renderer();
    renderer_changed();
    renderer_fresh_changed();
    renderer_hud_resized();
    unseen_map();
    turn_card();
    whole_in_host();
    cluster_sources();
    copy_back_no_standby();
    copy_standby_clean();
    vpp_standby();
    copy_host_rebuild();
    hud_turn_arrow();
    hud_arrow_with_copy();
    hud_arrow_refused();
    hud_cam_plate();
    hud_why();
    hud_route();
    hud_why_shared();
    hud_why_with_copy();
    hud_why_settling();
    Rig r;
    r.pump(100);
    const crs::Layer *l = r.map_layer();
    ok("connected: one contending content layer on the map target, covering the 1088x480 slot",
       l && l->target() == 0 && l->params.contend && l->params.klass == crs::Klass::Content && l->params.rect.x == 0 &&
           l->params.rect.y == 0 && l->params.rect.w == 1088 && l->params.rect.h == 480);
    ok("no frame yet: idle, and the slot is not asked for", r.st().state == "idle" && r.port.requests == 0);

    const std::vector<uint8_t> f1 = atlas(1);
    r.pump(20, &f1);
    ok("the first frame asks for the slot: starting", r.st().state == "starting" && r.port.requests == 1);
    r.pump(1100, &f1);
    crs::FakeGraph *g = r.gpu.graph("map");
    bool drawn = false;
    if (g)
        for (const auto &kv : g->shown.buffers)
            drawn = drawn || (kv.second.f == crs::TexFormat::R8 && kv.second.px == f1);
    ok("granted: showing, with the decoded frame in the slot's scene",
       r.st().state == "showing" && drawn && r.st().page.find("map — ") == 0);
    ok("the status line counts the frames handed over", r.st().page.find("15 frames/s") != std::string::npos);
    const std::string lost = "Stream lost";   /* until the layer stalls */
    ok("showing carries the stream's reason", r.feed->status("decode", lost).state == "showing" &&
                                                  r.feed->status("decode", lost).reason == lost &&
                                                  r.feed->status("decode", lost).stream_reason);

    r.port.steal(r.sc.targets[0]);
    r.pump(20, &f1);
    ok("the stock map takes the slot: starting, with that reason",
       r.st().state == "starting" && r.st().reason == "the stock map holds the slot");
    r.pump(2200, &f1);
    const crs::SlotInfo *ours = r.port.row(0x100, 0x010004f0), *stock = r.port.row(0x100, 0x01000101);
    ok("the map contends: it takes the stock map over and is shown, the stock map parked behind it",
       r.st().state == "showing" && r.port.requests == 2 && r.port.taken_over.size() == 1 &&
           r.port.taken_over[0] == 0x01000101 && ours && ours->map_status == 1 && stock && stock->map_status == 3);

    /* Many frames between two writes: only the newest is drawn. */
    const std::vector<uint8_t> f2 = atlas(2), f3 = atlas(3);
    std::vector<uint8_t> b2 = f2, b3 = f3;
    r.feed->offer(&b2, 2, r.now);
    r.feed->offer(&b3, 3, r.now);
    /* b2 takes the place of the frame sent last, whose buffer comes back. For b3, the returned buffer is
     * either an earlier frame's recycled buffer (when f2 went out via shared memory or a large socket buffer)
     * or a fresh buffer when f2 is still queued on the socket (client.h, frame()). Never a copy of f3. */
    ok("a frame is taken without a copy: an earlier frame's buffer comes back, then one of them or a new one",
       b2.size() == f2.size() && b3.size() == f3.size() && b2 == f1 && b3 != f3);
    r.pump(200);
    g = r.gpu.graph("map");
    bool newest = false, stale = false;
    for (const auto &kv : g->shown.buffers)
        if (kv.second.f == crs::TexFormat::R8) {
            newest = newest || kv.second.px == f3;
            stale = stale || kv.second.px == f2;
        }
    ok("frames faster than the writes: the newest is drawn", newest && !stale);

    const int releases = r.port.releases;
    r.pump(6100);
    ok("frames stop: idle after stall_ms", r.st().state == "idle");
    const std::string waiting = "Stream lost";
    ok("idle while the stream is live carries the stream's reason", r.feed->status("decode", waiting).reason == waiting);
    r.pump(2000);   /* the fade out, then the linger */
    ok("and the slot is released after the linger",
       r.port.releases > releases && !r.port.row(0x100, 0x010004f0));

    r.svc.reset();
    r.pump(100);
    ok("the renderer gone: starting while it may be starting", r.st().state == "starting" &&
                                                               r.st().reason == "waiting for the cluster renderer");
    r.pump(15000);
    ok("still gone 15 s on: an error the app shows", r.st().state == "error" &&
                                                     r.st().reason == "cluster renderer not reachable");
    r.start();
    r.pump(3000, &f1);
    ok("it comes back: the map layer made again, showing with the next frames",
       r.map_layer() && r.st().state == "showing");

    /* the governor counts evidence seen while writes go */
    r.svc->compositor().governor().activity(r.now);
    r.svc->compositor().governor().evidence(crs::Evidence::LinkStall, r.now);
    r.svc->compositor().governor().evidence(crs::Evidence::LinkStall, r.now);
    r.pump(100, &f1);
    ok("a lowered shared upload cap shows on the status line",
       r.st().page.find("upload cap 5000 KB/s") != std::string::npos);
    ok("the status carries the cap and why",
       r.st().upload_cap_kb == 5000 && r.st().upload_reason.find("lowered from 5500 KB/s") == 0 &&
           r.st().upload_reason.find("heartbeat replies silent") != std::string::npos);
    /* A minute of healthy upload raises it back to the ceiling, which the
     * status line leaves out. */
    for (int s = 0; s < 62; s++) {
        r.svc->compositor().governor().activity(r.now);
        r.pump(1000, &f1);
    }
    ok("back at the ceiling after healthy upload: the cap leaves the status line, its reason stays",
       r.st().upload_cap_kb == 5500 && r.st().page.find("upload cap") == std::string::npos &&
           r.st().upload_reason.find("raised from 5000 KB/s") == 0);
    /* the stream's liveness drives the layer, whatever the frames do */
    const int before = r.port.releases;
    r.feed->set_stream(false, false, Picture::Shown);
    r.pump(2000, &f1);   /* the fade out, then the linger */
    stock = r.port.row(0x100, 0x01000101);
    ok("the stream not live: the layer hidden, idle, and the slot released, the parked stock map shown",
       r.map_layer() && !r.map_layer()->params.visible && r.st().state == "idle" && r.port.releases > before &&
           !r.port.row(0x100, 0x010004f0) && stock && stock->map_status == 1);
    ok("and no stream reason", r.feed->status("decode", waiting).reason.empty());
    r.feed->set_stream(true, false, Picture::Shown);
    r.pump(1200, &f1);
    ok("live again: visible and showing with the frames", r.map_layer()->params.visible && r.st().state == "showing");
    r.feed->set_stream(true, true, Picture::Blank);
    r.pump(100, &f1);
    ok("frozen: hidden, and the status says why",
       !r.map_layer()->params.visible && r.st().state == "frozen" && r.st().reason == "the phone's cluster stream froze");
    r.feed->set_stream(true, false, Picture::Shown);
    r.pump(1200, &f1);
    ok("no longer frozen: shown again", r.map_layer()->params.visible && r.st().state == "showing");

    Rig h;
    h.feed->set_stream(false, false, Picture::None);
    h.svc.reset();
    h.start();
    h.pump(3000, &f1);
    ok("a layer made while the stream is not live is hidden: idle, the slot not asked for",
       h.map_layer() && !h.map_layer()->params.visible && h.st().state == "idle" && h.port.requests == 0);

    /* The stream's own pictures, from a stream start with the stock map up. */
    std::vector<uint8_t> black(1088 * 720, 128);
    std::fill(black.begin(), black.begin() + 1088 * 480, 16);
    Rig b(true, 60000);
    b.port.stock_map(0x100, 0x01000101);
    b.pump(100);
    ok("blank start: live, no frame yet: idle, no reason, the slot not asked for",
       b.st().state == "idle" && b.st().reason.empty() && b.port.requests == 0);
    b.pump(2000, &black, 20);   /* the car's start: about 100 blank frames in 2 s */
    b.pump(60000);              /* then a pause */
    const crs::SlotInfo *stock_b = b.port.row(0x100, 0x01000101);
    ok("blank start: the burst and a minute's pause never ask for the slot; the stock map stays",
       b.port.requests == 0 && !b.port.row(0x100, 0x010004f0) && stock_b && stock_b->map_status == 1 &&
           b.map_layer() && !b.map_layer()->params.visible);
    ok("blank start: idle, and the app told it waits for the phone's map",
       b.st().state == "idle" && b.st().reason == MapFeed::kWaiting && !b.st().stream_reason &&
           b.st().reason == "Waiting for the phone's map");
    ok("blank start: a lost stream's reason comes first",
       b.feed->status("decode", lost).reason == lost && b.feed->status("decode", lost).stream_reason);
    b.pump(5, &f1);   /* one non-blank frame, then nothing */
    b.pump(1500);
    g = b.gpu.graph("map");
    drawn = false;
    if (g)
        for (const auto &kv : g->shown.buffers)
            drawn = drawn || (kv.second.f == crs::TexFormat::R8 && kv.second.px == f1);
    stock_b = b.port.row(0x100, 0x01000101);
    ok("first picture: the slot asked for once, the stock map taken over, that frame shown",
       b.st().state == "showing" && drawn && b.port.requests == 1 && b.port.taken_over.size() == 1 && stock_b &&
           stock_b->map_status == 3);
    for (int spell = 0; spell < 6; spell++) {
        b.pump(9000, &black, 1000);   /* a blank frame a second for 9 s */
        b.pump(5, &f1);
    }
    ok("blank spells of 9 s between pictures: showing throughout, the slot not asked for again",
       b.st().state == "showing" && b.port.requests == 1 && b.map_layer()->params.visible);
    const int rel_b = b.port.releases;
    b.pump(5, &black);   /* one blank frame, then nothing */
    b.pump(9900);
    ok("one blank frame, then nothing: the map stays until blank_ms",
       b.st().state == "showing" && b.port.releases == rel_b);
    b.pump(2500);   /* blank_ms, then the fade out and the linger */
    stock_b = b.port.row(0x100, 0x01000101);
    ok("blank for blank_ms: hidden, the slot given back, the stock map shown, the app told it waits for the phone's map",
       !b.map_layer()->params.visible && b.port.releases > rel_b && !b.port.row(0x100, 0x010004f0) && stock_b &&
           stock_b->map_status == 1 && b.st().state == "idle" && b.st().reason == MapFeed::kWaiting);
    b.pump(5, &f1);
    b.pump(1500);
    ok("the next picture takes the slot again", b.st().state == "showing" && b.port.requests == 2);

    Rig fz(true, 60000);
    fz.port.stock_map(0x100, 0x01000101);
    fz.pump(31000, &black, 65);   /* blank at 15 fps from the start */
    ok("blank at full rate from the start: frozen after 30 s, the slot never asked for",
       fz.st().state == "frozen" && fz.port.requests == 0 && !fz.map_layer()->params.visible);

    Rig lf(true, 60000);
    lf.live_stall_ms = 6000;
    lf.port.stock_map(0x100, 0x01000101);
    lf.pump(100);
    bool every = true;
    for (int k = 0; k < 3; k++) {
        lf.pump(5, &f1);   /* one frame, then nothing for 10 s */
        lf.pump(1500);
        every = every && lf.st().state == "showing" && lf.map_layer()->params.visible;
        lf.pump(8500);
        every = every && lf.st().state == "idle";
    }
    ok("live through a recent frame: a static map's frame every 10 s is shown each time it makes the stream live",
       every && lf.port.requests == 3);

    Rig nl(true, 60000);
    nl.port.stock_map(0x100, 0x01000101);
    nl.pump(1500, &f1);
    ok("reconnect: the first stream shows", nl.st().state == "showing" && nl.port.requests == 1);
    uint64_t seq = 0;
    std::vector<std::string> lines;
    cld::log_lines_since(&seq, &lines);
    lines.clear();
    nl.live = false;   /* the connection ends */
    nl.pump(2000);
    nl.pump(5, &f1);   /* the ended stream's last frame, still on its way */
    nl.pump(200, &black, 20);
    nl.pump(3500);
    nl.live = true;   /* the next connection */
    nl.pump(1500);
    const crs::SlotInfo *stock_nl = nl.port.row(0x100, 0x01000101);
    ok("reconnect: a frame decoded after the end, the next stream live seconds later: idle, hidden, the stock map shown",
       nl.st().state == "idle" && nl.st().reason.empty() && !nl.map_layer()->params.visible &&
           nl.port.requests == 1 && stock_nl && stock_nl->map_status == 1);
    cld::log_lines_since(&seq, &lines);
    int not_live = 0;
    for (const std::string &line : lines)
        not_live += line.find("cluster stream is not live") != std::string::npos;
    ok("reconnect: the stream ending is logged once, whatever frames still come", not_live == 1);
    nl.live = false;
    nl.pump(2000);
    nl.pump(5, &f1);
    nl.pump(500);
    nl.live = true;   /* a new stream's first frame, decoded before its connection is read */
    nl.pump(1500);
    ok("reconnect: a frame decoded just before the stream is live takes the slot",
       nl.st().state == "showing" && nl.port.requests == 2);

    StatusLog sl;
    FeedStatus a;
    a.state = "showing";
    a.target = "map";
    a.page = "map — 15 frames/s";
    int64_t t = 1000000;
    ok("status log: the first status", sl.due(a, t));
    a.page = "map — 14 frames/s";
    a.upload_cap_kb = 5500;
    a.upload_reason = "slow flushes";
    ok("status log: not for the page or the upload cap", !sl.due(a, t));
    a.reason = "Stream lost";
    a.stream_reason = true;
    ok("status log: the stream's reason", sl.due(a, t));
    a.reason.clear();
    a.stream_reason = false;
    ok("status log: the stream whole again within 10 s waits", !sl.due(a, t + 2000));
    a.reason = "Stream lost";
    a.stream_reason = true;
    ok("status log: so does its next loss; the logged reason is the same, nothing to log",
       !sl.due(a, t + 4000) && !sl.due(a, t + 10000));
    a.reason.clear();
    a.stream_reason = false;
    ok("status log: a change still standing 10 s after the last such line is logged",
       !sl.due(a, t + 9000) && sl.due(a, t + 10500));
    a.state = "idle";
    a.reason = "Stream lost";
    a.stream_reason = true;
    ok("status log: a state change is logged at once, with its reason", sl.due(a, t + 11000));
    a.state = "starting";
    a.reason = "the stock map holds the slot";
    a.stream_reason = false;
    ok("status log: a state and reason", sl.due(a, t + 11100));
    ok("status log: the same again is not", !sl.due(a, t + 11200));
    a.reason = "another app holds the slot";
    ok("status log: a reason of the feed's own alone, at once", sl.due(a, t + 11300));
    a.target = "panel";
    ok("status log: a target alone", sl.due(a, t + 11400));
    std::string hud_line = "x";
    ok("status log: the HUD off throughout: no HUD line", !sl.due(a, t + 11500, &hud_line) && hud_line.empty());

    /* the HUD's state and why */
    StatusLog hl;
    FeedStatus hs;
    hs.state = "showing";
    hs.target = "map";
    hs.hud_state = "showing";
    hs.hud_why = "";
    ok("status log: the first status with the HUD's map shown: its plain line",
       hl.due(hs, t, &hud_line) && hud_line == "hud: the map shown");
    ok("status log: the same again: nothing", !hl.due(hs, t + 100, &hud_line) && hud_line.empty());
    hs.hud_state = "idle";
    hs.hud_why = "stream_lost";
    hs.hud_reason = "Stream lost: the stream arrives with nothing decoded since 10:53:34";
    ok("status log: a change of the HUD's alone (the cluster as it was): at once, with its plain line",
       hl.due(hs, t + 200, &hud_line) &&
           hud_line == "hud: the map not shown: stream_lost (Stream lost: the stream arrives with nothing decoded since "
                       "10:53:34)");
    hs.hud_reason = "Stream lost: the decoder gave up its sequence at 10:54:00 and waits for a keyframe";
    ok("status log: the HUD's reason alone: not logged", !hl.due(hs, t + 300, &hud_line) && hud_line.empty());
    hs.hud_why = "no_phone_stream";
    hs.hud_reason.clear();
    ok("status log: the HUD's why alone, its state the same: logged at once",
       hl.due(hs, t + 400, &hud_line) && hud_line == "hud: the map not shown: no_phone_stream");
    hs.hud_state = "starting";
    hs.hud_why = "no_phone_stream";
    ok("status log: the HUD's state alone: logged", hl.due(hs, t + 500, &hud_line) &&
                                                       hud_line == "hud: the map not shown: no_phone_stream");
    hs.hud_state = "showing";
    hs.hud_why = "";
    ok("status log: the HUD's map shown again", hl.due(hs, t + 600, &hud_line) && hud_line == "hud: the map shown");
    hs.hud_why = "shared";
    hs.hud_others = "cat_clusters_hud";
    ok("status log: shown, then shared: logged (the first such change)",
       hl.due(hs, t + 700, &hud_line) &&
           hud_line == "hud: the map shown, with layers of cat_clusters_hud on the HUD too (shared)");
    hs.hud_why = "";
    hs.hud_others.clear();
    ok("status log: shared, then shown alone within 10 s: waits", !hl.due(hs, t + 5000, &hud_line) && hud_line.empty());
    ok("status log: ... logged 10 s after the last such line",
       !hl.due(hs, t + 10600, &hud_line) && hl.due(hs, t + 10700, &hud_line) && hud_line == "hud: the map shown");
    hs.hud_why = "shared";
    hs.hud_others = "cat_clusters_hud";
    ok("status log: shared again at once: waits", !hl.due(hs, t + 10800, &hud_line));
    hs.hud_state = "idle";
    hs.hud_why = "stalled";
    ok("status log: a change to not shown is not held by it", hl.due(hs, t + 10900, &hud_line) &&
                                                                  hud_line == "hud: the map not shown: stalled");
    hs.state = "idle";
    ok("status log: the cluster's state alone: logged, no HUD line", hl.due(hs, t + 11000, &hud_line) && hud_line.empty());
    hs.hud_state = "off";
    hs.hud_why = "off";
    ok("status log: the HUD off: logged, its line", hl.due(hs, t + 11100, &hud_line) &&
                                                       hud_line == "hud: the map not shown: off");

    guide_hold();
    show_off();
    only_what_is_needed();
    hud_and_cluster_share();
    {   /* (its own scope: the names of the rest of main) */
    /* ---- MapFeeds: the cluster, and the HUD's copy when it is on ---- */
    Rig b(false, 6000, false, true, true);
    b.feed.reset();   /* the rig's single feed is not used here */
    b.sc.targets[2].share = true;
    b.start();
    FeedConfig bfc;
    bfc.socket = b.path;
    bfc.video.level_bits = 0;
    MapFeeds feeds(bfc, true, false, 10);
    feeds.set_stream(true, false, Picture::Shown);
    std::vector<uint8_t> bspare, boffered;
    bool hud_asked = false;
    /* vary: each frame differs from the one before (a moving map); a frame
     * the same as the last offered goes as a repeat, as the producer hands
     * it over */
    const auto bpump = [&](int64_t ms, const std::vector<uint8_t> *frame, bool vary = false) {
        for (int64_t t = 0; t < ms; t += 5) {
            b.now += 5;
            if (frame && t % 65 == 0) {
                bspare.assign(frame->begin(), frame->end());
                if (vary)
                    bspare[(size_t)(t / 65) % 1088] ^= 0x80;
                if (bspare == boffered) {
                    feeds.repeat((uint64_t)b.now, b.now);
                } else {
                    boffered = bspare;
                    feeds.offer(&bspare, (uint64_t)b.now, b.now);
                }
            }
            for (int round = 0; round < 400; round++) {
                std::vector<pollfd> fds;
                const size_t first = b.svc->poll_fds(&fds);
                const int n = ::poll(fds.data(), fds.size(), 0);
                b.port.tick(b.now);
                b.svc->after_poll(fds, first, b.now);
                const bool pending = (feeds.cluster() && feeds.cluster()->wants_write()) || (feeds.hud_feed() && feeds.hud_feed()->wants_write());
                const bool busy = scaling(feeds, b.now);
                if (busy)
                    usleep(1000);
                feeds.poll(b.now);
                hud_asked = hud_asked || b.svc->slots().requested(2);
                if (round > 0 && n <= 0 && !pending && !busy)
                    break;
            }
        }
    };
    const auto layer_on = [&](int target) -> const crs::Layer * {
        for (const crs::Layer *x : b.svc->compositor().layers())
            if (x->target() == target)
                return x;
        return nullptr;
    };
    const auto shown_r8 = [&](const char *target, const std::vector<uint8_t> &px) {
        crs::FakeGraph *g = b.gpu.graph(target);
        bool on = false;
        if (g)
            for (const auto &kv : g->shown.buffers)
                on = on || (kv.second.f == crs::TexFormat::R8 && kv.second.px == px);
        return on;
    };
    bpump(1500, &f1);
    ok("HUD off (the default): the map on the cluster, no HUD feed, layer or request",
       layer_on(0) && shown_r8("map", f1) && !feeds.hud_feed() && !layer_on(2) && !hud_asked &&
           feeds.status("decode").state == "showing" && feeds.status("decode").hud_state == "off" && !feeds.status("decode").hud);
    ok("HUD off: no hud scene ever published", !b.gpu.graph("hud"));

    feeds.set_hud(true);
    bpump(1500, &f1);
    /* the HUD shows the map smaller: its frame is scaled on the head unit */
    AtlasScaler ref;
    std::vector<uint8_t> f1_hud;
    ref.configure(1088, 480, 452, 200, 2);   /* FeedConfig::scaled_level_bits */
    ref.set_corner_radius(200 / 12);         /* FeedConfig::hud_round_corners */
    ref.set_black_background(true);          /* FeedConfig::hud_black_background */
    ref.scale(f1.data(), &f1_hud);
    const crs::Layer *bh = layer_on(2);
    ok("HUD on: a layer on each target, the frame on the cluster whole and on the HUD scaled to 452x200, showing",
       layer_on(0) && bh && shown_r8("map", f1) && shown_r8("hud", f1_hud) && feeds.status("decode").state == "showing" &&
           feeds.status("decode").hud_state == "showing" && feeds.status("decode").target == "map");
    ok("HUD on: its map fitted inside its 800x480 scene",
       bh && bh->params.rect.w <= 800 && bh->params.rect.h <= 480 && bh->params.rect.x + bh->params.rect.w <= 800);
    {
        const uint64_t before = feeds.hud_feed()->scaled_frames();
        bpump(2000, &f2, true);
        const uint64_t scaled = feeds.hud_feed()->scaled_frames() - before;
        char name[160];
        std::snprintf(name, sizeof name, "HUD on: at most 10 frames a second while the cluster takes 15 (%llu in 2 s)",
                      (unsigned long long)scaled);
        ok(name, scaled >= 15 && scaled <= 21);
        /* one more frame right after a HUD frame went, then none: it is not
         * due yet, and still reaches the HUD */
        const auto hud_px = [&]() {
            crs::FakeGraph *g = b.gpu.graph("hud");
            std::vector<uint8_t> px;
            if (g)
                for (const auto &kv : g->shown.buffers)
                    if (kv.second.f == crs::TexFormat::R8)
                        px = kv.second.px;
            return px;
        };
        const std::vector<uint8_t> before_last = hud_px(), f3 = atlas(3);
        bspare.assign(f3.begin(), f3.end());
        boffered = f3;
        feeds.offer(&bspare, (uint64_t)b.now, b.now);
        bpump(600, nullptr);
        ok("HUD on: the newest frame, offered between two HUD frames, reaches the HUD once the stream stops",
           shown_r8("map", f3) && !before_last.empty() && hud_px() != before_last);
        const uint64_t still_from = feeds.hud_feed()->scaled_frames();
        bpump(8000, &f3);   /* past the layers' stall_ms (6 s) */
        const crs::Layer *hs = layer_on(2);
        std::string why;
        ok("HUD on, a still map: the same frame not scaled again, the HUD layer kept fed past its stall time",
           feeds.hud_feed()->scaled_frames() == still_from && shown_r8("map", f3) && hs &&
               b.svc->compositor().state(hs->id(), &why) == crs::LayerState::Shown &&
               feeds.status("decode").hud_state == "showing");
    }


    /* ---- the HUD map's size ---- */
    const crs::Layer *hl = layer_on(2);
    const unsigned default_w = hl ? hl->params.rect.w : 0;
    ok("the default HUD map is the kit's fitted box, narrower than the HUD", hl && default_w > 0 && default_w < 800);
    feeds.set_hud_width(100);
    bpump(300, &f2);
    hl = layer_on(2);
    ok("100 %: held to the widest, 85 % (680x300), the picture's shape kept, centred",
       hl && hl->params.rect.w == 680 && hl->params.rect.h == 300 && hl->params.rect.x == 60 && hl->params.rect.y == 90 &&
           feeds.status("decode").hud_width_pct == 85 && feeds.status("decode").hud_max_pct == 85);
    ok("100 %: the feeds' status says 100 % as asked", feeds.status("decode").hud_width_asked == 100);
    feeds.set_hud_offset(100, 0);
    bpump(300, &f2);
    ok("a place past the HUD's edge: held at 60 px, the feeds' status says the 100 px as asked",
       feeds.status("decode").hud_offset_x == 60 && feeds.status("decode").hud_x_asked == 100 &&
           feeds.status("decode").hud_y_asked == 0);
    feeds.set_hud_offset(0, 0);
    bpump(300, &f2);
    feeds.set_hud_width(40);
    bpump(300, &f2);
    hl = layer_on(2);
    ok("40 %: resized live, centred", hl && hl->params.rect.w == 320 && hl->params.rect.h == 140 &&
                                      hl->params.rect.x == 240 && hl->params.rect.y == 169);
    /* the frame goes at the size it is shown: 320x140, 67,200 B instead of 783,360 */
    crs::FakeGraph *g40 = b.gpu.graph("hud");
    bool small = false;
    if (g40)
        for (const auto &kv : g40->shown.buffers)
            small = small || (kv.second.f == crs::TexFormat::R8 && kv.second.px.size() == 320u * 210);
    ok("40 %: the HUD's texture is the scaled frame, 320x140 (67,200 B)", small);
    ok("the size leaves the cluster's map alone", layer_on(0) && layer_on(0)->params.rect.w == 1088);
    feeds.set_hud(false);
    bpump(2500, &f2);
    ok("HUD off again: its layer gone, the cluster's map as it was", !layer_on(2) && layer_on(0) && shown_r8("map", f2));
    ok("HUD off: the HUD's widest not known, the size as set", feeds.status("decode").hud_max_pct == 0 &&
       feeds.status("decode").hud_width_pct == 40);
    feeds.set_hud(true);
    bpump(2500, &f2);
    ok("a HUD feed made later takes the size", layer_on(2) && layer_on(2)->params.rect.w == 320);
    feeds.set_hud_width(0);
    bpump(300, &f2);
    ok("0: back to the default box", layer_on(2) && layer_on(2)->params.rect.w == default_w);

    /* ---- where the HUD map is ---- */
    feeds.set_hud_width(40);
    bpump(300, &f2);
    const crs::Layer *at40 = layer_on(2);
    const uint32_t ref40 = at40 ? at40->id() : 0;
    feeds.set_hud_offset(100, -50);
    bpump(300, &f2);
    hl = layer_on(2);
    ok("moved: 100 right, 50 up from the centre (240,169 -> 340,119)", hl && hl->params.rect.x == 340 && hl->params.rect.y == 119 &&
                                                                          hl->params.rect.w == 320 && hl->params.rect.h == 140);
    ok("moved: the same layer, only its place changed (no new texture)", hl && hl->id() == ref40);
    ok("moved: the status carries the offset", feeds.status("decode").hud_offset_x == 100 && feeds.status("decode").hud_offset_y == -50);
    feeds.set_hud_offset(800, 800);
    bpump(300, &f2);
    hl = layer_on(2);
    ok("moved too far: held inside the HUD (its bottom right corner)",
       hl && hl->params.rect.x + hl->params.rect.w == 800 && hl->params.rect.y + hl->params.rect.h >= 479 && hl->params.rect.y + hl->params.rect.h <= 480);
    ok("moved too far: the offset reported as far as it goes (240,170 for 320x140)",
       feeds.status("decode").hud_offset_x == 240 && feeds.status("decode").hud_offset_y == 170);
    feeds.set_hud_offset(-800, -800);
    bpump(300, &f2);
    hl = layer_on(2);
    ok("moved too far the other way: the top left corner", hl && hl->params.rect.x == 0 && hl->params.rect.y == 0);
    feeds.set_hud_offset(-30, 20);
    feeds.set_hud_width(60);
    bpump(300, &f2);
    hl = layer_on(2);
    ok("resized while moved: the new size, still moved (60 %: 480x211 centred at 160,134, so 130,154)",
       hl && hl->params.rect.w == 480 && hl->params.rect.x == 130 && hl->params.rect.y == 154);
    feeds.set_hud_offset(200, 0);
    feeds.set_hud_width(85);
    bpump(300, &f2);
    feeds.set_hud_width(40);
    bpump(300, &f2);
    hl = layer_on(2);
    ok("moved, made larger (held to 60 px) and smaller again: back where it was asked (240+200 = 440)",
       hl && hl->params.rect.x == 440 && feeds.status("decode").hud_offset_x == 200);
    feeds.set_hud_offset(-30, 20);
    feeds.set_hud_width(60);
    bpump(300, &f2);
    ok("the offset leaves the cluster's map alone", layer_on(0) && layer_on(0)->params.rect.x == 0 && layer_on(0)->params.rect.y == 0);
    feeds.set_hud_offset(0, 0);
    feeds.set_hud_width(0);

    /* ---- the HUD map over BMW's pop-ups ---- */
    bpump(300, &f2);
    ok("by default the HUD map gives way (its layer's yield 1)",
       layer_on(2) && layer_on(2)->params.yield && !feeds.status("decode").hud_keep_shown);
    b.port.stock_map(0x322, 0x01000251);   /* the media source list on the HUD */
    bpump(300, &f2);
    ok("by default: a list on the HUD releases the HUD map",
       b.svc->slots().status(2).state == crs::TargetState::Waiting);
    const uint32_t yield_ref = layer_on(2) ? layer_on(2)->id() : 0;
    feeds.set_hud_keep_shown(true);
    bpump(2500, &f2);
    ok("kept shown: the same layer with yield 0, shown over the list, the status says so",
       layer_on(2) && layer_on(2)->id() == yield_ref && !layer_on(2)->params.yield &&
           b.svc->slots().status(2).state == crs::TargetState::Shown && feeds.status("decode").hud_keep_shown);
    ok("kept shown: the cluster's map layer untouched", layer_on(0) && layer_on(0)->params.yield);
    feeds.set_hud(false);
    bpump(2500, &f2);
    feeds.set_hud(true);
    bpump(2500, &f2);
    ok("a HUD feed made later keeps it shown", layer_on(2) && !layer_on(2)->params.yield &&
                                                 b.svc->slots().status(2).state == crs::TargetState::Shown);
    feeds.set_hud_keep_shown(false);
    bpump(300, &f2);
    ok("giving way again: released for the list", layer_on(2) && layer_on(2)->params.yield &&
                                                     b.svc->slots().status(2).state == crs::TargetState::Waiting);
    b.port.stock_unmap(0x322, 0x01000251);
    bpump(2500, &f2);
    ok("the list gone: the HUD map shown again", b.svc->slots().status(2).state == crs::TargetState::Shown);

    /* ---- where the map shows: the cluster, the HUD, both, neither ---- */
    {
        const std::vector<uint8_t> f4 = atlas(4), f5 = atlas(5);
        feeds.set_cluster(false);
        bool map_asked = false;
        for (int k = 0; k < 100; k++) {   /* the map's linger (1.5 s) and fade first */
            bpump(50, &f4, true);
            map_asked = map_asked || (k > 50 && b.svc->slots().requested(0));
        }
        FeedStatus st = feeds.status("decode");
        ok("the HUD alone: no cluster feed or map layer, the map target let go, the HUD showing, status off/on",
           !feeds.cluster() && !layer_on(0) && !map_asked && layer_on(2) && feeds.wants_frames() && st.state == "off" &&
               !st.cluster && st.hud && st.hud_state == "showing");
        const uint64_t alone_from = feeds.hud_feed()->scaled_frames();
        bpump(2000, &f4, true);
        const uint64_t alone = feeds.hud_feed()->scaled_frames() - alone_from;
        char name[160];
        std::snprintf(name, sizeof name, "the HUD alone: its frames taken without a copy, at most 10 a second (%llu in 2 s)",
                      (unsigned long long)alone);
        ok(name, alone >= 15 && alone <= 21);
        feeds.set_hud(false);
        bpump(2500, &f4, true);
        st = feeds.status("decode");
        ok("neither: no feed, no layer, no frames wanted, status off/off",
           !feeds.cluster() && !feeds.hud_feed() && !layer_on(0) && !layer_on(2) && !feeds.wants_frames() &&
               st.state == "off" && st.hud_state == "off" && !st.cluster && !st.hud);
        bspare.assign(f4.begin(), f4.end());
        feeds.offer(&bspare, 1, b.now);
        ok("neither: an offered frame goes nowhere", !layer_on(0) && !layer_on(2));
        feeds.set_cluster(true);
        bpump(1500, &f5);
        ok("the cluster on again: its layer back, the next frame shown, the HUD still off",
           layer_on(0) && shown_r8("map", f5) && !layer_on(2) && feeds.status("decode").state == "showing" &&
               feeds.wants_frames());
        feeds.set_hud(true);
        bpump(1500, &f5);
        ok("both again: the HUD's layer back beside the cluster's", layer_on(0) && layer_on(2) &&
                                                                     feeds.status("decode").hud_state == "showing");
        feeds.set_cluster(false);
        feeds.set_cluster(true);
        bpump(1500, &f5);
        ok("the cluster off and on with the HUD on: both shown, the HUD kept", layer_on(0) && layer_on(2) && shown_r8("map", f5));
    }

    /* ---- repeats: a still map costs nothing on either target ---- */
    {
        /* frames whole, and every frame the renderer counted (whole, repeats
         * and the frames they superseded) */
        const auto counted = [&](int target, unsigned long long *whole) {
            unsigned long long n[4] = {};
            if (const crs::Layer *l = layer_on(target))
                std::sscanf(l->stats().c_str(), "%llu sent, %llu unchanged, %llu within threshold, %llu superseded",
                            &n[0], &n[1], &n[2], &n[3]);
            *whole = n[0];
            return n[0] + n[1] + n[2] + n[3];
        };
        const auto shown = [&](int target) {
            const crs::Layer *l = layer_on(target);
            std::string why;
            return l && b.svc->compositor().state(l->id(), &why) == crs::LayerState::Shown;
        };
        const auto hud_r8 = [&]() {
            std::vector<uint8_t> px;
            if (crs::FakeGraph *g = b.gpu.graph("hud"))
                for (const auto &kv : g->shown.buffers)
                    if (kv.second.f == crs::TexFormat::R8)
                        px = kv.second.px;
            return px;
        };
        const std::vector<uint8_t> f6 = atlas(6), f7 = atlas(7);
        bpump(1500, &f6);
        unsigned long long cw0, hw0;
        const unsigned long long c0 = counted(0, &cw0), h0 = counted(2, &hw0);
        const uint64_t s0 = feeds.hud_feed()->scaled_frames();
        const std::vector<uint8_t> still_hud = hud_r8();
        bpump(8000, &f6);   /* repeats only, past the layers' stall_ms (6 s) */
        unsigned long long cw1, hw1;
        const unsigned long long c1 = counted(0, &cw1), h1 = counted(2, &hw1);
        const uint64_t s1 = feeds.hud_feed()->scaled_frames();
        char name[200];
        std::snprintf(name, sizeof name,
                      "both, a still map: repeats keep both layers shown past stall_ms, no frame whole and none scaled "
                      "(cluster %llu, HUD %llu counted in 8 s)",
                      c1 - c0, h1 - h0);
        ok(name, cw1 == cw0 && hw1 == hw0 && s1 == s0 && c1 - c0 >= 100 && h1 - h0 >= 100 && shown(0) && shown(2) &&
                     shown_r8("map", f6) && hud_r8() == still_hud && feeds.status("decode").state == "showing" &&
                     feeds.status("decode").hud_state == "showing");
        bpump(2000, &f7, true);   /* moving */
        unsigned long long cw2, hw2;
        const unsigned long long c2 = counted(0, &cw2);
        counted(2, &hw2);
        const uint64_t s2 = feeds.hud_feed()->scaled_frames();
        std::snprintf(name, sizeof name,
                      "still, then moving: the HUD scales at most 10 a second (%llu in 2 s) and is written (%llu), "
                      "the cluster keeps its rate (%llu frames in 2 s, %llu in 2 s still)",
                      (unsigned long long)(s2 - s1), hw2 - hw1, c2 - c1, (c1 - c0) / 4);
        ok(name, s2 - s1 >= 15 && s2 - s1 <= 21 && hw2 - hw1 >= 5 && hud_r8() != still_hud && cw2 - cw1 >= 25 &&
                     c2 - c1 + 3 >= (c1 - c0) / 4 && shown(0) && shown(2));

        /* the HUD alone, from both with a still map: its picture kept, and
         * repeats of its last scaled frame */
        bpump(1500, &f6);
        feeds.set_cluster(false);
        bpump(2500, &f6);
        unsigned long long hw3;
        const unsigned long long h3 = counted(2, &hw3);
        const uint64_t s3 = feeds.hud_feed()->scaled_frames();
        bpump(8000, &f6);
        unsigned long long hw4;
        const unsigned long long h4 = counted(2, &hw4);
        ok("the HUD alone, a still map: repeats keep it shown past stall_ms, no frame whole and none scaled",
           !layer_on(0) && hw4 == hw3 && h4 - h3 >= 100 && feeds.hud_feed()->scaled_frames() == s3 && shown(2) &&
               feeds.status("decode").hud_state == "showing");
        bpump(2000, &f7, true);
        const uint64_t s5 = feeds.hud_feed()->scaled_frames();
        ok("the HUD alone, then moving: scaled at most 10 a second", s5 - s3 >= 15 && s5 - s3 <= 21 && shown(2));

        /* a feed made beside the other starts from its picture: no new one
         * comes, the map is still */
        bpump(1500, &f6);
        feeds.set_cluster(true);
        bpump(1500, &f6);
        ok("the cluster on beside the HUD, a still map: the picture shown from the HUD's at once",
           shown(0) && shown_r8("map", f6) && shown(2));
        feeds.set_hud(false);
        bpump(1500, &f6);
        feeds.set_hud(true);
        feeds.set_cluster(false);
        bpump(2500, &f6);
        ok("the cluster's map moved to the HUD, a still map: the HUD shows it, scaled once",
           !layer_on(0) && shown(2) && feeds.hud_feed()->scaled_frames() == 1 && !hud_r8().empty());
        feeds.set_cluster(true);
        bpump(1500, &f6);
    }

    feeds.set_stream(false, false, Picture::None);
    bpump(200, &f2);
    ok("the stream not live reaches both feeds: idle", feeds.status("decode").state == "idle" &&
                                                      feeds.status("decode").hud_state == "idle");
    }

    {   /* ---- before the renderer: the HUD's place as saved ---- */
    FeedConfig nfc;
    nfc.socket = "/tmp/woc-feed-no-renderer-" + std::to_string(getpid()) + ".sock";
    nfc.hud_offset_x = 30;
    nfc.hud_offset_y = -20;
    MapFeeds none(nfc, true, true, 10);
    none.poll(1000);
    ok("HUD on, no renderer yet: the status has the saved place, not the centre",
       none.status("decode").hud_offset_x == 30 && none.status("decode").hud_offset_y == -20);
    none.set_hud_offset(40, -20);
    ok("and a move then is taken as asked", none.status("decode").hud_offset_x == 40);
    }

    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
