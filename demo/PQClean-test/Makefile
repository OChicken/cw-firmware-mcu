###############################################################################
#                               basic parameters                              #
###############################################################################

# from cw-firmware-mcu
OPT?=-O3
SS_VER?=SS_VER_1_0
TARGET?=mps2
# TESTFILE ?= $(TEST)_$(SCHEME)_$(IMPLEMENTATION)
EXTRA_CDEFS+=-DSTANDALONE
#EXTRA_CDEFS+=-DUSE_HW_RANDOM

# from PQClean/test/Makefile
# kem or sign
TYPE ?= kem
SCHEME ?= frodokem1344shake
IMPLEMENTATION ?= clean
KAT_RNG=nist
TEST ?= printparams
# default candidates of TEST: printparams, functest, testvectors

# Dir
ROOT=../PQClean
SCHEME_DIR=$(ROOT)/crypto_$(TYPE)/$(SCHEME)/$(IMPLEMENTATION)
COMMON_DIR=$(ROOT)/common
TEST_DIR  =./crypto_$(TYPE)

# Src
SRC += $(TEST_DIR)/$(TEST).c
ifeq ($(TYPE),kem)
  SRC += $(TEST_DIR)/printparams.c
  SRC += $(TEST_DIR)/functest.c
  SRC += $(TEST_DIR)/testvectors.c
  SRC += $(TEST_DIR)/speed.c
  SRC += $(TEST_DIR)/stack.c
endif
SRC += $(ROOT)/test/common/notrandombytes.c
SRC += $(wildcard $(SCHEME_DIR)/*.c)
ASRC += $(wildcard $(SCHEME_DIR)/*.[sS])
# PQClean/test/Makefile line 15
COMMON_FILES=$(COMMON_DIR)/aes.c $(COMMON_DIR)/sha2.c $(COMMON_DIR)/fips202.c $(COMMON_DIR)/nistseedexpander.c $(COMMON_DIR)/sp800-185.c
SRC += $(COMMON_FILES)

# Use hardware random number generator if requested
ifeq ($(TARGET),stm32f4)
  ifneq (,$(findstring -DUSE_HW_RANDOM,$(EXTRA_CDEFS)))
    SRC := $(filter-out $(ROOT)/test/common/notrandombytes.c, $(SRC))
    SRC += test/common/randombytes.c
  endif
endif

# change to your actual path
FIRMWAREPATH = ../..
include $(FIRMWAREPATH)/simpleserial/simpleserial.mk
include $(FIRMWAREPATH)/tracewhisperer/tracewhisperer.mk
include $(FIRMWAREPATH)/config.mk
include $(FIRMWAREPATH)/rules.mk
