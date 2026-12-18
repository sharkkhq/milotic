// host/os_bridge.asm — Zero-Byte Hydro FFI Bridge for std/os/fs.asm DirWalker & W^X JIT Slab
// Bridges the nominal struct identity between std/os/fs.asm's DirWalker/DirWalkEntry
// and its platform impl modules (linux_fs / darwin_fs / win32_fs), plus cross-OS W^X
// JIT slab callbacks wrapping std/os/vm.asm for Kahlua/Chai/Espresso runtimes.

module_version 1, 0, 0

import "std/os/fs.asm" as osfs
import "std/os/vm.asm" as osvm

// hydro: function dir_walk_init(w: *osfs.DirWalker, root_path: *const u8, scratch: *u8, scratch_cap: usize, max_depth: usize): i64
alias dir_walk_init  = osfs.dir_walk_init

// hydro: function dir_walk_next(w: *osfs.DirWalker, out: *osfs.DirWalkEntry): i64
alias dir_walk_next  = osfs.dir_walk_next

// hydro: function dir_walk_close(w: *osfs.DirWalker)
alias dir_walk_close = osfs.dir_walk_close

// hydro: function jit_write_begin_addr(): u64
contract jit_write_begin_addr
	inputs    none
	outputs   abi.ret0
	clobbers  abi.ret0
	stack_max 0
	stack_net 0
end

// hydro: function jit_seal_addr(): u64
contract jit_seal_addr
	inputs    none
	outputs   abi.ret0
	clobbers  abi.ret0
	stack_max 0
	stack_net 0
end

contract _jit_write_begin_cb
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.lr, flags
	stack_max 160
	stack_net 0
end

contract _jit_seal_cb
	inputs    abi.arg0, abi.arg1
	outputs   abi.ret0
	clobbers  abi.volatile, abi.lr, flags
	stack_max 160
	stack_net 0
end

region text, align=16

jit_write_begin_addr:
if_abi darwin
	do
		let r0 @ abi.ret0
		r0 = 0
		ret
	end
else
	do
		let r0 @ abi.ret0
		addr @r0, _jit_write_begin_cb
		ret
	end
end

jit_seal_addr:
if_abi darwin
	do
		let r0 @ abi.ret0
		r0 = 0
		ret
	end
else
	do
		let r0 @ abi.ret0
		addr @r0, _jit_seal_cb
		ret
	end
end

align 16
_jit_write_begin_cb:
	do
		let a2 @ abi.arg2
		frame save abi.lr, align 16
			a2 = 0
			invoke osvm.jit_write_begin
		end
		ret
	end

align 16
_jit_seal_cb:
	do
		let a0 @ abi.arg0, a2 @ abi.arg2, r0 @ abi.ret0, s_ptr @ abi.s0
		frame save abi.lr, abi.s0, align 16
			s_ptr := a0
			a2 = 0
			invoke osvm.jit_seal
			if r0 == 0 then
				r0 := s_ptr
			else
				r0 = 0
			end
		end
		ret
	end

end
