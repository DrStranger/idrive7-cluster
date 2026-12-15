// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
// 2026-12-15, DrStranger: taken during the copy of the centre screen (the copy's grabber held while it is due and
// taken), the copy's crop in its words.
#include "snapshot.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>

#include "control.h"
#include "jpeg_check.h"
#include "log.h"

namespace woc {

const size_t Snapshot::kDetailMax;
const size_t Snapshot::kReadMax;
const int64_t Snapshot::kGoneMs;
const int64_t Snapshot::kHoldMs;

namespace {

/* text cut to at most n bytes, not inside a UTF-8 character */
std::string cut(const std::string &text, size_t n)
{
    if (text.size() <= n)
        return text;
    size_t end = n;
    while (end > 0 && ((unsigned char)text[end] & 0xc0) == 0x80)
        end--;
    return text.substr(0, end);
}

/* whole seconds, rounded up: what is left of a wait */
long long seconds_left(int64_t ms)
{
    return ms <= 0 ? 0 : (long long)((ms + 999) / 1000);
}

std::string size_text(size_t bytes)
{
    char b[32];
    if (bytes < 1024)
        std::snprintf(b, sizeof b, "%zu B", bytes);
    else
        std::snprintf(b, sizeof b, "%zu KB", (bytes + 512) / 1024);
    return b;
}

/* the time of day by the render's clock, 18:42:05 */
std::string time_of_day()
{
    const time_t t = time(nullptr);
    struct tm tm;
    char b[16] = "?";
    if (localtime_r(&t, &tm))
        strftime(b, sizeof b, "%H:%M:%S", &tm);
    return b;
}

/* "too big for Save logs (2359 KB, at most 2048 KB)" */
std::string too_big(size_t bytes, size_t max)
{
    return "too big for Save logs (" + size_text(bytes) + ", at most " + size_text(max) + ")";
}

/* The whole of a plain file (never a link), at most max bytes (else too
 * big: what Save logs takes, logs_max, said); why not in *why. */
bool read_plain(const std::string &path, size_t max, size_t logs_max, std::vector<uint8_t> *out, std::string *why)
{
    const int fd = open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        *why = errno == ENOENT ? "no picture written" : std::string("not a JPEG (") + std::strerror(errno) + ")";
        return false;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        *why = "not a JPEG (not a plain file)";
        return false;
    }
    if ((size_t)st.st_size > max) {
        close(fd);
        *why = too_big((size_t)st.st_size, logs_max);
        return false;
    }
    out->resize((size_t)st.st_size);
    size_t got = 0;
    while (got < out->size()) {
        const ssize_t n = read(fd, out->data() + got, out->size() - got);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        got += (size_t)n;
    }
    close(fd);
    out->resize(got);
    if (got == 0) {
        *why = "not a JPEG (empty)";
        return false;
    }
    return true;
}

}  // namespace

Snapshot::Snapshot(const SnapshotConfig &cfg) : cfg_(cfg) {}

Snapshot::~Snapshot()
{
    for (pid_t *p : {&pid_, &lost_pid_}) {
        if (*p <= 0)
            continue;
        signal_grabber_group(*p, SIGKILL);
        const int64_t until = cld::now_ms() + 500;
        int status = 0;
        bool gone = false;
        while (!(gone = waitpid(*p, &status, WNOHANG) != 0) && cld::now_ms() < until)
            poll(nullptr, 0, 10);
        log_info("snapshot: grabber pid %d %s on stopping", (int)*p, gone ? "gone" : "not gone");
        *p = -1;
    }
    err_.close();
    if (!cfg_.dir.empty())
        unlink(tmp_file().c_str());
}

const char *Snapshot::state_name(State s)
{
    switch (s) {
    case State::None: return "none";
    case State::Waiting: return "waiting";
    case State::Taking: return "taking";
    case State::Ok: return "ok";
    case State::Failed: return "failed";
    case State::Busy: return "busy";
    }
    return "none";
}

std::vector<std::string> Snapshot::args() const
{
    return {"--screen=center", "--num-frames=1", "--pipeline=jpeg_msdk(num_frames=1),file", tmp_file()};
}

void Snapshot::end(State s, const std::string &detail)
{
    state_ = s;
    detail_ = cut(detail, kDetailMax);
    wait_from_ms_ = -1;
    holding_ = false;
    if (s == State::Ok) {
        taken_++;
        last_good_ = detail_;
        log_info("snapshot: %s: %s", detail_.c_str(), file().c_str());
    } else if (s == State::Failed) {
        failures_++;
        log_warn("snapshot: failed: %s", detail_.c_str());
    } else if (s == State::Busy) {
        refused_++;
        log_warn("snapshot: refused: %s", detail_.c_str());
    }
}

bool Snapshot::request(int64_t now_ms)
{
    asked_++;
    if (state_ == State::Taking) {
        refused_++;
        log_warn("snapshot: asked while one is being taken (grabber pid %d): refused", (int)pid_);
        return false;
    }
    if (holding_) {
        refused_++;
        log_warn("snapshot: asked while one is about to be taken (the centre-screen copy's grabber stops for it): "
                 "refused");
        return false;
    }
    if (lost_pid_ > 0) {
        end(State::Busy, "an earlier snapshot's grabber (pid " + std::to_string((long)lost_pid_) + ") has not gone");
        return false;
    }
    if (cfg_.dir.empty()) {
        end(State::Failed, "no folder for screen.jpg (fifo_path has none)");
        return true;
    }
    const bool again = state_ == State::Waiting;
    state_ = State::Waiting;
    detail_.clear();
    wait_from_ms_ = now_ms;
    blind_ = !screen_read_;
    if (blind_)
        log_info("snapshot: asked%s: taken in %lld s (CarPlay's main-screen connection is not read here)",
                 again ? " again: the wait starts again" : "", (long long)(cfg_.blind_ms / 1000));
    else
        log_info("snapshot: asked%s: taken once CarPlay's main-screen connection has been up for %lld s, at most %lld s",
                 again ? " again: the wait starts again" : "", (long long)(cfg_.connected_ms / 1000),
                 (long long)(cfg_.wait_ms / 1000));
    return true;
}

void Snapshot::reap_lost()
{
    if (lost_pid_ <= 0)
        return;
    int status = 0;
    const pid_t r = waitpid(lost_pid_, &status, WNOHANG);   /* its own pid only, never -1 */
    if (r == lost_pid_ || (r < 0 && errno == ECHILD)) {
        log_info("snapshot: the grabber pid %d given up on is gone at last", (int)lost_pid_);
        lost_pid_ = -1;
    }
}

void Snapshot::tick(int64_t now_ms, const SnapshotScreen &screen, bool copy_grabber)
{
    screen_read_ = screen.read;
    screen_carplay_ = screen.read && screen.carplay;
    copy_ = screen.copy;
    reap_lost();
    if (pid_ > 0) {
        err_.drain();
        int status = 0;
        const pid_t r = waitpid(pid_, &status, WNOHANG);   /* its own pid only, never -1 */
        if (r == pid_) {
            reaped(status, now_ms);
        } else if (r < 0 && errno == ECHILD) {
            reaped(-1, now_ms);
        } else if (!killed_ && now_ms - started_ms_ >= cfg_.timeout_ms) {
            log_warn("snapshot: grabber pid %d not done after %lld ms: SIGKILL", (int)pid_,
                     (long long)(now_ms - started_ms_));
            signal_grabber_group(pid_, SIGKILL);
            killed_ = true;
            killed_ms_ = now_ms;
        } else if (killed_ && now_ms - killed_ms_ >= kGoneMs) {
            /* not gone after a SIGKILL: given up on, reaped when it goes */
            const pid_t was = pid_;
            lost_pid_ = pid_;
            pid_ = -1;
            err_.close();
            unlink(tmp_file().c_str());
            end(State::Failed, "timeout after " + std::to_string((long long)(cfg_.timeout_ms / 1000)) +
                                   " s: the grabber pid " + std::to_string((long)was) + " did not go after SIGKILL");
        }
        return;
    }
    if (state_ != State::Waiting)
        return;
    blind_ = !screen.read;
    bool due;
    if (blind_) {
        due = now_ms - wait_from_ms_ >= cfg_.blind_ms;
    } else {
        due = screen.carplay && screen.since_ms >= 0 && now_ms - screen.since_ms >= cfg_.connected_ms;
        if (!due && now_ms - wait_from_ms_ >= cfg_.wait_ms) {
            end(State::Failed, "no CarPlay on the centre screen in " + std::to_string((long long)(cfg_.wait_ms / 1000)) +
                                   " s");
            return;
        }
    }
    if (!due) {
        if (holding_) {
            holding_ = false;
            log_info("snapshot: CarPlay left the centre screen before it was taken: the copy's grabber may run "
                     "again; waiting on");
        }
        return;
    }
    if (lost_pid_ > 0) {
        end(State::Busy, "an earlier snapshot's grabber (pid " + std::to_string((long)lost_pid_) + ") has not gone");
        return;
    }
    /* the copy's grabber held (Mirror::hold_grabber: stopped as planned),
     * the snapshot's started once it is gone */
    if (copy_grabber) {
        if (!holding_) {
            holding_ = true;
            hold_from_ms_ = now_ms;
            log_info("snapshot: due: the centre-screen copy's grabber stops for it");
        } else if (now_ms - hold_from_ms_ >= kHoldMs) {
            end(State::Busy, "the centre-screen copy's grabber did not stop in " +
                                 std::to_string((long long)(kHoldMs / 1000)) + " s");
        }
        return;
    }
    start(now_ms);
}

void Snapshot::start(int64_t now_ms)
{
    if (access(cfg_.grabber.c_str(), X_OK) != 0) {
        end(State::Failed, "no grabber (" + cfg_.grabber + ": " + std::strerror(errno) + ")");
        return;
    }
    const std::string socket = cfg_.wayland_dir + "/wayland-0";
    if (access(socket.c_str(), R_OK | W_OK) != 0) {
        const int e = errno;
        if (e == EACCES || e == EPERM)
            end(State::Failed, "no access to wayland-0 (" + socket + ": " + std::strerror(e) + ")");
        else
            end(State::Failed, "no wayland-0: the screen is not up (" + socket + ": " + std::strerror(e) + ")");
        return;
    }
    /* none of an earlier grabber's file taken for this one's */
    if (unlink(tmp_file().c_str()) != 0 && errno != ENOENT) {
        end(State::Failed, "cannot remove " + tmp_file() + ": " + std::strerror(errno));
        return;
    }
    const GrabberSpawn sp = spawn_grabber(cfg_.grabber, args(), cfg_.wayland_dir);
    if (sp.pid < 0) {
        end(State::Failed, sp.error);
        return;
    }
    pid_ = sp.pid;
    err_.attach(sp.stderr_fd);
    started_ms_ = now_ms;
    killed_ = false;
    killed_ms_ = -1;
    state_ = State::Taking;
    detail_.clear();
    wait_from_ms_ = -1;
    const bool held = holding_;
    holding_ = false;
    taken_copy_ = copy_;
    /* out of memory in the cgroup: the grabber goes first */
    const bool oom_set = grabber_oom_first(pid_);
    log_info("snapshot: %s: grabber started pid %d%s%s%s%s",
             blind_ ? "waited without CarPlay's connection" : "CarPlay on the centre screen", (int)pid_,
             oom_set ? "" : " (oom_score_adj not set)", held ? "; the copy's grabber stopped for it" : "",
             taken_copy_.empty() ? "" : "; the copy: ", taken_copy_.c_str());
}

void Snapshot::reaped(int status, int64_t now_ms)
{
    err_.drain();   /* its last words */
    err_.close();
    const pid_t was = pid_;
    pid_ = -1;
    const std::string said = err_.first_line();
    const std::string words = said.empty() ? std::string() : ": " + said;
    char took[32];
    std::snprintf(took, sizeof took, "%.1f s", (double)(now_ms - started_ms_) / 1000.0);
    log_info("snapshot: grabber pid %d %s after %s%s", (int)was,
             status < 0 ? "ended (status lost)" : grabber_ended(status).c_str(), took,
             err_.last_line().empty() ? "" : ("; it said last: " + err_.last_line()).c_str());
    if (killed_ || status < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        unlink(tmp_file().c_str());
        if (killed_)
            end(State::Failed, "timeout after " + std::to_string((long long)(cfg_.timeout_ms / 1000)) + " s" + words);
        else if (status < 0)
            end(State::Failed, "grabber pid " + std::to_string((long)was) + ": its end is not known" + words);
        else if (WIFSIGNALED(status))
            end(State::Failed, "grabber killed by signal " + std::to_string(WTERMSIG(status)) + words);
        else
            end(State::Failed, "grabber exit " + std::to_string(WEXITSTATUS(status)) + words);
        return;
    }
    std::vector<uint8_t> data;
    std::string why;
    uint32_t w = 0, h = 0;
    size_t len = 0;
    const char *bad = "";
    if (!read_plain(tmp_file(), std::max(kReadMax, cfg_.max_bytes), cfg_.max_bytes, &data, &why)) {
        unlink(tmp_file().c_str());
        end(State::Failed, why + words);
        return;
    }
    if (!jpeg_check(data.data(), data.size(), &w, &h, &bad, &len)) {
        unlink(tmp_file().c_str());
        end(State::Failed, std::string("not a JPEG (") + bad + ")");
        return;
    }
    if (len > cfg_.max_bytes) {
        unlink(tmp_file().c_str());
        end(State::Failed, too_big(len, cfg_.max_bytes));
        return;
    }
    /* cut to its EOI (an encoder's zero padding goes: Save logs wants the EOI
     * last), the render's own (0640), then in place at once */
    const int fd = open(tmp_file().c_str(), O_WRONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    int e = fd < 0 ? errno : 0;
    if (fd >= 0) {
        if ((len < data.size() && ftruncate(fd, (off_t)len) != 0) || fchmod(fd, (mode_t)cfg_.mode) != 0)
            e = errno;
        close(fd);
    }
    if (e != 0 || rename(tmp_file().c_str(), file().c_str()) != 0) {
        e = e != 0 ? e : errno;
        unlink(tmp_file().c_str());
        end(State::Failed, "cannot put it in place as " + file() + ": " + std::strerror(e));
        return;
    }
    if (len < data.size())
        log_info("snapshot: %zu bytes of padding after the JPEG's EOI cut", data.size() - len);
    char b[96];
    std::snprintf(b, sizeof b, "%ux%u JPEG, %s, %s, %s", w, h, size_text(len).c_str(), took, time_of_day().c_str());
    /* what the copy showed then, to measure its crop against the picture */
    end(State::Ok, taken_copy_.empty() ? std::string(b) : std::string(b) + "; copy " + taken_copy_);
}

std::string Snapshot::detail(int64_t now_ms) const
{
    switch (state_) {
    case State::None:
        return std::string();
    case State::Waiting: {
        char b[128];
        if (holding_)
            std::snprintf(b, sizeof b, "the centre-screen copy's grabber stops for it (%.1f s)",
                          (double)(now_ms - hold_from_ms_) / 1000.0);
        else if (blind_)
            std::snprintf(b, sizeof b, "waiting %lld s: CarPlay's main-screen connection is not read here (%lld s left)",
                          (long long)(cfg_.blind_ms / 1000), seconds_left(wait_from_ms_ + cfg_.blind_ms - now_ms));
        else if (screen_carplay_)
            std::snprintf(b, sizeof b, "CarPlay on the centre screen: taken after %lld s of it (%lld s left)",
                          (long long)(cfg_.connected_ms / 1000), seconds_left(wait_from_ms_ + cfg_.wait_ms - now_ms));
        else
            std::snprintf(b, sizeof b, "waiting for CarPlay on the centre screen (%lld s left)",
                          seconds_left(wait_from_ms_ + cfg_.wait_ms - now_ms));
        return b;
    }
    case State::Taking: {
        char b[96];
        std::snprintf(b, sizeof b, "taking: grabber pid %d, %.1f s", (int)pid_, (double)(now_ms - started_ms_) / 1000.0);
        return b;
    }
    case State::Ok:
    case State::Failed:
    case State::Busy:
        return detail_;
    }
    return std::string();
}

std::string Snapshot::status_fields(int64_t now_ms) const
{
    return ",\"snapshot\":" + json_escape(state_name(state_)) + ",\"snapshot_detail\":" + json_escape(detail(now_ms));
}

std::string Snapshot::probe_line(int64_t now_ms) const
{
    const std::string d = detail(now_ms);
    std::string r = std::string("snapshot: ") + state_name(state_) + (d.empty() ? "" : ": " + d);
    r += "; asked " + std::to_string(asked_) + ", taken " + std::to_string(taken_) + ", failed " +
         std::to_string(failures_) + ", refused " + std::to_string(refused_);
    r += "; the last good: " + (last_good_.empty() ? std::string("none") : last_good_ + " (" + file() + ")");
    if (lost_pid_ > 0)
        r += "; grabber pid " + std::to_string((long)lost_pid_) + " given up on";
    r += "; command: " + cfg_.grabber;
    for (const std::string &a : args())
        r += " " + a;
    return r + "\n";
}

}  // namespace woc
