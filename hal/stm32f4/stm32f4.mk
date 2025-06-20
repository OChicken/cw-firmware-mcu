VPATH += $(HALPATH)/stm32f4 $(HALPATH)/driver/stm32f4/Src
SRC +=  stm32f4_hal.c \
	stm32f4_sysmem.c \
	stm32f4xx_hal_rng.c \
	stm32f4xx_hal_cryp.c \
	stm32f4xx_hal_gpio.c \
	stm32f4xx_hal_rcc.c \
	stm32f4xx_hal_rcc_ex.c \
	stm32f4xx_hal_uart.c

ASRC += stm32f4_startup.S

MCU_FLAGS = -mcpu=cortex-m4

CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
OBJDUMP = arm-none-eabi-objdump
SIZE = arm-none-eabi-size
AR = arm-none-eabi-ar rcs
NM = arm-none-eabi-nm

#Output Format = Binary for this target
FORMAT = binary

#FPUUSE=AAAAA
ifeq ($(FPUUSE),)
  CFLAGS += -mthumb -mfloat-abi=soft -fmessage-length=0 -ffunction-sections
  CPPFLAGS += -mthumb -mfloat-abi=soft -fmessage-length=0 -ffunction-sections
  ASFLAGS += -mthumb -mfloat-abi=soft -fmessage-length=0 -ffunction-sections
else
  CDEFS += -DSTM32F4FPU
  CFLAGS += -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fmessage-length=0 -ffunction-sections
  CPPFLAGS += -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fmessage-length=0 -ffunction-sections
  ASFLAGS += -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fmessage-length=0 -ffunction-sections
endif


CDEFS += -DSTM32F415RGTx -DSTM32F4 -DSTM32 -DDEBUG -DSTM32F415xx
CPPDEFS += -DSTM32F415RGTx -DSTM32F4 -DSTM32 -DDEBUG

ifeq ($(MCU_CLK), INT)
  CFLAGS += -DUSE_INTERNAL_CLK
endif

ifeq ($(STM32F4_WLCSP), 1)
  CFLAGS += -DSTM32F4_WLCSP
endif

LDSCRIPT = $(HALPATH)/stm32f4/LinkerScript.ld
