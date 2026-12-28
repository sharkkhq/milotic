// ui_surface.asm — Milotic UI Chrome Widgets over Sapphire `std/draw2d/surface.asm`
// Dependencies: std/draw2d/blit.asm, std/draw2d/color.asm, std/draw2d/surface.asm, std/math/fixed.asm
// Regions: text (0 bytes emitted on import)

module_version 1, 0, 0

import "std/draw2d/blit.hydro" as blit
import "std/draw2d/color.hydro" as color
import "std/draw2d/surface.hydro" as s2d
import "std/math/fixed.hydro" as math

// ---- Constants & Struct Re-Exports ----

BORDER_SIDE_TOP       = s2d.BORDER_SIDE_TOP
BORDER_SIDE_RIGHT     = s2d.BORDER_SIDE_RIGHT
BORDER_SIDE_BOTTOM    = s2d.BORDER_SIDE_BOTTOM
BORDER_SIDE_LEFT      = s2d.BORDER_SIDE_LEFT
BORDER_SIDE_ALL       = s2d.BORDER_SIDE_ALL
BOX_FLAG_INSET_RIM    = s2d.BOX_FLAG_INSET_RIM
BOX_FLAG_OUTSET_BEVEL = s2d.BOX_FLAG_OUTSET_BEVEL
BOX_BEVEL_WIDTH_SHIFT = s2d.BOX_BEVEL_WIDTH_SHIFT
BOX_BEVEL_WIDTH_MASK  = s2d.BOX_BEVEL_WIDTH_MASK

BLIT_FLAG_BILINEAR     = s2d.BLIT_FLAG_BILINEAR
BLIT_FLAG_PREMUL       = s2d.BLIT_FLAG_PREMUL
BLIT_FLAG_GLOBAL_ALPHA = s2d.BLIT_FLAG_GLOBAL_ALPHA
BLIT_ALPHA_SHIFT       = s2d.BLIT_ALPHA_SHIFT

TRAFFIC_GLYPH_CLOSE    = 0
TRAFFIC_GLYPH_MINIMIZE = 1
TRAFFIC_GLYPH_MAXIMIZE = 2
TRAFFIC_GLYPH_RESTORE  = 3

alias RoundedBoxSpec    = s2d.RoundedBoxSpec
alias CornerBoxSpec     = s2d.CornerBoxSpec
alias RetinaBlitSpec    = s2d.RetinaBlitSpec
alias CrossfadeRectSpec = s2d.CrossfadeRectSpec
alias CornerClipSpec    = s2d.CornerClipSpec

struct AngledStripesSpec, layout=c
	x:         i32
	y:         i32
	width:     i32
	height:    i32
	ribbon_w:  i32
	radius_tr: i32
	radius_br: i32
	sep_argb:  u32
	count:     u32
	alpha_u8:  u32
	colors:    u32[5]
end

assert AngledStripesSpec.SIZE      == 60
assert AngledStripesSpec.ALIGN     == 4
assert AngledStripesSpec.x         == 0
assert AngledStripesSpec.y         == 4
assert AngledStripesSpec.width     == 8
assert AngledStripesSpec.height    == 12
assert AngledStripesSpec.ribbon_w  == 16
assert AngledStripesSpec.radius_tr == 20
assert AngledStripesSpec.radius_br == 24
assert AngledStripesSpec.sep_argb  == 28
assert AngledStripesSpec.count     == 32
assert AngledStripesSpec.alpha_u8  == 36
assert AngledStripesSpec.colors    == 40

// ---- Zero-Byte Re-Exports from std/draw2d/surface.asm ----

alias draw_bordered_box_ex = s2d.draw_bordered_box_ex
alias draw_rounded_box     = s2d.draw_rounded_box
alias draw_bordered_box    = s2d.draw_bordered_box
alias blit_retina          = s2d.blit_retina
alias crossfade_xrgb_rect  = s2d.crossfade_xrgb_rect
alias corner_clip_bytes    = s2d.corner_clip_bytes
alias corner_clip_save     = s2d.corner_clip_save
alias corner_clip_restore  = s2d.corner_clip_restore

// ---- Milotic UI Chrome Contracts ----

// hydro: function draw_traffic_light_glyph(surf: *blit.BlitSurface, dx: i32, dy: i32, dot_px: i32, kind: u32, glyph_argb: u32)
if_abi win64_x64
	contract draw_traffic_light_glyph
		inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
		outputs   none
		clobbers  abi.volatile_gp, flags
		stack_max 384
		stack_net 0
	end
else
	contract draw_traffic_light_glyph
		inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4, abi.arg5
		outputs   none
		clobbers  abi.volatile_gp, flags
		stack_max 384
		stack_net 0
	end
end

// hydro: function draw_angled_stripes(surf: *blit.BlitSurface, spec: *const AngledStripesSpec)
contract draw_angled_stripes
	inputs    abi.arg0, abi.arg1
	outputs   none
	clobbers  abi.volatile_gp, flags
	stack_max 448
	stack_net 0
end

region text, align=16
	emit_once s2d.text

draw_traffic_light_glyph:
    do
        let surf_in @ abi.arg0, dx_in @ abi.arg1, dy_in @ abi.arg2
        let dot_in @ abi.arg3
        let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
        let res @ abi.ret0, res1 @ abi.ret1
        let t0 @ abi.t0, t1 @ abi.t1

        if surf_in == 0 then
            ret
        end

        // Sign-extend dot_px and guard dot_px >= 6
        dot_in <<= 32
        dot_in >>>= 32
        if dot_in <s 6 then
            ret
        end

        if_abi win64_x64
            mov @t1:32, dword [rsp + 40]
            mov @t0:32, dword [rsp + 48]
        elseif_arch x86_64
            mov @t1:32, r8d
            mov @t0:32, r9d
        elseif_arch aarch64
            mov @t1:32, w4
            mov @t0:32, w5
        end
        if t1 >u TRAFFIC_GLYPH_RESTORE then
            ret
        end

        frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, abi.s5, locals(pixels: u64, stride: u64, dx: i64, dy: i64, dot_px: i64, cx_q4: i64, x0: i64, y0: i64, y1: i64, sy: i64, uy_base: i64, glyph_alpha: u64, rgb: u64, rs_q4: i64), align 16
            let dst_ptr @ abi.s0, sx @ abi.s1, x1_r @ abi.s2
            let kind_r @ abi.s3, param1 @ abi.s4, param2 @ abi.s5

            kind_r := t1
            t1 := t0
            t1 >>= 24
            if t1 == 0 then
                goto .ret
            end
            mem64[stack + frame.glyph_alpha] = t1
            movi @t1, 0x00FFFFFF
            t0 &= t1
            mem64[stack + frame.rgb] = t0

            t0 = mem64[surf_in + blit.BlitSurface.pixels]
            if t0 == 0 then
                goto .ret
            end
            mem64[stack + frame.pixels] = t0

            t0:32 = mem32[surf_in + blit.BlitSurface.stride_px]
            if t0 == 0 then
                goto .ret
            end
            mem64[stack + frame.stride] = t0

            // Sign-extend dx, dy and persist dot_px, kind, cx_q4 = dot_px * 8
            dx_in <<= 32
            dx_in >>>= 32
            mem64[stack + frame.dx] = dx_in

            dy_in <<= 32
            dy_in >>>= 32
            mem64[stack + frame.dy] = dy_in

            mem64[stack + frame.dot_px] = dot_in

            t0 := dot_in
            t0 <<= 3
            mem64[stack + frame.cx_q4] = t0

            // Clip X to [max(0, clip_x0, dx + 1), min(width, clip_x1, dx + dot_px - 1))
            t0:32 = mem32[surf_in + blit.BlitSurface.clip_x0]
            t0 <<= 32
            t0 >>>= 32
            if t0 <s 0 then
                t0 = 0
            end
            t1 := dx_in
            t1 += 1
            if t1 >s t0 then
                t0 := t1
            end
            mem64[stack + frame.x0] = t0

            t1:32 = mem32[surf_in + blit.BlitSurface.clip_x1]
            t1 <<= 32
            t1 >>>= 32
            x1_r:32 = mem32[surf_in + blit.BlitSurface.width]
            if t1 >s x1_r then
                t1 := x1_r
            end
            x1_r := dx_in
            x1_r += dot_in
            x1_r -= 1
            if x1_r <s t1 then
                t1 := x1_r
            end
            if t0 >=s t1 then
                goto .ret
            end
            x1_r := t1
            x1_r -= dx_in
            x1_r <<= 4
            x1_r += 2
            t0 = mem64[stack + frame.cx_q4]
            x1_r -= t0

            // Clip Y to [max(0, clip_y0, dy + 1), min(height, clip_y1, dy + dot_px - 1))
            t0:32 = mem32[surf_in + blit.BlitSurface.clip_y0]
            t0 <<= 32
            t0 >>>= 32
            if t0 <s 0 then
                t0 = 0
            end
            t1 := dy_in
            t1 += 1
            if t1 >s t0 then
                t0 := t1
            end
            mem64[stack + frame.y0] = t0

            t1:32 = mem32[surf_in + blit.BlitSurface.clip_y1]
            t1 <<= 32
            t1 >>>= 32
            param1:32 = mem32[surf_in + blit.BlitSurface.height]
            if t1 >s param1 then
                t1 := param1
            end
            param1 := dy_in
            param1 += dot_in
            param1 -= 1
            if param1 <s t1 then
                t1 := param1
            end
            if t0 >=s t1 then
                goto .ret
            end
            mem64[stack + frame.y1] = t1

            // Precompute Phosphor-Bold Q4 geometry parameters once for the glyph:
            //   Kind 0 (Close):    param1 = lim = 2 * ((dot_px * 29) / 10),  param2 = r4_2 = (2 * r_q4)^2
            //   Kind 1 (Minimize): param1 = L_q4 = (dot_px * 35) / 10,       param2 = r2   = r_q4^2
            //   Kind 2 (Maximize): param1 = L_q4 = (dot_px * 34) / 10,       param2 = r2   = r_q4^2
            //   Kind 3 (Restore):  param1 = B_q4 = dot_px * 3,               param2 = rs2  = rs_q4^2, frame.rs_q4 = rs_q4
            if kind_r == TRAFFIC_GLYPH_RESTORE then
                t0 = mem64[stack + frame.dot_px]
                param1 := t0
                t1 = 3
                param1 *= t1
                a0 := t0
                t1 = 105
                a0 *= t1
                a1 = 100
                invoke math.divide_unsigned_64
                if res <u 10 then
                    res = 10
                end
                mem64[stack + frame.rs_q4] = res
                param2 := res
                param2 *= res
            else
                t0 = 0
                mem64[stack + frame.rs_q4] = t0
                // r_q4 = max(12, (dot_px * 135) / 100)
                a0 = mem64[stack + frame.dot_px]
                t1 = 135
                a0 *= t1
                a1 = 100
                invoke math.divide_unsigned_64
                if res <u 12 then
                    res = 12
                end
                param2 := res
                param2 *= res

                a0 = mem64[stack + frame.dot_px]
                if kind_r == TRAFFIC_GLYPH_CLOSE then
                    param2 <<= 2
                    t1 = 29
                    a0 *= t1
                    a1 = 10
                    invoke math.divide_unsigned_64
                    param1 := res
                    param1 <<= 1
                elseif kind_r == TRAFFIC_GLYPH_MINIMIZE then
                    t1 = 35
                    a0 *= t1
                    a1 = 10
                    invoke math.divide_unsigned_64
                    param1 := res
                else
                    // TRAFFIC_GLYPH_MAXIMIZE
                    t1 = 34
                    a0 *= t1
                    a1 = 10
                    invoke math.divide_unsigned_64
                    param1 := res
                end
            end

            // Scanline loop over clipped [y0 .. y1)
            t0 = mem64[stack + frame.y0]
            mem64[stack + frame.sy] = t0
            t1 = mem64[stack + frame.y1]
            while t0 <s t1 do
                // Compute row start pointer: pixels + (sy * stride + x0) * 4
                a0 = mem64[stack + frame.stride]
                a0 *= t0
                sx = mem64[stack + frame.x0]
                a0 += sx
                a0 <<= 2
                dst_ptr = mem64[stack + frame.pixels]
                dst_ptr += a0

                // uy_base = (sy - dy) * 16 + 2 - cy_q4
                a1 = mem64[stack + frame.dy]
                t0 -= a1
                t0 <<= 4
                t0 += 2
                a1 = mem64[stack + frame.cx_q4]
                t0 -= a1
                mem64[stack + frame.uy_base] = t0

                // Convert x to subpixel space once per row; the inner loop
                // restores ux after each set of four samples.
                let ux @ abi.s1, sample @ abi.arg2
                t0 = mem64[stack + frame.dx]
                ux -= t0
                ux <<= 4
                ux += 2
                t0 = mem64[stack + frame.cx_q4]
                ux -= t0
                while ux <s x1_r do
                    a3 = mem64[stack + frame.uy_base]
                    a0 = 0
                    a1 = 16
                    while a1 ~= 0 do
                        t0 = 1
                        while t0 ~= 0 do
                            if kind_r == TRAFFIC_GLYPH_CLOSE then
                                // Diag 1: t1 = clamp(ux + uy, -lim, lim); e1 = (2*ux - t1, 2*uy - t1)
                                sample := ux
                                sample += a3
                                t0 = 0
                                t0 -= param1
                                if sample <s t0 then
                                    sample := t0
                                elseif sample >s param1 then
                                    sample := param1
                                end
                                t0 := ux
                                t0 <<= 1
                                t0 -= sample
                                t0 *= t0
                                t1 := a3
                                t1 <<= 1
                                t1 -= sample
                                t1 *= t1
                                t0 += t1
                                if t0 <=u param2 then
                                    a0 += 1
                                else
                                    // Diag 2: t2 = clamp(ux - uy, -lim, lim); e2 = (2*ux - t2, 2*uy + t2)
                                    sample := ux
                                    sample -= a3
                                    t0 = 0
                                    t0 -= param1
                                    if sample <s t0 then
                                        sample := t0
                                    elseif sample >s param1 then
                                        sample := param1
                                    end
                                    t0 := ux
                                    t0 <<= 1
                                    t0 -= sample
                                    t0 *= t0
                                    t1 := a3
                                    t1 <<= 1
                                    t1 += sample
                                    t1 *= t1
                                    t0 += t1
                                    if t0 <=u param2 then
                                        a0 += 1
                                    end
                                end
                            elseif kind_r == TRAFFIC_GLYPH_MINIMIZE then
                                // Horizontal rounded-cap capsule: max(0, |ux| - L)^2 + uy^2 <= r^2
                                t0 := ux
                                if t0 <s 0 then
                                    t0 = 0
                                    t0 -= ux
                                end
                                t0 -= param1
                                if t0 <s 0 then
                                    t0 = 0
                                end
                                t0 *= t0
                                t1 := a3
                                t1 *= t1
                                t0 += t1
                                if t0 <=u param2 then
                                    a0 += 1
                                end
                            elseif kind_r == TRAFFIC_GLYPH_MAXIMIZE then
                                // Union of horizontal & vertical rounded-cap capsules
                                t0 := ux
                                if t0 <s 0 then
                                    t0 = 0
                                    t0 -= ux
                                end
                                t0 -= param1
                                if t0 <s 0 then
                                    t0 = 0
                                end
                                t0 *= t0
                                t1 := a3
                                t1 *= t1
                                t0 += t1
                                if t0 <=u param2 then
                                    a0 += 1
                                else
                                    t0 := a3
                                    if t0 <s 0 then
                                        t0 = 0
                                        t0 -= a3
                                    end
                                    t0 -= param1
                                    if t0 <s 0 then
                                        t0 = 0
                                    end
                                    t0 *= t0
                                    t1 := ux
                                    t1 *= t1
                                    t0 += t1
                                    if t0 <=u param2 then
                                        a0 += 1
                                    end
                                end
                            else
                                // TRAFFIC_GLYPH_RESTORE: rounded hollow square
                                t0 := ux
                                if t0 <s 0 then
                                    t0 = 0
                                    t0 -= ux
                                end
                                t0 -= param1    // qx = |ux| - B_q4
                                t1 := a3
                                if t1 <s 0 then
                                    t1 = 0
                                    t1 -= a3
                                end
                                t1 -= param1    // qy = |uy| - B_q4

                                sample = 0
                                if t0 >s 0 then
                                    if t1 >s 0 then
                                        sample = 1
                                    end
                                end
                                if sample ~= 0 then
                                    t0 *= t0
                                    t1 *= t1
                                    t0 += t1
                                    if t0 <=u param2 then
                                        a0 += 1
                                    end
                                else
                                    if t1 >s t0 then
                                        t0 := t1
                                    end
                                    if t0 <s 0 then
                                        t1 = 0
                                        t1 -= t0
                                        t0 := t1
                                    end
                                    sample = mem64[stack + frame.rs_q4]
                                    if t0 <=s sample then
                                        a0 += 1
                                    end
                                end
                            end

                            ux += 4
                            a1 -= 1
                            t0 := a1
                            t0 &= 3
                        end
                        ux -= 16
                        a3 += 4
                    end

                    if a0 ~= 0 then
                        // a_eff = clamp((glyph_alpha * hits + 8) >> 4, 0, 255)
                        t0 = mem64[stack + frame.glyph_alpha]
                        t0 *= a0
                        t0 += 8
                        t0 >>= 4
                        if t0 >u 255 then
                            t0 = 255
                        end
                        if t0 ~= 0 then
                            t0 <<= 24
                            a1 = mem64[stack + frame.rgb]
                            a1 |= t0
                            a0:32 = mem32[dst_ptr]
                            a2 = 255
                            invoke color.blend_linear_over
                            mem32[dst_ptr] = res:32
                        end
                    end

                    dst_ptr += 4
                    ux += 16
                end

                t0 = mem64[stack + frame.sy]
                t0 += 1
                mem64[stack + frame.sy] = t0
                t1 = mem64[stack + frame.y1]
            end
        .ret:
        end
        ret
    end

// ============================================================================
// Analytic Rounded-Corner Interior Clipping Engine
// ============================================================================

// corner_clip_bytes(spec: *const CornerClipSpec) -> bytes: u64
// Computes the exact scratch-buffer size in bytes needed by corner_clip_save/restore.

draw_angled_stripes:
    do
        let surf_in @ abi.arg0, spec_in @ abi.arg1
        let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
        let res @ abi.ret0
        let t0 @ abi.t0, t1 @ abi.t1

        if surf_in == 0 then
            ret
        end
        if spec_in == 0 then
            ret
        end

        frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, abi.s4, abi.s5, locals(pixels: u64, stride: u64, bx: i64, by: i64, bw: i64, bh: i64, x0: i64, y1: i64, py: i64, base_lead_q8: i64, lead_q8: i64, sw_q8: u64, tr_in: u64, tr_out: u64, tr_x_start: i64, br_in: u64, br_out: u64, br_x_start: i64, br_y_start: i64, row_dy2_sq: u64, r_tr: u32, tr_rq8: u32, r_br: u32, br_rq8: u32, row_corner: u32, count: u32, alpha_u8: u32, sep_argb: u32, colors: u32[5]), align 16
            let px @ abi.s0, x1_r @ abi.s1, dst_ptr @ abi.s2
            let rel_r @ abi.s3, ccov_r @ abi.s4, aux_r @ abi.s5

            // Validate surface buffer & stride
            t0 = mem64[surf_in + blit.BlitSurface.pixels]
            if t0 == 0 then
                goto .ret
            end
            mem64[stack + frame.pixels] = t0

            t0:32 = mem32[surf_in + blit.BlitSurface.width]
            t1:32 = mem32[surf_in + blit.BlitSurface.stride_px]
            if t1 <u t0 then
                goto .ret
            end
            mem64[stack + frame.stride] = t1

            // Snapshot & validate count (1..5) and alpha_u8 (1..255)
            t0:32 = mem32[spec_in + AngledStripesSpec.count]
            if t0 == 0 then
                goto .ret
            end
            if t0 >u 5 then
                t0 = 5
            end
            mem32[stack + frame.count] = t0:32

            t0:32 = mem32[spec_in + AngledStripesSpec.alpha_u8]
            if t0 == 0 then
                goto .ret
            end
            if t0 >u 255 then
                t0 = 255
            end
            mem32[stack + frame.alpha_u8] = t0:32

            // Snapshot sep_argb (zero out if alpha == 0)
            t0:32 = mem32[spec_in + AngledStripesSpec.sep_argb]
            t1 := t0
            t1 >>= 24
            t1 &= 0xFF
            if t1 == 0 then
                t0 = 0
            end
            mem32[stack + frame.sep_argb] = t0:32

            // Snapshot colors[0..4] (TOCTOU-safe)
            addr_stack @a2, frame.colors
            t0:32 = mem32[spec_in + AngledStripesSpec.colors]
            mem32[a2] = t0:32
            t0:32 = mem32[spec_in + AngledStripesSpec.colors + 4]
            mem32[a2 + 4] = t0:32
            t0:32 = mem32[spec_in + AngledStripesSpec.colors + 8]
            mem32[a2 + 8] = t0:32
            t0:32 = mem32[spec_in + AngledStripesSpec.colors + 12]
            mem32[a2 + 12] = t0:32
            t0:32 = mem32[spec_in + AngledStripesSpec.colors + 16]
            mem32[a2 + 16] = t0:32

            // Load & validate signed dimensions
            a2:32 = mem32[spec_in + AngledStripesSpec.width]
            a2 <<= 32
            a2 >>>= 32
            if a2 <=s 0 then
                goto .ret
            end
            mem64[stack + frame.bw] = a2

            a3:32 = mem32[spec_in + AngledStripesSpec.height]
            a3 <<= 32
            a3 >>>= 32
            if a3 <=s 0 then
                goto .ret
            end
            mem64[stack + frame.bh] = a3

            aux_r:32 = mem32[spec_in + AngledStripesSpec.ribbon_w]
            aux_r <<= 32
            aux_r >>>= 32
            if aux_r <=s 0 then
                goto .ret
            end
            if aux_r >s a2 then
                aux_r := a2
            end

            // base_lead_q8 = (width - ribbon_w) << 8
            t0 := a2
            t0 -= aux_r
            t0 <<= 8
            mem64[stack + frame.base_lead_q8] = t0

            // Clamp radius_tr & radius_br to [0, min(width, height) >> 1] (cap 65535)
            t0 := a2
            if a3 <s t0 then
                t0 := a3
            end
            t0 >>= 1
            movi @t1, 65535
            if t0 >u t1 then
                t0 := t1
            end

            t1:32 = mem32[spec_in + AngledStripesSpec.radius_tr]
            t1 <<= 32
            t1 >>>= 32
            if t1 <s 0 then
                t1 = 0
            end
            if t1 >s t0 then
                t1 := t0
            end
            mem32[stack + frame.r_tr] = t1:32

            t1:32 = mem32[spec_in + AngledStripesSpec.radius_br]
            t1 <<= 32
            t1 >>>= 32
            if t1 <s 0 then
                t1 = 0
            end
            if t1 >s t0 then
                t1 := t0
            end
            mem32[stack + frame.r_br] = t1:32

            // Load box origin (bx, by)
            rel_r:32 = mem32[spec_in + AngledStripesSpec.x]
            rel_r <<= 32
            rel_r >>>= 32
            mem64[stack + frame.bx] = rel_r

            t0:32 = mem32[spec_in + AngledStripesSpec.y]
            t0 <<= 32
            t0 >>>= 32
            mem64[stack + frame.by] = t0

            // Clip [bx, bx+bw) against surface bounds [0, surf.width) and surf.clip_x0..clip_x1
            t0:32 = mem32[surf_in + blit.BlitSurface.clip_x0]
            t0 <<= 32
            t0 >>>= 32
            if t0 <s 0 then
                t0 = 0
            end
            if rel_r >s t0 then
                t0 := rel_r
            end
            mem64[stack + frame.x0] = t0

            t1:32 = mem32[surf_in + blit.BlitSurface.width]
            x1_r:32 = mem32[surf_in + blit.BlitSurface.clip_x1]
            x1_r <<= 32
            x1_r >>>= 32
            if x1_r >s t1 then
                x1_r := t1
            end
            t1 := rel_r
            t1 += a2
            if t1 <s x1_r then
                x1_r := t1
            end
            if t0 >=s x1_r then
                goto .ret
            end

            // Clip [by, by+bh) against surface bounds [0, surf.height) and surf.clip_y0..clip_y1
            rel_r = mem64[stack + frame.by]
            t0:32 = mem32[surf_in + blit.BlitSurface.clip_y0]
            t0 <<= 32
            t0 >>>= 32
            if t0 <s 0 then
                t0 = 0
            end
            if rel_r >s t0 then
                t0 := rel_r
            end
            mem64[stack + frame.py] = t0

            t1:32 = mem32[surf_in + blit.BlitSurface.height]
            a2:32 = mem32[surf_in + blit.BlitSurface.clip_y1]
            a2 <<= 32
            a2 >>>= 32
            if a2 >s t1 then
                a2 := t1
            end
            t1 := rel_r
            t1 += a3
            if t1 <s a2 then
                a2 := t1
            end
            if t0 >=s a2 then
                goto .ret
            end
            mem64[stack + frame.y1] = a2

            // Precompute per-stripe step sw_q8 = (ribbon_w << 8) / count (one divide before row loop)
            a0 := aux_r
            a0 <<= 8
            a1:32 = mem32[stack + frame.count]
            invoke math.divide_unsigned_32
            if res == 0 then
                res = 1
            end
            mem64[stack + frame.sw_q8] = res

            // Precompute TR circular SDF constants
            t0:32 = mem32[stack + frame.r_tr]
            if t0 ~= 0 then
                t1 := t0
                t1 <<= 8
                mem32[stack + frame.tr_rq8] = t1:32

                t1 = mem64[stack + frame.bw]
                t1 -= t0
                mem64[stack + frame.tr_x_start] = t1

                t0 <<= 1
                t1 := t0
                t1 -= 1
                t1 *= t1
                mem64[stack + frame.tr_in] = t1

                t1 := t0
                t1 += 1
                t1 *= t1
                mem64[stack + frame.tr_out] = t1
            end

            // Precompute BR circular SDF constants
            t0:32 = mem32[stack + frame.r_br]
            if t0 ~= 0 then
                t1 := t0
                t1 <<= 8
                mem32[stack + frame.br_rq8] = t1:32

                t1 = mem64[stack + frame.bw]
                t1 -= t0
                mem64[stack + frame.br_x_start] = t1

                t1 = mem64[stack + frame.bh]
                t1 -= t0
                mem64[stack + frame.br_y_start] = t1

                t0 <<= 1
                t1 := t0
                t1 -= 1
                t1 *= t1
                mem64[stack + frame.br_in] = t1

                t1 := t0
                t1 += 1
                t1 *= t1
                mem64[stack + frame.br_out] = t1
            end

            // Scanline loop: py in [y0, y1)
            t0 = mem64[stack + frame.py]
            t1 = mem64[stack + frame.y1]
            while t0 <s t1 do
                // ly = py - by
                a2 := t0
                a3 = mem64[stack + frame.by]
                a2 -= a3

                // lead_q8 = base_lead_q8 + ((bh - 1 - 2 * ly) * 43)
                a0 = mem64[stack + frame.bh]
                a0 -= 1
                a1 := a2
                a1 <<= 1
                a0 -= a1
                movi @a1, 43
                a0 *= a1
                a1 = mem64[stack + frame.base_lead_q8]
                a0 += a1
                mem64[stack + frame.lead_q8] = a0

                // row_x0 = max(x0, bx + (lead_q8 >>> 8) - 2)
                px := a0
                px >>>= 8
                a1 = mem64[stack + frame.bx]
                px += a1
                px -= 2
                a1 = mem64[stack + frame.x0]
                if px <s a1 then
                    px := a1
                end

                if px <s x1_r then
                    // Classify corner zone for this scanline (0=none, 1=TR, 2=BR)
                    aux_r = 0
                    a0:32 = mem32[stack + frame.r_tr]
                    if a0 ~= 0 then
                        if a2 <s a0 then
                            aux_r = 1
                            // dy2 = 2 * r_tr - (2 * ly + 1)
                            a0 <<= 1
                            a1 := a2
                            a1 <<= 1
                            a1 += 1
                            a0 -= a1
                            a0 *= a0
                            mem64[stack + frame.row_dy2_sq] = a0
                        end
                    end
                    if aux_r == 0 then
                        a0:32 = mem32[stack + frame.r_br]
                        if a0 ~= 0 then
                            a1 = mem64[stack + frame.br_y_start]
                            if a2 >=s a1 then
                                aux_r = 2
                                // dy2 = 2 * (ly - br_y_start) + 1
                                a0 := a2
                                a0 -= a1
                                a0 <<= 1
                                a0 += 1
                                a0 *= a0
                                mem64[stack + frame.row_dy2_sq] = a0
                            end
                        end
                    end
                    mem32[stack + frame.row_corner] = aux_r:32

                    // dst_ptr = pixels + (py * stride + px) * 4
                    dst_ptr = mem64[stack + frame.stride]
                    dst_ptr *= t0
                    dst_ptr += px
                    dst_ptr <<= 2
                    a0 = mem64[stack + frame.pixels]
                    dst_ptr += a0

                    // Pixel loop: px in [row_x0, x1_r)
                    while px <s x1_r do
                        // aux_r = lx = px - bx
                        aux_r := px
                        t0 = mem64[stack + frame.bx]
                        aux_r -= t0

                        // rel_r = ((lx << 8) + 128) - lead_q8
                        rel_r := aux_r
                        rel_r <<= 8
                        rel_r += 128
                        t0 = mem64[stack + frame.lead_q8]
                        rel_r -= t0

                        // Early skip before leading edge (or separator halo)
                        t0:32 = mem32[stack + frame.sep_argb]
                        if t0 == 0 then
                            movi @t1, -128
                        else
                            movi @t1, -192
                        end
                        if rel_r >s t1 then
                            // Compute TR / BR circular SDF corner coverage in 0..256
                            ccov_r = 256
                            t0:32 = mem32[stack + frame.row_corner]
                            if t0 == 1 then
                                t1 = mem64[stack + frame.tr_x_start]
                                if aux_r >=s t1 then
                                    a0 := aux_r
                                    a0 -= t1
                                    a0 <<= 1
                                    a0 += 1
                                    a0 *= a0
                                    a1 = mem64[stack + frame.row_dy2_sq]
                                    a0 += a1
                                    a1 = mem64[stack + frame.tr_out]
                                    if a0 >=u a1 then
                                        ccov_r = 0
                                    else
                                        a1 = mem64[stack + frame.tr_in]
                                        if a0 >u a1 then
                                            a0 <<= 14
                                            invoke math.isqrt_64
                                            t0:32 = mem32[stack + frame.tr_rq8]
                                            t0 += 128
                                            t0 -= res
                                            if t0 <=s 0 then
                                                ccov_r = 0
                                            elseif t0 >=s 256 then
                                                ccov_r = 256
                                            else
                                                ccov_r := t0
                                            end
                                        end
                                    end
                                end
                            elseif t0 == 2 then
                                t1 = mem64[stack + frame.br_x_start]
                                if aux_r >=s t1 then
                                    a0 := aux_r
                                    a0 -= t1
                                    a0 <<= 1
                                    a0 += 1
                                    a0 *= a0
                                    a1 = mem64[stack + frame.row_dy2_sq]
                                    a0 += a1
                                    a1 = mem64[stack + frame.br_out]
                                    if a0 >=u a1 then
                                        ccov_r = 0
                                    else
                                        a1 = mem64[stack + frame.br_in]
                                        if a0 >u a1 then
                                            a0 <<= 14
                                            invoke math.isqrt_64
                                            t0:32 = mem32[stack + frame.br_rq8]
                                            t0 += 128
                                            t0 -= res
                                            if t0 <=s 0 then
                                                ccov_r = 0
                                            elseif t0 >=s 256 then
                                                ccov_r = 256
                                            else
                                                ccov_r := t0
                                            end
                                        end
                                    end
                                end
                            end

                            if ccov_r ~= 0 then
                                // 1. Stripe body fill (when rel_q8 > -128)
                                movi @t1, -128
                                if rel_r >s t1 then
                                    // edge_cov = clamp(rel_q8 + 128, 0, 256)
                                    a2 := rel_r
                                    a2 += 128
                                    if a2 >s 256 then
                                        a2 = 256
                                    end
                                    // cov = (edge_cov * corner_cov) >> 8, clamped to 255
                                    a2 *= ccov_r
                                    a2 >>= 8
                                    if a2 >u 255 then
                                        a2 = 255
                                    end
                                    // Apply global alpha_u8 if < 255
                                    t0:32 = mem32[stack + frame.alpha_u8]
                                    if t0 <u 255 then
                                        a2 *= t0
                                        a2 += 128
                                        t1 := a2
                                        t1 >>= 8
                                        a2 += t1
                                        a2 >>= 8
                                    end

                                    if a2 ~= 0 then
                                        // Save final coverage in aux_r (preserved across lerp_linear_rgb)
                                        aux_r := a2

                                        // Find stripe index si (0..count-1) & local_q8 (zero division)
                                        a3 = 0
                                        a2 = 0
                                        if rel_r >s 0 then
                                            a2 := rel_r
                                            a0:32 = mem32[stack + frame.count]
                                            a0 -= 1
                                            t0 = mem64[stack + frame.sw_q8]
                                            while a3 <u a0 do
                                                if a2 <u t0 then
                                                    break
                                                end
                                                a2 -= t0
                                                a3 += 1
                                            end
                                        end

                                        // Load colors[si] and apply 1px linear AA across internal stripe boundaries
                                        addr_stack @t0, frame.colors
                                        t1 := a3
                                        t1 <<= 2
                                        t0 += t1
                                        a1:32 = mem32[t0]

                                        if a3 >u 0 then
                                            if a2 <u 128 then
                                                // Blend colors[si - 1] -> colors[si] by t = local_q8 + 128
                                                a0:32 = mem32[t0 - 4]
                                                a2 += 128
                                                t1 := a2
                                                a2 <<= 8
                                                a2 |= t1
                                                invoke color.lerp_linear_rgb
                                                a1:32 := res:32
                                                goto .stripe_col_ready
                                            end
                                        end
                                        a0:32 = mem32[stack + frame.count]
                                        a0 -= 1
                                        if a3 <u a0 then
                                            a0 = mem64[stack + frame.sw_q8]
                                            if a2 <u a0 then
                                                a0 -= a2
                                                if a0 <u 128 then
                                                    // Blend colors[si] -> colors[si + 1] by t = 128 - (sw_q8 - local_q8)
                                                    a2 = 128
                                                    a2 -= a0
                                                    a0:32 := a1:32
                                                    a1:32 = mem32[t0 + 4]
                                                    t1 := a2
                                                    a2 <<= 8
                                                    a2 |= t1
                                                    invoke color.lerp_linear_rgb
                                                    a1:32 := res:32
                                                end
                                            end
                                        end
                                    .stripe_col_ready:

                                        // Blend stripe color over dst in 12-bit linear light
                                        a0:32 = mem32[dst_ptr]
                                        a2 := aux_r
                                        invoke color.blend_linear_over
                                        mem32[dst_ptr] = res:32
                                    end
                                end

                                // 2. Optional 1px leading diagonal separator hairline (rel_q8 in (-192, +192))
                                a1:32 = mem32[stack + frame.sep_argb]
                                if a1 ~= 0 then
                                    movi @t0, -192
                                    if rel_r >s t0 then
                                        if rel_r <s 192 then
                                            // abs_rel = |rel_r|
                                            t0 := rel_r
                                            if t0 <s 0 then
                                                t1 = 0
                                                t1 -= t0
                                                t0 := t1
                                            end
                                            // sep_cov = (192 - abs_rel) * 256 / 192 ~= ((192 - abs_rel) * 1365 + 512) >> 10
                                            a2 = 192
                                            a2 -= t0
                                            movi @t0, 1365
                                            a2 *= t0
                                            a2 += 512
                                            a2 >>= 10
                                            a2 *= ccov_r
                                            a2 >>= 8
                                            if a2 >u 255 then
                                                a2 = 255
                                            end
                                            t0:32 = mem32[stack + frame.alpha_u8]
                                            if t0 <u 255 then
                                                a2 *= t0
                                                a2 += 128
                                                t1 := a2
                                                t1 >>= 8
                                                a2 += t1
                                                a2 >>= 8
                                            end
                                            if a2 ~= 0 then
                                                a0:32 = mem32[dst_ptr]
                                                invoke color.blend_linear_over
                                                mem32[dst_ptr] = res:32
                                            end
                                        end
                                    end
                                end
                            end
                        end

                        dst_ptr += 4
                        px += 1
                    end
                end

                t0 = mem64[stack + frame.py]
                t0 += 1
                mem64[stack + frame.py] = t0
                t1 = mem64[stack + frame.y1]
            end
        .ret:
        end
        ret
    end
end
