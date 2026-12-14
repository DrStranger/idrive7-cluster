// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the copy of the centre screen's producer
// beside the phone's: two at once, the FIFO's idle flush and pipe size, corrupted pictures held back, a
// writer that closes and opens again, each producer's log lines under its name.
/* The producer's picture pace (picture_fps, picture_pace.h) against the fake
 * MSDK (fake_msdk.h), fed over its UDP source and its FIFO, as the phone's
 * stream reaches it.
 *
 * Over UDP (the decode thread): a frame the pace skips while a newer one
 * comes stays without a picture and is counted once; the newest skipped
 * frame gets its picture late, not before its slot, and is not counted
 * again. A skipped frame whose late picture comes after the map was shown
 * again gets it whole, not as the same picture again. Over the FIFO (its
 * reader thread): a skipped frame's late picture comes at its slot, well
 * before the decode thread's 500 ms wait for a packet. picture_fps 0: every
 * frame gets a picture. Unseen (kUnseenFps): a frame decoded within the
 * second after a picture has none, and gets it at once when the rate goes
 * back to every frame.
 *
 * The copy of the centre screen's producer ("mirror": a FIFO of 1280x480,
 * cropped 1:1 to 1088x480) beside the phone's (UDP, 1088x480): each its
 * own session, sequence, pictures and ready_fd, its log lines under its
 * name and the phone's as they were; the phone's kept at kUnseenFps while
 * the copy shows, its newest picture at once when it is wanted again. Its
 * FIFO: an access unit out about au_flush_ms after its bytes, not with the
 * next one (and without the flush, only then); its pipe 1 MiB, as probe.txt
 * says. drop_corrupted: a corrupted picture held back, the next whole one
 * out, and corrupted ones shown after kCorruptHoldMs of them; the phone's
 * shown. A writer that closes in the middle of an access unit and opens
 * again: decoding goes on from its new SPS, of another size too. And
 * test/data/mirror_1280x480.h264 (argv[1]), a real stream of the copy's
 * size, through its FIFO: every frame, its SPS read, cropped 1:1.
 *
 * Linux only: the producer's pipes are pipe2's. */
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "fake_msdk.h"
#include "log.h"
#include "video_producer.h"

/* The IAS AVB bridge, which the unit's library provides: never joined here
 * (avb_stream empty). */
extern "C" {
void *ias_avbbridge_create_receiver(const char *, const char *) { return nullptr; }
int ias_avbbridge_register_H264_cb(void *, void (*)(void *, const void *, void *), void *) { return -1; }
void ias_avbbridge_destroy_receiver(void *) {}
}

using fake_msdk::access_unit;
using woc::VideoConfig;
using woc::VideoProducer;

static int failures;
static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

static int64_t now_ms()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

static VideoConfig config(unsigned picture_fps)
{
    VideoConfig c;
    c.drm_device = "/dev/null";
    c.tex_level_bits = 0;
    c.gpu_copy = false;
    c.picture_fps = picture_fps;
    return c;
}

/* A picture the producer hands out: its first byte (the fake's content) and
 * whether it is the same as the last again. */
struct Picture {
    bool got = false;
    int content = -1;
    bool same = false;
    int64_t at = 0;
    size_t bytes = 0;        /* its atlas's */
    woc::OutputPart part;    /* the part of the frame it is */
};

static Picture next_picture(VideoProducer &p, int timeout_ms)
{
    Picture r;
    std::vector<uint8_t> frame;
    const int64_t end = now_ms() + timeout_ms;
    for (int64_t now = now_ms(); now < end; now = now_ms()) {
        struct pollfd pfd = {p.ready_fd(), POLLIN, 0};
        poll(&pfd, 1, (int)(end - now));
        uint64_t id = 0;
        if (p.take(&frame, &id, &r.same, &r.part)) {
            r.got = true;
            r.at = now_ms();
            r.bytes = frame.size();
            r.content = r.same || frame.empty() ? -1 : frame[0];
            return r;
        }
    }
    return r;
}

static unsigned long long decoded(const VideoProducer &p)
{
    unsigned long long n = 0;
    std::sscanf(p.decode_status().c_str(), "%*[^,], %llu frames", &n);
    return n;
}

/* The fake stream over RTP, one NAL unit a packet, the marker on the slice. */
struct Rtp {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in to{};
    uint16_t seq = 0;
    uint32_t ts = 0;

    explicit Rtp(uint16_t port)
    {
        to.sin_family = AF_INET;
        to.sin_port = htons(port);
        to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    }
    ~Rtp() { close(fd); }

    void send(const char *sps, bool idr, uint8_t content, bool mark_slice = true)
    {
        const std::string au = access_unit(sps, idr, content);
        ts += 3000;
        size_t at = 0;
        while (at < au.size()) {
            const size_t start = at + 4;
            size_t end = au.find(std::string("\0\0\0\1", 4), start);
            if (end == std::string::npos)
                end = au.size();
            const bool slice = (au[start] & 0x1f) == 1 || (au[start] & 0x1f) == 5;
            std::string pkt(12, '\0');
            pkt[0] = (char)0x80;
            pkt[1] = (char)(96 | (mark_slice && slice ? 0x80 : 0));
            pkt[2] = (char)(seq >> 8);
            pkt[3] = (char)seq;
            seq++;
            for (int i = 0; i < 4; i++)
                pkt[4 + i] = (char)(ts >> (24 - 8 * i));
            pkt[8] = 1;
            pkt += au.substr(start, end - start);
            sendto(fd, pkt.data(), pkt.size(), 0, (const sockaddr *)&to, sizeof to);
            at = end;
        }
    }
};

static uint16_t free_udp_port()
{
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t n = sizeof a;
    bind(fd, (const sockaddr *)&a, sizeof a);
    getsockname(fd, (sockaddr *)&a, &n);
    close(fd);
    return ntohs(a.sin_port);
}

static void over_udp()
{
    /* 2 a second: a slot every 500 ms, a lead of 125 ms. */
    VideoConfig c = config(2);
    c.udp_port = free_udp_port();
    VideoProducer p(c);
    Rtp rtp(c.udp_port);

    rtp.send("1088x480", true, 1);
    const Picture first = next_picture(p, 2000);
    ok("udp: the first frame's picture", first.got && first.content == 1);
    rtp.send(nullptr, false, 2);
    sleep_ms(50);   /* decoded on its own, not to catch up */
    rtp.send(nullptr, false, 3);
    const Picture late = next_picture(p, 2000);
    ok("udp: the newest skipped frame's late picture", late.got && late.content == 3);
    ok("udp: not before its slot", late.at - first.at >= 450);
    ok("udp: soon after its slot", late.at - first.at < 1200);
    ok("udp: every frame counted once", decoded(p) == 3);
    ok("udp: the frame a newer one passed counted for picture_fps", p.take_paced() == 1);

    /* The next slot is 1000 ms after the first picture: this frame is
     * skipped, and its late picture comes after the map was shown again. */
    rtp.send(nullptr, false, 3);
    sleep_ms(50);
    p.set_pictures(false);
    p.set_pictures(true);
    const Picture again = next_picture(p, 2000);
    ok("udp: after the map was shown again, the late picture whole", again.got && !again.same && again.content == 3);
    ok("udp: no frame counted for picture_fps", p.take_paced() == 0);
    ok("udp: still every frame counted once", decoded(p) == 4);
}

static void over_fifo()
{
    char dir[] = "/tmp/woc-producer-XXXXXX";
    if (!mkdtemp(dir)) {
        ok("fifo: a temporary directory", false);
        return;
    }
    VideoConfig c = config(15);
    c.fifo_path = std::string(dir) + "/video.h264";
    {
        VideoProducer p(c);
        const int fd = open(c.fifo_path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        ok("fifo: open for writing", fd >= 0);
        /* An access unit delimiter ends each access unit in the byte stream. */
        const std::string aud("\0\0\0\1\x09\xf0", 6);
        auto put = [&](const char *sps, bool idr, uint8_t content) {
            const std::string b = access_unit(sps, idr, content) + aud;
            ok("fifo: written", write(fd, b.data(), b.size()) == (ssize_t)b.size());
        };
        put("1088x480", true, 10);
        const Picture first = next_picture(p, 2000);
        ok("fifo: the first frame's picture", first.got && first.content == 10);
        bool soon = true, right = true;
        for (uint8_t content = 11; content < 14; content++) {
            /* Skipped (its slot is 66 ms after the last picture), then given
             * its picture at the slot and the lead (16 ms) after it. */
            const int64_t sent = now_ms();
            put(nullptr, false, content);
            const Picture late = next_picture(p, 2000);
            right = right && late.got && late.content == content;
            soon = soon && late.got && late.at - sent < 300;
            if (late.got && late.at - sent >= 300)
                std::printf("     fifo: frame %u's picture after %lld ms\n", content, (long long)(late.at - sent));
        }
        ok("fifo: each frame's picture", right);
        ok("fifo: each within its slot, not the decode thread's 500 ms wait", soon);
        ok("fifo: every frame counted once", decoded(p) == 4);
        close(fd);
    }
    unlink(c.fifo_path.c_str());
    rmdir(dir);
}

static void off()
{
    VideoConfig c = config(0);
    c.udp_port = free_udp_port();
    VideoProducer p(c);
    Rtp rtp(c.udp_port);
    rtp.send("1088x480", true, 20);
    bool every = next_picture(p, 2000).content == 20;
    for (uint8_t content = 21; content < 25; content++) {
        rtp.send(nullptr, false, content);
        every = every && next_picture(p, 2000).content == content;
    }
    ok("off: every frame's picture at once", every);
    ok("off: none counted for picture_fps", p.take_paced() == 0);
}

/* hosted_vpp_scale: without set_part every frame whole; with it, from the
 * next frame, the part at its size, said so by take(), keeping the stream
 * live; unset, whole again. */
static void parts()
{
    VideoConfig c = config(0);
    c.udp_port = free_udp_port();
    VideoProducer p(c);
    Rtp rtp(c.udp_port);
    rtp.send("1088x480", true, 30);
    const Picture whole = next_picture(p, 2000);
    ok("parts: none asked for, the whole frame", whole.got && !whole.part.set() && whole.bytes == 1088 * 720 &&
                                                     whole.content == 30);
    const woc::OutputPart want{24, 0, 1040, 480, 936, 432};
    p.set_part(want);
    const int64_t sent = now_ms();
    rtp.send(nullptr, false, 31);
    const Picture part = next_picture(p, 2000);
    ok("parts: the next frame the part, at its size", part.got && part.part == want && part.bytes == 936 * 648 &&
                                                          part.content == 31);
    ok("parts: its frames keep the stream live", p.last_frame_ms() >= sent);
    p.set_part(woc::OutputPart());
    rtp.send(nullptr, false, 32);
    const Picture again = next_picture(p, 2000);
    ok("parts: unset, the whole frame again", again.got && !again.part.set() && again.bytes == 1088 * 720 &&
                                                  again.content == 32);
}

/* Unseen (picture_pace.h kUnseenFps): every frame decoded, a picture a
 * second; a frame decoded in between has none, and once the map is seen
 * again (the rate back to every frame) its picture comes at once, not at
 * the next frame. */
static void unseen()
{
    VideoConfig c = config(0);
    c.udp_port = free_udp_port();
    VideoProducer p(c);
    Rtp rtp(c.udp_port);
    rtp.send("1088x480", true, 30);
    ok("unseen: the first frame's picture", next_picture(p, 2000).content == 30);
    p.set_picture_fps(woc::kUnseenFps);
    rtp.send(nullptr, false, 31);
    const Picture first = next_picture(p, 2000);
    ok("unseen: the first frame after it its picture (the rate starts again)", first.got && first.content == 31);
    rtp.send(nullptr, false, 32);
    ok("unseen: the next frame, within the second, none", !next_picture(p, 300).got && decoded(p) == 3);
    const int64_t seen = now_ms();
    p.set_picture_fps(0);
    const Picture now = next_picture(p, 2000);
    ok("seen again: that frame's picture at once", now.got && now.content == 32 && now.at - seen < 200);
    ok("seen again: every frame counted once", decoded(p) == 3);
}

/* Unmarked RTP slices flush on packet idle without waiting for the next frame's timestamp. */
static void rtp_idle_flush()
{
    VideoConfig c = config(0);
    c.udp_port = free_udp_port();
    VideoProducer p(c);
    Rtp rtp(c.udp_port);

    const int64_t t0 = now_ms();
    rtp.send("1088x480", true, 40, false);
    const Picture p1 = next_picture(p, 500);
    ok("rtp idle flush: unmarked IDR delivered without next frame", p1.got && p1.content == 40 && p1.at - t0 < 200);

    const int64_t t1 = now_ms();
    rtp.send(nullptr, false, 41, false);
    const Picture p2 = next_picture(p, 500);
    ok("rtp idle flush: unmarked P-slice delivered without next frame", p2.got && p2.content == 41 && p2.at - t1 < 200);
    ok("rtp idle flush: each frame counted once", decoded(p) == 2);
}

/* Frames whose size differs from tex_width x tex_height (!sized) must neither
 * leave ready_fd() permanently readable nor emit spurious repeats. */
static void unsized()
{
    VideoConfig c = config(0);
    c.tex_width = 0;
    c.tex_height = 0;
    c.udp_port = free_udp_port();
    VideoProducer p(c);
    Rtp rtp(c.udp_port);

    auto wait_decoded = [&](unsigned long long want) {
        const int64_t end = now_ms() + 2000;
        while (now_ms() < end && decoded(p) < want)
            sleep_ms(10);
        return decoded(p) == want;
    };

    rtp.send("1088x480", true, 50);
    ok("unsized: first !sized atlas frame decoded", wait_decoded(1));
    struct pollfd pfd = {p.ready_fd(), POLLIN, 0};
    std::vector<uint8_t> frame;
    uint64_t id = 0;
    bool same = false;
    ok("unsized: !sized atlas does not wake ready_fd or publish",
       poll(&pfd, 1, 50) == 0 && !p.take(&frame, &id, &same));

    /* Identical second frame triggers Decoder's f.same while still !sized. */
    rtp.send(nullptr, false, 50);
    ok("unsized: second !sized same frame decoded", wait_decoded(2));
    pfd.revents = 0;
    ok("unsized: !sized same does not wake ready_fd or set repeat",
       poll(&pfd, 1, 50) == 0 && !p.take(&frame, &id, &same));
}

/* A temporary directory for a FIFO, removed with it. */
struct TempFifo {
    char dir[32] = "/tmp/woc-mirror-XXXXXX";
    std::string path;
    TempFifo()
    {
        if (mkdtemp(dir))
            path = std::string(dir) + "/screen.h264";
    }
    ~TempFifo()
    {
        unlink(path.c_str());
        rmdir(dir);
    }
};

/* The copy of the centre screen's producer, as mirror.h sets it up. */
static VideoConfig mirror_config(const std::string &fifo)
{
    VideoConfig c = config(0);
    c.name = "mirror";
    c.fifo_path = fifo;
    c.carplay_group = "";
    woc::parse_source_crop("1280x480:86,0,1088,480", &c.src_crop);
    c.freeze.ms = 0;
    c.freeze.blank_ms = 1000;
    c.au_flush_ms = 50;
    c.pipe_bytes = 1 << 20;
    c.drop_corrupted = true;
    return c;
}

static bool put(int fd, const std::string &b) { return write(fd, b.data(), b.size()) == (ssize_t)b.size(); }

/* An access unit delimiter: the end of the access unit before it, known at once. */
static const std::string kAud("\0\0\0\1\x09\xf0", 6);

/* Lines logged since *seq. */
static std::vector<std::string> logged(uint64_t *seq)
{
    std::vector<std::string> lines;
    cld::log_lines_since(seq, &lines);
    return lines;
}

static bool starts(const std::string &s, const char *p) { return s.compare(0, std::strlen(p), p) == 0; }

/* The phone's producer (UDP) and the copy's (FIFO) at once. */
static void two_at_once()
{
    TempFifo t;
    uint64_t seq = 0;
    logged(&seq);
    const int calls_from = (int)fake_msdk::snapshot().size();
    VideoConfig pc = config(0);
    pc.udp_port = free_udp_port();
    {
        VideoProducer phone(pc), mirror(mirror_config(t.path));
        Rtp rtp(pc.udp_port);
        const int fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        ok("two: the copy's FIFO open for writing", fd >= 0);
        ok("two: a ready_fd each",
           phone.ready_fd() >= 0 && mirror.ready_fd() >= 0 && phone.ready_fd() != mirror.ready_fd());
        rtp.send("1088x480", true, 1);
        ok("two: written", put(fd, access_unit("1280x480", true, 101)));
        const Picture p0 = next_picture(phone, 2000), m0 = next_picture(mirror, 2000);
        bool each = p0.content == 1 && m0.content == 101 && m0.bytes == 1088 * 720;
        for (uint8_t i = 2; i < 12; i++) {
            rtp.send(nullptr, false, i);
            put(fd, access_unit(nullptr, false, (uint8_t)(100 + i)));
            const Picture p = next_picture(phone, 2000), m = next_picture(mirror, 2000);
            each = each && p.content == i && m.content == 100 + i && m.bytes == 1088 * 720;
        }
        ok("two: each its own pictures, the copy's at 1088x480", each);
        ok("two: a session each", fake_msdk::open_sessions() == 2);
        const std::vector<std::string> c = fake_msdk::snapshot();
        const std::vector<std::string> mine(c.begin() + calls_from, c.end());
        auto n = [&mine](const char *s) { return std::count(mine.begin(), mine.end(), std::string(s)); };
        ok("two: each its own sequence, the phone's set up whole, the copy's for its crop",
           n("init 1088x480") == 1 && n("init 1280x480") == 1 &&
                                                                       n("vpp-init 0,0,1088,480") == 1 &&
                                                                       n("vpp-init 86,0,1088,480") == 1);
        ok("two: every picture of the copy cropped 1:1", n("vpp 86,0,1088,480") == 11 && n("vpp 0,0,1088,480") == 11);

        /* The phone's while the copy shows: kUnseenFps, its newest picture
         * at once when wanted again; the copy's every frame meanwhile. */
        phone.set_picture_fps(woc::kUnseenFps);
        rtp.send(nullptr, false, 20);
        ok("unseen beside the copy: the first frame's picture", next_picture(phone, 2000).content == 20);
        rtp.send(nullptr, false, 21);
        bool copy = true;
        for (uint8_t i = 0; i < 3; i++) {
            put(fd, access_unit(nullptr, false, (uint8_t)(120 + i)));
            copy = copy && next_picture(mirror, 2000).content == 120 + i;
        }
        ok("unseen beside the copy: the copy's every frame", copy);
        ok("unseen beside the copy: the phone's next frame, within the second, none", !next_picture(phone, 100).got);
        const int64_t back = now_ms();
        phone.set_picture_fps(0);
        const Picture now = next_picture(phone, 2000);
        ok("the phone's again: its newest picture at once", now.content == 21 && now.at - back < 200);
        close(fd);
    }
    ok("two: their sessions closed with them", fake_msdk::open_sessions() == 0);

    /* Each producer's lines under its name; the phone's as they were. */
    const std::vector<std::string> lines = logged(&seq);
    bool named = true, phone_clean = true;
    bool m_started = false, m_h264 = false, m_decoder = false, m_sps = false, p_started = false, p_decoder = false,
         p_sps = false;
    for (const std::string &l : lines) {
        const bool m = starts(l, "mirror: ") || starts(l, "mirror decoder: ") || starts(l, "mirror h264: ");
        const bool p = starts(l, "waze: ") || starts(l, "decoder: ") || starts(l, "udp: ");
        if (!m && !p)
            std::printf("     a line of neither: %s\n", l.c_str());
        named = named && (m || p);
        if (p && (l.find("1280x480") != std::string::npos || l.find("fifo") != std::string::npos))
            phone_clean = false;
        m_started = m_started || l == "mirror: stream started, decoder up";
        m_h264 = m_h264 || l == "mirror h264: reading " + t.path + " (pipe 1024 KB)";
        m_decoder = m_decoder || l == "mirror decoder: sequence 1280x480, to 1088x480";
        m_sps = m_sps || starts(l, "mirror: SPS from fifo: ");
        p_started = p_started || l == "waze: stream started, decoder up";
        p_decoder = p_decoder || l == "decoder: VPP output copied on the CPU";
        p_sps = p_sps || starts(l, "waze: SPS from udp: ");
    }
    ok("log: every line the copy's or the phone's", named);
    ok("log: the copy's under its name", m_started && m_h264 && m_decoder && m_sps);
    ok("log: the phone's as they were", p_started && p_decoder && p_sps);
    ok("log: none of the copy's under the phone's names", phone_clean);
}

/* The FIFO's idle flush: an access unit with nothing after it comes out
 * about au_flush_ms after its bytes; without the flush, only with the next.
 * Its pipe: 1 MiB, the size probe.txt gives. */
static void fifo_idle_flush()
{
    TempFifo t;
    VideoConfig c = mirror_config(t.path);
    {
        VideoProducer m(c);
        const int fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        const int pipe = fcntl(fd, F_GETPIPE_SZ);
        ok("pipe: the size asked for", pipe >= (1 << 20) && m.fifo_pipe_bytes() == pipe && m.fifo_pipe_error().empty());
        const std::string fifo_line =
            "fifo: reading " + t.path + ", pipe 1024 KB, an access unit ends after 50 ms of nothing\n";
        ok("pipe: in probe.txt", m.probe_report().find(fifo_line) != std::string::npos);
        int64_t sent = now_ms();
        put(fd, access_unit("1280x480", true, 1));
        const Picture p1 = next_picture(m, 1000);
        ok("idle flush: the keyframe out after the pause", p1.got && p1.content == 1);
        ok("idle flush: about au_flush_ms after its bytes", p1.got && p1.at - sent >= 40 && p1.at - sent < 300);
        if (p1.got && (p1.at - sent < 40 || p1.at - sent >= 300))
            std::printf("     idle flush: after %lld ms\n", (long long)(p1.at - sent));
        sent = now_ms();
        put(fd, access_unit(nullptr, false, 2) + access_unit(nullptr, false, 3));
        Picture p3 = next_picture(m, 1000);
        if (p3.got && p3.content == 2)
            p3 = next_picture(m, 1000);
        ok("idle flush: two in one write, the second at the flush", p3.got && p3.content == 3 && p3.at - sent < 300);
        ok("idle flush: every frame counted once", decoded(m) == 3);
        close(fd);
    }
    c.au_flush_ms = 0;
    c.name = "noflush";
    {
        VideoProducer m(c);
        const int fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        put(fd, access_unit("1280x480", true, 1));
        ok("no idle flush: the access unit waits for the next", !next_picture(m, 300).got);
        put(fd, kAud);
        ok("no idle flush: out once the next begins", next_picture(m, 1000).content == 1);
        close(fd);
    }
}

/* drop_corrupted: a corrupted picture held back and counted, the last
 * whole one kept, the next whole one out whole; corrupted ones that keep
 * coming for kCorruptHoldMs shown. Without it (the phone's), shown. */
static void corrupted()
{
    TempFifo t;
    {
        VideoProducer m(mirror_config(t.path));
        const int fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        fake_msdk::corrupt = 33;
        put(fd, access_unit("1280x480", true, 31) + kAud);
        ok("corrupted: a whole picture out", next_picture(m, 1000).content == 31);
        put(fd, access_unit(nullptr, false, 33) + kAud);
        ok("corrupted: held back", !next_picture(m, 300).got && m.corrupted_hidden() == 1);
        put(fd, access_unit(nullptr, false, 34) + kAud);
        const Picture whole = next_picture(m, 1000);
        ok("corrupted: the next whole picture out, whole", whole.content == 34 && !whole.same);
        ok("corrupted: every frame counted", decoded(m) == 3);
        put(fd, access_unit(nullptr, false, 33) + kAud);
        ok("corrupted again: held back", !next_picture(m, 300).got && m.corrupted_hidden() == 2);
        sleep_ms(woc::VideoProducer::kCorruptHoldMs);
        put(fd, access_unit(nullptr, false, 33) + kAud);
        const Picture late = next_picture(m, 1000);
        ok("corrupted for kCorruptHoldMs: shown", late.content == 33 && m.corrupted_hidden() == 2);
        ok("corrupted: in probe.txt",
           m.probe_report().find("corrupted: 2 pictures held back") != std::string::npos);
        close(fd);
    }
    {
        VideoConfig c = mirror_config(t.path);
        c.drop_corrupted = false;
        VideoProducer m(c);
        const int fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        put(fd, access_unit("1280x480", true, 31) + kAud);
        next_picture(m, 1000);
        put(fd, access_unit(nullptr, false, 33) + kAud);
        ok("without drop_corrupted: shown", next_picture(m, 1000).content == 33 && m.corrupted_hidden() == 0 &&
                                                m.probe_report().find("corrupted:") == std::string::npos);
        close(fd);
    }
    fake_msdk::corrupt = 0;
}

/* winston-grabber restarted: its FIFO closed in the middle of an access
 * unit and opened again, the new process's stream from its SPS; one of
 * another size (--geometry not honoured) too. */
static void writer_reopens()
{
    TempFifo t;
    VideoProducer m(mirror_config(t.path));
    int fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    put(fd, access_unit("1280x480", true, 41));
    ok("reopen: the first writer's picture", next_picture(m, 1000).content == 41);
    const std::string cut = access_unit("1280x480", true, 42);
    put(fd, cut.substr(0, cut.size() - 2));
    close(fd);
    ok("reopen: the cut access unit gives none", !next_picture(m, 300).got);
    fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    put(fd, access_unit("1280x480", true, 43));
    ok("reopen: the next writer's keyframe", next_picture(m, 1000).content == 43);
    put(fd, access_unit(nullptr, false, 44));
    ok("reopen: and its frames", next_picture(m, 1000).content == 44);
    close(fd);
    fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    const int inits = fake_msdk::count("init 1920x720");
    put(fd, access_unit("1920x720", true, 45));
    const Picture other = next_picture(m, 1000);
    ok("reopen at another size: its picture at the output's size", other.content == 45 && other.bytes == 1088 * 720);
    ok("reopen at another size: a sequence of its size", fake_msdk::count("init 1920x720") == inits + 1);
    close(fd);
}

/* test/data/mirror_1280x480.h264 (tools/make_mirror_fixture.sh), x264's
 * stream as winston-grabber's h264_msdk writes it, through the copy's FIFO
 * in one go: every frame decoded, the last at the idle flush; its SPS read
 * (sequence(), the SPS line); every picture cropped 1:1 to 1088x480. */
static void fixture_through_fifo(const char *path)
{
    std::FILE *f = std::fopen(path, "rb");
    std::string b;
    char chunk[4096];
    for (size_t n; f && (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
        b.append(chunk, n);
    if (f)
        std::fclose(f);
    if (b.size() < 20000) {
        ok("fixture: read (run from the component's directory, or give its path)", false);
        return;
    }
    TempFifo t;
    uint64_t seq = 0;
    logged(&seq);
    const int vpp = fake_msdk::count("vpp 86,0,1088,480");
    VideoProducer m(mirror_config(t.path));
    const int fd = open(t.path.c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    ok("fixture: written into the pipe at once", put(fd, b));
    const int64_t end = now_ms() + 2000;
    while (now_ms() < end && decoded(m) < 30)
        sleep_ms(10);
    ok("fixture: its 30 frames, the last at the idle flush", decoded(m) == 30);
    const Picture last = next_picture(m, 1000);
    ok("fixture: a picture at 1088x480", last.got && last.bytes == 1088 * 720);
    ok("fixture: every picture cropped 1:1", fake_msdk::count("vpp 86,0,1088,480") - vpp == 30);
    uint32_t w = 0, h = 0;
    ok("fixture: its sequence 1280x480", m.sequence(&w, &h) && w == 1280 && h == 480);
    bool sps = false;
    for (const std::string &l : logged(&seq))
        sps = sps ||
              (starts(l, "mirror: SPS from fifo: High (profile_idc 100)") && l.find(", 1280x480,") != std::string::npos);
    ok("fixture: its SPS line under the copy's name", sps);
    close(fd);
}

/* argv[1]: test/data/mirror_1280x480.h264 (from the component's directory
 * by default). */
int main(int argc, char **argv)
{
    off();
    parts();
    over_udp();
    over_fifo();
    unseen();
    rtp_idle_flush();
    unsized();
    two_at_once();
    fifo_idle_flush();
    corrupted();
    writer_reopens();
    fixture_through_fifo(argc > 1 ? argv[1] : "test/data/mirror_1280x480.h264");
    return failures ? 1 : 0;
}
