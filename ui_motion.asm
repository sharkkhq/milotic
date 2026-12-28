// ui_motion.asm — Milotic UI Motion Helpers over Sapphire `std/draw2d/motion.asm`
// Dependencies: std/draw2d/motion.asm (100% freestanding, pure integer, 0 bytes emitted on import)
// Regions: text

module_version 1, 0, 0

import "std/draw2d/motion.hydro" as sm

// ---- Constants ----

Q16_ONE               = sm.Q16_ONE
FRAME_NS              = 16000000
SCROLL_HALF_LIFE_MS   = 45
SCROLL_SETTLE_Q8      = 64
DURATION_FAST_MS      = 90
DURATION_STANDARD_MS  = 120
DURATION_EMPHASIS_MS  = 160
DURATION_WALLPAPER_MS = 220

APPEAR_MORPH_NS       = 160000000
SCROLLBAR_SETTLE_Q16  = 512
SCROLLBAR_SHOW_HL_MS  = 35
SCROLLBAR_HIDE_HL_MS  = 110
SCROLLBAR_EXPAND_HL_MS = 45
TWEEN_SEED_Q16        = 4096

TWEEN_FLAG_ACTIVE     = 1
TWEEN_FLAG_CLOSING    = 2

TWEEN_STEP_CHANGED        = 1
TWEEN_STEP_FINISHED_CLOSE = 2
TWEEN_STEP_ACTIVE         = 4

// ---- Struct Re-Export & Milotic UI Motion Structs ----

alias SmoothScroller = sm.SmoothScroller

struct ScrollbarSpec, layout=c
	track_pos:    i32
	track_len:    i32
	min_thumb:    i32
	inverted:     u32
	viewport_len: u32
	content_len:  u32
	pos_q8:       i32
	_pad:         u32
end

assert ScrollbarSpec.SIZE         == 32
assert ScrollbarSpec.ALIGN        == 4
assert ScrollbarSpec.track_pos    == 0
assert ScrollbarSpec.track_len    == 4
assert ScrollbarSpec.min_thumb    == 8
assert ScrollbarSpec.inverted     == 12
assert ScrollbarSpec.viewport_len == 16
assert ScrollbarSpec.content_len  == 20
assert ScrollbarSpec.pos_q8       == 24
assert ScrollbarSpec._pad         == 28

struct Tween, layout=c
	val_q16:    u32
	from_q16:   u32
	target_q16: u32
	flags:      u32
	start_ns:   u64
	dur_ns:     u64
end

assert Tween.SIZE       == 32
assert Tween.ALIGN      == 8
assert Tween.val_q16    == 0
assert Tween.from_q16   == 4
assert Tween.target_q16 == 8
assert Tween.flags      == 12
assert Tween.start_ns   == 16
assert Tween.dur_ns     == 24

struct AppearanceMorph, layout=c
	theme:        u32
	prev_theme:   u32
	accent:       u32
	prev_accent:  u32
	progress_q16: u32
	active:       u32
	start_ns:     u64
end

assert AppearanceMorph.SIZE         == 32
assert AppearanceMorph.ALIGN        == 8
assert AppearanceMorph.theme        == 0
assert AppearanceMorph.prev_theme   == 4
assert AppearanceMorph.accent       == 8
assert AppearanceMorph.prev_accent  == 12
assert AppearanceMorph.progress_q16 == 16
assert AppearanceMorph.active       == 20
assert AppearanceMorph.start_ns     == 24

// ---- Zero-Byte Re-Exports from std/draw2d/motion.asm ----

alias ease_out_cubic      = sm.ease_out_cubic
alias ease_in_out_cubic   = sm.ease_in_out_cubic
alias ease_out_quad       = sm.ease_out_quad
alias progress_q16        = sm.progress_q16
alias lerp_i32            = sm.lerp_i32
alias lerp_u32            = sm.lerp_u32
alias step_toward_q16     = sm.step_toward_q16
alias scroller_init       = sm.scroller_init
alias scroller_set_bounds = sm.scroller_set_bounds
alias scroller_impulse    = sm.scroller_impulse
alias scroller_jump       = sm.scroller_jump
alias scroller_step       = sm.scroller_step

// ---- Milotic UI Motion Contracts ----

// hydro: function wheel_delta_q8(raw_dy: i32, units_per_notch: i32, min_step_q8: i32): i32
contract wheel_delta_q8
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.t0, abi.t1, flags
	stack_max 0
	stack_net 0
end

// hydro: function scrollbar_thumb(spec: *const ScrollbarSpec): (i32, i32)
contract scrollbar_thumb
	inputs    abi.arg0
	outputs   abi.ret0, abi.ret1
	clobbers  abi.arg1, abi.arg2, abi.arg3, abi.t0, abi.t1, flags
	stack_max 64
	stack_net 0
end

// hydro: function scrollbar_drag_pos_q8(spec: *const ScrollbarSpec, pointer: i32, drag_offset: i32): i32
contract scrollbar_drag_pos_q8
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.ret1, abi.t0, abi.t1, flags
	stack_max 128
	stack_net 0
end

// hydro: function tween_init(tw: *Tween, initial_q16: u32)
contract tween_init
	inputs    abi.arg0, abi.arg1
	outputs   none
	clobbers  abi.arg1, abi.t0, flags
	stack_max 0
	stack_net 0
end

// hydro: function tween_set(tw: *Tween, target_q16: u32, dur_ns: u64, now_ns: u64, reduce_motion: u32)
if_abi win64_x64
	contract tween_set
		inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
		outputs   none
		clobbers  abi.ret0, abi.arg1, abi.t0, abi.t1, flags
		stack_max 0
		stack_net 0
	end
else
	contract tween_set
		inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
		outputs   none
		clobbers  abi.arg1, abi.arg4, abi.t0, abi.t1, flags
		stack_max 0
		stack_net 0
	end
end

// hydro: function tween_snap(tw: *Tween)
contract tween_snap
	inputs    abi.arg0
	outputs   none
	clobbers  abi.t0, flags
	stack_max 0
	stack_net 0
end

// hydro: function tween_step(tw: *Tween, now_ns: u64, reduce_motion: u32): u32
contract tween_step
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.t0, abi.t1, flags
	stack_max 64
	stack_net 0
end

// hydro: function tween_alpha_u8(tw: *const Tween): u32
contract tween_alpha_u8
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.t0, abi.t1, flags
	stack_max 0
	stack_net 0
end

// hydro: function appear_init(m: *AppearanceMorph, theme: u32, accent: u32)
contract appear_init
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   none
	clobbers  abi.t0, flags
	stack_max 0
	stack_net 0
end

// hydro: function appear_set(m: *AppearanceMorph, new_theme: u32, new_accent: u32, now_ns: u64, reduce_motion: u32): u32
if_abi win64_x64
	contract appear_set
		inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
		outputs   abi.ret0
		clobbers  abi.arg1, abi.arg2, abi.t0, abi.t1, flags
		stack_max 0
		stack_net 0
	end
else
	contract appear_set
		inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.arg4
		outputs   abi.ret0
		clobbers  abi.arg1, abi.arg2, abi.arg4, abi.t0, abi.t1, flags
		stack_max 0
		stack_net 0
	end
end

// hydro: function appear_step(m: *AppearanceMorph, now_ns: u64, reduce_motion: u32): u32
contract appear_step
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.arg0, abi.arg1, abi.arg2, abi.arg3, abi.t0, abi.t1, flags
	stack_max 64
	stack_net 0
end

// hydro: function appear_snap(m: *AppearanceMorph)
contract appear_snap
	inputs    abi.arg0
	outputs   none
	clobbers  abi.t0, flags
	stack_max 0
	stack_net 0
end

// hydro: function appear_theme_dark_q16(m: *const AppearanceMorph): u32
contract appear_theme_dark_q16
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  abi.t0, abi.t1, flags
	stack_max 0
	stack_net 0
end

region text, align=16
	emit_once sm.text

wheel_delta_q8:
    do
        let dy @ abi.arg0, upn @ abi.arg1, min_in @ abi.arg2
        let min_v @ abi.arg3
        let res @ abi.ret0
        let neg @ abi.t0, denom @ abi.t1

        dy <<= 32
        dy >>>= 32
        upn <<= 32
        upn >>>= 32
        min_v := min_in
        min_v <<= 32
        min_v >>>= 32

        if dy == 0 then
            res = 0
            ret
        end
        if upn <=s 0 then
            res = 0
            ret
        end

        neg = 0
        if dy <s 0 then
            neg = 1
            dy = -dy
        end

        // mag = (|raw_dy| * units_per_notch * 256) / 120 (64-bit unsigned intermediate)
        dy *= upn
        dy <<= 8
        denom = 120
        if_arch aarch64
            udiv @res, @dy, @denom
        elseif_arch x86_64
            mov @res, @dy
            xor edx, edx
            div @denom
        end

        if min_v >s 0 then
            if res <u min_v then
                res := min_v
            end
        end

        if neg ~= 0 then
            res = -res
        end
        res <<= 32
        res >>>= 32
        ret
    end

// scrollbar_thumb(spec: *const ScrollbarSpec) -> (ret0=thumb_pos: i32, ret1=thumb_len: i32)
scrollbar_thumb:
    do
        let spec_in @ abi.arg0
        let res0 @ abi.ret0, res1 @ abi.ret1
        let t0 @ abi.t0, t1 @ abi.t1

        if spec_in == 0 then
            res0 = 0
            res1 = 0
            ret
        end

        frame save abi.s0, abi.s1, abi.s2, abi.s3, align 16
            let track_pos @ abi.s0, track_len @ abi.s1, travel @ abi.s2, thumb_len @ abi.s3
            // div clobbers rdx (Win64 arg1). The viewport dies before pos_v is loaded.
            let vp @ abi.t1, pos_v @ abi.t1, inv_f @ abi.t0, ct @ abi.arg3

            track_pos:32 = mem32[spec_in + ScrollbarSpec.track_pos]
            track_pos <<= 32
            track_pos >>>= 32

            track_len:32 = mem32[spec_in + ScrollbarSpec.track_len]
            track_len <<= 32
            track_len >>>= 32

            vp:32 = mem32[spec_in + ScrollbarSpec.viewport_len]
            ct:32 = mem32[spec_in + ScrollbarSpec.content_len]

            if track_len <=s 0 then
                res0 := track_pos
                res1 = 0
                goto .done
            end
            if vp == 0 then
                res0 := track_pos
                res1 = 0
                goto .done
            end
            if ct <=u vp then
                res0 := track_pos
                res1 = 0
                goto .done
            end

            // thumb_len = clamp((track_len * viewport_len) / content_len, min_thumb, track_len)
            t0 := track_len
            t0 *= vp
            if_arch aarch64
                udiv @thumb_len, @t0, @ct
            elseif_arch x86_64
                mov rax, @t0
                xor edx, edx
                div @ct
                mov @thumb_len, rax
            end

            t0:32 = mem32[spec_in + ScrollbarSpec.min_thumb]
            t0 <<= 32
            t0 >>>= 32
            if t0 >s 0 then
                if thumb_len <s t0 then
                    thumb_len := t0
                end
            end
            if thumb_len >s track_len then
                thumb_len := track_len
            end

            travel := track_len
            travel -= thumb_len

            // max_scroll_q8 = (content_len - viewport_len) << 8 (64-bit)
            ct -= vp
            ct <<= 8

            pos_v:32 = mem32[spec_in + ScrollbarSpec.pos_q8]
            pos_v <<= 32
            pos_v >>>= 32
            if pos_v <s 0 then
                pos_v = 0
            elseif pos_v >u ct then
                pos_v := ct
            end

            // off = (clamped_pos_q8 * travel) / max_scroll_q8
            if travel == 0 then
                t1 = 0
            elseif ct == 0 then
                t1 = 0
            else
                t0 := pos_v
                t0 *= travel
                if_arch aarch64
                    udiv @t1, @t0, @ct
                elseif_arch x86_64
                    mov rax, @t0
                    xor edx, edx
                    div @ct
                    mov @t1, rax
                end
            end

            inv_f:32 = mem32[spec_in + ScrollbarSpec.inverted]
            res0 := track_pos
            if inv_f ~= 0 then
                res0 += travel
                res0 -= t1
            else
                res0 += t1
            end
            res0 <<= 32
            res0 >>>= 32
            res1 := thumb_len
            res1 <<= 32
            res1 >>>= 32
        .done:
        end
        ret
    end

// scrollbar_drag_pos_q8(spec: *const ScrollbarSpec, pointer: i32, drag_offset: i32) -> pos_q8: i32
scrollbar_drag_pos_q8:
    do
        let spec_in @ abi.arg0, ptr_in @ abi.arg1, off_in @ abi.arg2
        let res @ abi.ret0, res1 @ abi.ret1
        let t0 @ abi.t0, t1 @ abi.t1

        if spec_in == 0 then
            res = 0
            ret
        end

        frame save abi.lr, abi.s0, abi.s1, abi.s2, align 16
            let spec @ abi.s0, ptr_v @ abi.s1, drag_off @ abi.s2

            spec := spec_in
            ptr_v := ptr_in
            ptr_v <<= 32
            ptr_v >>>= 32
            drag_off := off_in
            drag_off <<= 32
            drag_off >>>= 32

            invoke scrollbar_thumb
            // res1 == thumb_len
            if res1 <=s 0 then
                res = 0
                goto .done
            end

            t0:32 = mem32[spec + ScrollbarSpec.track_len]
            t0 <<= 32
            t0 >>>= 32
            t0 -= res1                  // travel = track_len - thumb_len
            if t0 <=s 0 then
                res = 0
                goto .done
            end

            // rel = clamp(pointer - drag_offset - track_pos, 0, travel)
            t1:32 = mem32[spec + ScrollbarSpec.track_pos]
            t1 <<= 32
            t1 >>>= 32
            ptr_v -= drag_off
            ptr_v -= t1
            if ptr_v <s 0 then
                ptr_v = 0
            elseif ptr_v >s t0 then
                ptr_v := t0
            end

            t1:32 = mem32[spec + ScrollbarSpec.inverted]
            if t1 ~= 0 then
                t1 := t0
                t1 -= ptr_v
                ptr_v := t1
            end

            // max_scroll_q8 = (content_len - viewport_len) << 8
            let ct @ abi.arg1, vp @ abi.arg3
            ct:32 = mem32[spec + ScrollbarSpec.content_len]
            vp:32 = mem32[spec + ScrollbarSpec.viewport_len]
            if ct <=u vp then
                res = 0
                goto .done
            end
            ct -= vp
            ct <<= 8

            // pos_q8 = (rel * max_scroll_q8) / travel (divisor t0 is safe on x86_64: r10)
            ct *= ptr_v
            if_arch aarch64
                udiv @res, @ct, @t0
            elseif_arch x86_64
                mov @res, @ct
                xor edx, edx
                div @t0
            end
            movi @t1, 0x7FFFFFFF
            if res >u t1 then
                res := t1
            end
        .done:
        end
        ret
    end

// scrollbar_init(sb: *OverlayScrollbar)

tween_init:
    do
        let tw @ abi.arg0, init_v @ abi.arg1
        let t0 @ abi.t0

        if tw == 0 then
            ret
        end
        init_v:32 := init_v:32
        movi @t0, Q16_ONE
        if init_v >u t0 then
            init_v := t0
        end

        mem32[tw + Tween.val_q16] = init_v:32
        mem32[tw + Tween.from_q16] = init_v:32
        mem32[tw + Tween.target_q16] = init_v:32
        t0 = 0
        mem32[tw + Tween.flags] = t0:32
        mem64[tw + Tween.start_ns] = t0
        mem64[tw + Tween.dur_ns] = t0
        ret
    end

// tween_set(tw: *Tween, target_q16: u32, dur_ns: u64, now_ns: u64, reduce_motion: u32)
tween_set:
    do
        let tw @ abi.arg0, tgt @ abi.arg1, dur @ abi.arg2, now_ns @ abi.arg3
        let t0 @ abi.t0, t1 @ abi.t1

        if tw == 0 then
            ret
        end
        tgt:32 := tgt:32
        movi @t0, Q16_ONE
        if tgt >u t0 then
            tgt := t0
        end

        // Snap immediately when reduce_motion != 0, dur_ns == 0, now_ns == 0, or already at target
        if_abi win64_x64
            mov @t1:32, dword [rsp + 40]
        elseif_arch x86_64
            mov @t1:32, r8d
        elseif_arch aarch64
            mov @t1:32, w4
        end
        if t1 ~= 0 then
            goto .snap
        end
        if dur == 0 then
            goto .snap
        end
        if now_ns == 0 then
            goto .snap
        end
        t1:32 = mem32[tw + Tween.val_q16]
        if t1 == tgt then
            goto .snap
        end

        mem32[tw + Tween.from_q16] = t1:32
        mem32[tw + Tween.target_q16] = tgt:32
        mem64[tw + Tween.start_ns] = now_ns
        mem64[tw + Tween.dur_ns] = dur

        t0 = TWEEN_FLAG_ACTIVE
        if tgt == 0 then
            t0 |= TWEEN_FLAG_CLOSING
        end
        mem32[tw + Tween.flags] = t0:32

        // Seed ~6% initial frame visibility on 0 -> 65536 open
        if t1 == 0 then
            movi @t0, Q16_ONE
            if tgt == t0 then
                movi @t0, TWEEN_SEED_Q16
                mem32[tw + Tween.val_q16] = t0:32
            end
        end
        ret

    .snap:
        mem32[tw + Tween.val_q16] = tgt:32
        mem32[tw + Tween.from_q16] = tgt:32
        mem32[tw + Tween.target_q16] = tgt:32
        t0 = 0
        mem32[tw + Tween.flags] = t0:32
        mem64[tw + Tween.start_ns] = t0
        mem64[tw + Tween.dur_ns] = t0
        ret
    end

// tween_snap(tw: *Tween)
tween_snap:
    do
        let tw @ abi.arg0
        let t0 @ abi.t0

        if tw == 0 then
            ret
        end
        t0:32 = mem32[tw + Tween.target_q16]
        mem32[tw + Tween.val_q16] = t0:32
        mem32[tw + Tween.from_q16] = t0:32
        t0 = 0
        mem32[tw + Tween.flags] = t0:32
        mem64[tw + Tween.start_ns] = t0
        mem64[tw + Tween.dur_ns] = t0
        ret
    end

// tween_step(tw: *Tween, now_ns: u64, reduce_motion: u32) -> mask: u32
// Returns bitmask: bit0 = changed, bit1 = finished_close, bit2 = still_active
tween_step:
    do
        let tw_in @ abi.arg0, now_in @ abi.arg1, red_in @ abi.arg2
        let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
        let res @ abi.ret0
        let t0 @ abi.t0, t1 @ abi.t1

        if tw_in == 0 then
            res = 0
            ret
        end
        t0:32 = mem32[tw_in + Tween.flags]
        t1 := t0
        t1 &= TWEEN_FLAG_ACTIVE
        if t1 == 0 then
            res = 0
            ret
        end

        frame save abi.lr, abi.s0, abi.s1, abi.s2, align 16
            let tw @ abi.s0, old_val @ abi.s1, was_close @ abi.s2

            tw := tw_in
            old_val:32 = mem32[tw + Tween.val_q16]
            was_close := t0
            was_close &= TWEEN_FLAG_CLOSING
            red_in:32 := red_in:32

            t1 = mem64[tw + Tween.dur_ns]
            if red_in ~= 0 then
                goto .finish
            end
            if t1 == 0 then
                goto .finish
            end

            t0 = mem64[tw + Tween.start_ns]
            if now_in >u t0 then
                a0 := now_in
                a0 -= t0
            else
                a0 = 0
            end
            a1 := t1

            if a0 >=u a1 then
                goto .finish
            end

            // Compute eased value via ease_out_cubic(progress_q16(elapsed, dur))
            invoke sm.progress_q16
            a0 := res
            invoke sm.ease_out_cubic
            a2 := res
            a0:32 = mem32[tw + Tween.from_q16]
            a1:32 = mem32[tw + Tween.target_q16]
            invoke sm.lerp_u32

            // Never regress below the initial open seed on a 0-ns first step
            t0:32 = mem32[tw + Tween.from_q16]
            if t0 == 0 then
                t1:32 = mem32[tw + Tween.target_q16]
                movi @a1, Q16_ONE
                if t1 == a1 then
                    movi @a1, TWEEN_SEED_Q16
                    if res <u a1 then
                        res := a1
                    end
                end
            end

            mem32[tw + Tween.val_q16] = res:32
            t0 = TWEEN_STEP_ACTIVE
            if res ~= old_val then
                t0 |= TWEEN_STEP_CHANGED
            end
            res := t0
            goto .done

        .finish:
            t1:32 = mem32[tw + Tween.target_q16]
            mem32[tw + Tween.val_q16] = t1:32
            mem32[tw + Tween.from_q16] = t1:32
            t0 = 0
            mem32[tw + Tween.flags] = t0:32
            mem64[tw + Tween.start_ns] = t0
            mem64[tw + Tween.dur_ns] = t0

            res = 0
            if t1 ~= old_val then
                res |= TWEEN_STEP_CHANGED
            end
            if was_close ~= 0 then
                res |= TWEEN_STEP_FINISHED_CLOSE
            end
        .done:
        end
        ret
    end

// tween_alpha_u8(tw: *const Tween) -> alpha_u8: u32
tween_alpha_u8:
    do
        let tw @ abi.arg0
        let res @ abi.ret0
        let t0 @ abi.t0, t1 @ abi.t1

        if tw == 0 then
            res = 0
            ret
        end
        res:32 = mem32[tw + Tween.val_q16]
        t0 = 255
        res *= t0
        movi @t1, 32768
        res += t1
        res >>= 16
        if res >u 255 then
            res = 255
        end
        ret
    end


appear_init:
    do
        let m @ abi.arg0, theme @ abi.arg1, accent @ abi.arg2
        let t0 @ abi.t0

        if m == 0 then
            ret
        end
        mem32[m + AppearanceMorph.theme] = theme:32
        mem32[m + AppearanceMorph.prev_theme] = theme:32
        mem32[m + AppearanceMorph.accent] = accent:32
        mem32[m + AppearanceMorph.prev_accent] = accent:32
        movi @t0, Q16_ONE
        mem32[m + AppearanceMorph.progress_q16] = t0:32
        t0 = 0
        mem32[m + AppearanceMorph.active] = t0:32
        mem64[m + AppearanceMorph.start_ns] = t0
        ret
    end

// appear_set(m: *AppearanceMorph, new_theme: u32, new_accent: u32, now_ns: u64, reduce_motion: u32) -> changed: u32
appear_set:
    do
        let m @ abi.arg0, nt @ abi.arg1, na @ abi.arg2, now_ns @ abi.arg3
        let res @ abi.ret0
        let t0 @ abi.t0, t1 @ abi.t1

        if m == 0 then
            res = 0
            ret
        end
        nt:32 := nt:32
        na:32 := na:32

        // No-op when unchanged: never abort an in-flight morph!
        t0:32 = mem32[m + AppearanceMorph.theme]
        t1:32 = mem32[m + AppearanceMorph.accent]
        if nt == t0 then
            if na == t1 then
                res = 0
                ret
            end
        end

        if_abi win64_x64
            mov @t1:32, dword [rsp + 40]
        elseif_arch x86_64
            mov @t1:32, r8d
        elseif_arch aarch64
            mov @t1:32, w4
        end
        if t1 ~= 0 then
            goto .snap
        end
        if now_ns == 0 then
            goto .snap
        end

        t1:32 = mem32[m + AppearanceMorph.accent]
        mem32[m + AppearanceMorph.prev_theme] = t0:32
        mem32[m + AppearanceMorph.prev_accent] = t1:32
        mem32[m + AppearanceMorph.theme] = nt:32
        mem32[m + AppearanceMorph.accent] = na:32
        movi @t0, TWEEN_SEED_Q16
        mem32[m + AppearanceMorph.progress_q16] = t0:32
        t0 = 1
        mem32[m + AppearanceMorph.active] = t0:32
        mem64[m + AppearanceMorph.start_ns] = now_ns
        res = 1
        ret

    .snap:
        mem32[m + AppearanceMorph.theme] = nt:32
        mem32[m + AppearanceMorph.prev_theme] = nt:32
        mem32[m + AppearanceMorph.accent] = na:32
        mem32[m + AppearanceMorph.prev_accent] = na:32
        movi @t0, Q16_ONE
        mem32[m + AppearanceMorph.progress_q16] = t0:32
        t0 = 0
        mem32[m + AppearanceMorph.active] = t0:32
        mem64[m + AppearanceMorph.start_ns] = t0
        res = 1
        ret
    end

// appear_step(m: *AppearanceMorph, now_ns: u64, reduce_motion: u32) -> changed: u32
appear_step:
    do
        let m_in @ abi.arg0, now_in @ abi.arg1, red_in @ abi.arg2
        let a0 @ abi.arg0, a1 @ abi.arg1
        let res @ abi.ret0
        let t0 @ abi.t0, t1 @ abi.t1

        if m_in == 0 then
            res = 0
            ret
        end
        t0:32 = mem32[m_in + AppearanceMorph.active]
        if t0 == 0 then
            res = 0
            ret
        end

        frame save abi.lr, abi.s0, abi.s1, align 16
            let m @ abi.s0, old_prog @ abi.s1

            m := m_in
            old_prog:32 = mem32[m + AppearanceMorph.progress_q16]
            red_in:32 := red_in:32

            if red_in ~= 0 then
                goto .finish
            end

            t0 = mem64[m + AppearanceMorph.start_ns]
            if now_in >u t0 then
                a0 := now_in
                a0 -= t0
            else
                a0 = 0
            end

            movi @a1, APPEAR_MORPH_NS
            if a0 >=u a1 then
                goto .finish
            end

            invoke sm.progress_q16
            a0 := res
            invoke sm.ease_out_cubic
            movi @t0, TWEEN_SEED_Q16
            if res <u t0 then
                res := t0
            end
            mem32[m + AppearanceMorph.progress_q16] = res:32
            if res ~= old_prog then
                res = 1
            else
                res = 0
            end
            goto .done

        .finish:
            t0:32 = mem32[m + AppearanceMorph.theme]
            mem32[m + AppearanceMorph.prev_theme] = t0:32
            t0:32 = mem32[m + AppearanceMorph.accent]
            mem32[m + AppearanceMorph.prev_accent] = t0:32
            movi @t0, Q16_ONE
            mem32[m + AppearanceMorph.progress_q16] = t0:32
            t0 = 0
            mem32[m + AppearanceMorph.active] = t0:32
            res = 1
        .done:
        end
        ret
    end

// appear_snap(m: *AppearanceMorph)
appear_snap:
    do
        let m @ abi.arg0
        let t0 @ abi.t0

        if m == 0 then
            ret
        end
        t0:32 = mem32[m + AppearanceMorph.theme]
        mem32[m + AppearanceMorph.prev_theme] = t0:32
        t0:32 = mem32[m + AppearanceMorph.accent]
        mem32[m + AppearanceMorph.prev_accent] = t0:32
        movi @t0, Q16_ONE
        mem32[m + AppearanceMorph.progress_q16] = t0:32
        t0 = 0
        mem32[m + AppearanceMorph.active] = t0:32
        mem64[m + AppearanceMorph.start_ns] = t0
        ret
    end

// appear_theme_dark_q16(m: *const AppearanceMorph) -> dark_q16: u32
appear_theme_dark_q16:
    do
        let m @ abi.arg0
        let res @ abi.ret0
        let t0 @ abi.t0, t1 @ abi.t1

        if m == 0 then
            res = 0
            ret
        end

        t0:32 = mem32[m + AppearanceMorph.theme]
        if t0 ~= 0 then
            t0 = 1
        end
        t1:32 = mem32[m + AppearanceMorph.active]
        if t1 == 0 then
            if t0 ~= 0 then
                movi @res, Q16_ONE
            else
                res = 0
            end
            ret
        end

        t1:32 = mem32[m + AppearanceMorph.prev_theme]
        if t1 ~= 0 then
            t1 = 1
        end
        if t0 == t1 then
            if t0 ~= 0 then
                movi @res, Q16_ONE
            else
                res = 0
            end
            ret
        end

        res:32 = mem32[m + AppearanceMorph.progress_q16]
        movi @t1, Q16_ONE
        if res >u t1 then
            res := t1
        end
        if t0 == 0 then
            // Dark -> Light: 65536 - progress_q16
            t1 -= res
            res := t1
        end
        ret
    end
end
