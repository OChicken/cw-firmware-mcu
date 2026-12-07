// SPDX-License-Identifier: Apache-2.0 or CC0-1.0
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <assert.h>
#include "hal.h"
#define FALCON_N 512
uint8_t sk_f[FALCON_N];
#include "fips202.h"
// #include "randombytes.h"
#define SS_VER SS_VER_1_0
#include "simpleserial.h"

extern uint8_t test_stack(uint8_t* c, uint32_t len);
extern uint8_t test_memory_timing(uint8_t* c, uint32_t len);
extern uint8_t test_fips_sha3(uint8_t* c, uint32_t len);
extern uint8_t test_fips_shake(uint8_t* c, uint32_t len);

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

uint8_t test_str(uint8_t* x, uint32_t len)
{
	char buf[BUFSIZ] = {0};
	memcpy(buf, x, len);
	printf("Hello %s\n", buf);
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

int main(void)
{
	hal_setup();

	simpleserial_init();
	simpleserial_addcmd('0', &test_str);
	simpleserial_addcmd('1', &test_num);
	simpleserial_addcmd('2', &test_cycle);
	simpleserial_addcmd('k', &transit_sk_f);
	simpleserial_addcmd('4', &test_shake256);

	/* hal_led_on(); */
	while(1)
		simpleserial_get();
}
