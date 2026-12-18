// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* Host test of the reader of Cat Clusters' hud_extras.json (hud_extras.h),
 * on files in a scratch folder, with its own clock: E1 no file, absent;
 * E2 a good fresh file (the example of its version 1, byte for byte, and
 * each listed value of cam, cam_type and cam_tone), ok with every field,
 * a line end after it too; E3 older than its ttl_ms, stale, ttl_ms held to
 * 500-5000 and 1500 without it, a file nobody writes going stale between
 * two reads; E4 a folder or a FIFO in its place, bad, the FIFO without a
 * writer never blocking; E5 a link to a good file, bad; E6 1024 bytes ok,
 * 1025 bad; E7 a nested object, bad; E8 v 2 or none, bad; E9 values not
 * listed: an unknown cam no camera (logged once, without its value), a
 * limit, average or excess out of range 0, a distance out of range no
 * camera, a type not known fixed, a tone not known n; E10 at most one open
 * every 250 ms however often it is asked; E11 t_mono more than a second
 * ahead, bad, less, ok; E12 cam_m 0 a camera without a distance; E13 the
 * one read going stale before the next read is due read once more (written
 * again since: ok; not: stale), at most once every 250 ms on top. Each
 * change of the state one log line, never a value; the camera only while
 * ok. Linux only (control.cpp's parse_flat_json): make test-x86. */
#include <sys/stat.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "hud_extras.h"
#include "log.h"

using namespace woc;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

static std::string dir;

static void write_file(const std::string &path, const std::string &text)
{
    unlink(path.c_str());
    std::ofstream(path, std::ios::binary) << text;
}

/* The file of version 1 with these camera fields and its clock fields. */
static std::string file(int64_t t_mono, const std::string &cam, const std::string &extra = ",\"ttl_ms\":1500")
{
    return "{\"v\":1,\"t_mono\":" + std::to_string(t_mono) + extra +
           ",\"seq\":17,\"ind\":\"\",\"autoh\":\"\",\"acc\":\"\",\"acc_set\":\"\"" + cam + "}";
}

static std::string cam_fields(const char *cam, const char *type, int lim, int m, int avg, int over, const char *tone)
{
    char t[256];
    std::snprintf(t, sizeof t,
                  ",\"cam\":\"%s\",\"cam_type\":\"%s\",\"cam_lim\":%d,\"cam_m\":%d,\"cam_avg\":%d,\"cam_over\":%d,"
                  "\"cam_tone\":\"%s\"",
                  cam, type, lim, m, avg, over, tone);
    return t;
}

/* A fresh reader of path read at now (a new one each time: no read kept from before). */
static std::string state_of(const std::string &path, int64_t now, HudCam *cam = nullptr)
{
    HudExtras x(path);
    const std::string s = x.state(now);
    if (cam)
        *cam = x.cam();
    return s;
}

/* The log lines since *seq. */
static std::vector<std::string> log_since(uint64_t *seq)
{
    std::vector<std::string> lines;
    cld::log_lines_since(seq, &lines);
    return lines;
}

int main()
{
    dir = "/tmp/woc-hud-extras-test-" + std::to_string(getpid());
    mkdir(dir.c_str(), 0755);
    const std::string path = dir + "/hud_extras.json";
    uint64_t seq = 0;
    log_since(&seq);
    HudCam c;

    /* E1 */
    ok("E1 no file: absent, no camera", state_of(path, 10000, &c) == "absent" && c.kind == HudCam::None);
    ok("E1 no folder either: absent", state_of(dir + "/none/hud_extras.json", 10000) == "absent");
    ok("E1 no path (hud_extras_path empty): absent, nothing opened", [] {
        HudExtras x("");
        return std::string(x.state(5000)) == "absent" && x.opens() == 0 && x.cam().kind == HudCam::None;
    }());

    /* E2: the example of version 1, byte for byte */
    write_file(path, "{\"v\":1,\"t_mono\":5123456,\"ttl_ms\":1500,\"seq\":17,\"ind\":\"\",\"autoh\":\"\","
                     "\"acc\":\"\",\"acc_set\":\"\",\"cam\":\"point\",\"cam_type\":\"fixed\",\"cam_lim\":60,"
                     "\"cam_m\":350,\"cam_avg\":0,\"cam_over\":12,\"cam_tone\":\"a\"}");
    ok("E2 the example, fresh: ok, a point, fixed, 60, 350 m, +12, amber",
       state_of(path, 5123456 + 400, &c) == "ok" && c.kind == HudCam::Point && c.type == "fixed" && c.lim == 60 &&
           c.m == 350 && c.avg == 0 && c.over == 12 && c.tone == 'a');
    write_file(path, file(5000, cam_fields("avg", "average_section", 90, 4200, 123, 33, "r")) + "\n");
    ok("E2 a line end after it; inside a section: avg, 123 km/h, 4200 m left, red",
       state_of(path, 5000, &c) == "ok" && c.kind == HudCam::Avg && c.type == "average_section" && c.lim == 90 &&
           c.m == 4200 && c.avg == 123 && c.over == 33 && c.tone == 'r');
    const struct {
        const char *name;
        HudCam::Kind kind;
    } kinds[] = {{"point", HudCam::Point}, {"avg_ahead", HudCam::AvgAhead}, {"avg", HudCam::Avg},
                 {"zone_ahead", HudCam::ZoneAhead}, {"zone", HudCam::Zone}};
    bool all = true;
    for (const auto &k : kinds) {
        write_file(path, file(7000, cam_fields(k.name, "zone", 50, 300, 0, 0, "n")));
        all = all && state_of(path, 7100, &c) == "ok" && c.kind == k.kind;
    }
    for (const char *type : {"fixed", "red_light", "average_section", "mobile_zone", "zone"}) {
        write_file(path, file(7000, cam_fields("zone", type, 5, 99999, 400, 250, "n")));
        all = all && state_of(path, 7100, &c) == "ok" && c.type == type && c.lim == 5 && c.m == 99999 && c.avg == 400 &&
              c.over == 250;
    }
    for (const char *tone : {"n", "a", "r"}) {
        write_file(path, file(7000, cam_fields("point", "fixed", 250, 10, 0, 0, tone)));
        all = all && state_of(path, 7100, &c) == "ok" && c.tone == tone[0] && c.lim == 250;
    }
    ok("E2 each cam, cam_type and cam_tone of the list read as itself, the ranges' ends kept", all);
    write_file(path, file(7000, ",\"cam\":\"\",\"cam_type\":\"\",\"cam_lim\":0,\"cam_m\":0,\"cam_avg\":0,"
                                "\"cam_over\":0,\"cam_tone\":\"n\""));
    ok("E2 cam \"\": ok, no camera", state_of(path, 7100, &c) == "ok" && c.kind == HudCam::None && c == HudCam());
    write_file(path, file(7000, ""));
    ok("E2 no cam keys at all (as before 0.33's camera): ok, no camera",
       state_of(path, 7100, &c) == "ok" && c.kind == HudCam::None);

    /* E3 */
    const std::string point = cam_fields("point", "fixed", 60, 350, 0, 0, "n");
    write_file(path, file(10000, point));
    ok("E3 older than ttl_ms (1500): stale, no camera; at 1500: ok",
       state_of(path, 11501, &c) == "stale" && c.kind == HudCam::None && state_of(path, 11500) == "ok");
    write_file(path, file(10000, point, ",\"ttl_ms\":100"));
    ok("E3 ttl_ms 100 taken as 500", state_of(path, 10500) == "ok" && state_of(path, 10501) == "stale");
    write_file(path, file(10000, point, ",\"ttl_ms\":999999"));
    ok("E3 ttl_ms 999999 taken as 5000", state_of(path, 15000) == "ok" && state_of(path, 15001) == "stale");
    write_file(path, file(10000, point, ""));
    ok("E3 no ttl_ms: 1500", state_of(path, 11500) == "ok" && state_of(path, 11501) == "stale");
    write_file(path, file(10000, point, ",\"ttl_ms\":\"soon\""));
    ok("E3 ttl_ms not a number: bad", state_of(path, 10001) == "bad");
    {
        /* nobody writes it any more: stale on time, between two reads (read
         * once more as it goes stale, the same file: stale; no more after) */
        write_file(path, file(20000, point, ",\"ttl_ms\":500"));
        HudExtras x(path);
        const std::string first = x.state(20400);
        const unsigned opens = x.opens();
        const std::string later = x.state(20501);
        const unsigned edge = x.opens();
        const std::string after = x.state(20640);
        ok("E3 a file nobody writes goes stale on time, between two reads; read once more as it goes, no more",
           first == "ok" && later == "stale" && after == "stale" && edge == opens + 1 && x.opens() == edge &&
               x.cam().kind == HudCam::None);
    }

    /* E4: never blocks (a FIFO without a writer); alarm as a guard */
    alarm(10);
    unlink(path.c_str());
    mkdir(path.c_str(), 0755);
    ok("E4 a folder in its place: bad", state_of(path, 1000) == "bad");
    rmdir(path.c_str());
    ok("E4 a FIFO without a writer in its place: bad, at once",
       mkfifo(path.c_str(), 0644) == 0 && state_of(path, 1000) == "bad");
    unlink(path.c_str());
    alarm(0);

    /* E5 */
    const std::string good = dir + "/good.json";
    write_file(good, file(1000, point));
    ok("E5 a link to a good file: bad", symlink(good.c_str(), path.c_str()) == 0 && state_of(path, 1000) == "bad" &&
                                            state_of(good, 1000) == "ok");
    unlink(path.c_str());

    /* E6 */
    std::string text = file(1000, point);
    const std::string pad = ",\"pad\":\"";
    std::string big =
        text.substr(0, text.size() - 1) + pad + std::string(1024 - text.size() - pad.size() - 1, 'x') + "\"}";
    write_file(path, big);
    ok("E6 1024 bytes: ok", big.size() == 1024 && state_of(path, 1000, &c) == "ok" && c.kind == HudCam::Point);
    big = text.substr(0, text.size() - 1) + pad + std::string(1025 - text.size() - pad.size() - 1, 'x') + "\"}";
    write_file(path, big);
    ok("E6 1025 bytes: bad", big.size() == 1025 && state_of(path, 1000, &c) == "bad" && c.kind == HudCam::None);

    /* E7 */
    write_file(path, file(1000, ",\"cam\":{\"x\":1}"));
    ok("E7 a nested object: bad", state_of(path, 1000) == "bad");
    write_file(path, "not json");
    ok("E7 not JSON: bad", state_of(path, 1000) == "bad");

    /* E8 */
    std::string v2 = file(1000, point);
    v2.replace(v2.find("\"v\":1"), 5, "\"v\":2");
    write_file(path, v2);
    ok("E8 v 2: bad", state_of(path, 1000) == "bad");
    std::string nov = file(1000, point);
    nov.erase(nov.find("\"v\":1,"), 6);
    write_file(path, nov);
    ok("E8 no v: bad", state_of(path, 1000) == "bad");
    write_file(path, "{\"v\":1,\"t_mono\":\"later\"" + point + "}");
    ok("E8 t_mono not a whole number: bad", state_of(path, 1000) == "bad");

    /* E9 */
    log_since(&seq);
    write_file(path, file(1000, cam_fields("laser", "fixed", 60, 350, 0, 0, "n")));
    {
        HudExtras x(path);
        const std::string s1 = x.state(1000);
        const bool none1 = x.cam().kind == HudCam::None;
        x.state(1300);
        x.state(1600);
        const std::vector<std::string> lines = log_since(&seq);
        unsigned unknown = 0;
        bool value = false;
        for (const std::string &l : lines) {
            unknown += l.find("not known") != std::string::npos;
            value = value || l.find("laser") != std::string::npos;
        }
        ok("E9 cam \"laser\": ok, no camera, said once and never by its value",
           s1 == "ok" && none1 && unknown == 1 && !value);
    }
    write_file(path, file(1000, cam_fields("point", "fixed", 300, 350, 0, 0, "n")));
    ok("E9 cam_lim 300: 0, the camera kept", state_of(path, 1000, &c) == "ok" && c.kind == HudCam::Point && c.lim == 0);
    write_file(path, file(1000, cam_fields("point", "fixed", 4, 350, 0, 0, "n")));
    ok("E9 cam_lim 4: 0", state_of(path, 1000, &c) == "ok" && c.lim == 0);
    write_file(path, file(1000, cam_fields("point", "fixed", 60, -5, 0, 0, "n")));
    ok("E9 cam_m -5: no camera", state_of(path, 1000, &c) == "ok" && c.kind == HudCam::None);
    write_file(path, file(1000, cam_fields("point", "fixed", 60, 100000, 0, 0, "n")));
    ok("E9 cam_m 100000: no camera", state_of(path, 1000, &c) == "ok" && c.kind == HudCam::None);
    write_file(path, file(1000, ",\"cam\":\"point\",\"cam_type\":\"fixed\",\"cam_lim\":60,\"cam_m\":\"near\","
                                "\"cam_tone\":\"n\""));
    ok("E9 cam_m not a number: no camera", state_of(path, 1000, &c) == "ok" && c.kind == HudCam::None);
    write_file(path, file(1000, cam_fields("avg", "laser", 60, 350, 401, 251, "x")));
    ok("E9 cam_type \"laser\": fixed; cam_avg 401, cam_over 251: 0; cam_tone \"x\": n",
       state_of(path, 1000, &c) == "ok" && c.kind == HudCam::Avg && c.type == "fixed" && c.avg == 0 && c.over == 0 &&
           c.tone == 'n' && c.lim == 60 && c.m == 350);
    write_file(path,
               file(1000, cam_fields("point", "fixed", 60, 350, 0, 12, "a") + ",\"later\":\"x\",\"ind\":\"left\""));
    ok("E9 keys not known skipped: ok", state_of(path, 1000, &c) == "ok" && c.kind == HudCam::Point && c.over == 12);

    /* E10: 100 calls in a second */
    write_file(path, file(50000, point));
    {
        HudExtras x(path);
        bool fresh = true;
        for (int i = 0; i < 100; i++)
            fresh = fresh && std::string(x.state(50000 + i * 10)) != "bad";
        ok("E10 100 calls in 1 s: the file opened at most 5 times", x.opens() >= 1 && x.opens() <= 5 && fresh);
    }

    /* E11 */
    write_file(path, file(10000, point));
    ok("E11 t_mono 1500 ms ahead: bad (not this clock), no camera",
       state_of(path, 8500, &c) == "bad" && c.kind == HudCam::None);
    ok("E11 t_mono 900 ms ahead: ok", state_of(path, 9100, &c) == "ok" && c.kind == HudCam::Point);

    /* E12 */
    write_file(path, file(1000, cam_fields("zone", "zone", 50, 0, 0, 0, "n")));
    ok("E12 zone, cam_m 0: ok, a zone without a distance", state_of(path, 1000, &c) == "ok" && c.kind == HudCam::Zone &&
                                                                c.m == 0 && c.lim == 50);
    write_file(path, file(1000, cam_fields("point", "fixed", 60, 0, 0, 0, "n")));
    ok("E12 point, cam_m 0: ok, a point without a distance",
       state_of(path, 1000, &c) == "ok" && c.kind == HudCam::Point && c.m == 0);

    /* E13: the one read going stale before the next read is due is read
     * once more: written again since, still ok (the writer's whole slack);
     * not written, stale; at most once every 250 ms on top of the reads */
    {
        write_file(path, file(30000, point));
        HudExtras x(path);
        bool fresh = true;
        for (int64_t t = 30100; t <= 31450; t += 50)   /* read at 30100, 30350, ... 31350 */
            fresh = fresh && std::string(x.state(t)) == "ok";
        const unsigned before = x.opens();
        write_file(path, file(31460, cam_fields("point", "fixed", 60, 120, 0, 0, "n")));   /* after the last read */
        const std::string edge = x.state(31510);   /* 30000 + 1500 passed; next read due at 31600 */
        HudCam e = x.cam();
        ok("E13 written again after the last read, the one read going stale: read once more, ok, the new camera",
           fresh && before == 6 && edge == "ok" && x.opens() == before + 1 && e.kind == HudCam::Point && e.m == 120);
        bool kept = true;
        for (int64_t t = 31520; t < 31760; t += 10)
            kept = kept && std::string(x.state(t)) == "ok";
        ok("E13 then read every 250 ms again from that read", kept && x.opens() == before + 1);
    }
    {
        write_file(path, file(40000, point));
        HudExtras x(path);
        x.state(40000);
        x.state(41300);
        const unsigned before = x.opens();
        const std::string edge = x.state(41501);   /* not written again: read once more, stale */
        const unsigned once = x.opens();
        bool stale = true;
        for (int64_t t = 41511; t < 41551; t += 10)
            stale = stale && std::string(x.state(t)) == "stale";
        write_file(path, file(41560, point));   /* written late: seen at the next read, 250 ms after */
        const std::string between = x.state(41700);
        const std::string next = x.state(41751);
        ok("E13 not written again: read once more, stale; no more reads till the next is due, then ok",
           edge == "stale" && once == before + 1 && stale && x.opens() == once + 1 && between == "stale" &&
               next == "ok");
    }
    {
        /* a writer that keeps the file always about to go stale (written
         * again before each call, 5 ms short of its ttl): never more than
         * two opens in any 250 ms (100 calls in a second: at most 9) */
        HudExtras x(path);
        for (int i = 0; i < 100; i++) {
            const int64_t now = 60000 + i * 10;
            write_file(path, file(now - 1495, point));
            x.state(now);
        }
        ok("E13 a file always about to go stale: at most 9 opens in 1 s", x.opens() >= 4 && x.opens() <= 9);
    }

    /* the log: each change of the state once, never a value */
    log_since(&seq);
    {
        HudExtras x(path);
        unlink(path.c_str());
        x.state(1000);
        x.state(1300);
        write_file(path, file(2000, cam_fields("point", "fixed", 60, 350, 0, 12, "a")));
        x.state(2000);
        x.state(2300);
        x.state(4000);
        write_file(path, "{\"v\":7}");
        x.state(4300);
        const std::vector<std::string> lines = log_since(&seq);
        std::string all_lines;
        for (const std::string &l : lines)
            all_lines += l + "\n";
        ok("E log: absent, ok, stale, bad: one line each, in order, no value",
           lines.size() == 4 && lines[0].find("hud extras: absent") != std::string::npos &&
               lines[1].find("hud extras: ok") != std::string::npos &&
               lines[2].find("hud extras: stale") != std::string::npos &&
               lines[3].find("hud extras: bad (v not 1)") != std::string::npos &&
               all_lines.find("350") == std::string::npos && all_lines.find("60") == std::string::npos &&
               all_lines.find("point") == std::string::npos);
    }

    unlink(path.c_str());
    unlink(good.c_str());
    rmdir(dir.c_str());
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
