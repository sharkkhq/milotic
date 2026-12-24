/* Caller-owned keyed log provider. No model pointers are retained by the UI. */
#ifndef MILOTIC_VIRTUAL_H
#define MILOTIC_VIRTUAL_H

#include "milotic.h"
#include "milotic_height_index.h"

typedef struct milotic_provider {
    void *data;
    /* Positive height in logical points. Called for new records and on rewrap. */
    int32_t (*measure)(void *data, int32_t index, int32_t width);
    /* Return zero on success. Fields must survive until refresh returns. */
    uint32_t (*read)(void *data, int32_t index, milotic_row_t *row);
} milotic_provider_t;

typedef struct milotic_virtual {
    milotic_heights_t heights;
    milotic_row_t *rows;
    int32_t *offsets; /* room + 1 entries */
    int32_t room, overscan, follow_tail;
    int32_t first, live, width, height;
    int32_t pending, anchor, intra, tail, target_count, target_trim;
} milotic_virtual_t;

static inline uint32_t milotic_virtual_init(milotic_virtual_t *v, int32_t *bit, int32_t capacity,
        milotic_row_t *rows, int32_t *offsets, int32_t room, int32_t overscan) {
    if (!v || !rows || !offsets || room <= 0 || overscan < 0) return MILOTIC_ERR_INVALID_ARG;
    v->first = v->live = v->width = v->height = 0;
    v->pending = v->follow_tail = 0;
    if (milotic_heights_init(&v->heights, bit, capacity)) return MILOTIC_ERR_INVALID_ARG;
    v->rows = rows;
    v->offsets = offsets;
    v->room = room;
    v->overscan = overscan;
    return MILOTIC_OK;
}

/* Model edits are prefix removal followed by append; surviving keys stay in order.
 * Pass refresh_fields for changes to existing values, remeasure for height changes.
 * On provider, arena or scratch failure retry the same transition before more edits. */
static inline uint32_t milotic_virtual_refresh(milotic_virtual_t *v, milotic_ctx_t *ctx, int32_t id,
        const milotic_ctx_t *tpl, const milotic_provider_t *p, int32_t count, int32_t trimmed,
        int32_t width, int32_t height, int refresh_fields, int remeasure, milotic_diagnostic_t *diag) {
    if (!v || !ctx || !tpl || !p || !p->measure || !p->read || width <= 0 || height <= 0 ||
        count < 0 || trimmed < 0 || v->overscan < 0 || !milotic_heights_valid(&v->heights) ||
        count > v->heights.capacity || !milotic_node_handle(ctx, id)) return MILOTIC_ERR_INVALID_ARG;
    milotic_heights_t *h = &v->heights;
    int32_t y = milotic_get_scroll_y(ctx, id);
    int changed = v->pending || trimmed || count != h->count || width != v->width || height != v->height || remeasure;
    if (v->pending) {
        if (count != v->target_count || trimmed != v->target_trim || width != v->width || height != v->height)
            return MILOTIC_ERR_INVALID_ARG;
    } else if (changed) {
        if (trimmed > h->count || count < h->count - trimmed) return MILOTIC_ERR_INVALID_ARG;
        int32_t old_extent = milotic_heights_prefix(h, h->count);
        int32_t at = milotic_heights_at(h, y);
        v->tail = y == INT32_MAX || (v->follow_tail && y >= old_extent - v->height);
        v->anchor = at < trimmed ? 0 : at - trimmed;
        v->intra = at < trimmed ? 0 : y - milotic_heights_prefix(h, at);
        v->target_count = count;
        v->target_trim = trimmed;
        v->pending = 1;
        if (milotic_heights_trim(h, width != v->width || remeasure ? h->count : trimmed)) return MILOTIC_ERR_INVALID_ARG;
        v->width = width;
        v->height = height;
    }
    while (h->count < count) {
        int32_t size = p->measure(p->data, h->count, width);
        if (size <= 0 || milotic_heights_push(h, size)) return MILOTIC_ERR_INVALID_ARG;
    }
    int32_t extent = milotic_heights_prefix(h, count);
    int32_t bottom = extent > height ? extent - height : 0;
    if (changed) {
        if (v->tail || v->anchor >= count) y = bottom;
        else {
            int32_t top = milotic_heights_prefix(h, v->anchor);
            int32_t last = milotic_heights_prefix(h, v->anchor + 1) - 1;
            y = v->intra > last - top ? last : top + v->intra;
        }
    }
    if (y > bottom) y = bottom;
    int32_t first = milotic_heights_at(h, y);
    int32_t end = y >= bottom ? count : milotic_heights_at(h, y + height - 1) + 1;
    first = first > v->overscan ? first - v->overscan : 0;
    end += v->overscan < count - end ? v->overscan : count - end;
    int32_t live = end - first;
    if (live > v->room) return MILOTIC_ERR_MAX_NODES;
    if (!changed && !refresh_fields && first == v->first && live == v->live) return MILOTIC_OK;
    for (int32_t i = 0; i < live; ++i) {
        uint32_t rc = p->read(p->data, first + i, &v->rows[i]);
        if (rc) return rc;
        v->offsets[i] = milotic_heights_prefix(h, first + i);
    }
    v->offsets[live] = milotic_heights_prefix(h, end);
    milotic_virtual_window_t win = {v->rows, v->offsets, (uint32_t)live, extent, y};
    uint32_t rc = milotic_virtual_window(ctx, id, tpl, &win, diag);
    if (rc) return rc;
    v->first = first;
    v->live = live;
    v->pending = 0;
    return MILOTIC_OK;
}
#endif
