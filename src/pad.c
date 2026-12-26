/* SPDX-License-Identifier: MIT */
#include "internal.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MUOS_DB "/opt/muos/share/info/gamecontrollerdb/"
#define KNULLI_XBOX_FLAG "/var/run/ports_xbox_layout.flag"
#define FACES 4

typedef struct {
    const char *at;
    size_t len;
} span;

/* Pads whose physical layout is verified, with the label-based bindings of a, b, x and y. */
#define RIGHT_STICK "rightx:a2,righty:a3,"
static const struct {
    const char *guid, *face[FACES], *r3, *fn;
} known_pads[] = {
    /* R36S, odroidgo3-joypad: A east b1, B south b0, X north b2, Y west b3. */
    {"190000004b4800000011000000010000", {"b1", "b0", "b2", "b3"}, "b15", "b16"},
    /* RG DS: the same buttons. */
    {"190000004b4800000111000000010000", {"b1", "b0", "b2", "b3"}, NULL, NULL},
};

static size_t line_end(const char *s) {
    size_t n = strcspn(s, "\n");
    while (n && s[n - 1] == '\r')
        n--;
    return n;
}
static span field(const char *line, size_t n, size_t index) {
    span f = {line, 0};
    const char *end = line + n, *comma;
    while (index--) {
        comma = memchr(f.at, ',', (size_t)(end - f.at));
        if (!comma)
            return (span){NULL, 0};
        f.at = comma + 1;
    }
    comma = memchr(f.at, ',', (size_t)(end - f.at));
    f.len = (size_t)((comma ? comma : end) - f.at);
    return f;
}
static int face_key(span f) {
    static const char keys[FACES] = {'a', 'b', 'x', 'y'};
    int i;
    if (f.len < 2 || f.at[1] != ':')
        return -1;
    for (i = 0; i < FACES; i++)
        if (f.at[0] == keys[i])
            return i;
    return -1;
}
static int faces(const char *line, size_t n, span face[FACES]) {
    size_t i;
    int k, found = 0;
    span f;
    if (!n || line[0] == '#' || !field(line, n, 2).at)
        return 0;
    for (i = 2; (f = field(line, n, i)).at; i++)
        if ((k = face_key(f)) >= 0) {
            if (found & (1 << k))
                return 0;
            found |= 1 << k;
            face[k] = (span){f.at + 2, f.len - 2};
        }
    return found == (1 << FACES) - 1;
}
static int same(span a, const char *b) {
    return a.len == strlen(b) && !memcmp(a.at, b, a.len);
}
static int same_span(span a, span b) {
    return a.len == b.len && !memcmp(a.at, b.at, a.len);
}
static int same_guid(span a, span b) {
    size_t i;
    if (!a.len || a.len != b.len)
        return 0;
    for (i = 0; i < a.len; i++)
        if (tolower((unsigned char)a.at[i]) != tolower((unsigned char)b.at[i]))
            return 0;
    return 1;
}
/* Newer SDL versions put a checksum of the pad's name in digits 4 to 7. */
static int same_pad(span guid, const char *known) {
    return guid.len == strlen(known) && same_guid((span){guid.at, 4}, (span){known, 4}) &&
           same_guid((span){guid.at + 8, guid.len - 8}, (span){known + 8, guid.len - 8});
}
static int same_faces(const span a[FACES], const span b[FACES]) {
    int i;
    for (i = 0; i < FACES; i++)
        if (!same_span(a[i], b[i]))
            return 0;
    return 1;
}
/* The last line in db for guid counts, as SDL keeps the last mapping it reads. */
static int db_faces(const char *db, span guid, span face[FACES]) {
    int found = 0;
    span f[FACES];
    while (db && *db) {
        size_t n = line_end(db);
        if (faces(db, n, f) && same_guid(field(db, n, 0), guid)) {
            memcpy(face, f, sizeof(f));
            found = 1;
        }
        db += strcspn(db, "\n");
        db += *db == '\n';
    }
    return found;
}
static const char *element(const char *s, const char *name) {
    size_t n = strlen(name);
    while ((s = strchr(s, '<'))) {
        if (!strncmp(s, "<!--", 4)) {
            if (!(s = strstr(s + 4, "-->")))
                break;
        } else if (!strncmp(s + 1, name, n) && s[n + 1] && strchr(" \t\r\n>", s[n + 1]))
            return s;
        else
            s++;
    }
    return NULL;
}
static span attribute(const char *tag, const char *name) {
    const char *p = tag, *end = strchr(tag, '>'), *quote;
    size_t n = strlen(name);
    while (end && (p = strstr(p + 1, name)) && p < end)
        if (isspace((unsigned char)p[-1]) && p[n] == '=' && p[n + 1] == '"' &&
            (quote = strchr(p + n + 2, '"')))
            return (span){p + n + 2, (size_t)(quote - p - n - 2)};
    return (span){NULL, 0};
}
static const char *es_pad(const char *xml, span guid, span name) {
    while (xml && (xml = element(xml, "inputConfig"))) {
        span other = attribute(xml, "deviceName");
        if (same_guid(attribute(xml, "deviceGUID"), guid) &&
            (!name.len || (other.len && same_span(other, name))))
            return xml;
        xml++;
    }
    return NULL;
}
static int es_bound(const char *pad, const span face[FACES]) {
    const char *end = element(pad, "/inputConfig"), *input = pad;
    int found = 0, k;
    while (end && (input = element(input + 1, "input")) && input < end) {
        span name = attribute(input, "name"), type = attribute(input, "type"),
             id = attribute(input, "id");
        for (k = 0; k < FACES; k++)
            if (name.len == 1 && name.at[0] == "abxy"[k] && same(type, "button") && id.len &&
                face[k].len == id.len + 1 && face[k].at[0] == 'b' &&
                !memcmp(face[k].at + 1, id.at, id.len))
                found |= 1 << k;
    }
    return found == (1 << FACES) - 1;
}
/* EmulationStation's a, b, x and y are the east, south, north and west buttons. The pad is
   looked up as KNULLI's configgen does: GUID and name, then GUID, in the user's file first. */
static int es_label_based(const char *line, size_t n, const span face[FACES],
                          const char *const es_input[2]) {
    span guid = field(line, n, 0), name = field(line, n, 1);
    const char *pad;
    int pass, i;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < 2; i++)
            if ((pad = es_pad(es_input[i], guid, pass ? (span){NULL, 0} : name)))
                return es_bound(pad, face);
    return 0;
}
static int known_pad(const char *line, size_t n) {
    span guid = field(line, n, 0);
    size_t i;
    for (i = 0; i < sizeof(known_pads) / sizeof(known_pads[0]); i++)
        if (same_pad(guid, known_pads[i].guid))
            return (int)i;
    return -1;
}
static int lacks_right_stick(const char *line, size_t n) {
    int left = 0;
    size_t i;
    span f;
    if (known_pad(line, n) < 0)
        return 0;
    for (i = 2; (f = field(line, n, i)).at; i++) {
        const char *axis = f.len > 2 ? f.at + f.len - 2 : "";
        if ((f.len >= 6 && !memcmp(f.at, "right", 5) && (f.at[5] == 'x' || f.at[5] == 'y')) ||
            (f.len > 2 && (!memcmp(axis, "a2", 2) || !memcmp(axis, "a3", 2))) ||
            (f.len > 3 && (!memcmp(axis - 1, "a2~", 3) || !memcmp(axis - 1, "a3~", 3))))
            return 0;
        left |= same(f, "leftx:a0") | same(f, "lefty:a1") << 1;
    }
    return left == 3;
}
/* AmberELEC binds guide to R3 and leaves FN out. */
static int guide_on_r3(const char *line, size_t n) {
    int pad = known_pad(line, n), found = 0;
    size_t i;
    span f;
    if (pad < 0 || !known_pads[pad].r3)
        return 0;
    for (i = 2; (f = field(line, n, i)).at; i++) {
        const char *colon = memchr(f.at, ':', f.len);
        span key = {f.at, colon ? (size_t)(colon - f.at) : f.len}, value = {NULL, 0};
        if (colon)
            value = (span){colon + 1, f.len - key.len - 1};
        if (same(key, "rightstick") || same(value, known_pads[pad].fn))
            return 0;
        if (same(value, known_pads[pad].r3)) {
            if (!same(key, "guide"))
                return 0;
            found = 1;
        }
    }
    return found;
}
static int label_based(const char *line, size_t n, const span face[FACES],
                       const spo_pad_refs *refs) {
    span guid = field(line, n, 0), r[FACES], m[FACES];
    int pad = known_pad(line, n);
    if (pad >= 0)
        return same(face[0], known_pads[pad].face[0]) && same(face[1], known_pads[pad].face[1]) &&
               same(face[2], known_pads[pad].face[2]) && same(face[3], known_pads[pad].face[3]);
    if (es_label_based(line, n, face, refs->es_input))
        return 1;
    /* muOS' retro layout binds by label and modern by position. Only an exact exchange of the
       two pairs is undone. */
    if (!db_faces(refs->retro, guid, r) || !db_faces(refs->modern, guid, m))
        return 0;
    return same_faces(face, r) && !same_faces(r, m) && same_span(r[0], m[1]) &&
           same_span(r[1], m[0]) && same_span(r[2], m[3]) && same_span(r[3], m[2]);
}

size_t spo_pad_correct(const char *config, const spo_pad_refs *refs, char *out,
                       void (*changed)(const char *line, void *user), void *user) {
    static const int other[FACES] = {1, 0, 3, 2};
    size_t count = 0;
    while (*config) {
        size_t n = line_end(config), rest, i;
        int swap, stick = lacks_right_stick(config, n), guide = guide_on_r3(config, n);
        int pad = known_pad(config, n);
        span face[FACES], f;
        swap = faces(config, n, face) && label_based(config, n, face, refs);
        if (swap || guide) {
            char *o = out;
            span first = field(config, n, 2);
            memcpy(o, config, (size_t)(first.at - config));
            o += first.at - config;
            for (i = 2; (f = field(config, n, i)).at; i++) {
                int k = face_key(f);
                if (i > 2)
                    *o++ = ',';
                if (guide && f.len > 6 && !memcmp(f.at, "guide:", 6))
                    o += sprintf(o, "guide:%s", known_pads[pad].fn);
                else if (!swap || k < 0) {
                    memcpy(o, f.at, f.len);
                    o += f.len;
                } else {
                    span v = face[other[k]];
                    memcpy(o, f.at, 2);
                    memcpy(o + 2, v.at, v.len);
                    o += 2 + v.len;
                }
            }
        } else
            memcpy(out, config, n);
        out += n;
        if (stick) {
            if (out[-1] != ',')
                *out++ = ',';
            memcpy(out, RIGHT_STICK, sizeof(RIGHT_STICK) - 1);
            out += sizeof(RIGHT_STICK) - 1;
        }
        if (guide) {
            if (out[-1] != ',')
                *out++ = ',';
            out += sprintf(out, "rightstick:%s,", known_pads[pad].r3);
        }
        if (swap || stick || guide) {
            if (changed)
                changed(config, user);
            count++;
        }
        rest = strcspn(config + n, "\n");
        rest += config[n + rest] == '\n';
        memcpy(out, config + n, rest);
        out += rest;
        config += n + rest;
    }
    *out = 0;
    return count;
}

static char *read_text(const char *path) {
    FILE *file = fopen(path, "rb");
    char *text = NULL;
    long size;
    if (!file)
        return NULL;
    if (!fseek(file, 0, SEEK_END) && (size = ftell(file)) >= 0 && size < 16L * 1024 * 1024 &&
        !fseek(file, 0, SEEK_SET) && (text = malloc((size_t)size + 1))) {
        if (fread(text, 1, (size_t)size, file) == (size_t)size)
            text[size] = 0;
        else {
            free(text);
            text = NULL;
        }
    }
    fclose(file);
    return text;
}
typedef struct {
    char guid[8][33];
    int count;
} logged;
static void log_pad(const char *line, void *user) {
    logged *seen = user;
    size_t n = line_end(line);
    span guid = field(line, n, 0), name = field(line, n, 1);
    int i;
    for (i = 0; i < seen->count; i++)
        if (same_guid(guid, (span){seen->guid[i], strlen(seen->guid[i])}))
            return;
    if (seen->count < 8 && guid.len < sizeof(seen->guid[0]))
        snprintf(seen->guid[seen->count++], sizeof(seen->guid[0]), "%.*s", (int)guid.len, guid.at);
    fprintf(stderr, "spo: corrected the mapping of %.*s (%.*s)\n", (int)name.len, name.at,
            (int)guid.len, guid.at);
}
void spo_pad_correct_env(void) {
    const char *config = getenv("SDL_GAMECONTROLLERCONFIG");
    char *retro, *modern, *os, *es[2] = {NULL, NULL}, *out;
    spo_pad_refs refs;
    logged seen = {{{0}}, 0};
    if (!config || !*config || !(out = malloc(2 * strlen(config) + 1)))
        return;
    retro = read_text(MUOS_DB "retro.txt");
    modern = retro ? read_text(MUOS_DB "modern.txt") : NULL;
    /* KNULLI's "SWITCH A/B and X/Y" and ROCKNIX's default PortMaster layout pass ES's a on as
       SDL's a. */
    if (!access(KNULLI_XBOX_FLAG, F_OK)) {
        es[0] = read_text("/userdata/system/configs/emulationstation/es_input.cfg");
        es[1] = read_text("/usr/share/emulationstation/es_input.cfg");
    } else if ((os = read_text("/etc/os-release"))) {
        if (strstr(os, "OS_NAME=\"ROCKNIX\""))
            es[0] = read_text("/storage/.config/emulationstation/es_input.cfg");
        free(os);
    }
    refs = (spo_pad_refs){retro, modern, {es[0], es[1]}};
    if (spo_pad_correct(config, &refs, out, log_pad, &seen))
        setenv("SDL_GAMECONTROLLERCONFIG", out, 1);
    free(retro);
    free(modern);
    free(es[0]);
    free(es[1]);
    free(out);
}
