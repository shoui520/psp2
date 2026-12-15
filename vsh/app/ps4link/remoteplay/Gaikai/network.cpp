#include "gaikai-player.h"

static unsigned short bindPort;

__attribute__((noinline))
static void SetSocketBindPort(unsigned short port)
{
	bindPort = port;
}

void SetBindPort(unsigned short port)
{
	SetSocketBindPort(port);
}
