# Makefile to build WASM and simulator JS.

# Build upon the codal_port code.
CODAL_PORT = $(abspath ../lib/micropython-microbit-v2/src/codal_port)
CODAL_APP = $(abspath ../lib/micropython-microbit-v2/src/codal_app)

MICROPY_ROM_TEXT_COMPRESSION ?= 1
FROZEN_MANIFEST ?= $(CODAL_PORT)/manifest.py

include ../lib/micropython-microbit-v2/lib/micropython/py/mkenv.mk
-include mpconfigport.mk

# QSTR definitions (must come before including py.mk).
QSTR_DEFS = $(CODAL_PORT)/qstrdefsport.h

# Include py core make definitions.
include $(TOP)/py/py.mk
include $(TOP)/extmod/extmod.mk

# The micropython-lib submodule is not needed by this project, but the MicroPython
# build system requires it if FROZEN_MANIFEST is set (which it is below).  To avoid
# needing to check out the micropython-lib submodule, point MPY_LIB_DIR to a dummy
# location that has a README.md file.
MPY_LIB_DIR = $(TOP)

CC = emcc
LD = emcc

MP_VER_FILE = $(HEADER_BUILD)/mpversion.h
MBIT_VER_FILE = $(HEADER_BUILD)/microbitversion.h

LOCAL_LIB_DIR = ../lib/micropython-microbit-v2/lib

INC += -I.
INC += -I$(CODAL_PORT)
INC += -I$(CODAL_APP)
INC += -I$(LOCAL_LIB_DIR)
INC += -I$(TOP)
INC += -I$(BUILD)

# Compiler settings.
CWARN += -Wall -Wpointer-arith -Wuninitialized -Wno-array-bounds
CFLAGS += $(INC) $(CWARN) -std=c99 -funsigned-char $(CFLAGS_MOD) $(CFLAGS_ARCH) $(COPT) $(CFLAGS_EXTRA)

# MicroPython indexes pointers with negated unsigned values, e.g.
# sp[-MP_OBJ_ITER_BUF_NSLOTS + 1] in py/vm.c, relying on the address
# wrapping. Without this clang assumes it cannot wrap and folds the index into
# the Wasm memory offset, which doesn't, so the access always traps.
CFLAGS += -fwrapv-pointer

# Debugging/Optimization
ifdef DEBUG
COPT += -O3
else
COPT += -O3 -DNDEBUG
endif

# Always compile with DWARF so firmware-debug can be linked from the same
# objects. It only reaches the output when linking with -g, so firmware.wasm is
# unaffected. The prefix map gives sources a stable path to substitute in
# DevTools, whichever machine built them.
CFLAGS += -g -fdebug-prefix-map=$(abspath ..)=/simulator

# Browser floor for both firmware.js and the esbuild bundles. Safari 14.1
# matches the Python Editor's floor and is the oldest Emscripten 6.0.6 can
# target; later Emscripten releases require Safari 15. Chrome and Firefox are
# Emscripten's own floors.
JSFLAGS += -s MIN_SAFARI_VERSION=140100
ESBUILD_TARGET = chrome85,firefox79,safari14.1

# Keep function names so stack traces in error reports are readable. Costs
# roughly 10 KB compressed.
JSFLAGS += --profiling-funcs

# emcc doesn't see COPT when linking. Without an -O flag here it links at -O0,
# which skips Binaryen's optimizations (including after ASYNCIFY) and enables
# assertions in production.
JSFLAGS += -O3

# MicroPython's C recursion (printing nested containers, the compiler) uses
# this stack; Emscripten's 64 KB default is too small. MICROPY_STACK_CHECK
# stops it well short of this size, see main.c.
JSFLAGS += -s STACK_SIZE=1MB

JSFLAGS += -s ASYNCIFY
# We can hit lower values due to user stack use. See stack_size.py example.
JSFLAGS += -s ASYNCIFY_STACK_SIZE=262144
JSFLAGS += -s EXIT_RUNTIME
JSFLAGS += -s MODULARIZE=1
JSFLAGS += -s EXPORT_NAME=createModule
JSFLAGS += -s EXPORTED_FUNCTIONS="['_mp_js_main','_microbit_hal_audio_ready_callback','_microbit_hal_audio_speech_ready_callback','_microbit_hal_gesture_callback','_microbit_hal_level_detector_callback','_microbit_radio_rx_buffer','_mp_js_force_stop','_mp_js_request_stop']"
JSFLAGS += -s EXPORTED_RUNTIME_METHODS="['ccall', 'cwrap', 'HEAPU8']" --js-library jshal.js

ifdef DEBUG
JSFLAGS += -g
endif

# firmware-debug is only loaded with the debugWasm flag. DevTools fetches the
# separate DWARF file relative to the Wasm URL, which needs compileStreaming
# (see compileWasm), so source-level debugging is unavailable in Safari 14.
# Linking with -g limits Binaryen's optimizations, so this binary differs from
# firmware.wasm beyond the debug info.
DEBUG_JSFLAGS = -g -gseparate-dwarf=$(BUILD)/firmware-debug.dwarf.wasm -s ASSERTIONS=2

SRC_C += \
	drv_radio.c \
	microbitfs.c \
	microbithal_js.c \
	main.c \
	mphalport.c \
	modmachine.c \

SRC_C += $(addprefix $(CODAL_PORT)/, \
	drv_display.c \
	drv_image.c \
	drv_softtimer.c \
	drv_system.c \
	help.c \
	iters.c \
	microbit_accelerometer.c \
	microbit_button.c \
	microbit_compass.c \
	microbit_display.c \
	microbit_i2c.c \
	microbit_image.c \
	microbit_constimage.c \
	microbit_microphone.c \
	microbit_pin.c \
	microbit_pinaudio.c \
	microbit_pinmode.c \
	microbit_sound.c \
	microbit_soundeffect.c \
	microbit_soundevent.c \
	microbit_speaker.c \
	microbit_spi.c \
	microbit_uart.c \
	modantigravity.c \
	modaudio.c \
	modlog.c \
	modlove.c \
	modmachine.c \
	modmicrobit.c \
	modmusic.c \
	modmusictunes.c \
	modos.c \
	modpower.c \
	modradio.c \
	modspeech.c \
	modthis.c \
	mphalport.c \
	)

SRC_C += \
	shared/readline/readline.c \
	shared/runtime/interrupt_char.c \
	shared/runtime/pyexec.c \
	shared/runtime/stdout_helpers.c \
	$(abspath $(LOCAL_LIB_DIR)/sam/main.c) \
	$(abspath $(LOCAL_LIB_DIR)/sam/reciter.c) \
	$(abspath $(LOCAL_LIB_DIR)/sam/render.c) \
	$(abspath $(LOCAL_LIB_DIR)/sam/sam.c) \
	$(abspath $(LOCAL_LIB_DIR)/sam/debug.c) \

SRC_O += \
	lib/utils/gchelper_thumb2.o \

OBJ = $(PY_O)
OBJ += $(addprefix $(BUILD)/, $(SRC_C:.c=.o))
OBJ += $(addprefix $(BUILD)/, $(LIB_SRC_C:.c=.o))

# List of sources for qstr extraction.
SRC_QSTR += $(SRC_C) $(LIB_SRC_C)
# Append any auto-generated sources that are needed by sources listed in.
# SRC_QSTR
SRC_QSTR_AUTO_DEPS +=
QSTR_GLOBAL_REQUIREMENTS += $(MBIT_VER_FILE)

# Top-level rule.
all: $(MBIT_VER_FILE) $(BUILD)/micropython.js

# Rule to build header with micro:bit specific version information.
# Also rebuild MicroPython version header in correct directory to pick up git hash.
$(MBIT_VER_FILE): FORCE
	$(Q)mkdir -p $(HEADER_BUILD)
	(cd $(TOP) && $(PYTHON) py/makeversionhdr.py $(abspath $(MP_VER_FILE)))
	(cd ../lib/micropython-microbit-v2 && $(PYTHON) src/codal_port/make_microbit_version_hdr.py $(abspath $(MBIT_VER_FILE)))

$(BUILD)/micropython.js: $(OBJ) jshal.js simulator-js
	$(ECHO) "LINK $(BUILD)/firmware.js"
	$(Q)emcc $(LDFLAGS) -o $(BUILD)/firmware.js $(OBJ) $(JSFLAGS)
	$(ECHO) "LINK $(BUILD)/firmware-debug.js"
	$(Q)emcc $(LDFLAGS) -o $(BUILD)/firmware-debug.js $(OBJ) $(JSFLAGS) $(DEBUG_JSFLAGS)

simulator-js:
	npx esbuild --target=$(ESBUILD_TARGET) '--define:process.env.STAGE="$(STAGE)"' ./simulator.ts --bundle --outfile=$(BUILD)/simulator.js --loader:.svg=text
	npx esbuild --target=$(ESBUILD_TARGET) --define:process.env.VERSION="$$(node -e 'process.stdout.write(`"` + require("../package.json").version + `"`)')" ./sw.ts --bundle --outfile=$(BUILD)/sw.js

include $(TOP)/py/mkrules.mk

.PHONY: simulator-js