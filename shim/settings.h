/* SPDX-License-Identifier: MIT */
#ifndef SPO_SETTINGS_H
#define SPO_SETTINGS_H
#include "spo.h"
/* Registers the pages and options a settings file declares. Call after spo_init and before the
   first spo_frame. Unusable lines are reported on stderr and skipped. Changes apply at the next
   start, and the menu says so. */
spo_result spo_settings_load(const char *path);
spo_result spo_settings_parse(char *text); /* modifies text */
#endif
