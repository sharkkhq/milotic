// bifrost/ui_shaders.asm — Portable Multi-ISA Fat-Bundle Wrapper for Sapphire `std/bifrost/ui2d_shaders.asm`
// Emits 0 bytes on import; caller emits `rodata` (or transitive-links `ui_fill_bundles`).
//
// Bundled ISAs (5 per shader -> 10 ProgramEntry slots):
//   x86_64:  AMD_RDNA2, AMD_RDNA3, CPU_AVX2, CPU_SSE2, SHADER_IR
//   aarch64: ADRENO_A7XX (or APPLE_MSL on darwin_a64), AMD_RDNA2, AMD_RDNA3, CPU_NEON, SHADER_IR

module_version 1, 0, 0

import "std/bifrost/types.asm" as bt
import "std/mem.hydro" as smem
import "std/bifrost/ui2d_shaders.hydro" as uish

// hydro: function ui_fill_bundles(out_2_progs: *bt.Program, entries_10: *bt.ProgramEntry)
contract ui_fill_bundles
	inputs    abi.arg0, abi.arg1
	outputs   none
	clobbers  abi.volatile, abi.lr, flags
	stack_max 128
	stack_net 0
end

contract _ui_fill_ent
	inputs    abi.arg0, abi.arg1, abi.arg2, abi.arg3
	outputs   none
	clobbers  abi.t0, flags
	stack_max 0
	stack_net 0
end

if_arch aarch64
contract _ui_fill_a64_gpu
	inputs    abi.arg0, abi.arg1, abi.arg2
	outputs   none
	clobbers  abi.volatile, abi.lr, flags
	stack_max 64
	stack_net 0
end
end

region text, align=16
_ui_fill_ent:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3, t0 @ abi.t0
		mem32[a0 + bt.ProgramEntry.isa_id] = a1:32
		t0:32 = bt.ProgramKind.NATIVE
		if a1:32 == bt.IsaId.SHADER_IR then
			t0:32 = bt.ProgramKind.SHADER_IR
		end
		mem32[a0 + bt.ProgramEntry.prog + bt.Program.kind] = t0:32
		mem32[a0 + bt.ProgramEntry.prog + bt.Program.isa_id] = a1:32
		mem64[a0 + bt.ProgramEntry.prog + bt.Program.code_ptr] = a2
		mem64[a0 + bt.ProgramEntry.prog + bt.Program.code_bytes] = a3
		ret
	end

if_arch x86_64
ui_fill_bundles:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let progs @ abi.s0, ent @ abi.s1, t0 @ abi.t0
		frame save abi.lr, abi.s0, abi.s1, align 16
			progs := a0
			ent := a1
			a0 := progs
			movi @a1, bt.Program.SIZE * 2
			invoke smem.zero
			a0 := ent
			movi @a1, bt.ProgramEntry.SIZE * 10
			invoke smem.zero

			// 0: ui2d_vs (RDNA2, RDNA3, AVX2, SSE2, SHADER_IR)
			a0 := ent
			a1 = bt.IsaId.AMD_RDNA2
			addr.near @a2, ui_vs_rdna2
			movi @a3, ui_vs_rdna2.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_vs_rdna2.FULLREGS
			mem32[ent + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_vs_rdna2.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 1
			a1 = bt.IsaId.AMD_RDNA3
			addr.near @a2, ui_vs_rdna3
			movi @a3, ui_vs_rdna3.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_vs_rdna3.FULLREGS
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_vs_rdna3.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 2
			a1 = bt.IsaId.CPU_AVX2
			addr.near @a2, ui_vs_avx2
			a3 = 0
			invoke _ui_fill_ent

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 3
			a1 = bt.IsaId.CPU_SSE2
			addr.near @a2, ui_vs_sse2
			a3 = 0
			invoke _ui_fill_ent

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 4
			a1 = bt.IsaId.SHADER_IR
			addr.near @a2, ui_vs_ir
			movi @a3, ui_vs_ir.SIZE
			invoke _ui_fill_ent

			t0:32 = bt.ProgramKind.BUNDLE
			mem32[progs + bt.Program.kind] = t0:32
			mem64[progs + bt.Program.code_ptr] = ent
			t0 = 5
			mem64[progs + bt.Program.code_bytes] = t0

			// 1: ui2d_fs (RDNA2, RDNA3, AVX2, SSE2, SHADER_IR)
			ent += bt.ProgramEntry.SIZE * 5
			progs += bt.Program.SIZE

			a0 := ent
			a1 = bt.IsaId.AMD_RDNA2
			addr.near @a2, ui_fs_rdna2
			movi @a3, ui_fs_rdna2.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_fs_rdna2.FULLREGS
			mem32[ent + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_fs_rdna2.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 1
			a1 = bt.IsaId.AMD_RDNA3
			addr.near @a2, ui_fs_rdna3
			movi @a3, ui_fs_rdna3.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_fs_rdna3.FULLREGS
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_fs_rdna3.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 2
			a1 = bt.IsaId.CPU_AVX2
			addr.near @a2, ui_fs_avx2
			a3 = 0
			invoke _ui_fill_ent

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 3
			a1 = bt.IsaId.CPU_SSE2
			addr.near @a2, ui_fs_sse2
			a3 = 0
			invoke _ui_fill_ent

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 4
			a1 = bt.IsaId.SHADER_IR
			addr.near @a2, ui_fs_ir
			movi @a3, ui_fs_ir.SIZE
			invoke _ui_fill_ent

			t0:32 = bt.ProgramKind.BUNDLE
			mem32[progs + bt.Program.kind] = t0:32
			mem64[progs + bt.Program.code_ptr] = ent
			t0 = 5
			mem64[progs + bt.Program.code_bytes] = t0
		end
		ret
	end
else
if_abi darwin_a64
_ui_fill_a64_gpu:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		frame save abi.lr, align 16
			a3 := a2
			a2 := a1
			a1 = bt.IsaId.APPLE_MSL
			invoke _ui_fill_ent
		end
		ret
	end
else
_ui_fill_a64_gpu:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		frame save abi.lr, align 16
			a3 := a2
			a2 := a1
			a1 = bt.IsaId.ADRENO_A7XX
			invoke _ui_fill_ent
		end
		ret
	end
end

ui_fill_bundles:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, a3 @ abi.arg3
		let progs @ abi.s0, ent @ abi.s1, t0 @ abi.t0
		frame save abi.lr, abi.s0, abi.s1, align 16
			progs := a0
			ent := a1
			a0 := progs
			movi @a1, bt.Program.SIZE * 2
			invoke smem.zero
			a0 := ent
			movi @a1, bt.ProgramEntry.SIZE * 10
			invoke smem.zero

			// 0: ui2d_vs
			a0 := ent
			addr.near @a1, ui_vs_a64_gpu
			movi @a2, ui_vs_a64_gpu.SIZE
			invoke _ui_fill_a64_gpu

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 1
			a1 = bt.IsaId.AMD_RDNA2
			addr.near @a2, ui_vs_rdna2
			movi @a3, ui_vs_rdna2.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_vs_rdna2.FULLREGS
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_vs_rdna2.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 2
			a1 = bt.IsaId.AMD_RDNA3
			addr.near @a2, ui_vs_rdna3
			movi @a3, ui_vs_rdna3.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_vs_rdna3.FULLREGS
			mem32[ent + bt.ProgramEntry.SIZE * 2 + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_vs_rdna3.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.SIZE * 2 + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 3
			a1 = bt.IsaId.CPU_NEON
			addr.near @a2, ui_vs_neon
			a3 = 0
			invoke _ui_fill_ent

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 4
			a1 = bt.IsaId.SHADER_IR
			addr.near @a2, ui_vs_ir
			movi @a3, ui_vs_ir.SIZE
			invoke _ui_fill_ent

			t0:32 = bt.ProgramKind.BUNDLE
			mem32[progs + bt.Program.kind] = t0:32
			mem64[progs + bt.Program.code_ptr] = ent
			t0 = 5
			mem64[progs + bt.Program.code_bytes] = t0

			// 1: ui2d_fs
			ent += bt.ProgramEntry.SIZE * 5
			progs += bt.Program.SIZE

			a0 := ent
			addr.near @a1, ui_fs_a64_gpu
			movi @a2, ui_fs_a64_gpu.SIZE
			invoke _ui_fill_a64_gpu

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 1
			a1 = bt.IsaId.AMD_RDNA2
			addr.near @a2, ui_fs_rdna2
			movi @a3, ui_fs_rdna2.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_fs_rdna2.FULLREGS
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_fs_rdna2.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.SIZE * 1 + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 2
			a1 = bt.IsaId.AMD_RDNA3
			addr.near @a2, ui_fs_rdna3
			movi @a3, ui_fs_rdna3.SIZE
			invoke _ui_fill_ent
			movi @t0, ui_fs_rdna3.FULLREGS
			mem32[ent + bt.ProgramEntry.SIZE * 2 + bt.ProgramEntry.prog + bt.Program.full_regs] = t0:32
			movi @t0, ui_fs_rdna3.CONSTVEC4S
			mem32[ent + bt.ProgramEntry.SIZE * 2 + bt.ProgramEntry.prog + bt.Program.const_vec4s] = t0:32

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 3
			a1 = bt.IsaId.CPU_NEON
			addr.near @a2, ui_fs_neon
			a3 = 0
			invoke _ui_fill_ent

			a0 := ent
			a0 += bt.ProgramEntry.SIZE * 4
			a1 = bt.IsaId.SHADER_IR
			addr.near @a2, ui_fs_ir
			movi @a3, ui_fs_ir.SIZE
			invoke _ui_fill_ent

			t0:32 = bt.ProgramKind.BUNDLE
			mem32[progs + bt.Program.kind] = t0:32
			mem64[progs + bt.Program.code_ptr] = ent
			t0 = 5
			mem64[progs + bt.Program.code_bytes] = t0
		end
		ret
	end
end

if_arch x86_64
	align 16
	ui_vs_avx2: emit uish.ui2d_vs as cpu_x64_avx2
	align 16
	ui_vs_sse2: emit uish.ui2d_vs as cpu_x64_sse2
	align 16
	ui_fs_avx2: emit uish.ui2d_fs as cpu_x64_avx2
	align 16
	ui_fs_sse2: emit uish.ui2d_fs as cpu_x64_sse2
else
	align 16
	ui_vs_neon: emit uish.ui2d_vs as cpu_a64_neon
	align 16
	ui_fs_neon: emit uish.ui2d_fs as cpu_a64_neon
end

end

region rodata, align=256
	align 256
	ui_vs_rdna2: emit uish.ui2d_vs as amd_rdna2
	align 256
	ui_vs_rdna3: emit uish.ui2d_vs as amd_rdna3
	align 256
	ui_fs_rdna2: emit uish.ui2d_fs as amd_rdna2
	align 256
	ui_fs_rdna3: emit uish.ui2d_fs as amd_rdna3
	align 16
	ui_vs_ir: emit uish.ui2d_vs as shader_ir
	align 16
	ui_fs_ir: emit uish.ui2d_fs as shader_ir
if_arch aarch64
	if_abi darwin_a64
		align 16
		ui_vs_a64_gpu: emit uish.ui2d_vs as apple_msl
		align 16
		ui_fs_a64_gpu: emit uish.ui2d_fs as apple_msl
	else
		align 256
		ui_vs_a64_gpu: emit uish.ui2d_vs as adreno_a7xx
		align 256
		ui_fs_a64_gpu: emit uish.ui2d_fs as adreno_a7xx
	end
end
end
