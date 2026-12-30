// bifrost/c_bifrost_abi.asm — Standalone Relocatable C ABI Object for Milotic Bifrost Ergo
// Exports strictly STB_GLOBAL `milotic_bifrost_*` symbols (zero libc, zero globals, zero symbol collisions
// with `libmilotic`, `libmilotic_kahlua`, `libmilotic_chai`, or `libmilotic_espresso`).

import "std/mem.hydro" as mem
import "std/enc/codec.hydro" as codec
import "std/image/png.hydro" as png
import "std/compress/deflate.hydro" as deflate
import "std/bifrost/surface.hydro" as blit
if_abi linux
	import "std/os/linux.asm" as lnx
end
import "std/bifrost/types.asm" as bt
import "std/bifrost/bifrost.asm" as bf
import "std/bifrost/auto.asm" as bfa
import "std/bifrost/ui2d.hydro" as ui2d
import "std/gpu/cpu/abi.hydro" as cabi
import "std/arch/cpu.asm" as cpu
import "std/math/fixed.hydro" as math
import "../ui_color.hydro" as color
import "../ui_surface.hydro" as surf
import "../ui_effects.hydro" as effects
import "../types.hydro" as mtypes
import "std/font/glyf.hydro" as font
import "std/vex/vex.hydro" as vec
import "std/hash/crc32c.hydro" as crc32c
import "std/bifrost/ui2d_shaders.hydro" as uish
import "./renderer.hydro" as bfren
import "./session.hydro" as bfsess

export milotic_bifrost_footprint, function
export milotic_bifrost_init, function
export milotic_bifrost_close, function
export milotic_bifrost_backend, function
export milotic_bifrost_last_stats, function
export milotic_bifrost_render, function
alias milotic_bifrost_render_profile = bfsess.session_render_profile
export milotic_bifrost_render_profile, function
export milotic_bifrost_upload_texture, function
export milotic_bifrost_free_texture, function
export milotic_bifrost_load_fonts_glyf, function
export milotic_bifrost_load_icons, function

alias milotic_bifrost_footprint       = bfsess.session_footprint
alias milotic_bifrost_close           = bfsess.session_close
alias milotic_bifrost_backend         = bfsess.session_backend
alias milotic_bifrost_last_stats      = bfsess.session_last_stats
alias milotic_bifrost_upload_texture  = bfsess.session_upload_texture
alias milotic_bifrost_free_texture    = bfsess.session_free_texture
alias milotic_bifrost_load_fonts_glyf = bfsess.session_load_fonts
alias milotic_bifrost_load_icons      = bfsess.session_load_icons

region rodata, alloc, align=16
	emit_once codec.rodata
	emit_once deflate.rodata
	emit_once math.rodata
	emit_once crc32c.rodata
	emit_once color.rodata
	emit_once vec.rodata
	emit_once mtypes.rodata
end

region text, alloc, exec, align=16

if_arch aarch64
align 16
_bf_fill_cpu:
	do
		let r_s @ abi.arg0, t0 @ abi.t0
		t0:32 = cabi.CPU_ISA_NEON
		mem32[r_s + bfsess.SessionSpec.vs_cpu + bt.Program.isa_id] = t0:32
		mem32[r_s + bfsess.SessionSpec.fs_cpu + bt.Program.isa_id] = t0:32
		addr @t0, _bf_vs_cpu
		mem64[r_s + bfsess.SessionSpec.vs_cpu + bt.Program.code_ptr] = t0
		addr @t0, _bf_fs_cpu
		mem64[r_s + bfsess.SessionSpec.fs_cpu + bt.Program.code_ptr] = t0
		ret
	end
else
align 16
_bf_fill_cpu:
	do
		let r_s @ abi.s0, t0 @ abi.t0, r0 @ abi.ret0
		let a0 @ abi.arg0
		frame save abi.lr, abi.s0, outargs 32, align 16
			r_s := a0
			invoke cpu.has_avx2
			if r0 == 0 then
				t0:32 = cabi.CPU_ISA_SSE2
				mem32[r_s + bfsess.SessionSpec.vs_cpu + bt.Program.isa_id] = t0:32
				mem32[r_s + bfsess.SessionSpec.fs_cpu + bt.Program.isa_id] = t0:32
				addr @t0, _bf_vs_cpu_sse2
				mem64[r_s + bfsess.SessionSpec.vs_cpu + bt.Program.code_ptr] = t0
				addr @t0, _bf_fs_cpu_sse2
				mem64[r_s + bfsess.SessionSpec.fs_cpu + bt.Program.code_ptr] = t0
			else
				t0:32 = cabi.CPU_ISA_AVX2
				mem32[r_s + bfsess.SessionSpec.vs_cpu + bt.Program.isa_id] = t0:32
				mem32[r_s + bfsess.SessionSpec.fs_cpu + bt.Program.isa_id] = t0:32
				addr @t0, _bf_vs_cpu_avx2
				mem64[r_s + bfsess.SessionSpec.vs_cpu + bt.Program.code_ptr] = t0
				addr @t0, _bf_fs_cpu_avx2
				mem64[r_s + bfsess.SessionSpec.fs_cpu + bt.Program.code_ptr] = t0
			end
		end
		ret
	end
end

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

			a0 := r_sp
			invoke _bf_fill_cpu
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

if_arch aarch64
align 256
_bf_vs_cpu: emit uish.ui2d_vs as cpu
align 256
_bf_fs_cpu: emit uish.ui2d_fs as cpu
else
align 256
_bf_vs_cpu_sse2: emit uish.ui2d_vs as cpu
align 256
_bf_fs_cpu_sse2: emit uish.ui2d_fs as cpu
align 256
_bf_vs_cpu_avx2: emit uish.ui2d_vs as cpu_x64_avx2
align 256
_bf_fs_cpu_avx2: emit uish.ui2d_fs as cpu_x64_avx2
end
if_abi linux
align 256
_bf_vs_amd: emit uish.ui2d_vs as amd_rdna2
align 256
_bf_fs_amd: emit uish.ui2d_fs as amd_rdna2
end

	emit_once mem.text
	emit_once codec.text
	emit_once png.text
	if_arch x86_64
		emit_once cpu.text
	end
	emit_once deflate.text
	emit_once blit.text
	if_abi linux
		emit_once lnx.text
	end
	emit_once math.text
	emit_once color.text
	emit_once surf.text
	emit_once effects.text
	emit_once crc32c.text
	emit_once font.text
	emit_once vec.text
	emit_once mtypes.text
	emit_once bfa.core
	emit_once ui2d.text
	emit_once bfren.text
	emit_once bfsess.text
end
