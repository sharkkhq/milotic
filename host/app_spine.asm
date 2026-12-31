import "./window_spine.asm" as native
import "./desktop.hydro" as desktop

ORG_BASE = native.ORG_BASE
PROC_OFF = native.PROC_OFF
alias backend = native.backend

region start(entry_fn)
	emit native.start(entry_fn=entry_fn)
end
region win64_helpers
	emit native.win64_helpers
end
region finish
	emit native.finish
end
region bss, nobits, align=16
	emit native.bss
end

if_abi darwin
	import "std/os/macos_window.asm" as mac
elseif_abi win64
	import "kahlua/lib.asm" as klua
	import "../kahlua/bridge.hydro" as mbridge
	import "../kahlua/c_kahlua_api.hydro" as kapi
	import "./os_bridge.hydro" as osbridge
	import "./inspector.hydro" as inspector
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

region win64_body, exec, align=16
	if_abi win64
		emit native.win64_renderer
		emit osbridge.text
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
		emit inspector.rodata
		emit desktop.rodata
	end
end
