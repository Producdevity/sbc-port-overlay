/* SPDX-License-Identifier: MIT */
#ifndef SPO_SETTINGS_H
#define SPO_SETTINGS_H
#include "spo.h"
/* Call after spo_init and before the first spo_frame. Unusable lines are reported on stderr and
   skipped. Changes apply at the next start. */
spo_result spo_settings_load(const char *path);
spo_result spo_settings_parse(char *text);
#endif
