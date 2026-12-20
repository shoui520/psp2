#include "wp_bpm_memory.h"

#include <stdio.h>
#include <stdlib.h>

BpmFreeCallback g_bpmFreeCallbacks[2] = { NULL, NULL };
void *g_bpmFreeUserdata[2] = { NULL, NULL };

__attribute__((noinline)) void bpmFree(int slot, void *ptr)
{
	BpmFreeCallback cb = g_bpmFreeCallbacks[slot];
	if (cb != NULL)
		cb(ptr, g_bpmFreeUserdata[slot]);
	else
		free(ptr);
}

BpmMemory::BpmMemory()
	: m_mode(0)
	, m_context(NULL)
{
}

BpmMemory::~BpmMemory()
{
}

void BpmMemory::deallocate(void *ptr)
{
	if (isCustom())
		bpmFree(m_mode, ptr);
}

int BpmMemory::isCustom()
{
	return 1;
}

int BpmMemory::invalidAlloc()
{
	printf("ERROR: __FUNC__ is invalid Call.");
	return -1;
}

int BpmMemory::readResource(int id, void **outPtr, int flag)
{
	(void)id;
	(void)outPtr;
	(void)flag;
	printf("ERROR: __FUNC__ is invalid Call.");
	return -1;
}

int BpmMemory::invalidFlush()
{
	printf("ERROR: __FUNC__ is invalid Call.");
	return 1;
}

int BpmMemory::invalidAlign(int size)
{
	printf("ERROR: __FUNC__ is invalid Call.");
	return size;
}

int BpmMemory::invalidGetSize()
{
	printf("ERROR: __FUNC__ is invalid Call.");
	return 0;
}

int BpmMemory::findResourceEx(int unused, const char *path, void **outBuf, int *outSize)
{
	(void)unused;
	return loadFile(path, outBuf, outSize);
}

int BpmMemory::readResourceEx(int unused, int id, void **outPtr, int flag)
{
	(void)unused;
	return readResource(id, outPtr, flag);
}
