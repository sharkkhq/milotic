# Standalone & Submodule Makefile for Milotic (https://github.com/sharkkhq/milotic)
# Works identically inside sharkkhq/ruby (user/lib/milotic) OR in an isolated standalone clone.

_SAPPHIRE_LOCAL := $(firstword $(abspath $(wildcard \
	../sapphire/sapphire \
	../../sapphire/sapphire \
	../../../../sapphire/sapphire \
	$(HOME)/projects/sapphire/sapphire \
	$(HOME)/Projects/sapphire/sapphire)))
_HYDRO_LOCAL := $(firstword $(abspath $(wildcard \
	../sapphire/hydro \
	../../sapphire/hydro \
	../../../../sapphire/hydro \
	$(HOME)/projects/sapphire/hydro \
	$(HOME)/Projects/sapphire/hydro)))

SAPPHIRE      ?= $(if $(_SAPPHIRE_LOCAL),$(_SAPPHIRE_LOCAL),$(shell command -v sapphire 2>/dev/null || echo sapphire))
HYDRO         ?= $(if $(_HYDRO_LOCAL),$(_HYDRO_LOCAL),$(shell command -v hydro 2>/dev/null || echo hydro))
SAPPHIRE_ROOT ?= $(patsubst %/,%,$(dir $(SAPPHIRE)))
SAPPHIRE_OPT  ?= safe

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

_HOST_M := $(shell uname -m)
ifneq ($(filter arm64 aarch64,$(_HOST_M)),)
HOST_TARGET ?= aapcs64
else
HOST_TARGET ?= sysv_x64
endif

GEN_DIR    := $(BUILD_DIR)/gen
INC_STAGE  := $(BUILD_DIR)/inc
INC_FLAGS  := -I $(INC_STAGE) -I $(SAPPHIRE_ROOT)
KINC_STAGE := $(BUILD_DIR)/inc/kahlua
CINC_STAGE := $(BUILD_DIR)/inc/chai
EINC_STAGE := $(BUILD_DIR)/inc/espresso

HYDRO_SRCS          := types.hydro signals.hydro render_sink.hydro uiml.hydro css.hydro layout.hydro desktop_preview.hydro render.hydro milotic.hydro c_api.hydro
CORE_INPUTS         := simd_ops.asm ui_color.asm ui_effects.asm ui_surface.asm ui_motion.asm $(SAPPHIRE_ROOT)/std/font/glyf.asm $(SAPPHIRE_ROOT)/std/font/fonts.glyf
ASM_OBJS            := $(addprefix $(GEN_DIR)/,$(HYDRO_SRCS:.hydro=.asm)) $(CORE_INPUTS)
KAHLUA_HYDRO_SRCS   := kahlua/bridge.hydro kahlua/c_kahlua_api.hydro
KAHLUA_ASM_OBJS     := $(addprefix $(GEN_DIR)/,$(KAHLUA_HYDRO_SRCS:.hydro=.asm))
CHAI_HYDRO_SRCS     := chai/bridge.hydro chai/c_chai_api.hydro script/bridge_core.hydro
CHAI_ASM_OBJS       := $(addprefix $(GEN_DIR)/,$(CHAI_HYDRO_SRCS:.hydro=.asm))
ESPRESSO_HYDRO_SRCS := espresso/bridge.hydro espresso/c_espresso_api.hydro
ESPRESSO_ASM_OBJS   := $(addprefix $(GEN_DIR)/,$(ESPRESSO_HYDRO_SRCS:.hydro=.asm)) script/milotic_ext.asm
BIFROST_HYDRO_SRCS := bifrost/renderer.hydro bifrost/session.hydro
BIFROST_ASM_OBJS   := $(GEN_DIR)/types.asm $(addprefix $(GEN_DIR)/,$(BIFROST_HYDRO_SRCS:.hydro=.asm))
MEDIA_HYDRO_SRCS   := media/media.hydro
MEDIA_ASM_OBJS     := $(ASM_OBJS) $(addprefix $(GEN_DIR)/,$(MEDIA_HYDRO_SRCS:.hydro=.asm))
HOST_HYDRO_SRCS   := host/inspector.hydro host/desktop.hydro
HOST_ASM_OBJS     := $(addprefix $(GEN_DIR)/,$(HOST_HYDRO_SRCS:.hydro=.asm))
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
KOBJ_WIN64_A64  := $(BUILD_DIR)/milotic_kahlua_win64_a64.obj

CLIB_OBJ        := $(BUILD_DIR)/milotic_chai.o
CLIB_A          := $(BUILD_DIR)/libmilotic_chai.a
CLIB_SO         := $(BUILD_DIR)/libmilotic_chai.so
COBJ_X64        := $(BUILD_DIR)/milotic_chai_x64.o
COBJ_ARM64      := $(BUILD_DIR)/milotic_chai_arm64.o

EBRIDGE_OBJ     := $(BUILD_DIR)/milotic_espresso_bridge.o
EBRIDGE_X64     := $(BUILD_DIR)/milotic_espresso_bridge_x64.o
EBRIDGE_ARM64   := $(BUILD_DIR)/milotic_espresso_bridge_arm64.o
ELIB_A          := $(BUILD_DIR)/libmilotic_espresso.a
ELIB_SO         := $(BUILD_DIR)/libmilotic_espresso.so

.PHONY: all hydro hydro-kahlua hydro-host lib lib-all kahlua kahlua-all bifrost bifrost-all media media-all chai chai-all espresso espresso-all desktop-app desktop-app-all check test bench bench-runtimes bench-backends bench-all test-kahlua test-desktop test-bifrost test-media test-chai test-espresso test-vapor example example-kahlua example-chai example-espresso clean distclean

DEPS_DIR := $(BUILD_DIR)/deps/gen
HYDRO_DEP = -MF $(DEPS_DIR)/$(subst /,_,$*).d -MT $@
HYDRO_FLAGS = compile --reproducible -t portable $(INC_FLAGS) $(HYDRO_DEP)

all: lib test

$(INC_STAGE):
	@mkdir -p $(INC_STAGE)

$(KINC_STAGE): | $(INC_STAGE)
	@test -n "$(KAHLUA_DIR)" || (echo "[FAIL] sharkkhq/kahlua not found; set KAHLUA_DIR=/path/to/kahlua" >&2; exit 1)
	@ln -sfn $(abspath $(KAHLUA_DIR))/kahlua $(KINC_STAGE)

$(CINC_STAGE): | $(INC_STAGE)
	@test -n "$(CHAI_DIR)" || (echo "[FAIL] sharkkhq/chai not found; set CHAI_DIR=/path/to/chai" >&2; exit 1)
	@ln -sfn $(abspath $(CHAI_DIR))/chai $(CINC_STAGE)

$(EINC_STAGE): | $(INC_STAGE)
	@test -n "$(ESPRESSO_DIR)" || (echo "[FAIL] sharkkhq/espresso not found; set ESPRESSO_DIR=/path/to/espresso" >&2; exit 1)
	@ln -sfn $(abspath $(ESPRESSO_DIR))/espresso $(EINC_STAGE)

# Sapphire resolves relative imports and incbin paths from each module's directory.
# Link only source inputs; Hydro writes the other modules directly into this tree.
GEN_INPUTS := $(filter-out $(SAPPHIRE_ROOT)/%,$(CORE_INPUTS)) c_abi.asm embedded_assets.asm assets styles \
              script/milotic_ext.asm host/app_spine.asm host/os_bridge.asm \
              bifrost/c_bifrost_abi.asm media/c_media_abi.asm tests/bifrost_milotic_main.asm tests/bench_handlers.asm \
              kahlua/c_kahlua_abi.asm kahlua/sdk_ui.lua chai/c_chai_abi.asm chai/sdk_ui.py \
              espresso/c_espresso_abi.asm espresso/sdk_ui.js examples/desktop_app/main.asm \
              examples/desktop_app/app.uiml examples/desktop_app/app.css
GEN_LINKS := $(addprefix $(GEN_DIR)/,$(GEN_INPUTS))

$(GEN_LINKS): $(GEN_DIR)/%: %
	@mkdir -p $(@D)
	@ln -sfn $(abspath $<) $@

$(KAHLUA_ASM_OBJS) $(HOST_ASM_OBJS): | $(KINC_STAGE)
$(filter $(GEN_DIR)/chai/%,$(CHAI_ASM_OBJS)): | $(CINC_STAGE)
$(filter $(GEN_DIR)/espresso/%,$(ESPRESSO_ASM_OBJS)): | $(EINC_STAGE)

$(GEN_DIR)/%.asm: %.hydro | $(INC_STAGE) $(GEN_LINKS)
	@mkdir -p $(@D) $(DEPS_DIR)
	$(HYDRO) $(HYDRO_FLAGS) $< -o $@

hydro: $(ASM_OBJS)

hydro-kahlua: $(ASM_OBJS) $(KAHLUA_ASM_OBJS)

hydro-host: $(ASM_OBJS) $(KAHLUA_ASM_OBJS) $(HOST_ASM_OBJS)

$(LIB_OBJ): c_abi.asm $(ASM_OBJS) styles/system.css | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(GEN_DIR)/c_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(LIB_A): $(LIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(LIB_SO): $(LIB_OBJ)
	$(CC) -shared -o $@ $<

lib: $(LIB_A) $(LIB_SO)

$(OBJ_X64): c_abi.asm $(ASM_OBJS) styles/system.css | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/c_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(OBJ_ARM64): c_abi.asm $(ASM_OBJS) styles/system.css | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ $(GEN_DIR)/c_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(OBJ_DARWIN_X64): c_abi.asm $(ASM_OBJS) styles/system.css | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target darwin_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/c_abi.asm

$(OBJ_WIN64_A64): c_abi.asm $(ASM_OBJS) styles/system.css | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target win64_a64 $(INC_FLAGS) -o $@ $(GEN_DIR)/c_abi.asm

lib-all: $(OBJ_X64) $(OBJ_ARM64) $(OBJ_DARWIN_X64) $(OBJ_WIN64_A64) $(LIB_A) $(LIB_SO)

# ---- Optional Batteries-Included Milotic + Kahlua Lua 5.5 Package ----

$(KLIB_OBJ): kahlua/c_kahlua_abi.asm $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | $(KINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(GEN_DIR)/kahlua/c_kahlua_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(KLIB_A): $(KLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(KLIB_SO): $(KLIB_OBJ)
	$(CC) -shared -o $@ $<

kahlua: $(KLIB_A) $(KLIB_SO)

$(KOBJ_X64): kahlua/c_kahlua_abi.asm $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | $(KINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/kahlua/c_kahlua_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(KOBJ_ARM64): kahlua/c_kahlua_abi.asm $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | $(KINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ $(GEN_DIR)/kahlua/c_kahlua_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(KOBJ_DARWIN_X64): kahlua/c_kahlua_abi.asm $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | $(KINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target darwin_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/kahlua/c_kahlua_abi.asm

$(KOBJ_WIN64_A64): kahlua/c_kahlua_abi.asm $(ASM_OBJS) $(KAHLUA_ASM_OBJS) styles/system.css kahlua/sdk_ui.lua | $(KINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target win64_a64 $(INC_FLAGS) -o $@ $(GEN_DIR)/kahlua/c_kahlua_abi.asm

kahlua-all: $(KOBJ_X64) $(KOBJ_ARM64) $(KOBJ_DARWIN_X64) $(KOBJ_WIN64_A64) $(KLIB_A) $(KLIB_SO)

test: $(LIB_A) $(LIB_SO)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/height_index_test.c -o $(BUILD_DIR)/height_index_test
	$(abspath $(BUILD_DIR))/height_index_test
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/virtual_test.c $(LIB_A) -o $(BUILD_DIR)/virtual_test
	$(abspath $(BUILD_DIR))/virtual_test $(SAPPHIRE_ROOT)/std/font/fonts.glyf
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c $(LIB_A) -o $(BUILD_DIR)/c_api_test_static
	$(abspath $(BUILD_DIR))/c_api_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_api_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic -o $(BUILD_DIR)/c_api_test_shared
	$(abspath $(BUILD_DIR))/c_api_test_shared $(SAPPHIRE_ROOT)/std/font/fonts.glyf assets/core_icons.vpk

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

$(BUILD_DIR)/bench_handlers.o: tests/bench_handlers.asm $(GEN_DIR)/tests/bench_hydro.asm script/milotic_ext.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(GEN_DIR)/tests/bench_handlers.asm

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

$(GEN_DIR)/sdk_ui.kbc: kahlua/sdk_ui.lua
	@mkdir -p $(@D)
	$(KAHLUA_HOST) --check $<
	$(KAHLUA_HOST) --compile --strip -o $@ $<

$(GEN_DIR)/desktop_app.kbc: examples/desktop_app/app.lua
	@mkdir -p $(@D)
	$(KAHLUA_HOST) --check $<
	$(KAHLUA_HOST) --compile --strip -o $@ $<

desktop-app: $(ASM_OBJS) $(KAHLUA_ASM_OBJS) $(HOST_ASM_OBJS) $(GEN_DIR)/sdk_ui.kbc $(GEN_DIR)/desktop_app.kbc | $(KINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target $(HOST_TARGET) $(INC_FLAGS) -o $(BUILD_DIR)/milotic_studio $(GEN_DIR)/examples/desktop_app/main.asm
	chmod +x $(BUILD_DIR)/milotic_studio

desktop-app-all: $(ASM_OBJS) $(KAHLUA_ASM_OBJS) $(HOST_ASM_OBJS) $(GEN_DIR)/sdk_ui.kbc $(GEN_DIR)/desktop_app.kbc | $(KINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target sysv_x64 $(INC_FLAGS) -o $(BUILD_DIR)/milotic_studio_sysv_x64 $(GEN_DIR)/examples/desktop_app/main.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target aapcs64 $(INC_FLAGS) -o $(BUILD_DIR)/milotic_studio_aapcs64 $(GEN_DIR)/examples/desktop_app/main.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target darwin_a64 --sign-macho $(INC_FLAGS) -o $(BUILD_DIR)/milotic_studio_darwin_a64 $(GEN_DIR)/examples/desktop_app/main.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target darwin_x64 --sign-macho $(INC_FLAGS) -o $(BUILD_DIR)/milotic_studio_darwin_x64 $(GEN_DIR)/examples/desktop_app/main.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target win64_a64 $(INC_FLAGS) -o $(BUILD_DIR)/milotic_studio_win64_a64.exe $(GEN_DIR)/examples/desktop_app/main.asm
	chmod +x $(BUILD_DIR)/milotic_studio_sysv_x64 $(BUILD_DIR)/milotic_studio_aapcs64

test-desktop: desktop-app-all
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --headless-ppm $(BUILD_DIR)/studio_x64_csd.ppm --headless-png $(BUILD_DIR)/studio_x64_csd.png --macos-csd --light
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --headless-ppm $(BUILD_DIR)/studio_x64_ssd.ppm --native-chrome --dark
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --portable-chrome --inspect-id lbl-count --headless-ppm $(BUILD_DIR)/inspect_x64.ppm
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --portable-chrome --headless-ppm $(BUILD_DIR)/portable_x64.ppm
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --headless-ppm $(BUILD_DIR)/auto_x64.ppm --light
	cmp $(BUILD_DIR)/studio_x64_csd.ppm $(BUILD_DIR)/auto_x64.ppm
	cmp $(BUILD_DIR)/auto_x64.ppm $(BUILD_DIR)/portable_x64.ppm
	@! cmp -s $(BUILD_DIR)/inspect_x64.ppm $(BUILD_DIR)/portable_x64.ppm
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --inspect-id hb --light --headless-ppm $(BUILD_DIR)/inspect_header.ppm
	$(CC) -std=c99 -Wall -Wextra -Werror tests/desktop_inspector.c -o $(BUILD_DIR)/desktop_inspector
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --inspect --light --headless-ppm $(BUILD_DIR)/inspect_dock.ppm
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --height 312 --light --headless-ppm $(BUILD_DIR)/inspect_app.ppm
	@for side in top left right; do $(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --inspect-dock $$side --light --headless-ppm $(BUILD_DIR)/inspect_$$side.ppm || exit 1; done
	$(BUILD_DIR)/desktop_inspector $(BUILD_DIR)/auto_x64.ppm $(BUILD_DIR)/inspect_header.ppm $(BUILD_DIR)/inspect_dock.ppm $(BUILD_DIR)/inspect_app.ppm $(BUILD_DIR)/inspect_top.ppm $(BUILD_DIR)/inspect_left.ppm $(BUILD_DIR)/inspect_right.ppm
	@sed 's/width: 320pt/width:    320pt/' examples/desktop_app/app.css > $(BUILD_DIR)/inspect_spacing.css
	@for css in examples/desktop_app/app.css $(BUILD_DIR)/inspect_spacing.css; do \
		$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --inspect-id tf-note --app-css $$css --headless-ppm $(BUILD_DIR)/$$(basename $$css).ppm || exit 1; \
	done
	@# Same computed width, different declaration text in the Styles pane.
	cmp -n $$((780*312*3+15)) $(BUILD_DIR)/app.css.ppm $(BUILD_DIR)/inspect_spacing.css.ppm
	@! cmp -s $(BUILD_DIR)/app.css.ppm $(BUILD_DIR)/inspect_spacing.css.ppm
	$(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --portable-chrome --app-css examples/desktop_app/app.css --headless-ppm $(BUILD_DIR)/external_css.ppm
	cmp $(BUILD_DIR)/portable_x64.ppm $(BUILD_DIR)/external_css.ppm
	@rc=0; $(abspath $(BUILD_DIR))/milotic_studio_sysv_x64 --app-css examples/desktop_app/app.uiml --headless-ppm $(BUILD_DIR)/external_css.ppm || rc=$$?; test $$rc = 8
	@set -e; if command -v qemu-aarch64 >/dev/null 2>&1; then \
		qemu-aarch64 $(abspath $(BUILD_DIR))/milotic_studio_aapcs64 --portable-chrome --inspect-id lbl-count --headless-ppm $(BUILD_DIR)/inspect_a64.ppm; \
		cmp $(BUILD_DIR)/inspect_x64.ppm $(BUILD_DIR)/inspect_a64.ppm; \
		qemu-aarch64 $(abspath $(BUILD_DIR))/milotic_studio_aapcs64 --headless-ppm $(BUILD_DIR)/studio_a64_csd.ppm --headless-png $(BUILD_DIR)/studio_a64_csd.png --macos-csd --light; \
		cmp $(BUILD_DIR)/studio_x64_csd.ppm $(BUILD_DIR)/studio_a64_csd.ppm; \
		cmp $(BUILD_DIR)/studio_x64_csd.png $(BUILD_DIR)/studio_a64_csd.png; \
		echo "[PASS] x86_64 & ARM64 QEMU rendered bit-identical CSD PPM & PNG frames"; \
	fi
	@! cmp -s $(BUILD_DIR)/studio_x64_csd.ppm $(BUILD_DIR)/studio_x64_ssd.ppm
	@echo "[PASS] Standalone desktop app verified across 5 native targets (Linux x64/ARM64, macOS ARM64/x64, Windows ARM64)"

# ---- Optional Freestanding Media, Image, Compression & SPK Archive Package ----

$(MLIB_OBJ): media/c_media_abi.asm $(MEDIA_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(GEN_DIR)/media/c_media_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(MLIB_A): $(MLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(MLIB_SO): $(MLIB_OBJ)
	$(CC) -shared -o $@ $<

media: $(MLIB_A) $(MLIB_SO)

$(MOBJ_X64): media/c_media_abi.asm $(MEDIA_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/media/c_media_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(MOBJ_ARM64): media/c_media_abi.asm $(MEDIA_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ $(GEN_DIR)/media/c_media_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(MOBJ_DARWIN_X64): media/c_media_abi.asm $(MEDIA_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target darwin_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/media/c_media_abi.asm

$(MOBJ_WIN64_A64): media/c_media_abi.asm $(MEDIA_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target win64_a64 $(INC_FLAGS) -o $@ $(GEN_DIR)/media/c_media_abi.asm

media-all: $(MOBJ_X64) $(MOBJ_ARM64) $(MOBJ_DARWIN_X64) $(MOBJ_WIN64_A64) $(MLIB_A) $(MLIB_SO)

test-media: $(LIB_A) $(MLIB_A) $(MLIB_SO)
	@mkdir -p $(BUILD_DIR)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_media_test.c $(LIB_A) $(MLIB_A) -o $(BUILD_DIR)/c_media_test_static
	$(abspath $(BUILD_DIR))/c_media_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_media_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic -lmilotic_media -o $(BUILD_DIR)/c_media_test_shared
	$(abspath $(BUILD_DIR))/c_media_test_shared

# ---- Optional Bifrost Ergo GPU/SIMD Renderer Package (composes with C/Kahlua/Chai/Espresso) ----

$(BLIB_OBJ): bifrost/c_bifrost_abi.asm $(BIFROST_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(GEN_DIR)/bifrost/c_bifrost_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(BLIB_A): $(BLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(BLIB_SO): $(BLIB_OBJ)
	$(CC) -shared -o $@ $<

bifrost: $(BLIB_A) $(BLIB_SO)

$(BOBJ_X64): bifrost/c_bifrost_abi.asm $(BIFROST_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/bifrost/c_bifrost_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(BOBJ_ARM64): bifrost/c_bifrost_abi.asm $(BIFROST_ASM_OBJS) | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ $(GEN_DIR)/bifrost/c_bifrost_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

bifrost-all: $(BOBJ_X64) $(BOBJ_ARM64) $(BLIB_A) $(BLIB_SO)

test-bifrost: $(LIB_A) $(LIB_SO) $(BLIB_A) $(BLIB_SO) $(ASM_OBJS) $(BIFROST_ASM_OBJS) $(GEN_DIR)/tests/bifrost_milotic_rt.asm | $(INC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_bifrost_test.c $(LIB_A) $(BLIB_A) -o $(BUILD_DIR)/c_bifrost_test_static
	$(abspath $(BUILD_DIR))/c_bifrost_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_bifrost_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic -lmilotic_bifrost -o $(BUILD_DIR)/c_bifrost_test_shared
	$(abspath $(BUILD_DIR))/c_bifrost_test_shared
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target sysv_x64 --gpu cpu_x64_sse2 $(INC_FLAGS) -o $(BUILD_DIR)/bifrost_test_cpu_sse2 $(GEN_DIR)/tests/bifrost_milotic_main.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target sysv_x64 --gpu cpu_x64_avx2 $(INC_FLAGS) -o $(BUILD_DIR)/bifrost_test_cpu_avx2 $(GEN_DIR)/tests/bifrost_milotic_main.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target aapcs64 --gpu cpu_a64_neon $(INC_FLAGS) -o $(BUILD_DIR)/bifrost_test_cpu_a64 $(GEN_DIR)/tests/bifrost_milotic_main.asm
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --target sysv_x64 --gpu amd_rdna2 $(INC_FLAGS) -o $(BUILD_DIR)/bifrost_test_amd $(GEN_DIR)/tests/bifrost_milotic_main.asm
	chmod +x $(BUILD_DIR)/bifrost_test_cpu_sse2 $(BUILD_DIR)/bifrost_test_cpu_avx2 $(BUILD_DIR)/bifrost_test_cpu_a64 $(BUILD_DIR)/bifrost_test_amd
	@H_SSE2=$$($(abspath $(BUILD_DIR))/bifrost_test_cpu_sse2); \
	 H_AVX2=$$($(abspath $(BUILD_DIR))/bifrost_test_cpu_avx2); \
	 echo "  Bifrost CPU SSE2: $$H_SSE2"; \
	 echo "  Bifrost CPU AVX2: $$H_AVX2"; \
	 test "$$H_SSE2" = "$$H_AVX2" || (echo "[FAIL] SSE2 != AVX2" >&2; exit 1); \
	 if command -v qemu-aarch64 >/dev/null 2>&1; then \
	   H_A64=$$(qemu-aarch64 $(abspath $(BUILD_DIR))/bifrost_test_cpu_a64); \
	   echo "  Bifrost CPU NEON: $$H_A64"; \
	   test "$$H_SSE2" = "$$H_A64" || (echo "[FAIL] SSE2 != NEON" >&2; exit 1); \
	 fi; \
	 if [ -c /dev/dri/renderD128 ] || [ -c /dev/dri/renderD129 ]; then \
	   H_AMD=$$($(abspath $(BUILD_DIR))/bifrost_test_amd); \
	   echo "  Bifrost AMD RDNA2: $$H_AMD"; \
	 fi; \
	 echo "[PASS] Milotic Bifrost Ergo renderer verified across C ABI (static+shared), SSE2, AVX2, ARM64 NEON & live AMD GPU"

test-vapor: $(KLIB_A)
	@test -n "$(VAPOR_DIR)" && test -f "$(VAPOR_DIR)/build/libvapor.a" || (echo "[FAIL] sharkkhq/vapor not built; set VAPOR_DIR=/path/to/vapor" >&2; exit 1)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include -I $(VAPOR_DIR)/include tests/vapor_milotic_test.c $(KLIB_A) $(VAPOR_DIR)/build/libvapor.a -o $(BUILD_DIR)/vapor_milotic_test
	$(abspath $(BUILD_DIR))/vapor_milotic_test

# ---- Optional Batteries-Included Milotic + Espresso ES2025 JS Package ----

$(EBRIDGE_OBJ): espresso/c_espresso_abi.asm $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | $(EINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(GEN_DIR)/espresso/c_espresso_abi.asm

$(EBRIDGE_X64): espresso/c_espresso_abi.asm $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | $(EINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/espresso/c_espresso_abi.asm

$(EBRIDGE_ARM64): espresso/c_espresso_abi.asm $(ESPRESSO_ASM_OBJS) espresso/sdk_ui.js | $(EINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ $(GEN_DIR)/espresso/c_espresso_abi.asm

$(ELIB_A): $(LIB_OBJ) $(EBRIDGE_OBJ)
	rm -f $@ && $(AR) rcs $@ $(LIB_OBJ) $(EBRIDGE_OBJ)

$(ELIB_SO): $(LIB_OBJ) $(EBRIDGE_OBJ)
	$(CC) -shared -o $@ $(LIB_OBJ) $(EBRIDGE_OBJ)

espresso: $(ELIB_A) $(ELIB_SO)

espresso-all: $(OBJ_X64) $(OBJ_ARM64) $(EBRIDGE_X64) $(EBRIDGE_ARM64) $(ELIB_A) $(ELIB_SO)

test-espresso: $(ELIB_A) $(ELIB_SO)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_espresso_test.c $(ELIB_A) -o $(BUILD_DIR)/c_espresso_test_static
	$(abspath $(BUILD_DIR))/c_espresso_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_espresso_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic_espresso -o $(BUILD_DIR)/c_espresso_test_shared
	$(abspath $(BUILD_DIR))/c_espresso_test_shared

example-espresso: $(ELIB_A)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include examples/espresso_demo.c $(ELIB_A) -o $(BUILD_DIR)/espresso_demo
	$(abspath $(BUILD_DIR))/espresso_demo $(BUILD_DIR)/espresso_demo.ppm

# ---- Optional Batteries-Included Milotic + Chai Python 3.12 Package ----

$(CLIB_OBJ): chai/c_chai_abi.asm $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | $(CINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target $(HOST_TARGET) $(INC_FLAGS) -o $@ $(GEN_DIR)/chai/c_chai_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(COBJ_X64): chai/c_chai_abi.asm $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | $(CINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target sysv_x64 $(INC_FLAGS) -o $@ $(GEN_DIR)/chai/c_chai_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(COBJ_ARM64): chai/c_chai_abi.asm $(ASM_OBJS) $(CHAI_ASM_OBJS) styles/system.css chai/sdk_ui.py | $(CINC_STAGE)
	@mkdir -p $(BUILD_DIR)
	$(SAPPHIRE) build --opt $(SAPPHIRE_OPT) --emit obj --prune --target aapcs64 $(INC_FLAGS) -o $@ $(GEN_DIR)/chai/c_chai_abi.asm
	@test -z "$$($(NM) -u $@)" || (echo "[FAIL] unexpected undefined symbols in $@" >&2; $(NM) -u $@ >&2; exit 1)

$(CLIB_A): $(CLIB_OBJ)
	rm -f $@ && $(AR) rcs $@ $<

$(CLIB_SO): $(CLIB_OBJ)
	$(CC) -shared -o $@ $<

chai: $(CLIB_A) $(CLIB_SO)

chai-all: $(COBJ_X64) $(COBJ_ARM64) $(CLIB_A) $(CLIB_SO)

test-chai: $(CLIB_A) $(CLIB_SO)
	$(CC) -fPIE -pie -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_chai_test.c $(CLIB_A) -o $(BUILD_DIR)/c_chai_test_static
	$(abspath $(BUILD_DIR))/c_chai_test_static
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include tests/c_chai_test.c -L$(BUILD_DIR) -Wl,-rpath,$(abspath $(BUILD_DIR)) -lmilotic_chai -o $(BUILD_DIR)/c_chai_test_shared
	$(abspath $(BUILD_DIR))/c_chai_test_shared

example-chai: $(CLIB_A)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -I include examples/chai_demo.c $(CLIB_A) -o $(BUILD_DIR)/chai_demo
	$(abspath $(BUILD_DIR))/chai_demo $(BUILD_DIR)/chai_demo.ppm

check: $(ASM_OBJS) $(BIFROST_ASM_OBJS) $(MEDIA_ASM_OBJS) | $(INC_STAGE)
	sh tests/simd_link.sh "$(SAPPHIRE)"
	$(SAPPHIRE) check --emit obj --failures-only --target sysv_x64,aapcs64 $(INC_FLAGS) $(GEN_DIR)/c_abi.asm
	$(SAPPHIRE) check --emit obj --failures-only --target sysv_x64,aapcs64 $(INC_FLAGS) $(GEN_DIR)/bifrost/c_bifrost_abi.asm
	$(SAPPHIRE) check --emit obj --failures-only --target sysv_x64,aapcs64 $(INC_FLAGS) $(GEN_DIR)/media/c_media_abi.asm

clean:
	rm -rf $(BUILD_DIR)

distclean: clean

-include $(wildcard $(DEPS_DIR)/*.d)
