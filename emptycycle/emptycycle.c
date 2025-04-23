#include "hal.h"
#include "simpleserial.h"

int main(void)
{

    platform_init();
    init_uart();
    trigger_setup();
	simpleserial_init();

    hal_send_str("hello world");

    while(1)
        simpleserial_get();
}
