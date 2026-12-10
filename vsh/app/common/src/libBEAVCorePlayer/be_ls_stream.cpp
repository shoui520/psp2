/*
 * BECore's bridge to the stream library.
 */
#include "be_log.h"
#include "be_ls_stream.h"
#include "be_param.h"
#include "ls_globals.h"
#include "ls_plugin.h"

#define BE_LS_LOG_INFO		1

#define BE_LS_INPUT_TIMEOUT_DEFAULT	4000

/* The player parameter holding the library threads' priority, and its default. */
#define BE_PARAM_LS_THREAD_PRIORITY	25
#define BE_LS_THREAD_PRIORITY_DEFAULT	160

/* Option bits the player adds to lsInitialize's defaults; ls_globals.h does not name them. */
#define BE_LS_INIT_FLAGS	0x8081

static SceUInt32 s_openTimeoutMs = BE_LS_INPUT_TIMEOUT_DEFAULT;
static SceUInt32 s_readTimeoutMs = BE_LS_INPUT_TIMEOUT_DEFAULT;

void beLsSetInputTimeout(SceUInt32 openTimeoutMs, SceUInt32 readTimeoutMs)
{
	s_openTimeoutMs = openTimeoutMs;
	s_readTimeoutMs = readTimeoutMs;
}

bool beLsInitialize(void)
{
	LsHttpPluginConfig httpConfig;
	LsInitParam param;
	int threadPriority;
	BeParam *priority;

	beLog(BE_LS_LOG_INFO, "[BECore] Init libLiveStream...\n");
	lsInitParamInit(&param);
	param.memPlugin = &g_lsOsMemPlugin;
	param.threadPlugin = &g_lsOsThreadPlugin;
	param.mutexPlugin = &g_lsOsMutexPlugin;
	param.semaPlugin = &g_lsOsSemaPlugin;
	threadPriority = BE_LS_THREAD_PRIORITY_DEFAULT;
	priority = beParamGet(BE_PARAM_LS_THREAD_PRIORITY);
	if (priority != 0)
		threadPriority = priority->value;
	param.version = LS_VERSION;
	param.threadPriority = threadPriority;
	param.flags |= BE_LS_INIT_FLAGS;
	beLog(BE_LS_LOG_INFO, "[BECore] lsInitialize option flag [%x]\n", param.flags);
	param.openTimeoutMs = s_openTimeoutMs;
	param.readTimeoutMs = s_readTimeoutMs;
	beLog(BE_LS_LOG_INFO, "[BECore] input timeout [open %u ms, read %u ms]\n", param.openTimeoutMs,
		param.readTimeoutMs);
	if (lsInitialize(&param) != 0)
		return false;
	lsHttpPluginInit(&httpConfig.flags);
	if (lsHttpPluginRegister(&httpConfig) != 0)
		return false;
	lsAesPluginRegister();
	return true;
}

int beLsTerminate(void)
{
	lsAesPluginUnregister();
	lsHttpPluginUnregister();
	return lsTerminate();
}
