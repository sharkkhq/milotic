// espresso/c_espresso_abi.asm — Decoupled Relocatable Object for Milotic + Espresso ES2025 JS
// Exports `milotic_espresso_*` and links cleanly with `milotic.o` inside `libmilotic_espresso.{a,so}`:
//   - Zero libc, zero OS syscalls, zero global mutable state
//   - Zero duplicate Milotic code (calls `milotic_*` via `extern` in `script/milotic_ext.asm`)

import "../script/milotic_ext.asm" as mext
import "espresso/lib.asm" as espr
import "./bridge.hydro" as ebridge
import "./c_espresso_api.hydro" as eapi

export milotic_espresso_sdk_js, function
export milotic_espresso_footprint, function
export milotic_espresso_init, function
export milotic_espresso_destroy, function
export milotic_espresso_ui, function
export milotic_espresso_set_fuel, function
export milotic_espresso_gc_collect, function
export milotic_espresso_enable_jit, function
export milotic_espresso_eval, function
export milotic_espresso_last_output, function
export milotic_espresso_pump, function
export milotic_espresso_fire_interval, function
export milotic_espresso_notify_resize, function
export milotic_espresso_notify_appearance, function
export milotic_espresso_supply_clipboard, function
export milotic_espresso_dismiss_toast, function
export milotic_espresso_poll_action, function
export milotic_espresso_tick, function
export milotic_espresso_paint, function
export milotic_espresso_paint_rgba, function

alias milotic_espresso_footprint         = eapi.milotic_espresso_footprint
alias milotic_espresso_destroy           = eapi.milotic_espresso_destroy
alias milotic_espresso_ui                = eapi.milotic_espresso_ui
alias milotic_espresso_set_fuel          = eapi.milotic_espresso_set_fuel
alias milotic_espresso_gc_collect        = eapi.milotic_espresso_gc_collect
alias milotic_espresso_enable_jit        = eapi.milotic_espresso_enable_jit
alias milotic_espresso_eval              = eapi.milotic_espresso_eval
alias milotic_espresso_last_output       = eapi.milotic_espresso_last_output
alias milotic_espresso_pump              = eapi.milotic_espresso_pump
alias milotic_espresso_fire_interval     = eapi.milotic_espresso_fire_interval
alias milotic_espresso_notify_resize     = eapi.milotic_espresso_notify_resize
alias milotic_espresso_notify_appearance = eapi.milotic_espresso_notify_appearance
alias milotic_espresso_supply_clipboard  = eapi.milotic_espresso_supply_clipboard
alias milotic_espresso_dismiss_toast     = eapi.milotic_espresso_dismiss_toast
alias milotic_espresso_poll_action       = eapi.milotic_espresso_poll_action
alias milotic_espresso_tick              = eapi.milotic_espresso_tick
alias milotic_espresso_paint             = eapi.milotic_espresso_paint
alias milotic_espresso_paint_rgba        = eapi.milotic_espresso_paint_rgba

region text, alloc, exec, align=16

milotic_espresso_sdk_js:
	do
		let out_len @ abi.arg0, len_val @ abi.t0, r0 @ abi.ret0
		movi @len_val, sdk_js_end - sdk_js_start
		if out_len ~= 0 then
			mem64[out_len] = len_val
		end
		addr @r0, sdk_js_start
		ret
	end

milotic_espresso_init:
if_abi win64_x64
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let t0 @ abi.t0, r0 @ abi.ret0, r_s0 @ abi.s0
		frame save abi.lr, abi.s0, outargs 48, align 16
			addr @t0, eapi.espresso_dispatch_entry
			mov qword [rsp + 32], @t0
			invoke eapi.milotic_espresso_init_core
			if r0 ~= 0 then
				r_s0 := r0
				a0 := r_s0
				addr @a1, sdk_js_start
				movi @a2, sdk_js_end - sdk_js_start
				a3 = 0
				invoke eapi.milotic_espresso_eval
				if r0 ~= 0 then
					a0 := r_s0
					invoke eapi.milotic_espresso_destroy
					r0 = 0
				else
					r0 := r_s0
				end
			end
		end
		ret
	end
else
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, a4 @ abi.arg4
		let r0 @ abi.ret0, r_s0 @ abi.s0
		frame save abi.lr, abi.s0, align 16
			addr @a4, eapi.espresso_dispatch_entry
			invoke eapi.milotic_espresso_init_core
			if r0 ~= 0 then
				r_s0 := r0
				a0 := r_s0
				addr @a1, sdk_js_start
				movi @a2, sdk_js_end - sdk_js_start
				a3 = 0
				invoke eapi.milotic_espresso_eval
				if r0 ~= 0 then
					a0 := r_s0
					invoke eapi.milotic_espresso_destroy
					r0 = 0
				else
					r0 := r_s0
				end
			end
		end
		ret
	end
end

	align 16
sdk_js_start:
	incbin "./sdk_ui.js"
sdk_js_end:
	byte 0
	align 16

	emit mext.text
	emit ebridge.text
	align 16
	emit ebridge.rodata
	align 16
	emit eapi.text
	align 16
	emit eapi.rodata
	align 16
	emit espr.text
	align 16
	emit espr.rodata
end
