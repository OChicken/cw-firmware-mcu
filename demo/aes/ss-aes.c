/*
    This file is part of the ChipWhisperer Example Targets
    Copyright (C) 2012-2017 NewAE Technology Inc.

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

#include "aes.h"
#include "hal.h"
#include "simpleserial.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

uint8_t set_key(uint8_t* k, uint32_t len)
{
	AES128_ECB_indp_setkey(k);
	for (uint32_t i = 0; i < len; i++)
		printf("%02x", k[i]);
	printf("\n");
	return 0x00;
}

uint8_t get_pt(uint8_t* pt, uint32_t len)
{
	trigger_high();

  #ifdef ADD_JITTER
  for (volatile uint8_t k = 0; k < (*pt & 0x0F); k++);
  #endif

	AES128_ECB_indp_crypto(pt); /* encrypting the data block */
	trigger_low();

	for (uint32_t i = 0; i < len; i++)
		printf("%02x", pt[i]);
	printf("\n");
	return 0x00;
}

int main(void)
{
	hal_setup();

	simpleserial_addcmd('k', set_key);
	simpleserial_addcmd('p', get_pt);
	while(1)
		simpleserial_get();
}
