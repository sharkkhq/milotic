// Desktop host bridges: paired Linux window waits and W^X JIT slab callbacks.

module_version 1, 0, 0

import "std/os/vm.asm" as osvm

if_abi linux
    import "std/os/linux.asm" as linux
    import "std/abi/window.asm" as wabi
    import "std/abi/wayland.asm" as wlabi
    import "std/os/window.asm" as win
    import "std/os/linux_window.asm" as lw
    import "std/os/wayland.asm" as wl
    import "std/os/x11.asm" as x11_os
end

// hydro: function pending_deadline(storage: u64, backend: u32): u64
contract pending_deadline
    inputs abi.arg0, abi.arg1
    outputs abi.ret0
    clobbers abi.volatile, flags
    stack_max 0
    stack_net 0
end

// hydro: function wait_pair(fds: *u64, count: u64, timeout_ms: i64): i64
contract wait_pair
    inputs abi.arg0, abi.arg1, abi.arg2
    outputs abi.ret0
    clobbers abi.volatile, abi.lr, flags
    stack_max 64
    stack_net 0
end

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

// Mirror window.wait_events' buffered-input checks before a two-fd wait.
// 0 = no deadline, 1 = already pending, otherwise absolute monotonic ns.
pending_deadline:
if_abi linux
    do
        let st @ abi.arg0, id @ abi.arg1, rv @ abi.ret0, t0 @ abi.t0, t1 @ abi.t1
        movi @t0, win.LinuxWinAdapter.inp + wlabi.LinuxInput.resized
        t0 += st
        t1:32 = mem32[t0]
        if t1:32 ~= 0 then
            rv = 1
            ret
        end
        movi @t0, win.LinuxWinAdapter.inp + wlabi.LinuxInput.quit_req
        t0 += st
        t1:32 = mem32[t0]
        if t1:32 ~= 0 then
            rv = 1
            ret
        end
        if id:32 == wabi.WIN_BACKEND_WAYLAND then
            t0:32 = mem32[st + win.LinuxWinAdapter.lw + lw.LinuxWindow.storage + wl.WlWindow.ev_head]
            t1:32 = mem32[st + win.LinuxWinAdapter.lw + lw.LinuxWindow.storage + wl.WlWindow.ev_tail]
            if t0:32 ~= t1:32 then
                rv = 1
                ret
            end
            rv = mem64[st + win.LinuxWinAdapter.lw + lw.LinuxWindow.storage + wl.WlWindow.repeat_deadline]
            ret
        elseif id:32 == wabi.WIN_BACKEND_X11 then
            t0:32 = mem32[st + win.LinuxWinAdapter.lw + lw.LinuxWindow.storage + x11_os.X11Window.ev_count]
            if t0:32 ~= 0 then
                rv = 1
                ret
            end
        end
        rv = 0
        ret
    end
else
    do
        let rv @ abi.ret0
        rv = 0
        ret
    end
end

wait_pair:
if_abi linux
    do
        frame save abi.lr, align 16
            invoke linux.poll
        end
        ret
    end
else
    do
        let r0 @ abi.ret0
        r0 = -1
        ret
    end
end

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
