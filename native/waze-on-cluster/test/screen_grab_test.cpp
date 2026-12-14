// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-14, DrStranger: a still screen's silence then new bytes, the row broken by a session that worked,
// the CPU share.
/* Linux test (make test-x86) of the copy's grabber as a child process
 * (screen_grab.h), with a stand-in script for winston-grabber
 * (test/data/fake_grabber.sh) and this test as the FIFO's reader, in a
 * process that blocks SIGINT and SIGTERM and ignores SIGPIPE as the render
 * does. The clock it ticks with is its own; the processes are real.
 * - argv exactly as the grabber wants it; the environment with
 *   XDG_RUNTIME_DIR (the given folder) and WAYLAND_DISPLAY=wayland-0, not
 *   the render's own values;
 * - the child: an empty signal mask, SIGPIPE, SIGINT and SIGTERM not
 *   ignored, oom_score_adj 1000, a process group of its own, its nice;
 * - no FIFO (or a plain file): not started; not executable: no_grabber;
 *   no access to wayland-0: no_access; no wayland-0: no_wayland, tried
 *   again, never failed for it;
 * - libdrm lines dropped, the last other line kept (200 characters); the
 *   child not held up by a full stderr while ticks drain it (and held up
 *   without them);
 * - no first bytes for 5 s: killed, no_frames; silence after bytes: no
 *   failure, a planned restart at quiet_ms that is not counted and reads
 *   Running throughout;
 * - bytes without a frame for 3 s: killed, decoder; with frames: none; a
 *   still screen's silence (the last frame 10 s ago), then new bytes read
 *   before their frame is decoded: none; still not decoded 3 s after the
 *   first of them while more come: killed, decoder;
 * - SIGTERM ignored: SIGKILL a second later, by tick and by the destructor
 *   (which waits about a second, no more);
 * - an exit: exited, with its code and its own last stderr line;
 * - restart(): planned (Running throughout) from Running only;
 * - pauses 2, 4, 8 s, back to 2 (the row forgotten) once a frame of the
 *   grabber's is decoded after its first bytes (not one from before them),
 *   or after 30 s Running; failed after 5 in a row and after 30 starts in
 *   10 minutes, for 10 minutes or until reset; failures between sessions
 *   that worked never make a row;
 * - its share of a core over 10 s in the report and the detail;
 * - only its own child waited for: another child of the test's is left;
 * - no tick blocks. */
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "log.h"
#include "screen_grab.h"

using namespace woc;

static int failures;
static int64_t slowest_tick_ms;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    std::fflush(stdout);
    if (!cond) failures++;
}

static std::string slurp(const std::string &path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static void sleep_ms(int ms)
{
    poll(nullptr, 0, ms);
}

/* The test's side of the FIFO: the bytes the producer would read. */
struct Reader {
    int fd = -1;
    uint64_t bytes = 0;
    void drain()
    {
        char buf[65536];
        ssize_t n;
        while ((n = read(fd, buf, sizeof buf)) > 0)
            bytes += (uint64_t)n;
    }
};

static Reader reader;

static void tick(ScreenGrab &g, int64_t t, bool want, int64_t last_frame_ms = -1)
{
    reader.drain();
    const int64_t from = cld::now_ms();
    g.tick(t, want, reader.bytes, last_frame_ms);
    const int64_t took = cld::now_ms() - from;
    if (took > slowest_tick_ms)
        slowest_tick_ms = took;
}

/* Ticks at t (with last_frame_ms; -2: t - 100) until done(), for at most
 * ms of real time; whether done() came. */
static bool until(ScreenGrab &g, int64_t t, bool want, const std::function<bool()> &done, int64_t last_frame_ms = -1,
                  int ms = 5000)
{
    const int64_t end = cld::now_ms() + ms;
    for (;;) {
        tick(g, t, want, last_frame_ms == -2 ? t - 100 : last_frame_ms);
        if (done())
            return true;
        if (cld::now_ms() >= end)
            return false;
        sleep_ms(10);
    }
}

static std::vector<std::string> record_lines(const std::string &path, const char *prefix)
{
    std::vector<std::string> out;
    std::istringstream in(slurp(path));
    std::string line;
    const size_t n = std::strlen(prefix);
    while (std::getline(in, line))
        if (line.compare(0, n, prefix) == 0)
            out.push_back(line.substr(n));
    return out;
}

static unsigned long long mask(const std::string &path, const char *key)
{
    const std::vector<std::string> v = record_lines(path, key);
    return v.empty() ? ~0ull : std::strtoull(v[0].c_str(), nullptr, 16);
}

static void copy_file(const std::string &from, const std::string &to, mode_t mode)
{
    std::ofstream(to, std::ios::binary) << slurp(from);
    chmod(to.c_str(), mode);
}

int main()
{
    /* as the render: SIGINT and SIGTERM blocked (signalfd), SIGPIPE ignored */
    sigset_t sigs;
    sigemptyset(&sigs);
    sigaddset(&sigs, SIGINT);
    sigaddset(&sigs, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &sigs, nullptr);
    signal(SIGPIPE, SIG_IGN);

    /* a child of the test's own, which the grabber's reaping must leave alone */
    const pid_t other = fork();
    if (other == 0)
        _exit(7);

    char tmpl[] = "/tmp/woc-screen-grab-XXXXXX";
    if (!mkdtemp(tmpl)) {
        std::perror("mkdtemp");
        return 1;
    }
    const std::string dir = tmpl, script = dir + "/winston-grabber", fifo = dir + "/screen.h264",
                      wayland = dir + "/wayland", record = dir + "/record";
    copy_file("test/data/fake_grabber.sh", script, 0755);
    if (slurp(script).empty()) {
        std::printf("FAIL test/data/fake_grabber.sh not found (run from native/waze-on-cluster)\n");
        return 1;
    }
    mkfifo(fifo.c_str(), 0600);
    reader.fd = open(fifo.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    mkdir(wayland.c_str(), 0755);
    std::ofstream(wayland + "/wayland-0") << "";

    setenv("XDG_RUNTIME_DIR", "/run/user/the-render-s-own", 1);
    setenv("WAYLAND_DISPLAY", "wayland-9", 1);
    setenv("FAKE_GRABBER_RECORD", record.c_str(), 1);
    setenv("FAKE_GRABBER_MODE", "silent", 1);

    ScreenGrabConfig cfg;
    cfg.grabber = script;
    cfg.wayland_dir = wayland;
    cfg.fifo = fifo;

    /* ---- the command, the environment, the child's signals and limits */
    {
        ScreenGrabConfig c = cfg;
        c.nice = 3;
        ScreenGrab g(c);
        tick(g, 0, true);
        const pid_t pid = g.pid();
        ok("started: starting, a pid", g.state() == GrabState::Starting && pid > 0 && g.alive());
        ok("its record written", until(g, 0, true, [&] { return slurp(record).find("END\n") != std::string::npos; }));
        const std::vector<std::string> args = record_lines(record, "ARG ");
        const std::vector<std::string> want = {"--screen=center", "--geometry=1280x480", "--fps=10", "--num-frames=0",
                                               "--pipeline=h264_msdk(gop=10,gop_ref_dist=1,cbr=2M),file", fifo};
        ok("argv exactly", args == want && g.args() == want);
        const std::vector<std::string> env = record_lines(record, "ENV ");
        const std::set<std::string> envs(env.begin(), env.end());
        unsigned xdg = 0;
        for (const std::string &e : env)
            xdg += e.compare(0, 16, "XDG_RUNTIME_DIR=") == 0;
        ok("env: XDG_RUNTIME_DIR the given folder, WAYLAND_DISPLAY=wayland-0",
           envs.count("XDG_RUNTIME_DIR=" + wayland) && envs.count("WAYLAND_DISPLAY=wayland-0") && xdg == 1);
        ok("env: not the render's own values", !envs.count("XDG_RUNTIME_DIR=/run/user/the-render-s-own") &&
                                                   !envs.count("WAYLAND_DISPLAY=wayland-9"));
        ok("env: the rest kept", envs.count("FAKE_GRABBER_MODE=silent") == 1);
        ok("its signal mask empty", mask(record, "SigBlk:") == 0);
        const unsigned long long bits = (1ull << (SIGPIPE - 1)) | (1ull << (SIGINT - 1)) | (1ull << (SIGTERM - 1));
        ok("SIGPIPE, SIGINT, SIGTERM not ignored (this test ignores SIGPIPE)", (mask(record, "SigIgn:") & bits) == 0);
        ok("oom_score_adj 1000", slurp("/proc/" + std::to_string(pid) + "/oom_score_adj") == "1000\n");
        ok("a process group of its own", getpgid(pid) == pid && getpgid(pid) != getpgrp());
        errno = 0;
        ok("its nice (mirror_nice 3)", getpriority(PRIO_PROCESS, (id_t)pid) == 3 && errno == 0);
        ok("detail and report name the pid", g.detail(100).find("pid " + std::to_string(pid)) != std::string::npos &&
                                                 g.report(100).find("pid " + std::to_string(pid)) != std::string::npos);

        tick(g, 4999, true);
        ok("no bytes for 4999 ms: still starting", g.state() == GrabState::Starting && g.pid() == pid);
        tick(g, 5000, true);
        ok("none for 5 s: killed, no_frames, again in 2 s", g.state() == GrabState::Backoff && g.why() == MirrorWhy::NoFrames &&
                                                                g.retry_s(5000) == 2 && g.failures() == 1);
        ok("... and gone", until(g, 5000, true, [&] { return !g.alive(); }) && kill(pid, 0) != 0);
    }

    /* ---- what is checked before a start */
    {
        ScreenGrabConfig c = cfg;
        c.fifo = dir + "/no-fifo";
        ScreenGrab g(c);
        tick(g, 0, true);
        ok("no FIFO: not started (resources)", !g.alive() && g.starts() == 0 && g.state() == GrabState::Backoff &&
                                                   g.why() == MirrorWhy::Resources);
        std::ofstream(dir + "/plain") << "";
        c.fifo = dir + "/plain";
        ScreenGrab p(c);
        tick(p, 0, true);
        ok("a plain file for the FIFO: not started", !p.alive() && p.starts() == 0 && slurp(dir + "/plain").empty());
    }
    {
        copy_file(script, dir + "/not-executable", 0644);
        ScreenGrabConfig c = cfg;
        c.grabber = dir + "/not-executable";
        ScreenGrab g(c);
        tick(g, 0, true);
        ok("not executable: failed, no_grabber", !g.alive() && g.state() == GrabState::Failed && g.why() == MirrorWhy::NoGrabber);
        c.grabber = dir + "/none";
        ScreenGrab n(c);
        tick(n, 0, true);
        ok("not there: failed, no_grabber", n.state() == GrabState::Failed && n.why() == MirrorWhy::NoGrabber);
    }
    {
        chmod(wayland.c_str(), 0);
        if (access((wayland + "/wayland-0").c_str(), R_OK | W_OK) != 0 && errno == EACCES) {   /* not as root */
            ScreenGrab g(cfg);
            tick(g, 0, true);
            ok("no access to wayland-0: failed, no_access", !g.alive() && g.state() == GrabState::Failed &&
                                                                g.why() == MirrorWhy::NoAccess);
        } else {
            std::printf("skip no_access (root)\n");
        }
        chmod(wayland.c_str(), 0755);
    }
    {
        const std::string wl = dir + "/wayland-later";
        mkdir(wl.c_str(), 0755);
        ScreenGrabConfig c = cfg;
        c.wayland_dir = wl;
        ScreenGrab g(c);
        int64_t t = 0;
        bool waits = true;
        const unsigned pauses[] = {2, 4, 8, 16, 32, 60, 60};
        for (unsigned pause : pauses) {
            tick(g, t, true);
            waits = waits && !g.alive() && g.state() == GrabState::Backoff && g.why() == MirrorWhy::NoWayland &&
                    g.retry_s(t) == pause;
            t += pause * 1000;
        }
        ok("no wayland-0 yet: no_wayland, tried again after 2, 4, 8 ... 60 s", waits);
        ok("... never failed for it", g.failures() == 0 && g.state() != GrabState::Failed);
        std::ofstream(wl + "/wayland-0") << "";
        tick(g, t - 1, true);
        ok("... not before its time", !g.alive());
        tick(g, t, true);
        ok("wayland-0 there: started", g.alive() && g.state() == GrabState::Starting);
    }

    /* ---- stderr */
    setenv("FAKE_GRABBER_MODE", "stderr", 1);
    {
        ScreenGrab g(cfg);
        tick(g, 0, true);
        const uint64_t before = reader.bytes;
        sleep_ms(1500);
        reader.drain();
        ok("not drained: the child is held up on its stderr", reader.bytes == before && g.alive());
        ok("drained by ticks: its bytes come", until(g, 100, true, [&] { return reader.bytes > before; }));
        tick(g, 200, true);
        const std::string last = g.last_line();
        ok("the last line other than libdrm's kept, 200 characters",
           last.size() == 200 && last.compare(0, 10, "fake: 0000") == 0);
        ok("libdrm lines dropped (2000 counted)", g.report(200).find("libdrm lines 2000") != std::string::npos);
    }

    /* ---- silence is no failure; quiet_ms: a planned restart */
    setenv("FAKE_GRABBER_MODE", "once", 1);
    {
        ScreenGrab g(cfg);
        tick(g, 0, true);
        ok("bytes: running", until(g, 100, true, [&] { return g.state() == GrabState::Running; }, 100));
        const pid_t first = g.pid();
        tick(g, 100 + 29999, true, 100);
        ok("silent for 29999 ms: running, no failure", g.state() == GrabState::Running && g.pid() == first &&
                                                           g.failures() == 0);
        tick(g, 100 + 30000, true, 100);
        ok("silent for 30 s: a planned restart", g.planned_restarts() == 1 && g.state() == GrabState::Running);
        bool running = true;
        const uint64_t seen = reader.bytes;
        ok("... a new grabber", until(g, 30100, true, [&] {
               running = running && g.state() == GrabState::Running;
               return g.alive() && g.pid() != first;
           }, 100));
        ok("... with bytes", until(g, 30200, true, [&] {
               running = running && g.state() == GrabState::Running;
               return reader.bytes > seen;
           }, 30100));
        ok("... running throughout, not counted", running && g.failures() == 0 && g.starts() == 2 &&
                                                       g.state() == GrabState::Running);
    }

    /* ---- bytes but no frame decoded */
    setenv("FAKE_GRABBER_MODE", "nosps", 1);
    {
        ScreenGrab g(cfg);
        tick(g, 0, true);
        uint64_t seen = reader.bytes;
        ok("slices without an SPS: running", until(g, 100, true, [&] { return g.state() == GrabState::Running; }));
        bool running = true;
        for (int64_t t = 600; t <= 3000; t += 600) {   /* new bytes before each tick */
            seen = reader.bytes;
            until(g, t, true, [&] { return reader.bytes > seen; });
            running = running && g.state() == GrabState::Running;
        }
        ok("no frame for 2900 ms: running", running);
        seen = reader.bytes;
        until(g, 3100, true, [&] { return reader.bytes > seen || g.state() != GrabState::Running; });
        ok("no frame for 3 s while bytes come: killed, decoder", g.state() == GrabState::Backoff &&
                                                                    g.why() == MirrorWhy::Decoder && g.failures() == 1);
        ok("... and gone", until(g, 3100, true, [&] { return !g.alive(); }));
    }
    setenv("FAKE_GRABBER_MODE", "once", 1);
    {
        /* a still screen: the grabber silent for 10 s after a frame; then
         * the screen changes, and the new frame's bytes are read some 50 to
         * 100 ms before it is decoded (the test writes them into the FIFO
         * as the grabber would) */
        ScreenGrab g(cfg);
        tick(g, 0, true);
        ok("(still: running)", until(g, 100, true, [&] { return g.state() == GrabState::Running; }));
        tick(g, 200, true, 150);   /* its frame decoded at 150 */
        for (int64_t t = 250; t <= 10000; t += 250)
            tick(g, t, true, 150);
        ok("a still screen for 10 s: running, no failure", g.state() == GrabState::Running && g.failures() == 0);
        const char au[] = "\0\0\0\1\x09\x10\0\0\0\1\x41\x9a";
        const auto bytes = [&] { return write(reader.fd, au, sizeof au - 1) == (ssize_t)(sizeof au - 1); };
        bool wrote = bytes();
        tick(g, 10010, true, 150);
        ok("new bytes read, their frame not decoded yet (the last one 10 s ago): running, no failure",
           wrote && g.state() == GrabState::Running && g.failures() == 0);
        tick(g, 10080, true, 10070);   /* decoded 60 ms after */
        ok("... decoded: running", g.state() == GrabState::Running && g.failures() == 0);
        /* more changes, none of them decoded now */
        for (int64_t t = 11000; t <= 14000; t += 500) {
            wrote = wrote && bytes();
            tick(g, t, true, 10070);
            if (t < 14000)
                ok(t == 11000 ? "new bytes none of which is decoded, for less than 3 s: running" : "(running)",
                   g.state() == GrabState::Running);
        }
        ok("none of them decoded 3 s after the first of them while more came: killed, decoder",
           wrote && g.state() == GrabState::Backoff && g.why() == MirrorWhy::Decoder && g.failures() == 1);
        until(g, 14000, true, [&] { return !g.alive(); });
    }
    setenv("FAKE_GRABBER_MODE", "stream", 1);
    {
        ScreenGrab g(cfg);
        tick(g, 0, true);
        ok("a stream: running", until(g, 100, true, [&] { return g.state() == GrabState::Running; }));
        bool running = true;
        for (int64_t t = 600; t <= 6000; t += 600) {
            const uint64_t seen = reader.bytes;
            until(g, t, true, [&] { return reader.bytes > seen; }, -2);
            running = running && g.state() == GrabState::Running;
        }
        ok("frames decoded: running after 6 s", running && g.failures() == 0);
    }

    /* ---- SIGTERM ignored */
    setenv("FAKE_GRABBER_MODE", "ignore_term", 1);
    {
        ScreenGrab g(cfg);
        tick(g, 0, true);
        ok("ignoring SIGTERM: running", until(g, 100, true, [&] { return g.state() == GrabState::Running; }, 100));
        const pid_t pid = g.pid();
        tick(g, 1000, false);
        ok("not wanted: stopping (idle), SIGTERM", g.state() == GrabState::Idle && g.alive());
        sleep_ms(300);
        tick(g, 1999, false);
        ok("... still there 999 ms after SIGTERM", g.alive() && kill(pid, 0) == 0);
        tick(g, 2000, false);
        ok("... SIGKILL a second after: gone", until(g, 2000, false, [&] { return !g.alive(); }) && g.failures() == 0);
    }
    {
        ScreenGrab *g = new ScreenGrab(cfg);
        tick(*g, 0, true);
        until(*g, 100, true, [&] { return g->state() == GrabState::Running; }, 100);
        const pid_t pid = g->pid();
        const int64_t from = cld::now_ms();
        delete g;
        const int64_t took = cld::now_ms() - from;
        ok("the destructor: SIGTERM ignored, SIGKILL after about a second",
           pid > 0 && took >= 900 && took <= 1600 && kill(pid, 0) != 0 && errno == ESRCH);
    }

    /* ---- an exit, the pauses, the limits */
    setenv("FAKE_GRABBER_MODE", "exit", 1);
    setenv("FAKE_GRABBER_CODE", "3", 1);
    {
        ScreenGrab g(cfg);
        int64_t t = 0;
        tick(g, t, true);
        ok("an exit: exited", until(g, t, true, [&] { return g.state() == GrabState::Backoff; }) &&
                                  g.why() == MirrorWhy::Exited);
        ok("... its code and its last line", g.last_failure().find("exited with code 3") != std::string::npos &&
                                                 g.last_failure().find("fake: cannot open the screen") != std::string::npos);
        ok("... again in 2 s", g.retry_s(t) == 2);
        tick(g, t + 1999, true);
        ok("... not before", !g.alive() && g.state() == GrabState::Backoff);
        const unsigned next[] = {4, 8, 16};
        bool doubling = true;
        for (unsigned pause : next) {
            t += (pause / 2) * 1000;
            tick(g, t, true);
            doubling = doubling && g.alive();
            until(g, t, true, [&] { return g.state() == GrabState::Backoff && !g.alive(); });
            doubling = doubling && g.retry_s(t) == pause;
        }
        ok("pauses 2, 4, 8, 16 s", doubling && g.failures() == 4 && g.fails_in_row() == 4);
        t += 16000;
        tick(g, t, true);
        until(g, t, true, [&] { return g.state() != GrabState::Starting && !g.alive(); });
        ok("the 5th in a row: failed, too_many", g.state() == GrabState::Failed && g.why() == MirrorWhy::TooMany &&
                                                     g.retry_s(t) == 0);
        tick(g, t + ScreenGrab::kFailedMs - 1, true);
        ok("... not started for 10 minutes", !g.alive() && g.state() == GrabState::Failed);
        tick(g, t + ScreenGrab::kFailedMs, true);
        ok("... then started again", g.alive());
        until(g, t + ScreenGrab::kFailedMs, true, [&] { return !g.alive(); });
        ok("... from a pause of 2 s", g.retry_s(t + ScreenGrab::kFailedMs) == 2);

        /* reset by a command */
        int64_t u = t + ScreenGrab::kFailedMs;
        for (int i = 0; i < 6 && g.state() != GrabState::Failed; i++) {
            u += 60000;
            tick(g, u, true);
            until(g, u, true, [&] { return g.state() != GrabState::Starting && !g.alive(); });
        }
        ok("(failed again)", g.state() == GrabState::Failed);
        g.reset_failures();
        ok("reset: idle", g.state() == GrabState::Idle && g.why() == MirrorWhy::None);
        tick(g, u, true);
        ok("... started at once", g.alive() || g.starts() > 0);
        until(g, u, true, [&] { return !g.alive(); });
        ok("... from a pause of 2 s", g.retry_s(u) == 2);
    }
    {
        /* back to 2 s once a frame of this grabber's is decoded */
        ScreenGrab g(cfg);
        tick(g, 0, true);
        until(g, 0, true, [&] { return g.state() == GrabState::Backoff && !g.alive(); });
        tick(g, 2000, true);
        until(g, 2000, true, [&] { return g.state() == GrabState::Backoff && !g.alive(); });
        ok("(two failures: the next pause 4 s)", g.retry_s(2000) == 4 && g.fails_in_row() == 2);
        setenv("FAKE_GRABBER_MODE", "stream", 1);
        tick(g, 6000, true);
        ok("(running)", until(g, 6100, true, [&] { return g.state() == GrabState::Running; }, 5900));
        uint64_t seen = reader.bytes;
        until(g, 6600, true, [&] { return reader.bytes > seen; }, 5900);
        ok("a frame from before its first bytes (an earlier grabber's): the row kept",
           g.state() == GrabState::Running && g.fails_in_row() == 2);
        seen = reader.bytes;
        until(g, 7000, true, [&] { return reader.bytes > seen; }, 6900);
        ok("a frame of its own decoded: the failures in a row forgotten at once", g.state() == GrabState::Running &&
                                                                                    g.fails_in_row() == 0);
        for (int64_t t = 7600; t <= 17600; t += 2000) {   /* its frames go on */
            seen = reader.bytes;
            until(g, t, true, [&] { return reader.bytes > seen; }, -2);
        }
        ok("its share of a core over 10 s in the report and the detail",
           g.report(17600).find("% of a core over 1") != std::string::npos &&
               g.detail(17600).find(" %)") != std::string::npos && g.cpu().pid == g.pid() && g.cpu().pct >= 0);
        const pid_t pid = g.pid();
        kill(pid, SIGKILL);
        ok("killed from outside: exited", until(g, 17700, true, [&] { return g.state() == GrabState::Backoff; }, -2) &&
                                              g.why() == MirrorWhy::Exited);
        ok("... again in 2 s, not 8", g.retry_s(17700) == 2);
        ok("... the last line its own, not an earlier grabber's",
           g.last_failure().find("killed by signal 9") != std::string::npos &&
               g.last_failure().find("cannot open the screen") == std::string::npos);
    }
    setenv("FAKE_GRABBER_MODE", "exit", 1);
    {
        /* 30 s running with no frame decoded (a silent screen): the row
         * forgotten too */
        ScreenGrab g(cfg);
        tick(g, 0, true);
        until(g, 0, true, [&] { return g.state() == GrabState::Backoff && !g.alive(); });
        tick(g, 2000, true);
        until(g, 2000, true, [&] { return g.state() == GrabState::Backoff && !g.alive(); });
        setenv("FAKE_GRABBER_MODE", "once", 1);
        tick(g, 6000, true);
        ok("(once: running, two failures in a row)",
           until(g, 6100, true, [&] { return g.state() == GrabState::Running; }) && g.fails_in_row() == 2);
        tick(g, 6100 + 29000, true);
        ok("29 s running with no frame: the row kept", g.state() == GrabState::Running && g.fails_in_row() == 2);
        tick(g, 6100 + 30000, true);
        ok("30 s: forgotten", g.fails_in_row() == 0);
        g.stop(36100);
        until(g, 36200, false, [&] { return !g.alive(); });
    }
    {
        /* sessions that worked, under 30 s each, between failed starts:
         * never 5 in a row */
        setenv("FAKE_GRABBER_MODE", "stream", 1);
        ScreenGrab g(cfg);
        int64_t t = 0;
        bool never = true;
        for (int round = 0; round < 6; round++) {
            setenv("FAKE_GRABBER_MODE", "stream", 1);
            tick(g, t, true);
            until(g, t + 100, true, [&] { return g.state() == GrabState::Running; }, t);
            const uint64_t seen = reader.bytes;
            until(g, t + 1000, true, [&] { return reader.bytes > seen; }, t + 900);   /* a frame of its own */
            tick(g, t + 20000, false, t + 19900);   /* CarPlay left after 20 s */
            until(g, t + 20000, false, [&] { return !g.alive(); });
            setenv("FAKE_GRABBER_MODE", "silent", 1);   /* the next start sends nothing */
            t += 30000;
            tick(g, t, true);
            tick(g, t + 5000, true);
            until(g, t + 5000, true, [&] { return !g.alive(); });
            never = never && g.state() == GrabState::Backoff && g.why() == MirrorWhy::NoFrames && g.fails_in_row() == 1;
            t += 70000;
            tick(g, t, false);
        }
        ok("a failed start after each of 6 sessions that worked (20 s each): one in a row each time, never failed",
           never && g.failures() == 6 && g.state() != GrabState::Failed);
        setenv("FAKE_GRABBER_MODE", "stream", 1);
    }
    {
        /* restart(): planned from Running, not while starting */
        ScreenGrab g(cfg);
        tick(g, 0, true);
        g.restart(0);
        ok("restart() while starting: not planned", g.state() == GrabState::Starting && g.planned_restarts() == 0);
        ok("... started again", until(g, 50, true, [&] { return g.state() == GrabState::Running; }, -2) && g.starts() == 2);
        const pid_t first = g.pid();
        g.restart(100);
        bool running = true;
        ok("restart() while running: planned, a new grabber, running throughout",
           until(g, 200, true, [&] {
               running = running && g.state() == GrabState::Running;
               return g.alive() && g.pid() != first && g.planned_restarts() == 1;
           }, -2) && running && g.failures() == 0 && g.starts() == 3);
    }
    setenv("FAKE_GRABBER_MODE", "once", 1);
    {
        /* 30 starts in 10 minutes, each running and stopped */
        ScreenGrab g(cfg);
        bool each = true;
        int64_t t = 0;
        for (int i = 0; i < 30; i++, t += 10000) {
            tick(g, t, true);
            each = each && until(g, t + 100, true, [&] { return g.state() == GrabState::Running; }, t + 100);
            tick(g, t + 200, false);
            each = each && until(g, t + 200, false, [&] { return !g.alive(); });
        }
        ok("30 starts, each running and stopped", each && g.starts() == 30 && g.failures() == 0);
        tick(g, t, true);
        ok("the 31st within 10 minutes: failed, too_many, not started", !g.alive() && g.state() == GrabState::Failed &&
                                                                          g.why() == MirrorWhy::TooMany && g.starts() == 30);
        g.reset_failures();
        tick(g, t, true);
        ok("reset: started", g.alive() && g.starts() == 31);
        g.stop(t);
        ok("stop(): stopping at once", g.state() == GrabState::Idle);
        until(g, t + 100, false, [&] { return !g.alive(); });
        ScreenGrab h(cfg);
        int64_t s = 0;
        for (int i = 0; i < 30; i++, s += 30000) {   /* 30 starts over 15 minutes */
            tick(h, s, true);
            until(h, s + 100, true, [&] { return h.state() == GrabState::Running; }, s + 100);
            tick(h, s + 200, false);
            until(h, s + 200, false, [&] { return !h.alive(); });
        }
        tick(h, s, true);
        ok("30 starts over 15 minutes: started", h.alive() && h.state() == GrabState::Starting);
    }

    int st = 0;
    ok("only its own children waited for: the test's own child left to the test",
       waitpid(other, &st, 0) == other && WIFEXITED(st) && WEXITSTATUS(st) == 7);
    std::printf("the slowest tick: %lld ms\n", (long long)slowest_tick_ms);
    ok("no tick blocks (each under 250 ms)", slowest_tick_ms < 250);

    close(reader.fd);
    const std::string cleanup = "rm -rf '" + dir + "'";
    if (std::system(cleanup.c_str()) != 0)
        std::printf("could not remove %s\n", dir.c_str());
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
