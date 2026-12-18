// bifrost/c_bifrost_abi.asm — Standalone Relocatable C ABI Object for Milotic Bifrost Ergo
// Exports strictly STB_GLOBAL `milotic_bifrost_*` symbols (zero libc, zero globals, zero symbol collisions
// with `libmilotic`, `libmilotic_kahlua`, `libmilotic_chai`, or `libmilotic_espresso`).

import "std/mem.asm" as mem
import "std/compress/deflate.asm" as deflate
import "std/gfx/blit.asm" as blit
if_abi linux
	import "std/os/linux.asm" as lnx
end
import "std/bifrost/types.asm" as bt
import "std/bifrost/bifrost.asm" as bf
import "std/bifrost/auto.asm" as bfa
import "std/bifrost/ui2d.asm" as ui2d
import "std/gpu/cpu/abi.asm" as cabi
import "user/lib/gfx/math.asm" as math
import "user/lib/gfx/color.asm" as color
import "user/lib/gfx/surface.asm" as surf
import "user/lib/gfx/font.asm" as font
import "./milotic_shaders.asm" as msh
import "./renderer.asm" as bfren
import "./session.asm" as bfsess

if_arch aarch64
	_BF_CPU_ISA = cabi.CPU_ISA_NEON
else
	_BF_CPU_ISA = cabi.CPU_ISA_SSE2
end

export milotic_bifrost_footprint, function
export milotic_bifrost_init, function
export milotic_bifrost_close, function
export milotic_bifrost_backend, function
export milotic_bifrost_last_stats, function
export milotic_bifrost_render, function

alias milotic_bifrost_footprint  = bfsess.session_footprint
alias milotic_bifrost_close      = bfsess.session_close
alias milotic_bifrost_backend    = bfsess.session_backend
alias milotic_bifrost_last_stats = bfsess.session_last_stats

region rodata, alloc, align=16
	emit deflate.rodata
	emit math.rodata
	emit color.rodata
end

region text, alloc, exec, align=16

if_abi linux
align 16
_bf_fill_amd:
	do
		let r_s @ abi.arg0, t0 @ abi.t0
		addr @t0, _bf_vs_amd
		mem64[r_s + bfsess.SessionSpec.vs_amd + bt.Program.code_ptr] = t0
		movi @t0, _bf_vs_amd.SIZE
		mem64[r_s + bfsess.SessionSpec.vs_amd + bt.Program.code_bytes] = t0
		movi @t0, _bf_vs_amd.FULLREGS
		mem32[r_s + bfsess.SessionSpec.vs_amd + bt.Program.full_regs] = t0:32
		movi @t0, _bf_vs_amd.CONSTVEC4S
		mem32[r_s + bfsess.SessionSpec.vs_amd + bt.Program.const_vec4s] = t0:32

		addr @t0, _bf_fs_amd
		mem64[r_s + bfsess.SessionSpec.fs_amd + bt.Program.code_ptr] = t0
		movi @t0, _bf_fs_amd.SIZE
		mem64[r_s + bfsess.SessionSpec.fs_amd + bt.Program.code_bytes] = t0
		movi @t0, _bf_fs_amd.FULLREGS
		mem32[r_s + bfsess.SessionSpec.fs_amd + bt.Program.full_regs] = t0:32
		movi @t0, _bf_fs_amd.CONSTVEC4S
		mem32[r_s + bfsess.SessionSpec.fs_amd + bt.Program.const_vec4s] = t0:32
		ret
	end
else
align 16
_bf_fill_amd:
	do
		ret
	end
end

// milotic_bifrost_t *milotic_bifrost_init(void *arena, size_t bytes, uint32_t prefer_gpu)
align 16
milotic_bifrost_init:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let r0 @ abi.ret0, t0 @ abi.t0
		let r_arena @ abi.s0, r_bytes @ abi.s1, r_pref @ abi.s2, r_sp @ abi.s3
		frame save abi.lr, abi.s0, abi.s1, abi.s2, abi.s3, locals(spec: bfsess.SessionSpec), outargs 32, align 16
			r_arena := a0
			r_bytes := a1
			r_pref  := a2
			if r_arena == 0 then
				r0 = 0
				goto .done
			end
			invoke bfsess.session_footprint
			if r_bytes <u r0 then
				r0 = 0
				goto .done
			end
			addr_stack @r_sp, frame.spec
			a0 := r_sp
			a1 = 0
			movi @a2, bfsess.SessionSpec.SIZE
			invoke mem.set

			mem32[r_sp + bfsess.SessionSpec.prefer_gpu] = r_pref:32
			t0:32 = bt.ProgramKind.NATIVE
			mem32[r_sp + bfsess.SessionSpec.vs_cpu + bt.Program.kind] = t0:32
			mem32[r_sp + bfsess.SessionSpec.fs_cpu + bt.Program.kind] = t0:32
			t0:32 = _BF_CPU_ISA
			mem32[r_sp + bfsess.SessionSpec.vs_cpu + bt.Program.isa_id] = t0:32
			mem32[r_sp + bfsess.SessionSpec.fs_cpu + bt.Program.isa_id] = t0:32
			addr @t0, _bf_vs_cpu
			mem64[r_sp + bfsess.SessionSpec.vs_cpu + bt.Program.code_ptr] = t0
			addr @t0, _bf_fs_cpu
			mem64[r_sp + bfsess.SessionSpec.fs_cpu + bt.Program.code_ptr] = t0

			a0 := r_sp
			invoke _bf_fill_amd

			a0 := r_arena
			a1 := r_sp
			invoke bfsess.session_open
			if r0:32 == 0 then
				r0 := r_arena
			else
				r0 = 0
			end
		.done:
		end
		ret
	end

// int32_t milotic_bifrost_render(milotic_bifrost_t *bf, const milotic_bifrost_render_t *desc)
align 16
milotic_bifrost_render:
	do
		frame save abi.lr, outargs 32, align 16
			invoke bfsess.session_render
		end
		ret
	end

align 256
_bf_vs_cpu: emit msh.milotic_ui_vs as cpu
align 256
_bf_fs_cpu: emit msh.milotic_ui_fs as cpu
if_abi linux
align 256
_bf_vs_amd: emit msh.milotic_ui_vs as amd_rdna2
align 256
_bf_fs_amd: emit msh.milotic_ui_fs as amd_rdna2
end

	emit mem.text
	emit deflate.text
	emit blit.text
	if_abi linux
		emit lnx.text
	end
	emit math.text
	emit color.text
	emit surf.text
	emit font.text
	emit bfa.core
	emit ui2d.text
	emit bfren.text
	emit bfsess.text
end
