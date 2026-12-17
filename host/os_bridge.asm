// host/os_bridge.asm — Zero-Byte Hydro FFI Bridge for std/os/fs.asm DirWalker
// Bridges the nominal struct identity between std/os/fs.asm's DirWalker/DirWalkEntry
// and its platform impl modules (linux_fs / darwin_fs / win32_fs) with zero runtime overhead.

import "std/os/fs.asm" as osfs

// hydro: function dir_walk_init(w: *osfs.DirWalker, root_path: *const u8, scratch: *u8, scratch_cap: usize, max_depth: usize): i64
alias dir_walk_init  = osfs.dir_walk_init

// hydro: function dir_walk_next(w: *osfs.DirWalker, out: *osfs.DirWalkEntry): i64
alias dir_walk_next  = osfs.dir_walk_next

// hydro: function dir_walk_close(w: *osfs.DirWalker)
alias dir_walk_close = osfs.dir_walk_close
