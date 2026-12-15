#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DrStranger
# 2026-12-15, DrStranger: the snapshot's one JPEG (--num-frames=1, FAKE_SNAPSHOT_*), a last stderr line with no newline.
# A stand-in for /usr/bin/winston-grabber in screen_grab_test (test/screen_grab_test.cpp, Linux only).
# Its last argument is the FIFO it writes to, as the real one's (the snapshot's: its file).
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
#   FAKE_SNAPSHOT_MODE   with --num-frames=1 among its arguments (the snapshot, snapshot_test), what it does
#                        instead of FAKE_GRABBER_MODE (the copy's), after FAKE_SNAPSHOT_DELAY seconds (0 if unset)
#                        and two libdrm lines on stderr:
#     jpeg         FAKE_SNAPSHOT_DATA copied to its file, "fake: saved" on stderr, exit 0
#     none         exit 0, no file written
#     exit         "fake: cannot grab the screen" and "fake: giving up" on stderr, exit FAKE_SNAPSHOT_CODE (1 if
#                  unset), with half a picture written
#     long         a line of 300 characters on stderr, then as exit
#     nonl         "fake: cannot open the screen" on stderr without a newline, exit 1
#     silent       nothing until killed (a child of its own sleeping too, its pid in FAKE_SNAPSHOT_PIDFILE if set)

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

snapshot=
for a in "$@"; do [ "$a" = --num-frames=1 ] && snapshot=1; done

libdrm() {
    i=0
    while [ $i -lt "$1" ]; do
        echo "intel_bufmgr_gem.c:1234: Error in DRM_IOCTL_I915_GEM_EXECBUFFER2 (frame $i): it is fine, really, it is" >&2
        i=$((i + 1))
    done
}

if [ -n "$snapshot" ]; then
    [ -n "${FAKE_SNAPSHOT_DELAY:-}" ] && sleep "$FAKE_SNAPSHOT_DELAY"
    libdrm 2
    case "${FAKE_SNAPSHOT_MODE:-jpeg}" in
    jpeg)
        cat "$FAKE_SNAPSHOT_DATA" > "$fifo"
        echo "fake: saved" >&2
        exit 0
        ;;
    none)
        exit 0
        ;;
    exit|long)
        [ "$FAKE_SNAPSHOT_MODE" = long ] && printf 'fake: %s\n' "$(printf '%0294d' 0)" >&2
        echo "fake: cannot grab the screen" >&2
        echo "fake: giving up" >&2
        head -c 100 "$FAKE_SNAPSHOT_DATA" > "$fifo"
        exit "${FAKE_SNAPSHOT_CODE:-1}"
        ;;
    nonl)
        printf 'fake: cannot open the screen' >&2
        exit 1
        ;;
    silent)
        sleep 1000 &
        [ -n "${FAKE_SNAPSHOT_PIDFILE:-}" ] && echo $! > "$FAKE_SNAPSHOT_PIDFILE"
        wait
        ;;
    esac
    exit 9
fi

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
