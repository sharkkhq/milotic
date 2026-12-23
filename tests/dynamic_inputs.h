#ifndef MILOTIC_TEST_DYNAMIC_INPUTS_H
#define MILOTIC_TEST_DYNAMIC_INPUTS_H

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

#endif
