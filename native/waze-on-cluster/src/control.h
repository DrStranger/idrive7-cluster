// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: hud_max_pct and the size and place as
// asked (hud_*_asked) in the status. 2026-12-14, DrStranger: the copy of the centre screen's command
// (mirror) and status fields (source, mirror*). 2026-12-15, DrStranger: the snapshot of the centre screen's
// command (snapshot) and status fields (snapshot, snapshot_detail). 2026-12-15, DrStranger: the HUD's turn
// arrow (turn_card's hud, hud_turn_card, hud_card) and the turn fields (turn*) in the status. 2026-12-15,
// DrStranger: the copy's map crops, zoom and shift, its status fields mirror_crop_now, mirror_rect, mirror_zoom,
// mirror_dx and mirror_dy; the snapshot taken during the copy. 2026-12-16, DrStranger: why the HUD map is not
// shown in the status (hud_why, hud_reason, hud_others: hud_why_fields); the free map's zoom around its car.
// 2026-12-18, DrStranger: the speed camera under the HUD's arrow in the status (hud_cam).
// 2026-12-18, DrStranger: the HUD map only while a navigation guides: its command (hud_map), the status's
// hud_map_when and hud_why's no_route, route_wait and route_soon.
// 2026-12-19, DrStranger: the status's turn fields of format 2 (turn_v, turn_kind, turn_m, turn_m_exact,
// turn_m_age_ms, turn_angle, turn_side, route_state, turn2, turn2_gap_m).
/* The control socket: newline-delimited JSON between its owner (the app)
 * and the tool (README.md "Using it").
 *
 *   owner -> tool  {"cmd":"cluster","on":"0"|"1"}  the map on the cluster off or on
 *                  {"cmd":"hud","on":"0"|"1"}  the map on the HUD off or on
 *                  {"cmd":"hud","hud_width_pct":"0"|"20".."100"}  the HUD map's size
 *                  {"cmd":"hud","hud_x":"-800".."800","hud_y":...}  where it is, from the centre
 *                  {"cmd":"hud","hud_keep_shown":"0"|"1"}  kept shown over BMW's pop-ups, or not
 *                  {"cmd":"guide","hide":0|1}  BMW's turn box hidden or not (guide_setting.h)
 *                  {"cmd":"turn_card","mode":"off"|"bottom"|"top"}  the turn card over the map (turn_card_setting.h)
 *                  {"cmd":"turn_card","hud":"0"|"1"}  the HUD's turn arrow over the HUD map off or on
 *                  (render_hud_card; kept in turn_card_state_file; mode and hud may come together)
 *                  {"cmd":"hud_map","when":"always"|"route"}  the HUD map whenever the HUD is
 *                  on, or only while a navigation guides (hud_route.h); kept (hud_route_state_file)
 *                  {"cmd":"maneuver","kind":...,"distance":...,"road":...,"exit":...}  what the card shows
 *                  (turn_card.h's kinds; "exit": a roundabout's, in degrees); kind "none": nothing
 *                  {"cmd":"mirror","mode":"off"|"carplay"}  the copy of the centre screen (mirror.h)
 *                  off, or on while CarPlay is on the centre screen; kept (mirror_state_file)
 *                  {"cmd":"mirror","test":"15"|"0"}  a 15-minute test that skips the CarPlay check,
 *                  never kept; "0" ends it
 *                  {"cmd":"mirror","crop":"map"|"map_route"|"map_free"|"map_cards"|"full"|"dock_left"|
 *                  "dock_right"|"X,Y,W,H"}  the part of the 1920x720 screen copied (mirror_setting.h;
 *                  map: map_route while CarPlay guides, else map_free)
 *                  {"cmd":"mirror","zoom":"+1"|"-1"|"0"}  the crop 0.9 times (+1: the map larger) or
 *                  1/0.9 times as large, -5..5 steps, around the car (map_route, map_free) or its
 *                  centre; 0: none
 *                  {"cmd":"mirror","shift":"up"|"down"|"left"|"right"|"reset"}  the crop moved a step
 *                  (24 or 32 px of the screen; up: the part copied higher), -10..10 each; reset: none
 *                  (the zoom kept)
 *                  {"cmd":"mirror","fps":"5"|"10"|"15"}  the grabber's frames a second
 *                  (any of mode, test, crop, zoom, shift and fps in one command, each kept; each
 *                  lets a failed grabber start again, and mode or test ends a hold after a crash
 *                  or a lack of resources)
 *                  {"cmd":"snapshot"}  one JPEG of the centre screen into screen.jpg beside
 *                  fifo_path, once CarPlay's main-screen connection has been up for 2 s (120 s
 *                  at most; 10 s without the copy, which reads it), for Save logs (snapshot.h);
 *                  the copy's grabber stopped for it and started again after it (the copy keeps
 *                  its last picture meanwhile); refused while one is being taken; again while
 *                  it waits: the wait starts again
 *   tool -> owner  {"ev":"status",...,"hide_bmw_guidance":0|1,"guide_disabled":0|1,
 *                   "cluster":0|1,"hud":0|1,"hud_state":"off"|"disabled"|"idle"|"starting"|"showing"|...,
 *                   "hud_why":""|"off"|"disabled"|"no_route"|"route_wait"|"route_soon"|"no_renderer"|
 *                   "refused"|"no_phone_stream"|"stream_lost"|"no_picture"|"blank"|"frozen"|"slot_stock"|
 *                   "slot_foreign"|"under_alert"|"waiting"|"stalled"|"shared","hud_reason":...,
 *                   ["hud_others":...,]"hud_width_pct":...,["hud_max_pct":...,]"hud_x":...,"hud_y":...,
 *                   "hud_width_asked":...,"hud_x_asked":...,"hud_y_asked":...,"hud_keep_shown":0|1,
 *                   "hud_map_when":"always"|"route",
 *                   "turn_card":"off"|"bottom"|"top",["turn_card_blocked":...,]
 *                   "hud_turn_card":0|1,"hud_card":"on"|"off"|"no_route"|"no_map",
 *                   "hud_cam":"on"|"none"|"no_room"|"no_map"|"stale"|"absent"|"bad",
 *                   "turn":"none"|"straight"|"left"|...,"turn_exit_deg":...,"turn_dist":...,
 *                   "turn_src":"carplay"|"aa"|"bmw"|"","turn_age_ms":...,
 *                   "turn_v":2,"turn_kind":"none"|"left"|...,"turn_m":...,"turn_m_exact":0|1,
 *                   "turn_m_age_ms":...,"turn_angle":-179..180|null,"turn_side":"right"|"left"|"",
 *                   "route_state":"guiding"|"rerouting"|"","turn2":"none"|"left"|...,"turn2_gap_m":...,
 *                   ["source":"phone"|"mirror","mirror":"off"|"carplay"|"test",
 *                   "mirror_state":"off"|"waiting"|"starting"|"showing"|"retrying"|"failed",
 *                   "mirror_why":""|"other"|"unknown"|"not_hosted"|"cluster_off"|"no_grabber"|
 *                   "no_access"|"no_wayland"|"exited"|"no_frames"|"decoder"|"blank"|"crash"|
 *                   "too_many"|"resources","mirror_screen":"carplay"|"other"|"unknown",
 *                   "mirror_crop":...,"mirror_crop_now":"route"|"free"|"","mirror_rect":"X,Y,W,H",
 *                   "mirror_zoom":-5..5,"mirror_dx":-10..10,"mirror_dy":-10..10,
 *                   "mirror_fps":5|10|15,"mirror_rate":...,
 *                   "mirror_test_min":...,"mirror_retry_s":...,"mirror_detail":...],
 *                   "snapshot":"none"|"waiting"|"taking"|"ok"|"failed"|"busy","snapshot_detail":...}
 *                  (hud_why: why the HUD map is not shown, "" while it is (map_feed.h
 *                  FeedStatus::why; shared: shown, with another app's layers shown on the HUD
 *                  too); hud_reason: its reason in English, for stream_lost "Stream lost: " and
 *                  what the stream is ("the stream arrives with nothing decoded since HH:MM:SS",
 *                  a start missed; "the decoder gave up its sequence at ..."); hud_others: those
 *                  other apps, only while there are any;
 *                  no_route, route_wait, route_soon: hud_map_when route and none of the
 *                  render on the HUD (no route, guiding not known yet, a route started and
 *                  the map comes in 3 s): nothing of the render goes on the HUD before
 *                  route_soon has stood that long, and the map leaves before no_route is said;
 *                  hud_map_when: the HUD map whenever the HUD is on (always) or only while a
 *                  navigation guides (route, hud_route.h), in every line; no field from a render
 *                  before 0.19;
 *                  hud_turn_card: the HUD's turn arrow's setting; hud_card: where it is, drawn
 *                  over the HUD map (on), off by the setting, no manoeuvre over a HUD map that
 *                  would take it (no_route; also with a camera alone under no arrow), or no HUD
 *                  map shown and live for it (no_map), on only with the arrow drawn;
 *                  hud_cam: the speed camera of Cat Clusters' hud_extras.json (hud_extras.h)
 *                  under the arrow, in every line, the first that holds: no_room (the HUD map
 *                  shown and the tall card does not fit this HUD, whatever the file says),
 *                  no_map (a camera and no HUD map shown and live for it), stale, absent or
 *                  bad (the file's state), on (drawn), none (the file fresh, no camera); no
 *                  field from a render before 0.18;
 *                  turn*: the navigation's next manoeuvre, in every line (turn_status.h);
 *                  turn_v and the fields after it, route_state included: format 2 of them, what
 *                  the navigation says beyond the card (the metres to it, exact or read from the
 *                  distance shown, and their age; the road's angle; the side traffic keeps to;
 *                  guiding or rerouting; the manoeuvre after it and the metres to that one); a
 *                  line without turn_v has format 1, the five fields before it;
 *                  hud_width_pct: the size in effect, held to hud_max_pct, the widest the
 *                  renderer's HUD shows: 100 on the F Series HUD, 85 on the others; there
 *                  only once the HUD map's feed knows the HUD's size; hud_x/hud_y: where the
 *                  map is placed, which a wide map may hold nearer the centre; *_asked: the
 *                  size and place as asked, the settings. source and mirror*: only with the
 *                  copy of the centre screen (mirror_fifo set), none from a render without it:
 *                  source, whose picture the cluster shows; mirror, the mode in effect (test
 *                  while one runs); mirror_state and mirror_why, where the copy is
 *                  (mirror_gate.h: waiting blank, the grabber runs and the picture is black);
 *                  mirror_screen, what CarPlay's main-screen connection says; mirror_crop and
 *                  mirror_fps, as chosen; mirror_crop_now, map's choice now ("" for another crop);
 *                  mirror_rect, the rect of the 1920x720 screen copied, the fine-tune in it;
 *                  mirror_zoom, mirror_dx, mirror_dy, the fine-tune; mirror_rate, the copy's
 *                  pictures a second;
 *                  mirror_test_min, a test's minutes left (0: none); mirror_retry_s, seconds
 *                  to the grabber's next start (0: none); mirror_detail, at most 200
 *                  characters in English for a photo: the connection, carplay's ports, the
 *                  stream's size and crop, the grabber's pid, time up, CPU and last words;
 *                  snapshot and snapshot_detail, in every line: the last snapshot's state and at
 *                  most 160 bytes of English about it, "" before any, Snapshot::detail; a picture
 *                  taken while the copy's mode is on ends "; copy route 822,284,968,412", what
 *                  the copy showed)
 *                  {"ev":"log","line":...}
 *
 * One connection is the owner; a second one is told "busy" and closed. */
#ifndef WOC_CONTROL_H
#define WOC_CONTROL_H

#include <map>
#include <string>

namespace woc {

/* A flat JSON object of string and number values, as the protocol uses. */
bool parse_flat_json(const std::string &line, std::map<std::string, std::string> *out);
std::string json_escape(const std::string &s);
/* The status line's ,"hud_why":...,"hud_reason":...[,"hud_others":...]
 * (hud_others only when not empty). */
std::string hud_why_fields(const std::string &why, const std::string &reason, const std::string &others);

/* content and a newline in the file name beside fifo_path, in the render's
 * own RuntimeDirectory, by rename, mode 0644: status.json and probe.txt,
 * which the remote diagnostics read without taking the owner slot. */
void write_sibling_file(const std::string &fifo_path, const char *name, const std::string &content);

class Control {
public:
    struct Handler {
        virtual ~Handler() {}
        virtual void on_command(const std::map<std::string, std::string> &msg) = 0;
        virtual void on_owner_connected() = 0;
        virtual void on_owner_gone() = 0;
    };

    explicit Control(Handler *h) : handler_(h) {}
    ~Control();

    /* Listen: the systemd-passed socket if there is one, else create path. */
    bool listen(const std::string &path, unsigned mode, const std::string &group, std::string *err);

    /* For poll(): the listening socket and the owner connection (-1 if none). */
    int listen_fd() const { return listen_fd_; }
    int owner_fd() const { return owner_fd_; }

    void on_listen_readable();
    void on_owner_readable();
    void send(const std::string &json_line);

private:
    void drop_owner();

    Handler *handler_;
    int listen_fd_ = -1;
    int owner_fd_ = -1;
    bool own_path_ = false;
    std::string path_;
    std::string inbuf_;
};

}  // namespace woc

#endif
