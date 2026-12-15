// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-15, DrStranger: the main-screen reading for the snapshot, the grabber held back while one is taken.
// 2026-12-15, DrStranger: map's crop by CarPlay's guiding, the fine-tune commands, a remake for every new rect,
// the new status fields; the grabber stopped for a snapshot taken during the copy, the copy's crop for its words.
// 2026-12-15, DrStranger: a zoom or shift step held at the screen's edge logged as such; map's switch logged only
// while the copy is on.
#include "mirror.h"

#include <grp.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>

#include "control.h"
#include "log.h"
#include "picture_pace.h"

namespace woc {

namespace {

const size_t kDetailMax = 200;   /* mirror_detail */

MirrorScreen screen_of(AltScreen::State s)
{
    return s == AltScreen::Connected ? MirrorScreen::CarPlay : s == AltScreen::Absent ? MirrorScreen::Other
                                                                                      : MirrorScreen::Unknown;
}

const char *screen_words(MirrorScreen s)
{
    return s == MirrorScreen::CarPlay ? "connected" : s == MirrorScreen::Other ? "absent" : "not readable";
}

/* text cut to at most n bytes, not inside a UTF-8 character */
std::string cut(const std::string &text, size_t n)
{
    if (text.size() <= n)
        return text;
    size_t end = n;
    while (end > 0 && ((unsigned char)text[end] & 0xc0) == 0x80)
        end--;
    return text.substr(0, end);
}

std::string first_line(const std::string &path)
{
    std::ifstream f(path);
    std::string line;
    std::getline(f, line);
    return line;
}

/* A byte count from a cgroup file in kB, "max" as it is, "?" unread. */
std::string kb_of(const std::string &path)
{
    const std::string v = first_line(path);
    if (v.empty())
        return "?";
    char *end = nullptr;
    const unsigned long long n = std::strtoull(v.c_str(), &end, 10);
    if (*end)
        return v;
    if (n >= (1ull << 62))
        return "none";   /* cgroup v1's "no limit" */
    return std::to_string(n / 1024) + " kB";
}

/* The render's cgroup: its memory and tasks against their limits, from
 * /proc/self/cgroup (v1's memory and pids hierarchies, or v2's). */
std::string cgroup_report()
{
    std::ifstream f("/proc/self/cgroup");
    std::string line, mem, pids, unified;
    while (std::getline(f, line)) {
        const size_t a = line.find(':'), b = a == std::string::npos ? a : line.find(':', a + 1);
        if (b == std::string::npos)
            continue;
        const std::string ctl = "," + line.substr(a + 1, b - a - 1) + ",", path = line.substr(b + 1);
        if (ctl == ",,")
            unified = path;
        if (ctl.find(",memory,") != std::string::npos)
            mem = path;
        if (ctl.find(",pids,") != std::string::npos)
            pids = path;
    }
    std::string r = "cgroup: ";
    if (!mem.empty()) {
        const std::string d = "/sys/fs/cgroup/memory" + mem + "/memory.";
        r += "memory " + kb_of(d + "usage_in_bytes") + ", at most " + kb_of(d + "max_usage_in_bytes") + ", limit " +
             kb_of(d + "limit_in_bytes") + " (" + mem + ")";
    } else if (!unified.empty()) {
        const std::string d = "/sys/fs/cgroup" + unified + "/memory.";
        r += "memory " + kb_of(d + "current") + ", at most " + kb_of(d + "peak") + ", limit " + kb_of(d + "max") + " (" +
             unified + ")";
    } else {
        r += "memory not readable";
    }
    const std::string p = !pids.empty() ? "/sys/fs/cgroup/pids" + pids + "/pids." : !unified.empty() ? "/sys/fs/cgroup" + unified + "/pids." : "";
    const std::string now = p.empty() ? "" : first_line(p + "current"), max = p.empty() ? "" : first_line(p + "max");
    r += "; tasks " + (now.empty() ? std::string("?") : now) + " of " + (max.empty() ? std::string("?") : max) + "\n";
    return r;
}

/* Each line of text with prefix before it. */
std::string prefixed(const std::string &text, const char *prefix)
{
    std::string r;
    size_t at = 0;
    while (at < text.size()) {
        const size_t nl = text.find('\n', at);
        const size_t end = nl == std::string::npos ? text.size() : nl + 1;
        r += prefix + text.substr(at, end - at);
        at = end;
    }
    return r;
}

std::string group_name(gid_t gid)
{
    struct group gr, *found = nullptr;
    char buf[1024];
    if (getgrgid_r(gid, &gr, buf, sizeof buf, &found) == 0 && found)
        return std::string(found->gr_name) + "(" + std::to_string((unsigned long)gid) + ")";
    return std::to_string((unsigned long)gid);
}

}  // namespace

MirrorConfig mirror_config(const cld::Config &cfg, const VideoConfig &phone)
{
    MirrorConfig m;
    m.fifo = cfg.str("mirror_fifo");
    m.state_file = cfg.str("mirror_state_file");
    m.mode = cfg.str("mirror");
    m.crop = cfg.str("mirror_crop");
    m.fps = (unsigned)cfg.num("mirror_fps");
    unsigned w = 0, h = 0;
    if (cfg.size("mirror_geometry", &w, &h)) {
        m.stream_w = w;
        m.stream_h = h;
    }
    m.grab.grabber = cfg.str("mirror_grabber");
    m.grab.wayland_dir = cfg.str("mirror_wayland_dir");
    m.grab.fifo = m.fifo;
    m.grab.geometry = std::to_string(m.stream_w) + "x" + std::to_string(m.stream_h);
    m.grab.fps = m.fps;
    m.grab.bitrate = cfg.str("mirror_bitrate");
    m.grab.nice = (int)cfg.num("mirror_nice");
    m.grab.first_bytes_ms = cfg.num("mirror_first_bytes_ms");
    m.grab.quiet_ms = cfg.num("mirror_quiet_ms");
    m.grab.decode_ms = cfg.num("mirror_decode_ms");
    m.screen_port = (uint16_t)cfg.num("mirror_screen_port");
    m.screen_uid = (uint32_t)cfg.num("alt_screen_uid");
    m.settle_ms = cfg.num("mirror_settle_ms");
    m.hold_ms = cfg.num("mirror_hold_ms");
    m.au_flush_ms = (int)cfg.num("mirror_au_flush_ms");
    m.pipe_bytes = (int)cfg.num("mirror_pipe_kb") * 1024;
    m.test_min = (unsigned)cfg.num("mirror_test_min");
    m.video = phone;
    return m;
}

Mirror::Mirror(const MirrorConfig &cfg)
    : cfg_(cfg), setting_(cfg.mode, cfg.crop, cfg.fps, cfg.state_file, cfg.test_min),
      alt_(cfg.screen_port, cfg.screen_uid, cfg.tcp_tables), gate_(cfg.settle_ms, cfg.hold_ms), stream_w_(cfg.stream_w),
      stream_h_(cfg.stream_h)
{
    ScreenGrabConfig g = cfg.grab;
    g.fifo = cfg.fifo;
    g.fps = setting_.fps();
    grab_.reset(new ScreenGrab(g));
    boot_id_ = MirrorSetting::read_boot_id(cfg.boot_id_path);
    if (setting_.crashed_this_boot(boot_id_))
        held_ = MirrorWhy::Crash;
    log_info("mirror: the copy of the centre screen %s, crop %s, %u frames a second; %s into %s, when CarPlay is on "
             "the centre screen (its connection on %u) and the map in a theme's window",
             mirror_mode_name(setting_.mode()), setting_.crop().c_str(), setting_.fps(), g.grabber.c_str(),
             g.fifo.c_str(), (unsigned)cfg.screen_port);
}

Mirror::~Mirror()
{
    /* the grabber first: it writes into the producer's FIFO */
    grab_.reset();
    producer_.reset();
    if (held_ != MirrorWhy::Crash)
        setting_.clear_running();
}

void Mirror::poll_fds(std::vector<pollfd> *fds) const
{
    if (producer_ && producer_->ready_fd() >= 0)
        fds->push_back(pollfd{producer_->ready_fd(), POLLIN, 0});
}

void Mirror::read_screen(int64_t now_ms, bool deciding)
{
    if (screen_read_ms_ >= 0 && now_ms - screen_read_ms_ < (deciding ? 250 : 1000))
        return;
    screen_read_ms_ = now_ms;
    std::vector<uint16_t> ports;
    const AltScreen::State s = alt_.read(&ports);
    const MirrorScreen m = cfg_.screen_port ? screen_of(s) : MirrorScreen::Unknown;
    const bool changed = !screen_read_ || m != screen_;
    if (changed && m == MirrorScreen::CarPlay)
        screen_connected_++;
    if (changed && m == MirrorScreen::Other)
        screen_absent_++;
    /* every change of the connection; carplay's other ports (its own
     * connections out among them) at most once a minute */
    if (changed || (ports != ports_ && (ports_logged_ms_ < 0 || now_ms - ports_logged_ms_ >= 60000))) {
        log_info("mirror: CarPlay's main-screen connection (%u): %s; carplay's connections on %s", (unsigned)cfg_.screen_port,
                 cfg_.screen_port ? screen_words(m) : "not read (mirror_screen_port 0)", ports_text(ports).c_str());
        ports_logged_ms_ = now_ms;
    }
    if (changed)
        screen_since_ms_ = now_ms;
    screen_ = m;
    ports_ = ports;
    screen_read_ = true;
}

SnapshotScreen Mirror::snapshot_screen() const
{
    SnapshotScreen s;
    s.read = cfg_.screen_port != 0;
    s.carplay = s.read && screen_ == MirrorScreen::CarPlay;
    s.since_ms = screen_since_ms_;
    /* what the copy shows, while it is on (a test included) */
    if (setting_.mode() != MirrorMode::Off || testing_)
        s.copy = setting_.context(auto_.route());
    return s;
}

bool Mirror::make_producer(int64_t now_ms)
{
    VideoConfig vc = cfg_.video;   /* the phone's decode size, rounding, GPU copy and render node */
    vc.name = "mirror";
    vc.fifo_path = cfg_.fifo;
    vc.carplay_group.clear();      /* the grabber runs as the render: 0620 of its own */
    vc.udp_port = 0;
    vc.avb_stream.clear();
    vc.picture_fps = 0;
    vc.freeze = FreezeConfig();
    vc.freeze.ms = 0;              /* never frozen: a still screen is no failure */
    vc.freeze.blank_ms = 1000;     /* black for a second: off the cluster */
    vc.au_flush_ms = cfg_.au_flush_ms;
    vc.pipe_bytes = cfg_.pipe_bytes;
    vc.drop_corrupted = true;
    made_rect_ = setting_.rect(auto_.route());
    if (const char *why = setting_.crop_for(stream_w_, stream_h_, &crop_, &crop_off_pct_, auto_.route()))
        log_warn("mirror: the crop %s cannot be used in a %ux%u stream: %s; the whole picture instead",
                 setting_.context(auto_.route()).c_str(), stream_w_, stream_h_, why);
    vc.src_crop = crop_;
    try {
        producer_.reset(new VideoProducer(vc));
    } catch (const std::exception &e) {
        producer_.reset();
        held_ = MirrorWhy::Resources;
        log_warn("mirror: the copy's producer cannot start: %s; the copy stays off until it is chosen again", e.what());
        return false;
    }
    producers_made_++;
    taken_ms_ = -1;
    rate_since_ms_ = now_ms;
    rate_pictures_ = pictures_;
    log_info("mirror: producer for a %ux%u stream, %s, into %ux%u (%s: %s)", stream_w_, stream_h_,
             crop_.enabled() ? ("crop " + source_crop_text(crop_)).c_str() : "the whole picture", vc.tex_width,
             vc.tex_height, setting_.crop().c_str(), setting_.context(auto_.route()).c_str());
    return true;
}

void Mirror::drop_producer()
{
    if (!producer_)
        return;
    producer_.reset();
    taken_ms_ = -1;
    log_info("mirror: producer stopped");
}

void Mirror::remake(int64_t now_ms, const char *why)
{
    log_info("mirror: %s: the producer made again%s", why,
             grab_->alive() ? " once the grabber, restarted, is gone" : "");
    if (grab_->alive())
        grab_->restart(now_ms);
    swap_due_ = true;
}

void Mirror::tick(int64_t now_ms, MapFeeds *feeds, bool guiding)
{
    const MirrorMode mode = setting_.mode_now(now_ms);
    if (testing_ && !setting_.testing(now_ms))
        log_info("mirror: the test is over; the copy is %s", mirror_mode_name(setting_.mode()));
    testing_ = setting_.testing(now_ms);
    const bool cluster_on = feeds->cluster() != nullptr;
    const bool hosted = feeds->cluster_hosted_shown();
    watching_ = mode != MirrorMode::Off && held_ == MirrorWhy::None && cluster_on && hosted;
    read_screen(now_ms, watching_ && mode == MirrorMode::CarPlay);

    /* map's choice: the route's part while CarPlay guides, the free map's 5 s
     * after it stops; a switch that makes the producer again at least
     * CropAuto::kGapMs after the last (none made yet: at once). Followed
     * while the copy is off too (its first rect right when it is chosen),
     * logged only while it is on or its producer still is: no copy, no
     * line in the owner's logs on every route */
    const bool by_route = setting_.crop() == "map";
    if (auto_.tick(guiding, now_ms, by_route && producer_ ? remade_ms_ : -1) && by_route &&
        (mode != MirrorMode::Off || producer_))
        log_info("mirror: %s: the copy shows %s (%s)", guiding ? "CarPlay guides" : "CarPlay stopped guiding",
                 auto_.route() ? "the route's part of the map" : "the map without a route",
                 setting_.context(auto_.route()).c_str());

    /* The producer, for any mode but off and before the grabber can start;
     * made again for a new rect (a crop, a zoom or a shift chosen, map's
     * choice switched), or for a stream of another size than the crop is
     * for (the grabber did not scale as asked). */
    if (producer_ && !swap_due_ && setting_.rect(auto_.route()) != made_rect_) {
        const std::string why = "the crop now " + setting_.context(auto_.route());
        remake(now_ms, why.c_str());
        remade_ms_ = now_ms;
    }
    /* made again once the grabber is gone, so none of its stream reaches
     * the new decoder; a copy on the cluster stays there meanwhile with the
     * old producer's last picture, until the new one's first */
    if (swap_due_ && (!producer_ || !grab_->alive())) {
        swap_due_ = false;
        if (producer_ && gate_.active()) {
            bridge_taken_ms_ = taken_ms_;
            bridge_until_ms_ = now_ms + cfg_.grab.first_bytes_ms + cfg_.grab.decode_ms;
        }
        drop_producer();
    }
    uint32_t seq_w = 0, seq_h = 0;
    if (producer_ && producer_->sequence(&seq_w, &seq_h) && (seq_w != stream_w_ || seq_h != stream_h_)) {
        char why[96];
        std::snprintf(why, sizeof why, "the grabber sends %ux%u, not %ux%u: the crop scaled to it", seq_w, seq_h, stream_w_,
                      stream_h_);
        stream_w_ = seq_w;
        stream_h_ = seq_h;
        remake(now_ms, why);
    }
    const bool want_producer = mode != MirrorMode::Off && held_ == MirrorWhy::None;
    if (want_producer && !producer_)
        make_producer(now_ms);
    else if (!want_producer && producer_ && !grab_->alive())
        drop_producer();

    /* the copy's newest picture: to the cluster while it shows the copy,
     * aside for the switch otherwise (map_feeds.h) */
    uint64_t id = 0;
    bool same = false;
    if (producer_ && producer_->take(&frame_, &id, &same)) {
        taken_ms_ = now_ms;
        if (same) {
            feeds->repeat(Source::Mirror, id, now_ms);
        } else {
            feeds->offer(Source::Mirror, &frame_, id, now_ms);
            pictures_++;
        }
    }

    /* its stream is there while the grabber is: its frames are this
     * grabber's (FreezeWatch::live) */
    const GrabState gs = grab_->state();
    live_ = producer_ && (gs == GrabState::Starting || gs == GrabState::Running);
    VideoProducer::StreamState st;
    if (producer_)
        st = producer_->update_live(live_, now_ms);
    /* a producer made again under a copy on the cluster: the old one's last
     * picture stands until the new one has one (or a grabber stops) */
    Picture picture = st.picture;
    int64_t taken = taken_ms_;
    if (bridge_until_ms_ >= 0) {
        if (!producer_ || st.picture != Picture::None || gs != GrabState::Running || now_ms >= bridge_until_ms_ ||
            mode == MirrorMode::Off) {
            if (st.picture == Picture::None)
                log_info("mirror: the new producer has no picture yet: the copy's last one no longer held");
            bridge_until_ms_ = -1;
        } else {
            picture = Picture::Shown;
            taken = bridge_taken_ms_;
        }
    }

    MirrorGate::Input in;
    in.mode = mode;
    in.screen = screen_;
    in.cluster_on = cluster_on;
    in.hosted_shown = hosted;
    in.held = held_;
    in.grab = gs;
    in.grab_why = grab_->why();
    in.picture = picture;
    in.taken_ms = taken;
    const int turned = gate_.tick(in, now_ms);
    if (turned > 0) {
        on_since_ms_ = now_ms;
        log_info("mirror: on the cluster");
    } else if (turned < 0) {
        if (on_since_ms_ >= 0)
            on_total_ms_ += now_ms - on_since_ms_;
        on_since_ms_ = -1;
        const MirrorWhy w = gate_.off_why();
        std::string words;
        switch (w) {
        case MirrorWhy::None: words = mode == MirrorMode::Off ? "the copy is off" : "no picture"; break;
        case MirrorWhy::Other: words = "CarPlay left the screen"; break;
        case MirrorWhy::Unknown: words = "what the centre screen shows cannot be told"; break;
        case MirrorWhy::NotHosted: words = "the map is not in a theme's window"; break;
        case MirrorWhy::ClusterOff: words = "the map on the cluster is off"; break;
        case MirrorWhy::Blank: words = "blank"; break;
        default:
            words = std::string(mirror_why_name(w)) +
                    (grab_->last_failure().empty() ? std::string() : ": " + grab_->last_failure());
            break;
        }
        log_info("mirror: off the cluster (%s)", words.c_str());
    }
    if (gate_.state() != last_state_ || gate_.why() != last_why_) {
        if (gate_.state() != MirrorState::Showing)
            log_info("mirror: %s%s%s%s", mirror_state_name(gate_.state()), gate_.why() != MirrorWhy::None ? " (" : "",
                     mirror_why_name(gate_.why()), gate_.why() != MirrorWhy::None ? ")" : "");
        last_state_ = gate_.state();
        last_why_ = gate_.why();
    }

    /* the snapshot of the centre screen due or taken: a running grabber
     * stops as a planned restart (the copy keeps its last picture, its state
     * running), none starts until it is done */
    if (hold_grabber_ != held_for_snapshot_) {
        held_for_snapshot_ = hold_grabber_;
        if (hold_grabber_)
            log_info("mirror: the snapshot of the centre screen: %s", grab_->alive()
                                                                         ? "the grabber stops for it, the copy keeps its last picture"
                                                                         : "no grabber started meanwhile");
        else
            log_info("mirror: the snapshot of the centre screen is done: the grabber may start again");
    }
    if (hold_grabber_ && grab_->alive())
        grab_->restart(now_ms);   /* once: nothing while it stops */

    /* the grabber: only while the gate wants it and its FIFO is read */
    grab_->tick(now_ms, gate_.want_grabber() && producer_, producer_ ? producer_->fifo_bytes() : 0,
                producer_ ? producer_->last_frame_ms() : -1, !swap_due_ && !hold_grabber_);
    if (grab_->alive())
        grab_minute_ = true;
    if (render_cpu_.ms < 0 || now_ms - render_cpu_.ms >= ScreenGrab::kCpuSampleMs) {
        ProcStats ps;
        if (read_proc_stats(getpid(), &ps))
            render_cpu_.sample(getpid(), ps.cpu_s, now_ms, ScreenGrab::kCpuSampleMs);
    }
    /* the crash marker while one runs; one found at start stays until the
     * copy is chosen again */
    if (grab_->alive())
        setting_.mark_running(boot_id_);
    else if (held_ != MirrorWhy::Crash)
        setting_.clear_running();

    if (producer_) {
        producer_->set_pictures(gate_.want_pictures() && feeds->wants_frames(Source::Mirror));
        producer_->set_picture_fps(feeds->unseen(Source::Mirror) ? kUnseenFps : 0);
        feeds->set_stream(Source::Mirror, live_, st.frozen, picture);
        feeds->set_picture_coming(Source::Mirror, producer_->picture_pending());
        producer_->retry_sources(now_ms);
    } else {
        feeds->set_stream(Source::Mirror, false, false, Picture::None);
        feeds->set_picture_coming(Source::Mirror, false);
    }
    feeds->set_cluster_source(gate_.active() ? Source::Mirror : Source::Phone, now_ms);

    /* new pictures a second, over a second at least */
    if (rate_since_ms_ < 0 || now_ms < rate_since_ms_) {
        rate_since_ms_ = now_ms;
        rate_pictures_ = pictures_;
    } else if (now_ms - rate_since_ms_ >= 1000) {
        const int64_t span = now_ms - rate_since_ms_;
        rate_ = (unsigned)(((pictures_ - rate_pictures_) * 1000 + (uint64_t)span / 2) / (uint64_t)span);
        rate_since_ms_ = now_ms;
        rate_pictures_ = pictures_;
    }
}

void Mirror::on_command(const std::map<std::string, std::string> &msg, int64_t now_ms)
{
    bool any = false, known = false;
    auto value = [&msg](const char *key) -> const std::string * {
        const auto it = msg.find(key);
        return it == msg.end() ? nullptr : &it->second;
    };
    if (const std::string *v = value("mode")) {
        known = true;
        if (setting_.set_mode(*v)) {
            any = true;
            if (held_ != MirrorWhy::None)
                log_info("mirror: %s chosen again: no longer held off (%s)", v->c_str(), mirror_why_name(held_));
            else
                log_info("mirror: %s chosen", v->c_str());
            held_ = MirrorWhy::None;
        } else {
            log_warn("mirror: mode must be off or carplay, not \"%s\"", v->c_str());
        }
    }
    if (const std::string *v = value("test")) {
        known = true;
        if (setting_.set_test(*v, now_ms)) {
            any = true;
            if (*v != "0")
                held_ = MirrorWhy::None;
        } else {
            log_warn("mirror: test must be 0 or the minutes (1-60), not \"%s\"", v->c_str());
        }
    }
    /* a new rect makes the producer again at the next tick */
    if (const std::string *v = value("crop")) {
        known = true;
        if (setting_.set_crop(*v)) {
            any = true;
            log_info("mirror: crop %s: %s", setting_.crop().c_str(), setting_.context(auto_.route()).c_str());
        } else {
            log_warn("mirror: crop must be map, map_route, map_free, map_cards, full, dock_left, dock_right or X,Y,W,H "
                     "(even, inside 1920x720), not \"%s\"",
                     v->c_str());
        }
    }
    /* a step that would move nothing (the screen's edge, the scale's end)
     * is not taken: logged, the numbers kept (mirror_setting.h) */
    if (const std::string *v = value("zoom")) {
        known = true;
        bool held = false;
        if (!setting_.set_zoom(*v, &held)) {
            log_warn("mirror: zoom must be +1, -1 or 0, not \"%s\"", v->c_str());
        } else if (held) {
            log_info("mirror: zoom %s not taken: the part copied is at the screen's edge or the scale's end "
                     "(zoom %+d): %s",
                     v->c_str(), setting_.zoom(), setting_.context(auto_.route()).c_str());
        } else {
            any = true;
            log_info("mirror: zoom %+d (the part copied %.2f of the crop's): %s", setting_.zoom(),
                     std::pow(0.9, setting_.zoom()), setting_.context(auto_.route()).c_str());
        }
    }
    if (const std::string *v = value("shift")) {
        known = true;
        bool held = false;
        const bool taken = setting_.set_shift(*v, &held);
        if (taken && held) {
            log_info("mirror: shift %s not taken: the part copied is at the screen's edge (%+d,%+d steps): %s",
                     v->c_str(), setting_.dx(), setting_.dy(), setting_.context(auto_.route()).c_str());
        } else if (taken) {
            any = true;
            log_info("mirror: shift %s: %+d,%+d steps of %u,%u px: %s", v->c_str(), setting_.dx(), setting_.dy(),
                     (unsigned)MirrorSetting::kStepX, (unsigned)MirrorSetting::kStepY,
                     setting_.context(auto_.route()).c_str());
        } else {
            log_warn("mirror: shift must be up, down, left, right or reset, not \"%s\"", v->c_str());
        }
    }
    if (const std::string *v = value("fps")) {
        known = true;
        const unsigned before = setting_.fps();
        if (setting_.set_fps(*v)) {
            any = true;
            log_info("mirror: %u frames a second", setting_.fps());
            grab_->set_fps(setting_.fps());
            if (setting_.fps() != before && grab_->alive())
                grab_->restart(now_ms);
        } else {
            log_warn("mirror: fps must be 5, 10 or 15, not \"%s\"", v->c_str());
        }
    }
    if (!known)
        log_warn("mirror: a command with none of mode, test, crop, fps, zoom or shift");
    /* the grabber may start again at once */
    if (any)
        grab_->reset_failures();
}

bool Mirror::busy() const
{
    return watching_ || gate_.needed() || grab_->busy() || swap_due_;
}

std::string Mirror::detail(int64_t now_ms) const
{
    char b[160];
    std::snprintf(b, sizeof b, "%u %s (connected %u, absent %u times); carplay ports %s", (unsigned)cfg_.screen_port,
                  screen_words(screen_), screen_connected_, screen_absent_, ports_text(ports_).c_str());
    std::string d = b;
    uint32_t w = 0, h = 0;
    if (producer_ && producer_->sequence(&w, &h))
        d += "; stream " + std::to_string(w) + "x" + std::to_string(h);
    if (crop_.enabled())
        d += "; crop " + std::to_string(crop_.x) + "," + std::to_string(crop_.y) + "," + std::to_string(crop_.w) + "," +
             std::to_string(crop_.h);
    d += "; " + grab_->detail(now_ms);
    return cut(d, kDetailMax);
}

std::string Mirror::status_fields(int64_t now_ms, const std::string &source) const
{
    return ",\"source\":" + json_escape(source) + ",\"mirror\":" + json_escape(setting_.mode_name(now_ms)) +
           ",\"mirror_state\":" + json_escape(mirror_state_name(gate_.state())) +
           ",\"mirror_why\":" + json_escape(mirror_why_name(gate_.why())) +
           ",\"mirror_screen\":" + json_escape(mirror_screen_name(screen_)) +
           ",\"mirror_crop\":" + json_escape(setting_.crop()) +
           ",\"mirror_crop_now\":" + json_escape(setting_.crop_now(auto_.route())) +
           ",\"mirror_rect\":" + json_escape(screen_rect_text(setting_.rect(auto_.route()))) +
           ",\"mirror_zoom\":" + std::to_string(setting_.zoom()) + ",\"mirror_dx\":" + std::to_string(setting_.dx()) +
           ",\"mirror_dy\":" + std::to_string(setting_.dy()) + ",\"mirror_fps\":" + std::to_string(setting_.fps()) +
           ",\"mirror_rate\":" + std::to_string(rate_) +
           ",\"mirror_test_min\":" + std::to_string(setting_.test_left_min(now_ms)) +
           ",\"mirror_retry_s\":" + std::to_string(grab_->retry_s(now_ms)) + ",\"mirror_detail\":" + json_escape(detail(now_ms));
}

std::string Mirror::access_report(int64_t now_ms) const
{
    /* the groups and modes change only with an update: once a minute */
    if (access_ms_ >= 0 && now_ms - access_ms_ < 60000 && now_ms >= access_ms_)
        return access_;
    access_ms_ = now_ms;
    std::string r = "access: as uid " + std::to_string((unsigned long)geteuid()) + ", groups " + group_name(getegid());
    const int n = getgroups(0, nullptr);
    std::vector<gid_t> groups(n > 0 ? (size_t)n : 0);
    if (n > 0 && getgroups(n, groups.data()) == n)
        for (gid_t g : groups)
            if (g != getegid())
                r += " " + group_name(g);
    const std::string socket = cfg_.grab.wayland_dir + "/wayland-0";
    r += "; " + socket + ": " + (access(socket.c_str(), R_OK | W_OK) == 0 ? std::string("read and write") : std::strerror(errno));
    struct stat st;
    if (stat(cfg_.grab.grabber.c_str(), &st) == 0) {
        char b[160];
        std::snprintf(b, sizeof b, "; %s: mode %04o, owner %lu:%lu%s%s%s", cfg_.grab.grabber.c_str(),
                      (unsigned)(st.st_mode & 07777), (unsigned long)st.st_uid, (unsigned long)st.st_gid,
                      st.st_mode & S_ISUID ? ", setuid" : "", st.st_mode & S_ISGID ? ", setgid" : "",
                      access(cfg_.grab.grabber.c_str(), X_OK) == 0 ? "" : ", not executable here");
        r += b;
    } else {
        r += "; " + cfg_.grab.grabber + ": " + std::strerror(errno);
    }
    access_ = r + "\n";
    return access_;
}

std::string Mirror::probe_report(int64_t now_ms) const
{
    std::string r = "--- mirror\n";
    char b[512];
    std::snprintf(b, sizeof b,
                  "mirror: %s (chosen %s), %s%s%s%s, %u frames a second, crop %s: %s (zoom %+d, shift %+d,%+d), held "
                  "%s, test %u min left\n",
                  setting_.mode_name(now_ms), mirror_mode_name(setting_.mode()), mirror_state_name(gate_.state()),
                  gate_.why() != MirrorWhy::None ? " (" : "", mirror_why_name(gate_.why()),
                  gate_.why() != MirrorWhy::None ? ")" : "", setting_.fps(), setting_.crop().c_str(),
                  setting_.context(auto_.route()).c_str(), setting_.zoom(), setting_.dx(), setting_.dy(),
                  held_ == MirrorWhy::None ? "no" : mirror_why_name(held_), setting_.test_left_min(now_ms));
    r += b;
    std::snprintf(b, sizeof b, "screen: CarPlay's main-screen connection (%u): %s, connected %u times, absent %u; "
                  "carplay's connections on %s\n",
                  (unsigned)cfg_.screen_port, screen_words(screen_), screen_connected_, screen_absent_,
                  ports_text(ports_).c_str());
    r += b;
    const int64_t on_ms = on_total_ms_ + (on_since_ms_ >= 0 ? now_ms - on_since_ms_ : 0);
    std::snprintf(b, sizeof b,
                  "gate: needed %d, grabber wanted %d, pictures wanted %d, on the cluster %d (%lld s in all), needed "
                  "since %lld ms ago, the last picture taken %lld ms ago, %u pictures a second\n",
                  gate_.needed(), gate_.want_grabber(), gate_.want_pictures(), gate_.active(), (long long)(on_ms / 1000),
                  gate_.opened_ms() >= 0 ? (long long)(now_ms - gate_.opened_ms()) : -1LL,
                  taken_ms_ >= 0 ? (long long)(now_ms - taken_ms_) : -1LL, rate_);
    r += b;
    r += grab_->report(now_ms);
    uint32_t w = 0, h = 0;
    std::snprintf(b, sizeof b,
                  "producer: %s, made %u times, for a %ux%u stream, %s (%+.1f %% across against a %ux%u window)%s\n",
                  producer_ ? "up" : "none", producers_made_, stream_w_, stream_h_,
                  crop_.enabled() ? ("crop " + source_crop_text(crop_)).c_str() : "the whole picture", crop_off_pct_,
                  (unsigned)MirrorSetting::kViewW, (unsigned)MirrorSetting::kViewH,
                  producer_ && producer_->sequence(&w, &h)
                      ? (", the SPS " + std::to_string(w) + "x" + std::to_string(h)).c_str()
                      : "");
    r += b;
    if (producer_) {
        /* the producer's own lines (rtp:, counters: ...) marked as the copy's:
         * probe.txt's readers take those without as the phone's */
        r += prefixed(producer_->probe_report(), "mirror ");
        std::snprintf(b, sizeof b, "corrupted pictures held back: %llu; %s\n",
                      (unsigned long long)producer_->corrupted_hidden(), producer_->decode_status().c_str());
        r += b;
    }
    ProcStats ps;
    read_proc_stats(getpid(), &ps);
    const std::string share = render_cpu_.text();
    std::snprintf(b, sizeof b, "render process: rss %ld kB, threads %ld, cpu %.2f s%s%s\n", ps.rss_kb, ps.threads,
                  ps.cpu_s, share.empty() ? "" : ", ", share.c_str());
    r += b;
    r += cgroup_report();
    r += access_report(now_ms);
    return r;
}

void Mirror::minute(int64_t now_ms)
{
    if (minute_ms_ < 0)
        minute_ms_ = now_ms;
    if (now_ms - minute_ms_ < 60000)
        return;
    minute_ms_ = now_ms;
    const int64_t on_ms = on_total_ms_ + (on_since_ms_ >= 0 ? now_ms - on_since_ms_ : 0);
    const int64_t on_minute = on_ms - on_logged_ms_;
    on_logged_ms_ = on_ms;
    const bool grabber_up = grab_minute_ || grab_->alive();
    grab_minute_ = false;
    /* a start, a failure, a planned restart or a decode error since the last line */
    std::string last;
    const uint32_t errs = producer_ ? producer_->decode_errors(&last) : 0;
    const bool news = grab_->starts() != starts_logged_ || grab_->failures() != fails_logged_ ||
                      grab_->planned_restarts() != planned_logged_ || errs > errors_logged_;
    starts_logged_ = grab_->starts();
    fails_logged_ = grab_->failures();
    planned_logged_ = grab_->planned_restarts();
    errors_logged_ = errs;
    bool tallied = false;
    std::string frames = "no producer";
    if (producer_) {
        FrameTally::Minute m;
        StreamHealth::Minute sm;
        Backlog::Minute bm;
        FrameTiming::Minute tm;
        uint64_t overflows = 0;
        tallied = producer_->minute(now_ms, &m, &sm, &bm, &tm, &overflows);
        const unsigned paced = (unsigned)producer_->take_paced();
        char b[256];
        if (tallied)
            std::snprintf(b, sizeof b, "%u frames decoded, %u without a picture, %u changed, %u corrupted (%llu held back "
                          "so far), the last picture %s",
                          m.frames + bm.skipped + paced, bm.skipped + paced, m.changed, sm.corrupted,
                          (unsigned long long)producer_->corrupted_hidden(), m.blank ? "blank" : "not blank");
        else
            std::snprintf(b, sizeof b, "no picture decoded");
        frames = b;
        if (errs)
            frames += "; " + std::to_string(errs) + " decode errors so far, the last: " + last;
    }
    /* nothing to say: no line (the mode chosen, CarPlay not shown) */
    if (!tallied && !grabber_up && !on_minute && !news)
        return;
    std::string grabber = "no grabber";
    if (grab_->alive()) {
        ProcStats ps;
        read_proc_stats(grab_->pid(), &ps);
        grab_minute_cpu_.sample(grab_->pid(), ps.cpu_s, now_ms, 1000);
        const std::string share = grab_minute_cpu_.text();
        char b[160];
        std::snprintf(b, sizeof b, "grabber pid %d: rss %ld kB, threads %ld, cpu %.1f s%s%s", (int)grab_->pid(),
                      ps.rss_kb, ps.threads, ps.cpu_s, share.empty() ? "" : ", ", share.c_str());
        grabber = b;
    }
    log_info("mirror: in the last minute %s; on the cluster %lld s; %s; %s", frames.c_str(), (long long)(on_minute / 1000),
             grabber.c_str(), grab_->planned_restarts() || grab_->failures()
                                  ? ("starts " + std::to_string(grab_->starts()) + ", failures " +
                                     std::to_string(grab_->failures()) + ", planned restarts " +
                                     std::to_string(grab_->planned_restarts()))
                                        .c_str()
                                  : "no failure");
}

}  // namespace woc
