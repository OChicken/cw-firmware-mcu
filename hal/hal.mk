# SPDX-License-Identifier: Apache-2.0 or CC0-1.0

# Processor frequency (external freq-in)
ifndef F_CPU
F_CPU = 7372800
endif

ifeq ($(DEMO),SECCAN)
	CFLAGS += -DSECCAN
endif

ifeq ($(MCU_CLK), INT)
  CFLAGS += -DUSE_INTERNAL_CLK
endif

ST_DRV := $(FIRMWAREPATH)/$(TARGET)xx-hal-driver
CW_DRV := $(FIRMWAREPATH)/hal/driver/$(TARGET)

VPATH += $(FIRMWAREPATH)/hal
VPATH += $(FIRMWAREPATH)/hal/$(TARGET)

# Default stuff
CFLAGS += -I$(FIRMWAREPATH)/CMSIS_6/CMSIS/Core/Include/
CFLAGS += -I$(FIRMWAREPATH)/hal
CFLAGS += -I$(FIRMWAREPATH)/hal/$(TARGET)
CFLAGS += -I$(ST_DRV)/Inc
CFLAGS += -I$(CW_DRV)/Inc

SRC += hal.c
include $(FIRMWAREPATH)/hal/$(TARGET)/$(TARGET).mk
CDEFS += -DHAL_TYPE=HAL_$(TARGET) -DTARGET=$(TARGET)

#ifneq ($(filter $(PLATFORM), $(FAMILY_ARM)),)
CFLAGS += -DPLATFORM_ARM
LDFLAGS += \
	-Wl,--wrap=_sbrk \
	-Wl,--wrap=_open
#endif
