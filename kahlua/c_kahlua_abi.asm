// kahlua/c_kahlua_abi.asm — Freestanding Dual-Arch Batteries-Included C ABI Object
// Bundles Milotic UI + Kahlua Lua 5.5 VM + Portable UI Bridge + embedded styles/system.css
// + embedded kahlua/sdk_ui.lua into a single relocatable ELF64 object (libmilotic_kahlua.a / .so):
//   - Zero libc calls, zero OS syscalls, zero global mutable state
//   - Strictly STB_GLOBAL `milotic_*` & `milotic_kahlua_*` symbols (all internals STB_LOCAL)

import "std/mem.hydro" as mem
import "std/arch/cpu.asm" as scpu
import "std/enc/codec.hydro" as codec
import "std/compress/deflate.hydro" as deflate
import "std/image/png.hydro" as png
import "std/bifrost/surface.hydro" as blit
import "std/bifrost/drivers/cpu_pixel.hydro" as px
import "std/bifrost/drivers/cpu_pixel_dispatch.hydro" as pxdisp
import "../simd_ops.hydro" as simd_ops
import "std/math/fixed.hydro" as math
import "../ui_color.hydro" as color
import "../ui_motion.hydro" as motion
import "../ui_surface.hydro" as surf
import "../ui_effects.hydro" as effects
import "std/font/glyf.hydro" as font
import "std/hash/crc32c.hydro" as crc32c
import "std/vex/vex.hydro" as vec
import "std/unicode.hydro" as uprops
import "../types.hydro" as mtypes
import "../render_sink.hydro" as msink
import "../signals.hydro" as msignals
import "../uiml.hydro" as muiml
import "../css.hydro" as mcss
import "../layout.hydro" as mlay
import "../desktop_preview.hydro" as mprev
import "../render.hydro" as mren
import "../milotic.hydro" as milotic
import "../c_api.hydro" as capi
import "kahlua/lib.asm" as klua
import "./bridge.hydro" as mbridge
import "./c_kahlua_api.hydro" as kapi

// ============================================================================
// Public C ABI Exports: All `milotic_*` (UI) + All `milotic_kahlua_*` (Lua 5.5)
// ============================================================================

export milotic_default_css, function
export milotic_load_default_css, function
export milotic_paint_quads, function
export milotic_kahlua_sdk_lua, function
export milotic_kahlua_init, function

// Core Milotic UI C ABI exports
alias milotic_footprint           = capi.milotic_footprint
alias milotic_init                = capi.milotic_init
alias milotic_set_host_policy          = capi.milotic_set_host_policy
alias milotic_get_host_policy          = capi.milotic_get_host_policy
alias milotic_set_window_controls      = capi.milotic_set_window_controls
alias milotic_set_header_scheme        = capi.milotic_set_header_scheme
alias milotic_set_node_stripes         = capi.milotic_set_node_stripes
alias milotic_set_font_fallback   = capi.milotic_set_font_fallback
alias milotic_inspect_fonts       = capi.milotic_inspect_fonts
alias milotic_load_fonts_glyf          = capi.milotic_load_fonts_glyf
alias milotic_load_icons_vpk           = capi.milotic_load_icons_vpk
alias milotic_set_media_slots          = capi.milotic_set_media_slots
alias milotic_set_atlases              = capi.milotic_set_atlases
alias milotic_set_skins                = capi.milotic_set_skins
alias milotic_compose_folder_peek_rgba = capi.milotic_compose_folder_peek_rgba
alias milotic_set_appearance      = capi.milotic_set_appearance
alias milotic_set_scale           = capi.milotic_set_scale
alias milotic_set_reduce_motion   = capi.milotic_set_reduce_motion
alias milotic_load_uiml           = capi.milotic_load_uiml
alias milotic_load_css            = capi.milotic_load_css
alias milotic_append_css          = capi.milotic_append_css
alias milotic_tick                = capi.milotic_tick
alias milotic_next_anim_delay_ns  = capi.milotic_next_anim_delay_ns
alias milotic_dirty_rects         = capi.milotic_dirty_rects
alias milotic_paint               = capi.milotic_paint
alias milotic_paint_rgba          = capi.milotic_paint_rgba
alias milotic_paint_over          = capi.milotic_paint_over
alias milotic_paint_over_rgba     = capi.milotic_paint_over_rgba
alias milotic_pointer_move        = capi.milotic_pointer_move
alias milotic_pointer_leave       = capi.milotic_pointer_leave
alias milotic_pointer_button      = capi.milotic_pointer_button
alias milotic_scroll              = capi.milotic_scroll
alias milotic_key                 = capi.milotic_key
alias milotic_paste_utf8          = capi.milotic_paste_utf8
alias milotic_set_backdrop        = capi.milotic_set_backdrop
alias milotic_set_maximized       = capi.milotic_set_maximized
alias milotic_cursor              = capi.milotic_cursor
alias milotic_register_cursor     = capi.milotic_register_cursor
alias milotic_set_cursor_override = capi.milotic_set_cursor_override
alias milotic_cursor_image        = capi.milotic_cursor_image
alias milotic_has_pointer_capture = capi.milotic_has_pointer_capture
alias milotic_take_event_error          = capi.milotic_take_event_error
alias milotic_peek_event          = capi.milotic_peek_event
alias milotic_poll_event          = capi.milotic_poll_event
alias milotic_inspect             = capi.milotic_inspect
alias milotic_inspect_node        = capi.milotic_inspect_node
alias milotic_inspect_pick        = capi.milotic_inspect_pick
alias milotic_inspect_rules       = capi.milotic_inspect_rules
alias milotic_inspect_binding     = capi.milotic_inspect_binding
alias milotic_node_handle         = capi.milotic_node_handle
alias milotic_resolve_handle      = capi.milotic_resolve_handle
alias milotic_find                = capi.milotic_find
alias milotic_get_node_rect       = capi.milotic_get_node_rect
alias milotic_get_viewport_rect   = capi.milotic_get_viewport_rect
alias milotic_add_node            = capi.milotic_add_node
alias milotic_add_named_node      = capi.milotic_add_named_node
alias milotic_clear_children      = capi.milotic_clear_children
alias milotic_set_id              = capi.milotic_set_id
alias milotic_observe           = capi.milotic_observe
alias milotic_begin_reaction           = capi.milotic_begin_reaction
alias milotic_end_reaction           = capi.milotic_end_reaction
alias milotic_register_handler           = capi.milotic_register_handler
alias milotic_validate_handlers           = capi.milotic_validate_handlers
alias milotic_dispatch           = capi.milotic_dispatch
alias milotic_event_get           = capi.milotic_event_get
alias milotic_event_control           = capi.milotic_event_control
alias milotic_state_get           = capi.milotic_state_get
alias milotic_state_set           = capi.milotic_state_set
alias milotic_set_text            = capi.milotic_set_text
alias milotic_set_text_value      = capi.milotic_set_text_value
alias milotic_get_text            = capi.milotic_get_text
alias milotic_get_text_value      = capi.milotic_get_text_value
alias milotic_set_value           = capi.milotic_set_value
alias milotic_get_value           = capi.milotic_get_value
alias milotic_set_checked         = capi.milotic_set_checked
alias milotic_get_checked         = capi.milotic_get_checked
alias milotic_add_class           = capi.milotic_add_class
alias milotic_remove_class        = capi.milotic_remove_class
alias milotic_set_disabled        = capi.milotic_set_disabled
alias milotic_set_icon            = capi.milotic_set_icon
alias milotic_set_tooltip         = capi.milotic_set_tooltip
alias milotic_handler_slot        = capi.milotic_handler_slot
alias milotic_set_handler         = capi.milotic_set_handler
alias milotic_set_active_child    = capi.milotic_set_active_child
alias milotic_focus               = capi.milotic_focus
alias milotic_scroll_to           = capi.milotic_scroll_to
alias milotic_menu_begin          = capi.milotic_menu_begin
alias milotic_menu_add_item       = capi.milotic_menu_add_item
alias milotic_menu_finish         = capi.milotic_menu_finish
alias milotic_menu_dismiss        = capi.milotic_menu_dismiss
alias milotic_popover_show        = capi.milotic_popover_show
alias milotic_popover_dismiss     = capi.milotic_popover_dismiss
alias milotic_dialog_open         = capi.milotic_dialog_open
alias milotic_dialog_dismiss      = capi.milotic_dialog_dismiss
alias milotic_chooser_open        = capi.milotic_chooser_open
alias milotic_chooser_add_entry   = capi.milotic_chooser_add_entry
alias milotic_chooser_dismiss     = capi.milotic_chooser_dismiss

// Milotic + Kahlua C ABI exports
alias milotic_kahlua_footprint           = kapi.milotic_kahlua_footprint
alias milotic_kahlua_ui                  = kapi.milotic_kahlua_ui
alias milotic_kahlua_set_fuel            = kapi.milotic_kahlua_set_fuel
alias milotic_kahlua_seed                = kapi.milotic_kahlua_seed
alias milotic_kahlua_gc_step             = kapi.milotic_kahlua_gc_step
alias milotic_kahlua_set_limit           = kapi.milotic_kahlua_set_limit
alias milotic_kahlua_get_limit           = kapi.milotic_kahlua_get_limit
alias milotic_kahlua_set_jit_slab        = kapi.milotic_kahlua_set_jit_slab
alias milotic_kahlua_load_kbc1           = kapi.milotic_kahlua_load_kbc1
alias milotic_kahlua_eval                = kapi.milotic_kahlua_eval
alias milotic_kahlua_last_output         = kapi.milotic_kahlua_last_output
alias milotic_kahlua_pump                = kapi.milotic_kahlua_pump
alias milotic_kahlua_fire_interval       = kapi.milotic_kahlua_fire_interval
alias milotic_kahlua_notify_resize       = kapi.milotic_kahlua_notify_resize
alias milotic_kahlua_notify_appearance   = kapi.milotic_kahlua_notify_appearance
alias milotic_kahlua_supply_clipboard    = kapi.milotic_kahlua_supply_clipboard
alias milotic_kahlua_dismiss_toast       = kapi.milotic_kahlua_dismiss_toast
alias milotic_kahlua_tick                = kapi.milotic_kahlua_tick
alias milotic_kahlua_paint               = kapi.milotic_kahlua_paint
alias milotic_kahlua_paint_rgba          = kapi.milotic_kahlua_paint_rgba
alias milotic_kahlua_poll_action         = kapi.milotic_kahlua_poll_action
alias milotic_kahlua_set_custom_dispatch = kapi.milotic_kahlua_set_custom_dispatch
alias milotic_kahlua_userdata            = kapi.milotic_kahlua_userdata
alias milotic_kahlua_register_native     = kapi.milotic_kahlua_register_native
alias milotic_kahlua_arg_str             = kapi.milotic_kahlua_arg_str
alias milotic_kahlua_arg_int             = kapi.milotic_kahlua_arg_int
alias milotic_kahlua_arg_bool            = kapi.milotic_kahlua_arg_bool
alias milotic_kahlua_ret_nil             = kapi.milotic_kahlua_ret_nil
alias milotic_kahlua_ret_bool            = kapi.milotic_kahlua_ret_bool
alias milotic_kahlua_ret_int             = kapi.milotic_kahlua_ret_int
alias milotic_kahlua_ret_str             = kapi.milotic_kahlua_ret_str

export milotic_footprint, function
export milotic_init, function
export milotic_set_host_policy, function
export milotic_get_host_policy, function
export milotic_set_window_controls, function
export milotic_set_header_scheme, function
export milotic_set_node_stripes, function
export milotic_set_font_fallback, function
export milotic_inspect_fonts, function
export milotic_load_fonts_glyf, function
export milotic_load_icons_vpk, function
export milotic_set_media_slots, function
export milotic_set_atlases, function
export milotic_set_skins, function
export milotic_compose_folder_peek_rgba, function
export milotic_set_appearance, function
export milotic_set_scale, function
export milotic_set_reduce_motion, function
export milotic_load_uiml, function
export milotic_load_css, function
export milotic_append_css, function
export milotic_tick, function
export milotic_next_anim_delay_ns, function
export milotic_dirty_rects, function
export milotic_paint, function
export milotic_paint_rgba, function
export milotic_paint_over, function
export milotic_paint_over_rgba, function
export milotic_pointer_move, function
export milotic_pointer_leave, function
export milotic_pointer_button, function
export milotic_scroll, function
export milotic_key, function
export milotic_paste_utf8, function
export milotic_set_backdrop, function
export milotic_set_maximized, function
export milotic_cursor, function
export milotic_register_cursor, function
export milotic_set_cursor_override, function
export milotic_cursor_image, function
export milotic_has_pointer_capture, function
export milotic_take_event_error, function
export milotic_peek_event, function
export milotic_poll_event, function
export milotic_inspect, function
export milotic_inspect_node, function
export milotic_inspect_pick, function
export milotic_inspect_rules, function
export milotic_inspect_binding, function
export milotic_node_handle, function
export milotic_resolve_handle, function
export milotic_find, function
export milotic_get_node_rect, function
export milotic_get_viewport_rect, function
export milotic_add_node, function
export milotic_add_named_node, function
export milotic_clear_children, function
export milotic_set_id, function
export milotic_observe, function
export milotic_begin_reaction, function
export milotic_end_reaction, function
export milotic_register_handler, function
export milotic_validate_handlers, function
export milotic_dispatch, function
export milotic_event_get, function
export milotic_event_control, function
export milotic_state_get, function
export milotic_state_set, function
export milotic_set_text, function
export milotic_set_text_value, function
export milotic_get_text, function
export milotic_get_text_value, function
export milotic_set_value, function
export milotic_get_value, function
export milotic_set_checked, function
export milotic_get_checked, function
export milotic_add_class, function
export milotic_remove_class, function
export milotic_set_disabled, function
export milotic_set_icon, function
export milotic_set_tooltip, function
export milotic_handler_slot, function
export milotic_set_handler, function
export milotic_set_active_child, function
export milotic_focus, function
export milotic_scroll_to, function
export milotic_menu_begin, function
export milotic_menu_add_item, function
export milotic_menu_finish, function
export milotic_menu_dismiss, function
export milotic_popover_show, function
export milotic_popover_dismiss, function
export milotic_dialog_open, function
export milotic_dialog_dismiss, function
export milotic_chooser_open, function
export milotic_chooser_add_entry, function
export milotic_chooser_dismiss, function

export milotic_kahlua_footprint, function
export milotic_kahlua_ui, function
export milotic_kahlua_set_fuel, function
export milotic_kahlua_seed, function
export milotic_kahlua_gc_step, function
export milotic_kahlua_set_limit, function
export milotic_kahlua_get_limit, function
export milotic_kahlua_set_jit_slab, function
export milotic_kahlua_load_kbc1, function
export milotic_kahlua_eval, function
export milotic_kahlua_last_output, function
export milotic_kahlua_pump, function
export milotic_kahlua_fire_interval, function
export milotic_kahlua_notify_resize, function
export milotic_kahlua_notify_appearance, function
export milotic_kahlua_supply_clipboard, function
export milotic_kahlua_dismiss_toast, function
export milotic_kahlua_tick, function
export milotic_kahlua_paint, function
export milotic_kahlua_paint_rgba, function
export milotic_kahlua_poll_action, function
export milotic_kahlua_set_custom_dispatch, function
export milotic_kahlua_userdata, function
export milotic_kahlua_register_native, function
export milotic_kahlua_arg_str, function
export milotic_kahlua_arg_int, function
export milotic_kahlua_arg_bool, function
export milotic_kahlua_ret_nil, function
export milotic_kahlua_ret_bool, function
export milotic_kahlua_ret_int, function
export milotic_kahlua_ret_str, function

// ============================================================================
// Read-Only Data: Embedded system.css + sdk_ui.lua + Emitted Rodata
// ============================================================================

region rodata, alloc, align=16
    sys_css_start:
        incbin "../styles/system.css"
    sys_css_end:
        byte 0

    sdk_ui_start:
        incbin "./sdk_ui.lua"
    sdk_ui_end:
        byte 0

    emit deflate.rodata
    emit codec.rodata
    emit px.rodata
    emit math.rodata
    emit_once crc32c.rodata
    emit color.rodata
    emit vec.rodata
    emit uprops.rodata_props
    emit mtypes.rodata
    emit msink.rodata
    emit msignals.rodata
    emit muiml.rodata
    emit mcss.rodata
    emit mlay.rodata
    emit mprev.rodata
    emit milotic.rodata
    emit mbridge.rodata
end

// ============================================================================
// Executable Text: Embedded CSS/SDK Entry Points + Emitted Libraries
// ============================================================================

region text, alloc, exec, align=16

// const char *milotic_default_css(size_t *out_len)
milotic_default_css:
    do
        let out_len @ abi.arg0
        let len_val @ abi.t0
        let r0      @ abi.ret0
        movi @len_val, sys_css_end - sys_css_start
        if out_len ~= 0 then
            mem64[out_len] = len_val
        end
        addr @r0, sys_css_start
        ret
    end

// uint32_t milotic_load_default_css(milotic_ctx_t *ctx, milotic_diagnostic_t *out_diag)
milotic_load_default_css:
    do
        let ctx      @ abi.arg0
        let out_diag @ abi.arg1
        let a1       @ abi.arg1
        let a2       @ abi.arg2
        let a3       @ abi.arg3
        frame save abi.lr align 16
            a3 := out_diag
            addr @a1, sys_css_start
            movi @a2, sys_css_end - sys_css_start
            invoke capi.milotic_load_css
        end
        ret
    end

// uint32_t milotic_paint_quads(milotic_ctx_t *ctx, int32_t vp_w, int32_t vp_h,
//     milotic_quad_instance_t *out_quads, uint32_t cap, uint32_t *out_count, uint32_t *out_overflow)
milotic_paint_quads:
    if_abi win64_x64
        do
            let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
            let t0 @ abi.t0, t1 @ abi.t1
            mov r10, qword [rsp + 40]
            mov r11, qword [rsp + 48]
            mov rax, qword [rsp + 56]
            frame save abi.lr, locals(args: u8[capi.PaintQuadsArgs.SIZE]) align 16
                mem64[stack + frame.args + capi.PaintQuadsArgs.ctx] = a0
                mem32[stack + frame.args + capi.PaintQuadsArgs.vp_w] = a1:32
                mem32[stack + frame.args + capi.PaintQuadsArgs.vp_h] = a2:32
                mem64[stack + frame.args + capi.PaintQuadsArgs.out_quads] = a3
                mem32[stack + frame.args + capi.PaintQuadsArgs.cap] = t0:32
                mem64[stack + frame.args + capi.PaintQuadsArgs.out_count] = t1
                mem64[stack + frame.args + capi.PaintQuadsArgs.out_overflow] = rax
                addr_stack @a0, frame.args
                invoke capi.milotic_paint_quads_impl
            end
            ret
        end
    else
        do
            let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
            let a3 @ abi.arg3, a4 @ abi.arg4, a5 @ abi.arg5
            let t0 @ abi.t0
            if_arch x86_64
                mov r10, qword [rsp + 8]
            elseif_arch aarch64
                mov x9, x6
            end
            frame save abi.lr, locals(args: u8[capi.PaintQuadsArgs.SIZE]) align 16
                mem64[stack + frame.args + capi.PaintQuadsArgs.ctx] = a0
                mem32[stack + frame.args + capi.PaintQuadsArgs.vp_w] = a1:32
                mem32[stack + frame.args + capi.PaintQuadsArgs.vp_h] = a2:32
                mem64[stack + frame.args + capi.PaintQuadsArgs.out_quads] = a3
                mem32[stack + frame.args + capi.PaintQuadsArgs.cap] = a4:32
                mem64[stack + frame.args + capi.PaintQuadsArgs.out_count] = a5
                mem64[stack + frame.args + capi.PaintQuadsArgs.out_overflow] = t0
                addr_stack @a0, frame.args
                invoke capi.milotic_paint_quads_impl
            end
            ret
        end
    end

// const char *milotic_kahlua_sdk_lua(size_t *out_len)
milotic_kahlua_sdk_lua:
    do
        let out_len @ abi.arg0
        let len_val @ abi.t0
        let r0      @ abi.ret0
        movi @len_val, sdk_ui_end - sdk_ui_start
        if out_len ~= 0 then
            mem64[out_len] = len_val
        end
        addr @r0, sdk_ui_start
        ret
    end

// milotic_kahlua_ctx_t *milotic_kahlua_init(void *arena, size_t bytes, const milotic_limits_t *lim, size_t lua_heap)
milotic_kahlua_init:
    do
        let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
        let r0 @ abi.ret0
        let r_s0 @ abi.s0
        frame save abi.lr, abi.s0 align 16
            addr @a4, kapi.kahlua_dispatch_entry
            invoke kapi.milotic_kahlua_init_core
            if r0 ~= 0 then
                r_s0 := r0
                a0 := r_s0
                addr @a1, sdk_ui_start
                movi @a2, sdk_ui_end - sdk_ui_start
                a3 = 0
                invoke kapi.milotic_kahlua_eval
                if r0 ~= 0 then
                    r0 = 0
                else
                    r0 := r_s0
                end
            end
        end
        ret
    end

    emit mem.text
    emit scpu.text
    emit px.text
    if_arch x86_64
        emit px.text_avx2
    end
    emit pxdisp.text
    emit simd_ops.text
    emit blit.text
    emit deflate.text
    emit codec.text
    emit png.text
    emit math.text
    emit color.text
    emit motion.text
    emit surf.text
    emit effects.text
    emit_once crc32c.text
    emit font.text
    emit vec.text
    emit uprops.text_props
    emit mtypes.text
    emit msink.text
    emit msignals.text
    emit muiml.text
    emit mcss.text
    emit mlay.text
    emit mprev.text
    emit mren.text
    emit mren.rodata
    emit milotic.text
    emit capi.text
    emit capi.rodata
    emit klua.text
    emit klua.rodata
    emit mbridge.text
    emit kapi.text
    emit kapi.rodata
end
