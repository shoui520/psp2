/*
 * SceNearUtilService (vs0:app/NPXS10032/eboot.bin) entry point and event loop.
 */
#include "near_util_service.h"

#include <scetypes.h>
#include <appmgr.h>
#include <kernel/threadmgr.h>
#include <np/np_manager.h>
#include <sysmodule/sysmodule.h>

extern "C" {
extern const char sceUserMainThreadName[] = "SceNearUtilServiceMain";
extern const char sceProcessName[] = "SceNearUtilService";
int sceAppMgrGetAppParam(char *param);
int sceNpInit(const void *opt, void *reserved);
int sceNpTerm(void);
}

namespace {

static NearUtilServiceServer *s_server = NULL;
static bool s_destroyPending = true;

} /* namespace */

void nearUtilDestroySelfIfNeeded()
{
	if (s_destroyPending) {
		sceAppMgrDestroyAppByName(NULL);
		s_destroyPending = false;
	}
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NP) == 0 &&
	    sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY) == 0 &&
	    sceNpInit(NULL, NULL) >= 0 &&
	    sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH) == 0 &&
	    sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) == 0) {
		s_server = new NearUtilServiceServer();
		if (s_server != NULL && s_server->Start() != 0) {
			delete s_server;
			s_server = NULL;
		}
		if (s_server != NULL) {
			bool running = true;
			do {
				int eventNum = 0;
				sceAppMgrReceiveEventNum(&eventNum);
				if (eventNum > 0) {
					for (int i = 0; i < eventNum; ++i) {
						SceAppMgrAppEvent ev;
						sceAppMgrReceiveEvent(&ev);
						if (ev.eventId == 0x20000001u) {
							running = false;
						} else if (ev.eventId == 0x10000001u || ev.eventId == 0x10000002u) {
							/* activated or deactivated: nothing to do */
						} else if (ev.eventId == 0x20000004u) {
							char param[1024];
							while (sceAppMgrGetAppParam(param) == 0)
								;
						}
					}
				}
				if (s_server->TryDispatch() != 0)
					nearUtilDestroySelfIfNeeded();
				sceKernelDelayThread(20000);
			} while (running);
		} else {
			nearUtilDestroySelfIfNeeded();
			bool waitingQuit = true;
			do {
				int eventNum = 0;
				sceAppMgrReceiveEventNum(&eventNum);
				if (eventNum > 0) {
					for (int i = 0; i < eventNum; ++i) {
						SceAppMgrAppEvent ev;
						sceAppMgrReceiveEvent(&ev);
						if (ev.eventId == 0x20000001u)
							waitingQuit = false;
					}
				}
				sceKernelDelayThread(20000);
			} while (waitingQuit);
		}

		if (s_server != NULL) {
			s_server->Stop();
			delete s_server;
			s_server = NULL;
		}
	}

	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	sceNpTerm();
	sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_UTILITY);
	return sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
}
