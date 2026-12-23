#ifndef MILOTIC_TEST_HANDLER_PREFLIGHT_H
#define MILOTIC_TEST_HANDLER_PREFLIGHT_H

#include "milotic.h"
#include <stdio.h>
#include <string.h>

static const char *PREFLIGHT_UIML =
    "<window title=\"Preflight\" width=\"640\" height=\"400\">\n"
    "  <box class=\"content-area\">\n"
    "    <button id=\"go\" on-click=\"on_go\">Go</button>\n"
    "    <label id=\"lbl\">Init</label>\n"
    "  </box>\n"
    "</window>\n";

typedef struct {
    int32_t     (*eval)(void *ctx, const char *src);
    int32_t     (*pump)(void *ctx);
    const char *(*last_output)(const void *ctx, uint32_t *out_len);
    uint32_t    (*tick)(void *ctx, int32_t w, int32_t h, uint64_t now_ns);
    int32_t     err_handler;

    const char *noop_src;
    const char *noncallable_num_src;
    const char *noncallable_str_src;
    const char *noncallable_obj_src;
    int       (*extra_before_recovery)(void *ctx);
    const char *define_on_go_src;
    const char *assert_no_calls_src;
    const char *define_c_dyn_src;
    const char *set_script_dyn_src;
    const char *define_script_dyn_src;
    const char *break_script_dyn_str_src;
    const char *break_script_dyn_null_src;
    const char *restore_script_dyn_src;
} preflight_spec_t;

static int pf_output_has(const char *p, uint32_t len, const char *needle) {
    size_t nl = strlen(needle);
    if (!p || nl == 0 || (size_t)len < nl) return 0;
    for (size_t i = 0; i + nl <= (size_t)len; i++) {
        if (memcmp(p + i, needle, nl) == 0) return 1;
    }
    return 0;
}

static int pf_label_is(milotic_ctx_t *ui, int32_t lbl_id, const char *want) {
    uint32_t len = 0;
    const char *t = milotic_get_text(ui, lbl_id, &len);
    size_t wl = strlen(want);
    return t != NULL && len == wl && memcmp(t, want, wl) == 0;
}

static uint32_t pf_click_node(milotic_ctx_t *ui, int32_t node_id) {
    milotic_rect_t r = {0};
    if (milotic_get_node_rect(ui, node_id, &r) != 1 || r.w <= 0 || r.h <= 0) return MILOTIC_EVENT_NONE;
    int32_t x = r.x + r.w / 2;
    int32_t y = r.y + r.h / 2;
    milotic_pointer_move(ui, x, y);
    milotic_pointer_button(ui, x, y, MILOTIC_BTN_PRIMARY, 1);
    return milotic_pointer_button(ui, x, y, MILOTIC_BTN_PRIMARY, 0);
}

static int pf_diag_names(const preflight_spec_t *s, const void *ctx, const char *name) {
    uint32_t len = 0;
    const char *out = s->last_output(ctx, &len);
    return out != NULL && len > 0 && pf_output_has(out, len, name);
}

#define PF_CHECK(cond, msg)                                                    \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "  [FAIL] %s (line %d)\n", (msg), __LINE__);       \
            return 0;                                                          \
        }                                                                      \
    } while (0)

static int run_handler_preflight_fixture(void *ctx, milotic_ctx_t *ui, const preflight_spec_t *s) {
    PF_CHECK(ctx != NULL && ui != NULL && s != NULL, "preflight fixture args");
    PF_CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "preflight css");
    PF_CHECK(milotic_load_uiml(ui, PREFLIGHT_UIML, 0, NULL) == MILOTIC_OK, "preflight uiml");
    s->tick(ctx, 640, 400, 1000000000ULL);

    int32_t go_id = milotic_find(ui, "go", 2);
    int32_t lbl_id = milotic_find(ui, "lbl", 3);
    PF_CHECK(go_id >= 0 && lbl_id >= 0, "preflight find nodes");
    milotic_rect_t gr = {0};
    PF_CHECK(milotic_get_node_rect(ui, go_id, &gr) == 1 && gr.w > 0 && gr.h > 0, "preflight go rect");

    /* Empty eval skips preflight; nonempty eval catches missing handler + diagnostic */
    PF_CHECK(s->eval(ctx, "") == 0, "empty eval skips preflight");
    PF_CHECK(s->eval(ctx, s->noop_src) == s->err_handler, "missing handler fails eval preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_go"), "missing handler diagnostic names on_go");

    /* Queue click before recovery: pump fails preflight without dropping event */
    PF_CHECK(pf_click_node(ui, go_id) == MILOTIC_EVENT_CLICK, "queue click before recovery");
    PF_CHECK(s->pump(ctx) == s->err_handler, "missing handler fails pump preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_go"), "pump diagnostic names on_go");
    PF_CHECK(s->pump(ctx) == s->err_handler, "pump remains blocked while unresolved");

    /* Non-callable global values fail preflight */
    PF_CHECK(s->eval(ctx, s->noncallable_num_src) == s->err_handler, "numeric handler fails preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_go"), "numeric diagnostic names on_go");
    PF_CHECK(s->eval(ctx, s->noncallable_str_src) == s->err_handler, "string handler fails preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_go"), "string diagnostic names on_go");
    PF_CHECK(s->eval(ctx, s->noncallable_obj_src) == s->err_handler, "object handler fails preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_go"), "object diagnostic names on_go");

    /* Runtime-specific pre-recovery checks */
    if (s->extra_before_recovery) {
        PF_CHECK(s->extra_before_recovery(ctx), "runtime-specific pre-recovery preflight checks");
    }

    /* Recovery: install callable without invocation, then pump delivers preserved click once */
    PF_CHECK(s->eval(ctx, s->define_on_go_src) == 0, "define callable on_go recovers preflight");
    PF_CHECK(pf_label_is(ui, lbl_id, "Init"), "preflight did not mutate label before pump");
    PF_CHECK(s->eval(ctx, s->assert_no_calls_src) == 0, "preflight never invokes callable handler");
    PF_CHECK(s->pump(ctx) == 0, "pump succeeds after recovery");
    PF_CHECK(pf_label_is(ui, lbl_id, "OK:go:1"), "preserved click dispatched once after recovery");

    /* Dynamic replacement via C milotic_set_handler -> caught before pump -> recovered */
    PF_CHECK(milotic_set_handler(ui, go_id, MILOTIC_HANDLER_CLICK, "on_c_dyn", 0) == MILOTIC_OK,
             "C dynamic handler swap");
    PF_CHECK(s->pump(ctx) == s->err_handler, "C dynamic missing handler fails pump preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_c_dyn"), "C dynamic diagnostic names on_c_dyn");
    PF_CHECK(s->pump(ctx) == s->err_handler, "C dynamic pump remains blocked while unresolved");
    PF_CHECK(s->eval(ctx, s->define_c_dyn_src) == 0, "define on_c_dyn recovers preflight");
    PF_CHECK(pf_click_node(ui, go_id) == MILOTIC_EVENT_CLICK, "click for C dynamic handler");
    PF_CHECK(s->pump(ctx) == 0, "pump after C dynamic recovery");
    PF_CHECK(pf_label_is(ui, lbl_id, "CDYN:go"), "C dynamic handler dispatched");

    /* Dynamic replacement via script -> caught on eval -> recovered */
    PF_CHECK(s->eval(ctx, s->set_script_dyn_src) == s->err_handler,
             "script dynamic missing handler fails eval preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_s_dyn"), "script dynamic diagnostic names on_s_dyn");
    PF_CHECK(s->eval(ctx, s->define_script_dyn_src) == 0, "define on_s_dyn recovers preflight");
    PF_CHECK(pf_click_node(ui, go_id) == MILOTIC_EVENT_CLICK, "click for script dynamic handler");
    PF_CHECK(s->pump(ctx) == 0, "pump after script dynamic recovery");
    PF_CHECK(pf_label_is(ui, lbl_id, "SDYN:go"), "script dynamic handler dispatched");

    /* Dynamic global replacement on same UIML revision: callable -> non-callable -> callable */
    PF_CHECK(s->eval(ctx, s->break_script_dyn_str_src) == s->err_handler,
             "replacing global callable with string fails preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_s_dyn"), "string replacement diagnostic names on_s_dyn");
    PF_CHECK(s->eval(ctx, s->break_script_dyn_null_src) == s->err_handler,
             "clearing global callable fails preflight");
    PF_CHECK(pf_diag_names(s, ctx, "on_s_dyn"), "cleared handler diagnostic names on_s_dyn");
    PF_CHECK(s->eval(ctx, s->restore_script_dyn_src) == 0, "restoring global callable recovers preflight");
    PF_CHECK(pf_click_node(ui, go_id) == MILOTIC_EVENT_CLICK, "click for restored handler");
    PF_CHECK(s->pump(ctx) == 0, "pump after global callable recovery");
    PF_CHECK(pf_label_is(ui, lbl_id, "REC:go"), "restored global handler dispatched");

    PF_CHECK(pf_click_node(ui, go_id) == MILOTIC_EVENT_CLICK, "click after callback removed itself");
    PF_CHECK(s->pump(ctx) == s->err_handler, "callback mutation invalidates queued handler");
    PF_CHECK(pf_diag_names(s, ctx, "on_s_dyn"), "callback replacement diagnostic");
    PF_CHECK(s->eval(ctx, s->define_script_dyn_src) == 0, "repair callback replacement");
    PF_CHECK(s->pump(ctx) == 0 && pf_label_is(ui, lbl_id, "SDYN:go"), "retry preserved event");

    /* C-side dynamic swap back to an already-resolved callable handler */
    PF_CHECK(milotic_set_handler(ui, go_id, MILOTIC_HANDLER_CLICK, "on_c_dyn", 0) == MILOTIC_OK,
             "C restore existing callable handler");
    PF_CHECK(pf_click_node(ui, go_id) == MILOTIC_EVENT_CLICK, "click for C restored handler");
    PF_CHECK(s->pump(ctx) == 0, "pump after C restore");
    PF_CHECK(pf_label_is(ui, lbl_id, "CDYN:go"), "C restored handler dispatched");

    /* Empty eval still skips preflight after active handlers */
    PF_CHECK(s->eval(ctx, "") == 0, "empty eval skips preflight after recovery");
    return 1;
}

#endif /* MILOTIC_TEST_HANDLER_PREFLIGHT_H */
