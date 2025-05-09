#include "hal.h"
#include "sendfn.h"

int main(void)
{
	platform_init();
	init_uart();
	trigger_setup();

	unsigned long long t0, t1;
	unsigned a = 1;
	hal_send_str("Hello world\n");
	send_unsigned("Stack Size: ", hal_get_stack_size());
	hal_send_str("\n");
	for (int i = 0; i < 3; i++) {
		t0 = hal_get_time();
		// Do something
		a *= 2;
		t1 = hal_get_time();
		//send_unsignedll("Time taken: ", t1-t0);
		send_unsignedll("t0: ", t0);
		send_unsignedll(" t1: ", t1);
		hal_send_str("\n");
	}
	hal_spraystack();
	hal_send_str("Bye world\n");
	size_t stack = hal_checkstack();
	send_unsigned("stack usage ", stack);
	return 0;
}
