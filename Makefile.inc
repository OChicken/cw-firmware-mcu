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
all: begin build sizeafter end

# Flag to enable verbose output.
VERBOSE ?=

ifeq ($(PLATFORM),)
  -include Makefile.platform
  ifeq ($(PLATFORM),)
    PLATFORM=NONE
  else
    ${info using saved PLATFORM '$(PLATFORM)'}
  endif
endif


include $(FIRMWAREPATH)/hal/Makefile.hal
# ifneq ($(MAKECMDGOALS),clean)
include $(FIRMWAREPATH)/simpleserial/Makefile.simpleserial
include $(FIRMWAREPATH)/config.mk

include $(FIRMWAREPATH)/crypto/Makefile.crypto
# endif

#Debug - can be useful to see variables
#${info '$(.VARIABLES)'}

# Add the platform to the output filenames
TARGET-PLAT = $(TARGET)-$(PLATFORM)



#---------------- Linker Options ----------------
#  -Wl,...:     tell GCC to pass this to linker.
#    -Map:      create map file
#    --cref:    add cross reference to  map file
LDFLAGS += -Wl,-Map=$(TARGET-PLAT).map,--cref
LDFLAGS += $(EXTMEMOPTS)
LDFLAGS += $(patsubst %,-L%,$(EXTRALIBDIRS))
LDFLAGS += $(MATH_LIB)
LDFLAGS += $(PRINTF_LIB) $(SCANF_LIB)
#LDFLAGS += -T linker_script.x

#============================================================================


REMOVE = rm -f --

# Combine all necessary flags and optional flags.
# Add target processor to flags.
ALL_CFLAGS = $(MCU_FLAGS) -I. $(CFLAGS)
ALL_ASFLAGS = $(MCU_FLAGS) -I. -x assembler-with-cpp $(ASFLAGS)


LIBNAME=lib$(TARGET-PLAT).a
lib: $(LIBNAME)


begin:
	@echo Welcome to another exciting ChipWhisperer target build!!
	@$(CC) --version

# Change the build target to build a HEX file or a library.
build: elf hex bin eep lss sym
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

end:
	@echo   +--------------------------------------------------------
	@echo   + Built for platform "$(PLTNAME)" with:
	@echo   +      CRYPTO_TARGET  = "$(CRYPTO_TARGET)"
	@echo   +      CRYPTO_OPTIONS = "$(CRYPTO_OPTIONS)"
	@echo   +--------------------------------------------------------



# Create library from object files.
.SECONDARY : $(TARGET-PLAT).a
.PRECIOUS : $(OBJ)
%.a: $(OBJ)
	@echo "   AR    $@ $(OBJDIR)/*.o"
	$(AR) $@ $(OBJ)


# Link: create ELF output file from object files.
.SECONDARY : $(TARGET-PLAT).elf
.PRECIOUS : $(OBJ)
%.elf: $(OBJ)
	@echo "   LD    $@ $(OBJDIR)/*.o $(if $(VERBOSE), $(LDFLAGS),)"
	@$(LD) $(ALL_CFLAGS) $^ --output $@ $(LDFLAGS)

# Compile: create object files from C source files.
$(OBJDIR)/%.o : %.c $(OBJDIR)
	@echo "   CC    $@ $<"
	@$(CC) -c $(ALL_CFLAGS) $< -o $@


# Compile: create object files from C++ source files.
$(OBJDIR)/%.o : %.cpp $(OBJDIR)
	@echo "   CPP   $@ $<"
	@$(CXX) -c $(ALL_CFLAGS) $< -o $@


# Compile: create assembler files from C source files.
%.s : %.c
	$(CC) -S $(ALL_CFLAGS) $< -o $@


# Assemble: create object files from assembler source files.
$(OBJDIR)/%.o : %.S $(OBJDIR)
	@echo "   AS    $@ $<"
	$(CC) -c $(ALL_ASFLAGS) $< -o $@


# Create preprocessed source for use in sending a bug report.
%.i : %.c
	$(CC) -E $(MCU_FLAGS) -I. $(CFLAGS) $< -o $@

# Target: clean project.
clean: TARGET-PLAT = $(TARGET)-$(PLATFORM)
clean:
	@echo Cleaning project:
	$(foreach suffix, .hex .eep .bin .cof .elf .map .sym .lss, \
		$(REMOVE) $(TARGET-PLAT)$(suffix);)
	@$(REMOVE) $(OBJDIR)/*.o
	@$(REMOVE) $(OBJDIR)/*.lst
	@rm -rf $(OBJDIR)
	@$(REMOVE) $(SRC:.c=.s)
	@$(REMOVE) $(SRC:.c=.d)
	@$(REMOVE) $(SRC:.c=.i)

# Listing of phony targets.
.PHONY : all allquick begin finish end sizeafter \
build elf hex bin eep lss sym clean
