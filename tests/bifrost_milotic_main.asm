// tests/bifrost_milotic_main.asm — Standalone Bifrost Ergo + Milotic Verification Harness
// Supports:
//   - Default: Bifrost CPU SIMD (`cpu_x64_sse2` / `cpu_x64_avx2` / `cpu_a64_neon`)
//   - `-D USE_AMD_GPU=1`: Live AMD RDNA2 hardware GPU (`VALIDATE_PM4 | REQUIRE_GFX`)

import "std/elf64_exe.asm" as elf
import "std/mem.hydro" as smem
import "std/mem_simd.hydro" as simd_mem
import "std/scan.hydro" as sscan
import "std/arch/cpu.asm" as scpu
import "std/enc/codec.hydro" as codec
import "std/compress/deflate.hydro" as deflate
import "std/image/png.hydro" as png
import "std/bifrost/surface.hydro" as blit
import "std/bifrost/drivers/cpu_pixel.hydro" as px
import "std/bifrost/drivers/cpu_pixel_dispatch.hydro" as pxdisp
import "std/os/linux.asm" as lnx
import "std/os/proc.asm" as osproc
import "std/os/vm.asm" as osvm
import "std/fmt.hydro" as fmt
import "std/bifrost/types.asm" as bt
import "std/bifrost/bifrost.asm" as bf
import "std/bifrost/auto.asm" as bfa
import "std/bifrost/ui2d.hydro" as ui2d
import "std/gpu/cpu/abi.hydro" as cabi
import "std/math/fixed.hydro" as math
import "../ui_color.hydro" as color
import "../ui_motion.hydro" as motion
import "../ui_surface.hydro" as surf
import "../ui_effects.hydro" as effects
import "std/font/glyf.hydro" as font
import "std/hash/crc32c.hydro" as crc32c
import "std/vex/vex.hydro" as vec
import "../simd_ops.hydro" as simd_ops
import "std/unicode.hydro" as uprops
import "../types.hydro" as mtypes
import "../render_sink.hydro" as msink
import "../signals.hydro" as msignals
import "../uiml.hydro" as muiml
import "../css.hydro" as mcss
import "../layout.hydro" as mlay
import "../desktop_preview.hydro" as mprev
import "../render.hydro" as mren
import "../milotic.hydro" as milotic
import "../c_api.hydro" as capi
import "std/bifrost/ui2d_shaders.hydro" as uish
import "../bifrost/renderer.hydro" as bfren
import "./bifrost_milotic_rt.hydro" as rt

if_gpu cpu_x64_avx2
	AOT_ISA_ID = cabi.CPU_ISA_AVX2
elseif_gpu cpu_a64_neon
	AOT_ISA_ID = cabi.CPU_ISA_NEON
else
	AOT_ISA_ID = cabi.CPU_ISA_SSE2
end

org 0x400000
emit elf.wx(entry=_start, text_end=text_end, mem_end=bss_end)

align 4
_print_kv_hex:
	do
		let lp @ abi.s0, ll @ abi.s1, val @ abi.s2
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2, t0 @ abi.t0, r0 @ abi.ret0
		frame save abi.lr, abi.s0, abi.s1, abi.s2, locals(buf: u8[32]), align 16
			lp := a0
			ll := a1
			val := a2
			a0 = 1
			a1 := lp
			a2 := ll
			invoke lnx.write_all
			addr_stack @a0, frame.buf
			a1 = 32
			a2 := val
			invoke fmt.u64_hex
			a2 := r0
			addr_stack @a1, frame.buf
			t0 = 10
			mem8[a1 + a2] = t0:32
			a2 += 1
			a0 = 1
			invoke lnx.write_all
		end
		ret
	end

if_gpu amd_rdna2
align 4
_fill_shader_args:
	do
		let a0 @ abi.arg0, t0 @ abi.t0
		t0:32 = bt.BackendKind.AUTO
		mem32[a0 + rt.BifrostTestArgs.kind] = t0:32
		t0:32 = bt.Power.LOW
		mem32[a0 + rt.BifrostTestArgs.power] = t0:32
		t0:32 = bt.DeviceFlags.VALIDATE_PM4 | bt.DeviceFlags.REQUIRE_GFX
		mem32[a0 + rt.BifrostTestArgs.flags] = t0:32

		addr @t0, sh_vs
		mem64[a0 + rt.BifrostTestArgs.vs + bt.Program.code_ptr] = t0
		movi @t0, sh_vs.SIZE
		mem64[a0 + rt.BifrostTestArgs.vs + bt.Program.code_bytes] = t0
		movi @t0, sh_vs.FULLREGS
		mem32[a0 + rt.BifrostTestArgs.vs + bt.Program.full_regs] = t0:32
		movi @t0, sh_vs.CONSTVEC4S
		mem32[a0 + rt.BifrostTestArgs.vs + bt.Program.const_vec4s] = t0:32

		addr @t0, sh_fs
		mem64[a0 + rt.BifrostTestArgs.fs + bt.Program.code_ptr] = t0
		movi @t0, sh_fs.SIZE
		mem64[a0 + rt.BifrostTestArgs.fs + bt.Program.code_bytes] = t0
		movi @t0, sh_fs.FULLREGS
		mem32[a0 + rt.BifrostTestArgs.fs + bt.Program.full_regs] = t0:32
		movi @t0, sh_fs.CONSTVEC4S
		mem32[a0 + rt.BifrostTestArgs.fs + bt.Program.const_vec4s] = t0:32
		ret
	end
else
align 4
_fill_shader_args:
	do
		let a0 @ abi.arg0, t0 @ abi.t0
		t0:32 = bt.BackendKind.CPU
		mem32[a0 + rt.BifrostTestArgs.kind] = t0:32
		t0:32 = bt.ProgramKind.NATIVE
		mem32[a0 + rt.BifrostTestArgs.vs + bt.Program.kind] = t0:32
		mem32[a0 + rt.BifrostTestArgs.fs + bt.Program.kind] = t0:32
		t0:32 = AOT_ISA_ID
		mem32[a0 + rt.BifrostTestArgs.vs + bt.Program.isa_id] = t0:32
		mem32[a0 + rt.BifrostTestArgs.fs + bt.Program.isa_id] = t0:32
		addr @t0, sh_vs
		mem64[a0 + rt.BifrostTestArgs.vs + bt.Program.code_ptr] = t0
		addr @t0, sh_fs
		mem64[a0 + rt.BifrostTestArgs.fs + bt.Program.code_ptr] = t0
		ret
	end
end

align 4
_start:
	do
		let a0 @ abi.arg0, a1 @ abi.arg1, a2 @ abi.arg2
		let t0 @ abi.t0, r0 @ abi.ret0, err @ abi.s0, ui_mem @ abi.s1, ui_sz @ abi.s2
		frame save abi.lr, abi.s0, abi.s1, abi.s2, locals(args: rt.BifrostTestArgs), align 16
			addr_stack @a0, frame.args
			a1 = 0
			movi @a2, rt.BifrostTestArgs.SIZE
			invoke smem.set

			// Allocate Milotic UI arena via osvm
			a0 = 0
			invoke capi.milotic_footprint
			ui_sz := r0
			ui_sz += 4095
			movi @t0, ~4095
			ui_sz &= t0
			a0 := ui_sz
			invoke osvm.alloc_rw
			if r0 == 0 then
				err = 99
				goto .fail
			end
			ui_mem := r0
			mem64[stack + frame.args + rt.BifrostTestArgs.ui_arena] = ui_mem
			mem64[stack + frame.args + rt.BifrostTestArgs.ui_bytes] = ui_sz

			addr @t0, sys_css_s
			mem64[stack + frame.args + rt.BifrostTestArgs.css_ptr] = t0
			movi @t0, sys_css_e - sys_css_s
			mem64[stack + frame.args + rt.BifrostTestArgs.css_len] = t0

			addr @t0, g_dev_arena
			mem64[stack + frame.args + rt.BifrostTestArgs.dev_arena] = t0
			addr @t0, g_quads_buf
			mem64[stack + frame.args + rt.BifrostTestArgs.quads_buf] = t0
			addr @t0, g_batches_buf
			mem64[stack + frame.args + rt.BifrostTestArgs.batches_buf] = t0
			addr @t0, g_sc_stack_buf
			mem64[stack + frame.args + rt.BifrostTestArgs.sc_stack_buf] = t0

			addr_stack @a0, frame.args
			invoke _fill_shader_args

			addr_stack @a0, frame.args
			invoke rt.run_milotic_bifrost_test
			err := r0

			a0 := ui_mem
			a1 := ui_sz
			invoke osvm.free

			if err:32 ~= 0 then
				goto .fail
			end

			addr @a0, msg_ok
			a1 = 13
			a2 = mem64[stack + frame.args + rt.BifrostTestArgs.out_hash]
			invoke _print_kv_hex
			a0 = 0
			invoke osproc.exit

			.fail:
			addr @a0, msg_fail
			a1 = 5
			a2 := err
			invoke _print_kv_hex
			a0 := err
			invoke osproc.exit
		end
	end

if_gpu amd_rdna2
align 256
sh_vs: emit uish.ui2d_vs as amd_rdna2
align 256
sh_fs: emit uish.ui2d_fs as amd_rdna2
elseif_gpu cpu_x64_avx2
align 256
sh_vs: emit uish.ui2d_vs as cpu_x64_avx2
align 256
sh_fs: emit uish.ui2d_fs as cpu_x64_avx2
else
align 256
sh_vs: emit uish.ui2d_vs as cpu
align 256
sh_fs: emit uish.ui2d_fs as cpu
end

emit smem.text
emit simd_mem.text
emit sscan.text
emit sscan.text_simd
emit scpu.text
emit px.text
if_arch x86_64
	emit px.text_avx2
end
emit pxdisp.text
emit simd_ops.text
align 16
emit px.rodata
emit deflate.text
emit codec.text
emit png.text
emit blit.text
emit lnx.text
emit osproc.text
emit fmt.text
emit bfa.core
emit ui2d.text
emit math.text
align 16
emit math.rodata
emit_once crc32c.rodata
align 16
emit color.text
align 16
emit color.rodata
align 16
emit motion.text
emit surf.text
emit effects.text
emit_once crc32c.text
emit font.text
emit vec.text
align 16
emit vec.rodata
align 16
emit uprops.text_props
emit mtypes.text
align 16
emit uprops.rodata_props
emit mtypes.rodata
align 16
emit msink.text
align 16
emit msink.rodata
align 16
emit msignals.text
emit muiml.text
align 16
emit msignals.rodata
emit muiml.rodata
align 16
emit mcss.text
align 16
emit mcss.rodata
align 16
emit mlay.text
align 16
emit mlay.rodata
align 16
emit mprev.text
align 16
emit mprev.rodata
align 16
emit mren.text
align 16
emit mren.rodata
align 16
emit milotic.text
align 16
emit milotic.rodata
align 16
emit capi.text
emit capi.rodata
emit bfren.text
emit rt.text
align 16
emit rt.rodata
align 16
emit deflate.rodata
emit codec.rodata
emit sscan.rodata

align 16
sys_css_s:
	incbin "../styles/system.css"
sys_css_e:
	byte 0
msg_ok:   byte "BIFROST_HASH="
msg_fail: byte "FAIL="

text_end:
align 4096
g_dev_arena:
g_quads_buf    = g_dev_arena + 65536
g_batches_buf  = g_quads_buf + 32768
g_sc_stack_buf = g_batches_buf + 4096
bss_end        = g_sc_stack_buf + 4096
