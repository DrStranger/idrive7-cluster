// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* The copy of the centre screen (README.md "Copy of the centre screen"):
 * the words of its status (control.h: mirror, mirror_state, mirror_why,
 * mirror_screen) and MirrorGate, which says from what it is told whether
 * the copy is wanted on the cluster now, whether the grabber
 * (screen_grab.h) should run and whether the copy is on the cluster
 * instead of the phone's map. No clock, file or process of its own: the
 * caller passes the time and everything else.
 *
 * Needed: the map on the cluster is on, it is in a theme's window (hosted)
 * and the window shows, the copy is not held off after a failure of its own
 * (held: the render died during a copy in this boot, or the producer could
 * not be made), and either a test runs (it skips the screen) or the mode is
 * carplay and CarPlay is on the centre screen. A screen that cannot be told
 * (unknown) is not CarPlay's: the screen is never copied blind.
 *
 * The grabber runs while needed, and for hold_ms after needed ends while
 * it still runs, so the copy comes back at once when CarPlay does; never
 * with the mode off or the copy held off. Pictures are wanted while needed.
 *
 * Active (the copy on the cluster): needed, the grabber running (a planned
 * restart included), the copy's picture shown (FreezeWatch: not blank for
 * blank_ms), and a picture taken at least settle_ms after needed began: the
 * capture lags the screen and the HMI animates the change, so the first
 * pictures after CarPlay comes back may still be BMW's. It stays on while
 * those hold, however long the screen stands still: no frame for a while
 * is not a failure. It goes off in the same tick as any of them.
 *
 * state() and why(), in this order: off (the mode); failed (held off, or
 * the grabber failed: why); waiting (cluster_off, not_hosted, other,
 * unknown); retrying (the grabber stopped and waits to start again: why);
 * showing (active); waiting (blank: the grabber runs, the picture is
 * black); starting (the grabber starts, or no picture yet). */
#ifndef WOC_MIRROR_GATE_H
#define WOC_MIRROR_GATE_H

#include <stdint.h>

#include "freeze_watch.h"

namespace woc {

/* mirror: off, carplay, or a test (15 minutes, never saved, skips the
 * screen). */
enum class MirrorMode { Off, CarPlay, Test };
/* mirror_screen: what is on the centre screen, from CarPlay's main-screen
 * connection (alt_screen.h on 6030): CarPlay's, another (BMW's), or not
 * known (the connection tables do not read). */
enum class MirrorScreen { CarPlay, Other, Unknown };
/* mirror_state. */
enum class MirrorState { Off, Waiting, Starting, Showing, Retrying, Failed };
/* mirror_why: why the copy waits, stopped or failed; None: "". */
enum class MirrorWhy {
    None,
    Other,       /* waiting: another screen than CarPlay's on the centre screen */
    Unknown,     /* waiting: what is on the centre screen cannot be told */
    NotHosted,   /* waiting: the map is not in a theme's window, or it is hidden */
    ClusterOff,  /* waiting: the map on the cluster is off */
    NoGrabber,   /* failed: the grabber cannot be run */
    NoAccess,    /* failed: no access to the screen (Wayland's socket) */
    NoWayland,   /* retrying: the screen is not up yet (no Wayland socket) */
    Exited,      /* retrying: the grabber exited */
    NoFrames,    /* retrying: the grabber sent nothing after it started */
    Decoder,     /* retrying: bytes came, no picture was decoded */
    Blank,       /* waiting: the copy's picture is black */
    Crash,       /* failed: the render died during a copy in this boot */
    TooMany,     /* failed: too many failures or starts */
    Resources,   /* retrying or failed: a pipe, a process, the FIFO or a thread could not be had */
};
/* The grabber's state (ScreenGrab::state()): Running from its first bytes
 * and through a planned restart; Backoff: stopped, waiting to start again;
 * Failed: not started again until the failures are reset. */
enum class GrabState { Idle, Starting, Running, Backoff, Failed };

inline const char *mirror_mode_name(MirrorMode m)
{
    return m == MirrorMode::CarPlay ? "carplay" : m == MirrorMode::Test ? "test" : "off";
}

inline const char *mirror_screen_name(MirrorScreen s)
{
    return s == MirrorScreen::CarPlay ? "carplay" : s == MirrorScreen::Other ? "other" : "unknown";
}

inline const char *mirror_state_name(MirrorState s)
{
    switch (s) {
    case MirrorState::Off: return "off";
    case MirrorState::Waiting: return "waiting";
    case MirrorState::Starting: return "starting";
    case MirrorState::Showing: return "showing";
    case MirrorState::Retrying: return "retrying";
    case MirrorState::Failed: return "failed";
    }
    return "off";
}

inline const char *mirror_why_name(MirrorWhy w)
{
    switch (w) {
    case MirrorWhy::None: return "";
    case MirrorWhy::Other: return "other";
    case MirrorWhy::Unknown: return "unknown";
    case MirrorWhy::NotHosted: return "not_hosted";
    case MirrorWhy::ClusterOff: return "cluster_off";
    case MirrorWhy::NoGrabber: return "no_grabber";
    case MirrorWhy::NoAccess: return "no_access";
    case MirrorWhy::NoWayland: return "no_wayland";
    case MirrorWhy::Exited: return "exited";
    case MirrorWhy::NoFrames: return "no_frames";
    case MirrorWhy::Decoder: return "decoder";
    case MirrorWhy::Blank: return "blank";
    case MirrorWhy::Crash: return "crash";
    case MirrorWhy::TooMany: return "too_many";
    case MirrorWhy::Resources: return "resources";
    }
    return "";
}

inline const char *grab_state_name(GrabState s)
{
    switch (s) {
    case GrabState::Idle: return "idle";
    case GrabState::Starting: return "starting";
    case GrabState::Running: return "running";
    case GrabState::Backoff: return "backoff";
    case GrabState::Failed: return "failed";
    }
    return "idle";
}

class MirrorGate {
public:
    static const int64_t kSettleMs = 1000;   /* mirror_settle_ms */
    static const int64_t kHoldMs = 10000;    /* mirror_hold_ms */

    struct Input {
        MirrorMode mode = MirrorMode::Off;        /* MirrorSetting::mode_now() */
        MirrorScreen screen = MirrorScreen::Unknown;
        bool cluster_on = false;                  /* the map on the cluster is on */
        bool hosted_shown = false;                /* in a theme's window, and the window shows */
        MirrorWhy held = MirrorWhy::None;         /* Crash or Resources: held off until a mirror command */
        GrabState grab = GrabState::Idle;         /* ScreenGrab::state() */
        MirrorWhy grab_why = MirrorWhy::None;     /* ScreenGrab::why() */
        Picture picture = Picture::None;          /* the copy's producer's picture() */
        int64_t taken_ms = -1;                    /* when the copy's newest picture was taken; -1: none */
    };

    explicit MirrorGate(int64_t settle_ms = kSettleMs, int64_t hold_ms = kHoldMs)
        : settle_ms_(settle_ms), hold_ms_(hold_ms)
    {
    }

    /* Takes in and now; returns 1 when the copy went on the cluster in this
     * tick, -1 when it went off (off_why() says why), 0 otherwise. */
    int tick(const Input &in, int64_t now_ms)
    {
        const bool screen_ok = in.mode == MirrorMode::Test ||
                               (in.mode == MirrorMode::CarPlay && in.screen == MirrorScreen::CarPlay);
        const bool needed = in.mode != MirrorMode::Off && in.held == MirrorWhy::None && in.cluster_on &&
                            in.hosted_shown && screen_ok;
        if (needed && !needed_)
            opened_ms_ = now_ms;
        if (!needed && needed_)
            closed_ms_ = now_ms;
        needed_ = needed;

        const bool alive = in.grab == GrabState::Starting || in.grab == GrabState::Running;
        want_grabber_ = needed || (alive && in.mode != MirrorMode::Off && in.held == MirrorWhy::None &&
                                   closed_ms_ >= 0 && now_ms - closed_ms_ < hold_ms_);
        const bool was = active_;
        active_ = needed && in.grab == GrabState::Running && in.picture == Picture::Shown && in.taken_ms >= 0 &&
                  in.taken_ms >= opened_ms_ + settle_ms_;

        /* what is said, in order */
        why_ = MirrorWhy::None;
        if (in.mode == MirrorMode::Off) {
            state_ = MirrorState::Off;
        } else if (in.held != MirrorWhy::None) {
            state_ = MirrorState::Failed;
            why_ = in.held;
        } else if (in.grab == GrabState::Failed) {
            state_ = MirrorState::Failed;
            why_ = in.grab_why;
        } else if (!in.cluster_on) {
            state_ = MirrorState::Waiting;
            why_ = MirrorWhy::ClusterOff;
        } else if (!in.hosted_shown) {
            state_ = MirrorState::Waiting;
            why_ = MirrorWhy::NotHosted;
        } else if (!screen_ok) {
            state_ = MirrorState::Waiting;
            why_ = in.screen == MirrorScreen::Other ? MirrorWhy::Other : MirrorWhy::Unknown;
        } else if (in.grab == GrabState::Backoff) {
            state_ = MirrorState::Retrying;
            why_ = in.grab_why;
        } else if (active_) {
            state_ = MirrorState::Showing;
        } else if (in.grab == GrabState::Running && in.picture == Picture::Blank) {
            state_ = MirrorState::Waiting;
            why_ = MirrorWhy::Blank;
        } else {
            state_ = MirrorState::Starting;
        }
        if (was && !active_) {
            off_why_ = !needed ? why_
                       : in.grab != GrabState::Running ? in.grab_why
                       : in.picture == Picture::Blank ? MirrorWhy::Blank
                                                      : MirrorWhy::None;
            return -1;
        }
        return active_ && !was ? 1 : 0;
    }

    /* The copy is wanted on the cluster now. */
    bool needed() const { return needed_; }
    /* The grabber should run (ScreenGrab::tick's want). */
    bool want_grabber() const { return want_grabber_; }
    /* The copy's producer should make pictures (set_pictures). */
    bool want_pictures() const { return needed_; }
    /* The copy is on the cluster instead of the phone's map. */
    bool active() const { return active_; }
    MirrorState state() const { return state_; }
    MirrorWhy why() const { return why_; }
    /* Why the copy last went off the cluster (tick() returned -1): why() when
     * it is no longer needed (None: the mode was turned off), else the
     * grabber's why, or Blank; None: no reason of its own (no picture: a new
     * producer). */
    MirrorWhy off_why() const { return off_why_; }
    /* When needed last began; -1: never. */
    int64_t opened_ms() const { return opened_ms_; }

private:
    int64_t settle_ms_, hold_ms_;
    bool needed_ = false, want_grabber_ = false, active_ = false;
    int64_t opened_ms_ = -1, closed_ms_ = -1;
    MirrorState state_ = MirrorState::Off;
    MirrorWhy why_ = MirrorWhy::None, off_why_ = MirrorWhy::None;
};

}  // namespace woc

#endif
