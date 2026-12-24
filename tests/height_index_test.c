/* ============================================================================
 * tests/height_index_test.c - Standalone Differential Tests for
 * include/milotic_height_index.h (circular Fenwick height index)
 *
 * Builds and runs with no Milotic libraries:
 *   cc -std=c99 -O2 -Wall -Wextra -Werror -I include \
 *      tests/height_index_test.c -o build/height_index_test
 *
 * Every operation is checked against a small independent ring-array
 * reference model, including the exact Fenwick bit array, prefix sums,
 * offset lookup, wrap behavior, trimming, overflow and invalid arguments.
 * Deterministic fixed seeds; no time, randomness or environment dependence.
 * ============================================================================ */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic_height_index.h"

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "  [FAIL] %s (line %d)\n", (msg), __LINE__); \
        g_fail++; \
        return; \
    } \
} while (0)

static void report_suite(const char *name) {
    printf("[PASS] %s\n", name);
    g_pass++;
}

#define REF_MAX 4096
#define I32_MAX ((int32_t)2147483647)
#define I32_MIN ((int32_t)(-2147483647 - 1))

typedef struct ref_heights {
    int32_t capacity;
    int32_t head;
    int32_t count;
    int32_t slots[REF_MAX];
} ref_heights_t;

typedef struct harness {
    milotic_heights_t h;
    int32_t bit[REF_MAX];
    ref_heights_t ref;
} harness_t;

static int32_t ref_sum_all(const ref_heights_t *r) {
    int64_t total = 0;
    for (int32_t i = 0; i < r->count; i++) {
        total += r->slots[(r->head + i) % r->capacity];
    }
    return (int32_t)total;
}

static int32_t ref_prefix(const ref_heights_t *r, int32_t n) {
    if (n <= 0) return 0;
    if (n > r->count) n = r->count;
    int64_t sum = 0;
    for (int32_t i = 0; i < n; i++) {
        sum += r->slots[(r->head + i) % r->capacity];
    }
    return (int32_t)sum;
}

static int32_t ref_at(const ref_heights_t *r, int32_t y) {
    if (y < 0 || r->count == 0) return 0;
    int64_t total = 0;
    for (int32_t i = 0; i < r->count; i++) {
        total += r->slots[(r->head + i) % r->capacity];
    }
    if ((int64_t)y >= total) return r->count;
    int64_t acc = 0;
    for (int32_t i = 0; i < r->count; i++) {
        acc += r->slots[(r->head + i) % r->capacity];
        if (acc > (int64_t)y) return i;
    }
    return r->count;
}

static int32_t ref_push(ref_heights_t *r, int32_t height) {
    if (height < 0) return MILOTIC_HEIGHTS_ERR_INVALID;
    if (r->count >= r->capacity) return MILOTIC_HEIGHTS_ERR_FULL;
    int64_t total = ref_sum_all(r);
    if ((int64_t)height > (int64_t)I32_MAX - total) return MILOTIC_HEIGHTS_ERR_OVERFLOW;
    r->slots[(r->head + r->count) % r->capacity] = height;
    r->count++;
    return MILOTIC_HEIGHTS_OK;
}

static int32_t ref_trim(ref_heights_t *r, int32_t n) {
    if (n < 0 || n > r->count) return MILOTIC_HEIGHTS_ERR_INVALID;
    if (n == 0) return MILOTIC_HEIGHTS_OK;
    if (n == r->count) {
        memset(r->slots, 0, sizeof(r->slots));
        r->head = 0;
        r->count = 0;
        return MILOTIC_HEIGHTS_OK;
    }
    for (int32_t k = 0; k < n; k++) {
        r->slots[r->head] = 0;
        r->head++;
        if (r->head >= r->capacity) r->head = 0;
    }
    r->count -= n;
    return MILOTIC_HEIGHTS_OK;
}

static void ref_bit(const ref_heights_t *r, int32_t *out) {
    for (int32_t i = 1; i <= r->capacity; i++) {
        int64_t sum = 0;
        int32_t start = i - (i & -i);
        for (int32_t j = start; j < i; j++) sum += r->slots[j];
        out[i - 1] = (int32_t)sum;
    }
}

static int harness_init(harness_t *t, int32_t capacity) {
    memset(t, 0, sizeof(*t));
    t->ref.capacity = capacity;
    int32_t rc = milotic_heights_init(&t->h, t->bit, capacity);
    if (rc != MILOTIC_HEIGHTS_OK) return 0;
    if (t->h.bit != t->bit || t->h.capacity != capacity || t->h.head != 0 || t->h.count != 0) return 0;
    int32_t expected[REF_MAX];
    ref_bit(&t->ref, expected);
    return memcmp(t->bit, expected, (size_t)capacity * sizeof(int32_t)) == 0;
}

/* Compare all observable state including exact Fenwick storage and
 * all prefix/at queries across and beyond the active range. */
static int harness_check(const harness_t *t) {
    if (!milotic_heights_valid(&t->h)) return 0;
    if (t->h.head != t->ref.head || t->h.count != t->ref.count || t->h.capacity != t->ref.capacity) return 0;
    int32_t expected[REF_MAX];
    ref_bit(&t->ref, expected);
    if (memcmp(t->bit, expected, (size_t)t->ref.capacity * sizeof(int32_t)) != 0) return 0;
    for (int32_t n = -2; n <= t->ref.count + 2; n++) {
        if (milotic_heights_prefix(&t->h, n) != ref_prefix(&t->ref, n)) return 0;
    }
    int64_t total = ref_sum_all(&t->ref);
    int64_t y_values[] = {-2, -1, 0, 1, 2, 3, 5, 11, 31, total - 1, total, total + 1};
    for (size_t k = 0; k < sizeof(y_values) / sizeof(y_values[0]); k++) {
        if (y_values[k] < (int64_t)I32_MIN || y_values[k] > (int64_t)I32_MAX) continue;
        int32_t y = (int32_t)y_values[k];
        if (milotic_heights_at(&t->h, y) != ref_at(&t->ref, y)) return 0;
    }
    /* Exhaustive at() sweep for small totals. */
    if (total >= 0 && total <= 128) {
        for (int32_t y = -1; y <= (int32_t)total + 2; y++) {
            if (milotic_heights_at(&t->h, y) != ref_at(&t->ref, y)) return 0;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------------- */
static void test_init_and_validation(void) {
    milotic_heights_t h;
    int32_t bit[10];

    memset(&h, 0x5A, sizeof(h));
    CHECK(milotic_heights_init(0, bit, 8) == MILOTIC_HEIGHTS_ERR_INVALID, "init null h");
    memset(&h, 0x5A, sizeof(h));
    CHECK(milotic_heights_init(&h, 0, 8) == MILOTIC_HEIGHTS_ERR_INVALID, "init null bit");
    CHECK(h.bit == 0 && h.capacity == 0 && h.head == 0 && h.count == 0, "failed init clears handle fields");
    memset(&h, 0x5A, sizeof(h));
    CHECK(milotic_heights_init(&h, bit, 0) == MILOTIC_HEIGHTS_ERR_INVALID, "init zero capacity");
    CHECK(h.bit == 0 && h.capacity == 0 && h.head == 0 && h.count == 0, "zero capacity clears handle fields");
    memset(&h, 0x5A, sizeof(h));
    CHECK(milotic_heights_init(&h, bit, -1) == MILOTIC_HEIGHTS_ERR_INVALID, "init negative capacity");
    CHECK(h.bit == 0 && h.capacity == 0 && h.head == 0 && h.count == 0, "negative capacity clears handle fields");

    for (int i = 0; i < 10; i++) bit[i] = 0x12345678;
    CHECK(milotic_heights_init(&h, bit, 0) == MILOTIC_HEIGHTS_ERR_INVALID, "failed init leaves caller storage untouched");
    CHECK(bit[0] == 0x12345678 && bit[7] == 0x12345678, "zero-capacity init does not clear bit");
    CHECK(milotic_heights_init(&h, bit, 8) == MILOTIC_HEIGHTS_OK, "init success");
    for (int i = 0; i < 8; i++) CHECK(bit[i] == 0, "init zeroes all capacity slots");
    CHECK(bit[8] == 0x12345678 && bit[9] == 0x12345678, "init does not write past capacity slots");
    CHECK(h.bit == bit && h.capacity == 8 && h.head == 0 && h.count == 0, "init field values");
    CHECK(milotic_heights_valid(&h), "valid initialized index");

    /* Predicate boundaries (all observable struct fields). */
    milotic_heights_t bad = h;
    bad.bit = 0;
    CHECK(!milotic_heights_valid(&bad), "invalid null bit");
    bad = h; bad.capacity = 0;
    CHECK(!milotic_heights_valid(&bad), "invalid zero capacity");
    bad = h; bad.capacity = -4;
    CHECK(!milotic_heights_valid(&bad), "invalid negative capacity");
    bad = h; bad.head = -1;
    CHECK(!milotic_heights_valid(&bad), "invalid negative head");
    bad = h; bad.head = 8;
    CHECK(!milotic_heights_valid(&bad), "invalid head == capacity");
    bad = h; bad.count = -1;
    CHECK(!milotic_heights_valid(&bad), "invalid negative count");
    bad = h; bad.count = 9;
    CHECK(!milotic_heights_valid(&bad), "invalid count > capacity");
    bad = h; bad.head = 7; bad.count = 1;
    CHECK(milotic_heights_valid(&bad), "valid head at last slot");
    CHECK(!milotic_heights_valid(0), "invalid null h predicate");

    /* Empty initialized index queries. */
    CHECK(milotic_heights_prefix(&h, 0) == 0 && milotic_heights_prefix(&h, 1) == 0, "empty prefix");
    CHECK(milotic_heights_at(&h, -1) == 0 && milotic_heights_at(&h, 0) == 0 && milotic_heights_at(&h, 99) == 0,
          "empty at returns 0");

    /* Invalid/uninitialized index operations are defensive. */
    milotic_heights_t zero;
    memset(&zero, 0, sizeof(zero));
    CHECK(milotic_heights_push(&zero, 1) == MILOTIC_HEIGHTS_ERR_INVALID, "push on invalid index");
    CHECK(milotic_heights_trim(&zero, 0) == MILOTIC_HEIGHTS_ERR_INVALID, "trim on invalid index");
    CHECK(milotic_heights_prefix(&zero, 1) == 0, "prefix on invalid index");
    CHECK(milotic_heights_at(&zero, 1) == 0, "at on invalid index");
    CHECK(milotic_heights_push(0, 1) == MILOTIC_HEIGHTS_ERR_INVALID, "push null index");
    CHECK(milotic_heights_trim(0, 0) == MILOTIC_HEIGHTS_ERR_INVALID, "trim null index");

    report_suite("H1. Init, struct field boundaries and invalid index handling");
}

static void test_basic_and_zero_heights(void) {
    harness_t t;
    CHECK(harness_init(&t, 8), "basic init");

    CHECK(milotic_heights_push(&t.h, 10) == MILOTIC_HEIGHTS_OK, "push 10");
    CHECK(ref_push(&t.ref, 10) == MILOTIC_HEIGHTS_OK, "ref push 10");
    CHECK(harness_check(&t), "state after 10");

    CHECK(milotic_heights_push(&t.h, 0) == MILOTIC_HEIGHTS_OK, "push zero");
    CHECK(ref_push(&t.ref, 0) == MILOTIC_HEIGHTS_OK, "ref push zero");
    CHECK(harness_check(&t), "state after zero");

    CHECK(milotic_heights_push(&t.h, 5) == MILOTIC_HEIGHTS_OK, "push 5");
    CHECK(ref_push(&t.ref, 5) == MILOTIC_HEIGHTS_OK, "ref push 5");
    CHECK(harness_check(&t), "state after 5");

    CHECK(milotic_heights_prefix(&t.h, 0) == 0, "prefix(0)");
    CHECK(milotic_heights_prefix(&t.h, 1) == 10, "prefix(1)");
    CHECK(milotic_heights_prefix(&t.h, 2) == 10, "prefix(2) includes zero");
    CHECK(milotic_heights_prefix(&t.h, 3) == 15, "prefix(3)");
    CHECK(milotic_heights_prefix(&t.h, 4) == 15, "prefix clamps to count");
    CHECK(milotic_heights_prefix(&t.h, -1) == 0, "negative prefix clamps to 0");
    CHECK(milotic_heights_prefix(&t.h, I32_MIN) == 0, "INT32_MIN prefix clamps to 0");
    CHECK(milotic_heights_prefix(&t.h, I32_MAX) == 15, "INT32_MAX prefix clamps to count");

    CHECK(milotic_heights_at(&t.h, -1) == 0, "negative at returns 0");
    CHECK(milotic_heights_at(&t.h, I32_MIN) == 0, "INT32_MIN at returns 0");
    CHECK(milotic_heights_at(&t.h, 0) == 0, "at first unit");
    CHECK(milotic_heights_at(&t.h, 9) == 0, "at last unit of first");
    CHECK(milotic_heights_at(&t.h, 10) == 2, "at skips zero-height middle");
    CHECK(milotic_heights_at(&t.h, 14) == 2, "at last unit of third");
    CHECK(milotic_heights_at(&t.h, 15) == 3, "at total returns count");
    CHECK(milotic_heights_at(&t.h, 16) == 3, "at beyond total returns count");
    CHECK(milotic_heights_at(&t.h, I32_MAX) == 3, "at INT32_MAX returns count");

    /* All-zero active rows: every non-negative offset is at/past total. */
    harness_t z;
    CHECK(harness_init(&z, 4), "zero init");
    for (int i = 0; i < 4; i++) {
        CHECK(milotic_heights_push(&z.h, 0) == MILOTIC_HEIGHTS_OK, "zero push");
        CHECK(ref_push(&z.ref, 0) == MILOTIC_HEIGHTS_OK, "ref zero push");
    }
    CHECK(harness_check(&z), "all-zero state");
    CHECK(milotic_heights_at(&z.h, -1) == 0, "all-zero negative at");
    CHECK(milotic_heights_at(&z.h, 0) == 4, "all-zero at 0 returns count");
    CHECK(milotic_heights_at(&z.h, 1) == 4, "all-zero beyond returns count");
    CHECK(milotic_heights_prefix(&z.h, 4) == 0, "all-zero total");

    report_suite("H2. Basic push/prefix/at, zero-height entries and clamp boundaries");
}

static void test_wrap_and_trim(void) {
    harness_t t;
    CHECK(harness_init(&t, 5), "wrap init");

    for (int i = 0; i < 5; i++) {
        CHECK(milotic_heights_push(&t.h, i + 1) == MILOTIC_HEIGHTS_OK, "fill ring");
        CHECK(ref_push(&t.ref, i + 1) == MILOTIC_HEIGHTS_OK, "ref fill ring");
    }
    CHECK(harness_check(&t), "full ring state");
    CHECK(milotic_heights_push(&t.h, 99) == MILOTIC_HEIGHTS_ERR_FULL, "push when full fails");
    CHECK(harness_check(&t), "full failure leaves state unchanged");
    CHECK(milotic_heights_push(&t.h, -1) == MILOTIC_HEIGHTS_ERR_INVALID, "negative height checked before full");
    CHECK(milotic_heights_push(&t.h, I32_MAX) == MILOTIC_HEIGHTS_ERR_FULL, "full checked before overflow");
    CHECK(harness_check(&t), "precedence failures leave state unchanged");
    CHECK(milotic_heights_trim(&t.h, 0) == MILOTIC_HEIGHTS_OK, "trim 0");
    CHECK(harness_check(&t), "trim 0 leaves state unchanged");
    CHECK(milotic_heights_trim(&t.h, 2) == MILOTIC_HEIGHTS_OK, "trim 2");
    CHECK(ref_trim(&t.ref, 2) == MILOTIC_HEIGHTS_OK, "ref trim 2");
    CHECK(t.h.head == 2 && t.h.count == 3, "head advanced and count reduced");
    CHECK(harness_check(&t), "state after trim 2");

    /* Push past the end: head remains 2, pushes occupy slots 0 and 1. */
    CHECK(milotic_heights_push(&t.h, 10) == MILOTIC_HEIGHTS_OK, "push wrapping slot 0");
    CHECK(ref_push(&t.ref, 10) == MILOTIC_HEIGHTS_OK, "ref push slot 0");
    CHECK(milotic_heights_push(&t.h, 20) == MILOTIC_HEIGHTS_OK, "push wrapping slot 1");
    CHECK(ref_push(&t.ref, 20) == MILOTIC_HEIGHTS_OK, "ref push slot 1");
    CHECK(t.h.head == 2 && t.h.count == 5, "wrapped ring full");
    CHECK(harness_check(&t), "wrapped full state");
    CHECK(milotic_heights_prefix(&t.h, 3) == 3 + 4 + 5, "prefix first span");
    CHECK(milotic_heights_prefix(&t.h, 4) == 3 + 4 + 5 + 10, "prefix crosses wrap");
    CHECK(milotic_heights_prefix(&t.h, 5) == 3 + 4 + 5 + 10 + 20, "prefix full wrapped");
    CHECK(milotic_heights_at(&t.h, 2) == 0, "at before first unit boundary");
    CHECK(milotic_heights_at(&t.h, 3) == 1, "at exact first boundary selects next");
    CHECK(milotic_heights_at(&t.h, 11) == 2, "at last unit before wrap");
    CHECK(milotic_heights_at(&t.h, 12) == 3, "at spans wrap point");
    CHECK(milotic_heights_at(&t.h, 13) == 3, "at wrapped second row");
    CHECK(milotic_heights_at(&t.h, 21) == 3, "at last unit of wrapped second row");
    CHECK(milotic_heights_at(&t.h, 22) == 4, "at last wrapped row starts");
    CHECK(milotic_heights_at(&t.h, 41) == 4, "at last wrapped unit");

    /* Trim across the wrap point repeatedly until full reset. */
    CHECK(milotic_heights_trim(&t.h, 3) == MILOTIC_HEIGHTS_OK, "trim across wrap");
    CHECK(ref_trim(&t.ref, 3) == MILOTIC_HEIGHTS_OK, "ref trim across wrap");
    CHECK(t.h.head == 0 && t.h.count == 2, "head wrapped to 0");
    CHECK(harness_check(&t), "state after wrapped trim");

    CHECK(milotic_heights_trim(&t.h, 2) == MILOTIC_HEIGHTS_OK, "trim all remaining");
    CHECK(ref_trim(&t.ref, 2) == MILOTIC_HEIGHTS_OK, "ref trim all");
    CHECK(t.h.head == 0 && t.h.count == 0, "trim all resets head/count");
    for (int i = 0; i < 5; i++) CHECK(t.bit[i] == 0, "trim all zeroes Fenwick slots");
    CHECK(harness_check(&t), "state after trim all");

    CHECK(milotic_heights_trim(&t.h, -1) == MILOTIC_HEIGHTS_ERR_INVALID, "negative trim rejected");
    CHECK(milotic_heights_trim(&t.h, 1) == MILOTIC_HEIGHTS_ERR_INVALID, "trim past count rejected");
    CHECK(harness_check(&t), "invalid trim leaves state unchanged");

    /* Non-power-of-two capacity wrap cycle with zero entries mixed in. */
    harness_t r;
    CHECK(harness_init(&r, 7), "cap 7 init");
    for (int op = 0; op < 120; op++) {
        if (r.h.count == r.h.capacity || (op % 5) == 4) {
            int32_t n = (op % (r.h.count + 1));
            CHECK(milotic_heights_trim(&r.h, n) == MILOTIC_HEIGHTS_OK, "cap 7 trim");
            CHECK(ref_trim(&r.ref, n) == MILOTIC_HEIGHTS_OK, "ref cap 7 trim");
        } else {
            int32_t v = (op % 3 == 0) ? 0 : ((op * 7) % 13);
            CHECK(milotic_heights_push(&r.h, v) == MILOTIC_HEIGHTS_OK, "cap 7 push");
            CHECK(ref_push(&r.ref, v) == MILOTIC_HEIGHTS_OK, "ref cap 7 push");
        }
        CHECK(harness_check(&r), "cap 7 state");
    }

    report_suite("H3. Ring wrap, prefix/at across wrap, and trim boundary behavior");
}

static void test_capacity_edges(void) {
    harness_t t;
    CHECK(harness_init(&t, 1), "cap 1 init");
    CHECK(milotic_heights_prefix(&t.h, 0) == 0, "cap 1 empty prefix");
    CHECK(milotic_heights_at(&t.h, 0) == 0, "cap 1 empty at");
    CHECK(milotic_heights_push(&t.h, 7) == MILOTIC_HEIGHTS_OK, "cap 1 push");
    CHECK(ref_push(&t.ref, 7) == MILOTIC_HEIGHTS_OK, "ref cap 1 push");
    CHECK(harness_check(&t), "cap 1 state");
    CHECK(milotic_heights_push(&t.h, 1) == MILOTIC_HEIGHTS_ERR_FULL, "cap 1 full");
    CHECK(milotic_heights_at(&t.h, 0) == 0 && milotic_heights_at(&t.h, 6) == 0, "cap 1 inside");
    CHECK(milotic_heights_at(&t.h, 7) == 1, "cap 1 total boundary");
    CHECK(milotic_heights_trim(&t.h, 1) == MILOTIC_HEIGHTS_OK, "cap 1 trim all");
    CHECK(ref_trim(&t.ref, 1) == MILOTIC_HEIGHTS_OK, "ref cap 1 trim");
    CHECK(harness_check(&t), "cap 1 trimmed");
    CHECK(milotic_heights_push(&t.h, 9) == MILOTIC_HEIGHTS_OK, "cap 1 reuse");
    CHECK(ref_push(&t.ref, 9) == MILOTIC_HEIGHTS_OK, "ref cap 1 reuse");
    CHECK(harness_check(&t), "cap 1 reused state");

    /* Capacity 2: partial trim wraps, then full trim, then push again. */
    harness_t u;
    CHECK(harness_init(&u, 2), "cap 2 init");
    for (int round = 0; round < 20; round++) {
        int32_t a = (round % 3 == 0) ? 0 : round + 1;
        int32_t b = (round % 4 == 0) ? 0 : round + 2;
        CHECK(milotic_heights_push(&u.h, a) == MILOTIC_HEIGHTS_OK, "cap 2 push a");
        CHECK(ref_push(&u.ref, a) == MILOTIC_HEIGHTS_OK, "ref cap 2 push a");
        CHECK(milotic_heights_push(&u.h, b) == MILOTIC_HEIGHTS_OK, "cap 2 push b");
        CHECK(ref_push(&u.ref, b) == MILOTIC_HEIGHTS_OK, "ref cap 2 push b");
        CHECK(harness_check(&u), "cap 2 full state");
        CHECK(milotic_heights_trim(&u.h, 1) == MILOTIC_HEIGHTS_OK, "cap 2 trim 1");
        CHECK(ref_trim(&u.ref, 1) == MILOTIC_HEIGHTS_OK, "ref cap 2 trim 1");
        CHECK(harness_check(&u), "cap 2 partial trim state");
        CHECK(milotic_heights_push(&u.h, 3) == MILOTIC_HEIGHTS_OK, "cap 2 refill wrapped");
        CHECK(ref_push(&u.ref, 3) == MILOTIC_HEIGHTS_OK, "ref cap 2 refill");
        CHECK(harness_check(&u), "cap 2 wrapped full state");
        CHECK(milotic_heights_trim(&u.h, 2) == MILOTIC_HEIGHTS_OK, "cap 2 trim all");
        CHECK(ref_trim(&u.ref, 2) == MILOTIC_HEIGHTS_OK, "ref cap 2 trim all");
        CHECK(harness_check(&u), "cap 2 reset state");
    }

    report_suite("H4. Capacity 1 and 2 edge cases, including wrap/reset/reuse");
}

static void test_overflow_boundaries(void) {
    harness_t t;
    CHECK(harness_init(&t, 4), "overflow init");

    CHECK(milotic_heights_push(&t.h, I32_MAX) == MILOTIC_HEIGHTS_OK, "push INT32_MAX");
    CHECK(ref_push(&t.ref, I32_MAX) == MILOTIC_HEIGHTS_OK, "ref push INT32_MAX");
    CHECK(harness_check(&t), "INT32_MAX state");
    CHECK(milotic_heights_prefix(&t.h, 1) == I32_MAX, "prefix exactly INT32_MAX");
    CHECK(milotic_heights_at(&t.h, I32_MAX - 1) == 0, "at last reachable unit");
    CHECK(milotic_heights_at(&t.h, I32_MAX) == 1, "at INT32_MAX returns count");

    CHECK(milotic_heights_push(&t.h, 1) == MILOTIC_HEIGHTS_ERR_OVERFLOW, "push 1 overflows INT32_MAX");
    CHECK(harness_check(&t), "overflow leaves state unchanged");
    CHECK(milotic_heights_push(&t.h, 0) == MILOTIC_HEIGHTS_OK, "zero push at INT32_MAX allowed");
    CHECK(ref_push(&t.ref, 0) == MILOTIC_HEIGHTS_OK, "ref zero push at INT32_MAX");
    CHECK(harness_check(&t), "zero at saturation state");
    CHECK(milotic_heights_push(&t.h, 1) == MILOTIC_HEIGHTS_ERR_OVERFLOW, "still overflow after zero");
    CHECK(milotic_heights_push(&t.h, -1) == MILOTIC_HEIGHTS_ERR_INVALID, "negative height invalid, not overflow");
    CHECK(milotic_heights_push(&t.h, I32_MIN) == MILOTIC_HEIGHTS_ERR_INVALID, "INT32_MIN height invalid");
    CHECK(harness_check(&t), "invalid heights leave state unchanged");

    /* Trim the saturated value and verify exact reuse of the freed capacity. */
    CHECK(milotic_heights_trim(&t.h, 1) == MILOTIC_HEIGHTS_OK, "trim max value");
    CHECK(ref_trim(&t.ref, 1) == MILOTIC_HEIGHTS_OK, "ref trim max value");
    CHECK(harness_check(&t), "state after trimming max value");
    CHECK(milotic_heights_prefix(&t.h, 1) == 0, "remaining zero prefix");
    CHECK(milotic_heights_at(&t.h, 0) == 1, "zero-only row at returns count");

    CHECK(milotic_heights_push(&t.h, I32_MAX - 10) == MILOTIC_HEIGHTS_OK, "push near max");
    CHECK(ref_push(&t.ref, I32_MAX - 10) == MILOTIC_HEIGHTS_OK, "ref push near max");
    CHECK(milotic_heights_push(&t.h, 10) == MILOTIC_HEIGHTS_OK, "push exactly to INT32_MAX");
    CHECK(ref_push(&t.ref, 10) == MILOTIC_HEIGHTS_OK, "ref push exactly to max");
    CHECK(harness_check(&t), "exact max total state");
    CHECK(milotic_heights_push(&t.h, 1) == MILOTIC_HEIGHTS_ERR_OVERFLOW, "one past exact max rejected");
    CHECK(milotic_heights_push(&t.h, 0) == MILOTIC_HEIGHTS_OK, "zero at capacity with max total");
    CHECK(ref_push(&t.ref, 0) == MILOTIC_HEIGHTS_OK, "ref zero at max total");
    CHECK(harness_check(&t), "max total plus zero state");

    /* Wrapped overflow check: saturation spans a non-zero ring head. */
    harness_t w;
    CHECK(harness_init(&w, 4), "wrapped overflow init");
    for (int i = 0; i < 4; i++) {
        CHECK(milotic_heights_push(&w.h, i + 1) == MILOTIC_HEIGHTS_OK, "w fill");
        CHECK(ref_push(&w.ref, i + 1) == MILOTIC_HEIGHTS_OK, "ref w fill");
    }
    CHECK(milotic_heights_trim(&w.h, 3) == MILOTIC_HEIGHTS_OK, "w trim 3");
    CHECK(ref_trim(&w.ref, 3) == MILOTIC_HEIGHTS_OK, "ref w trim 3");
    CHECK(w.h.head == 3 && w.h.count == 1, "w head wrapped before overflow");
    CHECK(milotic_heights_push(&w.h, I32_MAX - 4) == MILOTIC_HEIGHTS_OK, "w push near max");
    CHECK(ref_push(&w.ref, I32_MAX - 4) == MILOTIC_HEIGHTS_OK, "ref w push near max");
    CHECK(milotic_heights_push(&w.h, 0) == MILOTIC_HEIGHTS_OK, "w push zero at max");
    CHECK(ref_push(&w.ref, 0) == MILOTIC_HEIGHTS_OK, "ref w push zero at max");
    CHECK(harness_check(&w), "w exact max wrapped state");
    CHECK(milotic_heights_push(&w.h, 1) == MILOTIC_HEIGHTS_ERR_OVERFLOW, "w overflow rejected");
    CHECK(harness_check(&w), "w overflow unchanged");

    report_suite("H5. INT32_MAX saturation, overflow rejection and atomicity");
}

/* Deterministic xorshift32 for reproducibility. */
static uint32_t next_u32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_random_differential(void) {
    static const int32_t capacities[] = {1, 2, 3, 4, 5, 7, 8, 13, 16, 17, 31, 64, 127};
    for (size_t ci = 0; ci < sizeof(capacities) / sizeof(capacities[0]); ci++) {
        int32_t capacity = capacities[ci];
        for (uint32_t seed = 1; seed <= 3; seed++) {
            harness_t t;
            CHECK(harness_init(&t, capacity), "random init");
            uint32_t state = seed * 2654435761u + (uint32_t)capacity * 40503u;
            for (int op = 0; op < 1500; op++) {
                uint32_t r = next_u32(&state);
                uint32_t kind = r % 6u;
                if (kind < 2u) {
                    int32_t val;
                    if ((r & 0x00F00000u) == 0u) {
                        /* Exercise overflow transitions deterministically. */
                        val = I32_MAX - (int32_t)((r >> 8) % 50u);
                    } else {
                        val = (int32_t)((r >> 8) % 40u);
                        if ((r & 0x8u) != 0u) val = 0;
                    }
                    int32_t rc = milotic_heights_push(&t.h, val);
                    int32_t erc = ref_push(&t.ref, val);
                    CHECK(rc == erc, "random push return matches reference");
                } else if (kind == 2u) {
                    int32_t n = (int32_t)((r >> 8) % (uint32_t)(t.ref.count + 1));
                    int32_t rc = milotic_heights_trim(&t.h, n);
                    int32_t erc = ref_trim(&t.ref, n);
                    CHECK(rc == erc, "random trim return matches reference");
                } else if (kind == 3u) {
                    int32_t rc = milotic_heights_push(&t.h, -1 - (int32_t)(r % 3u));
                    CHECK(rc == MILOTIC_HEIGHTS_ERR_INVALID, "random negative push rejected");
                    CHECK(harness_check(&t), "negative push unchanged");
                } else if (kind == 4u) {
                    int32_t n = (int32_t)((r >> 8) % (uint32_t)(t.ref.count + 4)) - 2;
                    CHECK(milotic_heights_prefix(&t.h, n) == ref_prefix(&t.ref, n), "random prefix matches reference");
                } else {
                    int64_t total = ref_sum_all(&t.ref);
                    int64_t span = total > 10 ? total + 4 : 14;
                    int32_t y = (int32_t)((r >> 8) % (uint32_t)span) - 2;
                    CHECK(milotic_heights_at(&t.h, y) == ref_at(&t.ref, y), "random at matches reference");
                }
                CHECK(harness_check(&t), "random full state matches reference");
            }
        }
    }
    report_suite("H6. Deterministic randomized differential model across capacities");
}

static void test_large_capacity_wrap(void) {
    harness_t t;
    const int32_t capacity = 1024;
    CHECK(harness_init(&t, capacity), "large init");

    /* Fill completely, then rotate through many wrap cycles. */
    for (int32_t i = 0; i < capacity; i++) {
        int32_t v = (i % 5 == 0) ? 0 : (i % 11) + 1;
        CHECK(milotic_heights_push(&t.h, v) == MILOTIC_HEIGHTS_OK, "large fill push");
        CHECK(ref_push(&t.ref, v) == MILOTIC_HEIGHTS_OK, "ref large fill push");
    }
    CHECK(harness_check(&t), "large full state");
    for (int step = 0; step < 300; step++) {
        int32_t n = (step % 37) + 1;
        CHECK(milotic_heights_trim(&t.h, n) == MILOTIC_HEIGHTS_OK, "large trim");
        CHECK(ref_trim(&t.ref, n) == MILOTIC_HEIGHTS_OK, "ref large trim");
        for (int32_t k = 0; k < n; k++) {
            int32_t v = ((step + k) % 7 == 0) ? 0 : ((step + k) % 9) + 1;
            CHECK(milotic_heights_push(&t.h, v) == MILOTIC_HEIGHTS_OK, "large refill push");
            CHECK(ref_push(&t.ref, v) == MILOTIC_HEIGHTS_OK, "ref large refill push");
        }
        if ((step % 25) == 0) CHECK(harness_check(&t), "large periodic full state check");
    }
    CHECK(harness_check(&t), "large final state");

    /* Exact offset scan on a wrapped large ring with non-power-of-two capacity. */
    harness_t u;
    CHECK(harness_init(&u, 1000), "large non-pow2 init");
    for (int32_t i = 0; i < 1000; i++) {
        int32_t v = (i % 7 == 0) ? 0 : (i % 4) + 1;
        CHECK(milotic_heights_push(&u.h, v) == MILOTIC_HEIGHTS_OK, "non-pow2 fill");
        ref_push(&u.ref, v);
    }
    CHECK(milotic_heights_trim(&u.h, 333) == MILOTIC_HEIGHTS_OK, "non-pow2 trim wrap");
    ref_trim(&u.ref, 333);
    for (int32_t k = 0; k < 333; k++) {
        int32_t v = (k % 6 == 0) ? 0 : (k % 5) + 1;
        CHECK(milotic_heights_push(&u.h, v) == MILOTIC_HEIGHTS_OK, "non-pow2 refill");
        ref_push(&u.ref, v);
    }
    CHECK(harness_check(&u), "non-pow2 wrapped state");
    int32_t total = ref_sum_all(&u.ref);
    for (int32_t y = -1; y <= total + 1; y++) { /* bounded: large-ring heights are small */
        CHECK(milotic_heights_at(&u.h, y) == ref_at(&u.ref, y), "non-pow2 exhaustive at");
    }

    report_suite("H7. Large power-of-two and non-power-of-two wrapped rings");
}

int main(void) {
    test_init_and_validation();
    test_basic_and_zero_heights();
    test_wrap_and_trim();
    test_capacity_edges();
    test_overflow_boundaries();
    test_random_differential();
    test_large_capacity_wrap();
    printf("[MILOTIC-HEIGHT-INDEX-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
