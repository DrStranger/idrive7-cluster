// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: the HUD's turn arrow (its size, black plate,
// arrow, digits, roundabout, dot, place by the HUD's size), its setting (hud_turn_card), the kinds' names and
// the status line's turn fields (turn_status.h). 2026-12-18, DrStranger: the tall HUD card with a speed camera under
// the arrow (T1-T9: its place, the arrow's rows as before, the plate, its ring, icons, text and tones, 4/3).
// 2026-12-19, DrStranger: the turn fields of format 2 (V1-V7: the none line and CarPlay's left with its metres in
// their order, the route box's roundabout where traffic keeps left, the metres' own age, the exit as turn_angle; V8:
// the main loop's pass, turn_pass, the manoeuvre when it changed and its facts each pass).
/* Host test of the turn card (turn_card.h), its text (card_font.h) and
 * its setting (turn_card_setting.h): the kinds by name; the text decoded
 * from UTF-8, accents kept, a letter the font lacks folded or '?', a line
 * too wide cut with an ellipsis; the road font's packs (card_pack.h) mapped
 * only for a road name with their script, one try for a pack that is
 * missing or not one, each script's letters, Arabic joined, Hebrew and
 * Arabic in display order, Thai tone marks raised; a card with a plate, an arrow and text, a
 * plain mark for an arrow not known, and none for no manoeuvre; mirrored
 * arrows; roads not taken grey; a change of the distance alone touching
 * only the text's rows; the arrival time's segment after a divider, the
 * time over the time left, the text before it ending at the divider, none
 * without an arrival time; the compact card, all on one line, the segment at
 * its end and the time left only where the road still fits; the app's example over the
 * navigation's manoeuvre until it ends, on its own once its time is up
 * (card_choice.h); the setting as the configuration says without a saved
 * choice over CarPlay's map and off over Android Auto's, the app's choice
 * kept across a restart and over either map, other values refused or read
 * as off. The HUD's turn arrow (render_hud_card): its size at a scale, an
 * opaque black plate, the arrow in its left square, the distance's digits
 * large with the unit after them ("1,5 km" whole) or below them, a
 * roundabout's exit, a dot for an arrow not known, none for no manoeuvre;
 * its place by the HUD's size (the F Series HUD's free right part); its
 * setting, the configuration's or the app's, kept beside the card's. The
 * kinds' names as the control socket reads them; the status line's turn
 * fields with and without a manoeuvre (turn_status.h), format 2's after the
 * five of before (V1-V7); the main loop's pass handing them over, the
 * manoeuvre when it changed and its facts each pass (V8). The tall HUD card
 * (hud_cam_card, T1-T9): its place by the HUD's size, the arrow's card
 * alone where only it fits; the arrow's rows the arrow's card byte for
 * byte, the rest transparent without a camera; a camera alone, its plate
 * opaque, its ring red, its limit white, line 1 in the tone's colour; no
 * limit: a traffic light, a camera, or for a zone a stretch of road (never
 * a camera); the plate's words (AVG, ZONE, MOBILE, +N) and distances; no
 * line 1 without a distance; 4/3. */
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "card_choice.h"
#include "card_font.h"
#include "card_pack.h"
#include "turn_card.h"
#include "turn_card_setting.h"
#include "turn_status.h"

using namespace woc;

static int failures;

static void ok(const char *name, bool cond)
{
    std::printf("%-4s %s\n", cond ? "ok" : "FAIL", name);
    if (!cond) failures++;
}

static const uint8_t *at(const std::vector<uint8_t> &c, unsigned x, unsigned y)
{
    return &c[((size_t)y * kTurnCardW + x) * 4];
}

/* grey (a road not taken, 118,126,140) pixels in a rectangle */
static unsigned grey(const std::vector<uint8_t> &c, unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++) {
            const uint8_t *p = at(c, x, y);
            n += p[0] >= 112 && p[0] <= 124 && p[2] >= 134 && p[2] <= 146 && p[3] > 240;
        }
    return n;
}

/* white pixels in a rectangle */
static unsigned white(const std::vector<uint8_t> &c, unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++)
            n += at(c, x, y)[0] > 240 && at(c, x, y)[3] > 240;
    return n;
}

/* the arrival segment's divider (96,102,112) in a rectangle */
static unsigned divider(const std::vector<uint8_t> &c, unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++) {
            const uint8_t *p = at(c, x, y);
            n += p[0] == 96 && p[1] == 102 && p[2] == 112 && p[3] == 255;
        }
    return n;
}

/* the road's light blue-grey text (200,208,220) in a rectangle, its glyphs'
 * cores: light, bluer than red, not white */
static unsigned light(const std::vector<uint8_t> &c, unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++) {
            const uint8_t *p = at(c, x, y);
            n += p[0] > 150 && p[0] <= 240 && p[2] > p[0] && p[3] > 200;
        }
    return n;
}

static std::vector<uint32_t> points(const std::vector<CardRun> &runs)
{
    std::vector<uint32_t> out;
    for (const CardRun &r : runs)
        out.push_back(r.g->cp);
    return out;
}

static bool none_mapped()
{
    for (int p = 0; p < (int)CardPack::Count; p++)
        if (card_pack_mapped((CardPack)p))
            return false;
    return true;
}

static bool only_mapped(std::initializer_list<CardPack> packs)
{
    for (int p = 0; p < (int)CardPack::Count; p++) {
        bool want = false;
        for (CardPack q : packs)
            want = want || q == (CardPack)p;
        if (card_pack_mapped((CardPack)p) != want)
            return false;
    }
    return true;
}

static std::string scratch_dir()
{
    char d[] = "/tmp/woc-card-packs-XXXXXX";
    return mkdtemp(d) ? d : "";
}

static void write_file(const std::string &path, const std::string &data)
{
    std::ofstream(path, std::ios::binary) << data;
}

static std::string read_file(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

/* the road font's packs, each script, the order and the cut */
static void scripts_test()
{
    const CardFont &road = card_font_road(), &dist = card_font_distance();
    Maneuver m;
    m.kind = Maneuver::Left;
    m.distance = "200 m";
    std::vector<uint8_t> card;

    /* lazy: none mapped for Latin, Greek and Cyrillic, at their first use
     * only the one a road name needs */
    card_pack_dir(WOC_FONTS);
    m.road = u8"Av. São José – Αθήνα / Москва «1»";
    render_turn_card(m, &card);
    render_turn_card(m, &card, true);
    ok("packs: none mapped for Latin, Greek and Cyrillic road names", none_mapped());
    card_line(dist, u8"테헤란로", 999, nullptr);
    ok("packs: none for the distance's font", none_mapped());
    m.road = u8"테헤란로 123";
    render_turn_card(m, &card);
    ok("packs: a Korean road name maps the Korean one alone", only_mapped({CardPack::Ko}));
    ok("text: the road's Korean, from its pack",
       points(card_line(road, u8"테헤란로 123", 999, nullptr)) ==
           std::vector<uint32_t>({0xD14C, 0xD5E4, 0xB780, 0xB85C, ' ', '1', '2', '3'}));
    ok("text: a Hangul syllable past KS X 1001 as ?",
       points(card_line(road, u8"똠로", 999, nullptr)) == std::vector<uint32_t>({'?', 0xB85C}));
    {
        const CardFont *kf = nullptr;
        const CardGlyph *ga = card_pack_glyph(CardPack::Ko, 0xAC00, &kf), *gH = card_glyph(road, 'H');
        ok("text: Hangul as tall as a line, on its baseline",
           ga && kf && gH && ga->h > gH->h && ga->h <= road.ascent + road.descent && ga->y < 0 && ga->y + ga->h > 0 &&
               ga->y >= -road.ascent - 2);
        const std::vector<CardRun> r = card_line(road, u8"가A", 999, nullptr);
        ok("text: a line's runs each with its own font", r.size() == 2 && r[0].f == kf && r[1].f == &road);
    }
    {
        std::vector<uint8_t> latin, korean;
        m.road = "Teheran-ro";
        render_turn_card(m, &latin);
        m.road = u8"테헤란로";
        render_turn_card(m, &korean);
        ok("card: a Korean road name drawn in the road's colour", light(korean, 62, 32, 200, 54) > 40 && korean != latin);
    }

    /* Japanese and Chinese: each region's pack, by the line */
    card_pack_dir(WOC_FONTS);
    card_line(road, u8"さくら通り", 999, nullptr);
    ok("packs: kana map the Japanese one alone", only_mapped({CardPack::Ja}));
    ok("text: kana, kanji and 々 from it",
       points(card_line(road, u8"代々木公園 さくら通り", 999, nullptr)) ==
           std::vector<uint32_t>({0x4EE3, 0x3005, 0x6728, 0x516C, 0x5712, ' ', 0x3055, 0x304F, 0x3089, 0x901A, 0x308A}));
    {
        /* after kana, a line of kanji alone from the Japanese pack too */
        const std::vector<CardRun> r = card_line(road, u8"東名高速", 999, nullptr);
        const CardFont *jf = nullptr;
        card_pack_glyph(CardPack::Ja, 0x6771, &jf);
        ok("text: after a line with kana, kanji from the Japanese pack", r.size() == 4 && r[0].f == jf &&
                                                                         only_mapped({CardPack::Ja}));
    }
    card_pack_dir(WOC_FONTS);
    {
        const CardFont *sc = nullptr, *tc = nullptr;
        card_line(road, u8"长安街", 999, nullptr);
        ok("packs: simplified hanzi map the Simplified Chinese one alone", only_mapped({CardPack::ZhHans}));
        const std::vector<CardRun> s = card_line(road, u8"长安街", 999, nullptr);
        card_pack_glyph(CardPack::ZhHans, 0x957F, &sc);
        ok("text: simplified hanzi from it", points(s) == std::vector<uint32_t>({0x957F, 0x5B89, 0x8857}) && s[0].f == sc);
        const std::vector<CardRun> t = card_line(road, u8"忠孝東路", 999, nullptr);
        card_pack_glyph(CardPack::ZhHant, 0x6771, &tc);
        ok("text: traditional hanzi from the Traditional Chinese pack, all of the line", t.size() == 4 && tc &&
               t[0].f == tc && t[2].f == tc);
        const std::vector<CardRun> u = card_line(road, u8"中山北路", 999, nullptr);
        ok("text: then hanzi both have from the Traditional one", u.size() == 4 && u[0].f == tc);
    }
    ok("text: fullwidth ASCII as ASCII, CJK punctuation kept",
       points(card_line(road, u8"国道１号（東京）、", 999, nullptr)).size() == 9 &&
           points(card_line(road, u8"国道１号（東京）、", 999, nullptr))[2] == '1' &&
           points(card_line(road, u8"国道１号（東京）、", 999, nullptr))[4] == '(');

    /* Hebrew: right to left, numbers left to right, brackets mirrored */
    ok("text: Hebrew in display order, a number left to right",
       points(card_line(road, u8"שדרות 12", 999, nullptr)) ==
           std::vector<uint32_t>({'1', '2', ' ', 0x5EA, 0x5D5, 0x5E8, 0x5D3, 0x5E9}));
    ok("text: a number with a separator kept whole, brackets mirrored",
       points(card_line(road, u8"כביש 4/2 (צפון)", 999, nullptr)) ==
           std::vector<uint32_t>({'(', 0x5DF, 0x5D5, 0x5E4, 0x5E6, ')', ' ', '4', '/', '2', ' ', 0x5E9, 0x5D9, 0x5D1, 0x5DB}));
    ok("text: Latin in a Hebrew line left to right",
       points(card_line(road, u8"יציאה A1", 999, nullptr)) ==
           std::vector<uint32_t>({'A', '1', ' ', 0x5D4, 0x5D0, 0x5D9, 0x5E6, 0x5D9}));
    ok("text: Hebrew in a Latin line right to left",
       points(card_line(road, u8"Route 1 שדרה", 999, nullptr)) ==
           std::vector<uint32_t>({'R', 'o', 'u', 't', 'e', ' ', '1', ' ', 0x5D4, 0x5E8, 0x5D3, 0x5E9}));
    ok("text: Hebrew points dropped", points(card_line(road, u8"שָׁלוֹם", 999, nullptr)) ==
                                          std::vector<uint32_t>({0x5DD, 0x5D5, 0x5DC, 0x5E9}));
    {
        int w = 0, cut = 0;
        card_line(road, u8"שדרות רוטשילד תל אביב יפו", 999, &w);
        const std::vector<CardRun> r = card_line(road, u8"שדרות רוטשילד תל אביב יפו", 80, &cut);
        ok("text: a Hebrew line cut at its end, the ellipsis at its left",
           w > 80 && cut <= 80 && !r.empty() && r.front().g->cp == 0x2026 && r.back().g->cp == 0x5E9);
    }

    /* Arabic: joined, lam-alef as one, right to left */
    /* (shin initial, alef final; reh and ain alone: alef joins no letter after it) */
    ok("text: Arabic joined, in display order",
       points(card_line(road, u8"شارع", 999, nullptr)) == std::vector<uint32_t>({0xFEC9, 0xFEAD, 0xFE8E, 0xFEB7}));
    ok("text: lam-alef as one, a word's letters each as its place asks",
       points(card_line(road, u8"الملك", 999, nullptr)) == std::vector<uint32_t>({0xFEDA, 0xFEE0, 0xFEE4, 0xFEDF, 0xFE8D}) &&
           points(card_line(road, u8"سلام", 999, nullptr)) == std::vector<uint32_t>({0xFEE1, 0xFEFC, 0xFEB3}));
    ok("text: Persian letters, ZWNJ parting two",
       points(card_line(road, u8"پل", 999, nullptr)) == std::vector<uint32_t>({0xFEDE, 0xFB58}) &&
           points(card_line(road, u8"پ‌ل", 999, nullptr)) == std::vector<uint32_t>({0xFEDD, 0xFB56}));
    ok("text: an Arabic number and a European one after Arabic, left to right",
       points(card_line(road, u8"مخرج ٤١ و 41", 999, nullptr)) ==
           std::vector<uint32_t>({'4', '1', ' ', 0xFEED, ' ', 0x664, 0x661, ' ', 0xFE9D, 0xFEAE, 0xFEA8, 0xFEE3}));
    ok("text: Arabic vowels dropped", points(card_line(road, u8"شَارِع", 999, nullptr)) ==
                                         std::vector<uint32_t>({0xFEC9, 0xFEAD, 0xFE8E, 0xFEB7}));
    {
        int cut = 0;
        const std::vector<CardRun> r = card_line(road, u8"شارع الملك فهد بن عبد العزيز", 60, &cut);
        /* cut after بن's ب or earlier: the last letter kept is joined as a last one */
        bool last_free = !r.empty() && r.front().g->cp == 0x2026 && cut <= 60;
        for (size_t i = 1; i < r.size() && i < 2; i++) {
            const uint32_t cp = r[i].g->cp;
            last_free = last_free && cp != 0xFE91 && cp != 0xFE92 && cp != 0xFEDF && cp != 0xFEE0 && cp != 0xFED3;
        }
        ok("text: an Arabic line cut at its end, the letter before the ellipsis joined as a last one", last_free);
    }

    /* Thai: marks over their letter, a tone mark over a vowel raised */
    {
        const std::vector<CardRun> r = card_line(road, u8"ที่น้ำ", 999, nullptr);
        ok("text: Thai marks with no advance of their own",
           r.size() == 6 && r[1].g->adv16 == 0 && r[2].g->adv16 == 0 && r[1].x16 == r[2].x16 && r[1].x16 == r[0].x16 + r[0].g->adv16);
        ok("text: a Thai tone mark over a vowel raised above it, over SARA AM too",
           r.size() == 6 && r[1].dy == 0 && r[2].dy < 0 && r[2].dy + r[2].g->y + r[2].g->h < r[1].g->y &&
               r[4].dy < 0 && r[0].dy == 0);
        ok("text: a Thai tone mark alone not raised", card_line(road, u8"ป่า", 999, nullptr)[1].dy == 0);
        int full = 0;
        card_line(road, u8"ถนนสุขุมวิท ซอย 11", 999, &full);
        const std::vector<CardRun> c = card_line(road, u8"ถนนสุขุมวิท ซอย 11", full - 12, nullptr);
        ok("text: a Thai line cut before a letter, not before its mark",
           c.size() >= 2 && c.back().g->cp == 0x2026 && c[c.size() - 2].g->adv16 > 0 && c[c.size() - 2].g->cp != ' ');
    }
    ok("text: Georgian and Armenian from their packs",
       points(card_line(road, u8"რუსთაველი", 999, nullptr)) ==
               std::vector<uint32_t>({0x10E0, 0x10E3, 0x10E1, 0x10D7, 0x10D0, 0x10D5, 0x10D4, 0x10DA, 0x10D8}) &&
           points(card_line(road, u8"Մաշտոց", 999, nullptr)) ==
               std::vector<uint32_t>({0x544, 0x561, 0x577, 0x57F, 0x578, 0x581}));
    ok("text: an accent written apart and a joiner dropped",
       points(card_line(road, u8"Café a‍b", 999, nullptr)) ==
           std::vector<uint32_t>({'C', 'a', 'f', 'e', ' ', 'a', 'b'}));
    ok("text: ZWNJ at a line's start dropped, and in the distance's font",
       points(card_line(road, u8" ‌ abc", 999, nullptr)) == std::vector<uint32_t>({'a', 'b', 'c'}) &&
           points(card_line(dist, u8"200‌m", 999, nullptr)) == std::vector<uint32_t>({'2', '0', '0', 'm'}));
    ok("packs: each script's mapped once used",
       card_pack_mapped(CardPack::He) && card_pack_mapped(CardPack::Ar) && card_pack_mapped(CardPack::Th) &&
           card_pack_mapped(CardPack::Ka) && card_pack_mapped(CardPack::Hy));

    /* a pack missing or not one: tried once, its letters '?' */
    {
        const std::string dir = scratch_dir();
        card_pack_dir(dir);
        ok("packs: missing, a Korean road name as ?",
           points(card_line(road, u8"테헤란로", 999, nullptr)) == std::vector<uint32_t>({'?', '?', '?', '?'}) &&
               none_mapped());
        write_file(dir + "/card-ko.font", read_file(std::string(WOC_FONTS) + "/card-ko.font"));
        ok("packs: tried once, not again while the program runs",
           points(card_line(road, u8"테", 999, nullptr)) == std::vector<uint32_t>({'?'}) && none_mapped());
        card_pack_dir(dir);
        ok("packs: there at the next start, used", points(card_line(road, u8"테", 999, nullptr)) ==
                                                         std::vector<uint32_t>({0xD14C}));
        const std::string good = read_file(std::string(WOC_FONTS) + "/card-he.font");
        std::string bad = good;
        bad[0] = 'X';
        write_file(dir + "/card-he.font", bad);
        write_file(dir + "/card-ka.font", good.substr(0, good.size() - 1));
        std::string past = read_file(std::string(WOC_FONTS) + "/card-hy.font");
        /* every glyph's picture past the bits */
        uint32_t count;
        std::memcpy(&count, &past[12], 4);
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t off = 0x7FFFFFF0;
            std::memcpy(&past[20 + i * 12 + 8], &off, 4);
        }
        write_file(dir + "/card-hy.font", past);
        write_file(dir + "/card-th.font", "");
        card_pack_dir(dir);
        ok("packs: one not a pack (its name, its size, its glyphs' pictures) as ?",
           points(card_line(road, u8"ש", 999, nullptr)) == std::vector<uint32_t>({'?'}) &&
               points(card_line(road, u8"რ", 999, nullptr)) == std::vector<uint32_t>({'?'}) &&
               points(card_line(road, u8"Մ", 999, nullptr)) == std::vector<uint32_t>({'?'}) &&
               points(card_line(road, u8"ก", 999, nullptr)) == std::vector<uint32_t>({'?'}) &&
               !card_pack_mapped(CardPack::He) && !card_pack_mapped(CardPack::Ka) && !card_pack_mapped(CardPack::Th));
        ok("packs: a Thai tone mark's ? where its pack is not one, not raised",
           card_line(road, u8"ที่", 999, nullptr).size() == 3 && card_line(road, u8"ที่", 999, nullptr)[2].dy == 0);
        m.road = u8"Մաշտոց ש რ ก";
        render_turn_card(m, &card);
        ok("packs: a card drawn with them all the same", !card.empty());
        for (const char *f : {"ko", "he", "ka", "hy", "th"})
            unlink((dir + "/card-" + f + ".font").c_str());
        rmdir(dir.c_str());
    }
    card_pack_dir(WOC_FONTS);
}


/* The HUD's arrow (w wide): white pixels (the arrow, the digits), light
 * ones (the unit: 214,220,230), and pixels other than opaque black, in a
 * rectangle. */
static const uint8_t *hat(const std::vector<uint8_t> &c, unsigned w, unsigned x, unsigned y)
{
    return &c[((size_t)y * w + x) * 4];
}
static unsigned hud_white(const std::vector<uint8_t> &c, unsigned w, unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++)
            n += hat(c, w, x, y)[0] > 240 && hat(c, w, x, y)[2] > 240;
    return n;
}
static unsigned hud_unit(const std::vector<uint8_t> &c, unsigned w, unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++) {
            const uint8_t *p = hat(c, w, x, y);
            n += p[0] >= 200 && p[0] <= 220 && p[2] >= 216 && p[2] <= 236;
        }
    return n;
}
static unsigned hud_ink(const std::vector<uint8_t> &c, unsigned w, unsigned x0, unsigned y0, unsigned x1, unsigned y1)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++) {
            const uint8_t *p = hat(c, w, x, y);
            n += p[0] > 40 || p[1] > 40 || p[2] > 40;
        }
    return n;
}
/* the columns with ink, from the first to the last; false: none */
static bool hud_ink_cols(const std::vector<uint8_t> &c, unsigned w, unsigned h, unsigned x0, unsigned *first,
                         unsigned *last)
{
    bool any = false;
    for (unsigned x = x0; x < w; x++)
        if (hud_ink(c, w, x, 0, x + 1, h)) {
            if (!any)
                *first = x;
            *last = x;
            any = true;
        }
    return any;
}

/* The navigation link turn_pass takes from (V8): GuidanceLink::take's
 * shape, the manoeuvre handed over when changed, the facts each call. */
struct FakeLink {
    bool changed = false;
    Maneuver m;
    TurnFacts f;
    int takes = 0;
    bool take(Maneuver *out, TurnFacts *facts)
    {
        takes++;
        *facts = f;
        if (!changed)
            return false;
        *out = m;
        changed = false;
        return true;
    }
};

/* main.cpp's server as turn_pass tells it (V8): into a TurnStatus, the
 * manoeuvres handed over counted. */
struct FakeOut {
    TurnStatus *status;
    int64_t now;
    int guided;
    void set_guided(const Maneuver &m)
    {
        guided++;
        status->set(m, now);
    }
    void set_turn_facts(const TurnFacts &f) { status->set_facts(f); }
};

/* control.cpp's json_escape (control.cpp is the Linux build's) */
static std::string escape(const std::string &s)
{
    std::string o = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') { o.push_back('\\'); o.push_back(c); }
        else if (c == '\n') o += "\\n";
        else if ((unsigned char)c < 0x20) o.push_back(' ');
        else o.push_back(c);
    }
    return o + "\"";
}

/* The HUD's turn arrow, its place, its setting, the kinds' names and the
 * status line's turn fields. */
static void hud_card()
{
    Maneuver m;
    m.kind = Maneuver::Left;
    m.distance = "1,5 km";
    m.road = "Rua Exemplo";
    m.arrival = "14:05";
    m.remaining = "12 min";
    std::vector<uint8_t> c;
    render_hud_card(m, &c);
    const unsigned W = kHudCardW, H = kHudCardH;
    ok("hud: 176x72 RGBA at scale 1", W == 176 && H == 72 && c.size() == (size_t)W * H * 4);
    bool opaque = true, black_edge = true;
    for (size_t i = 3; i < c.size(); i += 4)
        opaque = opaque && c[i] == 255;
    for (unsigned x = 0; x < W; x++)
        black_edge = black_edge && !hud_ink(c, W, x, 0, x + 1, 2) && !hud_ink(c, W, x, H - 2, x + 1, H);
    ok("hud: an opaque plate, black (clear glass on the HUD) at its edges", opaque && black_edge);
    ok("hud: the white arrow in its left square, about 64 px", hud_white(c, W, 4, 4, 68, 68) > 400 &&
                                                                 hud_ink(c, W, 0, 0, 4, H) == 0);
    unsigned first = 0, last = 0;
    const bool text = hud_ink_cols(c, W, H, 70, &first, &last);
    ok("hud: \"1,5 km\" whole on one line right of the arrow, inside the plate",
       text && first >= 72 && last <= W - 4 && hud_white(c, W, 72, 4, 124, 68) > 200 &&
           hud_unit(c, W, 124, 30, W - 4, 56) > 40);
    /* the digits large: taller than the distance's 26 px font's 19 (the
     * first digit's columns, not the comma's below the line) */
    unsigned top = H, bottom = 0;
    for (unsigned y = 0; y < H; y++)
        if (hud_white(c, W, 72, y, 92, y + 1)) {
            top = y < top ? y : top;
            bottom = y;
        }
    ok("hud: the digits about 34 px (24-26 px tall), in the middle of the arrow's height",
       bottom >= top && bottom - top + 1 >= 23 && bottom - top + 1 <= 27 && top + bottom >= 64 && top + bottom <= 80);
    ok("hud: no road, no arrival time (nothing below the line)", hud_ink(c, W, 72, 60, W, H) == 0);
    /* a longer number: the unit below it */
    m.distance = "12,5 km";
    std::vector<uint8_t> two;
    render_hud_card(m, &two);
    ok("hud: \"12,5 km\" too wide for one line: the unit below the number, inside the plate",
       hud_ink_cols(two, W, H, 70, &first, &last) && last <= W - 4 && hud_unit(two, W, 72, 44, 120, 70) > 40 &&
           hud_unit(two, W, 124, 0, W, H) == 0 && hud_white(two, W, 72, 4, W, 40) > 200);
    m.distance = "1.234,5 km";
    render_hud_card(m, &two);
    ok("hud: \"1.234,5 km\": the number still inside the plate", hud_ink_cols(two, W, H, 70, &first, &last) &&
                                                                  last <= W - 2);
    m.distance.clear();
    render_hud_card(m, &two);
    ok("hud: no distance: the arrow alone", hud_white(two, W, 4, 4, 68, 68) > 400 && hud_ink(two, W, 70, 0, W, H) == 0);
    /* a roundabout: the grey ring, the way round and its exit */
    Maneuver r;
    r.kind = Maneuver::Roundabout;
    r.distance = "100 m";
    r.exit_deg = 90;
    std::vector<uint8_t> right, left;
    render_hud_card(r, &right);
    r.exit_deg = -90;
    render_hud_card(r, &left);
    unsigned grey_px = 0;
    for (unsigned y = 4; y < 68; y++)
        for (unsigned x = 4; x < 68; x++) {
            const uint8_t *p = hat(right, W, x, y);
            grey_px += p[0] >= 112 && p[0] <= 124 && p[2] >= 134 && p[2] <= 146;
        }
    ok("hud: a roundabout, its ring grey, its exit where it leads (right of the ring at 90, left at -90)",
       grey_px > 40 && hud_white(right, W, 50, 20, 68, 48) > hud_white(right, W, 4, 20, 22, 48) + 20 &&
           hud_white(left, W, 4, 20, 22, 48) > hud_white(left, W, 50, 20, 68, 48) + 20);
    Maneuver o;
    o.kind = Maneuver::Other;
    o.distance = "70 m";
    std::vector<uint8_t> dot;
    render_hud_card(o, &dot);
    const unsigned dw = hud_white(dot, W, 4, 4, 68, 68);
    ok("hud: an arrow not known: a dot in the middle of its square", dw > 100 && dw < 450 &&
                                                                     hud_white(dot, W, 26, 26, 46, 46) == dw);
    std::vector<uint8_t> none;
    render_hud_card(Maneuver(), &none);
    bool clear = none.size() == (size_t)W * H * 4;
    for (uint8_t b : none)
        clear = clear && b == 0;
    ok("hud: no manoeuvre: nothing (all transparent)", clear);
    std::vector<uint8_t> big;
    m.distance = "200 m";
    render_hud_card(m, &big, 4.0f / 3);
    unsigned bw = 0, bh = 0;
    hud_card_size(4.0f / 3, &bw, &bh);
    ok("hud: at 4/3 (the 800x480 HUD's) 235x96", bw == 235 && bh == 96 && big.size() == (size_t)bw * bh * 4 &&
                                                   hud_white(big, bw, 5, 5, 90, 90) > 700);

    /* T1: its place by the HUD's size: the tall card where it fits, the
     * arrow's alone where only that fits */
    HudCardPlace p;
    ok("T1 hud place: the F Series HUD (480x240): the tall card 258,62, 176x128, inside its free right part "
       "(228-440, 60-193)",
       hud_card_place(480, 240, &p) && p.x == 258 && p.y == 62 && p.w == 176 && p.h == 128 && p.scale == 1 &&
           p.tall && p.x >= 228 && p.y >= 60 && p.x + (int)p.w <= 440 && p.y + (int)p.h <= 193);
    ok("T1 hud place: the 800x480 HUD: 235x171 at 496,108, inside what it shows (60-740, 90-390)",
       hud_card_place(800, 480, &p) && p.x == 496 && p.y == 108 && p.w == 235 && p.h == 171 && p.tall &&
           p.x + (int)p.w <= 740 - 8 && p.y + (int)p.h <= 390);
    ok("T1 hud place: another size (1280x480): 8 % in from its top right corner, at scale 1, tall",
       hud_card_place(1280, 480, &p) && p.w == 176 && p.h == 128 && p.x == 1002 && p.y == 38 && p.tall);
    ok("T1 hud place: a HUD with room for the arrow's card only (400x100): it, not tall (no room for a camera)",
       hud_card_place(400, 100, &p) && p.w == 176 && p.h == 72 && p.x == 400 - 176 - 32 && p.y == 8 && !p.tall);
    ok("T1 hud place: a HUD too small for it: none", !hud_card_place(160, 100, &p) && !hud_card_place(0, 0, &p));

    /* the kinds' names */
    bool names = true;
    for (int k = Maneuver::None; k <= Maneuver::Other; k++) {
        Maneuver::Kind back = Maneuver::None;
        names = names && maneuver_kind(maneuver_kind_name((Maneuver::Kind)k), &back) && back == (Maneuver::Kind)k;
    }
    ok("kinds: each kind's name read back as the kind",
       names && std::string(maneuver_kind_name(Maneuver::UTurnRight)) == "uturn_right" &&
           std::string(maneuver_kind_name(Maneuver::Roundabout)) == "roundabout");

    /* the status line's turn fields */
    const std::string none2 = ",\"turn_v\":2,\"turn_kind\":\"none\",\"turn_m\":-1,\"turn_m_exact\":0,\"turn_m_age_ms\":-1,"
                              "\"turn_angle\":null,\"turn_side\":\"\",\"route_state\":\"\",\"turn2\":\"none\",\"turn2_gap_m\":-1";
    TurnStatus ts;
    ok("V1 turn fields: none, format 2's after the five, each its value for none",
       ts.fields(0, 5000, escape) ==
           ",\"turn\":\"none\",\"turn_exit_deg\":0,\"turn_dist\":\"\",\"turn_src\":\"\",\"turn_age_ms\":-1" + none2);
    Maneuver g;
    g.kind = Maneuver::Left;
    g.distance = "200 m";
    g.road = "Secret Street 1";
    ts.set(g, 1000);
    ok("turn fields: CarPlay's left in 200 m, set 250 ms ago, no road; no facts yet: the card's kind, nothing else",
       ts.fields(0, 1250, escape) ==
           ",\"turn\":\"left\",\"turn_exit_deg\":0,\"turn_dist\":\"200 m\",\"turn_src\":\"carplay\",\"turn_age_ms\":250"
           ",\"turn_v\":2,\"turn_kind\":\"left\",\"turn_m\":-1,\"turn_m_exact\":0,\"turn_m_age_ms\":-1,\"turn_angle\":null,"
           "\"turn_side\":\"\",\"route_state\":\"\",\"turn2\":\"none\",\"turn2_gap_m\":-1" &&
           ts.fields(0, 1250, escape).find("Secret") == std::string::npos);
    /* V2: the phone's left in 287 m shown as "300 m", its metres 420 ms old,
     * a right 140 m after it, traffic keeping right */
    g.distance = "300 m";
    ts.set(g, 2000);
    TurnFacts f;
    f.kind = Maneuver::Left;
    f.metres = 287;
    f.exact = true;
    f.metres_at = 1584;
    f.has_angle = true;
    f.angle = -92;
    f.side = TurnFacts::KeepsRight;
    f.state = TurnFacts::Guiding;
    f.next = Maneuver::Right;
    f.next_gap = 140;
    ts.set_facts(f);
    ok("V2 turn fields: CarPlay's left with its own metres, each field in its order and value",
       ts.fields(0, 2004, escape) ==
           ",\"turn\":\"left\",\"turn_exit_deg\":0,\"turn_dist\":\"300 m\",\"turn_src\":\"carplay\",\"turn_age_ms\":4"
           ",\"turn_v\":2,\"turn_kind\":\"left\",\"turn_m\":287,\"turn_m_exact\":1,\"turn_m_age_ms\":420,\"turn_angle\":-92,"
           "\"turn_side\":\"right\",\"route_state\":\"guiding\",\"turn2\":\"right\",\"turn2_gap_m\":140");
    ts.confirm(3000);
    const std::string aa = ts.fields(1, 3010, escape), tail = ",\"turn_src\":\"aa\",\"turn_age_ms\":10,\"turn_v\":2,";
    ok("V3 turn fields: confirmed by the loop: turn_age_ms from then, the metres' age from when they came",
       aa.find(tail) != std::string::npos && aa.find(",\"turn_m_age_ms\":1426,") != std::string::npos);
    f.exact = false;
    f.metres = 300;
    f.next_gap = -1;
    f.state = TurnFacts::Rerouting;
    f.side = TurnFacts::SideUnknown;
    f.has_angle = false;
    ts.set_facts(f);
    ok("V4 turn fields: metres read from the distance shown, rerouting, no angle, side or gap",
       ts.fields(-1, 3010, escape).find(",\"turn_m\":300,\"turn_m_exact\":0,\"turn_m_age_ms\":1426,\"turn_angle\":null,"
                                        "\"turn_side\":\"\",\"route_state\":\"rerouting\",\"turn2\":\"right\","
                                        "\"turn2_gap_m\":-1") != std::string::npos);
    f.metres = -1;
    f.exact = true;
    f.next = Maneuver::None;
    f.next_gap = 50;
    ts.set_facts(f);
    ok("V4 turn fields: no metres: not exact, no age; no next: no gap",
       ts.fields(0, 3010, escape).find(",\"turn_m\":-1,\"turn_m_exact\":0,\"turn_m_age_ms\":-1,") != std::string::npos &&
           ts.fields(0, 3010, escape).find(",\"turn2\":\"none\",\"turn2_gap_m\":-1") != std::string::npos);
    g.kind = Maneuver::Roundabout;
    g.exit_deg = -90;
    g.distance = "1,5 km";
    ts.set(g, 3000);
    TurnFacts ring;
    ring.kind = Maneuver::Roundabout;
    ring.metres = 1500;
    ring.metres_at = 3000;
    ring.has_angle = true;
    ring.angle = -90;
    ring.side = TurnFacts::KeepsRight;
    ring.state = TurnFacts::Guiding;
    ts.set_facts(ring);
    ok("turn fields: the route box's roundabout, its exit, also as turn_angle",
       ts.fields(-1, 3000, escape) == ",\"turn\":\"roundabout\",\"turn_exit_deg\":-90,\"turn_dist\":\"1,5 km\","
                                      "\"turn_src\":\"bmw\",\"turn_age_ms\":0,\"turn_v\":2,\"turn_kind\":\"roundabout\","
                                      "\"turn_m\":1500,\"turn_m_exact\":0,\"turn_m_age_ms\":0,\"turn_angle\":-90,"
                                      "\"turn_side\":\"right\",\"route_state\":\"guiding\",\"turn2\":\"none\","
                                      "\"turn2_gap_m\":-1");
    ring.has_angle = false;
    ts.set_facts(ring);
    ok("V5 turn fields: a roundabout's turn_angle is its turn_exit_deg, whatever the facts say",
       ts.fields(-1, 3000, escape).find(",\"turn_angle\":-90,") != std::string::npos);
    /* V6: the route box's roundabout where traffic keeps left (route_box_facts,
     * route_box_test): the card's plain mark, the ring in the facts */
    Maneuver lht;
    lht.kind = Maneuver::Other;
    lht.distance = "200 m";
    ts.set(lht, 4000);
    TurnFacts l;
    l.kind = Maneuver::Roundabout;
    l.metres = 200;
    l.metres_at = 4000;
    l.has_angle = true;
    l.angle = -90;
    l.side = TurnFacts::KeepsLeft;
    l.state = TurnFacts::Guiding;
    ts.set_facts(l);
    ok("V6 turn fields: the route box's roundabout where traffic keeps left: turn other, exit 0 (as format 1); "
       "turn_kind roundabout, turn_angle -90, turn_side left",
       ts.fields(-1, 4000, escape) == ",\"turn\":\"other\",\"turn_exit_deg\":0,\"turn_dist\":\"200 m\","
                                      "\"turn_src\":\"bmw\",\"turn_age_ms\":0,\"turn_v\":2,\"turn_kind\":\"roundabout\","
                                      "\"turn_m\":200,\"turn_m_exact\":0,\"turn_m_age_ms\":0,\"turn_angle\":-90,"
                                      "\"turn_side\":\"left\",\"route_state\":\"guiding\",\"turn2\":\"none\","
                                      "\"turn2_gap_m\":-1");
    l.metres_at = 4500;
    ts.set_facts(l);
    ok("V6 turn fields: metres timed later than the write: age 0, never negative",
       ts.fields(-1, 4000, escape).find(",\"turn_m_age_ms\":0,") != std::string::npos);
    g.kind = Maneuver::Right;
    g.distance = "3 \"mi\"";
    ts.set(g, 3000);
    ts.set_facts(TurnFacts());
    ok("turn fields: an exit only for a roundabout; the distance escaped",
       ts.fields(-1, 3000, escape).find("\"turn_exit_deg\":0,\"turn_dist\":\"3 \\\"mi\\\"\"") != std::string::npos);
    ts.set(Maneuver(), 4000);
    ts.set_facts(f);
    ts.confirm(9000);
    ok("V7 turn fields: none again: no age, no source, and none of the facts left over",
       ts.fields(0, 9000, escape) ==
           ",\"turn\":\"none\",\"turn_exit_deg\":0,\"turn_dist\":\"\",\"turn_src\":\"\",\"turn_age_ms\":-1" + none2);

    /* V8: the main loop's pass (turn_pass), as main.cpp makes it with GuidanceLink */
    {
        TurnStatus st;
        FakeLink link;
        FakeOut out{&st, 1000, 0};
        link.changed = true;
        link.m.kind = Maneuver::Left;
        link.m.distance = "300 m";
        link.f.kind = Maneuver::Left;
        link.f.metres = 287;
        link.f.exact = true;
        link.f.metres_at = 1000;
        link.f.state = TurnFacts::Guiding;
        turn_pass(link, out);
        ok("V8 turn_pass: a new manoeuvre handed over once, its facts with it",
           link.takes == 1 && out.guided == 1 && st.maneuver() == link.m &&
               st.fields(0, 1000, escape).find(",\"turn_m\":287,\"turn_m_exact\":1,\"turn_m_age_ms\":0,") !=
                   std::string::npos &&
               st.fields(0, 1000, escape).find(",\"route_state\":\"guiding\",") != std::string::npos);
        link.f.metres = 240;
        link.f.metres_at = 2000;
        link.f.state = TurnFacts::Rerouting;
        out.now = 2000;
        turn_pass(link, out);
        ok("V8 turn_pass: the same manoeuvre, not handed over again; its new facts each pass",
           link.takes == 2 && out.guided == 1 &&
               st.fields(0, 2000, escape).find(",\"turn_m\":240,\"turn_m_exact\":1,\"turn_m_age_ms\":0,") !=
                   std::string::npos &&
               st.fields(0, 2000, escape).find(",\"route_state\":\"rerouting\",") != std::string::npos);
        link.changed = true;
        link.m = Maneuver();
        link.f = TurnFacts();
        turn_pass(link, out);
        ok("V8 turn_pass: none: none of the facts left over",
           out.guided == 2 && st.fields(0, 3000, escape).find(none2) != std::string::npos);
    }
}

/* Pixels of exactly r,g,b (opaque) in a rectangle of a w wide picture. */
static unsigned hud_rgb(const std::vector<uint8_t> &c, unsigned w, unsigned x0, unsigned y0, unsigned x1, unsigned y1,
                        uint8_t r, uint8_t g, uint8_t b)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++) {
            const uint8_t *p = hat(c, w, x, y);
            n += p[0] == r && p[1] == g && p[2] == b && p[3] == 255;
        }
    return n;
}
/* Pixels of a tone's colour, whole or antialiased over the black plate
 * (its channels in the same proportions): 'a' amber (255,176,0), 'r' red
 * (255,72,56), in a rectangle. */
static unsigned hud_tone(const std::vector<uint8_t> &c, unsigned w, unsigned x0, unsigned y0, unsigned x1, unsigned y1,
                         char tone)
{
    unsigned n = 0;
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = x0; x < x1; x++) {
            const uint8_t *p = hat(c, w, x, y);
            if (p[0] < 80)
                continue;
            const float g = p[1] / (float)p[0], b = p[2] / (float)p[0];
            n += tone == 'a' ? g > 0.6f && g < 0.78f && b < 0.1f : g > 0.2f && g < 0.36f && b > 0.14f && b < 0.3f;
        }
    return n;
}
/* rows y0..y1 of a w wide picture all of alpha a (and, for 0, colour 0) */
static bool hud_rows_alpha(const std::vector<uint8_t> &c, unsigned w, unsigned y0, unsigned y1, uint8_t a)
{
    for (unsigned y = y0; y < y1; y++)
        for (unsigned x = 0; x < w; x++) {
            const uint8_t *p = hat(c, w, x, y);
            if (p[3] != a || (a == 0 && (p[0] || p[1] || p[2])))
                return false;
        }
    return true;
}

/* The tall HUD card (T2-T9): a camera under the arrow, or alone. */
static void hud_cam_card()
{
    const unsigned W = kHudCardW, H = kHudCardTallH, Y = kHudCamY;
    /* T2: the arrow's rows are the arrow's card byte for byte (its drawing
     * as in 0.17), the rest transparent */
    bool same = true, below = true;
    const char *dists[] = {"1,5 km", "12,5 km", "200 m", ""};
    for (int k = Maneuver::Straight; k <= Maneuver::Other; k++)
        for (const char *d : dists) {
            Maneuver m;
            m.kind = (Maneuver::Kind)k;
            m.distance = d;
            m.exit_deg = k * 40 - 150;
            std::vector<uint8_t> low, tall;
            render_hud_card(m, &low);
            render_hud_card(m, HudCam(), &tall);
            same = same && tall.size() == (size_t)W * H * 4 && low.size() == (size_t)W * kHudCardH * 4 &&
                   std::memcmp(tall.data(), low.data(), low.size()) == 0;
            below = below && hud_rows_alpha(tall, W, kHudCardH, H, 0);
        }
    ok("T2 tall card, no camera: rows 0-71 the arrow's card byte for byte (every kind, four distances)", same);
    ok("T2 tall card, no camera: rows 72-127 transparent", below);
    std::vector<uint8_t> none;
    render_hud_card(Maneuver(), HudCam(), &none);
    ok("T2 tall card, neither: all transparent", none.size() == (size_t)W * H * 4 && hud_rows_alpha(none, W, 0, H, 0));

    /* T3: a camera alone (a point, 60, 350 m) in each tone */
    HudCam cam;
    cam.kind = HudCam::Point;
    cam.type = "fixed";
    cam.lim = 60;
    cam.m = 350;
    cam.over = 12;
    const struct {
        char tone;
        uint8_t r, g, b;
    } tones[] = {{'n', 255, 255, 255}, {'a', 255, 176, 0}, {'r', 255, 72, 56}};
    std::vector<uint8_t> t3[3];
    for (int i = 0; i < 3; i++) {
        cam.tone = tones[i].tone;
        render_hud_card(Maneuver(), cam, &t3[i]);
    }
    const std::vector<uint8_t> &c = t3[0];
    ok("T3 camera alone: 176x128, rows 0-75 transparent (no arrow), the plate rows 76-127 opaque",
       c.size() == (size_t)W * H * 4 && hud_rows_alpha(c, W, 0, Y, 0) && hud_rows_alpha(c, W, Y, H, 255));
    ok("T3 camera alone: the ring's rim red (232,36,36) left, right, above and below its centre (30,102)",
       hud_rgb(c, W, 8, 101, 10, 103, 232, 36, 36) == 4 && hud_rgb(c, W, 50, 101, 52, 103, 232, 36, 36) == 4 &&
           hud_rgb(c, W, 29, 79, 31, 81, 232, 36, 36) == 4 && hud_rgb(c, W, 29, 123, 31, 125, 232, 36, 36) == 4);
    ok("T3 camera alone: the limit's digits white inside the ring", hud_rgb(c, W, 13, 87, 48, 118, 255, 255, 255) > 40);
    bool tone_ok = true;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            const unsigned n = hud_rgb(t3[i], W, 60, Y + 4, W, Y + 34, tones[j].r, tones[j].g, tones[j].b);
            tone_ok = tone_ok && (i == j ? n > 40 : n == 0);
        }
    ok("T3 camera alone: line 1 (350 m) in its tone's colour, n white, a amber, r red, and in no other", tone_ok);
    ok("T3 camera alone: \"+12\" on line 2 in the tone's colour at a and r, nothing at n",
       hud_ink(t3[0], W, 60, Y + 35, W, H) == 0 && hud_tone(t3[1], W, 60, Y + 35, W, H, 'a') > 20 &&
           hud_tone(t3[1], W, 60, Y + 35, W, H, 'r') == 0 && hud_tone(t3[2], W, 60, Y + 35, W, H, 'r') > 20 &&
           hud_tone(t3[2], W, 60, Y + 35, W, H, 'a') == 0);
    cam.lim = 130;
    cam.tone = 'n';
    std::vector<uint8_t> three;
    render_hud_card(Maneuver(), cam, &three);
    ok("T3 camera alone: three digits (130) white inside the ring, none on or past its rim",
       hud_white(three, W, 13, Y + 10, 48, Y + 42) > 15 && hud_white(three, W, 0, Y, 13, H) == 0 &&
           hud_white(three, W, 48, Y, 60, H) == 0 && hud_white(three, W, 0, Y, 60, Y + 9) == 0 &&
           hud_white(three, W, 0, Y + 43, 60, H) == 0);

    /* T4, T9: no limit: no ring; a traffic light for red_light, a stretch
     * of road for zone, a camera for the rest */
    auto icon = [&](const char *type, std::vector<uint8_t> *out) {
        HudCam n;
        n.kind = HudCam::Zone;
        n.type = type;
        n.m = 1200;
        render_hud_card(Maneuver(), n, out);
    };
    /* the camera's body: its top and bottom edges between its corners; a
     * stretch of road: its posts' columns left of the body and the way;
     * a traffic light: its three rings */
    auto camera_px = [&](const std::vector<uint8_t> &p) {
        return hud_white(p, W, 23, Y + 19, 38, Y + 21) + hud_white(p, W, 23, Y + 31, 38, Y + 33);
    };
    auto road_px = [&](const std::vector<uint8_t> &p) {
        return hud_white(p, W, 18, Y + 17, 19, Y + 35) + hud_white(p, W, 41, Y + 17, 42, Y + 35);
    };
    auto light_px = [&](const std::vector<uint8_t> &p) {
        return std::min(hud_white(p, W, 25, Y + 10, 36, Y + 18), hud_white(p, W, 25, Y + 34, 36, Y + 42));
    };
    std::vector<uint8_t> light, zone, mobile, fixed, avg;
    icon("red_light", &light);
    icon("zone", &zone);
    icon("mobile_zone", &mobile);
    icon("fixed", &fixed);
    icon("average_section", &avg);
    bool no_ring = true;
    for (const std::vector<uint8_t> *p : {&light, &zone, &mobile, &fixed, &avg})
        no_ring = no_ring && hud_rgb(*p, W, 0, Y, 60, H, 232, 36, 36) == 0;
    ok("T4 no limit: no ring", no_ring);
    ok("T4 no limit, red_light: a traffic light (three rings), no camera",
       light_px(light) > 4 && camera_px(light) == 0 && road_px(light) == 0);
    ok("T4 no limit, fixed: a camera", camera_px(fixed) > 20 && light_px(fixed) <= 4 && road_px(fixed) == 0);
    ok("T9 no limit, zone: a stretch of road (two posts and the way), not one pixel of the camera",
       road_px(zone) >= 30 && hud_white(zone, W, 24, Y + 25, 37, Y + 28) >= 30 && camera_px(zone) == 0 &&
           hud_white(zone, W, 26, Y + 22, 35, Y + 24) == 0);
    ok("T9 no limit, mobile_zone and average_section: a camera; red_light a traffic light",
       camera_px(mobile) > 20 && road_px(mobile) == 0 && camera_px(avg) > 20 && road_px(avg) == 0 &&
           light_px(light) > 4);

    /* T5: the plate's words */
    HudCam a;
    a.kind = HudCam::Avg;
    a.type = "average_section";
    a.lim = 90;
    a.avg = 123;
    a.m = 4200;
    a.tone = 'r';
    a.over = 33;
    HudCamLines l = hud_cam_lines(a);
    ok("T5 inside a section: \"123 km/h\" and \"AVG 4.2 km\", no +N",
       l.number == "123" && l.unit == "km/h" && l.words == "AVG 4.2 km" && l.over.empty());
    a.m = 0;
    l = hud_cam_lines(a);
    ok("T5 a section's ticket (no distance left): \"123 km/h\" and \"AVG\"",
       l.number == "123" && l.unit == "km/h" && l.words == "AVG");
    a.kind = HudCam::AvgAhead;
    a.m = 600;
    l = hud_cam_lines(a);
    ok("T5 a section ahead: \"600 m\" and \"AVG\"", l.number == "600" && l.unit == "m" && l.words == "AVG" &&
                                                           l.over.empty());
    HudCam z;
    z.kind = HudCam::Zone;
    z.type = "zone";
    z.m = 1200;
    z.tone = 'a';
    z.over = 12;
    l = hud_cam_lines(z);
    ok("T5 inside a zone: \"1.2 km\", \"ZONE\" and \"+12\"",
       l.number == "1.2" && l.unit == "km" && l.words == "ZONE" && l.over == "+12");
    z.type = "mobile_zone";
    z.m = 0;
    z.tone = 'n';
    l = hud_cam_lines(z);
    ok("T5 mobile cameras: \"MOBILE\" (never CHECK), no distance, no +N at n",
       l.words == "MOBILE" && l.number.empty() && l.unit.empty() && l.over.empty());
    z.kind = HudCam::ZoneAhead;
    z.type = "zone";
    z.m = 300;
    z.tone = 'r';
    l = hud_cam_lines(z);
    ok("T5 a zone ahead: \"300 m\" and \"ZONE\"", l.number == "300" && l.unit == "m" && l.words == "ZONE");
    cam.lim = 60;
    cam.tone = 'a';
    l = hud_cam_lines(cam);
    ok("T5 a point: \"350 m\", no words, \"+12\" at a", l.number == "350" && l.unit == "m" && l.words.empty() &&
                                                            l.over == "+12");
    std::vector<uint8_t> zone_px, mobile_px;
    z.kind = HudCam::Zone;
    z.m = 0;
    z.type = "zone";
    render_hud_card(Maneuver(), z, &zone_px);
    z.type = "mobile_zone";
    render_hud_card(Maneuver(), z, &mobile_px);
    unsigned zf = 0, zl = 0, mf = 0, ml = 0;
    ok("T5 MOBILE drawn wider than ZONE on line 2",
       hud_ink_cols(std::vector<uint8_t>(zone_px.begin() + (size_t)W * (Y + 35) * 4, zone_px.end()), W, H - Y - 35, 60,
                    &zf, &zl) &&
           hud_ink_cols(std::vector<uint8_t>(mobile_px.begin() + (size_t)W * (Y + 35) * 4, mobile_px.end()), W,
                        H - Y - 35, 60, &mf, &ml) &&
           ml > zl);

    /* T6: the distance */
    ok("T6 hud_cam_dist: 0, 350, 999 m; 1000, 1234, 9949 to a tenth; 9950, 12345 whole km",
       hud_cam_dist(0) == "0 m" && hud_cam_dist(350) == "350 m" && hud_cam_dist(999) == "999 m" &&
           hud_cam_dist(1000) == "1.0 km" && hud_cam_dist(1234) == "1.2 km" && hud_cam_dist(9949) == "9.9 km" &&
           hud_cam_dist(9950) == "10 km" && hud_cam_dist(12345) == "12 km");

    /* T7: at 4/3 (the 800x480 HUD's) */
    unsigned bw = 0, bh = 0, lw = 0, lh = 0;
    hud_card_size_tall(4.0f / 3, &bw, &bh);
    hud_card_size(4.0f / 3, &lw, &lh);
    Maneuver m;
    m.kind = Maneuver::Right;
    m.distance = "200 m";
    std::vector<uint8_t> big, big_low;
    cam.tone = 'n';
    render_hud_card(m, cam, &big, 4.0f / 3);
    render_hud_card(m, &big_low, 4.0f / 3);
    ok("T7 at 4/3: 235x171, the arrow's rows the arrow's 235x96 card, the plate below",
       bw == 235 && bh == 171 && big.size() == (size_t)bw * bh * 4 &&
           std::memcmp(big.data(), big_low.data(), big_low.size()) == 0 && hud_rows_alpha(big, bw, lh, 101, 0) &&
           hud_rows_alpha(big, bw, 101, bh, 255) && hud_rgb(big, bw, 0, 101, 80, bh, 232, 36, 36) > 100);

    /* T8: no distance (a zone's circle, mobile cameras): no line 1, line 2 there */
    HudCam circle;
    circle.kind = HudCam::Zone;
    circle.type = "zone";
    circle.lim = 50;
    circle.m = 0;
    std::vector<uint8_t> t8;
    render_hud_card(Maneuver(), circle, &t8);
    ok("T8 m 0: no pixel of line 1, line 2 (ZONE) there", hud_ink(t8, W, 60, Y, W, Y + 34) == 0 &&
                                                            hud_ink(t8, W, 60, Y + 35, W, H) > 40);
    circle.kind = HudCam::Point;
    circle.type = "fixed";
    render_hud_card(Maneuver(), circle, &t8);
    ok("T8 m 0 at a point: no line 1 either", hud_ink(t8, W, 60, Y, W, H) == 0);
}

int main()
{
    Maneuver::Kind k = Maneuver::None;
    ok("kinds by name", maneuver_kind("left", &k) && k == Maneuver::Left && maneuver_kind("uturn", &k) &&
                            k == Maneuver::UTurn && maneuver_kind("none", &k) && k == Maneuver::None &&
                            maneuver_kind("other", &k) && k == Maneuver::Other && maneuver_kind("keep_right", &k) &&
                            k == Maneuver::KeepRight && maneuver_kind("arrive_left", &k) && k == Maneuver::ArriveLeft &&
                            maneuver_kind("exit_left", &k) && k == Maneuver::ExitLeft &&
                            maneuver_kind("uturn_right", &k) && k == Maneuver::UTurnRight);
    ok("an unknown kind: refused", !maneuver_kind("sideways", &k) && !maneuver_kind("", &k));

    card_pack_dir(WOC_FONTS);
    const CardFont &road = card_font_road(), &dist = card_font_distance();
    int w = 0;
    ok("text: UTF-8, accents kept",
       points(card_line(road, "S\xC3\xA3o Jos\xC3\xA9 \xC3\x81rvore \xC4\x8C", 999, &w)) ==
           std::vector<uint32_t>({'S', 0xE3, 'o', ' ', 'J', 'o', 's', 0xE9, ' ', 0xC1, 'r', 'v', 'o', 'r', 'e', ' ', 0x10C}) &&
           w > 0);
    ok("text: Cyrillic in the road's font",
       points(card_line(road, "\xD0\x9C\xD0\xB8\xD1\x80", 999, nullptr)) == std::vector<uint32_t>({0x41C, 0x438, 0x440}));
    ok("text: a Vietnamese letter folded, an emoji and a stray byte as ?",
       points(card_line(road, "\xE1\xBA\xBF \xF0\x9F\x9A\x97 a\xC3", 999, nullptr)) ==
           std::vector<uint32_t>({'e', ' ', '?', ' ', 'a', '?'}));
    ok("text: the distance's font is ASCII: an accent as ?",
       points(card_line(dist, "2\xC2\xBD km", 999, nullptr)) == std::vector<uint32_t>({'2', '?', ' ', 'k', 'm'}));
    ok("text: spaces and controls as one space, none at the ends",
       points(card_line(road, "  a \t\n b  ", 999, nullptr)) == std::vector<uint32_t>({'a', ' ', 'b'}));
    int full = 0, cut = 0;
    card_line(road, "Avenida Longa Ficticia", 999, &full);
    const std::vector<CardRun> c100 = card_line(road, "Avenida Longa Ficticia", 100, &cut);
    ok("text: too wide, cut with an ellipsis within the room",
       full > 100 && cut <= 100 && cut > 60 && !c100.empty() && c100.back().g->cp == 0x2026 &&
           c100[c100.size() - 2].g->cp != ' ');
    int fit = 0;
    ok("text: one that fits is whole", points(card_line(road, "Av. Brasil", 999, &fit)).size() == 10 &&
                                           points(card_line(road, "Av. Brasil", fit, nullptr)).size() == 10);
    {
        int lw = 0;
        std::string long_road;
        for (int i = 0; i < 400; i++)
            long_road += i % 7 ? "Rua " : "\xED\x85\x8C ";
        const std::vector<CardRun> c = card_line(road, long_road, 200, &lw);
        ok("text: a road name of 1,600 bytes cut within the room",
           lw <= 200 && lw > 150 && !c.empty() && c.back().g->cp == 0x2026);
    }
    ok("text: nothing, no glyphs", card_line(road, "  ", 999, &w).empty() && w == 0);

    scripts_test();

    std::vector<uint8_t> none, left, right, far;
    Maneuver m;
    render_turn_card(m, &none);
    bool empty = none.size() == (size_t)kTurnCardW * kTurnCardH * 4;
    for (uint8_t b : none)
        empty = empty && b == 0;
    ok("no manoeuvre: a clear card", empty);

    m.kind = Maneuver::Left;
    m.distance = "200 m";
    m.road = "Av. Exemplo Comprida";
    render_turn_card(m, &left);
    ok("the plate: dark and nearly opaque in the middle, clear at the corners",
       at(left, 200, 30)[3] > 200 && at(left, 200, 30)[0] < 40 && at(left, 0, 0)[3] == 0 &&
           at(left, kTurnCardW - 1, kTurnCardH - 1)[3] == 0);
    ok("the arrow: white in the left square", white(left, 6, 4, 54, 52) > 150);
    ok("the distance and the road: text right of the arrow", white(left, 62, 7, 200, 28) > 100);
    m.kind = Maneuver::Right;
    render_turn_card(m, &right);
    ok("left and right: mirrored arrows",
       white(left, 6, 4, 18, 52) > 20 && white(left, 42, 4, 54, 52) == 0 && white(right, 42, 4, 54, 52) > 20 &&
           white(right, 6, 4, 18, 52) == 0);
    m.distance = "150 m";
    render_turn_card(m, &far);
    bool rows = true, changed = false;
    for (unsigned y = 0; y < kTurnCardH; y++)
        for (unsigned x = 0; x < kTurnCardW; x++)
            if (std::memcmp(at(right, x, y), at(far, x, y), 4)) {
                changed = true;
                rows = rows && y >= 7 && y < 28 && x >= 62;
            }
    ok("another distance: only the distance's rows change", changed && rows);
    std::vector<uint8_t> other;
    m.kind = Maneuver::Other;
    render_turn_card(m, &other);
    ok("an arrow not known: a dot in the middle of the square, no stroke",
       white(other, 22, 20, 38, 36) > 60 && white(other, 6, 42, 54, 52) == 0 && white(other, 6, 4, 54, 14) == 0 &&
           white(other, 62, 7, 200, 28) > 100);

    std::vector<uint8_t> keep, rb_right, rb_left, rb_back, flag, sharp;
    m.kind = Maneuver::KeepRight;
    render_turn_card(m, &keep);
    ok("keep right: the left branch grey, the head white on the right",
       grey(keep, 6, 4, 30, 30) > 20 && white(keep, 30, 4, 54, 20) > 40 && white(keep, 6, 4, 24, 20) == 0);
    m.kind = Maneuver::Roundabout;
    m.exit_deg = 90;
    render_turn_card(m, &rb_right);
    ok("roundabout, the first exit right: the ring's left grey, the arm and head right",
       grey(rb_right, 6, 14, 30, 44) > 20 && white(rb_right, 44, 22, 54, 36) > 15 && white(rb_right, 6, 22, 20, 36) == 0);
    m.exit_deg = -90;
    render_turn_card(m, &rb_left);
    ok("roundabout, the exit left: round anticlockwise by the right, the head left, the quarter left of the way in grey",
       white(rb_left, 6, 22, 16, 36) > 15 && white(rb_left, 45, 14, 54, 44) == 0 && grey(rb_left, 30, 14, 54, 44) < 10 &&
           grey(rb_left, 6, 30, 30, 44) > 20);
    m.exit_deg = 180;
    render_turn_card(m, &rb_back);
    ok("roundabout, back: all but round, the head down on the left of the way in",
       white(rb_back, 6, 36, 22, 52) > 15 && rb_back != rb_left);
    m.exit_deg = 0;
    m.kind = Maneuver::Arrive;
    render_turn_card(m, &flag);
    ok("arrive: a chequered flag", white(flag, 23, 10, 43, 25) > 60 && grey(flag, 23, 10, 43, 25) > 60);
    m.kind = Maneuver::SharpRight;
    render_turn_card(m, &sharp);
    ok("sharp right: up the left, the head down on the right",
       white(sharp, 12, 30, 26, 50) > 40 && white(sharp, 36, 26, 54, 46) > 25);

    /* the arrival time's segment: a divider, the time in bold over the time left */
    {
        auto width = [](const CardFont &f, const char *t) {
            int w = 0;
            card_line(f, t, 999, &w);
            return w;
        };
        const int tw = width(dist, "14:05"), lw = width(road, "12 min"), end = (int)kTurnCardW - 12;
        const int div = end - (tw > lw ? tw : lw) - 12;
        Maneuver a;
        a.kind = Maneuver::Left;
        a.distance = "200 m";
        a.road = "Avenida Muito Comprida do Exemplo Distante";
        std::vector<uint8_t> plain, left_only, eta, eta_alone;
        render_turn_card(a, &plain);
        a.remaining = "12 min";
        render_turn_card(a, &left_only);
        ok("no arrival time: no segment, the card as without one, its road to the end",
           left_only == plain && divider(plain, 200, 10, 348, 46) == 0 && light(plain, 300, 32, 348, 52) > 20);
        a.arrival = "14:05";
        render_turn_card(a, &eta);
        ok("arrival: a thin grey divider down the card's right part", divider(eta, div, 10, div + 1, 46) >= 30 &&
                                                                       divider(eta, 62, 0, div, kTurnCardH) == 0);
        ok("arrival: the time in white bold at the first line's end", white(eta, end - tw, 7, end, 28) > 40);
        ok("arrival: the time left in grey below it, right-aligned", light(eta, end - lw, 32, end, 52) > 25);
        ok("arrival: the road ends before the divider", light(eta, 62, 32, div - 9, 52) > 60 && light(eta, div - 9, 32, div, 52) == 0);
        a.road.clear();
        render_turn_card(a, &eta_alone);
        ok("arrival: with the distance alone in the middle, the segment as it is",
           white(eta_alone, 62, 18, 200, 40) > 60 && divider(eta_alone, div, 10, div + 1, 46) >= 30 &&
               light(eta_alone, end - lw, 32, end, 52) > 25);
        a.road = "Rua Exemplo";
        a.remaining.clear();
        std::vector<uint8_t> no_left;
        render_turn_card(a, &no_left);
        ok("arrival without a time left: the time alone, in the middle of the segment's height",
           white(no_left, end - tw, 18, end, 40) > 40 && white(no_left, end - tw, 0, end, 16) == 0 &&
               light(no_left, end - tw, 44, end, 52) == 0);

        /* compact: one line, the time left where some of the road still fits */
        std::vector<uint8_t> low_eta, low_long, low_long_time;
        a.remaining = "12 min";
        a.road = "Rua Exemplo";
        render_turn_card(a, &low_eta, true);
        const int lseg = end - tw - 8 - lw;
        ok("compact: divider, time and time left at the line's end, the road before them",
           divider(low_eta, lseg - 10, 7, lseg - 9, 28) >= 15 && white(low_eta, lseg, 4, lseg + tw, 27) > 30 &&
               light(low_eta, end - lw, 4, end, 30) > 20 && light(low_eta, 125, 4, lseg - 20, 30) > 20);
        a.distance = "1.234,5 km";
        a.road = "Avenida Muito Comprida do Exemplo";
        render_turn_card(a, &low_long, true);
        a.remaining.clear();
        render_turn_card(a, &low_long_time, true);
        ok("compact: no room for the road with the time left: the time alone at the end",
           low_long == low_long_time && white(low_long, end - tw, 4, end, 27) > 30 &&
               divider(low_long, end - tw - 10, 7, end - tw - 9, 28) >= 15);
    }

    /* the compact card below the arrow: one line */
    m.kind = Maneuver::Left;
    m.distance = "200 m";
    m.road = "Rua Exemplo";
    std::vector<uint8_t> low, low_none;
    render_turn_card(m, &low, true);
    ok("compact: kTurnCardW x kTurnCardCompactH", low.size() == (size_t)kTurnCardW * kTurnCardCompactH * 4);
    ok("compact: the arrow smaller, in its left square",
       white(low, 6, 3, 34, 31) > 60 && white(low, 0, 0, 6, kTurnCardCompactH) == 0);
    ok("compact: the distance in bold right of the arrow", white(low, 42, 4, 120, 27) > 60);
    ok("compact: the road after the distance, on the same line", light(low, 125, 8, 348, 30) > 40);
    ok("compact: nothing written below the line", white(low, 36, 31, kTurnCardW, kTurnCardCompactH) == 0 &&
                                                        light(low, 36, 31, kTurnCardW, kTurnCardCompactH) == 0);
    m.distance.clear();
    std::vector<uint8_t> low_road;
    render_turn_card(m, &low_road, true);
    ok("compact: no distance, the road where the distance would start", light(low_road, 42, 8, 120, 30) > 40);
    m.kind = Maneuver::None;
    render_turn_card(m, &low_none, true);
    bool clear = low_none.size() == (size_t)kTurnCardW * kTurnCardCompactH * 4;
    for (uint8_t b : low_none)
        clear = clear && b == 0;
    ok("compact: no manoeuvre, no card", clear);

    /* the app's example over the navigation's, and its end (card_choice.h) */
    {
        CardChoice ch;
        Maneuver g, ex;
        g.kind = Maneuver::Right;
        g.distance = "300 m";
        ex.kind = Maneuver::Left;
        ex.distance = "200 m";
        ch.set_guided(g);
        ok("choice: the navigation's manoeuvre", ch.shown() == g && !ch.example());
        ch.set_example(ex, 1000);
        ok("choice: the app's example over it", ch.shown() == ex && ch.example());
        ok("choice: the example lasts its time", !ch.expire(1000 + CardChoice::kExampleMs - 1) && ch.shown() == ex);
        ok("choice: then ends on its own, the app's end or not, and the navigation's shows again",
           ch.expire(1000 + CardChoice::kExampleMs) && ch.shown() == g && !ch.expire(1000 + CardChoice::kExampleMs + 5000));
        ch.set_example(ex, 50000);
        ch.set_example(ex, 55000);
        ok("choice: another example starts its time again", !ch.expire(50000 + CardChoice::kExampleMs) && ch.example());
        ch.set_example(Maneuver(), 56000);
        ok("choice: the app's none ends it at once", !ch.example() && ch.shown() == g && !ch.expire(70000));
        g.distance = "100 m";
        ch.set_guided(g);
        ok("choice: the navigation's next one", ch.shown().distance == "100 m");
    }

    const std::string path = "/tmp/woc-turn-card-test-" + std::to_string(getpid()) + ".conf";
    unlink(path.c_str());
    ok("no saved choice: the configuration's top, as shipped", TurnCardSetting("top", path).mode() == TurnCardSetting::Top);
    ok("no saved choice: the configuration's off", TurnCardSetting("off", path).mode() == TurnCardSetting::Off);
    {
        TurnCardSetting s("top", path);
        ok("no saved choice, Android Auto's map (its own turn card): off", s.set_android_auto(true) && s.mode() == TurnCardSetting::Off &&
                                                                         std::string(s.name()) == "off");
        ok("no saved choice, CarPlay's map again: the configuration's top", s.set_android_auto(false) && s.mode() == TurnCardSetting::Top);
        ok("no change of map: nothing changes", !s.set_android_auto(false));
    }
    ok("the configuration's bottom and top",
       TurnCardSetting("bottom", path).mode() == TurnCardSetting::Bottom &&
           TurnCardSetting("top", path).mode() == TurnCardSetting::Top);
    ok("the configuration's other values: off", TurnCardSetting("1", path).mode() == TurnCardSetting::Off);
    {
        TurnCardSetting s("off", path);
        ok("the app's bottom", s.set("bottom") && s.mode() == TurnCardSetting::Bottom &&
                                   std::string(s.name()) == "bottom");
        ok("another choice: refused, nothing changed", !s.set("middle") && !s.set("") &&
                                                           s.mode() == TurnCardSetting::Bottom);
    }
    ok("after a restart: still bottom, over the configuration's off",
       TurnCardSetting("off", path).mode() == TurnCardSetting::Bottom);
    {
        TurnCardSetting s("top", path);
        ok("a saved choice over Android Auto's map too", !s.set_android_auto(true) && s.mode() == TurnCardSetting::Bottom);
    }
    {
        TurnCardSetting s("bottom", path);
        ok("the app's off", s.set("off") && s.mode() == TurnCardSetting::Off);
    }
    ok("after a restart: off, over the configuration's top", TurnCardSetting("top", path).mode() == TurnCardSetting::Off);
    std::ofstream(path) << "turn_card = sideways\n";
    ok("a saved value that is none of them: off", TurnCardSetting("top", path).mode() == TurnCardSetting::Off);
    std::ofstream(path) << "garbage\n";
    ok("a state file without the setting: off", TurnCardSetting("top", path).mode() == TurnCardSetting::Off);
    unlink(path.c_str());

    /* the HUD's turn arrow: the configuration's, then the app's beside the card's */
    ok("hud arrow: on by default and as shipped (1)", TurnCardSetting("top", path).hud() &&
                                                         TurnCardSetting("top", path, "1").hud());
    ok("hud arrow: the configuration's 0: off", !TurnCardSetting("top", path, "0").hud());
    ok("hud arrow: the configuration's other values: on", TurnCardSetting("top", path, "yes").hud());
    {
        TurnCardSetting s("top", path, "1");
        ok("hud arrow: the app's 0", s.set_hud("0") && !s.hud() && s.mode() == TurnCardSetting::Top);
        ok("hud arrow: another value refused, nothing changed", !s.set_hud("2") && !s.set_hud("") && !s.hud());
    }
    {
        std::ifstream f(path);
        std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        ok("hud arrow: saved alone, the card's not", all == "hud_turn_card = 0\n");
    }
    {
        TurnCardSetting s("top", path, "1");
        ok("hud arrow: after a restart still off; the card the configuration's top (nothing saved for it)",
           !s.hud() && s.mode() == TurnCardSetting::Top && TurnCardSetting("bottom", path).mode() == TurnCardSetting::Bottom);
        ok("hud arrow: the card still off over Android Auto's map without its own choice",
           s.set_android_auto(true) && s.mode() == TurnCardSetting::Off && !s.hud());
        ok("hud arrow: the app's card choice saved beside it", s.set("bottom") && s.mode() == TurnCardSetting::Bottom);
    }
    {
        TurnCardSetting s("off", path, "1");
        ok("hud arrow: after a restart both kept", !s.hud() && s.mode() == TurnCardSetting::Bottom);
        ok("hud arrow: the app's 1 again", s.set_hud("1") && s.hud());
    }
    ok("hud arrow: after a restart on, over the configuration's 0, the card's kept",
       TurnCardSetting("off", path, "0").hud() && TurnCardSetting("off", path, "0").mode() == TurnCardSetting::Bottom);
    std::ofstream(path) << "turn_card = top\n";
    ok("hud arrow: a state file of an older version (the card's only): the configuration's",
       !TurnCardSetting("off", path, "0").hud() && TurnCardSetting("off", path, "1").hud() &&
           TurnCardSetting("off", path, "1").mode() == TurnCardSetting::Top);
    std::ofstream(path) << "hud_turn_card = maybe\n";
    ok("hud arrow: a saved value that is neither: the configuration's", !TurnCardSetting("top", path, "0").hud() &&
                                                                         TurnCardSetting("top", path, "1").hud());
    unlink(path.c_str());
    hud_card();
    hud_cam_card();

    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
