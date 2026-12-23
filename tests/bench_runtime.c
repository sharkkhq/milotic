// Identical input -> callback -> signal -> label workload for each runtime.
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(BENCH_kahlua)
#define RT_KIND 1
#define RT(name) milotic_kahlua_##name
#include "milotic_kahlua.h"
#elif defined(BENCH_chai)
#define RT_KIND 2
#define RT(name) milotic_chai_##name
#include "milotic_chai.h"
#elif defined(BENCH_espresso)
#define RT_KIND 3
#define RT(name) milotic_espresso_##name
#include "milotic_espresso.h"
#endif

#define VIEW_W_PT 640
#define VIEW_H_PT 400
#define BASE_NS   1000000000ull
#define DEF_ITERS 100000L

/* Shared workload: every runtime uses the exact same document and CSS setup. */
static const char *WORKLOAD_UIML =
    "<window title=\"Runtime Bench\" width=\"640\" height=\"400\">\n"
    "  <box class=\"content-area\">\n"
    "    <text-field id=\"entry\" on-input=\"on_input\"/>\n"
    "    <label id=\"echo\" bind-text=\"echo\">ready</label>\n"
    "  </box>\n"
    "</window>\n";

static const char *WORKLOAD_CSS =
    ".content-area { padding: 16pt; }\n"
    "label { width: 200pt; }\n";

#if RT_KIND == 1
static const char *WORKLOAD_SCRIPT =
    "function on_input(value, id)\n"
    "  ui_state_set('echo', value)\n"
    "end\n";
static const char *RT_NAME = "kahlua";
#elif RT_KIND == 2
static const char *WORKLOAD_SCRIPT =
    "def on_input(value, id):\n"
    "    ui_state_set('echo', value)\n";
static const char *RT_NAME = "chai";
#else
static const char *WORKLOAD_SCRIPT =
    "function on_input(value, id) {\n"
    "  if (!ui_state_set('echo', value)) throw new Error('state write failed');\n"
    "}\n";
static const char *RT_NAME = "espresso";
#endif

typedef struct rt_ctx {
    void *arena;
    RT(ctx_t) *handle;
    milotic_ctx_t *ui;
} rt_ctx_t;

typedef struct bench_result {
    long     iters;
    uint64_t ns;
    uint64_t checksum;
} bench_result_t;

static uint64_t clock_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static long parse_iters(const char *s) {
    char *end = NULL;
    long v;
    if (!s || !s[0]) return DEF_ITERS;
    errno = 0;
    v = strtol(s, &end, 10);
    if (end == s || *end || v < 1 || errno == ERANGE) {
        fprintf(stderr, "bench_runtime: invalid iteration count '%s'\n", s);
        exit(2);
    }
    return v;
}

static void rt_destroy(rt_ctx_t *r) {
#if RT_KIND != 1
    if (r->handle) RT(destroy)(r->handle);
#endif
    free(r->arena);
}

static int rt_init(rt_ctx_t *r) {
    size_t bytes = RT(footprint)(NULL, 0);
    r->arena = malloc(bytes);
    r->handle = r->arena ? RT(init)(r->arena, bytes, NULL, 0) : NULL;
    r->ui = r->handle ? RT(ui)(r->handle) : NULL;
    if (!r->ui) {
        fprintf(stderr, "bench_runtime[%s]: initialization failed\n", RT_NAME);
        rt_destroy(r);
        return 0;
    }
    return 1;
}

static int check_vm(rt_ctx_t *r, int rc) {
    if (!rc) return 1;
    uint32_t len = 0;
    const char *out = RT(last_output)(r->handle, &len);
    fprintf(stderr, "bench_runtime[%s]: VM error %d: %.*s\n", RT_NAME, rc, (int)len, out ? out : "");
    return 0;
}

/* ---- One full round-trip step + label assertion ---- */

static int step_and_assert(rt_ctx_t *r, int32_t entry, int32_t echo, int type_char,
                           uint64_t *checksum) {
    uint32_t kind;
    uint32_t len = 0;
    const char *got;
    const char *exp = "";
    uint32_t need = 0;

    if (type_char) {
        kind = milotic_key(r->ui, 0, 'a', 0, 1);
        exp = "a";
        need = 1;
    } else {
        kind = milotic_key(r->ui, MILOTIC_HID_BACKSPACE, 0, 0, 1);
    }
    if (kind != MILOTIC_EVENT_INPUT) {
        fprintf(stderr, "bench_runtime[%s]: expected EVENT_INPUT, got %u\n", RT_NAME, kind);
        return 0;
    }
    if (!check_vm(r, RT(pump)(r->handle))) return 0;
    got = milotic_get_text(r->ui, echo, &len);
    if (len != need || (need != 0 && (!got || memcmp(got, exp, need) != 0))) {
        fprintf(stderr,
                "bench_runtime[%s]: bound label mismatch (len=%u, expected '%s')\n",
                RT_NAME, len, exp);
        return 0;
    }
    /* Confirm the input node itself holds the expected value. */
    {
        uint32_t vlen = 0;
        const char *v = milotic_get_text_value(r->ui, entry, &vlen);
        if (vlen != need || (need != 0 && (!v || memcmp(v, exp, need) != 0))) {
            fprintf(stderr, "bench_runtime[%s]: input value mismatch (len=%u)\n", RT_NAME, vlen);
            return 0;
        }
    }
    if (checksum) *checksum += (uint64_t)kind + len + (need ? (unsigned char)exp[0] : 0u);
    return 1;
}

/* ---- Benchmark Body ---- */

static int run_bench(rt_ctx_t *r, long iters, bench_result_t *res) {
    int32_t entry, echo;
    uint64_t t0, ns, sum = 0;
    long i;

    if (iters < 1) {
        fprintf(stderr, "bench_runtime[%s]: need at least 1 iteration\n", RT_NAME);
        return 0;
    }
    if (milotic_load_default_css(r->ui, NULL) != MILOTIC_OK) {
        fprintf(stderr, "bench_runtime[%s]: default CSS load failed\n", RT_NAME);
        return 0;
    }
    if (milotic_append_css(r->ui, WORKLOAD_CSS, 0, NULL) != MILOTIC_OK) {
        fprintf(stderr, "bench_runtime[%s]: app CSS load failed\n", RT_NAME);
        return 0;
    }
    if (milotic_load_uiml(r->ui, WORKLOAD_UIML, 0, NULL) != MILOTIC_OK) {
        fprintf(stderr, "bench_runtime[%s]: UIML load failed\n", RT_NAME);
        return 0;
    }
    (void)RT(tick)(r->handle, VIEW_W_PT, VIEW_H_PT, BASE_NS);
    if (!check_vm(r, RT(eval)(r->handle, WORKLOAD_SCRIPT, 0, 0))) return 0;

    entry = milotic_find(r->ui, "entry", 0);
    echo = milotic_find(r->ui, "echo", 0);
    if (entry < 0 || echo < 0) {
        fprintf(stderr, "bench_runtime[%s]: workload node(s) missing (entry=%d echo=%d)\n",
                RT_NAME, entry, echo);
        return 0;
    }
    if (!milotic_focus(r->ui, entry)) {
        fprintf(stderr, "bench_runtime[%s]: focus(entry) failed\n", RT_NAME);
        return 0;
    }

    /* Warmup (untimed): prove both directions of the alternating workload work
     * before measuring, leaving the field empty for iteration 0. */
    if (!step_and_assert(r, entry, echo, 1, NULL)) return 0;
    if (!step_and_assert(r, entry, echo, 0, NULL)) return 0;

    t0 = clock_ns();
    for (i = 0; i < iters; i++) {
        if (!step_and_assert(r, entry, echo, !(i & 1), &sum)) {
            fprintf(stderr, "iteration %ld\n", i);
            return 0;
        }
    }
    ns = clock_ns() - t0;

    /* Final post-conditions: no queued event left, signal is STRING, input and
     * bound label agree with the last iteration's expected value. */
    {
        milotic_event_t ev = {0};
        milotic_value_t sv = {0};
        uint32_t vlen = 0, llen = 0;
        const char *v;
        const char *last_exp = ((iters - 1) & 1) == 0 ? "a" : "";
        uint32_t last_need = (uint32_t)(((iters - 1) & 1) == 0 ? 1 : 0);

        if (milotic_poll_event(r->ui, &ev) != 0) {
            fprintf(stderr, "bench_runtime[%s]: event queue not drained after pump\n", RT_NAME);
            return 0;
        }
        if (milotic_state_get(r->ui, "echo", 0, &sv) != MILOTIC_OK ||
            sv.kind != MILOTIC_STRING || sv.len != last_need ||
            (last_need != 0 && (!sv.text || memcmp(sv.text, last_exp, last_need) != 0))) {
            fprintf(stderr, "bench_runtime[%s]: final state mismatch (kind=%u len=%zu)\n",
                    RT_NAME, sv.kind, sv.len);
            return 0;
        }
        v = milotic_get_text_value(r->ui, entry, &vlen);
        if (vlen != last_need || (last_need != 0 && (!v || memcmp(v, last_exp, last_need) != 0))) {
            fprintf(stderr, "bench_runtime[%s]: final input value mismatch (len=%u)\n",
                    RT_NAME, vlen);
            return 0;
        }
        v = milotic_get_text(r->ui, echo, &llen);
        if (llen != last_need || (last_need != 0 && (!v || memcmp(v, last_exp, last_need) != 0))) {
            fprintf(stderr, "bench_runtime[%s]: final label text mismatch (len=%u)\n",
                    RT_NAME, llen);
            return 0;
        }
    }

    res->iters = iters;
    res->ns = ns;
    res->checksum = sum;
    return 1;
}

int main(int argc, char **argv) {
    const char *arg = argc > 1 ? argv[1] : getenv("BENCH_ITERS");
    long iters = parse_iters(arg);
    rt_ctx_t rt;
    bench_result_t res;
    double ns_iter, per_sec;
    char rate_buf[32];

    printf("Milotic runtime round-trip benchmark [%s] (iters=%ld, viewport=%dx%d)\n",
           RT_NAME, iters, VIEW_W_PT, VIEW_H_PT);
    printf("  %-16s %8s %9s %11s %12s  %-16s  %s\n",
           "bench", "iters", "ms", "ns/op", "rate", "checksum", "workload");

    if (!rt_init(&rt)) return 1;
    memset(&res, 0, sizeof res);
    if (!run_bench(&rt, iters, &res)) {
        rt_destroy(&rt);
        fprintf(stderr, "[FAIL] runtime round-trip benchmark (%s)\n", RT_NAME);
        return 1;
    }
    rt_destroy(&rt);

    ns_iter = res.iters > 0 ? (double)res.ns / (double)res.iters : 0.0;
    per_sec = res.ns > 0 ? ((double)res.iters * 1e9) / (double)res.ns : 0.0;
    if (per_sec >= 1e6) {
        snprintf(rate_buf, sizeof rate_buf, "%8.2f M/s", per_sec / 1e6);
    } else if (per_sec >= 1e3) {
        snprintf(rate_buf, sizeof rate_buf, "%8.1f k/s", per_sec / 1e3);
    } else {
        snprintf(rate_buf, sizeof rate_buf, "%8.0f /s", per_sec);
    }
    printf("  %-16s %8ld %9.2f %11.1f %12s  %016llx  %s\n",
           "input-cb-state", res.iters, (double)res.ns / 1e6, ns_iter, rate_buf,
           (unsigned long long)res.checksum,
           "key -> pump callback -> ui_state_set -> bind-text label");
    printf("[PASS] runtime round-trip benchmark (%s): %ld verified iterations\n",
           RT_NAME, res.iters);
    return 0;
}
