/*
 * DTCPIP-SW core entry point:
 *   - SwMwContentSupportCreate (singleton factory)
 */

#include "sw_engine.h"

SwMwContentSupport::~SwMwContentSupport()
{
}

int g_swContentInterfaceInstance;

extern "C" int *swGetContentInterfaceCopy()
{
	return &g_swContentInterfaceInstance;
}

static SwMutex g_swContentSupportMutex;

/* ---- SwMwContentSupportCreate ---- */

extern "C" int SwMwContentSupportCreate(struct SwMwContentSupport **support)
{
	if (support == NULL)
		return 5;
	SwScopedLock guard;
	guard.lock(g_swContentSupportMutex);
	static SwContentSupport s_instance;
	*support = &s_instance;
	return 0;
}
