// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-15, DrStranger: CarPlay's main-screen connection for the snapshot (snapshot_screen), and the
// grabber held back while a snapshot is taken (hold_grabber).
// 2026-12-15, DrStranger: map's crop by CarPlay's guiding (tick's guiding, CropAuto), the fine-tune commands
// (zoom, shift), the producer made again whenever the rect changes, the new status fields (mirror_crop_now,
// mirror_rect, mirror_zoom, mirror_dx, mirror_dy); hold_grabber stops a running grabber (the snapshot is taken
// during the copy), the copy's crop in snapshot_screen for the snapshot's words.
/* Mirror: the copy of the centre screen (README.md "Copy of the centre
 * screen"), everything of it the render's main loop needs: main makes one
 * while mirror_fifo is set and calls tick() on every pass after the phone's
 * picture, poll_fds(), on_command() for {"cmd":"mirror",...}, busy(),
 * status_fields(), probe_report() and minute(). Nothing of it runs on a
 * thread of its own; its producer's threads are the producer's.
 *
 * It owns the settings (MirrorSetting: the mode, crop and frames a second
 * the app chose, the 15-minute test, the crash marker), the reading of
 * CarPlay's main-screen connection (AltScreen on mirror_screen_port, 6030),
 * the grabber (ScreenGrab), the copy's own producer (VideoProducer "mirror":
 * the FIFO only, its own MSDK session) and the gate (MirrorGate).
 *
 * The crop is the rect MirrorSetting::rect() resolves to: for map, the
 * route's part while CarPlay guides (tick's guiding: the navigation's
 * guidingProvider is CarPlay; false while that is not known, as without the
 * Guidance service), the free map's otherwise, as CropAuto decides (at
 * once to the route's, back 5 s after the guiding stops, at least 10 s
 * between remakes); every crop with the app's fine-tune (zoom, shift).
 *
 * The producer is made at the first tick with a mode other than off, before
 * the grabber can start (the FIFO must be there when the grabber opens it),
 * and dropped once the mode is off and the grabber is gone. It is made
 * again, and the grabber restarted, whenever that rect changes (a crop, a
 * zoom or a shift chosen, map's choice switched) or for a stream of
 * another size than asked (the crop scaled to the size the SPS says; a
 * planned restart, not a failure): the grabber stopped first, the producer
 * made again once it is gone (so none of its stream reaches the new
 * decoder), and only then the new grabber started. A copy on the cluster
 * stays there meanwhile with its last picture, until the new producer's
 * first (or first_bytes_ms + decode_ms at most): the gate is told the
 * picture is still shown. One that cannot be made (a thread, the FIFO)
 * holds the copy failed (resources) until a mode or a test is chosen
 * again, as the crash marker does (crash).
 *
 * Each tick: CarPlay's main-screen connection read every 250 ms while it
 * decides (carplay, the map on the cluster in a theme's window), else every
 * second, for its log line only, written whenever it changes; the copy's
 * newest picture to the map feeds (Source::Mirror, which sets kMirrorIdBit
 * in its id); its freeze watch told whether the grabber runs (update_live:
 * no picture of a stream that is not there); the gate, the grabber, the
 * producer's pictures and rate (every frame while the cluster's map is
 * seen, kUnseenFps while not), its stream to the feeds, and the cluster's
 * source: the copy while the gate is active, the phone's map otherwise.
 *
 * The crash marker is written while a grabber runs and removed when none
 * does and at a clean exit; one found at start from this boot holds the
 * copy failed (crash), and is kept until a mode or a test is chosen again,
 * across clean restarts of the render in the same boot.
 *
 * probe.txt's section has the producer's own lines with "mirror " before
 * each (no line of it reads as the phone's rtp:, counters: or pictures:),
 * and the share of a core the grabber and the render took lately. The
 * minute's log line is written only while there is something to say: a
 * picture decoded, a grabber up, the copy on the cluster, or a start, a
 * failure or a decode error since the last line.
 *
 * The snapshot of the centre screen (snapshot.h) waits on the same reading
 * of CarPlay's main-screen connection (snapshot_screen: since when it is
 * what it is, and what the copy shows, for its words). Once it is due, and
 * while its own grabber runs, main holds this one (hold_grabber): a running
 * grabber is stopped as a planned restart (the copy stays on the cluster
 * with its last picture, its state running), none is started, and it starts
 * again once the snapshot is done: the two never run at once. */
#ifndef WOC_MIRROR_H
#define WOC_MIRROR_H

#include <poll.h>
#include <stdint.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "alt_screen.h"
#include "config.h"
#include "map_feeds.h"
#include "mirror_gate.h"
#include "mirror_setting.h"
#include "screen_grab.h"
#include "snapshot.h"
#include "video_producer.h"

namespace woc {

struct MirrorConfig {
    std::string fifo = "/run/waze-on-cluster/screen.h264";   /* mirror_fifo */
    std::string state_file = "/var/opt/waze-on-cluster/state/mirror.state.conf";   /* mirror_state_file */
    std::string mode = "off";                    /* mirror */
    std::string crop = "map";                    /* mirror_crop */
    unsigned fps = MirrorSetting::kDefaultFps;   /* mirror_fps */
    uint32_t stream_w = 1280, stream_h = 480;    /* mirror_geometry */
    ScreenGrabConfig grab;                       /* its fifo, geometry and fps as above */
    uint16_t screen_port = 6030;                 /* mirror_screen_port; 0: the screen is never known */
    uint32_t screen_uid = 13002;                 /* alt_screen_uid: carplay's */
    int64_t settle_ms = MirrorGate::kSettleMs;   /* mirror_settle_ms */
    int64_t hold_ms = MirrorGate::kHoldMs;       /* mirror_hold_ms */
    int au_flush_ms = 50;                        /* mirror_au_flush_ms */
    int pipe_bytes = 1 << 20;                    /* mirror_pipe_kb */
    unsigned test_min = 15;                      /* mirror_test_min */
    /* The phone's producer's: the copy's decode size (tex), level rounding,
     * GPU copy and render node are the same. */
    VideoConfig video;
    std::vector<std::string> tcp_tables = {"/proc/net/tcp6", "/proc/net/tcp"};
    std::string boot_id_path = "/proc/sys/kernel/random/boot_id";
};

/* The configuration's mirror_* keys (keys.h; mirror_keys_error checked
 * them) and the phone's producer's, as a MirrorConfig. */
MirrorConfig mirror_config(const cld::Config &cfg, const VideoConfig &phone);

class Mirror {
public:
    explicit Mirror(const MirrorConfig &cfg);
    /* The grabber stopped (at most about a second), the producer gone, the
     * crash marker removed unless it holds the copy (a clean exit). */
    ~Mirror();
    Mirror(const Mirror &) = delete;
    Mirror &operator=(const Mirror &) = delete;

    /* The producer's ready fd, appended (it wakes the loop for a picture). */
    void poll_fds(std::vector<pollfd> *fds) const;
    /* One pass of the main loop, after the phone's picture went to feeds.
     * guiding: CarPlay guides (GuidanceLink::provider() == 1); false while
     * not known: map's crop is then the free map's. */
    void tick(int64_t now_ms, MapFeeds *feeds, bool guiding = false);
    /* {"cmd":"mirror", "mode":"off"|"carplay", "test":"15"|"0",
     * "crop":"map"|"map_route"|"map_free"|"map_cards"|"full"|"dock_left"|
     * "dock_right"|"X,Y,W,H", "fps":"5"|"10"|"15", "zoom":"+1"|"-1"|"0",
     * "shift":"up"|"down"|"left"|"right"|"reset"} (control.h), any of them;
     * each applied at once and logged, a value not known logged and left.
     * Any of them lets a failed grabber start again; a mode or a test also
     * ends a hold (crash, resources). */
    void on_command(const std::map<std::string, std::string> &msg, int64_t now_ms);
    /* Wants a pass at least every 250 ms: the screen decides, a grabber is
     * there or waits to start, or the producer is still to go. */
    bool busy() const;
    /* While on, no grabber is started, and one running is stopped as a
     * planned restart (the copy keeps its last picture): main's, while the
     * snapshot is due or its grabber runs (Snapshot::holds_copy). */
    void hold_grabber(bool on) { hold_grabber_ = on; }
    /* CarPlay's main-screen connection as last read, for the snapshot: not
     * read at all with mirror_screen_port 0; and what the copy shows
     * (MirrorSetting::context) while its mode is on. */
    SnapshotScreen snapshot_screen() const;

    /* The status line's fields, each with its comma first (control.h):
     * source (the cluster's: "phone" or "mirror"), mirror, mirror_state,
     * mirror_why, mirror_screen, mirror_crop, mirror_crop_now, mirror_rect,
     * mirror_zoom, mirror_dx, mirror_dy, mirror_fps, mirror_rate,
     * mirror_test_min, mirror_retry_s and mirror_detail. */
    std::string status_fields(int64_t now_ms, const std::string &source) const;
    /* probe.txt's "--- mirror" section. */
    std::string probe_report(int64_t now_ms) const;
    /* Once a second (main's status write): the copy's line of the minute,
     * when one is due. */
    void minute(int64_t now_ms);

    /* For the tests and the status. */
    const MirrorSetting &setting() const { return setting_; }
    const MirrorGate &gate() const { return gate_; }
    const ScreenGrab &grab() const { return *grab_; }
    MirrorScreen screen() const { return screen_; }
    MirrorWhy held() const { return held_; }
    bool has_producer() const { return !!producer_; }
    const VideoProducer *producer() const { return producer_.get(); }
    unsigned rate() const { return rate_; }
    /* The crop the producer was made with (none: the whole picture). */
    const SourceCrop &crop() const { return crop_; }
    /* map's choice: the route's part or the free map's. */
    bool route() const { return auto_.route(); }
    /* The rect of the 1920x720 screen the crop resolves to now. */
    ScreenRect rect() const { return setting_.rect(auto_.route()); }
    /* At most 200 characters, for a photo of the app's page. */
    std::string detail(int64_t now_ms) const;

private:
    void read_screen(int64_t now_ms, bool deciding);
    /* The producer for crop_ (made from stream_w_ x stream_h_); false when
     * it cannot be made: held (resources). */
    bool make_producer(int64_t now_ms);
    void drop_producer();
    /* A new crop or stream size: the grabber restarted, the producer made
     * again once it is gone (swap_due_). */
    void remake(int64_t now_ms, const char *why);
    std::string access_report(int64_t now_ms) const;

    MirrorConfig cfg_;
    MirrorSetting setting_;
    AltScreen alt_;
    MirrorGate gate_;
    std::unique_ptr<ScreenGrab> grab_;
    std::unique_ptr<VideoProducer> producer_;
    std::string boot_id_;
    MirrorWhy held_ = MirrorWhy::None;

    MirrorScreen screen_ = MirrorScreen::Unknown;
    int64_t screen_since_ms_ = -1;          /* the reading screen_ changed to what it is */
    int64_t screen_read_ms_ = -1;
    bool screen_read_ = false;              /* read at least once */
    unsigned screen_connected_ = 0, screen_absent_ = 0;   /* each change into it */
    std::vector<uint16_t> ports_;
    int64_t ports_logged_ms_ = -1;

    uint32_t stream_w_, stream_h_;          /* the size crop_ is for */
    SourceCrop crop_;
    double crop_off_pct_ = 0;
    CropAuto auto_;                         /* map's choice */
    ScreenRect made_rect_;                  /* the rect the producer was made for */
    int64_t remade_ms_ = -1;                /* the producer last made again for a new rect */
    bool swap_due_ = false;                 /* the producer made again once the grabber is gone */
    bool hold_grabber_ = false;             /* no grabber started, a running one stopped: a snapshot's */
    bool held_for_snapshot_ = false;        /* ... said in the log */
    /* The copy kept on the cluster with the old producer's last picture
     * until the new one's first, at most until then; -1: not. */
    int64_t bridge_until_ms_ = -1;
    int64_t bridge_taken_ms_ = -1;          /* ... the old producer's last picture taken then */
    unsigned producers_made_ = 0;

    std::vector<uint8_t> frame_;            /* the buffer the producer swaps a picture into */
    int64_t taken_ms_ = -1;                 /* the newest picture taken, this producer's */
    uint64_t pictures_ = 0;                 /* new pictures taken, all producers */
    uint64_t rate_pictures_ = 0;
    int64_t rate_since_ms_ = -1;
    unsigned rate_ = 0;

    bool live_ = false;                     /* the grabber is up: the copy's stream is live */
    bool watching_ = false;                 /* the mode on, the map on the cluster in a theme's window */
    bool testing_ = false;                  /* a test ran at the last tick */
    MirrorState last_state_ = MirrorState::Off;
    MirrorWhy last_why_ = MirrorWhy::None;
    int64_t on_since_ms_ = -1;              /* the copy on the cluster since; -1: not */
    int64_t on_total_ms_ = 0;               /* on the cluster before that */
    int64_t on_logged_ms_ = 0;              /* ... at the last minute line */
    int64_t minute_ms_ = -1;
    bool grab_minute_ = false;              /* a grabber was up since the last minute line */
    unsigned starts_logged_ = 0, fails_logged_ = 0, planned_logged_ = 0;   /* ... as it said them */
    uint32_t errors_logged_ = 0;
    CpuShare grab_minute_cpu_;              /* the grabber's share over the minute */
    CpuShare render_cpu_;                   /* the render's, sampled by tick */
    mutable int64_t access_ms_ = -1;        /* access_report's cache */
    mutable std::string access_;
};

}  // namespace woc

#endif
