# milotic

**Milotic** is a standalone, OS-agnostic, zero-`malloc` client-side UI toolkit written in **Hydro** (compiling to portable dual-arch **Kyogre/Sapphire** assembly for `x86_64` and `aarch64`):

- **Strict UIML v1 parser** — 24 frozen declarative widgets, single-pass UTF-8, zero HTML5/DOM quirks (`docs/uiml-and-css.md`).
- **Scoped Flex/Grid CSS v1 engine** — 26 allowlisted properties, unconditional `border-box`, 12-bit linear-light semantic `@color` tokens (Light & Dark themes + 8 Aqua 5-shade accent ramps).
- **Canonical Pantheon default stylesheet** — `styles/system.css` included directly in the repo (and embedded into `libmilotic.a` via `milotic_load_default_css`).
- **Deterministic 2-phase (4 linear `O(N)` sweeps) height-for-width layout** — Q16.16 live Retina scaling, smooth physics scroller, Tippy.js-style anchored overlays.
- **12-bit linear-light renderer** — SDF rounded boxes, elevation shadows, `.glyf` font rendering, `.vpk` VEX icons, and built-in MIT procedural icon fallbacks when no icon pack is loaded.
- **Freestanding C ABI (`include/milotic.h` + `libmilotic.a` / `libmilotic.so`)** — zero libc calls, zero OS syscalls, zero global mutable state, 61 `STB_GLOBAL` `milotic_*` symbols, works from C, C++, Rust, Zig, or bare-metal OSes.
- **Configurable `HostPolicy`** — tune CSD window button layout (`PANTHEON`, `NONE`, `END`, `START`), `Cmd` vs `Ctrl` primary shortcuts, inner-border resize vs external compositor halo, rounded CSD corner alpha masking, and POSIX/Windows path separators.

## Repository Layout

| Path | Role |
| :--- | :--- |
| `types.hydro`, `uiml.hydro`, `css.hydro`, `layout.hydro`, `render.hydro`, `milotic.hydro` | Portable Hydro UI toolkit core (+ precompiled `.asm` outputs) |
| `styles/system.css` | Canonical 1:1 Pantheon Light/Dark default stylesheet |
| `c_api.hydro`, `c_abi.asm`, `include/milotic.h` | Freestanding zero-`malloc` C ABI (`libmilotic.a` / `libmilotic.so`, Kahlua-free) |
| `kahlua/bridge.hydro`, `kahlua/sdk_ui.lua`, `kahlua/c_kahlua_*.{hydro,asm}`, `include/milotic_kahlua.h` | Optional batteries-included Milotic + Kahlua Lua 5.5 package (`libmilotic_kahlua.a` / `.so`) with zero-copy stripped `KBC1` bytecode support |
| `host/desktop.hydro`, `host/app_spine.asm`, `host/os_bridge.asm`, `tools/pack.sh` | Cross-platform standalone native desktop runner & packager (Linux Wayland/X11, macOS AppKit/Mach-O, Windows Win32/DWM PE32+) with optional custom CSD or native OS SSD chrome |
| `docs/uiml-and-css.md` | Normative UIML v1 & Scoped CSS v1 specification |
| `docs/porting.md` | Platform porting guide (Linux/Wayland/X11/SDL, macOS, Windows, bare-metal) |
| `tests/c_api_test.c`, `tests/c_kahlua_test.c` | Standalone C verification suites (static PIE + shared `.so`) |
| `examples/render_ppm.c`, `examples/kahlua_demo.c`, `examples/desktop_app/` | Zero-dependency C examples & packaged Ruby-style desktop app (UIML + CSS + stripped KBC1) |

## Standalone Quickstart (C / Rust / Any OS)

Dependencies: [`sapphire`](https://github.com/sharkkhq/sapphire) (Sapphire + Hydro toolchain), [`sharkkhq/gfx`](https://github.com/sharkkhq/gfx), and [`sharkkhq/vex`](https://github.com/sharkkhq/vex) (plus optional [`sharkkhq/kahlua`](https://github.com/sharkkhq/kahlua) for `make kahlua` — all 100% syscall-free).

```sh
# 1. Core Milotic (Kahlua-free): libmilotic.a + libmilotic.so + C tests
make GFX_DIR=../gfx VEX_DIR=../vex

# 2. Optional Milotic + Kahlua Lua 5.5 package: libmilotic_kahlua.a + .so + tests
make kahlua-all test-kahlua GFX_DIR=../gfx VEX_DIR=../vex KAHLUA_DIR=../kahlua

# 3. Render zero-asset demo PPM images
make example example-kahlua GFX_DIR=../gfx VEX_DIR=../vex KAHLUA_DIR=../kahlua

# 4. Build & verify standalone cross-OS desktop app (Linux x64/ARM64, macOS ARM64/x64, Windows ARM64)
make test-desktop

# 5. Package any UIML + CSS + Kahlua Lua app into native standalone binaries (CSD or native OS chrome)
./tools/pack.sh --uiml examples/desktop_app/app.uiml --css examples/desktop_app/app.css \
    --lua examples/desktop_app/app.lua --title "Milotic Studio" \
    --chrome auto --target all --macos-bundle -o build/milotic_studio
```

Minimal C host loop:

```c
#include <stdlib.h>
#include "milotic.h"

size_t bytes = milotic_footprint(NULL);
void *arena = malloc(bytes);
milotic_ctx_t *ctx = milotic_init(arena, bytes, NULL);

milotic_load_default_css(ctx, NULL);
milotic_load_uiml(ctx, "<window title=\"Hi\"><header-bar/><label>Hello</label></window>", 0, NULL);

/* Optional: configure for non-Ruby platforms (see docs/porting.md) */
milotic_host_policy_t pol = { .chrome_layout = MILOTIC_CHROME_END, .resize_border_pt = 6, .window_radius_pt = 10 };
milotic_set_host_policy(ctx, &pol);

/* Frame tick (0%-idle friendly) & paint into ARGB8888 or RGBA8888 framebuffer */
if (milotic_tick(ctx, width_pt, height_pt, now_ns) & MILOTIC_FRAME_REDRAW) {
    milotic_paint(ctx, argb_pixels, width_px, height_px, stride_px);
}
```

## Mounting in Ruby OS

Mounted as a git submodule at `user/lib/milotic` inside [`sharkkhq/ruby`](https://github.com/sharkkhq/ruby). Zero-initialized `HostPolicy` preserves 100% Ruby / Emerald / Porygon defaults with zero overhead.

## Licensing

- **Milotic core, `styles/system.css`, C ABI, and procedural icon fallbacks:** **MIT** (`LICENSE`).
- **Optional icon packs** (such as `sharkkhq/icons`, derived from `elementary/icons`, GPL-3.0) are loaded dynamically at runtime via `milotic_load_icons_vpk` and are never bundled into Milotic.
