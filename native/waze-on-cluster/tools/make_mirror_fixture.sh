#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DrStranger
# make_mirror_fixture.sh — writes test/data/mirror_1280x480.h264, the copy of
# the centre screen as the tests take it: an H.264 Annex-B stream of
# 1280x480 (the size the render asks winston-grabber for), 10 frames a
# second for 3 s, as h264_msdk(gop=10,gop_ref_dist=1) makes it: no B
# frames, a keyframe (IDR, its SPS and PPS before it) every 10 frames, an
# access unit delimiter at the start of each access unit. Coloured marks
# where CarPlay's screen has its parts, in the stream's 1280x480 (the
# centre screen's 1920x720 times 2/3):
#
#   red     x 0..85, the dock on the left (dock_left's crop starts at 86)
#   green   x 106..537, y 2..137, the manoeuvre card (1920x720: x 158..808,
#           y 4..206)
#   blue    x 1174..1279, the column of buttons on the right (dock_left's
#           crop ends at 86 + 1088 = 1174)
#   yellow  a 64x64 square moving to the right, so that every frame differs
#
# over a still pattern. About 29 KB.
#
#   sh tools/make_mirror_fixture.sh [<ffmpeg>]
#
# Made with ffmpeg 9.0.1 and its libx264 (x264 core 165 r3222 b35605a); one
# thread, so the same ffmpeg and x264 give the same bytes. Another x264 gives
# other bytes but the same frames, sizes and kinds of access unit, which is
# all the tests count on (test/nal_reader_test.cpp, test/video_producer_test.cpp).
set -eu

FFMPEG=${1:-ffmpeg}
cd "$(dirname "$0")/.."

GRAPH="color=c=0x6a7a5a:size=1280x480:rate=10:duration=3,format=yuv420p,\
geq=lum='110+40*sin(X/40)*cos(Y/31)':cb=120:cr=130[bg];\
color=c=yellow:size=64x64:rate=10:duration=3[car];\
[bg][car]overlay=x='600+150*t':y=300:eval=frame,\
drawbox=x=0:y=0:w=86:h=480:color=red:t=fill,\
drawbox=x=106:y=2:w=432:h=136:color=green:t=fill,\
drawbox=x=1174:y=0:w=106:h=480:color=blue:t=fill,\
format=yuv420p"

"$FFMPEG" -hide_banner -loglevel error -y -filter_complex "$GRAPH" \
    -c:v libx264 -threads 1 -profile:v high -crf 26 -bf 0 \
    -x264-params "keyint=10:min-keyint=10:scenecut=0:bframes=0:repeat-headers=1:aud=1" \
    -f h264 test/data/mirror_1280x480.h264

echo "test/data/mirror_1280x480.h264: $(wc -c < test/data/mirror_1280x480.h264) bytes"
