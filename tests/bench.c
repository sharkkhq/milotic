/* ============================================================================
 * tests/bench.c — Repeatable C Benchmark Suite for libmilotic.a
 *
 * Measures the seven hot paths a native host drives every frame against a
 * realistic 780x520 "Milotic Studio"-shaped application workload:
 *
 *   1. parse       milotic_load_uiml / milotic_load_css (single-pass parsers)
 *   2. style       local and global CSS resolve (state change -> milotic_tick)
 *   3. lookup      milotic_find / get_node_rect / get_id / handle resolution
 *   4. mutation    widget value, text, class, state & tree-structure updates
 *   5. layout      height-for-width relayout (text change + viewport resize)
 *   6. input       pointer/button/scroll dispatch with every event polled
 *   7. paint       idle tick, dirty-rect frame, and full-frame software paint
 *
 * Methodology
 *   - Deterministic: fixed workload, fixed virtual clock (16 ms/frame), no
 *     randomness, no I/O inside timed regions, no allocator traffic.
 *   - Each benchmark is self-verifying: unexpected return codes, missing
 *     nodes/events or damage invariants abort the run with a non-zero status,
 *     so a "fast" number can never come from skipped work.
 *   - Reported rate is iters/s (or MB/s for the parsers) and ns/op.
 *
 * Usage: bench [scale]      (scale multiplies every iteration count; default 1)
 *        BENCH_ONLY=substr  (run only benchmarks whose name contains substr)
 * ========================================================================== */

#define _POSIX_C_SOURCE 200809L

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "milotic.h"

#include <limits.h>

#define ROWS 96
#define VW 780
#define VH 520
#define FRAME_NS 16000000ull /* 16 ms -> 62.5 fps */
#define MAX_DIRTY 16

static int g_fail = 0;

#define REQUIRE(cond, msg)                                                    \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "  [FAIL] %s (bench.c:%d)\n", (msg), __LINE__);   \
            g_fail++;                                                         \
            return 0;                                                         \
        }                                                                     \
    } while (0)

static uint64_t clock_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/* ---- Growable text buffer for generated workloads ---- */

typedef struct sbuf {
    char  *p;
    size_t len;
    size_t cap;
} sbuf_t;

static void sb_init(sbuf_t *b, size_t cap) {
    b->p = (char *)malloc(cap);
    if (!b->p) {
        fprintf(stderr, "bench: out of memory\n");
        exit(2);
    }
    b->len = 0;
    b->cap = cap;
    b->p[0] = '\0';
}

static void sb_check(sbuf_t *b, size_t n) {
    if (n >= b->cap - b->len) {
        fprintf(stderr, "bench: workload buffer overflow\n");
        exit(2);
    }
}

static void sb_addn(sbuf_t *b, const char *s, size_t n) {
    sb_check(b, n + 1);
    memcpy(b->p + b->len, s, n);
    b->len += n;
    b->p[b->len] = '\0';
}

static void sb_add(sbuf_t *b, const char *s) { sb_addn(b, s, strlen(s)); }

static void sb_fmt(sbuf_t *b, const char *fmt, ...) {
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(b->p + b->len, b->cap - b->len, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n + 1 >= b->cap - b->len) {
        fprintf(stderr, "bench: workload buffer overflow\n");
        exit(2);
    }
    b->len += (size_t)n;
}

/* ---- Shared realistic workload: UIML document + full stylesheet ---- */

typedef struct workload {
    sbuf_t uiml;
    sbuf_t css;
    char   id_label[ROWS][24];
    char   id_button[ROWS][24];
    char   id_switch[ROWS][24];
    size_t css_default_len;
    size_t css_app_len;
} workload_t;

static workload_t g_w;
static int g_workload_ready = 0;

static void build_workload(void) {
    size_t def_len = 0;
    const char *def = milotic_default_css(&def_len);
    int i;

    if (!def || def_len == 0) {
        fprintf(stderr, "bench: embedded default stylesheet missing\n");
        exit(2);
    }

    /* ---- UIML: app shell + 96 dynamic list rows (~415 nodes) ---- */
    sb_init(&g_w.uiml, 1u << 16);
    sb_add(&g_w.uiml,
           "<window title=\"Milotic Bench\" width=\"780\" height=\"520\" resizable=\"true\">\n"
           "  <header id=\"hb\">\n"
           "    <mode-buttons id=\"nav-tabs\" slot=\"center\" items=\"Controls|Appearance|About\" on-change=\"on_tab\"/>\n"
           "    <button id=\"btn-toast\" slot=\"end\" class=\"suggested\" on-click=\"on_toast\">Toast</button>\n"
           "  </header>\n"
           "  <stack id=\"pages\" active=\"page-controls\">\n"
           "    <section id=\"page-controls\" class=\"content-area spaced\">\n"
           "      <label class=\"title-2\">Milotic Cross-Platform App</label>\n"
           "      <label id=\"lbl-sub\" class=\"dim-label\">Packaged from UIML + CSS on a zero-malloc arena.</label>\n"
           "      <box class=\"card spaced\">\n"
           "        <box class=\"row spaced\">\n"
           "          <button id=\"btn-inc\" class=\"suggested\" on-click=\"on_inc\">Increment</button>\n"
           "          <label id=\"lbl-count\" class=\"heading\">Count: 0</label>\n"
           "          <switch id=\"sw-dark\" on-toggle=\"on_dark\"/>\n"
           "          <label>Dark Mode</label>\n"
           "        </box>\n"
           "        <box class=\"row spaced\">\n"
           "          <label class=\"heading\">Slider</label>\n"
           "          <slider id=\"sl-val\" min=\"0\" max=\"100\" value=\"42\" on-change=\"on_slider\"/>\n"
           "          <label id=\"lbl-sl\">42%</label>\n"
           "        </box>\n"
           "        <box class=\"row spaced\">\n"
           "          <input type=\"text\" id=\"tf-note\" placeholder=\"Type here...\" on-input=\"on_note\" on-submit=\"on_note_submit\"/>\n"
           "          <button id=\"btn-browse\" on-click=\"on_browse\">Browse...</button>\n"
           "        </box>\n"
           "        <label id=\"lbl-echo\" class=\"dim-label\">Ready.</label>\n"
           "      </box>\n"
           "      <scroll-view id=\"sv-rows\" class=\"card\">\n"
           "        <box id=\"row-list\" class=\"spaced\">\n");
    for (i = 0; i < ROWS; i++) {
        snprintf(g_w.id_label[i], sizeof g_w.id_label[i], "row-lbl-%02d", i);
        snprintf(g_w.id_button[i], sizeof g_w.id_button[i], "row-btn-%02d", i);
        snprintf(g_w.id_switch[i], sizeof g_w.id_switch[i], "row-sw-%02d", i);
        sb_add(&g_w.uiml, "          <box class=\"row spaced\">\n");
        sb_fmt(&g_w.uiml, "            <label id=\"%s\" class=\"dim-label\">Row %03d item</label>\n",
               g_w.id_label[i], i);
        sb_fmt(&g_w.uiml, "            <button id=\"%s\" on-click=\"on_row\">Open</button>\n",
               g_w.id_button[i]);
        sb_fmt(&g_w.uiml, "            <switch id=\"%s\" on-toggle=\"on_row_toggle\"/>\n",
               g_w.id_switch[i]);
        sb_add(&g_w.uiml, "          </box>\n");
    }
    sb_add(&g_w.uiml,
           "        </box>\n"
           "      </scroll-view>\n"
           "    </section>\n"
           "    <section id=\"page-appearance\" class=\"content-area spaced\">\n"
           "      <label class=\"title-2\">HeaderBar &amp; Theme Controls</label>\n"
           "      <box class=\"card spaced\">\n"
           "        <box class=\"row spaced\">\n"
           "          <button id=\"btn-acc-blue\" on-click=\"on_acc_blue\">Blue</button>\n"
           "          <button id=\"btn-acc-purple\" on-click=\"on_acc_purple\">Purple</button>\n"
           "          <button id=\"btn-acc-pink\" on-click=\"on_acc_pink\">Pink</button>\n"
           "        </box>\n"
           "      </box>\n"
           "    </section>\n"
           "  </stack>\n"
           "</window>\n");

    /* ---- CSS: canonical Pantheon system.css + application rules ---- */
    sb_init(&g_w.css, 1u << 17);
    sb_addn(&g_w.css, def, def_len);
    g_w.css_default_len = def_len;
    sb_add(&g_w.css,
           "\n/* application layer */\n"
           "#pages > section { slider { width: 240pt; } input[type=\"text\"] { width: 320pt; } }\n"
           ".row-wrap { padding: 4pt 8pt; }\n");
    for (i = 0; i < 48; i++) {
        sb_fmt(&g_w.css, "#row-lbl-%02d { color: @text-secondary; font-size: 12pt; }\n", i);
    }
    for (i = 0; i < 24; i++) {
        sb_fmt(&g_w.css, ".row-tone-%d { background: rgba(54, 137, 230, 0.08); border-radius: 6pt; }\n", i);
    }
    g_w.css_app_len = g_w.css.len - g_w.css_default_len;
    g_workload_ready = 1;
}

/* ---- Application fixture: live tree, stylesheet, framebuffer, virtual clock ---- */

typedef struct app {
    void          *arena;
    milotic_ctx_t *ctx;
    uint32_t      *fb;
    uint64_t       clock;
    int32_t        vw, vh;
    int32_t        dyn_id;
    int32_t        lbl_count;
    int32_t        labels[ROWS];
    int32_t        buttons[ROWS];
    int32_t        switches[ROWS];
} app_t;

static void app_free(app_t *a) {
    free(a->fb);
    free(a->arena);
    memset(a, 0, sizeof *a);
}

static int app_load_tree(app_t *a, const char *uiml, size_t uiml_len, uint32_t str_cap,
                         int with_rows) {
    milotic_limits_t lim;
    milotic_diagnostic_t diag;
    size_t fp;
    uint32_t rc;
    int i;

    memset(a, 0, sizeof *a);
    memset(&lim, 0, sizeof lim);
    memset(&diag, 0, sizeof diag);
    lim.string_arena_cap = str_cap;

    fp = milotic_footprint(&lim);
    a->arena = malloc(fp);
    REQUIRE(a->arena != NULL, "alloc context arena");
    a->ctx = milotic_init(a->arena, fp, &lim);
    REQUIRE(a->ctx != NULL, "milotic_init");

    rc = milotic_load_css(a->ctx, g_w.css.p, g_w.css.len, &diag);
    if (rc != MILOTIC_OK) {
        fprintf(stderr, "bench: css load failed rc=%u line=%u col=%u\n", rc, diag.line, diag.column);
        app_free(a);
        return 0;
    }
    rc = milotic_load_uiml(a->ctx, uiml, uiml_len, &diag);
    if (rc != MILOTIC_OK) {
        fprintf(stderr, "bench: uiml load failed rc=%u line=%u col=%u\n", rc, diag.line, diag.column);
        app_free(a);
        return 0;
    }

    a->vw = VW;
    a->vh = VH;
    a->clock = 1000000000ull;
    a->fb = (uint32_t *)malloc((size_t)VW * (size_t)VH * sizeof(uint32_t));
    REQUIRE(a->fb != NULL, "alloc framebuffer");
    memset(a->fb, 0xFF, (size_t)VW * (size_t)VH * sizeof(uint32_t));

    /* First frame: resolve + layout + full paint, leaving the tree idle. */
    milotic_tick(a->ctx, VW, VH, a->clock);
    a->clock += FRAME_NS;
    REQUIRE(milotic_paint(a->ctx, a->fb, VW, VH, VW) >= 1, "initial full paint");

    if (with_rows) {
        a->dyn_id = milotic_find(a->ctx, "row-list", 0);
    } else {
        a->dyn_id = milotic_find(a->ctx, "dyn", 0);
        REQUIRE(a->dyn_id >= 0, "dyn container resolves");
        return 1;
    }
    a->lbl_count = milotic_find(a->ctx, "lbl-count", 0);
    REQUIRE(a->dyn_id >= 0 && a->lbl_count >= 0, "shell ids resolve");
    REQUIRE(milotic_find(a->ctx, "lbl-sub", 0) >= 0 &&
            milotic_find(a->ctx, "tf-note", 0) >= 0 &&
            milotic_find(a->ctx, "lbl-echo", 0) >= 0, "widget ids resolve");

    for (i = 0; i < ROWS; i++) {
        a->labels[i] = milotic_find(a->ctx, g_w.id_label[i], 0);
        a->buttons[i] = milotic_find(a->ctx, g_w.id_button[i], 0);
        a->switches[i] = milotic_find(a->ctx, g_w.id_switch[i], 0);
        REQUIRE(a->labels[i] >= 0 && a->buttons[i] >= 0 && a->switches[i] >= 0,
                "row ids resolve");
    }
    return 1;
}

static int app_init(app_t *a, uint32_t str_cap) {
    if (!app_load_tree(a, g_w.uiml.p, g_w.uiml.len, str_cap ? str_cap : 65536u, 1)) return 0;
    return 1;
}

/* ---- Result reporting ---- */

typedef struct bench_result {
    const char *name;
    const char *detail;
    const char *rate_unit; /* "M/s" (mega iterations/ops) or "MB/s" */
    double      units;     /* work units per iteration (1.0 = one iteration) */
    long        iters;
    uint64_t    ns;
    uint64_t    checksum;
} bench_result_t;

static void print_row(const bench_result_t *r) {
    double ns_iter = r->iters > 0 ? (double)r->ns / (double)r->iters : 0.0;
    double ms = (double)r->ns / 1e6;
    double per_sec = (double)r->ns > 0.0 ? ((double)r->iters * r->units) * 1e9 / (double)r->ns : 0.0;
    char rate_buf[32];

    if (strcmp(r->rate_unit, "MB/s") == 0) {
        snprintf(rate_buf, sizeof rate_buf, "%8.1f MB/s", per_sec / 1e6);
    } else if (per_sec >= 1e6) {
        snprintf(rate_buf, sizeof rate_buf, "%8.2f M/s", per_sec / 1e6);
    } else if (per_sec >= 1e3) {
        snprintf(rate_buf, sizeof rate_buf, "%8.1f k/s", per_sec / 1e3);
    } else {
        snprintf(rate_buf, sizeof rate_buf, "%8.0f /s", per_sec);
    }
    printf("  %-17s %7ld %9.2f %11.1f %s  %016llx  %s\n", r->name, r->iters, ms, ns_iter,
           rate_buf, (unsigned long long)r->checksum, r->detail ? r->detail : "");
}

static int should_run(const char *name) {
    const char *only = getenv("BENCH_ONLY");
    if (!only || !only[0]) return 1;
    return strstr(name, only) != NULL;
}

static char g_uiml_detail[96];
static char g_css_detail[96];
static char g_app_detail[160];

/* Bare context (default limits) for the parser benchmarks. */
static milotic_ctx_t *bare_ctx_new(void **arena_out) {
    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    milotic_ctx_t *ctx;

    if (!arena) return NULL;
    ctx = milotic_init(arena, fp, NULL);
    if (!ctx) {
        free(arena);
        return NULL;
    }
    *arena_out = arena;
    return ctx;
}

/* Deterministic structural fingerprint of a laid-out tree. */
static uint64_t tree_checksum(milotic_ctx_t *ctx, int32_t vw, int32_t vh) {
    uint64_t sum = 0;
    int i;

    milotic_tick(ctx, vw, vh, 1000000000ull);
    for (i = 0; i < ROWS; i++) {
        milotic_rect_t r;
        int32_t id = milotic_find(ctx, g_w.id_label[i], 0);
        if (id < 0) return 0;
        if (!milotic_get_node_rect(ctx, id, &r)) return 0;
        sum += (uint64_t)id + (uint64_t)(uint32_t)r.x + (uint64_t)(uint32_t)r.y +
               (uint64_t)(uint32_t)r.w + (uint64_t)(uint32_t)r.h;
    }
    return sum;
}

/* ============================================================================
 * 1. Parse — UIML document
 * ========================================================================== */

static int bench_parse_uiml(int scale, bench_result_t *r) {
    void *arena = NULL;
    milotic_ctx_t *ctx = bare_ctx_new(&arena);
    milotic_diagnostic_t diag;
    long iters = 300L * scale;
    uint64_t t0, ns, sum = 0;
    long i;

    if (!ctx) return 0;
    memset(&diag, 0, sizeof diag);

    /* Correctness gate: the workload must parse cleanly before timing it. */
    if (milotic_load_uiml(ctx, g_w.uiml.p, g_w.uiml.len, &diag) != MILOTIC_OK) {
        fprintf(stderr, "bench: parse-uiml workload rejected rc=%u line=%u col=%u\n",
                diag.error_code, diag.line, diag.column);
        free(arena);
        return 0;
    }

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        uint32_t rc = milotic_load_uiml(ctx, g_w.uiml.p, g_w.uiml.len, &diag);
        if (rc != MILOTIC_OK) {
            fprintf(stderr, "bench: parse-uiml failed at iter %ld rc=%u\n", i, rc);
            free(arena);
            return 0;
        }
    }
    ns = clock_ns() - t0;

    for (i = 0; i < ROWS; i++) {
        int32_t id = milotic_find(ctx, g_w.id_label[i], 0);
        if (id < 0) { free(arena); return 0; }
        sum += (uint64_t)id;
    }
    free(arena);

    r->name = "parse-uiml";
    r->detail = g_uiml_detail;
    r->rate_unit = "MB/s";
    r->units = (double)g_w.uiml.len;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 2. Parse — stylesheet (system.css + application layer)
 * ========================================================================== */

static int bench_parse_css(int scale, bench_result_t *r) {
    void *arena = NULL;
    milotic_ctx_t *ctx = bare_ctx_new(&arena);
    milotic_diagnostic_t diag;
    long iters = 300L * scale;
    uint64_t t0, ns, sum;
    long i;

    if (!ctx) return 0;
    memset(&diag, 0, sizeof diag);

    if (milotic_load_css(ctx, g_w.css.p, g_w.css.len, &diag) != MILOTIC_OK) {
        fprintf(stderr, "bench: parse-css workload rejected rc=%u line=%u col=%u\n",
                diag.error_code, diag.line, diag.column);
        free(arena);
        return 0;
    }

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        uint32_t rc = milotic_load_css(ctx, g_w.css.p, g_w.css.len, &diag);
        if (rc != MILOTIC_OK) {
            fprintf(stderr, "bench: parse-css failed at iter %ld rc=%u\n", i, rc);
            free(arena);
            return 0;
        }
    }
    ns = clock_ns() - t0;

    /* The last parse must still produce a stylesheet that lays the app out. */
    if (milotic_load_uiml(ctx, g_w.uiml.p, g_w.uiml.len, &diag) != MILOTIC_OK) {
        free(arena);
        return 0;
    }
    sum = tree_checksum(ctx, VW, VH);
    free(arena);
    if (sum == 0) return 0;

    r->name = "parse-css";
    r->detail = g_css_detail;
    r->rate_unit = "MB/s";
    r->units = (double)g_w.css.len;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 3. Style — branch and full-tree resolution
 * ========================================================================== */

static int measure_style(int scale, bench_result_t *r, int global) {
    app_t a;
    long iters = 400L * scale;
    uint64_t t0, ns, sum = 0;
    long i;
    int k;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        if (global) milotic_set_backdrop(a.ctx, (uint32_t)(i & 1));
        for (k = 0; k < 8; k++) {
            uint32_t checked = (uint32_t)(i & 1);
            if (milotic_set_checked(a.ctx, a.switches[k], checked) != MILOTIC_OK) {
                app_free(&a);
                return 0;
            }
        }
        sum += milotic_tick(a.ctx, a.vw, a.vh, a.clock);
        a.clock += FRAME_NS;
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = global ? "style-full" : "style";
    r->detail = global ? "8 switches + backdrop -> full CSS resolve" : "8 switch flips -> branch CSS resolve";
    r->rate_unit = "M/s";
    r->units = 1.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

static int bench_style(int scale, bench_result_t *r) {
    return measure_style(scale, r, 0);
}

static int bench_style_full(int scale, bench_result_t *r) {
    return measure_style(scale, r, 1);
}

/* ============================================================================
 * 4. Lookup — find, rect, id span & handle resolution
 * ========================================================================== */

static int bench_lookup(int scale, bench_result_t *r) {
    app_t a;
    long iters = 20000L * scale;
    uint64_t t0, ns, sum = 0;
    long i;
    int k;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        for (k = 0; k < 8; k++) {
            int idx = (int)((i * 8 + k) % ROWS);
            uint32_t slen = (k & 1) ? 0u : (uint32_t)strlen(g_w.id_label[idx]);
            int32_t id = milotic_find(a.ctx, g_w.id_label[idx], slen);
            milotic_rect_t rect;
            uint32_t idlen = 0;
            const char *pid;
            uint64_t handle;

            if (id != a.labels[idx]) { app_free(&a); return 0; }
            if (!milotic_get_node_rect(a.ctx, id, &rect)) { app_free(&a); return 0; }
            pid = milotic_get_id(a.ctx, id, &idlen);
            if (pid == NULL || idlen != strlen(g_w.id_label[idx])) { app_free(&a); return 0; }
            handle = milotic_node_handle(a.ctx, id);
            if (handle == 0 || milotic_resolve_handle(a.ctx, handle) != id) { app_free(&a); return 0; }

            sum += (uint64_t)id + (uint64_t)(uint32_t)rect.w + idlen;
        }
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = "lookup";
    r->detail = "find + rect + id + handle (32 ops/iter)";
    r->rate_unit = "M/s";
    r->units = 32.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 5. Mutation — widget text/value/class/state updates on the live tree
 * ========================================================================== */

static const char *ALT_TEXT[2] = { "Row AAA item", "Row BBB item" };
static const char *COUNT_TEXT[2] = { "Count: 0", "Count: 1" };

static int bench_mutation(int scale, bench_result_t *r) {
    app_t a;
    long iters = 20000L * scale;
    uint64_t t0, ns, sum = 0;
    long i;
    int k;

    if (!app_init(&a, 1u << 20)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        for (k = 0; k < 4; k++) {
            int idx = (int)((i * 4 + k) % ROWS);
            uint32_t rc = milotic_set_text(a.ctx, a.labels[idx], ALT_TEXT[(int)((i + (long)k) & 1)], 12);
            if (rc != MILOTIC_OK) { app_free(&a); return 0; }
            sum += rc;
        }
        for (k = 0; k < 4; k++) {
            int idx = (int)((i * 4 + k) % ROWS);
            if (milotic_add_class(a.ctx, a.buttons[idx], "active", 0) != MILOTIC_OK) {
                app_free(&a);
                return 0;
            }
            if (milotic_remove_class(a.ctx, a.buttons[idx], "active", 0) != MILOTIC_OK) {
                app_free(&a);
                return 0;
            }
        }
        if (milotic_set_value(a.ctx, a.switches[i % ROWS], (int32_t)(i % 100)) != MILOTIC_OK) {
            app_free(&a);
            return 0;
        }
        if (milotic_set_disabled(a.ctx, a.buttons[(i + 1) % ROWS], (uint32_t)(i & 1)) != MILOTIC_OK) {
            app_free(&a);
            return 0;
        }
        sum += (uint64_t)(i & 1);
    }
    ns = clock_ns() - t0;

    /* The mutation workload must leave the tree intact and resolve cleanly. */
    if (milotic_set_checked(a.ctx, a.switches[0], 1) != MILOTIC_OK) { app_free(&a); return 0; }
    sum += milotic_tick(a.ctx, a.vw, a.vh, a.clock);
    if (milotic_paint(a.ctx, a.fb, a.vw, a.vh, a.vw) < 1) { app_free(&a); return 0; }
    app_free(&a);

    r->name = "mutation";
    r->detail = "text+class+value+state (14 ops/iter)";
    r->rate_unit = "M/s";
    r->units = 14.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 6. Mutation (tree) — dynamic child insertion & bulk removal
 * ========================================================================== */

static int bench_mutation_tree(int scale, bench_result_t *r) {
    static const char *DYN_UIML =
        "<window title=\"Dyn\" width=\"320\" height=\"240\">\n"
        "  <box id=\"dyn\" class=\"content-area spaced\"/>\n"
        "</window>\n";
    app_t a;
    milotic_node_spec_t specs[4];
    char dyn_ids[4][8];
    long iters = 4000L * scale;
    uint64_t t0, ns, sum = 0;
    long i;
    int k;

    if (!app_load_tree(&a, DYN_UIML, strlen(DYN_UIML), 4u << 20, 0)) return 0;

    for (k = 0; k < 4; k++) {
        snprintf(dyn_ids[k], sizeof dyn_ids[k], "dyn-%d", k);
        specs[k].id_ptr = dyn_ids[k];
        specs[k].id_len = 0;
        specs[k].classes = "row spaced";
        specs[k].classes_len = 0;
    }

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        for (k = 0; k < 4; k++) {
            int32_t id = milotic_add_styled_node(a.ctx, a.dyn_id, MILOTIC_TAG_LABEL, &specs[k]);
            if (id < 0) {
                fprintf(stderr, "bench: mutation-tree add failed at iter %ld\n", i);
                app_free(&a);
                return 0;
            }
            sum += (uint64_t)id;
        }
        if (milotic_clear_children(a.ctx, a.dyn_id) != MILOTIC_OK) { app_free(&a); return 0; }
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = "mutation-tree";
    r->detail = "4 add_styled_node + clear_children (5 ops/iter)";
    r->rate_unit = "M/s";
    r->units = 5.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 7. Layout — height-for-width relayout
 * ========================================================================== */

static int bench_layout(int scale, bench_result_t *r) {
    app_t a;
    long iters = 300L * scale;
    uint64_t t0, ns, sum = 0;
    long i;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        if (milotic_set_text(a.ctx, a.lbl_count, COUNT_TEXT[(int)((i + 1) & 1)], 8) != MILOTIC_OK) {
            app_free(&a);
            return 0;
        }
        sum += milotic_tick(a.ctx, a.vw, a.vh, a.clock);
        a.clock += FRAME_NS;
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = "layout";
    r->detail = g_app_detail;
    r->rate_unit = "M/s";
    r->units = 1.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 8. Layout — floating translation and viewport resize
 * ========================================================================== */

static int bench_translate(int scale, bench_result_t *r) {
    app_t a;
    const char *doc = "<window><overlay><box/><box id=\"dyn\" x=\"0\" y=\"0\" width=\"100\" height=\"40\">"
                      "<button id=\"target\">Tap</button></box></overlay></window>";
    if (!app_load_tree(&a, doc, strlen(doc), 0, 0)) return 0;
    int id = milotic_find(a.ctx, "target", 0);
    milotic_rect_t before, after;
    if (!milotic_get_node_rect(a.ctx, id, &before)) { app_free(&a); return 0; }
    long iters = 100000L * scale;
    uint64_t start = clock_ns();
    for (long i = 0; i < iters; ++i) {
        if (!milotic_set_node_pos(a.ctx, a.dyn_id, (int)(i % 100), 8)) { app_free(&a); return 0; }
        milotic_tick(a.ctx, VW, VH, a.clock++);
    }
    r->ns = clock_ns() - start;
    uint32_t full;
    int ok = milotic_get_node_rect(a.ctx, id, &after) && after.x == before.x + 99 && after.y == before.y + 8 &&
             milotic_dirty_rects(a.ctx, NULL, 0, &full) && !full;
    app_free(&a);
    if (!ok) return 0;
    r->name = "translate";
    r->detail = "floating parent + button, position and tick";
    r->rate_unit = "M/s";
    r->units = 1;
    r->iters = iters;
    r->checksum = after.x + after.y;
    return 1;
}

static int bench_layout_resize(int scale, bench_result_t *r) {
    app_t a;
    long iters = 200L * scale;
    uint64_t t0, ns, sum = 0;
    long i;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        int32_t w = (i & 1) ? VW : (VW + 1);
        sum += milotic_tick(a.ctx, w, a.vh, a.clock);
        a.clock += FRAME_NS;
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = "layout-resize";
    r->detail = g_app_detail;
    r->rate_unit = "M/s";
    r->units = 1.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 9. Input dispatch — pointer moves, click, wheel; every event polled
 * ========================================================================== */

static int bench_input(int scale, bench_result_t *r) {
    app_t a;
    long iters = 200L * scale;
    uint64_t t0, ns, sum = 0, events = 0, clicks = 0;
    milotic_rect_t br;
    long i;
    int k;

    if (!app_init(&a, 0)) return 0;

    /* Click target: center of the first row button. */
    if (!milotic_get_node_rect(a.ctx, a.buttons[0], &br)) { app_free(&a); return 0; }
    {
        int32_t cx = br.x + br.w / 2;
        int32_t cy = br.y + br.h / 2;

        t0 = clock_ns();
        for (i = 0; i < iters; i++) {
            milotic_event_t ev;
            for (k = 0; k < 12; k++) {
                int32_t px = 40 + (int32_t)((i * 37 + (long)k * 53) % (VW - 80));
                int32_t py = 60 + (int32_t)((i * 17 + (long)k * 29) % (VH - 120));
                milotic_pointer_move(a.ctx, px, py);
                while (milotic_poll_event(a.ctx, &ev)) {
                    events++;
                    sum += ev.kind;
                }
            }
            milotic_pointer_button(a.ctx, cx, cy, MILOTIC_BTN_PRIMARY, 1);
            while (milotic_poll_event(a.ctx, &ev)) { events++; sum += ev.kind; }
            milotic_pointer_button(a.ctx, cx, cy, MILOTIC_BTN_PRIMARY, 0);
            while (milotic_poll_event(a.ctx, &ev)) {
                events++;
                sum += ev.kind;
                if (ev.kind == MILOTIC_EVENT_CLICK) clicks++;
            }
            milotic_scroll(a.ctx, cx, cy, 0, -MILOTIC_SCROLL_NOTCH_UNITS);
            while (milotic_poll_event(a.ctx, &ev)) { events++; sum += ev.kind; }
        }
        ns = clock_ns() - t0;
    }
    app_free(&a);

    if (clicks == 0 || events == 0) {
        fprintf(stderr, "bench: input dispatch produced no events (clicks=%llu events=%llu)\n",
                (unsigned long long)clicks, (unsigned long long)events);
        g_fail++;
        return 0;
    }

    r->name = "input";
    r->detail = "12 move + press/release + wheel, all events polled (15 calls/iter)";
    r->rate_unit = "M/s";
    r->units = 15.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum ^ (events << 32);
    return 1;
}

/* ============================================================================
 * 10. Idle — no-op tick, damage query & event poll (0% CPU steady state)
 * ========================================================================== */

static int bench_idle(int scale, bench_result_t *r) {
    app_t a;
    long iters = 100000L * scale;
    uint64_t t0, ns, sum = 0, first_flags = 0;
    long i;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        milotic_rect_t rects[MAX_DIRTY];
        milotic_event_t ev;
        uint32_t full = 0;
        uint32_t flags = milotic_tick(a.ctx, a.vw, a.vh, a.clock);
        uint32_t nrects = milotic_dirty_rects(a.ctx, rects, MAX_DIRTY, &full);
        uint32_t evs = 0;

        a.clock += FRAME_NS;
        while (milotic_poll_event(a.ctx, &ev)) evs++;
        sum += (uint64_t)(flags & 0xFFu) + nrects + full + evs;
        if (i == 0) first_flags = flags;
    }
    ns = clock_ns() - t0;
    app_free(&a);

    REQUIRE(first_flags == 0, "idle tick requests no redraw/animation/cursor change");
    REQUIRE(sum == 0, "idle loop produces no damage, flags or events");

    r->name = "idle";
    r->detail = "tick + damage query + poll, no work pending";
    r->rate_unit = "M/s";
    r->units = 1.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 11. Paint — dirty-rect incremental frame (mutation -> tick -> paint)
 * ========================================================================== */

static int bench_frame_dirty(int scale, bench_result_t *r) {
    app_t a;
    long iters = 200L * scale;
    uint64_t t0, ns, sum = 0;
    long i;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        milotic_rect_t rects[MAX_DIRTY];
        uint32_t full = 0;
        uint32_t nrects;
        uint32_t flags;
        uint32_t painted;

        if (milotic_set_text(a.ctx, a.lbl_count, COUNT_TEXT[(int)((i + 1) & 1)], 8) != MILOTIC_OK) {
            app_free(&a);
            return 0;
        }
        flags = milotic_tick(a.ctx, a.vw, a.vh, a.clock);
        a.clock += FRAME_NS;
        nrects = milotic_dirty_rects(a.ctx, rects, MAX_DIRTY, &full);
        if (full != 0 || nrects == 0) {
            fprintf(stderr, "bench: dirty frame did not stay incremental (full=%u rects=%u)\n",
                    full, nrects);
            app_free(&a);
            g_fail++;
            return 0;
        }
        painted = milotic_paint(a.ctx, a.fb, a.vw, a.vh, a.vw);
        if (painted == 0) { app_free(&a); return 0; }
        sum += (uint64_t)flags + painted + nrects;
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = "frame-dirty";
    r->detail = "text change -> tick -> dirty-rect paint";
    r->rate_unit = "M/s";
    r->units = 1.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 12. Paint — idle repaint (no damage -> engine full-frame fallback)
 * ========================================================================== */

static int bench_paint_idle(int scale, bench_result_t *r) {
    app_t a;
    long iters = 40L * scale;
    uint64_t t0, ns, sum = 0;
    long i;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        uint32_t painted;
        milotic_tick(a.ctx, a.vw, a.vh, a.clock);
        a.clock += FRAME_NS;
        painted = milotic_paint(a.ctx, a.fb, a.vw, a.vh, a.vw);
        if (painted == 0) { app_free(&a); return 0; }
        sum += painted;
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = "paint-idle";
    r->detail = "idle tick + paint with zero damage (full-frame fallback)";
    r->rate_unit = "M/s";
    r->units = 1.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * 13. Paint — full-frame composite (preserve-background host path)
 * ========================================================================== */

static int bench_paint_full(int scale, bench_result_t *r) {
    app_t a;
    long iters = 40L * scale;
    uint64_t t0, ns, sum = 0;
    long i;

    if (!app_init(&a, 0)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        uint32_t painted = milotic_paint_over(a.ctx, a.fb, a.vw, a.vh, a.vw);
        if (painted == 0) { app_free(&a); return 0; }
        sum += painted;
    }
    ns = clock_ns() - t0;
    app_free(&a);

    r->name = "paint-full";
    r->detail = "milotic_paint_over full-frame composite";
    r->rate_unit = "M/s";
    r->units = 1.0;
    r->iters = iters;
    r->ns = ns;
    r->checksum = sum;
    return 1;
}

/* ============================================================================
 * Driver
 * ========================================================================== */

static int measure_layer(int scale, bench_result_t *r, int composite) {
    void *arena = NULL;
    milotic_ctx_t *ctx = bare_ctx_new(&arena);
    milotic_rect_t damage;
    uint32_t *layer = malloc(VW * VH * sizeof *layer);
    uint32_t *scene = calloc(VW * VH, sizeof *scene);
    long iters = (composite ? 100L : 100000L) * scale;
    int ok = ctx && layer && scene && !milotic_load_css(ctx, "window { background: none; } box { width: 120pt; height: 48pt; background: #2266dd80; }", 0, NULL)
          && !milotic_load_uiml(ctx, "<window><box/></window>", 0, NULL);
    if (!ok) goto done;
    milotic_tick(ctx, VW, VH, 1);
    ok = milotic_paint_layer(ctx, layer, VW, VH, VW, &damage) == 1 && damage.w == VW;
    uint64_t start = clock_ns();
    for (long i = 0; ok && i < iters; ++i) {
        if (composite) ok = milotic_composite_layer(ctx, scene, VW, VH, VW);
        else ok = milotic_paint_layer(ctx, layer, VW, VH, VW, &damage) == 0;
    }
    r->ns = clock_ns() - start;
    r->name = composite ? "layer-composite" : "layer-idle";
    r->detail = composite ? "blend retained UI over host surface" : "unchanged UI, zero regions painted";
    r->rate_unit = "M/s";
    r->units = 1;
    r->iters = iters;
    r->checksum = composite ? scene[24*VW+60] : (uint32_t)damage.w;
    ok = ok && (composite ? r->checksum != 0 : r->checksum == 0);
done:
    free(arena); free(layer); free(scene);
    return ok;
}

static int bench_layer_idle(int scale, bench_result_t *r) { return measure_layer(scale, r, 0); }
static int bench_layer_composite(int scale, bench_result_t *r) { return measure_layer(scale, r, 1); }

typedef int (*bench_fn)(int scale, bench_result_t *r);

/* name -> runner; kept in one table so BENCH_ONLY can filter before running. */
typedef struct bench_entry {
    const char *name;
    bench_fn    fn;
} bench_entry_t;

static const bench_entry_t BENCHES[] = {
    { "parse-uiml", bench_parse_uiml },
    { "parse-css", bench_parse_css },
    { "style", bench_style },
    { "style-full", bench_style_full },
    { "lookup", bench_lookup },
    { "mutation", bench_mutation },
    { "mutation-tree", bench_mutation_tree },
    { "layout", bench_layout },
    { "layout-resize", bench_layout_resize },
    { "translate", bench_translate },
    { "input", bench_input },
    { "idle", bench_idle },
    { "frame-dirty", bench_frame_dirty },
    { "paint-idle", bench_paint_idle },
    { "layer-idle", bench_layer_idle },
    { "layer-composite", bench_layer_composite },
    { "paint-full", bench_paint_full }
};

static long parse_scale(const char *s) {
    char *end = NULL;
    long v;
    if (!s || !s[0]) return 1;
    v = strtol(s, &end, 10);
    if (end == s || *end || v < 1 || v > INT_MAX || v > LONG_MAX / 100000L) {
        fprintf(stderr, "bench: invalid scale '%s' (expected a positive integer)\n", s);
        exit(2);
    }
    return v;
}

int main(int argc, char **argv) {
    long scale = parse_scale(argc > 1 ? argv[1] : getenv("BENCH_SCALE"));
    size_t i;
    int ran = 0;

    build_workload();
    snprintf(g_uiml_detail, sizeof g_uiml_detail, "%zu B uiml, %d rows",
             g_w.uiml.len, ROWS);
    snprintf(g_css_detail, sizeof g_css_detail, "%zu B css (%zu B system + %zu B app)",
             g_w.css.len, g_w.css_default_len, g_w.css_app_len);
    snprintf(g_app_detail, sizeof g_app_detail, "%dx%d px, %d rows, %zu B uiml, %zu B css",
             VW, VH, ROWS, g_w.uiml.len, g_w.css.len);

    printf("Milotic C benchmark suite (scale=%ld, viewport=%dx%d, rows=%d, %zu B uiml, %zu B css)\n",
           scale, VW, VH, ROWS, g_w.uiml.len, g_w.css.len);
    printf("  %-17s %7s %9s %11s %12s  %-16s  %s\n",
           "bench", "iters", "ms", "ns/op", "rate", "checksum", "workload");

    for (i = 0; i < sizeof(BENCHES) / sizeof(BENCHES[0]); i++) {
        bench_result_t res;

        if (!should_run(BENCHES[i].name)) continue;
        memset(&res, 0, sizeof res);
        res.name = BENCHES[i].name;
        if (!BENCHES[i].fn((int)scale, &res)) {
            fprintf(stderr, "[FAIL] %s\n", res.name);
            return 1;
        }
        print_row(&res);
        ran++;
    }

    if (g_fail != 0 || ran == 0) {
        fprintf(stderr, "[FAIL] bench suite: %d failure(s), %d benchmark(s) ran\n", g_fail, ran);
        return 1;
    }
    printf("[PASS] bench suite: %d benchmark(s) verified\n", ran);
    return 0;
}
