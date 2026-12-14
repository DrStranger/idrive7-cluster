// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: the idle flush (idle_ms), the pipe's size
// (pipe_bytes, F_SETPIPE_SZ), the log lines' name, and a reader thread that cannot start is a failed start.
/* H264Source: reads an H.264 Annex-B elementary stream from a FIFO and hands
 * the bytes to a sink on a reader thread, so the render loop never blocks on
 * the pipe. The CarPlay 2nd stream is written to this FIFO by the redirected
 * Cinemo sink (patch/carplay_patch.js --capture), or by the main-screen hook;
 * the copy of the centre screen by winston-grabber, which the render starts.
 *
 * The FIFO decouples carplay (writer) from this tool (reader). A reader exists
 * between start() and stop(), which the render holds for its service lifetime:
 * it holds the FIFO open O_RDWR and keeps draining, so carplay neither blocks
 * on a full pipe nor sees a readerless pipe. With the service stopped the FIFO
 * has no reader, so a carplay still streaming to it gets EPIPE/SIGPIPE on a
 * write or blocks opening it; reverting the sink patch restores the original
 * AVB path (README, PATCH.md).
 *
 * Idle flush (idle_ms). In a byte stream an access unit ends only when the
 * next one starts (nal_reader.h), a frame late, and a writer that pauses
 * keeps its last frame back. With idle_ms, once a read found the pipe
 * emptied (a read shorter than the buffer) and nothing more came for
 * idle_ms, the sink is told once that the bytes so far end an access unit;
 * the next bytes are another. A writer that pauses inside an access unit
 * that long gets it cut: the decoder flags its picture corrupted. 0: off.
 *
 * Pipe size (pipe_bytes). The FIFO's pipe holds 64 KiB unless asked for more
 * (F_SETPIPE_SZ, up to /proc/sys/fs/pipe-max-size, 1 MiB by default, without
 * privileges): a writer with a larger access unit waits for the reader in
 * the middle of it. The size asked for is taken on the held descriptor, for
 * as long as it is held; pipe_bytes() says what the pipe got. */
#ifndef WOC_H264_SOURCE_H
#define WOC_H264_SOURCE_H

#include <stdint.h>
#include <atomic>
#include <functional>
#include <string>
#include <thread>

namespace woc {

class H264Source {
public:
    /* sink is called with each chunk read (end_of_au false), on the reader
     * thread; with idle_ms, also with (nullptr, 0, true) at an idle flush. */
    using Sink = std::function<void(const uint8_t *, size_t, bool end_of_au)>;

    H264Source();
    ~H264Source();

    /* Create the FIFO at path if absent (mode 0620, group-writable so the
     * carplay uid can write it), then open it for reading and start the
     * reader thread. The sink runs until stop(). idle_ms: the idle flush (0:
     * none); pipe_bytes: the pipe's size to ask for (0: as it is); name:
     * the start of the log lines ("h264"). False with *err when the FIFO
     * cannot be made or opened, or the reader thread cannot start. */
    bool start(const std::string &path, const std::string &group, const Sink &sink, std::string *err, int idle_ms = 0,
               int pipe_bytes = 0, const std::string &name = "h264");
    void stop();

    /* Bytes read since start, for the status line. */
    uint64_t bytes() const { return bytes_.load(); }
    /* True once the writer (carplay) has opened and sent something. */
    bool receiving() const { return bytes_.load() > 0; }
    /* With start's pipe_bytes: the pipe's size since start (what
     * F_SETPIPE_SZ gave, else what it kept), 0 when unknown; and why it is
     * not the size asked for, empty when it is. 0 and empty without. */
    int pipe_bytes() const { return pipe_bytes_; }
    const std::string &pipe_error() const { return pipe_error_; }

private:
    void loop();
    /* F_SETPIPE_SZ on the held descriptor: pipe_bytes_, pipe_error_. */
    void set_pipe_size(int bytes);

    std::string path_;
    std::string name_ = "h264";
    Sink sink_;
    int idle_ms_ = 0;
    int pipe_bytes_ = 0;
    std::string pipe_error_;
    int fd_ = -1;
    int wake_[2] = {-1, -1};   /* stop signal to the reader thread */
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<uint64_t> bytes_{0};
};

}  // namespace woc

#endif
