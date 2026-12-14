/*
 * ScePhotoExport (vs0:app/NPXS10023/eboot.bin): entry point, PAF job queue loop, and AppMgr
 * lifecycle/idle-timeout management.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <job/job.h>
#include <thread/thread.h>
#include <std/string.h>
#include "photo_export.h"

struct SceAppMgrAppEvent {
	SceInt32 event;
	SceUID appId;
	SceUInt8 param[56];
};

extern "C" {
int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(SceAppMgrAppEvent *event);
int sceAppMgrGetAppParam(char *param);
int sceAppMgrDestroyAppByAppId(SceUID appId);

extern const char sceProcessName[] = "ScePhotoExport";
extern const char sceUserMainThreadName[] = "ScePhotoExportMain";
extern const int sceUserMainThreadPriority = 0x10000114;
extern const unsigned int sce_process_preload_disabled = 0x01B10000;
extern const unsigned int sceLibcHeapSize = 0x40000;
}

using namespace paf;

namespace {

enum {
	APPMGR_EVENT_ON_QUIT = 0x20000001,
	APPMGR_EVENT_ON_APP_PARAM = 0x20000004,
	PHOTO_EXPORT_JOB_PRIORITY = 0x10000114,
	PHOTO_EXPORT_JOB_STACK = 0x2000,
	PHOTO_EXPORT_POLL_SLEEP_MS = 16,
	PHOTO_EXPORT_IDLE_LIMIT = 0x138
};

struct PhotoExportLoop {
	PhotoExportLoop() : quit(false), pollFunc(NULL), pollArg(NULL) {}

	bool quit;
	void (*pollFunc)(void *);
	void *pollArg;
};

PhotoExportServer *g_server;
PhotoExportLoop *g_loop;
bool g_destroyRequested;
uint32_t g_idleTicks;

void onAppMgrPoll(void *arg)
{
	(void)arg;

	int eventNum = 0;
	sceAppMgrReceiveEventNum(&eventNum);
	if (eventNum > 0) {
		for (int i = 0; i < eventNum; i++) {
			SceAppMgrAppEvent ev;
			sceAppMgrReceiveEvent(&ev);
			if (ev.event == APPMGR_EVENT_ON_QUIT) {
				g_loop->quit = true;
			} else if (ev.event == APPMGR_EVENT_ON_APP_PARAM && !g_destroyRequested) {
				char param[1024] = { 0 };
				if (sceAppMgrGetAppParam(param) == 0)
					param[sizeof(param) - 1] = '\0';
			}
		}
	}

	if (!g_destroyRequested) {
		if (g_server->TryDispatch() != 0 && !g_destroyRequested) {
			sceAppMgrDestroyAppByAppId(-2);
			g_destroyRequested = true;
		}
		if (job::JobQueue::default_queue->NumItems() == 0)
			g_idleTicks++;
		else
			g_idleTicks = 0;
		if (g_idleTicks > PHOTO_EXPORT_IDLE_LIMIT && !g_destroyRequested) {
			sceAppMgrDestroyAppByAppId(-2);
			g_destroyRequested = true;
		}
	}
}

inline __attribute__((always_inline)) bool initServer()
{
	g_server = new PhotoExportServer();
	if (g_server == NULL)
		return false;
	if (g_server->Start() != 0) {
		delete g_server;
		g_server = NULL;
		g_loop = NULL;
		return false;
	}
	g_loop = new PhotoExportLoop();
	return true;
}

int photoExportRun()
{
	if (initServer() && g_server != NULL && g_loop != NULL) {
		g_loop->pollArg = NULL;
		g_loop->pollFunc = onAppMgrPoll;

		job::JobQueue::Option opt;
		opt.numThreads = 1;
		opt.priority = PHOTO_EXPORT_JOB_PRIORITY;
		opt.stackSize = PHOTO_EXPORT_JOB_STACK;
		job::JobQueue::Init(&opt);

		while (!g_loop->quit || job::JobQueue::NumQueues() != 0 ||
		       job::JobQueue::default_queue->NumItems() != 0) {
			job::JobQueue::CheckAllQueues();
			if (g_loop->pollFunc != NULL)
				g_loop->pollFunc(g_loop->pollArg);
			thread::Sleep(PHOTO_EXPORT_POLL_SLEEP_MS);
		}

		job::JobQueue::Exit();
		g_loop->pollFunc = NULL;
		g_loop->pollArg = NULL;
	} else {
		if (!g_destroyRequested) {
			sceAppMgrDestroyAppByAppId(-2);
			g_destroyRequested = true;
		}

		bool waiting = true;
		do {
			int eventNum = 0;
			sceAppMgrReceiveEventNum(&eventNum);
			for (int i = 0; i < eventNum; i++) {
				SceAppMgrAppEvent ev;
				sceAppMgrReceiveEvent(&ev);
				if (ev.event == APPMGR_EVENT_ON_QUIT)
					waiting = false;
			}
		} while (waiting);
	}

	if (g_loop != NULL) {
		delete g_loop;
		g_loop = NULL;
	}
	if (g_server != NULL) {
		g_server->Stop();
		delete g_server;
		g_server = NULL;
	}
	return 0;
}

} /* namespace */

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;
	return photoExportRun();
}
