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

//PLATFORM Define Types
#define CW301_AVR      1
#define CW301_XMEGA    2
#define CW303          3
#define CW304          4
#define CW308_MEGARF   8
#define CW308_PIC24FJ  10
#define CW308_SAM4L    11
#define CW308_SI4010   12
#define CW308_MPC5748G 13
#define CW308_STM32F0  14
#define CW308_STM32F1  15
#define CW308_STM32F2  16
#define CW308_STM32F3  17
#define CW308_STM32F4  18
#define CW308_CC2538   19
#define CW308_K24F     20
#define CW308_NRF52840 21
#define CW308_AURIX    22
#define CW308_SAML11   23
#define CW308_EFM32TG11B 24
#define CW308_K82F     25
#define CW308_LPC55S6X 26
#define CW308_PSOC62   27
#define CW308_IMXRT1062 28
#define CW308_FE310    29
#define CW308_EFR32MG21A  30
#define CW308_EFM32GG11  31
#define CW308_STM32L5  32
#define CW308_STM32L4  33
#define CW308_RX65N  34
#define CW308_MPC5676R 35
#define CW308_NEORV32  36
#define CW305_IBEX  37

//HAL_TYPE Define Types
#define HAL_mps2     0
#define HAL_avr      1
#define HAL_xmega    2
#define HAL_pic24f   3
#define HAL_sam4l    4
#define HAL_stm32f0  5
#define HAL_stm32f1  6
#define HAL_stm32f2  7
#define HAL_stm32f3  8
#define HAL_stm32f4  9
#define HAL_cc2538   10
#define HAL_k24f     11
#define HAL_nrf52840 12
#define HAL_stm32f0_nano 13
#define HAL_aurix    14
#define HAL_saml11   15
#define HAL_efm32tg11b 16
#define HAL_k82f     17
#define HAL_lpc55s6x 18
#define HAL_psoc62   19
#define HAL_imxrt1062 20
#define HAL_fe310    21
#define HAL_efr32mg21a 22
#define HAL_efm32gg11 23
#define HAL_stm32l5 24
#define HAL_stm32l4 25
#define HAL_rx65n 26
#define HAL_mpc5676r 27
#define HAL_neorv32  28
#define HAL_sam4s  29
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
