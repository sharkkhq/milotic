# Milotic on Sapphire 2.0

**Goal:** build the freestanding toolkit, optional packages and desktop app from
Hydro roots without Milotic-owned production assembly. Keep the C SDK and the
ability to embed Milotic in mixed-language hosts. Moving assembly into raw
Hydro blocks or regenerating `.asm` companions does not meet this goal.

At `4865d75`, Milotic imports canonical Hydro sources directly. The 19 Sapphire
issues below are closed. [sharkkhq/sapphire#383](https://github.com/sharkkhq/sapphire/issues/383)
remains open for downstream migration evidence and a six-profile report.
The boxes below track **Milotic work**, not compiler availability. Check them
only against a named revision and reproducible results. Earlier audit findings
are regression cases to rerun, not claims about the current compiler.

## P0 · Establish a trustworthy baseline

- [ ] Record the Milotic revision, Sapphire binary digest and source revision,
  matching `std/`, runtime revisions, host, compiler/linker versions, optimization,
  pruning and verification settings. Build `4865d75` and each candidate with the
  same toolchain in separate `BUILD_DIR`s. Record failures rather than silently
  substituting an older toolchain or dropping a package.
- [ ] Snapshot public symbols, aliases, signatures and structure layouts against
  `include/`. The earlier ELF audit counted 148 core, 33 media and 11 Bifrost
  exports. Compare names, not just counts. Check `Rect.SIZE == 16`,
  `CssRule.SIZE == 104`, `StyleDecl.SIZE == 36` and shared field offsets on both
  architectures. Preserve existing module names and placement contracts for
  source consumers, or provide a tested migration path before removing a facade.
- [ ] Capture object section sizes, stripped library/app sizes, arena and stack
  usage, benchmark distributions and reference frames. Fix inputs, fonts,
  themes, scale, viewport and CPU features. Repeat measurements on the same
  machine; investigate changes larger than run-to-run noise before switching
  implementations. Keep correctness fixes separate from optimization comparisons.
- [ ] Preserve caller-owned storage, zero hidden allocation, no mutable global
  state and no libc or OS calls in the core. Keep scripting, GPU, media and
  desktop dependencies optional. Importing an unused leaf must emit zero bytes.

### Recheck compiler fixes against real objects

Upstream: [sharkkhq/sapphire#364](https://github.com/sharkkhq/sapphire/issues/364)
(generated register reads), [sharkkhq/sapphire#365](https://github.com/sharkkhq/sapphire/issues/365)
(PIC), [sharkkhq/sapphire#366](https://github.com/sharkkhq/sapphire/issues/366)
(AMD commands), [sharkkhq/sapphire#367](https://github.com/sharkkhq/sapphire/issues/367)
(ARM atomics), [sharkkhq/sapphire#368](https://github.com/sharkkhq/sapphire/issues/368)
(IR3 analysis).

- [ ] Make object checks match `Makefile` production builds (`--emit obj --prune`,
  same include roots, target and optimization). Keep exhaustive standalone leaf
  checks separate. Record proven, violated and unproven counts per profile.
  Use the upstream IR3 budget for Bifrost where needed; do not suppress failures.
- [ ] Recheck `signals.hydro:set_pair`, control, button, folder, image and overlay
  painting in `render.hydro`, and quad/toast paths in `c_api.hydro`. Inspect
  generated code for any remaining post-call reads before rewriting Hydro.
  Recheck `cmd_begin`, atomic add/CAS and the IR3 path in the linked renderer.
- [ ] Require `cc -shared -Wl,-z,text` for every distributed ELF shared library.
  Inspect relocations and dynamic tags for absolute references in executable
  sections and `DT_TEXTREL`. Check Mach-O and COFF relocations with their own
  tools. Require no undefined symbols in standalone core, media or Bifrost
  objects; compare separate bridge imports to their declared interfaces.

## P0 · Restore optional runtimes without compatibility copies

- [ ] Confirm the selected Kahlua `lib.asm` and `rt.asm` consume canonical
  `mem_simd`, `scan`, `math/f64_bits`, `parse`, `alloc/seg` and `hash/siphash`
  modules. Resolve stale runtime imports upstream, not with local stubs.
- [ ] Give Chai and Espresso independent repository include roots in `Makefile`.
  Preserve each runtime's source hierarchy and prevent one `src/` from resolving
  into another. Update `bridge.hydro` and `c_*_api.hydro` in each package to use
  supported interfaces instead of retired `core.asm`, `obj.asm` or `str.asm`.
- [ ] Exercise static and shared packages independently and in parallel builds.
  Cover event dispatch, signal-to-label updates, callback lifetime across GC,
  exceptions, teardown, Kahlua bytecode and Espresso microtasks. Compare the
  rendered frames in `make bench-runtimes`, not just callback throughput.
- [ ] After Kahlua works, run the desktop and Vapor integrations. Qualify Ruby OS
  separately; a Linux C host does not demonstrate freestanding host compatibility.

## P0 · Replace the riskiest handwritten code first

Upstream: [sharkkhq/sapphire#381](https://github.com/sharkkhq/sapphire/issues/381)
(UI leaves) and [sharkkhq/sapphire#375](https://github.com/sharkkhq/sapphire/issues/375)
(typed pixel dispatch).

Port one leaf at a time. Compare the old and new entry points on identical
inputs before switching callers. Where the old implementation violates its ABI,
use an independent integer reference rather than preserving a bad result.

- [ ] `ui_effects.asm` first: eliminate ambient spread and interpolation values
  held in volatile arguments across calls to `scale_q16_min1` and related math.
  Check every elevation tier, focus endpoints and intermediate values,
  fractional scales, minimum radii, alpha extremes and exact rounding.
- [ ] `ui_motion.asm`: verify `tween_step` and `appear_step` across progress,
  easing and interpolation calls. Test zero duration, start/end timestamps,
  interrupted motion, scroll limits and saturation. Measure actual clobbers
  instead of declaring all volatile registers disposable.
- [ ] `simd_ops.asm`: use Sapphire's typed dispatch to the existing pixel
  kernels. Preserve a baseline-safe path before AVX2 detection and native ARM64
  selection. Exercise zero and odd widths, vector tails, padded rows and guard
  bytes. Remeasure stack and scratch registers for row/rect swizzles and fills;
  keep `tests/simd_link.sh` covering transitive placement.
- [ ] `ui_color.asm` and `ui_surface.asm`: preserve linear-light channel math,
  palette selection, clipping and blending. Compare pixels on empty, partially
  clipped and edge-aligned surfaces, both themes and fractional DPI. Check
  standalone imports, region ownership and machine costs after each conversion.

## P1 · Build independently linkable Hydro libraries

Upstream: [sharkkhq/sapphire#369](https://github.com/sharkkhq/sapphire/issues/369)
(C ABI), [sharkkhq/sapphire#370](https://github.com/sharkkhq/sapphire/issues/370)
(external calls), [sharkkhq/sapphire#371](https://github.com/sharkkhq/sapphire/issues/371)
(interface imports), [sharkkhq/sapphire#372](https://github.com/sharkkhq/sapphire/issues/372)
(export aliases), [sharkkhq/sapphire#373](https://github.com/sharkkhq/sapphire/issues/373)
(reachable regions).

- [ ] Replace `c_abi.asm` first. Export `milotic_paint_quads` directly from
  Hydro and drive all seven arguments from C. Check zero, exact and overflowing
  capacity, distinct count/overflow outputs and untouched guard words. Test
  callbacks in both directions, including stack-passed arguments on Windows.
- [ ] Use explicit C exports and zero-instruction aliases. Verify alias addresses,
  platform spelling and visibility. Root link plans at public exports and required
  data; emit shared regions once, retain feature constraints and prune unused code.
- [ ] Apply the proven root pattern to `media/c_media_abi.asm`,
  `bifrost/c_bifrost_abi.asm`, `kahlua/c_kahlua_abi.asm`, `chai/c_chai_abi.asm`
  and `espresso/c_espresso_abi.asm`. Keep existing all-in-one distribution options
  while allowing a host to link one core with independent scripting objects.
- [ ] Replace `script/milotic_ext.asm` thunks with declaration-only imports and
  direct external calls. Inspect relocations, link each bridge to the core and
  run callback tests before deletion. Reject duplicate core definitions and
  accidental implementation imports. Test both archive and shared-library users.

## P1 · Embed assets and qualify the renderer

Upstream: [sharkkhq/sapphire#374](https://github.com/sharkkhq/sapphire/issues/374)
(embedded spans) and [sharkkhq/sapphire#376](https://github.com/sharkkhq/sapphire/issues/376)
(shader bundles).

- [ ] Replace `embedded_assets.asm` and root-level binary inclusions with aligned,
  immutable spans. Verify exact bytes and lengths, including embedded zeros,
  with no terminator, copy or allocation. Editing only an asset must invalidate
  its cached output. Preserve `styles/system.css`, font overrides, optional VEX
  icons, procedural fallbacks and redistribution notices. Inspect a minimal
  build to confirm unselected packs are absent.
- [ ] Trace all consumers of `bifrost/ui_shaders.asm`. Delete it if unused;
  otherwise use typed upstream bundles. Check descriptor layout, ISA selection,
  missing-device fallback, glyph and icon atlases, and viewport compositing.
- [ ] Require identical SSE2, AVX2 and NEON frame bytes. The historical CPU hash
  was `aeb3ab3716af18c7`; RDNA2 returned `8ba8e40d37841805`. Reproduce with the
  same fixtures, locate differences and document acceptable per-channel error
  from the rendering math before accepting GPU output. A successful submission
  or a different hash alone says nothing about visual correctness.

## P1 · Package a freestanding desktop application

Upstream: [sharkkhq/sapphire#377](https://github.com/sharkkhq/sapphire/issues/377)
(GUI profiles), [sharkkhq/sapphire#378](https://github.com/sharkkhq/sapphire/issues/378)
(image placement), [sharkkhq/sapphire#379](https://github.com/sharkkhq/sapphire/issues/379)
(window waits), [sharkkhq/sapphire#380](https://github.com/sharkkhq/sapphire/issues/380)
(JIT memory callbacks).

- [ ] Move `host/os_bridge.asm` to Hydro using backend-aware waits. Test idle
  sleep, pending events, expired deadlines, animation wakeups and shutdown on
  Wayland, X11, AppKit and Win32. Verify JIT slab allocation, write-to-execute
  transitions, failure cleanup and release without simultaneous write/execute.
- [ ] Replace `host/app_spine.asm` and `examples/desktop_app/main.asm` with a
  GUI profile and Hydro entry. Use typed image placement only for requirements
  the default profile cannot express. Inspect entry, imports, section permissions,
  alignment, BSS versus file size, embedded resources and Mach-O signing.
- [ ] Update `tools/pack.sh` and `Makefile` together. Package the example and an
  external app with custom assets. Exercise portable/native chrome, startup,
  argument forwarding, headless rendering, inspector, CSS reload and exit codes.
  Verify bad CSS preserves the last good UI and a failed launch reports why.

## P1 · Make qualification reproducible

- [ ] Keep Make for archives, C hosts, bytecode, packaging and tests. Share
  object recipes but keep per-package dependencies and supported targets explicit.
  Put compiler defaults in `sapphire.toml`. Resolve checkout and `bin/sapphire`
  bundle layouts, PATH and overrides consistently; validate `std/` and required
  font packs before starting dependent builds.
- [ ] Isolate or ignore `.sapphire/`. Invalidate stale Make outputs on compiler,
  transitive source, asset and flag changes. Compare cold, warm and uncached
  artifacts across worker counts. Coordinate Make and Sapphire parallelism.
- [ ] Keep `make check` fast. Add separate `check-leaves`, `check-bindings`,
  `check-backends`, `check-abi`, `check-determinism` and `check-proofs` targets,
  then compose them in `check-all`. These are proposed targets, not commands
  available at the baseline. Do not lose existing checks when splitting them.
- [ ] Convert `tests/bifrost_milotic_main.asm` and `tests/bench_handlers.asm`
  where they model production roots. Keep intentional assembly comparison
  fixtures isolated from the shipping dependency graph.
- [ ] Update `README.md`, `docs/porting.md`, examples and module comments with
  the qualified toolchain, real exports, canonical imports and supported hosts.
  [sharkkhq/sapphire#382](https://github.com/sharkkhq/sapphire/issues/382) removed
  the old Defogger Studio pin requirement. Do not restore a circular dependency.

### Existing commands to collect evidence

Run groups independently so a missing runtime does not hide core results.
Use fresh output directories per configuration. `test-vapor` requires a built
Vapor checkout; `test-bifrost` needs an appropriate host for each backend.

```sh
make lib-all test
make check
make media-all test-media
make bifrost-all test-bifrost
make kahlua-all test-kahlua
make chai-all test-chai
make espresso-all test-espresso
make test-desktop
make test-vapor
make bench-all
```

Include the height index and million-row virtualization results from `make test`.
Inspect actual backend output: the current Bifrost recipe conditionally runs
NEON under QEMU and AMD on a render device. Its final banner is not proof that
either ran. Record missing hardware, toolchains and dependencies as skips.

### Six-profile report for the upstream tracker

This is the **starting Makefile coverage**, not a pass matrix. The library
columns describe object generation, not native shared-library availability.
Expand portable roots to all six profiles and document platform-specific gaps.

| Profile | Format | Core, media, Kahlua | Chai, Espresso, Bifrost | Desktop |
| --- | --- | --- | --- | --- |
| `sysv_x64` | ELF | yes | yes | yes |
| `aapcs64` | ELF | yes | yes | yes |
| `darwin_x64` | Mach-O | yes | no | yes |
| `darwin_a64` | Mach-O | no | no | yes |
| `win64_x64` | COFF / PE | no | no | no |
| `win64_a64` | COFF / PE | yes | no | yes |

- [ ] Publish one row per profile and artifact with revision, command, contract
  counts, object inspection, link result, runtime result, runner, size and timing
  deltas. Distinguish native, emulated, cross-built only, failed and skipped.
  Give a reason and next action for every gap. Never infer execution from a link.
- [ ] Rebuild from a clean checkout with no generated companions, production
  assembly roots or raw composition blocks. Attach the report and migration
  revision to the tracker. Request closure only when its exit criteria are met.

## P2 · Modernize internals after parity

- [ ] Introduce borrowed spans at internal boundaries for UIML/CSS input, UTF-8
  measurement, signal rows, media scratch, quad buffers and script strings.
  Preserve C pointer/length signatures. Test empty and truncated inputs, lifetime
  across callbacks and arena rollback; do not retain borrowed VM memory.
- [ ] Pilot distinct types for node versus signal IDs, texture handles, logical
  versus physical coordinates, Q8 scroll, Q16 scale and packed color order.
  Start at conversion boundaries and verify unchanged layouts and code costs.
- [ ] Use `sapphire inspect cost` before setting stack, spill or call contracts
  on animation math, pixel helpers, parser scans, signal lookup and quad emission.
  Prove channel bounds, tween endpoints, clip intersections, cursor advancement,
  signal indices and arena rollback locally. Retain differential tests for SIMD,
  hardware rendering, VM callbacks and OS boundaries.
