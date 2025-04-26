PLATFORM=CWHUSKY
CRYPTO_TARGET=TINYAES128C

# TARGET = test-hal
# SRC += test-hal.c
FIRMWAREPATH = ../.
include $(FIRMWAREPATH)/Makefile.inc

# test-hal: TARGET = test-hal
# test-hal: SRC += test-hal.c
# test-hal: all

# test-hal-clean: clean

$(foreach filename, test-hal test-aes test-keccak,\
	$(eval $(filename): TARGET = $(filename)) \
	$(eval $(filename): SRC += $(filename).c) \
	$(eval $(filename): all) \
	$(eval $(filename)-clean: TARGET = $(filename)) \
	$(eval $(filename)-clean: clean))
