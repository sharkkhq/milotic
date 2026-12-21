// simd_ops.asm — Layer 1: Thin Runtime AVX2 Dispatcher over Sapphire `std/draw2d/pixel.asm`
// Specification: docs/simd-spec.md (strict [ptr, ptr+count*4) bounds; unaligned-safe)
// Dependencies: std/arch/cpu.asm, std/draw2d/pixel.asm (100% freestanding, 6-ABI proven)
// Regions:
//   rodata        — re-emits std/draw2d/pixel.asm rodata masks
//   text          — re-emits std/draw2d/pixel.asm NEON (AArch64) / SSE2 (x86-64) kernels
//   text_dispatch — unannotated x86-64 runtime AVX2 selector (zero cpu-feature-mismatch)
//   text_avx2     — re-emits std/draw2d/pixel.asm AVX2 kernels (x86-64 only)

module_version 1, 0, 0

import "std/arch/cpu.asm" as cpu
import "std/draw2d/pixel.asm" as px2d

if_arch aarch64
	// hydro: function swizzle_argb_rgba_row(pixels: *u32, count: u64)
	alias swizzle_argb_rgba_row = px2d.swizzle_rb_row

	// hydro: function swizzle_argb_rgba_rect(pixels: *u32, stride_px: u64, width: u64, height: u64)
	alias swizzle_argb_rgba_rect = px2d.swizzle_rb_rect

	// hydro: function fill_u32_rect(pixels: *u32, stride_px: u64, dims_wh: u64, color: u32)
	alias fill_u32_rect = px2d.fill_u32_rect
elseif_arch x86_64
	// hydro: function swizzle_argb_rgba_row(pixels: *u32, count: u64)
	// hydro: function swizzle_argb_rgba_rect(pixels: *u32, stride_px: u64, width: u64, height: u64)
	// hydro: function fill_u32_rect(pixels: *u32, stride_px: u64, dims_wh: u64, color: u32)
	if_abi win64_x64
		contract swizzle_argb_rgba_row
			inputs    rcx, rdx
			outputs   none
			clobbers  rax, rcx, rdx, r8..r10, xmm0..xmm3, ymm0..ymm1, flags
			stack_max 88
			stack_net 0
		end
		contract swizzle_argb_rgba_rect
			inputs    rcx, rdx, r8, r9
			outputs   none
			clobbers  rax, rcx, rdx, r8..r11, xmm0..xmm3, ymm0..ymm1, flags
			stack_max 104
			stack_net 0
		end
		contract fill_u32_rect
			inputs    rcx, rdx, r8, r9
			outputs   none
			clobbers  rax, rcx, rdx, r8..r11, xmm0, ymm0, flags
			stack_max 104
			stack_net 0
		end
	else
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
			stack_max 40
			stack_net 0
		end
		contract fill_u32_rect
			inputs    rdi, rsi, rdx, rcx
			outputs   none
			clobbers  rax, rcx, rdx, rdi, rsi, r8..r11, xmm0, ymm0, flags
			stack_max 40
			stack_net 0
		end
	end
end

region rodata, align=16
	emit_once px2d.rodata
end

if_arch aarch64
	region text, requires=asimd, align=16
		emit_once px2d.text
	end
elseif_arch x86_64
	region text, requires=sse2, align=16
		emit_once px2d.text
	end

	region text_avx2, requires=avx2, align=16
		emit_once px2d.text_avx2
	end

	region text_dispatch, align=16
	if_abi win64_x64
		align 4
		swizzle_argb_rgba_row:
			sub rsp, 56
			mov qword [rsp + 32], rcx
			mov qword [rsp + 40], rdx
			call cpu.has_avx2
			mov rcx, qword [rsp + 32]
			mov rdx, qword [rsp + 40]
			add rsp, 56
			test eax, eax
			jnz px2d.swizzle_rb_row_avx2
			jmp px2d.swizzle_rb_row

			align 4
		swizzle_argb_rgba_rect:
			sub rsp, 72
			mov qword [rsp + 32], rcx
			mov qword [rsp + 40], rdx
			mov qword [rsp + 48], r8
			mov qword [rsp + 56], r9
			call cpu.has_avx2
			mov rcx, qword [rsp + 32]
			mov rdx, qword [rsp + 40]
			mov r8, qword [rsp + 48]
			mov r9, qword [rsp + 56]
			add rsp, 72
			test eax, eax
			jnz px2d.swizzle_rb_rect_avx2
			jmp px2d.swizzle_rb_rect

			align 4
		fill_u32_rect:
			sub rsp, 72
			mov qword [rsp + 32], rcx
			mov qword [rsp + 40], rdx
			mov qword [rsp + 48], r8
			mov qword [rsp + 56], r9
			call cpu.has_avx2
			mov rcx, qword [rsp + 32]
			mov rdx, qword [rsp + 40]
			mov r8, qword [rsp + 48]
			mov r9, qword [rsp + 56]
			add rsp, 72
			test eax, eax
			jnz px2d.fill_u32_rect_avx2
			jmp px2d.fill_u32_rect
		else
			align 4
		swizzle_argb_rgba_row:
			sub rsp, 8
			call cpu.has_avx2
			add rsp, 8
			test eax, eax
			jnz px2d.swizzle_rb_row_avx2
			jmp px2d.swizzle_rb_row

			align 4
		swizzle_argb_rgba_rect:
			sub rsp, 24
			mov qword [rsp], rdx
			mov qword [rsp + 8], rcx
			call cpu.has_avx2
			mov rdx, qword [rsp]
			mov rcx, qword [rsp + 8]
			add rsp, 24
			test eax, eax
			jnz px2d.swizzle_rb_rect_avx2
			jmp px2d.swizzle_rb_rect

			align 4
		fill_u32_rect:
			sub rsp, 24
			mov qword [rsp], rdx
			mov qword [rsp + 8], rcx
			call cpu.has_avx2
			mov rdx, qword [rsp]
			mov rcx, qword [rsp + 8]
			add rsp, 24
			test eax, eax
			jnz px2d.fill_u32_rect_avx2
			jmp px2d.fill_u32_rect
	end
	end
end
