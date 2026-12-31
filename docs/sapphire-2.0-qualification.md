# Milotic on Sapphire 2.1 — Six-Profile Qualification Report

## Baseline & Toolchain

- **Milotic revision:** `5bf3ab1`
- **Sapphire revision:** `4cc48565` (`unknown`, `blake3=c7263eee0a0841eda8aab7e2abf9a7332270f33628bcdd352407c4f9aaf8a7b6`)
- **Stdlib:** `1.1.0` (`merkle=17cdf0f5c8ff677335f07a4745e1a9da54a7d131f2d25c492a892c7df2f3ddf1`)
- **Runtimes:** Kahlua `7261ac3`, Chai `465c95b`, Espresso `c476f03`, Vapor `effdb70`
- **Host:** `Linux aarch64`, `cc (GCC) 14.4.1 20260724 (Red Hat 14.4.1-5)`

## Public Export Counts & ELF `DT_TEXTREL` Audit (`aapcs64`)

| Package | Defined Global Exports | `cc -shared -Wl,-z,text` | `DT_TEXTREL` |
| --- | ---: | --- | --- |
| `core` | 148 | PASS | NONE |
| `media` | 33 | PASS | NONE |
| `bifrost` | 11 | PASS | NONE |
| `kahlua` | 133 | PASS | NONE |
| `chai` | 121 | PASS | NONE |
| `espresso` | 20 | PASS | NONE |

## Six-Profile Artifact Matrix

| Profile | Format | Artifact | Build | Size (B) | Contracts (P/V/U) | Object / Image Inspection | Notes / Gap |
| --- | --- | --- | --- | ---: | --- | --- | --- |
| `sysv_x64` | ELF | `core` | PASS | 935800 | - | ELF64 machine=0x3e | undef=0 |
| `sysv_x64` | ELF | `media` | PASS | 549000 | - | ELF64 machine=0x3e | undef=0 |
| `sysv_x64` | ELF | `bifrost` | PASS | 674936 | - | ELF64 machine=0x3e | undef=0 |
| `sysv_x64` | ELF | `kahlua` | PASS | 1553088 | - | ELF64 machine=0x3e | undef=0 |
| `sysv_x64` | ELF | `chai` | PASS | 3132544 | - | ELF64 machine=0x3e | undef=0 |
| `sysv_x64` | ELF | `espresso` | PASS | 4020952 | - | ELF64 machine=0x3e | undef=39 |
| `sysv_x64` | ELF | `desktop` | PASS | 1650688 | - | ELF64 machine=0x3e | cross-built |
| `aapcs64` | ELF | `core` | PASS | 932168 | - | ELF64 machine=0xb7 | undef=0 |
| `aapcs64` | ELF | `media` | PASS | 563200 | - | ELF64 machine=0xb7 | undef=0 |
| `aapcs64` | ELF | `bifrost` | PASS | 779688 | - | ELF64 machine=0xb7 | undef=0 |
| `aapcs64` | ELF | `kahlua` | PASS | 1515008 | - | ELF64 machine=0xb7 | undef=0 |
| `aapcs64` | ELF | `chai` | PASS | 3238400 | - | ELF64 machine=0xb7 | undef=0 |
| `aapcs64` | ELF | `espresso` | PASS | 3894824 | - | ELF64 machine=0xb7 | undef=39 |
| `aapcs64` | ELF | `desktop` | PASS | 1589248 | - | ELF64 machine=0xb7 | cross-built |
| `darwin_x64` | Mach-O | `core` | PASS | 855168 | - | Mach-O64 cpu=0x1000007 type=1 cmds=4 | cross-built |
| `darwin_x64` | Mach-O | `media` | PASS | 527540 | - | Mach-O64 cpu=0x1000007 type=1 cmds=4 | cross-built |
| `darwin_x64` | Mach-O | `bifrost` | PASS | 385336 | - | Mach-O64 cpu=0x1000007 type=1 cmds=4 | cross-built |
| `darwin_x64` | Mach-O | `kahlua` | PASS | 1419764 | - | Mach-O64 cpu=0x1000007 type=1 cmds=4 | cross-built |
| `darwin_x64` | Mach-O | `chai` | PASS | 2813440 | - | Mach-O64 cpu=0x1000007 type=1 cmds=4 | cross-built |
| `darwin_x64` | Mach-O | `espresso` | PASS | 3533528 | - | Mach-O64 cpu=0x1000007 type=1 cmds=4 | cross-built |
| `darwin_x64` | Mach-O | `desktop` | PASS | 1638976 | - | Mach-O64 cpu=0x1000007 type=2 cmds=13 | cross-built |
| `darwin_a64` | Mach-O | `core` | PASS | 840332 | - | Mach-O64 cpu=0x100000c type=1 cmds=4 | cross-built |
| `darwin_a64` | Mach-O | `media` | PASS | 541112 | - | Mach-O64 cpu=0x100000c type=1 cmds=4 | cross-built |
| `darwin_a64` | Mach-O | `bifrost` | PASS | 356812 | - | Mach-O64 cpu=0x100000c type=1 cmds=4 | cross-built |
| `darwin_a64` | Mach-O | `kahlua` | PASS | 1366164 | - | Mach-O64 cpu=0x100000c type=1 cmds=4 | cross-built |
| `darwin_a64` | Mach-O | `chai` | PASS | 2859656 | - | Mach-O64 cpu=0x100000c type=1 cmds=4 | cross-built |
| `darwin_a64` | Mach-O | `espresso` | PASS | 3322872 | - | Mach-O64 cpu=0x100000c type=1 cmds=4 | cross-built |
| `darwin_a64` | Mach-O | `desktop` | PASS | 1589792 | - | Mach-O64 cpu=0x100000c type=2 cmds=13 | cross-built |
| `win64_x64` | COFF/PE | `core` | PASS | 942936 | - | COFF machine=0x8664 sections=61 relocs=3901 | cross-built |
| `win64_x64` | COFF/PE | `media` | PASS | 566241 | - | COFF machine=0x8664 sections=59 relocs=674 | cross-built |
| `win64_x64` | COFF/PE | `bifrost` | PASS | 374662 | - | COFF machine=0x8664 sections=33 relocs=942 | cross-built |
| `win64_x64` | COFF/PE | `kahlua` | FAIL | 0 | - |  | /home/sky/projects/kahlua/kahlua/vm_loop.asm:162: error: invalid register or register range in contract clause |
| `win64_x64` | COFF/PE | `chai` | PASS | 3028291 | - | COFF machine=0x8664 sections=112 relocs=17056 | cross-built |
| `win64_x64` | COFF/PE | `espresso` | FAIL | 0 | - |  | /home/sky/projects/espresso/espresso/lib.asm:371: error: unavailable or unsupported ABI role in portable block |
| `win64_x64` | COFF/PE | `desktop` | FAIL | 0 | - |  | /home/sky/projects/kahlua/kahlua/vm_loop.asm:162: error: invalid register or register range in contract clause |
| `win64_a64` | COFF/PE | `core` | PASS | 849481 | - | COFF machine=0xaa64 sections=59 relocs=4618 | cross-built |
| `win64_a64` | COFF/PE | `media` | PASS | 540543 | - | COFF machine=0xaa64 sections=59 relocs=717 | cross-built |
| `win64_a64` | COFF/PE | `bifrost` | PASS | 379153 | - | COFF machine=0xaa64 sections=33 relocs=1165 | cross-built |
| `win64_a64` | COFF/PE | `kahlua` | PASS | 1379536 | - | COFF machine=0xaa64 sections=82 relocs=7411 | cross-built |
| `win64_a64` | COFF/PE | `chai` | PASS | 2903348 | - | COFF machine=0xaa64 sections=112 relocs=20827 | cross-built |
| `win64_a64` | COFF/PE | `espresso` | PASS | 3392715 | - | COFF machine=0xaa64 sections=88 relocs=32682 | cross-built |
| `win64_a64` | COFF/PE | `desktop` | PASS | 1576960 | - | PE32+ machine=0xaa64 sections=3 | cross-built |

## Contract, Proof, Runtime & Benchmark Verification (`aapcs64` native + `sysv_x64` QEMU)

- **Core / Media / Bifrost / Kahlua Contracts (`sapphire check --opt safe --emit obj --prune`):**
  - `c_abi.hydro`: `sysv_x64` **1095 proven / 0 violated / 0 unproven**, `aapcs64` **1091 proven / 0 violated / 0 unproven**
  - `media/c_media_abi.hydro`: `sysv_x64` **828/0/0**, `aapcs64` **828/0/0**
  - `bifrost/c_bifrost_abi_x64.hydro`: `sysv_x64` **943/0/0**; `bifrost/c_bifrost_abi_a64.hydro`: `aapcs64` **1077/0/0**
  - `tests/bifrost_milotic_main_x64.hydro`: `sysv_x64` **1450/0/0**; `tests/bifrost_milotic_main_a64.hydro`: `aapcs64` **1584/0/0**
  - `kahlua/c_kahlua_abi.hydro`: `aapcs64` **1784/0/0**
  - UI leaves (`ui_color`, `ui_effects`, `ui_surface`, `ui_motion`) across all 6 profiles: **41, 78, 76, 45 proven / 0 violated / 0 unproven** on every profile
- **Local SMT Proofs (`sapphire prove --target sysv_x64,aapcs64 tests/milotic_proofs.asm`):**
  - **6/6 PROVEN** on both `sysv_x64` and `aapcs64` (`unown-embedded de40a0d3`): `clamp_channel_u8`, `tween_endpoint_q16`, `clip_intersect_1d`, `span_advance_bounded`, `signal_slot_in_bounds`, `arena_rollback_mark`
- **P2 Borrowed Spans & Distinct Types (`tests/p2_spans_types_test.hydro`):**
  - Verified on both `aapcs64` (native) and `sysv_x64` (`qemu-x86_64`): `Rect.SIZE == 16`, `CssRule.SIZE == 104`, `StyleDecl.SIZE == 36`, distinct-type 4-byte layouts & conversions, empty/truncated/non-retaining `ByteSpan` round-trips.
- **Runtime Suites (static + shared where applicable):**
  - `make test`: 7/7 height-index, 1M-row virtualization, 36/36 C API tests (static & shared) — **PASS (native)**
  - `make test-media`: 8/8 (static & shared) — **PASS (native)**
  - `make test-bifrost`: 6/6 C ABI (static & shared) + NEON (`native`) == SSE2 (`qemu-x86_64`) == AVX2 (`qemu-x86_64`) == `aeb3ab3716af18c7` — **PASS**; AMD RDNA2 hardware — **SKIPPED** (no `/dev/dri/renderD*` device on host)
  - `make test-kahlua`: 12/12 (static & shared) — **PASS (native)**
  - `make test-chai`: 11/11 (static & shared) — **PASS (native)**
  - `make test-espresso`: 11/11 (static & shared) — **PASS (native)**
  - `make test-desktop`: 5 targets cross-built; `aapcs64` (native) & `sysv_x64` (`qemu-x86_64`) rendered bit-identical CSD PPM & PNG frames — **PASS**
  - `make test-vapor`: 4/4 adversarial fuzz/chaos/KBC1/regression suites — **PASS (native)**
  - `make bench-all`: 17/17 core benchmarks + 5/5 runtime round-trip benchmarks (`sapphire`, `hydro`, `kahlua`, `chai`, `espresso` all matching checksum `000000000050df20`) + media + Bifrost — **PASS (native)**
- **Platform-Specific & Upstream Gaps (honestly recorded):**
  - `win64_x64` Kahlua & Desktop: blocked upstream in `sharkkhq/kahlua` (`kahlua/vm_loop.asm:162` contract register range on Win64 x64). Next action: fix register range in `sharkkhq/kahlua`.
  - `win64_x64` Espresso: blocked upstream in `sharkkhq/espresso` (`espresso/lib.asm:371` unavailable ABI role on Win64 x64). Next action: update portable block in `sharkkhq/espresso`.
  - `darwin_x64`, `darwin_a64`, `win64_a64`, `win64_x64`: cross-built & binary-header inspected on Linux aarch64 host; native execution requires macOS/Windows runners.
  - Ruby OS freestanding host qualification: separate repository run required (`sharkkhq/ruby`).

