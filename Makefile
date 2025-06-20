TARGET=stm32f4
FIRMWAREPATH=$(HOME)/sca/cw-firmware-mcu

include config.mk
include rules.mk

lib$(TARGET).a: $(OBJ)
	@echo "   AR    $@ $(OBJ)"
	@[ -d $(@D) ] || mkdir -p $(@D)
	@$(AR) $@ $^

all: lib$(TARGET).a
