/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* Whether a host may have its picture enlarged smoothly (PROTOCOL.md "A
 * smooth picture", video_filter.h; README.md "The smooth picture").
 *
 * What the KOMBI's renderer makes of the two shaders is seen on the car only,
 * and one too costly for it takes the display service (Dcsm2) away, the
 * cluster and the HUD with it. So the filter goes off by itself, and every
 * picture is drawn by the plain shaders, its contour as ever:
 *
 * - While the display service is away. When it comes back sooner than an
 *   ignition cycle (loss_guard_ignition_ms, as the loss guard tells the two
 *   apart; loss_guard.h), with a smooth picture on the display when it went
 *   or less than kWindowMs before: a loss, and off until the service starts
 *   again. After an ignition cycle as it was before.
 * - Losses are counted in a file (/var/opt/cluster-render/state/host-filter),
 *   with the head unit's firmware and cluster-render's version. At kLosses
 *   the filter is off from the start, until either is another: an update may
 *   have mended it. A firmware that cannot be read is not compared.
 * - The head unit may start again seconds after the display service went, so
 *   a loss is written as it begins and taken back when it proves to be an
 *   ignition cycle. A run that finds the last one ended in the middle of one
 *   ("away 1") goes on as that would have: off until the next start. How
 *   long the display was away it cannot know, and it counts.
 * - Where a loss could not be written (no such directory, read-only, less
 *   than kRoom free) it would be forgotten, and come again in every run: off
 *   from the start.
 * - What the display had before the head unit slept says nothing of a loss
 *   after it: the KOMBI slept too. Until the picture is mapped again, or
 *   kWokeMs have passed, nothing of it counts.
 * - A shown scene with a smooth picture that the KOMBI removes by itself
 *   (Evidence::Removal) may be the first of a loss: off until the next
 *   ignition cycle, not counted.
 * - The display refusing the shaders, or a picture drawn with one: off until
 *   the service starts again, not counted.
 *
 * The file is read once at start and written as the remembered ceiling's is
 * (ceiling_memory.h): a temporary file renamed over it, only when what it
 * says changes; a read-only or full file system without a word, any other
 * failure one warning. A loss as it begins is synced to the disk too: the
 * display is away, nothing waits for the loop. Missing, unreadable or
 * malformed, the file counts nothing. Lines this version does not know are
 * skipped. */
#ifndef CRS_HOST_FILTER_H
#define CRS_HOST_FILTER_H

#include <stdint.h>

#include <map>
#include <string>

namespace crs {

struct HostFilterSettings {
    bool on = true;           /* host_filter */
    std::string path;         /* empty: nothing kept */
    std::string firmware;     /* "": unknown */
    std::string version;      /* cluster-render's */
    int64_t ignition_ms = 120000;
};

/* What the file holds. */
struct HostFilterRecord {
    int losses = 0;
    bool away = false;   /* the last of them has not ended: the display was not back yet */
    std::string firmware, version;
};
/* False, *out untouched, when the text has no valid losses. */
bool parse_host_filter(const std::string &text, HostFilterRecord *out);
std::string format_host_filter(const HostFilterRecord &r);

/* The calls beside ceiling_file_calls (ceiling_memory.h) the file goes
 * through; host tests swap them. */
struct HostFilterCalls {
    int (*sync)(int fd);
    int (*free_bytes)(const char *dir, uint64_t *bytes);   /* errno when not 0 */
};
extern HostFilterCalls host_filter_calls;

class HostFilter {
public:
    static const int kLosses = 2;
    static const int64_t kWindowMs = 10000, kWokeMs = 60000;
    static const uint64_t kRoom = 65536;

    /* Reads the file. */
    explicit HostFilter(const HostFilterSettings &s);

    /* A host may ask for it (the hello's host_filter): not off for good. */
    bool offered() const { return off_.empty(); }
    /* It is drawn where a host asks. */
    bool on() const { return offered() && !away_ && removed_.empty(); }

    /* Every pass of the loop, and before gone() and back(): the loop's clock
     * and CLOCK_BOOTTIME (-1: none), whose difference is a sleep. */
    void pass(int64_t now_ms, int64_t boot_ms);
    /* The display has, or is given, a scene of target with a smooth picture;
     * mapped_ms: when it was last mapped (SlotManager::mapping_ms). */
    void drawn(int target, int64_t mapped_ms);
    /* The KOMBI removed the target's shown scene. */
    void removed(int target, const std::string &name);
    /* The display service went away, or is back. */
    void gone();
    void back();
    /* The display refused it; why, for the log and the status. */
    void refused(const std::string &why);

    /* One line for the status. */
    std::string status_text() const;
    uint64_t generation() const { return gen_; }

private:
    bool lately(int64_t at_ms) const { return at_ms >= 0 && now_ms_ - at_ms <= kWindowMs; }
    int64_t away_ms() const;
    void no_loss();
    void save(const char *why, bool sync = false);

    HostFilterSettings s_;
    HostFilterRecord rec_, before_;   /* what the file is to hold; and as it was before the loss that is on */
    std::string off_;       /* why it is off until the service starts again; empty: it is not */
    std::string removed_;   /* and why until the next ignition cycle */
    int64_t now_ms_ = -1, boot_ms_ = -1, woke_ms_ = -1;
    std::map<int, int64_t> drawn_ms_;   /* by target: when last drawn() */
    bool away_ = false, suspect_ = false;   /* suspect_: a loss, counted, unless it lasts too long for one */
    int64_t gone_ms_ = -1, gone_boot_ms_ = -1;
    bool warned_ = false;
    uint64_t gen_ = 0;
};

}  // namespace crs

#endif
