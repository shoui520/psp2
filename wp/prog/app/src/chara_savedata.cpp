#include "chara.h"
#include "sh_heap.h"

#include <apputil.h>
#include <kernel.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

CharaSavedataState g_charaSavedataState;

CharaSavedataState *wpCharaSavedataInit(CharaSavedataState *state)
{
	state->m_threadId = -1;
	state->m_phase = 0;
	state->m_queueTokenA = 0xB8;
	state->m_result = 0;
	state->m_queueTokenB = reinterpret_cast<int>(&g_charaInputStateStorage);
	state->m_resultFlags = 0;
	return state;
}

static int wpCharaSavedataWriteOrRemove()
{
	char dataPath[272];
	SceAppUtilSaveDataSlotParam param;
	SceAppUtilSaveDataDataSlot slot;
	SceAppUtilSaveDataDataSaveItem saveItem;
	SceAppUtilSaveDataDataRemoveItem removeItem;
	SceSize requiredSizeKB;

	memset(dataPath, 0, sizeof(dataPath));
	strncpy(dataPath, "data.bin", sizeof(dataPath));
	int result = sceAppUtilSaveDataSlotGetParam(0, &param, NULL);
	if (result == 0 && param.status == 1) {
		removeItem.dataPath = reinterpret_cast<const SceChar8 *>(dataPath);
		removeItem.mode = 0;
		memset(removeItem.reserved, 0, sizeof(removeItem.reserved));
		int removeResult = sceAppUtilSaveDataDataRemove(NULL, &removeItem, 1, NULL);
		if (removeResult != 0)
			printf("ERROR: sceAppUtilSaveDataDataRemove = %08x\n", removeResult);
	} else {
		memset(&param, 0, sizeof(param));
		strncpy(reinterpret_cast<char *>(param.title), "Welcome Park", 0x3F);
		strncpy(reinterpret_cast<char *>(param.subTitle), "Welcome Park", 0x7F);
		strncpy(reinterpret_cast<char *>(param.detail),
			"Here you can try out the exciting features of your PlayStation\xc2\xaeVita system.",
			0x1FF);
		strncpy(reinterpret_cast<char *>(param.iconPath), "app0:/icon.png", 0x3F);
		param.status = 1;
		slot.id = 0;
		slot.slotParam = &param;
		memset(slot.reserved, 0, sizeof(slot.reserved));
		memset(&saveItem, 0, sizeof(saveItem));
		saveItem.dataPath = reinterpret_cast<const SceChar8 *>(dataPath);
		saveItem.buf = &g_charaInputStateStorage;
		saveItem.bufSize = 0xB8;
		result = sceAppUtilSaveDataDataSave(&slot, &saveItem, 1, NULL, &requiredSizeKB);
		if (result != 0)
			printf("ERROR: sceAppUtilSaveDataFileSave = %08x\n", result);
		else
			printf("OK: sceAppUtilSaveDataFileSave = %08x\n", 0);
	}
	return result;
}

static int wpCharaSavedataSaveThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	CharaSavedataState *state = &g_charaSavedataState;
	state->m_phase = 2;
	int result = wpCharaSavedataWriteOrRemove();
	state->m_result = result;
	state->m_phase = 4;
	state->m_threadId = -1;
	return sceKernelExitDeleteThread(0);
}

int wpCharaSavedataSave(CharaSavedataState *state, unsigned char direct)
{
	if (direct != 0)
		return wpCharaSavedataWriteOrRemove();
	if (state->m_threadId >= 0)
		return -1;
	if (state->m_phase == 2)
		return -1;
	state->m_result = 0;
	state->m_resultFlags = 0;
	int thread = sceKernelCreateThread("savedata_sub_thr",
					   wpCharaSavedataSaveThread,
					   0x100000FF, 0x1000, 0,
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

static int wpCharaSavedataReadThread(SceSize args, void *argp);

int wpCharaSavedataRequest(CharaSavedataState *state, unsigned char direct)
{
	if (direct != 0) {
		char path[272];
		memset(path, 0, 0x110);
		snprintf(path, 0x110, "%s:%s", "savedata0", "data.bin");
		int fd = sceIoOpen(path, SCE_O_RDONLY, 0);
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
					   0x100000FF, 0x1000, 0,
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

static int wpCharaSavedataReadThread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	char path[272];
	CharaSavedataState *state = &g_charaSavedataState;
	state->m_phase = 2;
	memset(path, 0, 0x110);
	snprintf(path, 0x110, "%s:%s", "savedata0", "data.bin");
	int fd = sceIoOpen(path, SCE_O_RDONLY, 0);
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
