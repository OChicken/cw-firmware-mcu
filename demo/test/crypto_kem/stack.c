#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "api.h"

#include "hal.h"  // for hal_spraystack and hal_checkstack

/* There are many stack tests:
   - this one
   - ~/pqc/pqm4/mupq/crypto_kem/stack.c  (The current one)
   - ~/pqc/pqc-cwm4/crypto_kem/stack_pqm4_a90a516.c
   - ~/pqc/mkm4/crypto_kem/stack.c */
/* This file is modified based on ~/pqc/pqm4/mupq/crypto_kem/stack.c
   This file adds the current hal settings and rm dead codes. */
/* stack_pqm4_a90a516.c is the old version of
   ~/pqc/pqm4/mupq/crypto_kem/stack.c */
/* ~/pqc/mkm4/crypto_kem/stack.c copied ~/pqc/pqm4/mupq/crypto_kem/stack.c at
   commit a90a516, and add masked settings, so there are little changes. */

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

uint8_t stack(uint8_t* x, uint32_t len) {
    unsigned char key_a[CRYPTO_BYTES], key_b[CRYPTO_BYTES];
    unsigned char pk[CRYPTO_PUBLICKEYBYTES];
    unsigned char sendb[CRYPTO_CIPHERTEXTBYTES];
    unsigned char sk_a[CRYPTO_SECRETKEYBYTES];
    unsigned int stack_key_gen, stack_encaps, stack_decaps;
    char str[128];

    // Alice generates a public key
    hal_spraystack();
    crypto_kem_keypair(pk, sk_a);
    stack_key_gen = hal_checkstack();

    // Bob derives a secret key and creates a response
    hal_spraystack();
    crypto_kem_enc(sendb, key_b, pk);
    stack_encaps = hal_checkstack();

    // Alice uses Bobs response to get her secret key
    hal_spraystack();
    crypto_kem_dec(key_a, sendb, sk_a);
    stack_decaps = hal_checkstack();

    if (memcmp(key_a, key_b, CRYPTO_BYTES)) {
        return -1;
    } else {
        printf("keypair stack usage: %u\n", stack_key_gen);
        printf("encaps stack usage: %u\n", stack_encaps);
        printf("decaps stack usage: %u\n", stack_decaps);
        printf("OK KEYS\n");
        return 0;
    }
}
