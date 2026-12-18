// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the copy of the centre screen's keys
// (mirror_*) and their ranges (mirror_keys_error). 2026-12-15, DrStranger: hud_turn_card, the HUD's turn arrow.
// 2026-12-15, DrStranger: mirror_crop map by default. 2026-12-18, DrStranger: hud_extras_path, Cat Clusters'
// hud_extras.json (the speed camera under the HUD's arrow).
// 2026-12-18, DrStranger: hud_map_when and hud_route_state_file, the HUD map only while a navigation guides.
#include "keys.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

void define_keys(cld::Config *cfg)
{
    cfg->define("fifo_path", "/run/waze-on-cluster/alt.h264");
    cfg->define("carplay_group", "video");
    cfg->define("udp_port", "20557");
    cfg->define("avb_stream", "media_transport.avb_streaming.15");
    cfg->define("drm_device", "/dev/dri/renderD128");
    cfg->define("tex_size", "1088x480");
    cfg->define("src_crop", "");
    cfg->define("map_rect", "");
    cfg->define("dirty_threshold", "8");
    cfg->define("dirty_settle_ms", "1000");
    cfg->define("stall_ms", "6000");
    cfg->define("idle_ms", "60000");
    cfg->define("freeze_ms", "10000");
    cfg->define("freeze_min_fps", "3");
    cfg->define("blank_ms", "10000");
    cfg->define("alt_screen_port", "6031");
    cfg->define("alt_screen_uid", "13002");
    cfg->define("target_fps", "30");
    cfg->define("picture_fps", "0");
    cfg->define("pan_blocks", "1");
    cfg->define("tex_level_bits", "2");
    cfg->define("gpu_copy", "1");
    cfg->define("hosted_vpp_scale", "0");
    cfg->define("always_packed", "0");
    cfg->define("hide_bmw_guidance", "1");
    cfg->define("turn_card", "top");
    cfg->define("turn_card_state_file", "/var/opt/waze-on-cluster/state/turn-card.state.conf");
    /* The HUD's turn arrow over the HUD map (turn_card_setting.h); the
     * app's choice in turn_card_state_file replaces it. */
    cfg->define("hud_turn_card", "1");
    /* The file another app keeps fresh with what the HUD shows beside the
     * map, the speed camera under its arrow (hud_extras.h); "": none read. */
    cfg->define("hud_extras_path", "/dev/shm/cat-clusters/hud_extras.json");
    /* The HUD map whenever the HUD is on ("always") or only while a navigation
     * guides ("route", hud_route.h); the app's choice in hud_route_state_file
     * replaces it. */
    cfg->define("hud_map_when", "always");
    cfg->define("hud_route_state_file", "/var/opt/waze-on-cluster/state/hud-route.state.conf");
    /* The turn card's manoeuvres from the navigation's route box
     * (guidance_link.h); 0: the app's example only. */
    cfg->define("guidance", "1");
    /* The phone's own guidance from libwocpatch's hooks (guidance_hook.h);
     * "": none. */
    cfg->define("guidance_socket", "/run/waze-on-cluster/guidance.sock");
    cfg->define("state_file", "/var/opt/waze-on-cluster/state/waze-on-cluster.state.conf");
    cfg->define("map_state_file", "/var/opt/waze-on-cluster/map.state.conf");
    cfg->define("features_file", "/var/opt/waze-on-cluster/features.conf");
    cfg->define("cluster", "1");
    cfg->define("hud", "0");
    cfg->define("hud_fps", "10");
    cfg->define("hud_width_pct", "0");
    cfg->define("hud_offset_x", "0");
    cfg->define("hud_offset_y", "0");
    cfg->define("hud_keep_shown", "0");
    cfg->define("hud_scale_down", "1");
    cfg->define("hud_round_corners", "1");
    cfg->define("hud_black_background", "1");
    cfg->define("render_socket", "/dev/shm/cluster-render/render.sock");
    cfg->define("log_file", "/var/opt/waze-on-cluster/log/waze-on-cluster.log");
    cfg->define("log_file_kb", "512");
    /* The copy of the centre screen (mirror.h): "" for mirror_fifo, none of
     * it at all; off until the app chooses it (mirror_state_file). */
    cfg->define("mirror", "off");
    cfg->define("mirror_state_file", "/var/opt/waze-on-cluster/state/mirror.state.conf");
    cfg->define("mirror_fifo", "/run/waze-on-cluster/screen.h264");
    cfg->define("mirror_grabber", "/usr/bin/winston-grabber");
    cfg->define("mirror_wayland_dir", "/run/wayland");
    cfg->define("mirror_geometry", "1280x480");
    cfg->define("mirror_fps", "10");
    cfg->define("mirror_bitrate", "2M");
    cfg->define("mirror_crop", "map");
    cfg->define("mirror_screen_port", "6030");
    cfg->define("mirror_settle_ms", "1000");
    cfg->define("mirror_hold_ms", "10000");
    cfg->define("mirror_quiet_ms", "30000");
    cfg->define("mirror_first_bytes_ms", "5000");
    cfg->define("mirror_decode_ms", "3000");
    cfg->define("mirror_nice", "0");
    cfg->define("mirror_au_flush_ms", "50");
    cfg->define("mirror_pipe_kb", "1024");
    cfg->define("mirror_test_min", "15");
}

std::string mirror_keys_error(const cld::Config &cfg)
{
    char why[192];
    const struct { const char *key; long lo, hi; } ranges[] = {
        {"mirror_screen_port", 0, 65535},       {"mirror_settle_ms", 0, 60000},     {"mirror_hold_ms", 0, 600000},
        {"mirror_quiet_ms", 5000, 600000},      {"mirror_first_bytes_ms", 1000, 60000},
        {"mirror_decode_ms", 1000, 60000},      {"mirror_nice", 0, 19},             {"mirror_au_flush_ms", 0, 1000},
        {"mirror_pipe_kb", 0, 16384},           {"mirror_test_min", 1, 60}};
    for (const auto &r : ranges) {
        const std::string v = cfg.str(r.key);
        char *end = nullptr;
        const long n = std::strtol(v.c_str(), &end, 10);
        if (v.empty() || *end || n < r.lo || n > r.hi) {
            std::snprintf(why, sizeof why, "%s must be from %ld to %ld, not \"%.32s\"", r.key, r.lo, r.hi, v.c_str());
            return why;
        }
    }
    /* the grabber's --geometry: the stream's size, even, as the decoder takes it */
    unsigned w = 0, h = 0;
    char tail;
    const std::string geometry = cfg.str("mirror_geometry");
    if (std::sscanf(geometry.c_str(), "%ux%u%c", &w, &h, &tail) != 2 || w < 16 || h < 16 || w > 4096 || h > 4096 ||
        (w | h) & 1) {
        std::snprintf(why, sizeof why, "mirror_geometry must be WxH, even, from 16x16 to 4096x4096, not \"%.32s\"",
                      geometry.c_str());
        return why;
    }
    /* h264_msdk's cbr, in the grabber's pipeline: digits and K or M */
    const std::string rate = cfg.str("mirror_bitrate");
    const size_t digits = rate.find_first_not_of("0123456789");
    if (rate.empty() || digits == 0 || rate.size() > 8 ||
        (digits != std::string::npos && (digits + 1 != rate.size() || !std::strchr("KM", rate[digits])))) {
        std::snprintf(why, sizeof why, "mirror_bitrate must be a number with K or M after it (2M), not \"%.32s\"",
                      rate.c_str());
        return why;
    }
    for (const char *key : {"mirror_fifo", "mirror_grabber", "mirror_wayland_dir", "mirror_state_file"}) {
        const std::string v = cfg.str(key);
        if (v.empty() || v[0] != '/' || v.find_first_of(" ,()\n") != std::string::npos) {
            std::snprintf(why, sizeof why, "%s must be a path from /, without spaces, commas or brackets, not \"%.64s\"",
                          key, v.c_str());
            return why;
        }
    }
    if (cfg.str("mirror_fifo") == cfg.str("fifo_path"))
        return "mirror_fifo must not be fifo_path, the phone's";
    return std::string();
}
