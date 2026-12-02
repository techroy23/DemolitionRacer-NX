.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
DEVKITPRO ?= C:/devkitPro
ifneq ($(filter MSYS% MINGW% CYGWIN%,$(shell uname -s)),)
DEVKITPRO := $(shell cygpath -am '$(DEVKITPRO)')
endif
export DEVKITPRO
ROOT := ../..
BUILD ?= $(ROOT)/_build/evidence/anisotropic-filter-probe/review-fixes/switch-build
NAME := AnisotropicFilterProbe
BINARY := $(BUILD)/$(NAME)
PYTHON ?= python
CC := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-gcc
CXX := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-g++
LIBNX := $(DEVKITPRO)/libnx
PORTLIBS := $(DEVKITPRO)/portlibs/switch
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
INCLUDES := -I"$(ROOT)/tests" -I"$(ROOT)/replay" -I"$(ROOT)/src/platform/switch" -I"$(BUILD)" -isystem "$(LIBNX)/include" -isystem "$(PORTLIBS)/include"
CFLAGS := $(ARCH) -D__SWITCH__ -O2 -g -pipe -std=gnu11 -Wall -Wextra -Werror -fstack-usage -ffunction-sections -fdata-sections -MMD -MP
OBJECTS := $(BUILD)/main.o $(BUILD)/anisotropic_filter_probe.o $(BUILD)/race_gpu_mesa.o $(BUILD)/race_gpu_store.o $(BUILD)/replay.o $(BUILD)/result_report.o
HEADERS := $(wildcard $(ROOT)/tests/anisotropic_filter_probe*.h) window_contract.h result_report.h
.PHONY: all
all: $(BINARY).nro
$(BUILD):
	mkdir -p "$@"
$(BUILD)/live_raster.inc $(BUILD)/live_scanout.inc &: $(ROOT)/replay/raster.comp $(ROOT)/src/platform/switch/race_gpu_scanout.frag $(ROOT)/tools/embed_race_gpu_shaders.py | $(BUILD)
	$(PYTHON) $(ROOT)/tools/embed_race_gpu_shaders.py "$(BUILD)"
$(BUILD)/main.o: main.c $(HEADERS) Makefile | $(BUILD)
	"$(CC)" $(CFLAGS) $(INCLUDES) -c "$<" -o "$@"
$(BUILD)/anisotropic_filter_probe.o: $(ROOT)/tests/anisotropic_filter_probe.c $(HEADERS) Makefile | $(BUILD)
	"$(CC)" $(CFLAGS) $(INCLUDES) -c "$<" -o "$@"
$(BUILD)/race_gpu_mesa.o: canonical_backend.c $(ROOT)/src/platform/switch/race_gpu_mesa.c result_report.h $(BUILD)/live_raster.inc $(BUILD)/live_scanout.inc Makefile
	"$(CC)" $(CFLAGS) $(INCLUDES) -c "$<" -o "$@"
$(BUILD)/race_gpu_store.o: $(ROOT)/src/platform/switch/race_gpu_store.c Makefile | $(BUILD)
	"$(CC)" $(CFLAGS) $(INCLUDES) -c "$<" -o "$@"
$(BUILD)/replay.o: $(ROOT)/replay/replay.c Makefile | $(BUILD)
	"$(CC)" $(CFLAGS) $(INCLUDES) -c "$<" -o "$@"
$(BUILD)/result_report.o: result_report.c result_report.h Makefile | $(BUILD)
	"$(CC)" $(CFLAGS) $(INCLUDES) -c "$<" -o "$@"
ifneq ($(filter MSYS% MINGW% CYGWIN%,$(shell uname -s)),)
NATIVE_BUILD := $(shell cygpath -am '$(BUILD)')
LINK_ENV := MSYS2_ENV_CONV_EXCL='TMPDIR;TEMP;TMP;DEVKITPRO' TMPDIR="$(NATIVE_BUILD)" TEMP="$(NATIVE_BUILD)" TMP="$(NATIVE_BUILD)"
endif
$(BINARY).elf: $(OBJECTS) Makefile
	$(LINK_ENV) "$(CXX)" $(ARCH) -specs="$(LIBNX)/switch.specs" -Wl,-Map,"$(BINARY).map",--gc-sections -o "$@" $(OBJECTS) -L"$(PORTLIBS)/lib" -L"$(LIBNX)/lib" -lEGL -lGLESv2 -lglapi -ldrm_nouveau -lstdc++ -lnx -lm
$(BINARY).nacp: Makefile | $(BUILD)
	"$(DEVKITPRO)/tools/bin/nacptool" --create "Anisotropic Filter Probe" "An2Kin" "0.1.0" "$@"
$(BINARY).nro: $(BINARY).elf $(BINARY).nacp
	"$(DEVKITPRO)/tools/bin/elf2nro" "$<" "$@" --nacp="$(BINARY).nacp"
-include $(OBJECTS:.o=.d)
