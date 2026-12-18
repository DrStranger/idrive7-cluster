// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: sizes up to 100 % kept; the status
// reports the size in effect and the HUD's widest (hud_max_pct) from the HUD map's feed, and the size
// and place as asked (hud_width_asked, hud_x_asked, hud_y_asked). 2026-12-14, DrStranger: the cluster's
// source (the phone's map or the centre screen's copy), each one's standby, the HUD the phone's only.
// 2026-12-14, DrStranger: the source left forgotten by the cluster's feed at a switch; the phone's VPP-made
// part as its standby; the copy kept through its host's short gap. 2026-12-15, DrStranger: the HUD's turn
// arrow over the HUD map (send_hud_card, follow_hud_card), its setting and state in the status. 2026-12-16,
// DrStranger: why the HUD map is not shown in the status (hud_why, hud_reason, hud_others: shared, from the
// renderer's status text, apps_shown_on). 2026-12-18, DrStranger: a speed camera under the HUD's arrow (set_hud_cam),
// the tall HUD card wherever it fits, the status's hud_cam, hud_card on only with the arrow drawn; the status
// line (status_line), moved here from main.cpp as it was, for its test. 2026-12-18, DrStranger: the HUD map only
// while a navigation guides: the gate in follow(), the status field hud_map_when.
#include "map_feeds.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "control.h"
#include "log.h"

namespace woc {

const int64_t MapFeeds::kHostGraceMs;

namespace {

/* What the cluster's feed calls its source's stream in the log. */
const char *stream_name(Source s)
{
    return s == Source::Mirror ? "the centre screen's copy" : "CarPlay's cluster stream";
}

}  // namespace

namespace {

/* Whether line from at reads as the tail the renderer prints after a
 * layer's " on " (cluster-render server.cpp, status): "<target>, <class> z
 * <z>[, guide_hold 0][, yield 0]: <state>[ - <reason>]", the target one word,
 * the state lower-case letters; the target and the state to *target, *state. */
bool layer_tail(const std::string &line, size_t at, std::string *target, std::string *state)
{
    const size_t comma = line.find(", ", at);
    if (comma == std::string::npos || comma == at || line.find(' ', at) < comma)
        return false;
    size_t p = comma + 2;
    bool klass = false;
    for (const char *k : {"ambient", "content", "overlay", "alert"}) {
        const size_t n = std::strlen(k);
        if (line.compare(p, n, k) == 0 && line.compare(p + n, 3, " z ") == 0) {
            p += n + 3;
            klass = true;
            break;
        }
    }
    if (!klass)
        return false;
    if (p < line.size() && line[p] == '-')
        p++;
    const size_t digits = p;
    while (p < line.size() && line[p] >= '0' && line[p] <= '9')
        p++;
    if (p == digits)
        return false;
    for (const char *o : {", guide_hold 0", ", yield 0"})
        if (line.compare(p, std::strlen(o), o) == 0)
            p += std::strlen(o);
    if (line.compare(p, 2, ": ") != 0)
        return false;
    const size_t from = p + 2;
    for (p = from; p < line.size() && line[p] >= 'a' && line[p] <= 'z';)
        p++;
    if (p == from || (p < line.size() && line.compare(p, 3, " - ") != 0))
        return false;
    *target = line.substr(at, comma - at);
    *state = line.substr(from, p - from);
    return true;
}

}  // namespace

std::string apps_shown_on(const std::string &report, const std::string &target, const std::string &self)
{
    std::vector<std::string> apps;
    size_t at = 0;
    while (at < report.size()) {
        size_t end = report.find('\n', at);
        if (end == std::string::npos)
            end = report.size();
        const std::string line = report.substr(at, end - at);
        at = end + 1;
        /* "layer N <kind> of <app> on <target>, <class> z <z>...: <state>[ - <reason>]";
         * the app's name is the client's own and can hold " on <target>, "
         * itself, so the layer's target is the one " on " that the tail
         * follows; with none, or more than one (the app's name, or the
         * reason, reads as a tail too), the line is left out */
        if (line.compare(0, 6, "layer ") != 0)
            continue;
        const size_t of = line.find(" of ");
        if (of == std::string::npos)
            continue;
        size_t on = std::string::npos, found = 0;
        std::string on_target, state;
        for (size_t t = line.find(" on ", of + 4); t != std::string::npos; t = line.find(" on ", t + 1)) {
            std::string tt, ts;
            if (t > of + 4 && layer_tail(line, t + 4, &tt, &ts)) {
                on = t;
                on_target = tt;
                state = ts;
                found++;
            }
        }
        if (found != 1 || on_target != target || state != "shown")
            continue;
        const std::string app = line.substr(of + 4, on - of - 4);
        if (app == self)
            continue;
        if (std::find(apps.begin(), apps.end(), app) == apps.end())
            apps.push_back(app);
    }
    std::string text;
    for (const std::string &a : apps)
        text += (text.empty() ? "" : ", ") + a;
    return text;
}

MapFeeds::MapFeeds(const FeedConfig &base, bool cluster, bool hud, unsigned hud_fps, bool hud_route)
    : base_(base), hud_fps_(hud_fps), cluster_on_(cluster), hud_on_(hud), route_(hud_route), gate_open_(!hud_route)
{
    base_.target = "map";
    if (base_.hud_width_pct > kFSeriesHudMaxPct)
        base_.hud_width_pct = kFSeriesHudMaxPct;
    follow();
}

void MapFeeds::follow()
{
    /* A feed made while the other is there starts from its newest picture:
     * the HUD's is made first, so it can still take the cluster's. While
     * the copy is on the cluster neither takes the other's: the HUD starts
     * from the phone's standby, the cluster from the copy's. */
    const bool phone = cluster_source_ == Source::Phone;
    const Stream &hs = stream_[at(Source::Phone)];
    /* the HUD's only while its gate is open too (hud_route.h) */
    const bool hud_want = hud_on_ && gate_open_;
    if (hud_want && !hud_) {
        FeedConfig fc = base_;
        fc.target = "hud";
        fc.rect = MapRect();   /* map_rect is the cluster's */
        fc.video.fps = hud_fps_;
        /* pan_blocks as the cluster's: while the cluster's writes wait for
         * the budget, a moving HUD frame goes as packed blocks, a third of
         * the bytes, so with both shown neither starves the other; alone,
         * the HUD goes exact */
        fc.vpp_scale = false;   /* the HUD scales whole frames */
        fc.always_packed = false;   /* cluster map only */
        hud_.reset(new MapFeed(fc));
        hud_->set_stream(hs.live, hs.frozen, hs.picture);
        /* the cluster's picture only while it has one of the phone's (not
         * while it waits for the phone's first frame); a standby only whole */
        if (phone) {
            if (!need_whole_)
                hud_->changed(id_[at(Source::Phone)]);
        } else if (have_[at(Source::Phone)] && !standby_part_.set()) {
            copy_ = standby_[at(Source::Phone)];
            hud_->hold(&copy_, id_[at(Source::Phone)]);
        }
        log_info("hud: on, at most %u frames a second", hud_fps_);
        hud_card_at_ = HudCardPlace();
        send_hud_card();
    }
    if (cluster_on_ != !!cluster_) {
        /* off, its connection closes: the renderer drops its layer and the
         * KOMBI shows its own content again */
        const size_t c = at(cluster_source_);
        if (cluster_on_) {
            cluster_.reset(new MapFeed(base_));
            cluster_->set_whole_in_host(!phone);
            cluster_->set_stream_name(stream_name(cluster_source_));
            need_whole_ = false;
            copy_in_host_ = false;   /* not hosted yet: the copy not kept for a host */
            host_lost_ms_ = -1;
            if (phone && hud_ && hud_->latest(&copy_)) {
                cluster_->hold(&copy_, id_[c]);
            } else if (have_[c] && !(phone && standby_part_.set())) {
                copy_ = standby_[c];
                cluster_->hold(&copy_, id_[c]);
            } else if (!phone) {
                need_whole_ = true;
            }
            stream_to_cluster();
            cluster_->set_picture_coming(coming_[c]);
            send_card();
        } else {
            /* nothing while the cluster waits for its source's first frame:
             * its feed has no picture of it */
            if (!need_whole_ && phone) {
                if (hud_ && hud_->picture_elsewhere() && cluster_->latest(&copy_))
                    hud_->hold(&copy_, id_[c]);
            } else if (!need_whole_) {
                /* the copy's newest, for the cluster's next feed or the
                 * copy's next turn */
                have_[c] = cluster_->newest_whole(&standby_[c], now_ms_);
            }
            cluster_.reset();
            need_whole_ = false;
            copy_in_host_ = false;
            host_lost_ms_ = -1;
        }
        log_info("cluster: %s", cluster_on_ ? "on" : "off");
    }
    if (!hud_want && hud_) {
        /* its connection closes: the renderer drops its layer (and its
         * card's) and lets the HUD's slot go; the HUD's widest kept for the
         * status while the gate keeps it away, from a feed that knew it */
        if (hud_->hud_max() > 0)
            hud_max_last_ = hud_->hud_max();
        hud_.reset();
        copy_ = std::vector<uint8_t>();
        hud_card_at_ = HudCardPlace();
        log_info("hud: off");
    }
}

void MapFeeds::set_cluster(bool on)
{
    cluster_on_ = on;
    follow();
}

void MapFeeds::set_hud(bool on)
{
    hud_on_ = on;
    follow();
}

void MapFeeds::set_hud_route(bool route, bool open, const std::string &why, const std::string &reason)
{
    route_ = route;
    gate_why_ = why;
    gate_reason_ = reason;
    if (open == gate_open_)
        return;
    gate_open_ = open;
    follow();
}

bool MapFeeds::wants_frames(Source s) const
{
    if (s == Source::Mirror)
        return !!cluster_;
    return cluster_ || (hud_ && hud_->takes_frames());
}

bool MapFeeds::unseen(Source s) const
{
    if (s == Source::Mirror)
        return cluster_ && cluster_->unseen();
    const bool hud = hud_ && hud_->takes_frames();
    if (cluster_source_ == Source::Mirror)
        return hud ? hud_->unseen() : !!cluster_;
    return (cluster_ || hud) && (!cluster_ || cluster_->unseen()) && (!hud || hud_->unseen());
}

void MapFeeds::set_picture_coming(Source s, bool coming)
{
    coming_[at(s)] = coming;
    if (cluster_ && cluster_source_ == s)
        cluster_->set_picture_coming(coming);
    if (hud_ && s == Source::Phone)
        hud_->set_picture_coming(coming);
}

bool MapFeeds::set_cluster_source(Source s, int64_t now_ms)
{
    now_ms_ = now_ms;
    if (s == cluster_source_)
        return true;
    const bool copy = s == Source::Mirror;
    if (copy && cluster_ && !cluster_->hosted()) {
        if (!refused_mirror_)
            log_info("cluster: not in a host's window: the centre screen's copy not shown, the phone's map kept");
        refused_mirror_ = true;
        return false;
    }
    refused_mirror_ = false;
    const size_t from = at(cluster_source_), to = at(s), phone = at(Source::Phone);
    /* the newest picture of the source leaving, for its return: none
     * rather than an older one. The cluster's only while it has one of that
     * source (not while it waits for its first frame: what it holds then
     * is the other's); the phone's a VPP-made part if that is what the
     * window shows; with no cluster, or nothing of the phone's on it, the
     * phone's is the HUD's. */
    if (from == phone && standby_part_.set()) {
        have_[from] = false;   /* a part of another time: made again below, or none */
        standby_part_ = OutputPart();
    }
    if (cluster_ && !need_whole_) {
        have_[from] = cluster_->newest_whole(&standby_[from], now_ms);
        if (!have_[from] && from == phone)
            have_[from] = cluster_->newest_part(&standby_[from], &standby_part_);
    } else if (from == phone && hud_) {
        have_[from] = hud_->newest_whole(&standby_[from], now_ms);
    }
    cluster_source_ = s;
    copy_in_host_ = copy && cluster_;   /* taken only while hosted */
    host_lost_ms_ = -1;
    /* the HUD waiting for the cluster's picture takes the phone's now (a
     * whole one) */
    if (copy && hud_ && hud_->picture_elsewhere() && have_[from] && !standby_part_.set()) {
        copy_ = standby_[from];
        hud_->hold(&copy_, id_[from]);
    }
    const char *start = "";
    if (cluster_) {
        cluster_->set_whole_in_host(copy);
        cluster_->set_stream_name(stream_name(s));
        /* nothing of the source leaving stays on the cluster's feed: not
         * shown again, given to the HUD or put aside as the other's */
        cluster_->forget_picture();
        bool started = false;
        if (have_[to]) {
            /* the cluster takes it as a frame (or as the part it is, if the
             * window's part is the same again); its buffer comes back spare */
            if (to == phone && standby_part_.set()) {
                started = cluster_->offer_part(&standby_[to], id_[to], standby_part_, now_ms);
            } else {
                cluster_->offer(&standby_[to], id_[to], now_ms);
                started = true;
            }
            have_[to] = false;
            if (to == phone)
                standby_part_ = OutputPart();
        }
        need_whole_ = !started;
        start = started ? ", from its newest picture" : ", hidden until its first frame";
        stream_to_cluster();
        cluster_->set_picture_coming(coming_[to]);
        send_card();
    }
    log_info("cluster: %s%s", copy ? "the centre screen's copy" : "the phone's map", start);
    return true;
}

void MapFeeds::stream_to_cluster()
{
    if (!cluster_)
        return;
    const Stream &st = stream_[at(cluster_source_)];
    cluster_->set_stream(st.live, st.frozen, need_whole_ ? Picture::None : st.picture);
}

void MapFeeds::keep_copy_hosted(int64_t now_ms)
{
    if (cluster_source_ != Source::Mirror || !cluster_)
        return;
    if (cluster_->hosted()) {
        if (host_lost_ms_ >= 0)
            log_info("cluster: in a host's window again after %lld ms: the centre screen's copy there again",
                     (long long)(now_ms - host_lost_ms_));
        host_lost_ms_ = -1;
        copy_in_host_ = true;
        return;
    }
    if (copy_in_host_ && host_lost_ms_ < 0) {
        host_lost_ms_ = now_ms;
        log_info("cluster: not in a host's window any more: the centre screen's copy kept for %lld s for it to come "
                 "back (a theme's rebuild), with no layer meanwhile",
                 (long long)(kHostGraceMs / 1000));
    }
    if (copy_in_host_ && now_ms - host_lost_ms_ < kHostGraceMs)
        return;
    if (copy_in_host_)
        log_info("cluster: not in a host's window for %lld s: the phone's map on it", (long long)(kHostGraceMs / 1000));
    else
        log_info("cluster: not in a host's window any more: the phone's map on it");
    set_cluster_source(Source::Phone, now_ms);
}

bool MapFeeds::host_grace() const
{
    /* the host just gone and not seen to yet (poll) counts too */
    return cluster_source_ == Source::Mirror && cluster_ && copy_in_host_ && !cluster_->hosted() &&
           (host_lost_ms_ < 0 || now_ms_ - host_lost_ms_ < kHostGraceMs);
}

void MapFeeds::set_hud_width(unsigned pct)
{
    if (pct > kFSeriesHudMaxPct)
        pct = kFSeriesHudMaxPct;
    base_.hud_width_pct = pct;
    if (hud_)
        hud_->set_hud_width(pct);
}

void MapFeeds::set_hud_offset(int dx, int dy)
{
    base_.hud_offset_x = dx;
    base_.hud_offset_y = dy;
    if (!hud_)
        return;
    hud_->set_hud_offset(dx, dy);
}

void MapFeeds::set_hud_keep_shown(bool keep)
{
    base_.hud_keep_shown = keep;
    if (hud_)
        hud_->set_hud_keep_shown(keep);
}

void MapFeeds::set_turn_card(bool on, bool top)
{
    card_on_ = on;
    card_top_ = top;
    send_card();
}

void MapFeeds::set_maneuver(const Maneuver &m)
{
    if (m == maneuver_)
        return;
    maneuver_ = m;
    send_card();
}

void MapFeeds::set_hud_card(bool on)
{
    if (on == hud_card_on_)
        return;
    hud_card_on_ = on;
    log_info("hud: turn arrow %s", on ? "on" : "off");
    send_hud_card();
}

void MapFeeds::set_hud_cam(const HudCam &c, const std::string &reader)
{
    cam_reader_ = reader;
    if (c == cam_)
        return;
    cam_ = c;
    send_hud_card();
}

void MapFeeds::send_card()
{
    send_cluster_card();
    send_hud_card();
}

void MapFeeds::send_cluster_card()
{
    if (!cluster_)
        return;
    /* none to draw, or no map to draw it over: nothing rendered */
    if (!card_on_ || maneuver_.kind == Maneuver::None || !card_has_map()) {
        cluster_->set_card(nullptr, 0, 0, 0, 0);
        return;
    }
    /* below the arrow the compact card, clear of the phone's street name
     * (turn_card.h) */
    const bool compact = !card_top_;
    render_turn_card(maneuver_, &card_, compact);
    cluster_->set_card(&card_, kTurnCardW, compact ? kTurnCardCompactH : kTurnCardH, kTurnCardX,
                       card_top_ ? kTurnCardTopY : kTurnCardBottomY);
}

HudCardPlace MapFeeds::hud_card_wanted() const
{
    HudCardPlace at;
    uint32_t tw = 0, th = 0;
    if ((!hud_arrow() && cam_.kind == HudCam::None) || !card_has_hud_map() || !hud_->hello_size(&tw, &th) ||
        !hud_card_place(tw, th, &at) || (!at.tall && !hud_arrow()))
        return HudCardPlace();
    return at;
}

/* The HUD's card: drawn for the HUD's size at its place there, the HUD
 * map's size and place aside (MapFeed::set_card on the HUD); the tall one
 * with the arrow and the camera where it fits, else the arrow's alone. */
void MapFeeds::send_hud_card()
{
    if (!hud_)
        return;
    const HudCardPlace at = hud_card_wanted();
    if (!at.w) {
        if (hud_card_at_.w)
            hud_->set_card(nullptr, 0, 0, 0, 0);
        hud_card_at_ = HudCardPlace();
        hud_card_arrow_ = hud_card_cam_ = false;
        return;
    }
    hud_card_arrow_ = hud_arrow();
    hud_card_cam_ = at.tall && cam_.kind != HudCam::None;
    if (at.tall)
        render_hud_card(hud_card_arrow_ ? maneuver_ : Maneuver(), hud_card_cam_ ? cam_ : HudCam(), &hud_card_,
                        at.scale);
    else
        render_hud_card(maneuver_, &hud_card_, at.scale);
    hud_->set_card(&hud_card_, at.w, at.h, at.x, at.y);
    hud_card_at_ = at;
}

void MapFeeds::follow_hud_card()
{
    if (hud_ && hud_card_wanted() != hud_card_at_)
        send_hud_card();
}

void MapFeeds::set_guide_hold(bool hold)
{
    base_.guide_hold = hold;
    if (cluster_)
        cluster_->set_guide_hold(hold);
}

size_t MapFeeds::poll_fds(std::vector<pollfd> *fds) const
{
    const size_t first = fds->size();
    for (const MapFeed *f : {cluster_.get(), hud_.get()})
        if (f) {
            fds->push_back(pollfd{f->fd(), (short)(f->fd() >= 0 ? (POLLIN | (f->wants_write() ? POLLOUT : 0)) : 0), 0});
            if (f->scale_fd() >= 0)
                fds->push_back(pollfd{f->scale_fd(), POLLIN, 0});
        }
    return first;
}

bool MapFeeds::connected() const
{
    return (!cluster_ || cluster_->connected()) && (!hud_ || hud_->connected());
}

bool MapFeeds::scaling_busy() const
{
    return (cluster_ && cluster_->scaling_busy()) || (hud_ && hud_->scaling_busy());
}

void MapFeeds::poll(int64_t now_ms)
{
    now_ms_ = now_ms;
    if (cluster_)
        cluster_->poll(now_ms);
    if (hud_)
        hud_->poll(now_ms);
    keep_copy_hosted(now_ms);
    feed_hud(now_ms);
    follow_hud_card();
}

bool MapFeeds::poll(int64_t now_ms, const std::vector<pollfd> &fds, size_t first)
{
    now_ms_ = now_ms;
    bool renderer_ev = false;
    auto revents_for = [&](const MapFeed *f) -> short {
        const int fd = f->fd();
        if (fd < 0)
            return 0;
        for (size_t i = first; i < fds.size(); i++)
            if (fds[i].fd == fd)
                return fds[i].revents;
        return POLLIN | POLLOUT;   /* newly created since poll_fds() */
    };
    for (MapFeed *f : {cluster_.get(), hud_.get()}) {
        if (!f)
            continue;
        const bool was_conn = f->connected();
        const short rev = revents_for(f);
        f->poll(now_ms, rev);
        if ((rev & (POLLIN | POLLHUP | POLLERR)) || f->connected() != was_conn)
            renderer_ev = true;
    }
    keep_copy_hosted(now_ms);
    feed_hud(now_ms);
    follow_hud_card();
    return renderer_ev;
}

/* Only while the cluster shows the phone's, and has a picture of it: the
 * copy never reaches the HUD. */
void MapFeeds::feed_hud(int64_t now_ms)
{
    if (cluster_source_ == Source::Phone && !need_whole_ && cluster_ && hud_ && hud_->takes_frames() &&
        hud_->wants_picture(now_ms) && cluster_->latest(&copy_))
        hud_->offer(&copy_, id_[at(Source::Phone)], now_ms);
}

int64_t MapFeeds::wake_in_ms(int64_t now_ms) const
{
    const int64_t c = cluster_ ? cluster_->wake_in_ms(now_ms) : -1, h = hud_ ? hud_->wake_in_ms(now_ms) : -1;
    return c < 0 ? h : h < 0 ? c : std::min(c, h);
}

/* The cluster's without a copy. The HUD's copy of a new picture is made
 * only when its scale is due (feed_hud), so a still map, and pictures
 * between two of its frames, cost the HUD nothing. The HUD alone takes the
 * frame itself, and so does it while the copy is on the cluster (the
 * phone's standby a copy then, else the frame itself). The copy's goes to
 * the cluster while it shows the copy, else to the copy's standby. */
void MapFeeds::offer(Source s, std::vector<uint8_t> *atlas, uint64_t id, int64_t now_ms)
{
    now_ms_ = now_ms;
    id = s == Source::Mirror ? id | kMirrorIdBit : id & ~kMirrorIdBit;
    const size_t i = at(s);
    id_[i] = id;
    /* aside: the copy's unless the cluster shows it, the phone's while the
     * copy is the cluster's source; a standby is only ever the newest */
    const bool to_cluster = cluster_ && s == cluster_source_;
    const bool aside = !to_cluster && (s == Source::Mirror || cluster_source_ == Source::Mirror);
    const bool hud = s == Source::Phone && !to_cluster && hud_ && hud_->takes_frames();
    if (aside) {
        if (hud)
            standby_[i].assign(atlas->begin(), atlas->end());
        else
            standby_[i].swap(*atlas);
    }
    have_[i] = aside;
    if (s == Source::Phone)
        standby_part_ = OutputPart();   /* whole, or none */
    if (hud)
        hud_->offer(atlas, id, now_ms);
    if (!to_cluster)
        return;
    const bool hidden = need_whole_;
    need_whole_ = false;
    cluster_->offer(atlas, id, now_ms);
    if (hidden)
        stream_to_cluster();   /* shown with it */
    if (s == Source::Phone) {
        if (hud_)
            hud_->changed(id);
        feed_hud(now_ms);
    }
}

void MapFeeds::offer_part(std::vector<uint8_t> *atlas, uint64_t id, const OutputPart &part, int64_t now_ms)
{
    now_ms_ = now_ms;
    id &= ~kMirrorIdBit;
    id_[at(Source::Phone)] = id;
    /* a part is of no use to the HUD or the standby (whole frames) */
    if (!cluster_ || cluster_source_ != Source::Phone || !cluster_->offer_part(atlas, id, part, now_ms))
        return;
    have_[at(Source::Phone)] = false;
    standby_part_ = OutputPart();
    if (!need_whole_)
        return;
    need_whole_ = false;
    stream_to_cluster();
}

/* A repeat is the source's last picture again: on the cluster while it
 * shows that source and has had a picture of it; the phone's also on the
 * HUD; a standby has that picture already. */
void MapFeeds::repeat(Source s, uint64_t id, int64_t now_ms)
{
    now_ms_ = now_ms;
    id = s == Source::Mirror ? id | kMirrorIdBit : id & ~kMirrorIdBit;
    id_[at(s)] = id;
    if (cluster_ && s == cluster_source_ && !need_whole_)
        cluster_->repeat(id, now_ms);
    if (s != Source::Phone)
        return;
    if (hud_)
        hud_->repeat(id, now_ms);
    feed_hud(now_ms);
}

void MapFeeds::set_stream(Source s, bool live, bool frozen, Picture picture)
{
    const bool had = card_has_map(), had_hud = card_has_hud_map();
    Stream &st = stream_[at(s)];
    st.live = live;
    st.frozen = frozen;
    st.picture = picture;
    if (s == cluster_source_)
        stream_to_cluster();
    if (hud_ && s == Source::Phone)
        hud_->set_stream(live, frozen, picture);
    if (had != card_has_map())
        send_cluster_card();   /* the card with the map */
    if (had_hud != card_has_hud_map())
        send_hud_card();   /* the HUD's arrow with the HUD's map */
}

FeedStatus MapFeeds::status(const std::string &decode, const std::string &stream, const std::string &stream_detail) const
{
    FeedStatus s;
    if (cluster_) {
        /* the phone's stream's reason is not the copy's */
        s = cluster_->status(decode, cluster_source_ == Source::Phone ? stream : std::string());
        if (host_grace() && s.state == "idle") {
            /* the copy waits for its host (a theme's rebuild), with no layer:
             * showing, as the phone's map would be on its own slot, so the
             * theme keeps its window open for it */
            s.state = "showing";
            s.reason.clear();
            s.stream_reason = false;
        }
    } else {
        s.state = "off";
        s.target = base_.target;
        s.page = decode;
        s.guide_hold = base_.guide_hold;
    }
    s.cluster = cluster_on_;
    s.hud = hud_on_;
    if (!hud_) {
        /* the HUD on and its gate closed: why (hud_route.h) */
        const bool gated = hud_on_ && !gate_open_;
        s.hud_state = "off";
        s.hud_why = gated ? gate_why_ : "off";
        s.hud_reason = gated ? gate_reason_ : "";
    } else {
        const FeedStatus h = hud_->status(decode, stream);
        s.hud_state = h.disabled ? "disabled" : h.state;
        /* why the HUD map is not shown, and in words */
        s.hud_why = h.disabled ? "disabled" : h.why;
        s.hud_settling = !h.disabled && h.settling;
        s.hud_reason = h.disabled ? "the cluster renderer disabled the hud target" : h.reason;
        if (s.hud_why == "stream_lost" && !stream_detail.empty())
            s.hud_reason = h.reason + ": " + stream_detail;
        /* other apps' layers shown on the HUD (a Cat Clusters HUD theme):
         * from the renderer's status text, asked for while active */
        if (hud_->connected())
            s.hud_others = apps_shown_on(hud_->report(), hud_->target());
        if (s.hud_why.empty() && !s.hud_others.empty())
            s.hud_why = "shared";
        if (!cluster_) {
            s.upload_cap_kb = h.upload_cap_kb;
            s.upload_reason = h.upload_reason;
        }
    }
    /* the size in effect: held to the widest of the HUD the HUD's feed was
     * told of (the cluster's hello can be older than the HUD's move); while
     * the gate keeps the feed away, the last connected one's */
    s.hud_max_pct = hud_ ? hud_->hud_max() : hud_on_ && !gate_open_ ? hud_max_last_ : 0;
    s.hud_width_pct = s.hud_max_pct && base_.hud_width_pct > s.hud_max_pct ? s.hud_max_pct : base_.hud_width_pct;
    s.hud_keep_shown = base_.hud_keep_shown;
    s.hud_map_when = route_ ? "route" : "always";
    s.hud_offset_x = hud_ ? hud_->hud_offset_x() : base_.hud_offset_x;
    s.hud_offset_y = hud_ ? hud_->hud_offset_y() : base_.hud_offset_y;
    s.hud_width_asked = base_.hud_width_pct;
    s.hud_x_asked = base_.hud_offset_x;
    s.hud_y_asked = base_.hud_offset_y;
    s.source = cluster_source_ == Source::Mirror ? "mirror" : "phone";
    /* the HUD's turn arrow: drawn; or no manoeuvre over a map that would
     * take it (a card with the camera alone has no arrow); or no map for
     * it (none on the HUD, not shown or not live) */
    const bool map_shown = hud_ && card_has_hud_map() && hud_->card_can_show();
    const bool drawn = hud_ && hud_->card_drawn();
    s.hud_turn_card = hud_card_on_;
    if (!hud_card_on_)
        s.hud_card = "off";
    else if (drawn && hud_card_arrow_)
        s.hud_card = "on";
    else if (map_shown && maneuver_.kind == Maneuver::None)
        s.hud_card = "no_route";
    else
        s.hud_card = "no_map";
    /* the camera under it: no room for the tall card on this HUD whatever
     * the file says; a camera and no map for it; the reader's state; drawn;
     * none in a fresh file */
    uint32_t tw = 0, th = 0;
    HudCardPlace at;
    const bool cam = cam_.kind != HudCam::None;
    if (map_shown && hud_->hello_size(&tw, &th) && !(hud_card_place(tw, th, &at) && at.tall))
        s.hud_cam = "no_room";
    else if (cam && !map_shown)
        s.hud_cam = "no_map";
    else if (cam_reader_ != "ok")
        s.hud_cam = cam_reader_;
    else if (cam && drawn && hud_card_cam_)
        s.hud_cam = "on";
    else if (!cam)
        s.hud_cam = "none";
    else
        s.hud_cam = "no_map";   /* its layer refused: none on the HUD for it */
    return s;
}

void MapFeeds::request_report()
{
    if (cluster_)
        cluster_->request_report();
    if (hud_)
        hud_->request_report();
}

std::string MapFeeds::report() const
{
    char line[192];
    const bool phone = have_[at(Source::Phone)], copy = have_[at(Source::Mirror)];
    std::snprintf(line, sizeof line, "pictures: cluster=%llu hud=%llu\nsource: %s; aside for a switch: %s%s\n",
                  (unsigned long long)(cluster_ ? cluster_->offered() : 0), (unsigned long long)(hud_ ? hud_->offered() : 0),
                  cluster_source_ == Source::Mirror ? "mirror" : "phone",
                  phone && copy ? "phone, mirror" : phone ? "phone" : copy ? "mirror" : "none",
                  need_whole_ ? "; the cluster waits for its source's first frame" : "");
    return line + (cluster_ ? cluster_->report() : std::string()) + (hud_ ? "--- hud\n" + hud_->report() : std::string());
}

std::string status_line(const FeedStatus &s, const char *turn_card, const char *turn_card_blocked,
                        const std::string &mirror, const std::string &snapshot, const std::string &turn)
{
    return "{\"ev\":\"status\",\"state\":" + json_escape(s.state) + ",\"target\":" + json_escape(s.target) +
           ",\"page\":" + json_escape(s.page) + ",\"reason\":" + json_escape(s.reason) +
           ",\"upload_cap_kb_per_s\":" + std::to_string(s.upload_cap_kb) +
           ",\"upload_reason\":" + json_escape(s.upload_reason) +
           ",\"hide_bmw_guidance\":" + (s.guide_hold ? "1" : "0") +
           ",\"guide_disabled\":" + (s.guide_disabled ? "1" : "0") +
           ",\"cluster\":" + (s.cluster ? "1" : "0") +
           ",\"hud\":" + (s.hud ? "1" : "0") + ",\"hud_state\":" + json_escape(s.hud_state) +
           /* why the HUD map is not shown ("" while it is), its reason, other apps on the HUD */
           hud_why_fields(s.hud_why, s.hud_reason, s.hud_others) +
           ",\"hud_width_pct\":" + std::to_string(s.hud_width_pct) +
           /* only once the HUD's size is known */
           (s.hud_max_pct ? ",\"hud_max_pct\":" + std::to_string(s.hud_max_pct) : std::string()) +
           ",\"hud_x\":" + std::to_string(s.hud_offset_x) + ",\"hud_y\":" + std::to_string(s.hud_offset_y) +
           /* as asked: what the settings say, which a HUD may hold to less */
           ",\"hud_width_asked\":" + std::to_string(s.hud_width_asked) +
           ",\"hud_x_asked\":" + std::to_string(s.hud_x_asked) + ",\"hud_y_asked\":" + std::to_string(s.hud_y_asked) +
           ",\"hud_keep_shown\":" + (s.hud_keep_shown ? "1" : "0") +
           /* the HUD map always or only while a navigation guides, in every line */
           ",\"hud_map_when\":" + json_escape(s.hud_map_when) +
           ",\"turn_card\":" + json_escape(turn_card) +
           /* only while a cluster setting keeps the card's manoeuvres away */
           (*turn_card_blocked ? ",\"turn_card_blocked\":" + json_escape(turn_card_blocked) : std::string()) +
           /* the HUD's turn arrow: its setting and where it is; the navigation's manoeuvre */
           ",\"hud_turn_card\":" + (s.hud_turn_card ? "1" : "0") + ",\"hud_card\":" + json_escape(s.hud_card) +
           /* the speed camera under it (hud_extras.h), in every line */
           ",\"hud_cam\":" + json_escape(s.hud_cam) + turn +
           /* only while hosted: otherwise the line is as it always was */
           (s.hosted ? ",\"hosted\":1" : "") +
           /* only with the copy of the centre screen (mirror_fifo set) */
           mirror +
           /* the snapshot of the centre screen: in every line */
           snapshot + "}";
}

}  // namespace woc
