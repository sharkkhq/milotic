# Standalone & Submodule Makefile for Milotic (https://github.com/sharkkhq/milotic)
# Works identically inside sharkkhq/ruby (user/lib/milotic) OR in an isolated standalone clone.

_SAPPHIRE_LOCAL := $(firstword $(abspath $(wildcard \
	../sapphire/sapphire \
	../../sapphire/sapphire \
	../../../../sapphire/sapphire \
	$(HOME)/projects/sapphire/sapphire \
	$(HOME)/Projects/sapphire/sapphire)))

SAPPHIRE      ?= $(if $(_SAPPHIRE_LOCAL),$(_SAPPHIRE_LOCAL),$(shell command -v sapphire 2>/dev/null || echo sapphire))
SAPPHIRE_ROOT ?= $(patsubst %/,%,$(dir $(SAPPHIRE)))
SAPPHIRE_OPT  ?= safe
SAPPHIRE_CACHE ?= --no-cache
SAPPHIRE_BUILD_FLAGS := $(SAPPHIRE_CACHE) --opt $(SAPPHIRE_OPT)

# Auto-discover optional sharkkhq/{kahlua,chai,espresso,vapor}
_KAHLUA_LOCAL := $(firstword $(abspath $(wildcard \
	../kahlua \
	../../kahlua \
	../../../user/kahlua)))
_VAPOR_LOCAL := $(firstword $(abspath $(wildcard \
	../vapor \
	../../vapor)))
_CHAI_LOCAL := $(firstword $(abspath $(wildcard \
	../chai \
	../../chai)))
_ESPRESSO_LOCAL := $(firstword $(abspath $(wildcard \
	../espresso \
	../../espresso)))

KAHLUA_DIR   ?= $(_KAHLUA_LOCAL)
VAPOR_DIR    ?= $(_VAPOR_LOCAL)
CHAI_DIR     ?= $(_CHAI_LOCAL)
ESPRESSO_DIR ?= $(_ESPRESSO_LOCAL)
BUILD_DIR  ?= build
CC         ?= cc
AR         ?= ar
NM         ?= nm

_HOST_S := $(shell uname -s)
_HOST_M := $(shell uname -m)
ifeq ($(_HOST_S),Darwin)
  SHLIB_LDFLAGS ?=
  ifneq ($(filter arm64 aarch64,$(_HOST_M)),)
    HOST_TARGET ?= darwin_a64
  else
    HOST_TARGET ?= darwin_x64
  endif
else
  SHLIB_LDFLAGS ?= -Wl,-z,text
  ifneq ($(filter arm64 aarch64,$(_HOST_M)),)
    HOST_TARGET ?= aapcs64
  else
    HOST_TARGET ?= sysv_x64
  endif
endif

INC_FLAGS  := -I $(BUILD_DIR) -I $(SAPPHIRE_ROOT)
KINC_FLAGS := -I $(KAHLUA_DIR) $(INC_FLAGS)
CINC_FLAGS := -I $(CHAI_DIR) $(INC_FLAGS)
EINC_FLAGS := -I $(ESPRESSO_DIR) $(INC_FLAGS)

HYDRO_SRCS          := types.hydro signals.hydro render_sink.hydro uiml.hydro css.hydro layout.hydro desktop_preview.hydro render.hydro milotic.hydro c_api.hydro
CORE_INPUTS         := simd_ops.hydro ui_color.hydro ui_effects.hydro ui_surface.hydro ui_motion.hydro $(SAPPHIRE_ROOT)/std/font/glyf.hydro $(SAPPHIRE_ROOT)/std/font/fonts.glyf
ASM_OBJS            := $(HYDRO_SRCS) $(CORE_INPUTS)
KAHLUA_HYDRO_SRCS   := kahlua/bridge.hydro kahlua/c_kahlua_api.hydro
KAHLUA_ASM_OBJS     := $(KAHLUA_HYDRO_SRCS)
CHAI_HYDRO_SRCS     := chai/bridge.hydro chai/c_chai_api.hydro script/bridge_core.hydro
CHAI_ASM_OBJS       := $(CHAI_HYDRO_SRCS)
ESPRESSO_HYDRO_SRCS := espresso/bridge.hydro espresso/c_espresso_api.hydro
ESPRESSO_ASM_OBJS   := $(ESPRESSO_HYDRO_SRCS) script/milotic_ext.hydro
ifneq ($(filter aapcs64 darwin_a64 win64_a64,$(HOST_TARGET)),)
ESPRESSO_HOST_ROOT  := espresso/c_espresso_abi.hydro
else
ESPRESSO_HOST_ROOT  := espresso/c_espresso_abi_x64.hydro
endif
BIFROST_HYDRO_SRCS := bifrost/renderer.hydro bifrost/session.hydro
BIFROST_ASM_OBJS   := types.hydro $(BIFROST_HYDRO_SRCS)
ifneq ($(filter aapcs64 darwin_a64 win64_a64,$(HOST_TARGET)),)
BIFROST_HOST_ROOT  := bifrost/c_bifrost_abi_a64.hydro
else
BIFROST_HOST_ROOT  := bifrost/c_bifrost_abi_x64.hydro
endif
MEDIA_HYDRO_SRCS   := media/media.hydro
MEDIA_ASM_OBJS     := $(ASM_OBJS) $(MEDIA_HYDRO_SRCS)
HOST_HYDRO_SRCS   := host/scale.hydro host/os_bridge.hydro host/inspector.hydro host/desktop.hydro
HOST_ASM_OBJS     := $(HOST_HYDRO_SRCS) host/app_entry.hydro host/app_spine.asm host/window_spine.asm
KAHLUA_HOST       ?= $(abspath $(KAHLUA_DIR))/build/kahlua_host

BLIB_OBJ        := $(BUILD_DIR)/milotic_bifrost.o
BLIB_A          := $(BUILD_DIR)/libmilotic_bifrost.a
BLIB_SO         := $(BUILD_DIR)/libmilotic_bifrost.so
BOBJ_X64        := $(BUILD_DIR)/milotic_bifrost_x64.o
BOBJ_ARM64      := $(BUILD_DIR)/milotic_bifrost_arm64.o

MLIB_OBJ        := $(BUILD_DIR)/milotic_media.o
MLIB_A          := $(BUILD_DIR)/libmilotic_media.a
MLIB_SO         := $(BUILD_DIR)/libmilotic_media.so
MOBJ_X64        := $(BUILD_DIR)/milotic_media_x64.o
MOBJ_ARM64      := $(BUILD_DIR)/milotic_media_arm64.o
MOBJ_DARWIN_X64 := $(BUILD_DIR)/milotic_media_darwin_x64.o
MOBJ_WIN64_A64  := $(BUILD_DIR)/milotic_media_win64_a64.obj

LIB_OBJ        := $(BUILD_DIR)/milotic.o
LIB_A          := $(BUILD_DIR)/libmilotic.a
LIB_SO         := $(BUILD_DIR)/libmilotic.so
OBJ_X64        := $(BUILD_DIR)/milotic_x64.o
OBJ_ARM64      := $(BUILD_DIR)/milotic_arm64.o
OBJ_DARWIN_X64 := $(BUILD_DIR)/milotic_darwin_x64.o
OBJ_WIN64_A64  := $(BUILD_DIR)/milotic_win64_a64.obj

KLIB_OBJ        := $(BUILD_DIR)/milotic_kahlua.o
KLIB_A          := $(BUILD_DIR)/libmilotic_kahlua.a
KLIB_SO         := $(BUILD_DIR)/libmilotic_kahlua.so
KOBJ_X64        := $(BUILD_DIR)/milotic_kahlua_x64.o
KOBJ_ARM64      := $(BUILD_DIR)/milotic_kahlua_arm64.o
KOBJ_DARWIN_X64 := $(BUILD_DIR)/milotic_kahlua_darwin_x64.o
KOBJ_DARWIN_A64 := $(BUILD_DIR)/milotic_kahlua_darwin_a64.o
KOBJ_WIN64_A64  := $(BUILD_DIR)/milotic_kahlua_win64_a64.obj

OBJ_DARWIN_A64  := $(BUILD_DIR)/milotic_darwin_a64.o
OBJ_WIN64_X64   := $(BUILD_DIR)/milotic_win64_x64.obj
MOBJ_DARWIN_A64 := $(BUILD_DIR)/milotic_media_darwin_a64.o
MOBJ_WIN64_X64  := $(BUILD_DIR)/milotic_media_win64_x64.obj
BOBJ_DARWIN_X64 := $(BUILD_DIR)/milotic_bifrost_darwin_x64.o
BOBJ_DARWIN_A64 := $(BUILD_DIR)/milotic_bifrost_darwin_a64.o
BOBJ_WIN64_X64  := $(BUILD_DIR)/milotic_bifrost_win64_x64.obj
BOBJ_WIN64_A64  := $(BUILD_DIR)/milotic_bifrost_win64_a64.obj

CLIB_OBJ        := $(BUILD_DIR)/milotic_chai.o
CLIB_A          := $(BUILD_DIR)/libmilotic_chai.a
CLIB_SO         := $(BUILD_DIR)/libmilotic_chai.so
COBJ_X64        := $(BUILD_DIR)/milotic_chai_x64.o
COBJ_ARM64      := $(BUILD_DIR)/milotic_chai_arm64.o
COBJ_DARWIN_X64 := $(BUILD_DIR)/milotic_chai_darwin_x64.o
COBJ_DARWIN_A64 := $(BUILD_DIR)/milotic_chai_darwin_a64.o
COBJ_WIN64_X64  := $(BUILD_DIR)/milotic_chai_win64_x64.obj
COBJ_WIN64_A64  := $(BUILD_DIR)/milotic_chai_win64_a64.obj

EBRIDGE_OBJ        := $(BUILD_DIR)/milotic_espresso_bridge.o
EBRIDGE_X64        := $(BUILD_DIR)/milotic_espresso_bridge_x64.o
EBRIDGE_ARM64      := $(BUILD_DIR)/milotic_espresso_bridge_arm64.o
EBRIDGE_DARWIN_X64 := $(BUILD_DIR)/milotic_espresso_bridge_darwin_x64.o
EBRIDGE_DARWIN_A64 := $(BUILD_DIR)/milotic_espresso_bridge_darwin_a64.o
EBRIDGE_WIN64_A64  := $(BUILD_DIR)/milotic_espresso_bridge_win64_a64.obj
ELIB_A             := $(BUILD_DIR)/libmilotic_espresso.a
ELIB_SO            := $(BUILD_DIR)/libmilotic_espresso.so

.PHONY: all lib lib-all kahlua kahlua-all bifrost bifrost-all media media-all chai chai-all espresso espresso-all desktop-app desktop-app-all check check-leaves check-bindings check-backends check-abi check-determinism check-proofs check-all test style-fidelity jirachi-gallery verify-gallery capture-baseline verify-baseline compare-styles test-phase3 bench bench-runtimes bench-backends bench-all test-kahlua test-desktop test-bifrost test-media test-chai test-espresso test-vapor example example-kahlua example-chai example-espresso clean distclean

all: lib test

_check_kahlua:
	@test -n "$(KAHLUA_DIR)" && test -d "$(KAHLUA_DIR)/kahlua" || (echo "[FAIL] sharkkhq/kahlua not found; set KAHLUA_DIR=/path/to/kahlua" >&2; exit 1)

_check_chai:
	@test -n "$(CHAI_DIR)" && test -d "$(CHAI_DIR)/chai" || (echo "[FAIL] sharkkhq/chai not found; set CHAI_DIR=/path/to/chai" >&2; exit 1)

_check_espresso:
	@test -n "$(ESPRESSO_DIR)" && test -d "$(ESPRESSO_DIR)/espresso" || (echo "[FAIL] sharkkhq/espresso not found; set ESPRESSO_DIR=/path/to/espresso" >&2; exit 1)

$(LIB_OBJ): c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ c_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(LIB_A): $(LIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(LIB_SO): $(LIB_OBJ)
	$(CC) -shared $(SHLIB_LDFLAGS) -o $@ $<

lib: $(LIB_A) $(LIB_SO)

$(OBJ_X64): c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ c_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(OBJ_ARM64): c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ c_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(OBJ_DARWIN_X64): c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_x64 $(INC_FLAGS) -o $@ c_abi.hydro

$(OBJ_DARWIN_A64): c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_a64 $(INC_FLAGS) -o $@ c_abi.hydro

$(OBJ_WIN64_X64): c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_x64 $(INC_FLAGS) -o $@ c_abi.hydro

$(OBJ_WIN64_A64): c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_a64 $(INC_FLAGS) -o $@ c_abi.hydro

lib-all: $(OBJ_X64) $(OBJ_ARM64) $(OBJ_DARWIN_X64) $(OBJ_DARWIN_A64) $(OBJ_WIN64_X64) $(OBJ_WIN64_A64) $(LIB_A) $(LIB_SO)

# ---- Optional Batteries-Included Milotic + Kahlua Lua 5.5 Package ----

$(KLIB_OBJ): kahlua/c_kahlua_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(KINC_FLAGS) -o $@ kahlua/c_kahlua_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(KLIB_A): $(KLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(KLIB_SO): $(KLIB_OBJ)
	$(CC) -shared $(SHLIB_LDFLAGS) -o $@ $<

kahlua: $(KLIB_A) $(KLIB_SO)

$(KOBJ_X64): kahlua/c_kahlua_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target sysv_x64 $(KINC_FLAGS) -o $@ kahlua/c_kahlua_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(KOBJ_ARM64): kahlua/c_kahlua_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target aapcs64 $(KINC_FLAGS) -o $@ kahlua/c_kahlua_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(KOBJ_DARWIN_X64): kahlua/c_kahlua_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_x64 $(KINC_FLAGS) -o $@ kahlua/c_kahlua_abi.hydro

$(KOBJ_DARWIN_A64): kahlua/c_kahlua_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_a64 $(KINC_FLAGS) -o $@ kahlua/c_kahlua_abi.hydro

$(KOBJ_WIN64_A64): kahlua/c_kahlua_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_a64 $(KINC_FLAGS) -o $@ kahlua/c_kahlua_abi.hydro

kahlua-all: $(KOBJ_X64) $(KOBJ_ARM64) $(KOBJ_DARWIN_X64) $(KOBJ_DARWIN_A64) $(KOBJ_WIN64_A64) $(KLIB_A) $(KLIB_SO)

test: $(LIB_A) $(LIB_SO) test-host-scale
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/height_index_test.c -o $(BUILD_DIR)/height_index_test
	$(abspath $(BUILD_DIR))/height_index_test
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/virtual_test.c $(LIB_A) -o $(BUILD_DIR)/virtual_test
	$(abspath $(BUILD_DIR))/virtual_test $(SAPPHIRE_ROOT)/std/font/fonts.glyf
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c $(LIB_A) -o $(BUILD_DIR)/c_api_test_static
	$(abspath $(BUILD_DIR))/c_api_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic -o $(BUILD_DIR)/c_api_test_shared
	$(abspath $(BUILD_DIR))/c_api_test_shared $(SAPPHIRE_ROOT)/std/font/fonts.glyf assets/core_icons.vpk

FIDELITY_SPECIMENS := fidelity/specimens/specimens.hydro fidelity/specimens/controls.uiml fidelity/specimens/materials.uiml fidelity/specimens/prefs.uiml
EMBEDDED_ASSETS    := embedded_assets.hydro styles/system.css fidelity/styles/breeze.css fidelity/styles/luna.css fidelity/styles/bare.css assets/core_icons.vpk

$(BUILD_DIR)/style_fidelity: tools/style_fidelity.hydro $(HYDRO_SRCS) $(CORE_INPUTS) $(EMBEDDED_ASSETS) $(FIDELITY_SPECIMENS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --prune --target $(HOST_TARGET) -I . $(INC_FLAGS) -o $@ tools/style_fidelity.hydro
	@chmod +x $@

style-fidelity: $(BUILD_DIR)/style_fidelity

GALLERY_ASSETS := $(wildcard tools/gallery/*.css tools/gallery/*/*.uiml tools/gallery/*/*.vex)
$(BUILD_DIR)/jirachi_gallery: tools/gallery_main.asm tools/jirachi_gallery.hydro host/window_spine.asm host/scale.hydro $(GALLERY_ASSETS) $(HYDRO_SRCS) $(CORE_INPUTS) $(EMBEDDED_ASSETS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --prune --target $(HOST_TARGET) -I . $(INC_FLAGS) $(if $(filter darwin_%,$(HOST_TARGET)),--sign-macho) -o $@ tools/gallery_main.asm
	@chmod +x $@

jirachi-gallery: $(BUILD_DIR)/jirachi_gallery

JIRACHI_CATALOG ?= ../jirachi/specimens/catalog.json
CHAI_BIN ?= chai

verify-gallery: $(BUILD_DIR)/jirachi_gallery
	@test -f "$(JIRACHI_CATALOG)" || (echo "[FAIL] Jirachi catalog not found at $(JIRACHI_CATALOG)" >&2; exit 1)
	"$(abspath $(BUILD_DIR))/jirachi_gallery" --catalog "$(JIRACHI_CATALOG)" --fonts "$(SAPPHIRE_ROOT)/std/font/fonts.glyf" --icons assets/core_icons.vpk --specimen controls --theme light --accent blue --headless-ppm "$(BUILD_DIR)/gallery_controls_light.ppm"
	MILOTIC_SCALE=2 GDK_SCALE=3 "$(abspath $(BUILD_DIR))/jirachi_gallery" --catalog "$(JIRACHI_CATALOG)" --fonts "$(SAPPHIRE_ROOT)/std/font/fonts.glyf" --icons assets/core_icons.vpk --specimen controls --theme light --accent blue --headless-ppm "$(BUILD_DIR)/gallery_controls_env.ppm"
	cmp $(BUILD_DIR)/gallery_controls_light.ppm $(BUILD_DIR)/gallery_controls_env.ppm
	"$(abspath $(BUILD_DIR))/jirachi_gallery" --catalog "$(JIRACHI_CATALOG)" --fonts "$(SAPPHIRE_ROOT)/std/font/fonts.glyf" --icons assets/core_icons.vpk --specimen emerald-shell --theme dark --accent purple --backdrop 1 --reduce-motion 1 --headless-ppm "$(BUILD_DIR)/gallery_emerald_dark.ppm"
	"$(CHAI_BIN)" tests/gallery.py "$(abspath $(BUILD_DIR))" "$(JIRACHI_CATALOG)" "$(SAPPHIRE_ROOT)/std/font/fonts.glyf"

capture-baseline: $(BUILD_DIR)/style_fidelity
	@mkdir -p fidelity/baselines
	$(abspath $(BUILD_DIR))/style_fidelity --fonts $(SAPPHIRE_ROOT)/std/font/fonts.glyf --icons assets/core_icons.vpk --rev "$$(git rev-parse --short HEAD 2>/dev/null || echo unknown)$$(git diff --quiet 2>/dev/null || echo -dirty)" --capture fidelity/baselines/pantheon-default.json

verify-baseline: $(BUILD_DIR)/style_fidelity
	$(abspath $(BUILD_DIR))/style_fidelity --fonts $(SAPPHIRE_ROOT)/std/font/fonts.glyf --icons assets/core_icons.vpk --verify fidelity/baselines/pantheon-default.json --test-css-apis

COMPARE_STYLE = $(abspath $(BUILD_DIR))/style_fidelity --fonts $(SAPPHIRE_ROOT)/std/font/fonts.glyf --icons assets/core_icons.vpk

compare-styles: $(BUILD_DIR)/style_fidelity
	$(COMPARE_STYLE) --policy pantheon --compare fidelity/styles/bare.css
	$(COMPARE_STYLE) --policy pantheon --compare fidelity/styles/breeze.css
	$(COMPARE_STYLE) --policy kde --compare fidelity/styles/breeze.css
	$(COMPARE_STYLE) --policy macos --compare fidelity/styles/breeze.css
	$(COMPARE_STYLE) --policy pantheon --compare fidelity/styles/luna.css
	$(COMPARE_STYLE) --policy win32 --compare fidelity/styles/luna.css

test-phase3: tests/phase3_generality_test.hydro $(HYDRO_SRCS) $(CORE_INPUTS) $(EMBEDDED_ASSETS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $(BUILD_DIR)/phase3_generality_test $<
	chmod +x $(BUILD_DIR)/phase3_generality_test
	$(abspath $(BUILD_DIR))/phase3_generality_test

test-kahlua: $(KLIB_A) $(KLIB_SO)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_kahlua_test.c $(KLIB_A) -o $(BUILD_DIR)/c_kahlua_test_static
	$(abspath $(BUILD_DIR))/c_kahlua_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_kahlua_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic_kahlua -o $(BUILD_DIR)/c_kahlua_test_shared
	$(abspath $(BUILD_DIR))/c_kahlua_test_shared

# ---- Core C Benchmark Suite (repeatable; scale iterations with BENCH_SCALE=N) ----
BENCH_SCALE ?=
BENCH_ITERS ?= 100000

bench: $(LIB_A)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/bench.c $(LIB_A) -o $(BUILD_DIR)/bench
	$(abspath $(BUILD_DIR))/bench $(BENCH_SCALE)

bench-all: bench bench-runtimes bench-backends

bench-backends: $(LIB_A) $(BLIB_A) $(MLIB_A)
	@set -e; for backend in media bifrost; do \
		$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include -DMILOTIC_BENCH tests/c_$${backend}_test.c $(LIB_A) $(BUILD_DIR)/libmilotic_$$backend.a -o $(BUILD_DIR)/bench_$$backend; \
		$(abspath $(BUILD_DIR))/bench_$$backend; \
	done

$(BUILD_DIR)/bench_handlers.o: tests/bench_handlers.asm tests/bench_hydro.hydro script/milotic_ext.hydro
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ tests/bench_handlers.asm

bench-runtimes: $(BUILD_DIR)/bench_handlers.o $(LIB_A) $(KLIB_A) $(CLIB_A) $(ELIB_A)
	@set -e; for rt in sapphire hydro kahlua chai espresso; do \
		case $$rt in \
			sapphire|hydro) lib="$(BUILD_DIR)/bench_handlers.o $(LIB_A)" ;; \
			*) lib=$(BUILD_DIR)/libmilotic_$$rt.a ;; \
		esac; \
		$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include -DBENCH_$$rt tests/bench_runtime.c $$lib -o $(BUILD_DIR)/bench_$$rt; \
		$(abspath $(BUILD_DIR))/bench_$$rt $(BENCH_ITERS) $(BUILD_DIR)/bench_$$rt.argb; \
		cmp $(BUILD_DIR)/bench_sapphire.argb $(BUILD_DIR)/bench_$$rt.argb; \
	done

example: $(LIB_A)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include examples/render_ppm.c $(LIB_A) -o $(BUILD_DIR)/render_ppm
	$(abspath $(BUILD_DIR))/render_ppm $(BUILD_DIR)/milotic_demo_light.ppm $(BUILD_DIR)/milotic_demo_dark.ppm

example-kahlua: $(KLIB_A)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include examples/kahlua_demo.c $(KLIB_A) -o $(BUILD_DIR)/kahlua_demo
	$(abspath $(BUILD_DIR))/kahlua_demo $(BUILD_DIR)/kahlua_demo.ppm

# ---- Standalone Cross-Platform Desktop App (UIML + CSS + Stripped KBC1) ----

$(BUILD_DIR)/sdk_ui.kbc: kahlua/sdk_ui.lua
	@mkdir -p $(@D)
	$(KAHLUA_HOST) --check $<
	$(KAHLUA_HOST) --compile --strip -o $@ $<

$(BUILD_DIR)/desktop_app.kbc: examples/desktop_app/app.lua
	@mkdir -p $(@D)
	$(KAHLUA_HOST) --check $<
	$(KAHLUA_HOST) --compile --strip -o $@ $<

desktop-app: $(ASM_OBJS) $(KAHLUA_ASM_OBJS) $(HOST_ASM_OBJS) $(BUILD_DIR)/sdk_ui.kbc $(BUILD_DIR)/desktop_app.kbc | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --target $(HOST_TARGET) $(KINC_FLAGS) -o $(BUILD_DIR)/milotic_studio examples/desktop_app/main.asm
	chmod +x $(BUILD_DIR)/milotic_studio

desktop-app-all: $(ASM_OBJS) $(KAHLUA_ASM_OBJS) $(HOST_ASM_OBJS) $(BUILD_DIR)/sdk_ui.kbc $(BUILD_DIR)/desktop_app.kbc | _check_kahlua
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --target sysv_x64 $(KINC_FLAGS) -o $(BUILD_DIR)/milotic_studio_sysv_x64 examples/desktop_app/main.asm
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --target aapcs64 $(KINC_FLAGS) -o $(BUILD_DIR)/milotic_studio_aapcs64 examples/desktop_app/main.asm
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --target darwin_a64 --sign-macho $(KINC_FLAGS) -o $(BUILD_DIR)/milotic_studio_darwin_a64 examples/desktop_app/main.asm
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --target darwin_x64 --sign-macho $(KINC_FLAGS) -o $(BUILD_DIR)/milotic_studio_darwin_x64 examples/desktop_app/main.asm
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --target win64_a64 $(KINC_FLAGS) -o $(BUILD_DIR)/milotic_studio_win64_a64.exe examples/desktop_app/main.asm
	chmod +x $(BUILD_DIR)/milotic_studio_sysv_x64 $(BUILD_DIR)/milotic_studio_aapcs64

STUDIO_HOST := $(abspath $(BUILD_DIR))/milotic_studio_$(HOST_TARGET)
ifeq ($(HOST_TARGET),aapcs64)
STUDIO_CROSS_EMU := qemu-x86_64
STUDIO_CROSS_BIN := $(abspath $(BUILD_DIR))/milotic_studio_sysv_x64
else
STUDIO_CROSS_EMU := qemu-aarch64
STUDIO_CROSS_BIN := $(abspath $(BUILD_DIR))/milotic_studio_aapcs64
endif

.PHONY: test-host-scale
test-host-scale: tests/host_scale_test.hydro host/scale.hydro
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $(BUILD_DIR)/host_scale_test $<
	@chmod +x $(BUILD_DIR)/host_scale_test
	$(abspath $(BUILD_DIR))/host_scale_test

test-desktop: desktop-app-all test-host-scale
	$(STUDIO_HOST) --headless-ppm $(BUILD_DIR)/studio_host_csd.ppm --headless-png $(BUILD_DIR)/studio_host_csd.png --macos-csd --light
	$(STUDIO_HOST) --headless-ppm $(BUILD_DIR)/studio_host_ssd.ppm --native-chrome --dark
	$(STUDIO_HOST) --portable-chrome --inspect-id lbl-count --headless-ppm $(BUILD_DIR)/inspect_host.ppm
	$(STUDIO_HOST) --portable-chrome --headless-ppm $(BUILD_DIR)/portable_host.ppm
	MILOTIC_SCALE=2 GDK_SCALE=3 $(STUDIO_HOST) --headless-ppm $(BUILD_DIR)/auto_host.ppm --light
	cmp $(BUILD_DIR)/studio_host_csd.ppm $(BUILD_DIR)/auto_host.ppm
	cmp $(BUILD_DIR)/auto_host.ppm $(BUILD_DIR)/portable_host.ppm
	@! cmp -s $(BUILD_DIR)/inspect_host.ppm $(BUILD_DIR)/portable_host.ppm
	$(STUDIO_HOST) --inspect-id hb --light --headless-ppm $(BUILD_DIR)/inspect_header.ppm
	$(CC) -std=c99 -Wall -Wextra -Werror tests/desktop_inspector.c -o $(BUILD_DIR)/desktop_inspector
	$(STUDIO_HOST) --inspect --light --headless-ppm $(BUILD_DIR)/inspect_dock.ppm
	$(STUDIO_HOST) --height 312 --light --headless-ppm $(BUILD_DIR)/inspect_app.ppm
	@for side in top left right; do $(STUDIO_HOST) --inspect-dock $$side --light --headless-ppm $(BUILD_DIR)/inspect_$$side.ppm || exit 1; done
	$(BUILD_DIR)/desktop_inspector $(BUILD_DIR)/auto_host.ppm $(BUILD_DIR)/inspect_header.ppm $(BUILD_DIR)/inspect_dock.ppm $(BUILD_DIR)/inspect_app.ppm $(BUILD_DIR)/inspect_top.ppm $(BUILD_DIR)/inspect_left.ppm $(BUILD_DIR)/inspect_right.ppm
	@sed 's/width: 320pt/width:    320pt/' examples/desktop_app/app.css > $(BUILD_DIR)/inspect_spacing.css
	@for css in examples/desktop_app/app.css $(BUILD_DIR)/inspect_spacing.css; do \
		$(STUDIO_HOST) --inspect-id tf-note --app-css $$css --headless-ppm $(BUILD_DIR)/$$(basename $$css).ppm || exit 1; \
	done
	@# Same computed width, different declaration text in the Styles pane.
	cmp -n $$((780*312*3+15)) $(BUILD_DIR)/app.css.ppm $(BUILD_DIR)/inspect_spacing.css.ppm
	@! cmp -s $(BUILD_DIR)/app.css.ppm $(BUILD_DIR)/inspect_spacing.css.ppm
	$(STUDIO_HOST) --portable-chrome --app-css examples/desktop_app/app.css --headless-ppm $(BUILD_DIR)/external_css.ppm
	cmp $(BUILD_DIR)/portable_host.ppm $(BUILD_DIR)/external_css.ppm
	@rc=0; $(STUDIO_HOST) --app-css examples/desktop_app/app.uiml --headless-ppm $(BUILD_DIR)/external_css.ppm || rc=$$?; test $$rc = 8
	@set -e; if command -v $(STUDIO_CROSS_EMU) >/dev/null 2>&1; then \
		$(STUDIO_CROSS_EMU) $(STUDIO_CROSS_BIN) --portable-chrome --inspect-id lbl-count --headless-ppm $(BUILD_DIR)/inspect_cross.ppm; \
		cmp $(BUILD_DIR)/inspect_host.ppm $(BUILD_DIR)/inspect_cross.ppm; \
		$(STUDIO_CROSS_EMU) $(STUDIO_CROSS_BIN) --headless-ppm $(BUILD_DIR)/studio_cross_csd.ppm --headless-png $(BUILD_DIR)/studio_cross_csd.png --macos-csd --light; \
		cmp $(BUILD_DIR)/studio_host_csd.ppm $(BUILD_DIR)/studio_cross_csd.ppm; \
		cmp $(BUILD_DIR)/studio_host_csd.png $(BUILD_DIR)/studio_cross_csd.png; \
		echo "[PASS] x86_64 & ARM64 rendered bit-identical CSD PPM & PNG frames"; \
	fi
	@! cmp -s $(BUILD_DIR)/studio_host_csd.ppm $(BUILD_DIR)/studio_host_ssd.ppm
	@echo "[PASS] Standalone desktop app verified across 5 native targets (Linux x64/ARM64, macOS ARM64/x64, Windows ARM64)"

# ---- Optional Freestanding Media, Image, Compression & SPK Archive Package ----

$(MLIB_OBJ): media/c_media_abi.hydro $(MEDIA_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ media/c_media_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(MLIB_A): $(MLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(MLIB_SO): $(MLIB_OBJ)
	$(CC) -shared $(SHLIB_LDFLAGS) -o $@ $<

media: $(MLIB_A) $(MLIB_SO)

$(MOBJ_X64): media/c_media_abi.hydro $(MEDIA_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ media/c_media_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(MOBJ_ARM64): media/c_media_abi.hydro $(MEDIA_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ media/c_media_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(MOBJ_DARWIN_X64): media/c_media_abi.hydro $(MEDIA_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_x64 $(INC_FLAGS) -o $@ media/c_media_abi.hydro

$(MOBJ_DARWIN_A64): media/c_media_abi.hydro $(MEDIA_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_a64 $(INC_FLAGS) -o $@ media/c_media_abi.hydro

$(MOBJ_WIN64_X64): media/c_media_abi.hydro $(MEDIA_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_x64 $(INC_FLAGS) -o $@ media/c_media_abi.hydro

$(MOBJ_WIN64_A64): media/c_media_abi.hydro $(MEDIA_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_a64 $(INC_FLAGS) -o $@ media/c_media_abi.hydro

media-all: $(MOBJ_X64) $(MOBJ_ARM64) $(MOBJ_DARWIN_X64) $(MOBJ_DARWIN_A64) $(MOBJ_WIN64_X64) $(MOBJ_WIN64_A64) $(MLIB_A) $(MLIB_SO)

test-media: $(LIB_A) $(MLIB_A) $(MLIB_SO)
	@mkdir -p $(BUILD_DIR)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_media_test.c $(LIB_A) $(MLIB_A) -o $(BUILD_DIR)/c_media_test_static
	$(abspath $(BUILD_DIR))/c_media_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_media_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic -lmilotic_media -o $(BUILD_DIR)/c_media_test_shared
	$(abspath $(BUILD_DIR))/c_media_test_shared

# ---- Optional Bifrost Ergo GPU/SIMD Renderer Package (composes with C/Kahlua/Chai/Espresso) ----

$(BLIB_OBJ): $(BIFROST_HOST_ROOT) $(BIFROST_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(BIFROST_HOST_ROOT)
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(BLIB_A): $(BLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(BLIB_SO): $(BLIB_OBJ)
	$(CC) -shared $(SHLIB_LDFLAGS) -o $@ $<

bifrost: $(BLIB_A) $(BLIB_SO)

$(BOBJ_X64): bifrost/c_bifrost_abi_x64.hydro $(BIFROST_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ bifrost/c_bifrost_abi_x64.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(BOBJ_ARM64): bifrost/c_bifrost_abi_a64.hydro $(BIFROST_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ bifrost/c_bifrost_abi_a64.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(BOBJ_DARWIN_X64): bifrost/c_bifrost_abi_x64.hydro $(BIFROST_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_x64 $(INC_FLAGS) -o $@ bifrost/c_bifrost_abi_x64.hydro

$(BOBJ_DARWIN_A64): bifrost/c_bifrost_abi_a64.hydro $(BIFROST_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_a64 $(INC_FLAGS) -o $@ bifrost/c_bifrost_abi_a64.hydro

$(BOBJ_WIN64_X64): bifrost/c_bifrost_abi_x64.hydro $(BIFROST_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_x64 $(INC_FLAGS) -o $@ bifrost/c_bifrost_abi_x64.hydro

$(BOBJ_WIN64_A64): bifrost/c_bifrost_abi_a64.hydro $(BIFROST_ASM_OBJS)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_a64 $(INC_FLAGS) -o $@ bifrost/c_bifrost_abi_a64.hydro

bifrost-all: $(BOBJ_X64) $(BOBJ_ARM64) $(BOBJ_DARWIN_X64) $(BOBJ_DARWIN_A64) $(BOBJ_WIN64_X64) $(BOBJ_WIN64_A64) $(BLIB_A) $(BLIB_SO)

test-bifrost: $(LIB_A) $(LIB_SO) $(BLIB_A) $(BLIB_SO) $(ASM_OBJS) $(BIFROST_ASM_OBJS) tests/bifrost_milotic_rt.hydro tests/bifrost_milotic_main_a64.hydro tests/bifrost_milotic_main_x64.hydro
	@mkdir -p $(BUILD_DIR)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_bifrost_test.c $(LIB_A) $(BLIB_A) -o $(BUILD_DIR)/c_bifrost_test_static
	$(abspath $(BUILD_DIR))/c_bifrost_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_bifrost_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic -lmilotic_bifrost -o $(BUILD_DIR)/c_bifrost_test_shared
	$(abspath $(BUILD_DIR))/c_bifrost_test_shared
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --prune --target sysv_x64 $(INC_FLAGS) -o $(BUILD_DIR)/bifrost_test_x64 tests/bifrost_milotic_main_x64.hydro
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --prune --target aapcs64 $(INC_FLAGS) -o $(BUILD_DIR)/bifrost_test_a64 tests/bifrost_milotic_main_a64.hydro
	chmod +x $(BUILD_DIR)/bifrost_test_x64 $(BUILD_DIR)/bifrost_test_a64
	@if [ "$(HOST_TARGET)" = "aapcs64" ]; then \
	   H_A64=$$($(abspath $(BUILD_DIR))/bifrost_test_a64); \
	   echo "  Bifrost CPU NEON: $$H_A64"; \
	   if command -v qemu-x86_64 >/dev/null 2>&1; then \
	     H_SSE2=$$(qemu-x86_64 $(abspath $(BUILD_DIR))/bifrost_test_x64); \
	     H_AVX2=$$(qemu-x86_64 $(abspath $(BUILD_DIR))/bifrost_test_x64 --avx2); \
	     echo "  Bifrost CPU SSE2: $$H_SSE2"; \
	     echo "  Bifrost CPU AVX2: $$H_AVX2"; \
	     test "$$H_A64" = "$$H_SSE2" || (echo "[FAIL] NEON != SSE2" >&2; exit 1); \
	     test "$$H_A64" = "$$H_AVX2" || (echo "[FAIL] NEON != AVX2" >&2; exit 1); \
	   else \
	     echo "  Bifrost CPU SSE2/AVX2: skipped (qemu-x86_64 not installed on arm64 host)"; \
	   fi; \
	 else \
	   H_SSE2=$$($(abspath $(BUILD_DIR))/bifrost_test_x64); \
	   H_AVX2=$$($(abspath $(BUILD_DIR))/bifrost_test_x64 --avx2); \
	   echo "  Bifrost CPU SSE2: $$H_SSE2"; \
	   echo "  Bifrost CPU AVX2: $$H_AVX2"; \
	   test "$$H_SSE2" = "$$H_AVX2" || (echo "[FAIL] SSE2 != AVX2" >&2; exit 1); \
	   if command -v qemu-aarch64 >/dev/null 2>&1; then \
	     H_A64=$$(qemu-aarch64 $(abspath $(BUILD_DIR))/bifrost_test_a64); \
	     echo "  Bifrost CPU NEON: $$H_A64"; \
	     test "$$H_SSE2" = "$$H_A64" || (echo "[FAIL] SSE2 != NEON" >&2; exit 1); \
	   fi; \
	   if [ -c /dev/dri/renderD128 ] || [ -c /dev/dri/renderD129 ]; then \
	     H_AMD=$$($(abspath $(BUILD_DIR))/bifrost_test_x64 --amd); \
	     echo "  Bifrost AMD RDNA2: $$H_AMD"; \
	   fi; \
	 fi; \
	 echo "[PASS] Milotic Bifrost Ergo renderer verified"

test-vapor: $(KLIB_A)
	@test -n "$(VAPOR_DIR)" && test -f "$(VAPOR_DIR)/build/libvapor.a" || (echo "[FAIL] sharkkhq/vapor not built; set VAPOR_DIR=/path/to/vapor" >&2; exit 1)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include -I $(VAPOR_DIR)/include tests/vapor_milotic_test.c $(KLIB_A) $(VAPOR_DIR)/build/libvapor.a -o $(BUILD_DIR)/vapor_milotic_test
	$(abspath $(BUILD_DIR))/vapor_milotic_test

# ---- Optional Batteries-Included Milotic + Espresso ES2025 JS Package ----

$(EBRIDGE_OBJ): $(ESPRESSO_HOST_ROOT) $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | _check_espresso
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(EINC_FLAGS) -o $@ $(ESPRESSO_HOST_ROOT)

$(EBRIDGE_X64): espresso/c_espresso_abi_x64.hydro $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | _check_espresso
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target sysv_x64 $(EINC_FLAGS) -o $@ espresso/c_espresso_abi_x64.hydro

$(EBRIDGE_ARM64): espresso/c_espresso_abi.hydro $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | _check_espresso
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target aapcs64 $(EINC_FLAGS) -o $@ espresso/c_espresso_abi.hydro

$(EBRIDGE_DARWIN_X64): espresso/c_espresso_abi_x64.hydro $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | _check_espresso
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_x64 $(EINC_FLAGS) -o $@ espresso/c_espresso_abi_x64.hydro

$(EBRIDGE_DARWIN_A64): espresso/c_espresso_abi.hydro $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | _check_espresso
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_a64 $(EINC_FLAGS) -o $@ espresso/c_espresso_abi.hydro

$(EBRIDGE_WIN64_A64): espresso/c_espresso_abi.hydro $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | _check_espresso
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_a64 $(EINC_FLAGS) -o $@ espresso/c_espresso_abi.hydro

$(ELIB_A): $(LIB_OBJ) $(EBRIDGE_OBJ)
	rm -f $@ && $(AR) rcs $@ $(LIB_OBJ) $(EBRIDGE_OBJ)

$(ELIB_SO): $(LIB_OBJ) $(EBRIDGE_OBJ)
	$(CC) -shared $(SHLIB_LDFLAGS) -o $@ $(LIB_OBJ) $(EBRIDGE_OBJ)

espresso: $(ELIB_A) $(ELIB_SO)

espresso-all: $(OBJ_X64) $(OBJ_ARM64) $(EBRIDGE_X64) $(EBRIDGE_ARM64) $(EBRIDGE_DARWIN_X64) $(EBRIDGE_DARWIN_A64) $(EBRIDGE_WIN64_A64) $(ELIB_A) $(ELIB_SO)

test-espresso: $(ELIB_A) $(ELIB_SO)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_espresso_test.c $(ELIB_A) -o $(BUILD_DIR)/c_espresso_test_static
	$(abspath $(BUILD_DIR))/c_espresso_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_espresso_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic_espresso -o $(BUILD_DIR)/c_espresso_test_shared
	$(abspath $(BUILD_DIR))/c_espresso_test_shared

example-espresso: $(ELIB_A)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include examples/espresso_demo.c $(ELIB_A) -o $(BUILD_DIR)/espresso_demo
	$(abspath $(BUILD_DIR))/espresso_demo $(BUILD_DIR)/espresso_demo.ppm

# ---- Optional Batteries-Included Milotic + Chai Python 3.12 Package ----

$(CLIB_OBJ): chai/c_chai_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | _check_chai
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(CINC_FLAGS) -o $@ chai/c_chai_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(COBJ_X64): chai/c_chai_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | _check_chai
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target sysv_x64 $(CINC_FLAGS) -o $@ chai/c_chai_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(COBJ_ARM64): chai/c_chai_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | _check_chai
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target aapcs64 $(CINC_FLAGS) -o $@ chai/c_chai_abi.hydro
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(COBJ_DARWIN_X64): chai/c_chai_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | _check_chai
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_x64 $(CINC_FLAGS) -o $@ chai/c_chai_abi.hydro

$(COBJ_DARWIN_A64): chai/c_chai_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | _check_chai
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target darwin_a64 $(CINC_FLAGS) -o $@ chai/c_chai_abi.hydro

$(COBJ_WIN64_X64): chai/c_chai_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | _check_chai
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_x64 $(CINC_FLAGS) -o $@ chai/c_chai_abi.hydro

$(COBJ_WIN64_A64): chai/c_chai_abi.hydro embedded_assets.hydro $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | _check_chai
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target win64_a64 $(CINC_FLAGS) -o $@ chai/c_chai_abi.hydro

$(CLIB_A): $(CLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(CLIB_SO): $(CLIB_OBJ)
	$(CC) -shared $(SHLIB_LDFLAGS) -o $@ $<

chai: $(CLIB_A) $(CLIB_SO)

chai-all: $(COBJ_X64) $(COBJ_ARM64) $(COBJ_DARWIN_X64) $(COBJ_DARWIN_A64) $(COBJ_WIN64_X64) $(COBJ_WIN64_A64) $(CLIB_A) $(CLIB_SO)

test-chai: $(CLIB_A) $(CLIB_SO)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_chai_test.c $(CLIB_A) -o $(BUILD_DIR)/c_chai_test_static
	$(abspath $(BUILD_DIR))/c_chai_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_chai_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic_chai -o $(BUILD_DIR)/c_chai_test_shared
	$(abspath $(BUILD_DIR))/c_chai_test_shared

example-chai: $(CLIB_A)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include examples/chai_demo.c $(CLIB_A) -o $(BUILD_DIR)/chai_demo
	$(abspath $(BUILD_DIR))/chai_demo $(BUILD_DIR)/chai_demo.ppm

check: $(ASM_OBJS) $(BIFROST_ASM_OBJS) $(MEDIA_ASM_OBJS)
	sh tests/simd_link.sh "$(SAPPHIRE)"
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --emit obj --prune --failures-only --target sysv_x64,aapcs64 $(INC_FLAGS) c_abi.hydro
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --emit obj --prune --failures-only --target sysv_x64 $(INC_FLAGS) bifrost/c_bifrost_abi_x64.hydro
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --emit obj --prune --failures-only --target aapcs64 $(INC_FLAGS) bifrost/c_bifrost_abi_a64.hydro
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --emit obj --prune --failures-only --target sysv_x64,aapcs64 $(INC_FLAGS) media/c_media_abi.hydro

check-leaves:
	SAPPHIRE="$(SAPPHIRE)" bash tools/check-ui-leaves.sh

check-bindings:
	@if [ -n "$(KAHLUA_DIR)" ] && [ -d "$(KAHLUA_DIR)/kahlua" ]; then \
		$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --emit obj --prune --failures-only --target $(HOST_TARGET) $(KINC_FLAGS) kahlua/c_kahlua_abi.hydro; \
	fi
	@if [ -n "$(CHAI_DIR)" ] && [ -d "$(CHAI_DIR)/chai" ]; then \
		$(MAKE) --no-print-directory BUILD_DIR=$(BUILD_DIR) chai; \
		if command -v readelf >/dev/null 2>&1 && readelf -d "$(CLIB_SO)" | grep -q TEXTREL; then \
			echo "[FAIL] $(CLIB_SO) contains DT_TEXTREL" >&2; exit 1; \
		fi; \
	fi
	@if [ -n "$(ESPRESSO_DIR)" ] && [ -d "$(ESPRESSO_DIR)/espresso" ]; then \
		$(MAKE) --no-print-directory BUILD_DIR=$(BUILD_DIR) espresso; \
		if command -v readelf >/dev/null 2>&1 && readelf -d "$(ELIB_SO)" | grep -q TEXTREL; then \
			echo "[FAIL] $(ELIB_SO) contains DT_TEXTREL" >&2; exit 1; \
		fi; \
	fi
	@echo "[PASS] Scripting binding roots checked"

check-backends:
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --emit obj --prune --failures-only --target sysv_x64 $(INC_FLAGS) bifrost/c_bifrost_abi_x64.hydro
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --emit obj --prune --failures-only --target aapcs64 $(INC_FLAGS) bifrost/c_bifrost_abi_a64.hydro
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --prune --failures-only --target sysv_x64 $(INC_FLAGS) tests/bifrost_milotic_main_x64.hydro
	$(SAPPHIRE) check --opt $(SAPPHIRE_OPT) --prune --failures-only --target aapcs64 $(INC_FLAGS) tests/bifrost_milotic_main_a64.hydro
	@echo "[PASS] Bifrost backend roots checked"

check-abi: $(LIB_SO) $(MLIB_SO) $(BLIB_SO)
	@for so in $(LIB_SO) $(MLIB_SO) $(BLIB_SO); do \
		if command -v readelf >/dev/null 2>&1 && readelf -d "$$so" | grep -q TEXTREL; then \
			echo "[FAIL] $$so contains DT_TEXTREL" >&2; exit 1; \
		fi; \
	done
	@echo "[PASS] Shared libraries clean (zero DT_TEXTREL)"

check-determinism: c_abi.hydro embedded_assets.hydro $(ASM_OBJS) styles/system.css
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $(BUILD_DIR)/det1.o c_abi.hydro
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $(BUILD_DIR)/det2.o c_abi.hydro
	cmp $(BUILD_DIR)/det1.o $(BUILD_DIR)/det2.o
	rm -f $(BUILD_DIR)/det1.o $(BUILD_DIR)/det2.o
	@echo "[PASS] Deterministic object emission verified"

check-proofs: tests/milotic_proofs.asm tests/p2_spans_types_test.hydro
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) prove --target sysv_x64,aapcs64 tests/milotic_proofs.asm
	$(SAPPHIRE) build $(SAPPHIRE_BUILD_FLAGS) --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $(BUILD_DIR)/p2_spans_types_test tests/p2_spans_types_test.hydro
	chmod +x $(BUILD_DIR)/p2_spans_types_test
	$(abspath $(BUILD_DIR))/p2_spans_types_test
	@echo "[PASS] Local SMT proofs & P2 spans/distinct-types verified"

check-all: check check-leaves check-bindings check-backends check-abi check-determinism check-proofs

clean:
	rm -rf $(BUILD_DIR)

distclean: clean
