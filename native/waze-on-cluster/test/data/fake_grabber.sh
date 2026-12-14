#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DrStranger
# A stand-in for /usr/bin/winston-grabber in screen_grab_test (test/screen_grab_test.cpp, Linux only).
# Its last argument is the FIFO it writes to, as the real one's.
#
#   FAKE_GRABBER_RECORD  a file it writes first: each argument ("ARG <arg>"), its environment ("ENV <k=v>"),
#                        its signal mask and ignored signals (SigBlk, SigIgn), then END
#   FAKE_GRABBER_MODE    what it does then:
#     silent       nothing (no bytes) until killed
#     exit         one line on stderr, then exits with FAKE_GRABBER_CODE (3 if unset)
#     once         some bytes to the FIFO, then nothing
#     stream       some bytes to the FIFO every 0.1 s
#     nosps        slices without an SPS every 0.1 s (no decoder can start on them)
#     stderr       a flood of libdrm lines (a pipe's worth and more), other lines among them (the last one 300
#                  characters), then some bytes to the FIFO
#     ignore_term  SIGTERM ignored, some bytes to the FIFO, then nothing
#   FAKE_GRABBER_DATA    an H.264 file written as "some bytes" (a few bytes of an SPS and an IDR if unset)

fifo=
for a in "$@"; do fifo=$a; done

if [ -n "$FAKE_GRABBER_RECORD" ]; then
    {
        for a in "$@"; do printf 'ARG %s\n' "$a"; done
        env | sed 's/^/ENV /'
        grep -E '^Sig(Blk|Ign):' /proc/$$/status
        echo END
    } > "$FAKE_GRABBER_RECORD.tmp"
    mv "$FAKE_GRABBER_RECORD.tmp" "$FAKE_GRABBER_RECORD"
fi

some_bytes() {
    if [ -n "$FAKE_GRABBER_DATA" ]; then
        cat "$FAKE_GRABBER_DATA"
    else
        printf '\000\000\000\001\147\102\300\036\000\000\000\001\150\316\074\200\000\000\000\001\145\210\204\000'
    fi
}

slices() {
    printf '\000\000\000\001\101\232\000\020\000\000\000\001\101\232\000\040'
}

libdrm() {
    i=0
    while [ $i -lt "$1" ]; do
        echo "intel_bufmgr_gem.c:1234: Error in DRM_IOCTL_I915_GEM_EXECBUFFER2 (frame $i): it is fine, really, it is" >&2
        i=$((i + 1))
    done
}

case "$FAKE_GRABBER_MODE" in
exit)
    echo "fake: cannot open the screen" >&2
    exit "${FAKE_GRABBER_CODE:-3}"
    ;;
once)
    exec 3>"$fifo"
    some_bytes >&3
    ;;
stream)
    exec 3>"$fifo"
    while :; do
        some_bytes >&3
        sleep 0.1
    done
    ;;
nosps)
    exec 3>"$fifo"
    while :; do
        slices >&3
        sleep 0.1
    done
    ;;
stderr)
    echo "fake: first" >&2
    libdrm 1000
    printf 'fake: %s\n' "$(printf '%0294d' 0)" >&2
    libdrm 1000
    exec 3>"$fifo"
    some_bytes >&3
    ;;
ignore_term)
    trap '' TERM
    exec 3>"$fifo"
    some_bytes >&3
    ;;
esac

while :; do
    sleep 1
done
