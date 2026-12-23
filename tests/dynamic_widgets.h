#ifndef MILOTIC_TEST_DYNAMIC_WIDGETS_H
#define MILOTIC_TEST_DYNAMIC_WIDGETS_H

#include "milotic.h"
#include <string.h>

static int load_input_fixture(milotic_ctx_t *ui) {
    const char *css = "text-field { width: 101pt; } search-field { width: 102pt; }"
        "check-box { width: 103pt; } radio-button { width: 104pt; } spin-button { width: 105pt; }"
        "label { width: 106pt; }";
    return milotic_load_css(ui, css, 0, NULL) == MILOTIC_OK &&
        milotic_load_uiml(ui, "<window><box id=\"input-list\"/></window>", 0, NULL) == MILOTIC_OK;
}

static int dynamic_inputs_match(milotic_ctx_t *ui, const char *first) {
    if (milotic_find(ui, first, 0) != 2 || milotic_find(ui, "in-bad", 0) >= 0 ||
        milotic_find(ui, "in-bad-num", 0) >= 0 || milotic_find(ui, "in-bad-empty", 0) >= 0) return 0;
    milotic_tick(ui, 640, 400, 2000000000ULL);
    const struct { const char *id; int width; } expected[] = {
        {"in-def", 101}, {"in-text", 101}, {"in-search", 102}, {"in-check", 103},
        {"in-radio", 104}, {"in-num", 105}, {"in-pos", 101}, {"lbl-type-ignored", 106}
    };
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        milotic_rect_t rect;
        int32_t id = milotic_find(ui, expected[i].id, 0);
        if (!milotic_get_node_rect(ui, id, &rect) || rect.w != expected[i].width) return 0;
    }
    uint32_t len = 0;
    const char *text = milotic_get_text(ui, milotic_find(ui, "in-def", 0), &len);
    return text && len == 5 && !memcmp(text, "Hello", 5);
}

static int load_semantic_tag_fixture(milotic_ctx_t *ui) {
    const char *css =
        "#tag-list { width: 320pt; }\n"
        "#tag-inner { width: 177pt; }\n"
        "main { width: 201pt; }\n"
        "nav { width: 202pt; }\n"
        "section { width: 203pt; }\n"
        "aside { width: 204pt; }\n"
        "footer { width: 205pt; }\n";
    return milotic_load_css(ui, css, 0, NULL) == MILOTIC_OK &&
        milotic_load_uiml(ui, "<window><box id=\"tag-list\"/></window>", 0, NULL) == MILOTIC_OK;
}

static int semantic_tag_nodes_match(milotic_ctx_t *ui) {
    milotic_tick(ui, 640, 400, 2000000000ULL);
    if (milotic_find(ui, "tag-bad1", 0) >= 0 || milotic_find(ui, "tag-bad2", 0) >= 0) return 0;
    const struct { const char *id; int width; } expected[] = {
        {"tag-main", 201}, {"tag-nav", 202}, {"tag-section", 203}, {"tag-aside", 204},
        {"tag-footer", 205}, {"tag-nav-pos", 202}, {"tag-inner", 177}
    };
    int32_t ids[7];
    milotic_rect_t rects[7];
    for (size_t i = 0; i < 7; i++) {
        ids[i] = milotic_find(ui, expected[i].id, 0);
        if (ids[i] < 0 || !milotic_get_node_rect(ui, ids[i], &rects[i]) || rects[i].w != expected[i].width) return 0;
        for (size_t j = 0; j < i; j++) if (ids[i] == ids[j]) return 0;
    }
    /* Child added into the dynamic <section> must lay out inside its parent. */
    if (rects[6].y < rects[2].y || rects[6].y >= rects[2].y + rects[2].h) return 0;
    uint32_t tlen = 0;
    const char *text = milotic_get_text(ui, ids[6], &tlen);
    return text && tlen == 5 && memcmp(text, "Inner", 5) == 0;
}

static int load_class_list_fixture(milotic_ctx_t *ui) {
    const char *css =
        "#cls-list { width: 320pt; }\n"
        ".c01.c10 { width: 246pt; }\n"
        ".z01.z10 { width: 247pt; }\n";
    return milotic_load_css(ui, css, 0, NULL) == MILOTIC_OK &&
        milotic_load_uiml(ui, "<window><box id=\"cls-list\"/></window>", 0, NULL) == MILOTIC_OK;
}

static int class_list_nodes_match(milotic_ctx_t *ui) {
    milotic_tick(ui, 640, 400, 2000000000ULL);
    int32_t spec_id = milotic_find(ui, "cls-spec", 0);
    int32_t pos_id = milotic_find(ui, "cls-pos", 0);
    if (spec_id < 0 || pos_id < 0 || spec_id == pos_id) return 0;
    milotic_rect_t spec_rect, pos_rect;
    if (!milotic_get_node_rect(ui, spec_id, &spec_rect) || spec_rect.w != 246) return 0;
    if (!milotic_get_node_rect(ui, pos_id, &pos_rect) || pos_rect.w != 247) return 0;
    return 1;
}

static int set_reaction_inputs(milotic_ctx_t *ui) {
    milotic_value_t v = {.kind = MILOTIC_INT, .number = 4};
    if (milotic_state_set(ui, "qty", 0, &v)) return 0;
    v.number = 2;
    if (milotic_state_set(ui, "price", 0, &v)) return 0;
    v.number = 5;
    return milotic_state_set(ui, "price", 0, &v) == MILOTIC_OK;
}

static int reaction_outputs_match(milotic_ctx_t *ui) {
    milotic_value_t v;
    return !milotic_state_get(ui, "total", 0, &v) && v.kind == MILOTIC_INT && v.number == 20 &&
           !milotic_state_get(ui, "total_text", 0, &v) && v.kind == MILOTIC_STRING && v.len == 4 && !memcmp(v.text, "T=20", 4) &&
           !milotic_state_get(ui, "watch_runs", 0, &v) && v.kind == MILOTIC_INT && v.number == 1 &&
           !milotic_state_get(ui, "watch_seen", 0, &v) && v.kind == MILOTIC_INT && v.number == 5;
}

static const char *EVENT_UIML =
    "<window><box id=\"outer\" on-click=\"outside\"><button id=\"inner\" on-click=\"inside\">Go</button></box></window>";

static int ev_state_text(milotic_ctx_t *ui, const char *name, const char *expect) {
    milotic_value_t v;
    size_t n = strlen(expect);
    return milotic_state_get(ui, name, 0, &v) == 0 && v.kind == MILOTIC_STRING &&
           v.text != NULL && v.len == n && memcmp(v.text, expect, n) == 0;
}

static int ev_state_int(milotic_ctx_t *ui, const char *name, int32_t expect) {
    milotic_value_t v;
    return milotic_state_get(ui, name, 0, &v) == 0 && v.kind == MILOTIC_INT && v.number == expect;
}

static int ev_state_bool(milotic_ctx_t *ui, const char *name, int expect) {
    milotic_value_t v;
    return milotic_state_get(ui, name, 0, &v) == 0 && v.kind == MILOTIC_BOOL && v.number == expect;
}

#endif
