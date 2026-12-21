/*
 * np_push_dispatcher.cpp
 * Push notification dispatcher for SceShell np_push_vsh.
 *
 * Original path: vsh/app/common/src/np/np_push_vsh/service/np_push_dispatcher.cpp
 */
#include "np_push_dispatcher.h"

extern "C" {
extern void SceNpCommonPs4_4A1E54C6(void *buf);
extern SceSize SceNpCommonPs4_5F8A1E12(void *buf);
extern void SceNpCommonPs4_74F1FA26(void *buf);
extern int SceNpCommonPs4_4A94BDE6(void *buf, void *dst, SceSize size, SceSize *outSize);
}

struct PushIpmiSession;
struct PushNotificationEntry;

namespace sce {
namespace Np {
namespace Push {

static const char *const kDispatcherSrcFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\service\\np_push_dispatcher.cpp";

static Dispatcher *s_dispatcherInstance = NULL;
static SceUInt32 s_nextHandlerId = 0;

extern int CtlRegisterHandler(Ctl *ctl, void *handler);
extern void *HeapAlloc(SceSize size);
extern void HeapFree(void *ptr);

/* Packet accessors from np_push_packet.cpp */
struct PacketUser;
struct PacketUserOpt;
class Packet {
public:
	int GetTo(PacketUser *outUser);
	int GetFrom(PacketUser *outUser);
	int GetFromWithOpt(PacketUserOpt *outUser);
	int GetQueryType(int *outType);
	void *GetBodyData(void);
	void *GetExtendedDataValue(int index, void *outElem);
};
extern int PacketGetDataString(void *pkt, void *out);
static inline int PacketGetServiceName(void *pkt, void *out) { return PacketGetDataString(pkt, out); }
extern int PacketHasNpId(void *pkt);
static inline int PacketGetNpId(void *pkt, void *out) { return static_cast<Packet *>(pkt)->GetFrom(static_cast<PacketUser *>(out)); }
extern int PacketHasTitleId(void *pkt);
extern int PacketGetTitleId(void *pkt, void *out);
static inline int PacketGetEventType(void *pkt, int *out) { return static_cast<Packet *>(pkt)->GetQueryType(out); }
static inline int PacketGetStatusCode(void *pkt, int *out) { return static_cast<Packet *>(pkt)->GetQueryType(out); }
extern int PacketGetReturnCode(void *pkt, int *out);
extern int PacketHasResultCode(void *pkt);
extern int PacketHasStatus(void *pkt);
static inline int PacketGetDataType(void *pkt, void *out) { return PacketGetDataString(pkt, out); }
static inline void *PacketGetDataLen(void *pkt) { return static_cast<Packet *>(pkt)->GetBodyData(); }
extern int PacketGetAttrCount(void *pkt);
static inline int PacketGetAttrAt(void *pkt, int idx, void *outKey) { static_cast<Packet *>(pkt)->GetExtendedDataValue(idx, outKey); return 0; }
static inline int PacketGetExtra(void *pkt, void *out) { return static_cast<Packet *>(pkt)->GetFromWithOpt(static_cast<PacketUserOpt *>(out)); }

struct OwnedDataBuf {
	void *ptr;
	SceSize allocSize;
	SceSize dataSize;
};

struct CallbackEntry {
	void *cb;
	void *arg;
	char prefix[68];
	int flags;
	int id;
};

struct ListNode {
	ListNode *prev;
	ListNode *next;
	void *obj;
};

struct CommCbNode {
	CommCbNode *prev;
	CommCbNode *next;
	void *cb;
	void *arg;
};

struct CallbackListNode {
	CallbackListNode *prev;
	CallbackListNode *next;
	CallbackEntry entry;
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
};

/* Helpers in np_push_ipc_context.cpp */

extern void IpcProcessContextPopPending(void **outRef, void *pctx);
extern void IpcProcessContextGetNextPending(void **outRef, void *pctx);
extern void IpcProcessContextPopComm(void **outRef, void *pctx);
extern void IpcProcessContextGetNextComm(void **outRef, void *pctx);

static void FreeSimpleList(ListHead *list)
{
	if (list->head != NULL) {
		ListNode *head = static_cast<ListNode *>(list->head);
		ListNode *cur = head->next;
		while (cur != head) {
			ListNode *next = cur->next;
			if (list->alloc != NULL) {
				SceNpCommonPs4_6B428829(list->alloc, cur);
			}
			cur = next;
		}
		if (list->alloc != NULL) {
			SceNpCommonPs4_6B428829(list->alloc, cur);
		}
	}
}

static void FreeRefList(ListHead *list)
{
	if (list->head != NULL) {
		ListNode *head = static_cast<ListNode *>(list->head);
		ListNode *cur = head->next;
		while (cur != head) {
			ListNode *next = cur->next;
			if (list->alloc != NULL) {
				if (cur->obj != NULL) {
					SceNpCommonPs4_93C97239(cur->obj);
				}
				SceNpCommonPs4_6B428829(list->alloc, cur);
			}
			cur = next;
		}
		if (list->alloc != NULL) {
			if (cur->obj != NULL) {
				SceNpCommonPs4_93C97239(cur->obj);
			}
			SceNpCommonPs4_6B428829(list->alloc, cur);
		}
	}
}

static int CopyDataSlice(DataSlice *src, OwnedDataBuf *dst)
{
	SceSize len = 0;
	if (src->pkt != NULL && src->length != 0) {
		SceUInt8 reader[8];
		SceNpCommonPs4_4A1E54C6(reader);
		len = SceNpCommonPs4_5F8A1E12(reader);
		SceNpCommonPs4_74F1FA26(reader);
	}
	if (len == 0) {
		HeapFree(dst->ptr);
		dst->ptr = NULL;
		dst->allocSize = 0;
		dst->dataSize = 0;
		return 0;
	}
	HeapFree(dst->ptr);
	dst->ptr = NULL;
	dst->allocSize = 0;
	dst->dataSize = 0;

	dst->ptr = HeapAlloc(len);
	if (dst->ptr == NULL) {
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	dst->allocSize = len;
	dst->dataSize = 0;

	if (src->pkt != NULL && src->length != 0) {
		SceUInt8 reader[8];
		SceNpCommonPs4_4A1E54C6(reader);
		int ret = SceNpCommonPs4_4A94BDE6(reader, dst->ptr, len, &dst->dataSize);
		SceNpCommonPs4_74F1FA26(reader);
		if (ret < 0) {
			return ret;
		}
	} else {
		dst->dataSize = 0;
	}
	return 0;
}

Dispatcher::Dispatcher()
{
	SceNpCommonPs4_4266D870(m_mutex);
	m_serviceList.head = NULL;
	m_serviceList.size = 0;
	m_serviceList.alloc = GetAllocator();
	m_titleList.head = NULL;
	m_titleList.size = 0;
	m_titleList.alloc = GetAllocator();
	m_commCbList.head = NULL;
	m_commCbList.size = 0;
	m_commCbList.alloc = GetAllocator();
	m_queryCbList.head = NULL;
	m_queryCbList.size = 0;
	m_queryCbList.alloc = GetAllocator();
	m_ipcCtxList.head = NULL;
	m_ipcCtxList.size = 0;
	m_ipcCtxList.alloc = GetAllocator();
}

Dispatcher::~Dispatcher()
{
	FreeRefList(&m_ipcCtxList);
	FreeSimpleList(&m_queryCbList);
	FreeSimpleList(&m_commCbList);
	FreeSimpleList(&m_titleList);
	FreeSimpleList(&m_serviceList);
	SceNpCommonPs4_294F0B1A(m_mutex);
}

int Dispatcher::Init(void)
{
	Ctl *ctl = GetCtlInstance();
	NP_PUSH_ASSERT("Init", kDispatcherSrcFile, 232, ctl != 0);

	int ret = SceNpCommonPs4_8AA7E995(m_mutex, "SceNpPushDispatcher", 1);
	if (ret >= 0) {
		ret = CtlRegisterHandler(ctl, static_cast<DispatcherHandler *>(this));
		if (ret >= 0) {
			return 0;
		}
	}
	if (SceNpCommonPs4_C78F5DF5(m_mutex) != 0) {
		SceNpCommonPs4_63EED478(m_mutex);
	}
	return ret;
}

void Dispatcher::OnStateChanged(SceUInt32 sessionId, int state)
{
	(void)sessionId;
	(void)state;
}

void Dispatcher::FindIpcProcessContext(void **outRef, SceUInt32 sessionId)
{
	ListNode *head = static_cast<ListNode *>(m_ipcCtxList.head);
	ListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		void *pctx = cur->obj;
		if (*((SceUInt32 *)pctx + 2) == sessionId) {
			*outRef = pctx;
			if (pctx != NULL) {
				SceNpCommonPs4_64BAC888(pctx);
			}
			return;
		}
		cur = cur->next;
	}
	*outRef = NULL;
}

int Dispatcher::NewIpcProcessContext(SceUInt32 sessionId)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *existing = NULL;
	FindIpcProcessContext(&existing, sessionId);
	bool found = (existing != NULL);
	if (existing != NULL) {
		SceNpCommonPs4_93C97239(existing);
	}
	if (found) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"NewIpcProcessContext", kDispatcherSrcFile, 266,
			"ASSERT", "!FindIpcProcessContext(session)"));
	}

	void *mem = SceNpCommonPs4_0C922423(0x34, GetAllocator());
	void *pctx = (mem != NULL) ? new (mem) IpcProcessContext(reinterpret_cast<IpcServerBase *>(sessionId)) : NULL;
	if (pctx == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	PushRefList *list = reinterpret_cast<PushRefList *>(&m_ipcCtxList);
	PushListNode *node = list->PushBack(pctx);
	SceNpCommonPs4_93C97239(pctx);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return (node != NULL) ? 0 : NP_PUSH_ERROR_OUT_OF_MEMORY;
}

void Dispatcher::DeleteIpcProcessContext(SceUInt32 sessionId)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	ListNode *head = static_cast<ListNode *>(m_ipcCtxList.head);
	ListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		if (*((SceUInt32 *)cur->obj + 2) == sessionId) {
			PushRefList *list = reinterpret_cast<PushRefList *>(&m_ipcCtxList);
			PushListNode *node = reinterpret_cast<PushListNode *>(cur);
			list->EraseTyped<3, true>(&node);
			break;
		}
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

int Dispatcher::SendNotification(SceUInt32 sessionId, void **pktRef)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pctx = NULL;
	FindIpcProcessContext(&pctx, sessionId);
	if (pctx == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A216u;
	}
	int ret = static_cast<IpcProcessContext *>(pctx)->CreateIpcUserContext(pktRef);
	SceNpCommonPs4_93C97239(pctx);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return (ret >= 0) ? 0 : ret;
}

int Dispatcher::SendEvent(SceUInt32 sessionId, void **pktRef)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pctx = NULL;
	FindIpcProcessContext(&pctx, sessionId);
	if (pctx == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A216u;
	}
	int ret = static_cast<IpcProcessContext *>(pctx)->DestroyIpcUserContext(*pktRef);
	SceNpCommonPs4_93C97239(pctx);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return (ret >= 0) ? 0 : ret;
}

int Dispatcher::SendError(SceUInt32 sessionId, void *pkt, int err)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pctx = NULL;
	FindIpcProcessContext(&pctx, sessionId);
	if (pctx == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A216u;
	}
	int ret = static_cast<IpcProcessContext *>(pctx)->RegisterService(pkt, err);
	SceNpCommonPs4_93C97239(pctx);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return (ret >= 0) ? 0 : ret;
}

int Dispatcher::SendCancel(SceUInt32 sessionId, void *pkt)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pctx = NULL;
	FindIpcProcessContext(&pctx, sessionId);
	if (pctx == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A216u;
	}
	int ret = static_cast<IpcProcessContext *>(pctx)->UnregisterService(pkt);
	SceNpCommonPs4_93C97239(pctx);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return (ret >= 0) ? 0 : ret;
}

int Dispatcher::PopNotification(SceUInt32 sessionId, void *outService, void *outNpId, void *outTitleId, int outDataType)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pkt = NULL;
	ListNode *head = static_cast<ListNode *>(m_ipcCtxList.head);
	ListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		if (*((SceUInt32 *)cur->obj + 2) == sessionId) {
			void *peeked = NULL;
			static_cast<IpcProcessContext *>(cur->obj)->PeekNotificationUserPacket(&peeked);
			if (peeked != NULL) {
				pkt = peeked;
				SceNpCommonPs4_64BAC888(pkt);
			}
			if (peeked != NULL) {
				SceNpCommonPs4_93C97239(peeked);
			}
			break;
		}
		cur = cur->next;
	}
	if (pkt == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A218u;
	}
	void *ref = pkt;
	SceNpCommonPs4_64BAC888(pkt);
	int ret = ParseNotificationPacket(&ref, outService, outNpId, outTitleId, outDataType, NULL, NULL, 0);
	if (ref != NULL) {
		SceNpCommonPs4_93C97239(ref);
	}
	if (ret >= 0) {
		SceNpCommonPs4_93C97239(pkt);
		SceNpCommonPs4_6BA5A164(m_mutex);
		return 0;
	}
	void *popped = NULL;
	static_cast<IpcProcessContext *>(cur->obj)->PopNotificationUserPacket(&popped);
	if (popped != pkt) {
		SceNpCommonPs4_93C97239(pkt);
		pkt = popped;
		if (pkt != NULL) {
			SceNpCommonPs4_64BAC888(pkt);
		}
	}
	if (popped != NULL) {
		SceNpCommonPs4_93C97239(popped);
	}
	if (pkt != NULL) {
		SceNpCommonPs4_93C97239(pkt);
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return ret;
}

int Dispatcher::GetNotification(SceUInt32 sessionId, bool requirePending, void *outService, void *outNpId,
	void *outTitleId, int outDataType, DataSlice *outData, DataSlice *outAttrs, int maxAttrs)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pkt = NULL;
	int ret;
	do {
		ListNode *head = static_cast<ListNode *>(m_ipcCtxList.head);
		ListNode *cur = (head != NULL) ? head->next : NULL;
		while (cur != head) {
			if (*((SceUInt32 *)cur->obj + 2) == sessionId) {
				void *popped = NULL;
				static_cast<IpcProcessContext *>(cur->obj)->PopNotificationUserPacket(&popped);
				if (popped != pkt) {
					if (pkt != NULL) {
						SceNpCommonPs4_93C97239(pkt);
					}
					pkt = popped;
					if (pkt != NULL) {
						SceNpCommonPs4_64BAC888(pkt);
					}
				}
				if (popped != NULL) {
					SceNpCommonPs4_93C97239(popped);
				}
				break;
			}
			cur = cur->next;
		}
		if (pkt == NULL) {
			SceNpCommonPs4_6BA5A164(m_mutex);
			return (int)0x8055A218u;
		}
		if (requirePending && *((int *)pkt + 4) != 0) {
			SceNpCommonPs4_93C97239(pkt);
			SceNpCommonPs4_6BA5A164(m_mutex);
			return (int)0x8055A218u;
		}
		void *ref = pkt;
		SceNpCommonPs4_64BAC888(pkt);
		ret = ParseNotificationPacket(&ref, outService, outNpId, outTitleId, outDataType, outData, outAttrs, maxAttrs);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
	} while (ret < 0);
	SceNpCommonPs4_93C97239(pkt);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

int Dispatcher::PopComm(SceUInt32 sessionId, void *outService, void *outNpId, void *outTitleId, int outDataType)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pkt = NULL;
	ListNode *head = static_cast<ListNode *>(m_ipcCtxList.head);
	ListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		if (*((SceUInt32 *)cur->obj + 2) == sessionId) {
			void *peeked = NULL;
			static_cast<IpcProcessContext *>(cur->obj)->PeekNotificationDataTypePacket(&peeked);
			if (peeked != NULL) {
				pkt = peeked;
				SceNpCommonPs4_64BAC888(pkt);
			}
			if (peeked != NULL) {
				SceNpCommonPs4_93C97239(peeked);
			}
			break;
		}
		cur = cur->next;
	}
	if (pkt == NULL) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A218u;
	}
	void *ref = pkt;
	SceNpCommonPs4_64BAC888(pkt);
	int ret = ParseNotificationPacket(&ref, outService, outNpId, outTitleId, outDataType, NULL, NULL, 0);
	if (ref != NULL) {
		SceNpCommonPs4_93C97239(ref);
	}
	if (ret >= 0) {
		SceNpCommonPs4_93C97239(pkt);
		SceNpCommonPs4_6BA5A164(m_mutex);
		return 0;
	}
	void *popped = NULL;
	static_cast<IpcProcessContext *>(cur->obj)->PopNotificationDataTypePacket(&popped);
	if (popped != pkt) {
		SceNpCommonPs4_93C97239(pkt);
		pkt = popped;
		if (pkt != NULL) {
			SceNpCommonPs4_64BAC888(pkt);
		}
	}
	if (popped != NULL) {
		SceNpCommonPs4_93C97239(popped);
	}
	if (pkt != NULL) {
		SceNpCommonPs4_93C97239(pkt);
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return ret;
}

int Dispatcher::GetComm(SceUInt32 sessionId, bool requirePending, void *outService, void *outNpId,
	void *outTitleId, int outDataType, DataSlice *outData, DataSlice *outAttrs, int maxAttrs)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	void *pkt = NULL;
	int ret;
	do {
		ListNode *head = static_cast<ListNode *>(m_ipcCtxList.head);
		ListNode *cur = (head != NULL) ? head->next : NULL;
		while (cur != head) {
			if (*((SceUInt32 *)cur->obj + 2) == sessionId) {
				void *popped = NULL;
				static_cast<IpcProcessContext *>(cur->obj)->PopNotificationDataTypePacket(&popped);
				if (popped != pkt) {
					if (pkt != NULL) {
						SceNpCommonPs4_93C97239(pkt);
					}
					pkt = popped;
					if (pkt != NULL) {
						SceNpCommonPs4_64BAC888(pkt);
					}
				}
				if (popped != NULL) {
					SceNpCommonPs4_93C97239(popped);
				}
				break;
			}
			cur = cur->next;
		}
		if (pkt == NULL) {
			SceNpCommonPs4_6BA5A164(m_mutex);
			return (int)0x8055A218u;
		}
		if (requirePending && *((int *)pkt + 4) != 0) {
			SceNpCommonPs4_93C97239(pkt);
			SceNpCommonPs4_6BA5A164(m_mutex);
			return (int)0x8055A218u;
		}
		void *ref = pkt;
		SceNpCommonPs4_64BAC888(pkt);
		ret = ParseNotificationPacket(&ref, outService, outNpId, outTitleId, outDataType, outData, outAttrs, maxAttrs);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
	} while (ret < 0);
	SceNpCommonPs4_93C97239(pkt);
	SceNpCommonPs4_6BA5A164(m_mutex);
	return 0;
}

int Dispatcher::ParseNotificationPacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
	int outDataType, DataSlice *outData, DataSlice *outAttrs, int maxAttrs)
{
	void *pkt = *pktRef;
	int ret = PacketGetServiceName(pkt, outService);
	if (ret < 0) {
		return ret;
	}
	if (PacketHasNpId(pkt) != 0) {
		ret = PacketGetNpId(pkt, outNpId);
		if (ret < 0) {
			return ret;
		}
	} else {
		sceClibMemset(outNpId, 0, 0x20);
	}
	if (PacketHasTitleId(pkt) != 0) {
		ret = PacketGetTitleId(pkt, outTitleId);
		if (ret < 0) {
			return ret;
		}
	} else {
		sceClibMemset(outTitleId, 0, 0x0C);
	}
	ret = PacketGetDataType(pkt, (void *)(uintptr_t)outDataType);
	if (ret < 0) {
		return ret;
	}
	if (outData != NULL) {
		SceSize len = (SceSize)PacketGetDataLen(pkt);
		if (len != 0) {
			if (outData->pkt != pkt) {
				if (outData->pkt != NULL) {
					SceNpCommonPs4_93C97239(outData->pkt);
				}
				outData->pkt = pkt;
				if (pkt != NULL) {
					SceNpCommonPs4_64BAC888(pkt);
				}
			}
			outData->length = len;
			outData->offset = 0;
		} else {
			if (outData->pkt != NULL) {
				SceNpCommonPs4_93C97239(outData->pkt);
				outData->pkt = NULL;
			}
			outData->offset = 0;
			outData->length = 0;
		}
	}
	if (outAttrs != NULL) {
		for (int i = 0; i < maxAttrs; ++i) {
			if (outAttrs[i].pkt != NULL) {
				SceNpCommonPs4_93C97239(outAttrs[i].pkt);
				outAttrs[i].pkt = NULL;
			}
			outAttrs[i].offset = 0;
			outAttrs[i].length = 0;
		}
		int count = PacketGetAttrCount(pkt);
		for (int i = 0; i < count; ++i) {
			SceSize offset = 0;
			SceSize len = (SceSize)PacketGetAttrAt(pkt, i, &offset);
			if (outAttrs[i].pkt != pkt) {
				if (outAttrs[i].pkt != NULL) {
					SceNpCommonPs4_93C97239(outAttrs[i].pkt);
				}
				outAttrs[i].pkt = pkt;
				if (pkt != NULL) {
					SceNpCommonPs4_64BAC888(pkt);
				}
			}
			outAttrs[i].offset = offset;
			outAttrs[i].length = len;
		}
	}
	return 0;
}

int Dispatcher::ParseCommPacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
	int outDataType, DataSlice *outData)
{
	int ret = static_cast<Packet *>(*pktRef)->GetTo(static_cast<PacketUser *>(outService));
	if (ret < 0) {
		return ret;
	}
	if (PacketHasNpId(*pktRef) != 0) {
		ret = static_cast<Packet *>(*pktRef)->GetFrom(static_cast<PacketUser *>(outNpId));
		if (ret < 0) {
			return ret;
		}
	} else {
		sceClibMemset(outNpId, 0, 0x20u);
	}
	if (PacketHasTitleId(*pktRef) != 0) {
		ret = PacketGetTitleId(*pktRef, outTitleId);
		if (ret < 0) {
			return ret;
		}
	} else {
		sceClibMemset(outTitleId, 0, 0x0Cu);
	}
	ret = PacketGetDataString(*pktRef, (void *)(uintptr_t)outDataType);
	if (ret < 0) {
		return ret;
	}
	void *body = static_cast<Packet *>(*pktRef)->GetBodyData();
	if (body != NULL) {
		void *pkt = *pktRef;
		if (pkt != outData->pkt) {
			if (outData->pkt != NULL) {
				SceNpCommonPs4_93C97239(outData->pkt);
			}
			outData->pkt = pkt;
			if (pkt != NULL) {
				SceNpCommonPs4_64BAC888(pkt);
			}
		}
	} else {
		if (outData->pkt != NULL) {
			SceNpCommonPs4_93C97239(outData->pkt);
			outData->pkt = NULL;
		}
		body = NULL;
	}
	outData->length = (SceSize)(uintptr_t)body;
	outData->offset = 0;
	return 0;
}

__attribute__((noinline)) static void AppendCallbackEntry(CallbackListNode **outNode, ListHead *rawList, const CallbackEntry *entry)
{
	if (rawList->head == NULL) {
		CallbackEntry zeroEntry;
		sceClibMemset(&zeroEntry, 0, sizeof(zeroEntry));
		CallbackListNode *sentinel = NULL;
		if (rawList->alloc != NULL) {
			void *raw = SceNpCommonPs4_AA980113(rawList->alloc, sizeof(CallbackListNode));
			if (raw != NULL) {
				CallbackListNode *n = new (raw) CallbackListNode;
				if (n != NULL) {
					n->entry = zeroEntry;
					sentinel = n;
				}
			}
		}
		rawList->head = sentinel;
		if (sentinel == NULL) {
			*outNode = NULL;
			return;
		}
		sentinel->prev = sentinel;
		sentinel->next = sentinel;
	}
	CallbackEntry copyEntry = *entry;
	CallbackListNode *node = NULL;
	if (rawList->alloc != NULL) {
		void *raw = SceNpCommonPs4_AA980113(rawList->alloc, sizeof(CallbackListNode));
		if (raw != NULL) {
			CallbackListNode *n = new (raw) CallbackListNode;
			if (n != NULL) {
				n->entry = copyEntry;
				node = n;
			}
		}
	}
	if (node == NULL) {
		*outNode = NULL;
		return;
	}
	CallbackListNode *sentinel = static_cast<CallbackListNode *>(rawList->head);
	node->prev = sentinel->prev;
	node->next = sentinel;
	sentinel->prev->next = node;
	sentinel->prev = node;
	rawList->size++;
	*outNode = node;
}

int Dispatcher::RegisterService(const char *prefix, int flags, void *cb, void *arg, int *outId)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	if ((flags & 2) == 0 && (flags & 1) == 0) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A203u;
	}
	CallbackEntry entry;
	entry.cb = cb;
	entry.arg = arg;
	entry.flags = flags;
	int id = SceNpCommonPs4_741F88FE(&s_nextHandlerId) + 1;
	if (id == 0) {
		id = SceNpCommonPs4_741F88FE(&s_nextHandlerId) + 1;
	}
	entry.id = id;
	if (sceClibStrnlen(prefix, 0xFFFFFFFFu) >= 0x41) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A203u;
	}
	sceClibMemset(entry.prefix, 0, 0x41);
	sceClibStrncpy(entry.prefix, prefix, 0x40);
	entry.prefix[64] = '\0';
	CallbackListNode *node = NULL;
	AppendCallbackEntry(&node, &m_serviceList, &entry);
	if (node != NULL) {
		*outId = entry.id;
		SceNpCommonPs4_6BA5A164(m_mutex);
		return 0;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return NP_PUSH_ERROR_OUT_OF_MEMORY;
}

int Dispatcher::RegisterTitle(const char *prefix, int flags, void *cb, void *arg, int *outId)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	if ((flags & 2) == 0 && (flags & 1) == 0) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A203u;
	}
	CallbackEntry entry;
	entry.cb = cb;
	entry.arg = arg;
	entry.flags = flags;
	int id = SceNpCommonPs4_741F88FE(&s_nextHandlerId) + 1;
	if (id == 0) {
		id = SceNpCommonPs4_741F88FE(&s_nextHandlerId) + 1;
	}
	entry.id = id;
	if (sceClibStrnlen(prefix, 0xFFFFFFFFu) >= 0x41) {
		SceNpCommonPs4_6BA5A164(m_mutex);
		return (int)0x8055A203u;
	}
	sceClibMemset(entry.prefix, 0, 0x41);
	sceClibStrncpy(entry.prefix, prefix, 0x40);
	entry.prefix[64] = '\0';
	CallbackListNode *node = NULL;
	AppendCallbackEntry(&node, &m_titleList, &entry);
	if (node != NULL) {
		*outId = entry.id;
		SceNpCommonPs4_6BA5A164(m_mutex);
		return 0;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return NP_PUSH_ERROR_OUT_OF_MEMORY;
}

int Dispatcher::Unregister(int id)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	CallbackListNode *head = static_cast<CallbackListNode *>(m_serviceList.head);
	CallbackListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		if (cur->entry.id == id) {
			PushRefList *list = reinterpret_cast<PushRefList *>(&m_serviceList);
			PushListNode *node = reinterpret_cast<PushListNode *>(cur);
			list->EraseTyped<1, false>(&node);
			SceNpCommonPs4_6BA5A164(m_mutex);
			return 0;
		}
		cur = cur->next;
	}
	head = static_cast<CallbackListNode *>(m_titleList.head);
	cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		if (cur->entry.id == id) {
			PushRefList *list = reinterpret_cast<PushRefList *>(&m_titleList);
			PushListNode *node = reinterpret_cast<PushListNode *>(cur);
			list->EraseTyped<2, false>(&node);
			SceNpCommonPs4_6BA5A164(m_mutex);
			return 0;
		}
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
	return (int)0x8055A203u;
}

void Dispatcher::DispatchTitleCallbacks(int npId, int dataType, int titleId, const char *service, int dataPtr, int dataSize)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	int outSize = (dataSize != 0) ? (dataSize - 1) : 0;
	int outPtr = (dataSize != 0) ? dataPtr : 0;
	CallbackListNode *head = static_cast<CallbackListNode *>(m_titleList.head);
	CallbackListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		SceSize len = sceClibStrnlen(cur->entry.prefix, 0xFFFFFFFFu);
		if (((cur->entry.flags & 1) != 0 && sceClibStrncmp(cur->entry.prefix, service, len) == 0) ||
		    ((cur->entry.flags & 2) != 0 && sceClibStrncmp(cur->entry.prefix, service, len + 1) == 0)) {
			typedef void (*CbFn)(int, int, int, const char *, int, int, void *);
			reinterpret_cast<CbFn>(cur->entry.cb)(npId, dataType, titleId, service, outPtr, outSize, cur->entry.arg);
		}
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Dispatcher::DispatchServiceCallbacks(int npId, int dataType, const char *service, int dataPtr, int dataSize)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	int outSize = (dataSize != 0) ? (dataSize - 1) : 0;
	int outPtr = (dataSize != 0) ? dataPtr : 0;
	CallbackListNode *head = static_cast<CallbackListNode *>(m_serviceList.head);
	CallbackListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		SceSize len = sceClibStrnlen(cur->entry.prefix, 0xFFFFFFFFu);
		if (((cur->entry.flags & 1) != 0 && sceClibStrncmp(cur->entry.prefix, service, len) == 0) ||
		    ((cur->entry.flags & 2) != 0 && sceClibStrncmp(cur->entry.prefix, service, len + 1) == 0)) {
			typedef void (*CbFn)(int, int, const char *, int, int, void *);
			reinterpret_cast<CbFn>(cur->entry.cb)(npId, dataType, service, outPtr, outSize, cur->entry.arg);
		}
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Dispatcher::ReceiveNotificationPacket(SceUInt32 sessionId, void **pktRef)
{
	(void)sessionId;
	DataSlice data = { NULL, 0, 0 };
	OwnedDataBuf dataBuf = { NULL, 0, 0 };
	DataSlice attrs[10];
	sceClibMemset(attrs, 0, sizeof(attrs));

	SceUInt8 service[32];
	SceUInt8 npId[32];
	SceUInt8 titleId[12];
	char dataType[68];

	void *ref = *pktRef;
	if (ref != NULL) {
		SceNpCommonPs4_64BAC888(ref);
	}
	int ret = ParseNotificationPacket(&ref, service, npId, titleId, (int)(uintptr_t)dataType, &data, attrs, 10);
	if (ref != NULL) {
		SceNpCommonPs4_93C97239(ref);
	}
	if (ret >= 0 && CopyDataSlice(&data, &dataBuf) >= 0) {
		SceUInt8 zeroTitle[12];
		sceClibMemset(zeroTitle, 0, 0x0C);
		void *npIdPtr = (*((SceUInt64 *)npId) != 0) ? npId : NULL;
		if (sceClibMemcmp(titleId, zeroTitle, 0x0C) != 0) {
			DispatchTitleCallbacks((int)(uintptr_t)service, (int)(uintptr_t)npIdPtr, (int)(uintptr_t)titleId,
				dataType, (int)(uintptr_t)dataBuf.ptr, (int)dataBuf.dataSize);
		} else {
			DispatchServiceCallbacks((int)(uintptr_t)service, (int)(uintptr_t)npIdPtr,
				dataType, (int)(uintptr_t)dataBuf.ptr, (int)dataBuf.dataSize);
		}
	}
	for (int i = 9; i >= 0; --i) {
		if (attrs[i].pkt != NULL) {
			SceNpCommonPs4_93C97239(attrs[i].pkt);
		}
	}
	if (dataBuf.ptr != NULL) {
		HeapFree(dataBuf.ptr);
	}
	if (data.pkt != NULL) {
		SceNpCommonPs4_93C97239(data.pkt);
	}
}

void Dispatcher::NotifyNotification(SceUInt32 sessionId, void **pktRef)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	ListNode *head = static_cast<ListNode *>(m_ipcCtxList.head);
	ListNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		void *ref = *pktRef;
		if (ref != NULL) {
			SceNpCommonPs4_64BAC888(ref);
		}
		static_cast<IpcProcessContext *>(cur->obj)->ReceiveNotificationPacket(&ref);
		if (ref != NULL) {
			SceNpCommonPs4_93C97239(ref);
		}
		cur = cur->next;
	}
	(void)sessionId;
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Dispatcher::OnNotification(SceUInt32 sessionId, void **pktRef)
{
	void *ref = *pktRef;
	if (ref != NULL) {
		SceNpCommonPs4_64BAC888(ref);
	}
	NotifyNotification(sessionId, &ref);
	if (ref != NULL) {
		SceNpCommonPs4_93C97239(ref);
	}
	ref = *pktRef;
	if (ref != NULL) {
		SceNpCommonPs4_64BAC888(ref);
	}
	ReceiveNotificationPacket(sessionId, &ref);
	if (ref != NULL) {
		SceNpCommonPs4_93C97239(ref);
	}
}

void Dispatcher::DispatchCommCallbacks(void *service, void *npId, void *titleId, char *dataType, void *dataPtr, int dataSize)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	int outSize = (dataSize != 0) ? (dataSize - 1) : 0;
	void *outPtr = (dataSize != 0) ? dataPtr : NULL;
	CommCbNode *head = static_cast<CommCbNode *>(m_commCbList.head);
	CommCbNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		typedef void (*CbFn)(void *, void *, void *, char *, void *, int, void *);
		reinterpret_cast<CbFn>(cur->cb)(service, npId, titleId, dataType, outPtr, outSize, cur->arg);
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Dispatcher::ReceiveCommPacket(SceUInt32 sessionId, void **pktRef)
{
	(void)sessionId;
	DataSlice data = { NULL, 0, 0 };
	OwnedDataBuf dataBuf = { NULL, 0, 0 };
	SceUInt8 service[32];
	SceUInt8 npId[32];
	SceUInt8 titleId[12];
	char dataType[68];

	void *ref = *pktRef;
	if (ref != NULL) {
		SceNpCommonPs4_64BAC888(ref);
	}
	int ret = ParseCommPacket(&ref, service, npId, titleId, (int)(uintptr_t)dataType, &data);
	if (ref != NULL) {
		SceNpCommonPs4_93C97239(ref);
	}
	if (ret >= 0 && CopyDataSlice(&data, &dataBuf) >= 0) {
		NP_PUSH_ASSERT("ReceiveServiceCommunicationPacket", kDispatcherSrcFile, 883, dataBuf.dataSize > 0);
		SceUInt8 zeroTitle[12];
		sceClibMemset(zeroTitle, 0, 0x0C);
		void *titlePtr = (sceClibMemcmp(titleId, zeroTitle, 0x0C) != 0) ? titleId : NULL;
		DispatchCommCallbacks(service, npId, titlePtr, dataType, dataBuf.ptr, (int)dataBuf.dataSize);
	}
	if (dataBuf.ptr != NULL) {
		HeapFree(dataBuf.ptr);
	}
	if (data.pkt != NULL) {
		SceNpCommonPs4_93C97239(data.pkt);
	}
}

void Dispatcher::OnEvent(SceUInt32 sessionId, void **pktRef)
{
	void *ref = *pktRef;
	if (ref != NULL) {
		SceNpCommonPs4_64BAC888(ref);
	}
	ReceiveCommPacket(sessionId, &ref);
	if (ref != NULL) {
		SceNpCommonPs4_93C97239(ref);
	}
}

int Dispatcher::ParseQueryRequestPacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
	bool *outHasTitle, void *outExtra, void *outDataType, int *outEvent, int outStr, DataSlice *outData)
{
	void *pkt = *pktRef;
	int ret = PacketGetServiceName(pkt, outService);
	if (ret < 0) return ret;
	ret = PacketGetNpId(pkt, outNpId);
	if (ret < 0) return ret;
	ret = PacketGetDataString(pkt, outDataType);
	if (ret < 0) return ret;
	if (PacketHasTitleId(pkt) != 0) {
		ret = PacketGetTitleId(pkt, outTitleId);
		if (ret < 0) return ret;
		*outHasTitle = true;
	} else {
		*outHasTitle = false;
	}
	ret = PacketGetStatusCode(pkt, outEvent);
	if (ret < 0) return ret;
	ret = PacketGetExtra(pkt, outExtra);
	if (ret < 0) return ret;
	ret = PacketGetDataType(pkt, (void *)(uintptr_t)outStr);
	if (ret < 0) return ret;
	SceSize len = (SceSize)PacketGetDataLen(pkt);
	if (len != 0) {
		if (outData->pkt != pkt) {
			if (outData->pkt != NULL) SceNpCommonPs4_93C97239(outData->pkt);
			outData->pkt = pkt;
			if (pkt != NULL) SceNpCommonPs4_64BAC888(pkt);
		}
		outData->length = len;
		outData->offset = 0;
	} else {
		if (outData->pkt != NULL) {
			SceNpCommonPs4_93C97239(outData->pkt);
			outData->pkt = NULL;
		}
		outData->offset = 0;
		outData->length = 0;
	}
	return 0;
}

void Dispatcher::DispatchQueryCallbacks(void *service, void *npId, void *dataType, void *titleId,
	void *extra, int eventType, char *str, void *dataPtr, int dataSize)
{
	SceNpCommonPs4_A2A8493B(m_mutex);
	int outSize = (dataSize != 0) ? (dataSize - 1) : 0;
	void *outPtr = (dataSize != 0) ? dataPtr : NULL;
	CommCbNode *head = static_cast<CommCbNode *>(m_queryCbList.head);
	CommCbNode *cur = (head != NULL) ? head->next : NULL;
	while (cur != head) {
		typedef void (*CbFn)(void *, void *, void *, void *, void *, int, char *, void *, int, void *);
		reinterpret_cast<CbFn>(cur->cb)(service, npId, dataType, titleId, extra, eventType, str, outPtr, outSize, cur->arg);
		cur = cur->next;
	}
	SceNpCommonPs4_6BA5A164(m_mutex);
}

void Dispatcher::ReceiveQueryRequestPacket(SceUInt32 sessionId, void **pktRef)
{
	(void)sessionId;
	bool hasTitle = false;
	int eventType = 0;
	DataSlice data = { NULL, 0, 0 };
	OwnedDataBuf dataBuf = { NULL, 0, 0 };
	SceUInt8 extra[32];
	SceUInt8 titleId[12];
	SceUInt8 service[32];
	SceUInt8 npId[32];
	SceUInt8 dataType[48];
	char str[68];

	void *ref = *pktRef;
	if (ref != NULL) SceNpCommonPs4_64BAC888(ref);
	int ret = ParseQueryRequestPacket(&ref, service, npId, dataType, &hasTitle, titleId, extra, &eventType, (int)(uintptr_t)str, &data);
	if (ref != NULL) SceNpCommonPs4_93C97239(ref);

	if (ret >= 0 && CopyDataSlice(&data, &dataBuf) >= 0) {
		NP_PUSH_ASSERT("ReceiveServiceQueryRequestPacket", kDispatcherSrcFile, 1001, dataBuf.dataSize > 0);
		void *titlePtr = hasTitle ? titleId : NULL;
		DispatchQueryCallbacks(service, npId, dataType, titlePtr, extra, eventType, str, dataBuf.ptr, (int)dataBuf.dataSize);
	}
	if (dataBuf.ptr != NULL) HeapFree(dataBuf.ptr);
	if (data.pkt != NULL) SceNpCommonPs4_93C97239(data.pkt);
}

void Dispatcher::OnError(SceUInt32 sessionId, void **pktRef)
{
	void *ref = *pktRef;
	if (ref != NULL) SceNpCommonPs4_64BAC888(ref);
	ReceiveQueryRequestPacket(sessionId, &ref);
	if (ref != NULL) SceNpCommonPs4_93C97239(ref);
}

void Dispatcher::OnQueryResponse(SceUInt32 sessionId, void (*cb)(int, void *, void *, void *, void *,
	int, int, int, int, void *, int, int, int), int userdata, int resultCode, void **pktRef)
{
	void *ref = *pktRef;
	if (ref != NULL) SceNpCommonPs4_64BAC888(ref);
	ReceiveQueryResponsePacket(sessionId, cb, userdata, resultCode, &ref);
	if (ref != NULL) SceNpCommonPs4_93C97239(ref);
}

int Dispatcher::ParseQueryResponsePacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
	bool *outHasTitle, void *outExtra, int outEvent, int *outStatus, int *outResult, int outDataType, DataSlice *outData)
{
	void *pkt = *pktRef;
	int ret = PacketGetServiceName(pkt, outService);
	if (ret < 0) return ret;
	ret = PacketGetNpId(pkt, outNpId);
	if (ret < 0) return ret;
	ret = PacketGetDataString(pkt, outTitleId);
	if (ret < 0) return ret;
	if (PacketHasTitleId(pkt) != 0) {
		ret = PacketGetTitleId(pkt, outExtra);
		if (ret < 0) return ret;
		*outHasTitle = true;
	} else {
		*outHasTitle = false;
	}
	ret = PacketGetStatusCode(pkt, (int *)(uintptr_t)outEvent);
	if (ret < 0) return ret;
	if (PacketHasStatus(pkt) != 0) {
		ret = PacketGetReturnCode(pkt, outStatus);
		if (ret < 0) return ret;
	} else {
		*outStatus = 0;
	}
	if (PacketHasResultCode(pkt) != 0) {
		ret = PacketGetEventType(pkt, outResult);
		if (ret < 0) return ret;
	} else {
		*outResult = -1;
	}
	ret = PacketGetDataType(pkt, (void *)(uintptr_t)outDataType);
	if (ret < 0) return ret;
	SceSize len = (SceSize)PacketGetDataLen(pkt);
	if (len != 0) {
		if (outData->pkt != pkt) {
			if (outData->pkt != NULL) SceNpCommonPs4_93C97239(outData->pkt);
			outData->pkt = pkt;
			if (pkt != NULL) SceNpCommonPs4_64BAC888(pkt);
		}
		outData->length = len;
		outData->offset = 0;
	} else {
		if (outData->pkt != NULL) {
			SceNpCommonPs4_93C97239(outData->pkt);
			outData->pkt = NULL;
		}
		outData->offset = 0;
		outData->length = 0;
	}
	return 0;
}

void Dispatcher::ReceiveQueryResponsePacket(SceUInt32 sessionId,
	void (*cb)(int, void *, void *, void *, void *, int, int, int, int, void *, int, int, int),
	int userdata, int resultCode, void **pktRef)
{
	void *pkt = *pktRef;
	int err = (resultCode < 0) ? resultCode : (int)0x8055A200u;
	int eventType = 0;
	int status = 0;
	int result = -1;

	if (pkt == NULL || (err = PacketGetStatusCode(pkt, &eventType)) < 0) {
		SceNpCommonPs4_A2A8493B(m_mutex);
		if (cb != NULL) cb((int)sessionId, NULL, NULL, NULL, NULL, 0, err, 0, -1, NULL, 0, 0, userdata);
		SceNpCommonPs4_6BA5A164(m_mutex);
		return;
	}

	if (eventType != 3) {
		SceNpCommonPs4_64BAC888(pkt);
		err = PacketGetStatusCode(pkt, &eventType);
		if (err >= 0) {
			err = (PacketHasStatus(pkt) != 0) ? PacketGetReturnCode(pkt, &status) : (status = 0, 0);
		}
		if (err >= 0) {
			err = (PacketHasResultCode(pkt) != 0) ? PacketGetEventType(pkt, &result) : (result = -1, 0);
		}
		SceNpCommonPs4_93C97239(pkt);
		SceNpCommonPs4_A2A8493B(m_mutex);
		if (err < 0) {
			if (cb != NULL) cb((int)sessionId, NULL, NULL, NULL, NULL, 0, err, 0, -1, NULL, 0, 0, userdata);
		} else {
			if (cb != NULL) cb((int)sessionId, NULL, NULL, NULL, NULL, eventType, resultCode, status, result, NULL, 0, 0, userdata);
		}
		SceNpCommonPs4_6BA5A164(m_mutex);
		return;
	}

	bool hasTitle = false;
	DataSlice data = { NULL, 0, 0 };
	OwnedDataBuf dataBuf = { NULL, 0, 0 };
	SceUInt8 titleId[12];
	SceUInt8 service[32];
	SceUInt8 npId[32];
	SceUInt8 dataType[48];
	char str[68];

	SceNpCommonPs4_64BAC888(pkt);
	err = ParseQueryResponsePacket(&pkt, service, npId, dataType, &hasTitle, titleId,
		(int)(uintptr_t)&eventType, &status, &result, (int)(uintptr_t)str, &data);
	SceNpCommonPs4_93C97239(pkt);

	if (err >= 0 && (err = CopyDataSlice(&data, &dataBuf)) >= 0) {
		void *titlePtr = hasTitle ? titleId : NULL;
		SceNpCommonPs4_A2A8493B(m_mutex);
		int outSize = (dataBuf.dataSize != 0) ? (int)(dataBuf.dataSize - 1) : 0;
		void *outPtr = (dataBuf.dataSize != 0) ? dataBuf.ptr : NULL;
		if (cb != NULL) cb((int)sessionId, service, npId, dataType, titlePtr, eventType, resultCode, status, result, str, (int)(uintptr_t)outPtr, outSize, userdata);
		SceNpCommonPs4_6BA5A164(m_mutex);
	} else {
		SceNpCommonPs4_A2A8493B(m_mutex);
		if (cb != NULL) cb((int)sessionId, NULL, NULL, NULL, NULL, 0, err, 0, -1, NULL, 0, 0, userdata);
		SceNpCommonPs4_6BA5A164(m_mutex);
	}
	if (dataBuf.ptr != NULL) HeapFree(dataBuf.ptr);
	if (data.pkt != NULL) SceNpCommonPs4_93C97239(data.pkt);
}

int InitDispatcherInstance(void)
{
	NP_PUSH_ASSERT("InitInstance", kDispatcherSrcFile, 1610, s_dispatcherInstance == 0);
	void *mem = SceNpCommonPs4_0C922423(0x50, GetAllocator());
	Dispatcher *inst = (mem != NULL) ? new (mem) Dispatcher() : NULL;
	s_dispatcherInstance = inst;
	if (inst == NULL) {
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	int ret = inst->Init();
	if (ret >= 0) {
		return 0;
	}
	if (s_dispatcherInstance != NULL) {
		delete s_dispatcherInstance;
		s_dispatcherInstance = NULL;
	}
	return ret;
}

void TermDispatcherInstance(void)
{
	if (s_dispatcherInstance != NULL) {
		delete s_dispatcherInstance;
	}
	s_dispatcherInstance = NULL;
}

__attribute__((noinline)) Dispatcher *GetDispatcherInstance(void)
{
	return s_dispatcherInstance;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */

int shellNpPushRegisterService(const char *servicePrefix, int matchMode, void *cb, void *arg, int *outHandle)
{
	sce::Np::Push::Dispatcher *disp = sce::Np::Push::GetDispatcherInstance();
	if (disp == NULL) {
		return NP_PUSH_ERROR_NOT_INITIALIZED;
	}
	int ret = disp->RegisterService(servicePrefix, matchMode, cb, arg, outHandle);
	return (ret >= 0) ? 0 : ret;
}

int shellNpPushRegisterTitle(const char *servicePrefix, int matchMode, void *cb, void *arg, int *outHandle)
{
	sce::Np::Push::Dispatcher *disp = sce::Np::Push::GetDispatcherInstance();
	if (disp == NULL) {
		return NP_PUSH_ERROR_NOT_INITIALIZED;
	}
	int ret = disp->RegisterTitle(servicePrefix, matchMode, cb, arg, outHandle);
	return (ret >= 0) ? 0 : ret;
}

int shellNpPushUnregister(int handle)
{
	sce::Np::Push::Dispatcher *disp = sce::Np::Push::GetDispatcherInstance();
	if (disp == NULL) {
		return NP_PUSH_ERROR_NOT_INITIALIZED;
	}
	int ret = disp->Unregister(handle);
	return (ret >= 0) ? 0 : ret;
}
