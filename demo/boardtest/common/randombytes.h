#ifndef PQCLEAN_RANDOMBYTES_H
#define PQCLEAN_RANDOMBYTES_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#ifdef _WIN32
/* Load size_t on windows */
#include <crtdefs.h>
#else
#include <unistd.h>
#endif /* _WIN32 */

/*
 * Write `n` bytes of high quality random bytes to `buf`
 */
// Sample `xlen` randombytes into `buf`.
// This function assumes that no other thread or interrupt will be interacting
// with the rng peripheral!
#define randombytes     PQCLEAN_randombytes
int randombytes(uint8_t *output, size_t n);

//add randombytes_from_seed   
int randombytes_from_seed(uint8_t *output, uint8_t *seed, size_t in_len, size_t out_len);

#ifdef CW
/* Enable/disable randomness for masks ON/OFF */
#define NO_RANDOM
#endif

extern uint8_t en_rand;

#ifdef NO_RANDOM
uint32_t xorshift128(void);
// Get one 32-bit number.  This function is optimized to be as efficient
// as possible.  If you can, prefer this function over `randombytes`.
// This function assumes that no other thread or interrupt will be interacting
// with the rng peripheral!
#endif
uint32_t randomint(void);

#ifdef __cplusplus
}
#endif

#endif /* PQCLEAN_RANDOMBYTES_H */
