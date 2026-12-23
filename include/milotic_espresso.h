/* ============================================================================
 * include/milotic_espresso.h — Freestanding Zero-Malloc C ABI for Milotic + Espresso ES2025 JS
 *
 * Packages Milotic UI + Espresso ECMAScript (ES1-ES2025) VM into a single
 * self-contained `libmilotic_espresso.a` / `libmilotic_espresso.so`:
 *   - Zero libc calls, zero OS syscalls, zero global mutable state
 *   - Direct zero-reparse UI event callbacks + automatic Promise microtask draining
 *   - Compatible with `milotic_kahlua.h` & `milotic_chai.h` action/lifecycle ABI
 * ============================================================================ */

#ifndef MILOTIC_ESPRESSO_H
#define MILOTIC_ESPRESSO_H

#include <stddef.h>
#include <stdint.h>
#include "milotic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct milotic_espresso_ctx milotic_espresso_ctx_t;

enum {
    MILOTIC_ESPRESSO_OK            =  0,
    MILOTIC_ESPRESSO_ERR_SYNTAX    =  1,
    MILOTIC_ESPRESSO_ERR_RUNTIME   =  2,
    MILOTIC_ESPRESSO_ERR_FUEL      =  3,
    MILOTIC_ESPRESSO_ERR_OOM       =  4,
    MILOTIC_ESPRESSO_ERR_REENTRANT = -2,
    MILOTIC_ESPRESSO_ERR_REACTION = -3,
    MILOTIC_ESPRESSO_ERR_HANDLER = -4
};

enum {
    MILOTIC_ESPRESSO_ACT_NONE        = 0,
    MILOTIC_ESPRESSO_ACT_CLOSE       = 1,
    MILOTIC_ESPRESSO_ACT_RESIZE      = 2,
    MILOTIC_ESPRESSO_ACT_APPEARANCE  = 3,
    MILOTIC_ESPRESSO_ACT_INTERVAL    = 4,
    MILOTIC_ESPRESSO_ACT_CLIP_COPY   = 5,
    MILOTIC_ESPRESSO_ACT_CLIP_PASTE  = 6,
    MILOTIC_ESPRESSO_ACT_TOAST_TIMER = 8
};

typedef struct milotic_espresso_action {
    uint32_t    kind;
    uint32_t    a;
    uint32_t    b;
    uint32_t    c;
    const char *text_ptr;
    uint32_t    text_len;
    uint32_t    _pad0;
} milotic_espresso_action_t;

MILOTIC_ABI const char             *milotic_espresso_sdk_js(size_t *out_len);
MILOTIC_ABI size_t                  milotic_espresso_footprint(const milotic_limits_t *ui_limits, size_t js_heap_bytes);
MILOTIC_ABI milotic_espresso_ctx_t *milotic_espresso_init(void *arena, size_t bytes, const milotic_limits_t *ui_limits, size_t js_heap_bytes);
MILOTIC_ABI void                    milotic_espresso_destroy(milotic_espresso_ctx_t *ectx);
MILOTIC_ABI milotic_ctx_t          *milotic_espresso_ui(milotic_espresso_ctx_t *ectx);

MILOTIC_ABI void                    milotic_espresso_set_fuel(milotic_espresso_ctx_t *ectx, uint64_t init_fuel, uint64_t callback_fuel);
MILOTIC_ABI void                    milotic_espresso_gc_collect(milotic_espresso_ctx_t *ectx);
MILOTIC_ABI void                    milotic_espresso_enable_jit(milotic_espresso_ctx_t *ectx, uint64_t publish_fn, uint64_t free_fn, uint64_t jit_ctx);

MILOTIC_ABI int32_t                 milotic_espresso_eval(milotic_espresso_ctx_t *ectx, const char *src, size_t len, uint64_t fuel);
MILOTIC_ABI const char             *milotic_espresso_last_output(const milotic_espresso_ctx_t *ectx, uint32_t *out_len);

MILOTIC_ABI int32_t                 milotic_espresso_pump(milotic_espresso_ctx_t *ectx);
MILOTIC_ABI int32_t                 milotic_espresso_fire_interval(milotic_espresso_ctx_t *ectx);
MILOTIC_ABI int32_t                 milotic_espresso_notify_resize(milotic_espresso_ctx_t *ectx, int32_t viewport_w_pt, int32_t viewport_h_pt);
MILOTIC_ABI int32_t                 milotic_espresso_notify_appearance(milotic_espresso_ctx_t *ectx, uint32_t theme, uint32_t accent, uint32_t scale_q16);
MILOTIC_ABI int32_t                 milotic_espresso_supply_clipboard(milotic_espresso_ctx_t *ectx, const char *utf8, size_t len);
MILOTIC_ABI void                    milotic_espresso_dismiss_toast(milotic_espresso_ctx_t *ectx);
MILOTIC_ABI uint32_t                milotic_espresso_poll_action(milotic_espresso_ctx_t *ectx, milotic_espresso_action_t *out_action);

MILOTIC_ABI uint32_t                milotic_espresso_tick(milotic_espresso_ctx_t *ectx, int32_t viewport_w_pt, int32_t viewport_h_pt, uint64_t now_ns);
MILOTIC_ABI uint32_t                milotic_espresso_paint(milotic_espresso_ctx_t *ectx, uint32_t *argb_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);
MILOTIC_ABI uint32_t                milotic_espresso_paint_rgba(milotic_espresso_ctx_t *ectx, uint32_t *rgba_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_ESPRESSO_H */
