// simpleserial.h
// Generic module for interpreting SimpleSerial commands

#ifndef SIMPLESERIAL_H
#define SIMPLESERIAL_H

#include <stdint.h>

#define SS_VER_1_0 0x10
#define SS_VER_1_1 0x11
#define SS_VER_1_2 0x12
#define SS_VER_2_0 0x20
#define SS_VER_2_1 0x21

#define SS_VER_MAJOR (SS_VER >> 4)
#define SS_VER_MINOR (SS_VER & 0xF)

#ifndef SS_VER
  #define SS_VER SS_VER_1_0
  #warning "SS_VER undefined! Setting SS_VER=SS_VER_1_0"
#endif

#if SS_VER == SS_VER_1_1
  #error "SS_VER_1_1 is deprecated! Use SS_VER_1_0 instead."
#endif

#define SS_FRAME_BYTE 0x00
#define CW_CRC 0x4D

// Set up the SimpleSerial module
// This prepares any internal commands
void simpleserial_init(void);

// Add a command to the SimpleSerial module
// Args:
// - c:   The character designating this command
// - fp:  A pointer to a callback, which is called after receiving data
//        1.0, 1.2: uint8_t fp(uint8_t *x, uint32_t len)
//        2.1:      uint8_t fp(uint8_t scmd, uint8_t *x, uint32_t len)
// Example: simpleserial_addcmd('p', encrypt_text)
// - 1.0: called with x = 16 bytes after receiving the line
//   p00112233445566778899AABBCCDDEEFF\n
// Notes:
// - At most MAX_SS_CMDS commands; returns 1 if full, otherwise 0
// - Payload limit: 1.0 and 1.2 MAX_SS_LEN (4096) bytes, 2.1 ~249 bytes
// - The callback returns a status code in [0x00, 0xFF]: 1.0 sends it as
//   "zXX\n", 1.2 and 2.1 as an 'e' frame.

#if SS_VER == SS_VER_2_1
int simpleserial_addcmd(char c, uint8_t (*fp)(uint8_t, uint8_t*, uint32_t));
uint8_t check_version(uint8_t scmd, uint8_t *x, uint32_t len);
uint8_t ss_get_commands(uint8_t scmd, uint8_t *x, uint32_t len);
uint8_t ss_get_executable(uint8_t scmd, uint8_t* x, uint32_t len);
uint8_t ss_get_board(uint8_t scmd, uint8_t* x, uint32_t len);
#endif

#if SS_VER == SS_VER_1_0
int simpleserial_addcmd(char c, uint8_t (*fp)(uint8_t*, uint32_t));
uint8_t check_version(uint8_t *x, uint32_t len);
uint8_t ss_get_commands(uint8_t *x, uint32_t len);
uint8_t ss_get_executable(uint8_t *x, uint32_t len);
uint8_t ss_get_board(uint8_t *x, uint32_t len);
#endif

#if SS_VER == SS_VER_1_2
int simpleserial_addcmd(char c, uint8_t (*fp)(uint8_t*, uint32_t));
uint8_t check_version(uint8_t *x, uint32_t len);
uint8_t ss_get_commands(uint8_t *x, uint32_t len);
uint8_t ss_get_executable(uint8_t *x, uint32_t len);
uint8_t ss_get_board(uint8_t *x, uint32_t len);
#endif

// Attempt to process a command
// If a full string is found, the relevant callback function is called
// Might return without calling a callback for several reasons:
// - First character didn't match any known commands
// - One of the characters wasn't in [0-9|A-F|a-f]
// - Data was too short or too long
void simpleserial_get(void);

// Write some data to the serial port
// Prepends the character c to the start of the line
// Example: simpleserial_put('r', 16, ciphertext)
void simpleserial_put(char c, uint32_t len, uint8_t* output);

typedef enum ss_err_cmd {
	SS_ERR_OK,
	SS_ERR_CMD,
	SS_ERR_CRC,
	SS_ERR_TIMEOUT,
    SS_ERR_LEN,
    SS_ERR_FRAME_BYTE
} ss_err_cmd;

#endif // SIMPLESERIAL_H
