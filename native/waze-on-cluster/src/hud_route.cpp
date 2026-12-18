// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DrStranger
#include "hud_route.h"

#include <fcntl.h>
#include <unistd.h>

#include <fstream>

#include "log.h"

namespace woc {

const int64_t HudRoute::kSoonMs;
const int64_t HudRoute::kHoldMs;
const int64_t HudRoute::kWaitMs;

namespace {

const char kKey[] = "hud_map_when";

/* "always" or "route" to *route; false for anything else. */
bool known(const std::string &value, bool *route)
{
    if (value != "always" && value != "route")
        return false;
    *route = value == "route";
    return true;
}

}  // namespace

HudRouteSetting::HudRouteSetting(const std::string &conf, const std::string &state_path) : path_(state_path)
{
    if (!known(conf, &route_)) {
        log_warn("settings: %s must be always or route, not \"%s\": always", kKey, conf.c_str());
        route_ = false;
    }
    if (access(path_.c_str(), F_OK) != 0)
        return;
    std::ifstream f(path_);
    if (!f) {
        log_warn("%s: cannot read it: the configuration's %s", path_.c_str(), name());
        return;
    }
    std::string line, value;
    bool has = false;
    const std::string prefix = std::string(kKey) + " = ";
    while (std::getline(f, line))
        if (line.compare(0, prefix.size(), prefix) == 0) {
            value = line.substr(prefix.size());
            has = true;
        }
    if (!has)
        log_warn("%s: no %s in it: the configuration's %s", path_.c_str(), kKey, name());
    else if (!known(value, &route_))
        log_warn("%s: %s must be always or route, not \"%s\": the configuration's %s", path_.c_str(), kKey,
                 value.c_str(), name());
}

bool HudRouteSetting::set(const std::string &value)
{
    bool route = false;
    if (!known(value, &route))
        return false;
    route_ = route;
    const std::string text = std::string(kKey) + " = " + value + "\n", tmp = path_ + ".tmp";
    const int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    const bool whole = fd >= 0 && write(fd, text.data(), text.size()) == (ssize_t)text.size() && fsync(fd) == 0;
    if (fd >= 0)
        close(fd);
    if (!whole || rename(tmp.c_str(), path_.c_str()) != 0) {
        unlink(tmp.c_str());
        log_warn("hud map: cannot write %s; the choice (%s) lasts until the service stops", path_.c_str(), name());
    }
    return true;
}

}  // namespace woc
