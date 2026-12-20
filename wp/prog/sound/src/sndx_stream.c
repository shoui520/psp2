#include "sndx_system.h"

#include <stddef.h>
#include <stdint.h>

typedef struct SndxStreamHandlers {
	void *m_open;
	void *m_close;
	void *m_read;
	void *m_userData;
} SndxStreamHandlers;

typedef struct SndxStreamState {
	uint8_t m_streamData[0xC4];
	SndxStreamHandlers m_handlers;
} SndxStreamState;

SndxStreamState *g_sndxStreamCtx = NULL;

extern void sndxMemZero(void *dst, unsigned int size);
extern int wpSndxLog(int channel, const char *func, const char *fmt, int lr, int result,
		     void *argsPtr);
extern int sndxStreamEnsureReady(void);
extern int sndxStreamStartThread(void);
extern int sndxStreamRegisterBufferInternal(unsigned int streamId, void *buffer, unsigned int size,
					    unsigned int count, unsigned int flags);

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

int sceSndxStreamSetHandlers(const SndxStreamHandlers *handlers)
{
	const SndxStreamHandlers *args[1];
	int ret;

	args[0] = handlers;
	ret = sndxEnterApi();
	if (ret == 0) {
		if (args[0] == NULL) {
			ret = sndxStreamEnsureReady();
			if (ret >= 0) {
				sndxMemZero(&g_sndxStreamCtx->m_handlers,
					    sizeof(SndxStreamHandlers));
				ret = 0;
			}
		} else if (args[0]->m_read == NULL) {
			ret = -7;
		} else {
			ret = sndxStreamEnsureReady();
			if (ret >= 0) {
				if (g_sndxStreamCtx->m_handlers.m_userData == NULL)
					ret = sndxStreamStartThread();
				if (ret >= 0) {
					g_sndxStreamCtx->m_handlers = *args[0];
					ret = 0;
				}
			}
		}
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxStreamSetHandlers", "P",
			  (int)(uintptr_t)__builtin_return_address(0), ret, args);
	return ret;
}

int sceSndxStreamBufferRegister(unsigned int streamId, void *buffer, unsigned int size,
				unsigned int count, unsigned int flags)
{
	struct {
		unsigned int streamId;
		void *buffer;
		unsigned int size;
		unsigned int count;
		unsigned int flags;
	} args;
	int ret;

	args.streamId = streamId;
	args.buffer = buffer;
	args.size = size;
	args.count = count;
	args.flags = flags;
	ret = sndxEnterApi();
	if (ret == 0) {
		ret = sndxStreamRegisterBufferInternal(args.streamId, buffer, size, count, flags);
		if (sndxLeaveApi() != 0)
			ret = -3;
	}
	if ((g_sndxApiFlags & 8u) != 0 || g_sndxLogState != 0)
		wpSndxLog(0, "sceSndxStreamBufferRegister", "U P S U X",
			  (int)(uintptr_t)__builtin_return_address(0), ret, &args);
	return ret;
}
