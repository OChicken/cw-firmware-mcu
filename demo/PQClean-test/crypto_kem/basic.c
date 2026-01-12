#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hal.h"
#include "simpleserial.h"

extern uint8_t printparams(uint8_t* x, uint32_t len);
extern uint8_t functest(uint8_t* x, uint32_t len);
extern uint8_t testvectors(uint8_t* x, uint32_t len);
extern uint8_t speed(uint8_t* x, uint32_t len);
extern uint8_t stack(uint8_t* x, uint32_t len);

int main()
{
    hal_setup();

#ifdef STANDALONE
    printparams(NULL, 0);
    functest(NULL, 0);
    testvectors(NULL, 0);
    speed(NULL, 0);
    stack(NULL, 0);
    printf("z00\n");
#else
    simpleserial_addcmd('1', printparams);
    simpleserial_addcmd('2', functest);
    simpleserial_addcmd('3', testvectors);
    simpleserial_addcmd('4', speed);
    simpleserial_addcmd('5', stack);
    while(1)
        simpleserial_get();
#endif
}
