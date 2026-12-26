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
#define AMBERELEC_FIXED                                                                            \
    GO_GUID ",GO-Super Gamepad,a:b0,b:b1,x:b3,y:b2,back:b12,guide:b16,start:b13,leftstick:b14,"    \
            "dpup:b8,dpdown:b9,dpleft:b10,dpright:b11,leftshoulder:b4,rightshoulder:b5,"           \
            "lefttrigger:b6,righttrigger:b7,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,"
#define R3 "rightstick:b15,"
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
static void check_refs(const char *in, const spo_pad_refs *refs, const char *want, size_t count) {
    char *out = malloc(2 * strlen(in) + 1);
    assert(out);
    reports = 0;
    memset(out, '?', 2 * strlen(in) + 1);
    assert(spo_pad_correct(in, refs, out, changed, NULL) == count);
    if (strcmp(out, want)) {
        fprintf(stderr, "got:  %s\nwant: %s\n", out, want);
        abort();
    }
    assert(reports == (int)count);
    free(out);
}
static void check(const char *in, const char *retro, const char *modern, const char *want,
                  size_t count) {
    spo_pad_refs refs = {retro, modern, {NULL, NULL}};
    check_refs(in, &refs, want, count);
}
static void check_es(const char *in, const char *user, const char *system, const char *want,
                     size_t count) {
    spo_pad_refs refs = {NULL, NULL, {user, system}};
    check_refs(in, &refs, want, count);
}

static void go_super(void) {
    check(AMBERELEC_LABEL, NULL, NULL, AMBERELEC_FIXED R3, 1);
    assert(!strcmp(reported, AMBERELEC_LABEL));
    check(PORTMASTER_LABEL, NULL, NULL, PORTMASTER_POSITIONAL, 1);
    check(AMBERELEC_LABEL "\n" PORTMASTER_LABEL "\n", NULL, NULL,
          AMBERELEC_FIXED R3 "\n" PORTMASTER_POSITIONAL "\n", 2);
    check(AMBERELEC_LABEL "\r\n" PORTMASTER_LABEL "\r\n", NULL, NULL,
          AMBERELEC_FIXED R3 "\r\n" PORTMASTER_POSITIONAL "\r\n", 2);
    /* The GUID matches whatever its case, and the muOS files do not apply to it. */
    check("190000004B4800000011000000010000,GO,a:b1,b:b0,x:b2,y:b3,", NULL, NULL,
          "190000004B4800000011000000010000,GO,a:b0,b:b1,x:b3,y:b2,", 1);
    check(PORTMASTER_POSITIONAL, NULL, NULL, PORTMASTER_POSITIONAL, 0);
    check(GO_GUID ",GO,a:b1,b:b0,x:b3,y:b2,", NULL, NULL, GO_GUID ",GO,a:b1,b:b0,x:b3,y:b2,", 0);
    check(GO_GUID ",GO,a:b1,b:b0,x:b2,", NULL, NULL, GO_GUID ",GO,a:b1,b:b0,x:b2,", 0);
    check(GO_GUID ",GO,a:b1,b:b0,x:b2,y:b3,a:b1", NULL, NULL,
          GO_GUID ",GO,a:b1,b:b0,x:b2,y:b3,a:b1", 0);
}
#define BANANA(a, b, x, y)                                                                         \
    "19009b4d4b4800000111000000010000,retrogame_joypad,a:" a ",b:" b ",back:b8,dpdown:b14,"        \
    "dpleft:b15,dpright:b16,dpup:b13,leftshoulder:b4,leftstick:b11,lefttrigger:b6,leftx:a0,"       \
    "lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:b7,start:b9,x:" x ",y:" y               \
    ",platform:Linux,"
#define LEFT ",leftx:a0,lefty:a1"
static void right_stick(void) {
    check(BANANA("b1", "b0", "b2", "b3"), NULL, NULL,
          BANANA("b0", "b1", "b3", "b2") "rightx:a2,righty:a3,", 1);
    check(BANANA("b0", "b1", "b3", "b2") "\r\n" OTHER "\n", NULL, NULL,
          BANANA("b0", "b1", "b3", "b2") "rightx:a2,righty:a3,\r\n" OTHER "\n", 1);
    check(GO_GUID ",GO" LEFT, NULL, NULL, GO_GUID ",GO" LEFT ",rightx:a2,righty:a3,", 1);
    check(GO_GUID ",GO" LEFT ",rightx:a3,", NULL, NULL, GO_GUID ",GO" LEFT ",rightx:a3,", 0);
    check(GO_GUID ",GO" LEFT ",+righty:+a3,", NULL, NULL, GO_GUID ",GO" LEFT ",+righty:+a3,", 0);
    check(GO_GUID ",GO" LEFT ",lefttrigger:a2,", NULL, NULL, GO_GUID ",GO" LEFT ",lefttrigger:a2,",
          0);
    check(GO_GUID ",GO" LEFT ",lefttrigger:a2~,", NULL, NULL,
          GO_GUID ",GO" LEFT ",lefttrigger:a2~,", 0);
    check(GO_GUID ",GO,leftx:a0,", NULL, NULL, GO_GUID ",GO,leftx:a0,", 0);
    check(OTHER_GUID ",Pad" LEFT, NULL, NULL, OTHER_GUID ",Pad" LEFT, 0);
}
static void fn_button(void) {
    static const char *const kept[] = {
        GO_GUID ",GO,guide:b15,rightstick:b14,",
        GO_GUID ",GO,guide:b15,misc1:b16,",
        GO_GUID ",GO,guide:b15,back:b15,",
        GO_GUID ",GO,guide:b16,",
        GO_GUID ",GO,back:b15,",
        OTHER_GUID ",Pad,guide:b15,",
        "190000004b4800000111000000010000,retrogame_joypad,guide:b15,",
    };
    size_t i;
    check(AMBERELEC_POSITIONAL, NULL, NULL, AMBERELEC_FIXED R3, 1);
    check(AMBERELEC_FIXED R3, NULL, NULL, AMBERELEC_FIXED R3, 0);
    check(GO_GUID ",GO,guide:b15", NULL, NULL, GO_GUID ",GO,guide:b16," R3, 1);
    check(GO_GUID ",GO" LEFT ",guide:b15\r\n", NULL, NULL,
          GO_GUID ",GO" LEFT ",guide:b16,rightx:a2,righty:a3," R3 "\r\n", 1);
    for (i = 0; i < sizeof(kept) / sizeof(kept[0]); i++)
        check(kept[i], NULL, NULL, kept[i], 0);
}
static void muos(void) {
    check(MUOS_RETRO, retro_db, modern_db, MUOS_MODERN, 1);
    check(MUOS_MODERN, retro_db, modern_db, MUOS_MODERN, 0);
    check(MUOS_RETRO, NULL, NULL, MUOS_RETRO, 0);
    check(MUOS_RETRO, retro_db, NULL, MUOS_RETRO, 0);
    check(MUOS_RETRO, "# empty\n", modern_db, MUOS_RETRO, 0);
    check(MUOS_RETRO, retro_db, retro_db, MUOS_RETRO, 0);
    check(MUOS_GUID ",muOS-Keys,a:b2,b:b3,x:b5,y:b4,", MUOS_GUID ",muOS-Keys,a:b2,b:b3,x:b5,y:b4,",
          modern_db, MUOS_GUID ",muOS-Keys,a:b2,b:b3,x:b5,y:b4,", 0);
    /* The last line for a GUID is the one SDL keeps. */
    check(MUOS_RETRO, MUOS_MODERN "\n" MUOS_RETRO, modern_db, MUOS_MODERN, 1);
    check(OTHER "\n" MUOS_RETRO "\n", retro_db, modern_db, OTHER "\n" MUOS_MODERN "\n", 1);
    check(OTHER_RETRO, retro_db, modern_db, OTHER_RETRO, 0);
}
#define H700_GUID "1900f6a24b480000df14000000010000"
#define ES_INPUT(a, b, x, y)                                                                       \
    "<input name=\"a\" type=\"button\" id=\"" a "\" value=\"1\" />\n"                              \
    "<input name=\"b\" type=\"button\" id=\"" b "\" value=\"1\" />\n"                              \
    "<input name=\"x\" type=\"button\" id=\"" x "\" value=\"1\" />\n"                              \
    "<input name=\"y\" type=\"button\" id=\"" y "\" value=\"1\" code=\"307\" />\n"
#define ES_PAD(name, guid, inputs)                                                                 \
    "<inputConfig type=\"joystick\" deviceName=\"" name "\" deviceGUID=\"" guid "\">\n" inputs     \
    "<input name=\"start\" type=\"button\" id=\"9\" value=\"1\" />\n</inputConfig>\n"
#define ES_FILE(pads) "<?xml version=\"1.0\"?>\n<inputList>\n" pads "</inputList>\n"
#define H700_ES ES_PAD("H700 Gamepad", H700_GUID, ES_INPUT("1", "0", "3", "2"))
#define H700_LABEL H700_GUID ",H700 Gamepad,a:b1,b:b0,x:b3,y:b2,start:b9,platform:Linux,"
#define H700_POSITIONAL H700_GUID ",H700 Gamepad,a:b0,b:b1,x:b2,y:b3,start:b9,platform:Linux,"
#define RG40_GUID "19000000010000000100000000010000"
#define RG40_NAME "Anbernic RG40XX-H Controller"
#define RG40_ES ES_PAD(RG40_NAME, RG40_GUID, ES_INPUT("3", "4", "6", "5"))
#define RG40_XBOX RG40_GUID "," RG40_NAME ",platform:Linux,a:b3,b:b4,x:b6,y:b5,start:b10,"
#define RG40_DEFAULT RG40_GUID "," RG40_NAME ",platform:Linux,b:b3,a:b4,y:b6,x:b5,start:b10,"
/* A user who has exchanged ES's a and b. */
#define RG40_USER_ES ES_PAD(RG40_NAME, RG40_GUID, ES_INPUT("4", "3", "6", "5"))

static void es_input(void) {
    static const char rocknix[] =
        ES_FILE(ES_PAD("Xbox 360", OTHER_GUID, ES_INPUT("1", "0", "3", "2")) H700_ES);
    static const char knulli[] = ES_FILE(RG40_ES);

    check_es("# nintendo layout\n" H700_LABEL "\n", rocknix, NULL,
             "# nintendo layout\n" H700_POSITIONAL "\n", 1);
    check_es(H700_POSITIONAL, rocknix, NULL, H700_POSITIONAL, 0);
    check_es(H700_LABEL, NULL, NULL, H700_LABEL, 0);
    check_es(RG40_XBOX, NULL, knulli,
             RG40_GUID "," RG40_NAME ",platform:Linux,a:b4,b:b3,x:b5,y:b6,start:b10,", 1);
    check_es(RG40_DEFAULT, NULL, knulli, RG40_DEFAULT, 0);
    check_es(OTHER "\n" RG40_XBOX, NULL,
             ES_FILE(ES_PAD("X", OTHER_GUID, ES_INPUT("1", "0", "3", "2")) RG40_ES),
             OTHER "\n" RG40_GUID "," RG40_NAME ",platform:Linux,a:b4,b:b3,x:b5,y:b6,start:b10,",
             1);
    check_es(RG40_XBOX, ES_FILE(RG40_USER_ES), knulli, RG40_XBOX, 0);
    check_es(RG40_XBOX, ES_FILE(ES_PAD("Other name", RG40_GUID, ES_INPUT("4", "3", "6", "5"))),
             knulli, RG40_GUID "," RG40_NAME ",platform:Linux,a:b4,b:b3,x:b5,y:b6,start:b10,", 1);
    check_es(RG40_XBOX, ES_FILE(ES_PAD("Other name", RG40_GUID, ES_INPUT("3", "4", "6", "5"))),
             NULL, RG40_GUID "," RG40_NAME ",platform:Linux,a:b4,b:b3,x:b5,y:b6,start:b10,", 1);
    check_es(H700_LABEL, ES_FILE("<!--\n" H700_ES "-->\n"), NULL, H700_LABEL, 0);
    check_es(H700_LABEL, "<!--\n" H700_ES, NULL, H700_LABEL, 0);
    check_es(H700_LABEL, "<inputConfig deviceGUID=\"" H700_GUID "\">", NULL, H700_LABEL, 0);
    check_es(H700_LABEL, "<inputConfig deviceGUID=\"" H700_GUID, NULL, H700_LABEL, 0);
    check_es(H700_LABEL, ES_FILE(ES_PAD("H700 Gamepad", H700_GUID, "")), NULL, H700_LABEL, 0);
    check_es(H700_LABEL,
             ES_FILE(ES_PAD("H700 Gamepad", H700_GUID,
                            "<input name=\"a\" type=\"axis\" id=\"1\" />\n"
                            "<input name=\"b\" type=\"button\" id=\"0\" />\n"
                            "<input name=\"x\" type=\"button\" id=\"3\" />\n"
                            "<input name=\"y\" type=\"button\" id=\"2\" />\n")),
             NULL, H700_LABEL, 0);
    check_es(H700_LABEL,
             ES_FILE(ES_PAD("H700 Gamepad", H700_GUID, "")
                         ES_PAD("Xbox 360", OTHER_GUID, ES_INPUT("1", "0", "3", "2"))),
             NULL, H700_LABEL, 0);
}
static void unrelated(void) {
    const char *xbox =
        "030000005e0400008e02000014010000,Xbox 360,a:b0,b:b1,x:b2,y:b3,platform:Linux,\n";
    check(xbox, retro_db, modern_db, xbox, 0);
    check(xbox, NULL, NULL, xbox, 0);
    check(OTHER "\n" AMBERELEC_LABEL "\n" MUOS_RETRO, retro_db, modern_db,
          OTHER "\n" AMBERELEC_FIXED R3 "\n" MUOS_MODERN, 2);
}
static void rg_ds(void) {
    check("190000004b4800000111000000010000,retrogame_joypad,a:b1,b:b0,x:b2,y:b3,", NULL, NULL,
          "190000004b4800000111000000010000,retrogame_joypad,a:b0,b:b1,x:b3,y:b2,", 1);
    const char *positional =
        "19009b4d4b4800000111000000010000,retrogame_joypad,a:b0,b:b1,x:b3,y:b2,platform:Linux,";
    check(positional, NULL, NULL, positional, 0);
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
    check(GO_GUID ",GO,,a:b1,,b:b0,x:b2,y:b3,,", NULL, NULL, GO_GUID ",GO,,a:b0,,b:b1,x:b3,y:b2,,",
          1);
    check(GO_GUID ",GO,a:b1,b:b0,x:b2,y:b3", NULL, NULL, GO_GUID ",GO,a:b0,b:b1,x:b3,y:b2", 1);
}
int main(void) {
    go_super();
    rg_ds();
    right_stick();
    fn_button();
    muos();
    es_input();
    unrelated();
    malformed();
    puts("pad tests passed");
    return 0;
}
