// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Robert Nisipeanu
// Changes in the fork (GPLv3 section 5a): 2026-12-14, DrStranger: mirror_keys_error, the copy of the centre
// screen's keys checked.
/* The settings keys this tool reads beyond the shared Config's own, with
 * their defaults. The Config refuses a key nobody defined, so the shipped
 * waze-on-cluster.conf loads only when every key it sets is here, and a key
 * read but not defined is always empty: test/keys_test.cpp checks both. */
#ifndef WOC_KEYS_H
#define WOC_KEYS_H

#include <string>

#include "config.h"

/* Registered before any conf is loaded, so Config accepts them. */
void define_keys(cld::Config *cfg);

/* The copy of the centre screen's keys (mirror_* but mirror, mirror_crop
 * and mirror_fps, which its settings check themselves: mirror_setting.h),
 * with mirror_fifo set: "" when each is in its range, else why the first
 * is not. A key out of range leaves the copy out, never the phone's map. */
std::string mirror_keys_error(const cld::Config &cfg);

#endif
