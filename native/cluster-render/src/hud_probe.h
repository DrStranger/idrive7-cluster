/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* The HUD probe's denial memory (slots.h "HUD probe", README.md "Probing
 * the HUD's slots"): /var/opt/cluster-render/state/hud-probe.txt, one line
 * per entry,
 *
 *   run slot=0x352 scene=0x1000400 utc=2026-12-13T10:00:00Z
 *   deny slot=0x352 scene=* utc=2026-12-13T10:00:00Z why=refused: E_DCSM_SLOTID_UNKNOWN
 *
 * A run line is written before a probe asks the display for anything and
 * removed by the probe's end; one found when the memory is read (the
 * service stopped during a probe: a crash, a power loss) becomes a deny
 * line of its pair. A deny line's slot or scene * matches any. The file is
 * rewritten whole each time (a temporary file, written, synced, renamed
 * over it). A missing file is no entry; one that cannot be read, or
 * cannot be written when it has to be, refuses every probe until the
 * service restarts (broken()). Lines this version does not read are
 * logged and left out of the next write. Root resets it by deleting it. */
#ifndef CRS_HUD_PROBE_H
#define CRS_HUD_PROBE_H

#include <stdint.h>

#include <functional>
#include <string>
#include <vector>

namespace crs {

struct HudProbeEntry {
    bool run = false;              /* a run line; else deny */
    uint64_t slot = 0, scene = 0;  /* 0: any (*) */
    std::string utc, why;
    /* The line, without its newline. */
    std::string text() const;
};

/* One line into *e; false: not one this version reads. */
bool parse_hud_probe_line(const std::string &line, HudProbeEntry *e);

/* The calls the file goes through; host tests swap them. read: true with
 * the whole text, or false with the errno (ENOENT: no file). write: the
 * whole text in place of the file's, false with the errno. */
struct HudProbeFiles {
    std::function<bool(const std::string &path, std::string *text, int *err)> read;
    std::function<bool(const std::string &path, const std::string &text, int *err)> write;
};
HudProbeFiles hud_probe_files();

/* The time now in UTC, 2026-12-13T10:00:00Z. */
std::string utc_now();

class HudProbeMemory {
public:
    HudProbeFiles files = hud_probe_files();

    /* Reads path (empty: nothing remembered, every probe refused); a run
     * line found becomes a deny line, written at once (*unfinished gets
     * those entries). False: broken(). */
    bool load(const std::string &path, std::vector<HudProbeEntry> *unfinished);
    /* Why no probe may start: "the probe memory cannot be read: ...",
     * "... cannot be written: ..."; empty: it may. */
    const std::string &broken() const { return broken_; }
    /* The deny entry that matches the pair; null: none. */
    const HudProbeEntry *denied(uint64_t slot, uint64_t scene) const;
    /* A run line for the pair, written; false: broken(). */
    bool run(uint64_t slot, uint64_t scene);
    /* The run line removed and each of deny added, written; false:
     * broken(). */
    bool finish(const std::vector<HudProbeEntry> &deny);
    const std::vector<HudProbeEntry> &entries() const { return entries_; }

private:
    bool save();
    std::string path_;
    std::vector<HudProbeEntry> entries_;
    std::string broken_ = "the probe memory has no file";
};

}  // namespace crs

#endif
