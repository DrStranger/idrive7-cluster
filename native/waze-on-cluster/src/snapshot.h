// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* Snapshot: one JPEG of the centre screen, taken with the head unit's own
 * screen grabber on the app's {"cmd":"snapshot"} (control.h), so Save logs
 * carries what CarPlay shows there (to fit a later copy of it to the HUD).
 *
 * Asked, it waits for CarPlay on the centre screen: until CarPlay's
 * main-screen connection (mirror_screen_port, 6030, as the copy of the
 * centre screen reads it: Mirror::snapshot_screen) has been connected for
 * connected_ms (2 s), wait_ms (120 s) at most ("no CarPlay on the centre
 * screen in 120 s"); a render that does not read that connection (no copy:
 * mirror_fifo empty or its keys wrong, or mirror_screen_port 0) waits
 * blind_ms (10 s) instead. Asked again while it waits, the wait starts
 * again. Then, unless the copy's grabber is there (busy), it runs
 *
 *   winston-grabber --screen=center --num-frames=1
 *       --pipeline=jpeg_msdk(num_frames=1),file <dir>/screen.tmp.jpg
 *
 * as the copy's grabber is run (grabber_child.h: posix_spawn, a process
 * group of its own, its signals at their defaults, stdin and stdout on
 * /dev/null, its stderr drained at each tick with libdrm's lines dropped,
 * XDG_RUNTIME_DIR=<wayland_dir> and WAYLAND_DISPLAY=wayland-0, oom_score_adj
 * 1000), after the grabber and read and write access to wayland-0 are
 * checked and an old screen.tmp.jpg removed; SIGKILL to its group if it
 * has not exited after timeout_ms (5 s). Exit 0 with a whole JPEG in the
 * file (jpeg_check.h) of at most max_bytes (2 MB, what Save logs takes:
 * logs_extra.js SCREEN_MAX; a bigger one fails, "too big for Save logs"):
 * the file cut to its EOI (an encoder's zero padding after it goes, so
 * Save logs, which wants the EOI last, takes it byte for byte), its mode
 * set to mode and it renamed to <dir>/screen.jpg, which Save logs takes;
 * anything else removes the file, and an earlier screen.jpg stays. The
 * mode is 0640: the picture holds what the centre screen shows (messages,
 * contacts, a destination), so no other user reads it; Save logs, as its
 * own dynamic user in no group of the render's (hmi_5000), has patchd
 * (root) read it (its logs socket's screen, logs_extra.js screenAnswer).
 * While it runs, main holds the copy's grabber back
 * (Mirror::hold_grabber), so the two never run at once.
 *
 * The status's "snapshot" (state_name): none (never asked), waiting,
 * taking, ok, failed, or busy (refused: the copy's grabber is there, or an
 * earlier grabber of its own has not gone). Asked while one is being
 * taken, it is refused and logged, and the state stays taking.
 * "snapshot_detail" (detail): at most 160 bytes of English, as "1920x720
 * JPEG, 183 KB, 0.6 s, 18:42:05" (the time of day the render's clock
 * gives), "waiting for CarPlay on the centre screen (37 s left)", "no
 * CarPlay on the centre screen in 120 s", "grabber exit 1: <its first
 * stderr line>", "timeout", "no grabber", "no access to wayland-0", "not a
 * JPEG". probe.txt's "snapshot:" line has the same, the counts and the last
 * good one.
 *
 * No thread of its own: main calls tick() on every pass (at least every
 * 250 ms while busy()); only its own pid is waited for (waitpid(pid,
 * WNOHANG), never -1); every time is the monotonic milliseconds it is given.
 * A grabber that does not go within kGoneMs of its SIGKILL is given up on
 * (failed) and still reaped at later ticks; none is started while it is
 * there. */
#ifndef WOC_SNAPSHOT_H
#define WOC_SNAPSHOT_H

#include <stdint.h>
#include <sys/types.h>

#include <string>
#include <vector>

#include "grabber_child.h"

namespace woc {

struct SnapshotConfig {
    std::string grabber = "/usr/bin/winston-grabber";   /* mirror_grabber */
    std::string wayland_dir = "/run/wayland";           /* mirror_wayland_dir */
    std::string dir = "/run/waze-on-cluster";           /* fifo_path's: screen.tmp.jpg, screen.jpg */
    int64_t connected_ms = 2000;   /* CarPlay's main-screen connection this long */
    int64_t wait_ms = 120000;      /* ... waited for this long at most */
    int64_t blind_ms = 10000;      /* waited without a reading of it */
    int64_t timeout_ms = 5000;     /* the grabber killed after */
    unsigned mode = 0640;          /* screen.jpg's: the render's own; Save logs reads it through patchd (root) */
    size_t max_bytes = 2u << 20;   /* the JPEG's at most: what Save logs takes (logs_extra.js SCREEN_MAX) */
};

/* CarPlay's main-screen connection as the copy last read it (Mirror). */
struct SnapshotScreen {
    bool read = false;       /* read at all: false without a copy, or with mirror_screen_port 0 */
    bool carplay = false;    /* connected */
    int64_t since_ms = -1;   /* ... since this reading */
};

class Snapshot {
public:
    enum class State { None, Waiting, Taking, Ok, Failed, Busy };
    static const size_t kDetailMax = 160;
    static const size_t kReadMax = 16u << 20;   /* the grabber's file read at most (a JPEG and its padding) */
    static const int64_t kGoneMs = 2000;   /* after a SIGKILL, before it is given up on */

    explicit Snapshot(const SnapshotConfig &cfg);
    /* A grabber still there: SIGKILL to its group, at most about half a
     * second for it to go; screen.tmp.jpg removed. */
    ~Snapshot();
    Snapshot(const Snapshot &) = delete;
    Snapshot &operator=(const Snapshot &) = delete;

    /* {"cmd":"snapshot"}. copy_grabber: the copy's grabber is there
     * (ScreenGrab::alive). Waiting: the wait starts again. False: refused
     * (busy, or taking: one is being taken). */
    bool request(int64_t now_ms, bool copy_grabber);
    /* One pass: the wait, the start, the grabber's stderr, its end and the
     * file. Never blocks. */
    void tick(int64_t now_ms, const SnapshotScreen &screen, bool copy_grabber);

    State state() const { return state_; }
    static const char *state_name(State s);
    /* Waiting or taking: wants a pass at least every 250 ms. */
    bool busy() const { return state_ == State::Waiting || state_ == State::Taking; }
    /* Its grabber is there: the copy's is held back meanwhile (one given
     * up on after kGoneMs is not waited for). */
    bool taking() const { return pid_ > 0; }
    pid_t pid() const { return pid_; }

    /* At most kDetailMax bytes; "" while none was asked for. */
    std::string detail(int64_t now_ms) const;
    /* ,"snapshot":"...","snapshot_detail":"..." for the status line. */
    std::string status_fields(int64_t now_ms) const;
    /* probe.txt's "snapshot: ..." line, with its newline. */
    std::string probe_line(int64_t now_ms) const;

    /* The grabber's arguments, argv[1] on. */
    std::vector<std::string> args() const;
    std::string file() const { return cfg_.dir + "/screen.jpg"; }
    std::string tmp_file() const { return cfg_.dir + "/screen.tmp.jpg"; }

    unsigned asked() const { return asked_; }
    unsigned taken() const { return taken_; }
    unsigned failures() const { return failures_; }
    unsigned refused() const { return refused_; }

private:
    void start(int64_t now_ms);
    void reaped(int status, int64_t now_ms);
    void end(State s, const std::string &detail);
    void reap_lost();

    SnapshotConfig cfg_;
    State state_ = State::None;
    std::string detail_;            /* ok, failed, busy */
    int64_t wait_from_ms_ = -1;     /* the wait's start */
    bool blind_ = false;            /* waited without a reading */
    bool screen_read_ = false;      /* the last reading's: read at all */
    bool screen_carplay_ = false;   /* ... connected */

    pid_t pid_ = -1;
    int64_t started_ms_ = -1;
    bool killed_ = false;           /* SIGKILL sent at the timeout */
    int64_t killed_ms_ = -1;
    pid_t lost_pid_ = -1;           /* given up on, reaped when it goes */
    GrabberStderr err_;

    unsigned asked_ = 0, taken_ = 0, failures_ = 0, refused_ = 0;
    std::string last_good_;         /* the last ok's detail */
};

}  // namespace woc

#endif
