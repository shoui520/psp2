#include "gaikai-player.h"

const char *gk_name_prefix = "ScePS4LinkGK";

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
