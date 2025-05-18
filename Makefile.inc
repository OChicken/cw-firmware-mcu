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


# Add the platform to the output filenames
TARGET-PLAT = $(TARGET)-$(PLATFORM)


#============================================================================

$(info PLATFORM: $(PLTNAME))
$(info TARGET: $(TARGET))

# Change the build target to build a HEX file or a library.
build: ldscript elf hex bin eep lss sym
ldscript: ldscript-$(PLATFORM).ld
elf: $(TARGET-PLAT).elf
hex: $(TARGET-PLAT).hex
bin: $(TARGET-PLAT).bin
eep: $(TARGET-PLAT).eep
lss: $(TARGET-PLAT).lss
sym: $(TARGET-PLAT).sym
#build: lib

sizeafter:
	@echo Size after:
	@$(SIZE) $(TARGET-PLAT).elf
	@$(SIZE) --target=ihex $(TARGET-PLAT).hex

# Target: clean project.
clean:
	@echo Cleaning project:
	$(foreach suffix, .hex .eep .bin .cof .elf .map .sym .lss, \
		$(REMOVE) $(TARGET-PLAT)$(suffix);)
	@rm ldscript-$(PLATFORM).ld
	@rm -rf $(OBJDIR)
	@$(REMOVE) $(SRC:.c=.s)
	@$(REMOVE) $(SRC:.c=.d)
	@$(REMOVE) $(SRC:.c=.i)

# Listing of phony targets.
.PHONY : all begin sizeafter build elf hex bin eep lss sym clean
