// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* HudExtras: what another app asks the HUD to show beside the map, read
 * from a small file it keeps fresh: Cat Clusters' hud_extras.json (from its
 * 0.33), at hud_extras_path, by default /dev/shm/cat-clusters/hud_extras.json.
 * Version 1 is one flat JSON object (parse_flat_json, control.h):
 *
 *   {"v":1,"t_mono":5123456,"ttl_ms":1500,"seq":17,"ind":"","autoh":"","acc":"","acc_set":"",
 *    "cam":"point","cam_type":"fixed","cam_lim":60,"cam_m":350,"cam_avg":0,"cam_over":12,"cam_tone":"a"}
 *
 * t_mono is the writer's monotonic clock in ms (CLOCK_MONOTONIC, the same
 * clock as now_ms() here). The file is fresh while now - t_mono <= ttl_ms
 * (ttl_ms held to 500-5000; 1500 without it); the writer rewrites it at
 * least once a second while it has a camera, and once with "cam":"" when
 * the camera goes, so a file that is no longer written goes stale and shows
 * nothing. Of it only the speed camera (cam*) is read, into a HudCam
 * (turn_card.h), which MapFeeds draws under the HUD's turn arrow; ind,
 * autoh, acc and acc_set are kept for later, and keys not known are
 * skipped.
 *
 * The file is another app's, in a folder anyone can make first, so it is
 * read with care: opened O_NOFOLLOW (a link is bad) and O_NONBLOCK (a FIFO
 * or a device never blocks), only a regular file of at most kMaxBytes,
 * v "1", t_mono a whole number no more than kFutureMs ahead (otherwise
 * not the same clock: bad), and each camera value only from its list (a
 * kind not known: no camera; a number out of range: 0, or no camera for
 * the distance; a type not known: fixed; a tone not known: n). The file is
 * opened at most once every kReadMs; between, the last one read stands,
 * but its freshness is worked out again at each call, so a file nobody
 * writes any more goes stale on time. When the one read would go stale
 * between two reads, it is read once more first (at most once every
 * kReadMs on top of the others): the writer may have written it again
 * since, and the copy in hand must not cost the writer the slack its
 * ttl_ms leaves (500 ms for a rewrite every second, not 250). Each change
 * of the state is one log line, "hud extras: ok|stale|absent|bad (<why>)",
 * never a value. */
#ifndef WOC_HUD_EXTRAS_H
#define WOC_HUD_EXTRAS_H

#include <stdint.h>

#include <map>
#include <string>
#include <vector>

#include "turn_card.h"

namespace woc {

class HudExtras {
public:
    static const int64_t kReadMs = 250;      /* the file opened at most this often (and once more on going stale) */
    static const size_t kMaxBytes = 1024;    /* a larger file is bad */
    static const int64_t kFutureMs = 1000;   /* t_mono further ahead than this: bad */
    static const int64_t kTtlMs = 1500, kTtlMinMs = 500, kTtlMaxMs = 5000;

    /* path: the file; "": none, always absent, nothing opened. */
    explicit HudExtras(std::string path);

    /* The state at now_ms (monotonic): "absent" (no file), "bad" (not one
     * to read, why()), "stale" (older than its ttl_ms) or "ok"; never
     * throws, never blocks. */
    const char *state(int64_t now_ms);
    /* The camera of the file while the last state() was "ok"; else kind None. */
    const HudCam &cam() const;
    /* Why the file is bad or absent, in a few words of English ("" when ok
     * or stale). */
    const std::string &why() const { return why_; }
    /* The files opened so far (the tests count them). */
    unsigned opens() const { return opens_; }

private:
    /* The file read again: absent, bad, or its t_mono, ttl and camera. */
    void read(int64_t now_ms);
    /* *cam from the file's keys, by the lists above. */
    void read_cam(const std::map<std::string, std::string> &kv);

    std::string path_;
    unsigned opens_ = 0;
    int64_t read_ms_ = 0;
    bool read_once_ = false;
    /* the last read again because the one in hand was going stale */
    int64_t edge_ms_ = 0;
    bool edge_once_ = false;
    /* the last file read: absent, bad (why_), or read (its fields) */
    enum { Absent, Bad, Read } file_ = Absent;
    std::string why_;
    int64_t t_mono_ = 0, ttl_ms_ = kTtlMs;
    HudCam cam_;
    /* the last state() and whether it was logged */
    const char *state_ = "absent";
    std::string logged_;
    /* cam values not known, each logged once (a few at most) */
    std::vector<std::string> unknown_;
};

}  // namespace woc

#endif
