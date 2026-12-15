// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
/* Whether a file the grabber wrote is a whole JPEG (snapshot.h), and its
 * size, without decoding it: SOI first; the markers before the first SOS
 * walked by their lengths (fill bytes 0xFF before a marker skipped, RSTn
 * and TEM without one), among them a frame header SOF0, SOF1 or SOF2
 * (baseline, extended, progressive: what an encoder of the head unit
 * writes) with a height and a width above 0, before the SOS; and EOI as the
 * last two bytes (zero bytes after it, an encoder's padding, ignored: the
 * JPEG's length ends with its EOI). The entropy-coded data after the SOS is
 * not looked into. */
#ifndef WOC_JPEG_CHECK_H
#define WOC_JPEG_CHECK_H

#include <stddef.h>
#include <stdint.h>

namespace woc {

namespace jpeg_detail {

inline bool walk(const uint8_t *p, size_t n, uint32_t *w, uint32_t *h, const char **why, size_t *length)
{
    if (n < 4 || p[0] != 0xff || p[1] != 0xd8) {
        *why = n < 4 ? "too short" : "no SOI at the start";
        return false;
    }
    bool frame = false;
    size_t i = 2;
    for (;;) {
        if (i >= n) {
            *why = "cut short before the image data";
            return false;
        }
        if (p[i] != 0xff) {
            *why = "no marker where one is due";
            return false;
        }
        while (i < n && p[i] == 0xff)   /* fill bytes */
            i++;
        if (i >= n) {
            *why = "cut short before the image data";
            return false;
        }
        const uint8_t m = p[i++];
        if (m == 0x01 || (m >= 0xd0 && m <= 0xd7))   /* TEM, RSTn: no length */
            continue;
        if (m == 0xd8 || m == 0xd9 || m == 0x00) {
            *why = m == 0xd9 ? "EOI before any image data" : m == 0xd8 ? "a second SOI" : "no marker where one is due";
            return false;
        }
        if (i + 2 > n) {
            *why = "cut short before the image data";
            return false;
        }
        const size_t len = (size_t)p[i] << 8 | p[i + 1];
        if (len < 2 || i + len > n) {
            *why = len < 2 ? "a segment of a bad length" : "cut short before the image data";
            return false;
        }
        if (m == 0xc0 || m == 0xc1 || m == 0xc2) {
            if (len < 8) {
                *why = "a frame header of a bad length";
                return false;
            }
            *h = (uint32_t)p[i + 3] << 8 | p[i + 4];
            *w = (uint32_t)p[i + 5] << 8 | p[i + 6];
            if (!*w || !*h) {
                *why = "a frame header without its size";
                return false;
            }
            frame = true;
        } else if ((m >= 0xc3 && m <= 0xcf) && m != 0xc4 && m != 0xc8 && m != 0xcc) {
            *why = "a frame type other than SOF0, SOF1 or SOF2";
            return false;
        } else if (m == 0xda) {   /* SOS: the image data follows */
            if (!frame) {
                *why = "image data before a frame header";
                return false;
            }
            i += len;
            break;
        }
        i += len;
    }
    size_t end = n;
    while (end > i && p[end - 1] == 0x00)
        end--;
    if (end < i + 2 || p[end - 2] != 0xff || p[end - 1] != 0xd9) {
        *why = "no EOI at the end";
        return false;
    }
    *why = "";
    *length = end;
    return true;
}

}  // namespace jpeg_detail

/* True for a whole JPEG, its size in *w and *h and, given, in *length its
 * bytes up to and with its EOI (n less an encoder's zero padding); false
 * with why (a few words of English), *w, *h and *length 0, otherwise. */
inline bool jpeg_check(const uint8_t *p, size_t n, uint32_t *w, uint32_t *h, const char **why, size_t *length = nullptr)
{
    size_t len = 0;
    *w = *h = 0;
    if (jpeg_detail::walk(p, n, w, h, why, &len)) {
        if (length)
            *length = len;
        return true;
    }
    *w = *h = 0;
    if (length)
        *length = 0;
    return false;
}

}  // namespace woc

#endif
