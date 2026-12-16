// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-14, DrStranger: a producer made again under the copy on the cluster, probe.txt's lines, the minute
// line, a theme's rebuild, and the copy's failures and holds while it shows. 2026-12-15, DrStranger: the
// snapshot of the centre screen on the copy's reading of 6030, refused while the copy's grabber runs, which
// is held back while the snapshot's runs. 2026-12-15, DrStranger: map's crop by CarPlay's guiding (one remake
// a flip, back after 5 s, flapping held by the 10 s between remakes), the zoom and shift commands, the new status
// fields; the snapshot taken during the copy (its grabber stopped and started again, the copy on the cluster
// throughout). 2026-12-15, DrStranger: map's switch not logged while the copy is off; a step at the screen's
// edge not taken. 2026-12-16, DrStranger: the free map's part on Google's 3D view (396,176,1280,544), its zoom
// around its car; the status line's fields of why the HUD map is not shown (hud_why_fields).
/* Test of the copy of the centre screen as the render's main loop runs it
 * (mirror.h), in real time: Mirror with the map feeds (map_feeds.h) against
 * the shared renderer's service on fake backends, its panel's scene hosting
 * the map as Cat Clusters' Track does; the copy's producer against the fake
 * MSDK (fake_msdk.h, pictures with a pattern, so not blank); the grabber
 * the stand-in test/data/fake_grabber.sh, streaming the first three frames
 * of test/data/mirror_1280x480.h264 (argv[1]) into the FIFO every 0.1 s;
 * CarPlay's main-screen connection a /proc/net/tcp6 table of the test's.
 *
 * Off: the status fields as control.h has them, in order, nothing made, the
 * connection logged; the status line's HUD fields (hud_why, hud_reason, and
 * hud_others only when there are any) from the feeds' status; CarPlay guiding and stopping: map's choice followed
 * (mirror_crop_now), nothing logged of it (no copy). Chosen: the producer and its FIFO before any grabber;
 * waiting while CarPlay is not on the screen, or the map not in a window;
 * then in the window, the grabber started, the stream cropped 1:1, the copy
 * on the cluster (source mirror, showing) only after the settle, the crash
 * marker written. CarPlay leaving: the phone's map in the same pass, the
 * grabber held; back within the hold: the copy again with no new start. A
 * new crop: the grabber restarted as planned, the producer made again
 * only once it is gone, then the new grabber, the copy on the cluster with
 * its last picture throughout. A new rate: a planned restart, the copy on
 * the cluster throughout. probe.txt's section: the producer's lines marked
 * as the copy's. The minute line only with something to say. The window
 * hidden: not_hosted. The test: the copy without CarPlay, its minutes;
 * ended. Off: the grabber, the producer and the marker gone, the state
 * file says off. A marker of this boot at start: failed (crash), the
 * marker kept, until a mode is chosen; another boot's: removed. No
 * grabber: failed (no_grabber). A stream of another size than asked: the
 * crop scaled to it.
 *
 * map (the default crop) while the copy shows: the free map's part
 * (264,118,854,362 of the 1280x480 stream) without guiding; CarPlay guiding:
 * one remake to the route's part (548,190,646,274), at once, the copy on the
 * cluster throughout; the guiding off and on within seconds: no remake (5 s
 * before the free map's, and 10 s between remakes); off for good: the free
 * map's again only 5 s later, one remake. The zoom and the shift: a remake
 * at once to the fine-tuned rect (the free map's zoomed around its car),
 * kept in the state file, in the status; steps past the screen's edge not
 * taken, logged so.
 *
 * Then a theme hosting the window from its layers (Cat Clusters): its
 * rebuild (layers dropped and made again) keeps the copy on the cluster
 * and showing; gone for longer, not_hosted. While the copy shows: the
 * connection tables unreadable: unknown, the phone's map; the picture
 * black: blank, the phone's; the grabber exiting: retrying (exited), the
 * phone's at once, the copy back after the pause; the hold ending: the
 * grabber stopped, the producer kept, a new start and the settle when
 * CarPlay is back; off: the phone's map in the same pass. The HUD never
 * given the copy is map_feed_test's.
 *
 * Then the snapshot of the centre screen (snapshot.h) as main runs it
 * beside the copy (off): waiting while 6030 is absent as the copy reads
 * it, taken 2 s after the copy reads it connected, not before, into
 * screen.jpg, no copy in its words; while the copy shows: its grabber
 * stopped as planned, the snapshot's taken, never both at once, the copy on
 * the cluster with its last picture throughout, then its grabber started
 * again (no failure, no start counted) and new pictures, the copy's crop in
 * the snapshot's words; the copy chosen while the snapshot's grabber runs:
 * its grabber held back until the snapshot is done, never both at once,
 * then started, no failure.
 *
 * Linux only (make test-x86): the producer's pipes, the grabber's spawn. */
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

/* cluster-render's service and fakes, from its tree (-I$(CR)) */
#include "src/service.h"
#include "src/scene_file.h"
#include "test/fake_graph.h"
#include "test/fake_port.h"
#include "src/log.h"
#include "../src/control.h"
#include "../src/mirror.h"
#include "fake_msdk.h"

/* The IAS AVB bridge, which the unit's library provides: never joined here
 * (avb_stream empty). */
extern "C" {
void *ias_avbbridge_create_receiver(const char *, const char *) { return nullptr; }
int ias_avbbridge_register_H264_cb(void *, void (*)(void *, const void *, void *), void *) { return -1; }
void ias_avbbridge_destroy_receiver(void *) {}
}

using namespace woc;

static int failures;

static void ok(const std::string &name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name.c_str());
    if (!cond) failures++;
}

static std::string read_file(const std::string &path)
{
    std::ifstream f(path);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static bool is_fifo(const std::string &path)
{
    struct stat st;
    return lstat(path.c_str(), &st) == 0 && S_ISFIFO(st.st_mode);
}

static const char kHeader6[] =
    "  sl  local_address                         remote_address                        st tx_queue rx_queue tr tm->when "
    "retrnsmt   uid  timeout inode\n";

static std::string row6(const char *port, const char *st, unsigned uid)
{
    char line[400];
    std::snprintf(line, sizeof line,
                  "   3: 0000000000000000FFFF00000A00A8C0:%s 0000000000000000FFFF00000200A8C0:C351 %s 00000000:00000000 "
                  "00:00000000 00000000 %5u        0 41187 1 0000000000000000 20 4 30 10 -1\n",
                  port, st, uid);
    return line;
}

/* The first n access units of an Annex-B stream that starts each with an
 * AUD (00 00 00 01 09). */
static std::string first_units(const std::string &stream, int n)
{
    size_t at = 0;
    for (int seen = 0; (at = stream.find(std::string("\0\0\0\1\x09", 5), at)) != std::string::npos; at++)
        if (++seen > n)
            return stream.substr(0, at);
    return stream;
}

struct Bench {
    std::string root, sock, table, fixture;
    crs::FakeGpu gpu;
    crs::FakePort port;
    crs::ServiceConfig sc;
    std::unique_ptr<crs::Service> svc;
    std::unique_ptr<MapFeeds> feeds;
    std::unique_ptr<cr::Client> design;
    uint32_t scene = 0;
    std::unique_ptr<cr::Client> theme;    /* a theme hosting from its layers (theme_host) */
    uint32_t theme_bg = 0, theme_frame = 0;
    MirrorConfig mc;
    std::unique_ptr<Mirror> mirror;
    std::vector<uint8_t> phone, spare;
    int64_t phone_ms = -1;
    uint64_t phone_id = 0, log_seq = 0;
    std::vector<std::string> lines;   /* logged since mark() */
    Snapshot *snapshot = nullptr;     /* ticked as main does, when set */
    bool guiding = false;             /* CarPlay guides, as main tells the copy */

    explicit Bench(const std::string &fixture_path) : fixture(fixture_path)
    {
        char tmpl[] = "/tmp/woc-mirror-XXXXXX";
        root = mkdtemp(tmpl) ? tmpl : "/nonexistent";
        sock = root + "/render.sock";
        table = root + "/tcp6";
        mkdir((root + "/wayland").c_str(), 0755);
        std::ofstream(root + "/wayland/wayland-0") << "";
        mkdir((root + "/state").c_str(), 0755);
        std::ofstream(root + "/boot_id") << "boot-one\n";
        std::ofstream(root + "/three.h264") << first_units(read_file(fixture), 3);
        std::ofstream(root + "/design.scene") << "scene 0x010004f8\nnode plate -\npass main\n";
        chmod((root + "/design.scene").c_str(), 0644);
        set_screen(false);

        crs::TargetSpec m, p;
        m.name = "map"; m.slot = 0x100; m.scene_id = 0x010004f0; m.width = 1088; m.height = 480; m.linger_ms = 1500;
        m.take_over_stock = true;
        p.name = "panel"; p.slot = 0x203; p.scene_id = 0x010004f8; p.width = 1920; p.height = 720; p.linger_ms = 3000;
        p.scene_files = true;
        sc.targets = {m, p};
        sc.socket_path = sock;
        sc.backend = "fake";
        sc.scene_files.root = root;
        sc.scene_files.owner = getuid();
        svc.reset(new crs::Service(&gpu, &port, sc));
        port.m = &svc->slots();
        std::string err;
        if (!svc->start(&err))
            std::printf("start: %s\n", err.c_str());
        FeedConfig fc;
        fc.socket = sock;
        fc.video.level_bits = 0;
        feeds.reset(new MapFeeds(fc, true, false, 10));
        design.reset(new cr::Client("design", sock));
        phone.assign((size_t)1088 * 720, 16);   /* a dark map */

        char cwd[512];
        const std::string here = getcwd(cwd, sizeof cwd) ? cwd : ".";
        mc.fifo = root + "/screen.h264";
        mc.state_file = root + "/state/mirror.state.conf";
        mc.grab.grabber = here + "/test/data/fake_grabber.sh";
        mc.grab.wayland_dir = root + "/wayland";
        mc.tcp_tables = {table};
        mc.boot_id_path = root + "/boot_id";
        mc.video.drm_device = "/dev/null";
        setenv("FAKE_GRABBER_MODE", "stream", 1);
        setenv("FAKE_GRABBER_DATA", (root + "/three.h264").c_str(), 1);
    }
    ~Bench()
    {
        mirror.reset();
        theme.reset();
        design.reset();
        feeds.reset();
        svc.reset();
    }

    /* CarPlay's main-screen connection on 6030, or only its others */
    void set_screen(bool carplay)
    {
        std::ofstream(table + ".tmp") << kHeader6 + (carplay ? row6("178E", "01", 13002) : std::string()) +
                                             row6("178F", "01", 13002) + row6("1388", "01", 13002);
        rename((table + ".tmp").c_str(), table.c_str());
    }
    void make_mirror() { mirror.reset(new Mirror(mc)); }
    /* the panel's scene hosts the map as Track's window does; shown or not */
    void host(bool shown)
    {
        if (!scene) {
            cr::SceneOptions so;
            so.target = "panel";
            so.file = root + "/design.scene";
            so.sha256 = {crs::sha256_file(so.file)};
            so.layers = true;
            scene = design->scene(so);
        }
        cr::Host h;
        h.target = "map";
        h.x = 706; h.y = 186; h.w = 678; h.h = 288;
        h.src_x = 290; h.src_y = 66; h.src_w = 678; h.src_h = 288;
        h.shown = shown;
        design->host(scene, h);
    }
    /* a theme's layers over the panel host the map in Track's window
     * (cluster-render PROTOCOL.md "Hosting from layers"); on false: its
     * layers dropped, as its rebuild does, the host asked for kept */
    void theme_host(bool on)
    {
        const cr::EffectOptions fx{"#version 100\nvoid main(){gl_FragColor=vec4(0.0);}", "", 0};
        cr::LayerOptions bg, frame;
        bg.target = frame.target = "panel";
        frame.x = 696; frame.y = 176; frame.w = 698; frame.h = 308;
        if (!theme) {
            theme.reset(new cr::Client("theme", sock));
            cr::Host h;
            h.into = "panel";
            h.target = "map";
            h.x = 706; h.y = 186; h.w = 678; h.h = 288;
            h.src_x = 290; h.src_y = 66; h.src_w = 678; h.src_h = 288;
            theme->host(h);
        }
        if (on && !theme_bg) {
            theme_bg = theme->effect(bg, fx);
            theme_frame = theme->effect(frame, fx);
        } else if (!on && theme_bg) {
            theme->drop(theme_bg);
            theme->drop(theme_frame);
            theme_bg = theme_frame = 0;
        }
    }
    void command(const std::string &key, const std::string &value)
    {
        mirror->on_command({{"cmd", "mirror"}, {key, value}}, cld::now_ms());
    }
    void mark()
    {
        lines.clear();
        std::vector<std::string> skip;
        cld::log_lines_since(&log_seq, &skip);
    }
    bool logged(const std::string &text) { return line_of(text) >= 0; }
    /* the first line logged since mark() with text; -1: none */
    int line_of(const std::string &text)
    {
        cld::log_lines_since(&log_seq, &lines);
        for (size_t i = 0; i < lines.size(); i++)
            if (lines[i].find(text) != std::string::npos)
                return (int)i;
        return -1;
    }
    /* The main loop's pass, in real time, for ms or until until(): the
     * phone's picture every 100 ms, the copy's tick, the renderer. */
    bool run(int64_t ms, const std::function<bool()> &until = nullptr)
    {
        const int64_t end = cld::now_ms() + ms;
        for (;;) {
            const int64_t now = cld::now_ms();
            if (phone_ms < 0 || now - phone_ms >= 100) {
                phone_ms = now;
                spare = phone;
                spare[(size_t)(phone_id % 1000)] ^= 1;
                feeds->offer(Source::Phone, &spare, ++phone_id, now);
            }
            feeds->set_stream(Source::Phone, true, false, Picture::Shown);
            if (mirror && snapshot)
                mirror->hold_grabber(snapshot->holds_copy());
            if (mirror)
                mirror->tick(now, feeds.get(), guiding);
            if (snapshot)
                snapshot->tick(now, mirror ? mirror->snapshot_screen() : SnapshotScreen(), mirror && mirror->grab().alive());
            std::vector<pollfd> fds;
            const size_t first = svc->poll_fds(&fds);
            ::poll(fds.data(), fds.size(), 3);
            port.tick(now);
            svc->after_poll(fds, first, now);
            feeds->poll(now);
            design->poll(now);
            if (theme)
                theme->poll(now);
            if (until && until())
                return true;
            if (now >= end)
                return false;
        }
    }
    std::map<std::string, std::string> status()
    {
        std::map<std::string, std::string> m;
        const std::string f = mirror->status_fields(cld::now_ms(), feeds->status("d").source);
        parse_flat_json("{" + f.substr(1) + "}", &m);
        return m;
    }
    std::string state() { return status()["mirror_state"] + "/" + status()["mirror_why"]; }
    bool showing() { return feeds->cluster_source() == Source::Mirror && mirror->gate().active(); }
};

int main(int argc, char **argv)
{
    const std::string fixture = argc > 1 ? argv[1] : "test/data/mirror_1280x480.h264";
    fake_msdk::pattern = true;
    std::unique_ptr<Bench> b(new Bench(fixture));
    const std::string marker = b->root + "/state/mirror.running";

    /* ---- off: the fields, nothing made ---- */
    b->mark();
    b->make_mirror();
    b->run(300);
    const std::string fields = b->mirror->status_fields(cld::now_ms(), "phone");
    const char *order[] = {"\"source\":",          "\"mirror\":",          "\"mirror_state\":",   "\"mirror_why\":",
                           "\"mirror_screen\":",   "\"mirror_crop\":",     "\"mirror_crop_now\":", "\"mirror_rect\":",
                           "\"mirror_zoom\":",     "\"mirror_dx\":",       "\"mirror_dy\":",      "\"mirror_fps\":",
                           "\"mirror_rate\":",     "\"mirror_test_min\":", "\"mirror_retry_s\":", "\"mirror_detail\":"};
    size_t at = 0;
    bool in_order = fields.compare(0, 1, ",") == 0;
    for (const char *k : order) {
        const size_t i = fields.find(k);
        in_order = in_order && i != std::string::npos && i >= at;
        at = i == std::string::npos ? at : i;
    }
    std::map<std::string, std::string> s = b->status();
    ok("off: the status fields of control.h, in order, each once" + (in_order ? std::string() : ": " + fields),
       in_order && s.size() == 16);
    ok("off: source phone, mirror off, state off with no why, screen other, crop map (now free, 396,176,1280,544, no "
       "fine-tune), 10 a second, no rate, test or retry",
       s["source"] == "phone" && s["mirror"] == "off" && s["mirror_state"] == "off" && s["mirror_why"].empty() &&
           s["mirror_screen"] == "other" && s["mirror_crop"] == "map" && s["mirror_crop_now"] == "free" &&
           s["mirror_rect"] == "396,176,1280,544" && s["mirror_zoom"] == "0" && s["mirror_dx"] == "0" &&
           s["mirror_dy"] == "0" && s["mirror_fps"] == "10" && s["mirror_rate"] == "0" && s["mirror_test_min"] == "0" &&
           s["mirror_retry_s"] == "0");
    {
        const FeedStatus fs = b->feeds->status("d");
        std::map<std::string, std::string> j;
        const bool parsed =
            parse_flat_json("{\"ev\":\"status\"" + hud_why_fields(fs.hud_why, fs.hud_reason, fs.hud_others) + "}", &j);
        ok("the status line's HUD fields, the HUD off: hud_why off, hud_reason empty, no hud_others",
           parsed && j.size() == 3 && j["hud_why"] == "off" && j.count("hud_reason") && j["hud_reason"].empty() &&
               !j.count("hud_others"));
        const std::string f = hud_why_fields("stream_lost", "Stream lost: the \"stream\"", "cat_clusters_hud");
        ok("... the stream lost, another app on the HUD: hud_others there, the reason escaped: " + f,
           parse_flat_json("{" + f.substr(1) + "}", &j) && j.size() == 3 && j["hud_why"] == "stream_lost" &&
               j["hud_reason"] == "Stream lost: the \"stream\"" && j["hud_others"] == "cat_clusters_hud");
        ok("... shown: hud_why empty", parse_flat_json("{" + hud_why_fields("", "", "").substr(1) + "}", &j) &&
                                          j.size() == 2 && j.count("hud_why") && j["hud_why"].empty());
    }
    ok("off: the detail says the connection and carplay's ports, at most 200 characters: " + s["mirror_detail"],
       s["mirror_detail"].find("6030 absent") == 0 && s["mirror_detail"].find("5000 6031") != std::string::npos &&
           s["mirror_detail"].size() <= 200);
    ok("off: no producer, no FIFO, no grabber, not busy", !b->mirror->has_producer() && !is_fifo(b->mc.fifo) &&
                                                          !b->mirror->grab().alive() && !b->mirror->busy());
    ok("off: CarPlay's main-screen connection logged all the same",
       b->logged("mirror: CarPlay's main-screen connection (6030): absent; carplay's connections on 5000 6031"));
    b->guiding = true;
    b->run(300);
    ok("off, CarPlay guides: map's choice followed (now route), not logged (no copy)",
       b->status()["mirror_crop_now"] == "route" && b->status()["mirror_rect"] == "822,284,968,412" &&
           !b->logged("CarPlay guides") && !b->mirror->has_producer());
    b->guiding = false;
    b->run(CropAuto::kFreeAfterMs + 300);
    ok("off, the guiding over: the free map's 5 s later, not logged",
       b->status()["mirror_crop_now"] == "free" && !b->logged("stopped guiding") && !b->logged("the copy shows"));

    /* ---- carplay chosen: no window, then CarPlay not on the screen ---- */
    b->command("mode", "carplay");
    b->run(400);
    ok("carplay chosen: the producer and its FIFO before any grabber; kept in the state file",
       b->mirror->has_producer() && is_fifo(b->mc.fifo) && !b->mirror->grab().alive() &&
           read_file(b->mc.state_file).find("mirror = carplay") != std::string::npos);
    ok("the map on its own slot: waiting (not_hosted), the phone's map, no grabber: " + b->state(),
       b->state() == "waiting/not_hosted" && b->feeds->cluster_source() == Source::Phone && !b->mirror->grab().alive());
    b->host(true);
    b->run(600);
    ok("in the window, CarPlay not on the screen: waiting (other), no grabber: " + b->state(),
       b->state() == "waiting/other" && !b->mirror->grab().alive() && b->status()["mirror_screen"] == "other");
    const int64_t minute0 = cld::now_ms();
    b->mark();
    b->mirror->minute(minute0);
    b->mirror->minute(minute0 + 60000);
    ok("the mode chosen, CarPlay never on the screen: no minute line (nothing decoded, no grabber, nothing new)",
       !b->logged("mirror: in the last minute"));

    /* ---- CarPlay on the screen: the copy ---- */
    b->mark();
    const int64_t carplay_at = cld::now_ms();
    b->set_screen(true);
    const bool started = b->run(4000, [&] { return b->mirror->grab().alive(); });
    ok("in the window: the grabber started", started && b->logged("mirror: grabber started pid"));
    /* the gate opened in the pass that started the grabber */
    const int64_t opened = b->mirror->gate().opened_ms();
    bool early = false;
    const bool shown = b->run(8000, [&] {
        if (b->showing() && cld::now_ms() - opened < MirrorGate::kSettleMs)
            early = true;
        return b->showing();
    });
    ok("the copy on the cluster, not before the settle (" + std::to_string(cld::now_ms() - carplay_at) + " ms)",
       shown && !early && b->logged("mirror: on the cluster"));
    b->run(1200);
    s = b->status();
    ok("showing: source mirror, the cluster's feed showing in the window: " + b->state(),
       s["source"] == "mirror" && s["mirror_state"] == "showing" && s["mirror_why"].empty() &&
           b->feeds->status("d").state == "showing" && b->feeds->status("d").hosted);
    ok("showing: pictures a second in the status (" + s["mirror_rate"] + ")", std::atoi(s["mirror_rate"].c_str()) > 0);
    ok("the 1280x480 stream cropped to the free map's part, 264,118,854,362 (VPP set up for it)",
       source_crop_text(b->mirror->crop()) == "1280x480:264,118,854,362" &&
           fake_msdk::count("vpp-init 264,118,854,362") > 0);
    ok("the grabber's command as the design has it",
       b->mirror->grab().args().size() == 6 && b->mirror->grab().args()[1] == "--geometry=1280x480" &&
           b->mirror->grab().args()[4] == "--pipeline=h264_msdk(gop=10,gop_ref_dist=1,cbr=2M),file" &&
           b->mirror->grab().args()[5] == b->mc.fifo);
    ok("the crash marker holds this boot's id while the grabber runs", read_file(marker) == "boot-one\n");
    ok("the detail: the stream, the crop, the grabber: " + s["mirror_detail"],
       s["mirror_detail"].find("6030 connected") == 0 && s["mirror_detail"].find("stream 1280x480") != std::string::npos &&
           s["mirror_detail"].find("crop 264,118,854,362") != std::string::npos &&
           s["mirror_detail"].find("grabber pid") != std::string::npos);
    const std::string probe = b->mirror->probe_report(cld::now_ms());
    ok("probe.txt's section: the gate, the grabber, its command, the producer's FIFO and pipe, the render, the cgroup, "
       "the access",
       probe.compare(0, 11, "--- mirror\n") == 0 && probe.find("\ngate: needed 1") != std::string::npos &&
           probe.find("\ngrabber: running") != std::string::npos &&
           probe.find("\ngrabber command: ") != std::string::npos &&
           probe.find("fifo: reading " + b->mc.fifo + ", pipe ") != std::string::npos &&
           probe.find("\nrender process: rss ") != std::string::npos && probe.find("\ncgroup: ") != std::string::npos &&
           probe.find("\naccess: as uid ") != std::string::npos);
    ok("busy while the copy shows", b->mirror->busy());
    bool phone_lines = false;
    for (size_t i = 0; i != std::string::npos && i < probe.size(); i = probe.find('\n', i), i = i == std::string::npos ? i : i + 1)
        phone_lines = phone_lines || probe.compare(i, 4, "rtp:") == 0 || probe.compare(i, 9, "counters:") == 0 ||
                      probe.compare(i, 9, "pictures:") == 0;
    ok("probe.txt's section: the producer's lines marked as the copy's (mirror rtp:, mirror fifo:), none read as the "
       "phone's rtp:, counters: or pictures:",
       !phone_lines && probe.find("\nmirror rtp: packets=") != std::string::npos &&
           probe.find("\nmirror fifo: reading ") != std::string::npos);
    b->mark();
    b->mirror->minute(minute0 + 120000);
    ok("the minute line while the copy shows: the grabber in it", b->logged("mirror: in the last minute") &&
                                                                     b->logged("; grabber pid "));

    /* ---- CarPlay leaves, and comes back within the hold ---- */
    const unsigned starts = b->mirror->grab().starts();
    b->mark();
    b->set_screen(false);
    const bool back = b->run(1000, [&] { return b->feeds->cluster_source() == Source::Phone; });
    ok("CarPlay leaves: the phone's map within a read of the connection, waiting (other), the grabber held: " +
           b->state(),
       back && b->state() == "waiting/other" && b->mirror->grab().alive() &&
           b->logged("mirror: off the cluster (CarPlay left the screen)"));
    b->run(1000);
    b->set_screen(true);
    const bool again = b->run(5000, [&] { return b->showing(); });
    ok("CarPlay back within the hold: the copy again, the same grabber",
       again && b->mirror->grab().starts() == starts && b->mirror->grab().failures() == 0);

    /* ---- a new crop, a new rate ---- */
    const unsigned planned = b->mirror->grab().planned_restarts();
    b->mark();
    b->command("crop", "dock_right");
    bool stayed = true;
    const bool remade = b->run(6000, [&] {
        stayed = stayed && b->showing() && b->status()["mirror_state"] == "showing";
        return source_crop_text(b->mirror->crop()) == "1280x480:106,0,1088,480" && b->mirror->producer() &&
               b->mirror->producer()->last_frame_ms() >= 0 && fake_msdk::count("vpp-init 106,0,1088,480") > 0;
    });
    b->run(300, [&] {
        stayed = stayed && b->showing();
        return false;
    });
    ok("dock_right: the producer made again for 106,0,1088,480 and decoding, the grabber restarted as planned, kept",
       remade && b->mirror->grab().planned_restarts() == planned + 1 &&
           read_file(b->mc.state_file).find("mirror_crop = dock_right") != std::string::npos);
    const int restarted = b->line_of("restarted as planned"), stopped = b->line_of("mirror: producer stopped"),
              made = b->line_of("mirror: producer for a 1280x480 stream, crop"),
              started_again = b->line_of("(planned restart)");
    ok("... the old grabber gone before the producer is made again, the new grabber after it (" +
           std::to_string(restarted) + " " + std::to_string(stopped) + " " + std::to_string(made) + " " +
           std::to_string(started_again) + ")",
       restarted >= 0 && restarted < stopped && stopped < made && made < started_again);
    ok("... the copy on the cluster with its last picture throughout, never off it",
       stayed && !b->logged("mirror: off the cluster"));
    b->mark();
    stayed = true;
    b->command("fps", "5");
    b->run(300, [&] {
        stayed = stayed && b->showing();
        return false;
    });
    ok("5 frames a second: the grabber restarted with it, kept",
       b->mirror->grab().args()[2] == "--fps=5" && b->mirror->grab().planned_restarts() == planned + 2 &&
           b->status()["mirror_fps"] == "5" && read_file(b->mc.state_file).find("mirror_fps = 5") != std::string::npos);
    b->command("fps", "7");
    ok("7 frames a second refused, 5 kept", b->status()["mirror_fps"] == "5");
    b->run(3000, [&] {
        stayed = stayed && b->showing();
        return false;
    });
    ok("... the copy on the cluster throughout", stayed && !b->logged("mirror: off the cluster"));

    /* ---- the window hidden ---- */
    b->host(false);
    ok("the window hidden: the phone's map, waiting (not_hosted)",
       b->run(1500, [&] { return b->feeds->cluster_source() == Source::Phone; }) &&
           b->state() == "waiting/not_hosted");
    b->host(true);
    ok("shown again: the copy", b->run(6000, [&] { return b->showing(); }));

    /* ---- the test ---- */
    b->set_screen(false);
    b->run(1000, [&] { return b->state() == "waiting/other"; });
    b->command("test", "15");
    ok("a test: the copy without CarPlay on the screen",
       b->run(6000, [&] { return b->showing(); }) && b->status()["mirror"] == "test" &&
           b->status()["mirror_test_min"] == "15");
    ok("a test is never kept", read_file(b->mc.state_file).find("test") == std::string::npos);
    b->command("test", "0");
    ok("the test ended: the phone's map, waiting (other)",
       b->run(1500, [&] { return b->feeds->cluster_source() == Source::Phone; }) && b->state() == "waiting/other" &&
           b->status()["mirror"] == "carplay" && b->status()["mirror_test_min"] == "0");

    /* ---- off ---- */
    b->command("mode", "off");
    const bool gone = b->run(3000, [&] { return !b->mirror->grab().alive() && !b->mirror->has_producer(); });
    ok("off: the grabber stopped, then the producer; the marker removed; kept as off",
       gone && b->status()["mirror_state"] == "off" && access(marker.c_str(), F_OK) != 0 &&
           read_file(b->mc.state_file).find("mirror = off") != std::string::npos);
    b->run(1200);
    ok("off: not busy", !b->mirror->busy());
    ok("probe.txt: the render's share of a core lately",
       b->mirror->probe_report(cld::now_ms()).find("% of a core over ") != std::string::npos);

    /* ---- a crash during a copy in this boot ---- */
    b->mirror.reset();
    std::ofstream(marker) << "boot-one\n";
    std::ofstream(b->mc.state_file) << "mirror = carplay\n";
    b->set_screen(true);
    b->make_mirror();
    b->run(1500);
    ok("a marker of this boot at start: failed (crash), nothing made, the marker kept: " + b->state(),
       b->state() == "failed/crash" && !b->mirror->has_producer() && !b->mirror->grab().alive() &&
           read_file(marker) == "boot-one\n");
    b->command("mode", "carplay");
    ok("carplay chosen again: the copy", b->run(8000, [&] { return b->showing(); }) && b->mirror->held() == MirrorWhy::None);
    b->mirror.reset();
    ok("a clean exit: the grabber gone, the marker removed", access(marker.c_str(), F_OK) != 0);
    std::ofstream(marker) << "boot-zero\n";
    b->make_mirror();
    ok("another boot's marker: removed at start, not held", access(marker.c_str(), F_OK) != 0 &&
                                                                b->mirror->held() == MirrorWhy::None);

    /* ---- no grabber ---- */
    b->mirror.reset();
    MirrorConfig keep = b->mc;
    b->mc.grab.grabber = b->root + "/no-such-grabber";
    b->make_mirror();
    ok("no grabber: failed (no_grabber)", b->run(2000, [&] { return b->state() == "failed/no_grabber"; }) &&
                                               b->feeds->cluster_source() == Source::Phone);
    b->mirror.reset();
    b->mc = keep;

    /* ---- a stream of another size than asked ---- */
    b->mc.stream_w = 1600;
    b->mc.stream_h = 600;
    b->mc.grab.geometry = "1600x600";
    b->mark();
    b->make_mirror();
    ok("1600x600 asked, 1280x480 sent: the crop scaled to it, the copy on the cluster",
       b->run(10000, [&] { return b->showing() && source_crop_text(b->mirror->crop()) == "1280x480:264,118,854,362"; }) &&
           b->logged("the grabber sends 1280x480, not 1600x600"));
    b.reset();

    /* ---- a theme hosting the window from its layers, and the copy's
     * troubles while it shows (a hold of 1.5 s) ---- */
    b.reset(new Bench(fixture));
    b->mc.hold_ms = 1500;
    b->make_mirror();
    b->command("mode", "carplay");
    b->set_screen(true);
    b->theme_host(true);
    ok("a theme's layers host the window: the copy on the cluster", b->run(10000, [&] { return b->showing(); }) &&
                                                                       b->feeds->status("d").hosted);
    b->mark();
    b->theme_host(false);   /* its rebuild: layers dropped and made again */
    bool through = true;
    b->run(400, [&] {
        through = through && b->showing() && b->status()["mirror_state"] == "showing" &&
                  b->feeds->status("d").state == "showing";
        return false;
    });
    const bool unhosted = !b->feeds->status("d").hosted;
    b->theme_host(true);
    b->run(1500, [&] {
        through = through && b->showing() && b->status()["mirror_state"] == "showing";
        return false;
    });
    ok("the theme rebuilt (its layers gone 400 ms): the copy on the cluster and showing throughout, never off it, "
       "in the window again",
       through && unhosted && b->feeds->status("d").hosted && !b->logged("mirror: off the cluster"));
    b->theme_host(false);
    const int64_t gone_at = cld::now_ms();
    const bool phone_again =
        b->run(MapFeeds::kHostGraceMs + 3000, [&] { return b->feeds->cluster_source() == Source::Phone; });
    const int64_t gone_ms = cld::now_ms() - gone_at;
    b->run(300);
    ok("the theme's layers gone for good: the phone's map after kHostGraceMs (" + std::to_string(gone_ms) +
           " ms), not_hosted: " + b->state(),
       phone_again && gone_ms >= MapFeeds::kHostGraceMs - 500 && b->state() == "waiting/not_hosted" &&
           b->feeds->cluster_source() == Source::Phone);
    b->theme_host(true);
    ok("... back: the copy again", b->run(8000, [&] { return b->showing(); }));

    /* the connection tables unreadable: unknown */
    rename(b->table.c_str(), (b->table + ".away").c_str());
    ok("the connection tables unreadable while the copy shows: the phone's map, waiting (unknown)",
       b->run(2000, [&] { return b->feeds->cluster_source() == Source::Phone; }) && b->state() == "waiting/unknown");
    rename((b->table + ".away").c_str(), b->table.c_str());
    ok("... readable again: the copy again", b->run(8000, [&] { return b->showing(); }));

    /* a black picture: blank */
    fake_msdk::pattern = false;
    ok("the copy's picture black for a second: the phone's map, waiting (blank)",
       b->run(5000, [&] { return b->feeds->cluster_source() == Source::Phone; }) && b->state() == "waiting/blank");
    fake_msdk::pattern = true;
    ok("... a picture again: the copy again", b->run(8000, [&] { return b->showing(); }));

    /* the grabber exits */
    setenv("FAKE_GRABBER_MODE", "exit", 1);
    const unsigned fails = b->mirror->grab().failures();
    kill(b->mirror->grab().pid(), SIGKILL);
    const int64_t exited_at = cld::now_ms();
    ok("the grabber gone while the copy shows: the phone's map within a pass or two, retrying (exited)",
       b->run(1000, [&] { return b->feeds->cluster_source() == Source::Phone; }) && cld::now_ms() - exited_at < 600 &&
           b->state() == "retrying/exited" && b->mirror->grab().failures() == fails + 1);
    b->run(1000);
    setenv("FAKE_GRABBER_MODE", "stream", 1);
    ok("... the copy back after the pause", b->run(10000, [&] { return b->showing(); }) &&
                                            cld::now_ms() - exited_at >= 2000);

    /* the hold ends */
    const unsigned starts_before = b->mirror->grab().starts();
    b->set_screen(false);
    ok("CarPlay leaves: the phone's map, the grabber held",
       b->run(1000, [&] { return b->feeds->cluster_source() == Source::Phone; }) && b->mirror->grab().alive());
    ok("... the hold over (1.5 s): the grabber stopped, the producer kept",
       b->run(4000, [&] { return !b->mirror->grab().alive(); }) && b->mirror->has_producer() &&
           b->state() == "waiting/other");
    b->set_screen(true);
    const int64_t back_at = cld::now_ms();
    ok("CarPlay back: a new grabber, the copy after the settle",
       b->run(10000, [&] { return b->showing(); }) && b->mirror->grab().starts() == starts_before + 1 &&
           cld::now_ms() - back_at >= MirrorGate::kSettleMs);

    /* off while the copy shows */
    b->command("mode", "off");
    b->run(1);
    ok("off while the copy shows: the phone's map in the same pass, state off",
       b->feeds->cluster_source() == Source::Phone && b->status()["mirror_state"] == "off");
    b.reset();

    /* ---- map's crop by CarPlay's guiding, the zoom and the shift ---- */
    b.reset(new Bench(fixture));
    b->make_mirror();
    b->command("mode", "carplay");
    b->set_screen(true);
    b->host(true);
    ok("(the copy on the cluster, map, not guiding)", b->run(10000, [&] { return b->showing(); }));
    s = b->status();
    ok("not guiding: the free map's part (264,118,854,362 of the stream), map now free: " + s["mirror_rect"],
       source_crop_text(b->mirror->crop()) == "1280x480:264,118,854,362" && s["mirror_crop"] == "map" &&
           s["mirror_crop_now"] == "free" && s["mirror_rect"] == "396,176,1280,544");
    {
        const unsigned planned0 = b->mirror->grab().planned_restarts();
        /* until the crop is the stream's rect, a frame decoded since; when it became so */
        auto remade_to = [&](const char *crop, int64_t ms, int64_t *at, bool *stayed) {
            *at = -1;
            return b->run(ms, [&] {
                *stayed = *stayed && b->showing();
                if (*at < 0 && source_crop_text(b->mirror->crop()) == std::string("1280x480:") + crop)
                    *at = cld::now_ms();
                return *at >= 0 && b->mirror->producer() && b->mirror->producer()->last_frame_ms() >= *at;
            });
        };
        b->mark();
        b->guiding = true;
        const int64_t guided_at = cld::now_ms();
        bool stayed = true;
        int64_t remade_at = -1;
        const bool routed = remade_to("548,190,646,274", 8000, &remade_at, &stayed);
        s = b->status();
        ok("CarPlay guides: the route's part at once (" + std::to_string(remade_at - guided_at) +
               " ms), one planned restart, decoding",
           routed && remade_at - guided_at < 3000 && b->mirror->grab().planned_restarts() == planned0 + 1 &&
               fake_msdk::count("vpp-init 548,190,646,274") > 0 &&
               b->logged("mirror: CarPlay guides: the copy shows the route's part of the map (route 822,284,968,412)"));
        ok("... map now route, 822,284,968,412", s["mirror_crop_now"] == "route" && s["mirror_rect"] == "822,284,968,412" &&
                                                     s["mirror_crop"] == "map");
        ok("... the copy on the cluster with its last picture throughout", stayed && !b->logged("mirror: off the cluster"));

        /* the guiding over right after: 5 s, but 10 s between remakes */
        b->mark();
        b->guiding = false;
        const int64_t off1 = cld::now_ms();
        b->run(std::max<int64_t>(0, remade_at + 9000 - cld::now_ms()));
        ok("the guiding over at once: still the route's part 9 s after its remake (" +
               std::to_string(cld::now_ms() - off1) + " ms after the guiding, 10 s between remakes)",
           cld::now_ms() - off1 > CropAuto::kFreeAfterMs && source_crop_text(b->mirror->crop()) == "1280x480:548,190,646,274" &&
               b->mirror->grab().planned_restarts() == planned0 + 1 && b->status()["mirror_crop_now"] == "route");
        int64_t freed_at = -1;
        const bool freed = remade_to("264,118,854,362", 4000, &freed_at, &stayed);
        ok("... the free map's part 10 s after the route's remake (" + std::to_string(freed_at - remade_at) +
               " ms), one remake more",
           freed && freed_at - remade_at >= 9500 && freed_at - remade_at < 11500 &&
               b->mirror->grab().planned_restarts() == planned0 + 2 && stayed &&
               b->logged("mirror: CarPlay stopped guiding: the copy shows the map without a route (free 396,176,1280,544)"));

        /* guiding again within 10 s of that: held, then the route's */
        b->guiding = true;
        const int64_t on2 = cld::now_ms();
        b->run(std::max<int64_t>(0, freed_at + 9000 - cld::now_ms()));
        ok("guiding again within 10 s of the last remake: held (" + std::to_string(cld::now_ms() - on2) + " ms)",
           source_crop_text(b->mirror->crop()) == "1280x480:264,118,854,362" &&
               b->mirror->grab().planned_restarts() == planned0 + 2);
        int64_t routed_at = -1;
        const bool routed_again = remade_to("548,190,646,274", 4000, &routed_at, &stayed);
        ok("... the route's part 10 s after it (" + std::to_string(routed_at - freed_at) + " ms)",
           routed_again && routed_at - freed_at >= 9500 && routed_at - freed_at < 11500 &&
               b->mirror->grab().planned_restarts() == planned0 + 3 && stayed);

        /* the guiding off and on (a recalculation, a stop on the way) */
        b->mark();
        bool flapped_stayed = true;
        for (int i = 0; i < 4; i++) {
            b->guiding = false;
            b->run(1500, [&] {
                flapped_stayed = flapped_stayed && b->showing();
                return false;
            });
            b->guiding = true;
            b->run(500, [&] {
                flapped_stayed = flapped_stayed && b->showing();
                return false;
            });
        }
        ok("the guiding off for 1.5 s and on again, four times over 8 s: no remake, the route's part on",
           b->mirror->grab().planned_restarts() == planned0 + 3 &&
               source_crop_text(b->mirror->crop()) == "1280x480:548,190,646,274" && flapped_stayed &&
               b->status()["mirror_crop_now"] == "route" && !b->logged("stopped guiding"));

        /* off for good, 10 s after the last remake: the free map's 5 s later */
        b->run(std::max<int64_t>(0, routed_at + 10500 - cld::now_ms()));
        b->mark();
        b->guiding = false;
        const int64_t off_at = cld::now_ms();
        b->run(4500);
        ok("the guiding over: still the route's part 4.5 s later",
           source_crop_text(b->mirror->crop()) == "1280x480:548,190,646,274" &&
               b->mirror->grab().planned_restarts() == planned0 + 3 && b->status()["mirror_crop_now"] == "route");
        stayed = true;
        const bool freed_again = remade_to("264,118,854,362", 4000, &freed_at, &stayed);
        ok("... the free map's part 5 s after (" + std::to_string(freed_at - off_at) + " ms), one remake more",
           freed_again && freed_at - off_at >= 5000 && freed_at - off_at < 6500 &&
               b->mirror->grab().planned_restarts() == planned0 + 4 && stayed && b->logged("mirror: CarPlay stopped guiding"));
    }
    {
        /* the fine-tune: each a remake at once */
        const unsigned planned0 = b->mirror->grab().planned_restarts();
        b->mark();
        b->command("zoom", "+1");
        b->command("shift", "up");
        s = b->status();
        ok("zoom +1 and shift up: in the status at once (" + s["mirror_rect"] + ")",
           s["mirror_zoom"] == "1" && s["mirror_dy"] == "-1" && s["mirror_dx"] == "0" &&
               s["mirror_rect"] == "462,194,1148,488");
        bool stayed = true;
        const bool tuned = b->run(8000, [&] {
            stayed = stayed && b->showing();
            return source_crop_text(b->mirror->crop()) == "1280x480:308,130,766,324" && b->mirror->producer() &&
                   b->mirror->producer()->last_frame_ms() >= 0 && fake_msdk::count("vpp-init 308,130,766,324") > 0;
        });
        ok("... the producer made again for it, decoding, the copy on the cluster throughout (" +
               source_crop_text(b->mirror->crop()) + ")",
           tuned && stayed && b->mirror->grab().planned_restarts() >= planned0 + 1 &&
               b->mirror->grab().planned_restarts() <= planned0 + 2);
        ok("... kept in the state file", read_file(b->mc.state_file).find("mirror_zoom = 1\nmirror_dx = 0\nmirror_dy = -1\n") !=
                                             std::string::npos);
        ok("... logged", b->logged("mirror: zoom +1") && b->logged("mirror: shift up: +0,-1"));
        b->command("zoom", "0");
        b->command("shift", "reset");
        ok("zoom 0 and reset: the free map's part again",
           b->run(8000, [&] { return source_crop_text(b->mirror->crop()) == "1280x480:264,118,854,362" && b->showing(); }) &&
               b->status()["mirror_rect"] == "396,176,1280,544" && b->status()["mirror_zoom"] == "0" &&
               b->status()["mirror_dy"] == "0");
        b->command("zoom", "2");
        b->command("shift", "north");
        ok("other values: refused, logged, nothing changed",
           b->logged("mirror: zoom must be +1, -1 or 0") && b->logged("mirror: shift must be up, down, left, right or reset") &&
               b->status()["mirror_zoom"] == "0" && b->status()["mirror_dy"] == "0");
        /* the free map's part is at the screen's bottom already, the
         * route's reaches it at dy 1: the second to sixth step move neither */
        b->mark();
        for (int i = 0; i < 6; i++)
            b->command("shift", "down");
        s = b->status();
        ok("six steps down: one taken (the route's part moves), the free map's part at the screen's bottom as it was, "
           "five not taken and logged so (" + s["mirror_rect"] + ")",
           s["mirror_dy"] == "1" && s["mirror_rect"] == "396,176,1280,544" &&
               b->logged("mirror: shift down not taken: the part copied is at the screen's edge (+0,+1 steps)") &&
               !b->logged("must be"));
        b->command("shift", "up");
        b->command("shift", "up");
        ok("... two steps up: the second moves the free map's part 24 px higher",
           b->status()["mirror_dy"] == "-1" && b->status()["mirror_rect"] == "396,152,1280,544");
        b->command("shift", "reset");
        b->command("zoom", "+1");
        b->command("zoom", "0");
        b->command("crop", "full");
        b->command("zoom", "-1");
        ok("full at zoom 0: smaller not taken, logged so",
           b->status()["mirror_zoom"] == "0" && b->status()["mirror_rect"] == "0,0,1920,720" &&
               b->logged("mirror: zoom -1 not taken: the part copied is at the screen's edge or the scale's end (zoom +0)"));
        b->command("crop", "map");
        ok("... map again, nothing left of the steps", b->status()["mirror_rect"] == "396,176,1280,544" &&
                                                           b->status()["mirror_zoom"] == "0" && b->status()["mirror_dy"] == "0");
        b->command("crop", "map_cards");
        ok("map_cards: no choice in words, its rect",
           b->run(8000, [&] { return source_crop_text(b->mirror->crop()) == "1280x480:106,8,1092,464" && b->showing(); }) &&
               b->status()["mirror_crop_now"].empty() && b->status()["mirror_rect"] == "158,12,1638,696");
        const unsigned planned1 = b->mirror->grab().planned_restarts();
        b->guiding = true;
        b->run(2000);
        ok("... the guiding does not remake it", b->mirror->grab().planned_restarts() == planned1 &&
                                                     b->status()["mirror_crop_now"].empty());
        b->command("crop", "map");
        ok("map again while guiding: the route's part",
           b->run(8000, [&] { return source_crop_text(b->mirror->crop()) == "1280x480:548,190,646,274" && b->showing(); }) &&
               b->status()["mirror_crop_now"] == "route");
    }
    b.reset();

    /* ---- the snapshot of the centre screen beside the copy ---- */
    b.reset(new Bench(fixture));
    b->make_mirror();
    SnapshotConfig snc;
    snc.grabber = b->mc.grab.grabber;
    snc.wayland_dir = b->mc.grab.wayland_dir;
    snc.dir = b->root;
    std::unique_ptr<Snapshot> snap(new Snapshot(snc));
    b->snapshot = snap.get();
    char cwd[512];
    const std::string jpeg = std::string(getcwd(cwd, sizeof cwd) ? cwd : ".") + "/test/data/snapshot_64x32.jpg";
    setenv("FAKE_SNAPSHOT_MODE", "jpeg", 1);
    setenv("FAKE_SNAPSHOT_DATA", jpeg.c_str(), 1);
    b->set_screen(false);
    b->run(1200);
    ok("the snapshot asked (the copy off)", snap->request(cld::now_ms()));
    b->run(1500);
    ok("CarPlay not on the centre screen (6030 absent as the copy reads it): waiting, no grabber: " +
           snap->detail(cld::now_ms()),
       snap->state() == Snapshot::State::Waiting && snap->pid() < 0 &&
           snap->detail(cld::now_ms()).compare(0, 40, "waiting for CarPlay on the centre screen") == 0);
    const int64_t on_at = cld::now_ms();
    b->set_screen(true);
    int64_t taking_at = -1;
    const bool taken = b->run(8000, [&] {
        if (snap->taking() && taking_at < 0)
            taking_at = cld::now_ms();
        return snap->state() == Snapshot::State::Ok;
    });
    ok("6030 connected: taken 2 s after the copy read it so, not before (" + std::to_string(taking_at - on_at) +
           " ms), into screen.jpg",
       taken && taking_at - on_at >= 2000 && taking_at - on_at <= 3600 &&
           read_file(b->root + "/screen.jpg") == read_file(jpeg) && b->status()["mirror_state"] == "off");
    ok("... the copy off: nothing of it in the words: " + snap->detail(cld::now_ms()),
       snap->detail(cld::now_ms()).find("; copy") == std::string::npos);

    b->command("mode", "carplay");
    b->host(true);
    ok("(the copy on the cluster)", b->run(8000, [&] { return b->showing() && b->mirror->grab().alive(); }));
    {
        /* the snapshot during the copy */
        const unsigned starts0 = b->mirror->grab().starts(), fails0 = b->mirror->grab().failures(),
                       planned0 = b->mirror->grab().planned_restarts();
        const pid_t copy_pid = b->mirror->grab().pid();
        b->mark();
        ok("the copy's grabber running: the snapshot asked all the same", snap->request(cld::now_ms()) &&
                                                                              snap->state() == Snapshot::State::Waiting);
        bool both = false, stayed = true, copy_stopped = false;
        const bool done = b->run(8000, [&] {
            both = both || (snap->taking() && b->mirror->grab().alive());
            stayed = stayed && b->showing() && b->status()["mirror_state"] == "showing";
            copy_stopped = copy_stopped || !b->mirror->grab().alive();
            return snap->state() == Snapshot::State::Ok;
        });
        ok("... the copy's grabber stopped, the snapshot taken, never both at once: " + snap->detail(cld::now_ms()),
           done && copy_stopped && !both && read_file(b->root + "/screen.jpg") == read_file(jpeg));
        ok("... the copy on the cluster with its last picture throughout, never off it",
           stayed && !b->logged("mirror: off the cluster"));
        ok("... the copy's crop in the snapshot's words",
           snap->detail(cld::now_ms()).find("; copy free 396,176,1280,544") != std::string::npos);
        ok("... logged: the grabber stops for it, the snapshot's grabber after the copy's stopped",
           b->logged("mirror: the snapshot of the centre screen: the grabber stops for it") &&
               b->logged("the copy's grabber stopped for it"));
        const int64_t frames = b->mirror->producer() ? b->mirror->producer()->last_frame_ms() : -1;
        ok("... then the copy's grabber started again, as planned (no failure, not counted for the limits), new pictures",
           b->run(6000, [&] {
               return b->mirror->grab().alive() && b->mirror->grab().pid() != copy_pid && b->mirror->producer() &&
                      b->mirror->producer()->last_frame_ms() > frames;
           }) && b->mirror->grab().failures() == fails0 && b->mirror->grab().starts() == starts0 + 1 &&
               b->mirror->grab().planned_restarts() == planned0 + 1 && b->showing() &&
               b->logged("mirror: the snapshot of the centre screen is done"));
        ok("... asked again at once: taken again, the copy still on the cluster",
           snap->request(cld::now_ms()) && b->run(8000, [&] { return snap->state() == Snapshot::State::Ok; }) &&
               b->run(6000, [&] { return b->mirror->grab().alive(); }) && b->showing());
    }
    b->command("mode", "off");
    ok("(the copy off, its grabber gone)", b->run(3000, [&] { return !b->mirror->grab().alive(); }));
    setenv("FAKE_SNAPSHOT_DELAY", "1", 1);
    ok("asked again: taken at once (6030 connected for long)",
       snap->request(cld::now_ms()) && b->run(1000, [&] { return snap->taking(); }));
    const unsigned copy_starts = b->mirror->grab().starts(), copy_fails = b->mirror->grab().failures();
    b->command("mode", "carplay");
    bool never_both = true;
    const bool snapped = b->run(6000, [&] {
        never_both = never_both && !(snap->taking() && b->mirror->grab().alive());
        return snap->state() == Snapshot::State::Ok;
    });
    ok("the copy chosen while the snapshot's grabber runs: the copy's held back, never both at once, the snapshot ok",
       snapped && never_both && b->mirror->grab().starts() == copy_starts);
    ok("... then the copy's grabber started, no failure, the copy on the cluster",
       b->run(8000, [&] { return b->showing(); }) && b->mirror->grab().starts() == copy_starts + 1 &&
           b->mirror->grab().failures() == copy_fails);
    unsetenv("FAKE_SNAPSHOT_DELAY");
    b->snapshot = nullptr;
    snap.reset();
    b.reset();

    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
