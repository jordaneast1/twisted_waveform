# Which front panel to build:
#   make                   one knob and one button, as on the template's breadboard
#   make PANEL=full        the whole instrument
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

# Library Locations
LIBDAISY_DIR = ../libDaisy
DAISYSP_DIR = ../DaisySP

# The Seed has 128 KB of flash and this uses nearly all of it, so build for size.
OPT = -Os

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile
