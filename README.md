# milotic

**Milotic** is a standalone, OS-agnostic, zero-`malloc` client-side UI toolkit written in **Hydro** (compiling to portable dual-arch **Kyogre/Sapphire** assembly for `x86_64` and `aarch64`):

- **Strict UIML v1 parser** — declarative widgets, single-pass UTF-8, zero HTML5/DOM quirks (`docs/uiml-and-css.md`).
- **Scoped Flex/Grid CSS v1 engine** — allowlisted properties, unconditional `border-box`, 12-bit linear-light semantic `@color` tokens (Light & Dark themes + 8 Aqua 5-shade accent ramps).
- **Replaceable embedded style** — `milotic_load_default_css` loads the Pantheon-style [default stylesheet](styles/system.css) bundled in `libmilotic.a`.
- **Deterministic 2-phase (4 linear `O(N)` sweeps) height-for-width layout** — Q16.16 live Retina scaling, smooth physics scroller, Tippy.js-style anchored overlays.
- **12-bit linear-light renderer** — SDF rounded boxes, elevation shadows, `.glyf` font rendering, `.vpk` VEX icons, and built-in MIT procedural icon fallbacks when no icon pack is loaded.
- **Freestanding C ABI (`include/milotic.h` + `libmilotic.a` / `libmilotic.so`)** — zero libc calls, zero OS syscalls, zero global mutable state, 61 `STB_GLOBAL` `milotic_*` symbols, works from C, C++, Rust, Zig, or bare-metal OSes.
- **Configurable `HostPolicy`** — tune CSD window button layout (`PANTHEON`, `NONE`, `END`, `START`), `Cmd` vs `Ctrl` primary shortcuts, inner-border resize vs external compositor halo, rounded CSD corner alpha masking, and POSIX/Windows path separators.

## Portable appearance and native behavior

Milotic draws its own controls, so an application can keep the same appearance across desktop and bare-metal hosts. Use one UIML tree and choose the [stylesheet](docs/uiml-and-css.md#53-default-stylesheet-stylessystemcss) separately from [host policy](docs/porting.md#2-platform-presets-via-hostpolicy). For example, a macOS host can keep the embedded style while using Command shortcuts and an AppKit title bar.

The [design system and native fidelity roadmap](WISHLIST.md#design-system-and-native-fidelity) proposes moving the Ruby/Emerald design language into its own project while continuing to embed a versioned default here. The goal is to reproduce native styles faithfully without platform-specific markup or a dependency on native widgets. The extraction and additional styles are future work.

## Authoring a Milotic app

The three repository skills use the same Save button example. For a complete app, see [examples/desktop_app](examples/desktop_app/).

| Task | Skill | Implementation |
| :--- | :--- | :--- |
| Build a widget tree and name handlers | [UIML](.agents/skills/milotic-uiml/SKILL.md) | `types.hydro`, `uiml.hydro` |
| Style widgets and debug layout | [Scoped CSS](.agents/skills/milotic-css/SKILL.md) | `styles/system.css`, `css.hydro`, `layout.hydro` |
| Bind state and handle events from Sapphire, Hydro, C, Lua, Python or JavaScript | [Bindings](.agents/skills/milotic-bindings/SKILL.md) | `include/`, `script/`, `kahlua/`, `chai/`, `espresso/` |

## Repository Layout

Sapphire 2.1 compiles `.hydro` imports directly from the source tree using defaults in `sapphire.toml`. `make lib` builds the C ABI from `c_abi.hydro` (148 core exports, zero `DT_TEXTREL`, zero undefined symbols); `tools/pack.sh` pairs Sapphire's GUI profile (`host/app_spine.asm`) with `host/app_entry.hydro`. No generated assembly tree is required. `BUILD_DIR` selects the output and include staging directory. See [docs/sapphire-2.0-qualification.md](docs/sapphire-2.0-qualification.md) for the six-profile qualification report.

| Path | Role |
| :--- | :--- |
| `types.hydro`, `uiml.hydro`, `css.hydro`, `layout.hydro`, `render.hydro`, `milotic.hydro`, `simd_ops.asm` | Portable Hydro UI toolkit core + 6-ABI proven SIMD pixel/scan hot paths |
| `styles/system.css` | Embedded Pantheon-style light/dark default and utility classes |
| `signals.hydro` | Document signals, UIML property bindings, dependency ordering and coalesced watchers |
| `c_api.hydro`, `c_abi.asm`, `include/milotic.h` | Freestanding zero-`malloc` C ABI (`libmilotic.a` / `libmilotic.so`, scripting-free) |
| `bifrost/`, `include/milotic_bifrost.h` | Optional Bifrost Ergo GPU/SIMD renderer (`libmilotic_bifrost.a` / `.so`, AMD RDNA2/3 + runtime AVX2/SSE2/NEON CPU fallback, GPU textures, 9-slice, BCn/ASTC, R8 glyph atlas) |
| `media/`, `include/milotic_media.h` | Optional freestanding media, compression & asset-pack library (`libmilotic_media.a` / `.so`: PNG/JPEG/WebP/QOI/GIF/BMP/ICO/CUR/TGA/PNM/TEX1, BC1–BC7/ASTC4x4, Zstd/Gzip/Zlib/LZ4/Deflate, verified SPK & MEX1) |
| `kahlua/`, `include/milotic_kahlua.h` | Optional batteries-included Milotic + Kahlua Lua 5.5 package (`libmilotic_kahlua.a` / `.so`) with W^X JIT & zero-copy `KBC1` bytecode |
| `chai/`, `include/milotic_chai.h` | Optional batteries-included Milotic + Chai Python 3.12 package (`libmilotic_chai.a` / `.so`) with Tier-1.5 JIT |
| `espresso/`, `include/milotic_espresso.h` | Optional batteries-included Milotic + Espresso ES2025 JS package (`libmilotic_espresso.a` / `.so`) with Promise microtasks |
| `host/desktop.hydro`, `host/app_spine.asm`, `host/window_spine.asm`, `host/os_bridge.hydro`, `tools/pack.sh` | Cross-platform standalone native desktop runner & packager (Linux Wayland/X11, macOS AppKit/Mach-O, Windows Win32/DWM PE32+) with optional custom CSD or native OS SSD chrome |
| `docs/uiml-and-css.md` | Normative UIML v1 & Scoped CSS v1 specification |
| `docs/porting.md` | Platform porting guide (Linux/Wayland/X11/SDL, macOS, Windows, bare-metal) |
| `tests/c_api_test.c`, `tests/c_bifrost_test.c`, `tests/c_kahlua_test.c`, `tests/c_chai_test.c`, `tests/c_espresso_test.c` | Standalone C verification suites (static PIE + shared `.so`) |
| `examples/{render_ppm,kahlua_demo,chai_demo,espresso_demo}.c`, `examples/desktop_app/` | Zero-dependency C examples & packaged Ruby-style desktop app (UIML + CSS + stripped KBC1) |

## Standalone Quickstart (C / Rust / Any OS)

Dependencies: [`sapphire`](https://github.com/sharkkhq/sapphire) 2.1+ (Sapphire + in-process Hydro toolchain and its self-contained `std/` — including `std/vex/`, `std/bifrost/`, `std/font/glyf.hydro` and its default `std/font/fonts.glyf` pack, `std/image/`, `std/compress/`, `std/storage/`; zero external graphics repos required; optional [`sharkkhq/kahlua`](https://github.com/sharkkhq/kahlua) / `chai` / `espresso` / `vapor` for scripting and adversarial verification packages).

For transitive `link` from `simd_ops.hydro` on x86-64, Sapphire 2.1+ emits typed pixel dispatch and executable AVX2 regions automatically; `make check-all` runs contract verification (`check`, `check-leaves`, `check-bindings`, `check-backends`), ELF `DT_TEXTREL` checks (`check-abi`), bit-exact rebuild verification (`check-determinism`), and local SMT formal proofs + P2 span/distinct-type tests (`check-proofs`).

```sh
# 1. Core Milotic (scripting-free): libmilotic.a + libmilotic.so + C tests
make
make bench  # Core workloads; BENCH_SCALE=3 repeats more iterations, BENCH_ONLY=input filters by substring

# 2. Optional Bifrost Ergo GPU/SIMD renderer & Media/Compression/SPK/TEX1/MEX1 libraries
make bifrost-all test-bifrost
make media-all test-media

# 3. Optional scripting bindings: Kahlua (Lua 5.5), Chai (Python 3.12), Espresso (ES2025 JS)
make kahlua-all test-kahlua
make chai-all test-chai
make espresso-all test-espresso
make bench-all       # Core, scripting, Bifrost render/readback and media PNG round trips
make bench-runtimes  # BENCH_ITERS=100000 input -> callback -> signal -> label iterations per language; compares five rendered frames

# 4. Render zero-asset demo PPM images
make example example-kahlua example-chai example-espresso

# 5. Build & verify standalone cross-OS desktop app (Linux x64/ARM64, macOS ARM64/x64, Windows ARM64)
make test-desktop

# 6. Package any UIML + CSS + Kahlua Lua app into native standalone binaries (CSD or native OS chrome)
./tools/pack.sh --uiml examples/desktop_app/app.uiml --css examples/desktop_app/app.css \
    --lua examples/desktop_app/app.lua --title "Milotic Studio" \
    --chrome portable --target all --macos-bundle -o build/milotic_studio
```

Desktop headers default to 36pt (32pt with `class="compact"`) and grow for taller content. `auto` uses left-side close, minimize and maximize traffic lights on Linux and macOS, and right-side controls on Windows. `--chrome portable` pins traffic lights on every platform and embeds Sapphire's `std/font/fonts.glyf` unless `--fonts` overrides it. At runtime `--portable-chrome` changes only the controls; `--pantheon` restores split buttons. Match viewport, scale, theme and assets for comparable renders; the OS still controls the outer surface. Add `--icons assets/core_icons.vpk` for the optional GPL-3.0 VEX pack (see `assets/ICONS_COPYING`); otherwise the MIT procedural icons remain available. See Sapphire's `std/font/FONTS_LICENSE.txt` for font redistribution.

### Desktop and gallery scaling

Interactive window sizes are requested in logical points, including the detached inspector. Sapphire reports pixels on Linux and Windows, and points on macOS. Each window tracks its own backing scale, even when the display changes without a resize. On macOS only the backing scale determines framebuffer size.

Use Sapphire `25532df4` or later for logical window sizing. On Wayland, Sapphire follows the compositor's fractional or integer scale. If WSLg hides Windows scaling, Sapphire can match the active output to unscaled monitor geometry in `/mnt/wslg/weston.log`. Without a reliable match, use `MILOTIC_SCALE=1.5` for 150%; do not enlarge the stylesheet or also multiply the requested window size. X11 uses the screen-wide `Xft.dpi` at startup.

The gallery's `--scale-q16` (65536 = 1x) takes precedence over `MILOTIC_SCALE` (decimal 0.5-4), then the native display scale. Linux hosts receive an environment vector; only there do they read `MILOTIC_SCALE`, or fall back to `GDK_SCALE` then `QT_SCALE_FACTOR` at native 1x. These are alternatives, not multipliers. Gallery keyboard zoom (`Ctrl++`, `Ctrl+-`, `Ctrl+0`; Command on macOS) is separate; resetting it restores the selected base scale.

Headless captures use pixel dimensions and ignore display and environment scaling. The gallery still honors an explicit `--scale-q16`. Run `make test-host-scale` for the display-independent policy and coordinate tests.

### Inspect a running UI

```sh
make desktop-app
build/milotic_studio --inspect --app-css examples/desktop_app/app.css
build/milotic_studio --inspect-id lbl-count --headless-png build/count.png
```

`--app-css PATH` replaces the packaged app stylesheet, keeping the packaged base. Save your edits and press **F5** to reload without resetting the document, scripts or focus. There is no file polling. Bad edits print diagnostics to stderr and leave the last good styles active. An initial load failure exits with status 8. Without `--app-css`, F5 remains an app key. These CLI options require a launcher that forwards arguments (Linux and macOS; `host/window_spine.asm` currently passes none on Windows).

Press **F12** to toggle the inspector in a font-enabled desktop app. Hover to preview, click an Elements row to pin it, or use the top-left picker to select a widget without activating it. Toggle the picker off to return to hover. Click a disclosure triangle to fold a subtree or the breadcrumb strip to select the parent. Drag the dotted grip or empty toolbar to any window edge. The inspector spans the content edge below the full-width window header. The application reflows into the remaining space. Start directly on an edge with `--inspect-dock top|right|bottom|left`. Narrow docks stack the tree above the details pane. Scroll the two panes independently.

On Linux, click **Detach** or drop the grip in the center to open a separate inspector window. **Dock** restores the previous edge. Closing the inspector leaves the application running. On macOS and Windows, **Side** cycles edges instead: the underlying window pumps do not yet route input separately for two windows.

- **Styles** shows matching selectors in descending cascade order, with authored declarations and the first declaration's line in its stylesheet. Selectors use normalized widget names. Edit the external CSS and use F5 to see changes.
- **Computed** shows resolved colors, opacity, typography, sizing and the first signal binding.
- **Layout** shows logical position, size, display mode and box edges in top/right/bottom/left order. Hidden nodes remain inspectable without highlighting stale bounds.
- **Stats** shows node and string usage, pending events, GLYF counters and frame timings.

The inspector never prints input values. Inspection forces full painting on presented frames; counters are sampled before the panel and include earlier panel draws. Interactive inspection shows tick and full application paint in microseconds, excluding the panel and presentation. Headless captures omit timings. Disable inspection to benchmark incremental frames. Studio embeds the font pack; for a fontless package pass `--fonts ../sapphire/std/font/fonts.glyf`. A headless inspection without fonts or with an unknown ID exits with status 7.

Native hosts can use the read-only `milotic_inspect*` calls in `include/milotic.h` without an overlay. `milotic_set_font_fallback` attaches one borrowed secondary GLYF pack after loading the primary. The bundled faces use outlines; GLYF can use MTSDF for grayscale display text at 28 ppem and above when the selected face contains those data. Check actual raster counts with `milotic_inspect_fonts`.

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
- **Optional icons:** Hosts can load packs at runtime via `milotic_load_icons_vpk`. The repository also includes `assets/core_icons.vpk` (derived from `elementary/icons`, GPL-3.0; see [assets/ICONS_COPYING](assets/ICONS_COPYING)). Embedding it via `embedded_assets.asm` is opt-in.
