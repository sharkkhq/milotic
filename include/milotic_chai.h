/* ============================================================================
 * milotic_chai.h — Freestanding C ABI Packaging Milotic UI + Chai Python 3.12
 *
 * Link against `libmilotic_chai.a` or `libmilotic_chai.so` (replaces
 * `libmilotic.a`; exports BOTH `milotic_*` and `milotic_chai_*` symbols):
 *   - Zero libc calls, zero OS syscalls, zero global mutable state
 *   - Single caller-supplied contiguous arena for Milotic + isolated Chai heap
 *   - Embedded `styles/system.css` + embedded `chai/sdk_ui.py` (`ui`, `app`, `clipboard`)
 *   - All 23 portable `ui_*` natives + automatic UI-event -> Python callback pumping
 *   - Fuel-metered execution (runaway scripts never hang host UI threads)
 *
 * License: MIT
 * ============================================================================ */

#ifndef MILOTIC_CHAI_H
#define MILOTIC_CHAI_H

#include "milotic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct milotic_chai_ctx milotic_chai_ctx_t;

/* ---- Chai Evaluation Status Codes ---- */
enum {
    MILOTIC_CHAI_OK            = 0,
    MILOTIC_CHAI_ERR_SYNTAX    = 1,
    MILOTIC_CHAI_ERR_RUNTIME   = 2,
    MILOTIC_CHAI_ERR_FUEL      = 3,
    MILOTIC_CHAI_ERR_OOM       = 4,
    MILOTIC_CHAI_ERR_REENTRANT = -2,
    MILOTIC_CHAI_ERR_REACTION = -3,
    MILOTIC_CHAI_ERR_HANDLER = -4
};

/* ---- Portable Host Actions (drained via milotic_chai_poll_action) ---- */
enum {
    MILOTIC_ACTION_NONE        = 0,
    MILOTIC_ACTION_CLOSE       = 1, /* ui_close() / app.close() */
    MILOTIC_ACTION_RESIZE      = 2, /* ui_set_window_size(a=w_pt, b=h_pt) */
    MILOTIC_ACTION_APPEARANCE  = 3, /* ui_set_appearance(a=theme, b=accent, c=scale_q16) */
    MILOTIC_ACTION_INTERVAL    = 4, /* ui_set_interval(a=ms [0=cancel], text=cb_name) */
    MILOTIC_ACTION_CLIP_COPY   = 5, /* ui_clipboard_copy(text=utf8) */
    MILOTIC_ACTION_CLIP_PASTE  = 6, /* ui_clipboard_paste() requested host refresh */
    MILOTIC_ACTION_CHOOSER     = 7, /* reserved */
    MILOTIC_ACTION_TOAST_TIMER = 8  /* ui_show_toast(a=duration_ms) */
};

typedef struct milotic_chai_action {
    uint32_t    kind;     /* MILOTIC_ACTION_* */
    uint32_t    a;
    uint32_t    b;
    uint32_t    c;
    const char *text_ptr; /* non-NUL-terminated slice (or NULL) */
    uint32_t    text_len;
    uint32_t    _pad0;
} milotic_chai_action_t;

/* W^X JIT slab hook callbacks (all optional; NULL hooks leave JIT disabled) */
typedef MILOTIC_ABI void   *(*milotic_chai_jit_alloc_fn)(size_t size);
typedef MILOTIC_ABI int64_t (*milotic_chai_jit_write_fn)(void *ptr, size_t size);
typedef MILOTIC_ABI int64_t (*milotic_chai_jit_seal_fn)(void *ptr, size_t size);
typedef MILOTIC_ABI int64_t (*milotic_chai_jit_free_fn)(void *ptr, size_t size);

/* ---- 1. Lifecycle, Embedded Prelude & UI Access ---- */
MILOTIC_ABI size_t               milotic_chai_footprint(const milotic_limits_t *ui_limits, size_t heap_bytes);
MILOTIC_ABI milotic_chai_ctx_t  *milotic_chai_init(void *arena_mem, size_t arena_bytes, const milotic_limits_t *ui_limits, size_t heap_bytes);
MILOTIC_ABI void                 milotic_chai_destroy(milotic_chai_ctx_t *ctx);
MILOTIC_ABI const char          *milotic_chai_sdk_py(size_t *out_len);
MILOTIC_ABI milotic_ctx_t       *milotic_chai_ui(milotic_chai_ctx_t *ctx);
MILOTIC_ABI void                 milotic_chai_set_fuel(milotic_chai_ctx_t *ctx, uint64_t init_fuel, uint64_t callback_fuel);
MILOTIC_ABI int32_t              milotic_chai_set_hash_seed(milotic_chai_ctx_t *ctx, uint64_t k0, uint64_t k1);
MILOTIC_ABI void                 milotic_chai_gc_collect(milotic_chai_ctx_t *ctx);
MILOTIC_ABI void                 milotic_chai_set_jit_hooks(milotic_chai_ctx_t *ctx, milotic_chai_jit_alloc_fn alloc_fn, milotic_chai_jit_write_fn write_fn, milotic_chai_jit_seal_fn seal_fn, milotic_chai_jit_free_fn free_fn);

/* ---- 2. Fuel-Metered Python Evaluation & Automatic Event Pumping ---- */
MILOTIC_ABI int32_t     milotic_chai_eval(milotic_chai_ctx_t *ctx, const char *src, size_t len, uint64_t fuel);
MILOTIC_ABI const char *milotic_chai_last_output(const milotic_chai_ctx_t *ctx, uint32_t *out_len);
MILOTIC_ABI int32_t     milotic_chai_pump(milotic_chai_ctx_t *ctx);
MILOTIC_ABI int32_t     milotic_chai_fire_interval(milotic_chai_ctx_t *ctx);
MILOTIC_ABI int32_t     milotic_chai_notify_resize(milotic_chai_ctx_t *ctx, int32_t viewport_w_pt, int32_t viewport_h_pt);
MILOTIC_ABI int32_t     milotic_chai_notify_appearance(milotic_chai_ctx_t *ctx, uint32_t theme, uint32_t accent, uint32_t scale_q16);
MILOTIC_ABI int32_t     milotic_chai_supply_clipboard(milotic_chai_ctx_t *ctx, const char *utf8, size_t len);
MILOTIC_ABI void        milotic_chai_dismiss_toast(milotic_chai_ctx_t *ctx);

/* ---- 3. Frame Tick & Toast-Inclusive Painting ---- */
MILOTIC_ABI uint32_t milotic_chai_tick(milotic_chai_ctx_t *ctx, int32_t viewport_w_pt, int32_t viewport_h_pt, uint64_t now_ns);
MILOTIC_ABI uint32_t milotic_chai_paint(milotic_chai_ctx_t *ctx, uint32_t *argb_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);
MILOTIC_ABI uint32_t milotic_chai_paint_rgba(milotic_chai_ctx_t *ctx, uint32_t *rgba_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);

/* ---- 4. Draining Portable Host Actions ---- */
MILOTIC_ABI uint32_t milotic_chai_poll_action(milotic_chai_ctx_t *ctx, milotic_chai_action_t *out_action);

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_CHAI_H */
