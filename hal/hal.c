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

#include "hal.h"

__attribute__((weak)) void led_ok(unsigned int status)
{
}

__attribute__((weak)) void led_error(unsigned int status)
{
}

#ifdef PLATFORM_ARM

#if HAL_TYPE != HAL_mps2
void hal_setup(const enum clock_mode clock)
{
	platform_init();
	init_uart();
	trigger_setup();
}
#endif

void hal_send_str(const char *in)
{
	const char *cur = in;
	while (*cur)
		putch(*(cur++));
}

#if HAL_TYPE != HAL_mps2
uint64_t hal_get_time()
{
	return 0; //get_time();
	/* unsigned long long before = SysTick->VAL; */
	/* return FDSA; */
	/*     while (1) { */
	/*         unsigned long long before = overflowcnt; */
	/*         unsigned long long result = (before + 1) * 16777216llu - SysTick->VAL; */
	/*         if (overflowcnt == before) { */
	/*             return result; */
	/*         } */
	/*     } */
}
#endif

void hal_send_unsigned(const char *s, unsigned int c)
{
	int i = 0;
	char outs[11] = { 0 };
	if (c < 10) {
		outs[0] = '0' + c;
	} else {
		for (i = 9; c != 0; c /= 10, i -= 1) {
			unsigned d = c % 10;
			outs[i] = '0' + d;
		}
		i += 1;
	}
	hal_send_str(s);
	hal_send_str(outs + i);
}

void hal_send_unsignedll(const char *s, unsigned long long c)
{
	int i = 0;
	char outs[21] = { 0 };
	if (c < 10) {
		outs[0] = '0' + c;
	} else {
		i = 19;
		while (c != 0) {
			/* Method adapted from ""hackers delight":
			   Creates an approximation of q = (8/10) */
			unsigned long long q = (c >> 1) + (c >> 2);
			q = q + (q >> 4);
			q = q + (q >> 8);
			q = q + (q >> 16);
			q = q + (q >> 32);
			/* Now q = (1/10) */
			q = q >> 3;
			/* Since q contains an error due to the bits shifted
			   out of the value, we only use it to determine the
			   remainder.  */
			unsigned long long r = c - ((q << 3) + (q << 1));
			c = q;
			/* The remainder might be off by 10, so q may be off by 1 */
			if (r > 9) {
				c += 1;
				r -= 10;
			}
			outs[i] = '0' + (unsigned)r;
			i -= 1;
		}
		i += 1;
	}
	hal_send_str(s);
	hal_send_str(outs + i);
}

/* End of BSS is where the heap starts (defined in the linker script) */
extern char end;
static char *heap_end = &end;

void *__wrap__sbrk(int incr)
{
	char *prev_heap_end;

	prev_heap_end = heap_end;
	heap_end += incr;

	return (void *)prev_heap_end;
}

size_t hal_get_stack_size(void)
{
	register char *cur_stack;
	__asm__ volatile("mov %0, sp" : "=r"(cur_stack));
	return cur_stack - heap_end;
}

const uint32_t stackpattern = 0xDEADBEEFlu;

static void *last_sp = NULL;

void hal_spraystack(void)
{
	char *_heap_end = heap_end;
	asm volatile("mov %0, sp\n"
		     ".L%=:\n\t"
		     "str %2, [%1], #4\n\t"
		     "cmp %1, %0\n\t"
		     "blt .L%=\n\t"
		     : "+r"(last_sp), "+r"(_heap_end)
		     : "r"(stackpattern)
		     : "cc", "memory");
}

size_t hal_checkstack(void)
{
	size_t result = 0;
	asm volatile("sub %0, %1, %2\n"
		     ".L%=:\n\t"
		     "ldr ip, [%2], #4\n\t"
		     "cmp ip, %3\n\t"
		     "ite eq\n\t"
		     "subeq %0, #4\n\t"
		     "bne .LE%=\n\t"
		     "cmp %2, %1\n\t"
		     "blt .L%=\n\t"
		     ".LE%=:\n"
		     : "+r"(result)
		     : "r"(last_sp), "r"(heap_end), "r"(stackpattern)
		     : "ip", "cc");
	return result;
}

/* Implement some system calls to shut up the linker warnings */

#include <errno.h>
#undef errno
extern int errno;

int __wrap__open(char *file, int flags, int mode)
{
	(void)file;
	(void)flags;
	(void)mode;
	errno = ENOSYS;
	return -1;
}

int __wrap__close(int fd)
{
	errno = ENOSYS;
	(void)fd;
	return -1;
}

#include <sys/stat.h>

int __wrap__fstat(int fd, struct stat *buf)
{
	(void)fd;
	(void)buf;
	errno = ENOSYS;
	return -1;
}

int __wrap__getpid(void)
{
	errno = ENOSYS;
	return -1;
}

int __wrap__isatty(int file)
{
	(void)file;
	errno = ENOSYS;
	return 0;
}

int __wrap__kill(int pid, int sig)
{
	(void)pid;
	(void)sig;
	errno = ENOSYS;
	return -1;
}

int __wrap__lseek(int fd, int ptr, int dir)
{
	(void)fd;
	(void)ptr;
	(void)dir;
	errno = ENOSYS;
	return -1;
}

int __wrap__read(int fd, char *ptr, int len)
{
	(void)fd;
	(void)ptr;
	(void)len;
	errno = ENOSYS;
	return -1;
}

int __wrap__write(int fd, const char *ptr, int len)
{
	(void)fd;
	(void)ptr;
	(void)len;
	errno = ENOSYS;
	return -1;
}

#endif
