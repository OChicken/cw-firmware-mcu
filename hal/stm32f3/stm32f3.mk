# SPDX-License-Identifier: Apache-2.0 or CC0-1.0

CFLAGS  += -I$(FIRMWAREPATH)/hal/cmsis-device-f3/Include/

# taken verbatim from ST
SRC_ST := stm32f3xx_hal_cortex.c \
          stm32f3xx_hal_gpio.c
$(foreach f,$(SRC_ST),$(eval vpath $(f) $(ST_DRV)/Src))

# modified by the CW team
SRC_CW := stm32f3xx_hal.c \
          stm32f3xx_hal_rcc.c \
          stm32f3xx_hal_uart.c
$(foreach f,$(SRC_CW),$(eval vpath $(f) $(CW_DRV)/Src))

SRC += stm32f3_hal.c stm32f3_sysmem.c $(SRC_ST) $(SRC_CW)

ASRC += stm32f3_startup.S
LDSCRIPT = stm32f3.ld

MCU_FLAGS = -mcpu=cortex-m4

ifeq ($(MCU_CLK), INT)
  CFLAGS += -DUSE_INTERNAL_CLK
endif

#Output Format = Binary for this target
FORMAT = binary

COMMON_FLAGS = -mthumb -fmessage-length=0 -ffunction-sections
FLOAT_FLAGS = -mfloat-abi=soft
CFLAGS   += $(COMMON_FLAGS) $(FLOAT_FLAGS)
CPPFLAGS += $(COMMON_FLAGS) $(FLOAT_FLAGS)
ASFLAGS  += $(COMMON_FLAGS) $(FLOAT_FLAGS)

CDEFS += -DSTM32F303x8 -DSTM32F3 -DSTM32 -DDEBUG
CPPDEFS += -DSTM32F303x8 -DSTM32F3 -DSTM32 -DDEBUG
