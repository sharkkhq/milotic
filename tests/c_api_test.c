/* ============================================================================
 * tests/c_api_test.c — Standalone C Verification Suite for libmilotic.a
 *
 * Links directly against Milotic's freestanding ELF64 object (milotic.o /
 * libmilotic.a) via include/milotic.h and verifies every layer from pure C:
 *   1. Deterministic zero-malloc footprint, arena init, multi-instance isolation
 *   2. Embedded default Pantheon CSS + app override + strict UIML/CSS diagnostics
 *   3. 0%-idle tick loop, damage rects, ARGB8888 & RGBA8888 painting + MIT fallbacks
 *   4. HostPolicy (chrome layouts, inner resize, macOS Super primary, no-drag,
 *      Windows backslash paths, rounded CSD corner alpha mask)
 *   5. Interactive widgets (button click, switch toggle, text edit/clipboard,
 *      2D scroll, dynamic tree add/clear, menus, dialogs, file chooser)
 *   6. Optional real GLYF fonts & VPK2 icons when passed as argv[1] / argv[2]
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic.h"

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "  [FAIL] %s (line %d)\n", (msg), __LINE__);       \
            g_fail++;                                                          \
            return;                                                            \
        }                                                                      \
    } while (0)

static void report_suite(const char *name) {
    printf("[PASS] %s\n", name);
    g_pass++;
}

static unsigned char *read_file_opt(const char *path, size_t *out_len) {
    if (!path) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz <= 0) { fclose(f); return NULL; }
    rewind(f);
    unsigned char *buf = (unsigned char *)malloc((size_t)sz);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) { free(buf); return NULL; }
    *out_len = got;
    return buf;
}

static const char *SAMPLE_UIML =
    "<window title=\"Milotic Portable\" width=\"640\" height=\"400\" resizable=\"true\">\n"
    "  <header-bar id=\"hb\">\n"
    "    <button id=\"btn-save\" slot=\"end\" class=\"suggested\" on-click=\"on_save\">Save</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"lbl-title\" class=\"title-2\">OS-Agnostic Milotic</label>\n"
    "    <box class=\"row spaced\">\n"
    "      <switch id=\"sw-dark\" on-toggle=\"on_dark\"/>\n"
    "      <search-field id=\"sf-query\" placeholder=\"Search widgets...\"/>\n"
    "    </box>\n"
    "    <scroll-view id=\"sv-list\" class=\"card\">\n"
    "      <box id=\"dyn-list\" class=\"spaced\">\n"
    "        <label>Item 1</label>\n"
    "      </box>\n"
    "    </scroll-view>\n"
    "  </box>\n"
    "</window>\n";

static const char *APP_CSS =
    "#sv-list { height: 140pt; }\n"
    "#dyn-list { width: 900pt; height: 480pt; }\n";

static void test_lifecycle_and_diagnostics(void) {
    size_t fp = milotic_footprint(NULL);
    CHECK(fp > 65536 && fp < 8 * 1024 * 1024, "reasonable default footprint");

    void *tiny = malloc(128);
    CHECK(milotic_init(tiny, 128, NULL) == NULL, "reject undersized arena");
    free(tiny);

    void *arena = malloc(fp);
    CHECK(arena != NULL, "alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "milotic_init ok");

    size_t css_len = 0;
    const char *def_css = milotic_default_css(&css_len);
    CHECK(def_css != NULL && css_len > 4000, "embedded system.css present");

    milotic_diagnostic_t diag = {0};
    CHECK(milotic_load_default_css(ctx, &diag) == MILOTIC_OK, "load embedded system.css");
    CHECK(milotic_append_css(ctx, APP_CSS, 0, &diag) == MILOTIC_OK, "append app CSS");
    CHECK(milotic_load_uiml(ctx, SAMPLE_UIML, 0, &diag) == MILOTIC_OK, "load UIML");

    /* Strict refusal checks */
    CHECK(milotic_load_uiml(ctx, "<window><marquee>no</marquee></window>", 0, &diag) == MILOTIC_ERR_UNKNOWN_TAG,
          "reject forbidden tag <marquee>");
    CHECK(milotic_append_css(ctx, "box label { color: #000; }", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL,
          "reject descendant CSS selector");

    free(arena);
    report_suite("C1. Zero-Malloc Footprint, Embedded Default CSS & Strict Diagnostics");
}

static void test_host_policy_and_painting(const unsigned char *fonts, size_t fonts_len,
                                          const unsigned char *icons, size_t icons_len) {
    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "init ctx");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "load default css");
    CHECK(milotic_append_css(ctx, APP_CSS, 0, NULL) == MILOTIC_OK, "append css");
    CHECK(milotic_load_uiml(ctx, SAMPLE_UIML, 0, NULL) == MILOTIC_OK, "load uiml");

    if (fonts && fonts_len > 0) {
        CHECK(milotic_load_fonts_glyf(ctx, fonts, fonts_len) == MILOTIC_OK, "load GLYF fonts");
    }
    if (icons && icons_len > 0) {
        CHECK(milotic_load_icons_vpk(ctx, icons, icons_len) == MILOTIC_OK, "load VPK2 icons");
    }

    /* Configure Wayland/macOS-style portable HostPolicy */
    milotic_host_policy_t pol = {0};
    pol.flags = MILOTIC_HOST_SUPER_PRIMARY | MILOTIC_HOST_NO_HEADER_DRAG;
    pol.chrome_layout = MILOTIC_CHROME_START;
    pol.resize_border_pt = 6;
    pol.window_radius_pt = 10;
    pol.path_sep = '\\';
    milotic_set_host_policy(ctx, &pol);

    milotic_host_policy_t got = {0};
    milotic_get_host_policy(ctx, &got);
    CHECK(got.flags == pol.flags && got.chrome_layout == pol.chrome_layout &&
          got.resize_border_pt == 6 && got.window_radius_pt == 10 && got.path_sep == '\\',
          "HostPolicy round-trip");

    uint32_t frame = milotic_tick(ctx, 640, 400, 1000000000ULL);
    CHECK((frame & MILOTIC_FRAME_REDRAW) != 0, "initial tick requests redraw");

    /* Inner-border resize cursor + EVENT_BEGIN_RESIZE at (2, 2) */
    milotic_pointer_move(ctx, 2, 2);
    CHECK(milotic_cursor(ctx) == MILOTIC_CURSOR_RESIZE_NW, "inner resize NW cursor");
    uint32_t evk = milotic_pointer_button(ctx, 2, 2, MILOTIC_BTN_PRIMARY, 1);
    CHECK(evk == MILOTIC_EVENT_BEGIN_RESIZE, "inner resize press emits BEGIN_RESIZE");
    milotic_event_t ev = {0};
    CHECK(milotic_poll_event(ctx, &ev) == 1, "poll BEGIN_RESIZE event");
    CHECK(ev.kind == MILOTIC_EVENT_BEGIN_RESIZE &&
          ev.aux == (MILOTIC_EDGE_TOP | MILOTIC_EDGE_LEFT), "BEGIN_RESIZE aux == TOP|LEFT");

    /* L-shaped corner resize promotion: left strip near top -> NW, bottom strip near right -> SE */
    milotic_pointer_move(ctx, 2, 12);
    CHECK(milotic_cursor(ctx) == MILOTIC_CURSOR_RESIZE_NW, "L-corner (2,12) promotes to NW cursor");
    evk = milotic_pointer_button(ctx, 2, 12, MILOTIC_BTN_PRIMARY, 1);
    CHECK(evk == MILOTIC_EVENT_BEGIN_RESIZE, "L-corner (2,12) emits BEGIN_RESIZE");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.aux == (MILOTIC_EDGE_LEFT | MILOTIC_EDGE_TOP),
          "L-corner (2,12) aux == LEFT|TOP");

    milotic_pointer_move(ctx, 640 - 12, 400 - 2);
    CHECK(milotic_cursor(ctx) == MILOTIC_CURSOR_RESIZE_NW, "L-corner (w-12,h-2) promotes to NW/SE diagonal cursor");
    evk = milotic_pointer_button(ctx, 640 - 12, 400 - 2, MILOTIC_BTN_PRIMARY, 1);
    CHECK(evk == MILOTIC_EVENT_BEGIN_RESIZE, "L-corner (w-12,h-2) emits BEGIN_RESIZE");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.aux == (MILOTIC_EDGE_RIGHT | MILOTIC_EDGE_BOTTOM),
          "L-corner (w-12,h-2) aux == RIGHT|BOTTOM");

    /* Interior point (12, 12) must NOT be a resize edge */
    milotic_pointer_move(ctx, 12, 12);
    uint32_t cur_in = milotic_cursor(ctx);
    CHECK(cur_in < MILOTIC_CURSOR_RESIZE_EW || cur_in > MILOTIC_CURSOR_RESIZE_NE,
          "interior (12,12) is not a resize cursor");
    CHECK(milotic_pointer_button(ctx, 12, 12, MILOTIC_BTN_PRIMARY, 1) != MILOTIC_EVENT_BEGIN_RESIZE,
          "interior (12,12) does not emit BEGIN_RESIZE");
    milotic_pointer_button(ctx, 12, 12, MILOTIC_BTN_PRIMARY, 0);
    while (milotic_poll_event(ctx, &ev) == 1) {}

    /* HOST_NO_HEADER_DRAG suppresses EVENT_BEGIN_MOVE on HeaderBar click */
    CHECK(milotic_pointer_button(ctx, 320, 20, MILOTIC_BTN_PRIMARY, 1) == MILOTIC_EVENT_NONE,
          "NO_HEADER_DRAG suppresses BEGIN_MOVE");

    /* Paint ARGB8888 with corner mask (window_radius_pt == 10) */
    uint32_t *fb = (uint32_t *)malloc(640u * 400u * sizeof(uint32_t));
    CHECK(fb != NULL, "alloc fb");
    memset(fb, 0xFF, 640u * 400u * sizeof(uint32_t));

    uint32_t painted = milotic_paint(ctx, fb, 640, 400, 640);
    CHECK(painted >= 1, "milotic_paint painted frame");
    CHECK(fb[0] == 0x00000000u, "corner (0,0) alpha-masked to 0");
    CHECK((fb[200 * 640 + 320] >> 24) == 0xFFu, "center pixel opaque");

    /* Paint RGBA8888 channel swizzle verification in Dark/Blue theme */
    milotic_set_appearance(ctx, MILOTIC_THEME_DARK, MILOTIC_ACCENT_BLUE, 0);
    milotic_tick(ctx, 640, 400, 1016000000ULL);
    uint32_t *fb_rgba = (uint32_t *)malloc(640u * 400u * sizeof(uint32_t));
    CHECK(fb_rgba != NULL, "alloc fb_rgba");
    CHECK(milotic_paint_rgba(ctx, fb_rgba, 640, 400, 640) >= 1, "milotic_paint_rgba ok");
    CHECK(fb_rgba[0] == 0x00000000u, "RGBA corner (0,0) alpha-masked");
    CHECK((fb_rgba[200 * 640 + 320] >> 24) == 0xFFu, "RGBA center pixel opaque");

    /* Verify procedural MIT icon fallback works cleanly with icons_pack == NULL */
    milotic_load_icons_vpk(ctx, NULL, 0);
    milotic_dialog_open(ctx, "Delete File?", "This cannot be undone.", "Delete", "Cancel", 1);
    milotic_tick(ctx, 640, 400, 1032000000ULL);
    CHECK(milotic_paint(ctx, fb, 640, 400, 640) >= 1, "paint dialog with procedural icon fallback");
    milotic_dialog_dismiss(ctx);

    free(fb_rgba);
    free(fb);
    free(arena);
    report_suite("C2. HostPolicy, Inner Resize, Corner Alpha Mask, ARGB/RGBA & MIT Fallbacks");
}

static void test_interactions_dynamic_and_multi_instance(void) {
    size_t fp = milotic_footprint(NULL);
    void *a1 = malloc(fp);
    void *a2 = malloc(fp);
    milotic_ctx_t *c1 = milotic_init(a1, fp, NULL);
    milotic_ctx_t *c2 = milotic_init(a2, fp, NULL);
    CHECK(c1 != NULL && c2 != NULL && c1 != c2, "two independent contexts");

    CHECK(milotic_load_default_css(c1, NULL) == MILOTIC_OK, "c1 css");
    CHECK(milotic_append_css(c1, APP_CSS, 0, NULL) == MILOTIC_OK, "c1 app css");
    CHECK(milotic_load_uiml(c1, SAMPLE_UIML, 0, NULL) == MILOTIC_OK, "c1 uiml");

    CHECK(milotic_load_default_css(c2, NULL) == MILOTIC_OK, "c2 css");
    CHECK(milotic_load_uiml(c2, "<window title=\"Second\"><label id=\"only-c2\">Hi</label></window>", 0, NULL) == MILOTIC_OK, "c2 uiml");

    CHECK(milotic_find(c1, "only-c2", 0) < 0 && milotic_find(c2, "only-c2", 0) >= 0,
          "complete isolation between contexts");

    milotic_set_reduce_motion(c1, 1);
    milotic_tick(c1, 640, 400, 2000000000ULL);

    /* TextField typing + macOS Cmd+C clipboard copy + paste */
    milotic_host_policy_t mac_pol = {0};
    mac_pol.flags = MILOTIC_HOST_SUPER_PRIMARY;
    mac_pol.path_sep = '\\';
    milotic_set_host_policy(c1, &mac_pol);

    int32_t sf = milotic_find(c1, "sf-query", 0);
    CHECK(sf >= 0, "find #sf-query");
    milotic_focus(c1, sf);
    CHECK(milotic_paste_utf8(c1, "Milotic!", 0) == MILOTIC_EVENT_INPUT, "paste into SearchField");

    uint32_t vlen = 0;
    const char *vptr = milotic_get_text_value(c1, sf, &vlen);
    CHECK(vptr != NULL && vlen == 8 && memcmp(vptr, "Milotic!", 8) == 0, "read back text value");

    CHECK(milotic_key(c1, MILOTIC_HID_C, 0, MILOTIC_MOD_SUPER, 1) == MILOTIC_EVENT_CLIPBOARD_COPY,
          "Super+C triggers CLIPBOARD_COPY");
    milotic_event_t ev = {0};
    CHECK(milotic_poll_event(c1, &ev) == 1, "poll CLIPBOARD_COPY");
    CHECK(ev.text_ptr != NULL && ev.text_len == 8 && memcmp(ev.text_ptr, "Milotic!", 8) == 0,
          "clipboard slice matches");

    /* 2D scrolling (both vertical and horizontal) */
    CHECK(milotic_scroll(c1, 200, 260, 120, 120) == 1, "2D on_scroll handled");

    /* Dynamic tree mutation (add_node, set_text, clear_children) */
    int32_t list = milotic_find(c1, "dyn-list", 0);
    CHECK(list >= 0, "find #dyn-list");
    CHECK(milotic_clear_children(c1, list) == MILOTIC_OK, "clear_children");
    for (int i = 0; i < 10; i++) {
        int32_t row = milotic_add_node(c1, list, MILOTIC_TAG_LABEL);
        CHECK(row >= 0, "add_node label");
        CHECK(milotic_set_text(c1, row, "Dynamic Row", 0) == MILOTIC_OK, "set_text on dynamic node");
    }

    /* Windows FileChooser path normalization + entry population */
    milotic_chooser_open(c1, MILOTIC_CHOOSER_OPEN, "C:\\Projects\\milotic", 0, "readme.md", 0);
    CHECK(milotic_chooser_add_entry(c1, "src", 0, 1) == 1, "chooser add dir");
    CHECK(milotic_chooser_add_entry(c1, "milotic.h", 0, 0) == 1, "chooser add file");
    milotic_chooser_dismiss(c1);

    /* Context menu build + dismiss */
    milotic_menu_begin(c1, 100, 100);
    milotic_menu_add_item(c1, "Open", 0, "on_open", 0, 0);
    milotic_menu_add_item(c1, NULL, 0, NULL, 0, MILOTIC_MENU_FLAG_SEPARATOR);
    milotic_menu_add_item(c1, "Delete", 0, "on_del", 0, MILOTIC_MENU_FLAG_DESTRUCTIVE);
    milotic_menu_finish(c1);
    milotic_menu_dismiss(c1);

    /* 0%-idle check when reduce_motion == 1 and overlays dismissed */
    milotic_tick(c1, 640, 400, 3000000000ULL);
    CHECK(milotic_next_anim_delay_ns(c1, 3000000000ULL) == 0, "0%-idle delay == 0 when idle");

    free(a2);
    free(a1);
    report_suite("C3. Interactions, Super+C Clipboard, 2D Scroll, Dynamic Tree, Overlays & Isolation");
}

static int click_hits_center(milotic_ctx_t *ctx, int32_t x, int32_t y) {
    milotic_event_t ev = {0};
    while (milotic_poll_event(ctx, &ev)) {}
    milotic_pointer_button(ctx, x, y, 1u, 1u);
    milotic_pointer_button(ctx, x, y, 1u, 0u);
    int hit = 0;
    while (milotic_poll_event(ctx, &ev)) {
        if (ev.kind == MILOTIC_EVENT_CLICK && ev.handler_ptr != NULL &&
            ev.handler_len == 10 && memcmp(ev.handler_ptr, "hit_center", 10) == 0) {
            hit = 1;
        }
    }
    return hit;
}

static void test_header_centering_and_surface_gradients(void) {
    static const char *HDR_UIML =
        "<window title=\"Center Test\" width=\"900\" height=\"400\" resizable=\"true\">\n"
        "  <header-bar id=\"hb\">\n"
        "    <button id=\"b-left\" slot=\"start\">Wide Left Control</button>\n"
        "    <button id=\"b-center\" slot=\"center\" on-click=\"hit_center\">Center</button>\n"
        "  </header-bar>\n"
        "  <box id=\"body-row\" class=\"row\">\n"
        "    <box id=\"side\" class=\"sidebar\"/>\n"
        "    <box class=\"content-area\">\n"
        "      <box id=\"crd\" class=\"card\"/>\n"
        "    </box>\n"
        "  </box>\n"
        "</window>\n";
    static const char *HDR_CSS_BASE =
        "#b-left { width: 160pt; }\n"
        "#b-center { grow: 1; max-width: 300pt; }\n"
        "#body-row { grow: 1; align: stretch; }\n"
        "#side { width: 160pt; }\n"
        "#crd { height: 120pt; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c4 init");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c4 default css");
    CHECK(milotic_append_css(ctx, HDR_CSS_BASE, 0, NULL) == MILOTIC_OK, "c4 base css");
    CHECK(milotic_load_uiml(ctx, HDR_UIML, 0, NULL) == MILOTIC_OK, "c4 uiml");
    milotic_set_reduce_motion(ctx, 1);

    /* 1. Default (justify: center) on 900pt window: bar_mid=450 -> #b-center at [300, 600] */
    milotic_tick(ctx, 900, 400, 1000000000ULL);
    CHECK(click_hits_center(ctx, 315, 22) == 1, "default center: x=315 inside [300,600]");
    CHECK(click_hits_center(ctx, 585, 22) == 1, "default center: x=585 inside [300,600]");
    CHECK(click_hits_center(ctx, 250, 22) == 0, "default center: x=250 outside left of [300,600]");
    CHECK(click_hits_center(ctx, 640, 22) == 0, "default center: x=640 outside right of [300,600]");

    /* 2. Smooth collision clamp on narrow 560pt window: left_x~210 -> #b-center clamped to [210, 510] */
    milotic_tick(ctx, 560, 400, 1016000000ULL);
    CHECK(click_hits_center(ctx, 225, 22) == 1, "narrow smooth clamp: x=225 hits clamped center");
    CHECK(click_hits_center(ctx, 495, 22) == 1, "narrow smooth clamp: x=495 hits clamped center");

    /* 3. Per-app override: header-bar { justify: start; } -> flush at left_x (~210..510) */
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c4 reload css for start");
    CHECK(milotic_append_css(ctx, HDR_CSS_BASE, 0, NULL) == MILOTIC_OK, "c4 base css for start");
    CHECK(milotic_append_css(ctx, "header-bar { justify: start; }\n", 0, NULL) == MILOTIC_OK, "c4 justify:start");
    milotic_tick(ctx, 900, 400, 1032000000ULL);
    CHECK(click_hits_center(ctx, 225, 22) == 1, "justify:start: x=225 hits flush-left center");
    CHECK(click_hits_center(ctx, 550, 22) == 0, "justify:start: x=550 outside flush-left center");

    /* 4. Per-app override: header-bar { justify: between; } -> gap-centered in [210, 856] (~383..683) */
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c4 reload css for between");
    CHECK(milotic_append_css(ctx, HDR_CSS_BASE, 0, NULL) == MILOTIC_OK, "c4 base css for between");
    CHECK(milotic_append_css(ctx, "header-bar { justify: between; }\n", 0, NULL) == MILOTIC_OK, "c4 justify:between");
    milotic_tick(ctx, 900, 400, 1048000000ULL);
    CHECK(click_hits_center(ctx, 650, 22) == 1, "justify:between: x=650 hits gap-centered child");
    CHECK(click_hits_center(ctx, 320, 22) == 0, "justify:between: x=320 left of gap-centered child");

    /* 5. Light & Dark vertical surface gradients (Header, Window, Sidebar, Card) */
    uint32_t *fb = (uint32_t *)malloc(900u * 400u * sizeof(uint32_t));
    CHECK(fb != NULL, "c4 fb alloc");
    milotic_set_appearance(ctx, MILOTIC_THEME_LIGHT, MILOTIC_ACCENT_BLUE, 0);
    milotic_tick(ctx, 900, 400, 1064000000ULL);
    CHECK(milotic_paint(ctx, fb, 900, 400, 900) >= 1, "c4 paint light");

    uint32_t hdr_top_r = (fb[3 * 900 + 760] >> 16) & 0xFFu;
    uint32_t hdr_bot_r = (fb[40 * 900 + 760] >> 16) & 0xFFu;
    CHECK(hdr_top_r > hdr_bot_r && hdr_top_r >= 0xF0u && hdr_bot_r <= 0xEAu,
          "light header vertical gradient 0xF4F5F8 -> 0xE4E6EC");

    uint32_t win_top_r = (fb[50 * 900 + 885] >> 16) & 0xFFu;
    uint32_t win_bot_r = (fb[390 * 900 + 885] >> 16) & 0xFFu;
    CHECK(win_top_r > win_bot_r && win_top_r >= 0xF5u && win_bot_r <= 0xF2u,
          "light window vertical gradient 0xF7F8FA -> 0xEFF1F5");

    uint32_t side_top_r = (fb[55 * 900 + 80] >> 16) & 0xFFu;
    uint32_t side_bot_r = (fb[385 * 900 + 80] >> 16) & 0xFFu;
    CHECK(side_top_r > side_bot_r && side_top_r >= 0xEAu && side_bot_r <= 0xE7u,
          "light sidebar vertical gradient 0xECEEF3 -> 0xE4E7ED");

    uint32_t card_top_r = (fb[68 * 900 + 400] >> 16) & 0xFFu;
    uint32_t card_bot_r = (fb[175 * 900 + 400] >> 16) & 0xFFu;
    CHECK(card_top_r >= card_bot_r && card_top_r >= 0xFDu && card_bot_r >= 0xF8u,
          "light card vertical gradient 0xFFFFFF -> 0xFAFBFD");

    milotic_set_appearance(ctx, MILOTIC_THEME_DARK, MILOTIC_ACCENT_BLUE, 0);
    milotic_tick(ctx, 900, 400, 1080000000ULL);
    CHECK(milotic_paint(ctx, fb, 900, 400, 900) >= 1, "c4 paint dark");

    uint32_t dwin_top_r = (fb[50 * 900 + 885] >> 16) & 0xFFu;
    uint32_t dwin_bot_r = (fb[390 * 900 + 885] >> 16) & 0xFFu;
    CHECK(dwin_top_r > dwin_bot_r && dwin_top_r <= 0x3Au && dwin_bot_r <= 0x32u,
          "dark window vertical gradient 0x363636 -> 0x2E2E2E");

    free(fb);
    free(arena);
    report_suite("C4. HeaderBar True Full-Bar Centering, Justify Overrides & Surface Gradients");
}

static void test_framed_tilted_media_slots(void) {
    CHECK(sizeof(milotic_media_slot_t) == 32, "milotic_media_slot_t ABI size == 32 bytes");

    static const char *PHOTO_UIML =
        "<window title=\"Darkroom Prints\" width=\"480\" height=\"300\">\n"
        "  <box id=\"stage\" class=\"row\">\n"
        "    <button id=\"tile-a\" class=\"flat\"><vector id=\"photo-a\"/></button>\n"
        "    <vector id=\"photo-b\"/>\n"
        "    <vector id=\"photo-tiny\"/>\n"
        "    <vector id=\"photo-clip\"/>\n"
        "  </box>\n"
        "</window>\n";
    static const char *PHOTO_CSS =
        "#stage { background: #707070; padding: 20pt; gap: 16pt; grow: 1; align: start; }\n"
        "#tile-a { padding: 0pt; }\n"
        "#photo-a { width: 140pt; height: 110pt; }\n"
        "#photo-b { width: 140pt; height: 110pt; }\n"
        "#photo-tiny { width: 6pt; height: 6pt; }\n"
        "#photo-clip { width: 12pt; height: 4pt; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "c5 alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c5 init ctx");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c5 default css");
    CHECK(milotic_append_css(ctx, PHOTO_CSS, 0, NULL) == MILOTIC_OK, "c5 photo css");
    CHECK(milotic_load_uiml(ctx, PHOTO_UIML, 0, NULL) == MILOTIC_OK, "c5 uiml");
    milotic_set_reduce_motion(ctx, 1);
    milotic_set_appearance(ctx, MILOTIC_THEME_LIGHT, MILOTIC_ACCENT_BLUE, 0);

    int32_t id_a = milotic_find(ctx, "photo-a", 0);
    int32_t id_b = milotic_find(ctx, "photo-b", 0);
    int32_t id_tiny = milotic_find(ctx, "photo-tiny", 0);
    int32_t id_clip = milotic_find(ctx, "photo-clip", 0);
    CHECK(id_a >= 0 && id_b >= 0 && id_tiny >= 0 && id_clip >= 0, "c5 find photo nodes");

    /* 32x24 vivid crimson premultiplied ARGB8888 test image */
    uint32_t img[32 * 24];
    for (int i = 0; i < 32 * 24; i++) {
        img[i] = 0xFFD82020u;
    }

    milotic_media_slot_t slots[4];
    memset(slots, 0, sizeof(slots));
    slots[0].node_id    = id_a;
    slots[0].kind       = MILOTIC_MEDIA_SLOT_RGBA;
    slots[0].fit_mode   = MILOTIC_MEDIA_FIT_CONTAIN | MILOTIC_MEDIA_FIT_FLAG_FRAMED;
    slots[0].tilt_deg10 = -27; /* -2.7 deg */
    slots[0].w          = 32;
    slots[0].h          = 24;
    slots[0].data       = (const uint8_t *)img;
    slots[0].len        = sizeof(img);

    slots[1]            = slots[0];
    slots[1].node_id    = id_b;
    slots[1].tilt_deg10 = 19;  /* +1.9 deg */

    slots[2]            = slots[0];
    slots[2].node_id    = id_tiny;
    slots[2].tilt_deg10 = 450;

    slots[3]            = slots[0];
    slots[3].node_id    = id_clip;
    slots[3].tilt_deg10 = -450;

    milotic_set_media_slots(ctx, slots, 4);
    milotic_tick(ctx, 480, 300, 1000000000ULL);

    uint32_t *fb1 = (uint32_t *)malloc(480u * 300u * sizeof(uint32_t));
    uint32_t *fb2 = (uint32_t *)malloc(480u * 300u * sizeof(uint32_t));
    CHECK(fb1 != NULL && fb2 != NULL, "c5 alloc framebuffers");

    CHECK(milotic_paint(ctx, fb1, 480, 300, 480) >= 1, "c5 paint tilted framed prints");

    /* Scan #photo-a region [20..160, 20..130] and #photo-b region [176..316, 20..130] */
    int a_matte = 0, a_img = 0, a_shadow = 0, a_inner_aa = 0, a_outer_aa = 0;
    int b_matte = 0, b_img = 0, b_shadow = 0, b_inner_aa = 0, b_outer_aa = 0;
    for (int y = 20; y < 130; y++) {
        for (int x = 20; x < 160; x++) {
            uint32_t p = fb1[y * 480 + x];
            uint32_t r = (p >> 16) & 0xFFu, g = (p >> 8) & 0xFFu, b = p & 0xFFu;
            if (r >= 0xD8u && g >= 0xD8u && b >= 0xD8u) a_matte++;
            if (r >= 0xB8u && g <= 0x48u && b <= 0x48u) a_img++;
            if (r < 0x6Au && g < 0x6Au && b < 0x6Au) a_shadow++;
            /* Smooth AA intermediate rose pixels on tilted photo-to-matte boundary */
            if (r >= 0xC0u && g > 0x48u && g < 0xD4u && b > 0x48u && b < 0xD4u) a_inner_aa++;
            /* Smooth AA intermediate neutral pixels on tilted outer keyline/silhouette */
            if (r > 0x76u && r < 0xD4u &&
                (r >= g ? r - g : g - r) <= 4u &&
                (g >= b ? g - b : b - g) <= 4u) a_outer_aa++;
        }
        for (int x = 176; x < 316; x++) {
            uint32_t p = fb1[y * 480 + x];
            uint32_t r = (p >> 16) & 0xFFu, g = (p >> 8) & 0xFFu, b = p & 0xFFu;
            if (r >= 0xD8u && g >= 0xD8u && b >= 0xD8u) b_matte++;
            if (r >= 0xB8u && g <= 0x48u && b <= 0x48u) b_img++;
            if (r < 0x6Au && g < 0x6Au && b < 0x6Au) b_shadow++;
            if (r >= 0xC0u && g > 0x48u && g < 0xD4u && b > 0x48u && b < 0xD4u) b_inner_aa++;
            if (r > 0x76u && r < 0xD4u &&
                (r >= g ? r - g : g - r) <= 4u &&
                (g >= b ? g - b : b - g) <= 4u) b_outer_aa++;
        }
    }
    CHECK(a_matte > 100 && a_img > 1000 && a_shadow > 40, "c5 photo-a (-2.7 deg) has paper matte + photo + drop shadow");
    CHECK(b_matte > 100 && b_img > 1000 && b_shadow > 40, "c5 photo-b (+1.9 deg) has paper matte + photo + drop shadow");
    CHECK(a_inner_aa > 40 && b_inner_aa > 40, "c5 tilted inner photo-to-matte boundary has smooth AA ramp pixels");
    CHECK(a_outer_aa > 40 && b_outer_aa > 40, "c5 tilted outer keyline/silhouette has smooth AA ramp pixels");

    /* Hover #photo-a -> straightens from -2.7 deg to 0 deg */
    milotic_pointer_move(ctx, 90, 75);
    milotic_tick(ctx, 480, 300, 1016000000ULL);
    memcpy(fb2, fb1, 480u * 300u * sizeof(uint32_t));
    CHECK(milotic_paint(ctx, fb2, 480, 300, 480) >= 1, "c5 paint hovered print");

    int diff_a = 0;
    for (int y = 20; y < 130; y++) {
        for (int x = 20; x < 160; x++) {
            if (fb1[y * 480 + x] != fb2[y * 480 + x]) diff_a++;
        }
    }
    CHECK(diff_a > 50, "c5 STATE_HOVER straightens tilted photo-a");

    /* Check #photo-b -> straightens & draws 2pt Blue @accent-500 outer halo */
    milotic_set_checked(ctx, id_b, 1);
    milotic_tick(ctx, 480, 300, 1032000000ULL);
    CHECK(milotic_paint(ctx, fb2, 480, 300, 480) >= 1, "c5 paint checked print");

    int b_halo = 0;
    for (int y = 20; y < 130; y++) {
        for (int x = 176; x < 316; x++) {
            uint32_t p = fb2[y * 480 + x];
            uint32_t r = (p >> 16) & 0xFFu, b = p & 0xFFu;
            if (b > r + 40u) b_halo++;
        }
    }
    CHECK(b_halo > 100, "c5 STATE_CHECKED draws Blue @accent-500 outer selection halo");

    /* Tiny/clipped viewport safety check (zero crash) */
    milotic_tick(ctx, 32, 24, 1048000000ULL);
    CHECK(milotic_paint(ctx, fb2, 32, 24, 32) >= 1, "c5 paint heavily clipped tiny viewport safely");

    /* Reusable 3-Layer Ajar Folder Media Peek Composer */
    CHECK(sizeof(milotic_folder_peek_spec_t) == 56, "milotic_folder_peek_spec_t ABI size == 56 bytes");
    uint32_t img2[32 * 24];
    for (int i = 0; i < 32 * 24; i++) {
        img2[i] = 0xFF2058D8u; /* cobalt blue secondary photo */
    }
    uint32_t peek96[96 * 96];
    memset(peek96, 0xCC, sizeof(peek96));
    milotic_folder_peek_spec_t fspec;
    memset(&fspec, 0, sizeof(fspec));
    fspec.dst_pixels    = peek96;
    fspec.dst_w         = 96;
    fspec.dst_h         = 96;
    fspec.dst_stride_px = 96;
    fspec.dark          = 0;
    fspec.img1_px       = img;
    fspec.img1_w        = 32;
    fspec.img1_h        = 24;
    fspec.img2_px       = img2;
    fspec.img2_w        = 32;
    fspec.img2_h        = 24;
    milotic_compose_folder_peek_rgba(&fspec);

    int gold_flap = 0, peek_red = 0, peek_blue = 0, peek_aa = 0;
    for (int y = 0; y < 96; y++) {
        for (int x = 0; x < 96; x++) {
            uint32_t p = peek96[y * 96 + x];
            uint32_t a = (p >> 24) & 0xFFu;
            uint32_t r = (p >> 16) & 0xFFu, g = (p >> 8) & 0xFFu, b = p & 0xFFu;
            if (a > 0u && a < 255u) peek_aa++;
            if (y >= 40 && a == 255u && r >= 0xD8u && r > g && g > b && b >= 0x78u) gold_flap++;
            if (y < 36 && a == 255u && r >= 0xB8u && g <= 0x48u && b <= 0x48u) peek_red++;
            if (y < 36 && a == 255u && b >= 0xB8u && r <= 0x48u) peek_blue++;
        }
    }
    CHECK(peek96[0] == 0u && peek96[95] == 0u, "c5 folder peek clears transparent corners");
    CHECK(gold_flap > 2000, "c5 folder peek renders warm-gold lowered front pocket flap");
    CHECK(peek_red > 30 && peek_blue > 30, "c5 2-photo folder peek shows both tilted mini-prints peeking above flap");
    CHECK(peek_aa > 100, "c5 folder peek has smooth AA edges");

    /* 1-photo dark mode folder peek + defensive null/zero guards */
    uint32_t peek64[64 * 64];
    fspec.dst_pixels    = peek64;
    fspec.dst_w         = 64;
    fspec.dst_h         = 64;
    fspec.dst_stride_px = 64;
    fspec.dark          = 1;
    fspec.img2_px       = NULL;
    fspec.img2_w        = 0;
    fspec.img2_h        = 0;
    milotic_compose_folder_peek_rgba(&fspec);
    int dark_gold = 0, dark_red = 0;
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            uint32_t p = peek64[y * 64 + x];
            uint32_t a = (p >> 24) & 0xFFu;
            uint32_t r = (p >> 16) & 0xFFu, g = (p >> 8) & 0xFFu, b = p & 0xFFu;
            if (y >= 26 && a == 255u && r >= 0xD8u && r > g && g > b && b >= 0x78u) dark_gold++;
            if (y < 24 && a == 255u && r >= 0xB8u && g <= 0x48u && b <= 0x48u) dark_red++;
        }
    }
    CHECK(dark_gold > 800 && dark_red > 15, "c5 1-photo dark folder peek renders warm-gold flap + tilted photo");

    /* Defensive edge cases: NULL spec, empty photos, zero dims (zero crash) */
    milotic_compose_folder_peek_rgba(NULL);
    fspec.img1_px = NULL;
    fspec.img1_w = 0;
    fspec.img1_h = 0;
    milotic_compose_folder_peek_rgba(&fspec);
    fspec.dst_w = 0;
    milotic_compose_folder_peek_rgba(&fspec);

    free(fb2);
    free(fb1);
    free(arena);
    report_suite("C5. MediaSlot Framed & Tilted Darkroom Prints, Smooth AA & Ajar Folder Peek");
}

static void test_gpu_quad_batch_emission(const unsigned char *fonts, size_t fonts_len) {
    CHECK(sizeof(milotic_quad_instance_t) == 64, "c6 milotic_quad_instance_t ABI size == 64 bytes");

    static const char *GPU_UIML =
        "<window title=\"GPU Quads\" width=\"640\" height=\"400\" resizable=\"true\">\n"
        "  <header-bar id=\"hb\">\n"
        "    <button id=\"btn-ok\" slot=\"end\" class=\"suggested\">Apply</button>\n"
        "  </header-bar>\n"
        "  <box class=\"content-area spaced\">\n"
        "    <box id=\"grad-bar\" class=\"grad-h\"/>\n"
        "    <box class=\"row spaced\">\n"
        "      <icon id=\"ic-home\" name=\"go-home-symbolic\" size=\"16\"/>\n"
        "      <switch id=\"sw-gpu\"/>\n"
        "      <label id=\"lbl-hello\">Hello GPU</label>\n"
        "      <vector id=\"gpu-photo\"/>\n"
        "    </box>\n"
        "    <scroll-view id=\"sv-tall\" class=\"card\">\n"
        "      <box id=\"tall-inner\">\n"
        "        <label id=\"lbl-top\">Visible Top</label>\n"
        "        <box id=\"spacer-huge\"/>\n"
        "        <label id=\"lbl-far\">Far Offscreen Beyond 32767px</label>\n"
        "      </box>\n"
        "    </scroll-view>\n"
        "  </box>\n"
        "</window>\n";

    static const char *GPU_CSS =
        "#grad-bar { height: 24pt; border-radius: 6pt; background: linear-gradient(horizontal, #3689E6, #7A36B1); shadow: 0pt 2pt 6pt rgba(0, 0, 0, 0.25); }\n"
        "#gpu-photo { width: 48pt; height: 36pt; }\n"
        "#sv-tall { height: 120pt; }\n"
        "#spacer-huge { height: 20000pt; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "c6 alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c6 init ctx");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c6 load default css");
    CHECK(milotic_append_css(ctx, GPU_CSS, 0, NULL) == MILOTIC_OK, "c6 append gpu css");
    CHECK(milotic_load_uiml(ctx, GPU_UIML, 0, NULL) == MILOTIC_OK, "c6 load gpu uiml");
    if (fonts && fonts_len > 0) {
        CHECK(milotic_load_fonts_glyf(ctx, fonts, fonts_len) == MILOTIC_OK, "c6 load fonts");
    }

    /* Bind a tilted framed MediaSlot to #gpu-photo to test rotated GPU quad path */
    int32_t photo_id = milotic_find(ctx, "gpu-photo", 0);
    CHECK(photo_id >= 0, "c6 find #gpu-photo");
    uint32_t img[8 * 8];
    for (int i = 0; i < 64; i++) img[i] = 0xFF3388EEu;
    milotic_media_slot_t mslot;
    memset(&mslot, 0, sizeof(mslot));
    mslot.node_id = photo_id;
    mslot.kind = MILOTIC_MEDIA_SLOT_RGBA;
    mslot.fit_mode = MILOTIC_MEDIA_FIT_CONTAIN | MILOTIC_MEDIA_FIT_FLAG_FRAMED;
    mslot.tilt_deg10 = -35;
    mslot.w = 8;
    mslot.h = 8;
    mslot.data = (const uint8_t *)img;
    mslot.len = sizeof(img);
    milotic_set_media_slots(ctx, &mslot, 1);

    /* 2.0x Retina scale pushes #lbl-far beyond 40,000px (> 32767 i16 max!) */
    milotic_set_scale(ctx, MILOTIC_SCALE_2X, 0);
    milotic_tick(ctx, 640, 400, 1000000000ULL);

    milotic_quad_instance_t quads[1024];
    memset(quads, 0, sizeof(quads));
    uint32_t count = 0, overflow = 0;
    uint32_t rc = milotic_paint_quads(ctx, 1280, 800, quads, 1024, &count, &overflow);
    CHECK(rc == 1, "c6 milotic_paint_quads succeeded with NULL CPU surface");
    CHECK(count > 20 && count < 1024 && overflow == 0, "c6 emitted healthy quad batch with zero overflow");

    uint32_t n_rbox = 0, n_shadow = 0, n_glyph = 0, n_tex = 0, n_rot = 0, n_gradh = 0, n_push = 0, n_pop = 0;
    int saw_hello_H = 0;
    for (uint32_t i = 0; i < count; i++) {
        const milotic_quad_instance_t *q = &quads[i];
        /* Every quad's scissor clip must be valid and non-negative within [0, 32767] */
        CHECK(q->clip_x0 >= 0 && q->clip_y0 >= 0 && q->clip_x1 <= 32767 && q->clip_y1 <= 32767,
              "c6 quad clip rect clamped to [0, 32767]");
        CHECK(q->clip_x0 <= q->clip_x1 && q->clip_y0 <= q->clip_y1, "c6 quad clip rect ordered");

        if (q->kind == MILOTIC_QUAD_ROUNDED_BOX) n_rbox++;
        else if (q->kind == MILOTIC_QUAD_SHADOW) n_shadow++;
        else if (q->kind == MILOTIC_QUAD_GLYPH) {
            n_glyph++;
            CHECK(q->tex_id != 0, "c6 glyph quad references glyph atlas tex_id");
            if (q->aux == (uint32_t)'H') saw_hello_H = 1;
            /* #lbl-far at y > 40000px MUST be culled, never emitted or wrapped into i16! */
            CHECK(q->dst_y < 800 && q->dst_y > -100, "c6 offscreen >32767px glyph culled cleanly");
        } else if (q->kind == MILOTIC_QUAD_TEXTURED) {
            n_tex++;
            if ((q->flags & MILOTIC_QUAD_FLAG_ROTATED) != 0) n_rot++;
        } else if (q->kind == MILOTIC_QUAD_GRADIENT_H) {
            n_gradh++;
        } else if (q->kind == MILOTIC_QUAD_CLIP_PUSH) {
            n_push++;
        } else if (q->kind == MILOTIC_QUAD_CLIP_POP) {
            n_pop++;
        }
    }

    CHECK(n_rbox > 0, "c6 emitted QUAD_ROUNDED_BOX quads");
    CHECK(n_shadow > 0, "c6 emitted QUAD_SHADOW quads");
    CHECK(n_glyph > 0 && saw_hello_H, "c6 emitted QUAD_GLYPH quads with exact UTF-8 codepoint aux");
    CHECK(n_tex > 0, "c6 emitted QUAD_TEXTURED quads for icons/media");
    CHECK(n_rot >= 1, "c6 emitted rotated QUAD_TEXTURED for tilted photo without CPU pixel loop");
    CHECK(n_gradh == 1, "c6 BG_GRAD_H emitted ONE single QUAD_GRADIENT_H (zero 1px strip slicing)");
    CHECK(n_push > 0 && n_push == n_pop, "c6 QUAD_CLIP_PUSH and QUAD_CLIP_POP strictly balanced");

    /* Bounded overflow check with canary guard words after capacity */
    struct {
        milotic_quad_instance_t buf[8];
        uint32_t canary[4];
    } small_batch;
    memset(&small_batch, 0, sizeof(small_batch));
    small_batch.canary[0] = 0xDEADBEEFu;
    small_batch.canary[1] = 0xCAFEBABEu;
    small_batch.canary[2] = 0x1337C0DEu;
    small_batch.canary[3] = 0xA5A55A5Au;

    uint32_t small_cnt = 0, small_ovf = 0;
    CHECK(milotic_paint_quads(ctx, 1280, 800, small_batch.buf, 8, &small_cnt, &small_ovf) == 1,
          "c6 bounded overflow call succeeds");
    CHECK(small_cnt == 8, "c6 small batch caps count == capacity (8)");
    CHECK(small_ovf == count - 8, "c6 overflow_count == exact dropped quad count");
    CHECK(small_batch.canary[0] == 0xDEADBEEFu && small_batch.canary[1] == 0xCAFEBABEu &&
          small_batch.canary[2] == 0x1337C0DEu && small_batch.canary[3] == 0xA5A55A5Au,
          "c6 zero out-of-bounds writes on quad batch overflow");

    /* Defensive >32767 viewport clamping test */
    uint32_t huge_cnt = 0, huge_ovf = 0;
    CHECK(milotic_paint_quads(ctx, 40000, 40000, quads, 1024, &huge_cnt, &huge_ovf) == 1,
          "c6 >32767 viewport paint succeeds");
    CHECK(huge_cnt > 0 && quads[0].clip_x1 == 32767 && quads[0].clip_y1 == 32767,
          "c6 >32767 clip_x1/clip_y1 saturating-clamped to 32767 (zero i16 wrap)");

    free(arena);
    report_suite("C6. GPU Quad-Batch Emission (NULL Surface, Single-Quad GradH, Clips, >32767px Culling/Clamp & Overflow)");
}

int main(int argc, char **argv) {
    size_t flen = 0, ilen = 0;
    unsigned char *fonts = (argc > 1) ? read_file_opt(argv[1], &flen) : NULL;
    unsigned char *icons = (argc > 2) ? read_file_opt(argv[2], &ilen) : NULL;

    test_lifecycle_and_diagnostics();
    test_host_policy_and_painting(fonts, flen, icons, ilen);
    test_interactions_dynamic_and_multi_instance();
    test_header_centering_and_surface_gradients();
    test_framed_tilted_media_slots();
    test_gpu_quad_batch_emission(fonts, flen);

    free(icons);
    free(fonts);

    printf("[MILOTIC-C-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
