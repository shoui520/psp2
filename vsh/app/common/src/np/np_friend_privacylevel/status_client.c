/*
 * status_client.c: SceNpFriendPrivacyClient / TransactionList, friendlist-status.xml
 * fetcher & XML parser, HTTP digest auth callback, and Sce-Np-Signature HMAC-SHA1 check.
 */
#include "np_friend_privacylevel_internal.h"

typedef struct NpStatusAllocNode {
	void *ptr;
	struct NpStatusAllocNode *next;
} NpStatusAllocNode;

typedef struct NpStatusClient {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	char onlineId[20];			/* +0x0C..+0x1F */
	int httpTemplateId;			/* +0x20 */
	SceUID mutexId;				/* +0x24 */
	char env[16];				/* +0x28..+0x37 */
	char country[4];			/* +0x38..+0x3B */
	SceUInt32 reservedWord;			/* +0x3C */
	SceUInt32 reservedWord2;		/* +0x40 */
	NpStatusAllocNode *allocList;		/* +0x44 */
	struct NpStatusClient *next;		/* +0x48 */
	struct NpStatusClient *prev;		/* +0x4C */
} NpStatusClient;

typedef struct NpStatusTransaction {
	SceInt32 id;				/* +0x00 */
	SceInt32 refCount;			/* +0x04 */
	SceInt32 removed;			/* +0x08 */
	SceUInt32 reservedWord;			/* +0x0C */
	int httpConnId;				/* +0x10 */
	int httpReqId;				/* +0x14 */
	SceInt32 kind;				/* +0x18 */
	SceInt32 aborted;			/* +0x1C */
	NpStatusAllocNode *allocList;		/* +0x20 */
	NpStatusClient *client;			/* +0x24 */
	struct NpStatusTransaction *next;	/* +0x28 */
	struct NpStatusTransaction *prev;	/* +0x2C */
	SceUInt32 reservedWord2;		/* +0x30 */
	SceInt32 reqType;			/* +0x34 */
	void *optArg;				/* +0x38 */
	SceUInt32 reservedWord3;		/* +0x3C */
} NpStatusTransaction;

typedef struct NpFriendStatusParsed {
	SceUInt32 reservedFields[2];		/* +0x00..+0x07 */
	SceInt32 viewStatus;			/* +0x08 */
	SceInt32 updateStatus;			/* +0x0C */
} NpFriendStatusParsed;

typedef struct NpFriendStatusXmlCtx {
	NpXmlParser parser;			/* +0x000 (0x248 B) */
	SceInt32 parseError;			/* +0x248 (dword 146) */
	SceUInt32 parsedFlags;			/* +0x24C (dword 147) */
	NpFriendStatusParsed *out;		/* +0x250 (dword 148) */
} NpFriendStatusXmlCtx;

typedef struct NpStatusNameEntry {
	const char *name;
	SceInt32 value;
} NpStatusNameEntry;

static SceUInt8 s_clientListInit = 0;
static int s_statusLibInit = 0;
static SceUInt8 s_statusAllocInit = 0;
static SceUInt8 s_transListInit = 0;
static SceInt32 s_transCount = 0;
static SceInt32 s_nextTransId = 0x20000000;

static NpStatusNameEntry s_statusNameTable[] = {
	{ "alive", 3 },
	{ "maintenance", 4 },
	{ "end", 2 },
	{ "before", 1 },
	{ NULL, 0 }
};

static SceUID s_clientListMutex;
static NpStatusClient s_clientListHead;
static NpFplAllocator s_statusAlloc;
static SceUID s_transListMutex;
static NpStatusTransaction s_transListHead;

static const NpXmlElement s_statusLevel0Elems[] = {
	{ "npfriend", 0 },
	{ "", 1 }
};
static const NpXmlElement s_statusLevel1Elems[] = {
	{ "update", 0 },
	{ "view", 0 },
	{ "", 1 }
};
static const NpXmlElement *const s_statusLevels[] = {
	s_statusLevel0Elems,
	s_statusLevel1Elems
};
static const NpXmlSchema s_statusSchema = { s_statusLevels, 2 };

static int statusSendHttpRequest(NpStatusTransaction *tx, const void *body, SceSize bodySize,
				 int *sentOut);
static int statusClientListInit(void);
static int statusClientListTerm(void);
static int statusClientCreateInternal(const void *onlineId);
static int statusClientRelease(NpStatusClient *client);
static int statusClientLookup(const char *onlineId, NpStatusClient **clientOut);
static int statusIsInitialized(void);
static int statusAllocInit(const NpFplAllocator *alloc);
static int statusAllocTerm(void);
static void *statusAlloc(SceSize size);
static void statusFree(void *ptr);
static int statusTransListInit(void);
static int statusTransRelease(NpStatusTransaction *tx);
static int statusTransLookup(int transId, NpStatusTransaction **txOut);
static int statusTransDestroyInternal(int transId, int expectedKind);
static int statusTransListTerm(void);
static int statusTransTrackAlloc(NpStatusTransaction *tx, void *ptr);
static int statusTransCreateInternal(NpStatusClient *client, int reqType, int kind, void *optArg);
static int statusParseXmlChunk(NpFriendStatusXmlCtx *xmlCtx, const char *data, int size);
static int statusXmlCallback(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
			     const char *name, const char *value, void *arg);
static int statusOpenHttpRequest(const char *url, int method, NpStatusTransaction *tx,
				 SceSize contentLen);
static int statusOpenFriendListUrl(NpStatusTransaction *tx, int endpointId, void *optArg,
				   SceSize contentLen);
static int statusCloseHttpRequest(NpStatusTransaction *tx);
static int statusHttpAuthCallback(int request, SceHttpAuthType authType, const char *realm,
				  char *username, char *password, SceBool needEntity,
				  SceUChar8 **entityBody, SceSize *entitySize, SceBool *save,
				  void *userArg);
static int statusRecvAndParseResponse(NpStatusTransaction *tx, NpFriendStatusXmlCtx *xmlCtx,
				      int sigMode, SceUInt64 *remainingOut);
static int statusRecvAndParseWrapper(NpStatusTransaction *tx, NpFriendStatusXmlCtx *xmlCtx,
				     int sigMode, SceUInt64 *remainingOut);
static int statusVerifyHmacSignature(const void *body, SceSize bodySize, const SceUInt8 *sig,
				     int sigMode);
static int statusReadExact(NpStatusTransaction *tx, SceUInt8 *buf, SceSize size,
			   SceSize *actualOut);
static int statusReadCommentSignature(NpStatusTransaction *tx, SceUInt8 *sigOut,
				      SceUInt64 *contentLen);
static int statusReadResponseHeaders(NpStatusTransaction *tx, int *statusCodeOut,
				     SceUInt64 *contentLenOut, SceSize *infoLenOut,
				     SceUInt8 *sigOut, int sigMode);
static SceSize statusStrlcat(char *dst, const char *src, SceSize dstSize);
static void statusHmacSha1(const void *key, SceSize keyLen, const void *data, SceSize dataLen,
			   SceUInt8 *digestOut);

static int statusSendHttpRequest(NpStatusTransaction *tx, const void *body, SceSize bodySize,
				 int *sentOut)
{
	if (tx->aborted == 1)
		return SCE_NP_COMMUNITY_ERROR_ABORTED;
	int ret = sceHttpSendRequest(tx->httpReqId, body, bodySize);
	if (ret >= 0 && sentOut != NULL)
		*sentOut = ret;
	return ret;
}

int statusClientCreate(const void *onlineId)
{
	if (statusIsInitialized() == 1)
		return statusClientCreateInternal(onlineId);
	return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
}

int statusClientSetEnvAndCountry(const void *onlineId, const char *env, const char *country)
{
	NpStatusClient *client = NULL;
	int ret;

	if (statusIsInitialized() != 1) {
		ret = SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	} else if (env == NULL || country == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	} else {
		ret = statusClientLookup((const char *)onlineId, &client);
		if (ret >= 0) {
			sceClibStrncpy(client->env, env, 15);
			sceClibStrncpy(client->country, country, 2);
			ret = 0;
		}
	}

	if (client != NULL)
		statusClientRelease(client);
	return ret;
}

int statusClientCreateTransaction(const void *onlineId, int reqType, void *optArg)
{
	NpStatusClient *client = NULL;
	int ret;

	if (statusIsInitialized() != 1) {
		ret = SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	} else {
		ret = statusClientLookup((const char *)onlineId, &client);
		if (ret >= 0) {
			ret = statusTransCreateInternal(client, reqType, 1, optArg);
			if (ret >= 0)
				return ret;
		}
	}

	if (client != NULL)
		statusClientRelease(client);
	return ret;
}

int statusClientAbortTransaction(int transId)
{
	NpStatusTransaction *tx = NULL;
	int ret = statusTransLookup(transId, &tx);
	if (ret >= 0) {
		if (tx == NULL)
			return ret;
		tx->aborted = 1;
		if (tx->httpReqId != 0)
			ret = sceHttpAbortRequest(tx->httpReqId);
	}
	if (tx != NULL)
		statusTransRelease(tx);
	return ret;
}

int statusClientDestroyTransaction(int transId)
{
	return statusTransDestroyInternal(transId, 1);
}

static int statusClientListInit(void)
{
	if (s_clientListInit != 0)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	sceClibMemset(&s_clientListHead, 0, sizeof(s_clientListHead));
	s_clientListHead.id = 0x10000000;
	SceUID mid = sceKernelCreateMutex("SceNpFriendPrivacyClientList", 2u, 0, NULL);
	if (mid < 0)
		return mid;

	s_clientListMutex = mid;
	s_clientListInit = 1;
	return 0;
}

static int statusClientListTerm(void)
{
	if (s_clientListInit != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	NpStatusClient *cur = s_clientListHead.next;
	while (cur != NULL) {
		NpStatusClient *next = cur->next;
		if (cur->prev != NULL)
			cur->prev->next = cur->next;
		if (cur->next != NULL)
			cur->next->prev = cur->prev;

		NpStatusAllocNode *an = cur->allocList;
		while (an != NULL) {
			NpStatusAllocNode *nextAn = an->next;
			statusFree(an->ptr);
			statusFree(an);
			an = nextAn;
		}
		if (cur->httpTemplateId > 0) {
			sceHttpDeleteTemplate(cur->httpTemplateId);
			cur->httpTemplateId = 0;
		}
		sceKernelDeleteMutex(cur->mutexId);
		statusFree(cur);
		cur = next;
	}

	sceKernelUnlockMutex(s_clientListMutex, 1);
	sceKernelDeleteMutex(s_clientListMutex);
	s_clientListInit = 0;
	return 0;
}

static int statusClientCreateInternal(const void *onlineId)
{
	NpStatusClient *client = (NpStatusClient *)statusAlloc(sizeof(NpStatusClient));
	int ret;

	if (client != NULL) {
		sceClibMemset(client, 0, sizeof(*client));
		sceClibMemcpy_safe(client->onlineId, onlineId, sizeof(client->onlineId));
		SceUID mid = sceKernelCreateMutex("SceNpFriendPrivacyClient", 2u, 0, NULL);
		if (mid >= 0)
			client->mutexId = mid;
		ret = mid;
		if (mid >= 0) {
			int tmpl = sceHttpCreateTemplate("PSP2Community-agent/1.0.0 libhttp/1.0.0",
							 SCE_HTTP_VERSION_1_0, SCE_TRUE);
			ret = tmpl;
			if (tmpl < 0) {
				if (client->httpTemplateId > 0)
					sceHttpDeleteTemplate(client->httpTemplateId);
			} else {
				client->httpTemplateId = tmpl;
				sceHttpSetAcceptEncodingGZIPEnabled(tmpl, SCE_FALSE);
				ret = 0;
			}

			if (ret >= 0) {
				NpStatusClient *scan = s_clientListHead.next;
				ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
				if (ret >= 0) {
					while (scan != NULL) {
						if (sceClibStrncasecmp(scan->onlineId,
								       client->onlineId, 16) == 0 &&
						    scan->removed == 0) {
							ret = SCE_NP_COMMUNITY_ERROR_CLIENT_HANDLE_ALREADY_EXISTS;
							goto unlock_client;
						}
						scan = scan->next;
					}

					NpStatusClient *prev = &s_clientListHead;
					NpStatusClient *cur = s_clientListHead.next;
					SceInt32 idVal = s_clientListHead.id;
					while (cur != NULL) {
						if (cur->id != idVal + 1)
							break;
						prev = cur;
						cur = cur->next;
						idVal = prev->id;
					}

					if (idVal <= 0x20000000) {
						ret = idVal + 1;
						client->id = ret;
						client->prev = prev;
						client->next = prev->next;
						if (prev->next != NULL)
							prev->next->prev = client;
						prev->next = client;
					} else {
						ret = SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;
					}
unlock_client:
					sceKernelUnlockMutex(s_clientListMutex, 1);
				}
				if (ret >= 0)
					return client->id;
			}
		}
	} else {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	}

	if (client != NULL) {
		if (client->httpTemplateId > 0) {
			sceHttpDeleteTemplate(client->httpTemplateId);
			client->httpTemplateId = 0;
		}
		if (client->mutexId > 0)
			sceKernelDeleteMutex(client->mutexId);
		statusFree(client);
	}
	return ret;
}

static int statusClientRelease(NpStatusClient *client)
{
	if (client == NULL)
		return 0;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	SceInt32 refs = client->refCount - 1;
	client->refCount = refs;
	if (client->removed == 1 && refs == 0) {
		if (client->prev != NULL)
			client->prev->next = client->next;
		if (client->next != NULL)
			client->next->prev = client->prev;

		NpStatusAllocNode *an = client->allocList;
		while (an != NULL) {
			NpStatusAllocNode *nextAn = an->next;
			statusFree(an->ptr);
			statusFree(an);
			an = nextAn;
		}
		if (client->httpTemplateId > 0) {
			sceHttpDeleteTemplate(client->httpTemplateId);
			client->httpTemplateId = 0;
		}
		sceKernelDeleteMutex(client->mutexId);
		statusFree(client);
	}
	return sceKernelUnlockMutex(s_clientListMutex, 1);
}

static int statusClientLookup(const char *onlineId, NpStatusClient **clientOut)
{
	*clientOut = NULL;
	NpStatusClient *cur = s_clientListHead.next;
	if (onlineId == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (cur != NULL) {
		if (sceClibStrncasecmp(cur->onlineId, onlineId, 16) == 0 && cur->removed == 0) {
			ret = 0;
			++cur->refCount;
			*clientOut = cur;
			break;
		}
		cur = cur->next;
	}
	sceKernelUnlockMutex(s_clientListMutex, 1);
	if (cur == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ONLINE_ID;
	return ret;
}

int statusClientInit(const NpFplAllocator *alloc)
{
	int ret;

	if (s_statusLibInit == 1)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	ret = statusAllocInit(alloc);
	if (ret >= 0) {
		ret = statusClientListInit();
		if (ret >= 0) {
			ret = statusTransListInit();
			if (ret >= 0) {
				s_statusLibInit = 1;
				return 0;
			}
			statusClientListTerm();
		}
		statusAllocTerm();
	}
	return ret;
}

int statusClientTerm(void)
{
	int clientsClosed = 0;
	int ret;

	if (s_statusLibInit == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	ret = statusTransListTerm();
	if (ret >= 0) {
		ret = statusClientListTerm();
		if (ret >= 0) {
			clientsClosed = 1;
			ret = statusAllocTerm();
			if (ret >= 0) {
				s_statusLibInit = 0;
				return 0;
			}
		}
		statusTransListInit();
		if (clientsClosed == 1)
			statusClientListInit();
	}
	return ret;
}

static int statusIsInitialized(void)
{
	return s_statusLibInit;
}

static int statusAllocInit(const NpFplAllocator *alloc)
{
	if (s_statusAllocInit == 1)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;
	s_statusAlloc.allocFunc = alloc->allocFunc;
	s_statusAlloc.freeFunc = alloc->freeFunc;
	s_statusAllocInit = 1;
	return 0;
}

static int statusAllocTerm(void)
{
	if (s_statusAllocInit == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	s_statusAllocInit = 0;
	s_statusAlloc.allocFunc = NULL;
	s_statusAlloc.freeFunc = NULL;
	return 0;
}

static void *statusAlloc(SceSize size)
{
	return s_statusAlloc.allocFunc(size);
}

static void statusFree(void *ptr)
{
	s_statusAlloc.freeFunc(ptr);
}

static int statusTransListInit(void)
{
	if (s_transListInit != 0)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	sceClibMemset(&s_transListHead, 0, sizeof(s_transListHead));
	s_transListHead.id = 0x20000000;
	SceUID mid = sceKernelCreateMutex("SceNpFriendPrivacyTransactionList", 2u, 0, NULL);
	if (mid < 0)
		return mid;

	s_transListMutex = mid;
	s_transListInit = 1;
	return 0;
}

static inline int statusTransReleaseInline(NpStatusTransaction *tx)
{
	int ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	SceInt32 refs = tx->refCount - 1;
	tx->refCount = refs;
	if (tx->removed == 1 && refs == 0) {
		statusCloseHttpRequest(tx);
		statusClientRelease(tx->client);
		NpStatusAllocNode *an = tx->allocList;
		tx->allocList = NULL;
		tx->client = NULL;
		while (an != NULL) {
			NpStatusAllocNode *nextAn = an->next;
			statusFree(an->ptr);
			statusFree(an);
			an = nextAn;
		}
		statusFree(tx);
		--s_transCount;
	}
	return sceKernelUnlockMutex(s_transListMutex, 1);
}

static int statusTransRelease(NpStatusTransaction *tx)
{
	return statusTransReleaseInline(tx);
}

static inline int statusTransLookupInline(int transId, NpStatusTransaction **txOut)
{
	*txOut = NULL;
	NpStatusTransaction *cur = &s_transListHead;
	if (transId == 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;

	int ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (cur != NULL) {
		if (cur->id == transId) {
			ret = 0;
			*txOut = cur;
			++cur->refCount;
			break;
		}
		if (cur->id > transId) {
			*txOut = NULL;
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_ID;
			break;
		}
		cur = cur->next;
	}
	sceKernelUnlockMutex(s_transListMutex, 1);
	if (cur == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;
	return ret;
}

static int statusTransLookup(int transId, NpStatusTransaction **txOut)
{
	return statusTransLookupInline(transId, txOut);
}

static int statusTransDestroyInternal(int transId, int expectedKind)
{
	NpStatusTransaction *tx;
	int ret = statusTransLookupInline(transId, &tx);
	if (ret < 0)
		goto release;
	if (tx == NULL)
		return ret;
	if (tx->kind != expectedKind) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ID;
		goto release;
	}

	statusClientAbortTransaction(transId);
	ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret < 0)
		goto release;

	if (tx->prev != NULL)
		tx->prev->next = tx->next;
	if (tx->next != NULL)
		tx->next->prev = tx->prev;
	tx->removed = 1;
	sceKernelUnlockMutex(s_transListMutex, 1);
	statusTransReleaseInline(tx);
	return 0;

release:
	if (tx != NULL)
		statusTransReleaseInline(tx);
	return ret;
}

static int statusTransListTerm(void)
{
	if (s_transListInit != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpStatusTransaction *cur = s_transListHead.next;
	while (cur != NULL) {
		NpStatusTransaction *next = cur->next;
		statusTransDestroyInternal(cur->id, 1);
		cur = next;
	}
	sceKernelDeleteMutex(s_transListMutex);
	s_transListInit = 0;
	return 0;
}

static inline int statusTransTrackAllocInline(NpStatusTransaction *tx, void *ptr)
{
	if (ptr == NULL)
		return 0;

	NpStatusAllocNode *node = (NpStatusAllocNode *)statusAlloc(sizeof(NpStatusAllocNode));
	int ret;
	if (node != NULL) {
		ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
		if (ret >= 0) {
			node->ptr = ptr;
			node->next = tx->allocList;
			tx->allocList = node;
			sceKernelUnlockMutex(s_transListMutex, 1);
			return 0;
		}
	} else {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	}

	if (node != NULL)
		statusFree(node);
	return ret;
}

static int statusTransTrackAlloc(NpStatusTransaction *tx, void *ptr)
{
	return statusTransTrackAllocInline(tx, ptr);
}

static int statusTransCreateInternal(NpStatusClient *client, int reqType, int kind, void *optArg)
{
	NpStatusTransaction *tx =
		(NpStatusTransaction *)statusAlloc(sizeof(NpStatusTransaction));
	int ret;

	if (tx == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto fail;
	}
	sceClibMemset(tx, 0, sizeof(*tx));
	tx->client = client;
	tx->reqType = reqType;
	tx->optArg = optArg;
	tx->kind = kind;

	if (optArg != NULL) {
		ret = statusTransTrackAllocInline(tx, optArg);
		if (ret < 0)
			goto fail;
	}

	ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret >= 0) {
		NpStatusTransaction *tail = &s_transListHead;
		for (NpStatusTransaction *p = s_transListHead.next; p != NULL; p = p->next)
			tail = p;

		SceInt32 id = ++s_nextTransId;
		++s_transCount;
		if (tail->id > 0x2FFFFFFF) {
			id = 0x20000001;
			s_nextTransId = 0x20000001;
		}
		tx->id = id;
		tx->next = NULL;
		tx->prev = tail;
		tail->next = tx;
		sceKernelUnlockMutex(s_transListMutex, 1);
		ret = id;
	}
	if (ret >= 0)
		return tx->id;

fail:
	if (tx != NULL) {
		NpStatusAllocNode *an = tx->allocList;
		tx->allocList = NULL;
		while (an != NULL) {
			NpStatusAllocNode *nextAn = an->next;
			statusFree(an->ptr);
			statusFree(an);
			an = nextAn;
		}
		statusFree(tx);
	}
	return ret;
}

static int statusParseXmlChunk(NpFriendStatusXmlCtx *xmlCtx, const char *data, int size)
{
	int ret = SceNpCommon_88B18A5B(&xmlCtx->parser, data, size);
	if (ret >= 0) {
		SceUInt32 flags = xmlCtx->parsedFlags;
		if ((flags & 1u) != 0 && (flags & 4u) != 0 && (flags & 2u) != 0 &&
		    (flags & 8u) != 0 && (flags & 0x10u) != 0)
			return 0;
		return NP_FPL_ERR_BAD_RESPONSE;
	}
	return ret;
}

int statusClientFetchFriendListStatus(int transId, NpFplStatusNode **listOut)
{
	NpStatusTransaction *tx;
	NpFriendStatusParsed parsed;
	NpFriendStatusXmlCtx xmlCtx;
	int ret;

	ret = statusTransLookup(transId, &tx);
	if (ret < 0)
		goto done;
	if (tx == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto done;
	}
	if (listOut == NULL && tx->reqType != 1) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		goto done;
	}

	ret = statusOpenFriendListUrl(tx, 51, tx->optArg, 0);
	if (ret < 0)
		goto done;

	ret = statusSendHttpRequest(tx, NULL, 0, NULL);
	if (ret < 0)
		goto done;

	sceClibMemset(&xmlCtx, 0, sizeof(xmlCtx));
	ret = SceNpCommon_650D111B(&xmlCtx.parser, &s_statusSchema, statusXmlCallback, &xmlCtx);
	if (ret >= 0) {
		xmlCtx.out = &parsed;
		ret = 0;
	}
	if (ret < 0)
		goto done;

	ret = statusRecvAndParseWrapper(tx, &xmlCtx, 9, NULL);
	if (ret < 0)
		goto done;

	statusCloseHttpRequest(tx);
	if (listOut == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
		goto done;
	}

	NpFplStatusNode *nodes = (NpFplStatusNode *)statusAlloc(sizeof(NpFplStatusNode) * 2);
	if (nodes != NULL) {
		sceClibMemset(nodes, 0, sizeof(NpFplStatusNode) * 2);
		nodes[0].next = &nodes[1];
		nodes[0].kind = 0;
		nodes[1].kind = 1;

		for (NpFplStatusNode *n = nodes; n != NULL; n = n->next) {
			if (n->kind == 0) {
				n->status = xmlCtx.out->updateStatus;
			} else if (n->kind == 1) {
				n->status = xmlCtx.out->viewStatus;
			} else {
				ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
				goto free_nodes;
			}
		}

		ret = statusTransTrackAlloc(tx, nodes);
		if (ret >= 0) {
			*listOut = nodes;
			ret = 0;
			goto done;
		}
	} else {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	}

free_nodes:
	if (nodes != NULL)
		statusFree(nodes);

done:
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
		statusTransRelease(tx);
	}
	return ret;
}

static int statusXmlCallback(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
			     const char *name, const char *value, void *arg)
{
	(void)parser;
	NpFriendStatusXmlCtx *ctx = (NpFriendStatusXmlCtx *)arg;

	if (event == NP_XML_EVENT_START && depth == 1 && index == 0 &&
	    sce_paf_strcmp("update", name) == 0) {
		ctx->parsedFlags |= 1u;
	} else if (event == NP_XML_EVENT_ATTRIBUTE && depth == 1 && index == 0 &&
		   sce_paf_strcmp("status", name) == 0) {
		int i = 0;
		while (s_statusNameTable[i].name != NULL) {
			if (sceClibStrncmp(s_statusNameTable[i].name, value, 4) == 0) {
				ctx->out->updateStatus = s_statusNameTable[i].value;
				break;
			}
			++i;
		}
		if (s_statusNameTable[i].name != NULL)
			ctx->parsedFlags |= 2u;
		else
			ctx->parseError = NP_FPL_ERR_STATUS_UNKNOWN_VALUE;
	} else if (event == NP_XML_EVENT_START && depth == 1 && index == 1 &&
		   sce_paf_strcmp("view", name) == 0) {
		ctx->parsedFlags |= 4u;
	} else if (event == NP_XML_EVENT_ATTRIBUTE && depth == 1 && index == 1 &&
		   sce_paf_strcmp("status", name) == 0) {
		int i = 0;
		while (s_statusNameTable[i].name != NULL) {
			if (sceClibStrncmp(s_statusNameTable[i].name, value, 4) == 0) {
				ctx->out->viewStatus = s_statusNameTable[i].value;
				break;
			}
			++i;
		}
		if (s_statusNameTable[i].name != NULL)
			ctx->parsedFlags |= 8u;
		else
			ctx->parseError = NP_FPL_ERR_STATUS_UNKNOWN_VALUE;
	} else if (event == NP_XML_EVENT_END && depth == 0 && index == 0) {
		if ((ctx->parsedFlags & 1u) != 0 && (ctx->parsedFlags & 4u) != 0 &&
		    (ctx->parsedFlags & 2u) != 0 && (ctx->parsedFlags & 8u) != 0)
			ctx->parsedFlags |= 0x10u;
		else
			return NP_FPL_ERR_BAD_RESPONSE;
	}
	return 0;
}

static int statusOpenHttpRequest(const char *url, int method, NpStatusTransaction *tx,
				 SceSize contentLen)
{
	int ret = sceHttpCreateConnectionWithURL(tx->client->httpTemplateId, url, SCE_TRUE);
	if (ret < 0)
		goto fail;
	tx->httpConnId = ret;

	ret = sceHttpCreateRequestWithURL(ret, method, url, 0);
	if (ret < 0)
		goto fail;
	tx->httpReqId = ret;

	ret = sceHttpSetAuthInfoCallback(ret, statusHttpAuthCallback, NULL);
	if (ret < 0)
		goto fail;

	sceHttpSetConnectTimeOut(tx->httpReqId, 30000000u);
	sceHttpSetSendTimeOut(tx->httpReqId, 120000000u);
	sceHttpSetRecvTimeOut(tx->httpReqId, 120000000u);
	sceHttpRemoveRequestHeader(tx->httpReqId, "Accept");
	sceHttpRemoveRequestHeader(tx->httpReqId, "Accept-Encoding");
	sceHttpRemoveRequestHeader(tx->httpReqId, "Accept-Charset");
	if (contentLen != 0)
		sceHttpSetRequestContentLength(tx->httpReqId, (SceULong64)contentLen);
	return 0;

fail:
	if (tx->httpReqId > 0) {
		sceHttpDeleteRequest(tx->httpReqId);
		tx->httpReqId = 0;
	}
	if (tx->httpConnId > 0) {
		sceHttpDeleteConnection(tx->httpConnId);
		tx->httpConnId = 0;
	}
	return ret;
}

static int statusOpenFriendListUrl(NpStatusTransaction *tx, int endpointId, void *optArg,
				   SceSize contentLen)
{
	(void)endpointId;
	(void)optArg;
	SceSize len = sceClibStrnlen("http://", 0x7FFFFFFFu) +
		      sceClibStrnlen("static-resource.", 0x7FFFFFFFu) +
		      sceClibStrnlen(tx->client->env, 0x7FFFFFFFu) +
		      sceClibStrnlen(".community.playstation.net", 0x7FFFFFFFu) +
		      sceClibStrnlen("/np/resource/friendlist/friendlist-status.xml", 0x7FFFFFFFu) +
		      1;

	char *url = (char *)statusAlloc(len);
	if (url == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;

	sceClibMemset(url, 0, len);
	sceClibStrncpy(url, "http://", 7);
	statusStrlcat(url, "static-resource.", len);
	statusStrlcat(url, tx->client->env, len);
	statusStrlcat(url, ".community.playstation.net", len);
	statusStrlcat(url, "/np/resource/friendlist/friendlist-status.xml", len);

	int ret = statusOpenHttpRequest(url, SCE_HTTP_METHOD_GET, tx, contentLen);
	statusFree(url);
	return ret;
}

static int statusCloseHttpRequest(NpStatusTransaction *tx)
{
	if (tx->httpReqId > 0) {
		sceHttpDeleteRequest(tx->httpReqId);
		tx->httpReqId = 0;
	}
	if (tx->httpConnId > 0) {
		sceHttpDeleteConnection(tx->httpConnId);
		tx->httpConnId = 0;
	}
	return 0;
}

static int statusHttpAuthCallback(int request, SceHttpAuthType authType, const char *realm,
				  char *username, char *password, SceBool needEntity,
				  SceUChar8 **entityBody, SceSize *entitySize, SceBool *save,
				  void *userArg)
{
	(void)request;
	(void)needEntity;
	(void)entityBody;
	(void)entitySize;
	(void)userArg;

	/* Masked with XOR 0x7F (0x810064FC and 0x8100651C) */
	const SceUInt8 basicPwMasked[32] = {
		0x46, 0x24, 0x28, 0x3A, 0x15, 0x13, 0x5D, 0x22,
		0x4B, 0x25, 0x31, 0x16, 0x3F, 0x16, 0x3F, 0x4B,
		0x1D, 0x3D, 0x1A, 0x46, 0x1A, 0x06, 0x08, 0x0E,
		0x1A, 0x08, 0x42, 0x14, 0x09, 0x57, 0x4D, 0x51
	};
	const SceUInt8 rankingPwMasked[32] = {
		0x21, 0x2D, 0x18, 0x1B, 0x1D, 0x0E, 0x2A, 0x23,
		0x04, 0x4C, 0x4B, 0x19, 0x4F, 0x25, 0x26, 0x3F,
		0x4B, 0x4D, 0x4C, 0x44, 0x58, 0x3C, 0x31, 0x4C,
		0x15, 0x4C, 0x5C, 0x41, 0x32, 0x38, 0x1E, 0x08
	};

	if (save != NULL)
		*save = SCE_FALSE;
	if (authType != SCE_HTTP_AUTH_DIGEST || username == NULL || password == NULL)
		return -1;
	if (realm == NULL)
		return -1;

	const char *userStr;
	const SceUInt8 *pwSrc;
	if (sceClibStrncmp(realm, "c7y-basic", sceClibStrnlen("c7y-basic", 0x7FFFFFFFu)) == 0) {
		userStr = "c7y-basic03";
		pwSrc = basicPwMasked;
	} else if (sceClibStrncmp(realm, "c7y-ranking",
				  sceClibStrnlen("c7y-ranking", 0x7FFFFFFFu)) == 0) {
		userStr = "c7y-ranking03";
		pwSrc = rankingPwMasked;
	} else {
		return -1;
	}

	sceClibStrncpy(username, userStr, sceClibStrnlen(userStr, 0x7FFFFFFFu) + 1);
	for (int i = 0; i < 32; ++i)
		password[i] = (char)(pwSrc[i] ^ 0x7Fu);
	password[32] = '\0';
	return 0;
}

static int statusRecvAndParseResponse(NpStatusTransaction *tx, NpFriendStatusXmlCtx *xmlCtx,
				      int sigMode, SceUInt64 *remainingOut)
{
	int statusCode;
	SceUInt64 contentLen = 0;
	SceSize infoLen = 0;
	SceSize bytesRead = 0;
	SceUInt8 sig[20];
	SceUInt8 hasInfoLen = 0;
	void *buf = NULL;
	int ret;

	ret = statusReadResponseHeaders(tx, &statusCode, &contentLen, &infoLen, sig, sigMode);
	if (ret < 0)
		goto fail;

	if (contentLen == 0) {
		ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		goto fail;
	}

	if (infoLen != 0) {
		hasInfoLen = 1;
		if ((SceUInt64)infoLen > contentLen) {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			goto fail;
		}
		if (remainingOut != NULL)
			*remainingOut = contentLen - infoLen;
	} else {
		if (contentLen > NP_FPL_MAX_STATUS_BODY_SIZE) {
			ret = SCE_NP_COMMUNITY_ERROR_BODY_TOO_LARGE;
			goto fail;
		}
		infoLen = (SceSize)contentLen;
		if (remainingOut != NULL)
			*remainingOut = 0;
	}

	if (infoLen > NP_FPL_MAX_STATUS_BODY_SIZE) {
		ret = SCE_NP_COMMUNITY_ERROR_BODY_TOO_LARGE;
		goto fail;
	}

	buf = statusAlloc(infoLen);
	if (buf == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto fail;
	}
	if (tx->aborted == 1) {
		ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
		goto fail;
	}

	ret = statusReadExact(tx, (SceUInt8 *)buf, infoLen, &bytesRead);
	if (ret < 0)
		goto fail;
	if (bytesRead != infoLen) {
		ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		goto fail;
	}

	if (hasInfoLen == 0)
		statusCloseHttpRequest(tx);

	ret = statusVerifyHmacSignature(buf, infoLen, sig, sigMode);
	if (ret < 0)
		goto fail;

	ret = statusParseXmlChunk(xmlCtx, (const char *)buf, (int)infoLen);
	if (ret >= 0) {
		statusFree(buf);
		return 0;
	}

fail:
	statusCloseHttpRequest(tx);
	if (buf != NULL)
		statusFree(buf);
	return ret;
}

static int statusRecvAndParseWrapper(NpStatusTransaction *tx, NpFriendStatusXmlCtx *xmlCtx,
				     int sigMode, SceUInt64 *remainingOut)
{
	return statusRecvAndParseResponse(tx, xmlCtx, sigMode, remainingOut);
}

static int statusVerifyHmacSignature(const void *body, SceSize bodySize, const SceUInt8 *sig,
				     int sigMode)
{
	/* Masked with XOR 0x7F (0x81006600) */
	SceUInt8 keyMasked[20] = {
		0xB6, 0x62, 0x7A, 0xE4, 0x42, 0x2F, 0x9D, 0x81,
		0xE1, 0x42, 0x1F, 0xA2, 0xB1, 0xDB, 0x02, 0x84,
		0x1E, 0x64, 0xB9, 0x33
	};
	SceUInt8 key[20];
	SceUInt8 digest[20];

	if (sigMode != 9)
		return SCE_NP_COMMUNITY_ERROR_UNKNOWN_TYPE;

	sceClibMemset(digest, 0, sizeof(digest));
	SceSize paddedSize = bodySize + ((64u - (bodySize & 0x3Fu)) & 0x3Fu);
	void *padded = statusAlloc(paddedSize);
	if (padded == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;

	sceClibMemset(padded, 0, paddedSize);
	sceClibMemcpy_safe(padded, body, bodySize);
	for (int i = 0; i < 20; ++i)
		key[i] = (SceUInt8)(keyMasked[i] ^ 0x7Fu);

	statusHmacSha1(key, sizeof(key), padded, paddedSize, digest);
	statusFree(padded);

	if (sceClibMemcmp(sig, digest, sizeof(digest)) != 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_SIGNATURE;
	return 0;
}

static inline int statusReadExactInline(NpStatusTransaction *tx, SceUInt8 *buf, SceSize size,
					SceSize *actualOut)
{
	SceSize remaining = size;
	int ret = 0;

	while (remaining != 0) {
		if (tx->aborted == 1)
			return SCE_NP_COMMUNITY_ERROR_ABORTED;
		ret = sceHttpReadData(tx->httpReqId, buf + (size - remaining), remaining);
		if (ret < 0)
			return ret;
		if (ret == 0)
			break;
		remaining -= (SceSize)ret;
	}
	*actualOut = size - remaining;
	return ret;
}

static int statusReadExact(NpStatusTransaction *tx, SceUInt8 *buf, SceSize size,
			   SceSize *actualOut)
{
	return statusReadExactInline(tx, buf, size, actualOut);
}

static int statusReadCommentSignature(NpStatusTransaction *tx, SceUInt8 *sigOut,
				      SceUInt64 *contentLen)
{
	char hexPair[4];
	char lineBuf[68];
	SceSize actual = 0;
	int ret;

	if (tx->aborted == 1)
		return SCE_NP_COMMUNITY_ERROR_ABORTED;

	ret = statusReadExactInline(tx, (SceUInt8 *)lineBuf, 65, &actual);
	if (ret < 0)
		return ret;
	if (actual != 65)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	SceSize consumed = 65;
	SceSize prefixLen = sceClibStrnlen("<!--", 0x7FFFFFFFu) +
			    sceClibStrnlen("Sce-Np-Signature", 0x7FFFFFFFu) +
			    sceClibStrnlen(": ", 0x7FFFFFFFu);
	if (sceClibStrncasecmp(lineBuf, "<!--Sce-Np-Signature: ", prefixLen) != 0)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	if (65u - prefixLen < 40u)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	const char *p = lineBuf + prefixLen;
	for (int i = 0; i < 20; ++i) {
		sceClibMemcpy_safe(hexPair, p, 2);
		hexPair[2] = '\0';
		unsigned int byteVal = (unsigned int)SceNpCommon_4C4AA451(hexPair, NULL, 16);
		if (byteVal >= 0x100u)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		sigOut[i] = (SceUInt8)byteVal;
		p += 2;
	}

	ret = statusReadExactInline(tx, (SceUInt8 *)lineBuf, 1, &actual);
	if (ret < 0)
		return ret;
	if (actual != 1)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	++consumed;

	if (lineBuf[0] == '\r') {
		ret = statusReadExactInline(tx, (SceUInt8 *)lineBuf, 1, &actual);
		if (ret < 0)
			return ret;
		if (actual != 1)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		++consumed;
	}

	if (lineBuf[0] != '\n')
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	*contentLen -= consumed;
	return 0;
}

static int statusReadResponseHeaders(NpStatusTransaction *tx, int *statusCodeOut,
				     SceUInt64 *contentLenOut, SceSize *infoLenOut,
				     SceUInt8 *sigOut, int sigMode)
{
	char hexPair[4];
	char *headers = NULL;
	SceSize headersSize = 0;
	const char *fieldVal = NULL;
	SceSize fieldLen = 0;
	int ret;

	if (sigMode != 1 && sigOut == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;

	ret = sceHttpGetStatusCode(tx->httpReqId, statusCodeOut);
	if (ret < 0)
		return ret;

	if (*statusCodeOut != 200) {
		if (sigMode == 3 || sigMode == 4)
			return SCE_NP_COMMUNITY_SERVER_ERROR_NO_SUCH_TITLE;
		if (tx->reqType == 27) {
			*contentLenOut = 0;
			return 0;
		}
		return SCE_NP_COMMUNITY_ERROR_HTTP_SERVER;
	}

	ret = sceHttpGetResponseContentLength(tx->httpReqId, contentLenOut);
	if (ret < 0)
		return ret;

	ret = sceHttpGetAllResponseHeaders(tx->httpReqId, &headers, &headersSize);
	if (ret < 0)
		return ret;

	if (sceHttpParseResponseHeader(headers, headersSize, "Sce-Np-Info-Length",
				       &fieldVal, &fieldLen) >= 0 && infoLenOut != NULL) {
		*infoLenOut = (SceSize)SceNpCommon_5B770B80(fieldVal, NULL, 10);
	}

	if (sigMode == 2 &&
	    sceHttpParseResponseHeader(headers, headersSize, "Sce-Np-Signature",
				       &fieldVal, &fieldLen) >= 0 && sigOut != NULL) {
		if (fieldLen < 40u)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		for (int i = 0; i < 20; ++i) {
			sceClibMemcpy_safe(hexPair, fieldVal + i * 2, 2);
			hexPair[2] = '\0';
			unsigned int byteVal =
				(unsigned int)SceNpCommon_4C4AA451(hexPair, NULL, 16);
			if (byteVal >= 0x100u)
				return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			sigOut[i] = (SceUInt8)byteVal;
		}
	}

	if (sigMode == 4 || sigMode == 3 || sigMode == 5 || sigMode == 6 ||
	    sigMode == 7 || sigMode == 9 || sigMode == 8) {
		ret = statusReadCommentSignature(tx, sigOut, contentLenOut);
		if (ret < 0)
			return ret;
	}
	return 0;
}

static SceSize statusStrlcat(char *dst, const char *src, SceSize dstSize)
{
	SceSize srcLen = sceClibStrnlen(src, 0x7FFFFFFFu);
	SceSize dstLen = sceClibStrnlen(dst, 0x7FFFFFFFu);

	if (dstSize == 0)
		return 0;
	if (dstSize > dstLen + 1) {
		SceSize copyLen = dstSize - dstLen - 1;
		if (copyLen > srcLen)
			copyLen = srcLen;
		sceClibMemcpy_safe(dst + dstLen, src, copyLen);
		dst[dstLen + copyLen] = '\0';
		return dstLen + copyLen;
	}
	dst[dstSize] = '\0';
	return dstSize - 1;
}

static void statusHmacSha1(const void *key, SceSize keyLen, const void *data, SceSize dataLen,
			   SceUInt8 *digestOut)
{
	SceUInt8 innerDigest[20];
	SceUInt8 padKey[64];
	SceSha1Context shaCtx;

	sce_paf_memset(padKey, 0, sizeof(padKey));
	if (keyLen > sizeof(padKey))
		sceSha1Digest((const SceUInt8 *)key, keyLen, padKey);
	else
		sce_paf_memcpy(padKey, key, keyLen);

	for (int i = 0; i < 64; ++i)
		padKey[i] ^= 0x36u;

	sceSha1BlockInit(&shaCtx);
	sceSha1BlockUpdate(&shaCtx, padKey, sizeof(padKey));
	sceSha1BlockUpdate(&shaCtx, (const SceUInt8 *)data, dataLen);
	sceSha1BlockResult(&shaCtx, innerDigest);

	for (int i = 0; i < 64; ++i)
		padKey[i] ^= (0x36u ^ 0x5Cu); /* 0x6A */

	sceSha1BlockInit(&shaCtx);
	sceSha1BlockUpdate(&shaCtx, padKey, sizeof(padKey));
	sceSha1BlockUpdate(&shaCtx, innerDigest, sizeof(innerDigest));
	sceSha1BlockResult(&shaCtx, digestOut);
}
