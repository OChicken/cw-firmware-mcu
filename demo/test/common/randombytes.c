#include "randombytes.h"

#if defined (STM32F4) & defined(USE_HW_RANDOM)

#pragma message("Use stm32f4 hardware random")
#include "stm32f4_hal.h"
extern int _randombytes(uint8_t *out, size_t outlen);

int randombytes(uint8_t *out, size_t outlen)
{
    return _randombytes(out, outlen);
}

#endif
