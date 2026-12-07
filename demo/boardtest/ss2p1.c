// SPDX-License-Identifier: Apache-2.0 or CC0-1.0
/*
 * SimpleSerial 2.1 board test.
 *
 * Build:  make TESTFILE=ss2p1 SS_VER=SS_VER_2_1 build
 * Host:   target = cw.target(scope, cw.targets.SimpleSerial2)
 *
 * SS 2.1 is a binary, framed protocol (COBS-stuffed, CRC-checked):
 *
 *   host → target: [cmd, scmd, len, data[len]]   target.simpleserial_write(cmd, data, scmd)
 *   target → host: [cmd, len, data[len]]         simpleserial_put(cmd, len, data)
 *                  then always an 'e' frame      the callback's return value (ss_err_cmd)
 *
 * Differences to SS 1.0 (ss1p0.c):
 * - The callback is uint8_t f(uint8_t cmd, uint8_t scmd, uint8_t len, uint8_t *data).
 *   scmd lets one command character carry several sub-commands.
 * - At most 249 data bytes per frame (len is a uint8_t, MAX_SS_LEN = 256).
 * - Replies go through simpleserial_put(); do NOT printf(), any byte that is not
 *   part of a frame corrupts the stream for the host.
 * - Built in: 'v' returns SS_VER (0x21), 'w' returns the list of command chars.
 *
 * Host side (chipwhisperer.targets.SimpleSerial2):
 *
 *   target.simpleserial_write('h', b'world')        # always scmd = 0 (3rd arg is `end`)
 *   target.simpleserial_read('r', 11)               # → b'Hello world', also eats the 'e' ack
 *
 *   target.send_cmd('n', 1, (41).to_bytes(4, 'big'))   # cmd, scmd, data
 *   target.simpleserial_read('r', 4, ack=False)        # → 40
 *   target.simpleserial_wait_ack()                     # → b'\x00' (SS_ERR_OK)
 *
 * Unknown scmd → ack 0x01 (SS_ERR_CMD), wrong length → 0x04 (SS_ERR_LEN).
 */
#include <stdint.h>
#include <string.h>
#include "hal.h"
#include "fips202.h"
#include "simpleserial.h"

#if SS_VER != SS_VER_2_1
#error "ss2p1.c needs SS_VER=SS_VER_2_1"
#endif

/* 'h': greet. x = name (ASCII). Reply 'r' = "Hello <name>". */
uint8_t test_str(uint8_t cmd, uint8_t scmd, uint8_t *x, uint32_t len)
{
	(void)cmd; (void)scmd;
	static const char hello[] = "Hello ";
	uint8_t out[200];
	if (len > sizeof(out) - (sizeof(hello) - 1))
		return SS_ERR_LEN;
	memcpy(out, hello, sizeof(hello) - 1);
	memcpy(out + sizeof(hello) - 1, x, len);
	simpleserial_put('r', (uint8_t)(sizeof(hello) - 1 + len), out);
	return SS_ERR_OK;
}

/* 'n': 32-bit arithmetic on a big-endian int. data = 4 bytes.
 * scmd selects the operation: 0 → n+1, 1 → n-1, 2 → -n. Reply 'r' = 4 bytes, big-endian. */
uint8_t test_num(uint8_t cmd, uint8_t scmd, uint8_t *x, uint32_t len)
{
	(void)cmd;
	if (len != 4)
		return SS_ERR_LEN;
	int32_t n = (int32_t)((uint32_t)x[0] << 24 | (uint32_t)x[1] << 16 |
			      (uint32_t)x[2] << 8  | (uint32_t)x[3]);
	switch (scmd) {
	case 0: n += 1; break;
	case 1: n -= 1; break;
	case 2: n = -n; break;
	default: return SS_ERR_CMD;
	}
	uint8_t out[4] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
	simpleserial_put('r', 4, out);
	return SS_ERR_OK;
}

/* 'c': cycle count of a tiny workload, measured with the DWT cycle counter.
 * No input. Reply 'r' = 4 bytes, big-endian. Also raises the trigger around
 * the workload, so a scope capture can be armed on it. */
uint8_t test_cycle(uint8_t cmd, uint8_t scmd, uint8_t *x, uint32_t len)
{
	(void)cmd; (void)scmd; (void)len; (void)x;
	volatile uint32_t a = 0x2BAA;
	uint32_t t0, t1;

	trigger_high();
	t0 = HAL_CYCCNT();
	a *= 2;
	t1 = HAL_CYCCNT();
	trigger_low();

	uint32_t d = t1 - t0;
	uint8_t out[4] = {(uint8_t)(d >> 24), (uint8_t)(d >> 16), (uint8_t)(d >> 8), (uint8_t)d};
	simpleserial_put('r', 4, out);
	return SS_ERR_OK;
}

/* 's': SHAKE256(data), 64-byte digest. data = 0 … 249 bytes. Reply 'r' = 64 bytes. */
uint8_t test_shake256(uint8_t cmd, uint8_t scmd, uint8_t *x, uint32_t len)
{
	(void)cmd; (void)scmd;
	uint8_t out[64];
	shake256(out, sizeof(out), x, len);
	simpleserial_put('r', sizeof(out), out);
	return SS_ERR_OK;
}

int main(void)
{
	hal_setup();
	trigger_setup();

	simpleserial_init();                       /* adds 'v' and 'w' */
	simpleserial_addcmd('h', test_str);     /* len is not enforced in 2.1: the frame carries it */
	simpleserial_addcmd('n', test_num);
	simpleserial_addcmd('c', test_cycle);
	simpleserial_addcmd('s', test_shake256);

	while (1)
		simpleserial_get();
}
