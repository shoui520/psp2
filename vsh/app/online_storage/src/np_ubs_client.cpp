/*
 * np_ubs_client.cpp: NP User Backup Storage client & transaction registry
 * (libSceNpUbs.a trimmed copy of np_community_client, 0x81036B4C..0x8103842E).
 */
#include "np_ubs.h"
#include <vsh/app/shell/src/np/community/np_community_backend.h>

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
static SceInt32 s_backendInit = 0;
static SceUInt8 s_txListInit = 0;
static SceInt32 s_activeTxCount = 0;
static SceInt32 s_nextTxId = NP_COMMUNITY_TX_ID_SENTINEL;

static SceUID s_clientListMutex;
static NpCommunityBackendClient s_clientListHead;
static SceUID s_txListMutex;
static NpCommunityBackendTx s_txListHead;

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

static inline __attribute__((always_inline)) void npUbsRemoveClient(NpCommunityBackendClient *client)
{
	if (client->prev != NULL)
		client->prev->next = client->next;
	if (client->next != NULL)
		client->next->prev = client->prev;
	npUbsFreeAllocList(client->allocListHead);
	if (client->httpTemplateId > 0) {
		sceHttpDeleteTemplate(client->httpTemplateId);
		client->httpTemplateId = 0;
	}
	sceKernelDeleteMutex(client->clientMutexId);
	npCommunityFree(client);
}

static inline __attribute__((always_inline)) int npUbsClientAcquireInline(const char *onlineIdName,
								     NpCommunityBackendClient **outClient)
{
	*outClient = NULL;
	NpCommunityBackendClient *found = s_clientListHead.next;
	if (onlineIdName == NULL)
		return NP_COMMUNITY_ERR_INVALID_ARG;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (found != NULL) {
		if (sceClibStrncasecmp(found->onlineId.data, onlineIdName, 16U) == 0 &&
		    found->markedForRemoval == 0) {
			ret = 0;
			++found->refCount;
			*outClient = found;
			break;
		}
		found = found->next;
	}
	sceKernelUnlockMutex(s_clientListMutex, 1);
	if (found == NULL)
		return NP_COMMUNITY_ERR_CLIENT_NOT_FOUND;
	return ret;
}

/* the client under the first free ID */
static inline __attribute__((always_inline)) int npUbsAddClient(NpCommunityBackendClient *client)
{
	NpCommunityBackendClient *prev = &s_clientListHead;
	NpCommunityBackendClient *next = s_clientListHead.next;

	while (next != NULL) {
		if (next->clientId != prev->clientId + 1)
			break;
		prev = next;
		next = next->next;
	}
	if (prev->clientId > NP_COMMUNITY_CLIENT_ID_MAX)
		return NP_COMMUNITY_ERR_ID_EXHAUSTED;

	client->clientId = prev->clientId + 1;
	client->prev = prev;
	client->next = prev->next;
	if (prev->next != NULL)
		prev->next->prev = client;
	prev->next = client;
	return client->clientId;
}

static inline __attribute__((always_inline)) int npUbsRegisterClient(NpCommunityBackendClient *client)
{
	NpCommunityBackendClient *other = s_clientListHead.next;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (other != NULL) {
		if (sceClibStrncasecmp(other->onlineId.data, client->onlineId.data, 16U) == 0 &&
		    other->markedForRemoval == 0)
			break;
		other = other->next;
	}
	if (other != NULL)
		ret = NP_COMMUNITY_ERR_CLIENT_EXISTS;
	else
		ret = npUbsAddClient(client);
	sceKernelUnlockMutex(s_clientListMutex, 1);
	return ret;
}

static inline __attribute__((always_inline)) int npUbsReleaseTxInline(NpCommunityBackendTx *tx)
{
	int ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	SceInt32 refCount = tx->refCount - 1;
	tx->refCount = refCount;
	if (tx->markedForRemoval == 1 && refCount == 0) {
		npCommunityCloseTxHttp(tx);
		npUbsClientRelease(tx->client);
		NpCommunityAllocNode *head = tx->allocListHead;
		tx->allocListHead = NULL;
		tx->client = NULL;
		npUbsFreeAllocList(head);
		npCommunityFree(tx);
		--s_activeTxCount;
	}
	return sceKernelUnlockMutex(s_txListMutex, 1);
}

static inline __attribute__((always_inline)) int npUbsAcquireTxInline(SceInt32 txId, NpCommunityBackendTx **outTx)
{
	*outTx = NULL;
	NpCommunityBackendTx *found = &s_txListHead;
	if (txId == 0)
		return NP_COMMUNITY_ERR_TX_NOT_FOUND;

	int ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	/* the list is in the order of the IDs */
	while (found != NULL) {
		if (found->txId == txId) {
			ret = 0;
			*outTx = found;
			++found->refCount;
			break;
		}
		if (found->txId > txId) {
			*outTx = NULL;
			ret = NP_COMMUNITY_ERR_TX_NOT_FOUND;
			break;
		}
		found = found->next;
	}
	sceKernelUnlockMutex(s_txListMutex, 1);
	if (found == NULL)
		return NP_COMMUNITY_ERR_TX_NOT_FOUND;
	return ret;
}

static inline __attribute__((always_inline)) int npUbsTrackAllocInline(NpCommunityBackendTx *tx, void *allocPtr)
{
	int ret;

	if (allocPtr == NULL)
		return 0;

	NpCommunityAllocNode *node = static_cast<NpCommunityAllocNode *>(
		npCommunityAlloc(sizeof(NpCommunityAllocNode)));
	if (node != NULL) {
		ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
		if (ret >= 0) {
			node->ptr = allocPtr;
			node->next = tx->allocListHead;
			tx->allocListHead = node;
			sceKernelUnlockMutex(s_txListMutex, 1);
			return 0;
		}
	} else {
		ret = NP_COMMUNITY_ERR_NO_MEMORY;
	}
	if (node != NULL)
		npCommunityFree(node);
	return ret;
}

/* the transaction after the last one */
static inline __attribute__((always_inline)) int npUbsAddTx(NpCommunityBackendTx *tx)
{
	NpCommunityBackendTx *last = &s_txListHead;

	int ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
	if (ret < 0)
		return ret;

	for (NpCommunityBackendTx *next = s_txListHead.next; next != NULL; next = next->next)
		last = next;

	SceInt32 txId = ++s_nextTxId;
	++s_activeTxCount;
	if (last->txId > NP_COMMUNITY_TX_ID_WRAP_LIMIT) {
		txId = NP_COMMUNITY_TX_ID_START;
		s_nextTxId = NP_COMMUNITY_TX_ID_START;
	}
	tx->txId = txId;
	tx->next = NULL;
	tx->prev = last;
	last->next = tx;
	sceKernelUnlockMutex(s_txListMutex, 1);
	return txId;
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
	int ret;

	NpCommunityBackendTx *tx = static_cast<NpCommunityBackendTx *>(
		npCommunityAlloc(sizeof(NpCommunityBackendTx)));
	if (tx == NULL) {
		ret = NP_COMMUNITY_ERR_NO_MEMORY;
	} else {
		sceClibMemset(tx, 0, sizeof(NpCommunityBackendTx));
		tx->client = client;
		tx->serviceType = serviceType;
		tx->serviceParam = copiedParam;
		tx->ownerKind = ownerKind;
		ret = 0;
		if (copiedParam != NULL)
			ret = npUbsTrackAllocInline(tx, copiedParam);
		if (ret >= 0) {
			ret = npUbsAddTx(tx);
			if (ret >= 0)
				return tx->txId;
		}
	}
	if (tx != NULL) {
		NpCommunityAllocNode *head = tx->allocListHead;
		tx->allocListHead = NULL;
		npUbsFreeAllocList(head);
		npCommunityFree(tx);
	}
	return ret;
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

	NpCommunityBackendClient *client = s_clientListHead.next;
	while (client != NULL) {
		NpCommunityBackendClient *next = client->next;
		npUbsRemoveClient(client);
		client = next;
	}
	sceKernelUnlockMutex(s_clientListMutex, 1);
	sceKernelDeleteMutex(s_clientListMutex);
	s_clientListInit = 0;
	return 0;
}

/* 0x81037404 */
int npUbsClientCreate(const SceNpOnlineId *onlineId)
{
	int ret;

	NpCommunityBackendClient *client = static_cast<NpCommunityBackendClient *>(
		npCommunityAlloc(sizeof(NpCommunityBackendClient)));
	if (client == NULL) {
		ret = NP_COMMUNITY_ERR_NO_MEMORY;
	} else {
		sceClibMemset(client, 0, sizeof(NpCommunityBackendClient));
		sceClibMemcpy_safe(&client->onlineId, onlineId, sizeof(SceNpOnlineId));

		SceUID mutexId = sceKernelCreateMutex("SceNpCommunityClient", 2U, 0, NULL);
		if (mutexId >= 0)
			client->clientMutexId = mutexId;
		ret = mutexId;
		if (ret >= 0) {
			ret = sceHttpCreateTemplate(NP_UBS_USER_AGENT, 2, 0);
			if (ret >= 0) {
				SceInt32 templateId = ret;

				client->httpTemplateId = templateId;
				sceHttpsEnableOptionPrivate(templateId, NP_UBS_SSL_ENABLE_OPT);
				sceHttpsDisableOptionPrivate(templateId, NP_UBS_SSL_DISABLE_OPT);
				sceHttpSetConnectTimeOut(templateId, NP_UBS_CONNECT_TIMEOUT);
				sceHttpSetSendTimeOut(templateId, NP_UBS_SEND_TIMEOUT);
				sceHttpSetRecvTimeOut(templateId, NP_UBS_RECV_TIMEOUT);
				sceHttpSetAcceptEncodingGZIPEnabled(templateId, 0);
				sceHttpRemoveRequestHeader(templateId, "Accept");
				sceHttpRemoveRequestHeader(templateId, "Accept-Charset");
				ret = 0;
			}
			if (ret >= 0) {
				ret = npUbsRegisterClient(client);
				if (ret >= 0)
					return client->clientId;
			}
		}
	}
	if (client != NULL) {
		if (client->httpTemplateId > 0) {
			sceHttpDeleteTemplate(client->httpTemplateId);
			client->httpTemplateId = 0;
		}
		if (client->clientMutexId > 0)
			sceKernelDeleteMutex(client->clientMutexId);
		npCommunityFree(client);
	}
	return ret;
}

/* 0x810375B8 */
int npUbsClientRelease(NpCommunityBackendClient *client)
{
	if (client == NULL)
		return 0;

	int ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
	if (ret < 0)
		return ret;
	client->refCount--;
	if (client->markedForRemoval == 1 && client->refCount == 0)
		npUbsRemoveClient(client);
	return sceKernelUnlockMutex(s_clientListMutex, 1);
}

/* 0x81037644 */
int npUbsClientAcquire(const char *onlineIdName, NpCommunityBackendClient **outClient)
{
	return npUbsClientAcquireInline(onlineIdName, outClient);
}

/* 0x810376CC */
int npUbsClientDestroy(const char *onlineIdName)
{
	NpCommunityBackendClient *client;

	int ret = npUbsClientAcquireInline(onlineIdName, &client);
	if (ret >= 0) {
		ret = sceKernelLockMutex(s_clientListMutex, 1, NULL);
		if (ret >= 0) {
			client->markedForRemoval = 1;
			sceKernelUnlockMutex(s_clientListMutex, 1);
			npUbsClientRelease(client);
			return 0;
		}
	}
	if (client != NULL)
		npUbsClientRelease(client);
	return ret;
}

/* 0x810377A4 */
int npUbsBackendInit(void)
{
	if (s_backendInit == 1)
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
	return npUbsReleaseTxInline(tx);
}

/* 0x81038186 */
int npCommunityAcquireBackendTx(SceInt32 txId, NpCommunityBackendTx **outTx)
{
	return npUbsAcquireTxInline(txId, outTx);
}

/* 0x8103820C */
static int npUbsTxDestroyByOwner(SceInt32 txId, int ownerKind)
{
	NpCommunityBackendTx *tx;

	int ret = npUbsAcquireTxInline(txId, &tx);
	if (ret >= 0) {
		if (tx->ownerKind != ownerKind) {
			ret = NP_COMMUNITY_ERR_TX_NOT_FOUND;
		} else {
			npUbsAbortTx(txId);
			ret = sceKernelLockMutex(s_txListMutex, 1, NULL);
			if (ret >= 0) {
				if (tx->prev != NULL)
					tx->prev->next = tx->next;
				if (tx->next != NULL)
					tx->next->prev = tx->prev;
				tx->markedForRemoval = 1;
				sceKernelUnlockMutex(s_txListMutex, 1);
				if (tx != NULL)
					npUbsReleaseTxInline(tx);
				return 0;
			}
		}
	}
	if (tx != NULL)
		npUbsReleaseTxInline(tx);
	return ret;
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
	return npUbsTrackAllocInline(tx, allocPtr);
}
