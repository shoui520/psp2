/*
 * grief_client.c: SceNpCommunityClientList / TransactionList, report-status.xml FQDN fetcher,
 * HTTP transport, digest auth callback, HMAC-SHA1 signature verification, and string/ID helpers.
 */
#include "np_grief_report_internal.h"

static SceUInt8 s_clientListInit = 0;
static int s_coreInit = 0;
static SceUInt8 s_transListInit = 0;
static SceInt32 s_transCount = 0;
static SceInt32 s_nextTransId = 0x20000000;

static NpGriefAllocator s_alloc;
static SceUID s_clientListMutex;
static NpGriefClient s_clientListHead;
static SceUID s_transListMutex;
static NpGriefTransaction s_transListHead;

static int griefClientListInit(void);
static int griefClientListTerm(void);
static int griefClientCreateInternal(const void *onlineId);
static int griefClientRelease(NpGriefClient *client);
static int griefClientLookup(const char *onlineId, NpGriefClient **clientOut);
static int griefClientDestroyInternal(const char *onlineId);
static int griefOpenHttpRequest(const char *url, int method, NpGriefTransaction *tx,
				SceSize contentLen);
static int griefHttpAuthCallback(int request, SceHttpAuthType authType, const char *realm,
				 char *username, char *password, SceBool needEntity,
				 SceUChar8 **entityBody, SceSize *entitySize, SceBool *save,
				 void *userArg);
static int griefRecvAndParseResponse(NpGriefTransaction *tx, GriefBxceDocument **docOut,
				     int sigMode, SceUInt64 *remainingOut);
static int griefCheckStatusAttr(const GriefBxceDocument *doc, GriefBxceNodeId node);
static int griefTransListInit(void);
static int griefTransRelease(NpGriefTransaction *tx);
static int griefTransDestroyInternal(int transId, int expectedKind);
static int griefTransListTerm(void);
static int griefTransCreateInternal(NpGriefClient *client, int reqType, int kind, void *optArg);
static void griefFormatIntRecursive(char **cursor, int value);
static void griefFormatUint64Recursive(char **cursor, SceUInt64 value);
static int griefVerifyHmacSignature(const void *body, SceSize bodySize, const SceUInt8 *sig,
				    int sigMode);
static int griefReadExact(NpGriefTransaction *tx, SceUInt8 *buf, SceSize size, SceSize *actualOut);
static int griefReadCommentSignature(NpGriefTransaction *tx, SceUInt8 *sigOut,
				     SceUInt64 *contentLen);
static int griefReadResponseHeaders(NpGriefTransaction *tx, int *statusCodeOut,
				    SceUInt64 *contentLenOut, SceSize *infoLenOut,
				    SceUInt8 *sigOut, int sigMode);
static SceSize griefStrlcat(char *dst, const char *src, SceSize dstSize);
static int griefFetchFqdnList(int transId, NpGriefFqdnNode **listOut);
static void griefHmacSha1(const void *key, SceSize keyLen, const void *data, SceSize dataLen,
			  SceUInt8 *digestOut);

int griefAllocInit(const NpGriefAllocator *alloc)
{
	if (alloc == NULL)
		return NP_GRIEF_ERR_INVALID_ALLOCATOR;
	s_alloc.allocFunc = alloc->allocFunc;
	s_alloc.freeFunc = alloc->freeFunc;
	return 0;
}

void griefAllocTerm(void)
{
	s_alloc.allocFunc = NULL;
	s_alloc.freeFunc = NULL;
}

void *griefAlloc(SceSize size)
{
	return s_alloc.allocFunc(size);
}

void griefFree(void *ptr)
{
	s_alloc.freeFunc(ptr);
}

int griefSendHttpRequest(NpGriefTransaction *tx, const void *body, SceSize bodySize,
			 SceSize *sentOut)
{
	if (tx->aborted == 1)
		return NP_GRIEF_ERR_ABORTED;
	int ret = sceHttpSendRequest(tx->httpReqId, body, bodySize);
	if (ret >= 0 && sentOut != NULL)
		*sentOut = bodySize;
	return ret;
}

int griefClientCreate(const void *onlineId)
{
	if (griefCoreIsInit() == 1)
		return griefClientCreateInternal(onlineId);
	return NP_GRIEF_ERR_NOT_INITIALIZED;
}

int griefClientSetEnvAndCountry(const void *onlineId, const char *env, const char *country)
{
	NpGriefClient *client = NULL;
	int ret;

	if (griefCoreIsInit() != 1) {
		ret = NP_GRIEF_ERR_NOT_INITIALIZED;
	} else if (env == NULL || country == NULL) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
	} else {
		ret = griefClientLookup((const char *)onlineId, &client);
		if (ret >= 0) {
			sceClibStrncpy(client->env, env, 15);
			sceClibStrncpy(client->country, country, 2);
			ret = 0;
		}
	}

	if (client != NULL)
		griefClientRelease(client);
	return ret;
}

int griefTransCreate(const void *onlineId, int reqType, void *optArg)
{
	NpGriefClient *client = NULL;
	int ret;

	(void)optArg;
	if (griefCoreIsInit() != 1) {
		ret = NP_GRIEF_ERR_NOT_INITIALIZED;
	} else {
		ret = griefClientLookup((const char *)onlineId, &client);
		if (ret >= 0) {
			ret = griefTransCreateInternal(client, reqType, 1, NULL);
			if (ret >= 0)
				return ret;
		}
	}

	if (client != NULL)
		griefClientRelease(client);
	return ret;
}

int griefTransAbort(int transId)
{
	NpGriefTransaction *tx = NULL;
	int ret = griefTransLookup(transId, &tx);
	if (ret >= 0) {
		if (tx == NULL)
			return ret;
		tx->aborted = 1;
		if (tx->httpReqId != 0)
			ret = sceHttpAbortRequest(tx->httpReqId);
	}
	if (tx != NULL)
		griefTransRelease(tx);
	return ret;
}

int griefClientDestroy(const void *onlineId)
{
	return griefClientDestroyInternal((const char *)onlineId);
}

int griefTransDestroy(int transId)
{
	return griefTransDestroyInternal(transId, 1);
}

static int griefClientListInit(void)
{
	if (s_clientListInit != 0)
		return NP_GRIEF_ERR_ALREADY_INITIALIZED;

	sceClibMemset(&s_clientListHead, 0, sizeof(s_clientListHead));
	s_clientListHead.id = 0x10000000;
	SceUID mid = sceKernelCreateMutex("SceNpCommunityClientList", 2u, 0, NULL);
	if (mid < 0)
		return mid;

	s_clientListMutex = mid;
	s_clientListInit = 1;
	return 0;
}

static int griefClientListTerm(void)
{
	if (s_clientListInit != 1)
		return NP_GRIEF_ERR_NOT_INITIALIZED;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	NpGriefClient *cur = s_clientListHead.next;
	while (cur != NULL) {
		NpGriefClient *next = cur->next;
		if (cur->prev != NULL)
			cur->prev->next = cur->next;
		if (cur->next != NULL)
			cur->next->prev = cur->prev;

		NpGriefAllocNode *an = cur->allocList;
		while (an != NULL) {
			NpGriefAllocNode *nextAn = an->next;
			griefFree(an->ptr);
			griefFree(an);
			an = nextAn;
		}
		if (cur->httpTemplateId > 0) {
			sceHttpDeleteTemplate(cur->httpTemplateId);
			cur->httpTemplateId = 0;
		}
		sceKernelDeleteMutex(cur->mutexId);
		griefFree(cur);
		cur = next;
	}

	sceKernelUnlockMutex(s_clientListMutex, 1);
	sceKernelDeleteMutex(s_clientListMutex);
	s_clientListInit = 0;
	return 0;
}

static int griefClientCreateInternal(const void *onlineId)
{
	NpGriefClient *client = (NpGriefClient *)griefAlloc(sizeof(NpGriefClient));
	int ret;

	if (client != NULL) {
		sceClibMemset(client, 0, sizeof(*client));
		sceClibMemcpy_safe(client->onlineId, onlineId, sizeof(client->onlineId));
		SceUID mid = sceKernelCreateMutex("sceNpGriefReportClient", 2u, 0, NULL);
		if (mid >= 0)
			client->mutexId = mid;
		ret = mid;
		if (mid >= 0) {
			int tmpl = sceHttpCreateTemplate("PSP2Community-agent/1.0.0 libhttp/1.0.0",
							 SCE_HTTP_VERSION_1_0, SCE_FALSE);
			ret = tmpl;
			if (tmpl < 0) {
				if (client->httpTemplateId > 0)
					sceHttpDeleteTemplate(client->httpTemplateId);
			} else {
				client->httpTemplateId = tmpl;
				ret = 0;
			}

			if (ret >= 0) {
				NpGriefClient *scan = s_clientListHead.next;
				ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
				if (ret >= 0) {
					while (scan != NULL) {
						if (sceClibStrncasecmp(scan->onlineId,
								       client->onlineId, 16) == 0 &&
						    scan->removed == 0) {
							ret = NP_GRIEF_ERR_CLIENT_EXISTS;
							goto unlock_client;
						}
						scan = scan->next;
					}

					NpGriefClient *prev = &s_clientListHead;
					NpGriefClient *cur = s_clientListHead.next;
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
						ret = NP_GRIEF_ERR_TOO_MANY_OBJECTS;
					}
unlock_client:
					sceKernelUnlockMutex(s_clientListMutex, 1);
				}
				if (ret >= 0)
					return client->id;
			}
		}
	} else {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
	}

	if (client != NULL) {
		if (client->httpTemplateId > 0) {
			sceHttpDeleteTemplate(client->httpTemplateId);
			client->httpTemplateId = 0;
		}
		if (client->mutexId > 0)
			sceKernelDeleteMutex(client->mutexId);
		griefFree(client);
	}
	return ret;
}

static int griefClientRelease(NpGriefClient *client)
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

		NpGriefAllocNode *an = client->allocList;
		while (an != NULL) {
			NpGriefAllocNode *nextAn = an->next;
			griefFree(an->ptr);
			griefFree(an);
			an = nextAn;
		}
		if (client->httpTemplateId > 0) {
			sceHttpDeleteTemplate(client->httpTemplateId);
			client->httpTemplateId = 0;
		}
		sceKernelDeleteMutex(client->mutexId);
		griefFree(client);
	}
	return sceKernelUnlockMutex(s_clientListMutex, 1);
}

static int griefClientLookup(const char *onlineId, NpGriefClient **clientOut)
{
	*clientOut = NULL;
	if (onlineId == NULL)
		return NP_GRIEF_ERR_INVALID_ARGUMENT;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	NpGriefClient *cur = s_clientListHead.next;
	while (cur != NULL) {
		if (sceClibStrncasecmp(cur->onlineId, onlineId, 16) == 0 && cur->removed == 0) {
			cur->refCount++;
			*clientOut = cur;
			ret = 0;
			break;
		}
		cur = cur->next;
	}

	sceKernelUnlockMutex(s_clientListMutex, 1);
	if (cur == NULL)
		return NP_GRIEF_ERR_CLIENT_NOT_FOUND;
	return ret;
}

static int griefClientDestroyInternal(const char *onlineId)
{
	NpGriefClient *cur = s_clientListHead.next;
	NpGriefClient *client = NULL;
	int ret;

	if (onlineId != NULL) {
		ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
		if (ret >= 0) {
			while (cur != NULL) {
				if (sceClibStrncasecmp(cur->onlineId, onlineId, 16) == 0 &&
				    cur->removed == 0) {
					cur->refCount++;
					client = cur;
					ret = 0;
					break;
				}
				cur = cur->next;
			}
			sceKernelUnlockMutex(s_clientListMutex, 1);
			if (cur == NULL)
				ret = NP_GRIEF_ERR_CLIENT_NOT_FOUND;
		}
	} else {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
	}

	if (ret < 0 || (ret = sceKernelLockMutex(s_clientListMutex, 1, NULL)) < 0) {
		if (client != NULL)
			griefClientRelease(client);
		return ret;
	}

	client->removed = 1;
	sceKernelUnlockMutex(s_clientListMutex, 1);
	griefClientRelease(client);
	return 0;
}

static int griefOpenHttpRequest(const char *url, int method, NpGriefTransaction *tx,
				SceSize contentLen)
{
	int ret = sceHttpCreateConnectionWithURL(tx->client->httpTemplateId, url, SCE_TRUE);
	if (ret < 0)
		goto fail;
	tx->httpConnId = ret;

	ret = sceHttpCreateRequestWithURL(tx->httpConnId, method, url, 0);
	if (ret < 0)
		goto fail;
	tx->httpReqId = ret;

	ret = sceHttpSetAuthInfoCallback(tx->httpReqId, griefHttpAuthCallback, NULL);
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

int griefOpenEndpointUrl(NpGriefTransaction *tx, unsigned int endpointId, const char *fqdn,
			 SceSize contentLen)
{
	char *url = NULL;
	int method = SCE_HTTP_METHOD_GET;
	int ret;

	switch (endpointId) {
	case 2u: {
		method = SCE_HTTP_METHOD_GET;
		SceSize len = sceClibStrnlen("http://", 0x7FFFFFFFu) +
			      sceClibStrnlen("static-resource.", 0x7FFFFFFFu) +
			      sceClibStrnlen(tx->client->env, 0x7FFFFFFFu) +
			      sceClibStrnlen(".community.playstation.net", 0x7FFFFFFFu) +
			      sceClibStrnlen("/np/resource/report/report-status.xml", 0x7FFFFFFFu) +
			      1;
		url = (char *)griefAlloc(len);
		if (url == NULL)
			return NP_GRIEF_ERR_OUT_OF_MEMORY;
		sceClibMemset(url, 0, len);
		sceClibStrncpy(url, "http://", 7);
		griefStrlcat(url, "static-resource.", len);
		griefStrlcat(url, tx->client->env, len);
		griefStrlcat(url, ".community.playstation.net", len);
		griefStrlcat(url, "/np/resource/report/report-status.xml", len);
		break;
	}
	case 1u: {
		method = SCE_HTTP_METHOD_POST;
		if (fqdn == NULL)
			return NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;
		SceSize len = sceClibStrnlen("https://", 0x7FFFFFFFu) +
			      sceClibStrnlen(fqdn, 0x7FFFFFFFu) +
			      sceClibStrnlen("/report/sec/send_griefreport", 0x7FFFFFFFu) +
			      1;
		url = (char *)griefAlloc(len);
		if (url == NULL)
			return NP_GRIEF_ERR_OUT_OF_MEMORY;
		sceClibMemset(url, 0, len);
		sceClibStrncpy(url, "https://", 8);
		griefStrlcat(url, fqdn, len);
		griefStrlcat(url, "/report/sec/send_griefreport", len);
		break;
	}
	default:
		break;
	}

	ret = griefOpenHttpRequest(url, method, tx, contentLen);
	if (url != NULL)
		griefFree(url);
	return ret;
}

int griefCloseHttpRequest(NpGriefTransaction *tx)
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

static int griefHttpAuthCallback(int request, SceHttpAuthType authType, const char *realm,
				 char *username, char *password, SceBool needEntity,
				 SceUChar8 **entityBody, SceSize *entitySize, SceBool *save,
				 void *userArg)
{
	(void)request;
	(void)needEntity;
	(void)entityBody;
	(void)entitySize;
	(void)userArg;

	/* Masked with XOR 0x7F (0x810070F4 and 0x81007114) */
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

int griefCoreInit(void)
{
	if (s_coreInit == 1)
		return NP_GRIEF_ERR_ALREADY_INITIALIZED;

	int ret = griefClientListInit();
	if (ret < 0)
		return ret;

	ret = griefTransListInit();
	if (ret < 0) {
		griefClientListTerm();
		return ret;
	}

	s_coreInit = 1;
	return 0;
}

int griefCoreTerm(void)
{
	if (s_coreInit == 0)
		return NP_GRIEF_ERR_NOT_INITIALIZED;

	int ret = griefTransListTerm();
	if (ret < 0)
		return ret;

	ret = griefClientListTerm();
	if (ret < 0) {
		griefTransListInit();
		return ret;
	}

	s_coreInit = 0;
	return 0;
}

int griefCoreIsInit(void)
{
	return s_coreInit;
}

int griefCheckResultAttr(const GriefBxceDocument *doc, const char *tagName)
{
	GriefBxceNodeId root = ScebXCe_CED6BECF(doc);
	GriefBxceNodeList *list = ScebXCe_1FA24DC0(doc, root, tagName);
	int ret;

	if (list == NULL) {
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
		goto out;
	}

	GriefBxceNodeId elem = ScebXCe_6C46D786(list, 0);
	GriefBxceNodeId attr = ScebXCe_B034C595(doc, elem);
	if (attr == 0) {
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
		goto out;
	}

	const char *val;
	for (;;) {
		const char *name = ScebXCe_B4989A58(doc, attr);
		val = ScebXCe_84383D8E(doc, attr);
		if (name != NULL &&
		    sceClibStrncasecmp(name, "result",
				       sceClibStrnlen("result", 0x7FFFFFFFu) + 1) == 0)
			break;
		attr = ScebXCe_134F491C(doc, attr);
		if (attr == 0) {
			ret = NP_GRIEF_ERR_BAD_RESPONSE;
			goto out;
		}
	}

	if (val != NULL && sceClibStrnlen(val, 0x7FFFFFFFu) == 2u) {
		unsigned int code = (unsigned int)SceNpCommon_4C4AA451(val, NULL, 16);
		if (code <= 0xFFu) {
			ret = (int)code;
			if (code != 0)
				ret = (int)(code + (unsigned int)NP_GRIEF_ERR_SERVER_BASE);
			ScebXCe_1F59F0C4(list);
			ScebXCe_EC560647(list);
			return ret;
		}
	}

	ret = NP_GRIEF_ERR_BAD_RESPONSE;
out:
	if (list != NULL) {
		ScebXCe_1F59F0C4(list);
		ScebXCe_EC560647(list);
	}
	return ret;
}

static int griefRecvAndParseResponse(NpGriefTransaction *tx, GriefBxceDocument **docOut,
				     int sigMode, SceUInt64 *remainingOut)
{
	int statusCode;
	SceSize infoLen = 0;
	SceSize bytesRead = 0;
	SceUInt64 contentLen = 0;
	SceUInt8 sig[20];
	SceUInt8 hasInfoLen = 0;
	char *buf = NULL;
	GriefBxceDocumentBuilder *builder = NULL;
	int ret;

	ret = griefReadResponseHeaders(tx, &statusCode, &contentLen, &infoLen, sig, sigMode);
	if (ret < 0)
		goto fail;

	if (docOut == NULL) {
		griefCloseHttpRequest(tx);
		return 0;
	}

	if (contentLen == 0) {
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
		goto fail;
	}

	if (infoLen != 0) {
		hasInfoLen = 1;
		if ((SceUInt64)infoLen > contentLen) {
			ret = NP_GRIEF_ERR_BAD_RESPONSE;
			goto fail;
		}
		if (remainingOut != NULL)
			*remainingOut = contentLen - infoLen;
	} else {
		if (contentLen > NP_GRIEF_MAX_RESPONSE_BODY_SIZE) {
			ret = NP_GRIEF_ERR_BODY_TOO_LARGE;
			goto fail;
		}
		infoLen = (SceSize)contentLen;
		if (remainingOut != NULL)
			*remainingOut = 0;
	}

	if (infoLen > NP_GRIEF_MAX_RESPONSE_BODY_SIZE) {
		ret = NP_GRIEF_ERR_BODY_TOO_LARGE;
		goto fail;
	}

	buf = (char *)griefAlloc(infoLen + 1);
	if (buf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}
	if (tx->aborted == 1) {
		ret = NP_GRIEF_ERR_ABORTED;
		goto fail;
	}

	ret = griefReadExact(tx, (SceUInt8 *)buf, infoLen, &bytesRead);
	if (ret < 0)
		goto fail;
	if (bytesRead != infoLen) {
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
		goto fail;
	}

	if (hasInfoLen == 0)
		griefCloseHttpRequest(tx);

	if (sigMode == 2) {
		ret = griefVerifyHmacSignature(buf, infoLen, sig, sigMode);
		if (ret < 0)
			goto fail;
	}

	buf[infoLen] = '\0';

	builder = (GriefBxceDocumentBuilder *)ScebXCe_B8DDE741(sizeof(GriefBxceDocumentBuilder));
	if (builder == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}
	if (ScebXCe_11D1FC0D(builder) != 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}
	ScebXCe_A40944DD(builder, 0);
	if (ScebXCe_BC0D9A6B(builder, buf, (int)infoLen, 1) != 0) {
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
		goto fail;
	}

	GriefBxceDocument *doc = builder->document;
	if (builder->status != NP_GRIEF_BXCE_PARSE_IN_PROGRESS)
		builder->document = NULL;
	*docOut = doc;
	if (doc == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	griefFree(buf);
	ScebXCe_8FA315F1(builder);
	ScebXCe_EC560647(builder);
	return 0;

fail:
	griefCloseHttpRequest(tx);
	if (buf != NULL)
		griefFree(buf);
	if (builder != NULL) {
		ScebXCe_8FA315F1(builder);
		ScebXCe_EC560647(builder);
	}
	return ret;
}

int griefRecvAndParseWrapper(NpGriefTransaction *tx, GriefBxceDocument **docOut, int sigMode,
			     SceUInt64 *remainingOut)
{
	return griefRecvAndParseResponse(tx, docOut, sigMode, remainingOut);
}

static int griefCheckStatusAttr(const GriefBxceDocument *doc, GriefBxceNodeId node)
{
	GriefBxceNodeId attr = ScebXCe_B034C595(doc, node);
	if (attr == 0)
		return NP_GRIEF_ERR_BAD_RESPONSE;

	const char *val;
	for (;;) {
		const char *name = ScebXCe_B4989A58(doc, attr);
		val = ScebXCe_84383D8E(doc, attr);
		if (name != NULL &&
		    sceClibStrncasecmp(name, "status",
				       sceClibStrnlen("status", 0x7FFFFFFFu) + 1) == 0)
			break;
		attr = ScebXCe_134F491C(doc, attr);
		if (attr == 0)
			return NP_GRIEF_ERR_BAD_RESPONSE;
	}

	if (val == NULL)
		return NP_GRIEF_ERR_BAD_RESPONSE;

	int ret = 0;
	if (sceClibStrncasecmp(val, "alive", sceClibStrnlen("alive", 0x7FFFFFFFu) + 1) != 0) {
		if (sceClibStrncasecmp(val, "maintenance",
				       sceClibStrnlen("maintenance", 0x7FFFFFFFu) + 1) != 0) {
			if (sceClibStrncasecmp(val, "end",
					       sceClibStrnlen("end", 0x7FFFFFFFu) + 1) != 0) {
				sceClibStrncasecmp(val, "before",
						   sceClibStrnlen("before", 0x7FFFFFFFu) + 1);
			}
		}
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
	}
	return ret;
}

static int griefTransListInit(void)
{
	if (s_transListInit != 0)
		return NP_GRIEF_ERR_ALREADY_INITIALIZED;

	sceClibMemset(&s_transListHead, 0, sizeof(s_transListHead));
	s_transListHead.id = 0x20000000;
	SceUID mid = sceKernelCreateMutex("SceNpCommunityTransactionList", 2u, 0, NULL);
	if (mid < 0)
		return mid;

	s_transListMutex = mid;
	s_transListInit = 1;
	return 0;
}

static int griefTransRelease(NpGriefTransaction *tx)
{
	if (tx == NULL)
		return 0;

	int ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	SceInt32 refs = tx->refCount - 1;
	tx->refCount = refs;
	if (tx->removed == 1 && refs == 0) {
		griefCloseHttpRequest(tx);
		griefClientRelease(tx->client);
		NpGriefAllocNode *an = tx->allocList;
		tx->allocList = NULL;
		tx->client = NULL;
		while (an != NULL) {
			NpGriefAllocNode *nextAn = an->next;
			griefFree(an->ptr);
			griefFree(an);
			an = nextAn;
		}
		griefFree(tx);
		--s_transCount;
	}
	return sceKernelUnlockMutex(s_transListMutex, 1);
}

int griefTransLookup(int transId, NpGriefTransaction **txOut)
{
	*txOut = NULL;
	if (transId == 0)
		return NP_GRIEF_ERR_INVALID_ID;

	int ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	NpGriefTransaction *cur = &s_transListHead;
	while (cur != NULL) {
		if (cur->id == transId) {
			cur->refCount++;
			*txOut = cur;
			ret = 0;
			break;
		}
		if (cur->id > transId) {
			*txOut = NULL;
			ret = NP_GRIEF_ERR_INVALID_ID;
			break;
		}
		cur = cur->next;
	}

	sceKernelUnlockMutex(s_transListMutex, 1);
	if (cur == NULL)
		return NP_GRIEF_ERR_INVALID_ID;
	return ret;
}

static int griefTransDestroyInternal(int transId, int expectedKind)
{
	NpGriefTransaction *tx = NULL;
	int ret;

	if (transId != 0) {
		ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
		if (ret >= 0) {
			NpGriefTransaction *cur = &s_transListHead;
			while (cur != NULL) {
				if (cur->id == transId) {
					cur->refCount++;
					tx = cur;
					ret = 0;
					break;
				}
				if (cur->id > transId) {
					ret = NP_GRIEF_ERR_INVALID_ID;
					break;
				}
				cur = cur->next;
			}
			sceKernelUnlockMutex(s_transListMutex, 1);
			if (cur == NULL)
				ret = NP_GRIEF_ERR_INVALID_ID;
		}
	} else {
		ret = NP_GRIEF_ERR_INVALID_ID;
	}

	if (ret < 0)
		goto release_fail;
	if (tx == NULL)
		return ret;
	if (tx->kind != expectedKind) {
		ret = NP_GRIEF_ERR_INVALID_ID;
		goto release_fail;
	}

	griefTransAbort(transId);
	ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret < 0)
		goto release_fail;

	if (tx->prev != NULL)
		tx->prev->next = tx->next;
	if (tx->next != NULL)
		tx->next->prev = tx->prev;
	tx->removed = 1;
	sceKernelUnlockMutex(s_transListMutex, 1);

	if (sceKernelLockMutex(s_transListMutex, 1, NULL) >= 0) {
		SceInt32 refs = tx->refCount - 1;
		tx->refCount = refs;
		if (tx->removed == 1 && refs == 0) {
			griefCloseHttpRequest(tx);
			griefClientRelease(tx->client);
			NpGriefAllocNode *an = tx->allocList;
			tx->allocList = NULL;
			tx->client = NULL;
			while (an != NULL) {
				NpGriefAllocNode *nextAn = an->next;
				griefFree(an->ptr);
				griefFree(an);
				an = nextAn;
			}
			griefFree(tx);
			--s_transCount;
		}
		sceKernelUnlockMutex(s_transListMutex, 1);
	}
	return 0;

release_fail:
	if (tx != NULL && sceKernelLockMutex(s_transListMutex, 1, NULL) >= 0) {
		SceInt32 refs = tx->refCount - 1;
		tx->refCount = refs;
		if (tx->removed == 1 && refs == 0) {
			griefCloseHttpRequest(tx);
			griefClientRelease(tx->client);
			NpGriefAllocNode *an = tx->allocList;
			tx->allocList = NULL;
			tx->client = NULL;
			while (an != NULL) {
				NpGriefAllocNode *nextAn = an->next;
				griefFree(an->ptr);
				griefFree(an);
				an = nextAn;
			}
			griefFree(tx);
			--s_transCount;
		}
		sceKernelUnlockMutex(s_transListMutex, 1);
	}
	return ret;
}

static int griefTransListTerm(void)
{
	if (s_transListInit != 1)
		return NP_GRIEF_ERR_NOT_INITIALIZED;

	NpGriefTransaction *cur = s_transListHead.next;
	while (cur != NULL) {
		NpGriefTransaction *next = cur->next;
		griefTransDestroyInternal(cur->id, 1);
		cur = next;
	}

	sceKernelDeleteMutex(s_transListMutex);
	s_transListInit = 0;
	return 0;
}

int griefTransTrackAlloc(NpGriefTransaction *tx, void *ptr)
{
	if (ptr == NULL)
		return 0;

	NpGriefAllocNode *node = (NpGriefAllocNode *)griefAlloc(sizeof(NpGriefAllocNode));
	if (node == NULL)
		return NP_GRIEF_ERR_OUT_OF_MEMORY;

	int ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret < 0) {
		griefFree(node);
		return ret;
	}

	node->ptr = ptr;
	node->next = tx->allocList;
	tx->allocList = node;
	sceKernelUnlockMutex(s_transListMutex, 1);
	return 0;
}

static int griefTransCreateInternal(NpGriefClient *client, int reqType, int kind, void *optArg)
{
	NpGriefTransaction *tx = (NpGriefTransaction *)griefAlloc(sizeof(NpGriefTransaction));
	int ret;

	if (tx == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	sceClibMemset(tx, 0, sizeof(*tx));
	tx->client = client;
	tx->reqType = reqType;
	tx->sendState = (NpGriefSendState *)optArg;
	tx->kind = kind;

	if (optArg != NULL) {
		NpGriefAllocNode *node = (NpGriefAllocNode *)griefAlloc(sizeof(NpGriefAllocNode));
		if (node == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto fail;
		}
		ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
		if (ret < 0) {
			griefFree(node);
			goto fail;
		}
		node->ptr = optArg;
		node->next = tx->allocList;
		tx->allocList = node;
		sceKernelUnlockMutex(s_transListMutex, 1);
	}

	ret = sceKernelLockMutex(s_transListMutex, 1, NULL);
	if (ret >= 0) {
		NpGriefTransaction *tail = &s_transListHead;
		for (NpGriefTransaction *p = s_transListHead.next; p != NULL; p = p->next)
			tail = p;

		SceInt32 newId = ++s_nextTransId;
		++s_transCount;
		if (tail->id > 0x2FFFFFFF) {
			newId = 0x20000001;
			s_nextTransId = 0x20000001;
		}
		tx->id = newId;
		tx->next = NULL;
		tx->prev = tail;
		tail->next = tx;
		sceKernelUnlockMutex(s_transListMutex, 1);
		return tx->id;
	}

fail:
	if (tx != NULL) {
		NpGriefAllocNode *an = tx->allocList;
		tx->allocList = NULL;
		while (an != NULL) {
			NpGriefAllocNode *nextAn = an->next;
			griefFree(an->ptr);
			griefFree(an);
			an = nextAn;
		}
		griefFree(tx);
	}
	return ret;
}

static void griefFormatIntRecursive(char **cursor, int value)
{
	if (value != 0) {
		griefFormatIntRecursive(cursor, value / 10);
		*(*cursor) = (char)((value % 10) + '0');
		(*cursor)++;
	}
}

void griefFormatInt(char *dst, int value)
{
	char *cursor = dst;

	if (value < 0) {
		sceClibMemcpy_safe(dst, "-", 2u);
		dst = ++cursor;
		value = -value;
	}
	if (value != 0)
		griefFormatIntRecursive(&cursor, value);
	else
		sceClibMemcpy_safe(dst, "0", 2u);
}

static void griefFormatUint64Recursive(char **cursor, SceUInt64 value)
{
	if (value != 0) {
		griefFormatUint64Recursive(cursor, value / 10ULL);
		*(*cursor) = (char)((value % 10ULL) + '0');
		(*cursor)++;
	}
}

static int griefVerifyHmacSignature(const void *body, SceSize bodySize, const SceUInt8 *sig,
				    int sigMode)
{
	/* Masked with XOR 0x7F (0x81007274) */
	SceUInt8 keyMasked[20] = {
		0xF8, 0xA0, 0x5D, 0x44, 0xA0, 0x4E, 0x5C, 0x03,
		0x68, 0x12, 0x26, 0x1D, 0xB7, 0x0E, 0xE1, 0x70,
		0x8E, 0xBC, 0x4D, 0x48
	};
	SceUInt8 key[20];
	SceUInt8 digest[20];

	if (sigMode != 2)
		return NP_GRIEF_ERR_UNKNOWN_SIG_TYPE;

	sceClibMemset(digest, 0, sizeof(digest));
	SceSize paddedSize = bodySize + ((64u - (bodySize & 0x3Fu)) & 0x3Fu);
	void *padded = griefAlloc(paddedSize);
	if (padded == NULL)
		return NP_GRIEF_ERR_OUT_OF_MEMORY;

	sceClibMemset(padded, 0, paddedSize);
	sceClibMemcpy_safe(padded, body, bodySize);
	for (int i = 0; i < 20; ++i)
		key[i] = (SceUInt8)(keyMasked[i] ^ 0x7Fu);

	griefHmacSha1(key, sizeof(key), padded, paddedSize, digest);
	griefFree(padded);

	if (sceClibMemcmp(sig, digest, sizeof(digest)) != 0)
		return NP_GRIEF_ERR_INVALID_SIGNATURE;
	return 0;
}

static inline int griefReadExactInline(NpGriefTransaction *tx, SceUInt8 *buf, SceSize size,
				       SceSize *actualOut)
{
	SceSize remaining = size;
	int ret = 0;

	while (remaining != 0) {
		if (tx->aborted == 1)
			return NP_GRIEF_ERR_ABORTED;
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

static int griefReadExact(NpGriefTransaction *tx, SceUInt8 *buf, SceSize size, SceSize *actualOut)
{
	return griefReadExactInline(tx, buf, size, actualOut);
}

static int griefReadCommentSignature(NpGriefTransaction *tx, SceUInt8 *sigOut,
				     SceUInt64 *contentLen)
{
	char hexPair[4];
	char lineBuf[68];
	SceSize actual = 0;
	int ret;

	if (tx->aborted == 1)
		return NP_GRIEF_ERR_ABORTED;

	ret = griefReadExactInline(tx, (SceUInt8 *)lineBuf, 65, &actual);
	if (ret < 0)
		return ret;
	if (actual != 65)
		return NP_GRIEF_ERR_BAD_RESPONSE;

	SceSize consumed = 65;
	SceSize prefixLen = sceClibStrnlen("<!--", 0x7FFFFFFFu) +
			    sceClibStrnlen("Sce-Np-Signature", 0x7FFFFFFFu) +
			    sceClibStrnlen(": ", 0x7FFFFFFFu);
	if (sceClibStrncasecmp(lineBuf, "<!--Sce-Np-Signature: ", prefixLen) != 0)
		return NP_GRIEF_ERR_BAD_RESPONSE;

	if (65u - prefixLen < 40u)
		return NP_GRIEF_ERR_BAD_RESPONSE;

	const char *p = lineBuf + prefixLen;
	for (int i = 0; i < 20; ++i) {
		sceClibMemcpy_safe(hexPair, p, 2);
		hexPair[2] = '\0';
		unsigned int byteVal = (unsigned int)SceNpCommon_4C4AA451(hexPair, NULL, 16);
		if (byteVal > 0xFFu)
			return NP_GRIEF_ERR_BAD_RESPONSE;
		sigOut[i] = (SceUInt8)byteVal;
		p += 2;
	}

	ret = griefReadExactInline(tx, (SceUInt8 *)lineBuf, 1, &actual);
	if (ret < 0)
		return ret;
	if (actual != 1)
		return NP_GRIEF_ERR_BAD_RESPONSE;
	++consumed;

	if (lineBuf[0] == '\r') {
		ret = griefReadExactInline(tx, (SceUInt8 *)lineBuf, 1, &actual);
		if (ret < 0)
			return ret;
		if (actual != 1)
			return NP_GRIEF_ERR_BAD_RESPONSE;
		++consumed;
	}

	if (lineBuf[0] != '\n')
		return NP_GRIEF_ERR_BAD_RESPONSE;

	*contentLen -= consumed;
	return 0;
}

static int griefReadResponseHeaders(NpGriefTransaction *tx, int *statusCodeOut,
				    SceUInt64 *contentLenOut, SceSize *infoLenOut,
				    SceUInt8 *sigOut, int sigMode)
{
	char *headers = NULL;
	SceSize headersSize = 0;
	const char *fieldVal = NULL;
	SceSize fieldLen = 0;
	int ret;

	if (sigMode != 1 && sigOut == NULL)
		return NP_GRIEF_ERR_INSUFFICIENT_ARGUMENT;

	ret = sceHttpGetStatusCode(tx->httpReqId, statusCodeOut);
	if (ret < 0)
		return ret;
	if (*statusCodeOut != 200)
		return NP_GRIEF_ERR_HTTP_SERVER;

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

	if (sigMode == 2) {
		ret = griefReadCommentSignature(tx, sigOut, contentLenOut);
		if (ret < 0)
			return ret;
	}
	return 0;
}

void griefAddInfoLengthHeader(int httpReqId, SceSize infoLen)
{
	char buf[24];
	char *cursor = buf;

	sceClibMemset(buf, 0, 21u);
	if (infoLen != 0)
		griefFormatUint64Recursive(&cursor, (SceUInt64)infoLen);
	else
		sceClibMemcpy_safe(buf, "0", 2u);
	sceHttpAddRequestHeader(httpReqId, "Sce-Np-Info-Length", buf, 0);
}

int griefFormatNpIdToJid(char **out, const SceNpId *npId)
{
	SceSize reqSize = 0;
	NpJid jid;
	char *jidBuf = NULL;
	char *strBuf = NULL;
	int ret;

	ret = SceNpCommon_40CC4D15(NULL, npId, NULL, 0, &reqSize);
	if (ret < 0)
		return ret;

	jidBuf = (char *)griefAlloc(reqSize);
	if (jidBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	ret = SceNpCommon_40CC4D15(&jid, npId, jidBuf, reqSize, NULL);
	if (ret < 0)
		goto fail;

	jid.resource = NULL;
	ret = SceNpCommon_85699AE2(&jid, NULL, 0, &reqSize);
	if (ret < 0)
		goto fail;

	strBuf = (char *)griefAlloc(reqSize);
	if (strBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	ret = SceNpCommon_85699AE2(&jid, strBuf, reqSize, NULL);
	if (ret < 0)
		goto fail;

	griefFree(jidBuf);
	*out = strBuf;
	return 0;

fail:
	if (jidBuf != NULL)
		griefFree(jidBuf);
	if (strBuf != NULL)
		griefFree(strBuf);
	return ret;
}

int griefEscapeXmlString(char **out, const char *src)
{
	char *buf = NULL;
	SceSize reqLen;
	SceSize srcLen = sceClibStrnlen(src, 0x7FFFFFFFu);
	int ret;

	if (srcLen == 0) {
		buf = (char *)griefAlloc(1);
		buf[0] = '\0';
		*out = buf;
		return 0;
	}

	ret = SceNpCommon_C2BF5C1F(NULL, 0, (const SceUInt8 *)src, srcLen, &reqLen);
	if (ret >= 0) {
		buf = (char *)griefAlloc(reqLen);
		if (buf != NULL) {
			sceClibMemset(buf, 0, reqLen);
			ret = SceNpCommon_C2BF5C1F(buf, reqLen, (const SceUInt8 *)src, srcLen, NULL);
			if (ret >= 0) {
				ret = 0;
			} else {
				griefFree(buf);
				buf = NULL;
			}
		} else {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		}
	}

	*out = buf;
	return ret;
}

int griefFormatOpenPsId(char *out)
{
	SceKernelOpenPsId id;
	int ret = sceKernelGetOpenPsId(&id);
	if (ret < 0)
		return ret;

	sceClibMemset(out, 0, 33u);
	char *p = out;
	SceSize rem = 33u;
	for (int i = 0; i < 16; ++i) {
		sceClibSnprintf(p, rem, "%02x", id.id[i]);
		p += 2;
		rem -= 2;
	}
	return 0;
}

static SceSize griefStrlcat(char *dst, const char *src, SceSize dstSize)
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

static int griefFetchFqdnList(int transId, NpGriefFqdnNode **listOut)
{
	NpGriefTransaction *tx;
	GriefBxceDocument *doc = NULL;
	GriefBxceNodeList *reportList = NULL;
	GriefBxceNodeList *fqdnList = NULL;
	NpGriefFqdnNode *nodes = NULL;
	int count = 0;
	int ret;

	ret = griefTransLookup(transId, &tx);
	if (ret < 0 || tx == NULL)
		goto out;

	if (listOut == NULL) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
		goto out;
	}

	ret = griefOpenEndpointUrl(tx, 2u, (const char *)tx->sendState, 0);
	if (ret < 0)
		goto out;

	ret = griefSendHttpRequest(tx, NULL, 0, NULL);
	if (ret < 0)
		goto out;

	ret = griefRecvAndParseWrapper(tx, &doc, 2, NULL);
	if (ret < 0)
		goto out;

	griefCloseHttpRequest(tx);

	GriefBxceNodeId root = ScebXCe_CED6BECF(doc);
	reportList = ScebXCe_1FA24DC0(doc, root, "npreport");
	if (reportList == NULL) {
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
		goto cleanup_lists;
	}

	GriefBxceNodeId reportNode = ScebXCe_6C46D786(reportList, 0);
	ret = griefCheckStatusAttr(doc, reportNode);
	if (ret < 0)
		goto cleanup_lists;

	fqdnList = ScebXCe_1FA24DC0(doc, reportNode, "report-fqdn");
	if (fqdnList == NULL) {
		ret = NP_GRIEF_ERR_NO_SUCH_ELEMENT;
		goto cleanup_lists;
	}

	count = fqdnList->length;
	if (count == 0) {
		ret = NP_GRIEF_ERR_BAD_RESPONSE;
		goto cleanup_lists;
	}

	nodes = (NpGriefFqdnNode *)griefAlloc((SceSize)count * sizeof(NpGriefFqdnNode));
	if (nodes == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_lists;
	}
	sceClibMemset(nodes, 0, (SceSize)count * sizeof(NpGriefFqdnNode));

	for (int i = 0; i < count; ++i) {
		GriefBxceNodeId elem = ScebXCe_6C46D786(fqdnList, (SceUInt32)i);
		GriefBxceNodeId child = ScebXCe_FEA6E4A1(doc, elem);
		if (child == 0) {
			ret = NP_GRIEF_ERR_BAD_RESPONSE;
			goto cleanup_lists;
		}
		const char *text = ScebXCe_33825EFF(doc, child);
		if (text == NULL) {
			ret = NP_GRIEF_ERR_BAD_RESPONSE;
			goto cleanup_lists;
		}
		SceSize textLen = sceClibStrnlen(text, 0x7FFFFFFFu);
		nodes[i].fqdn = (char *)griefAlloc(textLen + 1);
		if (nodes[i].fqdn == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto cleanup_lists;
		}
		sceClibStrncpy(nodes[i].fqdn, text, sceClibStrnlen(text, 0x7FFFFFFFu) + 1);
		if (i != count - 1)
			nodes[i].next = &nodes[i + 1];
	}

	ret = griefTransTrackAlloc(tx, nodes);
	if (ret >= 0) {
		int tracked = 0;
		for (; tracked < count; ++tracked) {
			ret = griefTransTrackAlloc(tx, nodes[tracked].fqdn);
			if (ret < 0)
				break;
		}
		if (ret < 0) {
			for (int j = tracked; j < count; ++j)
				griefFree(nodes[j].fqdn);
			griefFree(nodes);
			nodes = NULL;
		} else {
			*listOut = nodes;
			nodes = NULL;
			ret = 0;
		}
	}

cleanup_lists:
	if (reportList != NULL) {
		ScebXCe_1F59F0C4(reportList);
		ScebXCe_EC560647(reportList);
	}
	if (fqdnList != NULL) {
		ScebXCe_1F59F0C4(fqdnList);
		ScebXCe_EC560647(fqdnList);
	}

out:
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		ScebXCe_EC560647(doc);
	}
	if (nodes != NULL) {
		for (int i = 0; i < count; ++i) {
			if (nodes[i].fqdn != NULL)
				griefFree(nodes[i].fqdn);
		}
		griefFree(nodes);
	}
	if (tx != NULL) {
		if (tx->aborted == 1)
			ret = NP_GRIEF_ERR_ABORTED;
		griefTransRelease(tx);
	}
	return ret;
}

int griefGetFqdnList(int transId, NpGriefFqdnNode **listOut)
{
	return griefFetchFqdnList(transId, listOut);
}

static void griefHmacSha1(const void *key, SceSize keyLen, const void *data, SceSize dataLen,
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
		padKey[i] ^= (0x36u ^ 0x5Cu);

	sceSha1BlockInit(&shaCtx);
	sceSha1BlockUpdate(&shaCtx, padKey, sizeof(padKey));
	sceSha1BlockUpdate(&shaCtx, innerDigest, sizeof(innerDigest));
	sceSha1BlockResult(&shaCtx, digestOut);
}
