/*
 * NGP/kermit/src/lib/libpd/dbgprint.c
 *
 * Factory debug log ring buffer (204 x 80-byte lines) with optional
 * append logging to ux0:dbgprint.log and dump to stdout or ux0:dbgprint.dmp.
 */

#include "libpd.h"

#define DBGPRINT_RING_LINES     204
#define DBGPRINT_LINE_SIZE      80

static int    s_initialized = 0;
static int    s_writeIndex = 0;
static int    s_fileOutput = 0;
static SceUID s_mutexId = -1;
static char   s_ringBuf[DBGPRINT_RING_LINES][DBGPRINT_LINE_SIZE];

int pdDbgPrintInit(int fileOutput)
{
	SceUID mutexId;

	if (s_initialized != 0)
		return SCE_OK;

	memset(s_ringBuf, 0, sizeof(s_ringBuf));
	s_writeIndex = 0;
	s_fileOutput = fileOutput;
	s_mutexId = -1;

	mutexId = sceKernelCreateMutex("ScePdDbgPrintMutex", 0x2000u, 0, SCE_NULL);
	if (mutexId < 0)
		return mutexId;

	s_mutexId = mutexId;
	sceIoRemove("ux0:dbgprint.log");
	s_initialized = 1;
	return SCE_OK;
}

int pdDbgPrintSetFileOutput(int enable)
{
	if (s_initialized == 0)
		return PD_DBGPRINT_ERROR_NOT_INITIALIZED;

	s_fileOutput = enable;
	return SCE_OK;
}

size_t pdDbgPrintDumpStdout(void)
{
	int ret;
	int i;

	if (s_initialized == 0)
		return fwrite("@@@ not initialized\n", 1u, 20u, SCE_NULL);

	ret = sceKernelTryLockMutex(s_mutexId, 1);
	if (ret != 0)
		return (size_t)ret;

	for (i = s_writeIndex; i < DBGPRINT_RING_LINES; ++i)
		fputs(s_ringBuf[i], SCE_NULL);

	for (i = 0; i < s_writeIndex; ++i)
		fputs(s_ringBuf[i], SCE_NULL);

	return (size_t)sceKernelUnlockMutex(s_mutexId, 1);
}

int pdDbgPrintDumpFile(void)
{
	int ret;
	SceUID fd;
	int writeRet = 0;
	int i;

	if (s_initialized == 0)
		return PD_DBGPRINT_ERROR_NOT_INITIALIZED;

	ret = sceKernelTryLockMutex(s_mutexId, 1);
	if (ret != 0)
		return ret;

	fd = sceIoOpen("ux0:dbgprint.dmp", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0606);
	if (fd < 0) {
		writeRet = fd;
	} else {
		for (i = s_writeIndex; i < DBGPRINT_RING_LINES; ++i) {
			SceSize len = (SceSize)strlen(s_ringBuf[i]);
			writeRet = sceIoWrite(fd, s_ringBuf[i], len);
			if (writeRet < 0)
				break;
		}
		if (writeRet >= 0) {
			for (i = 0; i < s_writeIndex; ++i) {
				SceSize len = (SceSize)strlen(s_ringBuf[i]);
				writeRet = sceIoWrite(fd, s_ringBuf[i], len);
				if (writeRet < 0)
					break;
			}
		}
		sceIoClose(fd);
	}

	sceKernelUnlockMutex(s_mutexId, 1);
	return writeRet;
}

int pdDbgPrint(const char *fmt, ...)
{
	va_list ap;
	int len;
	int nextIdx;

	if (s_initialized == 0)
		return PD_DBGPRINT_ERROR_NOT_INITIALIZED;

	if (sceKernelTryLockMutex(s_mutexId, 1) != 0)
		return 0;

	va_start(ap, fmt);
	len = vsnprintf(s_ringBuf[s_writeIndex], DBGPRINT_LINE_SIZE, fmt, ap);
	va_end(ap);

	if (s_fileOutput != 0) {
		SceUID fd = sceIoOpen("ux0:dbgprint.log", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0606);
		if (fd >= 0) {
			SceSize n = (SceSize)strlen(s_ringBuf[s_writeIndex]);
			sceIoWrite(fd, s_ringBuf[s_writeIndex], n);
			sceIoClose(fd);
		}
	}

	nextIdx = s_writeIndex + 1;
	if (nextIdx >= DBGPRINT_RING_LINES)
		nextIdx = 0;
	s_writeIndex = nextIdx;

	sceKernelUnlockMutex(s_mutexId, 1);
	return len;
}
