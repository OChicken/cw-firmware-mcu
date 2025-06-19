# Hey Emacs, this is a -*- makefile -*-
#----------------------------------------------------------------------------
#
# Makefile for ChipWhisperer Victims
#
#----------------------------------------------------------------------------
# On command line:
#
# make all = Make software.
#
# make clean = Clean out built project files.
#
# make program = Download the hex file to the device, using avrdude.
#                Please customize the avrdude settings below first!
#
# make debug = Start either simulavr or avarice as specified for debugging,
#              with avr-gdb or avr-insight as the front end for debugging.
#
# make filename.s = Just compile filename.c into the assembler code only.
#
# make filename.i = Create a preprocessed source file for use in submitting
#                   bug reports to the GCC project.
#
# To rebuild project do "make clean" then "make all".
#----------------------------------------------------------------------------
# Default target.
all: build sizeafter

# Flag to enable verbose output.
VERBOSE ?=

include $(FIRMWAREPATH)/hal/Makefile.hal
include $(FIRMWAREPATH)/config.mk

#============================================================================

$(info PLATFORM: $(PLTNAME))
$(info TARGET: $(TARGET))
$(info SS_VER: $(SS_VER))

# Change the build target to build a HEX file or a library.
build: ldscript elf hex bin eep lss sym
ldscript: $(BUILD)/ldscript.ld
elf: $(BUILD)/$(TARGET).elf
hex: $(BUILD)/$(TARGET).hex
bin: $(BUILD)/$(TARGET).bin
eep: $(BUILD)/$(TARGET).eep
lss: $(BUILD)/$(TARGET).lss
sym: $(BUILD)/$(TARGET).sym
#build: lib

sizeafter:
	@echo Size after:
	@$(SIZE) $(BUILD)/$(TARGET).elf
	@$(SIZE) --target=ihex $(BUILD)/$(TARGET).hex

# Target: clean project.
clean:
	@echo Cleaning project
	@$(foreach suffix, .hex .eep .bin .cof .elf .map .sym .lss, \
		$(RM) $(BUILD)/$(TARGET)$(suffix);)
	@$(RM) $(BUILD)/ldscript.ld
	@$(RM) -r $(BUILD)/$(OBJDIR)

# Listing of phony targets.
.PHONY : all begin sizeafter build elf hex bin eep lss sym clean

$(TARGETS):
	@$(MAKE) build \
	    PLATFORM=$(PLATFORM) \
	    SCHEME=$(word 1,$(subst -, ,$@)) \
	    IMPL=$(word 2,$(subst -, ,$@)) \
	    TEST=$(word 3,$(subst -, ,$@))

platform-family-filter:  # there is only one left: CW308_AURIX
	$(info $(filter-out $(FAMILY_XMEGA), \
		$(filter-out $(FAMILY_RISCV), \
		$(filter-out $(FAMILY_ARM), $(PLATFORM_LIST)))))
