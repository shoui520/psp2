/*
 * SceNpMatching2: the peer address queue, run for titles built with SDK 1.80 or later.
 */

#include "np_matching2_internal.h"

/*
 * A ping information request on its way through the queues: first the room peer's address is
 * looked up, then the peer is pinged, then the title's callback gets the answer (names ours).
 */
struct PeerAddrEntry {
	PeerAddrEntry()
	{
		next = NULL;
	}

	SceNpMatching2ContextId ctxId;
	SceNpMatching2RequestId requestId;
	SceNpMatching2RoomId roomId;
	int result;				/* why the request ended early */
	SceUInt64 deadline;			/* process time the request times out at */
	SceUInt32 rtt;				/* the ping's round trip time */
	struct NpMatching2PeerAddr peerAddr;
	SceNpMatching2RequestOptParam optParam;
	PeerAddrEntry *next;
};

/* a queue the update thread and the callers share without a lock: taking the head empties it */
struct PeerAddrQueue {
	PeerAddrQueue()
	{
		head = NULL;
	}

	PeerAddrEntry *head;
};

#define PEER_ADDR_CACHE_MAX	50

/* the room peers' addresses already looked up, the oldest replaced when full (names ours) */
struct PeerAddrCacheEntry {
	SceNpMatching2RoomId roomId;
	struct NpMatching2PeerAddr peerAddr;
	SceUInt64 time;				/* process time it was stored at */
	bool valid;
};

struct PeerAddrCache {
	struct PeerAddrCacheEntry entry[PEER_ADDR_CACHE_MAX];
	int last;				/* the highest entry in use */
	int oldest;
};

static PeerAddrQueue *s_lookupQueue = NULL;	/* waiting for the room peer's address */
static PeerAddrQueue *s_failedQueue = NULL;	/* ended early, the callback still to run */
static PeerAddrQueue *s_pingQueue = NULL;	/* waiting for the ping */
static struct PeerAddrCache s_cache;

static inline void pushEntry(PeerAddrQueue *queue, PeerAddrEntry *entry)
{
	PeerAddrEntry *head;
	PeerAddrEntry *tail;

	head = (PeerAddrEntry *)sceAtomicExchange32AcqRel((volatile int32_t *)&queue->head, 0);
	if (head == NULL) {
		sceAtomicExchange32AcqRel((volatile int32_t *)&queue->head, (int32_t)entry);
	} else {
		tail = head;
		while (tail->next != NULL)
			tail = tail->next;
		tail->next = entry;
		sceAtomicMemoryBarrier();
		sceAtomicExchange32AcqRel((volatile int32_t *)&queue->head, (int32_t)head);
	}
}

/* takes the head unless another thread got to the queue first */
static inline PeerAddrEntry *popEntry(PeerAddrQueue *queue)
{
	PeerAddrEntry *head;
	PeerAddrEntry *taken;

	head = queue->head;
	if (head == NULL)
		return NULL;
	taken = (PeerAddrEntry *)sceAtomicCompareAndSwap32AcqRel((volatile int32_t *)&queue->head,
		(int32_t)head, (int32_t)head->next);
	if (taken != head)
		return NULL;
	taken->next = NULL;
	return taken;
}

static void pingCallback(int result, const SceUInt32 *rtt, void *arg);

int npMatching2PeerAddrInit(void)
{
	int i;

	sceClibMemset(&s_cache, 0, sizeof(s_cache));
	for (i = 0; i < PEER_ADDR_CACHE_MAX; i++)
		s_cache.entry[i].valid = false;
	s_lookupQueue = new PeerAddrQueue;
	if (s_lookupQueue != NULL) {
		s_failedQueue = new PeerAddrQueue;
		if (s_failedQueue != NULL) {
			s_pingQueue = new PeerAddrQueue;
			if (s_pingQueue != NULL) {
				npMatching2SignalingSetPingCallback(pingCallback);
				return 0;
			}
		}
	}
	if (s_lookupQueue != NULL)
		delete s_lookupQueue;
	if (s_failedQueue != NULL)
		delete s_failedQueue;
	if (s_pingQueue != NULL)
		delete s_pingQueue;
	return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
}

int npMatching2PeerAddrTerm(void)
{
	PeerAddrEntry *entry;

	npMatching2SignalingSetPingCallback(NULL);
	for (entry = popEntry(s_lookupQueue); entry != NULL; entry = popEntry(s_lookupQueue))
		delete entry;
	for (entry = popEntry(s_failedQueue); entry != NULL; entry = popEntry(s_failedQueue))
		delete entry;
	for (entry = popEntry(s_pingQueue); entry != NULL; entry = popEntry(s_pingQueue))
		delete entry;
	if (s_lookupQueue != NULL)
		delete s_lookupQueue;
	if (s_failedQueue != NULL)
		delete s_failedQueue;
	if (s_pingQueue != NULL)
		delete s_pingQueue;
	s_lookupQueue = NULL;
	s_failedQueue = NULL;
	s_pingQueue = NULL;
	return 0;
}

/* GetRoomPeerAddr's answer: the peer is pinged next */
static void getRoomPeerAddrCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId reqId,
	SceNpMatching2Event event, int errorCode, const void *data, void *arg)
{
	const struct NpMatching2RoomPeerAddrResponse *response;
	PeerAddrEntry *entry;
	int ret;

	entry = (PeerAddrEntry *)arg;
	response = (const struct NpMatching2RoomPeerAddrResponse *)data;
	if (errorCode < 0) {
		ret = errorCode;
	} else if (response == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_ROOM_NOT_FOUND;
	} else if (response->size < sizeof(response->peerAddr)) {
		ret = NP_MATCHING2_ERROR_SHORT_DATA;
	} else {
		sceClibMemcpy_safe(&entry->peerAddr, &response->peerAddr, sizeof(entry->peerAddr));
		ret = npMatching2PeerAddrCacheUpdate(entry->roomId, &entry->peerAddr);
		if (ret >= 0) {
			pushEntry(s_pingQueue, entry);
			return;
		}
	}
	entry->result = ret;
	pushEntry(s_failedQueue, entry);
}

int npMatching2PeerAddrRequestPingInfo(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RequestId requestId, const SceNpMatching2RequestOptParam *optParam)
{
	PeerAddrEntry *entry;

	if (s_lookupQueue == NULL)
		return SCE_NP_MATCHING2_ERROR_NOT_INITIALIZED;
	entry = new PeerAddrEntry;
	if (entry == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(entry, 0, offsetof(PeerAddrEntry, next));
	entry->ctxId = ctxId;
	entry->roomId = roomId;
	entry->requestId = requestId;
	entry->deadline = sceKernelGetProcessTimeWide() + optParam->timeout;
	sceClibMemcpy_safe(&entry->optParam, optParam, sizeof(entry->optParam));
	pushEntry(s_lookupQueue, entry);
	return 0;
}

/* the requests waiting for an address: from the cache, else asked of the server */
static void updateLookupQueue(void)
{
	PeerAddrEntry *entry;
	SceNpMatching2RoomId roomId;
	SceNpMatching2RequestOptParam optParam;
	int ret;

	if (s_lookupQueue == NULL)
		return;
	for (entry = popEntry(s_lookupQueue); entry != NULL; entry = popEntry(s_lookupQueue)) {
		roomId = entry->roomId;
		if (sceKernelGetProcessTimeWide() > entry->deadline) {
			entry->result = SCE_NP_MATCHING2_ERROR_TIMEDOUT;
			pushEntry(s_failedQueue, entry);
			continue;
		}
		if (npMatching2PeerAddrCacheLookup(roomId, &entry->peerAddr) == 0) {
			pushEntry(s_pingQueue, entry);
			continue;
		}
		sceClibMemset(&optParam, 0, sizeof(optParam));
		optParam.cbFunc = getRoomPeerAddrCallback;
		optParam.cbFuncArg = entry;
		ret = npMatching2GetRoomPeerAddr(entry->ctxId, entry->roomId, &optParam, NULL);
		if (ret < 0) {
			entry->result = ret;
			pushEntry(s_failedQueue, entry);
		}
	}
}

/* the requests with an address: the peer is pinged */
static void updatePingQueue(void)
{
	PeerAddrEntry *entry;
	int ret;

	if (s_pingQueue == NULL)
		return;
	for (entry = popEntry(s_pingQueue); entry != NULL; entry = popEntry(s_pingQueue)) {
		if (sceKernelGetProcessTimeWide() > entry->deadline) {
			entry->result = SCE_NP_MATCHING2_ERROR_TIMEDOUT;
			pushEntry(s_failedQueue, entry);
			continue;
		}
		ret = npMatching2SignalingPing(entry->ctxId, entry->peerAddr.addr, entry->peerAddr.port,
			entry->peerAddr.mappedAddr, entry->peerAddr.mappedPort, entry, &entry->rtt);
		if (ret < 0) {
			entry->result = ret;
			pushEntry(s_failedQueue, entry);
		}
	}
}

/* the requests that ended early: the title hears why */
static void updateFailedQueue(void)
{
	PeerAddrEntry *entry;

	if (s_failedQueue == NULL)
		return;
	for (entry = popEntry(s_failedQueue); entry != NULL; entry = popEntry(s_failedQueue)) {
		entry->optParam.cbFunc(entry->ctxId, entry->requestId,
			SCE_NP_MATCHING2_REQUEST_EVENT_SIGNALING_GET_PING_INFO, entry->result, NULL,
			entry->optParam.cbFuncArg);
		delete entry;
	}
}

void npMatching2PeerAddrUpdate(void)
{
	updateLookupQueue();
	updatePingQueue();
	updateFailedQueue();
}

/* the ping's answer goes to the title */
static void pingCallback(int result, const SceUInt32 *rtt, void *arg)
{
	PeerAddrEntry *entry;
	SceNpMatching2SignalingGetPingInfoResponse response;

	entry = (PeerAddrEntry *)arg;
	if (result < 0) {
		entry->optParam.cbFunc(entry->ctxId, entry->requestId,
			SCE_NP_MATCHING2_REQUEST_EVENT_SIGNALING_GET_PING_INFO, result, NULL,
			entry->optParam.cbFuncArg);
		delete entry;
		return;
	}
	sceClibMemset(&response, 0, sizeof(response));
	response.serverId = NP_MATCHING2_ID_SERVER(entry->roomId);
	response.worldId = (SceNpMatching2WorldId)(entry->roomId >> 32);
	response.roomId = entry->roomId;
	response.rtt = *rtt;
	entry->optParam.cbFunc(entry->ctxId, entry->requestId,
		SCE_NP_MATCHING2_REQUEST_EVENT_SIGNALING_GET_PING_INFO, 0, &response,
		entry->optParam.cbFuncArg);
	delete entry;
}

/* stores an address in an entry; replacing the oldest finds the next oldest */
int npMatching2PeerAddrCacheStore(int index, SceNpMatching2RoomId roomId,
	const struct NpMatching2PeerAddr *peerAddr)
{
	struct PeerAddrCacheEntry *entry;
	SceUInt64 oldest;
	int i;

	entry = &s_cache.entry[index];
	if (entry->valid == true && index == s_cache.oldest) {
		sceClibMemset(&oldest, 0, sizeof(oldest));
		for (i = 0; i <= s_cache.last; i++) {
			if (oldest == 0 || (s_cache.entry[i].valid == true && oldest > s_cache.entry[i].time)) {
				sceClibMemcpy_safe(&oldest, &s_cache.entry[i].time, sizeof(oldest));
				s_cache.oldest = i;
			}
		}
	}
	entry->roomId = roomId;
	sceClibMemcpy_safe(&entry->peerAddr, peerAddr, sizeof(entry->peerAddr));
	entry->time = sceKernelGetProcessTimeWide();
	entry->valid = true;
	return 0;
}

int npMatching2PeerAddrCacheUpdate(SceNpMatching2RoomId roomId,
	const struct NpMatching2PeerAddr *peerAddr)
{
	int last;
	int i;

	last = s_cache.last;
	for (i = 0; i <= last; i++) {
		if (s_cache.entry[i].valid == true && s_cache.entry[i].roomId == roomId) {
			npMatching2PeerAddrCacheStore(i, roomId, peerAddr);
			return 0;
		}
	}
	if ((SceUInt32)last >= PEER_ADDR_CACHE_MAX - 1) {
		npMatching2PeerAddrCacheStore(s_cache.oldest, roomId, peerAddr);
	} else if (last == 0 && !s_cache.entry[last].valid) {
		npMatching2PeerAddrCacheStore(last, roomId, peerAddr);
	} else {
		s_cache.last = last + 1;
		npMatching2PeerAddrCacheStore(last + 1, roomId, peerAddr);
	}
	return 0;
}

int npMatching2PeerAddrCacheLookup(SceNpMatching2RoomId roomId, struct NpMatching2PeerAddr *peerAddr)
{
	int last;
	int i;

	last = s_cache.last;
	for (i = 0; i <= last; i++) {
		if (s_cache.entry[i].valid == true && s_cache.entry[i].roomId == roomId)
			break;
	}
	if (i > last)
		return NP_MATCHING2_ERROR_NOT_FOUND;
	if (peerAddr != NULL)
		sceClibMemcpy_safe(peerAddr, &s_cache.entry[i].peerAddr, sizeof(*peerAddr));
	return 0;
}
