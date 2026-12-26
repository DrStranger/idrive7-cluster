/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
#include "video_filter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace crs {

/* l is the point in luma pixels, i the centre of the one at or before it and
 * t how far past that it is. Of the kernel's four weights each way, a is the
 * first and e the last, both 0 or below, and m the middle two together, read
 * at once at k, between them. Texel coordinates and chroma are
 * kAtlasFragmentShader's (yuv_atlas.cpp). */
const char *const kSmoothAtlasFragmentShader = R"(#version 100
precision highp float;
uniform sampler2D u_image;
uniform vec2 u_size;
uniform float u_opacity;
varying vec2 v_uv;
float luma(vec2 p, vec2 inv) { return texture2D(u_image, clamp(p, vec2(0.5), u_size - 0.5) * inv).r; }
void main() {
    vec2 l = v_uv * u_size;
    vec2 inv = 1.0 / vec2(u_size.x, u_size.y * 1.5);
    vec2 c = clamp(vec2(l.x * 0.5 + 0.25, l.y * 0.5), vec2(0.5), u_size * 0.5 - 0.5);
    float cx = c.x * inv.x;
    float cy = (u_size.y + c.y) * inv.y;
    vec2 i = floor(l - 0.5) + 0.5;
    vec2 t = l - i;
    vec2 a = t * (t * (1.5 - 0.75 * t) - 0.75);
    vec2 e = t * t * (0.75 * t - 0.75);
    vec2 m = 1.0 - a - e;
    vec2 k = i + (t * (0.75 + t * (1.5 - 1.25 * t))) / m;
    vec4 w = vec4(a.x * m.y, e.x * m.y, m.x * a.y, m.x * e.y);
    float o = m.x * m.y;
    float y = luma(k, inv) * o + luma(vec2(i.x - 1.0, k.y), inv) * w.x + luma(vec2(i.x + 2.0, k.y), inv) * w.y
            + luma(vec2(k.x, i.y - 1.0), inv) * w.z + luma(vec2(k.x, i.y + 2.0), inv) * w.w;
    y /= o + dot(w, vec4(1.0));
    float u = texture2D(u_image, vec2(cx, cy)).r - 128.0 / 255.0;
    float v = texture2D(u_image, vec2(0.5 + cx, cy)).r - 128.0 / 255.0;
    vec3 rgb = vec3(y + 1.402 * v, y - 0.344136 * u - 0.714136 * v, y + 1.772 * u);
    gl_FragColor = vec4(clamp(rgb, 0.0, 1.0), u_opacity);
})";

/* texel() is kBlockFragmentShader's pixel (block_pack.cpp). */
const char *const kSmoothBlockFragmentShader = R"(#version 100
precision highp float;
uniform sampler2D u_image;
uniform vec2 u_size;
uniform float u_opacity;
varying vec2 v_uv;
vec3 rgb565(float lo, float hi) {
    float r = floor(hi * 0.125);
    float g = floor(lo * 0.03125);
    return vec3(r * (1.0 / 31.0), ((hi - r * 8.0) * 8.0 + g) * (1.0 / 63.0), (lo - g * 32.0) * (1.0 / 31.0));
}
vec3 texel(vec2 p) {
    p = clamp(p, vec2(0.0), u_size - 1.0);
    vec2 blk = floor(p * 0.25);
    vec2 q = p - blk * 4.0;
    vec2 inv = vec2(2.0, 4.0) / u_size;
    float ty = (blk.y + 0.5) * inv.y;
    vec4 e = floor(texture2D(u_image, vec2((blk.x * 2.0 + 0.5) * inv.x, ty)) * 255.0 + 0.5);
    vec4 s = floor(texture2D(u_image, vec2((blk.x * 2.0 + 1.5) * inv.x, ty)) * 255.0 + 0.5);
    float row = q.y < 1.0 ? s.r : q.y < 2.0 ? s.g : q.y < 3.0 ? s.b : s.a;
    float cut = floor(row * (q.x < 1.0 ? 1.0 : q.x < 2.0 ? 0.25 : q.x < 3.0 ? 0.0625 : 0.015625));
    float sel = cut - floor(cut * 0.25) * 4.0;
    return mix(rgb565(e.r, e.g), rgb565(e.b, e.a), sel < 1.5 ? sel : (sel - 1.0) * (1.0 / 3.0));
}
void main() {
    vec2 l = v_uv * u_size - 0.5;
    vec2 i = floor(l);
    vec2 t = l - i;
    vec3 a = mix(texel(i), texel(i + vec2(1.0, 0.0)), t.x);
    vec3 b = mix(texel(i + vec2(0.0, 1.0)), texel(i + vec2(1.0, 1.0)), t.x);
    gl_FragColor = vec4(mix(a, b, t.y), u_opacity);
})";

namespace {

double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

/* The cardinal cubic kernel of tension 0.75 at a distance of x pixels. */
double cubic(double x)
{
    const double A = 0.75;
    x = std::fabs(x);
    return x < 1 ? (2 - A) * x * x * x - (3 - A) * x * x + 1
           : x < 2 ? A * (-x * x * x + 5 * x * x - 8 * x + 4)
                   : 0;
}

/* Plane px (w x h, rows stride apart) read bilinear at (x, y), a pixel's
 * centre at its number and a half, past its rim as at it; in 0..1. */
double bilinear(const uint8_t *px, long stride, long w, long h, double x, double y)
{
    const long i = (long)std::floor(x - 0.5), j = (long)std::floor(y - 0.5);
    double sum = 0;
    for (long r = j; r < j + 2; r++)
        for (long c = i; c < i + 2; c++)
            sum += (1 - std::fabs(x - 0.5 - c)) * (1 - std::fabs(y - 0.5 - r)) *
                   px[std::min(h - 1, std::max(0L, r)) * stride + std::min(w - 1, std::max(0L, c))];
    return sum / 255;
}

}  // namespace

void smooth_atlas_rgb(const uint8_t *atlas, uint32_t w, uint32_t h, double u, double v, double rgb[3])
{
    const long W = w, H = h;
    const double x = u * W, y = v * H;
    const long i = (long)std::floor(x - 0.5), j = (long)std::floor(y - 0.5);
    double sum = 0, all = 0;
    for (long r = j - 1; r <= j + 2; r++)
        for (long c = i - 1; c <= i + 2; c++) {
            if ((r == j - 1 || r == j + 2) && (c == i - 1 || c == i + 2))
                continue;
            const double by = cubic(x - 0.5 - c) * cubic(y - 0.5 - r);
            sum += by * atlas[std::min(H - 1, std::max(0L, r)) * W + std::min(W - 1, std::max(0L, c))] / 255;
            all += by;
        }
    const double luma = sum / all;
    /* chroma's sample k lies on luma pixel 2k across, between rows 2k and 2k + 1 */
    const uint8_t *cu = atlas + (size_t)W * H;
    const double cx = x / 2 + 0.25, cy = y / 2;
    const double b = bilinear(cu, W, W / 2, H / 2, cx, cy) - 128.0 / 255;
    const double r = bilinear(cu + W / 2, W, W / 2, H / 2, cx, cy) - 128.0 / 255;
    rgb[0] = 255 * clampd(luma + 1.402 * r, 0, 1);
    rgb[1] = 255 * clampd(luma - 0.344136 * b - 0.714136 * r, 0, 1);
    rgb[2] = 255 * clampd(luma + 1.772 * b, 0, 1);
}

void smooth_block_rgb(const uint8_t *packed, uint32_t w, uint32_t h, double u, double v, double rgb[3])
{
    const long W = w, H = h;
    const double x = u * W - 0.5, y = v * H - 0.5;
    const long i = (long)std::floor(x), j = (long)std::floor(y);
    rgb[0] = rgb[1] = rgb[2] = 0;
    for (long r = j; r < j + 2; r++)
        for (long c = i; c < i + 2; c++) {
            const long px = std::min(W - 1, std::max(0L, c)), py = std::min(H - 1, std::max(0L, r));
            const uint8_t *b = packed + ((py / 4) * (W / 4) + px / 4) * 8;
            const int s = (b[4 + py % 4] >> (2 * (px % 4))) & 3;
            const double second = s == 0 ? 0 : s == 1 ? 1 : (s - 1) / 3.0;
            const double by = 255 * (1 - std::fabs(x - c)) * (1 - std::fabs(y - r));
            for (int k = 0; k < 2; k++) {
                const unsigned q = b[2 * k] | b[2 * k + 1] << 8;
                const double part = by * (k ? second : 1 - second);
                rgb[0] += part * (q >> 11) / 31;
                rgb[1] += part * ((q >> 5) & 63) / 63;
                rgb[2] += part * (q & 31) / 31;
            }
        }
}

}  // namespace crs
