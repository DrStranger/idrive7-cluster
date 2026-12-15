// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// After JustAnotherPU's screen_grab (github.com/JustAnotherPU/waze-hud, GPL-3.0-or-later, Copyright (C) 2026
// JustAnotherPU), as screen_grab.h. 2026-12-15, DrStranger: the start, stderr and stop of the head unit's
// screen grabber as the render's child, taken out of ScreenGrab for it and the snapshot (snapshot.h); a last
// line without its newline kept.
/* The head unit's screen grabber (/usr/bin/winston-grabber) as a child of
 * the render: what the copy of the centre screen's grabber (screen_grab.h)
 * and the snapshot of the centre screen (snapshot.h) both do to start it,
 * read its stderr and stop it. Neither waits here: each reaps its own pid
 * with waitpid(pid, WNOHANG), never -1. */
#ifndef WOC_GRABBER_CHILD_H
#define WOC_GRABBER_CHILD_H

#include <stdint.h>
#include <sys/types.h>

#include <string>
#include <vector>

namespace woc {

/* A start: the child's pid and the read end of its stderr, or why not. */
struct GrabberSpawn {
    pid_t pid = -1;
    int stderr_fd = -1;   /* non-blocking, close-on-exec; the caller's to close */
    std::string error;    /* "pipe: ..." or "cannot start <exe>: ..." when pid is -1 */
};

/* exe with args (argv[1] on) as the render's child: posix_spawn, not fork
 * (the render has threads), with an empty signal mask (main blocks SIGINT
 * and SIGTERM), SIGPIPE, SIGINT and SIGTERM at their defaults (main ignores
 * SIGPIPE, and an ignored signal stays ignored across exec), a process
 * group of its own, stdin and stdout on /dev/null, stderr a pipe, and the
 * render's environment with XDG_RUNTIME_DIR=<wayland_dir> and
 * WAYLAND_DISPLAY=wayland-0 in place of its own. */
GrabberSpawn spawn_grabber(const std::string &exe, const std::vector<std::string> &args,
                           const std::string &wayland_dir);

/* Its oom_score_adj 1000: out of memory in the cgroup, it goes first, not
 * the render. False when it could not be set. */
bool grabber_oom_first(pid_t pid);

/* sig to pid's own process group (POSIX_SPAWN_SETPGROUP; an unreaped
 * child keeps the id), else to pid alone; nothing for pid <= 0. */
void signal_grabber_group(pid_t pid, int sig);

/* How a process ended, from waitpid's status: "exited with code 3",
 * "killed by signal 9". */
std::string grabber_ended(int status);

/* A child's stderr, read without blocking: the grabber prints a libdrm
 * line (intel_bufmgr_gem.c:) for every frame; those are dropped and
 * counted, the first and the last other line of this child kept (at most
 * kLineMax characters, tabs as spaces, other control characters as '?',
 * the rest of a longer line dropped). A last line its child ended without
 * a newline counts as one at the end of the stderr or when it is closed
 * (a fatal error printed without one is its last words). */
class GrabberStderr {
public:
    static const size_t kLineMax = 200;

    GrabberStderr() {}
    ~GrabberStderr() { close(); }
    GrabberStderr(const GrabberStderr &) = delete;
    GrabberStderr &operator=(const GrabberStderr &) = delete;

    /* A new child's stderr (owned from here on): its own first and last
     * lines from now; the libdrm count goes on. */
    void attach(int fd);
    /* Reads what is there, at most 256 KiB a call; closes at its end. */
    void drain();
    /* Closes it; the lines stay, a last one without its newline among them. */
    void close();
    bool attached() const { return fd_ >= 0; }

    const std::string &first_line() const { return first_; }
    const std::string &last_line() const { return last_; }
    uint64_t libdrm_lines() const { return libdrm_; }

private:
    /* partial_ as a line: libdrm's counted, another kept as the first and the last. */
    void line_end();

    int fd_ = -1;
    std::string partial_;   /* a line not ended yet, at most kLineMax */
    std::string first_, last_;
    uint64_t libdrm_ = 0;
};

}  // namespace woc

#endif
