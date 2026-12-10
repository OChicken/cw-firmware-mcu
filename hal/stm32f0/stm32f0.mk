# SPDX-License-Identifier: Apache-2.0 or CC0-1.0

CDEFS   += -DSTM32F071xB -DSTM32F071RBTX -DSTM32F0 -DSTM32 -DDEBUG
CPPDEFS += -DSTM32F071xB -DSTM32F071RBTX -DSTM32F0 -DSTM32 -DDEBUG
CFLAGS  += -I$(FIRMWAREPATH)/hal/cmsis-device-f0/Include/

# taken verbatim from ST
SRC_ST := stm32f0xx_hal_gpio.c \
          stm32f0xx_hal_uart.c
$(foreach f,$(SRC_ST),$(eval vpath $(f) $(ST_DRV)/Src))

# modified by the CW team
SRC_CW := stm32f0xx_hal_rcc.c
$(foreach f,$(SRC_CW),$(eval vpath $(f) $(CW_DRV)/Src))

SRC += stm32f0_hal.c $(SRC_ST) $(SRC_CW)

ASRC += stm32f0_startup.S
LDSCRIPT = stm32f0.ld

MCU_FLAGS = -mcpu=cortex-m0

#Output Format = Binary for this target
FORMAT = binary

COMMON_FLAGS = -mthumb -ffunction-sections

#FPUUSE=AAAAA
$(info +--------------------------------------------------------)
ifeq ($(FPUUSE),)
  $(info + soft float branch)
  FLOAT_FLAGS = -mfloat-abi=soft
else
  $(info + hard float branch)
  CDEFS += -DSTM32F4FPU
  FLOAT_FLAGS = -mfloat-abi=hard -mfpu=fpv4-sp-d16
endif
$(info +--------------------------------------------------------)


CFLAGS +=   $(COMMON_FLAGS) $(FLOAT_FLAGS)
CPPFLAGS += $(COMMON_FLAGS) $(FLOAT_FLAGS)
ASFLAGS +=  $(COMMON_FLAGS) $(FLOAT_FLAGS)

ifeq ($(MCU_CLK), INT)
  CFLAGS += -DUSE_INTERNAL_CLK
endif
