/*
 * SceSulpha server and agent registry.
 */

#include "sulpha_internal.h"

void *sulphaMeasureAlloc(SulphaAllocator *alloc, SceUInt32 size, SceUInt32 align)
{
	if (align != 0)
		size = (size + align - 1U) & ~(align - 1U);
	alloc->current += size;
	return NULL;
}

static inline __attribute__((always_inline)) SceInt32 sulphaServerSetup(SulphaServer *server,
	const SceSulphaConfig *config, SulphaAllocator *alloc)
{
	SceUInt32 poolSize;

	sulphaMemset(server, 0, sizeof(*server));
	sulphaFileCaptureInit(&server->fileCapture, alloc);
	sulphaProtoInit(&server->protocol, server, alloc);
	sulphaPoolGetNeededMemory((SceInt32)config->bookmarkCount, 152, 4, &poolSize);
	sulphaPoolInit(&server->bookmarkPool, alloc->alloc(alloc, poolSize, 4),
		       (SceInt32)config->bookmarkCount, 152, 4);

	if (alloc->magic == SULPHA_ALLOC_MAGIC_MEASURE)
		return 0;

	server->notifyCallback = config->notifyCallback;
	sulphaSpinLockInit(&server->heapLock, "sulpha");

	server->eventQueue.head.ptr = &server->eventQueue.sentinel;
	server->eventQueue.head.tag = 0;
	server->eventQueue.tail.ptr = &server->eventQueue.sentinel;
	server->eventQueue.tail.tag = 0;
	server->eventQueue.count = 0;
	server->eventQueue.sentinel.next = (SulphaQueueNode *)&server->eventQueue;

	sulphaTimerInit(&server->timer);
	sulphaListenerInit(&server->listener, config, server);
	SceInt32 res = sulphaPlatformInit();
	if (res >= 0)
		res = sulphaTimerStart(&server->timer);
	sulphaListenerStart(&server->listener);
	return res;
}

SceInt32 sulphaServerInit(SulphaServer *server, const SceSulphaConfig *config, SulphaAllocator *alloc)
{
	return sulphaServerSetup(server, config, alloc);
}

SceInt32 sulphaServerGetNeededMemory(const SceSulphaConfig *config, SceUInt32 *outSize)
{
	SulphaAllocator alloc;
	SulphaServer tmpServer;
	SceInt32 res;

	*outSize = 0;
	alloc.magic = SULPHA_ALLOC_MAGIC_MEASURE;
	alloc.totalSize = 0;
	alloc.current = 0;
	alloc.end = 0;
	alloc.base = 0;
	alloc.alloc = sulphaMeasureAlloc;

	res = sulphaServerSetup(&tmpServer, config, &alloc);
	if (res >= 0)
		*outSize = (SceUInt32)(((alloc.current + 3U) & ~3U) + sizeof(SulphaServer));
	return res;
}

SceInt32 sulphaServerShutdown(SulphaServer *server)
{
	sulphaProtoCloseSocket(&server->protocol);
	sulphaListenerClose(&server->listener);
	sulphaPoolShutdown(&server->bookmarkPool);

	for (SceUInt32 i = 0; i < SULPHA_MAX_AGENTS; i++) {
		if (server->agents[i].slotId != 0)
			sulphaAgentShutdown(&server->agents[i]);
	}

	sulphaSpinLockDestroy(&server->heapLock);
	sulphaTimerStop(&server->timer);
	sulphaTimerReset(&server->timer);
	sulphaFileCaptureShutdown(&server->fileCapture);
	sulphaPlatformShutdown();
	return 0;
}

static inline __attribute__((always_inline)) void sulphaDrainAndDiscardEvents(SulphaServer *server)
{
	for (SceUInt32 i = 0; i < SULPHA_MAX_AGENTS; i++) {
		if (server->agents[i].slotId != 0)
			server->agents[i].capturing = 0;
	}

	while (server->eventQueue.count != 0) {
		SulphaEvent *ev = (SulphaEvent *)sulphaQueuePopInternal(&server->eventQueue, sulphaQueuePopB);
		if (ev == NULL)
			break;
		if (ev->agent != NULL)
			sulphaAgentEventDelete(ev->agent, ev, true);
		else
			sulphaPoolFree(&server->bookmarkPool, ev);
	}
}

SceInt32 sulphaServerUpdate(SulphaServer *server)
{
	if (server->protocol.rxStep == NULL && server->protocol.txStep == NULL) {
		if (server->fileCapture.enabled != 0) {
			SceUInt8 agentIds[SULPHA_MAX_AGENTS];
			SceUInt8 count = 0;
			for (SceUInt32 i = 0; i < SULPHA_MAX_AGENTS; i++) {
				if (server->agents[i].slotId != 0 && server->agents[i].disabled == 0)
					agentIds[count++] = server->agents[i].slotId;
			}
			sulphaProtoStartFileCapture(&server->protocol, &server->fileCapture, agentIds, count);
		} else if (sulphaListenerHasPending(&server->listener)) {
			sulphaProtoAccept(&server->protocol, &server->listener);
		} else if (server->protocol.state != SULPHA_PROTO_IDLE) {
			sulphaProtoReset(&server->protocol, false);
			sulphaDrainAndDiscardEvents(server);
		}
	}

	sulphaProtoUpdate(&server->protocol);
	return 0;
}

SceInt32 sulphaServerFileConnect(SulphaServer *server, const char *filename)
{
	if (server->protocol.rxStep != NULL || server->protocol.txStep != NULL)
		return SCE_SULPHA_ERROR_CAPTURE_STARTED;

	SceInt32 res = sulphaFileCaptureOpen(&server->fileCapture, filename);
	if (res >= 0)
		sulphaServerUpdate(server);
	return res;
}

SceInt32 sulphaServerFileDisconnect(SulphaServer *server)
{
	if (server->fileCapture.enabled == 0)
		return SCE_SULPHA_ERROR_NOT_CONNECTED;

	sulphaProtoReset(&server->protocol, true);
	sulphaDrainAndDiscardEvents(server);
	return sulphaFileCaptureClose(&server->fileCapture);
}

SceInt32 sulphaServerIsFileConnected(const SulphaServer *server, bool *outConnected)
{
	*outConnected = (server->fileCapture.enabled != 0);
	return 0;
}

SceInt32 sulphaServerAgentsGetNeededMemory(const SulphaServer *server,
					   const SulphaAgentsConfig *cfg,
					   SceUInt32 *outSize)
{
	SulphaAllocator alloc;
	SulphaServer tmpServer;

	*outSize = 0;
	alloc.magic = SULPHA_ALLOC_MAGIC_MEASURE;
	alloc.totalSize = 0;
	alloc.current = 0;
	alloc.end = 0;
	alloc.base = 0;
	alloc.alloc = sulphaMeasureAlloc;

	sulphaMemset(&tmpServer, 0, sizeof(tmpServer));
	sulphaMemcpy(tmpServer.agents, server->agents, sizeof(tmpServer.agents));

	if (cfg->count == 0 || cfg->agents == NULL) {
		*outSize = (SceUInt32)((alloc.current + 3U) & ~3U);
		return 0;
	}

	if (cfg->count + tmpServer.agentCount > SULPHA_MAX_AGENTS)
		return SCE_SULPHA_ERROR_AGENT_LIMIT_REACHED;

	for (SceUInt32 i = 0; i < cfg->count; i++) {
		const SulphaAgentConfig *agentCfg = cfg->agents[i];
		if (agentCfg == NULL || agentCfg->version != SULPHA_AGENT_VERSION)
			return SCE_SULPHA_ERROR_INVALID_AGENT_VERSION;

		SceUInt32 slot = 0;
		while (slot < SULPHA_MAX_AGENTS && tmpServer.agents[slot].slotId != 0)
			slot++;
		if (slot == SULPHA_MAX_AGENTS)
			return SCE_SULPHA_ERROR_AGENT_LIMIT_REACHED;

		tmpServer.agents[slot].slotId = (SceUInt8)(slot + 1);
		SceInt32 res = sulphaAgentInit(&tmpServer.agents[slot], &tmpServer, agentCfg, &alloc);
		if (res < 0)
			return res;
		tmpServer.agentCount++;
	}

	*outSize = (SceUInt32)((alloc.current + 3U) & ~3U);
	return 0;
}

SceInt32 sulphaServerAgentsRegister(SulphaServer *server, const SulphaAgentsConfig *cfg,
				    SulphaAllocator *alloc, SceUInt64 *outHandles)
{
	if (cfg->count == 0 || cfg->agents == NULL)
		return 0;

	if (cfg->count + server->agentCount > SULPHA_MAX_AGENTS)
		return SCE_SULPHA_ERROR_AGENT_LIMIT_REACHED;

	SceInt32 res = 0;
	for (SceUInt32 i = 0; i < cfg->count; i++) {
		const SulphaAgentConfig *agentCfg = cfg->agents[i];
		if (agentCfg == NULL || agentCfg->version != SULPHA_AGENT_VERSION)
			return SCE_SULPHA_ERROR_INVALID_AGENT_VERSION;

		SceUInt32 slot = 0;
		while (slot < SULPHA_MAX_AGENTS && server->agents[slot].slotId != 0)
			slot++;
		if (slot == SULPHA_MAX_AGENTS)
			return SCE_SULPHA_ERROR_AGENT_LIMIT_REACHED;

		server->agents[slot].slotId = (SceUInt8)(slot + 1);
		res = sulphaAgentInit(&server->agents[slot], server, agentCfg, alloc);
		if (res < 0) {
			server->agents[slot].slotId = 0;
			return res;
		}

		server->agentCount++;
		if (outHandles != NULL) {
			outHandles[i] = ((SceUInt64)server->agents[slot].agentTypeId << 8) |
					(SceUInt64)server->agents[slot].slotId;
		}
	}

	return res;
}

SceInt32 sulphaServerAgentsUnregister(SulphaServer *server, const SceUInt64 *handles, SceUInt32 count)
{
	for (SceUInt32 i = 0; i < count; i++) {
		SceUInt8 slotId = (SceUInt8)handles[i];
		SceUInt8 slotIndex = (SceUInt8)(slotId - 1U);
		if (slotIndex >= SULPHA_MAX_AGENTS - 1 || server->agents[slotIndex].slotId != slotId)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		server->agents[slotIndex].capturing = 0;
	}

	sulphaProtoReset(&server->protocol, true);
	sulphaDrainAndDiscardEvents(server);

	for (SceUInt32 i = 0; i < count; i++) {
		SceUInt8 slotId = (SceUInt8)handles[i];
		SceUInt8 slotIndex = (SceUInt8)(slotId - 1U);
		if (slotIndex >= SULPHA_MAX_AGENTS - 1 || server->agents[slotIndex].slotId != slotId)
			return SCE_SULPHA_ERROR_INVALID_VALUE;
		sulphaAgentShutdown(&server->agents[slotIndex]);
		server->agentCount--;
	}

	return 0;
}

bool sulphaServerIsStreaming(const SulphaServer *server)
{
	return server->protocol.state == SULPHA_PROTO_STREAMING;
}

static inline __attribute__((always_inline)) SceUInt32 sulphaServerCollectAgentIds(const SulphaServer *server,
	SceUInt8 *outIds, SceUInt32 maxCount)
{
	if (maxCount == 0)
		return 0;

	SceUInt8 count = 0;
	for (SceUInt8 i = 0; i < SULPHA_MAX_AGENTS && count < maxCount; i++) {
		if (server->agents[i].slotId != 0 && server->agents[i].disabled == 0)
			outIds[count++] = server->agents[i].slotId;
	}
	return count;
}

SceUInt32 sulphaServerGetActiveAgentIds(const SulphaServer *server, SceUInt8 *outIds, SceUInt32 maxCount)
{
	return sulphaServerCollectAgentIds(server, outIds, maxCount);
}

SceInt32 sulphaServerDispatchMessage(SulphaServer *server, SulphaBerStream *stream, SceUInt8 msgType)
{
	SceUInt8 agentIds[SULPHA_MAX_AGENTS];
	SceUInt8 count = 1;

	agentIds[0] = sulphaBerGetAgentId(stream);
	if (agentIds[0] == 0xFFU) {
		/* messages for every agent are not supported */
		count = (SceUInt8)sulphaServerCollectAgentIds(server, agentIds, server->agentCount);
		return (count != 0) ? SULPHA_ERROR_INTERNAL : 0;
	}

	for (SceUInt8 i = 0; i < count; i++) {
		SulphaAgent *agent = &server->agents[agentIds[i] - 1];
		if (agent->server != server)
			return SULPHA_ERROR_UNKNOWN_AGENT;
		if (agent->disabled == 0)
			return sulphaAgentHandleMessage(agent, stream, msgType);
	}
	return 0;
}

SceInt32 sulphaServerSetBookmark(SulphaServer *server, const SceSulphaUTF8 *name, SceInt32 id)
{
	if (server->protocol.state != SULPHA_PROTO_STREAMING)
		return SCE_SULPHA_ERROR_NOT_CONNECTED;

	SulphaEvent *ev = (SulphaEvent *)sulphaPoolAlloc(&server->bookmarkPool);
	if (ev == NULL)
		return SCE_SULPHA_ERROR_OUT_OF_BOOKMARKS;

	SceUInt8 *payloadBuf = (SceUInt8 *)(ev + 1);
	SulphaBerStream stream;

	ev->queueNode.next = NULL;
	ev->queueNode.reserved = 0;
	ev->agent = NULL;
	ev->dataSize = 0;
	ev->payload = payloadBuf;

	sulphaBerInitStream(&stream, payloadBuf, 128);
	sulphaBerSetHeader(&stream, 0, 0);

	if (!sulphaWriteBookmarkMsg(&stream, server, name, id)) {
		sulphaPoolFree(&server->bookmarkPool, ev);
		return SCE_SULPHA_ERROR_CONNECTION;
	}

	ev->dataSize = sulphaBerFinalize(&stream);
	ev->payload = sulphaBerGetBuffer(&stream);
	sulphaQueuePushNode(&server->eventQueue, &ev->queueNode);
	return 0;
}

SceInt32 sulphaServerFreeBookmark(SulphaServer *server, SulphaEvent *event)
{
	sulphaPoolFree(&server->bookmarkPool, event);
	return 0;
}

const char *sulphaProtocolErrorString(SceUInt32 errCode)
{
	switch (errCode) {
	case 0:
		return "NoError";
	case 1:
		return "Ignore";
	case 2:
		return "AlreadyInProgress";
	case 3:
		return "NotNormalOperatingMode";
	case 4:
		return "InternalError";
	case 5:
		return "InvalidCommand";
	case 6:
		return "InvalidParameter";
	case 128:
		return "ExtendedError";
	default:
		return "Unknown";
	}
}

bool sulphaVformatString(char *buf, SceInt32 size, const char *fmt, va_list args)
{
	SceInt32 written = sulphaClibVsnprintf(buf, (SceSize)size, fmt, args);
	if (written < 0 || written >= size) {
		buf[size - 1] = '\0';
		return false;
	}
	return true;
}

bool sulphaFormatString(char *buf, SceInt32 size, const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	SceInt32 written = sulphaClibVsnprintf(buf, (SceSize)size, fmt, args);
	va_end(args);

	if (written < 0 || written >= size) {
		buf[size - 1] = '\0';
		return false;
	}
	return true;
}
