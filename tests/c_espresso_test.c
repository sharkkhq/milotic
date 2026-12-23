/* ============================================================================
 * tests/c_espresso_test.c — Standalone C Verification Suite for Milotic + Espresso ES2025 JS
 *
 * Verifies:
 *   E1. Full UIML + CSS + Espresso ES2025 lifecycle, async/Promise microtasks,
 *       dynamic widget creation, event pump (click, toggle, input, resize, clipboard, interval),
 *       toast overlay painting & host action draining
 *   E2. Multi-VM isolation, fuel exhaustion safety & syntax/runtime error toast capture
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "milotic_espresso.h"
#include "dynamic_widgets.h"
#include "handler_preflight.h"

static int g_pass = 0, g_fail = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "  [FAIL] %s (line %d)\n", (msg), __LINE__); g_fail++; return; } \
} while (0)

static const char *APP_UIML =
    "<window title=\"Espresso Test\" width=\"640\" height=\"400\">\n"
    "  <header-bar>\n"
    "    <button id=\"btn-inc\" slot=\"end\" class=\"suggested\" on-click=\"on_inc\">+1</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"lbl\">Count: 0</label>\n"
    "    <switch id=\"sw\" on-toggle=\"on_sw\"/>\n"
    "    <text-field id=\"tf\" on-input=\"on_tf\"/>\n"
    "    <box id=\"list\" class=\"card\"/>\n"
    "    <viewport-3d id=\"vp\" width=\"200\" height=\"100\"/>\n"
    "  </box>\n"
    "</window>\n";

static const char *APP_JS =
    "let count = 0;\n"
    "ui_set_handler('btn-inc', 'toggle', 'on_sw');\n"
    "function on_inc(id) {\n"
    "  count += 1;\n"
    "  if (id !== 'btn-inc') throw new Error('expected string id btn-inc, got ' + id);\n"
    "  ui.get('lbl').text(`Count: ${count}`);\n"
    "  app.toast(`Clicked ${id}`, 2500);\n"
    "}\n"
    "function on_sw(checked, id) {\n"
    "  ui.get('lbl').text(checked ? 'SW:ON' : 'SW:OFF');\n"
    "}\n"
    "function on_tf(val, id) {\n"
    "  ui.get('lbl').text('TF:' + val);\n"
    "}\n"
    "function on_resize(w, h) {\n"
    "  ui.get('lbl').text(`Size: ${w}x${h}`);\n"
    "}\n"
    "function on_clipboard_data(s) {\n"
    "  ui.get('lbl').text('Clip: ' + s);\n"
    "}\n"
    "function on_tick() {\n"
    "  count += 10;\n"
    "  ui.get('lbl').text(`Tick: ${count}`);\n"
    "}\n"
    "for (const name of ['Alpha', 'Beta']) {\n"
    "  ui.get('list').add({ tag: 'label', text: name });\n"
    "}\n"
    "Promise.resolve('AsyncReady').then((m) => ui.get('lbl').text(m));\n"
    "app.every(250, 'on_tick');\n"
    "clipboard.set('copied-from-js');\n";

static void test_e1_lifecycle(void) {
    size_t sdk_len = 0;
    const char *sdk = milotic_espresso_sdk_js(&sdk_len);
    CHECK(sdk != NULL && sdk_len > 100, "embedded sdk_ui.js present");

    size_t fp = milotic_espresso_footprint(NULL, 0);
    CHECK(fp >= 2u * 1024u * 1024u, "footprint sane");
    void *arena = malloc(fp);
    CHECK(arena != NULL, "alloc arena");

    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 0);
    CHECK(ectx != NULL, "milotic_espresso_init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(ui != NULL, "milotic_espresso_ui");

    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "default css");
    CHECK(milotic_load_uiml(ui, APP_UIML, 0, NULL) == MILOTIC_OK, "load uiml");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);

    CHECK(milotic_espresso_eval(ectx, APP_JS, 0, 0) == MILOTIC_ESPRESSO_OK, "eval APP_JS + Promise microtasks");

    /* Verify Promise.resolve().then(...) ran and updated label */
    int32_t lbl_id = milotic_find(ui, "lbl", 3);
    CHECK(lbl_id >= 0, "find lbl");
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, lbl_id, &tlen);
    CHECK(tptr && tlen == 10 && memcmp(tptr, "AsyncReady", 10) == 0, "Promise microtask updated label");

    /* Verify viewportRect() returned object from JS */
    CHECK(milotic_espresso_eval(ectx, "const r = ui.get('vp').viewportRect(); if (!r || r.w !== 200 || r.h !== 100) throw new Error('bad vp');", 0, 0) == MILOTIC_ESPRESSO_OK, "viewportRect() matches");

    /* Verify real UI click -> milotic_espresso_pump -> on_inc(id) callback! */
    int32_t btn_id = milotic_find(ui, "btn-inc", 7);
    CHECK(btn_id >= 0, "find btn-inc");
    milotic_rect_t br;
    CHECK(milotic_get_node_rect(ui, btn_id, &br) == 1 && br.w > 0 && br.h > 0, "btn-inc rect valid");
    int32_t bx = br.x + br.w / 2, by = br.y + br.h / 2;
    milotic_pointer_move(ui, bx, by);
    milotic_pointer_button(ui, bx, by, 1, 1);
    milotic_pointer_button(ui, bx, by, 1, 0);
    CHECK(milotic_espresso_pump(ectx) == MILOTIC_ESPRESSO_OK, "pump click event to JS on_inc");
    tptr = milotic_get_text(ui, lbl_id, &tlen);
    CHECK(tptr && tlen == 8 && memcmp(tptr, "Count: 1", 8) == 0, "on_inc updated label via real click pump");

    /* Verify resize, clipboard & interval callbacks */
    CHECK(milotic_espresso_notify_resize(ectx, 800, 600) == MILOTIC_ESPRESSO_OK, "notify_resize");
    tptr = milotic_get_text(ui, lbl_id, &tlen);
    CHECK(tptr && tlen == 13 && memcmp(tptr, "Size: 800x600", 13) == 0, "on_resize updated label");

    CHECK(milotic_espresso_supply_clipboard(ectx, "Pasted!", 7) == MILOTIC_ESPRESSO_OK, "supply_clipboard");
    tptr = milotic_get_text(ui, lbl_id, &tlen);
    CHECK(tptr && tlen == 13 && memcmp(tptr, "Clip: Pasted!", 13) == 0, "on_clipboard_data updated label");

    CHECK(milotic_espresso_fire_interval(ectx) == MILOTIC_ESPRESSO_OK, "fire_interval");
    tptr = milotic_get_text(ui, lbl_id, &tlen);
    CHECK(tptr && tlen == 8 && memcmp(tptr, "Tick: 11", 8) == 0, "on_tick updated label");

    /* Drain host actions: interval + clipboard copy */
    int saw_interval = 0, saw_clip = 0;
    milotic_espresso_action_t act;
    while (milotic_espresso_poll_action(ectx, &act)) {
        if (act.kind == MILOTIC_ESPRESSO_ACT_INTERVAL && act.a == 250) saw_interval = 1;
        if (act.kind == MILOTIC_ESPRESSO_ACT_CLIP_COPY && act.text_len == 14 && memcmp(act.text_ptr, "copied-from-js", 14) == 0) saw_clip = 1;
    }
    CHECK(saw_interval && saw_clip, "drained interval & clipboard actions");

    /* Paint ARGB & RGBA with toast active and verify toast pill actually drew visible dark pill pixels! */
    uint32_t *fb0 = (uint32_t *)calloc(640u * 400u, sizeof(uint32_t));
    uint32_t *fb1 = (uint32_t *)calloc(640u * 400u, sizeof(uint32_t));
    milotic_espresso_dismiss_toast(ectx);
    CHECK(milotic_espresso_paint(ectx, fb0, 640, 400, 640) >= 1, "paint ARGB without toast");
    CHECK(milotic_espresso_eval(ectx, "app.toast('Hello ES2025', 2000);", 0, 0) == MILOTIC_ESPRESSO_OK, "show toast");
    CHECK(milotic_espresso_paint(ectx, fb1, 640, 400, 640) >= 1, "paint ARGB with toast");
    CHECK(memcmp(fb0, fb1, 640u * 400u * sizeof(uint32_t)) != 0, "toast overlay visibly painted onto framebuffer");
    CHECK(milotic_espresso_paint_rgba(ectx, fb1, 640, 400, 640) >= 1, "paint RGBA with toast");
    milotic_espresso_dismiss_toast(ectx);

    /* Verify Symbol() passed to text() throws cleanly without wiping existing label text */
    CHECK(milotic_espresso_eval(ectx, "ui.get('lbl').text('KEEP_ME');", 0, 0) == MILOTIC_ESPRESSO_OK, "set KEEP_ME");
    CHECK(milotic_espresso_eval(ectx, "ui.get('lbl').text(Symbol('s'));", 0, 0) == MILOTIC_ESPRESSO_ERR_RUNTIME, "Symbol() text throws");
    tptr = milotic_get_text(ui, lbl_id, &tlen);
    CHECK(tptr && tlen == 7 && memcmp(tptr, "KEEP_ME", 7) == 0, "throwing text() preserved existing label");

    /* Verify WM events (close button click -> EVENT_CLOSE_REQUESTED) are NOT consumed by milotic_espresso_pump! */
    milotic_pointer_move(ui, 18, 18);
    milotic_pointer_button(ui, 18, 18, 1, 1);
    milotic_pointer_button(ui, 18, 18, 1, 0);
    CHECK(milotic_espresso_pump(ectx) == MILOTIC_ESPRESSO_OK, "pump leaves WM event intact");
    milotic_event_t wm_ev;
    memset(&wm_ev, 0, sizeof(wm_ev));
    CHECK(milotic_poll_event(ui, &wm_ev) == 1 && wm_ev.kind == MILOTIC_EVENT_CLOSE_REQUESTED,
          "host milotic_poll_event still receives EVENT_CLOSE_REQUESTED");
    CHECK(!milotic_set_handler(ui, 0, MILOTIC_HANDLER_CLOSE, "confirmClose", 0) &&
          !milotic_espresso_eval(ectx, "function confirmClose(id) { if (!ui.preventDefault()) throw new Error('close'); }", 0, 0),
          "install cancelable close handler");
    milotic_pointer_button(ui, 18, 18, 1, 1);
    CHECK(milotic_pointer_button(ui, 18, 18, 1, 0) == MILOTIC_EVENT_CLOSE_REQUESTED &&
          !milotic_espresso_pump(ectx) && !milotic_poll_event(ui, &wm_ev), "preventDefault suppresses host close");

    milotic_espresso_destroy(ectx);
    free(fb0);
    free(fb1);
    free(arena);
    printf("[PASS] E1. Full UIML + CSS + Espresso ES2025 Lifecycle, Promises, Events & Toast\n");
    g_pass++;
}

static void test_e2_isolation_and_safety(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *a1 = malloc(fp), *a2 = malloc(fp);
    milotic_espresso_ctx_t *c1 = milotic_espresso_init(a1, fp, NULL, 1024u * 1024u);
    milotic_espresso_ctx_t *c2 = milotic_espresso_init(a2, fp, NULL, 1024u * 1024u);
    CHECK(c1 && c2, "two isolated Espresso VMs initialized");

    milotic_load_default_css(milotic_espresso_ui(c1), NULL);
    milotic_load_uiml(milotic_espresso_ui(c1), "<window><label id=\"x\">A</label></window>", 0, NULL);
    milotic_load_default_css(milotic_espresso_ui(c2), NULL);
    milotic_load_uiml(milotic_espresso_ui(c2), "<window><label id=\"x\">B</label></window>", 0, NULL);

    CHECK(milotic_espresso_eval(c1, "var secret = 111; ui.get('x').text('VM1');", 0, 0) == MILOTIC_ESPRESSO_OK, "vm1 eval");
    CHECK(milotic_espresso_eval(c2, "if (typeof secret !== 'undefined') throw new Error('leak'); ui.get('x').text('VM2');", 0, 0) == MILOTIC_ESPRESSO_OK, "vm2 isolated");

    /* Fuel exhaustion safety */
    CHECK(milotic_espresso_eval(c1, "while (true) {}", 0, 5000) == MILOTIC_ESPRESSO_ERR_FUEL, "infinite loop halted by fuel");

    /* Runtime error captures exception string & surfaces toast */
    CHECK(milotic_espresso_eval(c1, "throw new TypeError('boom_es');", 0, 0) == MILOTIC_ESPRESSO_ERR_RUNTIME, "runtime error returned");
    uint32_t olen = 0;
    const char *out = milotic_espresso_last_output(c1, &olen);
    CHECK(out && olen > 0 && strstr(out, "boom_es") != NULL, "exception captured in last_output");

    milotic_espresso_gc_collect(c1);
    milotic_espresso_destroy(c1);
    milotic_espresso_destroy(c2);
    free(a1);
    free(a2);
    printf("[PASS] E2. Multi-VM Isolation, Fuel Exhaustion & Exception Capture\n");
    g_pass++;
}

static void test_duplicate_id_rejection(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "dup alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "dup init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "dup css");
    CHECK(milotic_load_uiml(ui,
        "<window><label id=\"dup-root\">ORIG</label><box id=\"dup-list\"/></window>",
        0, NULL) == MILOTIC_OK, "dup uiml");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);

    int32_t root_id = milotic_find(ui, "dup-root", 0);
    int32_t list_id = milotic_find(ui, "dup-list", 0);
    CHECK(root_id >= 0 && list_id >= 0, "dup find seeded nodes");

    CHECK(milotic_espresso_eval(ectx,
        "const r1 = ui_add('dup-list', { tag: 'label', id: 'dup-root', text: 'NO' });\n"
        "if (r1 !== null) throw new Error('dup spec accepted');\n"
        "const r2 = ui_add('dup-list', 'label', 'dup-root', '', 'NO');\n"
        "if (r2 !== null) throw new Error('dup positional accepted');\n"
        "let reads = 0;\n"
        "const r3 = ui_add('dup-list', { tag: 'label', get id() { reads++; return 'dup-new'; }, text: 'YES' });\n"
        "if (reads !== 1) throw new Error('id getter read more than once');\n"
        "if (r3 === null) throw new Error('fresh rejected');\n"
        "const r4 = ui_add('dup-list', { tag: 'label', id: 'dup-new', text: 'AGAIN' });\n"
        "if (r4 !== null) throw new Error('fresh dup spec accepted');\n"
        "const r5 = ui_add('dup-list', 'label', 'dup-new', '', 'AGAIN');\n"
        "if (r5 !== null) throw new Error('fresh dup positional accepted');\n",
        0, 0) == MILOTIC_ESPRESSO_OK, "espresso duplicate-id ui_add rejected");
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

    CHECK(milotic_espresso_eval(ectx,
          "function tap() {} function edit() {} function send() {}\n"
          "if (ui_add('dup-list', 'list', 'short-list') === null) throw new Error('list rejected');"
          "ui_add('dup-list', {tag:'text-field', id:'entry', on_click:'tap', on_input:'edit', on_submit:'send'})", 0, 0)
          == MILOTIC_ESPRESSO_OK, "create dynamic entry with independent handlers");
    milotic_espresso_tick(ectx, 640, 400, 2000000000ULL);
    milotic_focus(ui, milotic_find(ui, "entry", 0));
    milotic_event_t ev;
    milotic_key(ui, 0, 'x', 0, 1);
    CHECK(milotic_poll_event(ui, &ev) && ev.kind == MILOTIC_EVENT_INPUT && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "edit", 4), "dynamic input registration");
    milotic_key(ui, MILOTIC_HID_ENTER, 0, 0, 1);
    CHECK(milotic_poll_event(ui, &ev) && ev.kind == MILOTIC_EVENT_SUBMIT && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "send", 4), "dynamic submit registration");

    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E3. Duplicate-ID Rejection Before Dynamic Node Creation\n");
    g_pass++;
}

static void test_dynamic_input_ui_add(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "input alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "input init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(load_input_fixture(ui), "input fixture");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);

    CHECK(milotic_espresso_eval(ectx,
        "const bad1 = ui_add('input-list', { tag: 'input', id: 'in-bad', type: 'bogus' });\n"
        "if (bad1 !== null) throw new Error('bad type accepted');\n"
        "const bad2 = ui_add('input-list', { tag: 'input', id: 'in-bad-num', type: 5 });\n"
        "if (bad2 !== null) throw new Error('numeric type accepted');\n"
        "const bad3 = ui_add('input-list', { tag: 'input', id: 'in-bad-empty', type: '' });\n"
        "if (bad3 !== null) throw new Error('empty type accepted');\n"
        "let labelTypeReads = 0;\n"
        "const rl = ui_add('input-list', { tag: 'label', id: 'lbl-type-ignored', text: 'L', get type() { labelTypeReads++; return 'bogus'; } });\n"
        "if (rl === null) throw new Error('label rejected');\n"
        "if (labelTypeReads !== 0) throw new Error('type read for non-input: ' + labelTypeReads);\n"
        "let inputTypeReads = 0;\n"
        "const ri = ui_add('input-list', { tag: 'input', id: 'in-get', get type() { inputTypeReads++; return 'search'; } });\n"
        "if (ri === null) throw new Error('input getter rejected');\n"
        "if (inputTypeReads !== 1) throw new Error('type getter reads: ' + inputTypeReads);\n"
        "let pairTypeReads = 0; let pairIdReads = 0;\n"
        "const rg = ui_add('input-list', { tag: 'input', get id() { pairIdReads++; return 'in-both'; }, get type() { pairTypeReads++; return 'radio'; } });\n"
        "if (rg === null || pairTypeReads !== 1 || pairIdReads !== 1) throw new Error('pair getter reads: ' + pairTypeReads + '/' + pairIdReads);\n"
        "if (ui_add('input-list', { tag: 'input', id: 'in-def', text: 'Hello' }) === null) throw new Error('default input rejected');\n"
        "if (ui_add('input-list', { tag: 'input', id: 'in-text', type: 'text' }) === null) throw new Error('text rejected');\n"
        "if (ui_add('input-list', { tag: 'input', id: 'in-search', type: 'search' }) === null) throw new Error('search rejected');\n"
        "if (ui_add('input-list', { tag: 'input', id: 'in-check', type: 'checkbox' }) === null) throw new Error('checkbox rejected');\n"
        "if (ui_add('input-list', { tag: 'input', id: 'in-radio', type: 'radio' }) === null) throw new Error('radio rejected');\n"
        "if (ui_add('input-list', { tag: 'input', id: 'in-num', type: 'number' }) === null) throw new Error('number rejected');\n"
        "if (ui_add('input-list', 'input', 'in-pos', '', 'Pos') === null) throw new Error('positional input rejected');\n",
        0, 0) == MILOTIC_ESPRESSO_OK, "espresso dynamic input ui_add variants");

    CHECK(dynamic_inputs_match(ui, "lbl-type-ignored"), "rejected types allocate nothing and inputs match native selectors");

    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E4. Dynamic ui_add input Tag Mapping, Type Validation & Single-Read Getters\n");
    g_pass++;
}

static void test_dynamic_semantic_tags_ui_add(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "tag alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "tag init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(load_semantic_tag_fixture(ui), "tag fixture");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);

    CHECK(milotic_espresso_eval(ectx,
        "if (ui_add('tag-list', { tag: 'main', id: 'tag-main' }) === null) throw new Error('main rejected');\n"
        "if (ui_add('tag-list', { tag: 'nav', id: 'tag-nav' }) === null) throw new Error('nav rejected');\n"
        "if (ui_add('tag-list', { tag: 'section', id: 'tag-section' }) === null) throw new Error('section rejected');\n"
        "if (ui_add('tag-list', { tag: 'aside', id: 'tag-aside' }) === null) throw new Error('aside rejected');\n"
        "if (ui_add('tag-list', { tag: 'footer', id: 'tag-footer' }) === null) throw new Error('footer rejected');\n"
        "if (ui_add('tag-list', 'nav', 'tag-nav-pos') === null) throw new Error('positional nav rejected');\n"
        "if (ui_add('tag-section', { tag: 'label', id: 'tag-inner', text: 'Inner' }) === null) throw new Error('nested label rejected');\n"
        "if (ui_add('tag-list', { tag: 'mains', id: 'tag-bad1' }) !== null) throw new Error('near-miss mains accepted');\n"
        "if (ui_add('tag-list', 'foot', 'tag-bad2') !== null) throw new Error('near-miss foot accepted');\n",
        0, 0) == MILOTIC_ESPRESSO_OK, "espresso dynamic semantic tag ui_add variants");

    CHECK(semantic_tag_nodes_match(ui), "semantic tags map to distinct native tags and match own selectors");

    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E5. Dynamic ui_add Semantic Container Tags (main/nav/section/aside/footer) & Near-Miss Rejection\n");
    g_pass++;
}

static void test_dynamic_class_list_ui_add(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "class alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "class init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(load_class_list_fixture(ui), "class fixture");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);

    CHECK(milotic_espresso_eval(ectx,
        "try { ui_add('cls-list', {tag: 'box', id: 'cls-spec', get class() { throw new Error('abort'); }}); } catch (e) {}\n"
        "if (ui_add('cls-list', { tag: 'box', id: 'cls-spec', class: 'c01\\tc02 c03 c04 c05 c06 c07 c08 c09  c10' }) === null) throw new Error('spec class list');\n"
        "if (ui_add('cls-list', 'box', 'cls-pos', 'z01 z02 z03 z04 z05 z06 z07 z08 z09 z10') === null) throw new Error('pos class list');\n",
        0, 0) == MILOTIC_ESPRESSO_OK, "espresso dynamic class list ui_add variants");

    CHECK(class_list_nodes_match(ui), "whitespace-separated class lists keep all 10 classes and match last via CSS");

    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E6. Dynamic ui_add Whitespace-Separated Class Lists (10 Classes, Last Matched via CSS)\n");
    g_pass++;
}

static void test_fifo_two_input_drain_delayed(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "fifo2 alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "fifo2 init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "fifo2 css");
    CHECK(milotic_load_uiml(ui,
        "<window><text-field id=\"entry\" on-input=\"on_entry_with_a_handler_name_longer_than_the_old_sixty_four_byte_limit\"/><label id=\"echo\">0</label></window>",
        0, NULL) == MILOTIC_OK, "fifo2 uiml");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);
    CHECK(milotic_espresso_eval(ectx,
        "var n = '';\n"
        "function on_entry_with_a_handler_name_longer_than_the_old_sixty_four_byte_limit(v, id) {\n"
        "  n += v + ':';\n"
        "  ui.get('echo').text(n);\n"
        "}\n", 0, 0) == MILOTIC_ESPRESSO_OK, "fifo2 eval");
    int32_t entry = milotic_find(ui, "entry", 5);
    CHECK(entry >= 0, "fifo2 find entry");
    milotic_focus(ui, entry);
    CHECK(milotic_key(ui, 0, 'a', 0, 1) == MILOTIC_EVENT_INPUT, "fifo2 first input");
    CHECK(milotic_key(ui, 0, 'b', 0, 1) == MILOTIC_EVENT_INPUT, "fifo2 second input");
    CHECK(milotic_espresso_pump(ectx) == MILOTIC_ESPRESSO_OK, "fifo2 delayed pump drains both inputs");
    int32_t echo = milotic_find(ui, "echo", 4);
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 5 && memcmp(tptr, "a:ab:", 5) == 0, "fifo2 both queued input callbacks ran in FIFO order");
    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E7. FIFO Delayed Two-Input Callback Drain\n");
    g_pass++;
}

static const char *STATE_UIML =
    "<window title=\"State Test\" width=\"640\" height=\"400\">\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"echo\" bind-text=\"count\">0</label>\n"
    "  </box>\n"
    "</window>\n";

static void test_ui_state_and_bind_text(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "state alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "state init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(ui != NULL, "state ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "state css");
    CHECK(milotic_load_uiml(ui, STATE_UIML, 0, NULL) == MILOTIC_OK, "state uiml");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);
    int32_t echo = milotic_find(ui, "echo", 4);
    CHECK(echo >= 0, "state find echo");

    CHECK(milotic_espresso_eval(ectx,
        "if (ui_state_get('count') !== null) throw new Error('unset');\n"
        "if (ui_state_get('') !== null) throw new Error('empty name');\n"
        "ui_state_set('count', 41);\n"
        "if (ui_state_get('count') !== 41 || typeof ui_state_get('count') !== 'number') throw new Error('int');\n"
        "if (ui_state_get('missing') !== null) throw new Error('missing');\n", 0, 0) == MILOTIC_ESPRESSO_OK,
        "espresso ui_state int set/get and unset");
    milotic_espresso_tick(ectx, 640, 400, 1010000000ULL);
    uint32_t tlen = 0;
    const char *tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 2 && memcmp(tptr, "41", 2) == 0, "espresso bind-text echoes integer state");

    CHECK(milotic_espresso_eval(ectx,
        "if (!ui_state_set('fraction', -0.125) || ui_state_get('fraction') !== -0.125) throw new Error('fraction');\n"
        "ui_state_set('count', -7);\n"
        "if (ui_state_get('count') !== -7) throw new Error('neg');\n", 0, 0) == MILOTIC_ESPRESSO_OK,
        "espresso ui_state negative int");
    milotic_espresso_tick(ectx, 640, 400, 1020000000ULL);
    tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 2 && memcmp(tptr, "-7", 2) == 0, "espresso bind-text echoes negative int");

    CHECK(milotic_espresso_eval(ectx,
        "ui_state_set('count', 'caf\xc3\xa9');\n"
        "if (ui_state_get('count') !== 'caf\xc3\xa9') throw new Error('utf8');\n", 0, 0) == MILOTIC_ESPRESSO_OK,
        "espresso ui_state UTF8 text");
    milotic_espresso_tick(ectx, 640, 400, 1030000000ULL);
    tptr = milotic_get_text(ui, echo, &tlen);
    CHECK(tptr && tlen == 5 && memcmp(tptr, "caf\xc3\xa9", 5) == 0, "espresso bind-text echoes UTF8 state");

    CHECK(milotic_espresso_eval(ectx,
        "ui_state_set('count', true);\n"
        "if (ui_state_get('count') !== true) throw new Error('bool');\n"
        "ui_state_set('other', 'keep');\n"
        "if (ui_state_get('other') !== 'keep' || ui_state_get('count') !== true) throw new Error('independent');\n"
        "ui_state_set('count', null);\n"
        "if (ui_state_get('count') !== null) throw new Error('unset');\n"
        "if (ui_state_get('other') !== 'keep') throw new Error('other kept');\n"
        "ui_state_set('other', false);\n"
        "if (ui_state_set('other', 2147483648)) throw new Error('overflow');\n"
        "if (ui_state_get('other') !== false) throw new Error('false');\n", 0, 0) == MILOTIC_ESPRESSO_OK,
        "espresso ui_state bool/independent/unset");

    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E8. Script ui_state_get/set (bool, i32, UTF8, unset) & bind-text\n");
    g_pass++;
}

static void test_computed_state_watchers(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "computed alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "computed init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(ui != NULL, "computed ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "computed css");
    CHECK(milotic_load_uiml(ui, STATE_UIML, 0, NULL) == MILOTIC_OK, "computed uiml");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);

    CHECK(milotic_espresso_eval(ectx,
        "function calcTotal() { return ui_state_get('price') * ui_state_get('qty'); }\n"
        "function calcDisplay() { return 'T=' + ui_state_get('total'); }\n"
        "let watchRuns = 0;\n"
        "function onPrice() {\n"
        "  watchRuns += 1;\n"
        "  ui_state_set('watch_seen', ui_state_get('price'));\n"
        "  ui_state_set('watch_runs', watchRuns);\n"
        "}\n"
        "function cycFn1() { return 1; }\n"
        "function cycFn2() { return 2; }\n"
        "const okTotal = ui.computed('total', 'price qty', calcTotal);\n"
        "const okDisplay = ui.computed('total_text', 'total', calcDisplay);\n"
        "const okWatch = ui.watch('price', onPrice);\n"
        "const cycSelf = ui.computed('cyc_self', 'cyc_self', cycFn1);\n"
        "const cycFirst = ui.computed('cyc_b', 'cyc_a', cycFn1);\n"
        "const cycRev = ui.computed('cyc_a', 'cyc_b', cycFn2);\n"
        "if (okTotal !== true || okDisplay !== true || okWatch !== true) throw new Error('observe register');\n"
        "if (cycSelf !== false || cycFirst !== true || cycRev !== false) throw new Error('cycle reject');\n", 0, 0) == MILOTIC_ESPRESSO_OK,
        "espresso computed/watch registration and cycle rejection");

    CHECK(set_reaction_inputs(ui), "set price and quantity");
    CHECK(milotic_espresso_pump(ectx) == MILOTIC_ESPRESSO_OK, "espresso pump computed chain and watcher");
    CHECK(reaction_outputs_match(ui), "computed chain and coalesced watcher read latest state");

    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E9. Computed State Chain, Coalesced Watcher & Cycle Rejection\n");
    g_pass++;
}

static void test_event_snapshot_and_control(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "event alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "event init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(ui != NULL, "event ui");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "event css");
    CHECK(milotic_load_uiml(ui, EVENT_UIML, 0, NULL) == MILOTIC_OK, "event uiml");
    milotic_espresso_tick(ectx, 640, 400, 1000000000ULL);

    CHECK(milotic_espresso_eval(ectx,
        "let clicks = 0;\n"
        "let outsideCount = 0;\n"
        "function inside(id) {\n"
        "  const e = ui.event();\n"
        "  clicks += 1;\n"
        "  ui_state_set('ev_in_id', e.id);\n"
        "  ui_state_set('ev_in_cur', e.current_id);\n"
        "  ui_state_set('ev_type', e.type);\n"
        "  if (clicks === 2) ui_state_set('ev_stop_ok', ui.stopPropagation());\n"
        "}\n"
        "function outside(id) {\n"
        "  const e = ui.event();\n"
        "  outsideCount += 1;\n"
        "  ui_state_set('ev_out_id', e.id);\n"
        "  ui_state_set('ev_out_cur', e.current_id);\n"
        "  ui_state_set('outside_count', outsideCount);\n"
        "}\n"
        "if (typeof ui.event !== 'function' || typeof ui.stopPropagation !== 'function' ||\n"
        "    typeof ui.stop_propagation !== 'function' || typeof ui.preventDefault !== 'function' ||\n"
        "    typeof ui.prevent_default !== 'function') throw new Error('event api');\n", 0, 0) == MILOTIC_ESPRESSO_OK,
        "espresso event eval");

    int32_t inner = milotic_find(ui, "inner", 5);
    CHECK(inner >= 0, "event find inner");
    milotic_focus(ui, inner);
    CHECK(milotic_key(ui, MILOTIC_HID_ENTER, 0, 0, 1) == MILOTIC_EVENT_CLICK, "Enter clicks focused button");
    CHECK(milotic_espresso_pump(ectx) == MILOTIC_ESPRESSO_OK, "pump bubbles Enter click");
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
    CHECK(milotic_espresso_pump(ectx) == MILOTIC_ESPRESSO_OK, "pump stopped click");
    CHECK(ev_state_bool(ui, "ev_stop_ok", 1), "stopPropagation returned true");
    CHECK(ev_state_int(ui, "outside_count", 1), "stopPropagation prevented outer on second click");

    milotic_espresso_destroy(ectx);
    free(arena);
    printf("[PASS] E10. Event Snapshot, Bubble, stopPropagation & preventDefault APIs\n");
    g_pass++;
}

static int32_t espresso_pf_eval(void *ctx, const char *src) {
    return milotic_espresso_eval((milotic_espresso_ctx_t *)ctx, src, 0, 0);
}

static int32_t espresso_pf_pump(void *ctx) {
    return milotic_espresso_pump((milotic_espresso_ctx_t *)ctx);
}

static const char *espresso_pf_last_output(const void *ctx, uint32_t *out_len) {
    return milotic_espresso_last_output((const milotic_espresso_ctx_t *)ctx, out_len);
}

static uint32_t espresso_pf_tick(void *ctx, int32_t w, int32_t h, uint64_t now_ns) {
    return milotic_espresso_tick((milotic_espresso_ctx_t *)ctx, w, h, now_ns);
}

static int espresso_pf_accessor_check(void *ctx) {
    milotic_espresso_ctx_t *ectx = (milotic_espresso_ctx_t *)ctx;
    /* Accessor getter must fail preflight WITHOUT invoking the getter */
    PF_CHECK(milotic_espresso_eval(ectx,
        "var getter_hits = 0;\n"
        "Object.defineProperty(globalThis, 'on_go', {\n"
        "  configurable: true,\n"
        "  get() { getter_hits += 1; return function() {}; }\n"
        "});\n", 0, 0) == MILOTIC_ESPRESSO_ERR_HANDLER, "getter handler fails preflight");
    uint32_t olen = 0;
    const char *out = milotic_espresso_last_output(ectx, &olen);
    PF_CHECK(out && olen > 0 && pf_output_has(out, olen, "on_go"), "getter diagnostic names on_go");
    PF_CHECK(milotic_espresso_pump(ectx) == MILOTIC_ESPRESSO_ERR_HANDLER, "getter handler fails pump preflight");
    return 1;
}

static void test_handler_preflight(void) {
    size_t fp = milotic_espresso_footprint(NULL, 1024u * 1024u);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "preflight alloc arena");
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 1024u * 1024u);
    CHECK(ectx != NULL, "preflight init");
    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    CHECK(ui != NULL, "preflight ui");

    static const preflight_spec_t spec = {
        .eval = espresso_pf_eval,
        .pump = espresso_pf_pump,
        .last_output = espresso_pf_last_output,
        .tick = espresso_pf_tick,
        .err_handler = MILOTIC_ESPRESSO_ERR_HANDLER,
        .noop_src = "var ready = 1;",
        .noncallable_num_src = "globalThis.on_go = 42;",
        .noncallable_str_src = "globalThis.on_go = 'text';",
        .noncallable_obj_src = "globalThis.on_go = { call: 1 };",
        .extra_before_recovery = espresso_pf_accessor_check,
        .define_on_go_src =
            "if (getter_hits !== 0) throw new Error('getter invoked: ' + getter_hits);\n"
            "var calls = 0;\n"
            "Object.defineProperty(globalThis, 'on_go', {\n"
            "  configurable: true, writable: true, enumerable: true,\n"
            "  value: function(id) { calls += 1; ui.get('lbl').text('OK:' + id + ':' + calls); }\n"
            "});\n",
        .assert_no_calls_src = "if (calls !== 0) throw new Error('preflight invoked handler');",
        .define_c_dyn_src = "function on_c_dyn(id) { ui.get('lbl').text('CDYN:' + id); }",
        .set_script_dyn_src = "ui_set_handler('go', 'click', 'on_s_dyn');",
        .define_script_dyn_src = "globalThis.on_s_dyn = (id) => ui.get('lbl').text('SDYN:' + id);",
        .break_script_dyn_str_src = "globalThis.on_s_dyn = 'broken';",
        .break_script_dyn_null_src = "globalThis.on_s_dyn = undefined;",
        .restore_script_dyn_src = "globalThis.on_s_dyn = function(id) { ui.get('lbl').text('REC:' + id); globalThis.on_s_dyn = null; };",
    };

    int ok = run_handler_preflight_fixture(ectx, ui, &spec);
    milotic_espresso_destroy(ectx);
    free(arena);
    if (!ok) {
        g_fail++;
        return;
    }
    printf("[PASS] E11. Handler Preflight (Missing, Non-Callable, No-Getter, Recovery & Dynamic Replacement)\n");
    g_pass++;
}

int main(void) {
    test_e1_lifecycle();
    test_e2_isolation_and_safety();
    test_duplicate_id_rejection();
    test_dynamic_input_ui_add();
    test_dynamic_semantic_tags_ui_add();
    test_dynamic_class_list_ui_add();
    test_fifo_two_input_drain_delayed();
    test_ui_state_and_bind_text();
    test_computed_state_watchers();
    test_event_snapshot_and_control();
    test_handler_preflight();
    printf("[MILOTIC-ESPRESSO-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
