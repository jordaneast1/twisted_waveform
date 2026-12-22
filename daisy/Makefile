# Which front panel to build:
#   make                   one knob and one button, as on the template's breadboard
#   make PANEL=full        the whole instrument
#   make PANEL=eurorack    the eurorack breadboard: muxed knobs, 3 LEDs, OLED
# Add KNOB_DEBUG=1 to print the knob readings over USB serial.
# See README.md for the wiring of each.
PANEL ?= breadboard

# Project Name. Named after the panel so switching between them always relinks.
TARGET = twisted_waveform_$(PANEL)

# Sources
# ../shared holds the DSP that this firmware and the VCV Rack module both use.
SHARED_DIR = ../shared
CPP_SOURCES = twisted_waveform.cpp panel_$(PANEL).cpp
CPP_SOURCES += $(wildcard $(SHARED_DIR)/*.cpp) $(wildcard $(SHARED_DIR)/*/*.cpp)
C_INCLUDES += -I$(SHARED_DIR)

# The eurorack panel's OLED driver and fonts push it about 7 KB past the Seed's
# 128 KB of internal flash, so it runs from SRAM via the Daisy bootloader.
# Flash the bootloader once with "make program-boot", then "make program-dfu"
# as usual (the bootloader's own DFU mode: tap RESET, then BOOT within a moment).
ifeq ($(PANEL),eurorack)
APP_TYPE ?= BOOT_SRAM
LDSCRIPT ?= STM32H750IB_sram_bigdata.lds

# What the OLED shows, shared with the VCV module in ../vcv_eurorack
CPP_SOURCES += ../eurorack_ui/OledScreen.cpp
C_INCLUDES += -I../eurorack_ui
endif

ifdef KNOB_DEBUG
C_DEFS += -DKNOB_DEBUG
endif

# Builds that compile differently get their own object folder, since make can't
# tell that a flag changed: a bootloader app is built with -DBOOT_APP, and
# KNOB_DEBUG adds code to the main loop.
BUILD_NAME = build
ifeq ($(PANEL),eurorack)
BUILD_NAME := $(BUILD_NAME)_eurorack
endif
ifdef KNOB_DEBUG
BUILD_NAME := $(BUILD_NAME)_debug
endif
override BUILD_DIR = $(BUILD_NAME)

# Library Locations
LIBDAISY_DIR = ../libDaisy
DAISYSP_DIR = ../DaisySP

# The Seed has 128 KB of flash and this uses nearly all of it, so build for size.
OPT = -Os

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile
