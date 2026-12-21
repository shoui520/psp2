#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "sh_heap.h"

#include "chara.h"
#include "sh_log.h"

extern "C" {
int sceNpTrophyCreateHandle(int *handle);
int sceNpTrophyDestroyHandle(int handle);
int sceNpTrophyGetGameInfo(int context, int handle, void *details,
			   unsigned int *data);
int sceNpTrophyGetTrophyUnlockState(int context, int handle,
				    unsigned int *flags, unsigned int *count);
int sceNpTrophyUnlockTrophy(int context, int handle, int trophyId,
			    int *platinumId);
int sceNpTrophySetupDialogInit(void *param);
int sceNpTrophySetupDialogGetStatus(void);
int sceNpTrophySetupDialogGetResult(void *result);
int sceNpTrophySetupDialogTerm(void);
int sceKernelExitThread(int status);
int sceKernelCreateThread(const char *name, int (*entry)(void *),
			  unsigned int priority, unsigned int stackSize,
			  unsigned int attr, int cpuAffinityMask, void *opt);
int sceKernelStartThread(int threadId, unsigned int argSize, const void *argp);
int sceKernelGetThreadExitStatus(int threadId, int *exitStatus);
int sceKernelDeleteThread(int threadId);
void *sceClibMemset(void *dst, int value, unsigned int size);
}

struct SceCommonDialogParam {
	void *infobarParam;
	void *bgColor;
	void *dimmerColor;
	unsigned char reserved[64];
};

struct SceNpTrophySetupDialogParam {
	unsigned int sdkVersion;
	SceCommonDialogParam commonParam;
	int context;
	unsigned int options;
	unsigned char reserved[128];
};

struct SceNpTrophySetupDialogResult {
	int result;
	unsigned char reserved[128];
};

extern int g_charaTrophyContext;
extern unsigned int g_charaTrophyStateWords[7];
extern unsigned int g_charaTrophyStatusWords[4];
extern unsigned char g_charaTrophyDataBuffer[0x49C];

int g_charaTrophyUnlockId = -1;
unsigned int g_charaTrophyUnlockCount;

extern "C" int wpCharaTrophyGetGameInfoThread(void *unused)
{
	(void)unused;
	int handle = -1;
	int result = sceNpTrophyCreateHandle(&handle);
	if (result < 0)
		return result;
	memset(g_charaTrophyDataBuffer, 0, 0x49C);
	*reinterpret_cast<unsigned int *>(g_charaTrophyDataBuffer) = 0x49C;
	g_charaTrophyStateWords[1] = 0;
	g_charaTrophyStateWords[2] = 0;
	g_charaTrophyStateWords[3] = 0;
	g_charaTrophyStateWords[4] = 0;
	g_charaTrophyStateWords[5] = 0;
	g_charaTrophyStateWords[6] = 0;
	g_charaTrophyStateWords[0] = 0x1C;
	result = sceNpTrophyGetGameInfo(g_charaTrophyContext, handle,
					g_charaTrophyDataBuffer,
					g_charaTrophyStateWords);
	if (result < 0)
		return result;
	g_charaTrophyStatusWords[0] = 0;
	g_charaTrophyStatusWords[1] = 0;
	g_charaTrophyStatusWords[2] = 0;
	g_charaTrophyStatusWords[3] = 0;
	result = sceNpTrophyGetTrophyUnlockState(g_charaTrophyContext, handle,
						 g_charaTrophyStatusWords,
						 &g_charaTrophyUnlockCount);
	if (result < 0)
		return result;
	result = sceNpTrophyDestroyHandle(handle);
	if (result < 0)
		return result;
	return sceKernelExitThread(0);
}

extern "C" int wpCharaTrophyUnlockThread(void *unused)
{
	(void)unused;
	if (g_charaTrophyUnlockId == -1)
		return sceKernelExitThread(-1);
	int handle = -1;
	if (sceNpTrophyCreateHandle(&handle) < 0)
		return sceKernelExitThread(-1);
	int platinumId;
	int result = sceNpTrophyUnlockTrophy(g_charaTrophyContext, handle,
					     g_charaTrophyUnlockId, &platinumId);
	if (result < 0 && result != static_cast<int>(0x8055160Fu))
		return sceKernelExitThread(-1);
	if (sceNpTrophyDestroyHandle(handle) < 0)
		return sceKernelExitThread(-1);
	g_charaTrophyUnlockId = -1;
	return sceKernelExitThread(0);
}

extern "C" int wpCharaTrophyGetUnlockInfoThread(void *unused)
{
	(void)unused;
	int handle = -1;
	if (sceNpTrophyCreateHandle(&handle) < 0)
		return sceKernelExitThread(-1);
	g_charaTrophyStatusWords[0] = 0;
	g_charaTrophyStatusWords[1] = 0;
	g_charaTrophyStatusWords[2] = 0;
	g_charaTrophyStatusWords[3] = 0;
	if (sceNpTrophyGetTrophyUnlockState(g_charaTrophyContext, handle,
					    g_charaTrophyStatusWords,
					    &g_charaTrophyUnlockCount) < 0)
		return sceKernelExitThread(-1);
	if (sceNpTrophyDestroyHandle(handle) < 0)
		return sceKernelExitThread(-1);
	return sceKernelExitThread(0);
}

extern "C" int wpCharaTrophyRequest(CharaTrophyRequestState *state, int trophyId)
{
	if (g_charaTrophyStatusWords[trophyId >> 5] & (1 << (trophyId & 0x1F)))
		return 0;
	state->m_queue.push_back(trophyId);
	if (state->m_state == 0) {
		int first = state->m_queue.at(0);
		g_charaTrophyUnlockId = first;
		state->m_queue.erase(state->m_queue.begin());
		state->m_state = 6;
		return 1;
	}
	return 0;
}

extern "C" int wpCharaTrophyUpdate(CharaTrophyRequestState *state)
{
	int result;
	switch (state->m_state) {
	case 0:
		return state->m_state;
	case 1: {
		SceNpTrophySetupDialogParam param;
		sceClibMemset(&param, 0, sizeof(param));
		param.sdkVersion = 0x00996070u;
		param.options = 0;
		param.context = g_charaTrophyContext;
		sceNpTrophySetupDialogInit(&param);
		state->m_state = 2;
		/* fall through */
	}
	case 2: {
		result = sceNpTrophySetupDialogGetStatus();
		if (result == 2) {
			SceNpTrophySetupDialogResult setupResult;
			memset(&setupResult, 0, sizeof(setupResult));
			result = sceNpTrophySetupDialogGetResult(&setupResult);
			if (result >= 0) {
				result = sceNpTrophySetupDialogTerm();
				if (result >= 0) {
					state->m_state = 9;
					return 9;
				}
			}
		}
		return result;
	}
	case 3: {
		state->m_threadId = sceKernelCreateThread(
			"TrophyGetGameInfo", wpCharaTrophyGetGameInfoThread,
			0x100000FFu, 0x1000u, 0, 0x70000, NULL);
		if (state->m_threadId < 0)
			wpHeapAssert("m_iThreadId >= SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 252);
		if (sceKernelStartThread(state->m_threadId, 0, NULL) != 0)
			wpHeapAssert("ret == SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 255);
		state->m_state = 4;
		return 4;
	}
	case 4: {
		int status = 1;
		sceKernelGetThreadExitStatus(state->m_threadId, &status);
		if (status == 0) {
			state->m_state = 5;
			return 5;
		}
		return status;
	}
	case 5:
		if (sceKernelDeleteThread(state->m_threadId) != 0)
			wpHeapAssert("ret == SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 272);
		state->m_state = 0;
		return 0;
	case 6:
		if (g_charaTrophyUnlockId == -1) {
			state->m_state = 0;
			return 0;
		}
		state->m_threadId = sceKernelCreateThread(
			"TrophyUnlock", wpCharaTrophyUnlockThread,
			0x100000FFu, 0x1000u, 0, 0x70000, NULL);
		if (state->m_threadId < 0)
			wpHeapAssert("m_iThreadId >= SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 291);
		if (sceKernelStartThread(state->m_threadId, 0, NULL) != 0)
			wpHeapAssert("ret == SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 294);
		state->m_state = 7;
		return 7;
	case 7: {
		int status = 1;
		sceKernelGetThreadExitStatus(state->m_threadId, &status);
		if (status == 0) {
			state->m_state = 8;
			return 8;
		}
		return status;
	}
	case 8:
		if (sceKernelDeleteThread(state->m_threadId) != 0)
			wpHeapAssert("ret == SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 311);
		state->m_state = 9;
		return 9;
	case 9:
		state->m_threadId = sceKernelCreateThread(
			"TrophyGetUnlockInfo", wpCharaTrophyGetUnlockInfoThread,
			0x100000FFu, 0x1000u, 0, 0x70000, NULL);
		if (state->m_threadId < 0)
			wpHeapAssert("m_iThreadId >= SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 325);
		if (sceKernelStartThread(state->m_threadId, 0, NULL) != 0)
			wpHeapAssert("ret == SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 328);
		state->m_state = 10;
		return 10;
	case 10: {
		int status = 1;
		sceKernelGetThreadExitStatus(state->m_threadId, &status);
		if (status == 0) {
			state->m_state = 11;
			return 11;
		}
		return status;
	}
	case 11:
		if (sceKernelDeleteThread(state->m_threadId) != 0)
			wpHeapAssert("ret == SCE_OK",
				     "d:/sce_prj/psp2/wp/prog/np/src/trophy.cpp", 345);
		int i = 1;
		if ((g_charaTrophyStatusWords[0] & 1) == 0) {
			for (; i < 13; ++i) {
				if ((g_charaTrophyStatusWords[i >> 5] &
				     (1 << (i & 0x1F))) == 0)
					break;
			}
			if (i >= 13) {
				state->m_state = 0;
				return wpCharaTrophyRequest(state, 0);
			}
		}
		state->m_state = 12;
		return 12;
	case 12:
		if (!state->m_queue.empty()) {
			int trophyId = state->m_queue.at(0);
			state->m_queue.erase(state->m_queue.begin());
			if (g_charaTrophyStatusWords[trophyId >> 5] &
			    (1 << (trophyId & 0x1F))) {
				state->m_state = 0;
				return 0;
			}
			g_charaTrophyUnlockId = trophyId;
			state->m_state = 6;
			return 6;
		}
		state->m_state = 0;
		return 0;
	default:
		return printf("aaaaaaaaaaaaaaaaaaaaaaaaa\n");
	}
}

extern "C" int wpCharaTrophyInvoke(CharaTrophyRequestState *state)
{
	wpCharaTrophyUpdate(state);
	return 1;
}

void *wpTrophyDialogStateInit(void *state)
{
	return state;
}
