# Board tests: SimpleSerial 1.0 / 1.2 and PQClean ML-DSA-44 keygen/sign.
#
#   make TESTFILE=ss1p0 SS_VER=SS_VER_1_0 build
#   make TESTFILE=ss1p2 SS_VER=SS_VER_1_2 build
#
# See ss1p0.org and ss1p2.org for the host side.

OPT?=-O3
TARGET?=stm32f4

SRC += $(TESTFILE).c

# PQClean common: fips202 (SHAKE256 test and ML-DSA), deterministic randombytes
CFLAGS += -I PQClean/common
VPATH += PQClean/common PQClean/test/common
SRC += fips202.c notrandombytes.c

# ifneq (,$(filter boardtest test-random,$(TESTFILE)))
#   SRC += randombytes.c
#   SRC += test-hal.c test-fips.c
#   SRC += fips202.c keccakf1600.c
# endif

# PQClean ML-DSA-44 (clean)
MLDSA_DIR = PQClean/crypto_sign/ml-dsa-44/clean
CFLAGS += -I $(MLDSA_DIR)
VPATH += $(MLDSA_DIR)
SRC += $(notdir $(wildcard $(MLDSA_DIR)/*.c))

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
