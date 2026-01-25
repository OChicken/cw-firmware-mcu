# use with
# make TESTFILE=fpr_smallint_and_FFT_f_one_layer build

OPT?=-O3
TARGET?=stm32f4
SS_VER?=SS_VER_1_0

SRC += $(TESTFILE).c
SRC += aes.c

FIRMWAREPATH = ../../
include $(FIRMWAREPATH)/simpleserial/simpleserial.mk
include $(FIRMWAREPATH)/config.mk
include $(FIRMWAREPATH)/rules.mk
