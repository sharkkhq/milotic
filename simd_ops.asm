// simd_ops.asm — Layer 1: Freestanding SIMD pixel-format swizzle hot-path kernels
// Specification: std/simd/SPEC.md (strict [ptr, ptr+count*4) bounds; unaligned-safe)
// Dependencies: std/simd/cpu.asm (freestanding; integer GP probe only)
// Regions:
//   rodata        — shuffle/byte-swap masks
//   text          — requires=asimd (AArch64 NEON) | requires=sse2 (x86-64 SSE2 baseline)
//   text_dispatch — unannotated x86-64 runtime AVX2 selector (zero cpu-feature-mismatch)
//   text_avx2     — requires=avx2 (x86-64 only; vpshufb 32B kernel + vzeroupper)

module_version 1, 0, 0

import "std/simd/cpu.asm" as cpu

// hydro: function swizzle_argb_rgba_row(pixels: *u32, count: u64)
// hydro: function swizzle_argb_rgba_rect(pixels: *u32, stride_px: u64, width: u64, height: u64)

if_arch aarch64
	contract swizzle_argb_rgba_row
		inputs    x0, x1
		outputs   none
		clobbers  x0, x1, x9, x10, x11, v0, v1, v2, flags
		stack_max 0
		stack_net 0
	end
	contract swizzle_argb_rgba_rect
		inputs    x0, x1, x2, x3
		outputs   none
		clobbers  x0, x1, x2, x3, x9, x10, x11, x12, x13, v0, v1, v2, flags
		stack_max 0
		stack_net 0
	end
elseif_arch x86_64
	if_abi win64_x64
		contract _swizzle_argb_rgba_row_sse2_sysv
			inputs    rdi, rsi
			outputs   none
			clobbers  rax, rcx, rdi, rsi, xmm0..xmm3, flags
			stack_max 0
			stack_net 0
		end
		contract _swizzle_argb_rgba_row_sse2_win64
			inputs    rcx, rdx
			outputs   none
			clobbers  rax, rcx, xmm0..xmm3, flags
			stack_max 32
			stack_net 0
		end
		contract _swizzle_argb_rgba_row_avx2_sysv
			inputs    rdi, rsi
			outputs   none
			clobbers  rax, rcx, rdi, rsi, ymm0..ymm1, flags
			stack_max 0
			stack_net 0
		end
		contract _swizzle_argb_rgba_row_avx2_win64
			inputs    rcx, rdx
			outputs   none
			clobbers  rax, rcx, ymm0..ymm1, flags
			stack_max 32
			stack_net 0
		end
		contract swizzle_argb_rgba_row
			inputs    rcx, rdx
			outputs   none
			clobbers  rax, rcx, rdx, r8..r10, xmm0..xmm3, ymm0..ymm1, flags
			stack_max 72
			stack_net 0
		end
		contract swizzle_argb_rgba_rect
			inputs    rcx, rdx, r8, r9
			outputs   none
			clobbers  rax, rcx, rdx, r8..r11, xmm0..xmm3, ymm0..ymm1, flags
			stack_max 112
			stack_net 0
		end
	else
		contract _swizzle_argb_rgba_row_sse2_sysv
			inputs    rdi, rsi
			outputs   none
			clobbers  rax, rcx, rdi, rsi, xmm0..xmm3, flags
			stack_max 0
			stack_net 0
		end
		contract _swizzle_argb_rgba_row_avx2_sysv
			inputs    rdi, rsi
			outputs   none
			clobbers  rax, rcx, rdi, rsi, ymm0..ymm1, flags
			stack_max 0
			stack_net 0
		end
		contract swizzle_argb_rgba_row
			inputs    rdi, rsi
			outputs   none
			clobbers  rax, rcx, rdx, rdi, rsi, r8..r10, xmm0..xmm3, ymm0..ymm1, flags
			stack_max 24
			stack_net 0
		end
		contract swizzle_argb_rgba_rect
			inputs    rdi, rsi, rdx, rcx
			outputs   none
			clobbers  rax, rcx, rdx, rdi, rsi, r8..r11, xmm0..xmm3, ymm0..ymm1, flags
			stack_max 64
			stack_net 0
		end
	end
end

region rodata, align=16
_swizzle_mask_neon:
	byte 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15
	align 16
_swizzle_mask_sse2:
	dword 0x00FF00FF, 0x00FF00FF, 0x00FF00FF, 0x00FF00FF
	align 16
_swizzle_mask_avx2:
	byte 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15
	byte 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15
end

if_arch aarch64
	region text, requires=asimd, align=16
	align 4
	// swizzle_argb_rgba_row(pixels=x0, count=x1)
	// Swaps bytes 0 and 2 of each LE u32: 0xAARRGGBB <-> 0xAABBGGRR.
	swizzle_argb_rgba_row:
		cbz x1, .done
		addr x9, _swizzle_mask_neon
		ldr q2, [x9]
	.loop8:
		cmp x1, 8
		b.lo .check4
		ldp q0, q1, [x0]
		tbl v0.16b, {v0.16b}, v2.16b
		tbl v1.16b, {v1.16b}, v2.16b
		stp q0, q1, [x0], 32
		sub x1, x1, 8
		b .loop8
	.check4:
		cmp x1, 4
		b.lo .tail
		ldr q0, [x0]
		tbl v0.16b, {v0.16b}, v2.16b
		str q0, [x0], 16
		sub x1, x1, 4
	.tail:
		cbz x1, .done
	.tail_loop:
		ldrb w10, [x0, 0]
		ldrb w11, [x0, 2]
		strb w11, [x0, 0]
		strb w10, [x0, 2]
		add x0, x0, 4
		subs x1, x1, 1
		b.ne .tail_loop
	.done:
		ret

		align 4
		// swizzle_argb_rgba_rect(pixels=x0, stride_px=x1, width=x2, height=x3)
	swizzle_argb_rgba_rect:
		cbz x2, .rdone
		cbz x3, .rdone
		lsl x12, x1, 2
		addr x9, _swizzle_mask_neon
		ldr q2, [x9]
	.rrow:
		mov x13, x0
		mov x1, x2
	.rloop8:
		cmp x1, 8
		b.lo .rcheck4
		ldp q0, q1, [x13]
		tbl v0.16b, {v0.16b}, v2.16b
		tbl v1.16b, {v1.16b}, v2.16b
		stp q0, q1, [x13], 32
		sub x1, x1, 8
		b .rloop8
	.rcheck4:
		cmp x1, 4
		b.lo .rtail
		ldr q0, [x13]
		tbl v0.16b, {v0.16b}, v2.16b
		str q0, [x13], 16
		sub x1, x1, 4
	.rtail:
		cbz x1, .rnext
	.rtail_loop:
		ldrb w10, [x13, 0]
		ldrb w11, [x13, 2]
		strb w11, [x13, 0]
		strb w10, [x13, 2]
		add x13, x13, 4
		subs x1, x1, 1
		b.ne .rtail_loop
	.rnext:
		add x0, x0, x12
		subs x3, x3, 1
		b.ne .rrow
	.rdone:
		ret
	end
elseif_arch x86_64
	region text, requires=sse2, align=16
	if_abi win64_x64
		align 4
		// Windows x64 baseline wrapper: preserves rdi/rsi and Win64 stack rules.
		_swizzle_argb_rgba_row_sse2_win64:
			push rdi
			push rsi
			sub rsp, 8
			mov rdi, rcx
			mov rsi, rdx
			call _swizzle_argb_rgba_row_sse2_sysv
			add rsp, 8
			pop rsi
			pop rdi
			ret
	end

	align 4
	// _swizzle_argb_rgba_row_sse2_sysv(pixels=rdi, count=rsi)
	// Pure SSE2 (no SSSE3 pshufb): 4 pixels / 16 B per iteration + scalar tail.
	_swizzle_argb_rgba_row_sse2_sysv:
		test rsi, rsi
		jz .done
		movdqu xmm2, oword [rip + _swizzle_mask_sse2]
		cmp rsi, 4
		jb .tail
	.loop4:
		movdqu xmm0, oword [rdi]
		movdqa xmm1, xmm0
		pand xmm1, xmm2
		pxor xmm0, xmm1
		movdqa xmm3, xmm1
		pslld xmm1, 16
		psrld xmm3, 16
		por xmm0, xmm1
		por xmm0, xmm3
		movdqu oword [rdi], xmm0
		add rdi, 16
		sub rsi, 4
		cmp rsi, 4
		jae .loop4
	.tail:
		test rsi, rsi
		jz .done
	.tail_loop:
		movzx eax, byte [rdi]
		movzx ecx, byte [rdi + 2]
		mov byte [rdi], cl
		mov byte [rdi + 2], al
		add rdi, 4
		sub rsi, 1
		jnz .tail_loop
	.done:
		ret
	end

	region text_dispatch, align=16
	align 4
	// swizzle_argb_rgba_row — unannotated runtime dispatcher (AVX2 if present, else SSE2)
	if_abi win64_x64
		swizzle_argb_rgba_row:
			sub rsp, 56
			mov qword [rsp + 32], rcx
			mov qword [rsp + 40], rdx
			call cpu.has_avx2
			mov rcx, qword [rsp + 32]
			mov rdx, qword [rsp + 40]
			add rsp, 56
			test eax, eax
			jnz _swizzle_argb_rgba_row_avx2_win64
			jmp _swizzle_argb_rgba_row_sse2_win64

			align 4
			// swizzle_argb_rgba_rect(pixels=rcx, stride_px=rdx, width=r8, height=r9)
			// Probes AVX2 ONCE per rect (avoids per-row CPUID serialization).
		swizzle_argb_rgba_rect:
			test r8, r8
			jz .win_rdone
			test r9, r9
			jz .win_rdone
			frame save rbx, r12, r13, r14, outargs 32, align 16
				mov rbx, rcx
				lea r12, [rdx * 4]
				mov r13, r8
				mov r14, r9
				call cpu.has_avx2
				test eax, eax
				jnz .win_avx2_loop
			.win_sse2_loop:
				mov rcx, rbx
				mov rdx, r13
				call _swizzle_argb_rgba_row_sse2_win64
				add rbx, r12
				sub r14, 1
				jnz .win_sse2_loop
				jmp .win_repi
			.win_avx2_loop:
				mov rcx, rbx
				mov rdx, r13
				call _swizzle_argb_rgba_row_avx2_win64
				add rbx, r12
				sub r14, 1
				jnz .win_avx2_loop
			.win_repi:
			end
		.win_rdone:
			ret
		else
		swizzle_argb_rgba_row:
			sub rsp, 8
			call cpu.has_avx2
			add rsp, 8
			test eax, eax
			jnz _swizzle_argb_rgba_row_avx2_sysv
			jmp _swizzle_argb_rgba_row_sse2_sysv

			align 4
			// swizzle_argb_rgba_rect(pixels=rdi, stride_px=rsi, width=rdx, height=rcx)
			// Probes AVX2 ONCE per rect (avoids per-row CPUID serialization).
		swizzle_argb_rgba_rect:
			test rdx, rdx
			jz .sysv_rdone
			test rcx, rcx
			jz .sysv_rdone
			frame save rbx, r12, r13, r14, align 16
				mov rbx, rdi
				lea r12, [rsi * 4]
				mov r13, rdx
				mov r14, rcx
				call cpu.has_avx2
				test eax, eax
				jnz .sysv_avx2_loop
			.sysv_sse2_loop:
				mov rdi, rbx
				mov rsi, r13
				call _swizzle_argb_rgba_row_sse2_sysv
				add rbx, r12
				sub r14, 1
				jnz .sysv_sse2_loop
				jmp .sysv_repi
			.sysv_avx2_loop:
				mov rdi, rbx
				mov rsi, r13
				call _swizzle_argb_rgba_row_avx2_sysv
				add rbx, r12
				sub r14, 1
				jnz .sysv_avx2_loop
			.sysv_repi:
			end
		.sysv_rdone:
			ret
	end
	end

	region text_avx2, requires=avx2, align=16
	if_abi win64_x64
		align 4
		// Windows x64 AVX2 wrapper: preserves rdi/rsi, vzeroupper already done by body.
		_swizzle_argb_rgba_row_avx2_win64:
			push rdi
			push rsi
			sub rsp, 8
			mov rdi, rcx
			mov rsi, rdx
			call _swizzle_argb_rgba_row_avx2_sysv
			add rsp, 8
			pop rsi
			pop rdi
			ret
	end

	align 4
	// _swizzle_argb_rgba_row_avx2_sysv(pixels=rdi, count=rsi)
	// AVX2 8 pixels / 32 B per iteration via vpshufb + scalar tail + vzeroupper.
	_swizzle_argb_rgba_row_avx2_sysv:
		test rsi, rsi
		jz .done
		vmovdqu ymm1, ymmword [rip + _swizzle_mask_avx2]
		cmp rsi, 8
		jb .tail
	.loop8:
		vmovdqu ymm0, ymmword [rdi]
		vpshufb ymm0, ymm0, ymm1
		vmovdqu ymmword [rdi], ymm0
		add rdi, 32
		sub rsi, 8
		cmp rsi, 8
		jae .loop8
	.tail:
		test rsi, rsi
		jz .done
	.tail_loop:
		movzx eax, byte [rdi]
		movzx ecx, byte [rdi + 2]
		mov byte [rdi], cl
		mov byte [rdi + 2], al
		add rdi, 4
		sub rsi, 1
		jnz .tail_loop
	.done:
		vzeroupper
		ret
	end
end
