// SPDX-License-Identifier: GPL-3.0-or-later
// Changes in the fork (GPLv3 section 5a): 2026-12-15, DrStranger: the HUD's turn arrow on or off
// (hud_turn_card), kept in the same state file.
/* Whether the turn card (turn_card.h) is drawn over the cluster map and
 * where: "off", "bottom" (under the phone's own UI) or "top". The app's
 * choice, saved in the state file, which the app's setting writes
 * ({"cmd":"turn_card","mode":...} on the control socket), wherever the map
 * comes from. Without one, turn_card in the configuration over CarPlay's
 * map, and off over Android Auto's, which draws a turn card of its own.
 * Another value in either, or a state file that does not read, counts as
 * off, with a warning. The state file is written whole and renamed into
 * place; one that cannot be written leaves the choice in effect until the
 * service stops, with a warning.
 *
 * And whether the HUD's turn arrow (render_hud_card) is drawn over the HUD
 * map: hud_turn_card, "1" or "0", the app's choice ({"cmd":"turn_card",
 * "hud":"0"|"1"}) in the same state file, else the configuration's, over
 * either phone's map. Another value in the configuration counts as 1, one
 * saved as the configuration's, each with a warning. A state file with the
 * HUD's choice only keeps the card's to the configuration; one with
 * neither (or that does not read) counts as the card off, as before. */
#ifndef WOC_TURN_CARD_SETTING_H
#define WOC_TURN_CARD_SETTING_H

#include <string>

namespace woc {

class TurnCardSetting {
public:
    enum Mode { Off, Bottom, Top };

    /* conf: turn_card's value; state_path: the app's choice; hud_conf:
     * hud_turn_card's value. */
    TurnCardSetting(const std::string &conf, const std::string &state_path, const std::string &hud_conf = "1");
    /* Where the card goes now. */
    Mode mode() const { return saved_ ? saved_mode_ : android_auto_ ? Off : conf_mode_; }
    const char *name() const;
    /* The app's choice, "off", "bottom" or "top"; false for any other
     * value, nothing changed. */
    bool set(const std::string &value);
    /* Whether the map is Android Auto's (not CarPlay's); true when that
     * changes mode(). */
    bool set_android_auto(bool aa);
    /* The HUD's turn arrow on. */
    bool hud() const { return hud_saved_ ? hud_saved_on_ : hud_conf_on_; }
    /* The app's choice for it, "1" or "0"; false for any other value,
     * nothing changed. */
    bool set_hud(const std::string &value);

private:
    /* Both choices saved so far into the state file. */
    void save();

    std::string path_;
    Mode conf_mode_ = Off, saved_mode_ = Off;
    bool saved_ = false;   /* the app's choice is saved */
    bool android_auto_ = false;
    bool hud_conf_on_ = true, hud_saved_on_ = true;
    bool hud_saved_ = false;   /* the app's HUD choice is saved */
};

}  // namespace woc

#endif
