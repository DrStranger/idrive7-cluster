/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 DrStranger */
/* A hosted video enlarged smoothly (PROTOCOL.md "contour_filter"): two
 * fragment shaders in place of the kit's (yuv_atlas.h, block_pack.h), over
 * the same buffers with the same uniforms. A map of 1088x480 on a panel of
 * 1920x720 is drawn over half as large again, and the kit's shaders are made
 * for its own size: the atlas's luma is only as sharp as bilinear leaves it,
 * and a packed picture shows its nearest pixel, so some are two wide and some
 * one, and a line changes its width as it moves.
 *
 * Both reach a pixel further than the kit's (kSmoothReach; occlusion.h). They
 * are drawn with a contour only, through contour_shader() (contour.h), which
 * their last line is written for. */
#ifndef CRS_VIDEO_FILTER_H
#define CRS_VIDEO_FILTER_H

#include <stdint.h>

namespace crs {

/* The atlas (sampled bilinear), its luma through a bicubic kernel (cardinal,
 * tension 0.75: sharper than Catmull-Rom's 0.5) over the 4x4 pixels about
 * the point but the four corners, which count for little: five bilinear reads,
 * the weights of what is read making 1. Its chroma as the kit's shader. */
extern const char *const kSmoothAtlasFragmentShader;
/* The packed blocks (sampled nearest): the four pixels about the point
 * unpacked, two reads each, and blended as GL's bilinear filter does. */
extern const char *const kSmoothBlockFragmentShader;

/* How far from a point the pixels lie that it is made of, in the picture's
 * own: 2 at most, and 1 for the kit's. */
const int kKitReach = 1, kSmoothReach = 2;

/* The colour they draw where the quad's v_uv is (u, v), 0 to 255, for the
 * tests: worked out from the pixels, not as the shaders do. */
void smooth_atlas_rgb(const uint8_t *atlas, uint32_t w, uint32_t h, double u, double v, double rgb[3]);
void smooth_block_rgb(const uint8_t *packed, uint32_t w, uint32_t h, double u, double v, double rgb[3]);

}  // namespace crs

#endif
