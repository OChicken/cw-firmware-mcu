// SPDX-License-Identifier: Apache-2.0 or CC0-1.0
/*
 * SimpleSerial 1.0 board test.
 *
 * Build:  make TESTFILE=ss1p0 SS_VER=SS_VER_1_0 build
 * Host:   see ss1p0.org
 *
 * One ASCII line per request: <cmd><data as hex>\n. The callback prints its
 * reply with printf(), any length, then the firmware closes with "zXX\n",
 * XX = the callback's return value. Up to MAX_SS_LEN = 4096 data bytes per line.
 *
 *   '0'  "Hello <x>"
 *   '1'  x as a big-endian int, ≤ 4 bytes
 *   '2'  cycle count of a tiny workload
 *   'k'  Falcon f: echo the first and last 64 bytes
 *   '4'  SHAKE256(x[0..127]), 64 bytes
 *   'K'  ML-DSA-44 keygen  → pk hex line (1312 B), sk hex line (2560 B)
 *   'S'  ML-DSA-44 sign    x = sk ∥ msg → sig hex line (2420 B)
 *        z01: x shorter than sk, z02: signing failed
 *
 * 'K' and 'S' exercise long printouts: up to 5120 hex chars on one line.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <assert.h>
#include "hal.h"
#include "fips202.h"
#include "api.h"
#include "simpleserial.h"

#if SS_VER != SS_VER_1_0
#error "ss1p0.c needs SS_VER=SS_VER_1_0"
#endif

#define FALCON_N 512
uint8_t sk_f[FALCON_N];

#define WORDSIZ 4

int32_t get_int(uint8_t *x, uint32_t len)
{
	assert(len <= WORDSIZ);
	uint32_t n = 0;
	uint32_t i = 0;
	for (i = 0; i < len; i++)
		n += x[len - i - 1] << (i * 8);
	return (int32_t)n;
}

/* print straight from x: a copy into char buf[BUFSIZ] (1024 in newlib)
 * overflows the stack for names longer than 1023 bytes */
uint8_t test_str(uint8_t* x, uint32_t len)
{
	printf("Hello %.*s\n", (int)len, (const char *)x);
	return 0;
}

uint8_t test_num(uint8_t* x, uint32_t len)
{
	int num = get_int(x, len);
	printf("%d\n", num);
	return 0;
}

/* timely send the data to the host */
uint8_t test_cycle(__attribute__((unused)) uint8_t* c,
		   __attribute__((unused)) uint32_t len)
{
	uint32_t t0, t1;
	volatile unsigned a = 0x2BAA;

	t0 = HAL_CYCCNT();
	/* Do something */
	a *= 2;
	t1 = HAL_CYCCNT();
	printf("Cycles: %" PRIu32 "\n", t1 - t0);
	return 0;
}

uint8_t transit_sk_f(uint8_t* x, uint32_t len) {
    memset(sk_f, 0, FALCON_N);
    memcpy(sk_f, x, len);
    for (int i = 0; i < 64; i++)
	    printf("%02x", sk_f[i]);
    printf("\n");
    for (int i = 64; i > 0; i--)
        printf("%02x", sk_f[len-i]);
    printf("\n");
    return 0;
}

uint8_t test_shake256(uint8_t *x, uint32_t len)
{
	uint32_t inlen = 128;
	uint32_t outlen = 64;
	uint8_t out[outlen];
	shake256(out, outlen, x, inlen);
	for (uint32_t i = 0; i < outlen; i++)
		printf("%02x", out[i]);
	printf("\n");
	return 0;
}

/* ML-DSA-44 *****************************************************************/

/* static: kept off the stack, which ML-DSA itself needs */
static uint8_t pk[PQCLEAN_MLDSA44_CLEAN_CRYPTO_PUBLICKEYBYTES];
static uint8_t sk[PQCLEAN_MLDSA44_CLEAN_CRYPTO_SECRETKEYBYTES];
static uint8_t sig[PQCLEAN_MLDSA44_CLEAN_CRYPTO_BYTES];

static void print_hex(const uint8_t *x, size_t len)
{
	for (size_t i = 0; i < len; i++)
		printf("%02x", x[i]);
	printf("\n");
}

uint8_t mldsa_keygen(__attribute__((unused)) uint8_t *x,
		     __attribute__((unused)) uint32_t len)
{
	PQCLEAN_MLDSA44_CLEAN_crypto_sign_keypair(pk, sk);
	print_hex(pk, sizeof(pk));
	print_hex(sk, sizeof(sk));
	return 0x00;
}

uint8_t mldsa_sign(uint8_t *x, uint32_t len)
{
	size_t siglen;
	if (len < sizeof(sk))
		return 0x01;
	memcpy(sk, x, sizeof(sk));
	if (PQCLEAN_MLDSA44_CLEAN_crypto_sign_signature(sig, &siglen,
			x + sizeof(sk), len - sizeof(sk), sk) != 0)
		return 0x02;
	print_hex(sig, siglen);
	return 0x00;
}

int main(void)
{
	hal_setup();

	simpleserial_init();  /* adds 'v', 'w', 'x', 'y' */
	simpleserial_addcmd('0', &test_str);
	simpleserial_addcmd('1', &test_num);
	simpleserial_addcmd('2', &test_cycle);
	simpleserial_addcmd('k', &transit_sk_f);
	simpleserial_addcmd('4', &test_shake256);
	simpleserial_addcmd('K', &mldsa_keygen);
	simpleserial_addcmd('S', &mldsa_sign);

	while(1)
		simpleserial_get();
}
