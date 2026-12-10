/*
 * The stream library's session thread: it wakes when signalled, at the latest every second, and
 * polls the open streams with the globals locked (names ours).
 */
#include <kernel/processmgr.h>
#include "ls_globals.h"
#include "ls_session.h"

#define LS_SESSION_THREAD_STACK	0x8000
#define LS_SESSION_POLL_MS	1000

int lsSessionThread(void *arg);

/* Starts the session thread at the priority given. */
int lsSessionStart(int priority)
{
	g_lsGlobals.sessionThreadExit = 0;
	g_lsGlobals.sessionSema = lsSemaCreate(256, "LSSessionSignal");
	if (g_lsGlobals.sessionSema == 0)
		return LS_ERROR_SEMA;
	g_lsGlobals.sessionThread = lsThreadCreate(lsSessionThread, 0, priority, LS_SESSION_THREAD_STACK,
		"LSSessionThread");
	if (g_lsGlobals.sessionThread != 0)
		return 0;
	lsSemaDestroy(&g_lsGlobals.sessionSema);
	return LS_ERROR_THREAD;
}

int lsSessionInit(void)
{
	if (g_lsGlobals.version == 0)
		return 0;
	return lsSessionStart(g_lsGlobals.threadPriority);
}

int lsSessionThread(void *arg)
{
	(void)arg;
	g_lsGlobals.sessionTime = sceKernelGetProcessTimeWide();
	while (!g_lsGlobals.sessionThreadExit) {
		lsSemaWait(g_lsGlobals.sessionSema, LS_SESSION_POLL_MS);
		lsMutexLock(g_lsGlobals.mutex, 0);
		lsSessionPoll();
		lsMutexUnlock(g_lsGlobals.mutex);
	}
	g_lsGlobals.sessionThreadExit = 0;
	return 0;
}
