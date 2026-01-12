// SPDX-License-Identifier: Apache-2.0 or CC0-1.0
#include "randombytes.h"
#include <string.h>

#if defined(USE_LIBOPENCM3) && (defined(STM32F2) || defined(STM32F4) || defined(STM32L4R5ZI) && !defined(MPS2_AN386))
    //Maybe we do not want to use the hardware RNG for all randomness, but instead only read a seed and then expand that using fips202.
    #pragma message("Real prng from stm32!")
    #include <libopencm3/stm32/rng.h>
        int randombytes(uint8_t *obuf, size_t len)
        {
            union
            {
                unsigned char aschar[4];
                uint32_t asint;
            } random;
        
            while (len > 4)
            {
                random.asint = rng_get_random_blocking();
                *obuf++ = random.aschar[0];
                *obuf++ = random.aschar[1];
                *obuf++ = random.aschar[2];
                *obuf++ = random.aschar[3];
                len -= 4;
            }
            if (len > 0)
            {
                for (random.asint = rng_get_random_blocking(); len > 0; --len)
                {
                    *obuf++ = random.aschar[len - 1];
                }
            }
        
            return 0;
        }
#elif defined(STM32F4) & defined(USE_HW_RANDOM)
#pragma message("Use stm32f4 hardware random")
#include "stm32f4_hal.h"
extern int _randombytes(uint8_t *out, size_t outlen);

int randombytes(uint8_t *out, size_t outlen)
{
    return _randombytes(out, outlen);
}

#elif defined(USE_URANDOM)
#pragma message("Use /dev/urandom")
#include <stdlib.h>  /* abort */
#include <fcntl.h>   /* O_RDONLY */
#include <errno.h>   /* errno */
#include <assert.h>
int randombytes(uint8_t *out, size_t outlen)
{
	/* copy from dilithium/ref/randombytes.c */
	static int fd = -1;
	ssize_t ret;

	while(fd == -1) {
		fd = open("/dev/urandom", O_RDONLY);
		if(fd == -1 && errno == EINTR)
			continue;
		else if(fd == -1)
			abort();
	}

	while(outlen > 0) {
		ret = read(fd, out, outlen);
		if(ret == -1 && errno == EINTR)
			continue;
		else if(ret == -1)
			abort();

		out += ret;
		outlen -= ret;
	}

	assert(ret == outlen);  /* ret should definitely == outlen */
	return 0;
}
#else /* NONRANDOM FALLBACK IMPLEMENTATION */
#warning Using a non-random randombytes
#if defined(GIVEN_SEED)	/* If Given_seed is defined */
        #pragma message("Using the given seed to generate prng!")
        #include "fips202.h"
             int randombytes_from_seed(uint8_t *obuf, uint8_t *seed, size_t in_len, size_t out_len){
                 shake256incctx rng_state;
                 shake256_inc_init(&rng_state);
                 shake256_inc_absorb(&rng_state, seed, in_len);
                /* Prepares for squeeze phase */
                 shake256_inc_finalize(&rng_state);
                 shake256_inc_squeeze(obuf, out_len, &rng_state);
                 shake256_inc_ctx_release(&rng_state);
                 return 0;
             }
#else  /* GIVEN_SEED */

#include <string.h>

static uint32_t seed[32] = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5, 8, 9, 7, 9, 3,
			    2, 3, 8, 4, 6, 2, 6, 4, 3, 3, 8, 3, 2, 7, 9, 5};
static uint32_t in[12];
static uint8_t out_buf[sizeof(uint32_t) * 16];
static int32_t outleft = 0;

#define ROTATE(x, b) (((x) << (b)) | ((x) >> (32 - (b))))
#define MUSH(i, b) x = t[i] += (((x ^ seed[i]) + sum) ^ ROTATE(x, b));

static void surf(uint32_t out[8])
{
	uint32_t t[12];
	uint32_t x;
	uint32_t sum = 0;
	int32_t r;
	int32_t i;
	int32_t loop;

	for (i = 0; i < 12; ++i)
		t[i] = in[i] ^ seed[12 + i];
	for (i = 0; i < 8; ++i)
		out[i] = seed[24 + i];
	x = t[11];
	for (loop = 0; loop < 2; ++loop) {
		for (r = 0; r < 16; ++r) {
			sum += 0x9e3779b9;
			MUSH(0, 5)
				MUSH(1, 7)
				MUSH(2, 9)
				MUSH(3, 13)
				MUSH(4, 5)
				MUSH(5, 7)
				MUSH(6, 9)
				MUSH(7, 13)
				MUSH(8, 5)
				MUSH(9, 7)
				MUSH(10, 9)
				MUSH(11, 13)
				}
		for (i = 0; i < 8; ++i)
			out[i] ^= t[i + 4];
	}
}

void randombytes_regen(void);
void randombytes_regen(void)
{
	uint32_t out[8];
	if (!++in[0])
		if (!++in[1])
			if (!++in[2])
				++in[3];
	surf(out);
	memcpy(out_buf, out, sizeof(out));
	if (!++in[0])
		if (!++in[1])
			if (!++in[2])
				++in[3];
	surf(out);
	memcpy(out_buf + sizeof(out), out, sizeof(out));
	outleft = sizeof(out_buf);
}

int randombytes(uint8_t* buf, size_t xlen)
{
	while (xlen > 0) {
		if (!outleft)
			randombytes_regen();
		*buf = out_buf[--outleft];
		++buf;
		--xlen;
	}
	return 0;
}

#endif	/* GIVEN_SEED */
#endif /* USE_LIBOPENCM3 */

#ifdef NO_RANDOM
// Use fully deterministic randomness, using an insecure PRNG from a fixed
// seed.  This is only meant for debugging purposes.

static struct {
    uint32_t a, b, c, d;
} xorshift128_state = {
    .a = 0x12345678,
    .b = 0xAAAAAAA1,
    .c = 0xAAAAAAA2,
    .d = 0xAAAAAAA3,
};


uint32_t xorshift128(void)
{
	// Algorithm "xor128" from p. 5 of Marsaglia, "Xorshift RNGs"
    // This version is taken from Wikipedia.
	uint32_t t = xorshift128_state.d;

	uint32_t const s = xorshift128_state.a;
	xorshift128_state.d = xorshift128_state.c;
	xorshift128_state.c = xorshift128_state.b;
	xorshift128_state.b = s;

	t ^= t << 11;
	t ^= t >> 8;
    xorshift128_state.a = t ^ s ^ (s >> 19);
    return xorshift128_state.a;
}

uint32_t randomint(void)
{
    uint32_t rand = 0;
    #ifdef NO_RANDOM
    rand = xorshift128();
    /* #else */
    /* rand = trng_get_random_u32(); */
    #endif
    rand &= -(int32_t)en_rand;
    return rand;
}

int randombytes(uint8_t *obuf, size_t len)
{
    uint32_t randombytes_pool = 0;
    uint8_t randombytes_pool_size = 0;

    for (size_t idx = 0; idx < len; idx++) {
        if (randombytes_pool_size == 0) {
            randombytes_pool = randomint();
            randombytes_pool_size = sizeof(randombytes_pool);
        }
        obuf[idx] = randombytes_pool & 0xFF;
        randombytes_pool >>= 8;
        randombytes_pool_size--;
    }
    return 0;
}

#endif /* NO_RANDOM */
