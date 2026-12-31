// tests/milotic_proofs.asm — Local SMT Formal Proofs for Milotic Core Invariants (P2)
// Verified on both sysv_x64 and aapcs64 via `sapphire prove --target sysv_x64,aapcs64`.
// Covers:
//   1. Channel bounds (`clamp_channel_u8`)
//   2. Tween endpoints (`tween_endpoint_q16`)
//   3. Clip intersections (`clip_intersect_1d`)
//   4. Cursor advancement (`span_advance_bounded`)
//   5. Signal indices (`signal_slot_in_bounds`)
//   6. Arena rollback (`arena_rollback_mark`)

org 0x400000

// 1. Channel bounds: clamps any signed 64-bit channel value into [0, 255].
contract clamp_channel_u8
	inputs    abi.arg0
	outputs   abi.ret0
	clobbers  flags
	stack_max 0
	stack_net 0
	ensures   abi.ret0 >=s 0 && abi.ret0 <=s 255
	ensures   (old(abi.arg0) <s 0) ==> (abi.ret0 == 0)
	ensures   (old(abi.arg0) >s 255) ==> (abi.ret0 == 255)
	ensures   (old(abi.arg0) >=s 0 && old(abi.arg0) <=s 255) ==> (abi.ret0 == old(abi.arg0))
end
clamp_channel_u8:
	do
		let x @ abi.arg0, r @ abi.ret0
		r := x
		if r <s 0 then
			r = 0
		elseif r >s 255 then
			r = 255
		end
		ret
	end

// 2. Tween endpoints & Q16 linear interpolation: returns exact start when t == 0,
//    exact end when t >= 65536, and va + (((vb - va) * t) >> 16) in [va, vb] otherwise.
contract tween_endpoint_q16
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  abi.t0, abi.t1, flags
	stack_max 0
	stack_net 0
	requires  abi.arg0 >=s 0 && abi.arg1 >=s abi.arg0 && abi.arg1 <=s 4096 && abi.arg2 <=u 65536
	ensures   (old(abi.arg2) == 0) ==> (abi.ret0 == old(abi.arg0))
	ensures   (old(abi.arg2) == 65536) ==> (abi.ret0 == old(abi.arg1))
	ensures   (old(abi.arg0) == old(abi.arg1)) ==> (abi.ret0 == old(abi.arg0))
	ensures   abi.ret0 >=s old(abi.arg0) && abi.ret0 <=s old(abi.arg1)
end
tween_endpoint_q16:
	do
		let va @ abi.arg0, vb @ abi.arg1, vt @ abi.arg2, r @ abi.ret0, lim @ abi.t0, diff @ abi.t1
		movi @lim, 65536
		if vt == 0 then
			r := va
		elseif vt >=u lim then
			r := vb
		else
			diff := vb
			diff -= va
			diff *= vt
			diff >>= 16
			r := va
			r += diff
		end
		ret
	end

// 3. Clip intersection (1D): intersects [a0, a1] with [b0, b1].
//    Returns (lo, hi) with lo = max(a0, b0), hi = min(a1, b1) when overlapping, or hi == lo when disjoint.
contract clip_intersect_1d
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   abi.ret0, abi.ret1
	clobbers  flags
	stack_max 0
	stack_net 0
	requires  abi.arg0 <=s abi.arg1 && abi.arg2 <=s abi.arg3
	ensures   abi.ret0 <=s abi.ret1
	ensures   abi.ret0 >=s old(abi.arg0) && abi.ret0 >=s old(abi.arg2)
	ensures   (old(abi.arg0) <=s old(abi.arg3) && old(abi.arg2) <=s old(abi.arg1)) ==> (abi.ret1 <=s old(abi.arg1) && abi.ret1 <=s old(abi.arg3) && (abi.ret1 == old(abi.arg1) || abi.ret1 == old(abi.arg3)))
	ensures   (old(abi.arg0) >s old(abi.arg3) || old(abi.arg2) >s old(abi.arg1)) ==> (abi.ret0 == abi.ret1)
end
clip_intersect_1d:
	do
		let x0_a @ abi.arg0, x1_a @ abi.arg1, x0_b @ abi.arg2, x1_b @ abi.arg3
		let c_lo @ abi.ret0, c_hi @ abi.ret1
		c_lo := x0_a
		if x0_b >s c_lo then
			c_lo := x0_b
		end
		c_hi := x1_a
		if x1_b <s c_hi then
			c_hi := x1_b
		end
		if c_hi <s c_lo then
			c_hi := c_lo
		end
		ret
	end

// 4. Cursor advancement on a borrowed span: advances (pos, rem) by min(step, rem).
//    Proves no overflow, monotonic pos, non-negative rem, and exact conservation pos + rem == old(pos) + old(rem).
contract span_advance_bounded
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0, abi.ret1
	clobbers  abi.t0, flags
	stack_max 0
	stack_net 0
	requires  no_uadd_ovf(abi.arg0, abi.arg1)
	ensures   abi.ret0 >=u old(abi.arg0)
	ensures   abi.ret1 <=u old(abi.arg1)
	ensures   abi.ret0 + abi.ret1 == old(abi.arg0) + old(abi.arg1)
	ensures   (old(abi.arg2) <=u old(abi.arg1)) ==> (abi.ret0 == old(abi.arg0) + old(abi.arg2))
	ensures   (old(abi.arg2) >u old(abi.arg1)) ==> (abi.ret1 == 0)
end
span_advance_bounded:
	do
		let pos @ abi.arg0, rem @ abi.arg1, step @ abi.arg2
		let npos @ abi.ret0, nrem @ abi.ret1, st @ abi.t0
		st := step
		if st >u rem then
			npos := pos
			npos += rem
			nrem = 0
		else
			npos := pos
			npos += st
			nrem := rem
			nrem -= st
		end
		ret
	end

// 5. Signal index validation: maps candidate index against capacity `cap`,
//    returning `idx` if `idx < cap`, else sentinel `0xFFFFFFFF`.
contract signal_slot_in_bounds
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  flags
	stack_max 0
	stack_net 0
	requires  abi.arg1 <=u 65536
	ensures   (old(abi.arg0) <u old(abi.arg1)) ==> (abi.ret0 == old(abi.arg0) && abi.ret0 <u old(abi.arg1))
	ensures   (old(abi.arg0) >=u old(abi.arg1)) ==> (abi.ret0 == 0xFFFFFFFF)
end
signal_slot_in_bounds:
	do
		let idx @ abi.arg0, cap @ abi.arg1, r @ abi.ret0
		if idx <u cap then
			r := idx
		else
			movi @r, 0xFFFFFFFF
		end
		ret
	end

// 6. Arena rollback: restores arena `used` to `mark` iff `mark <= used <= cap`;
//    otherwise preserves `used`. Proves returned `used <= cap` and `used <= old(used)`.
contract arena_rollback_mark
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   abi.ret0
	clobbers  flags
	stack_max 0
	stack_net 0
	requires  abi.arg0 <=u abi.arg2
	ensures   abi.ret0 <=u old(abi.arg2)
	ensures   abi.ret0 <=u old(abi.arg0)
	ensures   (old(abi.arg1) <=u old(abi.arg0)) ==> (abi.ret0 == old(abi.arg1))
	ensures   (old(abi.arg1) >u old(abi.arg0)) ==> (abi.ret0 == old(abi.arg0))
end
arena_rollback_mark:
	do
		let used @ abi.arg0, mark @ abi.arg1, cap @ abi.arg2, r @ abi.ret0
		if mark <=u used then
			r := mark
		else
			r := used
		end
		ret
	end
