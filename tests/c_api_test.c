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

    /* Duplicate IDs: parse refusal, runtime rename preservation & ID release/reuse */
    milotic_diagnostic_t dup_diag = {0};
    CHECK(milotic_load_uiml(ctx, "<window><box id=\"dup-id\"/><box id=\"dup-id\"/></window>", 0, &dup_diag) == MILOTIC_ERR_DUPLICATE_ID,
          "reject duplicate id on parse with MILOTIC_ERR_DUPLICATE_ID");
    CHECK(dup_diag.error_code == MILOTIC_ERR_DUPLICATE_ID && dup_diag.line == 1 &&
          dup_diag.column == 32 && dup_diag.byte_off == 31, "identify second id attribute");
    CHECK(milotic_add_node(ctx, -1, MILOTIC_TAG_WINDOW) == 0, "build directly after parse failure");
    CHECK(milotic_find(ctx, "dup-id", 0) < 0,
          "failed duplicate-id parse leaves no partial id indexed");
    CHECK(milotic_add_named_node(ctx, 0, MILOTIC_TAG_LABEL, "x", SIZE_MAX) < 0,
          "impossible ID length rejected before reading or inserting");
    CHECK(milotic_add_named_node(ctx, 0, MILOTIC_TAG_LABEL, "Ab", 0) == 1 &&
          milotic_add_named_node(ctx, 0, MILOTIC_TAG_LABEL, "Ab", 2) < 0 &&
          milotic_add_named_node(ctx, 0, MILOTIC_TAG_LABEL, "ab", 2) == 2,
          "named inserts are case-sensitive and failures consume no nodes");
    CHECK(milotic_load_uiml(ctx, SAMPLE_UIML, 0, &diag) == MILOTIC_OK,
          "reload UIML after duplicate-id rejection");

    int32_t lbl_id = milotic_find(ctx, "lbl-title", 0);
    int32_t btn_id = milotic_find(ctx, "btn-save", 0);
    CHECK(lbl_id >= 0 && btn_id >= 0 && lbl_id != btn_id, "find nodes for runtime rename");

    /* Renaming onto an existing id fails without clobbering the node or its value */
    CHECK(milotic_set_id(ctx, lbl_id, "btn-save", 0) == MILOTIC_ERR_DUPLICATE_ID,
          "reject duplicate id on runtime rename");
    CHECK(milotic_find(ctx, "btn-save", 0) == btn_id && milotic_find(ctx, "lbl-title", 0) == lbl_id,
          "duplicate runtime rename preserves existing owner and old id");
    uint32_t tlen = 0;
    const char *txt = milotic_get_text(ctx, lbl_id, &tlen);
    CHECK(txt != NULL && tlen == 19 && memcmp(txt, "OS-Agnostic Milotic", 19) == 0,
          "duplicate runtime rename preserves old text value");

    /* Renaming to a fresh id updates lookup and preserves the old value */
    int32_t sf_id = milotic_find(ctx, "sf-query", 0);
    CHECK(sf_id >= 0, "find #sf-query for runtime rename");
    CHECK(milotic_set_text_value(ctx, sf_id, "keep-me", 0) == MILOTIC_OK, "seed #sf-query value");
    CHECK(milotic_set_id(ctx, sf_id, "sf-renamed", 0) == MILOTIC_OK, "runtime rename to fresh id");
    CHECK(milotic_find(ctx, "sf-query", 0) < 0 && milotic_find(ctx, "sf-renamed", 0) == sf_id,
          "runtime rename updates id lookup");
    uint32_t vlen = 0;
    const char *vptr = milotic_get_text_value(ctx, sf_id, &vlen);
    CHECK(vptr != NULL && vlen == 7 && memcmp(vptr, "keep-me", 7) == 0,
          "runtime rename preserves old value");

    /* Released ids (rename and clear_children) can be reused */
    int32_t list_id = milotic_find(ctx, "dyn-list", 0);
    CHECK(list_id >= 0, "find #dyn-list for ID release/reuse");
    CHECK(milotic_clear_children(ctx, list_id) == MILOTIC_OK, "clear #dyn-list before dynamic ids");
    int32_t row_a = milotic_add_node(ctx, list_id, MILOTIC_TAG_LABEL);
    CHECK(row_a >= 0 && milotic_set_id(ctx, row_a, "recycled-id", 0) == MILOTIC_OK,
          "assign id to dynamic row");
    CHECK(milotic_find(ctx, "recycled-id", 0) == row_a, "dynamic id resolves");
    uint64_t row_handle = milotic_node_handle(ctx, row_a);
    uint64_t list_handle = milotic_node_handle(ctx, list_id);
    CHECK(milotic_set_id(ctx, row_a, "recycled-id-2", 0) == MILOTIC_OK, "rename dynamic id");
    CHECK(milotic_resolve_handle(ctx, row_handle) == row_a, "handles survive rename");
    int32_t row_b = milotic_add_node(ctx, list_id, MILOTIC_TAG_LABEL);
    CHECK(row_b >= 0 && milotic_set_id(ctx, row_b, "recycled-id", 0) == MILOTIC_OK,
          "reuse id released by rename");
    CHECK(milotic_find(ctx, "recycled-id", 0) == row_b, "reused renamed id resolves");

    int32_t row_c = milotic_add_node(ctx, list_id, MILOTIC_TAG_LABEL);
    CHECK(row_c >= 0 && milotic_set_id(ctx, row_c, "sf-query", 0) == MILOTIC_OK,
          "reuse original id released by runtime rename");
    CHECK(milotic_find(ctx, "sf-query", 0) == row_c, "reused old id resolves");

    CHECK(milotic_clear_children(ctx, list_id) == MILOTIC_OK, "clear dynamic rows to release ids");
    CHECK(milotic_find(ctx, "recycled-id", 0) < 0 && milotic_find(ctx, "recycled-id-2", 0) < 0 &&
          milotic_find(ctx, "sf-query", 0) < 0,
          "cleared subtree ids no longer resolve");
    int32_t row_d = milotic_add_node(ctx, list_id, MILOTIC_TAG_LABEL);
    CHECK(row_d >= 0 && milotic_set_id(ctx, row_d, "recycled-id", 0) == MILOTIC_OK,
          "reuse id released by clear_children");
    CHECK(milotic_find(ctx, "recycled-id", 0) == row_d, "reused cleared id resolves");
    CHECK(milotic_resolve_handle(ctx, row_handle) == -1 && milotic_resolve_handle(ctx, list_handle) == list_id,
          "clearing a subtree expires only removed handles");

    /* Self-rename is idempotent; rename round-trip releases and reclaims ids */
    CHECK(milotic_set_id(ctx, lbl_id, "lbl-title", 0) == MILOTIC_OK,
          "self-rename is idempotent OK");
    CHECK(milotic_find(ctx, "lbl-title", 0) == lbl_id, "self-rename keeps lookup");
    CHECK(milotic_set_id(ctx, row_d, "row-temp", 0) == MILOTIC_OK, "rename dynamic row to temp id");
    CHECK(milotic_find(ctx, "recycled-id", 0) < 0 && milotic_find(ctx, "row-temp", 0) == row_d,
          "rename releases old id and indexes new id");
    CHECK(milotic_set_id(ctx, row_d, "recycled-id", 0) == MILOTIC_OK, "rename dynamic row back");
    CHECK(milotic_find(ctx, "row-temp", 0) < 0 && milotic_find(ctx, "recycled-id", 0) == row_d,
          "rename back reclaims original id and drops temp id");

    /* Empty / NULL id clears identity and frees the old id */
    CHECK(milotic_set_id(ctx, row_d, "", 0) == MILOTIC_OK, "empty id clears node identity");
    CHECK(milotic_find(ctx, "recycled-id", 0) < 0, "cleared id no longer resolves");
    CHECK(milotic_set_id(ctx, row_d, "recycled-id", 0) == MILOTIC_OK, "reassign id after clear");
    CHECK(milotic_set_id(ctx, row_d, NULL, 1) == MILOTIC_ERR_INVALID_ARG &&
          milotic_find(ctx, "recycled-id", 0) == row_d, "invalid pointer does not clear identity");
    CHECK(milotic_set_id(ctx, row_d, NULL, 0) == MILOTIC_OK, "NULL/0 id clears node identity");
    CHECK(milotic_find(ctx, "recycled-id", 0) < 0, "NULL-cleared id no longer resolves");

    /* Invalid node ids and empty lookups are rejected cleanly */
    CHECK(milotic_set_id(ctx, -1, "ghost-id", 0) == MILOTIC_ERR_NOT_FOUND,
          "set_id(-1) rejected with ERR_NOT_FOUND");
    CHECK(milotic_set_id(ctx, 999999, "ghost-id", 0) == MILOTIC_ERR_NOT_FOUND,
          "set_id(out-of-range) rejected with ERR_NOT_FOUND");
    CHECK(milotic_find(ctx, "ghost-id", 0) < 0, "rejected set_id leaves no index entry");
    CHECK(milotic_find(ctx, "", 0) < 0 && milotic_find(ctx, NULL, 0) < 0,
          "empty and NULL lookups return not found");

    /* Duplicate-id rejection applies to dynamically added nodes too */
    int32_t row_e = milotic_add_node(ctx, list_id, MILOTIC_TAG_LABEL);
    CHECK(row_e >= 0, "add dynamic row for duplicate-id attempt");
    CHECK(milotic_set_id(ctx, row_e, "btn-save", 0) == MILOTIC_ERR_DUPLICATE_ID,
          "reject duplicate id assigned to dynamic node");
    CHECK(milotic_find(ctx, "btn-save", 0) == btn_id, "dynamic duplicate leaves existing owner intact");

    /* clear_children releases ids across the entire subtree, not just direct children */
    CHECK(milotic_set_id(ctx, row_e, "parent-row", 0) == MILOTIC_OK, "id on dynamic parent row");
    int32_t row_f = milotic_add_node(ctx, row_e, MILOTIC_TAG_LABEL);
    CHECK(row_f >= 0 && milotic_set_id(ctx, row_f, "child-row", 0) == MILOTIC_OK,
          "id on nested dynamic row");
    int32_t row_g = milotic_add_node(ctx, row_f, MILOTIC_TAG_LABEL);
    CHECK(row_g >= 0 && milotic_set_id(ctx, row_g, "grandchild-row", 0) == MILOTIC_OK,
          "id on grandchild dynamic row");
    CHECK(milotic_find(ctx, "parent-row", 0) == row_e &&
          milotic_find(ctx, "child-row", 0) == row_f &&
          milotic_find(ctx, "grandchild-row", 0) == row_g,
          "nested dynamic ids resolve");
    CHECK(milotic_clear_children(ctx, list_id) == MILOTIC_OK, "clear nested dynamic subtree");
    CHECK(milotic_find(ctx, "parent-row", 0) < 0 && milotic_find(ctx, "child-row", 0) < 0 &&
          milotic_find(ctx, "grandchild-row", 0) < 0,
          "nested cleared subtree ids all released");
    int32_t row_h = milotic_add_node(ctx, list_id, MILOTIC_TAG_LABEL);
    CHECK(row_h >= 0 && milotic_set_id(ctx, row_h, "grandchild-row", 0) == MILOTIC_OK,
          "reuse id released by nested clear_children");
    CHECK(milotic_find(ctx, "grandchild-row", 0) == row_h, "reused nested id resolves");

    /* Duplicate attr vs duplicate id validation, incl. <viewport-3d> id path */
    milotic_diagnostic_t id_diag = {0};
    CHECK(milotic_load_uiml(ctx, "<window><box id=\"vpdup\"/><viewport-3d id=\"vpdup\"/></window>", 0, &id_diag) == MILOTIC_ERR_DUPLICATE_ID,
          "reject duplicate id across <viewport-3d> and <box>");
    CHECK(milotic_load_uiml(ctx, "<window><box id=\"a\" id=\"b\"/></window>", 0, &id_diag) == MILOTIC_ERR_DUPLICATE_ATTR,
          "duplicate id attribute rejected as MILOTIC_ERR_DUPLICATE_ATTR");
    CHECK(milotic_load_uiml(ctx, "<window><viewport-3d id=\"vp-ok\" viewport-id=\"3\"/><label id=\"lbl-next\">x</label></window>", 0, &id_diag) == MILOTIC_OK,
          "unique ids on <viewport-3d> and siblings parse");
    CHECK(milotic_find(ctx, "vp-ok", 0) >= 0 && milotic_find(ctx, "lbl-next", 0) >= 0,
          "<viewport-3d> id indexed via shared id path");
    CHECK(milotic_find(ctx, "btn-save", 0) < 0 && milotic_find(ctx, "grandchild-row", 0) < 0,
          "UIML reload clears prior id index");

    CHECK(milotic_load_uiml(ctx, "<window><box class=\"a\"><box id=\"item\" class=\"b\"/></box></window>", 0, &diag) == MILOTIC_OK,
          "cascade fixture");
    CHECK(milotic_load_css(ctx, "#item { width: 101pt; }", 0, &diag) == MILOTIC_OK, "initial ID rule");
    for (int i = 0; i < 64; i++) {
        CHECK(milotic_append_css(ctx, ".b { height: 10pt; }", 0, &diag) == MILOTIC_OK, "append matching rule");
    }
    CHECK(milotic_append_css(ctx, "#item { width: 113pt; } .b { height: 47pt; } "
          ".a.a.a.a.a > .b.b.b.b:first-child:last-child { width: 12pt; height: 53pt; }", 0, &diag) == MILOTIC_OK,
          "append late ID, tied class and eleven class/state terms");
    CHECK(milotic_append_css(ctx, "#item { height: 99pt; } box + box {}", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL,
          "failed append leaves the compiled cascade intact");
    milotic_tick(ctx, 400, 240, 1000000000ULL);
    milotic_rect_t item_rect;
    CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, "item", 0), &item_rect) &&
          item_rect.w == 113 && item_rect.h == 53, "all matches apply, IDs outrank any class count and later ties win");

    CHECK(milotic_load_uiml(ctx, "<window><box id=\"outer\" class=\"a\"><box class=\"b\"><box class=\"b\">"
          "<box id=\"leaf\"/></box></box></box></window>", 0, &diag) == MILOTIC_OK, "ancestor fixture");
    CHECK(milotic_load_css(ctx, "box { width: 120pt; height: 80pt; } .a > .b #leaf { width: 91pt; } "
          "window > .a > .b > .b > #leaf { height: 33pt; } #outer > #leaf { width: 14pt; }", 0, &diag) == MILOTIC_OK,
          "mixed child and descendant chains");
    milotic_tick(ctx, 400, 240, 2000000000ULL);
    int32_t leaf = milotic_find(ctx, "leaf", 0);
    CHECK(milotic_get_node_rect(ctx, leaf, &item_rect) && item_rect.w == 91 && item_rect.h == 33,
          "retry farther .b when nearest fails .a > .b; direct child cannot skip a level");
    CHECK(milotic_remove_class(ctx, milotic_find(ctx, "outer", 0), "a", 0) == MILOTIC_OK, "remove ancestor class");
    milotic_tick(ctx, 400, 240, 3000000000ULL);
    CHECK(milotic_get_node_rect(ctx, leaf, &item_rect) && item_rect.w == 120 && item_rect.h == 80,
          "ancestor class changes invalidate descendant matches");

    CHECK(milotic_append_css(ctx, ".a/* comment */.b {}", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL,
          "comments alone do not introduce a descendant combinator");

    const char *nested = "box { width: 120pt; height: 80pt; } "
        ".unused, #outer { > .b, > .missing { &.b { box { & > #leaf { width: 74pt; "
        "&:last-child { height: 29pt; } } } } } #leaf { width: 64pt; } }";
    const char *flat = "box { width: 120pt; height: 80pt; } "
        "#outer > .b.b box > #leaf { width: 74pt; } "
        "#outer > .b.b box > #leaf:last-child { height: 29pt; } #outer #leaf { width: 64pt; }";
    CHECK(milotic_load_css(ctx, nested, 0, &diag) == MILOTIC_OK, "nested lists, child, suffix and descendant rules");
    const char *late = ".a { .b {}\n  width: 12pt; }";
    CHECK(milotic_append_css(ctx, late, 0, &diag) == MILOTIC_ERR_SYNTAX && diag.line == 2 && diag.column == 3 &&
          diag.byte_off == (uint32_t)(strstr(late, "width") - late), "point at declaration after a nested block");
    CHECK(milotic_append_css(ctx, "box { .b & {} }", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL, "reject non-leading ampersand");
    CHECK(milotic_append_css(ctx, "&.b {}", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL, "reject top-level ampersand");
    milotic_tick(ctx, 400, 240, 4000000000ULL);
    milotic_rect_t nested_rect;
    CHECK(milotic_get_node_rect(ctx, leaf, &nested_rect) && nested_rect.w == 74 && nested_rect.h == 29,
          "nested selector products preserve specificity and survive failed appends");
    CHECK(milotic_load_css(ctx, flat, 0, &diag) == MILOTIC_OK, "equivalent flat selectors");
    milotic_tick(ctx, 400, 240, 5000000000ULL);
    CHECK(milotic_get_node_rect(ctx, leaf, &item_rect) && memcmp(&item_rect, &nested_rect, sizeof item_rect) == 0,
          "flat and nested rules yield identical geometry");

    CHECK(milotic_load_uiml(ctx, "<window><box id=\"left\"><box id=\"child\"/></box>"
          "<box id=\"right\"/></window>", 0, &diag) == MILOTIC_OK, "branch fixture");
    CHECK(milotic_load_css(ctx, "box { width: 80pt; height: 40pt; background: #112233; } "
          "#left:disabled .hot { width: 51pt; background: #ffaa00; } "
          "#right:checked { width: 65pt; } #other { width: 95pt; } .lit #child { background: #abcdef; }", 0, &diag) == MILOTIC_OK,
          "branch styles");
    int32_t left = milotic_find(ctx, "left", 0), right = milotic_find(ctx, "right", 0);
    int32_t child = milotic_find(ctx, "child", 0);
    uint32_t *pixels = calloc(400 * 240, sizeof *pixels);
    CHECK(pixels != NULL, "branch framebuffer");
    milotic_tick(ctx, 400, 240, 5000000000ULL);
    CHECK(milotic_paint(ctx, pixels, 400, 240, 400), "initial branch paint");
    CHECK(milotic_add_class(ctx, child, "hot", 0) == MILOTIC_OK &&
          milotic_set_disabled(ctx, left, 1) == MILOTIC_OK && milotic_set_checked(ctx, right, 1) == MILOTIC_OK,
          "coalesce descendant, ancestor and disjoint changes");
    milotic_tick(ctx, 400, 240, 5100000000ULL);
    uint32_t full = 0;
    milotic_dirty_rects(ctx, NULL, 0, &full);
    CHECK(full && milotic_get_node_rect(ctx, child, &item_rect) && item_rect.w == 51 &&
          milotic_get_node_rect(ctx, right, &item_rect) && item_rect.w == 65, "reflow invalidates moved siblings");
    CHECK(milotic_set_id(ctx, right, "other", 0) == MILOTIC_OK, "rename styled sibling");
    milotic_tick(ctx, 400, 240, 5200000000ULL);
    CHECK(milotic_get_node_rect(ctx, right, &item_rect) && item_rect.w == 95, "new ID changes style");
    CHECK(milotic_set_disabled(ctx, left, 0) == MILOTIC_OK &&
          milotic_append_css(ctx, "#other { width: 72pt; }", 0, &diag) == MILOTIC_OK &&
          milotic_remove_class(ctx, child, "hot", 0) == MILOTIC_OK, "global invalidation between local edits");
    milotic_tick(ctx, 400, 240, 5300000000ULL);
    CHECK(milotic_get_node_rect(ctx, right, &item_rect) && item_rect.w == 72, "global pass wins");
    CHECK(milotic_paint(ctx, pixels, 400, 240, 400), "paint before color change");
    CHECK(milotic_add_class(ctx, left, "lit", 0) == MILOTIC_OK, "change ancestor color rule");
    milotic_tick(ctx, 400, 240, 5400000000ULL);
    CHECK(milotic_dirty_rects(ctx, NULL, 0, &full) && !full, "color-only change keeps damage local");
    CHECK(milotic_paint(ctx, pixels, 400, 240, 400) && milotic_get_node_rect(ctx, child, &item_rect),
          "paint updated descendant");
    CHECK(pixels[(item_rect.y + 20) * 400 + item_rect.x + 20] == 0xffabcdefu, "descendant repainted");
    uint32_t *reference = calloc(400 * 240, sizeof *reference);
    CHECK(reference && milotic_paint(ctx, reference, 400, 240, 400) &&
          !memcmp(reference, pixels, 400 * 240 * sizeof *pixels), "partial paint matches full frame");
    free(reference);
    free(pixels);

    /* Strict refusal checks */
    CHECK(milotic_load_uiml(ctx, "<window><marquee>no</marquee></window>", 0, &diag) == MILOTIC_ERR_UNKNOWN_TAG,
          "reject forbidden tag <marquee>");
    CHECK(milotic_append_css(ctx, "box > > label { color: #000; }", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL,
          "reject missing compound between combinators");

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
        milotic_font_stats_t stats;
        CHECK(!milotic_inspect_fonts(ctx, &stats) && milotic_set_font_fallback(ctx, fonts, fonts_len), "fallback needs primary");
        CHECK(milotic_load_fonts_glyf(ctx, fonts, fonts_len) == MILOTIC_OK, "load GLYF fonts");
        CHECK(!milotic_set_font_fallback(ctx, fonts, fonts_len), "attach fallback");
        CHECK(milotic_set_font_fallback(ctx, fonts, fonts_len - 1), "reject truncated fallback");
        CHECK(milotic_inspect_fonts(ctx, &stats) && stats.fallback_faces && stats.capacity, "failed replacement retains fallback");
        CHECK(!milotic_set_font_fallback(ctx, NULL, 0) && milotic_inspect_fonts(ctx, &stats) && !stats.fallback_faces, "detach fallback");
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
    if (fonts) {
        milotic_font_stats_t stats;
        CHECK(milotic_inspect_fonts(ctx, &stats) && stats.misses && (stats.outlines || stats.mtsdf) &&
              stats.used <= stats.capacity, "GLYF raster and cache counters after paint");
    }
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

static void test_interactions_dynamic_and_multi_instance(const unsigned char *fonts, size_t fonts_len) {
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

    if (fonts && fonts_len > 0) {
        CHECK(milotic_load_fonts_glyf(c1, fonts, fonts_len) == MILOTIC_OK, "c3 load fonts");
    }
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

    /* Drag-to-select text in SearchField (forward drag + backward drag outside bounds) */
    if (fonts && fonts_len > 0) {
        milotic_event_t drain = {0};
        while (milotic_poll_event(c1, &drain)) {}
        milotic_rect_t sfr = {0};
        CHECK(milotic_get_node_rect(c1, sf, &sfr) == 1 && sfr.w > 40, "get #sf-query rect");
        int32_t y_mid = sfr.y + sfr.h / 2;
        int32_t x_left = sfr.x + 48;
        int32_t x_mid = sfr.x + 72;
        /* Forward drag from x_left to x_mid */
        milotic_pointer_move(c1, x_left, y_mid);
        milotic_pointer_button(c1, x_left, y_mid, MILOTIC_BTN_PRIMARY, 1);
        milotic_pointer_move(c1, x_mid, y_mid);
        milotic_pointer_button(c1, x_mid, y_mid, MILOTIC_BTN_PRIMARY, 0);
        CHECK(milotic_key(c1, MILOTIC_HID_C, 0, MILOTIC_MOD_SUPER, 1) == MILOTIC_EVENT_CLIPBOARD_COPY,
              "Super+C after forward drag-select");
        milotic_event_t dev = {0};
        CHECK(milotic_poll_event(c1, &dev) == 1, "poll forward drag CLIPBOARD_COPY");
        CHECK(dev.text_ptr != NULL && dev.text_len > 0 && dev.text_len < 8,
              "forward drag selected partial substring");
        /* Backward drag starting inside right side, releasing left of field */
        milotic_pointer_move(c1, sfr.x + sfr.w - 30, y_mid);
        milotic_pointer_button(c1, sfr.x + sfr.w - 30, y_mid, MILOTIC_BTN_PRIMARY, 1);
        milotic_pointer_move(c1, sfr.x - 20, y_mid);
        milotic_pointer_button(c1, sfr.x - 20, y_mid, MILOTIC_BTN_PRIMARY, 0);
        CHECK(milotic_key(c1, MILOTIC_HID_C, 0, MILOTIC_MOD_SUPER, 1) == MILOTIC_EVENT_CLIPBOARD_COPY,
              "Super+C after backward drag-select released outside");
        milotic_event_t bev = {0};
        CHECK(milotic_poll_event(c1, &bev) == 1, "poll backward drag CLIPBOARD_COPY");
        CHECK(bev.text_ptr != NULL && bev.text_len == 8 && memcmp(bev.text_ptr, "Milotic!", 8) == 0,
              "backward drag to left edge selects full text");
    }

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
    milotic_rect_t header;
    CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, "hb", 0), &header) && header.h == 36,
          "standard header fits controls in 36pt");
    uint32_t hdr_bot_r = (fb[(header.h - 4) * 900 + 760] >> 16) & 0xFFu;
    CHECK(hdr_top_r > hdr_bot_r && hdr_top_r >= 0xD6u && hdr_bot_r <= 0xCCu,
          "light header vertical gradient 0xDBDDE3 -> 0xC6C9D1");

    uint32_t win_top_r = (fb[50 * 900 + 885] >> 16) & 0xFFu;
    uint32_t win_bot_r = (fb[390 * 900 + 885] >> 16) & 0xFFu;
    CHECK(win_top_r > win_bot_r && win_top_r >= 0xD8u && win_bot_r <= 0xD7u,
          "light window vertical gradient 0xDCDEE4 -> 0xD3D5DC");

    uint32_t side_top_r = (fb[55 * 900 + 80] >> 16) & 0xFFu;
    uint32_t side_bot_r = (fb[385 * 900 + 80] >> 16) & 0xFFu;
    CHECK(side_top_r > side_bot_r && side_top_r >= 0xC8u && side_bot_r <= 0xC6u,
          "light sidebar vertical gradient 0xCCCFD7 -> 0xC2C5CE");

    milotic_rect_t card;
    CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, "crd", 0), &card) && card.h == 120, "c4 card rect");
    uint32_t card_top_r = (fb[(card.y + 6) * 900 + 400] >> 16) & 0xFFu;
    uint32_t card_bot_r = (fb[(card.y + card.h - 6) * 900 + 400] >> 16) & 0xFFu;
    CHECK(card_top_r > card_bot_r && card_top_r >= 0xE8u && card_bot_r >= 0xE0u && card_bot_r > win_top_r,
          "light card vertical gradient 0xECEDF0 -> 0xE3E5EA (no elevation inversion)");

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

    /* Sweep overflow capacities 1..48: every truncated batch MUST keep QUAD_CLIP_PUSH == QUAD_CLIP_POP */
    struct {
        milotic_quad_instance_t buf[64];
        uint32_t canary[4];
    } sweep_batch;
    for (uint32_t cap = 1; cap <= 48 && cap < count; cap++) {
        memset(&sweep_batch, 0, sizeof(sweep_batch));
        sweep_batch.canary[0] = 0xDEADBEEFu;
        sweep_batch.canary[1] = 0xCAFEBABEu;
        sweep_batch.canary[2] = 0x1337C0DEu;
        sweep_batch.canary[3] = 0xA5A55A5Au;
        uint32_t scnt = 0, sovf = 0;
        CHECK(milotic_paint_quads(ctx, 1280, 800, sweep_batch.buf, cap, &scnt, &sovf) == 1,
              "c6 overflow sweep call succeeds");
        CHECK(scnt <= cap && scnt + sovf == count, "c6 overflow sweep exact count + overflow == total");
        uint32_t spush = 0, spop = 0;
        for (uint32_t i = 0; i < scnt; i++) {
            if (sweep_batch.buf[i].kind == MILOTIC_QUAD_CLIP_PUSH) spush++;
            else if (sweep_batch.buf[i].kind == MILOTIC_QUAD_CLIP_POP) {
                spop++;
                CHECK(spop <= spush, "c6 overflow sweep never pops more clips than pushed");
            }
        }
        CHECK(spush == spop, "c6 overflow sweep guarantees balanced QUAD_CLIP_PUSH == QUAD_CLIP_POP");
        CHECK(sweep_batch.canary[0] == 0xDEADBEEFu && sweep_batch.canary[1] == 0xCAFEBABEu &&
              sweep_batch.canary[2] == 0x1337C0DEu && sweep_batch.canary[3] == 0xA5A55A5Au,
              "c6 overflow sweep zero OOB writes");
    }

    /* Defensive >32767 viewport clamping test */
    uint32_t huge_cnt = 0, huge_ovf = 0;
    CHECK(milotic_paint_quads(ctx, 40000, 40000, quads, 1024, &huge_cnt, &huge_ovf) == 1,
          "c6 >32767 viewport paint succeeds");
    CHECK(huge_cnt > 0 && quads[0].clip_x1 == 32767 && quads[0].clip_y1 == 32767,
          "c6 >32767 clip_x1/clip_y1 saturating-clamped to 32767 (zero i16 wrap)");

    free(arena);
    report_suite("C6. GPU Quad-Batch Emission (NULL Surface, Single-Quad GradH, Clips, >32767px Culling/Clamp & Overflow)");
}

static void test_viewport_3d(void) {
    CHECK(sizeof(milotic_viewport_rect_t) == 32, "c7 milotic_viewport_rect_t ABI size == 32 bytes");

    static const char *VP_UIML =
        "<window title=\"3D Viewport\" width=\"640\" height=\"400\" resizable=\"true\">\n"
        "  <header-bar id=\"hb\"><label slot=\"center\">3D Scene</label></header-bar>\n"
        "  <overlay>\n"
        "    <box id=\"vp-wrap\" class=\"content-area spaced\">\n"
        "      <viewport-3d id=\"vp-main\" viewport-id=\"42\" present-mode=\"mailbox\" aspect-ratio=\"16:9\" width=\"320\" tooltip=\"3D Viewport\" data=\"scene0\"/>\n"
        "      <viewport-3d id=\"vp-flex\" viewport-id=\"7\" present-mode=\"vsync\"/>\n"
        "    </box>\n"
        "    <box id=\"vp-pop\" class=\"card hidden\">\n"
        "      <label>Overlay HUD</label>\n"
        "    </box>\n"
        "  </overlay>\n"
        "</window>\n";

    static const char *VP_CSS =
        "#vp-main { border: 2pt #3689E6; border-radius: 10pt; }\n"
        "#vp-flex { grow: 1; min-width: 100pt; min-height: 60pt; }\n"
        "#vp-pop { width: 140pt; height: 50pt; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "c7 alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c7 init ctx");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c7 load default css");
    CHECK(milotic_append_css(ctx, VP_CSS, 0, NULL) == MILOTIC_OK, "c7 append vp css");

    /* Strict UIML rejections on <viewport-3d> */
    milotic_diagnostic_t diag = {0};
    CHECK(milotic_load_uiml(ctx, "<window><viewport-3d bad-attr=\"1\"/></window>", 0, &diag) == MILOTIC_ERR_SYNTAX,
          "c7 reject unknown attribute on <viewport-3d>");
    CHECK(milotic_load_uiml(ctx, "<window><viewport-3d present-mode=\"triple\"/></window>", 0, &diag) == MILOTIC_ERR_SYNTAX,
          "c7 reject invalid present-mode");
    CHECK(milotic_load_uiml(ctx, "<window><viewport-3d viewport-id=\"abc\"/></window>", 0, &diag) == MILOTIC_ERR_SYNTAX,
          "c7 reject non-numeric viewport-id");
    CHECK(milotic_load_uiml(ctx, "<window><viewport-3d><label>no</label></viewport-3d></window>", 0, &diag) == MILOTIC_ERR_SYNTAX,
          "c7 reject child element inside <viewport-3d>");
    CHECK(milotic_load_uiml(ctx, "<window><viewport-3d>no text</viewport-3d></window>", 0, &diag) == MILOTIC_ERR_UNEXPECTED_TXT,
          "c7 reject text content inside <viewport-3d>");

    /* Load valid <viewport-3d> scene */
    CHECK(milotic_load_uiml(ctx, VP_UIML, 0, &diag) == MILOTIC_OK, "c7 load valid <viewport-3d> UIML");
    milotic_set_reduce_motion(ctx, 1);
    milotic_tick(ctx, 640, 400, 1000000000ULL);

    /* Query milotic_get_viewport_rect at 1.0x */
    milotic_viewport_rect_t vr = {0};
    CHECK(milotic_get_viewport_rect(ctx, "missing", &vr) == 0, "c7 missing id returns 0");
    CHECK(milotic_get_viewport_rect(ctx, "vp-pop", &vr) == 0, "c7 non-viewport node returns 0");
    CHECK(milotic_get_viewport_rect(ctx, "vp-main", &vr) == 1, "c7 get_viewport_rect(#vp-main) ok");
    CHECK(vr.viewport_id == 42u, "c7 viewport_id == 42");
    CHECK(vr.present_mode == MILOTIC_PRESENT_MODE_MAILBOX, "c7 present_mode == MAILBOX");
    CHECK(vr.visible == 1u, "c7 visible == 1");
    /* width=320 with 2pt border on each side -> content width = 316px; 16:9 aspect-ratio -> 180pt outer, 176px content */
    CHECK(vr.w == 316 && vr.h == 176, "c7 aspect-ratio 16:9 + border-box content rect == 316x176");
    CHECK(vr.radius_px == 8u, "c7 inner radius_px == 10 - 2 == 8");

    milotic_viewport_rect_t vflex = {0};
    CHECK(milotic_get_viewport_rect(ctx, "vp-flex", &vflex) == 1, "c7 get_viewport_rect(#vp-flex) ok");
    CHECK(vflex.viewport_id == 7u && vflex.present_mode == MILOTIC_PRESENT_MODE_VSYNC, "c7 vp-flex metadata");
    CHECK(vflex.visible == 1u && vflex.w >= 100 && vflex.h >= 60, "c7 vp-flex flex-grow & min-size respected");

    /* Verify 2.0x Retina scaling */
    milotic_set_scale(ctx, MILOTIC_SCALE_2X, 0);
    milotic_tick(ctx, 640, 400, 1016000000ULL);
    milotic_viewport_rect_t vr2 = {0};
    CHECK(milotic_get_viewport_rect(ctx, "vp-main", &vr2) == 1, "c7 get_viewport_rect at 2x");
    CHECK(vr2.w == 632 && vr2.h == 352 && vr2.radius_px == 16u, "c7 2x Retina scales rect & radius cleanly");

    /* Verify hidden class reports visible == 0 */
    int32_t vp_main_id = milotic_find(ctx, "vp-main", 0);
    CHECK(vp_main_id >= 0, "c7 find #vp-main");
    milotic_add_class(ctx, vp_main_id, "hidden", 0);
    milotic_tick(ctx, 640, 400, 1032000000ULL);
    CHECK(milotic_get_viewport_rect(ctx, "vp-main", &vr2) == 1 && vr2.visible == 0u, "c7 hidden viewport reports visible=0");
    milotic_remove_class(ctx, vp_main_id, "hidden", 0);

    /* Back to 1.0x for CPU underlay punch-through + overlay compositing tests */
    milotic_set_scale(ctx, MILOTIC_SCALE_1X, 0);
    milotic_tick(ctx, 640, 400, 1048000000ULL);
    CHECK(milotic_get_viewport_rect(ctx, "vp-main", &vr) == 1 && vr.visible == 1u, "c7 restored 1x visible=1");

    uint32_t *fb = (uint32_t *)malloc(640u * 400u * sizeof(uint32_t));
    CHECK(fb != NULL, "c7 alloc fb");
    memset(fb, 0xFF, 640u * 400u * sizeof(uint32_t));

    CHECK(milotic_paint(ctx, fb, 640, 400, 640) >= 1, "c7 CPU paint punch-through");
    /* Interior center pixel MUST be transparent 0x00000000 (underlay punch-through) */
    int32_t cx = vr.x + vr.w / 2;
    int32_t cy = vr.y + vr.h / 2;
    CHECK(fb[cy * 640 + cx] == 0x00000000u, "c7 CPU underlay interior punched to 0x00000000");
    CHECK(fb[(vr.y + 20) * 640 + (vr.x + 20)] == 0x00000000u, "c7 CPU underlay inner-TL punched to 0x00000000");
    /* CSS border pixel just left of content rect MUST remain opaque blue (#3689E6) */
    uint32_t bdr_px = fb[cy * 640 + (vr.x - 1)];
    CHECK((bdr_px >> 24) == 0xFFu && (bdr_px & 0xFFu) > ((bdr_px >> 16) & 0xFFu),
          "c7 CSS border around <viewport-3d> remains intact & opaque");
    /* Rounded corner outer corner pixel at (vr.x, vr.y) should NOT be 0x00000000 (preserved outside radius=8) */
    CHECK((fb[vr.y * 640 + vr.x] >> 24) > 0u, "c7 rounded corner outside radius preserves non-zero alpha");

    /* Overlay Popover compositing ON TOP of punched-through <viewport-3d> */
    int32_t pop_id = milotic_find(ctx, "vp-pop", 0);
    CHECK(pop_id >= 0, "c7 find #vp-pop");
    milotic_popover_show(ctx, pop_id, vp_main_id, MILOTIC_PLACE_CENTER);
    milotic_tick(ctx, 640, 400, 1064000000ULL);
    CHECK(milotic_paint(ctx, fb, 640, 400, 640) >= 1, "c7 paint popover over <viewport-3d>");
    /* Center pixel covered by popover card MUST be opaque; far-left interior pixel MUST still be 0x00000000 */
    CHECK((fb[cy * 640 + cx] >> 24) == 0xFFu, "c7 popover composites opaque ON TOP of <viewport-3d>");
    CHECK(fb[(vr.y + 12) * 640 + (vr.x + 12)] == 0x00000000u, "c7 uncovered <viewport-3d> stays transparent around popover");
    milotic_popover_dismiss(ctx);

    /* Modal Dialog compositing ON TOP of punched-through <viewport-3d> */
    milotic_dialog_open(ctx, "Render Settings", "Apply 3D MSAA?", "Apply", "Cancel", 0);
    milotic_tick(ctx, 640, 400, 1080000000ULL);
    CHECK(milotic_paint(ctx, fb, 640, 400, 640) >= 1, "c7 paint modal dialog over <viewport-3d>");
    CHECK((fb[cy * 640 + 320] >> 24) == 0xFFu, "c7 modal dialog card composites opaque ON TOP of <viewport-3d>");
    CHECK((fb[cy * 640 + cx] >> 24) > 0u, "c7 modal dialog scrim/card covers <viewport-3d>");
    milotic_dialog_dismiss(ctx);

    /* CPU bound RGBA MediaSlot blit (matched by viewport_id == 42) */
    uint32_t frame3d[16 * 16];
    for (int i = 0; i < 256; i++) frame3d[i] = 0xFF20C840u;
    milotic_media_slot_t vp_slot;
    memset(&vp_slot, 0, sizeof(vp_slot));
    vp_slot.node_id = 42; /* bound by viewport_id */
    vp_slot.kind    = MILOTIC_MEDIA_SLOT_RGBA;
    vp_slot.w       = 16;
    vp_slot.h       = 16;
    vp_slot.data    = (const uint8_t *)frame3d;
    vp_slot.len     = sizeof(frame3d);
    milotic_set_media_slots(ctx, &vp_slot, 1);
    milotic_tick(ctx, 640, 400, 1096000000ULL);
    CHECK(milotic_paint(ctx, fb, 640, 400, 640) >= 1, "c7 CPU paint bound RGBA MediaSlot");
    uint32_t bound_px = fb[cy * 640 + cx];
    CHECK((bound_px >> 24) == 0xFFu && ((bound_px >> 8) & 0xFFu) >= 0xB0u && ((bound_px >> 16) & 0xFFu) <= 0x40u,
          "c7 bound RGBA MediaSlot blits green 3D frame into <viewport-3d>");
    milotic_set_media_slots(ctx, NULL, 0);

    /* GPU Quad-Batch QUAD_VIEWPORT_3D emission */
    milotic_quad_instance_t quads[1024];
    memset(quads, 0, sizeof(quads));
    uint32_t qcnt = 0, qovf = 0;
    CHECK(milotic_paint_quads(ctx, 640, 400, quads, 1024, &qcnt, &qovf) == 1, "c7 milotic_paint_quads ok");
    CHECK(qcnt > 0 && qovf == 0, "c7 GPU quad batch non-empty with zero overflow");

    int saw_main = 0, saw_flex = 0;
    for (uint32_t i = 0; i < qcnt; i++) {
        const milotic_quad_instance_t *q = &quads[i];
        if (q->kind == MILOTIC_QUAD_VIEWPORT_3D) {
            if (q->tex_id == 42u) {
                CHECK(q->dst_x == vr.x && q->dst_y == vr.y && q->dst_w == vr.w && q->dst_h == vr.h,
                      "c7 QUAD_VIEWPORT_3D #vp-main rect matches get_viewport_rect");
                CHECK(q->radius_px == 0x08080808u, "c7 QUAD_VIEWPORT_3D #vp-main packed radius_px == 0x08080808");
                CHECK(q->aux == MILOTIC_PRESENT_MODE_MAILBOX, "c7 QUAD_VIEWPORT_3D #vp-main aux == MAILBOX");
                CHECK(q->clip_x0 >= 0 && q->clip_x1 <= 640 && q->clip_y0 >= 0 && q->clip_y1 <= 400,
                      "c7 QUAD_VIEWPORT_3D #vp-main clip valid");
                saw_main = 1;
            } else if (q->tex_id == 7u) {
                CHECK(q->dst_x == vflex.x && q->dst_y == vflex.y && q->dst_w == vflex.w && q->dst_h == vflex.h,
                      "c7 QUAD_VIEWPORT_3D #vp-flex rect matches get_viewport_rect");
                CHECK(q->aux == MILOTIC_PRESENT_MODE_VSYNC, "c7 QUAD_VIEWPORT_3D #vp-flex aux == VSYNC");
                saw_flex = 1;
            }
        }
    }
    CHECK(saw_main == 1 && saw_flex == 1, "c7 emitted both QUAD_VIEWPORT_3D quads");

    /* Adversarial visibility & clipping checks: opacity: 0 (self & ancestor) + scrolled-off-screen clipping */
    static const char *VP_ADV_UIML =
        "<window title=\"3D Clip\" width=\"640\" height=\"400\">\n"
        "  <box id=\"adv-anc\">\n"
        "    <viewport-3d id=\"vp-op\" viewport-id=\"11\" width=\"120\" height=\"80\"/>\n"
        "  </box>\n"
        "  <scroll-view id=\"adv-sv\">\n"
        "    <box id=\"adv-sv-inner\">\n"
        "      <box id=\"adv-spacer\"/>\n"
        "      <viewport-3d id=\"vp-sc\" viewport-id=\"12\" width=\"120\" height=\"80\"/>\n"
        "    </box>\n"
        "  </scroll-view>\n"
        "</window>\n";
    static const char *VP_ADV_CSS =
        ".op0 { opacity: 0; }\n"
        "#adv-sv { height: 100pt; grow: 0; }\n"
        "#adv-spacer { height: 220pt; }\n";

    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c7 adv default css");
    CHECK(milotic_append_css(ctx, VP_ADV_CSS, 0, NULL) == MILOTIC_OK, "c7 adv css");
    CHECK(milotic_load_uiml(ctx, VP_ADV_UIML, 0, NULL) == MILOTIC_OK, "c7 adv uiml");
    milotic_set_scale(ctx, MILOTIC_SCALE_1X, 0);
    milotic_tick(ctx, 640, 400, 1112000000ULL);

    int32_t vp_op_id = milotic_find(ctx, "vp-op", 0);
    int32_t adv_anc_id = milotic_find(ctx, "adv-anc", 0);
    int32_t adv_sv_id = milotic_find(ctx, "adv-sv", 0);
    CHECK(vp_op_id >= 0 && adv_anc_id >= 0 && adv_sv_id >= 0, "c7 adv find nodes");

    /* Baseline #vp-op is visible */
    milotic_viewport_rect_t vadv = {0};
    CHECK(milotic_get_viewport_rect(ctx, "vp-op", &vadv) == 1 && vadv.visible == 1u && vadv.w == 120 && vadv.h == 80,
          "c7 adv #vp-op visible baseline");

    /* opacity: 0 on <viewport-3d> itself -> visible == 0 */
    milotic_add_class(ctx, vp_op_id, "op0", 0);
    milotic_tick(ctx, 640, 400, 1128000000ULL);
    CHECK(milotic_get_viewport_rect(ctx, "vp-op", &vadv) == 1 && vadv.visible == 0u,
          "c7 opacity: 0 on <viewport-3d> returns visible == 0");
    milotic_remove_class(ctx, vp_op_id, "op0", 0);

    /* opacity: 0 on ancestor -> visible == 0 */
    milotic_add_class(ctx, adv_anc_id, "op0", 0);
    milotic_tick(ctx, 640, 400, 1144000000ULL);
    CHECK(milotic_get_viewport_rect(ctx, "vp-op", &vadv) == 1 && vadv.visible == 0u,
          "c7 opacity: 0 on ancestor returns visible == 0");
    milotic_remove_class(ctx, adv_anc_id, "op0", 0);
    milotic_tick(ctx, 640, 400, 1160000000ULL);
    CHECK(milotic_get_viewport_rect(ctx, "vp-op", &vadv) == 1 && vadv.visible == 1u,
          "c7 removing ancestor opacity: 0 restores visible == 1");

    /* Scrolled completely off-screen below #adv-sv (scroll_y == 0) -> visible == 0, w == 0, h == 0 */
    CHECK(milotic_get_scroll_y(ctx, adv_sv_id) == 0, "c7 initial scroll_y == 0");
    CHECK(milotic_get_scroll_y(ctx, -1) == 0 && milotic_get_scroll_y(NULL, adv_sv_id) == 0,
          "c7 milotic_get_scroll_y safe on NULL/invalid node_id");
    CHECK(milotic_get_viewport_rect(ctx, "vp-sc", &vadv) == 1 && vadv.visible == 0u && vadv.w == 0 && vadv.h == 0,
          "c7 scrolled-off-screen <viewport-3d> clipped to visible=0, w=0, h=0");

    /* Partially scrolled into #adv-sv (scroll_y == 160 -> top 40px visible inside 100px scroll-view) */
    milotic_scroll_to(ctx, adv_sv_id, 160);
    CHECK(milotic_get_scroll_y(ctx, adv_sv_id) == 160, "c7 milotic_get_scroll_y == 160 after scroll_to(160)");
    milotic_tick(ctx, 640, 400, 1176000000ULL);
    CHECK(milotic_get_viewport_rect(ctx, "vp-sc", &vadv) == 1 && vadv.visible == 1u && vadv.w == 120 && vadv.h == 40,
          "c7 partially scrolled <viewport-3d> clipped to scroll-view bounds (h == 40)");

    /* Fully scrolled into #adv-sv (scroll_y == 220 -> full 120x80 visible) */
    milotic_scroll_to(ctx, adv_sv_id, 220);
    CHECK(milotic_get_scroll_y(ctx, adv_sv_id) == 220, "c7 milotic_get_scroll_y == 220 after scroll_to(220)");
    milotic_tick(ctx, 640, 400, 1192000000ULL);
    CHECK(milotic_get_viewport_rect(ctx, "vp-sc", &vadv) == 1 && vadv.visible == 1u && vadv.w == 120 && vadv.h == 80,
          "c7 fully scrolled <viewport-3d> visible with full 120x80 rect");

    free(fb);
    free(arena);
    report_suite("C7. <viewport-3d> Layout, get_viewport_rect, CPU Underlay Punch-Through, Overlay Compositing & GPU QUAD_VIEWPORT_3D");
}

static void test_game_ui_features(const unsigned char *fonts, size_t flen) {
    CHECK(sizeof(milotic_atlas_slot_t) == 24, "c8 milotic_atlas_slot_t ABI size == 24 bytes");
    CHECK(sizeof(milotic_skin_frame_t) == 32, "c8 milotic_skin_frame_t ABI size == 32 bytes");

    static const char *GAME_UIML =
        "<window title=\"Game HUD\" width=\"320\" height=\"200\" frameless=\"true\">\n"
        "  <box id=\"hud-root\" class=\"spaced padded\">\n"
        "    <text-field id=\"pw\" password=\"true\" value=\"Secret\" placeholder=\"Password\"/>\n"
        "    <text-field id=\"plain\" value=\"******\"/>\n"
        "    <button id=\"skin-btn\" label=\"Play\"/>\n"
        "    <button id=\"dis-btn\" label=\"Locked\" disabled=\"true\"/>\n"
        "    <box id=\"red-badge\"/>\n"
        "  </box>\n"
        "</window>\n";

    static const char *GAME_CSS =
        "window { background: transparent; }\n"
        "#hud-root { background: transparent; padding: 10pt; gap: 8pt; }\n"
        "#pw { width: 160pt; height: 28pt; }\n"
        "#plain { width: 160pt; height: 28pt; }\n"
        "#skin-btn { width: 120pt; height: 32pt; skin: 1; }\n"
        "#skin-btn:hover { skin: 2; }\n"
        "#skin-btn:focus { skin: 3; }\n"
        "#red-badge { width: 40pt; height: 20pt; background: #E62040; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "c8 alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c8 init ctx");
    if (fonts && flen > 0) {
        CHECK(milotic_load_fonts_glyf(ctx, fonts, flen) == MILOTIC_OK, "c8 load fonts");
    }
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c8 load default css");
    CHECK(milotic_append_css(ctx, GAME_CSS, 0, NULL) == MILOTIC_OK, "c8 append game css");

    milotic_diagnostic_t diag = {0};
    CHECK(milotic_load_uiml(ctx, GAME_UIML, 0, &diag) == MILOTIC_OK, "c8 load game UIML");
    milotic_set_reduce_motion(ctx, 1);
    milotic_tick(ctx, 320, 200, 1000000000ULL);

    int32_t pw_id = milotic_find(ctx, "pw", 0);
    int32_t plain_id = milotic_find(ctx, "plain", 0);
    int32_t skin_btn_id = milotic_find(ctx, "skin-btn", 0);
    int32_t dis_btn_id = milotic_find(ctx, "dis-btn", 0);
    int32_t badge_id = milotic_find(ctx, "red-badge", 0);
    CHECK(pw_id >= 0 && plain_id >= 0 && skin_btn_id >= 0 && dis_btn_id >= 0 && badge_id >= 0, "c8 find all nodes");

    /* 1. milotic_focus + milotic_get_node_rect */
    milotic_rect_t r = {0};
    CHECK(milotic_get_node_rect(ctx, -1, &r) == 0, "c8 get_node_rect(-1) returns 0");
    CHECK(milotic_get_node_rect(ctx, pw_id, NULL) == 0, "c8 get_node_rect(NULL) returns 0");
    CHECK(milotic_get_node_rect(ctx, pw_id, &r) == 1, "c8 get_node_rect(#pw) returns 1");
    CHECK(r.w == 160 && r.h == 28 && r.x >= 10 && r.y >= 10, "c8 #pw rect matches CSS 160x28");

    CHECK(milotic_focus(ctx, -1) == 0, "c8 milotic_focus(-1) returns 0");
    CHECK(milotic_focus(ctx, 9999) == 0, "c8 milotic_focus(9999) returns 0");
    CHECK(milotic_focus(ctx, dis_btn_id) == 0, "c8 milotic_focus(disabled) returns 0");
    CHECK(milotic_focus(ctx, pw_id) == 1, "c8 milotic_focus(#pw) returns 1");

    /* 2. Password field: Ctrl+C / Ctrl+X blocked, raw value preserved, typing/backspace work */
    uint32_t vlen = 0;
    const char *vptr = milotic_get_text_value(ctx, pw_id, &vlen);
    CHECK(vptr != NULL && vlen == 6 && memcmp(vptr, "Secret", 6) == 0, "c8 initial password raw value == Secret");

    CHECK(milotic_key(ctx, MILOTIC_HID_A, 1, MILOTIC_MOD_CTRL, 1) == MILOTIC_EVENT_NONE, "c8 Ctrl+A select all");
    CHECK(milotic_key(ctx, MILOTIC_HID_C, 3, MILOTIC_MOD_CTRL, 1) == MILOTIC_EVENT_NONE, "c8 Ctrl+C blocked on password");
    milotic_event_t ev = {0};
    CHECK(milotic_poll_event(ctx, &ev) == 0, "c8 no clipboard copy event queued after Ctrl+C");
    CHECK(milotic_key(ctx, MILOTIC_HID_X, 24, MILOTIC_MOD_CTRL, 1) == MILOTIC_EVENT_NONE, "c8 Ctrl+X blocked on password");
    CHECK(milotic_poll_event(ctx, &ev) == 0, "c8 no clipboard copy event queued after Ctrl+X");
    vptr = milotic_get_text_value(ctx, pw_id, &vlen);
    CHECK(vptr != NULL && vlen == 6 && memcmp(vptr, "Secret", 6) == 0, "c8 Ctrl+X did not erase password value");

    /* Plain typing & backspace still work on password field (collapse selection to end first) */
    CHECK(milotic_key(ctx, MILOTIC_HID_END, 0, 0, 1) == MILOTIC_EVENT_NONE, "c8 End collapses selection");
    CHECK(milotic_key(ctx, 0, '!', 0, 1) == MILOTIC_EVENT_INPUT, "c8 typing appends to password");
    vptr = milotic_get_text_value(ctx, pw_id, &vlen);
    CHECK(vptr != NULL && vlen == 7 && memcmp(vptr, "Secret!", 7) == 0, "c8 password raw value == Secret!");
    CHECK(milotic_key(ctx, MILOTIC_HID_BACKSPACE, 0, 0, 1) == MILOTIC_EVENT_INPUT, "c8 backspace works on password");
    vptr = milotic_get_text_value(ctx, pw_id, &vlen);
    CHECK(vptr != NULL && vlen == 6 && memcmp(vptr, "Secret", 6) == 0, "c8 password raw value back to Secret");

    /* A hold delivers multiple downs and a single release. Each down removes
       one scalar, even when adjacent characters have different UTF-8 widths. */
    milotic_key(ctx, 0, 0x00e9, 0, 1);
    milotic_key(ctx, 0, 0x1f30d, 0, 1);
    CHECK(milotic_key(ctx, MILOTIC_HID_BACKSPACE, 0, 0, 1) == MILOTIC_EVENT_INPUT, "c8 held backspace press");
    vptr = milotic_get_text_value(ctx, pw_id, &vlen);
    CHECK(vptr && vlen == 8 && memcmp(vptr, "Secret\xc3\xa9", 8) == 0, "c8 removed four-byte scalar");
    CHECK(milotic_key(ctx, MILOTIC_HID_BACKSPACE, 0, 0, 1) == MILOTIC_EVENT_INPUT, "c8 held backspace repeat");
    CHECK(milotic_key(ctx, MILOTIC_HID_BACKSPACE, 0, 0, 0) == MILOTIC_EVENT_NONE, "c8 release is inert");
    vptr = milotic_get_text_value(ctx, pw_id, &vlen);
    CHECK(vptr && vlen == 6 && memcmp(vptr, "Secret", 6) == 0, "c8 repeat removed two-byte scalar only");

    /* Unfocus #pw so #pw ("Secret" masked -> "******") and #plain ("******") render identically */
    milotic_focus(ctx, -1);

    /* 3. Build 2 atlases (ARGB8 9-slice + RGBA8 3-slice) & 3 SkinFrames */
    uint32_t atlas0[24 * 24]; /* ARGB8: corners=0xFF1020D0, edges=0xFF20B030, center=0xFF804020 */
    for (int y = 0; y < 24; y++) {
        for (int x = 0; x < 24; x++) {
            int cx = (x < 4 || x >= 20);
            int cy = (y < 4 || y >= 20);
            if (cx && cy)      atlas0[y * 24 + x] = 0xFF1020D0u; /* ARGB blue corner */
            else if (cx || cy) atlas0[y * 24 + x] = 0xFF20B030u; /* ARGB green edge */
            else               atlas0[y * 24 + x] = 0xFF804020u; /* ARGB brown center */
        }
    }
    uint32_t atlas1[24 * 12]; /* RGBA8 (0xAABBGGRR): left=R(0xFF0000E0), mid=G(0xFF00E000), right=B(0xFFE00000) */
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 24; x++) {
            if (x < 4)       atlas1[y * 24 + x] = 0xFF0000E0u; /* RGBA red -> ARGB 0xFFE00000 */
            else if (x < 20) atlas1[y * 24 + x] = 0xFF00E000u; /* RGBA green -> ARGB 0xFF00E000 */
            else             atlas1[y * 24 + x] = 0xFFE00000u; /* RGBA blue -> ARGB 0xFF0000E0 */
        }
    }

    milotic_atlas_slot_t atlases[2];
    memset(atlases, 0, sizeof(atlases));
    atlases[0].pixels = atlas0; atlases[0].width = 24; atlases[0].height = 24; atlases[0].stride_px = 24; atlases[0].fmt = MILOTIC_ATLAS_FMT_ARGB8;
    atlases[1].pixels = atlas1; atlases[1].width = 24; atlases[1].height = 12; atlases[1].stride_px = 24; atlases[1].fmt = MILOTIC_ATLAS_FMT_RGBA8;
    milotic_set_atlases(ctx, atlases, 2);

    milotic_skin_frame_t skins[3];
    memset(skins, 0, sizeof(skins));
    /* Skin 1: 9-slice from atlas0 */
    skins[0].atlas_idx = 0; skins[0].mode = MILOTIC_SKIN_SLICE_9; skins[0].alpha = 255;
    skins[0].sx = 0; skins[0].sy = 0; skins[0].sw = 24; skins[0].sh = 24;
    skins[0].inset_l = 4; skins[0].inset_t = 4; skins[0].inset_r = 4; skins[0].inset_b = 4;
    /* Skin 2: 3-slice horizontal from atlas1 (RGBA8) */
    skins[1].atlas_idx = 1; skins[1].mode = MILOTIC_SKIN_SLICE_3H; skins[1].alpha = 255;
    skins[1].sx = 0; skins[1].sy = 0; skins[1].sw = 24; skins[1].sh = 12;
    skins[1].inset_l = 4; skins[1].inset_r = 4;
    /* Skin 3: stretch from atlas0 center with golden tint */
    skins[2].atlas_idx = 0; skins[2].mode = MILOTIC_SKIN_STRETCH; skins[2].alpha = 255;
    skins[2].sx = 8; skins[2].sy = 8; skins[2].sw = 8; skins[2].sh = 8;
    skins[2].tint_argb = 0x80FFD000u;
    milotic_set_skins(ctx, skins, 3);

    /* 4. Paint-over ARGB preserves 3D backdrop outside widgets + renders 9-slice skin 1 + masked password */
    uint32_t *fb = (uint32_t *)malloc(320u * 200u * sizeof(uint32_t));
    CHECK(fb != NULL, "c8 alloc fb");
    for (int i = 0; i < 320 * 200; i++) fb[i] = 0xFF112233u;

    milotic_tick(ctx, 320, 200, 1016000000ULL);
    CHECK(milotic_paint_over(ctx, fb, 320, 200, 320) >= 1, "c8 milotic_paint_over ARGB");

    /* Bottom-right corner outside widgets MUST remain untouched 0xFF112233 */
    CHECK(fb[199 * 320 + 319] == 0xFF112233u, "c8 paint_over preserves 3D backdrop pixel (319,199)");
    CHECK(fb[195 * 320 + 300] == 0xFF112233u, "c8 paint_over preserves 3D backdrop pixel (300,195)");

    /* Compare rendered #pw ("Secret" masked) vs #plain ("******") rows pixel-for-pixel */
    milotic_rect_t r_pw = {0}, r_pl = {0};
    CHECK(milotic_get_node_rect(ctx, pw_id, &r_pw) == 1 && milotic_get_node_rect(ctx, plain_id, &r_pl) == 1, "c8 rects for #pw & #plain");
    int pw_diff = 0;
    for (int dy = 2; dy < r_pw.h - 2; dy++) {
        for (int dx = 2; dx < r_pw.w - 2; dx++) {
            if (fb[(r_pw.y + dy) * 320 + (r_pw.x + dx)] != fb[(r_pl.y + dy) * 320 + (r_pl.x + dx)]) {
                pw_diff++;
            }
        }
    }
    CHECK(pw_diff == 0, "c8 password field renders identical glyphs to '******'");

    /* Verify #skin-btn normal state renders 9-slice skin 1 */
    milotic_rect_t r_btn = {0};
    CHECK(milotic_get_node_rect(ctx, skin_btn_id, &r_btn) == 1 && r_btn.w == 120 && r_btn.h == 32, "c8 #skin-btn rect == 120x32");
    CHECK(fb[(r_btn.y + 1) * 320 + (r_btn.x + 1)] == 0xFF1020D0u, "c8 skin 1 9-slice TL corner == 0xFF1020D0");
    CHECK(fb[(r_btn.y + 1) * 320 + (r_btn.x + 60)] == 0xFF20B030u, "c8 skin 1 9-slice top edge == 0xFF20B030");
    CHECK(fb[(r_btn.y + 16) * 320 + (r_btn.x + 10)] == 0xFF804020u, "c8 skin 1 9-slice center == 0xFF804020");

    /* Hover #skin-btn -> CSS :hover { skin: 2; } (3-slice RGBA8) */
    milotic_pointer_move(ctx, r_btn.x + 60, r_btn.y + 16);
    milotic_tick(ctx, 320, 200, 1032000000ULL);
    for (int i = 0; i < 320 * 200; i++) fb[i] = 0xFF112233u;
    CHECK(milotic_paint_over(ctx, fb, 320, 200, 320) >= 1, "c8 paint_over hover skin 2");
    CHECK(fb[(r_btn.y + 16) * 320 + (r_btn.x + 1)] == 0xFFE00000u, "c8 skin 2 3-slice RGBA8 left cap swizzled to ARGB red");
    CHECK(fb[(r_btn.y + 16) * 320 + (r_btn.x + 10)] == 0xFF00E000u, "c8 skin 2 3-slice RGBA8 middle == ARGB green");
    CHECK(fb[(r_btn.y + 16) * 320 + (r_btn.x + r_btn.w - 2)] == 0xFF0000E0u, "c8 skin 2 3-slice RGBA8 right cap swizzled to ARGB blue");

    /* Pointer leave (verify clean EVENT_NONE) + Focus #skin-btn -> CSS :focus { skin: 3; } */
    CHECK(milotic_pointer_leave(ctx) == MILOTIC_EVENT_NONE, "c8 milotic_pointer_leave returns EVENT_NONE cleanly");
    CHECK(milotic_focus(ctx, skin_btn_id) == 1, "c8 focus #skin-btn");
    milotic_tick(ctx, 320, 200, 1048000000ULL);
    for (int i = 0; i < 320 * 200; i++) fb[i] = 0xFF112233u;
    CHECK(milotic_paint_over(ctx, fb, 320, 200, 320) >= 1, "c8 paint_over focus skin 3");
    uint32_t fpx = fb[(r_btn.y + 16) * 320 + (r_btn.x + 10)];
    /* Skin 3 = brown (0x80,0x40,0x20) + 50% golden tint (0xFF,0xD0,0x00) -> R >= 0xB0, G >= 0x80, B <= 0x20 */
    CHECK(((fpx >> 16) & 0xFFu) >= 0xB0u && ((fpx >> 8) & 0xFFu) >= 0x80u && (fpx & 0xFFu) <= 0x20u,
          "c8 skin 3 stretch + tint_argb scrim applied on :focus");

    /* 5. Paint-over RGBA preserves RGBA backdrop and swizzles painted widgets to RGBA */
    for (int i = 0; i < 320 * 200; i++) fb[i] = 0xFF332211u; /* RGBA: R=0x11, G=0x22, B=0x33, A=0xFF */
    CHECK(milotic_paint_over_rgba(ctx, fb, 320, 200, 320) >= 1, "c8 milotic_paint_over_rgba");
    CHECK(fb[199 * 320 + 319] == 0xFF332211u, "c8 paint_over_rgba preserves RGBA backdrop exactly");
    milotic_rect_t r_badge = {0};
    CHECK(milotic_get_node_rect(ctx, badge_id, &r_badge) == 1, "c8 get_node_rect(#red-badge)");
    uint32_t bpx = fb[(r_badge.y + 10) * 320 + (r_badge.x + 20)];
    /* #E62040 in RGBA (0xAABBGGRR): R (low byte) == 0xE6, G == 0x20, B == 0x40, A == 0xFF */
    CHECK((bpx >> 24) == 0xFFu && (bpx & 0xFFu) == 0xE6u && ((bpx >> 8) & 0xFFu) == 0x20u && ((bpx >> 16) & 0xFFu) == 0x40u,
          "c8 paint_over_rgba swizzles #E62040 widget to exact RGBA 0xFF4020E6");

    /* 6. GPU Quad-Batch CSS skin emission (stretch & 9-slice, including GPU-only NULL-pixel atlas) */
    milotic_quad_instance_t skin_quads[256];
    uint32_t sq_cnt = 0, sq_ovf = 0;
    CHECK(milotic_paint_quads(ctx, 320, 200, skin_quads, 256, &sq_cnt, &sq_ovf) == 1 && sq_ovf == 0,
          "c8 gpu paint_quads skin 3 stretch");
    uint32_t skin3_tex = 0;
    for (uint32_t qi = 0; qi < sq_cnt; qi++) {
        if (skin_quads[qi].kind == MILOTIC_QUAD_TEXTURED && skin_quads[qi].tex_id == MILOTIC_TEX_ID_ATLAS_BASE + 0u)
            skin3_tex++;
    }
    CHECK(skin3_tex == 1, "c8 gpu skin 3 stretch emits 1 QUAD_TEXTURED on ATLAS_BASE+0");

    /* Unfocus -> back to skin 1 (9-slice on atlas 0) with NULL pixels (GPU-only atlas!) */
    atlases[0].pixels = NULL;
    milotic_set_atlases(ctx, atlases, 2);
    milotic_focus(ctx, -1);
    milotic_tick(ctx, 320, 200, 1064000000ULL);
    sq_cnt = 0; sq_ovf = 0;
    CHECK(milotic_paint_quads(ctx, 320, 200, skin_quads, 256, &sq_cnt, &sq_ovf) == 1 && sq_ovf == 0,
          "c8 gpu paint_quads skin 1 9-slice (GPU-only NULL pixel atlas)");
    uint32_t skin1_tex = 0;
    for (uint32_t qi = 0; qi < sq_cnt; qi++) {
        if (skin_quads[qi].kind == MILOTIC_QUAD_TEXTURED && skin_quads[qi].tex_id == MILOTIC_TEX_ID_ATLAS_BASE + 0u)
            skin1_tex++;
    }
    CHECK(skin1_tex == 9, "c8 gpu skin 1 9-slice emits 9 QUAD_TEXTURED patches on ATLAS_BASE+0");

    free(fb);
    free(arena);
    report_suite("C8. Password Masking, Focus/Rect Query, Direct Paint-Over & Declarative CSS Atlas Skinning");
}

static void test_non_button_event_handlers(void) {
    static const char *EV_UIML =
        "<window title=\"Events\" width=\"400\" height=\"240\" frameless=\"true\">\n"
        "  <box id=\"stage\">\n"
        "    <box id=\"card-a\">\n"
        "      <label id=\"card-a-lbl\">Clickable Box</label>\n"
        "    </box>\n"
        "    <box id=\"card-b\" on-click=\"decl_click\">\n"
        "      <label id=\"card-b-lbl\">Declarative Box</label>\n"
        "    </box>\n"
        "  </box>\n"
        "</window>\n";

    static const char *EV_CSS =
        "#stage { width: 400pt; height: 240pt; padding: 12pt; gap: 10pt; }\n"
        "#card-a { width: 200pt; height: 60pt; background: #223344; }\n"
        "#card-b { width: 200pt; height: 60pt; background: #334455; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "c9 alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c9 init");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c9 default css");
    CHECK(milotic_append_css(ctx, EV_CSS, 0, NULL) == MILOTIC_OK, "c9 ev css");
    CHECK(milotic_load_uiml(ctx, EV_UIML, 0, NULL) == MILOTIC_OK, "c9 uiml");
    milotic_set_reduce_motion(ctx, 1);
    milotic_tick(ctx, 400, 240, 1000000000ULL);

    int32_t card_a = milotic_find(ctx, "card-a", 0);
    int32_t card_b = milotic_find(ctx, "card-b", 0);
    CHECK(card_a >= 0 && card_b >= 0, "c9 find #card-a and #card-b");

    milotic_rect_t ra = {0}, rb = {0};
    CHECK(milotic_get_node_rect(ctx, card_a, &ra) == 1, "c9 rect #card-a");
    CHECK(milotic_get_node_rect(ctx, card_b, &rb) == 1, "c9 rect #card-b");
    int32_t ax = ra.x + ra.w / 2, ay = ra.y + ra.h / 2;
    int32_t bx = rb.x + rb.w / 2, by = rb.y + rb.h / 2;

    /* 1. Declarative <box on-click="decl_click"> fires MILOTIC_EVENT_CLICK without a <button> */
    milotic_event_t ev;
    milotic_pointer_button(ctx, bx, by, MILOTIC_BTN_PRIMARY, 1);
    uint32_t k = milotic_pointer_button(ctx, bx, by, MILOTIC_BTN_PRIMARY, 0);
    CHECK(k == MILOTIC_EVENT_CLICK, "c9 declarative <box on-click> emits EVENT_CLICK");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.kind == MILOTIC_EVENT_CLICK &&
          ev.node_id == card_b && ev.handler_len == 10 && memcmp(ev.handler_ptr, "decl_click", 10) == 0,
          "c9 declarative <box on-click> delivers handler 'decl_click'");

    /* 2. Plain <box> with no handler does NOT emit click */
    milotic_pointer_button(ctx, ax, ay, MILOTIC_BTN_PRIMARY, 1);
    k = milotic_pointer_button(ctx, ax, ay, MILOTIC_BTN_PRIMARY, 0);
    CHECK(k == MILOTIC_EVENT_NONE, "c9 plain <box> ignores click before registration");

    /* 3. Dynamic registration via milotic_set_handler on <box> (including child-label hit bubbling!) */
    CHECK(milotic_set_handler(ctx, card_a, MILOTIC_HANDLER_PRIMARY, "on_card_a", 0) == MILOTIC_OK,
          "c9 milotic_set_handler PRIMARY on #card-a");
    milotic_pointer_button(ctx, ax, ay, MILOTIC_BTN_PRIMARY, 1);
    k = milotic_pointer_button(ctx, ax, ay, MILOTIC_BTN_PRIMARY, 0);
    CHECK(k == MILOTIC_EVENT_CLICK, "c9 dynamically bound <box> emits EVENT_CLICK");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.node_id == card_a &&
          ev.handler_len == 9 && memcmp(ev.handler_ptr, "on_card_a", 9) == 0,
          "c9 dynamically bound <box> delivers handler 'on_card_a'");

    /* 4. Right-click context handler via MILOTIC_HANDLER_CONTEXT */
    CHECK(milotic_set_handler(ctx, card_a, MILOTIC_HANDLER_CONTEXT, "on_card_ctx", 0) == MILOTIC_OK,
          "c9 milotic_set_handler CONTEXT on #card-a");
    k = milotic_pointer_button(ctx, ax, ay, MILOTIC_BTN_SECONDARY, 1);
    CHECK(k == MILOTIC_EVENT_CONTEXT_MENU, "c9 right-click on bound <box> emits EVENT_CONTEXT_MENU");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.node_id == card_a &&
          ev.handler_len == 11 && memcmp(ev.handler_ptr, "on_card_ctx", 11) == 0,
          "c9 context handler delivers 'on_card_ctx'");

    /* 5. Clearing handler with NULL, 0 cleanly unregisters click without touching string arena */
    CHECK(milotic_set_handler(ctx, card_a, MILOTIC_HANDLER_PRIMARY, NULL, 0) == MILOTIC_OK,
          "c9 milotic_set_handler NULL clears handler");
    milotic_pointer_button(ctx, ax, ay, MILOTIC_BTN_PRIMARY, 1);
    k = milotic_pointer_button(ctx, ax, ay, MILOTIC_BTN_PRIMARY, 0);
    CHECK(k == MILOTIC_EVENT_NONE, "c9 cleared <box> no longer fires EVENT_CLICK");

    /* 6. Invalid slot rejected */
    CHECK(milotic_set_handler(ctx, card_a, 99u, "bad", 3) == MILOTIC_ERR_INVALID_ARG,
          "c9 invalid handler slot returns ERR_INVALID_ARG");

    uint64_t old_card = milotic_node_handle(ctx, card_b);
    milotic_pointer_button(ctx, bx, by, MILOTIC_BTN_PRIMARY, 1);
    milotic_pointer_button(ctx, bx, by, MILOTIC_BTN_PRIMARY, 0);
    CHECK(milotic_peek_event(ctx, &ev) && ev.node_id == card_b, "pending card click");
    CHECK(milotic_clear_children(ctx, milotic_find(ctx, "stage", 0)) == MILOTIC_OK &&
          milotic_node_handle(ctx, card_b) == 0 && !milotic_poll_event(ctx, &ev),
          "removing the target discards its pending click");
    CHECK(milotic_load_uiml(ctx, EV_UIML, 0, NULL) == MILOTIC_OK &&
          milotic_find(ctx, "card-b", 0) == card_b && milotic_resolve_handle(ctx, old_card) == -1 &&
          milotic_resolve_handle(ctx, milotic_node_handle(ctx, card_b)) == card_b,
          "reloading the same document replaces handles even at identical indices");

    CHECK(milotic_load_uiml(ctx, "<window><text-field id=\"edit\" on-input=\"typed\" on-click=\"clicked\" "
          "on-submit=\"sent\" on-drop=\"dropped\"/></window>", 0, NULL) == MILOTIC_OK, "independent event fixture");
    milotic_tick(ctx, 400, 240, 2000000000ULL);
    int32_t edit = milotic_find(ctx, "edit", 0);
    milotic_focus(ctx, edit);
    milotic_key(ctx, 0, 'x', 0, 1);
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_INPUT && ev.handler_len == 5 &&
          !memcmp(ev.handler_ptr, "typed", 5), "on-click cannot overwrite on-input");
    CHECK(milotic_set_handler(ctx, edit, MILOTIC_HANDLER_INPUT, NULL, 0) == MILOTIC_OK, "clear just on-input");
    milotic_key(ctx, 0, 'y', 0, 1);
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_INPUT && ev.handler_len == 0,
          "unregistered input does not fall through to click");
    milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1);
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_SUBMIT && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "sent", 4), "on-submit survives on-drop and input removal");
    milotic_set_handler(ctx, edit, MILOTIC_HANDLER_INPUT, "first", 0);
    milotic_key(ctx, 0, 'a', 0, 1);
    milotic_pointer_move(ctx, 0, 0);
    milotic_set_handler(ctx, edit, MILOTIC_HANDLER_INPUT, "second", 0);
    milotic_key(ctx, 0, 'b', 0, 1);
    CHECK(milotic_peek_event(ctx, &ev) && ev.text_len == 3 && !memcmp(ev.text_ptr, "xya", 3),
          "peek sees the first edit even after a no-op and another edit");
    CHECK(milotic_poll_event(ctx, &ev) && ev.handler_len == 5 && !memcmp(ev.handler_ptr, "first", 5) &&
          ev.text_len == 3 && !memcmp(ev.text_ptr, "xya", 3), "first handler and text are snapshots");
    CHECK(milotic_poll_event(ctx, &ev) && ev.handler_len == 6 && !memcmp(ev.handler_ptr, "second", 6) &&
          ev.text_len == 4 && !memcmp(ev.text_ptr, "xyab", 4), "second edit follows first");
    size_t queued = 0;
    while (queued < fp && milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1) == MILOTIC_EVENT_SUBMIT) queued++;
    CHECK(queued > 1 && queued < fp && milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1) == MILOTIC_EVENT_QUEUE_FULL,
          "backpressure is explicit");
    CHECK(milotic_take_event_error(ctx) == MILOTIC_EVENT_QUEUE_FULL && !milotic_take_event_error(ctx), "sticky overflow clears once");
    CHECK(milotic_poll_event(ctx, &ev) && milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1) == MILOTIC_EVENT_SUBMIT,
          "reuse consumed queue space");
    size_t drained = 0;
    while (milotic_poll_event(ctx, &ev)) drained++;
    CHECK(drained == queued, "overflow and compaction preserve every pending event");
    CHECK(milotic_load_uiml(ctx, "<button on-clik=\"bad\"/>", 0, NULL) == MILOTIC_ERR_SYNTAX,
          "unknown event attributes fail instead of being ignored");

    free(arena);
    report_suite("C9. Buttonless Event Handler Registration (milotic_set_handler & bubbling)");
}

static void test_custom_hardware_cursors(void) {
    static const char *CUR_UIML =
        "<window title=\"Cursors\" width=\"320\" height=\"200\">\n"
        "  <box id=\"c-stage\">\n"
        "    <box id=\"c-custom\"/>\n"
        "  </box>\n"
        "</window>\n";
    static const char *CUR_CSS =
        "#c-stage { width: 320pt; height: 200pt; padding: 10pt; }\n"
        "#c-custom { width: 120pt; height: 60pt; cursor: custom-48; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "c10 alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c10 init");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c10 default css");
    CHECK(milotic_append_css(ctx, CUR_CSS, 0, NULL) == MILOTIC_OK, "c10 custom cursor css");
    CHECK(milotic_load_uiml(ctx, CUR_UIML, 0, NULL) == MILOTIC_OK, "c10 uiml");
    milotic_set_reduce_motion(ctx, 1);
    milotic_tick(ctx, 320, 200, 1000000000ULL);

    uint32_t px_def[32 * 32];
    uint32_t px_48[32 * 32];
    uint32_t px_65[32 * 32];
    memset(px_def, 0xAA, sizeof(px_def));
    memset(px_48, 0xBB, sizeof(px_48));
    memset(px_65, 0xCC, sizeof(px_65));

    milotic_cursor_image_t q = {0};
    CHECK(milotic_cursor_image(ctx, &q) == 0, "c10 unregistered default cursor returns 0");

    milotic_cursor_image_t reg = { px_def, 32, 32, 10, 5, 0, 0 };
    CHECK(milotic_register_cursor(ctx, MILOTIC_CURSOR_DEFAULT, &reg) == MILOTIC_OK, "c10 register default");
    uint32_t fl = milotic_tick(ctx, 320, 200, 1016000000ULL);
    CHECK((fl & MILOTIC_FRAME_CURSOR_CHANGED) != 0, "c10 registering active cursor sets FRAME_CURSOR_CHANGED");
    CHECK(milotic_cursor_image(ctx, &q) == 1 && q.pixels == px_def && q.hot_x == 10 && q.hot_y == 5 && q.cursor_id == 0,
          "c10 query default custom cursor image matches");

    milotic_cursor_image_t reg48 = { px_48, 32, 32, 16, 16, 0, 0 };
    CHECK(milotic_register_cursor(ctx, 48, &reg48) == MILOTIC_OK, "c10 register custom-48");
    int32_t n48 = milotic_find(ctx, "c-custom", 0);
    milotic_rect_t r48 = {0};
    CHECK(n48 >= 0 && milotic_get_node_rect(ctx, n48, &r48) == 1, "c10 rect #c-custom");
    milotic_pointer_move(ctx, r48.x + 10, r48.y + 10);
    fl = milotic_tick(ctx, 320, 200, 1032000000ULL);
    CHECK((fl & MILOTIC_FRAME_CURSOR_CHANGED) != 0, "c10 hover custom-48 sets FRAME_CURSOR_CHANGED");
    CHECK(milotic_cursor(ctx) == 48u, "c10 milotic_cursor returns 48");
    CHECK(milotic_cursor_image(ctx, &q) == 1 && q.pixels == px_48 && q.hot_x == 16 && q.cursor_id == 48,
          "c10 query custom-48 image matches");

    /* Override (e.g. world hover over mob/NPC) supersedes UI CSS, -1 releases back */
    milotic_cursor_image_t reg65 = { px_65, 32, 32, 2, 0, 0, 0 };
    CHECK(milotic_register_cursor(ctx, 65, &reg65) == MILOTIC_OK, "c10 register custom-65");
    milotic_set_cursor_override(ctx, 65);
    fl = milotic_tick(ctx, 320, 200, 1048000000ULL);
    CHECK((fl & MILOTIC_FRAME_CURSOR_CHANGED) != 0 && milotic_cursor(ctx) == 65u, "c10 cursor override -> 65");
    CHECK(milotic_cursor_image(ctx, &q) == 1 && q.pixels == px_65 && q.hot_x == 2 && q.hot_y == 0 && q.cursor_id == 65,
          "c10 query override-65 image matches");

    milotic_set_cursor_override(ctx, -1);
    fl = milotic_tick(ctx, 320, 200, 1064000000ULL);
    CHECK((fl & MILOTIC_FRAME_CURSOR_CHANGED) != 0 && milotic_cursor(ctx) == 48u, "c10 release override -> 48");

    /* Clearing registration reverts to system cursor */
    CHECK(milotic_register_cursor(ctx, 48, NULL) == MILOTIC_OK, "c10 clear custom-48");
    CHECK(milotic_cursor_image(ctx, &q) == 0, "c10 cleared custom-48 returns 0");
    CHECK(milotic_register_cursor(ctx, 128, &reg) == MILOTIC_ERR_INVALID_ARG, "c10 out-of-range id rejected");

    free(arena);
    report_suite("C10. Custom Hardware Cursor Registry, CSS custom-N & World Override");
}

static void test_chrome_controls_header_scheme_and_stripes(void) {
    static const char *CSD_UIML =
        "<window title=\"Chrome Test\" width=\"480\" height=\"240\" resizable=\"true\">\n"
        "  <header-bar id=\"hb\" class=\"compact\"><label id=\"ttl\">Chrome</label></header-bar>\n"
        "  <box class=\"content-area\">\n"
        "    <box id=\"swatch\" class=\"card\"/>\n"
        "  </box>\n"
        "</window>\n";
    static const char *CSD_CSS = "#swatch { width: 120pt; height: 48pt; }\n";

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c11 init");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c11 default css");
    CHECK(milotic_append_css(ctx, CSD_CSS, 0, NULL) == MILOTIC_OK, "c11 css");
    CHECK(milotic_load_uiml(ctx, CSD_UIML, 0, NULL) == MILOTIC_OK, "c11 uiml");
    milotic_set_reduce_motion(ctx, 1);

    /* Configure macOS traffic-lights on left + dark cobalt HeaderBar tint */
    milotic_set_window_controls(ctx, 0, MILOTIC_WINCTRL_ORDER_CMM, 1);
    milotic_host_policy_t pol = {0};
    milotic_get_host_policy(ctx, &pol);
    CHECK(pol.chrome_layout == MILOTIC_CHROME_START, "c11 left controls set CHROME_START");

    milotic_set_header_scheme(ctx, 0xFF1D4ED8u);
    int32_t sw = milotic_find(ctx, "swatch", 0);
    CHECK(sw >= 0, "c11 find #swatch");
    const uint32_t colors[4] = { 0xFF1E293Bu, 0xFF38BDF8u, 0xFFFB7185u, 0xFFFACC15u };
    milotic_set_node_stripes(ctx, sw, colors, 4);

    uint32_t fl = milotic_tick(ctx, 480, 240, 1000000000ULL);
    CHECK((fl & MILOTIC_FRAME_REDRAW) != 0, "c11 redraw requested");

    uint32_t *fb = (uint32_t *)calloc(480u * 240u, sizeof(uint32_t));
    CHECK(fb != NULL, "c11 alloc fb");
    CHECK(milotic_paint(ctx, fb, 480, 240, 480) >= 1, "c11 paint tinted CSD + stripes");

    milotic_rect_t header;
    CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, "hb", 0), &header) && header.h == 32,
          "compact traffic-light header fits in 32pt");
    /* Verify header-bar picked up strong blue tint (B > R) */
    uint32_t hb_px = fb[18u * 480u + 240u];
    uint32_t hb_r = (hb_px >> 16) & 0xFFu;
    uint32_t hb_b = hb_px & 0xFFu;
    CHECK(hb_b > hb_r + 40u, "c11 tinted header-bar pixel is visibly blue");

    /* Verify angled stripes produced multiple distinct colors inside #swatch */
    milotic_rect_t rsw = {0};
    CHECK(milotic_get_node_rect(ctx, sw, &rsw) == 1 && rsw.w >= 80 && rsw.h >= 32, "c11 swatch rect");
    uint32_t px_l = fb[(size_t)(rsw.y + rsw.h / 2) * 480u + (size_t)(rsw.x + 12)];
    uint32_t px_r = fb[(size_t)(rsw.y + rsw.h / 2) * 480u + (size_t)(rsw.x + rsw.w - 12)];
    CHECK(px_l != px_r, "c11 angled node stripes render distinct bands");

    const uint32_t actions[] = {MILOTIC_EVENT_CLOSE_REQUESTED, MILOTIC_EVENT_MINIMIZE_REQ, MILOTIC_EVENT_TOGGLE_MAXIMIZE};
    for (int i = 0; i < 3; i++) {
        int x = 18 + i * 20, y = header.y + header.h / 2;
        milotic_pointer_button(ctx, x, y, MILOTIC_BTN_PRIMARY, 1);
        CHECK(milotic_pointer_button(ctx, x, y, MILOTIC_BTN_PRIMARY, 0) == actions[i], "c11 traffic-light action");
    }

    /* Switch to right-side controls + clear tint */
    milotic_set_window_controls(ctx, 1, MILOTIC_WINCTRL_ORDER_MMC, 0);
    milotic_get_host_policy(ctx, &pol);
    CHECK(pol.chrome_layout == MILOTIC_CHROME_END, "c11 right controls set CHROME_END");
    milotic_set_header_scheme(ctx, 0);
    milotic_set_node_stripes(ctx, sw, NULL, 0);

    free(fb);
    free(arena);
    report_suite("C11. Window Controls, HeaderBar Scheme Tinting & Angled Node Stripes");
}

static uint32_t swizzle_argb_rgba_u32(uint32_t p) {
    return (p & 0xFF00FF00u) | ((p & 0xFFu) << 16) | ((p >> 16) & 0xFFu);
}

static void test_simd_swizzle_edge_widths(void) {
    static const char *SIMD_UIML =
        "<window title=\"Swizzle\" width=\"64\" height=\"16\">\n"
        "  <box class=\"content-area\">\n"
        "    <label class=\"title-2\">Swizzle</label>\n"
        "  </box>\n"
        "</window>\n";
    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    CHECK(arena != NULL, "c12 alloc arena");
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    CHECK(ctx != NULL, "c12 init");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "c12 default css");
    CHECK(milotic_load_uiml(ctx, SIMD_UIML, 0, NULL) == MILOTIC_OK, "c12 uiml");
    milotic_set_reduce_motion(ctx, 1);
    (void)milotic_tick(ctx, 64, 16, 1000000000ULL);

    const int widths[] = { 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 33 };
    const int h = 5;
    for (size_t wi = 0; wi < sizeof(widths) / sizeof(widths[0]); wi++) {
        int w = widths[wi];
        int stride = w + 3; /* deliberately unaligned row stride */
        size_t cells = (size_t)stride * (size_t)h;
        size_t raw_cells = cells + 11;
        uint32_t *ref_raw = (uint32_t *)malloc(raw_cells * sizeof(uint32_t));
        uint32_t *test_raw = (uint32_t *)malloc(raw_cells * sizeof(uint32_t));
        CHECK(ref_raw != NULL && test_raw != NULL, "c12 alloc buffers");
        for (size_t i = 0; i < raw_cells; i++) {
            ref_raw[i] = 0xA5A5A5A5u;
            test_raw[i] = 0x5A5A5A5Au;
        }
        size_t off = (wi % 3u) + 1u; /* 1..3 pixel offset -> 4/8/12 byte unaligned */
        uint32_t *test = test_raw + off;

        CHECK(milotic_paint(ctx, ref_raw, w, h, stride) >= 1, "c12 paint ARGB ref");
        CHECK(milotic_paint_rgba(ctx, test, w, h, stride) >= 1, "c12 paint_rgba swizzle");

        for (size_t i = 0; i < off; i++) {
            CHECK(test_raw[i] == 0x5A5A5A5Au, "c12 guard before unaligned base");
        }
        for (size_t i = off + cells; i < raw_cells; i++) {
            CHECK(test_raw[i] == 0x5A5A5A5Au, "c12 guard after row block");
        }
        for (int y = 0; y < h; y++) {
            size_t row = (size_t)y * (size_t)stride;
            for (int x = 0; x < w; x++) {
                uint32_t a = ref_raw[row + (size_t)x];
                uint32_t got = test[row + (size_t)x];
                CHECK(got == swizzle_argb_rgba_u32(a),
                      "c12 RGBA swizzle matches ARGB byte-swap");
            }
            for (int x = w; x < stride; x++) {
                CHECK(test[row + (size_t)x] == 0x5A5A5A5Au,
                      "c12 stride gap untouched");
            }
        }
        /* Also verify unique-per-pixel rainbow values via paint_over_rgba (catches any SIMD lane-duplication bugs!) */
        for (int y = 0; y < h; y++) {
            size_t row = (size_t)y * (size_t)stride;
            for (int x = 0; x < w; x++) {
                uint32_t uniq = (0x80u << 24) |
                                (((uint32_t)(x * 17 + y * 31 + 3) & 0xFFu) << 16) |
                                (((uint32_t)(x * 7 + y * 13 + 9) & 0xFFu) << 8) |
                                ((uint32_t)(x * 23 + y * 5 + 19) & 0xFFu);
                ref_raw[row + (size_t)x] = uniq;
                test[row + (size_t)x] = swizzle_argb_rgba_u32(uniq);
            }
        }
        CHECK(milotic_paint_over(ctx, ref_raw, w, h, stride) >= 1, "c12 paint_over ARGB rainbow");
        CHECK(milotic_paint_over_rgba(ctx, test, w, h, stride) >= 1, "c12 paint_over_rgba rainbow");
        for (int y = 0; y < h; y++) {
            size_t row = (size_t)y * (size_t)stride;
            for (int x = 0; x < w; x++) {
                uint32_t a = ref_raw[row + (size_t)x];
                uint32_t got = test[row + (size_t)x];
                CHECK(got == swizzle_argb_rgba_u32(a),
                      "c12 unique-per-pixel rainbow RGBA swizzle matches ARGB");
            }
        }
        free(ref_raw);
        free(test_raw);
    }

    /* Width 0 must be a total no-op and never touch pixel memory. */
    uint32_t zero_buf[8];
    for (int i = 0; i < 8; i++) zero_buf[i] = 0x12345678u;
    CHECK(milotic_paint_rgba(ctx, zero_buf, 0, 4, 4) == 0, "c12 width 0 returns 0");
    for (int i = 0; i < 8; i++) {
        CHECK(zero_buf[i] == 0x12345678u, "c12 width 0 leaves memory untouched");
    }

    free(arena);
    report_suite("C12. SIMD ARGB<->RGBA Swizzle Edge Widths (0..33) & Unaligned Strides/Offsets");
}

static void test_skinned_progress_clip_and_uv_scroll(void) {
    size_t asz = milotic_footprint(NULL);
    void *arena = calloc(1, asz);
    CHECK(arena != NULL, "c13 arena alloc");
    milotic_ctx_t *ctx = milotic_init(arena, asz, NULL);
    CHECK(ctx != NULL, "c13 milotic_init");

    /* Build 64x32 ARGB8 atlas:
     *   [0..16,  0..16]: solid dark gray track (#FF303030)
     *   [16..32, 0..16]: solid bright green fill (#FF20D040)
     *   [32..48, 0..16]: overlay 3H bezel: left 4px & right 4px solid gold (#FFE0C040), middle 8px transparent (0)
     *   [48..64, 0..16]: UV wrap stripe: left 8px red (#FFFF2020), right 8px blue (#FF2040FF)
     */
    uint32_t atlas_px[64 * 32];
    memset(atlas_px, 0, sizeof(atlas_px));
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) atlas_px[y * 64 + x] = 0xFF303030u;
        for (int x = 16; x < 32; x++) atlas_px[y * 64 + x] = 0xFF20D040u;
        for (int x = 32; x < 36; x++) atlas_px[y * 64 + x] = 0xFFE0C040u;
        for (int x = 44; x < 48; x++) atlas_px[y * 64 + x] = 0xFFE0C040u;
        for (int x = 48; x < 56; x++) atlas_px[y * 64 + x] = 0xFFFF2020u;
        for (int x = 56; x < 64; x++) atlas_px[y * 64 + x] = 0xFF2040FFu;
    }

    milotic_atlas_slot_t atlases[1];
    atlases[0].pixels = atlas_px;
    atlases[0].width = 64;
    atlases[0].height = 32;
    atlases[0].stride_px = 64;
    atlases[0].fmt = MILOTIC_ATLAS_FMT_ARGB8;
    milotic_set_atlases(ctx, atlases, 1);

    milotic_skin_frame_t skins[6];
    memset(skins, 0, sizeof(skins));
    /* skin 1: track stretch */
    skins[0].atlas_idx = 0; skins[0].mode = MILOTIC_SKIN_STRETCH; skins[0].alpha = 255;
    skins[0].sx = 0; skins[0].sy = 0; skins[0].sw = 16; skins[0].sh = 16;
    /* skin 2: fill stretch */
    skins[1].atlas_idx = 0; skins[1].mode = MILOTIC_SKIN_STRETCH; skins[1].alpha = 255;
    skins[1].sx = 16; skins[1].sy = 0; skins[1].sw = 16; skins[1].sh = 16;
    /* skin 3: overlay 3H bezel */
    skins[2].atlas_idx = 0; skins[2].mode = MILOTIC_SKIN_SLICE_3H; skins[2].alpha = 255;
    skins[2].sx = 32; skins[2].sy = 0; skins[2].sw = 16; skins[2].sh = 16;
    skins[2].inset_l = 4; skins[2].inset_r = 4; skins[2].flags = MILOTIC_SKIN_F_OVERLAY;
    /* skin 4: circular-clipped green disc */
    skins[3].atlas_idx = 0; skins[3].mode = MILOTIC_SKIN_STRETCH; skins[3].alpha = 255;
    skins[3].sx = 16; skins[3].sy = 0; skins[3].sw = 16; skins[3].sh = 16;
    skins[3].flags = MILOTIC_SKIN_F_CIRCLE_CLIP;
    /* skin 5: UV-wrapped horizontal scrolling stripe (offset by 8px -> blue left, red right!) */
    skins[4].atlas_idx = 0; skins[4].mode = MILOTIC_SKIN_STRETCH; skins[4].alpha = 255;
    skins[4].sx = 48; skins[4].sy = 0; skins[4].sw = 16; skins[4].sh = 16;
    skins[4].flags = MILOTIC_SKIN_F_UV_WRAP_X; skins[4].uv_off_x = 8;
    /* skin 6: plain green stretch (for CSS border-radius clipping test) */
    skins[5].atlas_idx = 0; skins[5].mode = MILOTIC_SKIN_STRETCH; skins[5].alpha = 255;
    skins[5].sx = 16; skins[5].sy = 0; skins[5].sw = 16; skins[5].sh = 16;
    milotic_set_skins(ctx, skins, 6);

    const char *css_src =
        "window { background: #101018; padding: 8pt; gap: 6pt; }"
        ".pb-skin { width: 100pt; height: 12pt; skin: 1; fill-skin: 2; border: 0pt transparent; }"
        ".pb-vital { width: 100pt; height: 12pt; background: #440000; color: #FE0417; padding: 1pt 4pt; skin: 3; }"
        ".disc { width: 32pt; height: 32pt; skin: 4; }"
        ".ribbon { width: 32pt; height: 16pt; skin: 5; }"
        ".rounded { width: 32pt; height: 32pt; skin: 6; border-radius: 10pt; }";
    milotic_diagnostic_t diag;
    CHECK(milotic_load_css(ctx, css_src, strlen(css_src), &diag) == MILOTIC_OK, "c13 load_css");

    const char *uiml =
        "<window width=\"200\" height=\"180\">"
        "  <progress-bar id=\"pb1\" class=\"pb-skin\" fraction=\"0.5\"/>"
        "  <progress-bar id=\"pb2\" class=\"pb-vital\" fraction=\"0.5\"/>"
        "  <box id=\"disc\" class=\"disc\"/>"
        "  <box id=\"rib\" class=\"ribbon\"/>"
        "  <box id=\"rnd\" class=\"rounded\"/>"
        "</window>";
    CHECK(milotic_load_uiml(ctx, uiml, strlen(uiml), &diag) == MILOTIC_OK, "c13 load_uiml");
    milotic_tick(ctx, 200, 180, 1000000ULL);

    uint32_t *fb = (uint32_t *)calloc(200u * 180u, sizeof(uint32_t));
    CHECK(fb != NULL, "c13 fb alloc");
    CHECK(milotic_paint(ctx, fb, 200, 180, 200) >= 1, "c13 paint");

    milotic_rect_t r;
    int id_pb1 = milotic_find(ctx, "pb1", 3);
    CHECK(id_pb1 >= 0 && milotic_get_node_rect(ctx, id_pb1, &r) == 1, "c13 pb1 rect");
    CHECK(fb[(r.y + 6) * 200 + (r.x + 10)] == 0xFF20D040u, "c13 pb1 left half uses fill-skin green");
    CHECK(fb[(r.y + 6) * 200 + (r.x + 80)] == 0xFF303030u, "c13 pb1 right half uses track skin gray");

    int id_pb2 = milotic_find(ctx, "pb2", 3);
    CHECK(id_pb2 >= 0 && milotic_get_node_rect(ctx, id_pb2, &r) == 1, "c13 pb2 rect");
    CHECK(fb[(r.y + 6) * 200 + (r.x + 1)]  == 0xFFE0C040u, "c13 pb2 left edge has SKIN_F_OVERLAY gold bezel");
    CHECK(fb[(r.y + 6) * 200 + (r.x + 98)] == 0xFFE0C040u, "c13 pb2 right edge has SKIN_F_OVERLAY gold bezel");
    CHECK(fb[(r.y + 6) * 200 + (r.x + 20)] == 0xFFFE0417u, "c13 pb2 left inner half has custom red fill color");
    CHECK(fb[(r.y + 6) * 200 + (r.x + 80)] == 0xFF440000u, "c13 pb2 right inner half has dark trough color");

    int id_disc = milotic_find(ctx, "disc", 4);
    CHECK(id_disc >= 0 && milotic_get_node_rect(ctx, id_disc, &r) == 1, "c13 disc rect");
    CHECK(fb[(r.y + 0)  * 200 + (r.x + 0)]  == 0xFF101018u, "c13 SKIN_F_CIRCLE_CLIP clips outer corner");
    CHECK(fb[(r.y + 16) * 200 + (r.x + 16)] == 0xFF20D040u, "c13 SKIN_F_CIRCLE_CLIP keeps center pixel");

    int id_rib = milotic_find(ctx, "rib", 3);
    CHECK(id_rib >= 0 && milotic_get_node_rect(ctx, id_rib, &r) == 1, "c13 rib rect");
    CHECK(fb[(r.y + 8) * 200 + (r.x + 4)]  == 0xFF2040FFu, "c13 SKIN_F_UV_WRAP_X scrolls blue into left half");
    CHECK(fb[(r.y + 8) * 200 + (r.x + 24)] == 0xFFFF2020u, "c13 SKIN_F_UV_WRAP_X wraps red into right half");

    int id_rnd = milotic_find(ctx, "rnd", 3);
    CHECK(id_rnd >= 0 && milotic_get_node_rect(ctx, id_rnd, &r) == 1, "c13 rnd rect");
    CHECK(fb[(r.y + 0)  * 200 + (r.x + 0)]  == 0xFF101018u, "c13 border-radius clips skinned corner");
    CHECK(fb[(r.y + 16) * 200 + (r.x + 16)] == 0xFF20D040u, "c13 border-radius keeps skinned interior");

    const char *parts = "window { padding: 8pt; gap: 6pt; }"
        "slider { width: 100pt; height: 20pt; track-skin: 1; fill-skin: 2; thumb-skin: 5; }"
        "check-box, radio-button { padding: 0; width: 100pt; height: 20pt; indicator-skin: 1;"
        " &:checked { indicator-skin: 2; } &:disabled { indicator-skin: 5; } }";
    CHECK(milotic_load_css(ctx, parts, 0, &diag) == MILOTIC_OK, "control part selectors");
    CHECK(milotic_load_uiml(ctx, "<window><slider id=\"s\" min=\"0\" max=\"100\" value=\"50\"/>"
          "<input type=\"checkbox\" id=\"c\"/><input type=\"radio\" id=\"r\" checked=\"true\"/></window>", 0, &diag) == MILOTIC_OK,
          "native control skin fixture");
    milotic_tick(ctx, 200, 180, 2000000ULL);
    CHECK(milotic_paint(ctx, fb, 200, 180, 200), "paint control skins");
    CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, "s", 0), &r), "slider geometry");
    uint32_t *row = fb + (r.y + r.h/2)*200 + r.x;
    CHECK(row[20] == 0xFF20D040u && row[80] == 0xFF303030u, "slider fill and track");
    CHECK(row[46] == 0xFF2040FFu && row[54] == 0xFFFF2020u, "thumb at native midpoint");
    int check = milotic_find(ctx, "c", 0), radio = milotic_find(ctx, "r", 0);
    CHECK(milotic_get_node_rect(ctx, check, &r), "checkbox geometry");
    int ci = (r.y + r.h/2)*200 + r.x + 4;
    CHECK(milotic_get_node_rect(ctx, radio, &r), "radio geometry");
    int ri = (r.y + r.h/2)*200 + r.x + 4;
    CHECK(fb[ci] == 0xFF303030u && fb[ri] == 0xFF20D040u, "unchecked and checked indicators");
    CHECK(milotic_set_checked(ctx, check, 1) == MILOTIC_OK && milotic_set_disabled(ctx, radio, 1) == MILOTIC_OK,
          "native state changes");
    milotic_tick(ctx, 200, 180, 3000000ULL);
    CHECK(milotic_paint(ctx, fb, 200, 180, 200) && fb[ci] == 0xFF20D040u && fb[ri] == 0xFF2040FFu,
          "checked and disabled selectors update indicator skins");
    milotic_quad_instance_t parts_q[128];
    uint32_t count = 0, overflow = 0, patches = 0;
    CHECK(milotic_paint_quads(ctx, 200, 180, parts_q, 128, &count, &overflow) && !overflow, "control part quads");
    for (uint32_t i = 0; i < count; ++i) if (parts_q[i].kind == MILOTIC_QUAD_TEXTURED) ++patches;
    CHECK(patches == 7, "track, fill, wrapped thumb, checkbox and wrapped radio");

    const milotic_skin_name_t names[] = {{"base",4,1}, {"hot",3,2}, {"off",3,5}};
    const milotic_skin_name_t reordered[] = {{"base",4,2}, {"hot",3,1}, {"off",3,3}};
    const milotic_skin_name_t duplicate[] = {{"base",4,1}, {"base",4,2}};
    const milotic_skin_frame_t next[] = {skins[1], skins[0], skins[4]};
    CHECK(milotic_set_named_skins(ctx, skins, 6, names, 3, &diag) == MILOTIC_OK, "install skin map");
    const char *named = "window { padding: 8pt; gap: 6pt; }\n"
        "button { width: 100pt; height: 20pt; skin: base; &:hover { skin: hot; } &:disabled { skin: off; } }\n"
        "progress { width: 100pt; height: 12pt; skin: base; fill-skin: hot; }";
    CHECK(milotic_load_css(ctx, named, 0, &diag) == MILOTIC_OK, "named nested CSS");
    CHECK(milotic_load_uiml(ctx, "<window><button id=\"b\"/><progress id=\"p\" fraction=\"0.5\"/></window>", 0, &diag) == MILOTIC_OK,
          "named theme tree");
    milotic_tick(ctx, 200, 180, 4000000ULL);
    int button = milotic_find(ctx, "b", 0);
    CHECK(milotic_get_node_rect(ctx, button, &r), "named button rect");
    int bi = (r.y + r.h/2)*200 + r.x + 10;
    CHECK(milotic_paint(ctx, fb, 200, 180, 200) && fb[bi] == 0xFF303030u, "normal named skin");
    milotic_pointer_move(ctx, r.x + 10, r.y + r.h/2);
    milotic_tick(ctx, 200, 180, 5000000ULL);
    CHECK(milotic_paint(ctx, fb, 200, 180, 200) && fb[bi] == 0xFF20D040u, "hover named skin");
    CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, "p", 0), &r), "named progress rect");
    row = fb + (r.y + r.h/2)*200 + r.x;
    CHECK(row[10] == 0xFF20D040u && row[80] == 0xFF303030u, "named progress fill");
    uint32_t reference[200*180];
    memcpy(reference, fb, sizeof reference);
    CHECK(milotic_set_named_skins(ctx, next, 3, duplicate, 2, &diag) == MILOTIC_ERR_DUPLICATE_SKIN && diag.byte_off == 1,
          "duplicate at second map entry");
    CHECK(milotic_set_named_skins(ctx, next, 3, reordered, 2, &diag) == MILOTIC_ERR_UNKNOWN_SKIN && diag.line == 2 &&
          diag.byte_off == (uint32_t)(strstr(named, "off;") - named), "missing disabled frame points at CSS");
    CHECK(milotic_paint(ctx, fb, 200, 180, 200) && !memcmp(reference, fb, sizeof reference), "failed remap keeps old theme");
    CHECK(milotic_set_named_skins(ctx, next, 3, reordered, 3, &diag) == MILOTIC_OK, "remap without CSS changes");
    CHECK(milotic_paint(ctx, fb, 200, 180, 200) && !memcmp(reference, fb, sizeof reference), "reorder preserves pixels");
    CHECK(milotic_append_css(ctx, "button {\n skin: missing; }", 0, &diag) == MILOTIC_ERR_UNKNOWN_SKIN &&
          diag.line == 2 && diag.column == 8, "unknown name points at token");
    CHECK(milotic_set_disabled(ctx, button, 1) == MILOTIC_OK, "disable named button");
    milotic_tick(ctx, 200, 180, 6000000ULL);
    CHECK(milotic_paint(ctx, fb, 200, 180, 200) && fb[bi] == 0xFF2040FFu, "disabled frame after remap");
    free(fb);
    free(arena);
    report_suite("C13. Skinned <progress-bar> (#1) & SkinFrame Circle/Radius Clip + UV Wrap Scroll (#4)");
}

static void test_overlay_floating_windows_and_sweeps(void) {
    size_t asz = milotic_footprint(NULL);
    void *arena = calloc(1, asz);
    CHECK(arena != NULL, "c14 arena alloc");
    milotic_ctx_t *ctx = milotic_init(arena, asz, NULL);
    CHECK(ctx != NULL, "c14 init");

    const char *css_src =
        "window { background: #101018; }"
        "overlay { width: 100%; height: 100%; }"
        ".base { width: 100%; height: 100%; }"
        ".overhang { width: 20pt; height: 20pt; background: #FF2040; }"
        ".win-a { width: 80pt; height: 60pt; background: #2060FF; }"
        ".win-b { width: 80pt; height: 60pt; background: #20C040; }"
        ".slot { width: 32pt; height: 32pt; background: #FFFFFF; }";
    milotic_diagnostic_t diag;
    CHECK(milotic_load_css(ctx, css_src, strlen(css_src), &diag) == MILOTIC_OK, "c14 load_css");

    const char *uiml =
        "<window width=\"240\" height=\"180\">"
        "  <overlay>"
        "    <box class=\"base\"/>"
        "    <box id=\"ovh\" class=\"overhang\" x=\"-6\" y=\"-4\"/>"
        "    <box id=\"win-a\" class=\"win-a\" x=\"20\" y=\"20\" movable=\"true\" resizable=\"true\"/>"
        "    <box id=\"win-b\" class=\"win-b\" x=\"50\" y=\"40\" movable=\"true\"/>"
        "    <box id=\"slot-v\" class=\"slot\" x=\"160\" y=\"20\"/>"
        "    <box id=\"slot-r\" class=\"slot\" x=\"160\" y=\"80\"/>"
        "  </overlay>"
        "</window>";
    CHECK(milotic_load_uiml(ctx, uiml, strlen(uiml), &diag) == MILOTIC_OK, "c14 load_uiml");
    milotic_tick(ctx, 240, 180, 1000000ULL);

    /* 1. Verify negative overhang (#3) */
    milotic_rect_t r;
    int id_ovh = milotic_find(ctx, "ovh", 3);
    CHECK(id_ovh >= 0 && milotic_get_node_rect(ctx, id_ovh, &r) == 1, "c14 ovh rect");
    CHECK(r.x == -6 && r.y == -4 && r.w == 20 && r.h == 20, "c14 negative overhang (-6,-4) preserved");

    /* 2. Verify Z-order bring-to-front + drag move + bottom-right resize (#8) */
    int id_a = milotic_find(ctx, "win-a", 5);
    int id_b = milotic_find(ctx, "win-b", 5);
    CHECK(id_a >= 0 && id_b >= 0, "c14 win-a & win-b found");

    uint32_t *fb = (uint32_t *)calloc(240u * 180u, sizeof(uint32_t));
    CHECK(fb != NULL, "c14 fb alloc");
    CHECK(milotic_paint(ctx, fb, 240, 180, 240) >= 1, "c14 initial paint");
    /* Overlap pixel (60, 50) starts green (win-b is on top of win-a) */
    CHECK(fb[50 * 240 + 60] == 0xFF20C040u, "c14 win-b initially on top at (60,50)");

    /* Click win-a at non-overlapping (25, 25) and drag by (+10, +15) -> raises win-a AND moves to (30, 35) */
    milotic_pointer_button(ctx, 25, 25, MILOTIC_BTN_PRIMARY, 1);
    milotic_pointer_move(ctx, 35, 40);
    milotic_pointer_button(ctx, 35, 40, MILOTIC_BTN_PRIMARY, 0);
    milotic_tick(ctx, 240, 180, 2000000ULL);
    CHECK(milotic_get_node_rect(ctx, id_a, &r) == 1 && r.x == 30 && r.y == 35, "c14 drag moved win-a to (30,35)");
    CHECK(milotic_paint(ctx, fb, 240, 180, 240) >= 1, "c14 post-raise paint");
    CHECK(fb[50 * 240 + 60] == 0xFF2060FFu, "c14 click raised win-a above win-b at (60,50)");

    /* Drag win-a bottom-right resize corner (30+80-2=108, 35+60-2=93) by (+20, +10) -> size 100x70 */
    milotic_pointer_button(ctx, 108, 93, MILOTIC_BTN_PRIMARY, 1);
    milotic_pointer_move(ctx, 128, 103);
    milotic_pointer_button(ctx, 128, 103, MILOTIC_BTN_PRIMARY, 0);
    milotic_tick(ctx, 240, 180, 3000000ULL);
    CHECK(milotic_get_node_rect(ctx, id_a, &r) == 1 && r.w == 100 && r.h == 70, "c14 corner drag resized win-a to 100x70");

    /* Programmatic pos/size/raise API */
    CHECK(milotic_set_node_pos(ctx, id_b, 12, 14) == 1, "c14 set_node_pos");
    CHECK(milotic_set_node_size(ctx, id_b, 64, 48) == 1, "c14 set_node_size");
    CHECK(milotic_raise_node(ctx, id_b) == 1, "c14 raise_node win-b");
    milotic_tick(ctx, 240, 180, 4000000ULL);
    CHECK(milotic_get_node_rect(ctx, id_b, &r) == 1 && r.x == 12 && r.y == 14 && r.w == 64 && r.h == 48, "c14 programmatic pos/size applied");

    /* 3. Verify vertical & radial cooldown sweep overlays (#9) */
    int id_sv = milotic_find(ctx, "slot-v", 6);
    int id_sr = milotic_find(ctx, "slot-r", 6);
    CHECK(id_sv >= 0 && id_sr >= 0, "c14 sweep slots found");
    milotic_set_node_sweep(ctx, id_sv, 500, MILOTIC_SWEEP_VERTICAL, 0xFF000000u);
    milotic_set_node_badge(ctx, id_sv, "4s", 2);
    milotic_set_node_sweep(ctx, id_sr, 250, MILOTIC_SWEEP_RADIAL, 0xFF000000u); /* top-right quadrant [0..250) dark */
    milotic_tick(ctx, 240, 180, 5000000ULL);
    CHECK(milotic_paint(ctx, fb, 240, 180, 240) >= 1, "c14 sweep paint");

    CHECK(milotic_get_node_rect(ctx, id_sv, &r) == 1, "c14 slot-v rect");
    CHECK(fb[(r.y + 4)  * 240 + (r.x + 16)] == 0xFF000000u, "c14 vertical sweep darkens top half");
    CHECK(fb[(r.y + 26) * 240 + (r.x + 16)] == 0xFFFFFFFFu, "c14 vertical sweep leaves bottom half clear");

    CHECK(milotic_get_node_rect(ctx, id_sr, &r) == 1, "c14 slot-r rect");
    CHECK(fb[(r.y + 6)  * 240 + (r.x + 24)] == 0xFF000000u, "c14 radial sweep 25% darkens Q0 top-right");
    CHECK(fb[(r.y + 24) * 240 + (r.x + 8)]  == 0xFFFFFFFFu, "c14 radial sweep 25% leaves Q2 bottom-left clear");

    /* Clear sweep + badge */
    milotic_set_node_sweep(ctx, id_sv, 0, MILOTIC_SWEEP_VERTICAL, 0);
    milotic_set_node_badge(ctx, id_sv, NULL, 0);
    milotic_tick(ctx, 240, 180, 6000000ULL);
    CHECK(milotic_paint(ctx, fb, 240, 180, 240) >= 1, "c14 cleared sweep paint");
    CHECK(fb[(r.y - 60 + 4) * 240 + (r.x + 16)] == 0xFFFFFFFFu, "c14 cleared sweep restores white pixel");

    free(fb);
    free(arena);
    report_suite("C14. <overlay> Overhang (#3), Floating Sub-Windows Drag/Resize/Z-Order (#8) & Cooldown Sweeps (#9)");
}

static void test_ime_bidi_a11y_drop_dialogs_popups(void) {
    CHECK(sizeof(milotic_a11y_node_t) == 88, "c15 sizeof(milotic_a11y_node_t) == 88");

    size_t need = milotic_footprint(NULL);
    void *arena = calloc(1, need);
    milotic_ctx_t *ctx = milotic_init(arena, need, NULL);
    CHECK(ctx != NULL, "c15 init");

    milotic_diagnostic_t diag = {0};
    CHECK(milotic_load_default_css(ctx, &diag) == MILOTIC_OK, "c15 default css");

    const char *uiml =
        "<window id=\"root\" title=\"A11y\" dir=\"ltr\">"
        "  <box id=\"drop-zone\" on-drop=\"handle_drop\" aria-label=\"Drop Area\" aria-description=\"Drop files here\">"
        "    <text-field id=\"tf\" placeholder=\"Type here\" value=\"Hi\" aria-label=\"Name Field\" />"
        "    <label id=\"rtl-lbl\" dir=\"rtl\" role=\"status\">(123) \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D</label>"
        "    <label id=\"auto-lbl\" dir=\"auto\">\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85</label>"
        "    <switch id=\"sw\" aria-label=\"Dark Mode\" />"
        "    <slider id=\"sl\" min=\"0\" max=\"100\" step=\"10\" value=\"40\" aria-label=\"Volume\" />"
        "    <button id=\"btn\" aria-label=\"Apply Changes\">OK</button>"
        "  </box>"
        "</window>";
    const char *css =
        "#drop-zone { width: 300pt; height: 220pt; padding: 8pt; gap: 6pt; }"
        "#tf { width: 200pt; height: 28pt; }"
        "#rtl-lbl { text-direction: rtl; }"
        "#btn { width: 80pt; height: 28pt; }";

    CHECK(milotic_load_uiml(ctx, uiml, strlen(uiml), &diag) == MILOTIC_OK, "c15 load uiml");
    CHECK(milotic_append_css(ctx, css, strlen(css), &diag) == MILOTIC_OK, "c15 append css");
    milotic_tick(ctx, 320, 240, 1000000ULL);

    /* 1. Fallback font API rejects invalid calls gracefully */
    CHECK(milotic_load_fallback_fonts_glyf(ctx, NULL, 0) == MILOTIC_ERR_INVALID_ARG, "c15 fallback requires primary font");

    /* 2. IME preedit, candidate rect, cancel & commit */
    int32_t id_tf = milotic_find(ctx, "tf", 2);
    CHECK(id_tf >= 0, "c15 find tf");
    CHECK(milotic_focus(ctx, id_tf) == 1, "c15 focus tf");
    milotic_rect_t ime_r = {0};
    CHECK(milotic_get_ime_rect(ctx, &ime_r) == 1 && ime_r.h >= 12, "c15 get_ime_rect active on focused text-field");

    uint32_t ev_k = milotic_ime_preedit(ctx, "nihon", 5, 2, 5);
    CHECK(ev_k == MILOTIC_EVENT_IME_PREEDIT, "c15 ime_preedit returns EVENT_IME_PREEDIT");
    milotic_event_t ev = {0};
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.kind == MILOTIC_EVENT_IME_PREEDIT && ev.node_id == id_tf && ev.text_len == 5 && memcmp(ev.text_ptr, "nihon", 5) == 0, "c15 ime_preedit event payload");

    uint32_t *fb = (uint32_t *)calloc(320 * 240, 4);
    CHECK(milotic_paint(ctx, fb, 320, 240, 320) >= 1, "c15 paint with IME preedit & RTL labels");

    CHECK(milotic_ime_cancel(ctx) == MILOTIC_EVENT_IME_PREEDIT, "c15 ime_cancel clears preedit");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.text_len == 0, "c15 ime_cancel event empty");

    CHECK(milotic_ime_commit(ctx, "!", 1) == MILOTIC_EVENT_IME_COMMIT, "c15 ime_commit returns EVENT_IME_COMMIT");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.kind == MILOTIC_EVENT_IME_COMMIT && ev.node_id == id_tf, "c15 ime_commit event");
    uint32_t vlen = 0;
    const char *vptr = milotic_get_text_value(ctx, id_tf, &vlen);
    CHECK(vlen == 3 && memcmp(vptr, "Hi!", 3) == 0, "c15 ime_commit appended text to Hi!");

    /* 3. Accessibility tree queries, roles, ARIA labels/descriptions, RTL state & actions */
    int32_t aroot = milotic_a11y_get_root(ctx);
    CHECK(aroot == 0, "c15 a11y root is 0");
    milotic_a11y_node_t ai = {0};
    CHECK(milotic_a11y_get_node(ctx, aroot, &ai) == MILOTIC_OK && ai.role == MILOTIC_A11Y_ROLE_WINDOW && ai.child_count == 1, "c15 a11y root info");

    int32_t id_rtl = milotic_find(ctx, "rtl-lbl", 7);
    CHECK(milotic_a11y_get_node(ctx, id_rtl, &ai) == MILOTIC_OK && ai.role == MILOTIC_A11Y_ROLE_LABEL && (ai.states & MILOTIC_A11Y_STATE_RTL) != 0, "c15 a11y RTL state & role");

    int32_t id_dz = milotic_find(ctx, "drop-zone", 9);
    CHECK(milotic_a11y_get_node(ctx, id_dz, &ai) == MILOTIC_OK && ai.name_len == 9 && memcmp(ai.name_ptr, "Drop Area", 9) == 0 && ai.desc_len == 15 && memcmp(ai.desc_ptr, "Drop files here", 15) == 0, "c15 a11y aria-label & aria-description");
    int32_t kids[16] = {0};
    CHECK(milotic_a11y_get_children(ctx, id_dz, kids, 16) == 6, "c15 a11y_get_children returns 6");

    int32_t id_sw = milotic_find(ctx, "sw", 2);
    CHECK(milotic_a11y_perform_action(ctx, id_sw, MILOTIC_A11Y_ACTION_PRESS) == MILOTIC_EVENT_TOGGLE, "c15 a11y PRESS toggles switch");
    CHECK(milotic_get_checked(ctx, id_sw) == 1, "c15 switch checked via a11y");

    int32_t id_sl = milotic_find(ctx, "sl", 2);
    CHECK(milotic_a11y_perform_action(ctx, id_sl, MILOTIC_A11Y_ACTION_INCREMENT) == MILOTIC_EVENT_CHANGE && milotic_get_value(ctx, id_sl) == 50, "c15 a11y INCREMENT slider -> 50");
    CHECK(milotic_a11y_perform_action(ctx, id_sl, MILOTIC_A11Y_ACTION_DECREMENT) == MILOTIC_EVENT_CHANGE && milotic_get_value(ctx, id_sl) == 40, "c15 a11y DECREMENT slider -> 40");

    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_TOGGLE && ev.node_id == id_sw &&
          milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_CHANGE && ev.value == 50 &&
          milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_CHANGE && ev.value == 40,
          "c15 accessibility actions retain order and intermediate values");

    /* 4. Drag-and-drop file delivery */
    const char drop_paths[] = "/tmp/a.png\0/tmp/b.txt\0";
    CHECK(milotic_drop_files(ctx, 20, 20, drop_paths, sizeof(drop_paths) - 1) == MILOTIC_EVENT_DROP_FILES, "c15 drop_files returns EVENT_DROP_FILES");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.kind == MILOTIC_EVENT_DROP_FILES && ev.node_id == id_dz && ev.value == 2 && ev.handler_len == 11 && memcmp(ev.handler_ptr, "handle_drop", 11) == 0, "c15 drop_files targets drop-zone with count=2 & handler");

    /* 5. Native file dialog request & delivery */
    CHECK(milotic_request_file_dialog(ctx, MILOTIC_FILE_DIALOG_OPEN, "Open Image", 10, "*.png", 5) == MILOTIC_EVENT_FILE_DIALOG_REQ, "c15 request_file_dialog");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.kind == MILOTIC_EVENT_FILE_DIALOG_REQ && ev.value == MILOTIC_FILE_DIALOG_OPEN && ev.text_len == 10 && ev.handler_len == 5, "c15 file_dialog_req payload");
    CHECK(milotic_deliver_file_dialog(ctx, "/home/user/pic.png", 18, 1) == MILOTIC_EVENT_FILE_DIALOG_DONE, "c15 deliver_file_dialog");
    CHECK(milotic_poll_event(ctx, &ev) == 1 && ev.kind == MILOTIC_EVENT_FILE_DIALOG_DONE && ev.value == 1 && ev.text_len == 18 && memcmp(ev.text_ptr, "/home/user/pic.png", 18) == 0, "c15 file_dialog_done payload");

    /* 6. Active popup rect query */
    milotic_rect_t pop_r = {0};
    int32_t pop_nid = -99;
    CHECK(milotic_get_active_popup_rect(ctx, &pop_r, &pop_nid) == 0, "c15 no popup initially");
    milotic_menu_begin(ctx, 40, 40);
    milotic_menu_add_item(ctx, "Open", 4, "on_open", 7, 0);
    milotic_menu_finish(ctx);
    CHECK(milotic_get_active_popup_rect(ctx, &pop_r, &pop_nid) == 1 && pop_r.w > 0 && pop_r.h > 0, "c15 active menu popup rect reported");
    milotic_menu_dismiss(ctx);
    CHECK(milotic_get_active_popup_rect(ctx, &pop_r, &pop_nid) == 0, "c15 dismissed menu clears popup rect");

    free(fb);
    free(arena);
    report_suite("C15. IME Preedit/Commit, BiDi RTL, Accessibility Tree & Actions, File Drop, File Dialog & Popup Rect");
}

static void test_semantic_tag_shorthand_aliases(void) {
    size_t need = milotic_footprint(NULL);
    void *arena = calloc(1, need);
    CHECK(arena != NULL, "c16 arena alloc");
    milotic_ctx_t *ctx = milotic_init(arena, need, NULL);
    CHECK(ctx != NULL, "c16 init");
    milotic_diagnostic_t diag = {0};

    /* Alias element tags resolve to canonical native tags: canonical CSS selectors match alias-authored nodes. */
    const char *alias_uiml =
        "<window width=\"320\" height=\"240\">"
        "  <header id=\"h-alias\"/>"
        "  <split id=\"s-alias\"/>"
        "  <scroll id=\"sc-alias\"/>"
        "  <list id=\"l-alias\"></list>"
        "  <progress id=\"p-alias\" fraction=\"0.5\"/>"
        "</window>";
    const char *canon_css =
        "header-bar { width: 111pt; }\n"
        "split-pane { width: 122pt; }\n"
        "scroll-view { width: 133pt; }\n"
        "list-box { width: 144pt; }\n"
        "progress-bar { width: 155pt; }\n";
    CHECK(milotic_load_css(ctx, canon_css, strlen(canon_css), &diag) == MILOTIC_OK, "c16 load canonical css");
    CHECK(milotic_load_uiml(ctx, alias_uiml, strlen(alias_uiml), &diag) == MILOTIC_OK, "c16 load alias uiml");
    milotic_tick(ctx, 320, 240, 1000000ULL);

    milotic_rect_t r;
    int32_t id = milotic_find(ctx, "h-alias", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.w == 111, "c16 <header> matches header-bar selector");
    id = milotic_find(ctx, "s-alias", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.w == 122, "c16 <split> matches split-pane selector");
    id = milotic_find(ctx, "sc-alias", 8);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.w == 133, "c16 <scroll> matches scroll-view selector");
    id = milotic_find(ctx, "l-alias", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.w == 144, "c16 <list> matches list-box selector");
    id = milotic_find(ctx, "p-alias", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.w == 155, "c16 <progress> matches progress-bar selector");

    CHECK(milotic_load_uiml(ctx, "<list-box></list>", 0, &diag) == MILOTIC_ERR_MISMATCHED_TAG, "alias cannot close long tag");
    CHECK(milotic_load_uiml(ctx, "<window>\n  <list id=\"bad\"></list-box></window>", 0, &diag) == MILOTIC_ERR_MISMATCHED_TAG &&
          diag.line == 2 && diag.column == 20 && milotic_find(ctx, "bad", 0) < 0, "nested mismatch location and rollback");

    /* Alias CSS selectors (including nested) match canonical native tags. */
    const char *canon_uiml =
        "<window width=\"320\" height=\"400\">"
        "  <header-bar id=\"h-canon\"/>"
        "  <split-pane id=\"s-canon\"/>"
        "  <scroll-view id=\"sc-canon\"/>"
        "  <list-box id=\"l-canon\"/>"
        "  <progress-bar id=\"p-canon\" fraction=\"0.5\"/>"
        "</window>";
    const char *alias_css =
        "window { header { height: 51pt; } }\n"
        "split { height: 62pt; }\n"
        "scroll { height: 73pt; }\n"
        "list { height: 84pt; }\n"
        "progress { height: 95pt; }\n";
    CHECK(milotic_load_css(ctx, alias_css, strlen(alias_css), &diag) == MILOTIC_OK, "c16 load alias css");
    CHECK(milotic_load_uiml(ctx, canon_uiml, strlen(canon_uiml), &diag) == MILOTIC_OK, "c16 load canonical uiml");
    milotic_tick(ctx, 320, 400, 2000000ULL);

    id = milotic_find(ctx, "h-canon", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.h == 51, "c16 header-bar matches nested header selector");
    id = milotic_find(ctx, "s-canon", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.h == 62, "c16 split-pane matches split selector");
    id = milotic_find(ctx, "sc-canon", 8);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.h == 73, "c16 scroll-view matches scroll selector");
    id = milotic_find(ctx, "l-canon", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.h == 84, "c16 list-box matches list selector");
    id = milotic_find(ctx, "p-canon", 7);
    CHECK(id >= 0 && milotic_get_node_rect(ctx, id, &r) == 1 && r.h == 95, "c16 progress-bar matches progress selector");

    /* Near-miss names remain rejected in both UIML and CSS. */
    CHECK(milotic_load_uiml(ctx, "<window><headers/></window>", 0, &diag) == MILOTIC_ERR_UNKNOWN_TAG, "c16 reject <headers>");
    CHECK(milotic_load_uiml(ctx, "<window><scrol/></window>", 0, &diag) == MILOTIC_ERR_UNKNOWN_TAG, "c16 reject <scrol>");
    CHECK(milotic_append_css(ctx, "headers { width: 10pt; }", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL, "c16 reject headers selector");
    CHECK(milotic_append_css(ctx, "splits { width: 10pt; }", 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL, "c16 reject splits selector");

    free(arena);
    report_suite("C16. Semantic Tag Shorthand Aliases (header/scroll/split/list/progress) in UIML & CSS");
}

static void test_semantic_containers(void) {
    size_t need = milotic_footprint(NULL);
    void *arena = calloc(1, need);
    CHECK(arena != NULL, "container arena");
    milotic_ctx_t *ctx = milotic_init(arena, need, NULL);
    CHECK(ctx != NULL, "container init");
    milotic_diagnostic_t diag = {0};
    const char *doc = "<window><main><nav/><section><aside/><footer id=\"end\"/>"
                      "</section></main></window>";
    CHECK(milotic_load_uiml(ctx, doc, 0, &diag) == MILOTIC_OK, "semantic markup");
    CHECK(milotic_load_default_css(ctx, &diag) == MILOTIC_OK, "container defaults");
    CHECK(milotic_append_css(ctx, "main { > section { > footer { width: 123pt; } } }"
          "main > section > box { width: 222pt; }", 0, &diag) == MILOTIC_OK, "nested regions");
    milotic_tick(ctx, 640, 400, 1000000000ULL);
    milotic_rect_t r;
    CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, "end", 0), &r) && r.w == 123,
          "footer matches nested selector but not box");
    CHECK(milotic_load_uiml(ctx, "<main></section>", 0, &diag) == MILOTIC_ERR_MISMATCHED_TAG,
          "semantic containers require matching closing tags");
    CHECK(milotic_load_uiml(ctx, "<footers/>", 0, &diag) == MILOTIC_ERR_UNKNOWN_TAG,
          "reject near-miss container name");
    CHECK(milotic_add_node(ctx, -1, MILOTIC_TAG_FOOTER) >= 0, "native footer creation");
    free(arena);
    report_suite("C18. Semantic Layout Containers");
}

static void test_typed_inputs(void) {
    size_t need = milotic_footprint(NULL);
    void *arena = calloc(1, need);
    CHECK(arena != NULL, "input arena");
    milotic_ctx_t *ctx = milotic_init(arena, need, NULL);
    CHECK(ctx != NULL, "input init");
    milotic_diagnostic_t diag = {0};
    const char *doc = "<window><input id=\"a\"/><text-field id=\"b\"/>"
        "<input id=\"c\" value=\"42\" type=\"number\"/><input type=\"number\" id=\"d\" value=\"7\"/>"
        "<input checked=\"true\" type=\"checkbox\" id=\"e\">Check</input>"
        "<input type=\"radio\" id=\"f\">Choose</input><search-field id=\"g\"/>"
        "<input type=\"search\" id=\"h\"/><slider id=\"i\"/></window>";
    const char *css = "window { input { width: 101pt; &[type=\"search\"] { width: 102pt; } } }"
        "input[type = \"text\"] { width: 103pt; } input[type=\"checkbox\"]:checked { width: 104pt; }"
        "radio-button { width: 105pt; } spin-button { width: 106pt; }"
        "input { width: 107pt; } slider { width: 108pt; }";
    CHECK(milotic_load_uiml(ctx, doc, 0, &diag) == MILOTIC_OK, "typed input markup");
    CHECK(milotic_get_value(ctx, milotic_find(ctx, "c", 1)) == 42 &&
          milotic_get_value(ctx, milotic_find(ctx, "d", 1)) == 7, "numeric attribute order");
    CHECK(milotic_load_css(ctx, css, 0, &diag) == MILOTIC_OK, "input selectors");
    milotic_tick(ctx, 640, 600, 1000000000ULL);
    const int widths[] = {103, 103, 101, 101, 104, 101, 102, 102, 108};
    for (size_t i = 0; i < sizeof(widths) / sizeof(widths[0]); ++i) {
        char id = 'a' + i;
        milotic_rect_t r;
        CHECK(milotic_get_node_rect(ctx, milotic_find(ctx, &id, 1), &r) && r.w == widths[i],
              "input family, specificity and exact type");
    }
    CHECK(milotic_load_uiml(ctx, "<window>\n<input id=\"bad\" type=\"bogus\"/></window>", 0, &diag) == MILOTIC_ERR_SYNTAX &&
          diag.line == 2 && diag.column == 17 && milotic_find(ctx, "bad", 0) < 0, "type diagnostic and rollback");
    CHECK(milotic_load_uiml(ctx, "<input type=\"\"/>", 0, &diag) == MILOTIC_ERR_SYNTAX, "empty input type");
    const char *bad[] = {"input[type=\"other\"] {}", "input[type=text] {}", "button[type=\"text\"] {}",
                         "input[type^=\"s\"] {}", "input[type=\"text\"][type=\"text\"] {}", "input[type=\"text\""};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
        CHECK(milotic_append_css(ctx, bad[i], 0, &diag) == MILOTIC_ERR_CSS_FORB_SEL, "invalid input filter");
    free(arena);
    report_suite("C17. Typed Inputs and Exact Input Selectors");
}

static void MILOTIC_ABI increment(milotic_ctx_t *ctx, const milotic_event_t *event, void *data) {
    int *calls = data;
    CHECK(event->kind == MILOTIC_EVENT_CLICK && milotic_dispatch(ctx) < 0, "structured callback is non-reentrant");
    milotic_value_t value = {.kind = MILOTIC_INT, .number = ++*calls};
    CHECK(!milotic_state_set(ctx, "count", 0, &value), "callback writes document state");
}

static void test_notifications(void) {
    size_t bytes = milotic_footprint(NULL);
    void *arena = malloc(bytes);
    CHECK(arena != NULL, "notification arena");
    milotic_ctx_t *ctx = milotic_init(arena, bytes, NULL);
    const char *doc = "<window on-resize=\"resize\"><box id=\"list\"><button id=\"go\" on-mount=\"ready\" on-unmount=\"gone\" "
        "on-pointer-enter=\"enter\" on-pointer-move=\"move\" on-pointer-leave=\"leave\" on-pointer-down=\"down\" on-pointer-up=\"up\" "
        "on-focus=\"focus\" on-blur=\"blur\" on-key-down=\"key\" on-key-up=\"release\" on-click=\"click\">Go</button></box></window>";
    CHECK(ctx && !milotic_load_default_css(ctx, NULL) && !milotic_load_uiml(ctx, doc, 0, NULL), "notification tree");
    milotic_tick(ctx, 400, 260, 1000000000ULL);
    milotic_rect_t r;
    int go = milotic_find(ctx, "go", 0);
    CHECK(milotic_get_node_rect(ctx, go, &r), "go geometry");
    int x = r.x + r.w / 2, y = r.y + r.h / 2;
    milotic_pointer_move(ctx, x, y);
    milotic_pointer_button(ctx, x, y, MILOTIC_BTN_PRIMARY, 1);
    milotic_pointer_button(ctx, x, y, MILOTIC_BTN_PRIMARY, 0);
    milotic_pointer_leave(ctx);
    milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1);
    milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 0);
    milotic_focus(ctx, -1);
    const uint32_t kinds[] = {MILOTIC_EVENT_MOUNT, MILOTIC_EVENT_RESIZE, MILOTIC_EVENT_POINTER_ENTER,
        MILOTIC_EVENT_POINTER_MOVE, MILOTIC_EVENT_POINTER_DOWN, MILOTIC_EVENT_FOCUS, MILOTIC_EVENT_POINTER_UP,
        MILOTIC_EVENT_CLICK, MILOTIC_EVENT_POINTER_LEAVE, MILOTIC_EVENT_KEY_DOWN, MILOTIC_EVENT_CLICK,
        MILOTIC_EVENT_KEY_UP, MILOTIC_EVENT_BLUR};
    milotic_event_t ev;
    for (size_t i = 0; i < sizeof(kinds)/sizeof(*kinds); ++i) {
        CHECK(milotic_poll_event(ctx, &ev) && ev.kind == kinds[i] && ev.handler_len, "notification order");
        if (ev.kind == MILOTIC_EVENT_RESIZE) CHECK(ev.value == 400 && ev.aux == 260, "resize dimensions");
        if (ev.kind == MILOTIC_EVENT_POINTER_DOWN) CHECK(ev.value == x && (int)ev.aux == y, "pointer coordinates");
    }
    CHECK(!milotic_clear_children(ctx, 1) && milotic_add_named_node(ctx, 1, MILOTIC_TAG_LABEL, "new", 0) == go,
          "recycle before unmount dispatch");
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_UNMOUNT && ev.node_id == -1 &&
          ev.text_len == 2 && !memcmp(ev.text_ptr, "go", 2) && !milotic_poll_event(ctx, &ev), "unmount holds old ID only");
    CHECK(!milotic_load_uiml(ctx, "<window><box><button id=\"source\" on-drag-start=\"start\">From</button>"
          "<button id=\"dest\" on-drag-over=\"over\" on-drop=\"accept\">To</button>"
          "<list on-select=\"pick\"><label id=\"row\">Item</label></list></box></window>", 0, NULL), "drag tree");
    milotic_tick(ctx, 400, 260, 2000000000ULL);
    milotic_rect_t dest;
    CHECK(milotic_get_node_rect(ctx, 2, &r) && milotic_get_node_rect(ctx, 3, &dest), "drag geometry");
    x = dest.x + dest.w / 2;
    y = dest.y + dest.h / 2;
    milotic_pointer_button(ctx, r.x + r.w / 2, r.y + r.h / 2, MILOTIC_BTN_PRIMARY, 1);
    milotic_pointer_move(ctx, x, y);
    milotic_pointer_button(ctx, x, y, MILOTIC_BTN_PRIMARY, 0);
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_DRAG_START && ev.node_id == 2 &&
          milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_DRAG_OVER && ev.node_id == 3 &&
          milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_DROP && ev.node_id == 3 &&
          ev.text_len == 6 && !memcmp(ev.text_ptr, "source", 6) && !milotic_poll_event(ctx, &ev), "drop instead of activation");
    milotic_focus(ctx, 5);
    milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1);
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_SELECT && ev.node_id == 4 &&
          ev.value == 0 && ev.aux == 5, "selection identifies list, row index and row node");
    free(arena);
    report_suite("C23. Lifecycle, keyboard, pointer and focus notifications");
}

static void test_native_dispatch(void) {
    size_t bytes = milotic_footprint(NULL);
    void *arena = malloc(bytes);
    CHECK(arena != NULL, "native handler arena");
    milotic_ctx_t *ctx = milotic_init(arena, bytes, NULL);
    const char *doc = "<window><button id=\"plus\" on-click=\"increment\">+</button><label bind-text=\"count\"/></window>";
    CHECK(ctx && !milotic_load_uiml(ctx, doc, 0, NULL), "native handler document");
    milotic_event_t missing;
    CHECK(milotic_validate_handlers(ctx, &missing) == MILOTIC_ERR_NOT_FOUND && missing.node_id == 1 &&
          missing.handler_len == 9 && !memcmp(missing.handler_ptr, "increment", 9), "unresolved name and target");
    int calls = 0;
    CHECK(!milotic_register_handler(ctx, "increment", 0, increment, &calls) && !milotic_validate_handlers(ctx, &missing), "link handler");
    CHECK(milotic_register_handler(ctx, "increment", 0, increment, NULL) == MILOTIC_ERR_DUPLICATE_HANDLER, "ambiguous handler rejected");
    milotic_tick(ctx, 640, 400, 1000000000ULL);
    milotic_focus(ctx, 1);
    milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1);
    milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1);
    CHECK(milotic_dispatch(ctx) == 1 && milotic_dispatch(ctx) == 1 && !milotic_dispatch(ctx) && calls == 2, "FIFO native dispatch");
    uint32_t len;
    const char *text = milotic_get_text(ctx, 2, &len);
    CHECK(text && len == 1 && *text == '2', "counter bound label");
    CHECK(!milotic_register_handler(ctx, "increment", 0, NULL, NULL), "unlink callback");
    milotic_key(ctx, MILOTIC_HID_ENTER, 0, 0, 1);
    CHECK(!milotic_dispatch(ctx) && milotic_peek_event(ctx, &missing), "unclaimed event remains pending");
    CHECK(!milotic_register_handler(ctx, "increment", 0, increment, &calls) && milotic_dispatch(ctx) == 1, "replace callback");
    CHECK(!milotic_load_uiml(ctx, doc, 0, NULL) && milotic_validate_handlers(ctx, &missing) == MILOTIC_ERR_NOT_FOUND, "reload releases registry");
    free(arena);
    report_suite("C22. Native handler linkage and dispatch");
}

static void test_reactions(void) {
    size_t bytes = milotic_footprint(NULL);
    void *arena = malloc(bytes);
    CHECK(arena != NULL, "reaction arena");
    milotic_ctx_t *ctx = milotic_init(arena, bytes, NULL);
    CHECK(ctx && milotic_load_uiml(ctx, "<label bind-text=\"end\"/>", 0, NULL) == MILOTIC_OK, "reactive document");
    milotic_observer_spec_t last = {"end", 3, "src mid", 7, 2};
    milotic_observer_spec_t first = {"mid", 3, "src", 3, 1};
    milotic_observer_spec_t watch = {NULL, 0, "end src", 7, 3};
    milotic_observer_spec_t cycle = {"src", 3, "end", 3, 4};
    CHECK(!milotic_observe(ctx, &last) && !milotic_observe(ctx, &first) && !milotic_observe(ctx, &watch), "reverse registration");
    CHECK(milotic_observe(ctx, &watch) == MILOTIC_ERR_REACTION, "duplicate dispatch token rejected");
    CHECK(milotic_observe(ctx, &cycle) == MILOTIC_ERR_REACTION, "reject cycle without corrupting queued graph");
    milotic_value_t v = {.kind=MILOTIC_INT, .number=1};
    CHECK(!milotic_state_set(ctx, "src", 0, &v) && milotic_begin_reaction(ctx) == 1, "producer before dependent");
    CHECK(milotic_begin_reaction(ctx) < 0 && !milotic_state_set(ctx, "mid", 0, &v) && !milotic_end_reaction(ctx), "no nested dispatch");
    CHECK(milotic_begin_reaction(ctx) == 2 && !milotic_state_set(ctx, "end", 0, &v) && !milotic_end_reaction(ctx), "diamond coalesces");
    CHECK(milotic_begin_reaction(ctx) == 3 && !milotic_end_reaction(ctx) && !milotic_begin_reaction(ctx), "one effect after derivations");
    CHECK(!milotic_state_set(ctx, "src", 0, &v) && !milotic_begin_reaction(ctx), "unchanged inputs stay idle");
    CHECK(milotic_state_set(ctx, "mid", 0, &v) == MILOTIC_ERR_REACTION, "computed output is read-only");
    CHECK(!milotic_load_uiml(ctx, "<window/>", 0, NULL) && !milotic_observe(ctx, &watch), "new graph on reload");
    CHECK(!milotic_state_set(ctx, "src", 0, &v) && milotic_begin_reaction(ctx) == 3, "run watcher");
    v.number++;
    CHECK(!milotic_state_set(ctx, "src", 0, &v) && milotic_end_reaction(ctx) == MILOTIC_ERR_REACTION &&
          !milotic_begin_reaction(ctx), "feedback terminates with a diagnostic");
    free(arena);
    report_suite("C21. Native computed order, coalescing, feedback and reload");
}

static void test_signals(void) {
    milotic_limits_t limits = {.string_arena_cap = 2048};
    size_t bytes = milotic_footprint(&limits);
    void *arena = malloc(bytes);
    CHECK(arena != NULL, "state arena");
    milotic_ctx_t *ctx = milotic_init(arena, bytes, &limits);
    CHECK(ctx && milotic_load_css(ctx, "label { width: 70pt; } .active { width: 110pt; }", 0, NULL) == MILOTIC_OK, "state CSS");
    CHECK(milotic_load_uiml(ctx, "<window><input id=\"entry\" bind=\"name\"/><label id=\"echo\" bind-text=\"name\" class-active=\"busy\"/>"
          "<input id=\"flag\" bind=\"busy\" class-active=\"busy\" type=\"checkbox\"/><input id=\"mirror\" bind-checked=\"busy\" type=\"checkbox\"/>"
          "<slider id=\"amount\" min=\"0\" max=\"100\" bind=\"level\"/><progress id=\"bar\" bind-value=\"level\"/>"
          "<box id=\"list\"><label bind-text=\"name\"/></box></window>", 0, NULL) == MILOTIC_OK, "state document");
    int entry = milotic_find(ctx, "entry", 0), echo = milotic_find(ctx, "echo", 0);
    int flag = milotic_find(ctx, "flag", 0), mirror = milotic_find(ctx, "mirror", 0);
    milotic_value_t value = {.kind=MILOTIC_STRING, .text="hi", .len=2}, got;
    CHECK(milotic_state_set(ctx, "name", 0, &value) == MILOTIC_OK, "state text");
    uint32_t len;
    const char *text = milotic_get_text_value(ctx, entry, &len);
    CHECK(text && len == 2 && !memcmp(text, "hi", 2), "state to input");
    milotic_tick(ctx, 640, 400, 1000000000ULL);
    milotic_event_t ev;
    CHECK(!milotic_poll_event(ctx, &ev), "state does not synthesize input");
    milotic_focus(ctx, entry);
    CHECK(milotic_key(ctx, 0, '!', 0, 1) == MILOTIC_EVENT_INPUT &&
          milotic_state_get(ctx, "name", 0, &got) == MILOTIC_OK && got.kind == MILOTIC_STRING &&
          got.len == 3 && !memcmp(got.text, "hi!", 3), "user edit updates state before dispatch");
    text = milotic_get_text(ctx, echo, &len);
    CHECK(text && len == 3 && !memcmp(text, "hi!", 3), "two-way fanout");
    CHECK(milotic_key(ctx, MILOTIC_HID_X, 0, MILOTIC_MOD_CTRL, 1) == MILOTIC_EVENT_CLIPBOARD_COPY &&
          milotic_state_get(ctx, "name", 0, &got) == MILOTIC_OK && got.len == 0, "cut publishes remaining text");
    milotic_focus(ctx, flag);
    CHECK(milotic_key(ctx, MILOTIC_HID_SPACE, 0, 0, 1) == MILOTIC_EVENT_TOGGLE && milotic_get_checked(ctx, mirror),
          "typed checkbox publishes checked state");
    milotic_tick(ctx, 640, 400, 1100000000ULL);
    milotic_rect_t rect;
    CHECK(milotic_get_node_rect(ctx, echo, &rect) && rect.w == 110, "conditional class resolves CSS");
    CHECK(milotic_get_node_rect(ctx, flag, &rect) && rect.w == 110, "source also receives its conditional class");
    CHECK(milotic_state_set(ctx, "busy", 0, &value) == MILOTIC_ERR_INVALID_ARG && milotic_get_checked(ctx, mirror), "reject wrong signal type");
    milotic_focus(ctx, milotic_find(ctx, "amount", 0));
    CHECK(milotic_key(ctx, MILOTIC_HID_RIGHT, 0, 0, 1) == MILOTIC_EVENT_CHANGE &&
          milotic_get_value(ctx, milotic_find(ctx, "bar", 0)) == 1, "slider drives progress");
    int list = milotic_find(ctx, "list", 0);
    milotic_clear_children(ctx, list);
    int replacement = milotic_add_node(ctx, list, MILOTIC_TAG_LABEL);
    CHECK(replacement >= 0, "reuse removed node");
    for (int i = 0; i < 5000; i++) {
        value.text = i % 2 ? "hi" : "ok";
        CHECK(milotic_state_set(ctx, "name", 4, &value) == MILOTIC_OK, "reusable buffers");
    }
    milotic_get_text(ctx, replacement, &len);
    CHECK(len == 0, "removed subscription cannot target replacement");
    CHECK(milotic_load_uiml(ctx, "<label bind-text=\"name\"/>", 0, NULL) == MILOTIC_OK &&
          milotic_state_get(ctx, "name", 0, &got) == MILOTIC_OK && got.kind == MILOTIC_UNSET, "document owns state");
    char large[1200];
    memset(large, 'x', sizeof(large));
    value.text = large;
    value.len = sizeof(large);
    CHECK(milotic_state_set(ctx, "name", 0, &value) == MILOTIC_ERR_OUT_OF_STRINGS &&
          !milotic_state_get(ctx, "name", 0, &got) && got.kind == MILOTIC_UNSET, "fanout overflow leaves state untouched");
    value.len = 850;
    CHECK(!milotic_state_set(ctx, "name", 0, &value), "rejected write did not consume buffer space");
    value.kind = MILOTIC_FIXED;
    value.number = INT32_MIN;
    CHECK(!milotic_state_set(ctx, "name", 0, &value), "signed thousandths");
    text = milotic_get_text(ctx, 0, &len);
    CHECK(text && len == 12 && !memcmp(text, "-2147483.648", 12), "minimum fixed value");
    value.number = -50;
    CHECK(!milotic_state_set(ctx, "name", 0, &value), "fixed fraction");
    text = milotic_get_text(ctx, 0, &len);
    CHECK(text && len == 5 && !memcmp(text, "-0.05", 5), "fraction preserves leading zero, trims trailing zero");
    CHECK(!milotic_load_uiml(ctx, "<window><input type=\"radio\" bind=\"a\"/><input type=\"radio\" bind=\"b\"/></window>", 0, NULL), "radio bindings");
    milotic_tick(ctx, 640, 400, 2000000000ULL);
    for (int i = 1; i <= 2; i++) {
        milotic_focus(ctx, i);
        CHECK(milotic_key(ctx, MILOTIC_HID_SPACE, 0, 0, 1) == MILOTIC_EVENT_TOGGLE, "select bound radio");
    }
    CHECK(!milotic_state_get(ctx, "a", 0, &got) && got.kind == MILOTIC_BOOL && !got.number &&
          !milotic_state_get(ctx, "b", 0, &got) && got.number == 1, "radio selection publishes deselection to the old signal");
    CHECK(milotic_load_uiml(ctx, "<label bind=\"x\"/>", 0, NULL) == MILOTIC_ERR_SYNTAX &&
          milotic_load_uiml(ctx, "<label bind-text=\"x + y\"/>", 0, NULL) == MILOTIC_ERR_SYNTAX, "invalid bindings fail");
    free(arena);
    report_suite("C20. Document signals, two-way controls, classes and removal");
}

static void test_class_sets(void) {
    milotic_limits_t limits = {.string_arena_cap = 512, .max_rules = 12};
    size_t need = milotic_footprint(&limits);
    void *arena = calloc(1, need);
    CHECK(arena != NULL, "class arena");
    milotic_ctx_t *ctx = milotic_init(arena, need, &limits);
    CHECK(ctx != NULL, "class init");
    milotic_diagnostic_t diag = {0};
    /* These names collide under the engine's 32-bit FNV-1a hash. */
    const char *doc = "<window><box id=\"cxfhmpubp\" class=\"  a b c d e f g h i j k l m\t m  cxfhmpubp \"/>"
                      "<box id=\"jycsdsjre\" class=\"jycsdsjre\"/></window>";
    CHECK(milotic_load_uiml(ctx, doc, 0, &diag) == MILOTIC_OK, "indexed class list");
    int32_t a = milotic_find(ctx, "cxfhmpubp", 0), b = milotic_find(ctx, "jycsdsjre", 0);
    CHECK(a >= 0 && b >= 0 && a != b, "colliding IDs");
    char css[] = "box { height: 20pt; } .a.b.c.d.e.f.g.h.i { &.j.k.l.m.cxfhmpubp { height: 41pt; } }"
                 "#cxfhmpubp { width: 131pt; } #jycsdsjre { width: 132pt; } .jycsdsjre { height: 42pt; }";
    CHECK(milotic_load_css(ctx, css, 0, &diag) == MILOTIC_OK, "nested long compound");
    memset(css, 0, sizeof(css));
    char oversized[800];
    memset(oversized, 'q', sizeof(oversized));
    oversized[0] = '.';
    strcpy(oversized + sizeof(oversized) - 4, " {}");
    CHECK(milotic_append_css(ctx, oversized, 0, &diag) == MILOTIC_ERR_CSS_NAMES, "name arena exhaustion");
    CHECK(milotic_append_css(ctx, ".extra { height: 52pt; }", 0, &diag) == MILOTIC_OK, "name arena rollback");
    CHECK(milotic_add_class(ctx, a, oversized, sizeof(oversized)) == MILOTIC_ERR_OUT_OF_STRINGS, "failed growth preserves classes");
    CHECK(milotic_remove_class(ctx, a, "jycsdsjre", 0) == MILOTIC_OK, "colliding removal is a no-op");
    milotic_tick(ctx, 640, 400, 1000000000ULL);
    milotic_rect_t r;
    CHECK(milotic_get_node_rect(ctx, a, &r) && r.w == 131 && r.h == 41, "exact first ID and nested compound");
    CHECK(milotic_get_node_rect(ctx, b, &r) && r.w == 132 && r.h == 42, "exact second ID and class");
    CHECK(milotic_remove_class(ctx, a, "m", 0) == MILOTIC_OK, "remove duplicate once");
    milotic_tick(ctx, 640, 400, 1100000000ULL);
    CHECK(milotic_get_node_rect(ctx, a, &r) && r.h == 20, "duplicate tokens form one membership");
    for (int i = 0; i < 100; ++i) {
        CHECK(milotic_add_class(ctx, a, "extra", 0) == MILOTIC_OK &&
              milotic_remove_class(ctx, a, "extra", 0) == MILOTIC_OK, "reuse class capacity");
    }
    CHECK(milotic_add_class(ctx, a, "m", 0) == MILOTIC_OK, "restore membership");
    milotic_tick(ctx, 640, 400, 1200000000ULL);
    CHECK(milotic_get_node_rect(ctx, a, &r) && r.h == 41, "reindex after relocation and removal");
    CHECK(milotic_load_uiml(ctx, "<window/>", 0, &diag) == MILOTIC_OK, "empty dynamic fixture");
    memset(oversized, 'a', 510);
    milotic_node_spec_t spec = {.id_ptr = "new", .classes = oversized, .classes_len = 510};
    CHECK(milotic_add_styled_node(ctx, 0, MILOTIC_TAG_BOX, &spec) < 0 &&
          milotic_find(ctx, "new", 0) < 0, "class overflow does not claim ID");
    spec.classes = "a b c d e f g h i j k l m cxfhmpubp";
    spec.classes_len = 0;
    CHECK(milotic_add_styled_node(ctx, 0, MILOTIC_TAG_BOX, &spec) == 1,
          "reuse slot and ID after class overflow");
    milotic_tick(ctx, 640, 400, 1300000000ULL);
    CHECK(milotic_get_node_rect(ctx, 1, &r) && r.h == 41, "dynamic indexed compound");
    free(arena);
    report_suite("C19. Variable Class Sets and Exact Selector Names");
}

static uint32_t sweep_test_div255(uint32_t v) {
    uint32_t t = v + 128u;
    return (t + (t >> 8)) >> 8;
}

static uint32_t sweep_test_blend(uint32_t dst, uint32_t tint) {
    uint32_t sa = (tint >> 24) & 0xFFu;
    if (sa == 255u) return 0xFF000000u | (tint & 0x00FFFFFFu);
    uint32_t inv = 255u - sa;
    uint32_t sr = (tint >> 16) & 0xFFu;
    uint32_t sg = (tint >> 8) & 0xFFu;
    uint32_t sb = tint & 0xFFu;
    uint32_t da = (dst >> 24) & 0xFFu;
    uint32_t orr = sweep_test_div255(sr * sa + ((dst >> 16) & 0xFFu) * inv);
    uint32_t og = sweep_test_div255(sg * sa + ((dst >> 8) & 0xFFu) * inv);
    uint32_t ob = sweep_test_div255(sb * sa + (dst & 0xFFu) * inv);
    uint32_t oa = sa + sweep_test_div255(da * inv);
    if (oa > 255u) oa = 255u;
    return (oa << 24) | (orr << 16) | (og << 8) | ob;
}

static void sweep_test_tint_mask(const milotic_quad_instance_t *quads, uint32_t count, uint32_t tint,
                                 int w, int h, unsigned char *mask, uint32_t *out_n) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < count; i++) {
        const milotic_quad_instance_t *q = &quads[i];
        if (q->kind != MILOTIC_QUAD_SOLID || q->color_argb != tint) continue;
        n++;
        int x0 = q->dst_x;
        int y0 = q->dst_y;
        int x1 = x0 + q->dst_w;
        int y1 = y0 + q->dst_h;
        if (x0 < (int)q->clip_x0) x0 = (int)q->clip_x0;
        if (y0 < (int)q->clip_y0) y0 = (int)q->clip_y0;
        if (x1 > (int)q->clip_x1) x1 = (int)q->clip_x1;
        if (y1 > (int)q->clip_y1) y1 = (int)q->clip_y1;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > w) x1 = w;
        if (y1 > h) y1 = h;
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                mask[y * w + x] = 1;
            }
        }
    }
    if (out_n) *out_n = n;
}

/* #15: SWEEP_RADIAL must paint the same clockwise sector on CPU and GPU quad backends. */
static void test_radial_sweep_backend_parity(void) {
    size_t asz = milotic_footprint(NULL);
    void *arena = calloc(1, asz);
    CHECK(arena != NULL, "c20 arena alloc");
    milotic_ctx_t *ctx = milotic_init(arena, asz, NULL);
    CHECK(ctx != NULL, "c20 init");

    const char *css_src =
        "window { background: #101018; }"
        "overlay { width: 100%; height: 100%; }"
        ".base { width: 100%; height: 100%; background: #101018; }"
        ".ovbase { width: 100%; height: 100%; }"
        ".sq { width: 32pt; height: 32pt; background: #FFFFFF; }"
        ".clipbox { width: 60pt; height: 34pt; overflow: clip; background: #202020; }"
        ".rect { width: 30pt; height: 18pt; background: #FFFFFF; }";
    milotic_diagnostic_t diag;
    memset(&diag, 0, sizeof(diag));
    CHECK(milotic_load_css(ctx, css_src, strlen(css_src), &diag) == MILOTIC_OK, "c20 load_css");

    const char *uiml =
        "<window width=\"200\" height=\"140\">"
        "  <overlay>"
        "    <box class=\"base\"/>"
        "    <box id=\"sq\" class=\"sq\" x=\"20\" y=\"20\"/>"
        "    <box id=\"clipbox\" class=\"clipbox\" x=\"80\" y=\"20\">"
        "      <overlay>"
        "        <box class=\"ovbase\"/>"
        "        <box id=\"rect\" class=\"rect\" x=\"38\" y=\"17\"/>"
        "      </overlay>"
        "    </box>"
        "  </overlay>"
        "</window>";
    CHECK(milotic_load_uiml(ctx, uiml, strlen(uiml), &diag) == MILOTIC_OK, "c20 load_uiml");

    int id_sq = milotic_find(ctx, "sq", 2);
    int id_clip = milotic_find(ctx, "clipbox", 7);
    int id_rect = milotic_find(ctx, "rect", 4);
    CHECK(id_sq >= 0 && id_clip >= 0 && id_rect >= 0, "c20 nodes found");

    static const uint32_t TINT_SQ = 0xFF12AB34u;
    static const uint32_t TINT_SOFT = 0x8012AB34u;
    static const uint32_t TINT_RECT = 0xFFE0A020u;
    static const uint32_t TINT_VERT = 0xFF00CC44u;
    static const uint32_t pms[] = {0, 117, 250, 331, 500, 642, 750, 811, 1000};

    milotic_set_scale(ctx, MILOTIC_SCALE_1X, 0);
    milotic_tick(ctx, 200, 140, 1000000ULL);

    const int W = 200;
    const int H = 140;
    const int W2 = 300;
    const int H2 = 210;
    const int MAXPIX = W2 * H2;
    const int QCAP = 1024;
    uint32_t *fb_base = (uint32_t *)calloc((size_t)MAXPIX, sizeof(uint32_t));
    uint32_t *fb_cpu = (uint32_t *)calloc((size_t)MAXPIX, sizeof(uint32_t));
    unsigned char *cpu_mask = (unsigned char *)calloc((size_t)MAXPIX, 1);
    unsigned char *gpu_mask = (unsigned char *)calloc((size_t)MAXPIX, 1);
    milotic_quad_instance_t *quads = (milotic_quad_instance_t *)calloc((size_t)QCAP, sizeof(*quads));
    CHECK(fb_base && fb_cpu && cpu_mask && gpu_mask && quads, "c20 buffers alloc");

    /* Baseline 1x: clear any sweeps, paint full tree with opaque root. */
    milotic_set_node_sweep(ctx, id_sq, 0, MILOTIC_SWEEP_VERTICAL, 0);
    milotic_set_node_sweep(ctx, id_rect, 0, MILOTIC_SWEEP_VERTICAL, 0);
    milotic_tick(ctx, 200, 140, 1000000ULL);
    CHECK(milotic_paint_over(ctx, fb_base, W, H, W) >= 1, "c20 baseline paint");

    milotic_rect_t rsq;
    CHECK(milotic_get_node_rect(ctx, id_sq, &rsq) == 1, "c20 sq rect");
    CHECK(rsq.w == 32 && rsq.h == 32, "c20 sq is 32x32 at 1x");

    for (size_t idx = 0; idx < sizeof(pms) / sizeof(*pms); idx++) {
        uint32_t pm = pms[idx];
        if (pm == 0u) {
            milotic_set_node_sweep(ctx, id_sq, 0, MILOTIC_SWEEP_RADIAL, 0);
        } else {
            milotic_set_node_sweep(ctx, id_sq, pm, MILOTIC_SWEEP_RADIAL, TINT_SQ);
        }
        milotic_tick(ctx, 200, 140, 2000000ULL + (uint64_t)idx);
        memset(fb_cpu, 0, (size_t)W * (size_t)H * sizeof(uint32_t));
        memset(quads, 0, (size_t)QCAP * sizeof(*quads));
        CHECK(milotic_paint_over(ctx, fb_cpu, W, H, W) >= 1, "c20 cpu radial paint");

        uint32_t qcnt = 0, qovf = 0;
        CHECK(milotic_paint_quads(ctx, W, H, quads, QCAP, &qcnt, &qovf) == 1 && qovf == 0,
              "c20 gpu radial paint");
        memset(cpu_mask, 0, (size_t)W * (size_t)H);
        memset(gpu_mask, 0, (size_t)W * (size_t)H);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                if (fb_cpu[y * W + x] != fb_base[y * W + x]) cpu_mask[y * W + x] = 1;
            }
        }
        uint32_t n_sw = 0;
        sweep_test_tint_mask(quads, qcnt, TINT_SQ, W, H, gpu_mask, &n_sw);
        /* Independent reference: the former software per-pixel predicate. */
        for (int y = 0; y < rsq.h; ++y) {
            for (int x = 0; x < rsq.w; ++x) {
                int dx = 2*x + 1 - rsq.w, dy = 2*y + 1 - rsq.h;
                int q = dx >= 0 ? (dy < 0 ? 0 : 1) : (dy >= 0 ? 2 : 3);
                int sum = abs(dx) + abs(dy);
                unsigned angle = sum ? 250*q + 250*abs(q & 1 ? dy : dx)/sum : 0;
                CHECK(gpu_mask[(rsq.y+y)*W+rsq.x+x] == (angle < pm), "radial sector matches reference");
            }
        }
        uint32_t covered = 0;
        for (int i = 0; i < W * H; i++) {
            CHECK(cpu_mask[i] == gpu_mask[i], "c20 cpu/gpu radial coverage parity at 1x");
            if (cpu_mask[i]) covered++;
        }
        if (pm == 0u) {
            CHECK(n_sw == 0 && covered == 0, "c20 radial 0 permille paints nothing");
            continue;
        }
        CHECK(n_sw > 0 && covered > 0, "c20 radial paints sector");
        /* Coalesced solid spans: far fewer quads than covered pixels, bounded by scanlines. */
        CHECK(n_sw <= (uint32_t)rsq.h * 2u && n_sw * 4u <= covered, "c20 radial emits coalesced solid spans");
        if (pm == 1000u) {
            CHECK(covered == (uint32_t)(rsq.w * rsq.h), "c20 radial 1000 permille covers full control");
        }
        if (pm == 250u) {
            CHECK(fb_cpu[(rsq.y + 4) * W + (rsq.x + rsq.w - 4)] == TINT_SQ,
                  "c20 radial 250 covers Q0 top-right");
            CHECK(fb_cpu[(rsq.y + 4) * W + (rsq.x + 4)] == fb_base[(rsq.y + 4) * W + (rsq.x + 4)],
                  "c20 radial 250 leaves Q3 top-left clear");
            CHECK(fb_cpu[(rsq.y + rsq.h - 4) * W + (rsq.x + rsq.w - 4)] ==
                      fb_base[(rsq.y + rsq.h - 4) * W + (rsq.x + rsq.w - 4)],
                  "c20 radial 250 leaves Q1 bottom-right clear");
            CHECK(fb_cpu[(rsq.y + rsq.h - 4) * W + (rsq.x + 4)] ==
                      fb_base[(rsq.y + rsq.h - 4) * W + (rsq.x + 4)],
                  "c20 radial 250 leaves Q2 bottom-left clear");
        }
        if (pm == 500u) {
            CHECK(fb_cpu[(rsq.y + 4) * W + (rsq.x + rsq.w - 4)] == TINT_SQ &&
                  fb_cpu[(rsq.y + rsq.h - 4) * W + (rsq.x + rsq.w - 4)] == TINT_SQ,
                  "c20 radial 500 covers right half");
            CHECK(fb_cpu[(rsq.y + 4) * W + (rsq.x + 4)] == fb_base[(rsq.y + 4) * W + (rsq.x + 4)] &&
                  fb_cpu[(rsq.y + rsq.h - 4) * W + (rsq.x + 4)] ==
                      fb_base[(rsq.y + rsq.h - 4) * W + (rsq.x + 4)],
                  "c20 radial 500 leaves left half clear");
        }
        if (pm == 750u) {
            CHECK(fb_cpu[(rsq.y + rsq.h - 4) * W + (rsq.x + 4)] == TINT_SQ,
                  "c20 radial 750 covers Q2 bottom-left");
            CHECK(fb_cpu[(rsq.y + 4) * W + (rsq.x + 4)] == fb_base[(rsq.y + 4) * W + (rsq.x + 4)],
                  "c20 radial 750 leaves Q3 top-left clear");
        }
        if (pm == 1000u) {
            CHECK(fb_cpu[(rsq.y + 2) * W + (rsq.x + 2)] == TINT_SQ &&
                  fb_cpu[(rsq.y + rsq.h - 2) * W + (rsq.x + rsq.w - 2)] == TINT_SQ,
                  "c20 radial 1000 fills full control");
        }
    }

    /* Translucent tint: alpha and straight src-over result preserved on both backends. */
    milotic_set_node_sweep(ctx, id_sq, 500, MILOTIC_SWEEP_RADIAL, TINT_SOFT);
    milotic_tick(ctx, 200, 140, 2500000ULL);
    memset(fb_cpu, 0, (size_t)W * (size_t)H * sizeof(uint32_t));
    memset(quads, 0, (size_t)QCAP * sizeof(*quads));
    CHECK(milotic_paint_over(ctx, fb_cpu, W, H, W) >= 1, "c20 soft cpu paint");
    {
        uint32_t qcnt = 0, qovf = 0;
        CHECK(milotic_paint_quads(ctx, W, H, quads, QCAP, &qcnt, &qovf) == 1 && qovf == 0,
              "c20 soft gpu paint");
        memset(cpu_mask, 0, (size_t)W * (size_t)H);
        memset(gpu_mask, 0, (size_t)W * (size_t)H);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                if (fb_cpu[y * W + x] != fb_base[y * W + x]) cpu_mask[y * W + x] = 1;
            }
        }
        uint32_t n_sw = 0;
        sweep_test_tint_mask(quads, qcnt, TINT_SOFT, W, H, gpu_mask, &n_sw);
        uint32_t covered = 0;
        for (int i = 0; i < W * H; i++) {
            CHECK(cpu_mask[i] == gpu_mask[i], "c20 translucent cpu/gpu coverage parity");
            if (cpu_mask[i]) covered++;
        }
        CHECK(n_sw > 0 && covered > 0, "c20 translucent radial emitted");
        int px = (rsq.y + 4) * W + (rsq.x + rsq.w - 4);
        CHECK(fb_cpu[px] == sweep_test_blend(fb_base[px], TINT_SOFT),
              "c20 translucent radial preserves opacity blend");
    }

    /* Fractional scale (1.5x), clipped non-square control parity at all permille steps. */
    milotic_set_node_sweep(ctx, id_sq, 0, MILOTIC_SWEEP_VERTICAL, 0);
    milotic_set_node_sweep(ctx, id_rect, 0, MILOTIC_SWEEP_VERTICAL, 0);
    milotic_set_scale(ctx, 98304u, 0);
    milotic_tick(ctx, 200, 140, 3000000ULL);
    memset(fb_base, 0, (size_t)W2 * (size_t)H2 * sizeof(uint32_t));
    CHECK(milotic_paint_over(ctx, fb_base, W2, H2, W2) >= 1, "c20 1.5x baseline paint");
    milotic_rect_t rrect, rclip;
    CHECK(milotic_get_node_rect(ctx, id_rect, &rrect) == 1 &&
          milotic_get_node_rect(ctx, id_clip, &rclip) == 1,
          "c20 1.5x rects");
    CHECK(rrect.w == 45 && rrect.h == 27 && rrect.w != rrect.h,
          "c20 fractional scale non-square control");
    CHECK(rrect.x + rrect.w > rclip.x + rclip.w, "c20 1.5x rect is clipped by ancestor");

    uint32_t prev_covered = 0;
    for (size_t idx = 0; idx < sizeof(pms) / sizeof(*pms); idx++) {
        uint32_t pm = pms[idx];
        if (pm == 0u) {
            milotic_set_node_sweep(ctx, id_rect, 0, MILOTIC_SWEEP_RADIAL, 0);
        } else {
            milotic_set_node_sweep(ctx, id_rect, pm, MILOTIC_SWEEP_RADIAL, TINT_RECT);
        }
        milotic_tick(ctx, 200, 140, 3100000ULL + (uint64_t)idx);
        memset(fb_cpu, 0, (size_t)W2 * (size_t)H2 * sizeof(uint32_t));
        memset(quads, 0, (size_t)QCAP * sizeof(*quads));
        CHECK(milotic_paint_over(ctx, fb_cpu, W2, H2, W2) >= 1, "c20 1.5x cpu radial paint");
        uint32_t qcnt = 0, qovf = 0;
        CHECK(milotic_paint_quads(ctx, W2, H2, quads, QCAP, &qcnt, &qovf) == 1 && qovf == 0,
              "c20 1.5x gpu radial paint");
        memset(cpu_mask, 0, (size_t)W2 * (size_t)H2);
        memset(gpu_mask, 0, (size_t)W2 * (size_t)H2);
        for (int y = 0; y < H2; y++) {
            for (int x = 0; x < W2; x++) {
                if (fb_cpu[y * W2 + x] != fb_base[y * W2 + x]) cpu_mask[y * W2 + x] = 1;
            }
        }
        uint32_t n_sw = 0;
        sweep_test_tint_mask(quads, qcnt, TINT_RECT, W2, H2, gpu_mask, &n_sw);
        uint32_t covered = 0;
        for (int y = 0; y < H2; y++) {
            for (int x = 0; x < W2; x++) {
                int i = y * W2 + x;
                CHECK(cpu_mask[i] == gpu_mask[i], "c20 clipped fractional cpu/gpu parity");
                if (gpu_mask[i]) {
                    CHECK(x >= rclip.x && x < rclip.x + rclip.w && y >= rclip.y && y < rclip.y + rclip.h,
                          "c20 clipped radial never escapes clip rect");
                    covered++;
                }
            }
        }
        if (pm == 0u) {
            CHECK(n_sw == 0 && covered == 0, "c20 clipped radial 0 empty");
        } else {
            CHECK(n_sw > 0 && covered > 0, "c20 clipped radial emitted");
            CHECK(covered >= prev_covered, "c20 clipped radial coverage grows monotonically");
            prev_covered = covered;
        }
        if (pm == 1000u) {
            int vx0 = rrect.x > rclip.x ? rrect.x : rclip.x;
            int vy0 = rrect.y > rclip.y ? rrect.y : rclip.y;
            int vx1 = (rrect.x + rrect.w) < (rclip.x + rclip.w) ? (rrect.x + rrect.w) : (rclip.x + rclip.w);
            int vy1 = (rrect.y + rrect.h) < (rclip.y + rclip.h) ? (rrect.y + rrect.h) : (rclip.y + rclip.h);
            uint32_t visible_area = (vx1 > vx0 && vy1 > vy0) ? (uint32_t)((vx1 - vx0) * (vy1 - vy0)) : 0u;
            CHECK(visible_area > 0, "c20 clipped control has visible area");
            CHECK(covered == visible_area, "c20 clipped radial 1000 covers only visible rect");
            CHECK(covered < (uint32_t)(rrect.w * rrect.h), "c20 clipped radial 1000 respects clip");
        }
    }

    /* Existing vertical mode retained on both backends. */
    milotic_set_scale(ctx, MILOTIC_SCALE_1X, 0);
    milotic_set_node_sweep(ctx, id_rect, 0, MILOTIC_SWEEP_RADIAL, 0);
    milotic_set_node_sweep(ctx, id_sq, 0, MILOTIC_SWEEP_RADIAL, 0);
    milotic_tick(ctx, 200, 140, 4000000ULL);
    CHECK(milotic_paint_over(ctx, fb_base, W, H, W) >= 1, "c20 vertical baseline paint");
    milotic_set_node_sweep(ctx, id_sq, 500, MILOTIC_SWEEP_VERTICAL, TINT_VERT);
    milotic_tick(ctx, 200, 140, 4100000ULL);
    memset(fb_cpu, 0, (size_t)W * (size_t)H * sizeof(uint32_t));
    memset(quads, 0, (size_t)QCAP * sizeof(*quads));
    CHECK(milotic_paint_over(ctx, fb_cpu, W, H, W) >= 1, "c20 vertical cpu paint");
    {
        uint32_t qcnt = 0, qovf = 0;
        CHECK(milotic_paint_quads(ctx, W, H, quads, QCAP, &qcnt, &qovf) == 1 && qovf == 0,
              "c20 vertical gpu paint");
        memset(gpu_mask, 0, (size_t)W * (size_t)H);
        uint32_t n_sw = 0;
        sweep_test_tint_mask(quads, qcnt, TINT_VERT, W, H, gpu_mask, &n_sw);
        uint32_t covered = 0;
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                if (gpu_mask[y * W + x]) covered++;
            }
        }
        uint32_t half = (uint32_t)(rsq.h * 500 / 1000);
        CHECK(n_sw > 0 && covered == half * (uint32_t)rsq.w, "c20 vertical gpu quad coverage retained");
        CHECK(fb_cpu[(rsq.y + 4) * W + (rsq.x + 16)] == TINT_VERT,
              "c20 vertical cpu darkens top half");
        CHECK(fb_cpu[(rsq.y + 26) * W + (rsq.x + 16)] == 0xFFFFFFFFu,
              "c20 vertical cpu leaves bottom half clear");
    }

    free(quads);
    free(gpu_mask);
    free(cpu_mask);
    free(fb_cpu);
    free(fb_base);
    free(arena);
    report_suite("C24. SWEEP_RADIAL CPU/GPU Parity (Coalesced Spans, Opacity, Clip, Fractional Scale & Vertical Mode)");
}

static void test_pointer_disposition(void) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL);
    const char *css = "window { padding: 0; } overlay { width: 200pt; height: 100pt; overflow: clip; }"
        "button { width: 80pt; height: 28pt; } #art { width: 200pt; height: 100pt; pointer-events: none; }"
        "#shield { width: 35pt; height: 100pt; pointer-events: block; }"
        "scroll { width: 70pt; height: 70pt; } #tall { height: 300pt; shrink: 0; }";
    const char *doc = "<window><overlay><box/><button x=\"12\" y=\"15\" on-click=\"once\"/>"
        "<scroll id=\"sc\" x=\"90\" y=\"12\"><box id=\"tall\"/></scroll>"
        "<box id=\"shield\" x=\"150\" y=\"20\"/><box id=\"art\" x=\"0\" y=\"0\"><button/></box></overlay></window>";
    CHECK(ctx && milotic_load_css(ctx, css, 0, NULL) == MILOTIC_OK && milotic_load_uiml(ctx, doc, 0, NULL) == MILOTIC_OK,
          "pointer fixture");
    milotic_set_reduce_motion(ctx, 1);
    milotic_tick(ctx, 240, 150, 1000000);
    milotic_pointer_move(ctx, 23, 23);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_HANDLED, "hover through subtree");
    milotic_pointer_button(ctx, 23, 23, 1, 1);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_HANDLED && milotic_has_pointer_capture(ctx), "press captured");
    milotic_pointer_button(ctx, 23, 23, 1, 0);
    milotic_event_t ev;
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_HANDLED && !milotic_has_pointer_capture(ctx) &&
          milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_CLICK && ev.handler_len == 4 &&
          !memcmp(ev.handler_ptr, "once", 4) && !milotic_poll_event(ctx, &ev), "exactly one activation");
    milotic_pointer_button(ctx, 23, 23, 1, 1);
    milotic_pointer_button(ctx, 245, 155, 1, 0);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_HANDLED && !milotic_has_pointer_capture(ctx) &&
          !milotic_poll_event(ctx, &ev), "outside release consumed without click");
    CHECK(milotic_scroll(ctx, 106, 34, 0, 120) && milotic_get_scroll_y(ctx, milotic_find(ctx, "sc", 0)) > 0 &&
          milotic_pointer_disposition(ctx) == MILOTIC_POINTER_HANDLED, "wheel through decoration");
    milotic_scroll(ctx, 155, 35, 0, 120);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_BLOCKED, "shield covers scrollbar");
    milotic_pointer_button(ctx, 155, 35, 1, 1);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_BLOCKED && !milotic_has_pointer_capture(ctx), "blocked press");
    milotic_pointer_button(ctx, 155, 35, 1, 0);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_BLOCKED, "blocked release");
    milotic_pointer_move(ctx, 165, 110);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_IGNORED, "clipped shield does not block");
    milotic_pointer_button(ctx, 40, 80, 1, 1);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_IGNORED, "host receives unclaimed press");
    milotic_dialog_open(ctx, "Modal", "Test", "OK", "Cancel", 0);
    milotic_scroll(ctx, 23, 23, 0, 120);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_BLOCKED, "modal blocks wheel");
    milotic_pointer_button(ctx, 1, 1, 1, 1);
    CHECK(milotic_pointer_disposition(ctx) == MILOTIC_POINTER_BLOCKED, "modal dismissal does not fall through");
    free(arena);
    report_suite("C28. Embedded pointer disposition, capture and stacking");
}

static void test_anchors(const unsigned char *fonts, size_t flen) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL);
    CHECK(ctx, "anchor context");
    if (fonts) CHECK(milotic_load_fonts_glyf(ctx, fonts, flen) == MILOTIC_OK, "anchor fonts");
    const char *css = "window { padding: 0; } overlay { width: 200pt; height: 150pt; overflow: clip; }"
        "label { width: 60pt; text-overflow: wrap; pointer-events: none; }";
    const char *doc = "<window><overlay><button id=\"back\" on-click=\"hit_center\"/>"
        "<label id=\"tip\" x=\"7\" y=\"9\">A</label></overlay></window>";
    CHECK(milotic_load_css(ctx, css, 0, NULL) == MILOTIC_OK && milotic_load_uiml(ctx, doc, 0, NULL) == MILOTIC_OK, "anchor fixture");
    int tip = milotic_find(ctx, "tip", 0), back = milotic_find(ctx, "back", 0);
    milotic_overlay_anchor_t a = {{100,120,0,0}, 5, MILOTIC_PLACE_TOP, MILOTIC_ANCHOR_FLIP | MILOTIC_ANCHOR_CLAMP, 2};
    CHECK(milotic_set_node_anchor(ctx, back, &a) == MILOTIC_ERR_INVALID_ARG, "base is not an annotation");
    CHECK(milotic_try_set_node_badge(ctx, tip, "x", 1), "share arena with badge");
    CHECK(milotic_set_node_anchor(ctx, tip, &a) == MILOTIC_OK, "attach point");
    CHECK(milotic_try_set_node_badge(ctx, tip, NULL, 0), "compact anchor over freed badge");
    milotic_tick(ctx, 200, 150, 1);
    milotic_rect_t r;
    CHECK(milotic_get_node_rect(ctx, tip, &r) && r.x == 70 && r.y + r.h == 115, "above measured point");
    int h = r.h;
    CHECK(milotic_set_text(ctx, tip, "a long label that wraps", 0) == MILOTIC_OK, "change annotation");
    milotic_tick(ctx, 200, 150, 2);
    CHECK(milotic_get_node_rect(ctx, tip, &r) && r.y + r.h == 115 && (!fonts || r.h > h), "same-frame rewrap");
    a.rect = (milotic_rect_t){0,1,10,4};
    CHECK(milotic_set_node_anchor(ctx, tip, &a) == MILOTIC_OK && milotic_get_node_rect(ctx, tip, &r) &&
          r.x == 15 && r.y == 2, "rect chooses right-start to minimize overflow");
    a.rect = (milotic_rect_t){0,1,0,0};
    CHECK(milotic_set_node_anchor(ctx, tip, &a) == MILOTIC_OK && milotic_get_node_rect(ctx, tip, &r) &&
          r.x == 2 && r.y == 6, "point flips and clamps at top left");
    a.rect = (milotic_rect_t){199,149,0,0};
    CHECK(milotic_set_node_anchor(ctx, tip, &a) == MILOTIC_OK && milotic_get_node_rect(ctx, tip, &r) &&
          r.x + r.w == 198 && r.y + r.h == 144, "bottom right");
    CHECK(click_hits_center(ctx, 165, 140), "annotation does not intercept clicks");
    milotic_set_scale(ctx, MILOTIC_SCALE_2X, 0);
    milotic_tick(ctx, 200, 150, 3);
    CHECK(milotic_get_node_rect(ctx, tip, &r) && r.x+r.w == 396 && r.y+r.h == 288, "logical anchor after scale");
    CHECK(milotic_try_set_node_sweep(ctx, tip, 250, MILOTIC_SWEEP_RADIAL, 0), "add sweep alongside anchor");
    CHECK(milotic_set_node_anchor(ctx, tip, NULL) == MILOTIC_OK, "detach anchor");
    CHECK(milotic_try_set_node_sweep(ctx, tip, 0, 0, 0), "compacted sweep remains reachable");
    milotic_tick(ctx, 200, 150, 4);
    CHECK(milotic_get_node_rect(ctx, tip, &r) && r.x == 14 && r.y == 18, "restore original absolute offsets");
    free(arena);
    report_suite("C29. Measured viewport anchors");
}

static void test_retained_layer(void) {
    enum { W = 160, H = 96, S = W + 1 };
    const char *css = "window { background: none; padding: 0; } overlay { width: 160pt; height: 96pt; overflow: clip; }"
        "#low { width: 48pt; height: 32pt; background: #cc443380; }"
        "#top { width: 40pt; height: 36pt; background: #2266dd80; }";
    const char *doc = "<window><overlay><box/><box id=\"low\" x=\"15\" y=\"20\"/><box id=\"top\" x=\"35\" y=\"26\"/></overlay></window>";
    uint32_t layer[S*H], direct[W*H], scene[W*H];
    memset(layer, 0x55, sizeof layer);
    size_t size = milotic_footprint(NULL);
    void *arenas[] = {malloc(size), malloc(size)};
    milotic_ctx_t *ui[2];
    for (int i = 0; i < 2; ++i) {
        ui[i] = milotic_init(arenas[i], size, NULL);
        CHECK(ui[i] && !milotic_load_css(ui[i], css, 0, NULL) && !milotic_load_uiml(ui[i], doc, 0, NULL), "layer scene");
    }
    milotic_rect_t region;
    for (int frame = 0; frame < 8; ++frame) {
        for (int i = 0; i < 2; ++i) {
            int id = milotic_find(ui[i], "top", 0);
            if (frame == 2) CHECK(milotic_set_node_pos(ui[i], id, -9, 10), "clip moved layer");
            if (frame == 4) CHECK(!milotic_add_class(ui[i], id, "hidden", 0), "hide layer");
            if (frame == 6) CHECK(!milotic_remove_class(ui[i], id, "hidden", 0) && milotic_set_node_size(ui[i], id, 85, 24), "resize layer");
            milotic_tick(ui[i], W, H, 1000 + frame);
        }
        int work = milotic_paint_layer(ui[0], layer, W, H, S, &region);
        if (frame & 1) CHECK(!work && !region.w && !region.h, "background-only frame performs no raster work");
        else CHECK(work > 0 && region.w && region.h, "mutation generates upload damage");
        if (frame == 2) CHECK(region.x == 0 && region.w < W && region.h < H, "clipped partial upload");
        if (!frame) CHECK(layer[0] == 0 && layer[23*S+18] == 0x80cc4433u, "transparent clear and straight alpha");
        for (int y = 0; y < H; ++y) CHECK(layer[y*S+W] == 0x55555555, "preserve stride padding");
        for (int j = 0; j < W*H; ++j) scene[j] = direct[j] = frame & 1 ? 0xffffffffu : 0xff000000u;
        CHECK(milotic_composite_layer(ui[0], scene, W, H, W) && milotic_paint_over(ui[1], direct, W, H, W), "composite scene");
        for (int j = 0; j < W*H; ++j) for (int shift = 0; shift < 32; shift += 8) {
            int a = (scene[j] >> shift) & 255, b = (direct[j] >> shift) & 255;
            CHECK(abs(a-b) <= 2, "retained and direct within 8-bit compositing rounding");
        }
    }
    CHECK(milotic_paint_layer(ui[0], layer, W-1, H, S, &region) == 1 && region.w == W-1, "resize invalidates layer");
    CHECK(!milotic_append_css(ui[0], "#low { backdrop-blur: 2pt; }", 0, NULL), "add backdrop");
    milotic_tick(ui[0], W, H, 5000);
    CHECK(milotic_paint_layer(ui[0], layer, W, H, S, &region) == -2, "backdrop requires direct paint");
    free(arenas[0]); free(arenas[1]);
    report_suite("C30. Retained transparent UI over alternating scenes");
}

static void test_range_pair(void) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL);
    const char *css = "window { padding: 0; } range-2d { width: 116pt; height: 116pt; skin: 1; thumb-skin: 2; }";
    const char *doc = "<window><range-2d id=\"pad\" bind-x=\"pan\" bind-y=\"level\" min-x=\"-10\" max-x=\"10\" step-x=\"2\" "
        "min-y=\"-50\" max-y=\"50\" step-y=\"5\" on-change=\"move\"/></window>";
    CHECK(ctx && !milotic_load_css(ctx, css, 0, NULL), "range CSS");
    CHECK(milotic_load_uiml(ctx, "<range-2d step-x=\"0\"/>", 0, NULL) == MILOTIC_ERR_INVALID_ARG, "invalid step");
    CHECK(milotic_load_uiml(ctx, "<range-2d bind-x=\"a\" bind-y=\"a\"/>", 0, NULL) == MILOTIC_ERR_INVALID_ARG, "distinct axes");
    CHECK(!milotic_load_uiml(ctx, doc, 0, NULL), "range tree");
    uint32_t tex[] = {0xff334455, 0xff00ee00};
    milotic_atlas_slot_t atlas = {tex, 2, 1, 2, MILOTIC_ATLAS_FMT_ARGB8};
    milotic_skin_frame_t skins[] = {{.mode=1, .sw=1, .sh=1}, {.mode=1, .sx=1, .sw=1, .sh=1}};
    milotic_set_atlases(ctx, &atlas, 1);
    milotic_set_skins(ctx, skins, 2);
    milotic_set_scale(ctx, 98304, 0);
    milotic_tick(ctx, 160, 160, 1000);
    int id = milotic_find(ctx, "pad", 0);
    milotic_axis_t x, y;
    CHECK(milotic_a11y_get_role(ctx, id) == MILOTIC_A11Y_ROLE_RANGE_2D && !milotic_get_axis(ctx, id, 0, &x) &&
          !milotic_get_axis(ctx, id, 1, &y) && x.minimum == -10 && x.step == 2 && y.maximum == 50 && y.step == 5, "range semantics");
    milotic_event_t ev;
    CHECK(!milotic_set_pair(ctx, id, 32, -73) && !milotic_poll_event(ctx, &ev), "programmatic clamp, no event");
    uint32_t pixels[240*240];
    CHECK(milotic_paint(ctx, pixels, 240, 240, 240) && pixels[10*240+162] == tex[1] && pixels[80*240+80] == tex[0], "scaled marker at top right");
    CHECK(milotic_pointer_button(ctx, 8, 108, 1, 1) == MILOTIC_EVENT_CHANGE && milotic_has_pointer_capture(ctx), "bottom left press");
    CHECK(milotic_pointer_move(ctx, 230, -20) == MILOTIC_EVENT_CHANGE, "drag past both bounds");
    milotic_pointer_button(ctx, 230, -20, 1, 0);
    CHECK(!milotic_has_pointer_capture(ctx) && milotic_poll_event(ctx, &ev) && ev.value == -10 && (int32_t)ev.aux == 50, "first pair snapshot");
    milotic_value_t val;
    CHECK(!milotic_event_get(ctx, "y", 0, &val) && val.number == 50, "structured Y");
    CHECK(milotic_poll_event(ctx, &ev) && ev.value == 10 && (int32_t)ev.aux == -50 && !milotic_poll_event(ctx, &ev), "one coherent event per move");
    CHECK(!milotic_state_get(ctx, "pan", 0, &val) && val.number == 10 && !milotic_state_get(ctx, "level", 0, &val) && val.number == -50, "two-way pair");
    CHECK(milotic_focus(ctx, id) && milotic_key(ctx, 80, 0, 0, 1) == MILOTIC_EVENT_CHANGE && milotic_key(ctx, 81, 0, 0, 1) == MILOTIC_EVENT_CHANGE, "arrow keys");
    CHECK(milotic_adjust_axis(ctx, id, 1, 2) == MILOTIC_EVENT_CHANGE && !milotic_get_axis(ctx, id, 1, &y) && y.value == -35 &&
          !milotic_get_axis(ctx, id, 0, &x) && x.value == 8, "assistive steps");
    val.number = 19;
    CHECK(!milotic_state_set(ctx, "level", 0, &val) && !milotic_get_axis(ctx, id, 1, &y) && y.value == 20, "bound Y snaps");
    CHECK(!milotic_set_disabled(ctx, id, 1) && !milotic_adjust_axis(ctx, id, 0, -1) && !milotic_pointer_button(ctx, 8, 8, 1, 1)
          && !milotic_has_pointer_capture(ctx), "disabled pad");
    free(arena);
    report_suite("C31. Two-axis range, capture, bindings, skin and assistive actions");
}

static void test_row_template(void) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size), *scratch = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL), *tpl = milotic_init(scratch, size, NULL);
    const char *source = "<button id=\"action\" class=\"tool\" bind-disabled=\"locked\" on-click=\"run\">"
        "<icon bind-name=\"glyph\"/><label id=\"caption\" bind-text=\"title\" on-unmount=\"removed\"/></button>";
    CHECK(ctx && tpl && !milotic_load_uiml(tpl, source, 0, NULL) &&
          !milotic_load_uiml(ctx, "<window><nav id=\"bar\"/></window>", 0, NULL), "compile toolbar");
    CHECK(!milotic_load_css(ctx, "nav { direction: row; height: 40pt; } .tool { width: 80pt; height: 32pt; }", 0, NULL), "toolbar CSS");
    int bar = milotic_find(ctx, "bar", 0);
    milotic_row_field_t a[] = {{"title", 5, {.kind=MILOTIC_STRING,.text="Save",.len=4}},
        {"glyph", 5, {.kind=MILOTIC_STRING,.text="save",.len=4}}, {"locked", 6, {.kind=MILOTIC_BOOL}}};
    milotic_row_field_t b[3];
    memcpy(b, a, sizeof a);
    b[0].value.text = "Load";
    b[2].value.number = 1;
    milotic_row_t items[] = {{17,3,a}, {91,3,b}};
    milotic_diagnostic_t diag;
    CHECK(!milotic_reconcile(ctx, bar, tpl, items, 2, &diag), "instantiate rows");
    milotic_tick(ctx, 300, 100, 1000);
    int save = milotic_find_row(ctx, bar, 17, "action", 0), load = milotic_find_row(ctx, bar, 91, NULL, 0);
    CHECK(save >= 0 && load >= 0 && save != load && milotic_find(ctx, "action", 0) < 0, "scoped identities");
    uint64_t handle = milotic_node_handle(ctx, save);
    CHECK(milotic_focus(ctx, save) && !milotic_focus(ctx, load), "disabled binding and focus");
    items[0].key = 91;
    CHECK(milotic_reconcile(ctx, bar, tpl, items, 2, &diag) == MILOTIC_ERR_DUPLICATE_KEY && diag.byte_off == 1, "duplicate key rejected");
    items[0] = (milotic_row_t){91,2,b}; items[1] = (milotic_row_t){17,3,a};
    CHECK(milotic_reconcile(ctx, bar, tpl, items, 2, &diag) == MILOTIC_ERR_ROW_BINDING && diag.byte_off == 0, "missing binding");
    items[0].count = 3;
    b[0].value.text = "Reload"; b[0].value.len = 6;
    CHECK(!milotic_reconcile(ctx, bar, tpl, items, 2, &diag), "reorder and grow label");
    milotic_tick(ctx, 300, 100, 2000);
    milotic_rect_t left, right;
    CHECK(milotic_get_node_rect(ctx, load, &left) && milotic_get_node_rect(ctx, save, &right) && right.x > left.x &&
          milotic_resolve_handle(ctx, handle) == save, "reordered stable nodes");
    uint32_t len;
    const char *text = milotic_get_text(ctx, milotic_find_row(ctx, bar, 91, "caption", 0), &len);
    CHECK(text && len == 6 && !memcmp(text, "Reload", 6), "row-local signal update");
    milotic_event_t ev;
    milotic_value_t key;
    milotic_key(ctx, 40, 0, 0, 1);
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_CLICK && ev.node_id == save &&
          !milotic_event_get(ctx, "item_key", 0, &key) && key.number == 17, "focused action follows key");
    CHECK(!milotic_reconcile(ctx, bar, tpl, items, 1, NULL) && milotic_resolve_handle(ctx, handle) == -1,
          "removed key expires");
    CHECK(milotic_poll_event(ctx, &ev) && ev.kind == MILOTIC_EVENT_UNMOUNT &&
          !milotic_event_get(ctx, "item_key", 0, &key) && key.number == 17, "unmount retains key without target");
    for (int i = 0; i < 2000; ++i) {
        items[1].key = 100 + i;
        CHECK(!milotic_reconcile(ctx, bar, tpl, items, 2, NULL), "slot reuse remains bounded");
        while (milotic_poll_event(ctx, &ev)) {}
    }
    CHECK(!milotic_reconcile(ctx, bar, tpl, NULL, 0, NULL) && milotic_find_row(ctx, bar, 91, NULL, 0) < 0, "empty model");
    CHECK(!milotic_reconcile(ctx, bar, tpl, items, 1, NULL), "mount after empty");
    int root = milotic_find_row(ctx, bar, 91, NULL, 0);
    CHECK(!milotic_clear_children(ctx, root), "remove scoped descendants externally");
    int other = milotic_add_node(ctx, 0, MILOTIC_TAG_LABEL);
    CHECK(other >= 0 && milotic_reconcile(ctx, bar, tpl, items, 1, NULL) == MILOTIC_ERR_INVALID_ARG &&
          milotic_find_row(ctx, bar, 91, "caption", 0) == -1, "never rebind recycled descendant indices");
    free(scratch); free(arena);
    report_suite("C32. Keyed template reconciliation and action identity");
}

static void test_translation(void) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL);
    const char *css = "window { background: #242424; padding: 0; } overlay { width: 160pt; height: 100pt; padding: 3pt; overflow: clip; }"
        "#panel { width: 55pt; height: 27pt; background: #223355; shadow: 2pt 3pt 4pt #00000088; }"
        "#peer { width: 40pt; height: 30pt; background: #884411; }"
        "button { width: 31pt; height: 21pt; background: #3366aa; }";
    const char *doc = "<window><overlay><box/><box id=\"peer\" x=\"17\" y=\"14\"/>"
        "<box id=\"panel\" x=\"11\" y=\"11\"><button id=\"hit\" on-click=\"hit_center\"/></box></overlay></window>";
    CHECK(ctx && milotic_load_css(ctx, css, 0, NULL) == MILOTIC_OK && milotic_load_uiml(ctx, doc, 0, NULL) == MILOTIC_OK,
          "translation fixture");
    milotic_set_scale(ctx, 98304, 0);
    milotic_tick(ctx, 160, 100, 1000000);
    int panel = milotic_find(ctx, "panel", 0), hit = milotic_find(ctx, "hit", 0);
    uint32_t fb[240*150] = {0}, ref[240*150] = {0}, full;
    CHECK(milotic_paint(ctx, fb, 240, 150, 240), "initial float frame");
    const int pos[][2] = {{-9,14}, {120,80}, {76,32}};
    for (size_t i = 0; i < sizeof pos / sizeof *pos; i++) {
        int x = pos[i][0], y = pos[i][1];
        CHECK(milotic_set_node_pos(ctx, panel, x, y), "translate");
        milotic_rect_t child;
        CHECK(milotic_get_node_rect(ctx, hit, &child) && child.x == (3*(x+3) + (x < -3 ? -1 : 1))/2, "child moves before tick");
        milotic_tick(ctx, 160, 100, 2000000+i);
        CHECK(milotic_dirty_rects(ctx, NULL, 0, &full) && !full, "local old/new damage");
        CHECK(milotic_paint(ctx, fb, 240, 150, 240) && milotic_paint(ctx, ref, 240, 150, 240), "incremental and full paint");
        CHECK(!memcmp(fb, ref, sizeof fb), "fractional translation matches full paint");
        CHECK(milotic_set_node_pos(ctx, panel, x, y) && !milotic_dirty_rects(ctx, NULL, 0, &full) && !full, "same position idle");
    }
    CHECK(!click_hits_center(ctx, 25, 24) && click_hits_center(ctx, 90, 45), "only translated button responds");
    free(arena);
    report_suite("C27. Fractional floating subtree translation");
}

static void test_large_vertical_scroll(void) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size), *tarena = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL);
    milotic_ctx_t *tpl = milotic_init(tarena, size, NULL);
    const char *css =
        "window { background: #ffffff; padding: 0; }"
        "#sv { width: 200pt; height: 400pt; padding: 0; background: #ffffff; }"
        "#top { width: 180pt; height: 10000000pt; }"
        "#rows { width: 180pt; padding: 0; gap: 0; }"
        ".row { width: 180pt; height: 40pt; background: #224488; }"
        "#bot { width: 180pt; height: 1999920pt; }"
        "#ord { width: 200pt; height: 200pt; padding: 0; }"
        "#ord-body { width: 180pt; height: 2000pt; }";
    const char *doc =
        "<window><scroll-view id=\"sv\"><box id=\"top\"/><box id=\"rows\"/><box id=\"bot\"/></scroll-view></window>";
    const char *row_uiml = "<button id=\"btn\" class=\"row\" bind-text=\"label\" on-click=\"pick\"/>";
    CHECK(ctx && tpl &&
          milotic_load_css(ctx, css, 0, NULL) == MILOTIC_OK &&
          milotic_load_uiml(ctx, doc, 0, NULL) == MILOTIC_OK &&
          milotic_load_uiml(tpl, row_uiml, 0, NULL) == MILOTIC_OK,
          "large scroll fixture");

    int sv = milotic_find(ctx, "sv", 0);
    int rows_box = milotic_find(ctx, "rows", 0);
    milotic_row_field_t f0 = { "label", 5, { .kind = MILOTIC_STRING, .text = "Row A", .len = 5 } };
    milotic_row_field_t f1 = { "label", 5, { .kind = MILOTIC_STRING, .text = "Row B", .len = 5 } };
    milotic_row_t rows[2] = { { 101, 1, &f0 }, { 102, 1, &f1 } };
    milotic_diagnostic_t diag = {0};
    CHECK(milotic_reconcile(ctx, rows_box, tpl, rows, 2, &diag) == MILOTIC_OK, "reconcile rows inside large scroll-view");

    uint64_t now = 1000000000ULL;
    milotic_tick(ctx, 200, 400, now);
    const int32_t max_s = 12000000 - 400; /* 11,999,600 > 0x7FFFFF (8,388,607) */

    /* 1. Programmatic scroll_to past 8M pt and #19 row visibility */
    milotic_scroll_to(ctx, sv, 10000000);
    milotic_tick(ctx, 200, 400, now += 16000000ULL);
    CHECK(milotic_get_scroll_y(ctx, sv) == 10000000, "scroll_to 10M pt");
    int btn0 = milotic_find_row(ctx, rows_box, 101, "btn", 3);
    milotic_rect_t r0 = {0};
    CHECK(btn0 >= 0 && milotic_get_node_rect(ctx, btn0, &r0) && r0.y == 0 && r0.h == 40,
          "reconciled row at 10M pt positioned at viewport top");

    /* 2. Wheel scroll at 10M pt with reduce_motion = 1 */
    milotic_set_reduce_motion(ctx, 1);
    CHECK(milotic_scroll(ctx, 100, 200, 0, 120) == 1, "wheel down reduce_motion at 10M");
    CHECK(milotic_get_scroll_y(ctx, sv) == 10000048, "wheel down +48pt at 10M");
    CHECK(milotic_scroll(ctx, 100, 200, 0, -120) == 1, "wheel up reduce_motion at 10M");
    CHECK(milotic_get_scroll_y(ctx, sv) == 10000000, "wheel up -48pt back to 10M");

    /* 3. Smooth wheel scroll at 10M pt with reduce_motion = 0 */
    milotic_set_reduce_motion(ctx, 0);
    CHECK(milotic_scroll(ctx, 100, 200, 0, 120) == 1, "smooth wheel down at 10M");
    for (int i = 0; i < 40; i++) milotic_tick(ctx, 200, 400, now += 16000000ULL);
    CHECK(milotic_get_scroll_y(ctx, sv) == 10000048, "smooth wheel down settles at 10,000,048");
    CHECK(milotic_scroll(ctx, 100, 200, 0, -120) == 1, "smooth wheel up at 10M");
    for (int i = 0; i < 40; i++) milotic_tick(ctx, 200, 400, now += 16000000ULL);
    CHECK(milotic_get_scroll_y(ctx, sv) == 10000000, "smooth wheel up settles at 10,000,000");

    /* 4. Reconcile reorder while scrolled at 10M pt preserves scroll_y and routes item_key */
    milotic_row_t swapped[2] = { rows[1], rows[0] };
    CHECK(milotic_reconcile(ctx, rows_box, tpl, swapped, 2, &diag) == MILOTIC_OK, "reconcile swap at 10M");
    milotic_tick(ctx, 200, 400, now += 16000000ULL);
    CHECK(milotic_get_scroll_y(ctx, sv) == 10000000, "reconcile preserves 10M scroll_y");
    milotic_pointer_button(ctx, 50, 15, 1, 1);
    milotic_pointer_button(ctx, 50, 15, 1, 0);
    int saw_key = 0;
    milotic_event_t ev;
    while (milotic_poll_event(ctx, &ev)) {
        milotic_value_t key = {0};
        if (ev.kind == MILOTIC_EVENT_CLICK &&
            milotic_event_get(ctx, "item_key", 8, &key) == MILOTIC_OK && key.number == 102) {
            saw_key = 1;
        }
    }
    CHECK(saw_key == 1, "click on reconciled row at 10M pt reports swapped item_key");

    /* 5. Bottom clamp and scrollbar thumb rendering at >8M pt */
    milotic_scroll_to(ctx, sv, -1);
    milotic_tick(ctx, 200, 400, now += 16000000ULL);
    CHECK(milotic_get_scroll_y(ctx, sv) == max_s, "scroll_to(-1) reaches 11,999,600");
    milotic_set_reduce_motion(ctx, 1);
    milotic_scroll(ctx, 100, 200, 0, 120);
    CHECK(milotic_get_scroll_y(ctx, sv) == max_s, "wheel down at bottom stays clamped");
    milotic_scroll(ctx, 100, 200, 0, -120);
    CHECK(milotic_get_scroll_y(ctx, sv) == max_s - 48, "wheel up from bottom moves -48pt");

    /* Verify rendered scrollbar thumb is at bottom (not snapped to top) when scrolled to bottom */
    milotic_scroll_to(ctx, sv, max_s);
    milotic_tick(ctx, 200, 400, now += 16000000ULL);
    uint32_t *fb = (uint32_t *)calloc(200 * 400, sizeof(uint32_t));
    CHECK(fb && milotic_paint(ctx, fb, 200, 400, 200), "paint large scroll at bottom");
    /* Scrollbar sits at x in [191..196]; top track y=10 should be white, bottom track y=385 should be darkened */
    CHECK(fb[10 * 200 + 194] == 0xFFFFFFFFu && fb[385 * 200 + 194] != 0xFFFFFFFFu,
          "scrollbar thumb rendered at bottom of track (no Q8 wrap to top)");

    /* 6. Scrollbar track click & drag from top -> mid -> bottom -> top */
    milotic_scroll_to(ctx, sv, 0);
    milotic_tick(ctx, 200, 400, now += 16000000ULL);
    milotic_pointer_button(ctx, 194, 200, 1, 1); /* track click near center */
    int32_t mid_y = milotic_get_scroll_y(ctx, sv);
    CHECK(mid_y > 5000000 && mid_y < 7000000, "scrollbar track click jumps near midpoint (~6M pt)");
    milotic_pointer_move(ctx, 194, 396); /* drag to bottom */
    CHECK(milotic_get_scroll_y(ctx, sv) == max_s, "scrollbar drag reaches exact max_s (no Q8 overflow/wrap)");
    milotic_pointer_move(ctx, 194, 4); /* drag to top */
    CHECK(milotic_get_scroll_y(ctx, sv) == 0, "scrollbar drag returns to 0");
    milotic_pointer_button(ctx, 194, 4, 1, 0);

    /* 7. Ordinary scroll-view (<= 8M pt) preserves normal smooth scroll & drag */
    const char *ord_doc = "<window><scroll-view id=\"ord\"><box id=\"ord-body\"/></scroll-view></window>";
    CHECK(milotic_load_uiml(ctx, ord_doc, 0, NULL) == MILOTIC_OK, "load ordinary scroll-view");
    int ord = milotic_find(ctx, "ord", 0);
    milotic_set_reduce_motion(ctx, 0);
    milotic_tick(ctx, 200, 200, now += 16000000ULL);
    CHECK(milotic_scroll(ctx, 100, 100, 0, 120) == 1, "ordinary wheel scroll");
    for (int i = 0; i < 40; i++) milotic_tick(ctx, 200, 200, now += 16000000ULL);
    CHECK(milotic_get_scroll_y(ctx, ord) == 48, "ordinary smooth scroll settles at 48pt");
    milotic_pointer_button(ctx, 194, 195, 1, 1);
    CHECK(milotic_get_scroll_y(ctx, ord) == 1800, "ordinary scrollbar track click reaches bottom");
    milotic_pointer_button(ctx, 194, 195, 1, 0);

    free(fb);
    free(tpl);
    free(arena);
    report_suite("C33. Large vertical scroll (>8M pt) thumb/drag/wheel & #19 compatibility");
}

static void test_accessible_roles(void) {
    size_t size = milotic_footprint(NULL);
    void *arena = malloc(size);
    milotic_ctx_t *ctx = milotic_init(arena, size, NULL);
    CHECK(ctx && milotic_load_uiml(ctx, "<window><canvas id=\"plot\" role=\"graph\"/></window>", 0, NULL) == MILOTIC_OK,
          "load role override");
    int plot = milotic_find(ctx, "plot", 0);
    CHECK(milotic_a11y_get_role(ctx, plot) == MILOTIC_A11Y_ROLE_GRAPH, "explicit graph role");
    CHECK(milotic_clear_children(ctx, 0) == MILOTIC_OK, "remove plot");
    CHECK(milotic_a11y_get_role(ctx, plot) == MILOTIC_A11Y_ROLE_NONE, "removed role");
    CHECK(milotic_add_node(ctx, 0, MILOTIC_TAG_CANVAS) == plot, "recycle plot slot");
    CHECK(milotic_a11y_get_role(ctx, plot) == MILOTIC_A11Y_ROLE_CANVAS, "override cleared");
    free(arena);
    report_suite("C26. Accessible canvas roles");
}

#include "decorations.h"

static void test_inspector(void) {
    size_t bytes = milotic_footprint(NULL);
    void *arena = malloc(bytes);
    milotic_ctx_t *ctx = milotic_init(arena, bytes, NULL);
    const char *doc = "<window><button id=\"save\" class=\"primary primary\" bind-disabled=\"busy\" on-click=\"save\">Save</button></window>";
    const char *css = "#save { font-size: 16pt; } window > .primary { height: 40pt; } button:hover { color: #112233; }";
    CHECK(ctx && !milotic_load_css(ctx, css, strlen(css), NULL) && !milotic_load_uiml(ctx, doc, strlen(doc), NULL), "inspector fixture");
    milotic_set_scale(ctx, MILOTIC_SCALE_2X, 0);
    milotic_tick(ctx, 240, 100, 0);
    milotic_inspection_t s;
    milotic_node_inspection_t n;
    int id = milotic_find(ctx, "save", 4);
    CHECK(milotic_inspect(ctx, &s) && s.live == 2 && s.rules == 3 && !s.pending, "document snapshot");
    CHECK(milotic_inspect_node(ctx, id, &n) && n.parent == s.root && n.handle == milotic_node_handle(ctx,id), "tree links");
    CHECK(n.classes_len == 7 && !memcmp(n.classes, "primary", 7) && n.pixels.h == 2 * n.points.h && n.ppem_q6 == 32 * 64, "classes and scaled typography");
    int x = n.points.x + n.points.w/2, y = n.points.y + n.points.h/2;
    CHECK(milotic_inspect_pick(ctx, x, y) == id && milotic_inspect_pick(ctx, -1, y) == -1, "logical picking");
    uint32_t rules[2] = {99,99}, len;
    CHECK(milotic_inspect_rules(ctx, id, rules, 1) == 2 && rules[0] == 1 && rules[1] == 99, "cascade order and bounded output");
    const char *name = milotic_inspect_binding(ctx, id, 0, &len);
    CHECK(name && len == 4 && !memcmp(name, "busy", 4) && !milotic_inspect_binding(ctx, id, 1, &len), "signal lookup");
    milotic_pointer_move(ctx, x, y);
    milotic_pointer_button(ctx, x, y, 1, 1);
    milotic_pointer_button(ctx, x, y, 1, 0);
    milotic_tick(ctx, 240, 100, 0);
    CHECK(milotic_inspect_rules(ctx, id, NULL, 0) == 3 && milotic_inspect(ctx, &s) && s.pending, "live state and unconsumed input");
    milotic_event_t event;
    CHECK(milotic_poll_event(ctx, &event) && event.node_id == id, "inspection did not consume input");
    milotic_clear_children(ctx, s.root);
    CHECK(!milotic_inspect_node(ctx, id, &n) && milotic_inspect(ctx, &s) && s.live == 1, "no recycled nodes");
    free(arena);
    report_suite("Inspector: picking, cascade, signals, scale and event lifetime");
}

static void test_clusters(void) {
    size_t bytes = milotic_footprint(NULL);
    void *arena = malloc(bytes);
    milotic_ctx_t *ctx = milotic_init(arena, bytes, NULL);
    const char *doc = "<window><input id=\"field\"/></window>";
    CHECK(ctx && !milotic_load_uiml(ctx, doc, strlen(doc), NULL), "cluster document");
    int id = milotic_find(ctx, "field", 5);
    CHECK(milotic_focus(ctx, id), "focus cluster field");
    const char *samples[] = {"e\u0301", "\U0001F1EB\U0001F1F7", "\U0001F44D\U0001F3FE",
                             "\U0001F469\u200D\U0001F4BB", "\u2764\uFE0F"};
    for (size_t i = 0; i < sizeof samples / sizeof *samples; i++) {
        char text[64];
        snprintf(text, sizeof text, "a%sb", samples[i]);
        CHECK(!milotic_set_text_value(ctx, id, text, strlen(text)), "seed cluster");
        milotic_key(ctx, MILOTIC_HID_END, 0, 0, 1);
        milotic_key(ctx, MILOTIC_HID_LEFT, 0, 0, 1);
        milotic_key(ctx, MILOTIC_HID_LEFT, 0, 0, 1);
        milotic_key(ctx, MILOTIC_HID_RIGHT, 0, 0, 1);
        milotic_key(ctx, MILOTIC_HID_BACKSPACE, 0, 0, 1);
        uint32_t len;
        const char *out = milotic_get_text_value(ctx, id, &len);
        CHECK(len == 2 && !memcmp(out, "ab", 2), "move and delete whole cluster");
    }
    free(arena);
    report_suite("Editing clusters: accents, flags, skin tones, joined emoji and variation selectors");
}

static void test_live_css_replacement(void) {
    milotic_limits_t limits = {.max_grid_tracks = 1};
    size_t bytes = milotic_footprint(&limits);
    void *arena = malloc(bytes);
    milotic_ctx_t *ctx = milotic_init(arena, bytes, &limits);
    milotic_diagnostic_t diag;
    const char *doc = "<window><input id=\"field\" class=\"card\"/><input type=\"checkbox\" id=\"flag\"/></window>";
    const char *css_v1 = ".card { width: 120pt; } #field { height: 44pt; } #flag:checked { width: 64pt; height: 28pt; }";
    const char *css_bad = "#field { width: 190pt; height: 70pt; } box + box {}";
    const char *css_v2 = "#field { width: 185pt; height: 52pt; } #flag:checked { width: 92pt; height: 34pt; }";

    CHECK(ctx != NULL, "live css ctx");
    CHECK(milotic_load_uiml(ctx, doc, 0, &diag) == MILOTIC_OK, "live css uiml");
    CHECK(milotic_load_css(ctx, css_v1, 0, &diag) == MILOTIC_OK, "live css initial load");

    int32_t field = milotic_find(ctx, "field", 0);
    int32_t flag = milotic_find(ctx, "flag", 0);
    CHECK(field >= 0 && flag >= 0, "live css find nodes");
    uint64_t field_handle = milotic_node_handle(ctx, field);
    uint64_t flag_handle = milotic_node_handle(ctx, flag);
    CHECK(field_handle != 0 && flag_handle != 0, "live css initial handles");
    CHECK(milotic_set_text_value(ctx, field, "keep-me", 7) == MILOTIC_OK &&
          milotic_set_checked(ctx, flag, 1) == MILOTIC_OK, "live css seed node state");
    milotic_tick(ctx, 320, 200, 1000000000ULL);

    milotic_rect_t field_v1, flag_v1, rect;
    uint32_t field_rules[4] = {0}, flag_rules[4] = {0}, got_rules[4] = {0};
    CHECK(milotic_get_node_rect(ctx, field, &field_v1) && field_v1.w == 120 && field_v1.h == 44 &&
          milotic_get_node_rect(ctx, flag, &flag_v1) && flag_v1.w == 64 && flag_v1.h == 28,
          "live css initial geometry");
    CHECK(milotic_inspect_rules(ctx, field, field_rules, 4) == 2 &&
          field_rules[0] == 0 && field_rules[1] == 1 &&
          milotic_inspect_rules(ctx, flag, flag_rules, 4) == 1 && flag_rules[0] == 2,
          "live css initial rule matches");

    size_t needed = milotic_reload_css_bytes(ctx);
    void *scratch = malloc(needed);
    milotic_css_sources_t src = { css_v2, 0, css_bad, 0 };
    CHECK(scratch && milotic_reload_css(ctx, &src, scratch, needed - 1, &diag) == MILOTIC_ERR_INVALID_ARG,
          "reject undersized reload storage");
    CHECK(milotic_reload_css(ctx, &src, scratch, needed, &diag) == MILOTIC_ERR_CSS_FORB_SEL &&
          diag.error_code == MILOTIC_ERR_CSS_FORB_SEL, "live css reject invalid replacement");
    src.app = "window { grid-columns: 40pt 1fr; }";
    CHECK(milotic_reload_css(ctx, &src, scratch, needed, &diag) == MILOTIC_ERR_SIZE_LIMIT,
          "reject partial grid track storage");
    milotic_set_appearance(ctx, MILOTIC_THEME_DARK, 0, 0);
    milotic_tick(ctx, 320, 200, 2000000000ULL);
    CHECK(milotic_inspect_rules(ctx, field, got_rules, 4) == 2 &&
          got_rules[0] == field_rules[0] && got_rules[1] == field_rules[1] &&
          milotic_inspect_rules(ctx, flag, got_rules, 4) == 1 && got_rules[0] == flag_rules[0],
          "failed css replacement preserves old matches after forced restyle");
    CHECK(milotic_get_node_rect(ctx, field, &rect) && memcmp(&rect, &field_v1, sizeof rect) == 0 &&
          milotic_get_node_rect(ctx, flag, &rect) && memcmp(&rect, &flag_v1, sizeof rect) == 0,
          "failed css replacement preserves old geometry after forced restyle");

    src.app = NULL;
    CHECK(milotic_reload_css(ctx, &src, scratch, needed, &diag) == MILOTIC_OK, "live css valid replacement");
    milotic_tick(ctx, 320, 200, 3000000000ULL);
    uint32_t tlen = 0;
    const char *txt = milotic_get_text_value(ctx, field, &tlen);
    CHECK(milotic_find(ctx, "field", 0) == field && milotic_node_handle(ctx, field) == field_handle &&
          milotic_find(ctx, "flag", 0) == flag && milotic_node_handle(ctx, flag) == flag_handle,
          "successful css replacement keeps node handles");
    CHECK(txt != NULL && tlen == 7 && memcmp(txt, "keep-me", 7) == 0 &&
          milotic_get_checked(ctx, flag) == 1, "successful css replacement preserves live state");
    CHECK(milotic_get_node_rect(ctx, field, &rect) && rect.w == 185 && rect.h == 52 &&
          milotic_get_node_rect(ctx, flag, &rect) && rect.w == 92 && rect.h == 34,
          "successful css replacement updates geometry");
    CHECK(milotic_inspect_rules(ctx, field, got_rules, 4) == 1 && got_rules[0] == 0 &&
          milotic_inspect_rules(ctx, flag, got_rules, 4) == 1 && got_rules[0] == 1,
          "successful css replacement updates matches");

    src.app = "window { display: none; background: #ffffff; }";
    CHECK(!milotic_reload_css(ctx, &src, scratch, needed, &diag), "hide root on reload");
    free(scratch);
    milotic_tick(ctx, 320, 200, 4000000000ULL);
    uint32_t *pixels = malloc(320 * 200 * sizeof(*pixels));
    CHECK(pixels, "test framebuffer");
    memset(pixels, 0xff, 320 * 200 * sizeof(*pixels));
    milotic_paint(ctx, pixels, 320, 200, 320);
    CHECK(!pixels[100 * 320 + 160], "hidden root clears previous frame");
    free(pixels);
    free(arena);
    report_suite("Live CSS replacement: failed reload preserves sheet, valid reload updates geometry");
}

int main(int argc, char **argv) {
    test_inspector();
    test_clusters();
    test_live_css_replacement();
    size_t flen = 0, ilen = 0;
    unsigned char *fonts = (argc > 1) ? read_file_opt(argv[1], &flen) : NULL;
    unsigned char *icons = (argc > 2) ? read_file_opt(argv[2], &ilen) : NULL;

    if ((argc > 1 && !fonts) || (argc > 2 && !icons)) {
        fprintf(stderr, "Unable to read requested GLYF or VPK fixture\n");
        free(fonts);
        free(icons);
        return 1;
    }
    test_lifecycle_and_diagnostics();
    test_host_policy_and_painting(fonts, flen, icons, ilen);
    test_interactions_dynamic_and_multi_instance(fonts, flen);
    test_header_centering_and_surface_gradients();
    test_framed_tilted_media_slots();
    test_gpu_quad_batch_emission(fonts, flen);
    test_viewport_3d();
    test_game_ui_features(fonts, flen);
    test_non_button_event_handlers();
    test_custom_hardware_cursors();
    test_chrome_controls_header_scheme_and_stripes();
    test_simd_swizzle_edge_widths();
    test_skinned_progress_clip_and_uv_scroll();
    test_overlay_floating_windows_and_sweeps();
    test_ime_bidi_a11y_drop_dialogs_popups();
    test_radial_sweep_backend_parity();
    test_decorations();
    test_accessible_roles();
    test_translation();
    test_range_pair();
    test_row_template();
    test_large_vertical_scroll();
    test_retained_layer();
    test_pointer_disposition();
    test_anchors(fonts, flen);
    test_semantic_tag_shorthand_aliases();
    test_typed_inputs();
    test_semantic_containers();
    test_class_sets();
    test_signals();
    test_reactions();
    test_native_dispatch();
    test_notifications();

    free(icons);
    free(fonts);

    printf("[MILOTIC-C-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
