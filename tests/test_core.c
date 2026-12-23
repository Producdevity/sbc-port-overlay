/* SPDX-License-Identifier: MIT */
#include "internal.h"
#include "mali.h"
#include <assert.h>
#include <fcntl.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int pause_calls, change_calls, action_calls, reject;
static spo_id register_setting(void);
static void pause_game(uint32_t on, void *user) {
    (void)on;
    (void)user;
    pause_calls++;
}
static spo_result changed(spo_id id, int32_t value, void *user) {
    (void)id;
    (void)value;
    (void)user;
    change_calls++;
    return reject ? SPO_REJECTED : SPO_OK;
}
static void action(spo_id id, void *user) {
    (void)id;
    (void)user;
    action_calls++;
    assert(spo_notice("Ran") == SPO_OK);
}
static spo_config config(const char *path) {
    spo_config c = {0};
    c.struct_size = sizeof(c);
    c.abi_version = SPO_ABI_VERSION;
    c.flags = SPO_INIT_NO_RENDER | SPO_INIT_NO_SAMPLER_THREAD;
    c.port_name = "Test";
    c.port_version = "1";
    c.config_path = path;
    c.on_pause = pause_game;
    return c;
}
static void tap(spo_button b) {
    spo_handle_input(1, b, 1);
    spo_handle_input(1, b, 0);
}
static void reset(void) {
    spo_shutdown();
    spo_config c = config(NULL);
    assert(spo_init(&c) == SPO_OK);
}
static void input(void) {
    reset();
    tap(SPO_START);
    tap(SPO_SELECT);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_GUIDE, 1);
    spo_handle_input(1, SPO_START, 1);
    spo_handle_input(1, SPO_START, 0);
    spo_handle_input(1, SPO_GUIDE, 0);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_START, 1);
    tap(SPO_GUIDE);
    spo_handle_input(1, SPO_START, 0);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_GUIDE, 1);
    spo_handle_axis(1, SPO_LX, 20000);
    spo_handle_axis(1, SPO_LX, 0);
    spo_handle_input(1, SPO_GUIDE, 0);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_GUIDE, 0);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_GUIDE, 1);
    for (int i = 0; i < 4; i++)
        if (spo->pads[i].used && spo->pads[i].id == 1)
            spo->pads[i].guide_at -= UINT64_C(600000000);
    spo_handle_input(1, SPO_GUIDE, 0);
    assert(!spo_menu_is_open());
    pause_calls = 0;
    assert(!spo_handle_input(1, SPO_GUIDE, 1));
    assert(!spo_handle_input(1, SPO_GUIDE, 1));
    assert(spo_handle_input(1, SPO_GUIDE, 0));
    assert(spo_menu_is_open() && pause_calls == 1);
    tap(SPO_START);
    tap(SPO_SELECT);
    assert(spo_menu_is_open());
    assert(spo_handle_axis(1, SPO_LX, 20000));
    assert(spo_handle_input(1, SPO_EAST, 1));
    assert(!spo_menu_is_open() && spo_input_captured() && pause_calls == 2);
    assert(spo_handle_input(1, SPO_EAST, 0));
    assert(!spo_input_captured());
    assert(!spo_handle_axis(1, SPO_LX, 0));
    spo_handle_axis(1, SPO_RX, -17000);
    tap(SPO_GUIDE);
    assert(spo_menu_is_open());
    tap(SPO_EAST);
    assert(!spo_menu_is_open() && !spo_input_captured());
    spo_handle_input(1, SPO_GUIDE, 1);
    spo_handle_axis(1, SPO_RX, 3000);
    spo_handle_input(1, SPO_GUIDE, 0);
    assert(!spo_menu_is_open());
    spo_handle_axis(1, SPO_RX, 0);
    spo_handle_input(1, SPO_GUIDE, 1);
    spo_input_reset(1);
    spo_handle_input(1, SPO_GUIDE, 0);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_GUIDE, 1);
    spo_handle_input(2, SPO_START, 1);
    spo_handle_input(1, SPO_GUIDE, 0);
    assert(spo_menu_is_open());
    spo_input_reset(SPO_ALL_CONTROLLERS);
    tap(SPO_GUIDE);
    assert(!spo_menu_is_open());
    spo_input_reset(9);
    spo_handle_input(9, SPO_GUIDE, 1);
    spo_handle_input(9, SPO_GUIDE, 0);
    assert(!spo_menu_is_open());
    spo_handle_axis(9, SPO_LX, 0);
    spo_handle_input(9, SPO_GUIDE, 1);
    spo_handle_input(9, SPO_GUIDE, 0);
    assert(spo_menu_is_open());
    spo_input_reset(SPO_ALL_CONTROLLERS);
    tap(SPO_GUIDE);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_PADDLE1, 1);
    spo_handle_input(1, SPO_PADDLE2, 1);
    spo_handle_input(1, SPO_PADDLE1, 0);
    tap(SPO_GUIDE);
    assert(!spo_menu_is_open());
    spo_handle_input(1, SPO_PADDLE2, 0);
}
static void snapshots(void) {
    int32_t axes[SPO_AXIS_COUNT] = {0};
    spo_overlay_settings before = {0}, after = {0};
    reset();
    assert(spo_input_sync(1, SPO_BIT(SPO_GUIDE), axes) == SPO_OK);
    assert(!spo_handle_input(1, SPO_GUIDE, 0));
    assert(!spo_menu_is_open());
    tap(SPO_GUIDE);
    assert(spo_menu_is_open());
    tap(SPO_DOWN);
    tap(SPO_DOWN);
    tap(SPO_DOWN);
    before.struct_size = after.struct_size = sizeof(before);
    assert(spo_overlay_get(&before) == SPO_OK);
    tap(SPO_SOUTH);
    tap(SPO_UP);
    tap(SPO_RIGHT);
    assert(spo_overlay_get(&after) == SPO_OK && after.font_scale == before.font_scale + 1);
    tap(SPO_EAST);
    assert(!spo_menu_is_open());
    axes[SPO_LT] = -1;
    assert(spo_input_sync(1, 0, axes) == SPO_INVALID);
}
static void menu_navigation(void) {
    char path[] = "/tmp/spo-menu-XXXXXX";
    int fd = mkstemp(path), moves = 0;
    spo_config c = config(path);
    spo_menu_row row;
    spo_id page, id;
    spo_page_desc p = {sizeof(p), "graphics", "Graphics"};
    spo_option_desc d = {0};
    spo_counter_desc counter = {sizeof(counter), "objects", "OBJECTS", "", 0};
    assert(fd >= 0);
    close(fd);
    unlink(path);
    spo_shutdown();
    assert(spo_init(&c) == SPO_OK);
    assert(spo_register_page(&p, &page) == SPO_OK);
    d.struct_size = sizeof(d);
    d.page = page;
    d.type = SPO_TOGGLE;
    d.key = "vsync";
    d.label = "Vsync";
    assert(spo_register_option(&d, &id) == SPO_OK);
    assert(spo_register_counter(&counter, &id) == SPO_OK);
    assert(spo_menu_tabs() == 4);
    tap(SPO_GUIDE);
    assert(spo_menu_is_open() && spo->tab == 0 && spo->cursor == 0);
    /* L1 and R1 wrap around the tabs from any row. */
    tap(SPO_L1);
    assert(spo->tab == 3);
    tap(SPO_R1);
    assert(spo->tab == 0);
    tap(SPO_R1);
    assert(spo->tab == 1);
    spo_menu_describe(0, &row);
    assert(row.kind == SPO_ROW_HEADING && !strcmp(row.label, "Frames"));
    assert(spo->cursor == 1);
    /* Headings are skipped and the cursor stops at the ends of the list. */
    for (int i = 0; i < 60; i++, moves++)
        tap(SPO_DOWN);
    spo_menu_describe(spo->cursor, &row);
    assert(row.kind == SPO_ROW_TOGGLE && !strcmp(row.label, "Overlay cost"));
    assert(spo->scroll == spo_menu_rows() - SPO_MENU_ROWS);
    for (int i = 0; i < 60; i++)
        tap(SPO_UP);
    assert(spo->cursor == 1 && spo->scroll == 0);
    /* The port group carries its counters under the port name. */
    spo->cursor = 0;
    for (int i = 0; i < spo_menu_rows(); i++) {
        spo_menu_describe(i, &row);
        if (row.kind == SPO_ROW_HEADING && !strcmp(row.label, "Test"))
            moves = i;
    }
    spo_menu_describe(moves + 1, &row);
    assert(!strcmp(row.label, "OBJECTS"));
    /* A toggle changes the items at once and the preset reads Custom. */
    spo_menu_home();
    assert(spo_preset_set(2) == SPO_OK && !spo->overlay.custom);
    tap(SPO_SOUTH);
    assert(!(spo->overlay.items & SPO_BIT(SPO_FPS)) && spo->overlay.custom);
    tap(SPO_SOUTH);
    assert((spo->overlay.items & SPO_BIT(SPO_FPS)) && !spo->overlay.custom);
    tap(SPO_LEFT);
    assert(!(spo->overlay.items & SPO_BIT(SPO_FPS)));
    /* Values that the kernel does not expose are greyed and skipped. */
    spo->available_items = 0;
    for (int i = 0; i < spo_menu_rows(); i++) {
        spo_menu_describe(i, &row);
        if (!strcmp(row.label, "Load") && i > 8) {
            assert(!row.enabled && !strcmp(row.value, "Not available"));
            break;
        }
    }
    spo->tab = 0;
    spo_menu_home();
    tap(SPO_DOWN);
    tap(SPO_RIGHT);
    assert(spo->overlay.anchor == 1);
    /* Closing the menu saves what changed. */
    assert(spo_config_dirty());
    tap(SPO_EAST);
    assert(!spo_menu_is_open() && !spo_config_dirty());
    {
        FILE *f = fopen(path, "r");
        char buf[4096];
        size_t n;
        assert(f);
        n = fread(buf, 1, sizeof(buf) - 1, f);
        buf[n] = 0;
        fclose(f);
        assert(strstr(buf, "anchor=top_center") && strstr(buf, "fps=0"));
    }
    unlink(path);
    spo_shutdown();
}
static int overlaps(const spo_glyph *a, int x, int y, int w, int h) {
    return a->x < x + w && x < a->x + a->w && a->y < y + h && y < a->y + a->h;
}
static void glyph_atlas(void) {
    for (uint32_t size = 1; size <= 4; size++) {
        const spo_font_info *f = spo_font_get(size);
        int rows = (95 + f->cols - 1) / f->cols;
        for (int id = 0; id < SPO_GLYPH_COUNT; id++) {
            const spo_glyph *g = spo_glyph_get(size, id);
            uint8_t pixels[96 * 32 * 4];
            int ink = 0;
            assert(g->w > 0 && g->w <= 96 && g->h > 0 && g->h <= 28 && g->yoff >= 0);
            assert(g->x >= 0 && g->x + g->w <= SPO_ATLAS && g->y >= 0 && g->y + g->h <= 253);
            /* Clear of the glyph cells in use, the solid texel and the graph row. */
            for (int row = 0; row < rows; row++) {
                int used = row == rows - 1 ? 95 - row * f->cols : f->cols;
                assert(!overlaps(g, 0, row * f->ch, used * f->cw, f->ch));
            }
            for (int other = 0; other < id; other++)
                assert(!overlaps(spo_glyph_get(size, other), g->x, g->y, g->w, g->h));
            spo_glyph_raster(size, id, pixels);
            for (int i = 0; i < g->w * g->h; i++)
                ink += pixels[i * 4 + 3] > 0;
            assert(ink > 0 && ink < g->w * g->h);
        }
        /* The active face button is filled, the others are rings. */
        {
            const spo_glyph *south = spo_glyph_get(size, SPO_GLYPH_SOUTH);
            const spo_glyph *east = spo_glyph_get(size, SPO_GLYPH_EAST);
            uint8_t a[96 * 32 * 4], b[96 * 32 * 4];
            int cx = south->w / 2, bottom = south->h / 2 + south->h * 32 / 100;
            int right = east->w / 2 + east->w * 32 / 100, middle = east->h / 2;
            spo_glyph_raster(size, SPO_GLYPH_SOUTH, a);
            spo_glyph_raster(size, SPO_GLYPH_EAST, b);
            assert(a[((size_t)bottom * (size_t)south->w + (size_t)cx) * 4 + 3] == 255);
            assert(b[((size_t)middle * (size_t)east->w + (size_t)right) * 4 + 3] == 255);
            assert(b[((size_t)bottom * (size_t)east->w + (size_t)cx) * 4 + 3] < 255);
        }
    }
}
static void anchors(void) {
    int a;
    for (a = 0; a < 9; a++) {
        spo_rect r = spo_anchor(640, 480, 100, 40, a);
        assert(r.x == (a % 3 == 0 ? 8 : a % 3 == 1 ? 270 : 532));
        assert(r.y == (a / 3 == 0 ? 8 : a / 3 == 1 ? 220 : 432));
        r = spo_anchor(1280, 720, 252, 200, a);
        assert(r.x >= 8 && r.y >= 8 && r.x + r.w <= 1272 && r.y + r.h <= 712);
    }
}
static void presets(void) {
    uint32_t p;
    reset();
    for (p = 0; p < 5; p++) {
        assert(spo_preset_set(p) == SPO_OK);
        assert(!!(spo->overlay.items & SPO_BIT(SPO_FPS)) == (p >= 1));
        assert(!!(spo->overlay.items & SPO_BIT(SPO_FRAME_TIME)) == (p >= 2));
        assert(!!(spo->overlay.items & SPO_BIT(SPO_GRAPH)) == (p >= 3));
        assert(!!(spo->overlay.items & SPO_BIT(SPO_SELF_COST)) == (p == 4));
        assert(!!(spo->overlay.items & SPO_BIT(SPO_LOW_1)) == (p == 4));
        assert(!!(spo->overlay.items & SPO_BIT(SPO_CHARGING)) == (p == 4));
        assert(spo->overlay.preset == p && !spo->overlay.custom);
    }
    assert(spo_preset_set(5) == SPO_INVALID);
    assert(spo_preset_set(0) == SPO_OK);
    assert(spo_frame(640, 480) == SPO_OK);
    assert(!spo->mesh.count && !spo->frame_reads);
    spo_overlay_settings o = spo->overlay;
    o.items = SPO_BIT(SPO_FPS) | SPO_BIT(SPO_FRAME_TIME);
    assert(spo_overlay_set(&o) == SPO_OK);
    assert(spo->overlay.preset == 2 && !spo->overlay.custom);
    o.items = SPO_BIT(SPO_FPS) | SPO_BIT(SPO_LOW_1);
    assert(spo_overlay_set(&o) == SPO_OK);
    assert(spo->overlay.custom);
    assert(spo_frame(640, 480) == SPO_OK && spo->mesh.count > 0);
    assert(spo_frame(1, 1) == SPO_CAPACITY);
}
static void parsers(void) {
    uint64_t a, b;
    double d;
    assert(spo_parse_cpu("cpu  10 2 8 70 5 3 1 1 100 200\n", &a, &b) && a == 25 && b == 100);
    assert(!spo_parse_cpu("cpu 1 2", &a, &b));
    assert(!spo_parse_cpu("cpu -1 2 3 4 5 6 7 8", &a, &b));
    assert(
        spo_parse_process(
            "42 (name (odd) )) R 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21", &a, &b) &&
        a == 23 && b == 21);
    assert(!spo_parse_process("42 (name) R 1 2", &a, &b));
    assert(spo_parse_mem("MemTotal: 262144 kB\nMemFree: 1 kB\nMemAvailable: 131072 kB\n", &d) && d == 128);
    assert(!spo_parse_mem("MemTotal: 10 kB\nMemAvailable: 10 MB\n", &d));
    assert(!spo_parse_mem("MemAvailable: 10 kB\n", &d));
    assert(!spo_parse_mem("MemFree: 1024 kB\n", &d));
    assert(spo_parse_number(" 42\n", &d) && d == 42);
    assert(!spo_parse_number("nan", &d));
    assert(!spo_parse_number("1 MHz", &d));
    assert(spo_parse_gpu_load("71@650000000Hz\n", &d) && d == 71);
    assert(spo_parse_gpu_load("42 %\n", &d) && d == 42);
    assert(!spo_parse_gpu_load("101@600Hz", &d));
    assert(!spo_parse_gpu_load("nan", &d));
    assert(!spo_parse_gpu_load("42@badHz", &d));
    assert(!spo_parse_gpu_load("42@1MHz", &d));
}
static void gpu_counters(void) {
    double d = -1;
    uint8_t block[256] = {0};
    uint32_t value = 1234567;
    assert(spo_battery_watts(3471000, -454000, &d) && fabs(d - 1.575834) < 1e-6);
    assert(!spo_battery_watts(3471000, 454000, &d)); /* charging, or an AXP717's raw reading */
    assert(!spo_battery_watts(3471000, 0, &d) && !spo_battery_watts(0, -454000, &d));
    assert(!spo_battery_watts(3471, -454, &d) && !spo_battery_watts(3471000, -454000000, &d));
    assert(spo_gpu_load_percent(325000000, 650, 1000000000, &d) && fabs(d - 50) < 1e-9);
    assert(spo_gpu_load_percent(0, 650, 1000000000, &d) && d == 0);
    assert(spo_gpu_load_percent(900000000, 650, 1000000000, &d) && d == 100);
    assert(spo_gpu_load_percent(50000000, 100, 500000000, &d) && fabs(d - 100) < 1e-9);
    assert(!spo_gpu_load_percent(1, 0, 1000000000, &d));
    assert(!spo_gpu_load_percent(1, NAN, 1000000000, &d));
    assert(!spo_gpu_load_percent(1, 650, 0, &d));
    memcpy(block + 6 * 4, &value, sizeof(value));
    assert(spo_mali_jm_active(block) == value);
    assert(spo_mali_gpu_supported(0x70930000) && !spo_mali_gpu_supported(0x07500000) &&
           !spo_mali_gpu_supported(0));
    assert(!spo_mali_reader_features(13) && !spo_mali_reader_features(26) &&
           spo_mali_reader_features(27) && spo_mali_reader_features(33));
    spo_mali_device = "/nonexistent/mali0";
    assert(!spo_mali_open(spo_mali_device));
    spo_mali_device = "/dev/null";
    assert(!spo_mali_open(spo_mali_device));
    spo_mali_device = "/dev/mali0";
}
static void fixtures(void) {
    static const char *names[] = {"_proc_stat",
                                  "_proc_self_stat",
                                  "_proc_meminfo",
                                  "_sys_class_devfreq_fde60000.gpu_load",
                                  "_sys_class_devfreq_fde60000.gpu_cur_freq",
                                  "_sys_class_thermal_thermal_zone0_temp"};
    size_t i;
    char path[1024], buf[16385];
    uint64_t a, b;
    double value;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        FILE *f;
        size_t n;
        snprintf(path, sizeof(path), "%s/rk3566-spruce/%s", SPO_FIXTURE_DIR, names[i]);
        f = fopen(path, "rb");
        assert(f);
        n = fread(buf, 1, sizeof(buf) - 1, f);
        assert(n && n < sizeof(buf) - 1);
        buf[n] = 0;
        fclose(f);
        if (i == 0)
            assert(spo_parse_cpu(buf, &a, &b) && b >= a);
        else if (i == 1)
            assert(spo_parse_process(buf, &a, &b));
        else if (i == 2)
            assert(spo_parse_mem(buf, &value) && value > 0);
        else if (i == 3)
            assert(spo_parse_gpu_load(buf, &value) && value >= 0 && value <= 100);
        else
            assert(spo_parse_number(buf, &value) && value > 0);
    }
    {
        FILE *f;
        size_t n;
        snprintf(path, sizeof(path), "%s/h700-knulli/_proc_stat", SPO_FIXTURE_DIR);
        f = fopen(path, "rb");
        assert(f);
        n = fread(buf, 1, sizeof(buf) - 1, f);
        assert(n && n < sizeof(buf) - 1);
        buf[n] = 0;
        fclose(f);
        assert(spo_parse_cpu(buf, &a, &b) && b >= a);
        snprintf(path, sizeof(path), "%s/h700-knulli/_proc_self_stat", SPO_FIXTURE_DIR);
        f = fopen(path, "rb");
        assert(f);
        n = fread(buf, 1, sizeof(buf) - 1, f);
        assert(n && n < sizeof(buf) - 1);
        buf[n] = 0;
        fclose(f);
        assert(spo_parse_process(buf, &a, &b));
    }
}
static void maximal_layout(void) {
    uint32_t i;
    spo_id id;
    spo_counter_desc c = {sizeof(c), NULL, "COUNTER", "MiB", 3};
    spo_indicator_desc ind = {sizeof(ind), NULL, "INDICATOR"};
    reset();
    for (i = 0; i < 8; i++) {
        char key[8];
        snprintf(key, sizeof(key), "item%u", i);
        c.key = key;
        ind.key = key;
        assert(spo_register_counter(&c, &id) == SPO_OK);
        assert(spo_counter_set(id, 99999.25) == SPO_OK);
        assert(spo_register_indicator(&ind, &id) == SPO_OK);
        assert(spo_indicator_set(id, 1) == SPO_OK);
    }
    assert(spo_preset_set(4) == SPO_OK);
    for (i = SPO_SYSTEM_CPU; i <= SPO_POWER; i++)
        spo->metrics[i] = (spo_metric){100, spo_now(), 1};
    assert(spo_layout(640, 480) == SPO_OK);
    assert(spo->row_count >= 20 && spo->panel.y >= 8 && spo->panel.y + spo->panel.h <= 472);
    spo->overlay.font_scale = 4;
    assert(spo_layout(640, 480) == SPO_OK && spo->actual_scale <= 2);
    assert(spo_layout(1280, 720) == SPO_OK);
    assert(spo->panel.x >= 8 && spo->panel.x + spo->panel.w <= 1272);
    spo_set_open(1);
    spo->tab = 1;
    spo_menu_home();
    assert(spo_layout(640, 480) == SPO_OK);
    spo_set_open(0);
}
static void malformed_config(void) {
    char path[] = "/tmp/spo-invalid-XXXXXX";
    int fd = mkstemp(path);
    spo_config c = config(path);
    const char *text = "[spo]\nfont_scale=999\ngraph_samples=31\n[port.graphics]\nscale=999\n";
    spo_shutdown();
    assert(fd >= 0);
    assert(write(fd, text, strlen(text)) == (ssize_t)strlen(text));
    close(fd);
    assert(spo_init(&c) == SPO_OK);
    (void)register_setting();
    assert(spo->overlay.font_scale == 2 && spo->overlay.graph_samples == 120 &&
           spo_last_error() == SPO_INVALID);
    spo_shutdown();
    {
        FILE *f = fopen(path, "w");
        assert(f);
        fputs("[spo]\nformat=2\n", f);
        fclose(f);
    }
    assert(spo_init(&c) == SPO_ABI);
    assert(!spo);
    unlink(path);
}
static spo_id register_setting(void) {
    spo_id page, id;
    spo_page_desc p = {sizeof(p), "graphics", "Graphics"};
    spo_option_desc d = {0};
    assert(spo_register_page(&p, &page) == SPO_OK);
    d.struct_size = sizeof(d);
    d.page = page;
    d.type = SPO_INTEGER;
    d.key = "scale";
    d.label = "Scale";
    d.minimum = 50;
    d.maximum = 100;
    d.step = 5;
    d.default_value = 100;
    d.on_change = changed;
    assert(spo_register_option(&d, &id) == SPO_OK);
    return id;
}
static void persistence(void) {
    char path[] = "/tmp/spo-test-XXXXXX";
    int fd = mkstemp(path);
    spo_id id;
    int32_t value;
    spo_config c;
    const char *ini = "[spo]\npreset=3\ncustom=1\nanchor=bottom_right\n[spo.items]\nprocess_cpu="
                      "1\nrss=1\nmem_available=1\nbattery=1\n[port.graphics]\nscale=75\n[future]\nretain=yes\n";
    assert(fd >= 0);
    assert(write(fd, ini, strlen(ini)) == (ssize_t)strlen(ini));
    close(fd);
    spo_shutdown();
    c = config(path);
    assert(spo_init(&c) == SPO_OK);
    change_calls = 0;
    id = register_setting();
    assert(change_calls == 1);
    assert(spo_option_get(id, &value) == SPO_OK && value == 75);
    assert(spo->overlay.anchor == 8 && spo->overlay.items & SPO_BIT(SPO_RSS));
    assert(!(spo->overlay.items & SPO_BIT(SPO_PROCESS_CPU)) && !(spo->overlay.items & SPO_BIT(SPO_RAM_USED)));
    assert(spo->overlay.items & SPO_BIT(SPO_CHARGING));
    reject = 1;
    assert(spo_option_set(id, 80) == SPO_REJECTED);
    reject = 0;
    assert(spo_option_get(id, &value) == SPO_OK && value == 75);
    assert(spo_option_set(id, 81) == SPO_INVALID);
    assert(spo_option_set(id, 80) == SPO_OK);
    assert(spo_config_dirty());
    assert(spo_config_save() == SPO_OK && !spo_config_dirty());
    spo_shutdown();
    assert(spo_init(&c) == SPO_OK);
    id = register_setting();
    assert(spo_option_get(id, &value) == SPO_OK && value == 80);
    {
        FILE *f = fopen(path, "r");
        char buf[4096];
        size_t n;
        assert(f);
        n = fread(buf, 1, sizeof(buf) - 1, f);
        buf[n] = 0;
        fclose(f);
        assert(strstr(buf, "retain=yes"));
    }
    assert(spo_frame(640, 480) == SPO_OK);
    {
        spo_page_desc p = {sizeof(p), "late", "Late"};
        assert(spo_register_page(&p, &id) == SPO_REGISTRATION_CLOSED);
    }
    spo_shutdown();
    unlink(path);
    c = config("/missing-spo-test-dir/settings.ini");
    assert(spo_init(&c) == SPO_OK);
    spo_preset_set(4);
    assert(spo_config_save() == SPO_IO && spo_config_dirty());
}
static void face_buttons(void) {
    char path[] = "/tmp/spo-face-XXXXXX";
    int fd = mkstemp(path);
    spo_config c = config(path);
    spo_menu_row row;
    uint32_t b;
    assert(fd >= 0);
    close(fd);
    spo_shutdown();
    assert(spo_init(&c) == SPO_OK);
    /* Default: nothing changes, for every button number. */
    assert(!spo_face_buttons_swapped());
    for (b = 0; b < 40; b++)
        assert(spo_face_button(b) == b);
    /* The row is the last one on the Overlay tab and takes effect at once. */
    assert(spo_menu_rows() == 7);
    spo_set_open(1);
    spo->cursor = 6;
    spo_menu_describe(6, &row);
    assert(!strcmp(row.label, "Face buttons") && !strcmp(row.value, "As set") &&
           row.kind == SPO_ROW_CHOICE && row.enabled);
    assert(!strcmp(spo_menu_help(6),
                   "Swapped exchanges A and B, X and Y in the game. The menu keeps its buttons."));
    assert(!*spo_menu_help(5));
    spo_menu_button(SPO_RIGHT);
    spo_menu_describe(6, &row);
    assert(!strcmp(row.value, "Swapped") && spo_face_buttons_swapped() && spo->dirty);
    assert(spo_face_button(0) == 1 && spo_face_button(1) == 0);
    assert(spo_face_button(2) == 3 && spo_face_button(3) == 2);
    for (b = 4; b < 40; b++)
        assert(spo_face_button(b) == b);
    for (b = 0; b < 8; b++)
        assert(spo_face_button(spo_face_button(b)) == b);
    /* The menu keeps working on the buttons as the system reports them. */
    spo_menu_button(SPO_LEFT);
    assert(!spo_face_buttons_swapped());
    spo_menu_button(SPO_SOUTH);
    assert(spo_face_buttons_swapped());
    spo_menu_button(SPO_EAST);
    assert(!spo_menu_is_open());
    /* Saved in the port's settings file and read back at the next start. */
    assert(spo_config_save() == SPO_OK);
    spo_shutdown();
    assert(spo_init(&c) == SPO_OK);
    assert(spo_face_buttons_swapped() && spo_face_button(1) == 0);
    spo_shutdown();
    {
        FILE *f = fopen(path, "r");
        char buf[4096];
        size_t n;
        assert(f);
        n = fread(buf, 1, sizeof(buf) - 1, f);
        buf[n] = 0;
        fclose(f);
        assert(strstr(buf, "face_buttons=1"));
    }
    /* Not set in a fresh file; a bad value is reported and ignored. */
    fd = open(path, O_WRONLY | O_TRUNC);
    assert(fd >= 0 && write(fd, "[spo]\nface_buttons=2\n", 21) == 21);
    close(fd);
    assert(spo_init(&c) == SPO_OK);
    assert(!spo_face_buttons_swapped() && spo_last_error() == SPO_INVALID);
    spo_shutdown();
    assert(!spo_face_buttons_swapped() && spo_face_button(0) == 0);
    unlink(path);
    assert(spo_init(&c) == SPO_OK);
}
static void actions(void) {
    spo_id page, id;
    uint32_t count;
    spo_page_desc p = {sizeof(p), "test", "Test"};
    spo_option_desc d = {0};
    reset();
    assert(spo_register_page(&p, &page) == SPO_OK);
    d.struct_size = sizeof(d);
    d.page = page;
    d.key = "run";
    d.label = "Run";
    d.type = SPO_ACTION;
    d.on_action = action;
    d.choice_count = 1;
    assert(spo_register_option(&d, &id) == SPO_INVALID);
    d.choice_count = 0;
    assert(spo_register_option(&d, &id) == SPO_OK);
    assert(!action_calls);
    tap(SPO_GUIDE);
    spo->tab = 2;
    spo_menu_home();
    spo_handle_input(1, SPO_SOUTH, 1);
    spo_handle_input(1, SPO_SOUTH, 1);
    assert(action_calls == 1);
    spo_handle_input(1, SPO_SOUTH, 0);
    spo_input_tick(UINT64_MAX);
    assert(action_calls == 1 && !strcmp(spo->notice, "Ran"));
    assert(spo_notice(NULL) == SPO_INVALID);
    spo->error = SPO_OK;
    spo->notice_at -= SPO_NOTICE_NS;
    assert(spo_layout(640, 480) == SPO_OK);
    count = spo->mesh.count;
    assert(spo_notice("Done") == SPO_OK && !strcmp(spo->notice, "Done"));
    assert(spo_layout(640, 480) == SPO_OK && spo->mesh.count > count);
    spo->notice_at -= SPO_NOTICE_NS;
    assert(spo_layout(640, 480) == SPO_OK && spo->mesh.count == count);
    spo_set_open(0);
}
static void timing(void) {
    uint32_t i;
    reset();
    spo->window_ns = 500000000;
    spo->window_frames = 30;
    spo_numeric_refresh(1000000000);
    assert(fabs(spo->fps - 60) < 0.001);
    spo->window_ns = 500000000;
    spo->window_frames = 120;
    spo_numeric_refresh(2000000000);
    assert(fabs(spo->fps - 240) < 0.001);
    spo->overlay.items |= SPO_BIT(SPO_LOW_1);
    spo->history_count = 512;
    spo->history_serial = 512;
    for (i = 0; i < 512; i++)
        spo->intervals[i] = 10000000;
    spo->intervals[2] = spo->intervals[5] = 30000000;
    spo->window_ns = 500000000;
    spo->window_frames = 50;
    spo_numeric_refresh(3000000000);
    assert(fabs(spo->low_1 - 60) < 0.001);
    spo_reset_timing();
    assert(!spo->history_count && !spo->fps && !spo->last_stamp);
    assert(spo_frame(0, 0) == SPO_OK);
    spo_context_lost();
    assert(spo_frame(640, 480) == SPO_CONTEXT_LOST);
}
static void push_frames(uint64_t ns, int count, int layout) {
    for (int i = 0; i < count; i++) {
        spo_history_push(ns);
        if (layout)
            assert(spo_layout(640, 480) == SPO_OK);
    }
}
static void graph_cache(void) {
    spo_mesh *saved = malloc(sizeof(*saved));
    spo_overlay_settings settings;
    assert(saved);
    reset();
    settings = spo->overlay;
    settings.items = SPO_BIT(SPO_FPS) | SPO_BIT(SPO_GRAPH);
    assert(spo_overlay_set(&settings) == SPO_OK);
    push_frames(10000000, 40, 0);
    spo->graph_range_at = spo_now();
    assert(spo_layout(640, 480) == SPO_OK);
    *saved = spo->mesh;
    spo->intervals[0]++;
    spo->graph_serial = UINT64_MAX;
    assert(spo_layout(640, 480) == SPO_OK);
    assert(saved->count == spo->mesh.count);
    assert(!memcmp(saved->vertices, spo->mesh.vertices, saved->count * sizeof(spo_vertex)));
    spo->intervals[0] = 100000000;
    spo->graph_serial = UINT64_MAX;
    assert(spo_layout(640, 480) == SPO_OK);
    assert(spo->mesh.count == saved->count);
    assert(memcmp(saved->graph_data, spo->mesh.graph_data, sizeof(saved->graph_data)));
    free(saved);
}
static void graph_ring(void) {
    static const uint8_t green[3] = {98, 214, 126};
    reset();
    spo_overlay_settings settings = spo->overlay;
    settings.items = SPO_BIT(SPO_GRAPH);
    assert(spo_overlay_set(&settings) == SPO_OK);
    push_frames(16666000, 120, 0);
    spo->graph_range_at = spo_now();
    assert(spo_layout(640, 480) == SPO_OK);
    uint32_t epoch = spo->mesh.graph_epoch, version = spo->mesh.graph_version;
    uint32_t revision = spo->mesh.revision;
    uint8_t previous[120][4];
    memcpy(previous, spo->mesh.graph_data, sizeof(previous));
    /* A frame near the target reaches about half of the graph height. */
    assert(previous[0][0] >= spo->mesh.graph_scale * 2 / 5 && previous[0][0] <= spo->mesh.graph_scale * 3 / 5);
    assert(spo->mesh.graph_count == 120);
    /* The graph is one colour, and a long frame is only a taller bar. */
    push_frames(25000000, 1, 1);
    assert(spo->mesh.graph_epoch == epoch && spo->mesh.graph_version == version + 1);
    assert(spo->mesh.graph_head == 1 && spo->mesh.revision == revision);
    assert(spo->mesh.graph_data[0][0] > previous[0][0] + 3);
    assert(!memcmp(previous + 1, spo->mesh.graph_data + 1, 119 * 4));
    push_frames(16666000, 600, 1);
    assert(spo->mesh.graph_epoch == epoch);
    for (int i = 0; i < 120; i++)
        assert(!memcmp(spo->mesh.graph_data[i] + 1, green, 3));
    push_frames(UINT64_MAX, 1, 1);
    assert(spo->mesh.graph_data[(spo->mesh.graph_head + 119) % 120][0] == 28);
    settings.font_scale = 3;
    assert(spo_overlay_set(&settings) == SPO_OK);
    assert(spo_layout(640, 480) == SPO_OK);
    assert(spo->mesh.graph_epoch != epoch && spo->mesh.graph_scale == 42);
    assert(spo->mesh.graph_data[0][0] > previous[0][0]);
    spo_reset_timing();
    assert(spo_layout(640, 480) == SPO_OK && !spo->mesh.graph_count);
    for (int i = 0; i < 120; i++)
        assert(!spo->mesh.graph_data[i][0]);
}
static const spo_row *find_row(const char *label) {
    for (uint32_t i = 0; i < spo->row_count; i++)
        if (!strcmp(spo->rows[i].label, label))
            return &spo->rows[i];
    return NULL;
}
static void steady_history(double interval_ms) {
    spo->history_count = spo->history_next = 120;
    spo->history_serial = 120;
    for (int i = 0; i < 120; i++)
        spo->intervals[i] = (uint64_t)(interval_ms * 1e6);
}
static void relayout(void) {
    spo->formatted_at = spo->mesh_formatted_at = 0;
    assert(spo_layout(640, 480) == SPO_OK);
}
static uint64_t clock_ns;
static int worst;
/* Feeds one measured rate every half second, as the overlay measures it. */
static void feed(double fps, int half_seconds) {
    for (int i = 0; i < half_seconds; i++) {
        clock_ns += UINT64_C(500000000);
        spo->fps = fps;
        spo_colours_step(clock_ns);
        if (spo->tone_shown > worst)
            worst = spo->tone_shown;
    }
}
static void colour_changes(void) {
    reset();
    assert(spo->fps_low == 30 && spo->fps_high == 60);
    clock_ns = UINT64_C(1000000000);
    worst = 0;
    /* Nothing is coloured until a colour has held for a second. */
    feed(59.94, 1);
    assert(spo->tone_shown == SPO_TONE_VALUE);
    feed(59.94, 4);
    assert(spo->tone_shown == SPO_TONE_GOOD);
    /* Fixed thresholds: yellow from just under 60, red under 30; 2% short still counts. */
    feed(58.9, 4);
    assert(spo->tone_shown == SPO_TONE_GOOD);
    feed(55, 4);
    assert(spo->tone_shown == SPO_TONE_WARN);
    feed(30, 4);
    assert(spo->tone_shown == SPO_TONE_WARN);
    feed(29.5, 4);
    assert(spo->tone_shown == SPO_TONE_WARN);
    feed(25, 4);
    assert(spo->tone_shown == SPO_TONE_BAD);
    feed(120, 4);
    assert(spo->tone_shown == SPO_TONE_GOOD);
    /* A one-window dip, as when the game changes rate, is never shown. */
    worst = 0;
    feed(59.94, 4);
    for (int round = 0; round < 3; round++) {
        feed(45, 1);
        feed(59.94, 3);
    }
    assert(worst == SPO_TONE_GOOD);
    /* A port that names its target moves both thresholds; 0 restores them. */
    assert(spo_target_fps_set(5) == SPO_INVALID && spo_target_fps_set(2000) == SPO_INVALID);
    assert(spo_target_fps_set(120) == SPO_OK && spo->fps_low == 60 && spo->fps_high == 120);
    feed(59.94, 4);
    assert(spo->tone_shown == SPO_TONE_WARN);
    assert(spo_target_fps_set(30) == SPO_OK && spo->fps_low == 15 && spo->fps_high == 30);
    feed(29.97, 4);
    assert(spo->tone_shown == SPO_TONE_GOOD);
    assert(spo_target_fps_set(0) == SPO_OK && spo->fps_low == 30 && spo->fps_high == 60);
}
static void thresholds_from_config(void) {
    char path[] = "/tmp/spo-fps-XXXXXX";
    int fd = mkstemp(path);
    spo_config c = config(path);
    const char *text = "[spo]\nfps_low=40\nfps_high=90\n";
    spo_shutdown();
    assert(fd >= 0 && write(fd, text, strlen(text)) == (ssize_t)strlen(text));
    close(fd);
    assert(spo_init(&c) == SPO_OK && spo->fps_low == 40 && spo->fps_high == 90);
    assert(spo_target_fps_set(60) == SPO_OK && spo->fps_low == 30);
    assert(spo_target_fps_set(0) == SPO_OK && spo->fps_low == 40 && spo->fps_high == 90);
    spo_shutdown();
    unlink(path);
}
static void colours(void) {
    reset();
    assert(spo_preset_set(4) == SPO_OK);
    for (int i = SPO_SYSTEM_CPU; i <= SPO_POWER; i++)
        spo->metrics[i] = (spo_metric){10, spo_now(), 1};
    steady_history(16.7);
    spo->fps = 59.94;
    spo->frame_ms = 16.7;
    relayout();
    assert(find_row("FPS")->tone[0] == spo->tone_shown);
    assert(find_row("FPS")->tone[1] == SPO_TONE_VALUE && find_row("FPS")->tone[2] == SPO_TONE_VALUE);
    {
        static const double load[] = {59, 60, 89, 90};
        static const int ladder[] = {SPO_TONE_VALUE, SPO_TONE_WARN, SPO_TONE_WARN, SPO_TONE_BAD};
        for (int i = 0; i < 4; i++) {
            spo->metrics[SPO_SYSTEM_CPU].value = spo->metrics[SPO_GPU_LOAD].value = load[i];
            spo->metrics[SPO_TEMPERATURE].value = 95;
            spo->metrics[SPO_BATTERY].value = 3;
            relayout();
            assert(find_row("CPU")->tone[0] == ladder[i] && find_row("GPU")->tone[0] == ladder[i]);
            assert(find_row("CPU")->tone[2] == SPO_TONE_VALUE);
            assert(find_row("BAT")->tone[0] == SPO_TONE_VALUE);
        }
    }
    spo->battery_charging = 1;
    relayout();
    assert(!strcmp(find_row("BAT")->cell[1], "CHG") && find_row("BAT")->tone[1] == SPO_TONE_GOOD);
    spo->battery_charging = 0;
    relayout();
    assert(!strcmp(find_row("BAT")->cell[1], "CHG") && find_row("BAT")->tone[1] == SPO_TONE_DIM);
    spo->metrics[SPO_POWER].value = 1.58;
    relayout();
    assert(!strcmp(find_row("BAT")->cell[2], "1.6 W"));
    assert(find_row("OVERLAY")->tone[0] == SPO_TONE_DIM && !find_row("DRAW") && !find_row("SELF"));
}
static void graph_colour(void) {
    static const uint8_t green[3] = {98, 214, 126};
    uint8_t before[120][4];
    reset();
    spo_overlay_settings settings = spo->overlay;
    settings.items = SPO_BIT(SPO_GRAPH);
    assert(spo_overlay_set(&settings) == SPO_OK);
    push_frames(16666000, 60, 0);
    push_frames(40000000, 1, 0);
    push_frames(16666000, 59, 0);
    spo->graph_range_at = spo_now();
    assert(spo_layout(640, 480) == SPO_OK);
    memcpy(before, spo->mesh.graph_data, sizeof(before));
    for (int i = 0; i < 120; i++)
        assert(!memcmp(before[i] + 1, green, 3));
    /* The target moves the scale and the line, not the colour. */
    assert(spo_target_fps_set(30) == SPO_OK);
    spo->formatted_at = 0;
    assert(spo_layout(640, 480) == SPO_OK);
    for (int i = 0; i < 120; i++) {
        assert(!memcmp(before[i] + 1, spo->mesh.graph_data[i] + 1, 3));
        assert(spo->mesh.graph_data[i][0] < before[i][0]);
    }
}
static void sample_metrics(void) {
    static const double values[SPO_ITEM_COUNT] = {
        [SPO_SYSTEM_CPU] = 3,  [SPO_CPU_CLOCK] = 1512,
        [SPO_GPU_CLOCK] = 360, [SPO_TEMPERATURE] = 42,   [SPO_BATTERY] = 94,
        [SPO_RSS] = 44,        [SPO_RAM_USED] = 796, [SPO_CHARGING] = 1, [SPO_POWER] = 1.6};
    for (int i = SPO_SYSTEM_CPU; i <= SPO_POWER; i++)
        if (i != SPO_GPU_LOAD)
            spo->metrics[i] = (spo_metric){values[i], spo_now(), 1};
    spo->battery_charging = 1;
    spo->fps = 60;
    spo->frame_ms = 16.7;
    steady_history(16.7);
    spo->stats.sample_frames = spo->sampling_stats.sample_frames = 1;
    spo->stats.draw_calls = 1;
    spo->stats.cpu_us_mean = 40;
    spo->stats.wall_us_mean = 78;
    spo->sampling_stats.total_cpu_us_per_frame = 53;
    spo->sampling_stats.cpu_us_per_frame = 13;
}
static void layouts(void) {
    /* Panel areas of the previous layout at the default size, for the same readings. */
    static const int before[] = {0, 2760, 4860, 23184, 51200};
    spo_id id;
    spo_counter_desc counter = {sizeof(counter), "objects", "DRAWS", "", 0};
    spo_indicator_desc indicator = {sizeof(indicator), "shaders", "SHADERS"};
    reset();
    assert(spo_register_counter(&counter, &id) == SPO_OK && spo_counter_set(id, 1) == SPO_OK);
    assert(spo_register_indicator(&indicator, &id) == SPO_OK);
    assert(spo_indicator_set(id, 0) == SPO_OK);
    for (int preset = 1; preset <= 4; preset++) {
        assert(spo_preset_set((uint32_t)preset) == SPO_OK);
        sample_metrics();
        relayout();
        assert(spo->actual_scale == 2 && spo->mesh.font == 2);
        assert(spo->panel.w * spo->panel.h <= before[preset] * 5 / 4);
        assert(spo->mesh.count % 6 == 0 && spo->mesh.count <= SPO_QUADS * 6);
        for (uint32_t i = 0; i < spo->mesh.count; i++) {
            const spo_vertex *v = &spo->mesh.vertices[i];
            assert(v->x >= 0 && v->x <= 640 && v->y >= 0 && v->y <= 480);
            if (v->u >= 0)
                assert(v->u >= 0 && v->u <= 1 && v->v >= 0 && v->v <= 1);
        }
        assert(preset == 3 ? !!spo->mesh.graph_scale : !spo->mesh.graph_scale || preset == 4);
        if (preset == 1)
            assert(spo->row_count == 1 && !strcmp(spo->rows[0].label, "FPS") &&
                   !spo->rows[0].cell[1][0]);
        if (preset == 2)
            assert(spo->row_count == 1 && !strcmp(spo->rows[0].cell[0], "60.0") &&
                   !strcmp(spo->rows[0].cell[1], "16.7 ms"));
        if (preset == 3)
            assert(find_row("FPS") && find_row("CPU") && !find_row("RAM") && !find_row("PROC") &&
                   !strcmp(find_row("CPU")->cell[0], "3%") && !find_row("CPU")->cell[1][0]);
        if (preset == 4) {
            assert(!strcmp(find_row("CPU")->cell[0], "3%") &&
                   !strcmp(find_row("CPU")->cell[1], "1512 MHz") &&
                   !strcmp(find_row("CPU")->cell[2], "42 C"));
            assert(!strcmp(find_row("GPU")->cell[1], "360 MHz") && !find_row("GPU")->cell[0][0]);
            assert(!strcmp(find_row("PROC")->cell[0], "44 MB"));
            assert(!strcmp(find_row("RAM")->cell[0], "796 MB"));
            /* MangoHud's order: GPU, CPU, RAM, PROC, BAT, then FPS, with the graph under it. */
            assert(find_row("GPU") < find_row("CPU") && find_row("CPU") < find_row("RAM") &&
                   find_row("RAM") < find_row("PROC") && find_row("PROC") < find_row("BAT") &&
                   find_row("BAT") < find_row("FPS") && find_row("FPS") < find_row("OVERLAY"));
            assert(spo->header_rows == (uint32_t)(find_row("FPS") - spo->rows) + 1);
            assert(!strcmp(find_row("BAT")->cell[0], "94%") &&
                   !strcmp(find_row("BAT")->cell[1], "CHG"));
            assert(!strcmp(find_row("DRAWS")->cell[0], "1") &&
                   !strcmp(find_row("SHADERS")->cell[0], "OFF"));
            assert(!strcmp(find_row("OVERLAY")->cell[0], "91 us"));
            assert(!strcmp(find_row("FPS")->cell[2], "-- low"));
        }
    }
    /* Fixed-width fields keep the panel still while the digits change. */
    assert(spo_preset_set(2) == SPO_OK);
    sample_metrics();
    spo->fps = 9.9;
    spo->frame_ms = 101.0;
    relayout();
    {
        int width = spo->panel.w;
        spo->fps = 120.0;
        spo->frame_ms = 8.3;
        relayout();
        assert(spo->panel.w == width);
        spo->fps = 60.0;
        spo->frame_ms = 16.7;
        relayout();
        assert(spo->panel.w == width);
    }
    /* Each size draws with its own font and falls back when it does not fit. */
    assert(spo_preset_set(4) == SPO_OK);
    sample_metrics();
    for (uint32_t size = 1; size <= 3; size++) {
        spo->overlay.font_scale = size;
        relayout();
        assert(spo->mesh.font == spo->actual_scale && spo->actual_scale <= size);
        assert(spo->panel.x >= 8 && spo->panel.x + spo->panel.w <= 632);
    }
    assert(spo->actual_scale == 3 || spo->panel.h > 464);
}
static void menu_layout(void) {
    reset();
    spo_set_open(1);
    for (int tab = 0; tab < spo_menu_tabs(); tab++) {
        spo->tab = tab;
        spo_menu_home();
        assert(spo_layout(640, 480) == SPO_OK && spo->mesh.font == 2);
        assert(spo->panel.x >= 8 && spo->panel.x + spo->panel.w <= 632);
        assert(spo->panel.y >= 8 && spo->panel.y + spo->panel.h <= 472);
        assert(spo_layout(1280, 720) == SPO_OK && spo->mesh.font == 3);
    }
    spo_set_open(0);
}
static struct {
    int available, live, routed_calls, submits, nulls, closes;
    uint32_t width, height, last_count;
} fake;
static int fake_available(void) {
    return fake.available;
}
static int fake_routed(int show, uint32_t *w, uint32_t *h) {
    fake.routed_calls++;
    if (!fake.live || !show)
        return fake.live;
    *w = fake.width;
    *h = fake.height;
    return 1;
}
static void fake_submit(const spo_mesh *mesh) {
    if (!mesh) {
        fake.nulls++;
        return;
    }
    fake.submits++;
    fake.last_count = mesh->count;
}
static void fake_close(void) {
    fake.closes++;
}
static const spo_sink fake_sink = {fake_available, fake_routed, fake_submit, fake_close};
static int point(uint32_t phase, int x, int y) {
    return spo_ui_pointer(phase, x, y);
}
static void tap_at(int x, int y) {
    assert(point(SPO_TOUCH_DOWN, x, y) == 1);
    assert(point(SPO_TOUCH_UP, x, y) == 1);
}
static void second_screen(void) {
    char path[] = "/tmp/spo-screen-XXXXXX";
    int fd = mkstemp(path);
    spo_config c = config(path);
    spo_menu_row row;
    assert(fd >= 0);
    close(fd);
    spo_shutdown();
    assert(spo_init(&c) == SPO_OK);
    /* No sink: one tab row fewer, nothing routed. */
    assert(spo_menu_rows() == 7);
    memset(&fake, 0, sizeof(fake));
    spo_sink_set(&fake_sink);
    assert(spo_menu_rows() == 7);
    fake.available = 1;
    assert(spo_menu_rows() == 8);
    /* The HUD is laid out for the second screen and handed over, not drawn here. */
    fake.live = 1;
    fake.width = 640;
    fake.height = 480;
    spo_preset_set(1);
    assert(spo_frame(1280, 720) == SPO_OK);
    assert(spo->routed && fake.submits == 1 && fake.last_count > 0);
    assert(spo->mesh_width == 640 && spo->mesh_height == 480);
    spo_preset_set(0);
    assert(spo_frame(1280, 720) == SPO_OK && fake.submits == 2 && fake.last_count == 0);
    /* The window is not ready yet: the HUD stays on the game screen at the game's size. */
    fake.live = 0;
    spo_preset_set(1);
    assert(spo_frame(1280, 720) == SPO_OK);
    assert(!spo->routed && fake.nulls == 1 && spo->mesh_width == 1280);
    fake.live = 1;
    assert(spo_frame(1280, 720) == SPO_OK && spo->routed);
    /* Menu: the setting is a row on the Overlay tab and switches the HUD back. */
    spo_set_open(1);
    spo->cursor = 6;
    spo_menu_describe(6, &row);
    assert(!strcmp(row.label, "Screen") && !strcmp(row.value, "Second") && row.kind == SPO_ROW_CHOICE);
    spo_menu_button(SPO_RIGHT);
    spo_menu_describe(6, &row);
    assert(!strcmp(row.value, "Game") && spo->screen_mode == 1 && spo->dirty);
    fake.routed_calls = 0;
    assert(spo_frame(640, 480) == SPO_OK);
    assert(!spo->routed && fake.routed_calls == 0 && fake.nulls == 2);
    spo_menu_button(SPO_LEFT);
    assert(spo->screen_mode == 0);
    spo_menu_button(SPO_RIGHT);
    spo_set_open(0);
    assert(spo_config_save() == SPO_OK);
    spo_shutdown();
    assert(fake.closes == 1);
    assert(spo_init(&c) == SPO_OK && spo->screen_mode == 1);
    spo_shutdown();
    unlink(path);
}
static void touch_menu(void) {
    spo_config c = config(NULL);
    const spo_hit *h;
    spo_menu_row row;
    spo_shutdown();
    assert(spo_init(&c) == SPO_OK);
    memset(&fake, 0, sizeof(fake));
    spo_sink_set(&fake_sink);
    fake.available = fake.live = 1;
    fake.width = 640;
    fake.height = 480;
    assert(point(SPO_TOUCH_DOWN, 10, 10) == 0);
    spo_set_open(1);
    assert(spo_frame(1280, 720) == SPO_OK);
    h = &spo->hit;
    assert(h->valid && h->tabs >= 2 && h->rowh > 0 && spo->panel.x + spo->panel.w <= 640);
    /* A tab. */
    tap_at(h->tab[1].x + 2, h->tab[1].y + 2);
    assert(spo->tab == h->tab_index[1] && spo->tab == 1);
    spo_frame(1280, 720);
    /* Show tab: a toggle row acts on the first tap. */
    h = &spo->hit;
    spo_menu_describe(1, &row);
    assert(row.kind == SPO_ROW_TOGGLE);
    {
        uint32_t before = spo->overlay.items;
        tap_at(h->rows_x + 20, h->rows_y + h->rowh + 2);
        assert(spo->cursor == 1 && spo->overlay.items != before);
    }
    /* A drag scrolls instead of tapping. */
    {
        uint32_t before = spo->overlay.items;
        assert(spo_menu_rows() > SPO_MENU_ROWS && spo->scroll == 0);
        point(SPO_TOUCH_DOWN, h->rows_x + 20, h->rows_y + 6 * h->rowh);
        point(SPO_TOUCH_MOVE, h->rows_x + 20, h->rows_y + 3 * h->rowh);
        point(SPO_TOUCH_UP, h->rows_x + 20, h->rows_y + 3 * h->rowh);
        assert(spo->scroll == 3 && spo->overlay.items == before);
    }
    /* Overlay tab: first tap selects a choice row, the next changes it by half. */
    spo->tab = 0;
    spo_menu_home();
    spo_frame(1280, 720);
    h = &spo->hit;
    tap_at(h->rows_x + 20, h->rows_y + 3 * h->rowh + 2);
    assert(spo->cursor == 3);
    {
        uint32_t before = spo->overlay.background_opacity;
        tap_at(h->rows_x + h->rows_w - 20, h->rows_y + 3 * h->rowh + 2);
        assert(spo->overlay.background_opacity == before + 5);
        tap_at(h->rows_x + 20, h->rows_y + 3 * h->rowh + 2);
        assert(spo->overlay.background_opacity == before);
    }
    /* Outside the panel closes the menu. */
    tap_at(1, 1);
    assert(!spo_menu_is_open());
    spo_shutdown();
}
static void signature(void) {
    spo_config c = config(NULL);
    spo_shutdown();
    c.port_author = "Someone";
    assert(spo_init(&c) == SPO_OK);
    assert(spo_frame(640, 480) == SPO_OK && spo->mesh.count > 0);
    spo->signature_from = spo_now() - UINT64_C(6000000000);
    assert(spo_frame(640, 480) == SPO_OK && spo->mesh.count == 0);
    spo_shutdown();
    c.struct_size = offsetof(spo_config, port_author);
    assert(spo_init(&c) == SPO_OK && !spo->author[0]);
    assert(spo_frame(640, 480) == SPO_OK && spo->mesh.count == 0);
    spo_shutdown();
}
int main(void) {
    input();
    snapshots();
    menu_navigation();
    glyph_atlas();
    anchors();
    presets();
    parsers();
    gpu_counters();
    fixtures();
    persistence();
    face_buttons();
    actions();
    timing();
    graph_cache();
    graph_ring();
    maximal_layout();
    colours();
    colour_changes();
    thresholds_from_config();
    graph_colour();
    layouts();
    menu_layout();
    second_screen();
    touch_menu();
    malformed_config();
    signature();
    spo_shutdown();
    puts("core: input, anchors, presets, parsers, persistence, callbacks and timing passed");
    return 0;
}
