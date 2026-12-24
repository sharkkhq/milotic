/* ============================================================================
 * include/milotic_height_index.h — Header-Only Circular Fenwick Height Index
 *
 * Fixed-capacity ring of non-negative row heights with an O(log capacity)
 * Fenwick tree over the slot ring. Trimmed slots are cleared from the tree, so
 * the tree holds only active heights and prefix/at queries may cross the wrap
 * point. Totals up to and including INT32_MAX are exact; pushes that would
 * exceed INT32_MAX or the slot capacity fail without modifying the index.
 *
 * Freestanding: zero libc calls, zero OS syscalls, zero global mutable state.
 * License: MIT
 * ============================================================================ */

#ifndef MILOTIC_HEIGHT_INDEX_H
#define MILOTIC_HEIGHT_INDEX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    MILOTIC_HEIGHTS_OK           = 0,
    MILOTIC_HEIGHTS_ERR_INVALID  = -1,
    MILOTIC_HEIGHTS_ERR_FULL     = -2,
    MILOTIC_HEIGHTS_ERR_OVERFLOW = -3
};

typedef struct milotic_heights {
    int32_t *bit;      /* capacity int32 slots, 1-based Fenwick stored at [i-1] */
    int32_t capacity;  /* maximum active heights */
    int32_t head;      /* ring slot of the first active height */
    int32_t count;     /* number of active heights */
} milotic_heights_t;

static inline int milotic_heights_valid(const milotic_heights_t *h) {
    if (h == 0 || h->bit == 0) return 0;
    if (h->capacity <= 0) return 0;
    if (h->head < 0 || h->head >= h->capacity) return 0;
    if (h->count < 0 || h->count > h->capacity) return 0;
    return 1;
}

/* Sum of absolute slots [0, n). */
static inline int64_t milotic_heights_sum_slots(const milotic_heights_t *h, int32_t n) {
    int64_t sum = 0;
    int32_t i = n;
    while (i > 0) {
        sum += (int64_t)h->bit[i - 1];
        i -= i & -i;
    }
    return sum;
}

static inline void milotic_heights_add_slot(milotic_heights_t *h, int32_t pos, int32_t delta) {
    int32_t i = pos + 1;
    while (i <= h->capacity) {
        int64_t next = (int64_t)h->bit[i - 1] + (int64_t)delta;
        h->bit[i - 1] = (int32_t)next;
        int64_t step = (int64_t)i + (int64_t)(i & -i);
        if (step > (int64_t)h->capacity) break;
        i = (int32_t)step;
    }
}

static inline int64_t milotic_heights_slot_value(const milotic_heights_t *h, int32_t pos) {
    return milotic_heights_sum_slots(h, pos + 1) - milotic_heights_sum_slots(h, pos);
}

/* Smallest 0-based slot whose absolute prefix sum exceeds target.
 * Requires 0 <= target < absolute total. */
static inline int32_t milotic_heights_select_slot(const milotic_heights_t *h, int64_t target) {
    int32_t step = 1;
    while (step <= h->capacity / 2) step *= 2;
    int32_t pos = 0;
    int64_t acc = 0;
    while (step > 0) {
        int32_t next = pos + step;
        if (next <= h->capacity) {
            int64_t value = acc + (int64_t)h->bit[next - 1];
            if (value <= target) {
                pos = next;
                acc = value;
            }
        }
        step >>= 1;
    }
    return pos;
}

/* Zero capacity slots and bind them to h. Returns 0 on success, negative on
 * a null pointer or non-positive capacity. */
static inline int32_t milotic_heights_init(milotic_heights_t *h, int32_t *bit, int32_t capacity) {
    if (h == 0) return MILOTIC_HEIGHTS_ERR_INVALID;
    h->bit = 0;
    h->capacity = 0;
    h->head = 0;
    h->count = 0;
    if (bit == 0 || capacity <= 0) return MILOTIC_HEIGHTS_ERR_INVALID;
    for (int32_t i = 0; i < capacity; i++) bit[i] = 0;
    h->bit = bit;
    h->capacity = capacity;
    return MILOTIC_HEIGHTS_OK;
}

/* Append a non-negative height. Fails (leaving the index unchanged) when the
 * ring is full, height is negative, or total + height would exceed INT32_MAX. */
static inline int32_t milotic_heights_push(milotic_heights_t *h, int32_t height) {
    if (!milotic_heights_valid(h)) return MILOTIC_HEIGHTS_ERR_INVALID;
    if (height < 0) return MILOTIC_HEIGHTS_ERR_INVALID;
    if (h->count >= h->capacity) return MILOTIC_HEIGHTS_ERR_FULL;
    int64_t total = milotic_heights_sum_slots(h, h->capacity);
    if ((int64_t)height > (int64_t)2147483647 - total) return MILOTIC_HEIGHTS_ERR_OVERFLOW;
    int64_t pos = (int64_t)h->head + (int64_t)h->count;
    if (pos >= (int64_t)h->capacity) pos -= (int64_t)h->capacity;
    milotic_heights_add_slot(h, (int32_t)pos, height);
    h->count++;
    return MILOTIC_HEIGHTS_OK;
}

/* Remove the first n active heights. n must satisfy 0 <= n <= count. */
static inline int32_t milotic_heights_trim(milotic_heights_t *h, int32_t n) {
    if (!milotic_heights_valid(h)) return MILOTIC_HEIGHTS_ERR_INVALID;
    if (n < 0 || n > h->count) return MILOTIC_HEIGHTS_ERR_INVALID;
    if (n == 0) return MILOTIC_HEIGHTS_OK;
    if (n == h->count && n >= h->capacity / 2) {
        for (int32_t i = 0; i < h->capacity; i++) h->bit[i] = 0;
        h->head = 0;
        h->count = 0;
        return MILOTIC_HEIGHTS_OK;
    }
    for (int32_t k = 0; k < n; k++) {
        int32_t pos = h->head;
        int64_t value = milotic_heights_slot_value(h, pos);
        if (value != 0) milotic_heights_add_slot(h, pos, (int32_t)(-value));
        h->head++;
        if (h->head >= h->capacity) h->head = 0;
    }
    h->count -= n;
    if (!h->count) h->head = 0;
    return MILOTIC_HEIGHTS_OK;
}

/* Sum of the first n active heights; n is clamped to [0, count]. */
static inline int32_t milotic_heights_prefix(const milotic_heights_t *h, int32_t n) {
    if (!milotic_heights_valid(h) || n <= 0) return 0;
    if (n >= h->count) return (int32_t)milotic_heights_sum_slots(h, h->capacity);
    int64_t start = (int64_t)h->head;
    int64_t end = start + (int64_t)n;
    int64_t sum;
    if (end <= (int64_t)h->capacity) {
        sum = milotic_heights_sum_slots(h, (int32_t)end)
            - milotic_heights_sum_slots(h, (int32_t)start);
    } else {
        sum = (milotic_heights_sum_slots(h, h->capacity)
               - milotic_heights_sum_slots(h, (int32_t)start))
            + milotic_heights_sum_slots(h, (int32_t)(end - (int64_t)h->capacity));
    }
    return (int32_t)sum;
}

/* Index of the active height containing offset y, or count when y is at or
 * beyond the total (including all-zero heights). Negative y returns 0. */
static inline int32_t milotic_heights_at(const milotic_heights_t *h, int32_t y) {
    if (!milotic_heights_valid(h) || y < 0) return 0;
    if (h->count == 0) return 0;
    int64_t total = milotic_heights_sum_slots(h, h->capacity);
    if ((int64_t)y >= total) return h->count;
    int64_t before_head = milotic_heights_sum_slots(h, h->head);
    int64_t first_span = total - before_head;
    if ((int64_t)y < first_span) {
        int32_t slot = milotic_heights_select_slot(h, before_head + (int64_t)y);
        int32_t idx = slot - h->head;
        if (idx < 0) idx = 0;
        if (idx >= h->count) return h->count;
        return idx;
    }
    int32_t slot = milotic_heights_select_slot(h, (int64_t)y - first_span);
    int64_t idx = (int64_t)(h->capacity - h->head) + (int64_t)slot;
    if (idx < 0) return 0;
    if (idx >= (int64_t)h->count) return h->count;
    return (int32_t)idx;
}

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_HEIGHT_INDEX_H */
