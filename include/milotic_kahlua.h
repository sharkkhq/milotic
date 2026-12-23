/* ============================================================================
 * milotic_kahlua.h — Freestanding C ABI Packaging Milotic UI + Kahlua Lua 5.5
 *
 * Link against `libmilotic_kahlua.a` or `libmilotic_kahlua.so` (replaces
 * `libmilotic.a`; exports BOTH `milotic_*` and `milotic_kahlua_*` symbols):
 *   - Zero libc calls, zero OS syscalls, zero global mutable state
 *   - Single caller-supplied contiguous arena for Milotic + isolated Lua 5.5 heap
 *   - Embedded `styles/system.css` + embedded `kahlua/sdk_ui.lua` (`ui`, `window`, `app`)
 *   - All 32 portable `ui_*` natives + automatic UI-event -> Lua callback pumping
 *   - Fuel-metered execution (runaway scripts never hang host UI threads)
 *   - Custom host native extension hook (`native_id >= 1000`)
 *
 * License: MIT
 * ============================================================================ */

#ifndef MILOTIC_KAHLUA_H
#define MILOTIC_KAHLUA_H

#include "milotic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct milotic_kahlua_ctx milotic_kahlua_ctx_t;

/* ---- Kahlua Evaluation Status Codes ---- */
enum {
    MILOTIC_KAHLUA_OK            = 0,
    MILOTIC_KAHLUA_ERR_COMPILE   = 1,
    MILOTIC_KAHLUA_ERR_RUNTIME   = 2,
    MILOTIC_KAHLUA_ERR_FUEL      = 3,
    MILOTIC_KAHLUA_ERR_OOM       = 4,
    MILOTIC_KAHLUA_ERR_REENTRANT = -2,
    MILOTIC_KAHLUA_ERR_REACTION = -3,
    MILOTIC_KAHLUA_ERR_HANDLER = -4
};

/* ---- Portable Host Actions (drained via milotic_kahlua_poll_action) ---- */
enum {
    MILOTIC_ACTION_NONE        = 0,
    MILOTIC_ACTION_CLOSE       = 1, /* ui_close() / app:close() */
    MILOTIC_ACTION_RESIZE      = 2, /* ui_set_window_size(a=w_pt, b=h_pt) */
    MILOTIC_ACTION_APPEARANCE  = 3, /* ui_set_appearance(a=theme, b=accent, c=scale_q16) */
    MILOTIC_ACTION_INTERVAL    = 4, /* ui_set_interval(a=ms [0=cancel], text=cb_name) */
    MILOTIC_ACTION_CLIP_COPY   = 5, /* ui_clipboard_copy(text=utf8) */
    MILOTIC_ACTION_CLIP_PASTE  = 6, /* ui_clipboard_paste() requested host refresh */
    MILOTIC_ACTION_CHOOSER     = 7, /* ui_show_file_chooser(a=mode, text=dir_path) */
    MILOTIC_ACTION_TOAST_TIMER = 8  /* ui_show_toast(a=duration_ms; 0=sticky) */
};

typedef struct milotic_kahlua_action {
    uint32_t    kind;     /* MILOTIC_ACTION_* */
    uint32_t    a;
    uint32_t    b;
    uint32_t    c;
    const char *text_ptr; /* non-NUL-terminated slice (or NULL) */
    uint32_t    text_len;
    uint32_t    _pad0;
} milotic_kahlua_action_t;

/* Custom host native dispatcher callback signature (for native_id >= 1000) */
typedef MILOTIC_ABI int64_t (*milotic_kahlua_dispatch_fn)(
    milotic_kahlua_ctx_t *kctx,
    uint32_t              native_id,
    uint32_t              nargs
);

/* ---- Runtime Limit Kinds (for milotic_kahlua_set_limit / get_limit; 0 = unlimited) ---- */
enum {
    MILOTIC_KAHLUA_LIMIT_STACK      = 0,
    MILOTIC_KAHLUA_LIMIT_FRAMES     = 1,
    MILOTIC_KAHLUA_LIMIT_CORO_DEPTH = 2,
    MILOTIC_KAHLUA_LIMIT_MSGH_DEPTH = 3,
    MILOTIC_KAHLUA_LIMIT_JIT_CODE   = 4,
    MILOTIC_KAHLUA_LIMIT_JIT_BYTES  = 5
};

/* W^X JIT slab callbacks (write_begin returns 0 on success; seal_exec returns rx_ptr or NULL) */
typedef MILOTIC_ABI int64_t (*milotic_kahlua_jit_write_fn)(void *ptr, size_t size);
typedef MILOTIC_ABI void   *(*milotic_kahlua_jit_seal_fn)(void *ptr, size_t size);

/* ---- 1. Lifecycle, Embedded Prelude & UI Access ---- */
MILOTIC_ABI size_t                milotic_kahlua_footprint(const milotic_limits_t *ui_limits, size_t lua_heap_bytes);
MILOTIC_ABI milotic_kahlua_ctx_t *milotic_kahlua_init(void *arena_mem, size_t arena_bytes, const milotic_limits_t *ui_limits, size_t lua_heap_bytes);
MILOTIC_ABI const char           *milotic_kahlua_sdk_lua(size_t *out_len);
MILOTIC_ABI milotic_ctx_t        *milotic_kahlua_ui(milotic_kahlua_ctx_t *kctx);
MILOTIC_ABI void                  milotic_kahlua_set_fuel(milotic_kahlua_ctx_t *kctx, uint64_t init_fuel, uint64_t callback_fuel);
MILOTIC_ABI int32_t               milotic_kahlua_seed(milotic_kahlua_ctx_t *kctx, uint64_t k0, uint64_t k1);
MILOTIC_ABI int32_t               milotic_kahlua_gc_step(milotic_kahlua_ctx_t *kctx, uint64_t work_budget);
MILOTIC_ABI int32_t               milotic_kahlua_set_limit(milotic_kahlua_ctx_t *kctx, uint32_t kind, uint64_t value);
MILOTIC_ABI uint64_t              milotic_kahlua_get_limit(const milotic_kahlua_ctx_t *kctx, uint32_t kind);
MILOTIC_ABI int32_t               milotic_kahlua_set_jit_slab(milotic_kahlua_ctx_t *kctx, void *slab_ptr, size_t slab_bytes, milotic_kahlua_jit_write_fn write_begin_fn, milotic_kahlua_jit_seal_fn seal_exec_fn);

/* ---- 2. Fuel-Metered Lua Evaluation, Zero-Copy KBC1 & Automatic Event Pumping ---- */
/* Zero-copy verifies & executes stripped/unstripped KBC1 bytecode directly from caller's
 * read-only buffer (caller keeps kbc_ptr immutable & alive for the VM's lifetime). */
MILOTIC_ABI int32_t     milotic_kahlua_load_kbc1(milotic_kahlua_ctx_t *kctx, const void *kbc_ptr, size_t kbc_len, uint64_t fuel);
MILOTIC_ABI int32_t     milotic_kahlua_eval(milotic_kahlua_ctx_t *kctx, const char *src, size_t len, uint64_t fuel);
MILOTIC_ABI const char *milotic_kahlua_last_output(const milotic_kahlua_ctx_t *kctx, uint32_t *out_len);
MILOTIC_ABI int32_t     milotic_kahlua_pump(milotic_kahlua_ctx_t *kctx);
MILOTIC_ABI int32_t     milotic_kahlua_fire_interval(milotic_kahlua_ctx_t *kctx);
MILOTIC_ABI int32_t     milotic_kahlua_notify_resize(milotic_kahlua_ctx_t *kctx, int32_t viewport_w_pt, int32_t viewport_h_pt);
MILOTIC_ABI int32_t     milotic_kahlua_notify_appearance(milotic_kahlua_ctx_t *kctx, uint32_t theme, uint32_t accent, uint32_t scale_q16);
MILOTIC_ABI int32_t     milotic_kahlua_supply_clipboard(milotic_kahlua_ctx_t *kctx, const char *utf8, size_t len);
MILOTIC_ABI void        milotic_kahlua_dismiss_toast(milotic_kahlua_ctx_t *kctx);

/* ---- 3. Frame Tick & Toast-Inclusive Painting ---- */
MILOTIC_ABI uint32_t milotic_kahlua_tick(milotic_kahlua_ctx_t *kctx, int32_t viewport_w_pt, int32_t viewport_h_pt, uint64_t now_ns);
MILOTIC_ABI uint32_t milotic_kahlua_paint(milotic_kahlua_ctx_t *kctx, uint32_t *argb_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);
MILOTIC_ABI uint32_t milotic_kahlua_paint_rgba(milotic_kahlua_ctx_t *kctx, uint32_t *rgba_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);

/* ---- 4. Draining Portable Host Actions ---- */
MILOTIC_ABI uint32_t milotic_kahlua_poll_action(milotic_kahlua_ctx_t *kctx, milotic_kahlua_action_t *out_action);

/* ---- 5. Custom Host Native Extension Hook (reserve native_id >= 1000) ---- */
MILOTIC_ABI void        milotic_kahlua_set_custom_dispatch(milotic_kahlua_ctx_t *kctx, milotic_kahlua_dispatch_fn fn, void *userdata);
MILOTIC_ABI void       *milotic_kahlua_userdata(const milotic_kahlua_ctx_t *kctx);
MILOTIC_ABI int32_t     milotic_kahlua_register_native(milotic_kahlua_ctx_t *kctx, const char *name_ptr, size_t name_len, uint32_t native_id);
MILOTIC_ABI const char *milotic_kahlua_arg_str(milotic_kahlua_ctx_t *kctx, uint32_t nargs, uint32_t idx, uint32_t *out_len);
MILOTIC_ABI int64_t     milotic_kahlua_arg_int(milotic_kahlua_ctx_t *kctx, uint32_t nargs, uint32_t idx, int64_t default_val);
MILOTIC_ABI uint32_t    milotic_kahlua_arg_bool(milotic_kahlua_ctx_t *kctx, uint32_t nargs, uint32_t idx);
MILOTIC_ABI int64_t     milotic_kahlua_ret_nil(milotic_kahlua_ctx_t *kctx, uint32_t nargs);
MILOTIC_ABI int64_t     milotic_kahlua_ret_bool(milotic_kahlua_ctx_t *kctx, uint32_t nargs, uint32_t b);
MILOTIC_ABI int64_t     milotic_kahlua_ret_int(milotic_kahlua_ctx_t *kctx, uint32_t nargs, int64_t val);
MILOTIC_ABI int64_t     milotic_kahlua_ret_str(milotic_kahlua_ctx_t *kctx, uint32_t nargs, const char *ptr, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_KAHLUA_H */
