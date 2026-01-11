#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "api.h"
#include "randombytes.h"

#include "hal.h"  // for HAL_CYCCNT

#define NTESTS 1

#include <inttypes.h>

uint32_t hash_cycles = 0;

// https://stackoverflow.com/a/1489985/1711232
#define PASTER(x, y) x##_##y
#define EVALUATOR(x, y) PASTER(x, y)
#define NAMESPACE(fun) EVALUATOR(PQCLEAN_NAMESPACE, fun)

#define CRYPTO_BYTES           NAMESPACE(CRYPTO_BYTES)
#define CRYPTO_PUBLICKEYBYTES  NAMESPACE(CRYPTO_PUBLICKEYBYTES)
#define CRYPTO_SECRETKEYBYTES  NAMESPACE(CRYPTO_SECRETKEYBYTES)
#define CRYPTO_CIPHERTEXTBYTES NAMESPACE(CRYPTO_CIPHERTEXTBYTES)

#define crypto_kem_keypair NAMESPACE(crypto_kem_keypair)
#define crypto_kem_enc NAMESPACE(crypto_kem_enc)
#define crypto_kem_dec NAMESPACE(crypto_kem_dec)

uint8_t speed(uint8_t* x, uint32_t len)
{
    unsigned char key_a[CRYPTO_BYTES] = {0};
    unsigned char key_b[CRYPTO_BYTES];
    unsigned char sk[CRYPTO_SECRETKEYBYTES] = {0};
    unsigned char pk[CRYPTO_PUBLICKEYBYTES] = {0};
    unsigned char ct[CRYPTO_CIPHERTEXTBYTES];
    int i;
    for(i=0;i < NTESTS; i++) {
        uint32_t t0, t1;
        char str[256] = "";

        // Key-pair generation
        t0 = HAL_CYCCNT();
        crypto_kem_keypair(pk, sk);
        t1 = HAL_CYCCNT();
        printf("keypair cycles: %" PRIu32 "\n", t1 - t0);
        fflush(stdout);

        // Encapsulation
        t0 = HAL_CYCCNT();
        crypto_kem_enc(ct, key_a, pk);
        t1 = HAL_CYCCNT();
        printf("encaps cycles: %" PRIu32 "\n", t1 - t0);
        fflush(stdout);

        // Decapsulation
        t0 = HAL_CYCCNT();
        crypto_kem_dec(key_b, ct, sk);
        t1 = HAL_CYCCNT();
        printf("decaps cycles: %" PRIu32 "\n", t1 - t0);
        fflush(stdout);

        if (memcmp(key_a, key_b, CRYPTO_BYTES))
            printf("ERROR KEYS\n");
        else
            printf("OK KEYS\n");
    }
    return 0;
}
