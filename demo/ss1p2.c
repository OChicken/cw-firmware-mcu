// SPDX-License-Identifier: Apache-2.0 or CC0-1.0
/*
 * SimpleSerial 1.2 board test.
 *
 * Build:  make TESTFILE=ss1p2 SS_VER=SS_VER_1_2 build
 * Host:   target = cw.target(scope, cw.targets.SimpleSerial2)   # only for its 230400 baud
 *         then plain target.write / target.read, see ss1p2.org
 *
 * SS 1.2 is binary and framed like 2.1, but without scmd and with a 2-byte length:
 *
 *   frame = COBS(cmd | lenL | lenH | data[len] | crc) 00     crc = CRC-8, poly 0x4D
 *
 * Same layout in both directions. After each request the target sends any
 * number of reply frames (simpleserial_put), then always an 'e' frame with
 * the callback's return value (ss_err_cmd).
 *
 * Differences to SS 2.1 (ss2p1.c):
 * - The callback is uint8_t f(uint8_t *x, uint32_t len), as in 1.0.
 * - Up to MAX_SS_LEN = 4096 data bytes per frame (len is 16 bits).
 * - Built in: 'v' returns SS_VER (0x12), 'w' the command chars,
 *   'x' the ELF name, 'y' the board name.
 *
 * Unknown cmd → ack 0x01 (SS_ERR_CMD), bad CRC → 0x02, wrong length → 0x04.
 *
 * ML-DSA-44, exercising long reply frames:
 *   'K'  keygen  → 'r' pk (1312 B), then 'r' sk (2560 B)
 *   'S'  sign    x = sk ∥ msg → 'r' sig (2420 B); msg ≤ 4096 − 2560 = 1536 B
 *        ack 0x04 if x is shorter than sk, 0x10 if signing failed
 */
#include <stdint.h>
#include <string.h>
#include "hal.h"
#include "fips202.h"
#include "api.h"
#define SS_VER SS_VER_1_2
#include "simpleserial.h"

#if SS_VER != SS_VER_1_2
#error "ss1p2.c needs SS_VER=SS_VER_1_2"
#endif

#define MAX_SS_LEN 4096

/* 'h': greet. x = name (ASCII). Reply 'r' = "Hello <name>". */
uint8_t test_str(uint8_t *x, uint32_t len)
{
	static const char hello[] = "Hello ";
	static uint8_t out[MAX_SS_LEN];	  /* static: 4 KB is too much for the stack */
	if (len > sizeof(out) - (sizeof(hello) - 1))
		return SS_ERR_LEN;	      /* name ≤ 4096 − 6 = 4090 bytes */
	memcpy(out, hello, sizeof(hello) - 1);
	memcpy(out + sizeof(hello) - 1, x, len);
	simpleserial_put('r', out, sizeof(hello) - 1 + len);
	return SS_ERR_OK;
}

/* 'n': 32-bit arithmetic on a big-endian int. x = 4 bytes of n, then 1 byte op:
 * 0 → n+1, 1 → n-1, 2 → -n. Reply 'r' = 4 bytes, big-endian. */
uint8_t test_num(uint8_t *x, uint32_t len)
{
	if (len != 5)
		return SS_ERR_LEN;
	int32_t n = (int32_t)((uint32_t)x[0] << 24 | (uint32_t)x[1] << 16 |
			      (uint32_t)x[2] << 8  | (uint32_t)x[3]);
	switch (x[4]) {
	case 0: n += 1; break;
	case 1: n -= 1; break;
	case 2: n = -n; break;
	default: return SS_ERR_CMD;
	}
	uint8_t out[4] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
	simpleserial_put('r', out, 4);
	return SS_ERR_OK;
}

/* 'c': cycle count of a tiny workload, measured with the DWT cycle counter.
 * No input. Reply 'r' = 4 bytes, big-endian. Also raises the trigger around
 * the workload, so a scope capture can be armed on it. */
uint8_t test_cycle(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	volatile uint32_t a = 0x2BAA;
	uint32_t t0, t1;

	trigger_high();
	t0 = HAL_CYCCNT();
	a *= 2;
	t1 = HAL_CYCCNT();
	trigger_low();

	uint32_t d = t1 - t0;
	uint8_t out[4] = {(uint8_t)(d >> 24), (uint8_t)(d >> 16), (uint8_t)(d >> 8), (uint8_t)d};
	simpleserial_put('r', out, 4);
	return SS_ERR_OK;
}

/* 's': SHAKE256(x), 64-byte digest. x = 0 … 4096 bytes. Reply 'r' = 64 bytes. */
uint8_t test_shake256(uint8_t *x, uint32_t len)
{
	uint8_t out[64];
	trigger_high();
	shake256(out, sizeof(out), x, len);
	trigger_low();
	simpleserial_put('r', out, sizeof(out));
	return SS_ERR_OK;
}

/* 'E': echo ('e' is taken by the ack frame). Reply 'r' = x, unchanged. Exercises long frames in both directions. */
uint8_t test_echo(uint8_t *x, uint32_t len)
{
	simpleserial_put('r', x, len);
	return SS_ERR_OK;
}

uint8_t test_led(uint8_t *x, uint32_t len)
{
	int a = (int)x[0];
	switch (a) {
	case 0: change_err_led(0); break;
	case 1: change_err_led(1); break;
	case 2: change_ok_led(0); break;
	case 3: change_ok_led(1); break;
	}
	return SS_ERR_OK;
}

/* ML-DSA-44 *****************************************************************/

/* static: kept off the stack, which ML-DSA itself needs */
static uint8_t pk[PQCLEAN_MLDSA44_CLEAN_CRYPTO_PUBLICKEYBYTES];
static uint8_t sk[PQCLEAN_MLDSA44_CLEAN_CRYPTO_SECRETKEYBYTES];
static uint8_t sig[PQCLEAN_MLDSA44_CLEAN_CRYPTO_BYTES];

uint8_t mldsa_keygen(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	trigger_high();
	PQCLEAN_MLDSA44_CLEAN_crypto_sign_keypair(pk, sk);
	trigger_low();
	simpleserial_put('r', pk, sizeof(pk));
	simpleserial_put('r', sk, sizeof(sk));
	return SS_ERR_OK;
}

uint8_t mldsa_sign(uint8_t *x, uint32_t len)
{
	size_t siglen;
	if (len < sizeof(sk))
		return SS_ERR_LEN;
	memcpy(sk, x, sizeof(sk));
	trigger_high();
	if (PQCLEAN_MLDSA44_CLEAN_crypto_sign_signature(sig, &siglen,
			x + sizeof(sk), len - sizeof(sk), sk) != 0)
		return 0x10;
	trigger_low();
	simpleserial_put('r', sig, siglen);
	return SS_ERR_OK;
}

int main(void)
{
	hal_setup();
	trigger_setup();

	simpleserial_init();  /* adds 'v', 'w', 'x', 'y' */
	simpleserial_addcmd('0', test_str);
	simpleserial_addcmd('1', test_num);
	simpleserial_addcmd('2', test_cycle);
	simpleserial_addcmd('3', test_shake256);
	simpleserial_addcmd('4', test_led);
	simpleserial_addcmd('E', test_echo);
	simpleserial_addcmd('K', mldsa_keygen);
	simpleserial_addcmd('S', mldsa_sign);

	while (1)
		simpleserial_get();
}
