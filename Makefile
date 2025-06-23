# SPDX-License-Identifier: Apache-2.0 or CC0-1.0

# Usage
# make TARGET=stm32f4 SS_VER=SS_VER_1_1 all
# make TARGET=stm32f4 SS_VER=SS_VER_2_1 all

include config.mk
include hal/hal.mk
include simpleserial/simpleserial.mk
include rules.mk

all: $(BUILD)/lib$(TARGET).a
