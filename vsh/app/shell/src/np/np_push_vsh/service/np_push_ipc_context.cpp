/*
 * np_push_ipc_context.cpp
 * Reimplementation of SceShell np_push_vsh IPC user/process contexts.
 */
#include "np_push_dispatcher.h"
#include <libkernel/libkernel.h>

extern "C" {

extern void SceNpCommonPs4_108738F2(void *refObj);
extern void SceNpCommonPs4_BA23AD76(void *refObj);
extern int SceNpCommonPs4_21B2C0B7(const void *lhs, const void *rhs);
extern void *SceNpCommonPs4_AEC0DAC5(void *dst, const void *src);

} /* extern "C" */

namespace sce {
namespace Np {
namespace Push {



typedef IpcListNode ListNode;
typedef IpcRefPtrList RefPtrList;

inline void IpcRefPtrList::ClearWithRelease() {
		if (sentinel != 0) {
			ListNode *cur = sentinel->next;
			while (cur != sentinel) {
				ListNode *next = cur->next;
				if (allocator != 0) {
					if (cur->value != 0) {
						SceNpCommonPs4_93C97239(cur->value);
					}
					SceNpCommonPs4_6B428829(allocator, cur);
				}
				cur = next;
			}
			if (allocator != 0) {
				if (cur->value != 0) {
					SceNpCommonPs4_93C97239(cur->value);
				}
				SceNpCommonPs4_6B428829(allocator, cur);
			}
		}
	}

inline void IpcRefPtrList::ClearRaw() {
		if (sentinel != 0) {
			ListNode *cur = sentinel->next;
			while (cur != sentinel) {
				ListNode *next = cur->next;
				if (allocator != 0) {
					SceNpCommonPs4_6B428829(allocator, cur);
				}
				cur = next;
			}
			if (allocator != 0) {
				SceNpCommonPs4_6B428829(allocator, cur);
			}
		}
	}

__attribute__((noinline)) void IpcRefPtrList::PeekFront(void **out) const {
		if (count == 0) {
			*out = 0;
			return;
		}
		void *val = 0;
		ListNode *first = (sentinel != 0) ? sentinel->next : 0;
		void *raw = first->value;
		if (raw != 0) {
			val = raw;
			SceNpCommonPs4_64BAC888(val);
		}
		*out = val;
		if (val != 0) {
			SceNpCommonPs4_64BAC888(val);
			SceNpCommonPs4_93C97239(val);
		}
	}

__attribute__((noinline)) void IpcRefPtrList::PopFront(void **out) {
		if (count == 0) {
			*out = 0;
			return;
		}
		ListNode *first = (sentinel != 0) ? sentinel->next : 0;
		void *val = 0;
		void *raw = first->value;
		if (raw != 0) {
			val = raw;
			SceNpCommonPs4_64BAC888(val);
		}
		if (count != 0) {
			ListNode *node = sentinel->next;
			ListNode *prev = node->prev;
			ListNode *next = node->next;
			next->prev = prev;
			prev->next = next;
			if (allocator != 0) {
				if (node->value != 0) {
					SceNpCommonPs4_93C97239(node->value);
				}
				SceNpCommonPs4_6B428829(allocator, node);
			}
			count--;
		}
		*out = val;
		if (val != 0) {
			SceNpCommonPs4_64BAC888(val);
			SceNpCommonPs4_93C97239(val);
		}
	}

struct IpcUserContext {
	void *refData;
	IpcProcessContext *m_procCtx;
	char m_onlineId[0x18];
	RefPtrList m_pktList;
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }

	IpcUserContext(IpcProcessContext *procCtx, const void *onlineId) {
		SceNpCommonPs4_108738F2(this);
		m_procCtx = procCtx;
		SceNpCommonPs4_AEC0DAC5(m_onlineId, onlineId);
		m_pktList.Init();
	}

	virtual ~IpcUserContext();
};

IpcUserContext::~IpcUserContext() {
	m_pktList.ClearWithRelease();
	SceNpCommonPs4_1543D7EE(m_onlineId);
	SceNpCommonPs4_BA23AD76(this);
}

struct IpcRegEntry {
	char data[0x44];
	int matchMode;
};

struct IpcRegNode {
	IpcRegNode *prev;
	IpcRegNode *next;
	IpcRegEntry entry;
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
};

IpcProcessContext::IpcProcessContext(IpcServerBase *server) {
	SceNpCommonPs4_108738F2(this);
	m_server = server;
	m_processId = server->GetProcessId();
	m_userList.Init();
	m_regList.Init();
	m_dataPktList.Init();
}

IpcProcessContext::~IpcProcessContext() {
	m_dataPktList.ClearWithRelease();
	m_regList.ClearRaw();
	m_userList.ClearWithRelease();
	SceNpCommonPs4_BA23AD76(this);
}

int IpcProcessContext::ReceiveNotificationDataTypePacket(void *const *pktPtr) {
	if (!PacketHasDataType(*pktPtr)) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"ReceiveNotificationDataTypePacket",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\service\\np_push_ipc_context.cpp",
			406,
			"ASSERT",
			"pkt->HasDataType()"));
	}

	PushRefList *dataList = reinterpret_cast<PushRefList *>(&m_dataPktList);
	IpcRegNode *sentinel = reinterpret_cast<IpcRegNode *>(m_regList.sentinel);
	IpcRegNode *cur = (sentinel != 0) ? sentinel->next : 0;
	while (cur != sentinel) {
		if (cur->entry.matchMode == 1) {
			if (PacketMatchServiceExact(*pktPtr, reinterpret_cast<const char *>(&cur->entry))) {
				if (m_dataPktList.count >= 0x10u) {
					return (int)0x8055A219u;
				}
				if (dataList->PushBack(*pktPtr) == 0) {
					return NP_PUSH_ERROR_OUT_OF_MEMORY;
				}
			}
		} else if (cur->entry.matchMode == 2) {
			if (PacketMatchServicePrefix(*pktPtr, reinterpret_cast<const char *>(&cur->entry))) {
				if (m_dataPktList.count >= 0x10u) {
					return (int)0x8055A219u;
				}
				if (dataList->PushBack(*pktPtr) == 0) {
					return NP_PUSH_ERROR_OUT_OF_MEMORY;
				}
			}
		}
		cur = cur->next;
	}

	if (m_dataPktList.count == 0) {
		return 0;
	}
	int ret = npServiceNotifyEvent(m_server, 0, 0, 2);
	return (ret >= 0) ? 0 : ret;
}

struct PktUserInfo {
	char header[8];
	char onlineId[0x18];
};

struct PacketUser;
class Packet {
public:
	int GetTo(PacketUser *outUser);
};

int IpcProcessContext::ReceiveNotificationUserPacket(void *const *pktPtr) {
	PktUserInfo info;
	int ret = static_cast<Packet *>(*pktPtr)->GetTo(reinterpret_cast<PacketUser *>(&info));
	if (ret < 0) {
		return ret;
	}

	ListNode *cur = (m_userList.sentinel != 0) ? m_userList.sentinel->next : 0;
	while (cur != m_userList.sentinel) {
		IpcUserContext *uctx = static_cast<IpcUserContext *>(cur->value);
		char tmpId[0x18];
		SceNpCommonPs4_D0787194(tmpId, info.onlineId);
		int match = SceNpCommonPs4_21B2C0B7(uctx->m_onlineId, tmpId);
		SceNpCommonPs4_1543D7EE(tmpId);
		if (match != 0) {
			void *pkt = *pktPtr;
			if (pkt != 0) {
				SceNpCommonPs4_64BAC888(pkt);
			}
			int pushRet;
			if (uctx->m_pktList.count < 0x10u) {
				PushRefList *pktList = reinterpret_cast<PushRefList *>(&uctx->m_pktList);
				pushRet = (pktList->PushBack(pkt) != 0) ? 0 : NP_PUSH_ERROR_OUT_OF_MEMORY;
			} else {
				pushRet = (int)0x8055A219u;
			}
			if (pkt != 0) {
				SceNpCommonPs4_93C97239(pkt);
			}
			if (pushRet < 0) {
				return pushRet;
			}
		}
		cur = cur->next;
	}

	SceUInt32 total = 0;
	cur = (m_userList.sentinel != 0) ? m_userList.sentinel->next : 0;
	while (cur != m_userList.sentinel) {
		IpcUserContext *uctx = static_cast<IpcUserContext *>(cur->value);
		total += uctx->m_pktList.count;
		cur = cur->next;
	}
	if (total == 0) {
		return 0;
	}
	ret = npServiceNotifyEvent(m_server, 0, 0, 1);
	return (ret >= 0) ? 0 : ret;
}

int IpcProcessContext::ReceiveNotificationPacket(void *const *pktPtr) {
	if (!PacketHasDataType(*pktPtr)) {
		return 0;
	}
	void *pkt = *pktPtr;
	if (pkt != 0) {
		SceNpCommonPs4_64BAC888(pkt);
	}
	int ret = ReceiveNotificationUserPacket(&pkt);
	if (pkt != 0) {
		SceNpCommonPs4_93C97239(pkt);
	}
	if (ret < 0) {
		return ret;
	}
	pkt = *pktPtr;
	if (pkt != 0) {
		SceNpCommonPs4_64BAC888(pkt);
	}
	ret = ReceiveNotificationDataTypePacket(&pkt);
	if (pkt != 0) {
		SceNpCommonPs4_93C97239(pkt);
	}
	return (ret < 0) ? ret : 0;
}

__attribute__((noinline)) void IpcProcessContext::FindIpcUserContext(void **out, const void *onlineId) {
	ListNode *cur = (m_userList.sentinel != 0) ? m_userList.sentinel->next : 0;
	while (cur != m_userList.sentinel) {
		IpcUserContext *uctx = static_cast<IpcUserContext *>(cur->value);
		if (SceNpCommonPs4_21B2C0B7(uctx->m_onlineId, onlineId) != 0) {
			*out = uctx;
			SceNpCommonPs4_64BAC888(uctx);
			return;
		}
		cur = cur->next;
	}
	*out = 0;
}

int IpcProcessContext::CreateIpcUserContext(const void *onlineId) {
	void *found = 0;
	FindIpcUserContext(&found, onlineId);
	bool exists = false;
	if (found != 0) {
		exists = true;
		SceNpCommonPs4_93C97239(found);
	}
	if (exists) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"CreateIpcUserContext",
			"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\service\\np_push_ipc_context.cpp",
			152,
			"ASSERT",
			"!FindIpcUserContext(onlineId)"));
	}

	void *raw = SceNpCommonPs4_0C922423(sizeof(IpcUserContext), GetAllocator());
	IpcUserContext *uctx = 0;
	if (raw != 0) {
		uctx = new (raw) IpcUserContext(this, onlineId);
	}
	void *holder = uctx;
	if (uctx != 0) {
		SceNpCommonPs4_64BAC888(uctx);
	}
	if (holder == 0) {
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	}
	PushRefList *userList = reinterpret_cast<PushRefList *>(&m_userList);
	PushListNode *node = userList->PushBack(holder);
	if (holder != 0) {
		SceNpCommonPs4_93C97239(holder);
	}
	return (node != 0) ? 0 : NP_PUSH_ERROR_OUT_OF_MEMORY;
}

int IpcProcessContext::DestroyIpcUserContext(const void *onlineId) {
	ListNode *cur = (m_userList.sentinel != 0) ? m_userList.sentinel->next : 0;
	while (cur != m_userList.sentinel) {
		IpcUserContext *uctx = static_cast<IpcUserContext *>(cur->value);
		if (SceNpCommonPs4_21B2C0B7(uctx->m_onlineId, onlineId) != 0) {
			PushRefList *userList = reinterpret_cast<PushRefList *>(&m_userList);
			PushListNode *node = reinterpret_cast<PushListNode *>(cur);
			userList->EraseTyped<4, true>(&node);
			return 0;
		}
		cur = cur->next;
	}
	return (int)0x8055A217u;
}

void IpcProcessContext::PeekNotificationUserPacket(void **out) {
	*out = 0;
	ListNode *cur = (m_userList.sentinel != 0) ? m_userList.sentinel->next : 0;
	while (cur != m_userList.sentinel) {
		void *pkt = 0;
		IpcUserContext *uctx = static_cast<IpcUserContext *>(cur->value);
		uctx->m_pktList.PeekFront(&pkt);
		if (pkt != *out) {
			if (*out != 0) {
				SceNpCommonPs4_93C97239(*out);
			}
			*out = pkt;
			if (pkt != 0) {
				SceNpCommonPs4_64BAC888(pkt);
			}
		}
		if (pkt != 0) {
			SceNpCommonPs4_93C97239(pkt);
		}
		if (*out != 0) {
			npServiceNotifyEvent(m_server, 0, 0, 2);
			return;
		}
		cur = cur->next;
	}
}

void IpcProcessContext::PopNotificationUserPacket(void **out) {
	void *result = 0;
	ListNode *cur = (m_userList.sentinel != 0) ? m_userList.sentinel->next : 0;
	while (cur != m_userList.sentinel) {
		void *pkt = 0;
		IpcUserContext *uctx = static_cast<IpcUserContext *>(cur->value);
		uctx->m_pktList.PopFront(&pkt);
		if (pkt != result) {
			result = pkt;
			if (result != 0) {
				SceNpCommonPs4_64BAC888(result);
			}
		}
		if (pkt != 0) {
			SceNpCommonPs4_93C97239(pkt);
		}
		if (result != 0) {
			SceUInt32 total = 0;
			ListNode *it = (m_userList.sentinel != 0) ? m_userList.sentinel->next : 0;
			while (it != m_userList.sentinel) {
				IpcUserContext *u = static_cast<IpcUserContext *>(it->value);
				total += u->m_pktList.count;
				it = it->next;
			}
			if (total != 0) {
				npServiceNotifyEvent(m_server, 0, 0, 1);
			}
			break;
		}
		cur = cur->next;
	}
	if (result != 0) {
		*out = result;
		SceNpCommonPs4_64BAC888(result);
		SceNpCommonPs4_93C97239(result);
	} else {
		*out = 0;
	}
}

__attribute__((noinline)) static void PushBackRegEntry(IpcRegNode **outNode, IpcRefPtrList *list, const IpcRegEntry *entry) {
	if (list->sentinel == 0) {
		IpcRegEntry zeroEntry;
		sceClibMemset(&zeroEntry, 0, sizeof(zeroEntry));
		IpcRegNode *sentinel = 0;
		if (list->allocator != 0) {
			void *raw = SceNpCommonPs4_AA980113(list->allocator, sizeof(IpcRegNode));
			if (raw != 0) {
				IpcRegNode *n = new (raw) IpcRegNode;
				if (n != 0) {
					n->entry = zeroEntry;
					sentinel = n;
				}
			}
		}
		list->sentinel = reinterpret_cast<ListNode *>(sentinel);
		if (sentinel == 0) {
			*outNode = 0;
			return;
		}
		sentinel->prev = sentinel;
		sentinel->next = sentinel;
	}
	IpcRegEntry copyEntry = *entry;
	IpcRegNode *node = 0;
	if (list->allocator != 0) {
		void *raw = SceNpCommonPs4_AA980113(list->allocator, sizeof(IpcRegNode));
		if (raw != 0) {
			IpcRegNode *n = new (raw) IpcRegNode;
			if (n != 0) {
				n->entry = copyEntry;
				node = n;
			}
		}
	}
	if (node == 0) {
		*outNode = 0;
		return;
	}
	IpcRegNode *sentinel = reinterpret_cast<IpcRegNode *>(list->sentinel);
	node->prev = sentinel->prev;
	node->next = sentinel;
	sentinel->prev->next = node;
	sentinel->prev = node;
	list->count++;
	*outNode = node;
}

__attribute__((noinline)) static bool MatchServiceName(const char *lhs, const void *info) {
	return sceClibStrncmp(lhs, static_cast<const char *>(info) + 4, 0x40) == 0;
}

__attribute__((noinline)) int IpcProcessContext::RegisterService(const void *info, int matchMode) {
	const char *src = static_cast<const char *>(info) + 4;
	IpcRegEntry entry;
	for (int i = 0; i < 65; i++) {
		entry.data[i] = src[i];
	}
	entry.matchMode = matchMode;
	IpcRegNode *node = 0;
	PushBackRegEntry(&node, &m_regList, &entry);
	return (node != 0) ? 0 : NP_PUSH_ERROR_OUT_OF_MEMORY;
}

int IpcProcessContext::UnregisterService(const void *info) {
	IpcRegNode *cur = (m_regList.sentinel != 0)
		? reinterpret_cast<IpcRegNode *>(m_regList.sentinel)->next
		: 0;
	while (cur != reinterpret_cast<IpcRegNode *>(m_regList.sentinel)) {
		if (MatchServiceName(cur->entry.data, info)) {
			PushRefList *regList = reinterpret_cast<PushRefList *>(&m_regList);
			PushListNode *node = reinterpret_cast<PushListNode *>(cur);
			regList->EraseTyped<5, false>(&node);
			return 0;
		}
		cur = cur->next;
	}
	return (int)0x8055A203u;
}

void IpcProcessContext::PeekNotificationDataTypePacket(void **out) {
	*out = 0;
	if (m_dataPktList.count == 0) {
		return;
	}
	ListNode *first = (m_dataPktList.sentinel != 0) ? m_dataPktList.sentinel->next : 0;
	void *pkt = first->value;
	if (pkt != 0) {
		*out = pkt;
		SceNpCommonPs4_64BAC888(pkt);
	}
	npServiceNotifyEvent(m_server, 0, 0, 2);
}

void IpcProcessContext::PopNotificationDataTypePacket(void **out) {
	void *result = 0;
	if (m_dataPktList.count != 0) {
		ListNode *first = (m_dataPktList.sentinel != 0) ? m_dataPktList.sentinel->next : 0;
		void *pkt = first->value;
		if (pkt != 0) {
			result = pkt;
			SceNpCommonPs4_64BAC888(result);
		}
		if (m_dataPktList.count != 0) {
			ListNode *node = m_dataPktList.sentinel->next;
			ListNode *prev = node->prev;
			ListNode *next = node->next;
			next->prev = prev;
			prev->next = next;
			if (m_dataPktList.allocator != 0) {
				if (node->value != 0) {
					SceNpCommonPs4_93C97239(node->value);
				}
				SceNpCommonPs4_6B428829(m_dataPktList.allocator, node);
			}
			m_dataPktList.count--;
		}
		if (result != 0) {
			if (m_dataPktList.count != 0) {
				npServiceNotifyEvent(m_server, 0, 0, 2);
			}
			*out = result;
			SceNpCommonPs4_64BAC888(result);
			SceNpCommonPs4_93C97239(result);
			return;
		}
	}
	*out = 0;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
