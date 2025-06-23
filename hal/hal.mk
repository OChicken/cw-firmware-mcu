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

HALPATH = $(FIRMWAREPATH)/hal/$(EXTRAPATH)
HALBASE = $(FIRMWAREPATH)/hal

VPATH += hal
VPATH += hal/$(TARGET)
VPATH += hal/driver/$(TARGET)/Src

  #Default stuff
CFLAGS += -I$(HALPATH)
CFLAGS += -I$(HALBASE)
CFLAGS += -I$(HALPATH)/$(TARGET)
CFLAGS += -I$(HALPATH)/CMSIS/core
CFLAGS += -I$(HALPATH)/CMSIS/device/$(TARGET)
CFLAGS += -I$(HALPATH)/driver/$(TARGET)/Inc

SRC += hal.c
include $(HALPATH)/$(TARGET)/$(TARGET).mk
CDEFS += -DHAL_TYPE=HAL_$(TARGET) -DTARGET=$(TARGET)

#ifneq ($(filter $(PLATFORM), $(FAMILY_ARM)),)
CFLAGS += -DPLATFORM_ARM
LDFLAGS += \
	-Wl,--wrap=_sbrk \
	-Wl,--wrap=_open
#endif
