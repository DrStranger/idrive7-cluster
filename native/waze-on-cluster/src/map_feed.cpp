// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the HUD map's widest size by the
// HUD's size in the renderer's hello (hud_max), the asked size kept for the next HUD and in the status.
// 2026-12-14, DrStranger: the whole frame in a host's rect (set_whole_in_host, host_layout), none on the
// feed's own target while so; newest_whole and id_bits, for the centre screen's copy (MapFeeds' sources).
// 2026-12-14, DrStranger: forget_picture and newest_part for a switch of sources; the whole frame kept to its
// shape in a host's rect of another shape (whole_place). 2026-12-15, DrStranger: the turn card over the HUD
// map too, at its own place in the HUD's pixels (the HUD's turn arrow: sync_card, card_can_show, hello_size);
// a refusal of a card's layer dropped since never taken for the map's (drop_card). 2026-12-16, DrStranger: why the
// map is not shown as a short code in each status (FeedStatus::why); the status logged at a change of the HUD's
// state or code too, with a plain line of the HUD (StatusLog::hud_words).
#include "map_feed.h"

#include <poll.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "log.h"
#include "map_geometry.h"

namespace woc {

const char *const MapFeed::kWaiting = "Waiting for the phone's map";
const char *const MapFeed::kHostHidden = "hidden by the app it is shown in";

namespace {

/* The size of a target in the renderer's hello ("map:1088x480,panel:..."). */
bool target_size(const std::string &targets, const std::string &name, uint32_t *w, uint32_t *h)
{
    std::stringstream ss(targets);
    std::string t;
    while (std::getline(ss, t, ',')) {
        const size_t colon = t.find(':');
        if (colon == std::string::npos || t.compare(0, colon, name) != 0 || colon != name.size())
            continue;
        return std::sscanf(t.c_str() + colon + 1, "%ux%u", w, h) == 2;
    }
    return false;
}

/* Why always_packed does not apply to a layer (MapFeed::unpacked_why_). */
const char *const kOddSize = "its size is not a multiple of 4";
const char *const kNotTaken = "the cluster renderer does not take it";

/* How a whole frame lies in the host's rect, for the log. */
std::string whole_words(const MapRect &rect, const MapRect &place, uint32_t fw, uint32_t fh)
{
    double off = 0;
    whole_place(rect, fw, fh, &off);
    char b[160];
    if (place.w == rect.w && place.h == rect.h)
        std::snprintf(b, sizeof b, "the whole frame over the host's rect, stretched %+.1f %%", off);
    else
        std::snprintf(b, sizeof b, "the whole frame at its shape in %ux%u at %u,%u of the host's rect (its shape %+.1f %% off)",
                      place.w, place.h, place.x, place.y, off);
    return b;
}

}  // namespace

MapRect whole_place(const MapRect &r, uint32_t fw, uint32_t fh, double *off_pct)
{
    if (off_pct)
        *off_pct = 0;
    if (!fw || !fh || !r.w || !r.h)
        return r;
    const double off = ((double)r.w * fh / ((double)r.h * fw) - 1) * 100;
    if (off_pct)
        *off_pct = off;
    if (std::fabs(off) <= kWholeStretchPct)
        return r;
    uint32_t w = r.w, h = (uint32_t)((uint64_t)r.w * fh / fw);
    if (h > r.h) {
        h = r.h;
        w = (uint32_t)((uint64_t)r.h * fw / fh);
    }
    return MapRect{r.x + (r.w - w) / 2, r.y + (r.h - h) / 2, w, h};
}

MapFeed::MapFeed(const FeedConfig &cfg)
    : cfg_(cfg), client_("waze-on-cluster", cfg.socket), placed_x_(cfg.hud_offset_x), placed_y_(cfg.hud_offset_y)
{
    client_.on_ready = [this] {
        connected_ = true;
        /* The layer is made again on this connection, so only a refusal on it
         * counts, and no status request is outstanding on it. */
        refused_.clear();
        status_asked_ = false;
        target_states_.clear();   /* each target's comes again on this connection */
        log_info("render: connected to the cluster renderer (%s; %s)", client_.backend.c_str(), client_.targets.c_str());
        /* the target's size in this hello other than the one the layer was
         * made for (cluster-render's HUD found to be the F Series one) */
        uint32_t tw = 0, th = 0;
        const bool resized = layer_ && target_size(client_.targets, cfg_.target, &tw, &th) &&
                             (tw != made_w_ || th != made_h_);
        if (resized)
            log_info("render: %s is %ux%u now (was %ux%u): the map's layer made again for it", cfg_.target.c_str(),
                     tw, th, made_w_, made_h_);
        if (!layer_) {
            make_layer();
        } else if (resized ||
                   (cfg_.always_packed && unpacked_why_ != kOddSize &&
                    (unpacked_why_ == nullptr) != client_.takes_always_packed()) ||
                   layer_fresh_ != client_.takes_fresh_ms()) {
            /* a cluster-render that takes always_packed or fresh_ms now, or
             * no longer: the layer made again for it, its next write whole */
            remake_layer();
        }
    };
    client_.on_layer = [this](uint32_t ref, const std::string &state, const std::string &reason) {
        if (ref != layer_)
            return;
        if (state != layer_state_ || reason != layer_reason_)
            log_info("render: map %s%s%s", state.c_str(), reason.empty() ? "" : " - ", reason.c_str());
        const bool changed = state != layer_state_;
        layer_state_ = state;
        layer_reason_ = reason;
        layer_shown_ = layer_shown_ || state == "shown";
        if (changed)
            sync_card();   /* the card follows the video's state */
    };
    client_.on_target = [this](const std::string &t, const std::string &state, const std::string &holder,
                               const std::string &) {
        target_states_[t] = state;
        if (t != drawn_target())
            return;
        target_state_ = state;
        holder_ = holder;
    };
    client_.on_host = [this](const cr::Host &h) {
        if (h.target == cfg_.target)
            set_host(h);
    };
    client_.on_budget = [this](unsigned cap, unsigned max, const std::string &reason) {
        cap_kb_ = cap;
        max_kb_ = max;
        budget_reason_ = reason;
    };
    client_.on_error = [this](const std::string &op, uint32_t ref, const std::string &reason) {
        if (card_layer_ && ref == card_layer_) {
            /* the map stays as it is without its card */
            log_warn("render: turn card: %s refused: %s", op.c_str(), reason.c_str());
            drop_card();
            card_refused_ = true;
            return;
        }
        if (ref && std::find(dropped_cards_.begin(), dropped_cards_.end(), ref) != dropped_cards_.end()) {
            /* a card's layer dropped since: nothing of the map's */
            log_warn("render: an earlier turn card: %s refused: %s", op.c_str(), reason.c_str());
            return;
        }
        log_error("render: %s refused: %s", op.c_str(), reason.c_str());
        if (op == "layer") {
            refused_ = reason;
            /* the hosted layer refused: on the feed's own target (poll) */
            if (hosted() && ref == layer_) {
                host_unusable_ = true;
                remake_ = true;
            }
        }
    };
    client_.on_status = [this](const std::string &text) {
        report_ = text;
        status_asked_ = false;
    };
}

void MapFeed::make_layer()
{
    part_ = OutputPart();
    uint32_t tw = 0, th = 0;
    if (!target_size(client_.targets, cfg_.target, &tw, &th)) {
        refused_ = "the cluster renderer has no target " + cfg_.target;
        log_error("render: %s", refused_.c_str());
        return;
    }
    made_w_ = tw;
    made_h_ = th;
    show_due_ = false;
    refused_.clear();
    layer_state_ = "stalled";
    layer_shown_ = false;
    layer_reason_.clear();
    target_state_.clear();
    holder_.clear();
    /* Hidden by its host, or the whole frame and no host to take it: no
     * layer anywhere, nothing sent. */
    if ((hosted() && !host_.shown) || (whole_in_host_ && !hosted()))
        return;
    /* The map area: all of the map slot's scene, the centred 1088x480 of a
     * whole-panel one, a fitted centre on the HUD. */
    crk::QuadRect q = quad(tw, th);
    if (cfg_.rect.set() && cfg_.rect.fits(tw, th))
        q = crk::QuadRect{cfg_.rect.x, cfg_.rect.y, cfg_.rect.w, cfg_.rect.h};
    else if (cfg_.rect.set())
        log_warn("render: map_rect %u,%u,%u,%u is outside %s (%ux%u); the map area instead", cfg_.rect.x,
                 cfg_.rect.y, cfg_.rect.w, cfg_.rect.h, cfg_.target.c_str(), tw, th);
    /* The HUD, shown smaller than the decoded frame: the frame is scaled to
     * the size it is shown at (a multiple of 4 wide and high, as the
     * renderer and packed motion need), drawn 1:1 centred where the quad
     * was. On the cluster the KOMBI scales a map_rect itself. */
    cr::VideoOptions vo = cfg_.video;
    scaling_ = false;
    const uint32_t sw = q.w & ~3u, sh = q.h & ~3u;
    if (hosted()) {
        /* Hosted: the part of the picture the host's src covers where the
         * map would be (q), where that part lands in the host's rect, or
         * the whole picture over the host's rect (whole_in_host_), scaled
         * on the head unit to at most that size. */
        MapRect crop, place;
        uint32_t dw = 0, dh = 0;
        const std::string why = host_layout(q, &crop, &place, &dw, &dh);
        if (!why.empty()) {
            fall_back(why);
            return;
        }
        q = crk::QuadRect{place.x, place.y, place.w, place.h};
        vo.w = dw;
        vo.h = dh;
        scaling_ = true;
        shape_ = host_shape(crop, dw, dh);
        if (cfg_.vpp_scale && !whole_in_host_)
            part_ = OutputPart{crop.x, crop.y, crop.w, crop.h, dw, dh};
        log_info("render: hosted on %s: the map's %ux%u at %u,%u, as %ux%u%s%s", host_.into.c_str(), crop.w,
                 crop.h, crop.x, crop.y, dw, dh,
                 part_.set() ? ", made by VPP (hosted_vpp_scale)" : whole_in_host_ ? ", " : "",
                 whole_in_host_ ? whole_words(MapRect{(uint32_t)host_.x, (uint32_t)host_.y, host_.w, host_.h}, place,
                                              crop.w, crop.h)
                                      .c_str()
                                : "");
    } else if (cfg_.target == "hud" && cfg_.scale_down && (sw < cfg_.video.w || sh < cfg_.video.h) && sw >= 64 &&
               sh >= 32 && sw <= cfg_.video.w && sh <= cfg_.video.h) {
        q.x += (q.w - sw) / 2;
        q.y += (q.h - sh) / 2;
        q.w = sw;
        q.h = sh;
        vo.w = sw;
        vo.h = sh;
        scaling_ = true;
        shape_ = ScaleShape();
        shape_.w = cfg_.video.w;
        shape_.h = cfg_.video.h;
        shape_.dw = sw;
        shape_.dh = sh;
        shape_.level_bits = cfg_.scaled_level_bits;
        shape_.radius = cfg_.hud_round_corners ? (sh / 12 > 6 ? sh / 12 : 6) : 0;
        shape_.black = cfg_.hud_black_background;
    }
    /* a VPP-made picture is of no use to a layer of another part, or none */
    if (held_part_.set() && held_part_ != part_) {
        held_part_ = OutputPart();
        held_.clear();
        held_new_ = false;
    }
    if (cfg_.always_packed) {
        /* the size first: only the renderer's answer changes on a reconnect */
        const char *why = vo.w % 4 || vo.h % 4 ? kOddSize : !client_.takes_always_packed() ? kNotTaken : nullptr;
        if (why && why != unpacked_why_)
            log_warn("render: always_packed: the map's %ux%u not packed, %s: its updates as pan_blocks decides", vo.w,
                     vo.h, why);
        unpacked_why_ = why;
        vo.always_packed = !why;
        vo.pan_blocks = vo.pan_blocks || vo.always_packed;
    }
    vo.fresh_ms = client_.takes_fresh_ms() ? kFreshMs : 0;
    layer_fresh_ = vo.fresh_ms != 0;
    lo_ = cr::LayerOptions();
    lo_.target = drawn_target();
    lo_.klass = "content";
    /* the map takes the slot back from the stock map; in a host's scene
     * the scene's owner decides that */
    lo_.contend = !hosted();
    lo_.guide_hold = cfg_.guide_hold;
    lo_.yield = hosted() || cfg_.target != "hud" || !cfg_.hud_keep_shown;
    /* marked as the hosted map, so a theme hosting it from its layers draws
     * it under them (an older renderer ignores the field) */
    lo_.hosted = hosted() ? cfg_.target : std::string();
    lo_.x = (int)q.x;
    lo_.y = (int)q.y;
    lo_.w = q.w;
    lo_.h = q.h;
    lo_.visible = live_ && !frozen_ && picture_ == Picture::Shown;
    layer_ = client_.video(lo_, vo);
    if (hosted())
        target_size(client_.targets, host_.into, &tw, &th);
    log_info("render: map layer on %s (%ux%u), quad %ux%u at %u,%u%s%s", lo_.target.c_str(), tw, th, q.w, q.h, q.x, q.y,
             part_.set() ? ", the part made to it by VPP on the GPU"
             : scaling_  ? ", the frame scaled to it on the head unit"
                         : "",
             vo.always_packed ? ", every update packed (always_packed)" : "");
    sync_card();
}

void MapFeed::set_card(const std::vector<uint8_t> *rgba, unsigned w, unsigned h, int x, int y)
{
    card_refused_ = false;
    if (!rgba || !w || !h || rgba->size() != (size_t)w * h * 4) {
        card_px_.clear();
        card_w_ = card_h_ = 0;
        sync_card();
        return;
    }
    const bool same_shape = w == card_w_ && h == card_h_ && card_px_.size() == rgba->size();
    if (card_layer_ && same_shape) {
        /* the rows and columns that differ, as one rectangle */
        unsigned x0 = w, y0 = h, x1 = 0, y1 = 0;
        for (unsigned yy = 0; yy < h; yy++) {
            const uint8_t *a = &card_px_[(size_t)yy * w * 4], *b = &(*rgba)[(size_t)yy * w * 4];
            if (!std::memcmp(a, b, (size_t)w * 4))
                continue;
            unsigned l = 0, r = w - 1;
            while (!std::memcmp(a + l * 4, b + l * 4, 4))
                l++;
            while (std::memcmp(a + r * 4, b + r * 4, 4) == 0)
                r--;
            x0 = l < x0 ? l : x0;
            x1 = r > x1 ? r : x1;
            y0 = yy < y0 ? yy : y0;
            y1 = yy;
        }
        if (x0 <= x1) {
            const cr::FrameRect fr = {(uint16_t)x0, (uint16_t)y0, (uint16_t)(x1 - x0 + 1), (uint16_t)(y1 - y0 + 1)};
            std::vector<uint8_t> part((size_t)fr.w * fr.h * 4);
            for (unsigned yy = 0; yy < fr.h; yy++)
                std::memcpy(&part[(size_t)yy * fr.w * 4], &(*rgba)[((size_t)(y0 + yy) * w + x0) * 4], (size_t)fr.w * 4);
            client_.pixels(card_layer_, {fr}, part.data(), part.size());
        }
    } else if (card_layer_) {
        drop_card();
    }
    card_px_ = *rgba;
    card_w_ = w;
    card_h_ = h;
    card_x_ = x;
    card_y_ = y;
    sync_card();
}

bool MapFeed::card_can_show() const
{
    /* only while the map is shown and its video live: not before its first
     * frame, stalled or refused; on the cluster only over a map shown at
     * its picture's size on a target of the feed's own (the card's place is
     * in the picture's pixels); on the HUD over the HUD's own map wherever
     * it is (the card's place is in the HUD's pixels) */
    const bool live = lo_.visible && layer_state_ != "stalled" && layer_state_ != "error" && layer_state_ != "hidden";
    if (!layer_ || !live || hosted())
        return false;
    return cfg_.target == "hud" || (!scaling_ && lo_.w == cfg_.video.w && lo_.h == cfg_.video.h);
}

void MapFeed::drop_card()
{
    client_.drop(card_layer_);
    /* its refusal may still come: never taken for the map's */
    dropped_cards_.push_back(card_layer_);
    if (dropped_cards_.size() > 8)
        dropped_cards_.erase(dropped_cards_.begin());
    card_layer_ = 0;
}

bool MapFeed::hello_size(uint32_t *tw, uint32_t *th) const
{
    return target_size(client_.targets, cfg_.target, tw, th);
}

void MapFeed::sync_card()
{
    /* a layer only while a card is set and can show (card_can_show),
     * otherwise none at all */
    const bool want = !card_px_.empty() && !card_refused_ && card_can_show();
    if (!want || (card_layer_ && card_lo_.target != lo_.target)) {
        if (card_layer_)
            drop_card();
        if (!want)
            return;
    }
    /* The card never asks for the slot, holds it, holds BMW's turn box
     * hidden or keeps the target over the HMI's pop-ups: the video alone
     * decides (the renderer ORs contend and ANDs guide_hold and yield over
     * a target's layers). */
    const bool hud = cfg_.target == "hud";
    cr::LayerOptions lo;
    lo.target = lo_.target;
    lo.klass = lo_.klass;
    lo.z = lo_.z + 1;
    lo.contend = false;
    lo.guide_hold = hud ? lo_.guide_hold : true;
    lo.yield = true;
    lo.x = hud ? card_x_ : lo_.x + card_x_;
    lo.y = hud ? card_y_ : lo_.y + card_y_;
    lo.w = card_w_;
    lo.h = card_h_;
    if (!card_layer_) {
        cr::ImageOptions io;
        io.w = card_w_;
        io.h = card_h_;
        io.fps = 5;
        card_layer_ = client_.image(lo, io);
        if (!card_layer_) {
            card_refused_ = true;
            return;
        }
        client_.pixels(card_layer_, {}, card_px_.data(), card_px_.size());
        card_lo_ = lo;
        log_info("render: turn %s on %s, %ux%u at %d,%d", hud ? "arrow" : "card", lo.target.c_str(), lo.w, lo.h,
                 lo.x, lo.y);
        return;
    }
    if (lo.x != card_lo_.x || lo.y != card_lo_.y || lo.guide_hold != card_lo_.guide_hold) {
        card_lo_ = lo;
        client_.set(card_layer_, lo);
    }
}

crk::QuadRect MapFeed::map_area(uint32_t tw, uint32_t th) const
{
    const crk::QuadRect q = quad(tw, th);   /* on the HUD it also notes the offset */
    return cfg_.rect.set() && cfg_.rect.fits(tw, th) ? crk::QuadRect{cfg_.rect.x, cfg_.rect.y, cfg_.rect.w, cfg_.rect.h}
                                                     : q;
}

std::string MapFeed::host_layout(const crk::QuadRect &q, MapRect *crop, MapRect *place, uint32_t *dw,
                                 uint32_t *dh) const
{
    const MapRect rect{(uint32_t)host_.x, (uint32_t)host_.y, host_.w, host_.h};
    if (whole_in_host_) {
        *crop = MapRect{0, 0, cfg_.video.w, cfg_.video.h};
        *place = whole_place(rect, crop->w, crop->h);
    } else if (!host_crop(MapRect{q.x, q.y, q.w, q.h}, cfg_.video.w, cfg_.video.h,
                          MapRect{(uint32_t)host_.src_x, (uint32_t)host_.src_y, host_.src_w, host_.src_h}, rect,
                          crop, place)) {
        return "the host's part of " + cfg_.target + " misses the map";
    }
    *dw = (crop->w < place->w ? crop->w : place->w) & ~3u;
    *dh = (crop->h < place->h ? crop->h : place->h) & ~1u;
    if (*dw < 64 || *dh < 32)
        return "the map's part in the host's rect is smaller than 64x32";
    return std::string();
}

ScaleShape MapFeed::host_shape(const MapRect &crop, uint32_t dw, uint32_t dh) const
{
    ScaleShape s;
    s.w = cfg_.video.w;
    s.h = cfg_.video.h;
    s.dw = dw;
    s.dh = dh;
    s.crop_x = crop.x;
    s.crop_y = crop.y;
    s.crop_w = crop.w;
    s.crop_h = crop.h;
    s.level_bits = cfg_.video.level_bits;
    return s;
}

void MapFeed::set_whole_in_host(bool whole)
{
    if (whole == whole_in_host_)
        return;
    whole_in_host_ = whole;
    if (!client_.connected())
        return;   /* the layer made on the next connection takes it */
    if (!hosted()) {
        /* on the feed's own target: no layer while whole, the map's again
         * when not */
        log_info("render: %s", whole ? "the whole frame is for a host's rect only: no layer on the feed's own target"
                                     : "the map on its own target again");
        remake_layer();
        return;
    }
    if (!host_.shown)
        return;   /* hidden by the host: no layer; the next one takes it */
    uint32_t tw = 0, th = 0, dw = 0, dh = 0;
    MapRect crop, place;
    if (!layer_ || !scaling_ || !target_size(client_.targets, cfg_.target, &tw, &th) ||
        !host_layout(map_area(tw, th), &crop, &place, &dw, &dh).empty() || dw != shape_.dw || dh != shape_.dh) {
        /* another size (a host's rect larger than the frame), or no layer
         * to keep: made again, as make_layer decides */
        remake_layer();
        return;
    }
    /* The same size: the same layer, only what the worker makes of a frame
     * (and the quad's place, if it moved); the newest picture scaled again
     * for it, a VPP-made one of the old part dropped. */
    shape_ = host_shape(crop, dw, dh);
    part_ = cfg_.vpp_scale && !whole ? OutputPart{crop.x, crop.y, crop.w, crop.h, dw, dh} : OutputPart();
    if (held_part_.set() && held_part_ != part_) {
        held_part_ = OutputPart();
        held_.clear();
        held_new_ = false;
    } else if (!held_.empty() || in_worker_) {
        held_new_ = true;
    }
    next_send_ms_ = 0;
    if (lo_.x != (int)place.x || lo_.y != (int)place.y || lo_.w != place.w || lo_.h != place.h) {
        lo_.x = (int)place.x;
        lo_.y = (int)place.y;
        lo_.w = place.w;
        lo_.h = place.h;
        client_.set(layer_, lo_);
    }
    log_info("render: hosted on %s: the %s %ux%u at %u,%u, as %ux%u, on the same layer%s%s", host_.into.c_str(),
             whole ? "frame's" : "map's", crop.w, crop.h, crop.x, crop.y, dw, dh, whole ? ": " : "",
             whole ? whole_words(MapRect{(uint32_t)host_.x, (uint32_t)host_.y, host_.w, host_.h}, place, crop.w, crop.h)
                         .c_str()
                   : "");
}

void MapFeed::fall_back(const std::string &why)
{
    if (whole_in_host_)
        log_warn("render: %s: no layer (the whole frame is for a host's rect only), until the host changes",
                 why.c_str());
    else
        log_warn("render: %s: the map on %s instead, until the host changes", why.c_str(), cfg_.target.c_str());
    host_unusable_ = true;
    make_layer();
}

void MapFeed::set_host(const cr::Host &h)
{
    if (h == host_)
        return;
    host_ = h;
    host_unusable_ = remake_ = false;
    part_ = OutputPart();   /* the next layer's, if any */
    if (!hosted())
        log_info("render: %s is not hosted any more: %s", cfg_.target.c_str(),
                 whole_in_host_ ? "no layer (the whole frame is for a host's rect only)" : "the map on its own target");
    else
        log_info("render: %s hosted on %s at %ux%u+%d+%d%s", cfg_.target.c_str(), h.into.c_str(), h.w, h.h,
                 h.x, h.y, h.shown ? "" : ", hidden there: nothing sent");
    remake_layer();
}

void MapFeed::remake_layer()
{
    if (layer_) {
        keep_newest();
        client_.drop(layer_);
        layer_ = 0;
    }
    if (client_.connected())
        make_layer();
}

/* Where the map goes on a target of tw x th: the kit's fitted rect, or on
 * the HUD with a size set (or the F Series HUD's 480x240), that width (the
 * picture's shape kept, at most the HUD's height), centred; on the HUD then
 * moved by the offset, held inside the scene. */
crk::QuadRect MapFeed::quad(uint32_t tw, uint32_t th) const
{
    if (cfg_.target != "hud" || !cfg_.video.w || !cfg_.video.h)
        return crk::map_quad(tw, th, cfg_.video.w, cfg_.video.h);
    crk::QuadRect q;
    const bool f_series = tw == kFSeriesHudWidth && th == kFSeriesHudHeight;
    const unsigned pct = !cfg_.hud_width_pct && f_series ? kHudStandardPct : cfg_.hud_width_pct;
    if (!pct) {
        q = crk::map_quad(tw, th, cfg_.video.w, cfg_.video.h);
    } else {
        const unsigned cap = hud_max_pct(tw, th);
        uint64_t w = (uint64_t)tw * (pct > cap ? cap : pct) / 100;
        uint64_t h = (w * cfg_.video.h + cfg_.video.w / 2) / cfg_.video.w;
        if (h > th) {
            h = th;
            w = (h * cfg_.video.w + cfg_.video.h / 2) / cfg_.video.h;
        }
        q = crk::QuadRect{(uint32_t)((tw - w) / 2), (uint32_t)((th - h) / 2), (uint32_t)w, (uint32_t)h};
    }
    const long x = (long)q.x + cfg_.hud_offset_x, y = (long)q.y + cfg_.hud_offset_y;
    const long xmax = (long)tw - (long)q.w, ymax = (long)th - (long)q.h;
    const uint32_t cx = q.x, cy = q.y;
    q.x = (uint32_t)(x < 0 ? 0 : x > xmax ? xmax : x);
    q.y = (uint32_t)(y < 0 ? 0 : y > ymax ? ymax : y);
    placed_x_ = (int)q.x - (int)cx;
    placed_y_ = (int)q.y - (int)cy;
    return q;
}

void MapFeed::set_hud_offset(int dx, int dy)
{
    if (dx == cfg_.hud_offset_x && dy == cfg_.hud_offset_y)
        return;
    cfg_.hud_offset_x = placed_x_ = dx;
    cfg_.hud_offset_y = placed_y_ = dy;
    uint32_t tw, th;
    /* hosted, the host places it: the offset waits for the HUD's own */
    if (cfg_.target != "hud" || !layer_ || hosted() || !target_size(client_.targets, "hud", &tw, &th))
        return;
    const crk::QuadRect q = quad(tw, th);
    lo_.x = (int)q.x;
    lo_.y = (int)q.y;
    client_.set(layer_, lo_);
    log_info("render: HUD map moved to %u,%u (offset %+d,%+d)", q.x, q.y, placed_x_, placed_y_);
}

void MapFeed::set_hud_keep_shown(bool keep)
{
    cfg_.hud_keep_shown = keep;
    const bool yield = hosted() || cfg_.target != "hud" || !keep;
    if (layer_ && lo_.yield != yield) {
        lo_.yield = yield;
        client_.set(layer_, lo_);
        log_info("render: HUD map %s", keep ? "kept shown over BMW's pop-ups" : "gives way to BMW's pop-ups");
    }
}

unsigned MapFeed::hud_max() const
{
    uint32_t tw, th;
    if (cfg_.target != "hud" || !client_.connected() || !target_size(client_.targets, "hud", &tw, &th))
        return 0;
    return hud_max_pct(tw, th);
}

void MapFeed::set_hud_width(unsigned pct)
{
    if (pct == cfg_.hud_width_pct)
        return;
    const unsigned was = cfg_.hud_width_pct;
    cfg_.hud_width_pct = pct;
    uint32_t tw, th;
    /* hosted, the host sizes it: the width waits for the HUD's own */
    if (cfg_.target != "hud" || !layer_ || hosted() || !target_size(client_.targets, "hud", &tw, &th))
        return;
    /* both held to the same widest: the same map */
    const unsigned cap = hud_max_pct(tw, th);
    if (was >= cap && pct >= cap)
        return;
    /* the texture's size changes with it: a new layer at the new size */
    log_info("render: HUD map %u%% wide", pct);
    remake_layer();
}

void MapFeed::set_guide_hold(bool hold)
{
    cfg_.guide_hold = hold;
    if (layer_ && lo_.guide_hold != hold) {
        lo_.guide_hold = hold;
        client_.set(layer_, lo_);
    }
}

void MapFeed::poll(int64_t now_ms, short revents)
{
    if (client_.fd() < 0 || (revents & (POLLIN | POLLOUT | POLLHUP | POLLERR)))
        client_.poll(now_ms);
    if (remake_) {
        remake_ = false;
        if (whole_in_host_)
            log_warn("render: the hosted layer refused: no layer (the whole frame is for a host's rect only), until "
                     "the host changes");
        else
            log_warn("render: the hosted layer refused: the map on %s instead, until the host changes",
                     cfg_.target.c_str());
        remake_layer();
    }
    follow_seen(now_ms);
    follow_await(now_ms);
    keep_layer(now_ms);
    send_pending(now_ms);
    if (connected_ && !client_.connected()) {
        connected_ = false;
        log_warn("render: the cluster renderer went away; reconnecting");
        /* Its hosts went with it: the layer comes back on the feed's own
         * target, and in the host's scene again once it says so. */
        set_host(cr::Host());
    }
    if (client_.connected()) {
        down_since_ms_ = -1;
    } else if (down_since_ms_ < 0) {
        down_since_ms_ = now_ms;
    } else if (!down_long_ && now_ms - down_since_ms_ >= kUnreachableMs) {
        down_long_ = true;
    }
    if (client_.connected() && down_long_) {
        down_long_ = false;
    }
    show_when_sent();
    sync_card();
    count_second(now_ms);
}

void MapFeed::count_second(int64_t now_ms)
{
    if (now_ms - second_ms_ < 1000)
        return;
    const int rate = second_ms_ ? (int)((int64_t)frames_ * 1000 / (now_ms - second_ms_)) : 0;
    rate_ = rate;
    frames_ = 0;
    second_ms_ = now_ms;
}

bool MapFeed::sending() const
{
    return layer_ && client_.connected() && (lo_.visible || show_due_);
}

/* Counted as the frames the client would send, whether or not they go. */
void MapFeed::offer(std::vector<uint8_t> *atlas, uint64_t id, int64_t now_ms)
{
    id_bits_ |= id;
    if (layer_ && client_.connected()) {
        frames_++;
        offered_++;
    }
    if (scaling_ || !sending() || unseen() || !client_.frame(layer_, atlas, id)) {
        hold(atlas, id);
    } else {
        id_ = id;
        held_new_ = elsewhere_ = in_worker_ = no_picture_ = false;
    }
    send_pending(now_ms);
    count_second(now_ms);
}

bool MapFeed::offer_part(std::vector<uint8_t> *atlas, uint64_t id, const OutputPart &part, int64_t now_ms)
{
    if (!part_.set() || part != part_)
        return false;   /* made for a part the layer no longer shows */
    if (layer_ && client_.connected()) {
        frames_++;
        offered_++;
    }
    hold(atlas, id);
    held_part_ = part;
    send_pending(now_ms);
    count_second(now_ms);
    return true;
}

void MapFeed::repeat(uint64_t id, int64_t now_ms)
{
    id_ = id;
    id_bits_ |= id;
    if (layer_ && client_.connected()) {
        frames_++;
        offered_++;
    }
    if (sending() && !unseen())
        send_newest();
    count_second(now_ms);
}

void MapFeed::send_newest()
{
    if (!held_new_) {
        if (!no_picture_)   /* the layer's last frame is a picture forgotten */
            client_.repeat(layer_, id_);
    }
    else if (!elsewhere_ && (!scaling_ || (held_part_.set() && worker_.idle())))
        held_new_ = !client_.frame(layer_, &held_, id_);
}

void MapFeed::send_pending(int64_t now_ms)
{
    uint64_t sid = 0;
    if (worker_.take(&scaled_, &sid, shape_, in_worker_ ? &held_ : nullptr)) {
        in_worker_ = false;
        if (stale_scaled_)
            stale_scaled_ = false;   /* of a picture forgotten: not sent */
        else if (unseen())
            held_new_ = !held_.empty();   /* scaled again when seen */
        else if (!scaled_.empty() && layer_)
            client_.frame(layer_, &scaled_, sid);
    }
    /* a VPP-made picture goes as it is, after the worker's */
    if (held_part_.set()) {
        if (held_new_ && sending() && worker_.idle() && !unseen() && !awaiting(now_ms))
            held_new_ = !client_.frame(layer_, &held_, id_);
        return;
    }
    if (!scaling_ || !held_new_ || elsewhere_ || in_worker_ || !sending() || now_ms < next_send_ms_ ||
        !worker_.idle() || unseen() || awaiting(now_ms))
        return;
    if (worker_.submit(&held_, id_, shape_)) {
        held_new_ = false;
        in_worker_ = true;
        unsigned fps = cfg_.video.fps;
        if (fps_cap() && (!fps || fps_cap() < fps))
            fps = fps_cap();
        if (!fps) {
            next_send_ms_ = 0;
        } else {
            const int64_t step = 1000 / (int64_t)fps;
            if (next_send_ms_ <= 0 || now_ms - next_send_ms_ >= step)
                next_send_ms_ = now_ms + step;
            else
                next_send_ms_ += step;
        }
    }
}

void MapFeed::hold(std::vector<uint8_t> *atlas, uint64_t id)
{
    id_ = id;
    id_bits_ |= id;
    held_.swap(*atlas);
    held_new_ = true;
    elsewhere_ = in_worker_ = no_picture_ = false;
    held_part_ = OutputPart();
}

void MapFeed::changed(uint64_t id)
{
    id_ = id;
    id_bits_ |= id;
    held_new_ = elsewhere_ = true;
    in_worker_ = no_picture_ = false;
}

bool MapFeed::wants_picture(int64_t now_ms) const
{
    return elsewhere_ && held_new_ && sending() && now_ms >= next_send_ms_ && worker_.idle() && !unseen() &&
           !awaiting(now_ms);
}

bool MapFeed::latest(std::vector<uint8_t> *out) const
{
    if (elsewhere_ || in_worker_ || held_part_.set() || no_picture_)
        return false;
    if (scaling_ ? held_.empty() : !held_new_)
        return layer_ && !scaling_ && client_.latest(layer_, out);
    *out = held_;
    return true;
}

bool MapFeed::newest_whole(std::vector<uint8_t> *out, int64_t now_ms)
{
    /* the worker has it: given back with its scaled frame, in a few ms */
    for (int64_t waited = 0; in_worker_ && waited < kTakeBackMs; waited += kScaleWaitMs) {
        pollfd p{worker_.done_fd(), POLLIN, 0};
        ::poll(p.fd >= 0 ? &p : nullptr, p.fd >= 0 ? 1 : 0, (int)kScaleWaitMs);
        send_pending(now_ms);
    }
    return latest(out);
}

bool MapFeed::newest_part(std::vector<uint8_t> *out, OutputPart *part) const
{
    if (!held_part_.set() || no_picture_ || elsewhere_ || in_worker_)
        return false;
    if (held_new_) {
        *out = held_;
    } else if (!layer_ || !client_.latest(layer_, out)) {
        return false;
    }
    *part = held_part_;
    return true;
}

void MapFeed::forget_picture()
{
    /* a frame the worker has (scaling, or done and not taken yet) is of it */
    stale_scaled_ = !worker_.idle();
    held_.clear();
    held_new_ = elsewhere_ = in_worker_ = false;
    held_part_ = OutputPart();
    await_until_ms_ = -1;
    no_picture_ = true;
}

bool MapFeed::disabled() const
{
    auto d = client_.disabled.find(cfg_.target);
    return client_.connected() && d != client_.disabled.end() && d->second;
}

bool MapFeed::unseen() const
{
    if ((hosted() && !host_.shown) || (whole_in_host_ && !hosted()))
        return true;
    /* The target in a state in which the renderer writes nothing of it; and
     * only for a layer made with fresh_ms, without which the renderer would
     * write a frame from before first when the map is seen again. */
    if (!layer_ || !client_.connected() || !lo_.visible || layer_state_ != "waiting" || !layer_fresh_)
        return false;
    const auto t = target_states_.find(drawn_target());
    return t != target_states_.end() && (t->second == "parked" || t->second == "waiting" || t->second == "unavailable");
}

void MapFeed::follow_seen(int64_t now_ms)
{
    const bool unseen = this->unseen();
    if (unseen == unseen_)
        return;
    unseen_ = unseen;
    log_info("render: the map on %s %s", drawn_target().c_str(),
             unseen ? "is not seen: no frames, the layer kept with repeats" : "is seen: its frames at their rate");
    if (unseen) {
        kept_ms_ = now_ms;
        await_until_ms_ = -1;
        return;
    }
    next_send_ms_ = 0;   /* a layer that scales: the newest picture to the worker now */
    /* The producer's newest picture on its way goes first: the one at hand
     * waits for it, kAwaitMs at most (fresh_ms holds the renderer's older
     * frame meanwhile). */
    if (picture_coming_) {
        await_id_ = id_;
        await_until_ms_ = now_ms + kAwaitMs;
        return;
    }
    send_at_hand();
}

void MapFeed::send_at_hand()
{
    if (!sending())
        return;
    std::vector<uint8_t> copy;
    if (held_new_)
        send_newest();
    else if (!no_picture_ && client_.latest(layer_, &copy))
        client_.frame(layer_, &copy, id_);
}

bool MapFeed::awaiting(int64_t now_ms) const
{
    return await_until_ms_ >= 0 && id_ == await_id_ && now_ms < await_until_ms_;
}

void MapFeed::follow_await(int64_t now_ms)
{
    if (await_until_ms_ < 0)
        return;
    if (id_ != await_id_) {
        await_until_ms_ = -1;
    } else if (now_ms >= await_until_ms_) {
        await_until_ms_ = -1;
        send_at_hand();
    }
}

int64_t MapFeed::keep_every_ms() const
{
    const int64_t quarter = (int64_t)cfg_.video.stall_ms / 4;
    return quarter > 0 && quarter < kUnseenMs ? quarter : kUnseenMs;
}

void MapFeed::keep_layer(int64_t now_ms)
{
    if (!unseen_ || !layer_ || !client_.connected() || !lo_.visible || no_picture_ ||
        now_ms - kept_ms_ < keep_every_ms())
        return;
    client_.repeat(layer_, id_);
    kept_ms_ = now_ms;
}

int64_t MapFeed::wake_in_ms(int64_t now_ms) const
{
    if (scaling_ && layer_ && !worker_.idle())
        return worker_.done_fd() >= 0 ? -1 : kScaleWaitMs;
    if (unseen_ && layer_)
        return std::max<int64_t>(1, kept_ms_ + keep_every_ms() - now_ms);
    if (await_until_ms_ >= 0)
        return std::max<int64_t>(1, await_until_ms_ - now_ms);
    if (!scaling_ || !layer_)
        return -1;
    return held_new_ && sending() && !disabled() ? std::max<int64_t>(1, next_send_ms_ - now_ms) : -1;
}

void MapFeed::keep_newest()
{
    if (no_picture_)
        return;   /* nothing of the source the feed shows now */
    if (held_part_.set()) {   /* the layer's last VPP-made picture, for a layer of its part */
        if (!held_new_)
            held_new_ = client_.latest(layer_, &held_);
    } else if (scaling_)
        held_new_ = true;
    else if (!held_new_)
        held_new_ = client_.latest(layer_, &held_);
}

void MapFeed::show_when_sent()
{
    if (!show_due_ || !layer_ || client_.frame_waiting(layer_) || (held_new_ && (scaling_ || elsewhere_)) ||
        in_worker_)
        return;
    show_due_ = false;
    lo_.visible = true;
    client_.set(layer_, lo_);
    sync_card();
}

void MapFeed::set_stream(bool live, bool frozen, Picture picture)
{
    if (live == live_ && frozen == frozen_ && picture == picture_)
        return;
    const char *line = !live                       ? "is not live"
                       : frozen                    ? "froze"
                       : picture == Picture::None  ? "is live, no frame yet"
                       : picture == Picture::Blank ? "is live, its picture blank"
                                                   : "is live, with a picture";
    if (line != stream_line_)   /* frames after the stream ends change only the verdicts */
        log_info("render: %s %s", stream_name_, line);
    stream_line_ = line;
    live_ = live;
    frozen_ = frozen;
    picture_ = picture;
    const bool visible = live && !frozen && picture == Picture::Shown;
    if (!layer_ || (lo_.visible || show_due_) == visible)
        return;
    show_due_ = visible;
    if (visible) {
        if (client_.connected())
            send_newest();
        show_when_sent();
    } else if (lo_.visible) {
        lo_.visible = false;
        client_.set(layer_, lo_);
        sync_card();
    }
}

void MapFeed::set_stream_name(const char *name)
{
    if (std::strcmp(name, stream_name_) == 0)
        return;
    stream_name_ = name;
    stream_line_ = nullptr;
}

void MapFeed::request_report()
{
    if (client_.connected() && !status_asked_) {
        client_.request_status();
        status_asked_ = true;
    }
}

namespace {

/* The HUD map shown, alone or with another app's layers. */
bool hud_shown(const std::string &why)
{
    return why.empty() || why == "shared";
}

}  // namespace

bool StatusLog::due(const FeedStatus &s, int64_t now_ms, std::string *hud_line)
{
    if (hud_line)
        hud_line->clear();
    const std::string state = s.state + '\n' + s.target;
    const bool hud_changed = s.hud_state != hud_state_ || s.hud_why != hud_why_;
    bool due = !logged_ || state != state_;
    /* the HUD's layer settling since settle_ms_ */
    if (!s.hud_settling)
        settle_ms_ = -1;
    else if (settle_ms_ < 0)
        settle_ms_ = now_ms;
    if (!due && s.reason != reason_) {
        if (!(s.stream_reason || stream_)) {
            due = true;
        } else if (now_ms - stream_ms_ >= kStreamMs) {
            stream_ms_ = now_ms;
            due = true;
        }
    }
    if (!due && hud_changed) {
        /* settling: logged only if it lasts; shown alone or shared: as the
         * other app's layers come and go */
        if (s.hud_settling) {
            due = now_ms - settle_ms_ >= kSettleMs;
        } else if (!(hud_shown(s.hud_why) && hud_shown(hud_why_) && s.hud_state == hud_state_)) {
            due = true;
        } else if (now_ms - shared_ms_ >= kStreamMs) {
            shared_ms_ = now_ms;
            due = true;
        }
    }
    if (!due)
        return false;
    if (hud_line && (logged_ ? hud_changed : s.hud_why != "off"))
        *hud_line = hud_words(s);
    state_ = state;
    reason_ = s.reason;
    stream_ = s.stream_reason;
    hud_state_ = s.hud_state;
    hud_why_ = s.hud_why;
    logged_ = true;
    return true;
}

std::string StatusLog::hud_words(const FeedStatus &s)
{
    if (s.hud_why.empty())
        return "hud: the map shown";
    if (s.hud_why == "shared")
        return "hud: the map shown, with layers of " + s.hud_others + " on the HUD too (shared)";
    return "hud: the map not shown: " + s.hud_why + (s.hud_reason.empty() ? std::string() : " (" + s.hud_reason + ")");
}

FeedStatus MapFeed::status(const std::string &decode, const std::string &stream) const
{
    FeedStatus s;
    s.target = drawn_target();
    s.hosted = hosted();
    s.hud_max_pct = hud_max();
    s.hud_width_pct = s.hud_max_pct && cfg_.hud_width_pct > s.hud_max_pct ? s.hud_max_pct : cfg_.hud_width_pct;
    s.hud_offset_x = placed_x_;
    s.hud_keep_shown = cfg_.hud_keep_shown;
    s.hud_offset_y = placed_y_;
    s.hud_width_asked = cfg_.hud_width_pct;
    s.hud_x_asked = cfg_.hud_offset_x;
    s.hud_y_asked = cfg_.hud_offset_y;
    s.upload_cap_kb = cap_kb_;
    s.upload_reason = budget_reason_;
    s.guide_hold = cfg_.guide_hold;
    auto g = client_.guide_disabled.find(cfg_.target);
    s.guide_disabled = client_.connected() && g != client_.guide_disabled.end() && g->second;
    s.disabled = disabled();
    char cap[96] = "";
    if (cap_kb_ && cap_kb_ < max_kb_)
        std::snprintf(cap, sizeof cap, ", upload cap %u KB/s", cap_kb_);
    if (!refused_.empty()) {
        s.state = "error";
        s.why = "refused";
        s.reason = refused_;
        s.page = decode;
    } else if (!client_.connected()) {
        s.state = down_long_ ? "error" : "starting";
        s.why = "no_renderer";
        s.reason = down_long_ ? "cluster renderer not reachable" : "waiting for the cluster renderer";
        s.page = decode;
    } else if (frozen_ && live_) {
        s.state = "frozen";
        s.why = "frozen";
        s.reason = "the phone's cluster stream froze";
        s.page = decode;
    } else if (!live_) {
        s.state = "idle";
        s.why = "no_phone_stream";
        s.page = decode;
    } else if (picture_ != Picture::Shown) {
        s.state = "idle";   /* the layer hidden: the stock map shows */
        s.page = decode;
        s.reason = stream;
        s.stream_reason = !stream.empty();
        /* the stream lost (a start missed, the decoder gave up), else no
         * picture yet or a blank one */
        s.why = !stream.empty() ? "stream_lost" : picture_ == Picture::Blank ? "blank" : "no_picture";
        if (stream.empty() && picture_ == Picture::Blank)
            s.reason = kWaiting;
    } else if (hosted() && !host_.shown) {
        s.state = "idle";   /* no layer: nothing sent */
        s.why = "host_hidden";
        s.page = decode;
        s.reason = kHostHidden;
    } else if (layer_state_ == "shown") {
        s.state = "showing";
        char p[400];
        std::snprintf(p, sizeof p, "map — %d frames/s (%s%s)", rate_, decode.c_str(), cap);
        s.page = p;
        s.reason = stream;
        s.stream_reason = !stream.empty();
    } else if (layer_state_ == "waiting" || layer_state_ == "suspended") {
        s.state = "starting";
        s.page = decode;
        if (layer_state_ == "suspended") {
            s.why = "under_alert";
            s.reason = "under an alert on the cluster";
        } else if (holder_ == "stock") {
            s.why = "slot_stock";
            s.reason = "the stock map holds the slot";
        } else if (holder_ == "foreign") {
            s.why = "slot_foreign";
            s.reason = "another app holds the slot";
        } else {
            s.why = "waiting";
            s.reason = layer_reason_;
        }
    } else if (layer_state_ == "error") {
        s.state = "error";
        s.why = "refused";
        s.reason = layer_reason_;
        s.page = decode;
    } else {
        s.state = "idle";   /* stalled: no frames yet, or none for idle_ms */
        s.page = decode;
        s.reason = stream;
        s.stream_reason = !stream.empty();
        /* the layer just made, not shown yet (its first frame on its way: as
         * after each step of the HUD's size), or hidden and just asked to
         * show (the phone's first picture): settling, not the phone's frames
         * stopped */
        s.settling = layer_ && (layer_state_ == "hidden" ? lo_.visible || show_due_
                                                         : layer_state_ == "stalled" && !layer_shown_);
        s.why = s.settling ? "no_picture" : "stalled";
    }
    return s;
}

}  // namespace woc
