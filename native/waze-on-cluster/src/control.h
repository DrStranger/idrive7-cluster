// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: hud_max_pct and the size and place as
// asked (hud_*_asked) in the status. 2026-12-14, DrStranger: the copy of the centre screen's command
// (mirror) and status fields (source, mirror*). 2026-12-15, DrStranger: the snapshot of the centre screen's
// command (snapshot) and status fields (snapshot, snapshot_detail).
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
 *                  {"cmd":"maneuver","kind":...,"distance":...,"road":...,"exit":...}  what the card shows
 *                  (turn_card.h's kinds; "exit": a roundabout's, in degrees); kind "none": nothing
 *                  {"cmd":"mirror","mode":"off"|"carplay"}  the copy of the centre screen (mirror.h)
 *                  off, or on while CarPlay is on the centre screen; kept (mirror_state_file)
 *                  {"cmd":"mirror","test":"15"|"0"}  a 15-minute test that skips the CarPlay check,
 *                  never kept; "0" ends it
 *                  {"cmd":"mirror","crop":"dock_left"|"dock_right"|"full"|"X,Y,W,H"}  the part of the
 *                  1920x720 screen copied (mirror_setting.h)
 *                  {"cmd":"mirror","fps":"5"|"10"|"15"}  the grabber's frames a second
 *                  (any of mode, test, crop and fps in one command; each lets a failed grabber
 *                  start again, and mode or test ends a hold after a crash or a lack of resources)
 *                  {"cmd":"snapshot"}  one JPEG of the centre screen into screen.jpg beside
 *                  fifo_path, once CarPlay's main-screen connection has been up for 2 s (120 s
 *                  at most; 10 s without the copy, which reads it), for Save logs (snapshot.h);
 *                  refused (busy) while the copy's grabber is there; again while it waits:
 *                  the wait starts again
 *   tool -> owner  {"ev":"status",...,"hide_bmw_guidance":0|1,"guide_disabled":0|1,
 *                   "cluster":0|1,"hud":0|1,"hud_state":"off"|"disabled"|"idle"|"starting"|"showing"|...,
 *                   "hud_width_pct":...,["hud_max_pct":...,]"hud_x":...,"hud_y":...,
 *                   "hud_width_asked":...,"hud_x_asked":...,"hud_y_asked":...,"hud_keep_shown":0|1,
 *                   "turn_card":"off"|"bottom"|"top",
 *                   ["source":"phone"|"mirror","mirror":"off"|"carplay"|"test",
 *                   "mirror_state":"off"|"waiting"|"starting"|"showing"|"retrying"|"failed",
 *                   "mirror_why":""|"other"|"unknown"|"not_hosted"|"cluster_off"|"no_grabber"|
 *                   "no_access"|"no_wayland"|"exited"|"no_frames"|"decoder"|"blank"|"crash"|
 *                   "too_many"|"resources","mirror_screen":"carplay"|"other"|"unknown",
 *                   "mirror_crop":...,"mirror_fps":5|10|15,"mirror_rate":...,
 *                   "mirror_test_min":...,"mirror_retry_s":...,"mirror_detail":...],
 *                   "snapshot":"none"|"waiting"|"taking"|"ok"|"failed"|"busy","snapshot_detail":...}
 *                  (hud_width_pct: the size in effect, held to hud_max_pct, the widest the
 *                  renderer's HUD shows: 100 on the F Series HUD, 85 on the others; there
 *                  only once the HUD map's feed knows the HUD's size; hud_x/hud_y: where the
 *                  map is placed, which a wide map may hold nearer the centre; *_asked: the
 *                  size and place as asked, the settings. source and mirror*: only with the
 *                  copy of the centre screen (mirror_fifo set), none from a render without it:
 *                  source, whose picture the cluster shows; mirror, the mode in effect (test
 *                  while one runs); mirror_state and mirror_why, where the copy is
 *                  (mirror_gate.h: waiting blank, the grabber runs and the picture is black);
 *                  mirror_screen, what CarPlay's main-screen connection says; mirror_crop and
 *                  mirror_fps, as chosen; mirror_rate, the copy's pictures a second;
 *                  mirror_test_min, a test's minutes left (0: none); mirror_retry_s, seconds
 *                  to the grabber's next start (0: none); mirror_detail, at most 200
 *                  characters in English for a photo: the connection, carplay's ports, the
 *                  stream's size and crop, the grabber's pid, time up, CPU and last words;
 *                  snapshot and snapshot_detail, in every line: the last snapshot's state and at
 *                  most 160 bytes of English about it, "" before any, Snapshot::detail)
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
