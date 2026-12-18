// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the copy of the centre screen's keys, their
// defaults as shipped and their ranges (mirror_keys_error). 2026-12-15, DrStranger: hud_turn_card on.
// 2026-12-18, DrStranger: the HUD map always by default (hud_map_when, hud_route_state_file).
/* Host test of the settings keys (keys.h), as the program loads them: the
 * shipped waze-on-cluster.conf with only the defined keys (no extra_keys),
 * and every key the program reads by name defined. A key the conf sets but
 * the program does not define stops it before its first log line, so the
 * service restarts until the Store puts the version before back; a key
 * read but not defined is always empty. Run from the tool's directory: it
 * reads waze-on-cluster.conf and src/. */
#include <dirent.h>

#include <cstdio>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "config.h"
#include "keys.h"

static int failures;
static std::string bad_err_unused;

static void ok(const std::string &name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name.c_str());
    if (!cond) failures++;
}

/* The keys a source file reads by name: cfg.num("x"), cfg.str("x"),
 * cfg.has("x"), cfg.size("x", ...). */
static void read_keys(const std::string &path, std::set<std::string> *keys)
{
    std::ifstream f(path);
    std::stringstream all;
    all << f.rdbuf();
    const std::string text = all.str();
    static const std::regex use(R"(\bcfg(?:\.|->)(?:num|str|has|size)\("([a-z0-9_]+)\")");
    for (std::sregex_iterator it(text.begin(), text.end(), use), end; it != end; ++it)
        keys->insert((*it)[1].str());
}

int main()
{
    std::string err;
    cld::Config shipped;
    define_keys(&shipped);
    const bool loads = shipped.load("waze-on-cluster.conf", &err);
    ok("the shipped waze-on-cluster.conf loads with the defined keys" + (loads ? std::string() : ": " + err), loads);
    ok("guidance is on as shipped", shipped.num("guidance") == 1);
    ok("the turn card at the top as shipped", shipped.str("turn_card") == "top");

    cld::Config defaults;
    define_keys(&defaults);
    ok("guidance is on by default", defaults.num("guidance") == 1);
    ok("the turn card at the top by default", defaults.str("turn_card") == "top");
    ok("the HUD's turn arrow on by default and as shipped", defaults.str("hud_turn_card") == "1" &&
                                                              shipped.str("hud_turn_card") == "1");
    ok("the HUD map always by default and as shipped", defaults.str("hud_map_when") == "always" &&
                                                           shipped.str("hud_map_when") == "always" &&
                                                           defaults.str("hud_route_state_file") ==
                                                               "/var/opt/waze-on-cluster/state/hud-route.state.conf");
    ok("the hooks' socket where patch/inmem.js names it", defaults.str("guidance_socket") == "/run/waze-on-cluster/guidance.sock" &&
                                                              shipped.str("guidance_socket") == defaults.str("guidance_socket"));
    std::string bad;
    ok("an undefined key is still refused", !defaults.set_pair("no_such_key=1", &bad) && !bad.empty());

    /* The copy of the centre screen: there (mirror_fifo), off until the app
     * chooses it, shipped as the defaults, every key in range. */
    ok("the copy of the centre screen off by default and as shipped",
       defaults.str("mirror") == "off" && shipped.str("mirror") == "off");
    ok("its FIFO beside the phone's, not it", defaults.str("mirror_fifo") == "/run/waze-on-cluster/screen.h264" &&
                                                 defaults.str("mirror_fifo") != defaults.str("fifo_path"));
    bool same = true;
    unsigned mirror_keys = 0;
    for (const auto &kv : defaults.values())
        if (kv.first.compare(0, 6, "mirror") == 0) {
            mirror_keys++;
            if (shipped.str(kv.first.c_str()) != kv.second) {
                std::printf("     %s: shipped \"%s\", default \"%s\"\n", kv.first.c_str(), shipped.str(kv.first.c_str()).c_str(),
                            kv.second.c_str());
                same = false;
            }
        }
    ok("its 19 keys shipped as their defaults", same && mirror_keys == 19);
    ok("the defaults in range", mirror_keys_error(defaults).empty());
    ok("as shipped in range", mirror_keys_error(shipped).empty());
    const char *refused[] = {"mirror_hold_ms=-1",          "mirror_settle_ms=60001",   "mirror_quiet_ms=1000",
                         "mirror_quiet_ms=abc",        "mirror_first_bytes_ms=",   "mirror_decode_ms=999",
                         "mirror_nice=20",             "mirror_nice=-1",           "mirror_au_flush_ms=1001",
                         "mirror_pipe_kb=16385",       "mirror_test_min=0",        "mirror_test_min=61",
                         "mirror_screen_port=65536",   "mirror_geometry=1281x480", "mirror_geometry=1280",
                         "mirror_geometry=8x8",        "mirror_geometry=1280x480x", "mirror_bitrate=2M,gop=1",
                         "mirror_bitrate=M",           "mirror_bitrate=2G",        "mirror_bitrate=",
                         "mirror_fifo=screen.h264",    "mirror_fifo=/run/waze-on-cluster/alt.h264",
                         "mirror_grabber=/usr/bin/grab ber", "mirror_wayland_dir=", "mirror_state_file=/a,b"};
    for (const char *pair : refused) {
        cld::Config c;
        define_keys(&c);
        const bool set = c.set_pair(pair, &bad_err_unused);
        const std::string why = mirror_keys_error(c);
        ok(std::string("refused: ") + pair + (why.empty() ? std::string() : " (" + why + ")"), set && !why.empty());
    }
    const char *taken[] = {"mirror_bitrate=1500K", "mirror_bitrate=4000000", "mirror_geometry=1920x720",
                          "mirror_screen_port=0", "mirror_pipe_kb=0",       "mirror_au_flush_ms=0", "mirror_nice=19"};
    for (const char *pair : taken) {
        cld::Config c;
        define_keys(&c);
        ok(std::string("taken: ") + pair, c.set_pair(pair, &bad_err_unused) && mirror_keys_error(c).empty());
    }

    std::set<std::string> keys;
    DIR *d = opendir("src");
    ok("src/ opens (the test runs from the tool's directory)", d != nullptr);
    if (d) {
        while (dirent *e = readdir(d)) {
            const std::string name = e->d_name;
            if (name.size() > 4 && name.compare(name.size() - 4, 4, ".cpp") == 0)
                read_keys("src/" + name, &keys);
        }
        closedir(d);
    }
    ok("the program's reads found (turn_card, guidance, log_file and the copy's among them)",
       keys.count("turn_card") && keys.count("guidance") && keys.count("log_file") && keys.count("mirror_fifo") &&
           keys.count("mirror_bitrate"));
    std::string undefined;
    for (const std::string &k : keys)
        if (!defaults.values().count(k))
            undefined += " " + k;
    ok("every key the program reads by name is defined" + (undefined.empty() ? std::string() : ", not:" + undefined),
       undefined.empty());

    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
