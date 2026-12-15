// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* Test of the snapshot's JPEG check (jpeg_check.h), on the host: two real
 * JPEGs of 64x32 (test/data/snapshot_64x32.jpg, baseline, and
 * snapshot_64x32_progressive.jpg, made with Pillow: a gradient, quality 60)
 * taken whole, with their size and their length (the file's); SOF1 and
 * SOF2 frames, fill bytes before a marker, RSTn and a zero padding after
 * EOI taken (the length ending with the EOI); and refused: nothing, a
 * PNG, no SOI, cut short anywhere before its end (no EOI), EOI before the
 * image data, image data before a frame header, a frame without a size, a
 * lossless or arithmetic frame, a segment longer than the file or shorter
 * than its length field, a stray byte where a marker is due. Each refusal
 * leaves the size and the length 0 and says why. */
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "jpeg_check.h"

using namespace woc;

static int failures;

static void ok(const std::string &name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name.c_str());
    if (!cond) failures++;
}

static std::vector<uint8_t> slurp(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    const std::string t = s.str();
    return std::vector<uint8_t>(t.begin(), t.end());
}

static size_t last_length;   /* the length the last check() gave */

static bool check(const std::vector<uint8_t> &d, uint32_t *w = nullptr, uint32_t *h = nullptr, std::string *why = nullptr)
{
    uint32_t ww = 7, hh = 7;
    size_t len = 7;
    const char *y = "unset";
    const bool r = jpeg_check(d.data(), d.size(), &ww, &hh, &y, &len);
    if (w) *w = ww;
    if (h) *h = hh;
    if (why) *why = y;
    last_length = len;
    return r;
}

/* refused, the size 0, with why */
static void refused(const std::string &name, const std::vector<uint8_t> &d, const char *because = nullptr)
{
    uint32_t w = 0, h = 0;
    std::string why;
    const bool r = check(d, &w, &h, &why);
    ok(name + ": refused (" + why + ")", !r && w == 0 && h == 0 && last_length == 0 && !why.empty() &&
                                             (!because || why.find(because) != std::string::npos));
}

/* SOI, a frame header (marker sof), an SOS, data, EOI */
static std::vector<uint8_t> made(uint8_t sof, uint16_t w, uint16_t h)
{
    std::vector<uint8_t> d = {0xff, 0xd8,
                              0xff, 0xe0, 0x00, 0x06, 'J', 'F', 'I', 'F',             /* APP0, cut short of JFIF's */
                              0xff, 0xdb, 0x00, 0x04, 0x00, 0x01,                     /* DQT, a stand-in */
                              0xff, sof, 0x00, 0x0b, 0x08, (uint8_t)(h >> 8), (uint8_t)h, (uint8_t)(w >> 8),
                              (uint8_t)w, 0x01, 0x01, 0x11, 0x00,                     /* one component */
                              0xff, 0xc4, 0x00, 0x03, 0x00,                           /* DHT, a stand-in */
                              0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3f, 0x00,
                              0x12, 0xff, 0x00, 0x34, 0xff, 0xd0, 0x56,               /* data, a stuffed FF, RST0 */
                              0xff, 0xd9};
    return d;
}

int main()
{
    uint32_t w = 0, h = 0;
    std::string why;
    const std::vector<uint8_t> base = slurp("test/data/snapshot_64x32.jpg");
    const std::vector<uint8_t> prog = slurp("test/data/snapshot_64x32_progressive.jpg");
    if (base.empty() || prog.empty()) {
        std::printf("FAIL test/data/snapshot_64x32*.jpg not found (run from native/waze-on-cluster)\n");
        return 1;
    }
    ok("a real baseline JPEG: whole, 64x32, its length the file's", check(base, &w, &h, &why) && w == 64 && h == 32 && why.empty() &&
                                                                         last_length == base.size());
    ok("a real progressive JPEG (SOF2): whole, 64x32", check(prog, &w, &h) && w == 64 && h == 32 && last_length == prog.size());
    {
        uint32_t ww = 0, hh = 0;
        const char *y = "";
        ok("no length asked for: whole", jpeg_check(base.data(), base.size(), &ww, &hh, &y) && ww == 64);
    }
    ok("SOF0 1920x720", check(made(0xc0, 1920, 720), &w, &h) && w == 1920 && h == 720);
    ok("SOF1 1280x480", check(made(0xc1, 1280, 480), &w, &h) && w == 1280 && h == 480);
    ok("SOF2 65535x1", check(made(0xc2, 65535, 1), &w, &h) && w == 65535 && h == 1);

    std::vector<uint8_t> d = base;
    d.insert(d.end(), 64, 0x00);
    ok("zero padding after EOI: whole, its length up to the EOI", check(d, &w, &h) && w == 64 && h == 32 && last_length == base.size());
    d = made(0xc0, 16, 16);
    d.insert(d.begin() + 2, 3, 0xff);   /* fill bytes before APP0's marker */
    ok("fill bytes before a marker: whole", check(d, &w, &h) && w == 16 && h == 16);
    d = made(0xc0, 16, 16);
    const uint8_t rst_tem[] = {0xff, 0xd3, 0xff, 0x01};
    d.insert(d.begin() + 2, rst_tem, rst_tem + 4);
    ok("RSTn and TEM (no length) before the frame: whole", check(d));

    refused("nothing", {});
    refused("three bytes", {0xff, 0xd8, 0xff}, "too short");
    refused("a PNG", {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 0x0d}, "SOI");
    d = base;
    d[1] = 0xd9;
    refused("no SOI", d, "SOI");
    bool every = true;
    for (size_t n = 2; n + 1 < base.size(); n++) {
        std::vector<uint8_t> cut(base.begin(), base.begin() + n);
        uint32_t cw = 1, ch = 1;
        const char *y = "";
        every = every && !jpeg_check(cut.data(), cut.size(), &cw, &ch, &y) && cw == 0 && ch == 0 && *y;
    }
    ok("cut short at every length before its end: refused, the size 0", every);
    d.assign(base.begin(), base.end() - 2);
    refused("its last two bytes (EOI) gone", d, "no EOI");
    d = base;
    d.back() = 0xd8;
    refused("FF D8 for its EOI", d, "no EOI");
    refused("EOI before any image data", {0xff, 0xd8, 0xff, 0xd9}, "EOI before");
    d = made(0xc0, 16, 16);
    {
        /* the SOS first: before the frame header */
        std::vector<uint8_t> sos = {0xff, 0xda, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3f, 0x00, 0x00, 0xff, 0xd9};
        std::vector<uint8_t> e = {0xff, 0xd8};
        e.insert(e.end(), sos.begin(), sos.end());
        refused("image data before a frame header", e, "before a frame header");
    }
    refused("a frame of 0x16", made(0xc0, 0, 16), "without its size");
    refused("a frame of 16x0", made(0xc0, 16, 0), "without its size");
    refused("a lossless frame (SOF3)", made(0xc3, 16, 16), "other than SOF0");
    refused("an arithmetic frame (SOF9)", made(0xc9, 16, 16), "other than SOF0");
    d = made(0xc0, 16, 16);
    d[4] = 0x7f;   /* APP0's length past the end */
    refused("a segment longer than the file", d, "cut short");
    d = made(0xc0, 16, 16);
    d[4] = 0x00;
    d[5] = 0x01;   /* a length below 2 */
    refused("a segment of length 1", d, "bad length");
    d = made(0xc0, 16, 16);
    d[19] = 0x05;   /* the frame header's length below 8: its precision and height only */
    d.erase(d.begin() + 23, d.begin() + 29);
    refused("a frame header of length 5", d, "frame header of a bad length");
    d = made(0xc0, 16, 16);
    d[10] = 0x00;   /* DQT's marker byte gone */
    refused("a stray byte where a marker is due", d, "no marker");

    std::printf(failures ? "%d FAILED\n" : "all ok\n", failures);
    return failures ? 1 : 0;
}
