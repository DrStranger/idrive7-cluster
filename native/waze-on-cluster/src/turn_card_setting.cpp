// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: the HUD's turn arrow on or off
// (hud_turn_card), read from and written to the same state file.
#include "turn_card_setting.h"

#include <fcntl.h>
#include <unistd.h>

#include <fstream>

#include "log.h"

namespace woc {

namespace {

const char kKey[] = "turn_card";
const char kHudKey[] = "hud_turn_card";

bool known(const std::string &value, TurnCardSetting::Mode *out)
{
    if (value == "off")
        *out = TurnCardSetting::Off;
    else if (value == "bottom")
        *out = TurnCardSetting::Bottom;
    else if (value == "top")
        *out = TurnCardSetting::Top;
    else
        return false;
    return true;
}

/* A mode's name as the mode; anything else counts as off, with a warning
 * naming where it came from. */
TurnCardSetting::Mode parse(const std::string &value, const std::string &from)
{
    TurnCardSetting::Mode m = TurnCardSetting::Off;
    if (!known(value, &m))
        log_warn("%s: %s must be off, bottom or top, not \"%s\": no turn card", from.c_str(), kKey, value.c_str());
    return m;
}

const char *mode_name(TurnCardSetting::Mode m)
{
    return m == TurnCardSetting::Bottom ? "bottom" : m == TurnCardSetting::Top ? "top" : "off";
}

/* hud_turn_card's 0 or 1; anything else counts as fallback, with a warning. */
bool parse_hud(const std::string &value, const std::string &from, bool fallback)
{
    if (value == "0" || value == "1")
        return value == "1";
    log_warn("%s: %s must be 0 or 1, not \"%s\": %s", from.c_str(), kHudKey, value.c_str(),
             fallback ? "the HUD's turn arrow on" : "the HUD's turn arrow off");
    return fallback;
}

}  // namespace

TurnCardSetting::TurnCardSetting(const std::string &conf, const std::string &state_path, const std::string &hud_conf)
    : path_(state_path)
{
    conf_mode_ = parse(conf, "settings");
    hud_conf_on_ = parse_hud(hud_conf, "settings", true);
    if (access(path_.c_str(), F_OK) != 0)
        return;
    std::ifstream f(path_);
    if (!f) {
        log_warn("%s: cannot read it: no turn card", path_.c_str());
        saved_ = true;
        saved_mode_ = Off;
        return;
    }
    std::string line, value, hud;
    bool has_card = false;
    const std::string prefix = std::string(kKey) + " = ", hud_prefix = std::string(kHudKey) + " = ";
    while (std::getline(f, line)) {
        if (line.compare(0, prefix.size(), prefix) == 0) {
            value = line.substr(prefix.size());
            has_card = true;
        } else if (line.compare(0, hud_prefix.size(), hud_prefix) == 0) {
            hud = line.substr(hud_prefix.size());
            hud_saved_ = true;
        }
    }
    if (hud_saved_)
        hud_saved_on_ = parse_hud(hud, path_, hud_conf_on_);
    /* the HUD's choice alone leaves the card's to the configuration; a file
     * with neither counts as the card off, as it always has */
    if (has_card || !hud_saved_) {
        saved_ = true;
        saved_mode_ = parse(has_card ? value : "(none)", path_);
    }
}

const char *TurnCardSetting::name() const
{
    return mode_name(mode());
}

bool TurnCardSetting::set_android_auto(bool aa)
{
    const Mode was = mode();
    android_auto_ = aa;
    return mode() != was;
}

bool TurnCardSetting::set(const std::string &value)
{
    Mode m;
    if (!known(value, &m))
        return false;
    saved_ = true;
    saved_mode_ = m;
    save();
    return true;
}

bool TurnCardSetting::set_hud(const std::string &value)
{
    if (value != "0" && value != "1")
        return false;
    hud_saved_ = true;
    hud_saved_on_ = value == "1";
    save();
    return true;
}

void TurnCardSetting::save()
{
    std::string text;
    if (saved_)
        text += std::string(kKey) + " = " + mode_name(saved_mode_) + "\n";
    if (hud_saved_)
        text += std::string(kHudKey) + " = " + (hud_saved_on_ ? "1" : "0") + "\n";
    const std::string tmp = path_ + ".tmp";
    const int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    const bool whole = fd >= 0 && write(fd, text.data(), text.size()) == (ssize_t)text.size() && fsync(fd) == 0;
    if (fd >= 0)
        close(fd);
    if (!whole || rename(tmp.c_str(), path_.c_str()) != 0) {
        unlink(tmp.c_str());
        log_warn("turn card: cannot write %s; the choice (the card %s, the HUD's arrow %s) lasts until the service "
                 "stops",
                 path_.c_str(), name(), hud() ? "on" : "off");
    }
}

}  // namespace woc
