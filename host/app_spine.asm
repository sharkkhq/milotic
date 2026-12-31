// host/app_spine.asm — Zero-Boilerplate Cross-OS Native GUI Executable Spine for Milotic Apps
// Targets:
//   - Linux   (`sysv_x64`, `aapcs64`)     -> ELF64 (Wayland / X11)
//   - macOS   (`darwin_a64`, `darwin_x64`) -> Mach-O 64 + Chained Fixups + --sign-macho (AppKit/Cocoa)
//   - Windows (`win64_a64`, `win64_x64`)   -> PE32+ GUI (Win32 / DWM CSD + composed IAT/IDT)
//
// Emits 0 bytes on import. Apps instantiate `header`, `entry`, `text`, `rodata`, `rdata`, `data`,
// `linkedit`, and `bss` regions around their embedded `incbin` UIML / CSS / stripped KBC1 assets.

import "std/host_exe.asm" as host
import "std/mem.hydro" as mem
import "std/arch/cpu.asm" as scpu
import "std/enc/codec.hydro" as codec
import "std/compress/deflate.hydro" as deflate
import "std/image/png.hydro" as imgpng
import "std/bifrost/surface.hydro" as blit
import "std/bifrost/drivers/cpu_pixel.hydro" as px
import "std/bifrost/drivers/cpu_pixel_dispatch.hydro" as pxdisp
import "../simd_ops.hydro" as simd_ops
import "std/abi/window.asm" as wabi
import "std/os/window.asm" as oswin
import "std/os/time.asm" as ostime
import "std/os/vm.asm" as osvm
import "std/os/fs.asm" as osfs
import "std/crypto/random.asm" as osrand

if_abi linux
	import "std/os/linux.asm" as lsys
	import "std/os/wayland.asm" as wl_os
	import "std/os/x11.asm" as x11_os
	import "std/os/linux_window.asm" as lwin
elseif_abi darwin
	import "std/os/macos_window.asm" as mac
elseif_abi win64
	import "std/abi/pe64.asm" as pe
	import "std/pe64_exe.asm" as pe_exe
	import "std/abi/win32.asm" as w32
	import "std/os/win32_csd.asm" as wcsd
end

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
import "../kahlua/bridge.hydro" as mbridge
import "../kahlua/c_kahlua_api.hydro" as kapi
import "./os_bridge.hydro" as osbridge
import "./inspector.hydro" as inspector
import "./desktop.hydro" as desktop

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

// ---- 1. Executable Header ----
region header(entry, text_end, data_start, data_end, mem_end)
	if_abi win64
		emit host.header(entry=entry, text_end=text_end, data_start=data_start, data_end=data_end, mem_end=mem_end, subsystem=host.SUBSYSTEM_GUI, rdata_start=_sp_rdata_start, rdata_end=_sp_rdata_end, import_rva=_sp_idt_start, import_size=_sp_idt_end - _sp_idt_start, iat_rva=_sp_iat_start, iat_size=_sp_iat_end - _sp_iat_start)
	else
		emit host.header_gui(entry=entry, text_end=text_end, data_start=data_start, data_end=data_end, mem_end=mem_end)
	end
end

// ---- 2. Entry Point & Spec Construction ----
region entry(title, app_id, uiml, uiml_end, css, css_end, sdk, sdk_end, script, script_end, bss, fonts=empty_blob, fonts_end=empty_blob, icons=empty_blob, icons_end=empty_blob, width=760, height=500, chrome=0, lua_heap=2097152)
_start:
	if_abi win64
		if_arch aarch64
			stp x29, x30, [sp, -16]!
			mov x29, sp
			mov x0, 0
			mov x1, 0
			mov x2, 0
			bl _sp_main
			adrp x9, iat_ExitProcess
			add x9, x9, iat_ExitProcess & 0xfff
			ldr x9, [x9]
			blr x9
			ldp x29, x30, [sp], 16
			ret
		elseif_arch x86_64
			sub rsp, 40
			xor ecx, ecx
			xor edx, edx
			xor r8d, r8d
			call _sp_main
			mov rcx, rax
			call qword [rel iat_ExitProcess]
			add rsp, 40
			ret
		end
	else
		emit host.start_main(entry_fn=_sp_main)
	end

	align 16
_sp_main:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let t0 @ abi.t0, t1 @ abi.t1
		let r_argc @ abi.s0, r_argv @ abi.s1, r_envp @ abi.s2, r_spec @ abi.s3
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, locals(spec: u8[desktop.DesktopAppSpec.SIZE]), align 16
			r_argc := a0 // argc
			r_argv := a1 // argv
			r_envp := a2 // envp

			addr_stack @r_spec, frame.spec
			a0 := r_spec
			a1 = 0
			movi @a2, desktop.DesktopAppSpec.SIZE
			invoke mem.set

			addr @t0, title
			mem64[r_spec + desktop.DesktopAppSpec.title_z] = t0
			addr @t0, app_id
			mem64[r_spec + desktop.DesktopAppSpec.app_id_z] = t0

			addr @t0, _sp_sys_css_start
			mem64[r_spec + desktop.DesktopAppSpec.default_css] = t0
			movi @t0, _sp_sys_css_end - _sp_sys_css_start
			mem64[r_spec + desktop.DesktopAppSpec.default_css_len] = t0

			addr @t0, css
			mem64[r_spec + desktop.DesktopAppSpec.app_css] = t0
			movi @t0, css_end - css
			mem64[r_spec + desktop.DesktopAppSpec.app_css_len] = t0

			addr @t0, uiml
			mem64[r_spec + desktop.DesktopAppSpec.uiml] = t0
			movi @t0, uiml_end - uiml
			mem64[r_spec + desktop.DesktopAppSpec.uiml_len] = t0

			addr @t0, sdk
			mem64[r_spec + desktop.DesktopAppSpec.sdk_script] = t0
			movi @t0, sdk_end - sdk
			mem64[r_spec + desktop.DesktopAppSpec.sdk_script_len] = t0

			addr @t0, script
			mem64[r_spec + desktop.DesktopAppSpec.app_script] = t0
			movi @t0, script_end - script
			mem64[r_spec + desktop.DesktopAppSpec.app_script_len] = t0

			addr @t0, fonts
			mem64[r_spec + desktop.DesktopAppSpec.fonts_glyf] = t0
			movi @t0, fonts_end - fonts
			mem64[r_spec + desktop.DesktopAppSpec.fonts_glyf_len] = t0

			addr @t0, icons
			mem64[r_spec + desktop.DesktopAppSpec.icons_vpk] = t0
			movi @t0, icons_end - icons
			mem64[r_spec + desktop.DesktopAppSpec.icons_vpk_len] = t0

			movi @t0, width
			mem32[r_spec + desktop.DesktopAppSpec.width_pt] = t0:32
			movi @t0, height
			mem32[r_spec + desktop.DesktopAppSpec.height_pt] = t0:32
			movi @t0, chrome
			mem32[r_spec + desktop.DesktopAppSpec.chrome_mode] = t0:32

			movi @t0, lua_heap
			mem64[r_spec + desktop.DesktopAppSpec.lua_heap_bytes] = t0

			addr @t0, bss
			mem64[r_spec + desktop.DesktopAppSpec.win_backend_ptr] = t0
			movi @t0, oswin.WIN_BACKEND_BYTES
			mem64[r_spec + desktop.DesktopAppSpec.win_backend_bytes] = t0

			addr @t0, kapi.kahlua_dispatch_entry
			mem64[r_spec + desktop.DesktopAppSpec.dispatch_fn] = t0

			mem64[r_spec + desktop.DesktopAppSpec.argc] = r_argc
			mem64[r_spec + desktop.DesktopAppSpec.argv] = r_argv

			a0 := r_spec
			a1 := r_envp
			invoke _sp_plat_setup

			a0 := r_spec
			invoke desktop.desktop_run
		end
		ret
	end
end

// ---- 3. Runtime Code Region ----
region text, align=16
	if_abi linux
		align 16
	_sp_plat_setup:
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
	_sp_plat_setup:
		do
			let r_spec @ abi.arg0, t0 @ abi.t0
			t0 = desktop.PLAT_DARWIN
			mem32[r_spec + desktop.DesktopAppSpec.platform_id] = t0:32
			addr @t0, host._host_gui_got_start
			mem64[r_spec + desktop.DesktopAppSpec.platform_ctx] = t0
			addr @t0, _sp_darwin_after_open
			mem64[r_spec + desktop.DesktopAppSpec.after_open_hook] = t0
			ret
		end

		// Safely copy MacExtProcs from chained-fixups GOT (+112) and clear k_cg_color_space_srgb
		// (avoiding CFStringRef* double-indirection so macos_window uses its NSString sRGB fallback)
		align 16
	_sp_darwin_after_open:
		do
			let backend @ abi.arg0, a1 @ abi.arg1
			let src @ abi.t0, dst @ abi.t1, r_bk @ abi.s0
			frame save abi.lr, abi.s0, align 16
				r_bk := backend
				addr @src, host._host_gui_got_start
				src += 112
				dst := r_bk
				movi @a1, PROC_OFF
				dst += a1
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
	_sp_plat_setup:
		do
			let r_spec @ abi.arg0, r_sp @ abi.s0, r_bk @ abi.s1, t0 @ abi.t0
			frame save abi.lr, abi.s0, abi.s1, align 16
				r_sp := r_spec
				r_bk = mem64[r_sp + desktop.DesktopAppSpec.win_backend_ptr]
				r_spec := r_bk
				invoke _sp_win64_init_procs
				t0 = desktop.PLAT_WIN64
				mem32[r_sp + desktop.DesktopAppSpec.platform_id] = t0:32
				movi @t0, PROC_OFF
				t0 += r_bk
				mem64[r_sp + desktop.DesktopAppSpec.platform_ctx] = t0
				t0 = 0
				mem64[r_sp + desktop.DesktopAppSpec.after_open_hook] = t0
			end
			ret
		end

		// Helper combining TranslateMessage(msg) + DispatchMessageA(msg) so WM_CHAR/EV_TEXT fires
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

		// Populate Win32CsdProcs, Win32CsdExtProcs & Win32CsdToolkitProcs from resolved IAT slots
		align 16
	_sp_win64_init_procs:
		do
			let a0 @ abi.arg0, a1 @ abi.arg1
			let p @ abi.s0, r_bk @ abi.s1, v @ abi.t0, slot @ abi.t1
			frame save abi.lr, abi.s0, abi.s1, align 16
				r_bk := a0
				// 1. Win32CsdProcs (128B) at r_bk + PROC_OFF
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

				// 2. Win32CsdExtProcs (168B) at r_bk + PROC_OFF + 128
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

				// 3. Win32CsdToolkitProcs (96B) at r_bk + PROC_OFF + 296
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

	emit mem.text
	emit scpu.text
	emit px.text
	if_arch x86_64
		emit px.text_avx2
	end
	emit pxdisp.text
	emit simd_ops.text
	emit blit.text
	emit ostime.text
	emit osvm.text
	emit osvm.text_jit
	emit osbridge.text
	emit osfs.text
	emit osrand.text
	emit oswin.text
	if_abi linux
		emit lsys.text
		emit lsys.ipc
		emit lsys.net
		emit wl_os.text
		emit x11_os.text
		emit lwin.text
	elseif_abi darwin
		emit mac.text
	elseif_abi win64
		emit wcsd.text
	end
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
end

// ---- 4. Read-Only Data Region (Embedded system.css + Library Rodata) ----
region rodata, align=16
empty_blob:
	byte 0
	align 16
_sp_sys_css_start:
	incbin "../styles/system.css"
_sp_sys_css_end:
	byte 0
	emit deflate.rodata
	emit codec.rodata
	emit px.rodata
	emit inspector.rodata
	emit desktop.rodata
end

// ---- 5. Platform Import Tables (.rdata on Win64) ----
region rdata
	if_abi win64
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
	else
		emit host.rdata_gui
	end
end

// ---- 6. Initialized Writable Data (Darwin Chained-Fixups GOT) ----
region data
	if_abi darwin
		emit host.got_gui
	end
end

// ---- 7. Darwin __LINKEDIT Chained Fixups ----
region linkedit
	if_abi darwin
		emit host.linkedit_gui
	end
end
