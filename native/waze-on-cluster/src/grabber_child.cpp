// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// After JustAnotherPU's screen_grab (github.com/JustAnotherPU/waze-hud, GPL-3.0-or-later, Copyright (C) 2026
// JustAnotherPU): see grabber_child.h. 2026-12-15, DrStranger: taken out of screen_grab.cpp as it was; a last
// line without its newline kept at the end of the stderr.
#include "grabber_child.h"

#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

extern char **environ;

namespace woc {

const size_t GrabberStderr::kLineMax;

namespace {

const char kLibdrm[] = "intel_bufmgr_gem.c:";

}  // namespace

GrabberSpawn spawn_grabber(const std::string &exe, const std::vector<std::string> &args, const std::string &wayland_dir)
{
    GrabberSpawn out;
    /* its stderr: close-on-exec at once (other threads may spawn), the read
     * end non-blocking, the write end as a child expects */
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) != 0) {
        out.error = std::string("pipe: ") + std::strerror(errno);
        return out;
    }
    fcntl(fds[0], F_SETFL, fcntl(fds[0], F_GETFL) | O_NONBLOCK);

    std::vector<char *> argv;
    argv.push_back(const_cast<char *>(exe.c_str()));
    for (const std::string &s : args)
        argv.push_back(const_cast<char *>(s.c_str()));
    argv.push_back(nullptr);
    const std::string xdg = "XDG_RUNTIME_DIR=" + wayland_dir, display = "WAYLAND_DISPLAY=wayland-0";
    std::vector<char *> envp;
    for (char **e = environ; e && *e; e++)
        if (std::strncmp(*e, "XDG_RUNTIME_DIR=", 16) != 0 && std::strncmp(*e, "WAYLAND_DISPLAY=", 16) != 0)
            envp.push_back(*e);
    envp.push_back(const_cast<char *>(xdg.c_str()));
    envp.push_back(const_cast<char *>(display.c_str()));
    envp.push_back(nullptr);

    /* posix_spawn, not fork: the render has threads. */
    posix_spawn_file_actions_t fa;
    posix_spawnattr_t at;
    posix_spawn_file_actions_init(&fa);
    posix_spawnattr_init(&at);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_adddup2(&fa, fds[1], 2);   /* dup2 clears FD_CLOEXEC on 2 */
    sigset_t none, defaults;
    sigemptyset(&none);
    sigemptyset(&defaults);
    sigaddset(&defaults, SIGPIPE);
    sigaddset(&defaults, SIGINT);
    sigaddset(&defaults, SIGTERM);
    posix_spawnattr_setsigmask(&at, &none);
    posix_spawnattr_setsigdefault(&at, &defaults);
    posix_spawnattr_setpgroup(&at, 0);
    posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETPGROUP);
    pid_t pid = -1;
    const int err = posix_spawn(&pid, exe.c_str(), &fa, &at, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&fa);
    posix_spawnattr_destroy(&at);
    close(fds[1]);
    if (err != 0) {
        close(fds[0]);
        out.error = "cannot start " + exe + ": " + std::strerror(err);
        return out;
    }
    out.pid = pid;
    out.stderr_fd = fds[0];
    return out;
}

bool grabber_oom_first(pid_t pid)
{
    const std::string oom = "/proc/" + std::to_string((long)pid) + "/oom_score_adj";
    const int fd = open(oom.c_str(), O_WRONLY | O_CLOEXEC);
    const bool set = fd >= 0 && write(fd, "1000", 4) == 4;
    if (fd >= 0)
        ::close(fd);
    return set;
}

void signal_grabber_group(pid_t pid, int sig)
{
    if (pid <= 0)
        return;
    /* its own group (POSIX_SPAWN_SETPGROUP); our unreaped child keeps the id */
    if (kill(-pid, sig) != 0)
        kill(pid, sig);
}

std::string grabber_ended(int status)
{
    char b[48];
    if (WIFSIGNALED(status))
        std::snprintf(b, sizeof b, "killed by signal %d", WTERMSIG(status));
    else if (WIFEXITED(status))
        std::snprintf(b, sizeof b, "exited with code %d", WEXITSTATUS(status));
    else
        std::snprintf(b, sizeof b, "ended (status %d)", status);
    return b;
}

void GrabberStderr::attach(int fd)
{
    close();
    fd_ = fd;
    first_.clear();
    last_.clear();
}

void GrabberStderr::close()
{
    if (fd_ >= 0)
        ::close(fd_);
    fd_ = -1;
    line_end();   /* a last line without its newline: its last words too */
}

void GrabberStderr::line_end()
{
    if (partial_.find(kLibdrm) != std::string::npos) {
        libdrm_++;
    } else if (!partial_.empty()) {
        if (first_.empty())
            first_ = partial_;
        last_ = partial_;
    }
    partial_.clear();
}

void GrabberStderr::drain()
{
    if (fd_ < 0)
        return;
    char buf[4096];
    for (int round = 0; round < 64; round++) {   /* at most 256 KiB a pass */
        const ssize_t n = read(fd_, buf, sizeof buf);
        if (n < 0 && errno == EINTR)
            continue;
        if (n == 0) {
            close();
            return;
        }
        if (n < 0)
            return;   /* EAGAIN: all read */
        for (ssize_t i = 0; i < n; i++) {
            const char c = buf[i];
            if (c == '\n') {
                line_end();
            } else if (partial_.size() < kLineMax) {   /* the rest of a longer line dropped */
                partial_ += (c == '\t') ? ' ' : ((unsigned char)c < 0x20 || c == 0x7f) ? '?' : c;
            }
        }
    }
}

}  // namespace woc
