/* ============================================================================
 * tests/c_chai_test.c — Standalone C Verification Suite for libmilotic_chai
 *
 * Proves end-to-end packaging of Milotic UI + Chai Python 3.12 VM on any ELF OS:
 *   1. Zero-malloc single-arena init, embedded system.css + sdk_ui.py, multi-VM isolation
 *   2. Declarative UIML + CSS + main.py using ui.get(id), app.toast/every/close
 *   3. Automatic UI event -> Python callback pumping (on-click, on-toggle, on-input,
 *      on_resize, on_clipboard_data, interval timer, on_tick)
 *   4. Portable host action draining (CLOSE, RESIZE, APPEARANCE, INTERVAL, CLIP_COPY, TOAST_TIMER)
 *   5. Fuel exhaustion protection + syntax/runtime error toast capture
 *   6. Zero-undefined-symbol freestanding ABI
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic_chai.h"
#include "dynamic_widgets.h"
#include "handler_preflight.h"

static int g_pass = 0;
static int g_fail = 0;


static int contains_bytes(const char *hay, size_t hlen, const char *needle, size_t nlen) {
    if (!hay || nlen == 0 || hlen < nlen) return 0;
    for (size_t i = 0; i + nlen <= hlen; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) return 1;
    }
    return 0;
}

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
    "<window title=\"Chai Portable\" width=\"640\" height=\"400\" resizable=\"true\">\n"
    "  <header-bar>\n"
    "    <button id=\"btn-inc\" slot=\"end\" class=\"suggested\" on-click=\"on_inc\">Count</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"lbl-count\" class=\"title-2\">0</label>\n"
    "    <label id=\"lbl-mode\" class=\"title-3\">Mode: OFF</label>\n"
    "    <box id=\"dyn-list\" class=\"spaced\"/>\n"
    "    <text-field id=\"txt-input\" placeholder=\"Type\" on-input=\"on_input\"/>\n"
    "    <viewport-3d id=\"vp-3d\" viewport-id=\"17\" present-mode=\"mailbox\" width=\"240\" height=\"135\"/>\n"
    "    <switch id=\"sw-mode\" on-toggle=\"on_mode\"/>\n"
    "  </box>\n"
    "</window>\n";

static const char *APP_PY =
    "count = 0\n"
    "ticks = 0\n"
    "ui_set_handler('btn-inc', 'toggle', 'on_mode')\n"
    "def on_inc(id):\n"
    "    global count\n"
    "    count += 1\n"
    "    ui.get('lbl-count').text('Count: ' + str(count))\n"
    "    rows = ui.get('dyn-list')\n"
    "    rows.clear()\n"
    "    rows.add({'tag': 'label', 'id': 'row-1', 'text': 'Row ' + str(count)})\n"
    "    app.toast('Clicked ' + str(count), 1500)\n"
    "def on_mode(checked, id):\n"
    "    if checked:\n"
    "        ui.get('lbl-mode').text('Mode: ON')\n"
    "        app.set_appearance(1, 1)\n"
    "    else:\n"
    "        ui.get('lbl-mode').text('Mode: OFF')\n"
    "        app.set_appearance(0, 1)\n"
    "def on_input(value, id):\n"
    "    ui.get('lbl-mode').text('Input: ' + value)\n"
    "def on_tick():\n"
    "    global ticks\n"
    "    ticks += 1\n"
    "    ui.get('lbl-count').text('Tick: ' + str(ticks))\n"
    "def on_resize(w, h):\n"
    "    ui.get('lbl-count').text('Size: ' + str(w) + 'x' + str(h))\n"
    "def on_clipboard_data(s):\n"
    "    ui.get('lbl-count').text('Clip: ' + s)\n"
    "def on_appearance_changed(theme, accent, scale):\n"
    "    ui.get('lbl-mode').text('Theme: ' + str(theme))\n"
    "app.every(250, 'on_tick')\n"
    "app.set_window_size(720, 480)\n"
    "clipboard.set('hello-from-chai')\n";

static void test_chai_app_lifecycle_and_actions(void) {
    size_t fp = milotic_chai_footprint(NULL, 0);
    CHECK(fp > 1024 * 1024 && fp < 16 * 1024 * 1024, "reasonable Milotic+Chai footprint");

    void *arena = malloc(fp);
    CHECK(arena != NULL, "alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, 0);
    CHECK(ctx != NULL, "milotic_chai_init ok");

    size_t sdk_len = 0;
    const char *sdk = milotic_chai_sdk_py(&sdk_len);
    CHECK(sdk != NULL && sdk_len > 500, "embedded sdk_ui.py present");

    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(ui != NULL, "milotic_chai_ui returns milotic_ctx_t*");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "load default css");
    CHECK(milotic_load_uiml(ui, APP_UIML, 0, NULL) == MILOTIC_OK, "load UIML");

    /* Tick initial layout, then evaluate main.py */
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);
    CHECK(milotic_chai_eval(ctx, APP_PY, 0, 0) == MILOTIC_CHAI_OK, "eval main.py");

    /* Drain portable host actions emitted during main.py init */
    int saw_resize = 0, saw_interval = 0, saw_clip = 0;
    milotic_chai_action_t act = {0};
    while (milotic_chai_poll_action(ctx, &act)) {
        if (act.kind == MILOTIC_ACTION_RESIZE && act.a == 720 && act.b == 480) saw_resize = 1;
        if (act.kind == MILOTIC_ACTION_INTERVAL && act.a == 250 && act.text_len == 7 &&
            memcmp(act.text_ptr, "on_tick", 7) == 0) saw_interval = 1;
        if (act.kind == MILOTIC_ACTION_CLIP_COPY && act.text_len == 15 &&
            memcmp(act.text_ptr, "hello-from-chai", 15) == 0) saw_clip = 1;
    }
    CHECK(saw_resize && saw_interval && saw_clip, "drained RESIZE, INTERVAL & CLIP_COPY actions");

    /* Fire interval timer callback -> Python mutates #lbl-count */
    CHECK(milotic_chai_fire_interval(ctx) == MILOTIC_CHAI_OK, "fire interval callback");
    int32_t lbl = milotic_find(ui, "lbl-count", 0);
    CHECK(lbl >= 0, "find #lbl-count");
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 7 && memcmp(tptr, "Tick: 1", 7) == 0, "interval updated #lbl-count");

    /* Notify resize & clipboard callbacks */
    CHECK(milotic_chai_notify_resize(ctx, 800, 600) == MILOTIC_CHAI_OK, "notify resize");
    tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 13 && memcmp(tptr, "Size: 800x600", 13) == 0, "on_resize updated label");

    CHECK(milotic_chai_supply_clipboard(ctx, "Pasted!", 0) == MILOTIC_CHAI_OK, "supply clipboard");
    tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 13 && memcmp(tptr, "Clip: Pasted!", 13) == 0, "on_clipboard_data updated label");

    CHECK(milotic_chai_notify_appearance(ctx, 1, 2, 65536) == MILOTIC_CHAI_OK, "notify appearance");
    int32_t lbl_mode_a = milotic_find(ui, "lbl-mode", 0);
    tptr = milotic_get_text(ui, lbl_mode_a, &tlen);
    CHECK(tptr && tlen == 8 && memcmp(tptr, "Theme: 1", 8) == 0, "on_appearance_changed updated label");

    /* Click #btn-inc button via pointer press+release + automatic milotic_chai_pump */
    milotic_chai_tick(ctx, 640, 400, 1016000000ULL);
    int32_t btn = milotic_find(ui, "btn-inc", 0);
    CHECK(btn >= 0, "find #btn-inc");
    milotic_rect_t rb = {0};
    CHECK(milotic_get_node_rect(ui, btn, &rb) == 1 && rb.w > 0 && rb.h > 0, "rect for #btn-inc");
    int bx = rb.x + rb.w / 2, by = rb.y + rb.h / 2;
    milotic_pointer_button(ui, bx, by, MILOTIC_BTN_PRIMARY, 1);
    uint32_t evk = milotic_pointer_button(ui, bx, by, MILOTIC_BTN_PRIMARY, 0);
    CHECK(evk == MILOTIC_EVENT_CLICK, "clicked #btn-inc");
    CHECK(milotic_chai_pump(ctx) == MILOTIC_CHAI_OK, "milotic_chai_pump dispatched on_inc");
    tptr = milotic_get_text(ui, lbl, &tlen);
    CHECK(tptr && tlen == 8 && memcmp(tptr, "Count: 1", 8) == 0, "on_inc updated #lbl-count");

    /* Dynamic Python dict spec add created #row-1 in #dyn-list */
    int32_t row1 = milotic_find(ui, "row-1", 0);
    CHECK(row1 >= 0, "find dynamically added #row-1");
    tptr = milotic_get_text(ui, row1, &tlen);
    CHECK(tptr && tlen == 5 && memcmp(tptr, "Row 1", 5) == 0, "dynamic label text correct");

    /* Verify toast timer action was raised by app.toast('Clicked 1', 1500) */
    int saw_toast = 0;
    while (milotic_chai_poll_action(ctx, &act)) {
        if (act.kind == MILOTIC_ACTION_TOAST_TIMER && act.a == 1500) saw_toast = 1;
    }
    CHECK(saw_toast == 1, "app.toast raised TOAST_TIMER(1500)");

    /* Toggle #sw-mode -> on_mode executes + appearance action raised */
    milotic_chai_tick(ctx, 640, 400, 1032000000ULL);
    int32_t sw = milotic_find(ui, "sw-mode", 0);
    CHECK(sw >= 0, "find #sw-mode");
    milotic_rect_t rs = {0};
    CHECK(milotic_get_node_rect(ui, sw, &rs) == 1 && rs.w > 0 && rs.h > 0, "rect for #sw-mode");
    int sx = rs.x + rs.w / 2, sy = rs.y + rs.h / 2;
    milotic_pointer_button(ui, sx, sy, MILOTIC_BTN_PRIMARY, 1);
    evk = milotic_pointer_button(ui, sx, sy, MILOTIC_BTN_PRIMARY, 0);
    CHECK(evk == MILOTIC_EVENT_TOGGLE, "toggled #sw-mode");
    CHECK(milotic_chai_pump(ctx) == MILOTIC_CHAI_OK, "milotic_chai_pump dispatched on_mode");
    int32_t lbl_mode = milotic_find(ui, "lbl-mode", 0);
    CHECK(lbl_mode >= 0, "find #lbl-mode");
    tptr = milotic_get_text(ui, lbl_mode, &tlen);
    CHECK(tptr && tlen == 8 && memcmp(tptr, "Mode: ON", 8) == 0, "on_mode updated #lbl-mode");
    int saw_appearance = 0;
    while (milotic_chai_poll_action(ctx, &act)) {
        if (act.kind == MILOTIC_ACTION_APPEARANCE && act.a == 1) saw_appearance = 1;
    }
    CHECK(saw_appearance == 1, "app.set_appearance raised APPEARANCE(1)");

    /* Text input event via focus + paste -> on_input(value, id) */
    int32_t tf = milotic_find(ui, "txt-input", 0);
    CHECK(tf >= 0, "find #txt-input");
    milotic_focus(ui, tf);
    evk = milotic_paste_utf8(ui, "Hello", 0);
    CHECK(evk == MILOTIC_EVENT_INPUT, "pasted into text field emits EVENT_INPUT");
    CHECK(milotic_chai_pump(ctx) == MILOTIC_CHAI_OK, "milotic_chai_pump dispatched on_input");
    tptr = milotic_get_text(ui, lbl_mode, &tlen);
    CHECK(tptr && tlen == 12 && memcmp(tptr, "Input: Hello", 12) == 0, "on_input updated #lbl-mode");

    /* Paint frame including toast overlay (ARGB & RGBA) */
    milotic_chai_tick(ctx, 640, 400, 1050000000ULL);
    uint32_t *fb = (uint32_t *)malloc(640u * 400u * sizeof(uint32_t));
    CHECK(fb != NULL, "alloc fb");
    CHECK(milotic_chai_paint(ctx, fb, 640, 400, 640) >= 1, "paint ARGB with toast");
    CHECK(milotic_chai_paint_rgba(ctx, fb, 640, 400, 640) >= 1, "paint RGBA with toast");
    milotic_chai_dismiss_toast(ctx);

    /* Widget fluent chain + viewport rect dict + app.close + clipboard.get */
    CHECK(milotic_chai_eval(ctx,
          "w = ui.get('lbl-count')\n"
          "w.add_class('title-1').remove_class('title-1').set_class('title-1', True)\n"
          "w.disabled(False).checked(False).icon('star').value('5')\n"
          "w.focus().scroll_to(0, 0)\n"
          "ui.get('dyn-list').add('label', 'row-2', '', 'Pos')\n"
          "r = ui.get('vp-3d').viewport_rect()\n"
          "assert r is not None and r['w'] == 240 and r['h'] == 135\n"
          "assert r['viewport_id'] == 17 and r['present_mode'] == 1\n"
          "assert r['visible'] is True and r['radius_px'] == 0\n"
          "assert ui.get('no-such-vp').viewport_rect() is None\n"
          "assert clipboard.get() == 'Pasted!'\n"
          "app.set_header_scheme('#112233')\n"
          "app.close()\n", 0, 0) == MILOTIC_CHAI_OK, "eval widget chain, viewport rect, clipboard.get + app.close");
    int saw_close = 0, saw_paste_req = 0;
    while (milotic_chai_poll_action(ctx, &act)) {
        if (act.kind == MILOTIC_ACTION_CLOSE) saw_close = 1;
        if (act.kind == MILOTIC_ACTION_CLIP_PASTE) saw_paste_req = 1;
    }
    CHECK(saw_close == 1, "drained CLOSE action");
    CHECK(saw_paste_req == 1, "clipboard.get raised CLIP_PASTE action");
    int32_t row2 = milotic_find(ui, "row-2", 0);
    CHECK(row2 >= 0, "find positional-added #row-2");
    tptr = milotic_get_text(ui, row2, &tlen);
    CHECK(tptr && tlen == 3 && memcmp(tptr, "Pos", 3) == 0, "positional ui_add text correct");

    /* Error capture: syntax, runtime, and fuel exhaustion all surface error toasts */
    CHECK(milotic_chai_eval(ctx, "def broken(:\n", 0, 0) == MILOTIC_CHAI_ERR_SYNTAX, "syntax error code");
    uint32_t elen = 0;
    const char *eout = milotic_chai_last_output(ctx, &elen);
    CHECK(eout && elen > 0 && contains_bytes(eout, elen, "SyntaxError", 11), "syntax error output captured");
    int err_toast = 0;
    while (milotic_chai_poll_action(ctx, &act)) {
        if (act.kind == MILOTIC_ACTION_TOAST_TIMER) err_toast = 1;
    }
    CHECK(err_toast == 1, "syntax error raised error toast");
    milotic_chai_dismiss_toast(ctx);

    CHECK(milotic_chai_eval(ctx, "print('before')\n1/0\n", 0, 0) == MILOTIC_CHAI_ERR_RUNTIME, "runtime error code");
    eout = milotic_chai_last_output(ctx, &elen);
    CHECK(eout && elen > 0, "runtime error output captured");
    err_toast = 0;
    while (milotic_chai_poll_action(ctx, &act)) {
        if (act.kind == MILOTIC_ACTION_TOAST_TIMER) err_toast = 1;
    }
    CHECK(err_toast == 1, "runtime error raised error toast");
    milotic_chai_dismiss_toast(ctx);

    CHECK(milotic_chai_eval(ctx, "while True:\n    pass\n", 0, 5000) == MILOTIC_CHAI_ERR_FUEL,
          "fuel meter stopped infinite loop cleanly");
    eout = milotic_chai_last_output(ctx, &elen);
    CHECK(eout && elen > 0 && contains_bytes(eout, elen, "FuelExhausted", 13), "fuel error output captured");
    err_toast = 0;
    while (milotic_chai_poll_action(ctx, &act)) {
        if (act.kind == MILOTIC_ACTION_TOAST_TIMER) err_toast = 1;
    }
    CHECK(err_toast == 1, "fuel error raised error toast");
    milotic_chai_dismiss_toast(ctx);

    /* Adversarial regressions: NULL/invalid RGBA paint must never crash; bool False/True must not coerce to node IDs */
    CHECK(milotic_chai_paint_rgba(ctx, NULL, 640, 400, 640) == 0, "null rgba paint rejected safely");
    CHECK(milotic_chai_eval(ctx, "ui_set_text(False, 'NOPE')\nui_set_text(True, 'NOPE')\n", 0, 0) == MILOTIC_CHAI_OK,
          "bool node arg ignored safely");
    milotic_chai_dismiss_toast(ctx);

    /* Python print output capture */
    CHECK(milotic_chai_eval(ctx, "print('PY-OK')", 0, 0) == MILOTIC_CHAI_OK, "eval print");
    eout = milotic_chai_last_output(ctx, &elen);
    CHECK(eout && elen >= 6 && memcmp(eout, "PY-OK\n", 6) == 0, "last_output captured print");

    free(fb);
    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C1. Full UIML + CSS + Chai Python App Lifecycle, Event Pump, Toast & Host Actions");
}

static void test_multi_vm_isolation_and_safety(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *a1 = malloc(fp);
    void *a2 = malloc(fp);
    CHECK(a1 && a2, "alloc two arenas");
    milotic_chai_ctx_t *k1 = milotic_chai_init(a1, fp, NULL, heap);
    milotic_chai_ctx_t *k2 = milotic_chai_init(a2, fp, NULL, heap);
    CHECK(k1 && k2 && k1 != k2, "two isolated Milotic+Chai instances");

    milotic_ctx_t *u1 = milotic_chai_ui(k1);
    milotic_ctx_t *u2 = milotic_chai_ui(k2);
    CHECK(milotic_load_default_css(u1, NULL) == MILOTIC_OK, "k1 css");
    CHECK(milotic_load_default_css(u2, NULL) == MILOTIC_OK, "k2 css");
    const char *doc = "<window><label id=\"lbl-count\"/></window>";
    CHECK(milotic_load_uiml(u1, doc, 0, NULL) == MILOTIC_OK, "k1 uiml");
    CHECK(milotic_load_uiml(u2, doc, 0, NULL) == MILOTIC_OK, "k2 uiml");
    milotic_chai_tick(k1, 640, 400, 1000000000ULL);
    milotic_chai_tick(k2, 640, 400, 1000000000ULL);

    CHECK(milotic_chai_set_hash_seed(k2, 0x0123456789ABCDEFULL, 0xFEDCBA9876543210ULL) == 0,
          "k2 SipHash seed");
    milotic_chai_set_fuel(k2, 1000000, 400000);
    milotic_chai_set_jit_hooks(k2, NULL, NULL, NULL, NULL);
    milotic_chai_gc_collect(k2);

    CHECK(milotic_chai_eval(k1,
          "RES = 42\n"
          "ui.get('lbl-count').text('One')\n", 0, 0) == MILOTIC_CHAI_OK, "k1 sets state + label");
    CHECK(milotic_chai_eval(k2,
          "assert 'RES' not in globals()\n"
          "ui.get('lbl-count').text('Two')\n"
          "print('RES' in globals())\n", 0, 0) == MILOTIC_CHAI_OK, "k2 isolated Python globals");
    uint32_t olen = 0;
    const char *out = milotic_chai_last_output(k2, &olen);
    CHECK(out && olen >= 6 && memcmp(out, "False\n", 6) == 0, "k2 globals isolated");

    int32_t l1 = milotic_find(u1, "lbl-count", 0);
    int32_t l2 = milotic_find(u2, "lbl-count", 0);
    uint32_t t1 = 0, t2 = 0;
    const char *p1 = milotic_get_text(u1, l1, &t1);
    const char *p2 = milotic_get_text(u2, l2, &t2);
    CHECK(p1 && t1 == 3 && memcmp(p1, "One", 3) == 0, "k1 label isolated");
    CHECK(p2 && t2 == 3 && memcmp(p2, "Two", 3) == 0, "k2 label isolated");

    milotic_chai_destroy(k2);
    milotic_chai_destroy(k1);
    free(a2);
    free(a1);
    report_suite("C2. Multi-VM Isolation (Offset-0 vm), Seed/GC/Fuel/JIT Hooks & Clean Destroy");
}

static void test_duplicate_id_rejection(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "dup alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "dup init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "dup css");
    CHECK(milotic_load_uiml(ui,
        "<window><label id=\"dup-root\">ORIG</label><box id=\"dup-list\"/></window>",
        0, NULL) == MILOTIC_OK, "dup uiml");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);

    int32_t root_id = milotic_find(ui, "dup-root", 0);
    int32_t list_id = milotic_find(ui, "dup-list", 0);
    CHECK(root_id >= 0 && list_id >= 0, "dup find seeded nodes");

    CHECK(milotic_chai_eval(ctx,
        "r1 = ui_add('dup-list', {'tag': 'label', 'id': 'dup-root', 'text': 'NO'})\n"
        "assert r1 is None\n"
        "r2 = ui_add('dup-list', 'label', 'dup-root', '', 'NO')\n"
        "assert r2 is None\n"
        "r3 = ui_add('dup-list', {'tag': 'label', 'id': 'dup-new', 'text': 'YES'})\n"
        "assert r3 is not None\n"
        "r4 = ui_add('dup-list', {'tag': 'label', 'id': 'dup-new', 'text': 'AGAIN'})\n"
        "assert r4 is None\n"
        "r5 = ui_add('dup-list', 'label', 'dup-new', '', 'AGAIN')\n"
        "assert r5 is None\n", 0, 0) == MILOTIC_CHAI_OK, "chai duplicate-id ui_add rejected");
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

    CHECK(milotic_chai_eval(ctx,
          "def tap(id): pass\ndef edit(value, id): pass\ndef send(value, id): pass\n"
          "ui_add('dup-list', {'tag':'text-field','id':'entry','on_click':'tap','on_input':'edit','on_submit':'send'})", 0, 0)
          == MILOTIC_CHAI_OK, "create dynamic entry with independent handlers");
    milotic_chai_tick(ctx, 640, 400, 2000000000ULL);
    milotic_focus(ui, milotic_find(ui, "entry", 0));
    milotic_event_t ev;
    milotic_key(ui, 0, 'x', 0, 1);
    CHECK(milotic_poll_event(ui, &ev) && ev.kind == MILOTIC_EVENT_INPUT && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "edit", 4), "dynamic input registration");
    milotic_key(ui, MILOTIC_HID_ENTER, 0, 0, 1);
    CHECK(milotic_poll_event(ui, &ev) && ev.kind == MILOTIC_EVENT_SUBMIT && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "send", 4), "dynamic submit registration");

    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C3. Duplicate-ID Rejection Before Dynamic Node Creation");
}

static void test_dynamic_input_ui_add(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "input alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "input init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(load_input_fixture(ui), "input fixture");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);

    CHECK(milotic_chai_eval(ctx,
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-bad', 'type': 'bogus'}) is None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-bad-num', 'type': 5}) is None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-bad-empty', 'type': ''}) is None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-def', 'text': 'Hello'}) is not None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-text', 'type': 'text'}) is not None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-search', 'type': 'search'}) is not None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-check', 'type': 'checkbox'}) is not None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-radio', 'type': 'radio'}) is not None\n"
        "assert ui_add('input-list', {'tag': 'input', 'id': 'in-num', 'type': 'number'}) is not None\n"
        "assert ui_add('input-list', 'input', 'in-pos', '', 'Pos') is not None\n"
        "assert ui_add('input-list', {'tag': 'label', 'id': 'lbl-type-ignored', 'text': 'L', 'type': 'bogus'}) is not None\n",
        0, 0) == MILOTIC_CHAI_OK, "chai dynamic input ui_add variants");

    CHECK(dynamic_inputs_match(ui, "in-def"), "rejected types allocate nothing and inputs match native selectors");

    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C4. Dynamic ui_add input Tag Mapping, Type Validation & Non-Input Isolation");
}

static void test_dynamic_semantic_tags_ui_add(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "tag alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "tag init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(load_semantic_tag_fixture(ui), "tag fixture");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);

    CHECK(milotic_chai_eval(ctx,
        "assert ui_add('tag-list', {'tag': 'main', 'id': 'tag-main'}) is not None\n"
        "assert ui_add('tag-list', {'tag': 'nav', 'id': 'tag-nav'}) is not None\n"
        "assert ui_add('tag-list', {'tag': 'section', 'id': 'tag-section'}) is not None\n"
        "assert ui_add('tag-list', {'tag': 'aside', 'id': 'tag-aside'}) is not None\n"
        "assert ui_add('tag-list', {'tag': 'footer', 'id': 'tag-footer'}) is not None\n"
        "assert ui_add('tag-list', 'nav', 'tag-nav-pos') is not None\n"
        "assert ui_add('tag-section', {'tag': 'label', 'id': 'tag-inner', 'text': 'Inner'}) is not None\n"
        "assert ui_add('tag-list', {'tag': 'mains', 'id': 'tag-bad1'}) is None\n"
        "assert ui_add('tag-list', 'foot', 'tag-bad2') is None\n",
        0, 0) == MILOTIC_CHAI_OK, "chai dynamic semantic tag ui_add variants");

    CHECK(semantic_tag_nodes_match(ui), "semantic tags map to distinct native tags and match own selectors");

    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C5. Dynamic ui_add Semantic Container Tags (main/nav/section/aside/footer) & Near-Miss Rejection");
}

static void test_dynamic_class_list_ui_add(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "class alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "class init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(load_class_list_fixture(ui), "class fixture");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);

    CHECK(milotic_chai_eval(ctx,
        "assert ui_add('cls-list', {'tag': 'box', 'id': 'cls-spec', 'class': 'c01 c02 c03 c04 c05 c06 c07 c08 c09 c10'}) is not None\n"
        "assert ui_add('cls-list', 'box', 'cls-pos', 'z01 z02 z03 z04 z05 z06 z07 z08 z09 z10') is not None\n",
        0, 0) == MILOTIC_CHAI_OK, "chai dynamic class list ui_add variants");

    CHECK(class_list_nodes_match(ui), "whitespace-separated class lists keep all 10 classes and match last via CSS");

    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C6. Dynamic ui_add Whitespace-Separated Class Lists (10 Classes, Last Matched via CSS)");
}

static void test_fifo_two_input_drain_delayed(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "fifo2 alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "fifo2 init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "fifo2 css");
    CHECK(milotic_load_uiml(ui,
        "<window><text-field id=\"entry\" on-input=\"on_entry_with_a_handler_name_longer_than_the_old_sixty_four_byte_limit\"/><label id=\"echo\">0</label></window>",
        0, NULL) == MILOTIC_OK, "fifo2 uiml");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);
    CHECK(milotic_chai_eval(ctx,
        "n = ''\n"
        "def on_entry_with_a_handler_name_longer_than_the_old_sixty_four_byte_limit(v, id):\n"
        "    global n\n"
        "    n += v + ':'\n"
        "    ui.get('echo').text(n)\n", 0, 0) == MILOTIC_CHAI_OK, "fifo2 eval");
    int32_t entry = milotic_find(ui, "entry", 5);
    CHECK(entry >= 0, "fifo2 find entry");
    milotic_focus(ui, entry);
    CHECK(milotic_key(ui, 0, 'a', 0, 1) == MILOTIC_EVENT_INPUT, "fifo2 first input");
    CHECK(milotic_key(ui, 0, 'b', 0, 1) == MILOTIC_EVENT_INPUT, "fifo2 second input");
    CHECK(milotic_chai_pump(ctx) == MILOTIC_CHAI_OK, "fifo2 delayed pump drains both inputs");
    int32_t echo = milotic_find(ui, "echo", 4);
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 5 && memcmp(tptr, "a:ab:", 5) == 0, "fifo2 both queued input callbacks ran in FIFO order");
    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C7. FIFO Delayed Two-Input Callback Drain");
}

static const char *STATE_UIML =
    "<window title=\"State Test\" width=\"640\" height=\"400\">\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"echo\" bind-text=\"count\">0</label>\n"
    "  </box>\n"
    "</window>\n";

static void test_ui_state_and_bind_text(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "state alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "state init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(ui != NULL, "state ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "state css");
    CHECK(milotic_load_uiml(ui, STATE_UIML, 0, NULL) == MILOTIC_OK, "state uiml");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);
    int32_t echo = milotic_find(ui, "echo", 4);
    CHECK(echo >= 0, "state find echo");

    CHECK(milotic_chai_eval(ctx,
        "assert ui_state_get('count') is None\n"
        "assert ui_state_get('') is None\n"
        "ui_state_set('count', 41)\n"
        "v = ui_state_get('count')\n"
        "assert v == 41 and type(v) is int\n"
        "assert ui_state_get('missing') is None\n", 0, 0) == MILOTIC_CHAI_OK,
        "chai ui_state int set/get and unset");
    milotic_chai_tick(ctx, 640, 400, 1010000000ULL);
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 2 && memcmp(tptr, "41", 2) == 0, "chai bind-text echoes integer state");

    CHECK(milotic_chai_eval(ctx,
        "assert ui_state_set('fraction', -0.125) and ui_state_get('fraction') == -0.125\n"
        "ui_state_set('count', -7)\n"
        "assert ui_state_get('count') == -7\n", 0, 0) == MILOTIC_CHAI_OK, "chai ui_state negative int");
    milotic_chai_tick(ctx, 640, 400, 1020000000ULL);
    tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 2 && memcmp(tptr, "-7", 2) == 0, "chai bind-text echoes negative int");

    CHECK(milotic_chai_eval(ctx,
        "ui_state_set('count', 'caf\xc3\xa9')\n"
        "assert ui_state_get('count') == 'caf\xc3\xa9'\n", 0, 0) == MILOTIC_CHAI_OK,
        "chai ui_state UTF8 text");
    milotic_chai_tick(ctx, 640, 400, 1030000000ULL);
    tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 5 && memcmp(tptr, "caf\xc3\xa9", 5) == 0, "chai bind-text echoes UTF8 state");

    CHECK(milotic_chai_eval(ctx,
        "ui_state_set('count', True)\n"
        "assert ui_state_get('count') is True\n"
        "ui_state_set('other', 'keep')\n"
        "assert ui_state_get('other') == 'keep' and ui_state_get('count') is True\n"
        "ui_state_set('count', None)\n"
        "assert ui_state_get('count') is None\n"
        "assert ui_state_get('other') == 'keep'\n"
        "ui_state_set('other', False)\n"
        "assert not ui_state_set('other', 2147483648)\n"
        "assert ui_state_get('other') is False\n", 0, 0) == MILOTIC_CHAI_OK,
        "chai ui_state bool/independent/unset");

    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C8. Script ui_state_get/set (bool, i32, UTF8, unset) & bind-text");
}

static void test_computed_state_watchers(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "computed alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "computed init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(ui != NULL, "computed ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "computed css");
    CHECK(milotic_load_uiml(ui, STATE_UIML, 0, NULL) == MILOTIC_OK, "computed uiml");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);

    CHECK(milotic_chai_eval(ctx,
        "def calc_total():\n"
        "    return ui_state_get('price') * ui_state_get('qty')\n"
        "def calc_display():\n"
        "    return 'T=' + str(ui_state_get('total'))\n"
        "watch_runs = 0\n"
        "def on_price():\n"
        "    global watch_runs\n"
        "    watch_runs += 1\n"
        "    ui_state_set('watch_seen', ui_state_get('price'))\n"
        "    ui_state_set('watch_runs', watch_runs)\n"
        "def cyc_fn1():\n"
        "    return 1\n"
        "def cyc_fn2():\n"
        "    return 2\n"
        "ok_total = ui.computed('total', 'price qty', calc_total)\n"
        "ok_display = ui.computed('total_text', 'total', calc_display)\n"
        "ok_watch = ui.watch('price', on_price)\n"
        "cyc_self = ui.computed('cyc_self', 'cyc_self', cyc_fn1)\n"
        "cyc_first = ui.computed('cyc_b', 'cyc_a', cyc_fn1)\n"
        "cyc_rev = ui.computed('cyc_a', 'cyc_b', cyc_fn2)\n"
        "assert ok_total is True and ok_display is True and ok_watch is True\n"
        "assert cyc_self is False and cyc_first is True and cyc_rev is False\n", 0, 0) == MILOTIC_CHAI_OK,
        "chai computed/watch registration and cycle rejection");

    CHECK(set_reaction_inputs(ui), "set price and quantity");
    CHECK(milotic_chai_pump(ctx) == MILOTIC_CHAI_OK, "chai pump computed chain and watcher");
    CHECK(reaction_outputs_match(ui), "computed chain and coalesced watcher read latest state");

    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C9. Computed State Chain, Coalesced Watcher & Cycle Rejection");
}

static void test_event_snapshot_and_control(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "event alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "event init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(ui != NULL, "event ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "event css");
    CHECK(milotic_load_uiml(ui, EVENT_UIML, 0, NULL) == MILOTIC_OK, "event uiml");
    milotic_chai_tick(ctx, 640, 400, 1000000000ULL);

    CHECK(milotic_chai_eval(ctx,
        "clicks = 0\n"
        "outside_count = 0\n"
        "def inside(id):\n"
        "    global clicks\n"
        "    e = ui.event()\n"
        "    clicks += 1\n"
        "    ui_state_set('ev_in_id', e['id'])\n"
        "    ui_state_set('ev_in_cur', e['current_id'])\n"
        "    ui_state_set('ev_type', e['type'])\n"
        "    if clicks == 2:\n"
        "        ui_state_set('ev_stop_ok', ui.stop_propagation())\n"
        "def outside(id):\n"
        "    global outside_count\n"
        "    e = ui.event()\n"
        "    outside_count += 1\n"
        "    ui_state_set('ev_out_id', e['id'])\n"
        "    ui_state_set('ev_out_cur', e['current_id'])\n"
        "    ui_state_set('outside_count', outside_count)\n"
        "assert callable(ui.event) and callable(ui.stop_propagation)\n"
        "assert callable(ui.prevent_default)\n", 0, 0) == MILOTIC_CHAI_OK, "chai event eval");

    int32_t inner = milotic_find(ui, "inner", 5);
    CHECK(inner >= 0, "event find inner");
    milotic_focus(ui, inner);
    CHECK(milotic_key(ui, MILOTIC_HID_ENTER, 0, 0, 1) == MILOTIC_EVENT_CLICK, "Enter clicks focused button");
    CHECK(milotic_chai_pump(ctx) == MILOTIC_CHAI_OK, "pump bubbles Enter click");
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
    CHECK(milotic_chai_pump(ctx) == MILOTIC_CHAI_OK, "pump stopped click");
    CHECK(ev_state_bool(ui, "ev_stop_ok", 1), "stop_propagation returned true");
    CHECK(ev_state_int(ui, "outside_count", 1), "stop_propagation prevented outer on second click");

    milotic_chai_destroy(ctx);
    free(arena);
    report_suite("C10. Event Snapshot, Bubble, stop_propagation & prevent_default APIs");
}

static int32_t chai_pf_eval(void *ctx, const char *src) {
    return milotic_chai_eval((milotic_chai_ctx_t *)ctx, src, 0, 0);
}

static int32_t chai_pf_pump(void *ctx) {
    return milotic_chai_pump((milotic_chai_ctx_t *)ctx);
}

static const char *chai_pf_last_output(const void *ctx, uint32_t *out_len) {
    return milotic_chai_last_output((const milotic_chai_ctx_t *)ctx, out_len);
}

static uint32_t chai_pf_tick(void *ctx, int32_t w, int32_t h, uint64_t now_ns) {
    return milotic_chai_tick((milotic_chai_ctx_t *)ctx, w, h, now_ns);
}

static void test_handler_preflight(void) {
    const size_t heap = 1048576;
    size_t fp = milotic_chai_footprint(NULL, heap);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "preflight alloc arena");
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, heap);
    CHECK(ctx != NULL, "preflight init");
    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    CHECK(ui != NULL, "preflight ui");

    static const preflight_spec_t spec = {
        .eval = chai_pf_eval,
        .pump = chai_pf_pump,
        .last_output = chai_pf_last_output,
        .tick = chai_pf_tick,
        .err_handler = MILOTIC_CHAI_ERR_HANDLER,
        .noop_src = "ready = 1\n",
        .noncallable_num_src = "on_go = 42\n",
        .noncallable_str_src = "on_go = 'text'\n",
        .noncallable_obj_src = "on_go = {'call': 1}\n",
        .extra_before_recovery = NULL,
        .define_on_go_src =
            "calls = 0\n"
            "def on_go(id):\n"
            "    global calls\n"
            "    calls += 1\n"
            "    ui.get('lbl').text('OK:' + id + ':' + str(calls))\n",
        .assert_no_calls_src = "assert calls == 0\n",
        .define_c_dyn_src =
            "def on_c_dyn(id):\n"
            "    ui.get('lbl').text('CDYN:' + id)\n",
        .set_script_dyn_src = "ui.get('go').on('click', 'on_s_dyn')\n",
        .define_script_dyn_src =
            "def on_s_dyn(id):\n"
            "    ui.get('lbl').text('SDYN:' + id)\n",
        .break_script_dyn_str_src = "on_s_dyn = 'broken'\n",
        .break_script_dyn_null_src = "on_s_dyn = None\n",
        .restore_script_dyn_src =
            "def on_s_dyn(id):\n"
            "    global on_s_dyn\n"
            "    ui.get('lbl').text('REC:' + id)\n"
            "    on_s_dyn = None\n",
    };

    int ok = run_handler_preflight_fixture(ctx, ui, &spec);
    milotic_chai_destroy(ctx);
    free(arena);
    if (!ok) {
        g_fail++;
        return;
    }
    report_suite("C11. Handler Preflight (Missing, Non-Callable, Diagnostic, Recovery & Dynamic Replacement)");
}

int main(void) {
    test_chai_app_lifecycle_and_actions();
    test_multi_vm_isolation_and_safety();
    test_duplicate_id_rejection();
    test_dynamic_input_ui_add();
    test_dynamic_semantic_tags_ui_add();
    test_dynamic_class_list_ui_add();
    test_fifo_two_input_drain_delayed();
    test_ui_state_and_bind_text();
    test_computed_state_watchers();
    test_event_snapshot_and_control();
    test_handler_preflight();
    printf("[MILOTIC-CHAI-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
