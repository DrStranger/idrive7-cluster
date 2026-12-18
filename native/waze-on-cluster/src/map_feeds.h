// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: two sources for the cluster, the phone's
// map and the centre screen's copy (Source, set_cluster_source), each one's newest picture kept aside for a
// switch; the HUD always the phone's. 2026-12-14, DrStranger: nothing of a source left kept on the cluster's
// feed (no copy to the HUD or into the phone's standby); the phone's VPP-made part as its standby; the copy
// kept through its host's short gap (kHostGraceMs). 2026-12-15, DrStranger: the HUD's turn arrow over the
// HUD map (set_hud_card, card_has_hud_map), whatever the cluster shows, its setting and state in the status.
// 2026-12-16, DrStranger: why the HUD map is not shown (hud_why, hud_reason with the stream's detail,
// hud_others from the renderer's status text: apps_shown_on). 2026-12-18, DrStranger: a speed camera under the HUD's
// arrow (set_hud_cam: Cat Clusters' hud_extras.json, hud_extras.h), the HUD card always the tall one where it fits,
// its state in the status (hud_cam), hud_card on only with the arrow drawn; the status line (status_line, from
// main.cpp). 2026-12-18, DrStranger: the HUD map only while a navigation guides: the gate before the HUD's feed
// (set_hud_route, hud_route.h), the status field hud_map_when.
/* MapFeeds: the decoded map on the cluster, on the HUD, on both or on
 * neither, as the two settings say.
 *
 * The cluster's feed (map_feed.h), on `map`, is there while the cluster is
 * on; off, nothing of it exists, so the KOMBI shows its own content and no
 * guide hold is asked for. The HUD's is made while the HUD is on, beside
 * the cluster's. Off, nothing
 * of it exists: no connection, no layer, no thread, no copy. With neither,
 * wants_frames() is false: the capture decodes without pictures. With
 * feeds none of which is seen (MapFeed "Unseen"), unseen() is true: the
 * capture makes kUnseenFps pictures a second (picture_pace.h).
 *
 * With the HUD map only while a navigation guides (hud_map_when route,
 * hud_route.h) the HUD's feed is there only while the HUD is on and the
 * gate is open (set_hud_route): closed, nothing of it exists, its card
 * (the arrow, a speed camera) neither, and the status says why (hud_why
 * no_route, route_wait or route_soon, with hud_reason, hud_max_pct the
 * last connected feed's). A camera never makes the feed.
 *
 * Each feed is its own connection to the cluster renderer and its own
 * layer, so each slot is asked for, held and released on its own. A new
 * picture goes to the cluster's feed without a copy; the HUD's feed gets a
 * copy of the newest (MapFeed::latest) when its next frame is due, at most
 * hud_fps a second, and scales it on a worker thread to the size it is
 * shown at. A picture the same as the last goes to each feed as a repeat:
 * the cluster's last frame and the HUD's last scaled one again, with no
 * copy and no scaling, so both layers stay fed. cluster-render writes the
 * HUD's frames from the HUD's share of the upload budget (its README.md
 * "Upload budget"): a frame goes while the share has any allowance left,
 * exact, into debt, or as packed 4x4 blocks while it moves and the
 * cluster's writes wait (pan_blocks, as the cluster's), and waits while the
 * share is in debt.
 *
 * The HUD alone takes each frame itself, without a copy, with the whole
 * upload budget, at most hud_fps a second, and repeats as with the cluster.
 * A feed made while the other is there starts from its newest picture.
 *
 * The app's status is the cluster's (state off while it is off), with the
 * HUD's own state beside it (FeedStatus::hud_state): off, disabled as
 * cluster-render reports it, or its feed's state, and the source the
 * cluster shows (FeedStatus::source). Why the HUD map is not shown, as a
 * short code (FeedStatus::hud_why: off, disabled, the HUD feed's why, or
 * shared while it is shown with another app's layers shown on the HUD,
 * named in hud_others from the renderer's status text, which
 * request_report() asks of each feed there is, the HUD's also without the
 * cluster's), with its reason (hud_reason; a lost stream's with its
 * detail, which tells a missed start from a decoder that gave up).
 *
 * Two sources (Source): the phone's map and the centre screen's copy (the
 * mirror, mirror.h), each its own producer. The cluster shows one of them
 * (set_cluster_source), the HUD always the phone's. The copy's frames carry
 * kMirrorIdBit in their ids, so no feed takes one source's picture for the
 * other's (MapFeed's await). The source the cluster does not show keeps its
 * newest picture aside, its standby: a new frame swapped in, copied only
 * when the HUD takes it too; its repeats are that picture again. A switch
 * starts the cluster from the standby in the same call, and puts the
 * newest picture of the source leaving aside for its return (the phone's:
 * a whole picture, or with hosted_vpp_scale the VPP-made part the window
 * showed, given back as that part when the window's part is the same
 * again). The cluster's feed then forgets every picture of the source
 * leaving (MapFeed::forget_picture): with no standby its layer is hidden
 * until the new source's first frame, and meanwhile the cluster has no
 * picture at all, so neither a repeat, the layer, the HUD (feed_hud, a HUD
 * made or the cluster turned off then) nor the next switch's standby ever
 * gets the other source's picture.
 *
 * While the copy is on the cluster: the phone's frames go to the HUD as to
 * the HUD alone (and to the phone's standby), its repeats to the HUD only;
 * nothing of the cluster's reaches the HUD (no copy of its picture, no
 * changed(), no repeat, none at a feed made or dropped); the copy fills the
 * host's rect whole (MapFeed::set_whole_in_host) and never the cluster's
 * own slot. The host gone (a theme's rebuild drops its layers, and the
 * host with them, for a moment), the copy stays the cluster's source for
 * kHostGraceMs with no layer anywhere (the gate told it is still hosted,
 * cluster_hosted_shown, and the status still showing, as the phone's map
 * shows on its own slot meanwhile: so the theme keeps its window open),
 * and comes back in the host's rect when the host does; still gone then,
 * the phone's map at once. A cluster's feed made while the copy is the
 * source and never hosted: the phone's at once. There is no turn card and
 * no part for the decoder; and without the HUD
 * the phone's pictures are unseen (kUnseenFps, for the standby). The
 * functions without a source are the phone's, as before the copy. */
#ifndef WOC_MAP_FEEDS_H
#define WOC_MAP_FEEDS_H

#include <poll.h>
#include <stdint.h>

#include <memory>
#include <string>
#include <vector>

#include "map_feed.h"
#include "turn_card.h"

namespace woc {

/* Whose picture a feed is given: the phone's map, or the centre screen's
 * copy. */
enum class Source { Phone, Mirror };
/* Set in every id of the copy's frames (MapFeeds sets it), never in the
 * phone's (MapFeeds clears it): a producer's frame ids count from 1. */
const uint64_t kMirrorIdBit = 1ull << 62;

/* The apps other than self with a layer shown on target in the renderer's
 * status text (MapFeed::report: "layer N <kind> of <app> on <target>, ...:
 * shown"), each once, in their order there, ", " between; "" for none. The
 * layer's target is the " on " its tail follows, not one in the app's name;
 * a line that reads two ways is left out. */
std::string apps_shown_on(const std::string &report, const std::string &target,
                          const std::string &self = "waze-on-cluster");

class MapFeeds {
public:
    using Source = woc::Source;

    /* base: the cluster's feed; cluster, hud: each on from the start, the
     * HUD at hud_fps frames a second at most; hud_route: the HUD map only
     * while a navigation guides (hud_map_when route), its gate closed until
     * set_hud_route opens it, the status saying route_wait meanwhile. */
    MapFeeds(const FeedConfig &base, bool cluster, bool hud, unsigned hud_fps, bool hud_route = false);

    /* The source the cluster shows from now on (the phone's from the
     * start), switched at once (the header's "Two sources"): the cluster's
     * feed whole in its host's rect for the copy (MapFeed::set_whole_in_host),
     * the source's stream state, its standby or, without one, its layer
     * hidden until its first frame, the turn card, a log line. The copy only
     * while the cluster's feed is hosted, or there is none: false, the
     * phone's kept. */
    bool set_cluster_source(Source s, int64_t now_ms);
    Source cluster_source() const { return cluster_source_; }
    /* The copy waits this long for its host to come back. */
    static const int64_t kHostGraceMs = 8000;

    /* The cluster's feed is in a host's window, shown there: where the copy
     * can go (the gate's input); and while the copy on the cluster waits
     * for its host to come back (kHostGraceMs). */
    bool cluster_hosted_shown() const { return cluster_ && (cluster_->host_shown() || host_grace()); }

    /* The cluster and the HUD on or off, each at once. */
    void set_cluster(bool on);
    void set_hud(bool on);
    /* The HUD setting. */
    bool hud_on() const { return hud_on_; }
    /* The HUD map's gate (hud_route.h), each pass: route, hud_map_when route
     * (the status's hud_map_when); open, the HUD's feed is made while the
     * HUD is on (as before); closed, it is not there (its connection closed
     * at once: the renderer drops its layer and its card's, and lets the
     * slot go), and while the HUD is on the status's hud_why and
     * hud_reason are why and reason. */
    void set_hud_route(bool route, bool open, const std::string &why, const std::string &reason);
    /* A feed takes frames: the cluster's, or the HUD's with its layer made
     * and not disabled; the copy's, the cluster's only. */
    bool wants_frames(Source s = Source::Phone) const;
    /* Of those, none is seen (MapFeed::unseen): the pictures go down to
     * kUnseenFps a second (picture_pace.h) until one is. The phone's while
     * the copy is on the cluster: the HUD's, unseen without it (they only
     * keep the standby); the copy's: the cluster's, whichever it shows. */
    bool unseen(Source s = Source::Phone) const;
    /* The source's producer has its newest picture on its way
     * (MapFeed::set_picture_coming), to the feeds it goes to. */
    void set_picture_coming(bool coming) { set_picture_coming(Source::Phone, coming); }
    void set_picture_coming(Source s, bool coming);
    /* The HUD map's size and place as asked, kept for a HUD feed made
     * later; the status has the place as far as the HUD's feed puts it. */
    void set_hud_width(unsigned pct);
    void set_hud_offset(int dx, int dy);
    /* The HUD map kept shown over the stock HMI's pop-ups or not, kept for a
     * HUD feed made later. */
    void set_hud_keep_shown(bool keep);
    int hud_offset_x() const { return base_.hud_offset_x; }
    int hud_offset_y() const { return base_.hud_offset_y; }
    /* The cluster map layer's guide_hold. */
    void set_guide_hold(bool hold);
    /* The turn card over the cluster's map (turn_card.h): the manoeuvre it
     * shows (kind None: none) and where (top: at the top of the map; else
     * below the phone's position arrow), or no card at all while !on. Kept
     * for a cluster feed made later. */
    void set_turn_card(bool on, bool top);
    void set_maneuver(const Maneuver &m);
    const Maneuver &maneuver() const { return maneuver_; }
    /* The HUD's turn arrow (turn_card.h render_hud_card) over the HUD map,
     * or none while !on (on from the start): the manoeuvre the cluster's
     * card shows, at hud_card_place by the HUD's size in the renderer's
     * hello, whatever size and place the map has there (made again when
     * the hello names another size), only while card_has_hud_map() and a
     * manoeuvre is there, and on the HUD only while its map is shown and
     * live there (MapFeed::set_card). The HUD shows the phone's map only,
     * so the arrow stays while the cluster shows the copy. Kept for a HUD
     * feed made later. The status says the setting (hud_turn_card) and
     * where the arrow is (hud_card): on (the arrow drawn), off (the
     * setting), no_route (the map shown, no manoeuvre: a camera alone has
     * no arrow either) or no_map (no HUD map shown and live for it). */
    void set_hud_card(bool on);
    bool hud_card() const { return hud_card_on_; }
    /* The speed camera another app asks for under the arrow (hud_extras.h:
     * Cat Clusters' hud_extras.json; kind None: none) and the reader's state
     * (absent, bad, stale or ok), each pass of the main loop: the card is
     * there while the arrow is or a camera is, over a live HUD map, and it
     * is the tall card wherever that fits (hud_card_place), so a camera
     * that comes or goes changes its pixels and never its layer; where only
     * the arrow's card fits, the arrow alone and no camera. The status says
     * where the camera is (hud_cam), the first that holds: no_room (the HUD
     * map shown and the tall card does not fit this HUD, whatever the file
     * says, so an app that draws the camera itself when there is no room
     * here does not flip between the two), no_map (a camera, no HUD map
     * shown and live for it), the reader's stale, absent or bad, on (the
     * camera drawn), none (the file fresh, no camera). */
    void set_hud_cam(const HudCam &c, const std::string &reader = "ok");
    const HudCam &hud_cam() const { return cam_; }

    /* For poll(): each feed's renderer socket and scale-worker wakeup fd, appended. */
    size_t poll_fds(std::vector<pollfd> *fds) const;
    void poll(int64_t now_ms);
    /* Polls each feed using revents from fds[first..]; returns true when any
     * renderer socket reported input/hangup/error or its connection changed. */
    bool poll(int64_t now_ms, const std::vector<pollfd> &fds, size_t first);
    bool connected() const;
    bool scaling_busy() const;
    /* Until poll() has work for a feed that scales (the HUD's, or the
     * cluster's while hosted): a scaled frame to take, or the next one due
     * (-1: none). */
    int64_t wake_in_ms(int64_t now_ms) const;

    /* A source's new picture (*atlas taken, a buffer to fill next back, as
     * MapFeed::offer), or the same picture again. */
    void offer(std::vector<uint8_t> *atlas, uint64_t id, int64_t now_ms) { offer(Source::Phone, atlas, id, now_ms); }
    void offer(Source s, std::vector<uint8_t> *atlas, uint64_t id, int64_t now_ms);
    void repeat(uint64_t id, int64_t now_ms) { repeat(Source::Phone, id, now_ms); }
    void repeat(Source s, uint64_t id, int64_t now_ms);
    /* hosted_vpp_scale: the part the cluster's feed asks the phone's decoder
     * for (MapFeed::part), while the HUD is off (its feed scales the whole
     * frame) and the cluster shows the phone's; and a frame of the phone's
     * that is a part, to the cluster's feed only (none while it shows the
     * copy: the HUD and the standby take whole frames). */
    OutputPart part() const
    {
        return cluster_ && !hud_ && cluster_source_ == Source::Phone ? cluster_->part() : OutputPart();
    }
    void offer_part(std::vector<uint8_t> *atlas, uint64_t id, const OutputPart &part, int64_t now_ms);
    /* A source's stream (MapFeed::set_stream): to the cluster while it shows
     * that source, the phone's also to the HUD. */
    void set_stream(bool live, bool frozen, Picture picture) { set_stream(Source::Phone, live, frozen, picture); }
    void set_stream(Source s, bool live, bool frozen, Picture picture);

    /* stream_detail: the phone's stream's detail (VideoProducer::stream_detail),
     * in hud_reason when the HUD's map is not shown for its loss. */
    FeedStatus status(const std::string &decode, const std::string &stream = std::string(),
                      const std::string &stream_detail = std::string()) const;
    /* The renderer's status text of each feed there is (MapFeed::request_report). */
    void request_report();
    std::string report() const;

    /* The cluster's renderer holds its map layer to this many updates a
     * second for another app (MapFeed::fps_cap); 0: not held, or no
     * cluster feed. The HUD's pictures come from the same decode at
     * hud_fps, which picture_rate keeps as a floor. */
    unsigned fps_cap() const { return cluster_ ? cluster_->fps_cap() : 0; }
    std::string fps_cap_app() const { return cluster_ ? cluster_->fps_cap_app() : std::string(); }

    /* The cluster's feed while there is one, else null. */
    MapFeed *cluster() { return cluster_.get(); }
    /* A map on the cluster for the turn card to go over: the cluster's feed
     * showing the phone's, its stream live and its picture shown. */
    bool card_has_map() const
    {
        const Stream &p = stream_[0];
        return cluster_ && cluster_source_ == Source::Phone && p.live && !p.frozen && p.picture == Picture::Shown;
    }
    /* The HUD's feed while there is one, else null. */
    MapFeed *hud_feed() { return hud_.get(); }
    /* A map on the HUD for its turn arrow to go over: the HUD's feed, the
     * phone's stream live, not frozen and its picture shown (the HUD shows
     * the phone's only, whatever the cluster shows). */
    bool card_has_hud_map() const
    {
        const Stream &p = stream_[0];
        return hud_ && p.live && !p.frozen && p.picture == Picture::Shown;
    }

private:
    struct Stream {
        bool live = false, frozen = false;
        Picture picture = Picture::None;
    };
    static size_t at(Source s) { return s == Source::Mirror ? 1 : 0; }

    /* Each feed made or dropped to match its setting. */
    void follow();
    /* The HUD's copy of the newest picture, when it is due. */
    void feed_hud(int64_t now_ms);
    /* The card the settings and the manoeuvre make, to the cluster's feed,
     * and the HUD's arrow to the HUD's (send_hud_card). */
    void send_card();
    void send_cluster_card();
    void send_hud_card();
    /* Where the HUD's card goes now (w 0: none): the arrow (on and a
     * manoeuvre) or a camera, a map for it and a place on the HUD's size;
     * a camera alone only where the tall card fits. */
    HudCardPlace hud_card_wanted() const;
    /* The arrow to draw: on and a manoeuvre. */
    bool hud_arrow() const { return hud_card_on_ && maneuver_.kind != Maneuver::None; }
    /* Each poll: the HUD's arrow sent again when where it goes changed (a
     * hello of another size, the HUD's renderer connected). */
    void follow_hud_card();
    /* The cluster's source's stream to its feed: hidden while it waits for
     * that source's first frame (need_whole_). */
    void stream_to_cluster();
    /* The copy is on the cluster and its feed is not hosted any more: the
     * phone's on it once kHostGraceMs have gone by (at once if it never
     * was in a host since the switch). */
    void keep_copy_hosted(int64_t now_ms);
    /* The copy on the cluster, its host gone at most kHostGraceMs ago. */
    bool host_grace() const;

    FeedConfig base_;
    unsigned hud_fps_;
    bool cluster_on_, hud_on_;
    /* the HUD map's gate (set_hud_route): hud_map_when route, open, why
     * and reason while closed; the widest of the HUD the last connected HUD
     * feed knew, for the status while the gate keeps the feed away */
    bool route_, gate_open_;
    std::string gate_why_ = "route_wait", gate_reason_;
    unsigned hud_max_last_ = 0;
    std::unique_ptr<MapFeed> cluster_, hud_;
    std::vector<uint8_t> copy_;   /* a picture on its way from one feed to the other */
    uint64_t id_[2] = {0, 0};     /* each source's newest frame's */
    Stream stream_[2];
    bool coming_[2] = {false, false};   /* set_picture_coming */
    Source cluster_source_ = Source::Phone;
    /* Each source's newest picture while the cluster does not show it
     * (have_: there is one). */
    std::vector<uint8_t> standby_[2];
    bool have_[2] = {false, false};
    /* The phone's standby is a VPP-made part, this one; unset: a whole
     * picture. */
    OutputPart standby_part_;
    bool copy_in_host_ = false;     /* the copy on the cluster has been in a host since the switch */
    int64_t host_lost_ms_ = -1;     /* ... and its host went then; -1: not gone */
    /* The cluster's feed has no picture of its source: its layer hidden,
     * its source's repeats kept from it, until its first frame. */
    bool need_whole_ = false;
    bool refused_mirror_ = false;   /* set_cluster_source(Mirror) refused, as last logged */
    int64_t now_ms_ = 0;            /* the time last given, for follow() */
    bool card_on_ = false, card_top_ = false;
    Maneuver maneuver_;
    std::vector<uint8_t> card_;
    bool hud_card_on_ = true;
    HudCardPlace hud_card_at_;      /* where the HUD's card was last sent (w 0: none) */
    std::vector<uint8_t> hud_card_;
    /* the speed camera under the arrow (set_hud_cam), the reader's state,
     * and what the card last sent has in it */
    HudCam cam_;
    std::string cam_reader_ = "absent";
    bool hud_card_arrow_ = false, hud_card_cam_ = false;
};

/* The status line of the control socket (control.h, "tool -> owner") for
 * s: turn_card, the cluster's turn card's setting; turn_card_blocked, why
 * the turn card gets no manoeuvres (cluster_nav_view.h), "" when nothing
 * keeps them away; mirror, the copy of the centre screen's fields
 * (Mirror::status_fields), "" without it; snapshot, the snapshot's
 * (Snapshot::status_fields), always; turn, the navigation's manoeuvre's
 * (TurnStatus::fields), always. Here and not in main.cpp so that a test
 * reads the line itself (map_feed_test: hud_cam right after hud_card). */
std::string status_line(const FeedStatus &s, const char *turn_card, const char *turn_card_blocked,
                        const std::string &mirror, const std::string &snapshot, const std::string &turn);

}  // namespace woc

#endif
