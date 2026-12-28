// embedded_assets.asm — Zero-Byte-When-Unused Embedded Ruby UI Icons & Default Fonts
// Emits 0 bytes on import! Callers opt in selectively via `emit`:
//   - `emit assets.icons_rodata` + `emit assets.icons_text`
//   - `emit assets.fonts_rodata` + `emit assets.fonts_text`
//
// Licensing:
//   - assets/core_icons.vpk: GPL-3.0 (derived from elementary/icons, see assets/ICONS_COPYING)
//   - std/font/fonts.glyf: OFL-1.1 (Inter + Roboto Mono, see std/font/FONTS_LICENSE.txt)

import "./c_api.hydro" as capi
import "std/font/glyf.hydro" as font

region icons_rodata, align=8
default_icons_vpk:
	incbin "./assets/core_icons.vpk"
default_icons_vpk_end:
end

region fonts_rodata, align=8
default_fonts_glyf:
	emit font.default_pack
default_fonts_glyf_end:
end

region icons_text, align=16
// hydro: function load_default_icons(ctx: *capi.MiloticCtx): u32
contract load_default_icons
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_net 0
end
load_default_icons:
	do
		let a1 @ abi.arg1
		let a2 @ abi.arg2
		frame save abi.lr align 16
			addr @a1, default_icons_vpk
			movi @a2, default_icons_vpk_end - default_icons_vpk
			invoke capi.milotic_load_icons_vpk
		end
		ret
	end

// hydro: function default_icons_slice(): (*const u8, u64)
contract default_icons_slice
	outputs   abi.ret0, abi.ret1
	stack_net 0
end
default_icons_slice:
	do
		let r0 @ abi.ret0
		let r1 @ abi.ret1
		addr @r0, default_icons_vpk
		movi @r1, default_icons_vpk_end - default_icons_vpk
		ret
	end
end

region fonts_text, align=16
// hydro: function load_default_fonts(ctx: *capi.MiloticCtx): u32
contract load_default_fonts
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_net 0
end
load_default_fonts:
	do
		let a1 @ abi.arg1
		let a2 @ abi.arg2
		frame save abi.lr align 16
			addr @a1, default_fonts_glyf
			movi @a2, default_fonts_glyf_end - default_fonts_glyf
			invoke capi.milotic_load_fonts_glyf
		end
		ret
	end

// hydro: function default_fonts_slice(): (*const u8, u64)
contract default_fonts_slice
	outputs   abi.ret0, abi.ret1
	stack_net 0
end
default_fonts_slice:
	do
		let r0 @ abi.ret0
		let r1 @ abi.ret1
		addr @r0, default_fonts_glyf
		movi @r1, default_fonts_glyf_end - default_fonts_glyf
		ret
	end
end
