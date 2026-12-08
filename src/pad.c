/* SPDX-License-Identifier: MIT */
#include "internal.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MUOS_DB "/opt/muos/share/info/gamecontrollerdb/"
#define FACES 4

typedef struct {
    const char *at;
    size_t len;
} span;

/* Pads whose physical layout is verified, with the label-based bindings of a, b, x and y. */
static const struct {
    const char *guid, *face[FACES];
} label_pads[] = {
    /* GO-Super Gamepad (R36S, odroidgo3-joypad): A east b1, B south b0, X north b2, Y west b3. */
    {"190000004b4800000011000000010000", {"b1", "b0", "b2", "b3"}},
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
/* Index 0 to 3 for the a, b, x and y keys of a mapping field, -1 for any other field. */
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
/* The bindings of a, b, x and y; 0 unless the line is a mapping that binds all four once. */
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
static int same_faces(const span a[FACES], const span b[FACES]) {
    int i;
    for (i = 0; i < FACES; i++)
        if (!same_span(a[i], b[i]))
            return 0;
    return 1;
}
/* The faces of the last line in db for guid, as SDL keeps the last mapping it reads. */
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
static int label_based(const char *line, size_t n, const span face[FACES], const char *retro,
                       const char *modern) {
    span guid = field(line, n, 0), r[FACES], m[FACES];
    size_t i;
    for (i = 0; i < sizeof(label_pads) / sizeof(label_pads[0]); i++)
        if (same_guid(guid, (span){label_pads[i].guid, strlen(label_pads[i].guid)}))
            return same(face[0], label_pads[i].face[0]) && same(face[1], label_pads[i].face[1]) &&
                   same(face[2], label_pads[i].face[2]) && same(face[3], label_pads[i].face[3]);
    /* muOS' retro layout binds by label and modern by position. Only an exact exchange of the
       two pairs is undone. */
    if (!db_faces(retro, guid, r) || !db_faces(modern, guid, m))
        return 0;
    return same_faces(face, r) && !same_faces(r, m) && same_span(r[0], m[1]) &&
           same_span(r[1], m[0]) && same_span(r[2], m[3]) && same_span(r[3], m[2]);
}

size_t spo_pad_positional(const char *config, const char *retro, const char *modern, char *out,
                          void (*changed)(const char *line, void *user), void *user) {
    static const int other[FACES] = {1, 0, 3, 2};
    size_t count = 0;
    while (*config) {
        size_t n = line_end(config), rest, i;
        span face[FACES], f;
        if (faces(config, n, face) && label_based(config, n, face, retro, modern)) {
            char *o = out;
            span first = field(config, n, 2);
            memcpy(o, config, (size_t)(first.at - config));
            o += first.at - config;
            for (i = 2; (f = field(config, n, i)).at; i++) {
                int k = face_key(f);
                if (i > 2)
                    *o++ = ',';
                if (k < 0) {
                    memcpy(o, f.at, f.len);
                    o += f.len;
                } else {
                    span v = face[other[k]];
                    memcpy(o, f.at, 2);
                    memcpy(o + 2, v.at, v.len);
                    o += 2 + v.len;
                }
            }
            if (changed)
                changed(config, user);
            count++;
        } else
            memcpy(out, config, n);
        rest = strcspn(config + n, "\n");
        rest += config[n + rest] == '\n';
        memcpy(out + n, config + n, rest);
        out += n + rest;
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
    fprintf(stderr, "spo: positional face buttons for %.*s (%.*s)\n", (int)name.len, name.at,
            (int)guid.len, guid.at);
}
void spo_pad_positional_env(void) {
    const char *config = getenv("SDL_GAMECONTROLLERCONFIG");
    char *retro, *modern, *out;
    logged seen = {{{0}}, 0};
    if (!config || !*config || !(out = malloc(strlen(config) + 1)))
        return;
    retro = read_text(MUOS_DB "retro.txt");
    modern = retro ? read_text(MUOS_DB "modern.txt") : NULL;
    if (spo_pad_positional(config, retro, modern, out, log_pad, &seen))
        setenv("SDL_GAMECONTROLLERCONFIG", out, 1);
    free(retro);
    free(modern);
    free(out);
}
