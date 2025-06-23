# SPDX-License-Identifier: Apache-2.0 or CC0-1.0

FIRMWAREPATH=$(HOME)/sca/cw-firmware-mcu

include config.mk
include hal/hal.mk
include rules.mk

all: $(BUILD)/lib$(TARGET).a

all: lib$(TARGET).a
