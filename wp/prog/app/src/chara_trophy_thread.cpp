#include "app_scene.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "wp_display_singleton.h"

extern "C" {
int sceNpTrophyCreateHandle(int *handle);
int sceNpTrophyDestroyHandle(int handle);
int sceNpTrophyGetTrophyUnlockState(int context, int handle,
				    unsigned int *flags, unsigned int *count);
int sceNpTrophyUnlockTrophy(int context, int handle, int trophyId,
			    int *platinumId);
int sceKernelExitThread(int status);
}

extern int g_charaTrophyContext;
extern int g_charaTrophyUnlockId;
extern unsigned int g_charaTrophyStatusWords[4];
extern unsigned int g_charaTrophyUnlockCount;

/* 0x81064282 */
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

/* 0x8106431e */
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
