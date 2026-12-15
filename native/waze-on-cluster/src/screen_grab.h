// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// After JustAnotherPU's screen_grab (github.com/JustAnotherPU/waze-hud, native/jap-waze-on-cluster/src/
// screen_grab.{h,cpp}, GPL-3.0-or-later, Copyright (C) 2026 JustAnotherPU), which runs the same grabber from
// the same render on the car: posix_spawn with an empty signal mask, a FIFO, SIGTERM then SIGKILL a second
// later. Written anew for the copy of the centre screen: no thread of its own, H.264, the health and retry
// rules below (2026-12-14, DrStranger). 2026-12-15, DrStranger: its start, stderr and stop helpers in
// grabber_child.h, shared with the snapshot of the centre screen (snapshot.h), unchanged.
/* ScreenGrab: the unit's own screen grabber (/usr/bin/winston-grabber,
 * Wayland screencopy, as the screencast tool uses), run by the render as
 * its child, writing the centre screen as H.264 (Annex B) to the copy's
 * FIFO, which the copy's producer made and reads (video_producer.h). It
 * runs as the render does (hmi_5000, whose groups give it the GPU and the
 * Wayland socket), only while the copy is wanted (mirror_gate.h).
 *
 *   winston-grabber --screen=center --geometry=1280x480 --fps=10 --num-frames=0
 *       --pipeline=h264_msdk(gop=10,gop_ref_dist=1,cbr=2M),file <fifo>
 *
 * --geometry scales the screen; gop = fps gives an IDR a second, and
 * gop_ref_dist=1 no B-frames (the decoder decodes in decoded order). The
 * file plugin cannot write to a pipe given as /dev/stdout (ENXIO on the
 * unit), hence the FIFO.
 *
 * Started with posix_spawn (the render has threads): an empty signal mask
 * (main blocks SIGINT and SIGTERM), SIGPIPE, SIGINT and SIGTERM at their
 * defaults (main ignores SIGPIPE, and an ignored signal stays ignored
 * across exec), a process group of its own, stdin and stdout on /dev/null,
 * the render's environment with XDG_RUNTIME_DIR=<wayland_dir> and
 * WAYLAND_DISPLAY=wayland-0 in place of its own. Its stderr is a
 * non-blocking pipe the caller drains on every tick (it prints a libdrm
 * line, intel_bufmgr_gem.c:, for every frame): those lines are dropped, the
 * last other one (at most 200 characters) is kept for the log and
 * probe.txt. Then its oom_score_adj is 1000 (in the cgroup's out-of-memory
 * the grabber dies, not the render) and, with nice above 0, its priority.
 *
 * Before each start: the grabber executable (else failed: no_grabber);
 * read and write access to <wayland_dir>/wayland-0 (EACCES: failed,
 * no_access; missing: not up yet, retried, no_wayland, not a failure);
 * the FIFO is a FIFO of this uid (else not started: the file plugin would
 * make a plain file and fill the tmpfs; a failure, resources).
 *
 * Health, from the bytes the producer read from the FIFO and when it last
 * decoded a frame:
 * - Starting turns Running at the first bytes; none within first_bytes_ms
 *   (5 s): killed, a failure (no_frames);
 * - an exit not asked for: a failure (exited), with its code or signal and
 *   the last stderr line;
 * - silence with the process alive is no failure (a still screen may send
 *   nothing): the copy keeps its last picture. Silence for quiet_ms (30 s)
 *   while wanted restarts it as planned, not counted: a fresh IDR;
 * - bytes within decode_ms (3 s) but none of them decoded for decode_ms:
 *   killed, a failure (decoder); the next one starts with an SPS and an
 *   IDR. Timed from the first bytes not decoded yet (the first after the
 *   last frame), not from the last frame: after a still screen's silence a
 *   new frame's bytes are read some 50-100 ms before it is decoded (the
 *   producer's idle flush, then the decode), and the last frame is older
 *   than decode_ms then.
 * A planned restart (quiet, or restart() from Running) reads as Running
 * throughout.
 *
 * Stopping: SIGTERM to its group, SIGKILL a second later (by tick); only
 * its own pid is ever waited for (waitpid(pid, WNOHANG)), never -1. The
 * destructor does the same at once, waiting at most about a second.
 *
 * Retries: 2 s after a failure, doubling up to 60 s, back to 2 s (and the
 * failures in a row forgotten) once a grabber's frame is decoded after its
 * first bytes, or after 30 s Running: a session that worked breaks the
 * row, however short. 5 failures in a row, or 30 starts in 10 minutes
 * (planned restarts not counted), and it fails (too_many) for 10 minutes
 * or until reset_failures() (any mirror command). no_grabber and no_access
 * fail the same way at once.
 *
 * Its CPU: the share of a core it took over the last kCpuSampleMs or so
 * (utime + stime, sampled by tick), in detail() and report().
 *
 * No thread of its own: the main loop calls tick() on every pass (at least
 * every 250 ms while busy()). Every timeout is by the time it is given and
 * poll; nothing waits on a condition variable. A crash of the grabber does
 * not restart the head unit: it is not a recovery-manager service, and it
 * inherits the render's LimitCORE=1. */
#ifndef WOC_SCREEN_GRAB_H
#define WOC_SCREEN_GRAB_H

#include <stdint.h>
#include <sys/types.h>

#include <deque>
#include <string>
#include <vector>

#include "grabber_child.h"
#include "mirror_gate.h"

namespace woc {

struct ScreenGrabConfig {
    std::string grabber = "/usr/bin/winston-grabber";   /* mirror_grabber */
    std::string wayland_dir = "/run/wayland";           /* mirror_wayland_dir: XDG_RUNTIME_DIR */
    std::string fifo = "/run/waze-on-cluster/screen.h264";   /* mirror_fifo */
    std::string geometry = "1280x480";                  /* mirror_geometry */
    unsigned fps = 10;                                  /* mirror_fps; gop the same */
    std::string bitrate = "2M";                         /* mirror_bitrate: h264_msdk's cbr */
    int nice = 0;                                       /* mirror_nice; 0: as the render */
    int64_t first_bytes_ms = 5000;                      /* mirror_first_bytes_ms */
    int64_t quiet_ms = 30000;                           /* mirror_quiet_ms */
    int64_t decode_ms = 3000;                           /* mirror_decode_ms */
};

/* A process's resident memory, threads and CPU time so far (/proc/<pid>/
 * status and stat); -1 for what does not read. */
struct ProcStats {
    long rss_kb = -1;
    long threads = -1;
    double cpu_s = -1;   /* utime + stime */
};
bool read_proc_stats(pid_t pid, ProcStats *out);

/* The share of a core a process took between two samples of its CPU time
 * (ProcStats::cpu_s) at least min_ms apart; another pid starts afresh. */
struct CpuShare {
    pid_t pid = -1;
    double cpu_s = -1;     /* at the last sample */
    int64_t ms = -1;
    double pct = -1;       /* over the last interval, % of a core; -1: none yet */
    int64_t over_ms = 0;   /* that interval */
    /* A sample of p's CPU time at now_ms; a new share once min_ms went by
     * since the last one. */
    void sample(pid_t p, double cpu, int64_t now_ms, int64_t min_ms);
    /* "12 % of a core over 10 s", or "" before a share. */
    std::string text() const;
};

class ScreenGrab {
public:
    static const int64_t kFirstPauseMs = 2000;     /* the first retry's pause, doubling */
    static const int64_t kMaxPauseMs = 60000;
    static const int64_t kSteadyMs = 30000;        /* Running this long: the pause back to the first */
    static const int64_t kStopMs = 1000;           /* SIGTERM, then SIGKILL */
    static const int64_t kFailedMs = 600000;       /* failed this long, unless reset_failures() */
    static const int64_t kStartsWindowMs = 600000;
    static const unsigned kFailsInRow = 5;
    static const unsigned kStartsMax = 30;         /* starts in kStartsWindowMs */
    static const size_t kLineMax = 200;            /* the kept stderr line */
    static const int64_t kCpuSampleMs = 10000;     /* its CPU share sampled this often */

    explicit ScreenGrab(const ScreenGrabConfig &cfg);
    /* Stops the grabber: SIGTERM, at most a second, then SIGKILL. */
    ~ScreenGrab();
    ScreenGrab(const ScreenGrab &) = delete;
    ScreenGrab &operator=(const ScreenGrab &) = delete;

    /* One pass: drains stderr, reaps the grabber, applies the health rules
     * and starts or stops it. want: it should run (MirrorGate::
     * want_grabber()); fifo_bytes: bytes the copy's producer has read from
     * the FIFO so far (a smaller number than the last: a new producer, no
     * bytes); last_frame_ms: when the producer last decoded a frame, -1 for
     * none; may_start: false holds a start back (none started at this
     * tick; a planned restart waiting reads as Running), as while the
     * copy's producer is made again once the old grabber is gone. Never
     * blocks. */
    void tick(int64_t now_ms, bool want, uint64_t fifo_bytes, int64_t last_frame_ms, bool may_start = true);
    /* Stops the grabber now (SIGTERM; SIGKILL by tick a second later); it
     * starts again at a tick that wants it. */
    void stop(int64_t now_ms);
    /* A restart for a new crop, fps or stream size: stopped, and started
     * again at once by tick while wanted. From Running it is planned:
     * Running throughout, counted neither as a failure nor as a start; one
     * still starting just starts again. Nothing while none runs. */
    void restart(int64_t now_ms);
    /* Takes effect at the next start (restart() for at once). */
    void set_fps(unsigned fps) { cfg_.fps = fps; }
    /* The failures, the pause and the starts counted for the limits
     * forgotten: failed or backing off, it may start at the next tick. Any
     * mirror command. */
    void reset_failures();

    GrabState state() const;
    /* Why it is backing off or failed; None otherwise. */
    MirrorWhy why() const { return state() == GrabState::Backoff || state() == GrabState::Failed ? why_ : MirrorWhy::None; }
    /* The grabber's pid; -1 for none (one being stopped counts). */
    pid_t pid() const { return pid_; }
    /* A grabber process of ours is there, one being stopped included. */
    bool alive() const { return pid_ > 0; }
    /* Wants ticks often: a grabber is there, or it waits to start again. */
    bool busy() const { return alive() || phase_ == GrabState::Backoff; }
    /* Seconds until it starts again while backing off; 0 otherwise. */
    unsigned retry_s(int64_t now_ms) const;

    /* Reads what stderr holds (non-blocking): libdrm lines dropped, the last
     * other one kept. tick() calls it. */
    void drain_stderr() { err_.drain(); }
    /* The last stderr line that was not libdrm's ("" for none yet). */
    const std::string &last_line() const { return err_.last_line(); }
    /* Why it last failed, in words ("" for none yet). */
    const std::string &last_failure() const { return failure_; }

    unsigned starts() const { return starts_total_; }
    unsigned failures() const { return fails_total_; }
    unsigned planned_restarts() const { return planned_total_; }
    unsigned fails_in_row() const { return fails_in_row_; }
    /* Its share of a core, sampled by tick (pid -1: none yet). */
    const CpuShare &cpu() const { return cpu_; }

    /* The arguments it runs with, argv[1] on. */
    std::vector<std::string> args() const;
    /* A short line for mirror_detail: pid, how long up, CPU, the last
     * stderr line, or the last failure. */
    std::string detail(int64_t now_ms) const;
    /* Lines for probe.txt: state, command, counters, the process's memory,
     * threads and CPU, the last stderr line and failure. */
    std::string report(int64_t now_ms) const;

private:
    enum class After { Nothing, Restart };
    bool start(int64_t now_ms, bool planned);
    void reaped(int status, int64_t now_ms);
    void begin_stop(int64_t now_ms, int sig, After after);
    void failure(MirrorWhy why, const std::string &what, int64_t now_ms);
    void fail_now(MirrorWhy why, const std::string &what, int64_t now_ms);
    void signal_group(int sig) { signal_grabber_group(pid_, sig); }

    ScreenGrabConfig cfg_;
    GrabState phase_ = GrabState::Idle;
    MirrorWhy why_ = MirrorWhy::None;
    pid_t pid_ = -1;
    GrabberStderr err_;                 /* its stderr */
    std::string failure_;

    bool planned_ = false;              /* a planned restart is under way: Running */
    bool stopping_ = false;             /* a stop signal sent, not reaped yet */
    bool killed_ = false;               /* ... SIGKILL */
    int64_t stop_ms_ = -1;
    After after_ = After::Nothing;

    int64_t started_ms_ = -1;           /* this process's start */
    int64_t first_bytes_ms_ = -1;       /* its first bytes */
    int64_t last_bytes_ms_ = -1;
    /* The first bytes read since the last frame decoded, not decoded yet;
     * -1: none waiting */
    int64_t undecoded_since_ms_ = -1;
    int64_t running_since_ms_ = -1;
    uint64_t last_bytes_ = 0;

    unsigned fails_in_row_ = 0;
    int64_t pause_ms_ = kFirstPauseMs;
    int64_t retry_at_ms_ = -1;
    int64_t failed_until_ms_ = -1;
    std::deque<int64_t> starts_;        /* not planned, within kStartsWindowMs */
    unsigned starts_total_ = 0, fails_total_ = 0, planned_total_ = 0;
    CpuShare cpu_;
};

}  // namespace woc

#endif
