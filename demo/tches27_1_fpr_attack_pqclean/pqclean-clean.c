#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <string.h>

/* experiment settings *******************************************************/
#include "hal.h"
#include "simpleserial.h"
#include "tracewhisperer.h"

/* Falcon ********************************************************************/

#define FALCON_LOGN 9
#define FALCON_N (1 << FALCON_LOGN)
int8_t sk[FALCON_N];

#include "inner.h"
#include "sign.c"

/* PQCLEAN_FALCON512_CLEAN_FFT is linked from build-$(TARGET)/fft_1layer.c, a copy of
 * PQClean's fft.c with fft_1layer.patch applied ("u < logn" => "u < 2"), so
 * only the 1st layer runs. Build with FFT_FULL=1 for the unmodified fft.c. */

/* SS 1.0 replies with printf, SS 1.2 with 'r' frames (simpleserial_put). */
#if SS_VER == SS_VER_1_2
static void put_u32(uint32_t v)
{
	uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
	simpleserial_put('r', b, 4);
}
#endif

uint8_t recv_sk(uint8_t* x, uint32_t len)
{
	if (len > FALCON_N)
		return SS_ERR_LEN;
	memset(sk, 0, FALCON_N);
	memcpy(sk, x, len);
#if SS_VER == SS_VER_1_2
	/* 'r' = sk[0], sk[1], sk[N-2], sk[N-1] (int8) */
	uint8_t b[4] = {(uint8_t)sk[0], (uint8_t)sk[1], (uint8_t)sk[FALCON_N-2], (uint8_t)sk[FALCON_N-1]};
	simpleserial_put('r', b, 4);
#else
	printf("[%2d, %2d, ..., %2d, %2d]\n",
	       sk[0], sk[1], sk[FALCON_N-2], sk[FALCON_N-1]);
#endif
	return 0;
}

uint8_t do_sign_dyn_trim(uint8_t *x, uint32_t len)
{
	uint32_t t0, t1;
	unsigned logn = FALCON_LOGN;
	fpr b01[FALCON_N];

	trigger_high_pcsamp();
#ifdef TEST_CYCLE
#pragma message "TEST_CYCLE defined"
	t0 = HAL_CYCCNT();
	smallints_to_fpr(b01, sk, logn);
	t1 = HAL_CYCCNT();
#if SS_VER == SS_VER_1_2
	put_u32(t1 - t0);  /* 'r' = smallints_to_fpr cycles, big-endian */
#else
	printf("smallints_to_fpr: %" PRIu32 "\n", t1 - t0);
#endif
	t0 = HAL_CYCCNT();
	PQCLEAN_FALCON512_CLEAN_FFT(b01, logn);
	t1 = HAL_CYCCNT();
#if SS_VER == SS_VER_1_2
	put_u32(t1 - t0);  /* 'r' = PQCLEAN_FALCON512_CLEAN_FFT cycles, big-endian */
#else
	printf("PQCLEAN_FALCON512_CLEAN_FFT: %" PRIu32 "\n", t1 - t0);
#endif
#else
	smallints_to_fpr(b01, sk, logn);
	PQCLEAN_FALCON512_CLEAN_FFT(b01, logn);
#endif
	trigger_low_pcsamp();
	return SS_ERR_OK;
}

int main(int argc, char *argv[])
{
	hal_setup();

	simpleserial_addcmd('k', recv_sk);
	simpleserial_addcmd('p', do_sign_dyn_trim);

	/* TraceWhisperer settings */
	simpleserial_addcmd('c', set_pcsample_params);
	simpleserial_addcmd('s', setreg);
	simpleserial_addcmd('g', getreg);
	/* simpleserial_addcmd('i', info); */
	enable_trace();

	while (1)
		simpleserial_get();
}
