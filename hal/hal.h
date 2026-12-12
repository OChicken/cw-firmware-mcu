/*
    This file is part of the ChipWhisperer Example Targets
    Copyright (C) 2012-2015 NewAE Technology Inc.

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef HAL_H
#define HAL_H
#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

void platform_init(void);  // Setup clock etc
void init_uart(void);  // Setup UART
void trigger_setup(void);  // Setup trigger pin (I/O)
void trigger_low(void);  // Set I/O pin low
void trigger_high(void);  // Set I/O pin high
void putch(char c);  // Send single char, blocking
char getch(void);  // Receive single char, blocking
void change_err_led(unsigned int x);
void change_ok_led(unsigned int x);

//HAL_TYPE Define Types
#define HAL_mps2     0
#define HAL_avr      1
#define HAL_xmega    2
#define HAL_stm32f0  5
#define HAL_stm32f3  8
#define HAL_stm32f4  9
#define HAL_stm32f0_nano 13
#define HAL_ibex  30

#if HAL_TYPE == HAL_mps2
    #include "mps2/CMSDK_CM4.h"
#elif HAL_TYPE == HAL_xmega
    #include <avr/io.h>
    #include <util/delay.h>
    #include "xmega/xmega_hal.h"
    #include "xmega/avr_compiler.h"
#elif HAL_TYPE == HAL_stm32f0
	#include "stm32f0/stm32f0_hal.h"
#elif HAL_TYPE == HAL_stm32f3
	#include "stm32f3/stm32f3_hal.h"
#elif HAL_TYPE == HAL_stm32f4
	#include "stm32f4/stm32f4_hal.h"
#elif HAL_TYPE == HAL_stm32f0_nano
    #include "stm32f0/stm32f0_hal.h"
    void led_error(unsigned int status);
    void led_ok(unsigned int status);
#elif HAL_TYPE == HAL_ibex
    #include "ibex/ibex_hal.h"
#else
    #error "Unsupported HAL Type"
#endif

void led_ok(unsigned int status);
void led_error(unsigned int status);

/**
 * \brief Turn on the LED.
 */
void hal_led_on(void);

/**
 * \brief Turn off the LED.
 */
void hal_led_off(void);

/**
 * \brief Get target board name.
 *
 * \return String with the name
 */
const char* hal_board_name(void);

/**
 * \brief Get executable name.
 *
 * \return String with the name
 */
const char* hal_executable_name(void);

/*****************************************************************************/
/*                   Below are from /pqm4/mupq/common/hal.h                  */
/*****************************************************************************/

enum clock_mode {
    CLOCK_DEFAULT,
    CLOCK_FAST,
    CLOCK_BENCHMARK
};

/* void hal_setup(const enum clock_mode clock); */
void hal_setup();
void hal_send_str(const char* in);
uint32_t hal_get_stack_size(void);
void hal_spraystack(void);
size_t hal_checkstack(void);

#if (HAL_TYPE == HAL_stm32f3) || (HAL_TYPE == HAL_stm32f4)
#define HAL_CYCCNT() (__extension__ ({ \
	__asm__ volatile("" ::: "memory"); \
        uint32_t _t = DWT->CYCCNT; \
        __asm__ volatile("" ::: "memory"); \
        _t; }))
#else
uint64_t HAL_CYCCNT(void);
#endif

#ifdef __cplusplus
}
#endif
#endif	/* HAL_H */
