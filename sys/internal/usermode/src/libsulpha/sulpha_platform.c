/*
 * SceSulpha platform layer: logging and the Deci4p transport and socket.
 */

#include "sulpha_internal.h"

/* Imported kernel / clib / deci4p / io functions */
extern SceUID sceKernelDeci4pOpen(const char *protoname, SceUInt32 protonum, SceSize bufsize);
extern SceInt32 sceKernelDeci4pClose(SceUID socketid);
extern SceInt32 sceKernelDeci4pRegisterCallback(SceUID socketid, SceUID cbid);
extern SceInt32 sceKernelDeci4pRead(SceUID socketid, void *buffer, SceSize size, SceUInt32 reserved);
extern SceInt32 sceKernelDeci4pWrite(SceUID socketid, const void *buffer, SceSize size, SceUInt32 reserved);

extern int sceClibPrintf(const char *fmt, ...);

typedef SceInt32 (*SulphaThreadEntry)(SceSize args, void *argp);
typedef SceInt32 (*SulphaCallbackFunc)(SceInt32 notifyId, SceInt32 notifyCount,
				       SceInt32 notifyArg, void *userData);

extern SceUID sceKernelCreateThread(const char *name, SulphaThreadEntry entry,
				    SceInt32 initPriority, SceSize stackSize,
				    SceUInt32 attr, SceInt32 cpuAffinityMask,
				    const void *option);
extern SceInt32 sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
extern SceInt32 sceKernelWaitThreadEnd(SceUID thid, SceInt32 *stat, SceUInt32 *timeout);
extern SceInt32 sceKernelDeleteThread(SceUID thid);
extern SceInt32 SceThreadmgrCoredumpTime_sceKernelExitThread(SceInt32 status);

extern SceUID sceKernelCreateEventFlag(const char *name, SceUInt32 attr, SceUInt32 bits, const void *opt);
extern SceInt32 sceKernelDeleteEventFlag(SceUID evid);
extern SceInt32 sceKernelSetEventFlag(SceUID evid, SceUInt32 bits);
extern SceInt32 sceKernelClearEventFlag(SceUID evid, SceUInt32 bits);
extern SceInt32 sceKernelWaitEventFlag(SceUID evid, SceUInt32 bits, SceUInt32 waitMode,
				       SceUInt32 *outBits, SceUInt32 *timeout);
extern SceInt32 sceKernelWaitEventFlagCB(SceUID evid, SceUInt32 bits, SceUInt32 waitMode,
					 SceUInt32 *outBits, SceUInt32 *timeout);

extern SceUID sceKernelCreateCallback(const char *name, SceUInt32 attr,
				      SulphaCallbackFunc func, void *userData);
extern SceInt32 sceKernelDeleteCallback(SceUID cbid);

SulphaDeci4pState g_sulphaDeci4p = {
	.threadId = -1,
	.callbackId = -1,
	.socketId = -1,
	.recvEvFlag = -1,
	.doneEvFlag = -1,
};

SceInt32 g_sulphaDeci4pInitState = -1;
SceInt32 g_sulphaLogLevel = 0;

static const char *const g_sulphaLogLevelNames[] = {
	"Trace",
	"Debug",
	"Info",
	"Warn",
	"Error",
	NULL,
};

SceUInt32 sceSulphaLogSetLevel(SceUInt32 level)
{
	if (level <= 4)
		g_sulphaLogLevel = (SceInt32)level;
	return level;
}

void sceSulphaLogHandler(const char *file, SceInt32 line, SceInt32 level,
			 const char *module, const char *fmt, va_list args)
{
	char lineBuf[512];

	if (g_sulphaLogLevel > level)
		return;

	sulphaFormatString(lineBuf, sizeof(lineBuf), "%-5s: %s: %s(%d): ",
			   g_sulphaLogLevelNames[level], module, file, line);
	sceClibPrintf("%s", lineBuf);
	sulphaVformatString(lineBuf, sizeof(lineBuf), fmt, args);
	sceClibPrintf("%s", lineBuf);
	sceClibPrintf("%s", "\n");
}

static SceInt32 sulphaDeci4pCallback(SceInt32 notifyId, SceInt32 notifyCount,
				     SceInt32 notifyArg, void *userData)
{
	SulphaDeci4pState *state = (SulphaDeci4pState *)userData;
	(void)notifyId;
	(void)notifyCount;

	if ((notifyArg & 0x60000000) != 0)
		state->hostConnected = 1;
	else
		state->hostConnected = 0;

	if ((notifyArg & 0x10000000) != 0) {
		SceUInt32 avail = (SceUInt32)(notifyArg & 0x00FFFFFF);
		for (;;) {
			SceInt32 cur = state->availBytes;
			while ((SceInt32)sulphaAtomicLoad32(&state->availBytes) == cur) {
				if (sulphaAtomicStore32(avail, &state->availBytes) == 0)
					return 0;
			}
		}
	}
	return 0;
}

/* Serves read requests from sulphaSocketRecv until the thread is told to stop. */
static inline __attribute__((always_inline)) SceInt32 sulphaDeci4pServe(SulphaDeci4pState *state)
{
	SceUInt32 outBits;
	SceInt32 res;

	for (;;) {
		res = sceKernelWaitEventFlagCB(state->recvEvFlag, 3, 1, &outBits, NULL);
		if (res < 0 || (outBits & 1U) != 0)
			return res;

		SceInt32 avail = state->availBytes;
		void *buf = state->readBuf;
		SceInt32 toRead = state->readSize;
		if (avail < toRead)
			toRead = avail;

		if (buf == NULL) {
			state->readError = SCE_SULPHA_ERROR_INVALID_VALUE;
			sceKernelSetEventFlag(state->doneEvFlag, 2);
			continue;
		}

		if (toRead > 0) {
			res = sceKernelDeci4pRead(state->socketId, buf, (SceSize)toRead, outBits & 1U);
			if (res < 0) {
				state->readError = res;
				sceKernelSetEventFlag(state->doneEvFlag, 2);
				continue;
			}
			avail = state->availBytes;
		}

		state->readResult = res;
		state->readError = 0;
		SceInt32 rem = avail - res;
		state->availBytes = (rem > 0) ? rem : 0;

		res = sceKernelClearEventFlag(state->recvEvFlag, ~2U);
		if (res < 0)
			return res;
		res = sceKernelSetEventFlag(state->doneEvFlag, 1);
		if (res < 0)
			return res;
	}
}

static SceInt32 sulphaDeci4pThread(SceSize argSize, void *argp)
{
	SulphaDeci4pState *state = *(SulphaDeci4pState **)argp;
	SceInt32 res;
	(void)argSize;

	res = sceKernelCreateCallback("sulpha_deci_cb", 0, sulphaDeci4pCallback, state);
	if (res < 0) {
		state->failed = 1;
	} else {
		state->callbackId = res;
		res = sceKernelCreateEventFlag("SceSulphaEventRecv", 0, 0, NULL);
		if (res < 0) {
			state->failed = 1;
		} else {
			state->recvEvFlag = res;
			res = sceKernelCreateEventFlag("SceSulphaEventDone", 0, 0, NULL);
			if (res < 0) {
				state->failed = 1;
			} else {
				state->doneEvFlag = res;
				state->ready = 1;
				res = sulphaDeci4pServe(state);
			}
		}
	}

	if (state->doneEvFlag != -1) {
		if (res < 0)
			sceKernelSetEventFlag(state->doneEvFlag, 2);
		sceKernelDeleteEventFlag(state->doneEvFlag);
		state->doneEvFlag = -1;
	}
	if (state->recvEvFlag != -1) {
		sceKernelDeleteEventFlag(state->recvEvFlag);
		state->recvEvFlag = -1;
	}
	if (state->callbackId != -1) {
		sceKernelDeleteCallback(state->callbackId);
		state->callbackId = -1;
	}

	SceThreadmgrCoredumpTime_sceKernelExitThread(res);
	return 0;
}

SceInt32 sulphaDeci4pInit(void)
{
	if (g_sulphaDeci4pInitState != -1)
		return SCE_SULPHA_ERROR_ALREADY_INITIALIZED;

	SceUID thid = sceKernelCreateThread("SceSulphaDeci4p", sulphaDeci4pThread,
					    0x10000100, 0x1000, 0, 0, NULL);
	SceInt32 res = thid;
	if (thid >= 0) {
		SulphaDeci4pState *arg = &g_sulphaDeci4p;
		g_sulphaDeci4p.threadId = thid;
		g_sulphaDeci4p.ready = 0;
		g_sulphaDeci4p.failed = 0;
		g_sulphaDeci4p.hostConnected = 0;

		res = sceKernelStartThread(thid, sizeof(arg), &arg);
		if (res >= 0) {
			while (!g_sulphaDeci4p.ready && !g_sulphaDeci4p.failed)
				;
			if (!g_sulphaDeci4p.failed) {
				g_sulphaDeci4pInitState = 0;
				return 0;
			}
			res = SCE_SULPHA_ERROR_CONNECTION;
		}
	}

	if (g_sulphaDeci4p.threadId != -1)
		sceKernelDeleteThread(g_sulphaDeci4p.threadId);
	g_sulphaDeci4p.threadId = -1;
	g_sulphaDeci4p.ready = 0;
	g_sulphaDeci4p.failed = 0;
	g_sulphaDeci4p.hostConnected = 0;
	return res;
}

SceInt32 sulphaDeci4pShutdown(void)
{
	if (g_sulphaDeci4pInitState != 0)
		return SCE_SULPHA_ERROR_UNINITIALIZED;

	SceInt32 res = 0;
	if (g_sulphaDeci4p.threadId != -1) {
		if (g_sulphaDeci4p.recvEvFlag != -1) {
			sceKernelSetEventFlag(g_sulphaDeci4p.recvEvFlag, 1);
			res = sceKernelWaitThreadEnd(g_sulphaDeci4p.threadId, NULL, NULL);
		}
		sceKernelDeleteThread(g_sulphaDeci4p.threadId);
		g_sulphaDeci4p.threadId = -1;
	}

	g_sulphaDeci4pInitState = -1;
	return res;
}

void sulphaSocketInit(SulphaSocket *sock)
{
	sock->fd = -1;
	sock->owned = 0;
	sock->lastError = 0;
}

void sulphaSocketShutdown(SulphaSocket *sock)
{
	if (sock->fd != -1) {
		if (sock->owned != 0)
			sceKernelDeci4pClose(sock->fd);
		sock->fd = -1;
	}
}

SceInt32 sulphaSocketOpen(SulphaSocket *sock)
{
	if (g_sulphaDeci4p.callbackId == -1)
		return SCE_SULPHA_ERROR_NETWORK_OWNERSHIP;

	SceUID fd = sceKernelDeci4pOpen("sulpha_protocol", 0x2A000U, 0x10800U);
	if (fd < 0)
		return fd;

	SceInt32 res = sceKernelDeci4pRegisterCallback(fd, g_sulphaDeci4p.callbackId);
	if (res < 0) {
		sceKernelDeci4pClose(fd);
		return res;
	}

	sock->fd = fd;
	sock->owned = 1;
	return res;
}

SceInt32 sulphaSocketClose(SulphaSocket *sock)
{
	if (sock->fd == -1)
		return 0;

	SceInt32 res = (sock->owned != 0) ? sceKernelDeci4pClose(sock->fd) : 0;
	sock->fd = -1;
	return res;
}

SceInt32 sulphaSocketAccept(const SulphaSocket *listenerSock, SulphaSocket *clientSock)
{
	if (listenerSock->fd == -1)
		return SCE_SULPHA_ERROR_CONNECTION;
	clientSock->fd = listenerSock->fd;
	return 0;
}

bool sulphaSocketIsReadable(const SulphaSocket *sock)
{
	return sock->fd != -1 && g_sulphaDeci4p.callbackId != -1 && g_sulphaDeci4p.availBytes > 0;
}

bool sulphaSocketIsOpen(const SulphaSocket *sock)
{
	return sock->fd != -1;
}

void sulphaSocketSetNonBlocking(SulphaSocket *sock, SceInt32 nonBlock)
{
	(void)sock;
	(void)nonBlock;
}

SceInt32 sulphaSocketSend(SulphaSocket *sock, const void *buf, SceSize size)
{
	if (sock->fd == -1 || size == 0)
		return 0;

	SceInt32 res = sceKernelDeci4pWrite(sock->fd, buf, size, 0);
	if (res < 0)
		return -1;
	if (res == 0)
		return 0;
	return res;
}

SceInt32 sulphaSocketRecv(SulphaSocket *sock, void *buf, SceInt32 size)
{
	SceUInt32 outBits = 0;
	SceUInt32 timeout = 5000000U;

	if (sock->fd == -1 || size == 0 || buf == NULL)
		return 0;

	if (size > g_sulphaDeci4p.availBytes) {
		sock->lastError = 1;
		return -1;
	}

	sock->lastError = 0;
	g_sulphaDeci4p.socketId = sock->fd;
	g_sulphaDeci4p.readBuf = buf;
	g_sulphaDeci4p.readSize = size;

	SceInt32 res = sceKernelSetEventFlag(g_sulphaDeci4p.recvEvFlag, 2);
	if (res < 0) {
		if (sock->fd != -1) {
			if (sock->owned != 0)
				sceKernelDeci4pClose(sock->fd);
			sock->fd = -1;
		}
		return res;
	}

	res = sceKernelWaitEventFlag(g_sulphaDeci4p.doneEvFlag, 3, 1, &outBits, &timeout);
	if (res < 0) {
		if (sock->fd != -1) {
			if (sock->owned != 0)
				sceKernelDeci4pClose(sock->fd);
			sock->fd = -1;
		}
	} else if ((outBits & 2U) != 0) {
		sock->lastError = g_sulphaDeci4p.readError;
		res = 0;
	} else {
		res = g_sulphaDeci4p.readResult;
	}

	sceKernelClearEventFlag(g_sulphaDeci4p.doneEvFlag, ~3U);
	return res;
}

SceInt32 sulphaSocketGetError(const SulphaSocket *sock)
{
	SceInt32 err = sock->lastError;
	if (err == 0)
		return 0;
	return (err == 1) ? 1 : 2;
}

SceInt32 sulphaSocketBind(SulphaSocket *sock, SceUInt16 port)
{
	(void)sock;
	(void)port;
	return 0;
}
