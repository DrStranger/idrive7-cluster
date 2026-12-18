// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: --hud, the HUD's turn arrows
// (render_hud_card), at scale 1 (the F Series HUD's) or another (--hud=1.333: the 800x480 HUD's). 2026-12-18,
// DrStranger: --cam, the tall HUD cards with a speed camera under the arrow (or alone), --cam=S at scale S.
/* Writes every kind of turn card, over a map-coloured ground, as one PAM
 * picture (RGB_ALPHA), to look at the drawing; "compact" the compact cards
 * (below the arrow), "eta" each with an arrival time and a time left, under
 * an hour on some and over on others; "scripts" the road names in the
 * scripts the road font's packs draw (fonts/ in this tree), before and after
 * a cut; "--hud" the HUD's turn arrows instead (render_hud_card, its plate
 * black as the HUD shows it), "--hud=S" at scale S; "--cam" the tall HUD
 * cards with a speed camera (the arrow over a point in each tone, the
 * camera alone, an average-speed section ahead and inside, a zone ahead,
 * inside and as a circle, mobile cameras, no limit: a traffic light, a
 * camera, a stretch of road), "--cam=S" at scale S:
 *
 *   make build/host/turn_card_preview && build/host/turn_card_preview [compact] [eta] [scripts] [--hud[=S]] > cards.pam
 *   build/host/turn_card_preview --cam[=S] > cams.pam
 */
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "card_pack.h"
#include "turn_card.h"

using namespace woc;

int main(int argc, char **argv)
{
    bool compact = false, eta = false, scripts = false, hud = false, cam = false;
    float scale = 1;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        compact = compact || a == "compact";
        eta = eta || a == "eta";
        scripts = scripts || a == "scripts";
        if (a == "--hud" || a.compare(0, 6, "--hud=") == 0 || a == "--cam" || a.compare(0, 6, "--cam=") == 0) {
            hud = true;
            cam = cam || a.compare(0, 5, "--cam") == 0;
            if (a.size() > 6)
                scale = std::strtof(a.c_str() + 6, nullptr);
            if (!(scale > 0.25f && scale < 8))
                scale = 1;
        }
    }
    card_pack_dir(WOC_FONTS);
    unsigned cw = kTurnCardW, ch = compact ? kTurnCardCompactH : kTurnCardH;
    if (cam)
        hud_card_size_tall(scale, &cw, &ch);
    else if (hud)
        hud_card_size(scale, &cw, &ch);
    /* the tall HUD cards: a manoeuvre (kind None: none) over a camera */
    struct CamCase {
        Maneuver::Kind kind;
        const char *dist;
        HudCam::Kind cam;
        const char *type;
        unsigned lim, m, avg, over;
        char tone;
    } cam_cases[] = {
        {Maneuver::Right, "200 m", HudCam::Point, "fixed", 60, 350, 0, 0, 'n'},
        {Maneuver::Right, "200 m", HudCam::Point, "fixed", 60, 350, 0, 4, 'a'},
        {Maneuver::Left, "1,5 km", HudCam::Point, "fixed", 130, 1200, 0, 22, 'r'},
        {Maneuver::None, "", HudCam::Point, "red_light", 50, 150, 0, 0, 'n'},
        {Maneuver::Straight, "2 km", HudCam::AvgAhead, "average_section", 90, 600, 0, 0, 'n'},
        {Maneuver::None, "", HudCam::Avg, "average_section", 90, 4200, 97, 0, 'a'},
        {Maneuver::None, "", HudCam::Avg, "average_section", 80, 0, 123, 0, 'r'},
        {Maneuver::None, "", HudCam::ZoneAhead, "zone", 50, 300, 0, 0, 'n'},
        {Maneuver::KeepRight, "800 m", HudCam::Zone, "zone", 70, 1200, 0, 12, 'a'},
        {Maneuver::None, "", HudCam::Zone, "zone", 0, 0, 0, 0, 'n'},
        {Maneuver::None, "", HudCam::Zone, "mobile_zone", 0, 0, 0, 0, 'n'},
        {Maneuver::None, "", HudCam::Zone, "mobile_zone", 100, 0, 0, 8, 'r'},
        {Maneuver::None, "", HudCam::Point, "red_light", 0, 90, 0, 0, 'n'},
        {Maneuver::Roundabout, "100 m", HudCam::Point, "fixed", 0, 12345, 0, 0, 'n'},
    };
    if (cam) {
        const int n = sizeof cam_cases / sizeof cam_cases[0], cols = 4, pad = 12;
        const int rows = (n + cols - 1) / cols;
        const int W = cols * (int)cw + (cols + 1) * pad, H = rows * (int)ch + (rows + 1) * pad;
        std::vector<uint8_t> img((size_t)W * H * 4);
        for (int i = 0; i < W * H; i++) {
            img[i * 4] = 92, img[i * 4 + 1] = 110, img[i * 4 + 2] = 96, img[i * 4 + 3] = 255;
        }
        for (int k = 0; k < n; k++) {
            const CamCase &cc = cam_cases[k];
            Maneuver m;
            m.kind = cc.kind;
            m.exit_deg = 90;
            m.distance = cc.dist;
            HudCam c;
            c.kind = cc.cam;
            c.type = cc.type;
            c.lim = cc.lim;
            c.m = cc.m;
            c.avg = cc.avg;
            c.over = cc.over;
            c.tone = cc.tone;
            std::vector<uint8_t> card;
            render_hud_card(m, c, &card, scale);
            const int ox = pad + (k % cols) * ((int)cw + pad), oy = pad + (k / cols) * ((int)ch + pad);
            for (unsigned y = 0; y < ch; y++)
                for (unsigned x = 0; x < cw; x++) {
                    const uint8_t *s = &card[(y * cw + x) * 4];
                    uint8_t *d = &img[((size_t)(oy + y) * W + ox + x) * 4];
                    const float a = s[3] / 255.0f;
                    for (int ci = 0; ci < 3; ci++)
                        d[ci] = (uint8_t)(s[ci] * a + d[ci] * (1 - a) + 0.5f);
                }
        }
        std::printf("P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", W, H);
        std::fwrite(img.data(), 1, img.size(), stdout);
        return 0;
    }
    struct Case {
        Maneuver::Kind kind;
        int exit;
        const char *dist, *road;
    } cases[] = {
        {Maneuver::Straight, 0, "1,2 km", "Avenida Exemplo"},
        {Maneuver::SlightLeft, 0, "300 m", "Rua das Ac\xC3\xA1" "cias"},
        {Maneuver::Left, 0, "200 m", "Rua Jo\xC3\xA3o das Flores, \xC3\x81rvore, S\xC3\xA3o Jos\xC3\xA9"},
        {Maneuver::SharpLeft, 0, "90 m", "Travessa Curta"},
        {Maneuver::SlightRight, 0, "450 m", "Estrada Velha"},
        {Maneuver::Right, 0, "20 m", "R. Exemplo"},
        {Maneuver::SharpRight, 0, "60 m", "Rua Diagonal"},
        {Maneuver::UTurn, 0, "150 m", "Retorno"},
        {Maneuver::UTurnRight, 0, "150 m", "U-turn"},
        {Maneuver::KeepLeft, 0, "800 m", "Marginal Esquerda"},
        {Maneuver::KeepRight, 0, "800 m", "Marginal Direita"},
        {Maneuver::ExitLeft, 0, "2 km", "Sa\xC3\xAD" "da 12"},
        {Maneuver::ExitRight, 0, "1,5 km", "Sa\xC3\xAD\x64\x61 7 - Centro"},
        {Maneuver::Roundabout, 90, "100 m", "1\xC2\xAA sa\xC3\xAD\x64\x61"},
        {Maneuver::Roundabout, 0, "100 m", "2\xC2\xAA sa\xC3\xAD\x64\x61"},
        {Maneuver::Roundabout, -90, "100 m", "3\xC2\xAA sa\xC3\xAD\x64\x61"},
        {Maneuver::Roundabout, 180, "100 m", "Retorno na rotat\xC3\xB3ria"},
        {Maneuver::Roundabout, 45, "100 m", "Rotat\xC3\xB3ria"},
        {Maneuver::Arrive, 0, "0 m", "Casa de Teste"},
        {Maneuver::ArriveLeft, 0, "50 m", "Destino \xC3\xA0 esquerda"},
        {Maneuver::ArriveRight, 0, "50 m", "Destino \xC3\xA0 direita"},
        {Maneuver::Other, 0, "70 m", "Balsa"},
        {Maneuver::Right, 0, "200 m", ""},
        {Maneuver::Left, 0, "1.234,5 km", "\xD0\x9B\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xBD\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9 \xD0\xBF\xD1\x80\xD0\xBE\xD1\x81\xD0\xBF\xD0\xB5\xD0\xBA\xD1\x82 / Very long road name that will not fit"},
    };
    /* each script's road names, a short one and one that is cut */
    const Case script_cases[] = {
        {Maneuver::Right, 0, "300 m", u8"테헤란로"},
        {Maneuver::KeepLeft, 0, "1,2 km", u8"올림픽대로 잠실 IC 방면 강남대로 123길"},
        {Maneuver::Left, 0, "150 m", u8"東名高速道路"},
        {Maneuver::ExitLeft, 0, "2 km", u8"首都高速都心環状線 霞が関出口 さくら通り方面"},
        {Maneuver::Right, 0, "400 m", u8"长安街"},
        {Maneuver::SlightRight, 0, "800 m", u8"北京市朝阳区建国门外大街 京通快速路方向"},
        {Maneuver::Left, 0, "200 m", u8"忠孝東路四段"},
        {Maneuver::KeepRight, 0, "1 km", u8"中山高速公路 臺北市 中正區 重慶南路一段"},
        {Maneuver::Right, 0, "100 m", u8"שדרות רוטשילד 12"},
        {Maneuver::Left, 0, "3 km", u8"כביש 6 (חוצה ישראל) לכיוון חיפה 4/2"},
        {Maneuver::Right, 0, "250 m", u8"شارع الملك فهد"},
        {Maneuver::ExitRight, 0, "1,5 km", u8"طريق الشيخ زايد مخرج 41 إلى دبي مارينا"},
        {Maneuver::Left, 0, "300 m", u8"خیابان ولیعصر"},
        {Maneuver::Right, 0, "500 m", u8"ถนนสุขุมวิท"},
        {Maneuver::KeepLeft, 0, "2 km", u8"ทางพิเศษศรีรัช ที่น้ำ ป้าย ฝั่งธนบุรี"},
        {Maneuver::Right, 0, "150 m", u8"რუსთაველის გამზირი"},
        {Maneuver::Left, 0, "200 m", u8"Մաշտոցի պողոտա"},
        {Maneuver::Straight, 0, "1 km", u8"E30 Москва – Варшава / Αθήνα"},
    };
    const Case *list = scripts ? script_cases : cases;
    const int n = scripts ? sizeof script_cases / sizeof script_cases[0] : sizeof cases / sizeof cases[0], cols = 2,
              pad = 12;
    const int rows = (n + cols - 1) / cols;
    const int W = cols * (int)cw + (cols + 1) * pad, H = rows * (int)ch + (rows + 1) * pad;
    std::vector<uint8_t> img((size_t)W * H * 4);
    for (int i = 0; i < W * H; i++) {
        img[i * 4] = 92, img[i * 4 + 1] = 110, img[i * 4 + 2] = 96, img[i * 4 + 3] = 255;
    }
    for (int k = 0; k < n; k++) {
        Maneuver m;
        m.kind = list[k].kind;
        m.exit_deg = list[k].exit;
        m.distance = list[k].dist;
        m.road = list[k].road;
        if (eta) {
            char at[8];
            std::snprintf(at, sizeof at, "%02d:%02d", (8 + k) % 24, (k * 7) % 60);
            m.arrival = at;
            /* every third without a time left, as when travelTime does not read */
            const int left = (k % 3 == 2) ? 0 : (k % 2 ? 5 + k * 2 : 60 + k * 9);
            char ls[16] = "";
            if (left && left < 60)
                std::snprintf(ls, sizeof ls, "%d min", left);
            else if (left)
                std::snprintf(ls, sizeof ls, "%d h %02d", left / 60, left % 60);
            m.remaining = ls;
        }
        std::vector<uint8_t> card;
        if (hud)
            render_hud_card(m, &card, scale);
        else
            render_turn_card(m, &card, compact);
        const int ox = pad + (k % cols) * ((int)cw + pad), oy = pad + (k / cols) * ((int)ch + pad);
        for (unsigned y = 0; y < ch; y++)
            for (unsigned x = 0; x < cw; x++) {
                const uint8_t *s = &card[(y * cw + x) * 4];
                uint8_t *d = &img[((size_t)(oy + y) * W + ox + x) * 4];
                const float a = s[3] / 255.0f;
                for (int c = 0; c < 3; c++)
                    d[c] = (uint8_t)(s[c] * a + d[c] * (1 - a) + 0.5f);
            }
    }
    std::printf("P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", W, H);
    std::fwrite(img.data(), 1, img.size(), stdout);
    return 0;
}
