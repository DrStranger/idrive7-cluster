// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// After JustAnotherPU's screen_grab (github.com/JustAnotherPU/waze-hud, GPL-3.0-or-later, Copyright (C) 2026
// JustAnotherPU): see screen_grab.h.
#include "screen_grab.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include "log.h"

extern char **environ;

namespace woc {

const int64_t ScreenGrab::kFirstPauseMs;
const int64_t ScreenGrab::kMaxPauseMs;
const int64_t ScreenGrab::kSteadyMs;
const int64_t ScreenGrab::kStopMs;
const int64_t ScreenGrab::kFailedMs;
const int64_t ScreenGrab::kStartsWindowMs;
const unsigned ScreenGrab::kFailsInRow;
const unsigned ScreenGrab::kStartsMax;
const size_t ScreenGrab::kLineMax;
const int64_t ScreenGrab::kCpuSampleMs;

namespace {

const char kLibdrm[] = "intel_bufmgr_gem.c:";

std::string seconds(int64_t ms)
{
    char b[32];
    std::snprintf(b, sizeof b, "%lld s", (long long)(ms < 0 ? 0 : (ms + 500) / 1000));
    return b;
}

/* How a process ended, from waitpid's status. */
std::string ended(int status)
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

/* At most n characters of text. */
std::string cut(const std::string &text, size_t n)
{
    return text.size() <= n ? text : text.substr(0, n);
}

}  // namespace

bool read_proc_stats(pid_t pid, ProcStats *out)
{
    *out = ProcStats();
    const std::string dir = "/proc/" + std::to_string((long)pid);
    bool any = false;
    std::ifstream status(dir + "/status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.compare(0, 6, "VmRSS:") == 0) {
            out->rss_kb = std::strtol(line.c_str() + 6, nullptr, 10);
            any = true;
        } else if (line.compare(0, 8, "Threads:") == 0) {
            out->threads = std::strtol(line.c_str() + 8, nullptr, 10);
            any = true;
        }
    }
    std::ifstream stat_file(dir + "/stat");
    std::string text;
    if (std::getline(stat_file, text)) {
        const size_t close = text.rfind(')');
        unsigned long ut = 0, st = 0;
        const long tck = sysconf(_SC_CLK_TCK);
        /* after the name: state, ppid, pgrp, session, tty_nr, tpgid, flags,
         * minflt, cminflt, majflt, cmajflt, utime, stime */
        if (close != std::string::npos && tck > 0 &&
            std::sscanf(text.c_str() + close + 1, " %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &ut, &st) == 2) {
            out->cpu_s = (double)(ut + st) / (double)tck;
            any = true;
        }
    }
    return any;
}

void CpuShare::sample(pid_t p, double cpu, int64_t now_ms, int64_t min_ms)
{
    if (cpu < 0)
        return;
    if (p != pid || ms < 0 || cpu < cpu_s || now_ms < ms) {
        pid = p;
        cpu_s = cpu;
        ms = now_ms;
        pct = -1;
        over_ms = 0;
        return;
    }
    if (now_ms - ms < min_ms || now_ms == ms)
        return;
    over_ms = now_ms - ms;
    pct = (cpu - cpu_s) * 100000.0 / (double)over_ms;
    cpu_s = cpu;
    ms = now_ms;
}

std::string CpuShare::text() const
{
    if (pct < 0)
        return std::string();
    char b[64];
    std::snprintf(b, sizeof b, "%.0f %% of a core over %s", pct, seconds(over_ms).c_str());
    return b;
}

ScreenGrab::ScreenGrab(const ScreenGrabConfig &cfg) : cfg_(cfg) {}

ScreenGrab::~ScreenGrab()
{
    if (pid_ > 0) {
        /* at most a second for SIGTERM, then SIGKILL and a little longer */
        if (!killed_)
            signal_group(SIGTERM);
        int status = 0;
        bool gone = false;
        const int64_t from = cld::now_ms();
        for (int round = 0; round < 2 && !gone; round++) {
            const int64_t until = cld::now_ms() + (round == 0 && !killed_ ? kStopMs : 200);
            while (!(gone = waitpid(pid_, &status, WNOHANG) != 0) && cld::now_ms() < until)
                poll(nullptr, 0, 10);
            if (!gone && round == 0)
                signal_group(SIGKILL);
        }
        log_info("mirror: grabber pid %d %s on stopping, in %lld ms", (int)pid_, gone ? "gone" : "not gone",
                 (long long)(cld::now_ms() - from));
        pid_ = -1;
    }
    close_stderr();
}

std::vector<std::string> ScreenGrab::args() const
{
    const std::string fps = std::to_string(cfg_.fps);
    return {"--screen=center",
            "--geometry=" + cfg_.geometry,
            "--fps=" + fps,
            "--num-frames=0",
            "--pipeline=h264_msdk(gop=" + fps + ",gop_ref_dist=1,cbr=" + cfg_.bitrate + "),file",
            cfg_.fifo};
}

GrabState ScreenGrab::state() const
{
    return planned_ ? GrabState::Running : phase_;
}

unsigned ScreenGrab::retry_s(int64_t now_ms) const
{
    if (planned_ || phase_ != GrabState::Backoff)
        return 0;
    const int64_t left = retry_at_ms_ - now_ms;
    return left <= 0 ? 1 : (unsigned)((left + 999) / 1000);
}

void ScreenGrab::signal_group(int sig)
{
    if (pid_ <= 0)
        return;
    /* its own group (POSIX_SPAWN_SETPGROUP); our unreaped child keeps the id */
    if (kill(-pid_, sig) != 0)
        kill(pid_, sig);
}

void ScreenGrab::close_stderr()
{
    if (err_fd_ >= 0)
        close(err_fd_);
    err_fd_ = -1;
    partial_.clear();
}

void ScreenGrab::drain_stderr()
{
    if (err_fd_ < 0)
        return;
    char buf[4096];
    for (int round = 0; round < 64; round++) {   /* at most 256 KiB a pass */
        const ssize_t n = read(err_fd_, buf, sizeof buf);
        if (n < 0 && errno == EINTR)
            continue;
        if (n == 0) {
            close_stderr();
            return;
        }
        if (n < 0)
            return;   /* EAGAIN: all read */
        for (ssize_t i = 0; i < n; i++) {
            const char c = buf[i];
            if (c == '\n') {
                if (partial_.find(kLibdrm) != std::string::npos)
                    libdrm_lines_++;
                else if (!partial_.empty())
                    last_line_ = partial_;
                partial_.clear();
            } else if (partial_.size() < kLineMax) {   /* the rest of a longer line dropped */
                partial_ += (c == '\t') ? ' ' : ((unsigned char)c < 0x20 || c == 0x7f) ? '?' : c;
            }
        }
    }
}

void ScreenGrab::begin_stop(int64_t now_ms, int sig, After after)
{
    signal_group(sig);
    stopping_ = true;
    killed_ = sig == SIGKILL;
    stop_ms_ = now_ms;
    after_ = after;
}

void ScreenGrab::stop(int64_t now_ms)
{
    planned_ = false;
    if (phase_ == GrabState::Starting || phase_ == GrabState::Running)
        phase_ = GrabState::Idle;
    if (pid_ > 0 && !stopping_)
        begin_stop(now_ms, SIGTERM, After::Nothing);
    after_ = After::Nothing;
}

void ScreenGrab::restart(int64_t now_ms)
{
    if (pid_ <= 0 || stopping_)
        return;
    /* planned (Running throughout, not counted) only from Running; one still
     * starting just starts again */
    planned_ = state() == GrabState::Running;
    if (planned_)
        planned_total_++;
    log_info("mirror: grabber pid %d restarted%s", (int)pid_, planned_ ? " as planned" : "");
    begin_stop(now_ms, SIGTERM, After::Restart);
}

void ScreenGrab::reset_failures()
{
    fails_in_row_ = 0;
    pause_ms_ = kFirstPauseMs;
    starts_.clear();
    retry_at_ms_ = -1;
    failed_until_ms_ = -1;
    if (phase_ == GrabState::Backoff || phase_ == GrabState::Failed)
        phase_ = GrabState::Idle;
    why_ = MirrorWhy::None;
}

void ScreenGrab::failure(MirrorWhy why, const std::string &what, int64_t now_ms)
{
    planned_ = false;
    fails_total_++;
    fails_in_row_++;
    why_ = why;
    failure_ = cut(what, 300);
    if (fails_in_row_ >= kFailsInRow) {
        phase_ = GrabState::Failed;
        why_ = MirrorWhy::TooMany;
        failed_until_ms_ = now_ms + kFailedMs;
        log_warn("mirror: %s; %u failures in a row: the grabber is not started again for %s or until the copy "
                 "is chosen again", failure_.c_str(), fails_in_row_, seconds(kFailedMs).c_str());
        return;
    }
    phase_ = GrabState::Backoff;
    retry_at_ms_ = now_ms + pause_ms_;
    log_warn("mirror: %s (%s); again in %s", failure_.c_str(), mirror_why_name(why), seconds(pause_ms_).c_str());
    pause_ms_ = std::min(pause_ms_ * 2, kMaxPauseMs);
}

void ScreenGrab::fail_now(MirrorWhy why, const std::string &what, int64_t now_ms)
{
    planned_ = false;
    fails_total_++;
    phase_ = GrabState::Failed;
    why_ = why;
    failure_ = cut(what, 300);
    failed_until_ms_ = now_ms + kFailedMs;
    log_warn("mirror: %s (%s): not tried again for %s or until the copy is chosen again", failure_.c_str(),
             mirror_why_name(why), seconds(kFailedMs).c_str());
}

void ScreenGrab::reaped(int status, int64_t now_ms)
{
    drain_stderr();   /* its last words */
    close_stderr();
    const pid_t was = pid_;
    pid_ = -1;
    if (stopping_) {
        stopping_ = false;
        killed_ = false;
        if (after_ == After::Restart)
            phase_ = GrabState::Idle;   /* planned_ stays: started again at once while wanted */
        after_ = After::Nothing;
        return;
    }
    char what[96];
    std::snprintf(what, sizeof what, "grabber pid %d %s after %s", (int)was,
                  status < 0 ? "ended (status lost)" : ended(status).c_str(), seconds(now_ms - started_ms_).c_str());
    failure(MirrorWhy::Exited, last_line_.empty() ? std::string(what) : std::string(what) + ": " + last_line_, now_ms);
}

bool ScreenGrab::start(int64_t now_ms, bool planned)
{
    if (access(cfg_.grabber.c_str(), X_OK) != 0) {
        fail_now(MirrorWhy::NoGrabber, "cannot run " + cfg_.grabber + ": " + std::strerror(errno), now_ms);
        return false;
    }
    const std::string socket = cfg_.wayland_dir + "/wayland-0";
    if (access(socket.c_str(), R_OK | W_OK) != 0) {
        const int e = errno;
        if (e == EACCES || e == EPERM) {
            fail_now(MirrorWhy::NoAccess, "no access to " + socket + ": " + std::strerror(e), now_ms);
            return false;
        }
        /* the screen is not up yet: again after the pause, not a failure */
        planned_ = false;
        phase_ = GrabState::Backoff;
        why_ = MirrorWhy::NoWayland;
        failure_ = socket + ": " + std::strerror(e);
        retry_at_ms_ = now_ms + pause_ms_;
        log_info("mirror: %s; the screen is not up yet: again in %s", failure_.c_str(), seconds(pause_ms_).c_str());
        pause_ms_ = std::min(pause_ms_ * 2, kMaxPauseMs);
        return false;
    }
    struct stat st;
    if (lstat(cfg_.fifo.c_str(), &st) != 0 || !S_ISFIFO(st.st_mode) || st.st_uid != geteuid()) {
        failure(MirrorWhy::Resources, cfg_.fifo + " is not a FIFO of this user: the grabber is not started", now_ms);
        return false;
    }
    if (!planned) {
        while (!starts_.empty() && now_ms - starts_.front() >= kStartsWindowMs)
            starts_.pop_front();
        if (starts_.size() >= kStartsMax) {
            fail_now(MirrorWhy::TooMany, std::to_string(starts_.size()) + " starts in " + seconds(kStartsWindowMs), now_ms);
            return false;
        }
    }

    /* its stderr: close-on-exec at once (other threads may spawn), the read
     * end non-blocking, the write end as a child expects */
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) != 0) {
        failure(MirrorWhy::Resources, std::string("pipe: ") + std::strerror(errno), now_ms);
        return false;
    }
    fcntl(fds[0], F_SETFL, fcntl(fds[0], F_GETFL) | O_NONBLOCK);

    const std::vector<std::string> a = args();
    std::vector<char *> argv;
    argv.push_back(const_cast<char *>(cfg_.grabber.c_str()));
    for (const std::string &s : a)
        argv.push_back(const_cast<char *>(s.c_str()));
    argv.push_back(nullptr);
    const std::string xdg = "XDG_RUNTIME_DIR=" + cfg_.wayland_dir, display = "WAYLAND_DISPLAY=wayland-0";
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
    const int err = posix_spawn(&pid, cfg_.grabber.c_str(), &fa, &at, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&fa);
    posix_spawnattr_destroy(&at);
    close(fds[1]);
    if (err != 0) {
        close(fds[0]);
        failure(MirrorWhy::Resources, "cannot start " + cfg_.grabber + ": " + std::strerror(err), now_ms);
        return false;
    }

    pid_ = pid;
    err_fd_ = fds[0];
    partial_.clear();
    last_line_.clear();   /* this process's own */
    phase_ = GrabState::Starting;
    planned_ = planned;
    stopping_ = killed_ = false;
    after_ = After::Nothing;
    started_ms_ = now_ms;
    first_bytes_ms_ = last_bytes_ms_ = undecoded_since_ms_ = -1;
    starts_total_++;
    if (!planned)
        starts_.push_back(now_ms);

    /* out of memory in the cgroup: the grabber goes first */
    const std::string oom = "/proc/" + std::to_string((long)pid) + "/oom_score_adj";
    const int fd = open(oom.c_str(), O_WRONLY | O_CLOEXEC);
    const bool oom_set = fd >= 0 && write(fd, "1000", 4) == 4;
    if (fd >= 0)
        close(fd);
    if (cfg_.nice > 0 && setpriority(PRIO_PROCESS, (id_t)pid, cfg_.nice) != 0)
        log_warn("mirror: grabber pid %d: nice %d: %s", (int)pid, cfg_.nice, std::strerror(errno));
    log_info("mirror: grabber started pid %d%s%s", (int)pid, planned ? " (planned restart)" : "",
             oom_set ? "" : " (oom_score_adj not set)");
    return true;
}

void ScreenGrab::tick(int64_t now_ms, bool want, uint64_t fifo_bytes, int64_t last_frame_ms, bool may_start)
{
    drain_stderr();
    const bool bytes = fifo_bytes > last_bytes_;
    last_bytes_ = fifo_bytes;
    if (pid_ > 0 && (cpu_.pid != pid_ || now_ms - cpu_.ms >= kCpuSampleMs)) {
        ProcStats ps;
        if (read_proc_stats(pid_, &ps))
            cpu_.sample(pid_, ps.cpu_s, now_ms, kCpuSampleMs);
    }

    if (pid_ > 0) {
        int status = 0;
        const pid_t r = waitpid(pid_, &status, WNOHANG);   /* our own pid only, never -1 */
        if (r == pid_)
            reaped(status, now_ms);
        else if (r < 0 && errno == ECHILD)
            reaped(-1, now_ms);
    }
    if (pid_ > 0 && stopping_) {
        if (!killed_ && now_ms - stop_ms_ >= kStopMs) {
            log_info("mirror: grabber pid %d still there %s after SIGTERM: SIGKILL", (int)pid_, seconds(now_ms - stop_ms_).c_str());
            signal_group(SIGKILL);
            killed_ = true;
        }
        if (!want) {
            planned_ = false;
            after_ = After::Nothing;
            if (phase_ == GrabState::Starting || phase_ == GrabState::Running)
                phase_ = GrabState::Idle;
        }
        return;   /* nothing else until it is gone */
    }

    if (pid_ > 0) {
        if (!want) {
            stop(now_ms);
            return;
        }
        if (phase_ == GrabState::Starting) {
            if (bytes) {
                if (!planned_ || running_since_ms_ < 0)
                    running_since_ms_ = now_ms;
                phase_ = GrabState::Running;
                planned_ = false;
                first_bytes_ms_ = last_bytes_ms_ = undecoded_since_ms_ = now_ms;
                log_info("mirror: grabber pid %d: first bytes after %lld ms", (int)pid_, (long long)(now_ms - started_ms_));
            } else if (now_ms - started_ms_ >= cfg_.first_bytes_ms) {
                const pid_t was = pid_;
                begin_stop(now_ms, SIGKILL, After::Nothing);
                failure(MirrorWhy::NoFrames,
                        "grabber pid " + std::to_string((long)was) + " sent nothing in " + seconds(now_ms - started_ms_) +
                            (last_line_.empty() ? std::string(": killed") : ": killed; it said: " + last_line_),
                        now_ms);
            }
            return;
        }
        if (phase_ == GrabState::Running) {
            /* the bytes not decoded yet: from the first after the last
             * frame (a frame decoded since: none waiting) */
            if (undecoded_since_ms_ >= 0 && last_frame_ms >= undecoded_since_ms_)
                undecoded_since_ms_ = -1;
            if (bytes) {
                last_bytes_ms_ = now_ms;
                if (undecoded_since_ms_ < 0)
                    undecoded_since_ms_ = now_ms;
            }
            /* a session that worked (a frame of this grabber's decoded), or
             * 30 s of one: the row is broken */
            if (now_ms - running_since_ms_ >= kSteadyMs || (last_frame_ms >= 0 && last_frame_ms >= first_bytes_ms_)) {
                fails_in_row_ = 0;
                pause_ms_ = kFirstPauseMs;
            }
            if (now_ms - last_bytes_ms_ < cfg_.decode_ms && undecoded_since_ms_ >= 0 &&
                now_ms - undecoded_since_ms_ >= cfg_.decode_ms) {
                const pid_t was = pid_;
                begin_stop(now_ms, SIGKILL, After::Nothing);
                failure(MirrorWhy::Decoder,
                        "grabber pid " + std::to_string((long)was) + ": bytes for " + seconds(now_ms - first_bytes_ms_) +
                            ", none of them decoded for " + seconds(now_ms - undecoded_since_ms_) + ": killed",
                        now_ms);
            } else if (now_ms - last_bytes_ms_ >= cfg_.quiet_ms) {
                log_info("mirror: grabber pid %d quiet for %s: restarted as planned (not a failure)", (int)pid_,
                         seconds(now_ms - last_bytes_ms_).c_str());
                planned_ = true;
                planned_total_++;
                begin_stop(now_ms, SIGTERM, After::Restart);
            }
        }
        return;
    }

    /* none runs */
    if (phase_ == GrabState::Failed) {
        if (now_ms < failed_until_ms_)
            return;
        log_info("mirror: %s since the grabber failed: it may start again", seconds(kFailedMs).c_str());
        reset_failures();
    }
    if (phase_ == GrabState::Backoff) {
        if (now_ms < retry_at_ms_)
            return;
        phase_ = GrabState::Idle;
    }
    phase_ = GrabState::Idle;
    if (!want) {
        planned_ = false;
        return;
    }
    if (may_start)
        start(now_ms, planned_);
}

std::string ScreenGrab::detail(int64_t now_ms) const
{
    std::string d;
    if (pid_ > 0) {
        ProcStats ps;
        read_proc_stats(pid_, &ps);
        char b[96];
        std::snprintf(b, sizeof b, "grabber pid %d up %s cpu %.1f s", (int)pid_, seconds(now_ms - started_ms_).c_str(),
                      ps.cpu_s < 0 ? 0.0 : ps.cpu_s);
        d = b;
        if (cpu_.pid == pid_ && cpu_.pct >= 0) {
            std::snprintf(b, sizeof b, " (%.0f %%)", cpu_.pct);
            d += b;
        }
        if (!last_line_.empty())
            d += "; said: " + last_line_;
    } else {
        d = std::string("grabber ") + grab_state_name(state());
        if (!failure_.empty())
            d += "; last: " + failure_;
    }
    return cut(d, kLineMax);
}

std::string ScreenGrab::report(int64_t now_ms) const
{
    std::string r;
    char b[256];
    std::snprintf(b, sizeof b,
                  "grabber: %s%s%s, pid %d, starts %u (planned restarts %u), failures %u (%u in a row), retry in %u s, "
                  "next pause %lld s\n",
                  grab_state_name(state()), why() != MirrorWhy::None ? " " : "", mirror_why_name(why()), (int)pid_,
                  starts_total_, planned_total_, fails_total_, fails_in_row_, retry_s(now_ms), (long long)(pause_ms_ / 1000));
    r += b;
    r += "grabber command: " + cfg_.grabber;
    for (const std::string &a : args())
        r += " " + a;
    r += " (nice " + std::to_string(cfg_.nice) + ")\n";
    if (pid_ > 0) {
        ProcStats ps;
        read_proc_stats(pid_, &ps);
        const std::string share = cpu_.pid == pid_ ? cpu_.text() : std::string();
        std::snprintf(b, sizeof b, "grabber process: up %s, rss %ld kB, threads %ld, cpu %.2f s%s%s%s\n",
                      seconds(now_ms - started_ms_).c_str(), ps.rss_kb, ps.threads, ps.cpu_s,
                      share.empty() ? "" : ", ", share.c_str(), first_bytes_ms_ >= 0 ? "" : ", no bytes yet");
        r += b;
        if (last_bytes_ms_ >= 0) {
            std::snprintf(b, sizeof b, "grabber bytes: the first %lld ms after the start, the last %lld ms ago\n",
                          (long long)(first_bytes_ms_ - started_ms_), (long long)(now_ms - last_bytes_ms_));
            r += b;
        }
    }
    r += "grabber stderr: " + (last_line_.empty() ? std::string("(nothing but libdrm)") : last_line_) + " (libdrm lines " +
         std::to_string(libdrm_lines_) + ")\n";
    if (!failure_.empty())
        r += "grabber last failure: " + failure_ + "\n";
    return r;
}

}  // namespace woc
