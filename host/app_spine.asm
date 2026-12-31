// host/app_spine.asm — Declarative GUI Profile & Platform Import Placement for Milotic Apps
// Sapphire's `std/host_exe.asm` + `link app.main as image` own executable headers, startup,
// termination, reachability linking, and section placement. Only platform hooks and Win64
// extended DLL imports (beyond `header_gui`'s default surface) live here.

import "std/host_exe.asm" as host
import "std/os/window.asm" as oswin
import "std/os/time.asm" as ostime
import "std/os/vm.asm" as osvm
import "std/os/fs.asm" as osfs
import "std/crypto/random.asm" as osrand
import "./desktop.hydro" as desktop

if_abi darwin
	import "std/os/macos_window.asm" as mac
elseif_abi win64
	import "std/abi/win32.asm" as w32
	import "std/os/win32_csd.asm" as wcsd
	import "std/mem.hydro" as mem
	import "std/arch/cpu.asm" as scpu
	import "std/enc/codec.hydro" as codec
	import "std/compress/deflate.hydro" as deflate
	import "std/image/png.hydro" as imgpng
	import "std/bifrost/surface.hydro" as blit
	import "std/bifrost/pixel.hydro" as bfpixel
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
	import "../embedded_assets.hydro" as assets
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
	import "../kahlua/bridge.hydro" as mbridge
	import "../kahlua/c_kahlua_api.hydro" as kapi
	import "./os_bridge.hydro" as osbridge
	import "./inspector.hydro" as inspector
end

ORG_BASE  = host.ORG_BASE
PAGE_SIZE = host.PAGE_SIZE
PROC_OFF  = ((oswin.WIN_BACKEND_BYTES + 15) >> 4) << 4
BSS_BYTES = PROC_OFF + 512

if_abi win64
	dll_import _sp_k32, "KERNEL32.dll"
		ExitProcess
		GlobalAlloc
		GlobalLock
		GlobalUnlock
		GetModuleHandleA
	end

	dll_import _sp_u32, "USER32.dll"
		RegisterClassExA
		CreateWindowExA
		DefWindowProcA
		ShowWindow
		PeekMessageA
		TranslateMessage
		DispatchMessageA
		PostQuitMessage
		DestroyWindow
		GetDC
		ReleaseDC
		ReleaseCapture
		SendMessageA
		IsZoomed
		LoadCursorA
		SetCursor
		SetWindowTextA
		SetWindowLongPtrA
		GetWindowLongPtrA
		GetWindowRect
		SetWindowPos
		ShowCursor
		ClipCursor
		SetCursorPos
		ClientToScreen
		GetDpiForWindow
		SetProcessDpiAwarenessContext
		OpenClipboard
		CloseClipboard
		EmptyClipboard
		SetClipboardData
		GetClipboardData
		MsgWaitForMultipleObjects
		WaitMessage
		TrackMouseEvent
		SetCapture
		CreateIconIndirect
		DestroyIcon
	end

	dll_import _sp_g32, "GDI32.dll"
		SetDIBitsToDevice
		CreateDIBSection
		CreateBitmap
		DeleteObject
	end

	dll_import _sp_dwm, "DWMAPI.dll"
		DwmSetWindowAttribute
		DwmExtendFrameIntoClientArea
		DwmGetColorizationColor
	end

	dll_import _sp_adv, "ADVAPI32.dll"
		RegGetValueW
	end
end

region start(entry_fn)
	if_abi win64
		emit host.header(entry=_sp_win_start, text_end=_sp_text_end, data_start=_sp_data_start, data_end=_sp_data_end, mem_end=_sp_data_end + BSS_BYTES, subsystem=host.SUBSYSTEM_GUI, rdata_start=_sp_rdata_start, rdata_end=_sp_rdata_end, import_rva=_sp_idt_start, import_size=_sp_idt_end - _sp_idt_start, iat_rva=_sp_iat_start, iat_size=_sp_iat_end - _sp_iat_start)
		align 16
	_sp_win_start:
		do
			let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, r0 @ abi.ret0, fn @ abi.t0
			frame outargs 32, align 16
				addr @a0, backend
				invoke _sp_win64_init_procs
				a0 = 0
				a1 = 0
				addr @a2, backend
				movi @fn, PROC_OFF
				a2 += fn
				invoke entry_fn
				a0 := r0
				addr @fn, iat_ExitProcess
				fn = mem64[fn]
				invoke_ind @fn
			end
		end
	elseif_abi darwin
		emit host.header_gui(entry=host.gui_entry, text_end=host.gui_text_end, data_start=host.gui_data_start, data_end=host.gui_data_end, mem_end=host.gui_data_end + BSS_BYTES)
		emit host.start_main(entry_fn=_sp_darwin_start)
		align 16
	_sp_darwin_start:
		do
			let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, t0 @ abi.t0, t1 @ abi.t1
			frame save abi.lr, align 16
				addr @a2, host._host_gui_got_start
				addr @t0, backend
				movi @t1, PROC_OFF + 48
				t0 += t1
				mem64[t0] = a2
				invoke entry_fn
			end
			ret
		end
	else
		emit host.header_gui(entry=host.gui_entry, text_end=host.gui_text_end, data_start=host.gui_data_start, data_end=host.gui_data_end, mem_end=host.gui_data_end + BSS_BYTES)
		emit host.start_main(entry_fn=entry_fn)
	end
end

// Relative offsets keep the embedded package position independent.
region package(title, app_id, uiml, uiml_end, css, css_end, sdk, sdk_end, script, script_end, fonts, fonts_end, icons, icons_end, width, height, chrome), align=16
config:
	qword title - config, app_id - config
	qword uiml - config, uiml_end - uiml, css - config, css_end - css
	qword sdk - config, sdk_end - sdk, script - config, script_end - script
	qword fonts - config, fonts_end - fonts, icons - config, icons_end - icons
	dword width, height, chrome
	align 16
end

region text, exec, align=16
	// hydro: function plat_setup(spec: *desktop.DesktopAppSpec, envp: u64)
	if_abi linux
		align 16
	plat_setup:
		do
			let r_spec @ abi.arg0, r_envp @ abi.arg1, t0 @ abi.t0
			t0 = desktop.PLAT_LINUX
			mem32[r_spec + desktop.DesktopAppSpec.platform_id] = t0:32
			mem64[r_spec + desktop.DesktopAppSpec.platform_ctx] = r_envp
			t0 = 0
			mem64[r_spec + desktop.DesktopAppSpec.after_open_hook] = t0
			ret
		end
	elseif_abi darwin
		align 16
	plat_setup:
		do
			let r_spec @ abi.arg0, r_got @ abi.arg1, t0 @ abi.t0
			t0 = desktop.PLAT_DARWIN
			mem32[r_spec + desktop.DesktopAppSpec.platform_id] = t0:32
			mem64[r_spec + desktop.DesktopAppSpec.platform_ctx] = r_got
			addr @t0, _sp_darwin_after_open
			mem64[r_spec + desktop.DesktopAppSpec.after_open_hook] = t0
			ret
		end

		align 16
	_sp_darwin_after_open:
		do
			let backend @ abi.arg0, a1 @ abi.arg1
			let src @ abi.t0, dst @ abi.t1, r_bk @ abi.s0
			frame save abi.lr, abi.s0, align 16
				r_bk := backend
				dst := r_bk
				movi @a1, PROC_OFF
				dst += a1
				src = mem64[dst + 48]
				src += 112
				a1 = mem64[src + 0]
				mem64[dst + 0] = a1
				a1 = 0
				mem64[dst + 8] = a1
				a1 = mem64[src + 16]
				mem64[dst + 16] = a1
				a1 = mem64[src + 24]
				mem64[dst + 24] = a1
				a1 = mem64[src + 32]
				mem64[dst + 32] = a1
				a1 = mem64[src + 40]
				mem64[dst + 40] = a1
				backend := r_bk
				a1 := dst
				invoke mac.set_ext_procs
			end
			ret
		end
	elseif_abi win64
		align 16
	plat_setup:
		do
			let r_spec @ abi.arg0, r_procs @ abi.arg1, t0 @ abi.t0
			t0 = desktop.PLAT_WIN64
			mem32[r_spec + desktop.DesktopAppSpec.platform_id] = t0:32
			mem64[r_spec + desktop.DesktopAppSpec.platform_ctx] = r_procs
			t0 = 0
			mem64[r_spec + desktop.DesktopAppSpec.after_open_hook] = t0
			ret
		end
	end
end

region win64_helpers, exec, align=16
	if_abi win64
		align 16
	_sp_w32_translate_dispatch:
		do
			let msg @ abi.arg0, r_msg @ abi.s0, fn @ abi.t0
			frame save abi.lr, abi.s0, outargs 32, align 16
				r_msg := msg
				addr @fn, iat_TranslateMessage
				fn = mem64[fn]
				msg := r_msg
				invoke_ind @fn
				addr @fn, iat_DispatchMessageA
				fn = mem64[fn]
				msg := r_msg
				invoke_ind @fn
			end
			ret
		end

		align 16
	_sp_w32_wnd_proc:
		do
			let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
			let r0 @ abi.ret0, fn @ abi.t0
			let r_hwnd @ abi.s0, r_msg @ abi.s1, r_wp @ abi.s2, r_lp @ abi.s3
			frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, outargs 32, align 16
				if a1:32 == w32.WM_NCCREATE then
					invoke wcsd.wnd_proc
					goto .sp_wp_done
				end
				r_hwnd := a0
				r_msg := a1
				r_wp := a2
				r_lp := a3
				a0 := r_hwnd
				a1 = w32.GWLP_USERDATA
				addr @fn, iat_GetWindowLongPtrA
				fn = mem64[fn]
				invoke_ind @fn
				if r0 == 0 then
					a0 := r_hwnd
					a1 := r_msg
					a2 := r_wp
					a3 := r_lp
					invoke wcsd.wnd_proc
					goto .sp_wp_done
				end
				a0 := r0
				a1 := r_msg
				a2 := r_wp
				a3 := r_lp
				invoke wcsd.wnd_proc_msg
				.sp_wp_done:
			end
			ret
		end

		align 16
	_sp_win64_init_procs:
		do
			let a0 @ abi.arg0, a1 @ abi.arg1
			let p @ abi.s0, r_bk @ abi.s1, v @ abi.t0, slot @ abi.t1
			frame save abi.lr, abi.s0, abi.s1, outargs 32, align 16
				r_bk := a0
				p := r_bk
				movi @v, PROC_OFF
				p += v
				addr @slot, iat_DwmSetWindowAttribute
				v = mem64[slot]
				mem64[p + 0] = v
				addr @slot, iat_DwmExtendFrameIntoClientArea
				v = mem64[slot]
				mem64[p + 8] = v
				addr @slot, iat_ReleaseCapture
				v = mem64[slot]
				mem64[p + 16] = v
				addr @slot, iat_SendMessageA
				v = mem64[slot]
				mem64[p + 24] = v
				addr @slot, iat_ShowWindow
				v = mem64[slot]
				mem64[p + 32] = v
				addr @slot, iat_IsZoomed
				v = mem64[slot]
				mem64[p + 40] = v
				addr @slot, iat_LoadCursorA
				v = mem64[slot]
				mem64[p + 48] = v
				addr @slot, iat_SetCursor
				v = mem64[slot]
				mem64[p + 56] = v
				addr @slot, iat_SetWindowTextA
				v = mem64[slot]
				mem64[p + 64] = v
				addr @slot, iat_GetDC
				v = mem64[slot]
				mem64[p + 72] = v
				addr @slot, iat_ReleaseDC
				v = mem64[slot]
				mem64[p + 80] = v
				addr @slot, iat_SetDIBitsToDevice
				v = mem64[slot]
				mem64[p + 88] = v
				addr @slot, iat_CreateWindowExA
				v = mem64[slot]
				mem64[p + 96] = v
				addr @slot, iat_DestroyWindow
				v = mem64[slot]
				mem64[p + 104] = v
				addr @slot, iat_PeekMessageA
				v = mem64[slot]
				mem64[p + 112] = v
				addr @v, _sp_w32_translate_dispatch
				mem64[p + 120] = v

				p := r_bk
				movi @v, PROC_OFF + 128
				p += v
				addr @slot, iat_RegisterClassExA
				v = mem64[slot]
				mem64[p + 0] = v
				addr @slot, iat_DefWindowProcA
				v = mem64[slot]
				mem64[p + 8] = v
				addr @slot, iat_SetWindowLongPtrA
				v = mem64[slot]
				mem64[p + 16] = v
				addr @slot, iat_GetWindowLongPtrA
				v = mem64[slot]
				mem64[p + 24] = v
				addr @slot, iat_GetWindowRect
				v = mem64[slot]
				mem64[p + 32] = v
				addr @slot, iat_SetWindowPos
				v = mem64[slot]
				mem64[p + 40] = v
				addr @slot, iat_ShowCursor
				v = mem64[slot]
				mem64[p + 48] = v
				addr @slot, iat_ClipCursor
				v = mem64[slot]
				mem64[p + 56] = v
				addr @slot, iat_SetCursorPos
				v = mem64[slot]
				mem64[p + 64] = v
				addr @slot, iat_ClientToScreen
				v = mem64[slot]
				mem64[p + 72] = v
				addr @slot, iat_GetDpiForWindow
				v = mem64[slot]
				mem64[p + 80] = v
				addr @slot, iat_SetProcessDpiAwarenessContext
				v = mem64[slot]
				mem64[p + 88] = v
				addr @slot, iat_OpenClipboard
				v = mem64[slot]
				mem64[p + 96] = v
				addr @slot, iat_CloseClipboard
				v = mem64[slot]
				mem64[p + 104] = v
				addr @slot, iat_EmptyClipboard
				v = mem64[slot]
				mem64[p + 112] = v
				addr @slot, iat_SetClipboardData
				v = mem64[slot]
				mem64[p + 120] = v
				addr @slot, iat_GetClipboardData
				v = mem64[slot]
				mem64[p + 128] = v
				addr @slot, iat_GlobalAlloc
				v = mem64[slot]
				mem64[p + 136] = v
				addr @slot, iat_GlobalLock
				v = mem64[slot]
				mem64[p + 144] = v
				addr @slot, iat_GlobalUnlock
				v = mem64[slot]
				mem64[p + 152] = v
				addr @slot, iat_GetModuleHandleA
				v = mem64[slot]
				mem64[p + 160] = v

				p := r_bk
				movi @v, PROC_OFF + 296
				p += v
				addr @slot, iat_MsgWaitForMultipleObjects
				v = mem64[slot]
				mem64[p + 0] = v
				addr @slot, iat_WaitMessage
				v = mem64[slot]
				mem64[p + 8] = v
				addr @slot, iat_TrackMouseEvent
				v = mem64[slot]
				mem64[p + 16] = v
				addr @slot, iat_SetCapture
				v = mem64[slot]
				mem64[p + 24] = v
				addr @slot, iat_CreateDIBSection
				v = mem64[slot]
				mem64[p + 32] = v
				addr @slot, iat_CreateBitmap
				v = mem64[slot]
				mem64[p + 40] = v
				addr @slot, iat_CreateIconIndirect
				v = mem64[slot]
				mem64[p + 48] = v
				addr @slot, iat_DeleteObject
				v = mem64[slot]
				mem64[p + 56] = v
				addr @slot, iat_DestroyIcon
				v = mem64[slot]
				mem64[p + 64] = v
				addr @slot, iat_RegGetValueW
				v = mem64[slot]
				mem64[p + 72] = v
				addr @slot, iat_DwmGetColorizationColor
				v = mem64[slot]
				mem64[p + 80] = v
				addr @v, _sp_w32_wnd_proc
				mem64[p + 88] = v

				a0 := r_bk
				a1 := r_bk
				movi @v, PROC_OFF + 128
				a1 += v
				invoke wcsd.set_ext_procs
				a0 := r_bk
				a1 := r_bk
				movi @v, PROC_OFF + 296
				a1 += v
				invoke wcsd.set_toolkit_procs
			end
			ret
		end
	end
end

region win64_body, exec, align=16
	if_abi win64
		emit mem.text
		emit scpu.text
		emit px.text
		if_arch x86_64
			emit px.text_avx2
		end
		emit pxdisp.text
		emit simd_ops.text
		emit blit.text
		emit bfpixel.blur
		emit ostime.text
		emit osvm.text
		emit osvm.text_jit
		emit osbridge.text
		emit osfs.text
		emit osrand.text
		emit oswin.text
		emit wcsd.text
		emit math.text
		align 16
		emit math.rodata
		emit_once crc32c.rodata
		align 16
		emit color.text
		align 16
		emit color.rodata
		align 16
		emit motion.text
		emit surf.text
		emit effects.text
		emit_once crc32c.text
		emit font.text
		emit vec.text
		align 16
		emit vec.rodata
		align 16
		emit uprops.text_props
		emit mtypes.text
		align 16
		emit uprops.rodata_props
		emit mtypes.rodata
		align 16
		emit msink.text
		align 16
		emit msink.rodata
		align 16
		emit msignals.text
		emit muiml.text
		align 16
		emit msignals.rodata
		emit muiml.rodata
		align 16
		emit mcss.text
		align 16
		emit mcss.rodata
		align 16
		emit mlay.text
		align 16
		emit mlay.rodata
		align 16
		emit mprev.text
		align 16
		emit mprev.rodata
		align 16
		emit mren.text
		align 16
		emit mren.rodata
		align 16
		emit milotic.text
		align 16
		emit milotic.rodata
		align 16
		emit capi.text
		emit capi.rodata
		emit klua.text
		align 16
		emit klua.rodata
		align 16
		emit mbridge.text
		align 16
		emit mbridge.rodata
		align 16
		emit kapi.text
		align 16
		emit kapi.rodata
		align 16
		emit inspector.text
		emit desktop.text
		emit deflate.text
		emit codec.text
		emit imgpng.text
		align 16
		emit assets._access__system_css
		emit assets._asset__system_css
		emit deflate.rodata
		emit codec.rodata
		emit px.rodata
		emit inspector.rodata
		emit desktop.rodata
	end
end

region finish
	if_abi win64
		align PAGE_SIZE
	_sp_text_end:
	_sp_rdata_start:
	_sp_iat_start:
		emit _sp_k32_iat
		emit _sp_u32_iat
		emit _sp_g32_iat
		emit _sp_dwm_iat
		emit _sp_adv_iat
		emit ostime.iat
		emit osvm.iat
		emit osfs.iat
		emit osrand.iat
	_sp_iat_end:
	_sp_idt_start:
		emit _sp_k32_idt
		emit _sp_u32_idt
		emit _sp_g32_idt
		emit _sp_dwm_idt
		emit _sp_adv_idt
		emit ostime.idt
		emit osvm.idt
		emit osfs.idt
		emit osrand.idt
		fill 20, 0
	_sp_idt_end:
		align 8
		emit _sp_k32_rdata
		emit _sp_u32_rdata
		emit _sp_g32_rdata
		emit _sp_dwm_rdata
		emit _sp_adv_rdata
		emit ostime.rdata
		emit osvm.rdata
		emit osfs.rdata
		emit osrand.rdata
		align 0x1000
	_sp_rdata_end:
	_sp_data_start:
		align PAGE_SIZE
	_sp_data_end:
	else
		emit host.gui_data
		emit host.gui_end
	end
end

region bss, nobits, align=16
backend:
	reserve u8[BSS_BYTES], align=16
end
