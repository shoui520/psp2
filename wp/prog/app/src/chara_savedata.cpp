#include "chara.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern "C" {
int sceIoOpen(const char *path, int flags, int mode);
int sceIoRead(int fd, void *buffer, unsigned int size);
int sceIoClose(int fd);
int sceKernelExitDeleteThread(int status);
int sceKernelCreateThread(const char *name, int (*entry)(void *), unsigned int priority,
			  unsigned int stackSize, int flags, unsigned int attr, void *opt);
int sceKernelStartThread(int threadId, unsigned int argSize, const void *argp);
}

CharaSavedataState g_charaSavedataState;

int wpCharaSavedataRequest(CharaSavedataState *state, unsigned char direct)
{
	if (direct != 0) {
		char path[272];
		memset(path, 0, 0x110);
		snprintf(path, 0x110, "%s:%s", "savedata0", "data.bin");
		int fd = sceIoOpen(path, 1, 0);
		int result;
		if (fd < 0) {
			result = fd;
			printf("ERROR: sceIoOpen = %08x\n", fd);
		} else {
			printf("OK: sceIoOpen = %08x\n");
			result = sceIoRead(fd,
					   reinterpret_cast<void *>(&g_charaInputStateStorage),
					   0xB8);
			if (result != 0xB8) {
				printf("ERROR: sceIoRead = %08x\n", result);
			} else {
				result = 0;
				printf("OK: sceIoRead = %08x\n", 0);
			}
		}
		if (fd >= 0)
			sceIoClose(fd);
		return result;
	}
	if (state->m_threadId >= 0)
		return -1;
	if (state->m_phase == 2)
		return -1;
	state->m_result = 0;
	state->m_resultFlags = 0;
	int thread = sceKernelCreateThread("savedata_sub_thr",
					   wpCharaSavedataReadThread,
					   0x100000FFu, 0x1000, 0,
					   0x70000, NULL);
	if (thread < 0) {
		printf("Error: sceKernelCreateThread %08x\n", thread);
		return thread;
	}
	state->m_threadId = thread;
	int result = sceKernelStartThread(thread, 0, NULL);
	if (result < 0)
		printf("Error: sceKernelStartThread %08x\n", result);
	return result;
}

int wpCharaSavedataReadThread(void *unused)
{
	(void)unused;
	char path[272];
	CharaSavedataState *state = &g_charaSavedataState;
	state->m_phase = 2;
	memset(path, 0, 0x110);
	snprintf(path, 0x110, "%s:%s", "savedata0", "data.bin");
	int fd = sceIoOpen(path, 1, 0);
	int result;
	if (fd < 0) {
		result = fd;
		printf("ERROR: sceIoOpen = %08x\n", fd);
	} else {
		printf("OK: sceIoOpen = %08x\n");
		result = sceIoRead(fd, reinterpret_cast<void *>(&g_charaInputStateStorage),
				   0xB8);
		if (result != 0xB8) {
			printf("ERROR: sceIoRead = %08x\n", result);
		} else {
			result = 0;
			printf("OK: sceIoRead = %08x\n", 0);
		}
	}
	if (fd >= 0)
		sceIoClose(fd);
	state->m_result = result;
	state->m_phase = 4;
	state->m_threadId = -1;
	return sceKernelExitDeleteThread(0);
}
