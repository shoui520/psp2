/*
 * np_ubs_client.cpp: NP User Backup Storage client & transaction registry
 * (libSceNpUbs.a trimmed copy of np_community_client, 0x81036B4C..0x8103842E).
 */
#include "np_ubs.h"

#include <libkernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <libhttp.h>
#include <np/np_common.h>

#define NP_UBS_USER_AGENT		"PSP2Community-agent/1.0.0"
#define NP_UBS_SSL_ENABLE_OPT		357U
#define NP_UBS_SSL_DISABLE_OPT		24U
#define NP_UBS_CONNECT_TIMEOUT		30000000U
#define NP_UBS_SEND_TIMEOUT		120000000U
#define NP_UBS_RECV_TIMEOUT		120000000U

static SceUInt8 s_clientListInit = 0;
static SceUID s_clientListMutex = -1;
static NpCommunityBackendClient s_clientListHead;

static SceInt32 s_backendInit = 0;

static SceUInt8 s_txListInit = 0;
static SceUID s_txListMutex = -1;
static NpCommunityBackendTx s_txListHead;
static SceInt32 s_activeTxCount = 0;
static SceInt32 s_nextTxId = NP_COMMUNITY_TX_ID_SENTINEL;

static int npUbsClientListInit(void);
static int npUbsClientListTerm(void);
static int npUbsTxListInit(void);
static int npUbsTxListTerm(void);
static int npUbsTxCreateInternal(NpCommunityBackendClient *client, int serviceType,
				 int ownerKind, const char *serviceParam);
static int npUbsTxDestroyByOwner(SceInt32 txId, int ownerKind);

static inline __attribute__((always_inline)) void npUbsFreeAllocList(NpCommunityAllocNode *head)
{
	NpCommunityAllocNode *node = head;
	while (node != NULL) {
		NpCommunityAllocNode *nextNode = node->next;
		npCommunityFree(node->ptr);
		npCommunityFree(node);
		node = nextNode;
	}
}

/* 0x81036B4C */
int npCommunityHttpSend(NpCommunityBackendTx *tx, const void *body, SceSize size,
			SceSize *outSentSize)
{
	if (tx->aborted == 1)
		return NP_COMMUNITY_ERR_ABORTED;
	int ret = sceHttpSendRequest(tx->httpReqId, body, size);
	if (ret >= 0 && outSentSize != NULL)
		*outSentSize = size;
	return ret;
}

/* 0x81038492 */
static __attribute__((noinline)) int npUbsAllocAndRegisterTx(NpCommunityBackendClient *client, int serviceType,
							     int ownerKind, void *copiedParam)
{
	NpCommunityBackendTx *tx = static_cast<NpCommunityBackendTx *>(
		npCommunityAlloc(sizeof(NpCommunityBackendTx)));
	if (tx == NULL)
		return NP_COMMUNITY_ERR_NO_MEMORY;

	sceClibMemset(tx, 0, sizeof(NpCommunityBackendTx));
	tx->client = client;
	tx->serviceType = serviceType;
	tx->ownerKind = ownerKind;
	tx->serviceParam = copiedParam;

	if (copiedParam != NULL) {
		int ret = npCommunityTrackTxAlloc(tx, copiedParam);
		if (ret < 0) {
			npCommunityFree(tx);
			return ret;
		}
	}

	int ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
	if (ret < 0) {
		NpCommunityAllocNode *node = tx->allocListHead;
		tx->allocListHead = NULL;
		while (node != NULL) {
			NpCommunityAllocNode *next = node->next;
			npCommunityFree(node->ptr);
			npCommunityFree(node);
			node = next;
		}
		npCommunityFree(tx);
		return ret;
	}

	NpCommunityBackendTx *tail = &s_txListHead;
	for (NpCommunityBackendTx *cur = s_txListHead.next; cur != NULL; cur = cur->next)
		tail = cur;

	SceInt32 txId = ++s_nextTxId;
	++s_activeTxCount;
	if (tail->txId > NP_COMMUNITY_TX_ID_WRAP_LIMIT) {
		txId = NP_COMMUNITY_TX_ID_START;
		s_nextTxId = NP_COMMUNITY_TX_ID_START;
	}
	tx->txId = txId;
	tx->next = NULL;
	tx->prev = tail;
	tail->next = tx;
	sceKernelUnlockMutex(s_txListMutex, 1);
	return tx->txId;
}

/* 0x81036B76 */
static int npUbsTxCreateInternal(NpCommunityBackendClient *client, int serviceType,
				 int ownerKind, const char *serviceParam)
{
	void *copiedParam = NULL;
	int ret = 0;

	switch (serviceType) {
	case 1:
		if (sceClibStrnlen(client->countryCode, 0x7FFFFFFFU) == 0)
			return static_cast<int>(0x80550705);
		break;
	case 4:
		if (serviceParam == NULL)
			return static_cast<int>(0x8055070C);
		{
			SceSize len = sceClibStrnlen(serviceParam, 0x7FFFFFFFU) + 1U;
			copiedParam = npCommunityAlloc(len);
			if (copiedParam == NULL)
				return NP_COMMUNITY_ERR_NO_MEMORY;
			sceClibMemcpy_safe(copiedParam, serviceParam, len);
		}
		break;
	case 19:
	case 21:
		if (serviceParam == NULL)
			return static_cast<int>(0x8055070C);
		copiedParam = npCommunityAlloc(12U);
		if (copiedParam == NULL)
			return NP_COMMUNITY_ERR_NO_MEMORY;
		sceClibMemcpy_safe(copiedParam, serviceParam, 12U);
		break;
	case 20:
		if (serviceParam != NULL)
			return static_cast<int>(0x80550714);
		break;
	default:
		break;
	}

	ret = npUbsAllocAndRegisterTx(client, serviceType, ownerKind, copiedParam);
	if (ret < 0 && copiedParam != NULL)
		npCommunityFree(copiedParam);
	return ret;
}

/* 0x81036C8E */
int npUbsCreateTx(const SceNpId *npId, int serviceType, const char *param)
{
	NpCommunityBackendClient *client = NULL;
	int ret;

	if (npUbsBackendIsInitialized() == 1) {
		ret = npUbsClientAcquire(npId->handle.data, &client);
		if (ret >= 0) {
			ret = npUbsTxCreateInternal(client, serviceType, 1, param);
			if (ret >= 0)
				return ret;
		}
	} else {
		ret = NP_COMMUNITY_ERR_NOT_INIT;
	}
	if (client != NULL)
		npUbsClientRelease(client);
	return ret;
}

/* 0x81036CF6 */
int npUbsAbortTx(SceInt32 txId)
{
	NpCommunityBackendTx *tx = NULL;
	int ret = npCommunityAcquireBackendTx(txId, &tx);
	if (ret >= 0) {
		tx->aborted = 1;
		if (tx->httpReqId != 0)
			ret = sceHttpAbortRequest(tx->httpReqId);
	}
	if (tx != NULL)
		npCommunityReleaseBackendTx(tx);
	return ret;
}

/* 0x81036D44 */
int npUbsDestroyTx(SceInt32 txId)
{
	return npUbsTxDestroyByOwner(txId, 1);
}

/* 0x810372E0 */
static int npUbsClientListInit(void)
{
	if (s_clientListInit != 0)
		return NP_COMMUNITY_ERR_ALREADY_INIT;
	sceClibMemset(&s_clientListHead, 0, sizeof(s_clientListHead));
	s_clientListHead.clientId = NP_COMMUNITY_CLIENT_ID_SENTINEL;
	SceUID mtx = sceKernelCreateMutex("SceNpCommunityClientList", 2U, 0, NULL);
	if (mtx < 0)
		return mtx;
	s_clientListMutex = mtx;
	s_clientListInit = 1;
	return 0;
}

/* 0x81037344 */
static int npUbsClientListTerm(void)
{
	if (s_clientListInit != 1)
		return NP_COMMUNITY_ERR_NOT_INIT;
	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	NpCommunityBackendClient *cur = s_clientListHead.next;
	while (cur != NULL) {
		NpCommunityBackendClient *next = cur->next;
		if (cur->prev != NULL)
			cur->prev->next = next;
		if (next != NULL)
			next->prev = cur->prev;
		npUbsFreeAllocList(cur->allocListHead);
		if (cur->httpTemplateId > 0) {
			sceHttpDeleteTemplate(cur->httpTemplateId);
			cur->httpTemplateId = 0;
		}
		sceKernelDeleteMutex(cur->clientMutexId);
		npCommunityFree(cur);
		cur = next;
	}
	sceKernelUnlockMutex(s_clientListMutex, 1);
	sceKernelDeleteMutex(s_clientListMutex);
	s_clientListInit = 0;
	return 0;
}

/* 0x81037404 */
int npUbsClientCreate(const SceNpOnlineId *onlineId)
{
	NpCommunityBackendClient *client = static_cast<NpCommunityBackendClient *>(
		npCommunityAlloc(sizeof(NpCommunityBackendClient)));
	int ret;

	if (client == NULL)
		return NP_COMMUNITY_ERR_NO_MEMORY;

	sceClibMemset(client, 0, sizeof(NpCommunityBackendClient));
	sceClibMemcpy_safe(&client->onlineId, onlineId, sizeof(SceNpOnlineId));

	SceUID mtx = sceKernelCreateMutex("SceNpCommunityClient", 2U, 0, NULL);
	if (mtx >= 0)
		client->clientMutexId = mtx;
	ret = mtx;
	if (ret >= 0) {
		SceInt32 tmpl = sceHttpCreateTemplate(NP_UBS_USER_AGENT, 2, 0);
		ret = tmpl;
		if (tmpl >= 0) {
			client->httpTemplateId = tmpl;
			sceHttpsEnableOptionPrivate(tmpl, NP_UBS_SSL_ENABLE_OPT);
			sceHttpsDisableOptionPrivate(tmpl, NP_UBS_SSL_DISABLE_OPT);
			sceHttpSetConnectTimeOut(tmpl, NP_UBS_CONNECT_TIMEOUT);
			sceHttpSetSendTimeOut(tmpl, NP_UBS_SEND_TIMEOUT);
			sceHttpSetRecvTimeOut(tmpl, NP_UBS_RECV_TIMEOUT);
			sceHttpSetAcceptEncodingGZIPEnabled(tmpl, 0);
			sceHttpRemoveRequestHeader(tmpl, "Accept");
			sceHttpRemoveRequestHeader(tmpl, "Accept-Charset");
			ret = 0;
		}
		if (ret >= 0) {
			ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
			if (ret >= 0) {
				NpCommunityBackendClient *cur = s_clientListHead.next;
				bool duplicate = false;
				while (cur != NULL) {
					if (sceClibStrncasecmp(cur->onlineId.data,
							       client->onlineId.data, 16U) == 0 &&
					    cur->markedForRemoval == 0) {
						duplicate = true;
						break;
					}
					cur = cur->next;
				}
				if (duplicate) {
					ret = NP_COMMUNITY_ERR_CLIENT_EXISTS;
				} else {
					NpCommunityBackendClient *prev = &s_clientListHead;
					NpCommunityBackendClient *node = s_clientListHead.next;
					SceInt32 prevId = s_clientListHead.clientId;
					while (node != NULL && node->clientId == prevId + 1) {
						prev = node;
						node = node->next;
						prevId = prev->clientId;
					}
					if (prevId <= NP_COMMUNITY_CLIENT_ID_MAX) {
						ret = prevId + 1;
						client->clientId = ret;
						client->prev = prev;
						client->next = prev->next;
						if (prev->next != NULL)
							prev->next->prev = client;
						prev->next = client;
					} else {
						ret = NP_COMMUNITY_ERR_ID_EXHAUSTED;
					}
				}
				sceKernelUnlockMutex(s_clientListMutex, 1);
			}
			if (ret >= 0)
				return client->clientId;
		}
	}

	if (client->httpTemplateId > 0) {
		sceHttpDeleteTemplate(client->httpTemplateId);
		client->httpTemplateId = 0;
	}
	if (client->clientMutexId > 0)
		sceKernelDeleteMutex(client->clientMutexId);
	npCommunityFree(client);
	return ret;
}

/* 0x810375B8 */
int npUbsClientRelease(NpCommunityBackendClient *client)
{
	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;
	--client->refCount;
	if (client->markedForRemoval != 0 && client->refCount == 0) {
		if (client->prev != NULL)
			client->prev->next = client->next;
		if (client->next != NULL)
			client->next->prev = client->prev;
		npUbsFreeAllocList(client->allocListHead);
		if (client->httpTemplateId > 0) {
			sceHttpDeleteTemplate(client->httpTemplateId);
			client->httpTemplateId = 0;
		}
		if (client->clientMutexId > 0)
			sceKernelDeleteMutex(client->clientMutexId);
		npCommunityFree(client);
	}
	sceKernelUnlockMutex(s_clientListMutex, 1);
	return 0;
}

/* 0x81037644 */
int npUbsClientAcquire(const char *onlineIdName, NpCommunityBackendClient **outClient)
{
	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;
	NpCommunityBackendClient *cur = s_clientListHead.next;
	while (cur != NULL) {
		if (sceClibStrncasecmp(cur->onlineId.data, onlineIdName, 16U) == 0 &&
		    cur->markedForRemoval == 0) {
			++cur->refCount;
			*outClient = cur;
			sceKernelUnlockMutex(s_clientListMutex, 1);
			return 0;
		}
		cur = cur->next;
	}
	sceKernelUnlockMutex(s_clientListMutex, 1);
	return NP_COMMUNITY_ERR_CLIENT_NOT_FOUND;
}

/* 0x810376CC */
int npUbsClientDestroy(const char *onlineIdName)
{
	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;
	NpCommunityBackendClient *cur = s_clientListHead.next;
	while (cur != NULL) {
		if (sceClibStrncasecmp(cur->onlineId.data, onlineIdName, 16U) == 0 &&
		    cur->markedForRemoval == 0) {
			cur->markedForRemoval = 1;
			if (cur->refCount == 0) {
				if (cur->prev != NULL)
					cur->prev->next = cur->next;
				if (cur->next != NULL)
					cur->next->prev = cur->prev;
				npUbsFreeAllocList(cur->allocListHead);
				if (cur->httpTemplateId > 0) {
					sceHttpDeleteTemplate(cur->httpTemplateId);
					cur->httpTemplateId = 0;
				}
				if (cur->clientMutexId > 0)
					sceKernelDeleteMutex(cur->clientMutexId);
				npCommunityFree(cur);
			}
			sceKernelUnlockMutex(s_clientListMutex, 1);
			return 0;
		}
		cur = cur->next;
	}
	sceKernelUnlockMutex(s_clientListMutex, 1);
	return NP_COMMUNITY_ERR_CLIENT_NOT_FOUND;
}

/* 0x810377A4 */
int npUbsBackendInit(void)
{
	if (s_backendInit != 0)
		return NP_COMMUNITY_ERR_ALREADY_INIT;
	int ret = npUbsMemoryInit();
	if (ret >= 0) {
		ret = npUbsClientListInit();
		if (ret >= 0) {
			ret = npUbsTxListInit();
			if (ret >= 0) {
				s_backendInit = 1;
				return 0;
			}
			npUbsClientListTerm();
		}
		npUbsMemoryTerm();
	}
	return ret;
}

/* 0x810377FA */
int npUbsBackendTerm(void)
{
	if (s_backendInit == 0)
		return NP_COMMUNITY_ERR_NOT_INIT;
	int ret = npUbsTxListTerm();
	if (ret >= 0) {
		ret = npUbsClientListTerm();
		int clientTermed = 0;
		if (ret >= 0) {
			clientTermed = 1;
			ret = npUbsMemoryTerm();
			if (ret >= 0) {
				s_backendInit = 0;
				return 0;
			}
		}
		npUbsTxListInit();
		if (clientTermed == 1)
			npUbsClientListInit();
	}
	return ret;
}

/* 0x81037854 */
int npUbsBackendIsInitialized(void)
{
	return s_backendInit;
}

/* 0x810380AC */
static int npUbsTxListInit(void)
{
	if (s_txListInit != 0)
		return NP_COMMUNITY_ERR_ALREADY_INIT;
	sceClibMemset(&s_txListHead, 0, sizeof(s_txListHead));
	s_txListHead.txId = NP_COMMUNITY_TX_ID_SENTINEL;
	SceUID mtx = sceKernelCreateMutex("SceNpCommunityTransactionList", 2U, 0, NULL);
	if (mtx < 0)
		return mtx;
	s_txListMutex = mtx;
	s_txListInit = 1;
	return 0;
}

/* 0x81038110 */
int npCommunityReleaseBackendTx(NpCommunityBackendTx *tx)
{
	int ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
	if (ret < 0)
		return ret;
	--tx->refCount;
	if (tx->markedForRemoval != 0 && tx->refCount == 0) {
		if (tx->prev != NULL)
			tx->prev->next = tx->next;
		if (tx->next != NULL)
			tx->next->prev = tx->prev;
		npCommunityCloseTxHttp(tx);
		npUbsClientRelease(tx->client);
		NpCommunityAllocNode *head = tx->allocListHead;
		tx->allocListHead = NULL;
		tx->client = NULL;
		npUbsFreeAllocList(head);
		npCommunityFree(tx);
		--s_activeTxCount;
	}
	sceKernelUnlockMutex(s_txListMutex, 1);
	return 0;
}

/* 0x81038186 */
int npCommunityAcquireBackendTx(SceInt32 txId, NpCommunityBackendTx **outTx)
{
	if (s_txListInit != 1)
		return NP_COMMUNITY_ERR_NOT_INIT;
	int ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
	if (ret < 0)
		return ret;
	NpCommunityBackendTx *cur = s_txListHead.next;
	while (cur != NULL) {
		if (cur->txId == txId && cur->markedForRemoval == 0) {
			++cur->refCount;
			*outTx = cur;
			sceKernelUnlockMutex(s_txListMutex, 1);
			return 0;
		}
		cur = cur->next;
	}
	sceKernelUnlockMutex(s_txListMutex, 1);
	return NP_COMMUNITY_ERR_TX_NOT_FOUND;
}

/* 0x8103820C */
static int npUbsTxDestroyByOwner(SceInt32 txId, int ownerKind)
{
	if (s_txListInit != 1)
		return NP_COMMUNITY_ERR_NOT_INIT;
	int ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
	if (ret < 0)
		return ret;
	NpCommunityBackendTx *cur = s_txListHead.next;
	while (cur != NULL) {
		if (cur->txId == txId && cur->ownerKind == ownerKind &&
		    cur->markedForRemoval == 0) {
			if (cur->refCount != 0) {
				sceKernelUnlockMutex(s_txListMutex, 1);
				npUbsAbortTx(txId);
				ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
				if (ret < 0)
					return ret;
			}
			cur->markedForRemoval = 1;
			if (cur->refCount == 0) {
				if (cur->prev != NULL)
					cur->prev->next = cur->next;
				if (cur->next != NULL)
					cur->next->prev = cur->prev;
				npCommunityCloseTxHttp(cur);
				npUbsClientRelease(cur->client);
				NpCommunityAllocNode *head = cur->allocListHead;
				cur->allocListHead = NULL;
				cur->client = NULL;
				npUbsFreeAllocList(head);
				npCommunityFree(cur);
				--s_activeTxCount;
			}
			sceKernelUnlockMutex(s_txListMutex, 1);
			return 0;
		}
		cur = cur->next;
	}
	sceKernelUnlockMutex(s_txListMutex, 1);
	return NP_COMMUNITY_ERR_TX_NOT_FOUND;
}

/* 0x810383DC */
static int npUbsTxListTerm(void)
{
	if (s_txListInit != 1)
		return NP_COMMUNITY_ERR_NOT_INIT;
	NpCommunityBackendTx *cur = s_txListHead.next;
	while (cur != NULL) {
		NpCommunityBackendTx *next = cur->next;
		npUbsTxDestroyByOwner(cur->txId, 1);
		cur = next;
	}
	sceKernelDeleteMutex(s_txListMutex);
	s_txListInit = 0;
	return 0;
}

/* 0x8103842E */
int npCommunityTrackTxAlloc(NpCommunityBackendTx *tx, void *allocPtr)
{
	if (allocPtr == NULL)
		return 0;
	NpCommunityAllocNode *node = static_cast<NpCommunityAllocNode *>(
		npCommunityAlloc(sizeof(NpCommunityAllocNode)));
	int ret;
	if (node != NULL) {
		ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
		if (ret >= 0) {
			node->ptr = allocPtr;
			node->next = tx->allocListHead;
			tx->allocListHead = node;
			sceKernelUnlockMutex(s_txListMutex, 1);
			return 0;
		}
		npCommunityFree(node);
		return ret;
	}
	return NP_COMMUNITY_ERR_NO_MEMORY;
}
