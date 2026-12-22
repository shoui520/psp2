#include <appmgr.h>
#include <kernel/threadmgr.h>
#include "app.h"
#include "mw_sync.h"
#include "power_tick.h"

using namespace msgmw;

static App *s_app = NULL;

namespace msgmw {

int GetWebApiContext(int index)
{
	return s_app != NULL ? s_app->m_webApiContexts[index] : 0;
}

void AcquirePowerTick()
{
	s_app->m_powerTick->Acquire();
}

void ReleasePowerTick()
{
	s_app->m_powerTick->Release();
}

void SetPowerTickDisabled(int disabled)
{
	s_app->m_powerTick->SetDisabled(disabled);
}

}

int main()
{
	int result = 1;
	int running = 1;

	s_app = new App();
	if (s_app == NULL || s_app->Init() != 0)
		result = -1;

	EventFlag invokeEvent;

	/* for who started the middleware */
	if (invokeEvent.Open("ScePsnMailMiddleInvoke") == 0) {
		invokeEvent.Set(result);
		invokeEvent.Close();
	}

	int elapsed = 0;
	PowerTick *powerTick = s_app->m_powerTick;

	do {
		int count = 0;

		sceAppMgrReceiveEventNum(&count);
		for (int i = 0; i < count; ++i) {
			SceAppMgrAppEvent event;

			sceAppMgrReceiveEvent(&event);
			switch ((int)event.eventId) {
			case 0x10000003:	/* the system resumed */
				s_app->m_powerTick->Reset();
				break;
			case 0x20000001:	/* to quit */
				running = 0;
				break;
			}
		}
		if (elapsed > 128000) {
			elapsed = 0;
			powerTick->Tick();
		}
		elapsed += 16000;
		sceKernelDelayThreadCB(16000);
	} while (running != 0);

	if (s_app != NULL) {
		s_app->Term();
		delete s_app;
		s_app = NULL;
	}
	return 0;
}
