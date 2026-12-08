/* SPDX-License-Identifier: MIT */
#include "internal.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GO_GUID "190000004b4800000011000000010000"
/* The R36S pad as AmberELEC and PortMaster's gamecontrollerdb.txt map it. */
#define AMBERELEC_LABEL                                                                            \
    GO_GUID ",GO-Super Gamepad,a:b1,b:b0,x:b2,y:b3,back:b12,guide:b15,start:b13,leftstick:b14,"    \
            "dpup:b8,dpdown:b9,dpleft:b10,dpright:b11,leftshoulder:b4,rightshoulder:b5,"           \
            "lefttrigger:b6,righttrigger:b7,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,"
#define AMBERELEC_POSITIONAL                                                                       \
    GO_GUID ",GO-Super Gamepad,a:b0,b:b1,x:b3,y:b2,back:b12,guide:b15,start:b13,leftstick:b14,"    \
            "dpup:b8,dpdown:b9,dpleft:b10,dpright:b11,leftshoulder:b4,rightshoulder:b5,"           \
            "lefttrigger:b6,righttrigger:b7,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,"
#define PORTMASTER_TAIL                                                                            \
    "back:b12,dpdown:b9,dpleft:b10,dpright:b11,dpup:b8,guide:b16,leftshoulder:b4,leftstick:b14,"   \
    "lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b15,righttrigger:b7,rightx:a2,"  \
    "righty:a3,start:b13,"
#define PORTMASTER_LABEL                                                                           \
    GO_GUID ",GO-Super Gamepad,a:b1,b:b0," PORTMASTER_TAIL "x:b2,y:b3,platform:Linux,"
#define PORTMASTER_POSITIONAL                                                                      \
    GO_GUID ",GO-Super Gamepad,a:b0,b:b1," PORTMASTER_TAIL "x:b3,y:b2,platform:Linux,"
#define MUOS_GUID "060000006d750000060700006f730000"
#define MUOS_TAIL                                                                                  \
    ",leftshoulder:b6,rightshoulder:b7,lefttrigger:b8,righttrigger:b9,guide:b12,start:b11,"        \
    "back:b10,dpup:h0.1,dpleft:h0.8,dpright:h0.2,dpdown:h0.4,volumedown:b0,volumeup:b1,leftx:a0,"  \
    "lefty:a1,rightx:a2,righty:a3,leftstick:b13,rightstick:b14,platform:Linux,"
#define MUOS_MODERN MUOS_GUID ",muOS-Keys,a:b3,b:b2,x:b5,y:b4" MUOS_TAIL
#define MUOS_RETRO MUOS_GUID ",muOS-Keys,a:b2,b:b3,x:b4,y:b5" MUOS_TAIL
#define OTHER_GUID "03000000de280000ff11000001000000"
#define OTHER OTHER_GUID ",Steam Virtual Gamepad,a:b0,b:b1,x:b2,y:b3,platform:Linux,"
#define OTHER_RETRO OTHER_GUID ",Steam Virtual Gamepad,a:b1,b:b0,x:b3,y:b2,platform:Linux,"

static const char modern_db[] = "# muOS modern\n" OTHER "\n" MUOS_MODERN "\n";
static const char retro_db[] = "# muOS retro\n" OTHER "\n" MUOS_RETRO "\n";
static int reports;
static char reported[512];

static void changed(const char *line, void *user) {
    (void)user;
    reports++;
    snprintf(reported, sizeof(reported), "%.*s", (int)strcspn(line, "\n"), line);
}
static void check(const char *in, const char *retro, const char *modern, const char *want,
                  size_t count) {
    char *out = malloc(strlen(in) + 1);
    assert(out);
    reports = 0;
    memset(out, '?', strlen(in) + 1);
    assert(spo_pad_positional(in, retro, modern, out, changed, NULL) == count);
    if (strcmp(out, want)) {
        fprintf(stderr, "got:  %s\nwant: %s\n", out, want);
        abort();
    }
    assert(reports == (int)count);
    free(out);
}

static void go_super(void) {
    check(AMBERELEC_LABEL, NULL, NULL, AMBERELEC_POSITIONAL, 1);
    assert(!strcmp(reported, AMBERELEC_LABEL));
    check(PORTMASTER_LABEL, NULL, NULL, PORTMASTER_POSITIONAL, 1);
    /* AC's launcher appends PortMaster's line after AmberELEC's. */
    check(AMBERELEC_LABEL "\n" PORTMASTER_LABEL "\n", NULL, NULL,
          AMBERELEC_POSITIONAL "\n" PORTMASTER_POSITIONAL "\n", 2);
    check(AMBERELEC_LABEL "\r\n" PORTMASTER_LABEL "\r\n", NULL, NULL,
          AMBERELEC_POSITIONAL "\r\n" PORTMASTER_POSITIONAL "\r\n", 2);
    /* The table holds the GUID whatever the case, and the muOS files do not apply to it. */
    check("190000004B4800000011000000010000,GO,a:b1,b:b0,x:b2,y:b3,", NULL, NULL,
          "190000004B4800000011000000010000,GO,a:b0,b:b1,x:b3,y:b2,", 1);
    /* Already positional, or bound some other way: left alone. */
    check(AMBERELEC_POSITIONAL, NULL, NULL, AMBERELEC_POSITIONAL, 0);
    check(GO_GUID ",GO,a:b1,b:b0,x:b3,y:b2,", NULL, NULL, GO_GUID ",GO,a:b1,b:b0,x:b3,y:b2,", 0);
    check(GO_GUID ",GO,a:b1,b:b0,x:b2,", NULL, NULL, GO_GUID ",GO,a:b1,b:b0,x:b2,", 0);
    check(GO_GUID ",GO,a:b1,b:b0,x:b2,y:b3,a:b1", NULL, NULL,
          GO_GUID ",GO,a:b1,b:b0,x:b2,y:b3,a:b1", 0);
}
static void muos(void) {
    check(MUOS_RETRO, retro_db, modern_db, MUOS_MODERN, 1);
    check(MUOS_MODERN, retro_db, modern_db, MUOS_MODERN, 0);
    check(MUOS_RETRO, NULL, NULL, MUOS_RETRO, 0);
    check(MUOS_RETRO, retro_db, NULL, MUOS_RETRO, 0);
    /* Without the pad in both files nothing is known about it. */
    check(MUOS_RETRO, "# empty\n", modern_db, MUOS_RETRO, 0);
    /* Same bindings in both layouts. */
    check(MUOS_RETRO, retro_db, retro_db, MUOS_RETRO, 0);
    /* retro that is not modern with both pairs exchanged. */
    check(MUOS_GUID ",muOS-Keys,a:b2,b:b3,x:b5,y:b4,", MUOS_GUID ",muOS-Keys,a:b2,b:b3,x:b5,y:b4,",
          modern_db, MUOS_GUID ",muOS-Keys,a:b2,b:b3,x:b5,y:b4,", 0);
    /* The last line for a GUID is the one SDL keeps. */
    check(MUOS_RETRO, MUOS_MODERN "\n" MUOS_RETRO, modern_db, MUOS_MODERN, 1);
    /* Another pad in both files is judged by its own lines. */
    check(OTHER "\n" MUOS_RETRO "\n", retro_db, modern_db, OTHER "\n" MUOS_MODERN "\n", 1);
    check(OTHER_RETRO, retro_db, modern_db, OTHER_RETRO, 0);
}
static void unrelated(void) {
    const char *xbox =
        "030000005e0400008e02000014010000,Xbox 360,a:b0,b:b1,x:b2,y:b3,platform:Linux,\n";
    check(xbox, retro_db, modern_db, xbox, 0);
    check(xbox, NULL, NULL, xbox, 0);
    check(OTHER "\n" AMBERELEC_LABEL "\n" MUOS_RETRO, retro_db, modern_db,
          OTHER "\n" AMBERELEC_POSITIONAL "\n" MUOS_MODERN, 2);
}
static void malformed(void) {
    static const char *const kept[] = {
        "",
        "\n",
        "\n\n\r\n",
        "# " AMBERELEC_LABEL,
        GO_GUID,
        GO_GUID ",GO-Super Gamepad",
        GO_GUID ",a:b1,b:b0,x:b2,y:b3",
        ",,,,",
        GO_GUID ",GO,a:,b:,x:,y:",
        GO_GUID ",GO,a:b1,b:b0,x:b2,y:b3 ",
        GO_GUID ",GO,a:b1,b:b0,x:b2,yy:b3",
        "garbage without commas",
    };
    size_t i;
    for (i = 0; i < sizeof(kept) / sizeof(kept[0]); i++)
        check(kept[i], retro_db, modern_db, kept[i], 0);
    /* Fields stay in place, empty ones and a missing trailing newline included. */
    check(GO_GUID ",GO,,a:b1,,b:b0,x:b2,y:b3,,", NULL, NULL, GO_GUID ",GO,,a:b0,,b:b1,x:b3,y:b2,,",
          1);
    check(GO_GUID ",GO,a:b1,b:b0,x:b2,y:b3", NULL, NULL, GO_GUID ",GO,a:b0,b:b1,x:b3,y:b2", 1);
}
int main(void) {
    go_super();
    muos();
    unrelated();
    malformed();
    puts("pad tests passed");
    return 0;
}
