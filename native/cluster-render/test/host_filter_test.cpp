/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* Host test for when hosts' pictures are enlarged smoothly (host_filter.h;
 * through the whole service: service_test):
 * - the display service away and back sooner than an ignition cycle with a
 *   smooth picture on the display, or less than ten seconds after one: off
 *   until the next start, counted; with none, or longer before: neither; an
 *   ignition cycle, by the loop's clock or through a sleep: as before;
 * - a sleep in which the display had the picture: nothing of it counts
 *   until it is mapped again or a minute has passed;
 * - at two losses off from the start; another version or firmware forgets
 *   them, a firmware not known does not; a missing, unreadable, malformed or
 *   longer file: on;
 * - a scene removed: off until the next ignition cycle, not counted, and
 *   the loss it was the first sign of counted;
 * - refused, or host_filter 0: off, not counted;
 * - a run that ends while the display is away: its loss is in the file from
 *   the start, synced, and the next run is off; taken back, to the letter,
 *   once the display has been away as long as an ignition cycle;
 * - a directory a loss could not be written to (none, read-only, full): off
 *   from the start;
 * - the file written whole or not at all, never more often than counted, a
 *   read-only or full file system without a word. */
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "../src/ceiling_memory.h"
#include "../src/host_filter.h"

using namespace crs;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

static std::string file;

static std::string slurp()
{
    std::ifstream in(file);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
static void put(const std::string &text) { std::ofstream(file) << text; }
static bool there() { return access(file.c_str(), F_OK) == 0; }

static HostFilterSettings settings()
{
    HostFilterSettings s;
    s.path = file;
    s.firmware = "fw 1";
    s.version = "0.9.9";
    return s;
}

/* A run of the service on the loop's clock and the one that goes on in a
 * sleep, a pass every 250 ms. */
struct Run {
    HostFilter f;
    int64_t now = 100000, boot = 900000, mapped = 100000;
    bool smooth = false;   /* a smooth picture on target 1 */
    explicit Run(const HostFilterSettings &s = settings()) : f(s) { pass(0); }
    void pass(int64_t ms)
    {
        now += ms;
        boot += ms;
        f.pass(now, boot);
        if (smooth)
            f.drawn(1, mapped);
    }
    void run(int64_t ms)
    {
        for (int64_t t = 0; t < ms; t += 250)
            pass(250);
    }
    void sleep(int64_t ms) { boot += ms; }
    /* The display service gone for ms. */
    void loss(int64_t ms)
    {
        pass(0);
        f.gone();
        smooth = false;
        run(ms);
        f.back();
    }
    bool off() const { return !f.on() && !f.offered(); }
};

static int opens, closes, writes, fail_errno;
static bool short_write;

int main()
{
    char tmp[] = "/tmp/host-filter-XXXXXX";
    if (!mkdtemp(tmp))
        return 1;
    file = std::string(tmp) + "/host-filter";

    {
        Run r;
        ok("on at first, and said so; nothing written", r.f.on() && r.f.offered() && !there() &&
                                                            r.f.status_text() == "host filter: on\n");
        r.run(1000);
        r.loss(9000);
        ok("the display service away and back with no smooth picture: still on, nothing counted", r.f.on() && !there());
        r.smooth = true;
        r.run(1000);
        r.f.gone();
        ok("with one: not drawn while it is away, but a host may ask; in the file already, and that it has not ended",
           !r.f.on() && r.f.offered() && slurp() == "losses 1\naway 1\nfirmware fw 1\nversion 0.9.9\n");
        r.f.gone();
        r.smooth = false;
        r.run(23000);
        r.f.back();
        ok("back after 23 s: off, counted, and why", r.off() && slurp() == "losses 1\nfirmware fw 1\nversion 0.9.9\n" &&
               r.f.status_text() == "host filter: off (the display went away for 23 s with it on)\n");
        r.f.back();
        r.smooth = true;
        r.run(60000);
        r.loss(300000);
        ok("an ignition cycle later: still off until the service starts again, nothing more counted",
           r.off() && slurp() == "losses 1\nfirmware fw 1\nversion 0.9.9\n");
    }
    {
        Run r;
        ok("the next run: on", r.f.on());
        r.smooth = true;
        r.run(1000);
        r.loss(121000);
        ok("an ignition cycle: on again, not counted", r.f.on() && slurp().find("losses 1\n") == 0);
        r.smooth = true;
        r.mapped = r.now;
        r.run(1000);
        r.pass(0);
        r.f.gone();
        r.smooth = false;
        r.run(5000);
        r.sleep(3600000);
        r.pass(250);
        r.f.back();
        ok("away through a sleep: likewise", r.f.on() && slurp().find("losses 1\n") == 0);
        r.smooth = true;
        r.mapped = r.now;
        r.run(1000);
        r.smooth = false;
        r.run(10250);
        r.loss(9000);
        ok("the last smooth picture gone more than 10 s before: not counted", r.f.on() && slurp().find("losses 1\n") == 0);
        r.smooth = true;
        r.run(1000);
        r.smooth = false;
        r.run(9000);
        r.loss(9000);
        ok("less than that (the KOMBI goes silent before Dcsm2 does): counted", r.off() && slurp().find("losses 2\n") == 0);
    }
    {
        Run r;
        ok("the run after two losses: off from the start, the file named",
           r.off() && r.f.status_text() == "host filter: off (the display went away 2 times with it on, counted in " + file + ")\n");
        r.smooth = true;
        r.run(1000);
        r.loss(300000);
        ok("an ignition cycle does not change that", r.off() && slurp().find("losses 2\n") == 0);
        HostFilterSettings s = settings();
        s.version = "0.9.10";
        ok("another version: on, the count forgotten", Run(s).f.on() && !there());
        put("losses 2\nfirmware fw 1\nversion 0.9.9\n");
        s = settings();
        s.firmware = "fw 2";
        ok("another firmware: likewise", Run(s).f.on() && !there());
        put("losses 2\nfirmware fw 1\nversion 0.9.9\n");
        s.firmware.clear();
        ok("a firmware that cannot be read: not compared", Run(s).off() && there());
        put("losses 2\nversion 0.9.9\nnew 7\n");
        ok("none in the file: neither, and a line not known is skipped", Run().off());
    }
    for (const char *text : {"", "losses", "losses \n", "losses x\n", "losses -1\n", "losses 2x\n", "\n\n", "firmware fw 1\n"}) {
        put(text);
        if (!Run().f.on())
            ok("a malformed file: on", false);
    }
    put(std::string(100000, 'x'));
    ok("a malformed or a long file: on", Run().f.on());
    put("losses 99999999999999999999\nfirmware fw 1\nversion 0.9.9\n");
    ok("a count past any number: off", Run().off());
    unlink(file.c_str());
    mkdir(file.c_str(), 0755);
    ok("one that cannot be read: on", Run().f.on());
    rmdir(file.c_str());
    {
        HostFilterRecord r;
        ok("read as written", parse_host_filter("losses 1\nfirmware a b\nversion 1.2\n", &r) && r.losses == 1 &&
                                  r.firmware == "a b" && r.version == "1.2" &&
                                  format_host_filter(r) == "losses 1\nfirmware a b\nversion 1.2\n");
    }

    {
        /* The head unit slept with the picture on: the KOMBI has slept too,
         * and Dcsm2 is found gone some time after the wake. */
        Run r;
        r.smooth = true;
        r.run(30000);
        r.sleep(8 * 3600000);
        r.run(20000);
        r.loss(9000);
        ok("the display service gone after a sleep, the picture on from before it: not counted", r.f.on() && !there());
        r.smooth = true;
        r.mapped = r.now;
        r.run(3000);
        r.loss(9000);
        ok("mapped again since: counted", r.off() && there());
        unlink(file.c_str());
        Run l;
        l.smooth = true;
        l.run(1000);
        l.sleep(3000);
        l.run(61000);
        l.loss(9000);
        ok("or on for a minute after it: counted", l.off() && there());
        unlink(file.c_str());
        Run n;
        n.smooth = true;
        n.boot = -1;
        n.f.pass(n.now, -1);
        for (int i = 0; i < 10; i++)
            n.f.pass(n.now += 250, -1), n.f.drawn(1, n.mapped);
        n.f.gone();
        n.f.pass(n.now += 9000, -1);
        n.f.back();
        ok("no clock that goes on in a sleep: by the loop's", n.off() && there());
        unlink(file.c_str());
    }
    {
        Run r;
        r.smooth = true;
        r.run(1000);
        r.f.removed(0, "map");
        ok("another target's scene removed: still on", r.f.on());
        r.f.removed(1, "panel");
        ok("the one with the picture: off, said so, not counted; a host may still ask",
           !r.f.on() && r.f.offered() && !there() &&
               r.f.status_text() == "host filter: off (the display removed panel with it on)\n");
        r.smooth = false;
        r.run(60000);
        ok("and stays so", !r.f.on());
        r.loss(9000);
        ok("the display service away long after, briefly: not counted, still off", !r.f.on() && r.f.offered() && !there());
        r.loss(130000);
        ok("until an ignition cycle", r.f.on());
        r.smooth = true;
        r.run(1000);
        r.f.removed(1, "panel");
        r.smooth = false;
        r.run(1000);
        r.sleep(3600000);
        r.run(1000);
        ok("or a sleep as long", r.f.on() && !there());
        r.smooth = true;
        r.mapped = r.now;
        r.run(1000);
        r.f.removed(1, "panel");
        r.smooth = false;
        r.run(3000);
        r.loss(9000);
        ok("the display service away soon after a removal: the loss it began, counted", r.off() && slurp().find("losses 1\n") == 0);
        unlink(file.c_str());
    }
    {
        /* cluster-render ends while the display is away: the head unit
         * starts again some seconds after the KOMBI went. */
        const std::string open_1 = "losses 1\naway 1\nfirmware fw 1\nversion 0.9.9\n", shut_1 = "losses 1\nfirmware fw 1\nversion 0.9.9\n",
                          open_2 = "losses 2\naway 1\nfirmware fw 1\nversion 0.9.9\n", shut_2 = "losses 2\nfirmware fw 1\nversion 0.9.9\n";
        {
            Run r;
            r.smooth = true;
            r.run(1000);
            r.pass(0);
            r.f.gone();
            r.run(3000);
        }
        ok("a run that ends 3 s into a loss: the loss is kept", slurp() == open_1);
        {
            Run r;
            ok("the next run: off from its start, why, and the loss over in the file",
               r.off() && slurp() == shut_1 &&
                   r.f.status_text() == "host filter: off (the display went away with it on, and cluster-render started "
                                        "again before it was back)\n");
            r.smooth = true;   /* what the last one drew, not this one */
            r.f.back();
            ok("the display back in it: nothing more counted", r.off() && slurp() == shut_1);
        }
        {
            Run r;
            ok("the one after it: on", r.f.on());
            r.smooth = true;
            r.run(1000);
            r.pass(0);
            r.f.gone();
            r.run(119000);
            ok("the display away for 119 s: still a loss", slurp() == open_2);
            r.run(1000);
            ok("for 120: an ignition cycle, taken back while it is still away", slurp() == shut_1 && !r.f.on());
            r.run(60000);
            r.f.back();
            ok("and on when it is back", r.f.on() && slurp() == shut_1);
            r.smooth = true;
            r.mapped = r.now;
            r.run(1000);
            r.pass(0);
            r.f.gone();
            r.smooth = false;
            r.run(3000);
        }
        ok("a second run that ends in a loss: kept", slurp() == open_2);
        {
            Run r;
            ok("the next: off for good, the file named", r.off() && slurp() == shut_2 &&
                   r.f.status_text().find("the display went away 2 times with it on") != std::string::npos);
        }
        put(open_1);
        HostFilterSettings s = settings();
        s.version = "0.9.10";
        ok("another version after a loss that did not end: on, nothing kept", Run(s).f.on() && !there());
        put(open_1);
        s = settings();
        s.on = false;
        ok("host_filter 0 after one: off for that, the loss over", Run(s).f.status_text() == "host filter: off (host_filter = 0)\n" &&
                                                                       slurp() == shut_1);
        put("losses 1\nfirmware fw 1\nversion 0.9.9\n");
        s = settings();
        s.firmware.clear();
        {
            Run r(s);
            r.smooth = true;
            r.run(1000);
            r.loss(130000);
            ok("taken back as it was, a firmware this run could not read too", r.f.on() && slurp() == shut_1);
        }
        unlink(file.c_str());
    }
    {
        /* Nowhere to keep a loss. */
        HostFilterSettings s = settings();
        s.path = std::string(tmp) + "/none/host-filter";
        Run r(s);
        ok("no directory for the file: off from the start, and why",
           r.off() && r.f.status_text().find("host filter: off (a loss of the display could not be kept in " + std::string(tmp) + "/none: ") == 0);
        s.on = false;
        ok("host_filter 0 there: off for that", Run(s).f.status_text() == "host filter: off (host_filter = 0)\n");
        if (geteuid() != 0) {
            chmod(tmp, 0555);
            ok("one that cannot be written to: likewise", Run().off());
            chmod(tmp, 0755);
        }
        const HostFilterCalls was = host_filter_calls;
        static uint64_t room;
        host_filter_calls.free_bytes = [](const char *, uint64_t *b) { return *b = room, 0; };
        room = HostFilter::kRoom - 1;
        ok("a full file system: likewise, nothing written to find out",
           Run().off() && !there() && access((file + ".tmp").c_str(), F_OK) != 0);
        room = HostFilter::kRoom;
        ok("room enough: on", Run().f.on());
        host_filter_calls.free_bytes = [](const char *, uint64_t *) { return errno = EIO, -1; };
        ok("a file system that does not say: off", Run().off());
        host_filter_calls = was;
    }
    {
        Run r;
        r.f.refused("no");
        r.f.refused("again");
        ok("refused: off, why, not counted", r.off() && r.f.status_text() == "host filter: off (no)\n" && !there());
        HostFilterSettings s = settings();
        s.on = false;
        put("losses 1\nfirmware fw 1\nversion 0.9.9\n");
        Run z(s);
        z.smooth = true;
        z.run(1000);
        ok("host_filter 0: off, and said so", z.off() && z.f.status_text() == "host filter: off (host_filter = 0)\n");
        unlink(file.c_str());
    }

    const CeilingFileCalls real = ceiling_file_calls;
    ceiling_file_calls.open_file = [](const char *p, int f, mode_t m) {
        if (fail_errno)
            return errno = fail_errno, -1;
        opens++;
        return ::open(p, f, m);
    };
    ceiling_file_calls.write_file = [](int fd, const void *b, size_t n) {
        writes++;
        return ::write(fd, b, short_write ? n / 2 : n);
    };
    ceiling_file_calls.close_file = [](int fd) { return closes++, ::close(fd); };
    {
        const HostFilterCalls was = host_filter_calls;
        static int syncs, closed_at, there_at;
        host_filter_calls.sync = [](int fd) {
            if (++syncs == 1)
                closed_at = closes, there_at = there();
            return ::fsync(fd);
        };
        Run r;
        r.run(60000);
        r.smooth = true;
        r.run(60000);
        const bool none = !opens;
        r.pass(0);
        r.f.gone();
        ok("the file written as a loss begins, on the disk before it has its name, then the name",
           none && opens == 1 && writes == 1 && closes == 1 && syncs == 2 && !closed_at && !there_at && there());
        r.smooth = false;
        r.run(9000);
        r.f.back();
        r.run(60000);
        ok("once more as it ends, not synced: the display is back; closed", opens == 2 && writes == 2 && closes == 2 && syncs == 2);
        host_filter_calls = was;
        unlink(file.c_str());
        for (int e : {EROFS, ENOSPC, EACCES}) {
            fail_errno = e;
            Run f;
            f.smooth = true;
            f.run(1000);
            f.loss(9000);
            if (!f.off() || there())
                ok("not written: off for this run all the same", false);
        }
        {
            Run f;
            f.smooth = true;
            f.run(1000);
            f.pass(0);
            f.f.gone();
            f.smooth = false;
            f.run(9000);
            fail_errno = 0;
            f.f.back();
            ok("not written as it began, written as it ended", f.off() && slurp() == "losses 1\nfirmware fw 1\nversion 0.9.9\n");
            unlink(file.c_str());
        }
        short_write = true;
        Run s;
        s.smooth = true;
        s.run(1000);
        s.loss(9000);
        ok("a file system read-only, full, or full halfway: off for this run all the same, no half a file left",
           s.off() && !there() && access((file + ".tmp").c_str(), F_OK) != 0 && opens == closes);
        short_write = false;
    }
    ceiling_file_calls = real;
    HostFilterSettings s = settings();
    s.path.clear();
    Run none(s);
    none.smooth = true;
    none.run(1000);
    none.loss(9000);
    ok("no path: off for this run, nothing kept", none.off() && !there());
    rmdir(tmp);
    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures != 0;
}
