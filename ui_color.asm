// ui_color.asm — Milotic Theme Palette Helpers over Sapphire `std/draw2d/color.asm`
// Dependencies: std/draw2d/color.asm (100% freestanding, zero OS, zero heap, 0 bytes emitted on import)
// Regions: rodata, text

module_version 1, 0, 0

import "std/draw2d/color.hydro" as sc

// ---- Theme, Accent, Shade & Neutral Palette Constants ----

THEME_LIGHT     = 0
THEME_DARK      = 1

ACCENT_BLUE     = 0
ACCENT_PURPLE   = 1
ACCENT_PINK     = 2
ACCENT_RED      = 3
ACCENT_ORANGE   = 4
ACCENT_YELLOW   = 5
ACCENT_GREEN    = 6
ACCENT_GRAPHITE = 7
ACCENT_COUNT    = 8

SHADE_100       = 0
SHADE_300       = 1
SHADE_500       = 2
SHADE_700       = 3
SHADE_900       = 4
SHADE_COUNT     = 5

ACCENT_DEFAULT  = 0xFF3689E6    // Blue 500 safe fallback

SILVER_100      = 0xFFFAFAFA
SILVER_300      = 0xFFD4D4D4
SILVER_500      = 0xFFABACAE
SILVER_700      = 0xFF7E8087
SILVER_900      = 0xFF555761

BLACK_100       = 0xFF666666
BLACK_300       = 0xFF4D4D4D
BLACK_500       = 0xFF333333
BLACK_700       = 0xFF1A1A1A
BLACK_900       = 0xFF000000

// ---- Zero-Byte Re-Exports from std/draw2d/color.asm ----

alias to_linear12         = sc.to_linear12
alias from_linear12       = sc.from_linear12
alias blend_straight_over = sc.blend_straight_over
alias blend_linear_over   = sc.blend_linear_over
alias lerp_linear_rgb     = sc.lerp_linear_rgb
alias contrast_lut_ptr    = sc.contrast_lut_ptr
alias linear_lut_ptrs     = sc.linear_lut_ptrs
alias contrast_ink        = sc.contrast_ink
alias scale_alpha         = sc.scale_alpha

// ---- Milotic Theme Palette Contracts ----

// hydro: function accent_shade(accent_id: u32, shade_idx: u32): u32
contract accent_shade
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.arg0, abi.arg1, abi.t0, flags
	stack_max 0
	stack_net 0
end

// hydro: function fill_highlight(theme: u32): u32
contract fill_highlight
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.arg0, flags
	stack_max 0
	stack_net 0
end

// hydro: function suggested_hover_bottom(c500: u32, c700: u32): u32
contract suggested_hover_bottom
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_max 128
	stack_net 0
end

// hydro: function dim_for_backdrop(argb: u32, theme: u32): u32
contract dim_for_backdrop
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_max 176
	stack_net 0
end

// hydro: function lerp_accent_shade(from_accent: u32, to_accent: u32, shade_idx: u32, t_q16: u32): u32
contract lerp_accent_shade
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0
	clobbers  abi.volatile_gp, flags
	stack_max 192
	stack_net 0
end

region rodata, align=8
	emit_once sc.rodata

	align 4
accent_palette:
	dword 0xFF8CD5FF, 0xFF64BAFF, 0xFF3689E6, 0xFF0D52BF, 0xFF002E99    // Blue
	dword 0xFFE4C6FA, 0xFFCD9EF7, 0xFFA56DE2, 0xFF7239B3, 0xFF452981    // Purple
	dword 0xFFFE9AB8, 0xFFF4679D, 0xFFDE3E80, 0xFFBC245D, 0xFF910E38    // Pink
	dword 0xFFFF8C82, 0xFFED5353, 0xFFC6262E, 0xFFA10705, 0xFF7A0000    // Red
	dword 0xFFFFC27D, 0xFFFFA154, 0xFFF37329, 0xFFCC3B02, 0xFFA62100    // Orange
	dword 0xFFFFF394, 0xFFFFE16B, 0xFFF9C440, 0xFFD48E15, 0xFFAD5F00    // Yellow
	dword 0xFFD1FF82, 0xFF9BDB4D, 0xFF68B723, 0xFF3A9104, 0xFF206B00    // Green
	dword 0xFF95A3AB, 0xFF667885, 0xFF485A6C, 0xFF273445, 0xFF0E141F    // Graphite
end

region text, align=16
	emit_once sc.text

align 4
accent_shade:
	do
		let accent @ abi.arg0, shade @ abi.arg1
		let res @ abi.ret0
		let tbl @ abi.t0

		accent:32 := accent:32
		shade:32 := shade:32
		if accent >=u ACCENT_COUNT then
			movi @res, ACCENT_DEFAULT
			ret
		end
		if shade >=u SHADE_COUNT then
			movi @res, ACCENT_DEFAULT
			ret
		end

		tbl := accent
		tbl <<= 2
		tbl += accent
		tbl += shade
		accent := tbl
		addr @tbl, accent_palette
		res:32 = mem32[tbl + accent * 4]
		ret
	end

align 4
fill_highlight:
	do
		let theme @ abi.arg0
		let res @ abi.ret0

		theme:32 := theme:32
		if theme == THEME_DARK then
			movi @res, 0x10B0B0B0
		else
			movi @res, 0x18FFFFFF
		end
		ret
	end

align 4
suggested_hover_bottom:
	do
		let t_arg @ abi.arg2
		movi @t_arg, 42598
		tail_invoke sc.lerp_linear_rgb
	end

align 4
dim_for_backdrop:
	do
		let argb_in @ abi.arg0, theme_in @ abi.arg1, t_arg @ abi.arg2
		let res @ abi.ret0
		let t0 @ abi.t0

		frame save abi.lr, abi.s0, align 16
			let orig_a @ abi.s0

			movi @t0, 0xFF000000
			orig_a := argb_in
			orig_a &= t0

			theme_in:32 := theme_in:32
			if theme_in == THEME_DARK then
				movi @theme_in, 0xFF5A5A5A
			else
				movi @theme_in, 0xFF9A9A9A
			end
			movi @t_arg, 49152
			invoke sc.lerp_linear_rgb

			movi @t0, 0x00FFFFFF
			res &= t0
			res |= orig_a
			res:32 := res:32
		end
		ret
	end

align 4
lerp_accent_shade:
	do
		let from_acc @ abi.arg0, to_acc @ abi.arg1, shade @ abi.arg2, t_q16 @ abi.arg3
		let res @ abi.ret0
		let t0 @ abi.t0

		from_acc:32 := from_acc:32
		to_acc:32 := to_acc:32
		shade:32 := shade:32
		t_q16:32 := t_q16:32

		if from_acc == to_acc then
			from_acc := to_acc
			to_acc := shade
			tail_invoke accent_shade
		end
		movi @t0, 65536
		if t_q16 >=u t0 then
			from_acc := to_acc
			to_acc := shade
			tail_invoke accent_shade
		end
		if t_q16 == 0 then
			to_acc := shade
			tail_invoke accent_shade
		end

		frame save abi.lr, abi.s0, abi.s1, abi.s2, align 16
			let saved_to @ abi.s0, saved_shade @ abi.s1, saved_t @ abi.s2

			saved_to := to_acc
			saved_shade := shade
			saved_t := t_q16

			to_acc := shade
			invoke accent_shade

			t0 := saved_to
			saved_to := res
			from_acc := t0
			to_acc := saved_shade
			invoke accent_shade

			to_acc := res
			from_acc := saved_to
			shade := saved_t
			movi @t0, 65535
			if shade >u t0 then
				shade := t0
			end
			invoke sc.lerp_linear_rgb
		end
		ret
	end
end
