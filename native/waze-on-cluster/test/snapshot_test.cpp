// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-15, DrStranger: taken during the copy of the centre screen (the copy's grabber held, waited for, given
// back), the copy's crop in its words. 2026-12-16, DrStranger: the free map's part of Google's 3D view in them.
/* Linux test (make test-x86) of the snapshot of the centre screen
 * (snapshot.h), with the stand-in test/data/fake_grabber.sh for
 * winston-grabber (FAKE_SNAPSHOT_*: --num-frames=1 among its arguments), in
 * a process that blocks SIGINT and SIGTERM and ignores SIGPIPE as the render
 * does, under umask 077 (the grabber's file 0600). The clock it ticks with
 * is its own; the processes are real.
 * - none at first: the status fields and the probe line say so;
 * - without a reading of CarPlay's main-screen connection: taken 10 s after
 *   the command, not before; argv exactly as the grabber wants it; its
 *   environment with XDG_RUNTIME_DIR (the given folder) and
 *   WAYLAND_DISPLAY=wayland-0, not the render's own; an empty signal mask,
 *   SIGPIPE, SIGINT and SIGTERM not ignored, oom_score_adj 1000, a process
 *   group of its own;
 * - its JPEG (test/data/snapshot_64x32.jpg) put in place as screen.jpg,
 *   byte for byte, mode 0640 (the render's own: Save logs has patchd read
 *   it; an earlier one of 0600 replaced), the temporary file gone; ok with
 *   "64x32 JPEG, 798 B, <s> s, HH:MM:SS"; zero padding after its EOI cut
 *   (Save logs wants the EOI last), the size said without it; a JPEG over
 *   what Save logs takes (max_bytes, by default logs_extra.js SCREEN_MAX,
 *   2 MB): failed, too big for Save logs, the earlier one kept;
 * - with the reading: waiting while CarPlay is not on the screen (the
 *   seconds left counted down), taken once it has been connected for 2 s,
 *   not before; connected long before the command: taken at once; a
 *   connection under 2 s that ends: waiting on; none in 120 s: failed, no
 *   grabber; asked again while waiting: the wait starts again;
 * - during the copy: asked while the copy's grabber runs, taken all the
 *   same: due, the copy's grabber held (holds_copy) and none of its own
 *   started until the copy's is gone, then taking (the copy's still held),
 *   the hold over once done; asked meanwhile: refused, the state as it is;
 *   what the copy showed after the picture's words ("; copy route ...");
 *   the copy's grabber still there 4 s on: busy, the hold over; CarPlay
 *   leaving while held: the hold over, waiting on, held again once due;
 * - busy: asked while one is being taken: refused, taking on;
 * - not done in 5 s: SIGKILL to its group (its child too), failed
 *   (timeout); killed from outside: failed (signal 9);
 * - exit 1 or 3: failed with the code and its first stderr line (libdrm's
 *   dropped), the half-written file removed, the earlier screen.jpg kept; a
 *   line of 300 characters: the detail at most 160 bytes; its only line
 *   without a newline at the end: still its words;
 * - not a JPEG (cut short, a PNG): failed (not a JPEG), the file removed,
 *   the earlier one kept; nothing written: failed (no picture written), an
 *   old temporary JPEG not taken for it;
 * - no grabber, not executable, no access to wayland-0, no wayland-0, no
 *   folder: failed, none started;
 * - the destructor: the grabber and its group gone within half a second,
 *   the temporary file removed;
 * - only its own child waited for: another child of the test's is left;
 * - no tick blocks. */
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "control.h"
#include "log.h"
#include "snapshot.h"

using namespace woc;

static int failures;
static int64_t slowest_tick_ms;

static void ok(const std::string &name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name.c_str());
    std::fflush(stdout);
    if (!cond) failures++;
}

static std::string slurp(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static void sleep_ms(int ms)
{
    poll(nullptr, 0, ms);
}

static SnapshotScreen screen(bool read, bool carplay = false, int64_t since = -1)
{
    SnapshotScreen s;
    s.read = read;
    s.carplay = carplay;
    s.since_ms = since;
    return s;
}

static const SnapshotScreen kBlind = screen(false);

static void tick(Snapshot &s, int64_t t, const SnapshotScreen &sc, bool copy = false)
{
    const int64_t from = cld::now_ms();
    s.tick(t, sc, copy);
    const int64_t took = cld::now_ms() - from;
    if (took > slowest_tick_ms)
        slowest_tick_ms = took;
}

/* Ticks at t until done(), for at most ms of real time; whether it came. */
static bool until(Snapshot &s, int64_t t, const SnapshotScreen &sc, const std::function<bool()> &done, int ms = 5000,
                  bool copy = false)
{
    const int64_t end = cld::now_ms() + ms;
    for (;;) {
        tick(s, t, sc, copy);
        if (done())
            return true;
        if (cld::now_ms() >= end)
            return false;
        sleep_ms(10);
    }
}

static bool ended(Snapshot &s, int64_t t, const SnapshotScreen &sc = kBlind)
{
    return until(s, t, sc, [&] { return !s.busy(); });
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

static void write_file(const std::string &path, const std::string &content, mode_t mode)
{
    std::ofstream(path, std::ios::binary) << content;
    chmod(path.c_str(), mode);
}

static bool exists(const std::string &path)
{
    struct stat st;
    return lstat(path.c_str(), &st) == 0;
}

static unsigned mode_of(const std::string &path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0 ? (unsigned)(st.st_mode & 07777) : 0u;
}

/* Processes of process group pgid that are not zombies (an orphan of it may
 * wait to be reaped by init). */
static int group_alive(pid_t pgid)
{
    int n = 0;
    DIR *d = opendir("/proc");
    if (!d)
        return -1;
    while (struct dirent *e = readdir(d)) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9')
            continue;
        const std::string stat = slurp(std::string("/proc/") + e->d_name + "/stat");
        const size_t close = stat.rfind(')');
        char state = 0;
        int ppid = 0, pgrp = 0;
        if (close != std::string::npos && std::sscanf(stat.c_str() + close + 1, " %c %d %d", &state, &ppid, &pgrp) == 3 &&
            pgrp == pgid && state != 'Z')
            n++;
    }
    closedir(d);
    return n;
}

static std::map<std::string, std::string> fields(const Snapshot &s, int64_t t)
{
    std::map<std::string, std::string> m;
    parse_flat_json("{" + s.status_fields(t).substr(1) + "}", &m);
    return m;
}

/* "64x32 JPEG, 798 B, 0.0 s, 18:42:05" */
static bool ok_detail(const std::string &d, const std::string &size)
{
    const std::string head = "64x32 JPEG, " + size + ", ";
    if (d.compare(0, head.size(), head) != 0)
        return false;
    double secs = -1;
    int hh = -1, mm = -1, ss = -1;
    char tail = 0;
    return std::sscanf(d.c_str() + head.size(), "%lf s, %2d:%2d:%2d%c", &secs, &hh, &mm, &ss, &tail) == 4 && secs >= 0 &&
           hh >= 0 && hh < 24 && mm >= 0 && mm < 60 && ss >= 0 && ss < 61 && d.size() == head.size() + 15;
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
    umask(077);

    /* a child of the test's own, which the snapshot's reaping must leave alone */
    const pid_t other = fork();
    if (other == 0)
        _exit(7);

    char tmpl[] = "/tmp/woc-snapshot-XXXXXX";
    if (!mkdtemp(tmpl)) {
        std::perror("mkdtemp");
        return 1;
    }
    const std::string dir = tmpl, script = dir + "/winston-grabber", wayland = dir + "/wayland", run = dir + "/run",
                      record = dir + "/record", jpeg = dir + "/good.jpg", cut = dir + "/cut.jpg", png = dir + "/png.jpg";
    write_file(script, slurp("test/data/fake_grabber.sh"), 0755);
    const std::string good = slurp("test/data/snapshot_64x32.jpg");
    if (slurp(script).empty() || good.size() != 798) {
        std::printf("FAIL test/data/fake_grabber.sh or snapshot_64x32.jpg not found (run from native/waze-on-cluster)\n");
        return 1;
    }
    write_file(jpeg, good, 0644);
    write_file(cut, good.substr(0, good.size() - 10), 0644);
    write_file(png, std::string("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16), 0644);
    mkdir(wayland.c_str(), 0755);
    mkdir(run.c_str(), 0755);
    std::ofstream(wayland + "/wayland-0") << "";

    setenv("XDG_RUNTIME_DIR", "/run/user/the-render-s-own", 1);
    setenv("WAYLAND_DISPLAY", "wayland-9", 1);
    setenv("FAKE_GRABBER_RECORD", record.c_str(), 1);
    setenv("FAKE_GRABBER_MODE", "stream", 1);   /* the copy's: never this test's */
    setenv("FAKE_SNAPSHOT_MODE", "jpeg", 1);
    setenv("FAKE_SNAPSHOT_DATA", jpeg.c_str(), 1);

    SnapshotConfig cfg;
    cfg.grabber = script;
    cfg.wayland_dir = wayland;
    cfg.dir = run;
    const std::string file = run + "/screen.jpg", tmp = run + "/screen.tmp.jpg";

    /* ---- none; blind: 10 s, the child as the render runs it, the file */
    setenv("FAKE_SNAPSHOT_DELAY", "1", 1);   /* there long enough to be looked at */
    {
        Snapshot s(cfg);
        std::map<std::string, std::string> f = fields(s, 0);
        ok("none at first: the status fields", s.status_fields(0) == ",\"snapshot\":\"none\",\"snapshot_detail\":\"\"" &&
                                                   f["snapshot"] == "none" && f.count("snapshot_detail") == 1);
        ok("none at first: the probe line", s.probe_line(0).compare(0, 30, "snapshot: none; asked 0, taken") == 0 &&
                                                s.probe_line(0).find("the last good: none") != std::string::npos);
        write_file(file, "an earlier one", 0600);
        tick(s, 0, kBlind);
        ok("asked, no reading of the connection: waiting 10 s", s.request(1000) &&
                                                                    s.state() == Snapshot::State::Waiting && s.busy() &&
                                                                    !s.taking());
        ok("... the detail: " + s.detail(1000),
           s.detail(1000) == "waiting 10 s: CarPlay's main-screen connection is not read here (10 s left)" &&
               fields(s, 3500)["snapshot_detail"].find("(8 s left)") != std::string::npos &&
               fields(s, 3500)["snapshot"] == "waiting");
        tick(s, 10999, kBlind);
        ok("... not before 10 s", s.state() == Snapshot::State::Waiting && s.pid() < 0);
        tick(s, 11000, kBlind);
        const pid_t pid = s.pid();
        ok("10 s: taking, a pid", s.state() == Snapshot::State::Taking && pid > 0 && s.taking() && s.busy());
        ok("... the detail: " + s.detail(11400), s.detail(11400) == "taking: grabber pid " + std::to_string(pid) + ", 0.4 s");
        ok("its record written", until(s, 11000, kBlind, [&] { return slurp(record).find("END\n") != std::string::npos; }));
        const std::vector<std::string> args = record_lines(record, "ARG ");
        const std::vector<std::string> want = {"--screen=center", "--num-frames=1", "--pipeline=jpeg_msdk(num_frames=1),file",
                                               tmp};
        ok("argv exactly", args == want && s.args() == want);
        const std::vector<std::string> env = record_lines(record, "ENV ");
        const std::set<std::string> envs(env.begin(), env.end());
        ok("env: XDG_RUNTIME_DIR the given folder, WAYLAND_DISPLAY=wayland-0, not the render's own",
           envs.count("XDG_RUNTIME_DIR=" + wayland) && envs.count("WAYLAND_DISPLAY=wayland-0") &&
               !envs.count("XDG_RUNTIME_DIR=/run/user/the-render-s-own") && !envs.count("WAYLAND_DISPLAY=wayland-9"));
        ok("its signal mask empty", mask(record, "SigBlk:") == 0);
        const unsigned long long bits = (1ull << (SIGPIPE - 1)) | (1ull << (SIGINT - 1)) | (1ull << (SIGTERM - 1));
        ok("SIGPIPE, SIGINT, SIGTERM not ignored", (mask(record, "SigIgn:") & bits) == 0);
        const std::string oom = slurp("/proc/" + std::to_string(pid) + "/oom_score_adj");
        ok("oom_score_adj 1000", s.taking() && oom == "1000\n");
        ok("a process group of its own", s.taking() && getpgid(pid) == pid && getpgid(pid) != getpgrp());
        ok("ok", ended(s, 11000) && s.state() == Snapshot::State::Ok && !s.busy() && s.pid() < 0);
        ok("... the detail: " + s.detail(12000), ok_detail(s.detail(12000), "798 B") &&
                                                    fields(s, 12000)["snapshot_detail"] == s.detail(12000) &&
                                                    fields(s, 12000)["snapshot"] == "ok");
        ok("screen.jpg: the JPEG byte for byte, mode 0640 (the earlier 0600 one replaced), no temporary file",
           slurp(file) == good && mode_of(file) == 0640 && !exists(tmp));
        const std::string probe = s.probe_line(12000);
        ok("the probe line: " + probe.substr(0, probe.size() - 1),
           probe.compare(0, 26, "snapshot: ok: 64x32 JPEG, ") == 0 &&
               probe.find("asked 1, taken 1, failed 0, refused 0") != std::string::npos &&
               probe.find("the last good: 64x32 JPEG") != std::string::npos &&
               probe.find("; command: " + script + " --screen=center --num-frames=1 --pipeline=jpeg_msdk(num_frames=1),file " +
                          tmp + "\n") != std::string::npos &&
               std::count(probe.begin(), probe.end(), '\n') == 1);
    }

    unsetenv("FAKE_SNAPSHOT_DELAY");

    /* ---- with the reading: CarPlay on the centre screen for 2 s */
    {
        Snapshot s(cfg);
        const SnapshotScreen off = screen(true, false, 0);
        tick(s, 0, off);
        s.request(0);
        ok("CarPlay not on the screen: waiting: " + s.detail(0),
           s.state() == Snapshot::State::Waiting && s.detail(0) == "waiting for CarPlay on the centre screen (120 s left)");
        tick(s, 37000, off);
        ok("... 37 s on: 83 s left", s.detail(37000) == "waiting for CarPlay on the centre screen (83 s left)");
        const SnapshotScreen on = screen(true, true, 50000);
        tick(s, 50000, on);
        tick(s, 51999, on);
        ok("connected for 1999 ms: waiting: " + s.detail(51999),
           s.state() == Snapshot::State::Waiting && s.pid() < 0 &&
               s.detail(51999) == "CarPlay on the centre screen: taken after 2 s of it (69 s left)");
        tick(s, 52000, on);
        ok("connected for 2 s: taking", s.state() == Snapshot::State::Taking && s.pid() > 0);
        ok("... ok", ended(s, 52000, on) && s.state() == Snapshot::State::Ok && slurp(file) == good);

        /* connected long before it was asked */
        const SnapshotScreen long_on = screen(true, true, 1000);
        tick(s, 300000, long_on);
        s.request(300000);
        tick(s, 300000, long_on);
        ok("connected long before: taken at the first tick", s.state() == Snapshot::State::Taking);
        ok("... ok", ended(s, 300000, long_on) && s.state() == Snapshot::State::Ok && s.taken() == 2);

        /* a connection under 2 s that ends, then one that lasts */
        s.request(400000);
        tick(s, 400000, screen(true, true, 400000));
        tick(s, 401500, screen(true, true, 400000));
        tick(s, 401600, screen(true, false, 401600));
        tick(s, 403000, screen(true, false, 401600));
        ok("connected 1.5 s, then gone: waiting on", s.state() == Snapshot::State::Waiting && s.pid() < 0);
        tick(s, 410000, screen(true, true, 410000));
        tick(s, 411999, screen(true, true, 410000));
        ok("... back: not before 2 s of it", s.state() == Snapshot::State::Waiting);
        tick(s, 412000, screen(true, true, 410000));
        ok("... 2 s: taking", s.state() == Snapshot::State::Taking);
        ended(s, 412000, screen(true, true, 410000));

        /* none in 120 s */
        s.request(500000);
        tick(s, 619999, off);
        ok("119999 ms without CarPlay: waiting", s.state() == Snapshot::State::Waiting);
        tick(s, 620000, off);
        ok("120 s without CarPlay: failed, no grabber started: " + s.detail(620000),
           s.state() == Snapshot::State::Failed && s.pid() < 0 &&
               s.detail(620000) == "no CarPlay on the centre screen in 120 s" && s.failures() == 1);
        ok("... the earlier screen.jpg kept", slurp(file) == good && mode_of(file) == 0640);

        /* asked again while waiting */
        s.request(700000);
        tick(s, 790000, off);
        ok("asked again 100 s into the wait", s.request(800000) && s.state() == Snapshot::State::Waiting);
        tick(s, 830000, off);
        ok("... the wait starts again: 90 s left at 30 s: " + s.detail(830000),
           s.detail(830000) == "waiting for CarPlay on the centre screen (90 s left)");
        tick(s, 919999, off);
        ok("... not failed at 120 s from the first", s.state() == Snapshot::State::Waiting);
        tick(s, 920000, off);
        ok("... failed at 120 s from the second", s.state() == Snapshot::State::Failed);
    }

    /* ---- during the copy: its grabber held */
    setenv("FAKE_SNAPSHOT_DELAY", "1", 1);
    {
        Snapshot s(cfg);
        SnapshotScreen copy = kBlind;
        copy.copy = "route 822,284,968,412";
        tick(s, 0, copy, true);
        ok("the copy's grabber there when asked: taken all the same, waiting",
           s.request(0) && s.state() == Snapshot::State::Waiting && !s.holds_copy() && s.refused() == 0);
        tick(s, 9999, copy, true);
        ok("... the copy's grabber not held before it is due", !s.holds_copy() && s.pid() < 0);
        tick(s, 10000, copy, true);
        ok("due with the copy's grabber there: it is held, none of its own started: " + s.detail(10500),
           s.state() == Snapshot::State::Waiting && s.holds_copy() && !s.taking() && s.pid() < 0 && s.busy() &&
               s.detail(10500) == "the centre-screen copy's grabber stops for it (0.5 s)" &&
               fields(s, 10500)["snapshot"] == "waiting");
        tick(s, 10800, copy, true);
        ok("... still there 0.8 s on: held, waiting", s.holds_copy() && s.pid() < 0 && s.state() == Snapshot::State::Waiting);
        ok("asked again meanwhile: refused, the state as it is",
           !s.request(10900) && s.state() == Snapshot::State::Waiting && s.holds_copy() && s.refused() == 1);
        tick(s, 11200, copy, false);
        const pid_t pid = s.pid();
        ok("the copy's grabber gone: its own started, the copy's still held",
           s.state() == Snapshot::State::Taking && pid > 0 && s.taking() && s.holds_copy());
        ok("asked while one is being taken: refused, taking on",
           !s.request(11300) && s.state() == Snapshot::State::Taking && s.pid() == pid && s.refused() == 2);
        ok("... ok, the hold over", ended(s, 11400, copy) && s.state() == Snapshot::State::Ok && !s.holds_copy() &&
                                         slurp(file) == good);
        const std::string d = s.detail(20000);
        const std::string tail = "; copy route 822,284,968,412";
        ok("... the words: the picture's, then what the copy showed: " + d,
           d.size() > tail.size() && d.compare(d.size() - tail.size(), tail.size(), tail) == 0 &&
               ok_detail(d.substr(0, d.size() - tail.size()), "798 B") && fields(s, 20000)["snapshot_detail"] == d);

        /* the copy's grabber does not go */
        s.request(30000);
        tick(s, 40000, copy, true);
        ok("(held again)", s.holds_copy() && s.state() == Snapshot::State::Waiting);
        tick(s, 43999, copy, true);
        ok("the copy's grabber still there 3999 ms on: held, waiting", s.holds_copy() && s.state() == Snapshot::State::Waiting);
        tick(s, 44000, copy, true);
        ok("... 4 s on: busy, the hold over, none started: " + s.detail(44000),
           s.state() == Snapshot::State::Busy && !s.holds_copy() && s.pid() < 0 &&
               s.detail(44000) == "the centre-screen copy's grabber did not stop in 4 s" && fields(s, 44000)["snapshot"] == "busy");

        /* CarPlay leaves while the copy's grabber is held */
        SnapshotScreen on = screen(true, true, 50000), off = screen(true, false, 53000);
        on.copy = off.copy = "free 396,176,1280,544";
        tick(s, 50000, on, true);
        s.request(50000);
        tick(s, 52000, on, true);
        ok("(due with CarPlay 2 s on the screen: held)", s.holds_copy());
        tick(s, 53000, off, true);
        ok("CarPlay leaves while held: the hold over, waiting on", !s.holds_copy() && s.state() == Snapshot::State::Waiting);
        on.since_ms = 60000;
        tick(s, 60000, on, true);
        tick(s, 61999, on, true);
        ok("... back: not held before 2 s of it", !s.holds_copy());
        tick(s, 62000, on, true);
        ok("... 2 s: held again", s.holds_copy() && s.pid() < 0);
        tick(s, 62300, on, false);
        ok("... the copy's grabber gone: taking", s.state() == Snapshot::State::Taking);
        ok("... ok, the free map's crop in the words", ended(s, 62400, on) && s.state() == Snapshot::State::Ok &&
                                                            s.detail(70000).find("; copy free 396,176,1280,544") != std::string::npos);
    }
    {
        Snapshot s(cfg);
        s.request(0);
        tick(s, 10000, kBlind);
        ok("without the copy (no grabber of its, nothing it shows): taking at once, nothing after the words",
           s.state() == Snapshot::State::Taking && s.holds_copy() && ended(s, 10000) && ok_detail(s.detail(12000), "798 B"));
    }
    unsetenv("FAKE_SNAPSHOT_DELAY");

    /* ---- the timeout; killed from outside */
    setenv("FAKE_SNAPSHOT_MODE", "silent", 1);
    const std::string pidfile = dir + "/sleep.pid";
    setenv("FAKE_SNAPSHOT_PIDFILE", pidfile.c_str(), 1);
    {
        Snapshot s(cfg);
        s.request(0);
        tick(s, 10000, kBlind);
        const pid_t pid = s.pid();
        /* the script's own child, sleeping */
        until(s, 10000, kBlind, [&] { return std::atoi(slurp(pidfile).c_str()) > 0; });
        const pid_t child = (pid_t)std::atoi(slurp(pidfile).c_str());
        tick(s, 14999, kBlind);
        ok("silent for 4999 ms: taking, its child in its group",
           s.state() == Snapshot::State::Taking && kill(pid, 0) == 0 && child > 0 && kill(child, 0) == 0 &&
               getpgid(child) == pid);
        tick(s, 15000, kBlind);
        ok("5 s: killed, failed (timeout): " + s.detail(15000),
           until(s, 15000, kBlind, [&] { return !s.busy(); }, 2000) && s.state() == Snapshot::State::Failed &&
               s.detail(15000) == "timeout after 5 s" && !exists(tmp));
        bool gone = false;
        for (int i = 0; i < 100 && !(gone = group_alive(pid) == 0); i++)
            sleep_ms(10);
        ok("... its group gone, its own child too", gone && (kill(child, 0) != 0 || group_alive(pid) == 0));
        ok("... the earlier screen.jpg kept", slurp(file) == good);

        s.request(20000);
        tick(s, 30000, kBlind);
        const pid_t again = s.pid();
        sleep_ms(200);
        kill(again, SIGKILL);
        ok("killed from outside: failed (signal 9): " + s.detail(30000),
           ended(s, 30000) && s.state() == Snapshot::State::Failed &&
               s.detail(30000) == "grabber killed by signal 9");
        signal_grabber_group(again, SIGKILL);   /* its sleeping child */
    }

    /* ---- the grabber's exit, its words */
    setenv("FAKE_SNAPSHOT_MODE", "exit", 1);
    {
        Snapshot s(cfg);
        s.request(0);
        tick(s, 10000, kBlind);
        ok("exit 1: failed with its first line, libdrm's dropped: " + s.detail(10000),
           ended(s, 10000) && s.state() == Snapshot::State::Failed &&
               s.detail(10000) == "grabber exit 1: fake: cannot grab the screen");
        ok("... its half-written file removed, the earlier screen.jpg kept", !exists(tmp) && slurp(file) == good);
        setenv("FAKE_SNAPSHOT_CODE", "3", 1);
        s.request(20000);
        tick(s, 30000, kBlind);
        ok("exit 3: " + s.detail(30000), ended(s, 30000) && s.detail(30000) == "grabber exit 3: fake: cannot grab the screen");
        unsetenv("FAKE_SNAPSHOT_CODE");
        setenv("FAKE_SNAPSHOT_MODE", "long", 1);
        s.request(40000);
        tick(s, 50000, kBlind);
        ended(s, 50000);
        const std::string d = s.detail(50000);
        ok("a line of 300 characters: the detail at most 160 bytes (" + std::to_string(d.size()) + ")",
           d.size() <= Snapshot::kDetailMax && d.compare(0, 26, "grabber exit 1: fake: 0000") == 0 &&
               fields(s, 50000)["snapshot_detail"] == d);
        setenv("FAKE_SNAPSHOT_MODE", "nonl", 1);
        s.request(60000);
        tick(s, 70000, kBlind);
        ok("its only line without a newline at the end: still its words: " + s.detail(70000),
           ended(s, 70000) && s.state() == Snapshot::State::Failed &&
               s.detail(70000) == "grabber exit 1: fake: cannot open the screen");
    }

    /* ---- not a JPEG; nothing written */
    setenv("FAKE_SNAPSHOT_MODE", "jpeg", 1);
    {
        Snapshot s(cfg);
        setenv("FAKE_SNAPSHOT_DATA", cut.c_str(), 1);
        s.request(0);
        tick(s, 10000, kBlind);
        ok("a JPEG cut short in its image data: failed, not a JPEG: " + s.detail(10000),
           ended(s, 10000) && s.state() == Snapshot::State::Failed && s.detail(10000) == "not a JPEG (no EOI at the end)");
        ok("... the file removed, the earlier screen.jpg kept", !exists(tmp) && slurp(file) == good && mode_of(file) == 0640);
        setenv("FAKE_SNAPSHOT_DATA", png.c_str(), 1);
        s.request(20000);
        tick(s, 30000, kBlind);
        ok("a PNG: not a JPEG: " + s.detail(30000), ended(s, 30000) && s.detail(30000) == "not a JPEG (no SOI at the start)");
        setenv("FAKE_SNAPSHOT_DATA", jpeg.c_str(), 1);
        setenv("FAKE_SNAPSHOT_MODE", "none", 1);
        write_file(tmp, good, 0644);   /* an old one of a grabber before */
        s.request(40000);
        tick(s, 50000, kBlind);
        ok("nothing written (an old temporary JPEG there before): failed: " + s.detail(50000),
           ended(s, 50000) && s.state() == Snapshot::State::Failed && s.detail(50000) == "no picture written" &&
               !exists(tmp) && slurp(file) == good);
        ok("... counted: asked 3, failed 3", s.asked() == 3 && s.failures() == 3 && s.taken() == 0);
    }
    setenv("FAKE_SNAPSHOT_MODE", "jpeg", 1);

    /* ---- zero padding after the EOI; bigger than Save logs takes */
    {
        const std::string padded = dir + "/padded.jpg";
        write_file(padded, good + std::string(16, '\0'), 0644);
        setenv("FAKE_SNAPSHOT_DATA", padded.c_str(), 1);
        Snapshot s(cfg);
        s.request(0);
        tick(s, 10000, kBlind);
        ok("zero padding after its EOI: ok, the size without it: " + s.detail(10000),
           ended(s, 10000) && s.state() == Snapshot::State::Ok && ok_detail(s.detail(10000), "798 B"));
        ok("... screen.jpg cut to its EOI, byte for byte the JPEG (Save logs wants the EOI last), mode 0640",
           slurp(file) == good && mode_of(file) == 0640 && !exists(tmp));
        setenv("FAKE_SNAPSHOT_DATA", jpeg.c_str(), 1);
        write_file(file, "an earlier one", 0640);
        SnapshotConfig c = cfg;
        c.max_bytes = 700;
        Snapshot b(c);
        b.request(0);
        tick(b, 10000, kBlind);
        ok("a JPEG over max_bytes: failed, too big for Save logs: " + b.detail(10000),
           ended(b, 10000) && b.state() == Snapshot::State::Failed &&
               b.detail(10000) == "too big for Save logs (798 B, at most 700 B)" && !exists(tmp) && slurp(file) == "an earlier one");
        write_file(file, good, 0640);
        const std::string logs = slurp("patch/logs_extra.js");
        ok("max_bytes by default what Save logs takes: 2 MB, logs_extra.js SCREEN_MAX",
           SnapshotConfig().max_bytes == 2u * 1024 * 1024 && logs.find("\nvar SCREEN_MAX = 2 * 1024 * 1024;\n") != std::string::npos);
        ok("screen.jpg's mode by default 0640", SnapshotConfig().mode == 0640);
    }

    /* ---- what is checked before a start */
    {
        SnapshotConfig c = cfg;
        c.grabber = dir + "/none";
        Snapshot s(c);
        s.request(0);
        tick(s, 10000, kBlind);
        ok("no grabber: failed, none started: " + s.detail(10000),
           s.state() == Snapshot::State::Failed && s.pid() < 0 &&
               s.detail(10000) == "no grabber (" + dir + "/none: No such file or directory)");
        write_file(dir + "/not-executable", slurp(script), 0644);
        c.grabber = dir + "/not-executable";
        Snapshot n(c);
        n.request(0);
        tick(n, 10000, kBlind);
        ok("not executable: no grabber", n.state() == Snapshot::State::Failed &&
                                             n.detail(10000).compare(0, 12, "no grabber (") == 0);
    }
    {
        chmod(wayland.c_str(), 0);
        if (access((wayland + "/wayland-0").c_str(), R_OK | W_OK) != 0 && errno == EACCES) {   /* not as root */
            Snapshot s(cfg);
            s.request(0);
            tick(s, 10000, kBlind);
            ok("no access to wayland-0: failed: " + s.detail(10000),
               s.state() == Snapshot::State::Failed && s.pid() < 0 &&
                   s.detail(10000).compare(0, 24, "no access to wayland-0 (") == 0);
        } else {
            std::printf("skip no access to wayland-0 (root)\n");
        }
        chmod(wayland.c_str(), 0755);
        SnapshotConfig c = cfg;
        c.wayland_dir = dir + "/no-wayland";
        Snapshot s(c);
        s.request(0);
        tick(s, 10000, kBlind);
        ok("no wayland-0: failed: " + s.detail(10000),
           s.state() == Snapshot::State::Failed && s.detail(10000).compare(0, 34, "no wayland-0: the screen is not up") == 0);
        c = cfg;
        c.dir.clear();
        Snapshot d(c);
        ok("no folder: failed at once", d.request(0) && d.state() == Snapshot::State::Failed &&
                                            d.detail(0) == "no folder for screen.jpg (fifo_path has none)");
    }

    /* ---- the destructor */
    setenv("FAKE_SNAPSHOT_MODE", "silent", 1);
    {
        Snapshot *s = new Snapshot(cfg);
        s->request(0);
        tick(*s, 10000, kBlind);
        const pid_t pid = s->pid();
        sleep_ms(300);
        write_file(tmp, "half", 0644);
        const int64_t from = cld::now_ms();
        delete s;
        const int64_t took = cld::now_ms() - from;
        bool gone = false;
        for (int i = 0; i < 100 && !(gone = group_alive(pid) == 0); i++)
            sleep_ms(10);
        ok("the destructor: the grabber killed and reaped within half a second (" + std::to_string(took) +
               " ms), its group gone, the temporary file removed",
           pid > 0 && took < 600 && kill(pid, 0) != 0 && errno == ESRCH && gone && !exists(tmp));
    }

    int st = 0;
    ok("only its own children waited for: the test's own child left to the test",
       waitpid(other, &st, 0) == other && WIFEXITED(st) && WEXITSTATUS(st) == 7);
    std::printf("the slowest tick: %lld ms\n", (long long)slowest_tick_ms);
    ok("no tick blocks (each under 250 ms)", slowest_tick_ms < 250);

    const std::string cleanup = "rm -rf '" + dir + "'";
    if (std::system(cleanup.c_str()) != 0)
        std::printf("could not remove %s\n", dir.c_str());
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
