# use with
# make TESTFILE=boardtest SS_VER=SS_VER_1_1 build
# make TARGET=mps2 test-fips

OPT?=-O3
TARGET?=stm32f4

ROOT=boardtest
CFLAGS += -I$(ROOT)/common
VPATH += $(ROOT) $(ROOT)/common

SRC += $(TESTFILE).c

# ifneq (,$(filter boardtest test-random,$(TESTFILE)))
#   SRC += randombytes.c
#   SRC += test-hal.c test-fips.c
#   SRC += fips202.c keccakf1600.c
# endif

# ifneq (,$(filter test-aes,$(TESTFILE)))
#   SRC += aes.c
#   ASRC += aes-keyschedule.S aes-encrypt.S
# endif

# ifneq (,$(filter test-fips,$(TESTFILE)))
#   SRC += fips202.c keccakf1600.c
# endif

FIRMWAREPATH = ..
include $(FIRMWAREPATH)/simpleserial/simpleserial.mk
include $(FIRMWAREPATH)/config.mk
include $(FIRMWAREPATH)/rules.mk

ifeq ($(TARGET), mps2)
boardtest-stack: test-stack-$(TARGET).elf
	$(QEMU) $(QEMUFLAGS) -kernel $<

boardtest-hal: test-hal-$(TARGET).elf
	$(QEMU) $(QEMUFLAGS) -kernel $<

test-aes: build-mps2/test-aes.elf
	$(QEMU) $(QEMUFLAGS) -kernel $<

test-fips: build-mps2/test-fips.elf
	$(QEMU) $(QEMUFLAGS) -kernel $<
endif
