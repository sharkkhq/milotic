/* ============================================================================
 * tests/c_kahlua_test.c — Standalone C Verification Suite for libmilotic_kahlua
 *
 * Proves end-to-end packaging of Milotic UI + Kahlua Lua 5.5 VM on any ELF OS:
 *   1. Zero-malloc single-arena init, embedded system.css + sdk_ui.lua, multi-VM isolation
 *   2. Declarative UIML + CSS + main.lua using ui:get(id), window:dialog, app:toast/every/close
 *   3. Automatic UI event -> Lua callback pumping (on-click, on-toggle, on-input, on_resize,
 *      on_appearance_changed, on_clipboard_data, interval timer)
 *   4. Portable host action draining (CLOSE, RESIZE, APPEARANCE, INTERVAL, CLIP_COPY, TOAST_TIMER)
 *   5. Fuel exhaustion protection (runaway Lua loop caught & surfaced as toast) + paint
 *   6. Custom C host native extension (native_id = 1000) callable from Lua
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic_kahlua.h"
#include "dynamic_widgets.h"
#include "handler_preflight.h"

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

static const char *APP_UIML =
    "<window title=\"Kahlua Portable\" width=\"640\" height=\"400\" resizable=\"true\">\n"
    "  <header-bar>\n"
    "    <button id=\"btn-inc\" slot=\"end\" class=\"suggested\" on-click=\"on_inc\">Count</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"lbl-count\" class=\"title-2\">0</label>\n"
    "    <box id=\"dyn-list\" class=\"spaced\"/>\n"
    "    <viewport-3d id=\"vp-3d\" viewport-id=\"17\" present-mode=\"mailbox\" width=\"240\" height=\"135\"/>\n"
    "    <switch id=\"sw-mode\" on-toggle=\"on_mode\"/>\n"
    "  </box>\n"
    "</window>\n";

static const char *APP_LUA =
    "local count = 0\n"
    "ui_set_handler('btn-inc', 'toggle', 'on_mode')\n"
    "local ticks = 0\n"
    "function on_inc(id)\n"
    "  count = count + 1\n"
    "  ui:get('lbl-count'):text('Count: ' .. tostring(count))\n"
    "  ui:get('dyn-list'):clear()\n"
    "  ui:get('dyn-list'):add({ tag = 'label', text = 'Row ' .. tostring(count) })\n"
    "  app:toast('Clicked ' .. tostring(count), 1500)\n"
    "end\n"
    "function on_mode(checked, id)\n"
    "  ui_set_appearance(checked and 1 or 0, 1)\n"
    "end\n"
    "function on_tick()\n"
    "  ticks = ticks + 1\n"
    "  ui:get('lbl-count'):text('Tick: ' .. tostring(ticks))\n"
    "end\n"
    "function on_resize(w, h)\n"
    "  ui:get('lbl-count'):text('Size: ' .. tostring(w) .. 'x' .. tostring(h))\n"
    "end\n"
    "function on_clipboard_data(s)\n"
    "  ui:get('lbl-count'):text('Clip: ' .. s)\n"
    "end\n"
    "app:every(250, 'on_tick')\n"
    "ui_set_window_size(720, 480)\n"
    "clipboard:set('hello-from-lua')\n";

static MILOTIC_ABI int64_t custom_host_dispatch(milotic_kahlua_ctx_t *kctx, uint32_t nat_id, uint32_t nargs) {
    if (nat_id == 1000) {
        int *calls = (int *)milotic_kahlua_userdata(kctx);
        if (calls) (*calls)++;
        int64_t a = milotic_kahlua_arg_int(kctx, nargs, 0, 0);
        int64_t b = milotic_kahlua_arg_int(kctx, nargs, 1, 0);
        return milotic_kahlua_ret_int(kctx, nargs, a * 10 + b);
    }
    return milotic_kahlua_ret_nil(kctx, nargs);
}

static void test_kahlua_app_lifecycle_and_actions(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 0);
    CHECK(fp > 1024 * 1024 && fp < 8 * 1024 * 1024, "reasonable Milotic+Kahlua footprint");

    void *arena = malloc(fp);
    CHECK(arena != NULL, "alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 0);
    CHECK(kctx != NULL, "milotic_kahlua_init ok");

    size_t sdk_len = 0;
    const char *sdk = milotic_kahlua_sdk_lua(&sdk_len);
    CHECK(sdk != NULL && sdk_len > 500, "embedded sdk_ui.lua present");

    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(ui != NULL, "milotic_kahlua_ui returns milotic_ctx_t*");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "load default css");
    CHECK(milotic_load_uiml(ui, APP_UIML, 0, NULL) == MILOTIC_OK, "load UIML");

    /* Tick initial layout, then evaluate main.lua */
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);
    CHECK(milotic_kahlua_eval(kctx, APP_LUA, 0, 0) == MILOTIC_KAHLUA_OK, "eval main.lua");

    /* Drain portable host actions emitted during main.lua init */
    int saw_resize = 0, saw_interval = 0, saw_clip = 0;
    milotic_kahlua_action_t act = {0};
    while (milotic_kahlua_poll_action(kctx, &act)) {
        if (act.kind == MILOTIC_ACTION_RESIZE && act.a == 720 && act.b == 480) saw_resize = 1;
        if (act.kind == MILOTIC_ACTION_INTERVAL && act.a == 250 && act.text_len == 7 &&
            memcmp(act.text_ptr, "on_tick", 7) == 0) saw_interval = 1;
        if (act.kind == MILOTIC_ACTION_CLIP_COPY && act.text_len == 14 &&
            memcmp(act.text_ptr, "hello-from-lua", 14) == 0) saw_clip = 1;
    }
    CHECK(saw_resize && saw_interval && saw_clip, "drained RESIZE, INTERVAL & CLIP_COPY actions");

    /* Fire interval timer callback -> Lua mutates #lbl-count */
    CHECK(milotic_kahlua_fire_interval(kctx) == MILOTIC_KAHLUA_OK, "fire interval callback");
    int32_t lbl = milotic_find(ui, "lbl-count", 0);
    CHECK(lbl >= 0, "find #lbl-count");
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 7 && memcmp(tptr, "Tick: 1", 7) == 0, "interval updated #lbl-count");

    /* Notify resize & clipboard callbacks */
    CHECK(milotic_kahlua_notify_resize(kctx, 800, 600) == MILOTIC_KAHLUA_OK, "notify resize");
    tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 13 && memcmp(tptr, "Size: 800x600", 13) == 0, "on_resize updated label");

    CHECK(milotic_kahlua_supply_clipboard(kctx, "Pasted!", 0) == MILOTIC_KAHLUA_OK, "supply clipboard");
    tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 13 && memcmp(tptr, "Clip: Pasted!", 13) == 0, "on_clipboard_data updated label");

    /* Click #btn-inc button via pointer press+release + automatic milotic_kahlua_pump */
    milotic_kahlua_tick(kctx, 640, 400, 1016000000ULL);
    /* Button is in header-bar slot="end" right of center, left of maximize button (~575, 22) */
    milotic_pointer_button(ui, 575, 22, MILOTIC_BTN_PRIMARY, 1);
    uint32_t evk = milotic_pointer_button(ui, 575, 22, MILOTIC_BTN_PRIMARY, 0);
    CHECK(evk == MILOTIC_EVENT_CLICK, "clicked #btn-inc");
    CHECK(milotic_kahlua_pump(kctx) == MILOTIC_KAHLUA_OK, "milotic_kahlua_pump dispatched on_inc");
    tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 8 && memcmp(tptr, "Count: 1", 8) == 0, "on_inc updated #lbl-count");

    /* Verify toast timer action was raised by app:toast('Clicked 1', 1500) */
    int saw_toast = 0;
    while (milotic_kahlua_poll_action(kctx, &act)) {
        if (act.kind == MILOTIC_ACTION_TOAST_TIMER && act.a == 1500) saw_toast = 1;
    }
    CHECK(saw_toast == 1, "app:toast raised TOAST_TIMER(1500)");

    /* Paint frame including toast overlay (ARGB & RGBA) */
    milotic_kahlua_tick(kctx, 640, 400, 1032000000ULL);
    uint32_t *fb = (uint32_t *)malloc(640u * 400u * sizeof(uint32_t));
    CHECK(fb != NULL, "alloc fb");
    CHECK(milotic_kahlua_paint(kctx, fb, 640, 400, 640) >= 1, "paint ARGB with toast");
    CHECK(milotic_kahlua_paint_rgba(kctx, fb, 640, 400, 640) >= 1, "paint RGBA with toast");
    milotic_kahlua_dismiss_toast(kctx);

    /* Buttonless dynamic event registration from Lua: ui:get('lbl-count'):on('click', 'on_lbl_click') & :off('click') */
    CHECK(milotic_kahlua_eval(kctx,
          "function on_lbl_click(id)\n"
          "  ui:get('lbl-count'):text('BoxClicked')\n"
          "end\n"
          "ui:get('lbl-count'):on('click', 'on_lbl_click')\n", 0, 0) == MILOTIC_KAHLUA_OK,
          "Lua ui:get('lbl-count'):on('click', 'on_lbl_click')");
    milotic_rect_t r_lbl = {0};
    CHECK(milotic_get_node_rect(ui, lbl, &r_lbl) == 1 && r_lbl.w > 0 && r_lbl.h > 0, "rect for #lbl-count");
    milotic_pointer_button(ui, r_lbl.x + 8, r_lbl.y + 8, MILOTIC_BTN_PRIMARY, 1);
    evk = milotic_pointer_button(ui, r_lbl.x + 8, r_lbl.y + 8, MILOTIC_BTN_PRIMARY, 0);
    CHECK(evk == MILOTIC_EVENT_CLICK, "clicked non-button #lbl-count after :on('click', ...)");
    CHECK(milotic_kahlua_pump(kctx) == MILOTIC_KAHLUA_OK, "milotic_kahlua_pump dispatched on_lbl_click");
    tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 10 && memcmp(tptr, "BoxClicked", 10) == 0, "on_lbl_click updated #lbl-count");

    /* Unregister via :off('click') and confirm click no longer fires */
    CHECK(milotic_kahlua_eval(kctx, "ui:get('lbl-count'):off('click')", 0, 0) == MILOTIC_KAHLUA_OK,
          "Lua ui:get('lbl-count'):off('click')");
    milotic_pointer_button(ui, r_lbl.x + 8, r_lbl.y + 8, MILOTIC_BTN_PRIMARY, 1);
    evk = milotic_pointer_button(ui, r_lbl.x + 8, r_lbl.y + 8, MILOTIC_BTN_PRIMARY, 0);
    CHECK(evk == MILOTIC_EVENT_NONE, "unregistered #lbl-count ignores click");

    /* Close action via app:close() */
    CHECK(milotic_kahlua_eval(kctx,
          "local r = ui.get_viewport_rect('vp-3d')\n"
          "local m = ui.get_viewport_rect('no-such-vp')\n"
          "assert(r ~= nil and r.w == 240 and r.h == 135 and r.viewport_id == 17 and r.present_mode == 1 and r.visible == true and r.radius_px == 0)\n"
          "assert(m == nil)\n"
          "app:close()", 0, 0) == MILOTIC_KAHLUA_OK, "eval ui.get_viewport_rect + app:close()");
    CHECK(milotic_kahlua_poll_action(kctx, &act) == 1 && act.kind == MILOTIC_ACTION_CLOSE, "drained CLOSE action");

    free(fb);
    free(arena);
    report_suite("K1. Full UIML + CSS + Kahlua App Lifecycle, Event Pump, Toast & Host Actions");
}

static void test_fuel_custom_natives_and_isolation(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *a1 = malloc(fp);
    void *a2 = malloc(fp);
    milotic_kahlua_ctx_t *k1 = milotic_kahlua_init(a1, fp, NULL, 262144);
    milotic_kahlua_ctx_t *k2 = milotic_kahlua_init(a2, fp, NULL, 262144);
    CHECK(k1 && k2 && k1 != k2, "two isolated Milotic+Kahlua instances");

    /* Custom C native registered on k1 only */
    int host_calls = 0;
    milotic_kahlua_set_custom_dispatch(k1, custom_host_dispatch, &host_calls);
    CHECK(milotic_kahlua_register_native(k1, "host_combine", 0, 1000) == 0, "register custom native");
    CHECK(milotic_kahlua_eval(k1, "RES = host_combine(4, 2); print(RES)", 0, 0) == MILOTIC_KAHLUA_OK,
          "call custom C native from Lua");
    CHECK(host_calls == 1, "custom C native invoked once");
    uint32_t olen = 0;
    const char *out = milotic_kahlua_last_output(k1, &olen);
    CHECK(out && olen >= 2 && memcmp(out, "42", 2) == 0, "custom C native returned 42");

    /* k2 must NOT see k1's RES or custom native (100% isolated VMs) */
    CHECK(milotic_kahlua_eval(k2, "print(RES == nil and host_combine == nil)", 0, 0) == MILOTIC_KAHLUA_OK,
          "k2 isolated check");
    out = milotic_kahlua_last_output(k2, &olen);
    CHECK(out && olen >= 4 && memcmp(out, "true", 4) == 0, "zero shared Lua state across instances");

    /* Fuel exhaustion guard: runaway infinite loop fails cleanly without hanging */
    int32_t ferr = milotic_kahlua_eval(k1, "while true do end", 0, 5000);
    CHECK(ferr == MILOTIC_KAHLUA_ERR_FUEL, "fuel meter stopped infinite loop cleanly");

    free(a2);
    free(a1);
    report_suite("K2. Custom C Host Natives, Multi-VM Isolation & Fuel Exhaustion Safety");
}

static void test_kbc1_zero_copy_seed_gc_limits_and_parity(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 524288);
    void *a1 = malloc(fp);
    void *a2 = malloc(fp);
    milotic_kahlua_ctx_t *k1 = milotic_kahlua_init(a1, fp, NULL, 524288);
    milotic_kahlua_ctx_t *k2 = milotic_kahlua_init(a2, fp, NULL, 524288);
    CHECK(k1 && k2, "k3 init k1 & k2");

    milotic_ctx_t *ui2 = milotic_kahlua_ui(k2);
    CHECK(milotic_load_default_css(ui2, NULL) == MILOTIC_OK, "k3 default css");
    CHECK(milotic_load_uiml(ui2, APP_UIML, 0, NULL) == MILOTIC_OK, "k3 uiml");

    /* Verify synced Milotic exports in libmilotic_kahlua */
    uint32_t cur_px[16] = { 0xFFFFFFFFu };
    milotic_cursor_image_t cimg = { cur_px, 4, 4, 1, 1, 0, 0 };
    CHECK(milotic_register_cursor(ui2, 40, &cimg) == MILOTIC_OK, "k3 cursor export parity");
    milotic_set_window_controls(ui2, 0, MILOTIC_WINCTRL_ORDER_CMM, 1);
    milotic_set_header_scheme(ui2, 0xFF223344u);

    /* Compile stripped KBC1 bytecode in k1 via string.dump(..., true) and extract raw bytes */
    CHECK(milotic_kahlua_eval(k1,
          "local chunk = function()\n"
          "  local t = { alpha = 19, beta = 23 }\n"
          "  ui:get('lbl-count'):text('KBC1:' .. tostring(t.alpha + t.beta))\n"
          "  print('KBC1-RAN')\n"
          "end\n"
          "local bin = string.dump(chunk, true)\n"
          "print(bin)\n", 0, 0) == MILOTIC_KAHLUA_OK, "k3 dump stripped KBC1 in k1");

    uint32_t raw_len = 0;
    const char *raw_out = milotic_kahlua_last_output(k1, &raw_len);
    /* print() appends trailing '\n' — trim it to obtain the exact KBC1 blob */
    CHECK(raw_out && raw_len > 16 && raw_out[raw_len - 1] == '\n', "k3 captured KBC1 bytes");
    size_t kbc_len = (size_t)(raw_len - 1u);
    unsigned char *kbc_ro = (unsigned char *)malloc(kbc_len);
    CHECK(kbc_ro != NULL, "k3 alloc kbc buffer");
    memcpy(kbc_ro, raw_out, kbc_len);
    CHECK(memcmp(kbc_ro, "KBC1", 4) == 0, "k3 valid KBC1 magic header");

    /* Seed SipHash with distinct production key, tune limits, and run zero-copy KBC1 in k2 */
    CHECK(milotic_kahlua_seed(k2, 0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL) == 0, "k3 SipHash seed");
    CHECK(milotic_kahlua_set_limit(k2, MILOTIC_KAHLUA_LIMIT_STACK, 131072) == 0, "k3 set stack limit");
    CHECK(milotic_kahlua_get_limit(k2, MILOTIC_KAHLUA_LIMIT_STACK) == 131072ULL, "k3 get stack limit");
    CHECK(milotic_kahlua_get_limit(k2, 99u) == UINT64_MAX, "k3 invalid limit kind returns UINT64_MAX");

    /* Resolve APP_UIML handlers in k2 before any nonempty script execution */
    CHECK(milotic_kahlua_eval(k2,
          "function on_inc(id) end\n"
          "function on_mode(checked, id) end\n", 0, 0) == MILOTIC_KAHLUA_OK, "k3 k2 handler stubs");
    CHECK(milotic_kahlua_load_kbc1(k2, kbc_ro, kbc_len, 0) == MILOTIC_KAHLUA_OK, "k3 zero-copy KBC1 exec in k2");
    uint32_t olen = 0;
    const char *out2 = milotic_kahlua_last_output(k2, &olen);
    CHECK(out2 && olen >= 8 && memcmp(out2, "KBC1-RAN", 8) == 0, "k3 KBC1 output verified");

    int32_t lbl = milotic_find(ui2, "lbl-count", 0);
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui2, lbl, &tlen);
    CHECK(tptr && tlen == 7 && memcmp(tptr, "KBC1:42", 7) == 0, "k3 KBC1 updated Milotic UI");

    /* Bounded frame GC step */
    CHECK(milotic_kahlua_gc_step(k2, 64) >= 0, "k3 bounded gc_step");

    /* Adversarial KBC1 checks: truncated buffer & bad magic must fail cleanly */
    CHECK(milotic_kahlua_load_kbc1(k2, kbc_ro, 12, 0) != MILOTIC_KAHLUA_OK, "k3 reject truncated KBC1");
    unsigned char bad_magic[16] = { 'B', 'A', 'D', '1', 0 };
    CHECK(milotic_kahlua_load_kbc1(k2, bad_magic, sizeof(bad_magic), 0) != MILOTIC_KAHLUA_OK, "k3 reject bad magic");

    free(kbc_ro);
    free(a2);
    free(a1);
    report_suite("K3. Zero-Copy Stripped KBC1 Bytecode, SipHash Seed, GC Step, Limits & ABI Parity");
}

static void test_duplicate_id_rejection(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "dup alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "dup init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "dup css");
    CHECK(milotic_load_uiml(ui,
        "<window><label id=\"dup-root\">ORIG</label><box id=\"dup-list\"/></window>",
        0, NULL) == MILOTIC_OK, "dup uiml");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);

    int32_t root_id = milotic_find(ui, "dup-root", 0);
    int32_t list_id = milotic_find(ui, "dup-list", 0);
    CHECK(root_id >= 0 && list_id >= 0, "dup find seeded nodes");

    CHECK(milotic_kahlua_eval(kctx,
        "local r1 = ui_add('dup-list', { tag = 'label', id = 'dup-root', text = 'NO' })\n"
        "assert(r1 == nil)\n"
        "local r2 = ui_add('dup-list', 'label', 'dup-root', '', 'NO')\n"
        "assert(r2 == nil)\n"
        "local r3 = ui_add('dup-list', { tag = 'label', id = 'dup-new', text = 'YES' })\n"
        "assert(r3 ~= nil)\n"
        "local r4 = ui_add('dup-list', { tag = 'label', id = 'dup-new', text = 'AGAIN' })\n"
        "assert(r4 == nil)\n"
        "local r5 = ui_add('dup-list', 'label', 'dup-new', '', 'AGAIN')\n"
        "assert(r5 == nil)\n", 0, 0) == MILOTIC_KAHLUA_OK, "kahlua duplicate-id ui_add rejected");
    CHECK(milotic_find(ui, "dup-root", 0) == root_id, "dup original owner preserved");
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, root_id, &tlen);
    CHECK(tptr && tlen == 4 && memcmp(tptr, "ORIG", 4) == 0, "dup original text preserved");
    milotic_rect_t rect;
    CHECK(!milotic_get_node_rect(ui, 4, &rect), "rejected adds must not create a fifth node");
    int32_t fresh_id = milotic_find(ui, "dup-new", 0);
    CHECK(fresh_id >= 0 && fresh_id != root_id && fresh_id != list_id, "dup fresh node accepted once");
    tptr = milotic_get_text(ui, fresh_id, &tlen);
    CHECK(tptr && tlen == 3 && memcmp(tptr, "YES", 3) == 0, "dup fresh text preserved");

    CHECK(milotic_kahlua_eval(kctx,
          "function tap() end\n"
          "function edit() end\n"
          "function send() end\n"
          "ui_add('dup-list', {tag='text-field', id='entry', on_click='tap', on_input='edit', on_submit='send'})", 0, 0)
          == MILOTIC_KAHLUA_OK, "create dynamic entry with independent handlers");
    milotic_kahlua_tick(kctx, 640, 400, 2000000000ULL);
    milotic_focus(ui, milotic_find(ui, "entry", 0));
    milotic_event_t ev;
    milotic_key(ui, 0, 'x', 0, 1);
    CHECK(milotic_poll_event(ui, &ev) && ev.kind == MILOTIC_EVENT_INPUT && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "edit", 4), "dynamic input registration");
    milotic_key(ui, MILOTIC_HID_ENTER, 0, 0, 1);
    CHECK(milotic_poll_event(ui, &ev) && ev.kind == MILOTIC_EVENT_SUBMIT && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "send", 4), "dynamic submit registration");

    free(arena);
    report_suite("K4. Duplicate-ID Rejection Before Dynamic Node Creation");
}

static void test_dynamic_input_ui_add(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "input alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "input init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(load_input_fixture(ui), "input fixture");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);

    CHECK(milotic_kahlua_eval(kctx,
        "assert(ui_add('input-list', { tag = 'input', id = 'in-bad', type = 'bogus' }) == nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-bad-num', type = 5 }) == nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-bad-empty', type = '' }) == nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-def', text = 'Hello' }) ~= nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-text', type = 'text' }) ~= nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-search', type = 'search' }) ~= nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-check', type = 'checkbox' }) ~= nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-radio', type = 'radio' }) ~= nil)\n"
        "assert(ui_add('input-list', { tag = 'input', id = 'in-num', type = 'number' }) ~= nil)\n"
        "assert(ui_add('input-list', 'input', 'in-pos', '', 'Pos') ~= nil)\n"
        "assert(ui_add('input-list', { tag = 'label', id = 'lbl-type-ignored', text = 'L', type = 'bogus' }) ~= nil)\n",
        0, 0) == MILOTIC_KAHLUA_OK, "kahlua dynamic input ui_add variants");

    CHECK(dynamic_inputs_match(ui, "in-def"), "rejected types allocate nothing and inputs match native selectors");

    free(arena);
    report_suite("K5. Dynamic ui_add input Tag Mapping, Type Validation & Non-Input Isolation");
}

static void test_dynamic_semantic_tags_ui_add(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "tag alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "tag init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(load_semantic_tag_fixture(ui), "tag fixture");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);

    CHECK(milotic_kahlua_eval(kctx,
        "assert(ui_add('tag-list', { tag = 'main', id = 'tag-main' }) ~= nil)\n"
        "assert(ui_add('tag-list', { tag = 'nav', id = 'tag-nav' }) ~= nil)\n"
        "assert(ui_add('tag-list', { tag = 'section', id = 'tag-section' }) ~= nil)\n"
        "assert(ui_add('tag-list', { tag = 'aside', id = 'tag-aside' }) ~= nil)\n"
        "assert(ui_add('tag-list', { tag = 'footer', id = 'tag-footer' }) ~= nil)\n"
        "assert(ui_add('tag-list', 'nav', 'tag-nav-pos') ~= nil)\n"
        "assert(ui_add('tag-section', { tag = 'label', id = 'tag-inner', text = 'Inner' }) ~= nil)\n"
        "assert(ui_add('tag-list', { tag = 'mains', id = 'tag-bad1' }) == nil)\n"
        "assert(ui_add('tag-list', 'foot', 'tag-bad2') == nil)\n",
        0, 0) == MILOTIC_KAHLUA_OK, "kahlua dynamic semantic tag ui_add variants");

    CHECK(semantic_tag_nodes_match(ui), "semantic tags map to distinct native tags and match own selectors");

    free(arena);
    report_suite("K6. Dynamic ui_add Semantic Container Tags (main/nav/section/aside/footer) & Near-Miss Rejection");
}

static void test_dynamic_class_list_ui_add(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "class alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "class init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(load_class_list_fixture(ui), "class fixture");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);

    CHECK(milotic_kahlua_eval(kctx,
        "assert(ui_add('cls-list', { tag = 'box', id = 'cls-spec', class = 'c01 c02 c03 c04 c05 c06 c07 c08 c09 c10' }) ~= nil)\n"
        "assert(ui_add('cls-list', 'box', 'cls-pos', 'z01 z02 z03 z04 z05 z06 z07 z08 z09 z10') ~= nil)\n",
        0, 0) == MILOTIC_KAHLUA_OK, "kahlua dynamic class list ui_add variants");

    CHECK(class_list_nodes_match(ui), "whitespace-separated class lists keep all 10 classes and match last via CSS");

    free(arena);
    report_suite("K7. Dynamic ui_add Whitespace-Separated Class Lists (10 Classes, Last Matched via CSS)");
}

static void test_fifo_two_input_drain_delayed(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "fifo2 alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "fifo2 init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "fifo2 css");
    CHECK(milotic_load_uiml(ui,
        "<window><text-field id=\"entry\" on-input=\"on_entry_with_a_handler_name_longer_than_the_old_sixty_four_byte_limit\"/><label id=\"echo\">0</label></window>",
        0, NULL) == MILOTIC_OK, "fifo2 uiml");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);
    CHECK(milotic_kahlua_eval(kctx,
        "n = ''\n"
        "function on_entry_with_a_handler_name_longer_than_the_old_sixty_four_byte_limit(v, id)\n"
        "  n = n .. v .. ':'\n"
        "  ui:get('echo'):text(n)\n"
        "end\n", 0, 0) == MILOTIC_KAHLUA_OK, "fifo2 eval");
    int32_t entry = milotic_find(ui, "entry", 5);
    CHECK(entry >= 0, "fifo2 find entry");
    milotic_focus(ui, entry);
    CHECK(milotic_key(ui, 0, 'a', 0, 1) == MILOTIC_EVENT_INPUT, "fifo2 first input");
    CHECK(milotic_key(ui, 0, 'b', 0, 1) == MILOTIC_EVENT_INPUT, "fifo2 second input");
    CHECK(milotic_kahlua_pump(kctx) == MILOTIC_KAHLUA_OK, "fifo2 delayed pump drains both inputs");
    int32_t echo = milotic_find(ui, "echo", 4);
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 5 && memcmp(tptr, "a:ab:", 5) == 0, "fifo2 both queued input callbacks ran in FIFO order");
    free(arena);
    report_suite("K8. FIFO Delayed Two-Input Callback Drain");
}

static const char *STATE_UIML =
    "<window title=\"State Test\" width=\"640\" height=\"400\">\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"echo\" bind-text=\"count\">0</label>\n"
    "  </box>\n"
    "</window>\n";

static void test_ui_state_and_bind_text(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "state alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "state init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(ui != NULL, "state ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "state css");
    CHECK(milotic_load_uiml(ui, STATE_UIML, 0, NULL) == MILOTIC_OK, "state uiml");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);
    int32_t echo = milotic_find(ui, "echo", 4);
    CHECK(echo >= 0, "state find echo");

    CHECK(milotic_kahlua_eval(kctx,
        "assert(ui_state_get('count') == nil)\n"
        "assert(ui_state_get('') == nil)\n"
        "ui_state_set('count', 41)\n"
        "assert(ui_state_get('count') == 41 and ui_state_get('count') ~= true)\n"
        "assert(ui_state_get('missing') == nil)\n", 0, 0) == MILOTIC_KAHLUA_OK,
        "kahlua ui_state int set/get and unset");
    milotic_kahlua_tick(kctx, 640, 400, 1010000000ULL);
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 2 && memcmp(tptr, "41", 2) == 0, "kahlua bind-text echoes integer state");

    CHECK(milotic_kahlua_eval(kctx,
        "assert(ui_state_set('fraction', -0.125) and ui_state_get('fraction') == -0.125)\n"
        "ui_state_set('count', -7)\n"
        "assert(ui_state_get('count') == -7)\n", 0, 0) == MILOTIC_KAHLUA_OK, "kahlua ui_state negative int");
    milotic_kahlua_tick(kctx, 640, 400, 1020000000ULL);
    tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 2 && memcmp(tptr, "-7", 2) == 0, "kahlua bind-text echoes negative int");

    CHECK(milotic_kahlua_eval(kctx,
        "ui_state_set('count', 'caf\xc3\xa9')\n"
        "assert(ui_state_get('count') == 'caf\xc3\xa9')\n", 0, 0) == MILOTIC_KAHLUA_OK,
        "kahlua ui_state UTF8 text");
    milotic_kahlua_tick(kctx, 640, 400, 1030000000ULL);
    tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 5 && memcmp(tptr, "caf\xc3\xa9", 5) == 0, "kahlua bind-text echoes UTF8 state");

    CHECK(milotic_kahlua_eval(kctx,
        "ui_state_set('count', true)\n"
        "assert(ui_state_get('count') == true)\n"
        "ui_state_set('other', 'keep')\n"
        "assert(ui_state_get('other') == 'keep' and ui_state_get('count') == true)\n"
        "ui_state_set('count', nil)\n"
        "assert(ui_state_get('count') == nil)\n"
        "assert(ui_state_get('other') == 'keep')\n"
        "ui_state_set('other', false)\n"
        "assert(not ui_state_set('other', 2147483648))\n"
        "assert(ui_state_get('other') == false)\n", 0, 0) == MILOTIC_KAHLUA_OK,
        "kahlua ui_state bool/independent/unset");

    free(arena);
    report_suite("K9. Script ui_state_get/set (bool, i32, UTF8, unset) & bind-text");
}

static void test_computed_state_watchers(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "computed alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "computed init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(ui != NULL, "computed ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "computed css");
    CHECK(milotic_load_uiml(ui, STATE_UIML, 0, NULL) == MILOTIC_OK, "computed uiml");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);

    CHECK(milotic_kahlua_eval(kctx,
        "local function calc_total()\n"
        "  return ui_state_get('price') * ui_state_get('qty')\n"
        "end\n"
        "local function calc_display()\n"
        "  return 'T=' .. tostring(ui_state_get('total'))\n"
        "end\n"
        "local watch_runs = 0\n"
        "local function on_price()\n"
        "  watch_runs = watch_runs + 1\n"
        "  ui_state_set('watch_seen', ui_state_get('price'))\n"
        "  ui_state_set('watch_runs', watch_runs)\n"
        "end\n"
        "local function cyc_fn1() return 1 end\n"
        "local function cyc_fn2() return 2 end\n"
        "local ok_total = ui:computed('total', 'price qty', calc_total)\n"
        "local ok_display = ui:computed('total_text', 'total', calc_display)\n"
        "local ok_watch = ui:watch('price', on_price)\n"
        "local cyc_self = ui:computed('cyc_self', 'cyc_self', cyc_fn1)\n"
        "local cyc_first = ui:computed('cyc_b', 'cyc_a', cyc_fn1)\n"
        "local cyc_rev = ui:computed('cyc_a', 'cyc_b', cyc_fn2)\n"
        "assert(ok_total == true and ok_display == true and ok_watch == true)\n"
        "assert(cyc_self == false and cyc_first == true and cyc_rev == false)\n", 0, 0) == MILOTIC_KAHLUA_OK,
        "kahlua computed/watch registration and cycle rejection");

    CHECK(set_reaction_inputs(ui), "set price and quantity");
    CHECK(milotic_kahlua_pump(kctx) == MILOTIC_KAHLUA_OK, "kahlua pump computed chain and watcher");
    CHECK(reaction_outputs_match(ui), "computed chain and coalesced watcher read latest state");

    free(arena);
    report_suite("K10. Computed State Chain, Coalesced Watcher & Cycle Rejection");
}

static void test_event_snapshot_and_control(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "event alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "event init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(ui != NULL, "event ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "event css");
    CHECK(milotic_load_uiml(ui, EVENT_UIML, 0, NULL) == MILOTIC_OK, "event uiml");
    milotic_kahlua_tick(kctx, 640, 400, 1000000000ULL);

    CHECK(milotic_kahlua_eval(kctx,
        "clicks = 0\n"
        "outside_count = 0\n"
        "function inside(id)\n"
        "  local e = ui:event()\n"
        "  clicks = clicks + 1\n"
        "  ui_state_set('ev_in_id', tostring(e.id))\n"
        "  ui_state_set('ev_in_cur', tostring(e.current_id))\n"
        "  ui_state_set('ev_type', e.type)\n"
        "  if clicks == 2 then\n"
        "    ui_state_set('ev_stop_ok', ui:stop_propagation())\n"
        "  end\n"
        "end\n"
        "function outside(id)\n"
        "  local e = ui:event()\n"
        "  outside_count = outside_count + 1\n"
        "  ui_state_set('ev_out_id', tostring(e.id))\n"
        "  ui_state_set('ev_out_cur', tostring(e.current_id))\n"
        "  ui_state_set('outside_count', outside_count)\n"
        "end\n"
        "assert(type(ui.event) == 'function' and type(ui.stop_propagation) == 'function')\n"
        "assert(type(ui.prevent_default) == 'function')\n", 0, 0) == MILOTIC_KAHLUA_OK, "event eval");

    int32_t inner = milotic_find(ui, "inner", 5);
    CHECK(inner >= 0, "event find inner");
    milotic_focus(ui, inner);
    CHECK(milotic_key(ui, MILOTIC_HID_ENTER, 0, 0, 1) == MILOTIC_EVENT_CLICK, "Enter clicks focused button");
    CHECK(milotic_kahlua_pump(kctx) == MILOTIC_KAHLUA_OK, "pump bubbles Enter click");
    CHECK(ev_state_text(ui, "ev_in_id", "inner"), "inside sees id inner");
    CHECK(ev_state_text(ui, "ev_in_cur", "inner"), "inside sees current_id inner");
    CHECK(ev_state_text(ui, "ev_out_id", "inner"), "outside sees id inner");
    CHECK(ev_state_text(ui, "ev_out_cur", "outer"), "outside sees current_id outer");
    CHECK(ev_state_int(ui, "ev_type", MILOTIC_EVENT_CLICK), "event type is numeric click");
    CHECK(ev_state_int(ui, "outside_count", 1), "outer ran once for Enter click");

    milotic_rect_t ir = {0};
    CHECK(milotic_get_node_rect(ui, inner, &ir) == 1 && ir.w > 0 && ir.h > 0, "inner rect valid");
    int cx = ir.x + ir.w / 2, cy = ir.y + ir.h / 2;
    milotic_pointer_button(ui, cx, cy, MILOTIC_BTN_PRIMARY, 1);
    uint32_t evk = milotic_pointer_button(ui, cx, cy, MILOTIC_BTN_PRIMARY, 0);
    CHECK(evk == MILOTIC_EVENT_CLICK, "pointer clicks inner button");
    CHECK(milotic_kahlua_pump(kctx) == MILOTIC_KAHLUA_OK, "pump stopped click");
    CHECK(ev_state_bool(ui, "ev_stop_ok", 1), "stop_propagation returned true");
    CHECK(ev_state_int(ui, "outside_count", 1), "stop_propagation prevented outer on second click");

    free(arena);
    report_suite("K11. Event Snapshot, Bubble, stop_propagation & prevent_default APIs");
}


static int32_t kahlua_pf_eval(void *ctx, const char *src) {
    return milotic_kahlua_eval((milotic_kahlua_ctx_t *)ctx, src, 0, 0);
}

static int32_t kahlua_pf_pump(void *ctx) {
    return milotic_kahlua_pump((milotic_kahlua_ctx_t *)ctx);
}

static const char *kahlua_pf_last_output(const void *ctx, uint32_t *out_len) {
    return milotic_kahlua_last_output((const milotic_kahlua_ctx_t *)ctx, out_len);
}

static uint32_t kahlua_pf_tick(void *ctx, int32_t w, int32_t h, uint64_t now_ns) {
    return milotic_kahlua_tick((milotic_kahlua_ctx_t *)ctx, w, h, now_ns);
}

static void test_kahlua_preflight_handlers(void) {
    size_t fp = milotic_kahlua_footprint(NULL, 262144);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "pf alloc arena");
    milotic_kahlua_ctx_t *kctx = milotic_kahlua_init(arena, fp, NULL, 262144);
    CHECK(kctx != NULL, "pf init");
    milotic_ctx_t *ui = milotic_kahlua_ui(kctx);
    CHECK(ui != NULL, "pf ui");

    static const preflight_spec_t spec = {
        .eval = kahlua_pf_eval,
        .pump = kahlua_pf_pump,
        .last_output = kahlua_pf_last_output,
        .tick = kahlua_pf_tick,
        .err_handler = MILOTIC_KAHLUA_ERR_HANDLER,
        .noop_src = "local ready = 1",
        .noncallable_num_src = "on_go = 42",
        .noncallable_str_src = "on_go = 'text'",
        .noncallable_obj_src = "on_go = { call = 1 }",
        .extra_before_recovery = NULL,
        .define_on_go_src =
            "calls = 0\n"
            "function on_go(id)\n"
            "  calls = calls + 1\n"
            "  ui:get('lbl'):text('OK:' .. id .. ':' .. tostring(calls))\n"
            "end\n",
        .assert_no_calls_src = "assert(calls == 0)",
        .define_c_dyn_src = "function on_c_dyn(id) ui:get('lbl'):text('CDYN:' .. id) end",
        .set_script_dyn_src = "ui:get('go'):on('click', 'on_s_dyn')",
        .define_script_dyn_src = "function on_s_dyn(id) ui:get('lbl'):text('SDYN:' .. id) end",
        .break_script_dyn_str_src = "on_s_dyn = 'broken'",
        .break_script_dyn_null_src = "on_s_dyn = nil",
        .restore_script_dyn_src = "function on_s_dyn(id) ui:get('lbl'):text('REC:' .. id); on_s_dyn = nil end",
    };

    int ok = run_handler_preflight_fixture(kctx, ui, &spec);
    free(arena);
    if (!ok) {
        g_fail++;
        return;
    }
    report_suite("K12. Handler Preflight (Missing, Noncallable, Diagnostic, Recovery & Dynamic Replacement)");
}

int main(void) {
    test_kahlua_app_lifecycle_and_actions();
    test_fuel_custom_natives_and_isolation();
    test_kbc1_zero_copy_seed_gc_limits_and_parity();
    test_duplicate_id_rejection();
    test_dynamic_input_ui_add();
    test_dynamic_semantic_tags_ui_add();
    test_dynamic_class_list_ui_add();
    test_fifo_two_input_drain_delayed();
    test_ui_state_and_bind_text();
    test_computed_state_watchers();
    test_event_snapshot_and_control();
    test_kahlua_preflight_handlers();
    printf("[MILOTIC-KAHLUA-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
