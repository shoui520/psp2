/*
 * rtt.c - libsa's way out (panic, exit): NBL has nothing to return to, so it shows its
 * console and halts the machine
 */
#include <sys/types.h>

#include "stand.h"
#include "nbl.h"

void
_rtt(void)
{

	console_enable();
	nbl_halt();
}
