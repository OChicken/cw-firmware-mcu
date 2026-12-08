// simpleserial.c

#include "simpleserial.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hal.h"


#define MAX_SS_CMDS 95  /* the number of printable characters in ASCII */
static int num_commands = 0;

#define MAX_SS_LEN 4096

#if defined(STM32F4)
#define INCCMRAM __attribute__((section(".ccmram")))
#else
#define INCCMRAM
#endif

typedef struct ss_cmd
{
	char c;
#if SS_VER == SS_VER_1_0 || SS_VER == SS_VER_1_2
	uint8_t (*fp)(uint8_t*, uint32_t);
#elif SS_VER == SS_VER_2_1
	uint8_t (*fp)(uint8_t, uint8_t *, uint32_t);
#else
#error ("SS_VER not defined or unsupported version! Close.")
#endif
} ss_cmd;
static ss_cmd commands[MAX_SS_CMDS] INCCMRAM;

// Set up the SimpleSerial module by preparing internal commands
// This just adds the "v" command for now...
void simpleserial_init()
{
	simpleserial_addcmd('v', &check_version);
	simpleserial_addcmd('w', &ss_get_commands);
	simpleserial_addcmd('x', &ss_get_executable);
	simpleserial_addcmd('y', &ss_get_board);
}

#if SS_VER == SS_VER_1_0 || SS_VER == SS_VER_1_2
int simpleserial_addcmd(char c, uint8_t (*fp)(uint8_t*, uint32_t))
#elif SS_VER == SS_VER_2_1
int simpleserial_addcmd(char c, uint8_t (*fp)(uint8_t, uint8_t*, uint32_t))
#else
#error ("SS_VER not defined or unsupported version! Close.")
#endif
{
	if(num_commands >= MAX_SS_CMDS)
		return 1;

	commands[num_commands].c  = c; /* any printable char is sufficient */
	commands[num_commands].fp = fp;
	num_commands++;

	return 0;
}

uint8_t ss_crc(uint8_t *buf, uint32_t len)
{
	unsigned int k = 0;
	uint8_t crc = 0x00;
	while (len--) {
		crc ^= *buf++;
		for (k = 0; k < 8; k++)
			crc = crc & 0x80 ? (crc << 1) ^ CW_CRC: crc << 1;
	}
	return crc;
}

// [B_STUFF, CMD, SCMD, LEN, B_STUFF, DATA..., CRC, TERM]



#if SS_VER == SS_VER_2_1

#define FRAME_BYTE 0x00

uint8_t check_version(uint8_t scmd, uint8_t *x, uint32_t len)
{
	uint8_t ver = SS_VER;
	simpleserial_put('r', 1, &ver);
	return SS_ERR_OK;
}

uint8_t ss_get_commands(uint8_t scmd, uint8_t *x, uint32_t len)
{
	uint8_t cmd_chars[MAX_SS_CMDS];
	for (uint8_t i = 0; i < (num_commands & 0xFF); i++)
		cmd_chars[i] = commands[i].c;
	simpleserial_put('r', num_commands & 0xFF, (void *)cmd_chars);
	return SS_ERR_OK;

}

uint8_t ss_get_executable(uint8_t scmd, uint8_t* x, uint32_t len)
{
	(void) scmd;
	(void) len;
	(void) x;
	const char* elf = hal_executable_name();
	len = strlen(elf);
	memcpy(x, elf, len);
	simpleserial_put('r', len, x);
	return 0;
}

uint8_t ss_get_board(uint8_t scmd, uint8_t* x, uint32_t len)
{
	(void) scmd;
	(void) len;
	(void) x;
	const char* board = hal_board_name();
	len = strlen(board);
	memcpy(x, board, len);
	simpleserial_put('r', len, x);
	return 0;
}

uint8_t stuff_data(uint8_t *buf, uint8_t len)
{
	uint8_t i = 1;
	uint8_t last = 0;
	for (; i < len; i++) {
		if (buf[i] == FRAME_BYTE) {
			buf[last] = i - last;
			last = i;
		}
	}
	return 0x00;
}

uint8_t unstuff_data(uint8_t *buf, uint8_t len)
{
	uint8_t next = buf[0];
	buf[0] = 0x00;
	//len -= 1;
	uint8_t tmp = next;
	while ((next < len) && tmp != 0) {
		tmp = buf[next];
		buf[next] = FRAME_BYTE;
		next += tmp;
	}
	return next;
}

void simpleserial_get(void)
{
	uint8_t data_buf[MAX_SS_LEN];
	uint8_t err = 0;

	for (int i = 0; i < 4; i++) {
		data_buf[i] = getch(); //PTR, cmd, scmd, len
		if (data_buf[i] == FRAME_BYTE) {
			err = SS_ERR_FRAME_BYTE;
			goto ERROR;
		}
	}
	uint8_t next_frame = unstuff_data(data_buf, 4);

	// check for valid command
	uint8_t c = 0;
	for(c = 0; c < num_commands; c++)
	{
		if(commands[c].c == data_buf[1])
			break;
	}

	if (c == num_commands) {
		err = SS_ERR_CMD;
		goto ERROR;
	}

	//check that next frame not beyond end of message
	// account for cmd, scmd, len, data, crc, end of frame
	if ((data_buf[3] + 5) < next_frame) {
		err = SS_ERR_LEN;
		goto ERROR;
	}

	// read in data
	// eq to len + crc + frame end
	int i = 4;
	for (; i < data_buf[3] + 5; i++) {
		data_buf[i] = getch();
		if (data_buf[i] == FRAME_BYTE) {
			err = SS_ERR_FRAME_BYTE;
			goto ERROR;
		}
	}

	//check that final byte is the FRAME_BYTE
	data_buf[i] = getch();
	if (data_buf[i] != FRAME_BYTE) {
		err = SS_ERR_LEN;
		goto ERROR;
	}

	//fully unstuff data now
	unstuff_data(data_buf + next_frame, i - next_frame + 1);

	//calc crc excluding original frame offset and frame end and crc
	uint8_t crc = ss_crc(data_buf+1, i-2);
	if (crc != data_buf[i-1]) {
		err = SS_ERR_CRC;
		goto ERROR;
	}

	err = commands[c].fp(data_buf[2], data_buf+4, data_buf[3]);

ERROR:
	simpleserial_put('e', 0x01, &err);
	return;
}

void simpleserial_put(char c, uint32_t len, uint8_t* output)
{
    if (!output) return;
	uint8_t data_buf[MAX_SS_LEN];
	data_buf[0] = 0x00;
	data_buf[1] = c;
	data_buf[2] = len;
	int i = 0;
	for (; i < len; i++) {
		data_buf[i + 3] = output[i];
	}
	data_buf[i + 3] = ss_crc(data_buf+1, len+2);
	data_buf[i + 4] = 0x00;
	stuff_data(data_buf, i + 5);
	for (int i = 0; i < len + 5; i++) {
		putch(data_buf[i]);
	}
}

#endif



#if SS_VER == SS_VER_1_0

/* '0'..'9', 'A'..'F', 'a'..'f' → 0..15, anything else → -1 */
static int hex_nibble(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	c |= 0x20;                      /* ASCII: 'A'..'F' → 'a'..'f' */
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return -1;
}

static int hex_decode(int len, const char *ascii_buf, uint8_t *data_buf)
{
	for (int i = 0; i < len; i++) {
		int hi = hex_nibble(ascii_buf[2*i]);
		int lo = hex_nibble(ascii_buf[2*i + 1]);
		if ((hi | lo) < 0)
			return 1;
		data_buf[i] = (uint8_t)(hi << 4 | lo);
	}
	return 0;
}

// Callback function for "v" command.
// This can exist in v1.0 as long as we don't actually send back an ack ("z")
uint8_t check_version(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	printf("%d.%d\n", SS_VER_MAJOR, SS_VER_MINOR);
	return SS_ERR_OK;
}

uint8_t ss_get_commands(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
        for (int i = 0; i < num_commands; i++)
                putchar(commands[i].c);
        putchar('\n');
        return SS_ERR_OK;
}

uint8_t ss_get_executable(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
        printf("%s\n", hal_executable_name());
        return SS_ERR_OK;
}

uint8_t ss_get_board(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	printf("%s\n", hal_board_name());
        return SS_ERR_OK;
}

void simpleserial_get(void)
{
	char line_buf[2*MAX_SS_LEN + 2];  /* +2 for cmd and \n */
	uint8_t data_buf[MAX_SS_LEN];
	char c;
	unsigned int len;
	int cmd;

	/* Read entire line at once until \n */
	if (fgets(line_buf, sizeof(line_buf), stdin) == NULL)
		return;  /* Read error or EOF */

	/* Remove trailing newline/carriage return */
	size_t line_len = strlen(line_buf);
	while (line_len > 0 && (line_buf[line_len-1] == '\n' ||
	                        line_buf[line_len-1] == '\r'))
		line_buf[--line_len] = '\0';

	/* Check if we got at least the command character */
	if (line_len < 1)
		return;

	/* Extract command character (first byte) */
	c = line_buf[0];
	line_len--;  /* Skip cmd char */

	/* Find which command we're receiving */
	for (cmd = 0; cmd < num_commands; cmd++)
		if (commands[cmd].c == c)
			break;

	/* If we didn't find a match, give up */
	if (cmd == num_commands)
		return;

	/* Calculate data length (rest of the line after cmd char) */
	len = line_len / 2;  /* /2 for hex pairs */

	/* Decode hex data (skip first character which is the command) */
	if (hex_decode(len, line_buf + 1, data_buf))  /* +1 to skip cmd char */
		return;  /* Decode error */

	/* Callback */
	uint8_t ret = commands[cmd].fp(data_buf, len);
	printf("%c%02x%c", 'z', ret, '\n');
}

#endif



/*
 * SimpleSerial 1.2: binary frames with CRC, 1.x-style callbacks f(x, len).
 *
 *   frame = COBS(cmd | lenL | lenH | data[len] | crc) 00
 *   crc   = CRC-8 (poly 0x4D) over cmd, lenL, lenH, data
 *
 * Both directions use the same layout. After every request the target sends
 * any number of reply frames (simpleserial_put), then always an 'e' frame
 * carrying one ss_err_cmd byte.
 */
#if SS_VER == SS_VER_1_2

uint8_t check_version(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	uint8_t ver = SS_VER;
	simpleserial_put('r', 1, &ver);
	return SS_ERR_OK;
}

uint8_t ss_get_commands(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	uint8_t cmd_chars[MAX_SS_CMDS];
	for (int i = 0; i < num_commands; i++)
		cmd_chars[i] = commands[i].c;
	simpleserial_put('r', num_commands, cmd_chars);
	return SS_ERR_OK;
}

uint8_t ss_get_executable(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	const char *elf = hal_executable_name();
	simpleserial_put('r', strlen(elf), (uint8_t *)elf);
	return SS_ERR_OK;
}

uint8_t ss_get_board(uint8_t *x, uint32_t len)
{
	(void)x; (void)len;
	const char *board = hal_board_name();
	simpleserial_put('r', strlen(board), (uint8_t *)board);
	return SS_ERR_OK;
}

/* In-place COBS decode of buf[0 .. len-1] (no trailing 00). Returns the
 * decoded length, or 0 if a code byte points past the end of the frame.
 * Handles 0xFF codes (254-byte blocks without a zero). */
static uint32_t unstuff_data(uint8_t *buf, uint32_t len)
{
	const uint8_t *src = buf, *end = buf + len;
	uint8_t *dst = buf;
	while (src < end) {
		uint8_t code = *src++;
		if (code == 0 || code - 1 > end - src)
			return 0;               /* malformed */
		for (uint8_t i = 1; i < code; i++)
			*dst++ = *src++;
		if (code != 0xFF && src < end)
			*dst++ = 0x00;
	}
	return (uint32_t)(dst - buf);
}

/* Streaming COBS encoder: one 255-byte block buffer, CRC accumulated on the fly. */
static struct {
	uint8_t buf[255];       /* buf[0] = code byte of the current block */
	uint8_t crc;
} cobs;

static void cobs_flush(void)
{
	for (uint8_t i = 0; i < cobs.buf[0]; i++)
		putch(cobs.buf[i]);
	cobs.buf[0] = 1;
}

static void cobs_send(const uint8_t *p, uint32_t n)
{
	while (n--) {
		uint8_t b = *p++;
		cobs.crc ^= b;
		for (int k = 0; k < 8; k++)
			cobs.crc = cobs.crc & 0x80 ?
				(cobs.crc << 1) ^ CW_CRC : cobs.crc << 1;
		if (b != SS_FRAME_BYTE)
			cobs.buf[cobs.buf[0]++] = b;
		if (b == SS_FRAME_BYTE || cobs.buf[0] == 0xFF)
			cobs_flush();
	}
}

void simpleserial_put(char c, uint32_t len, uint8_t *output)
{
	uint8_t head[3] = {(uint8_t)c, (uint8_t)len, (uint8_t)(len >> 8)};
	cobs.buf[0] = 1;
	cobs.crc = 0;
	cobs_send(head, sizeof(head));
	cobs_send(output, len);
	cobs_send(&cobs.crc, 1);
	cobs_flush();
	putch(SS_FRAME_BYTE);
}

void simpleserial_get(void)
{
	/* encoded frame: 3 header + data + 1 crc, plus one COBS code per 254 bytes */
	static uint8_t buf[MAX_SS_LEN + 4 + (MAX_SS_LEN + 4) / 254 + 1] INCCMRAM;
	uint32_t n = 0, len;
	uint8_t err = SS_ERR_OK, b;
	int c;

	while ((b = getch()) == SS_FRAME_BYTE)   /* skip stray delimiters */
		;
	do {
		if (n == sizeof(buf)) {          /* too long: drain to the delimiter */
			while (getch() != SS_FRAME_BYTE)
				;
			err = SS_ERR_LEN;
			goto ERROR;
		}
		buf[n++] = b;
	} while ((b = getch()) != SS_FRAME_BYTE);

	n = unstuff_data(buf, n);
	if (n < 4) {
		err = SS_ERR_LEN;
		goto ERROR;
	}
	len = buf[1] | (uint32_t)buf[2] << 8;
	if (len > MAX_SS_LEN || n != len + 4) {
		err = SS_ERR_LEN;
		goto ERROR;
	}
	if (ss_crc(buf, len + 3) != buf[len + 3]) {
		err = SS_ERR_CRC;
		goto ERROR;
	}

	for (c = 0; c < num_commands; c++)
		if (commands[c].c == buf[0])
			break;
	if (c == num_commands) {
		err = SS_ERR_CMD;
		goto ERROR;
	}

	err = commands[c].fp(buf + 3, len);

ERROR:
	simpleserial_put('e', 1, &err);
}

#endif
