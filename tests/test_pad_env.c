/* SPDX-License-Identifier: MIT */
/* Run with SDL_GAMECONTROLLERCONFIG set to a label-based GO-Super Gamepad line: the library has
   made it positional before main starts. */
#include "spo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    static const char want[] =
        "190000004b4800000011000000010000,GO-Super Gamepad,a:b0,b:b1,x:b3,y:b2,platform:Linux,";
    const char *config = getenv("SDL_GAMECONTROLLERCONFIG");
#ifdef SPO_PAD_LINKED
    printf("spo %s\n", spo_version());
#endif
    if (!config || strcmp(config, want)) {
        fprintf(stderr, "SDL_GAMECONTROLLERCONFIG=%s\n", config ? config : "(unset)");
        return 1;
    }
    return 0;
}
