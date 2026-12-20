#include "sndx_system.h"

#include <stddef.h>
#include <stdint.h>

typedef struct SndxInstanceState {
	uint8_t m_header[0x34];
	int16_t m_masterVolumeQ14;
} SndxInstanceState;

typedef struct SndxInstancePlayParam {
	unsigned int m_size;
	int m_resourceHandle;
	int m_parentHandle;
	uint8_t m_groupId;
	uint8_t m_priority;
	uint16_t m_flags;
	unsigned int m_userData;
	unsigned int m_index;
} SndxInstancePlayParam;

SndxInstanceState *g_sndxInstanceCtx = NULL;

extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);
extern void sndxEngineFlushState(void);
extern int sndxInstanceStart(const SndxInstancePlayParam *param, int a, int b, int c,
			     unsigned int flags);
extern int sndxInstanceCommand(int handle, int cmd, const float *args, int argCount,
			       const char *cmdName);
extern int sndxResourceFindToneByName(int resourceHandle, const char *name, int *outHandle);
extern int sndxInstanceLogError(int err, const char *file, int line, const char *fmt, ...);

static int sndxEnterApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value + 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

static int sndxLeaveApi(void)
{
	int value;
	unsigned int cur;

	do {
		value = g_sndxApiCounter;
		if (value < 0)
			return -3;
		do {
			cur = __ldrex((unsigned int *)&g_sndxApiCounter);
		} while (cur == (unsigned int)value &&
			 __strex(value - 1, (unsigned int *)&g_sndxApiCounter) != 0);
	} while (cur != (unsigned int)value);
	return 0;
}

int sceSndxInstanceSetMasterVolume(float volume)
{
	float args[1];
	int ret;

	args[0] = volume;
	ret = sndxEnterApi();
	if (ret == 0) {
		float clamped = args[0];
		if (clamped < 0.0f)
			clamped = 0.0f;
		else if (clamped > 1.0f)
			clamped = 1.0f;
		args[0] = clamped;
		g_sndxInstanceCtx->m_masterVolumeQ14 = (int16_t)(int)(clamped * 16384.0f);
		sndxEngineFlushState();
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetMasterVolume", "F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxInstancePlay(int resourceHandle, unsigned int index, unsigned int flags)
{
	struct {
		int resourceHandle;
		unsigned int index;
		unsigned int flags;
	} args;
	int ret;

	args.resourceHandle = resourceHandle;
	args.index = index;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		SndxInstancePlayParam param;
		param.m_size = 24;
		param.m_resourceHandle = args.resourceHandle;
		param.m_parentHandle = -1;
		param.m_groupId = 0xFFu;
		param.m_priority = 0x80u;
		param.m_flags = (uint16_t)flags;
		param.m_userData = 0;
		param.m_index = index;
		ret = sndxInstanceStart(&param, 0, 0, 0, flags);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstancePlay", "H U X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstancePlayByName(int resourceHandle, const char *name, unsigned int flags)
{
	struct {
		int resourceHandle;
		const char *name;
		unsigned int flags;
	} args;
	int ret;

	args.resourceHandle = resourceHandle;
	args.name = name;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		int resolvedHandle = 0;
		int findRet = sndxResourceFindToneByName(args.resourceHandle, name, &resolvedHandle);
		if (findRet >= 0) {
			SndxInstancePlayParam param;
			param.m_size = 24;
			param.m_resourceHandle = resolvedHandle;
			param.m_parentHandle = -1;
			param.m_groupId = 0xFFu;
			param.m_priority = 0x80u;
			param.m_flags = (uint16_t)flags;
			param.m_userData = 0;
			param.m_index = (unsigned int)findRet;
			ret = sndxInstanceStart(&param, 0, 0, 0, flags);
		} else {
			ret = sndxInstanceLogError(
				findRet, "c:/projects/sndx_systems/source/sndx/sndx_instance.c",
				2246, "Unknown sound name (%s)\n", name);
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstancePlayByName", "H T X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstanceDoFade(int handle, float targetVolume, float duration)
{
	struct {
		int handle;
		float targetVolume;
		float duration;
	} args;
	int ret;

	args.handle = handle;
	args.targetVolume = targetVolume;
	args.duration = duration;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[3];
		cmdArgs[0] = 0.0f;
		cmdArgs[1] = targetVolume;
		cmdArgs[2] = duration;
		ret = sndxInstanceCommand(args.handle, 5, cmdArgs, 1, "Fade");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceDoFade", "H F F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}

int sceSndxInstanceSetVolume(int handle, float volume)
{
	struct {
		int handle;
		float volume;
	} args;
	int ret;

	args.handle = handle;
	args.volume = volume;
	ret = sndxEnterApi();
	if (ret == 0) {
		float cmdArgs[1];
		cmdArgs[0] = volume;
		ret = sndxInstanceCommand(args.handle, 10, cmdArgs, 1, "SetVolume");
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxInstanceSetVolume", "H F",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}
