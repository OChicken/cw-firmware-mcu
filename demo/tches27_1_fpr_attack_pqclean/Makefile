TARGET?=stm32f4
SS_VER?=SS_VER_1_2
TESTFILE?=pqclean-clean
FALCON_N=512

# Root that PQClean is relative to. Make resolves relative paths against the
# directory make runs in, not against this file, so when building from a
# subdir (e.g. O3-soft/ via O3-soft.mk) override ROOT to add a leading "..".
ROOT?=..

# Directory of this Makefile, so $(TESTFILE).c is found when building from a
# subdir such as O3-falcon512/.
FPDIR := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))

FALCON_DIR = $(ROOT)/PQClean/crypto_sign/falcon-$(FALCON_N)/clean

# FFT runs only its first layer by default: fft_1layer.patch is applied to a
# copy of fft.c in $(BUILD)/ (rule below), PQClean/ stays untouched.
# FFT_FULL=1 compiles the original fft.c, all logn layers.
FFT_FULL ?= 0
ifeq ($(FFT_FULL), 1)
  SRC += fpr.c fft.c
else
  SRC += fpr.c fft_1layer.c
endif

CFLAGS += -I$(ROOT)/PQClean/common -I$(FALCON_DIR)/
VPATH += $(FALCON_DIR)/

SRC += $(TESTFILE).c
VPATH += $(FPDIR)

ifeq ($(TEST_CYCLE), 1)
  CFLAGS += -DTEST_CYCLE
endif

FIRMWAREPATH = $(HOME)/sca/cw-firmware-mcu
include $(FIRMWAREPATH)/simpleserial/simpleserial.mk
include $(FIRMWAREPATH)/tracewhisperer/tracewhisperer.mk
include $(FIRMWAREPATH)/config.mk
include $(FIRMWAREPATH)/rules.mk

# Patched copy of fft.c. An explicit rule, because the generated source lives
# in $(BUILD)/, where the %.o: %.c pattern rule (via VPATH) cannot find it
# before it exists.
$(BUILD)/fft_1layer.c: $(FALCON_DIR)/fft.c $(FPDIR)/fft_1layer.patch
	@echo "  PATCH  $@ $<"
	@mkdir -p $(@D)
	@patch -s -o $@ $< $(FPDIR)/fft_1layer.patch

$(OBJDIR)/fft_1layer.o: $(BUILD)/fft_1layer.c | $(OBJDIR)
	@echo "   CC    $@ $<"
	@$(CC) -c $(ALL_CFLAGS) $< -o $@

objdump-scaled:
	arm-none-eabi-objdump \
		--disassemble=PQCLEAN_FALCON$(FALCON_N)_CLEAN_fpr_scaled \
		--no-show-raw-insn \
		build-stm32f4/obj/fpr.o > lss/fpr_scaled.s
	arm-none-eabi-objdump -S \
		--disassemble=PQCLEAN_FALCON$(FALCON_N)_CLEAN_fpr_scaled \
		--no-show-raw-insn \
		build-stm32f4/obj/fpr.o > lss/fpr_scaled.lss
	grep -E PQCLEAN_FALCON$(FALCON_N)_CLEAN_fpr_scaled build-stm32f4/pqclean-clean.sym

objdump-mul:
	arm-none-eabi-objdump \
		--disassemble=PQCLEAN_FALCON$(FALCON_N)_CLEAN_fpr_mul \
		--no-show-raw-insn \
		build-stm32f4/obj/fpr.o > lss/fpr_mul.s
	arm-none-eabi-objdump -S \
		--disassemble=PQCLEAN_FALCON$(FALCON_N)_CLEAN_fpr_mul \
		--no-show-raw-insn \
		build-stm32f4/obj/fpr.o > lss/fpr_mul.lss
	grep -E PQCLEAN_FALCON$(FALCON_N)_CLEAN_fpr_mul build-stm32f4/pqclean-clean.sym
