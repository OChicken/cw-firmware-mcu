// SPDX-License-Identifier: Apache-2.0 or CC0-1.0
/*
 * PQClean crypto_sign over SimpleSerial 1.0: keygen and sign.
 *
 * Build (interactive, i.e. without -DSTANDALONE):
 *   make TYPE=sign TEST=basic SCHEME=ml-dsa-44 IMPLEMENTATION=clean TARGET=stm32f4 build
 *
 * Commands (data is hex, one line per command, every reply ends with "zXX\n"):
 *   'k'  keygen.  no input.
 *        → "<pk hex>\n<sk hex>\n"           (CRYPTO_PUBLICKEYBYTES, CRYPTO_SECRETKEYBYTES)
 *   's'  sign.    input = sk || msg          (sk is the first CRYPTO_SECRETKEYBYTES bytes)
 *        → "<sig hex>\n"                     (siglen ≤ CRYPTO_BYTES)
 *        z01: input shorter than sk, z02: signing failed.
 *
 * SS 1.0 takes at most MAX_SS_LEN (4096) data bytes per line, so for ML-DSA-44
 * the message of 's' can be up to 4096 - 2560 = 1536 bytes.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "api.h"
#include "hal.h"
#include "simpleserial.h"

// https://stackoverflow.com/a/1489985/1711232
#define PASTER(x, y) x##_##y
#define EVALUATOR(x, y) PASTER(x, y)
#define NAMESPACE(fun) EVALUATOR(PQCLEAN_NAMESPACE, fun)

#define CRYPTO_BYTES          NAMESPACE(CRYPTO_BYTES)
#define CRYPTO_PUBLICKEYBYTES NAMESPACE(CRYPTO_PUBLICKEYBYTES)
#define CRYPTO_SECRETKEYBYTES NAMESPACE(CRYPTO_SECRETKEYBYTES)
#define CRYPTO_ALGNAME        NAMESPACE(CRYPTO_ALGNAME)

#define crypto_sign_keypair   NAMESPACE(crypto_sign_keypair)
#define crypto_sign_signature NAMESPACE(crypto_sign_signature)

/* static: kept off the stack, which the scheme itself needs */
static uint8_t pk[CRYPTO_PUBLICKEYBYTES];
static uint8_t sk[CRYPTO_SECRETKEYBYTES];
static uint8_t sig[CRYPTO_BYTES];

static void print_hex(const uint8_t *x, size_t len)
{
	for (size_t i = 0; i < len; i++)
		printf("%02x", x[i]);
	printf("\n");
}

uint8_t keygen(__attribute__((unused)) uint8_t *x,
	       __attribute__((unused)) uint32_t len)
{
	crypto_sign_keypair(pk, sk);
	print_hex(pk, CRYPTO_PUBLICKEYBYTES);
	print_hex(sk, CRYPTO_SECRETKEYBYTES);
	return 0x00;
}

uint8_t sign(uint8_t *x, uint32_t len)
{
	size_t siglen;
	if (len < CRYPTO_SECRETKEYBYTES)
		return 0x01;
	memcpy(sk, x, CRYPTO_SECRETKEYBYTES);
	const uint8_t *m = x + CRYPTO_SECRETKEYBYTES;
	size_t mlen = len - CRYPTO_SECRETKEYBYTES;
	if (crypto_sign_signature(sig, &siglen, m, mlen, sk) != 0)
		return 0x02;
	print_hex(sig, siglen);
	return 0x00;
}

int main(void)
{
	hal_setup();

#ifdef STANDALONE
	static const uint8_t msg[] = "hello";
	size_t siglen;
	printf("%s\n", CRYPTO_ALGNAME);
	crypto_sign_keypair(pk, sk);
	crypto_sign_signature(sig, &siglen, msg, sizeof(msg) - 1, sk);
	printf("siglen = %u\n", (unsigned)siglen);
	printf("z00\n");
#else
	simpleserial_addcmd('k', keygen);
	simpleserial_addcmd('s', sign);
	while (1)
		simpleserial_get();
#endif
}
