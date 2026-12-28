// ui_effects.asm — Milotic Elevation Tier Helpers over Sapphire `std/draw2d/blur.asm`
// Dependencies: std/draw2d/blit.asm, std/draw2d/blur.asm, std/math/fixed.asm
// Regions: text (0 bytes emitted on import)

module_version 1, 0, 0

import "std/draw2d/blit.hydro" as blit
import "std/draw2d/blur.hydro" as sb
import "std/math/fixed.hydro" as math

// ---- Constants & Struct Re-Exports ----

BLUR_MAX_RADIUS     = sb.MAX_RADIUS
BLUR_FLAG_OPAQUE    = sb.FLAG_OPAQUE
BLUR_FLAG_HAS_GRADE = sb.FLAG_HAS_GRADE

SHADOW_TIER_TOOLTIP          = 0
SHADOW_TIER_FLOATING         = 1
SHADOW_TIER_POPOVER          = 2
SHADOW_TIER_WINDOW_UNFOCUSED = 3
SHADOW_TIER_WINDOW_FOCUSED   = 4
SHADOW_TIER_DIALOG           = 5

alias ShadowSpec         = sb.ShadowSpec
alias ShadowSpecEx       = sb.ShadowSpecEx
alias BlurBandSpec       = sb.BlurBandSpec
alias BlurPyramidPlan    = sb.BlurPyramidPlan
alias BlurDownsampleSpec = sb.BlurDownsampleSpec
alias BlurUpsampleSpec   = sb.BlurUpsampleSpec
alias BlurGaussRectSpec  = sb.BlurGaussRectSpec

struct ElevationSpec, layout=c
	x:             i32      // +0
	y:             i32      // +4
	width:         i32      // +8
	height:        i32      // +12
	corner_radius: i32      // +16
	tier:          u32      // +20
	scale_q16:     u32      // +24
	alpha_u8:      u32      // +28
	focus_q16:     u32      // +32
end

assert ElevationSpec.SIZE          == 36
assert ElevationSpec.ALIGN         == 4
assert ElevationSpec.x             == 0
assert ElevationSpec.y             == 4
assert ElevationSpec.width         == 8
assert ElevationSpec.height        == 12
assert ElevationSpec.corner_radius == 16
assert ElevationSpec.tier          == 20
assert ElevationSpec.scale_q16     == 24
assert ElevationSpec.alpha_u8      == 28
assert ElevationSpec.focus_q16     == 32

// ---- Zero-Byte Re-Exports from std/draw2d/blur.asm ----

alias blur_box_separable       = sb.box_separable
alias blur_gaussian_css_rect   = sb.gaussian_css_rect
alias draw_elevation_shadow    = sb.draw_elevation_shadow
alias draw_elevation_shadow_ex = sb.draw_elevation_shadow_ex

// ---- Milotic Elevation Tier Resolver Contract ----

// hydro: function resolve_elevation_layers(spec: *const ElevationSpec, out_ambient: *sb.ShadowSpec, out_contact: *sb.ShadowSpec)
contract resolve_elevation_layers
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   none
	clobbers  abi.volatile_gp, flags
	stack_max 128
	stack_net 0
end

region text, align=16
	emit_once sb.text

align 4
resolve_elevation_layers:
	do
		let spec_in @ abi.arg0, amb_in @ abi.arg1, con_in @ abi.arg2
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let res @ abi.ret0
		let t0 @ abi.t0, t1 @ abi.t1

		if spec_in == 0 then
			ret
		end
		if amb_in == 0 then
			ret
		end
		if con_in == 0 then
			ret
		end

		// The tier dies before a2 receives its offset; spec_p dies before a4 receives alpha.
		let a4 @ abi.s0, a5 @ abi.arg2
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, locals(focus_q: u64), align 16
			let spec_p @ abi.s0, amb_p @ abi.s1, con_p @ abi.s2
			let sc_q @ abi.s3, alpha_m @ abi.s4

			spec_p := spec_in
			amb_p  := amb_in
			con_p  := con_in

			t0:32 = mem32[spec_p + ElevationSpec.x]
			mem32[amb_p + sb.ShadowSpec.x] = t0:32
			mem32[con_p + sb.ShadowSpec.x] = t0:32
			t0:32 = mem32[spec_p + ElevationSpec.y]
			mem32[amb_p + sb.ShadowSpec.y] = t0:32
			mem32[con_p + sb.ShadowSpec.y] = t0:32
			t0:32 = mem32[spec_p + ElevationSpec.width]
			mem32[amb_p + sb.ShadowSpec.width] = t0:32
			mem32[con_p + sb.ShadowSpec.width] = t0:32
			t0:32 = mem32[spec_p + ElevationSpec.height]
			mem32[amb_p + sb.ShadowSpec.height] = t0:32
			mem32[con_p + sb.ShadowSpec.height] = t0:32
			t0:32 = mem32[spec_p + ElevationSpec.corner_radius]
			mem32[amb_p + sb.ShadowSpec.corner_radius] = t0:32
			mem32[con_p + sb.ShadowSpec.corner_radius] = t0:32

			sc_q:32 = mem32[spec_p + ElevationSpec.scale_q16]
			if sc_q == 0 then
				movi @sc_q, math.SCALE_ONE
			end

			alpha_m:32 = mem32[spec_p + ElevationSpec.alpha_u8]
			if alpha_m >u 255 then
				alpha_m = 255
			end

			t0 = 0
			mem64[stack + frame.focus_q] = t0
			a5:32 = mem32[spec_p + ElevationSpec.tier]
			if a5 == SHADOW_TIER_WINDOW_UNFOCUSED then
				t1:32 = mem32[spec_p + ElevationSpec.focus_q16]
				movi @t0, math.SCALE_ONE
				if t1 >=u t0 then
					a5 = SHADOW_TIER_WINDOW_FOCUSED
				else
					mem64[stack + frame.focus_q] = t1
				end
			end

			if a5 == SHADOW_TIER_TOOLTIP then
				a2 = 3
				a3 = 10
				a4 = 26
				t0 = 1
				mem32[con_p + sb.ShadowSpec.offset_y] = t0:32
				t0 = 2
				mem32[con_p + sb.ShadowSpec.spread]   = t0:32
				t0 = 14
				mem32[con_p + sb.ShadowSpec.alpha]    = t0:32
			elseif a5 == SHADOW_TIER_FLOATING then
				a2 = 4
				a3 = 12
				a4 = 34
				t0 = 1
				mem32[con_p + sb.ShadowSpec.offset_y] = t0:32
				t0 = 2
				mem32[con_p + sb.ShadowSpec.spread]   = t0:32
				t0 = 14
				mem32[con_p + sb.ShadowSpec.alpha]    = t0:32
			elseif a5 == SHADOW_TIER_POPOVER then
				a2 = 8
				a3 = 22
				a4 = 46
				t0 = 1
				mem32[con_p + sb.ShadowSpec.offset_y] = t0:32
				t0 = 3
				mem32[con_p + sb.ShadowSpec.spread]   = t0:32
				t0 = 18
				mem32[con_p + sb.ShadowSpec.alpha]    = t0:32
			elseif a5 == SHADOW_TIER_WINDOW_UNFOCUSED then
				a2 = 4
				a3 = 16
				a4 = 28
				t0 = 1
				mem32[con_p + sb.ShadowSpec.offset_y] = t0:32
				t0 = 2
				mem32[con_p + sb.ShadowSpec.spread]   = t0:32
				t0 = 12
				mem32[con_p + sb.ShadowSpec.alpha]    = t0:32
			elseif a5 == SHADOW_TIER_WINDOW_FOCUSED then
				a2 = 12
				a3 = 32
				a4 = 56
				t0 = 1
				mem32[con_p + sb.ShadowSpec.offset_y] = t0:32
				t0 = 3
				mem32[con_p + sb.ShadowSpec.spread]   = t0:32
				t0 = 20
				mem32[con_p + sb.ShadowSpec.alpha]    = t0:32
			else
				a2 = 12
				a3 = 30
				a4 = 60
				t0 = 1
				mem32[con_p + sb.ShadowSpec.offset_y] = t0:32
				t0 = 4
				mem32[con_p + sb.ShadowSpec.spread]   = t0:32
				t0 = 22
				mem32[con_p + sb.ShadowSpec.alpha]    = t0:32
			end

			a0 := a2
			a1 := sc_q
			invoke math.scale_q16_min1
			t1 = mem64[stack + frame.focus_q]
			if t1 ~= 0 then
				a5 := res
				a0 = 12
				a1 := sc_q
				invoke math.scale_q16_min1
				if res >u a5 then
					res -= a5
					t1 = mem64[stack + frame.focus_q]
					res *= t1
					movi @t0, 32768
					res += t0
					res >>= 16
					res += a5
				else
					res := a5
				end
			end
			mem32[amb_p + sb.ShadowSpec.offset_y] = res:32

			a0 := a3
			a1 := sc_q
			invoke math.scale_q16_min1
			t1 = mem64[stack + frame.focus_q]
			if t1 ~= 0 then
				a5 := res
				a0 = 32
				a1 := sc_q
				invoke math.scale_q16_min1
				if res >u a5 then
					res -= a5
					t1 = mem64[stack + frame.focus_q]
					res *= t1
					movi @t0, 32768
					res += t0
					res >>= 16
					res += a5
				else
					res := a5
				end
			end
			mem32[amb_p + sb.ShadowSpec.spread] = res:32

			t0 := a4
			t1 = mem64[stack + frame.focus_q]
			if t1 ~= 0 then
				a5 = 56
				a5 -= t0
				a5 *= t1
				movi @a0, 32768
				a5 += a0
				a5 >>= 16
				t0 += a5
			end
			t0 *= alpha_m
			t0 += 128
			t1 := t0
			t1 >>= 8
			t0 += t1
			t0 >>= 8
			mem32[amb_p + sb.ShadowSpec.alpha] = t0:32

			a0:32 = mem32[con_p + sb.ShadowSpec.offset_y]
			a1 := sc_q
			invoke math.scale_q16_min1
			mem32[con_p + sb.ShadowSpec.offset_y] = res:32

			a0:32 = mem32[con_p + sb.ShadowSpec.spread]
			a1 := sc_q
			invoke math.scale_q16_min1
			t1 = mem64[stack + frame.focus_q]
			if t1 ~= 0 then
				a5 := res
				a0 = 3
				a1 := sc_q
				invoke math.scale_q16_min1
				if res >u a5 then
					res -= a5
					t1 = mem64[stack + frame.focus_q]
					res *= t1
					movi @t0, 32768
					res += t0
					res >>= 16
					res += a5
				else
					res := a5
				end
			end
			mem32[con_p + sb.ShadowSpec.spread] = res:32

			t0:32 = mem32[con_p + sb.ShadowSpec.alpha]
			t1 = mem64[stack + frame.focus_q]
			if t1 ~= 0 then
				a5 = 20
				a5 -= t0
				a5 *= t1
				movi @a0, 32768
				a5 += a0
				a5 >>= 16
				t0 += a5
			end
			t0 *= alpha_m
			t0 += 128
			t1 := t0
			t1 >>= 8
			t0 += t1
			t0 >>= 8
			mem32[con_p + sb.ShadowSpec.alpha] = t0:32
		end
		ret
	end
end
