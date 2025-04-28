PLATFORM=CWHUSKY
CRYPTO_TARGET=TINYAES128C

TARGET = test-emptycycle
SRC += $(TARGET).c
FIRMWAREPATH = ../.
include $(FIRMWAREPATH)/Makefile.inc

test-hal: SCHEME=test-hal
test-hal: TARGET-PLAT = $(SCHEME)-$(PLATFORM)
test-hal: SRC += test-hal.c
test-hal: all
test-hal-clean: SCHEME=test-hal
test-hal-clean: TARGET-PLAT = $(SCHEME)-$(PLATFORM)
test-hal-clean: clean

$(foreach filename, test-hal test-aes test-keccak,\
	$(eval $(filename): TARGET = $(filename)) \
	$(eval $(filename): SRC += $(filename).c) \
	$(eval $(filename): all) \
	$(eval $(filename)-clean: TARGET = $(filename)) \
	$(eval $(filename)-clean: clean))
