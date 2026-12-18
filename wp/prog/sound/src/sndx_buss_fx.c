#include <stddef.h>
#include <stdint.h>

int g_sndxApiCounter = -1;
int g_sndxApiFlags = 7;
int g_sndxLogState = -1;

int wpSndxBussFxProcess(int handle, void *buffer, unsigned int size, unsigned int *outSize);
int wpSndxBussFxPatch(int handle, const char *name);
int wpSndxLog(int mode, const char *func, const char *fmt, int lr, int result, int *args);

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

int sceSndxBussFxGetNeededBufferSize(int handle, unsigned int *size)
{
	int result = sndxEnterApi();
	if (result != 0)
		return result;
	result = wpSndxBussFxProcess(handle, NULL, 0, size);
	if (sndxLeaveApi() != 0)
		return -3;
	return result;
}

int sceSndxBussFxSetup(int handle, void *buffer, unsigned int size)
{
	int args[3];
	args[0] = handle;
	args[1] = (int)(uintptr_t)buffer;
	args[2] = (int)size;
	int result = sndxEnterApi();
	if (result == 0) {
		result = wpSndxBussFxProcess(handle, buffer, size, NULL);
		if (sndxLeaveApi() != 0)
			result = -3;
	}
	if ((g_sndxApiFlags & 8) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxBussFxSetup", "H P S",
			  (int)(uintptr_t)__builtin_return_address(0), result, args);
	return result;
}

int sceSndxBussFxPatchByName(const char *name)
{
	int args[1];
	args[0] = (int)(uintptr_t)name;
	int result = sndxEnterApi();
	if (result == 0) {
		result = wpSndxBussFxPatch(-1, name);
		if (sndxLeaveApi() != 0)
			result = -3;
	}
	if ((g_sndxApiFlags & 8) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxBussFxPatchByName", "T",
			  (int)(uintptr_t)__builtin_return_address(0), result, args);
	return result;
}
