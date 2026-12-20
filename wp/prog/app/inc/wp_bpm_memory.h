#pragma once

#include <stddef.h>
#include <stdint.h>

typedef void (*BpmFreeCallback)(void *ptr, void *userData);

extern BpmFreeCallback g_bpmFreeCallbacks[2];
extern void *g_bpmFreeUserdata[2];

void bpmFree(int slot, void *ptr);

class BpmMemory {
public:
	BpmMemory();
	virtual ~BpmMemory();
	virtual int getFileSize(const char *path) = 0;
	virtual int loadFile(const char *path, void **outBuf, int *outSize) = 0;
	virtual void deallocate(void *ptr);
	virtual int isCustom();
	virtual int invalidAlloc();
	virtual int readResource(int id, void **outPtr, int flag);
	virtual int invalidFlush();
	virtual int invalidAlign(int size);
	virtual int invalidGetSize();
	virtual int findResourceEx(int unused, const char *path, void **outBuf, int *outSize);
	virtual int readResourceEx(int unused, int id, void **outPtr, int flag);

	int m_mode;
	void *m_context;
};
