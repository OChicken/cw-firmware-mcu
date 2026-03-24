#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <string.h>
#include <assert.h>

#include "inner.h"
#define FALCON_N 512
uint8_t sk_f[FALCON_N];

/* experiment settings *******************************************************/
#include "hal.h"
#include "simpleserial.h"
#include "tracewhisperer.h"
#define WORDSIZ 4
// extern uint32_t zv_cycles;

/* BELOW are from sign.c line 36-39, 179-191, resp. **************************/

/*
 * Compute degree N from logarithm 'logn'.
 */
#define MKN(logn)   ((size_t)1 << (logn))

/*
 * Convert an integer polynomial (with small values) into the
 * representation with complex numbers.
 */
static void
smallints_to_fpr(fpr *r, const int8_t *t, unsigned logn) {
    size_t n, u;

    n = MKN(logn);
    for (u = 0; u < n; u ++) {
        r[u] = fpr_of(t[u]);
    }
}

/* ABOVE are from sign.c line 36-39, 179-191, resp. **************************/

/* BELOW are from fft.c, line 34-86 and line 145-247, resp.
 * Attention: in function PQCLEAN_FALCON512_CLEAN_FFT we modified "u < logn" in
 * line 173, to "u < 2", since we only consider the 1st layer. ***************/

/*
 * Rules for complex number macros:
 * --------------------------------
 *
 * Operand order is: destination, source1, source2...
 *
 * Each operand is a real and an imaginary part.
 *
 * All overlaps are allowed.
 */

/*
 * Addition of two complex numbers (d = a + b).
 */
#define FPC_ADD(d_re, d_im, a_re, a_im, b_re, b_im)   do { \
        fpr fpct_re, fpct_im; \
        fpct_re = fpr_add(a_re, b_re); \
        fpct_im = fpr_add(a_im, b_im); \
        (d_re) = fpct_re; \
        (d_im) = fpct_im; \
    } while (0)

/*
 * Subtraction of two complex numbers (d = a - b).
 */
#define FPC_SUB(d_re, d_im, a_re, a_im, b_re, b_im)   do { \
        fpr fpct_re, fpct_im; \
        fpct_re = fpr_sub(a_re, b_re); \
        fpct_im = fpr_sub(a_im, b_im); \
        (d_re) = fpct_re; \
        (d_im) = fpct_im; \
    } while (0)

/*
 * Multplication of two complex numbers (d = a * b).
 */
#define FPC_MUL(d_re, d_im, a_re, a_im, b_re, b_im)   do { \
        fpr fpct_a_re, fpct_a_im; \
        fpr fpct_b_re, fpct_b_im; \
        fpr fpct_d_re, fpct_d_im; \
        fpct_a_re = (a_re); \
        fpct_a_im = (a_im); \
        fpct_b_re = (b_re); \
        fpct_b_im = (b_im); \
        fpct_d_re = fpr_sub( \
                             fpr_mul(fpct_a_re, fpct_b_re), \
                             fpr_mul(fpct_a_im, fpct_b_im)); \
        fpct_d_im = fpr_add( \
                             fpr_mul(fpct_a_re, fpct_b_im), \
                             fpr_mul(fpct_a_im, fpct_b_re)); \
        (d_re) = fpct_d_re; \
        (d_im) = fpct_d_im; \
    } while (0)

/*
 * Let w = exp(i*pi/N); w is a primitive 2N-th root of 1. We define the
 * values w_j = w^(2j+1) for all j from 0 to N-1: these are the roots
 * of X^N+1 in the field of complex numbers. A crucial property is that
 * w_{N-1-j} = conj(w_j) = 1/w_j for all j.
 *
 * FFT representation of a polynomial f (taken modulo X^N+1) is the
 * set of values f(w_j). Since f is real, conj(f(w_j)) = f(conj(w_j)),
 * thus f(w_{N-1-j}) = conj(f(w_j)). We thus store only half the values,
 * for j = 0 to N/2-1; the other half can be recomputed easily when (if)
 * needed. A consequence is that FFT representation has the same size
 * as normal representation: N/2 complex numbers use N real numbers (each
 * complex number is the combination of a real and an imaginary part).
 *
 * We use a specific ordering which makes computations easier. Let rev()
 * be the bit-reversal function over log(N) bits. For j in 0..N/2-1, we
 * store the real and imaginary parts of f(w_j) in slots:
 *
 *    Re(f(w_j)) -> slot rev(j)/2
 *    Im(f(w_j)) -> slot rev(j)/2+N/2
 *
 * (Note that rev(j) is even for j < N/2.)
 */

/* see inner.h */
void
PQCLEAN_FALCON512_CLEAN_FFT(fpr *f, unsigned logn) {
    /*
     * FFT algorithm in bit-reversal order uses the following
     * iterative algorithm:
     *
     *   t = N
     *   for m = 1; m < N; m *= 2:
     *       ht = t/2
     *       for i1 = 0; i1 < m; i1 ++:
     *           j1 = i1 * t
     *           s = GM[m + i1]
     *           for j = j1; j < (j1 + ht); j ++:
     *               x = f[j]
     *               y = s * f[j + ht]
     *               f[j] = x + y
     *               f[j + ht] = x - y
     *       t = ht
     *
     * GM[k] contains w^rev(k) for primitive root w = exp(i*pi/N).
     *
     * In the description above, f[] is supposed to contain complex
     * numbers. In our in-memory representation, the real and
     * imaginary parts of f[k] are in array slots k and k+N/2.
     *
     * We only keep the first half of the complex numbers. We can
     * see that after the first iteration, the first and second halves
     * of the array of complex numbers have separate lives, so we
     * simply ignore the second part.
     */

    unsigned u;
    size_t t, n, hn, m;

    /*
     * First iteration: compute f[j] + i * f[j+N/2] for all j < N/2
     * (because GM[1] = w^rev(1) = w^(N/2) = i).
     * In our chosen representation, this is a no-op: everything is
     * already where it should be.
     */

    /*
     * Subsequent iterations are truncated to use only the first
     * half of values.
     */
    n = (size_t)1 << logn;
    hn = n >> 1;
    t = hn;
    for (u = 1, m = 2; u < 2; u ++) { /* HERE: 'u < logn' => 'u < 2'; rm 'm<<=1' */
        size_t ht, hm, i1, j1;

        ht = t >> 1;
        hm = m >> 1;
        for (i1 = 0, j1 = 0; i1 < hm; i1 ++, j1 += t) {
            size_t j, j2;

            j2 = j1 + ht;
            fpr s_re, s_im;

            s_re = fpr_gm_tab[((m + i1) << 1) + 0];
            s_im = fpr_gm_tab[((m + i1) << 1) + 1];
            for (j = j1; j < j2; j ++) {
                fpr x_re, x_im, y_re, y_im;

                x_re = f[j];
                x_im = f[j + hn];
                y_re = f[j + ht];
                y_im = f[j + ht + hn];
                FPC_MUL(y_re, y_im, y_re, y_im, s_re, s_im);
                FPC_ADD(f[j], f[j + hn],
                        x_re, x_im, y_re, y_im);
                FPC_SUB(f[j + ht], f[j + ht + hn],
                        x_re, x_im, y_re, y_im);
            }
        }
        t = ht;
    }
}

/* ABOVE are from fft.c, line 34-86 and line 145-247, resp.
 * Attention: in function PQCLEAN_FALCON512_CLEAN_FFT we modified "u < logn" in
 * line 173, to "u < 2", since we only consider the 1st layer. ***************/

uint8_t transit_sk_f(uint8_t* x, uint32_t len) {
    memset(sk_f, 0, FALCON_N);
    memcpy(sk_f, x, len);
    for (int i = 0; i < len; i++)
        printf("%02x", sk_f[i]);
    printf("\n");
    return 0;
}

uint8_t check_sk(uint8_t* x, uint32_t len) {
    int i = 0;
    if (x[0] == '0')
        for (i = 0; i < 40; i++)
            printf("%02x", sk_f[i]);
    if (x[0] == '1')
        for (i = 0; i < 40; i++)
            printf("%02x", sk_f[FALCON_N - 40 + i]);
    printf("\n");
}

int32_t get_int(uint8_t *x, uint32_t len)
{
	assert(len <= WORDSIZ);
	uint32_t n = 0;
	uint32_t i = 0;
	for (i = 0; i < len; i++)
		n += x[len - i - 1] << (i * 8);
	return (int32_t)n;
}

uint8_t do_fpr_scaled(uint8_t *x, uint32_t len)
{
	volatile fpr a;
	int num = get_int(x, len);
	trigger_high_pcsamp();
	a = fpr_scaled(num, 0);
	trigger_low_pcsamp();
	return SS_ERR_OK;
}

int main(int argc, char *argv[])
{
	hal_setup();

	simpleserial_addcmd('l', do_fpr_scaled);
	simpleserial_addcmd('k', transit_sk_f);
	simpleserial_addcmd('m', check_sk);

	/* TraceWhisperer settings */
	simpleserial_addcmd('c', set_pcsample_params);
	simpleserial_addcmd('s', setreg);
	simpleserial_addcmd('g', getreg);
	/* simpleserial_addcmd('i', info); */
	enable_trace();

	while (1)
		simpleserial_get();
}
