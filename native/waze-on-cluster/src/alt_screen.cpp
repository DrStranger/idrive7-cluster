// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: carplay_ports(), ports_text() and read()
// with the ports.
#include "alt_screen.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace woc {

namespace {

/* The local port of a row that is an established connection owned by uid.
 * sl local_address rem_address st tx:rx tr:when retrnsmt uid ... */
bool established_port(const char *line, uint32_t uid, uint16_t *port)
{
    if (!std::strstr(line, " 01 "))
        return false;
    const char *p = line;
    while (*p == ' ' || *p == '\t')
        p++;
    while (*p && *p != ' ' && *p != '\t')
        p++;
    while (*p == ' ' || *p == '\t')
        p++;
    const char *colon = nullptr;
    while (*p && *p != ' ' && *p != '\t') {
        if (*p == ':')
            colon = p;
        p++;
    }
    if (!colon || colon + 1 >= p)
        return false;
    char *end = nullptr;
    const unsigned long local = std::strtoul(colon + 1, &end, 16);
    if (end != p || local == 0 || local > 65535)
        return false;
    char st[8];
    unsigned long owner = 0;
    if (std::sscanf(p, " %*s %7s %*s %*s %*s %lu", st, &owner) != 2)
        return false;
    if (st[0] != '0' || st[1] != '1' || st[2] != '\0' || owner != uid)
        return false;
    *port = (uint16_t)local;
    return true;
}

bool alt_screen_line(const char *line, uint16_t port, uint32_t uid)
{
    uint16_t local = 0;
    return established_port(line, uid, &local) && local == port;
}

void add_port(std::vector<uint16_t> *ports, uint16_t port)
{
    const auto at = std::lower_bound(ports->begin(), ports->end(), port);
    if (at == ports->end() || *at != port)
        ports->insert(at, port);
}

/* Each row of table after its header, as at most 255 bytes, to f. */
template <typename F>
void each_row(const std::string &table, F f)
{
    const char *p = table.c_str();
    const char *nl = std::strchr(p, '\n');
    if (!nl)
        return;
    p = nl + 1;
    char buf[256];
    while (*p) {
        const char *end = std::strchr(p, '\n');
        const size_t n = end ? (size_t)(end - p) : std::strlen(p);
        const size_t copy = n < sizeof buf - 1 ? n : sizeof buf - 1;
        std::memcpy(buf, p, copy);
        buf[copy] = '\0';
        if (!f(buf))
            return;
        if (!end)
            break;
        p = end + 1;
    }
}

}  // namespace

bool alt_screen_in(const std::string &table, uint16_t port, uint32_t uid)
{
    bool found = false;
    each_row(table, [&](const char *row) {
        found = alt_screen_line(row, port, uid);
        return !found;
    });
    return found;
}

std::vector<uint16_t> carplay_ports(const std::string &table, uint32_t uid)
{
    std::vector<uint16_t> ports;
    each_row(table, [&](const char *row) {
        uint16_t port = 0;
        if (established_port(row, uid, &port))
            add_port(&ports, port);
        return true;
    });
    return ports;
}

std::string ports_text(const std::vector<uint16_t> &ports)
{
    if (ports.empty())
        return "none";
    std::string text;
    for (const uint16_t port : ports) {
        if (!text.empty())
            text += ' ';
        text += std::to_string(port);
    }
    return text;
}

AltScreen::AltScreen(uint16_t port, uint32_t uid, std::vector<std::string> tables)
    : port_(port), uid_(uid), tables_(std::move(tables))
{
}

bool StreamLiveness::live(AltScreen::State alt, int64_t last_frame_ms, int64_t now_ms)
{
    if (connected_ && alt != AltScreen::Connected)
        ended_ms_ = now_ms;
    connected_ = alt == AltScreen::Connected;
    if (connected_)
        return true;
    return last_frame_ms >= 0 && now_ms - last_frame_ms <= stall_ms_ &&
           (ended_ms_ < 0 || last_frame_ms > ended_ms_ + 1000);
}

AltScreen::State AltScreen::read() const
{
    return read(nullptr);
}

AltScreen::State AltScreen::read(std::vector<uint16_t> *ports) const
{
    if (ports)
        ports->clear();
    bool readable = false, connected = false;
    char buf[256];
    for (const std::string &path : tables_) {
        FILE *f = std::fopen(path.c_str(), "r");
        if (!f)
            continue;
        readable = true;
        bool header = true;
        while (std::fgets(buf, sizeof buf, f)) {
            if (!std::strchr(buf, '\n')) {
                int c;
                while ((c = std::fgetc(f)) != EOF && c != '\n') {
                }
            }
            if (header) {
                header = false;
                continue;
            }
            uint16_t port = 0;
            if (!established_port(buf, uid_, &port))
                continue;
            connected = connected || port == port_;
            if (ports)
                add_port(ports, port);
            else if (connected)
                break;
        }
        std::fclose(f);
        if (connected && !ports)
            return Connected;
    }
    return connected ? Connected : readable ? Absent : Unknown;
}

}  // namespace woc
