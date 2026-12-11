/*
 * The stream library's entry points: its parameters' defaults, initialization and termination.
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_mem.h"

int lsInitParamInit(LsInitParam *param)
{
	if (param == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	sceClibMemset(param, 0, sizeof(*param));
	param->threadPriority = LS_THREAD_PRIORITY_SAME;
	param->version = LS_VERSION;
	param->cacheThreadStackSize = 0x8000;
	param->openTimeoutMs = 4000;
	param->readTimeoutMs = 4000;
	param->keyTimeoutMs = 4000;
	param->connectTimeoutMs = 2000;
	param->resolveTimeoutMs = 4000;
	param->cacheTimeoutMs = 4000;
	param->abortTimeoutMs = 4000;
	param->reloadTimeoutMs = 30000;
	param->reloadPercent = 100;
	param->reloadDelayMs = 400;
	param->targetDurationPercent = 150;
	param->minimumSegments = 5;
	param->stallTimeoutSec = 120;
	param->keyLifetimeSec = 30;
	param->retryDelayMs = 1500;
	param->bufferPercent = 50;
	param->switchUpSegments = 0;
	param->switchUpBuffer = 0;
	param->bandwidthHistory = 0;
	param->switchDownSegments = 0;
	param->seekWindow = 0;
	param->liveEdgeMinutes = 0;
	param->switchIntervalMs = 0;
	param->syncTolerance = 90000;
	param->loadedVariantsMax = 0;
	param->nameLengthMax = 12;
	param->fileSizeMax = 0x80000;
	param->readBufferSize = 4096;
	param->reloadExtraMs = 400;
	param->reloadIntervalMs = 0;
	param->switchUpWait = 0;
	return 0;
}

int lsInitialize(const LsInitParam *param)
{
	int result;

	if (param == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (param->memPlugin == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (lsTableCheck(param->memPlugin, LS_MEM_PLUGIN_SIZE) != 0)
		return LS_ERROR_INVALID_PLUGIN;
	result = lsGlobalsInit(param);
	if (result != 0)
		return result;
	result = lsMemPoolInit();
	if (result != 0 || (result = lsSessionInit()) != 0) {
		lsM3u8Term();
		lsSessionTerm();
		lsGlobalsTerm();
		lsMemPoolTerm();
		return result;
	}
	if (lsM3u8Init(LS_M3U8_BUFFER_SIZE) != 0) {
		lsM3u8Term();
		lsSessionTerm();
		lsGlobalsTerm();
		lsMemPoolTerm();
		return LS_ERROR_NO_RESOURCES;
	}
	if (g_lsGlobals.flags & LS_FLAG_MEDIA_TIMES)
		lsM3u8SetMediaTimes(1);
	if (g_lsGlobals.flags & LS_FLAG_MASTER_TIMES)
		lsM3u8SetMasterTimes(1);
	g_lsGlobals.initialized = 1;
	return 0;
}

/* Runs the sessions once from the caller's thread when there is no session thread. */
int lsPoll(void)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (g_lsGlobals.version != 0)
		return 0;
	return lsSessionPoll();
}

int lsCloseAll(void)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	lsSessionCloseAll();
	return 0;
}

int lsTerminate(void)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	lsSessionCloseAll();
	lsM3u8Term();
	lsSessionTerm();
	lsGlobalsTerm();
	lsMemPoolTerm();
	g_lsGlobals.initialized = 0;
	return 0;
}
