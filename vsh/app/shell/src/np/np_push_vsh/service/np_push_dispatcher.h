/*
 * np_push_dispatcher.h
 * Internal declaration of sce::Np::Push::Dispatcher.
 */
#ifndef NP_PUSH_DISPATCHER_H
#define NP_PUSH_DISPATCHER_H

#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

struct DataSlice {
	void *pkt;
	SceSize offset;
	SceSize length;
};

struct ListHead {
	void *head;
	SceUInt32 size;
	void *alloc;
};

class DispatcherHandler {
public:
	virtual void OnStateChanged(SceUInt32 sessionId, int state) = 0;
	virtual void OnNotification(SceUInt32 sessionId, void **pktRef) = 0;
	virtual void OnEvent(SceUInt32 sessionId, void **pktRef) = 0;
	virtual void OnError(SceUInt32 sessionId, void **pktRef) = 0;
	virtual void OnQueryResponse(SceUInt32 sessionId, void (*cb)(int, void *, void *, void *, void *,
		int, int, int, int, void *, int, int, int), int userdata, int resultCode, void **pktRef) = 0;
};

class Dispatcher : public ContextBase0, public DispatcherHandler {
public:
	Dispatcher();
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	virtual ~Dispatcher();

	__attribute__((noinline)) int Init(void);

	virtual void OnStateChanged(SceUInt32 sessionId, int state);
	virtual void OnNotification(SceUInt32 sessionId, void **pktRef);
	virtual void OnEvent(SceUInt32 sessionId, void **pktRef);
	virtual void OnError(SceUInt32 sessionId, void **pktRef);
	virtual void OnQueryResponse(SceUInt32 sessionId, void (*cb)(int, void *, void *, void *, void *,
		int, int, int, int, void *, int, int, int), int userdata, int resultCode, void **pktRef);

	__attribute__((noinline)) void FindIpcProcessContext(void **outRef, SceUInt32 sessionId);
	int NewIpcProcessContext(SceUInt32 sessionId);
	void DeleteIpcProcessContext(SceUInt32 sessionId);
	int SendNotification(SceUInt32 sessionId, void **pktRef);
	int SendEvent(SceUInt32 sessionId, void **pktRef);
	int ParseNotificationPacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
		int outDataType, DataSlice *outData, DataSlice *outAttrs, int maxAttrs);
	__attribute__((noinline)) int ParseCommPacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
		int outDataType, DataSlice *outData);
	int ParseQueryRequestPacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
		bool *outHasTitle, void *outExtra, void *outDataType, int *outEvent, int outStr,
		DataSlice *outData);
	int ParseQueryResponsePacket(void **pktRef, void *outService, void *outNpId, void *outTitleId,
		bool *outHasTitle, void *outExtra, int outEvent, int *outStatus, int *outResult,
		int outDataType, DataSlice *outData);

	int PopNotification(SceUInt32 sessionId, void *outService, void *outNpId, void *outTitleId, int outDataType);
	int GetNotification(SceUInt32 sessionId, bool requirePending, void *outService, void *outNpId,
		void *outTitleId, int outDataType, DataSlice *outData, DataSlice *outAttrs, int maxAttrs);
	int SendError(SceUInt32 sessionId, void *pkt, int err);
	int SendCancel(SceUInt32 sessionId, void *pkt);
	int PopComm(SceUInt32 sessionId, void *outService, void *outNpId, void *outTitleId, int outDataType);
	int GetComm(SceUInt32 sessionId, bool requirePending, void *outService, void *outNpId,
		void *outTitleId, int outDataType, DataSlice *outData, DataSlice *outAttrs, int maxAttrs);

	int RegisterService(const char *prefix, int flags, void *cb, void *arg, int *outId);
	int RegisterTitle(const char *prefix, int flags, void *cb, void *arg, int *outId);
	int Unregister(int id);

	void DispatchTitleCallbacks(int npId, int dataType, int titleId, const char *service, int dataPtr, int dataSize);
	void DispatchServiceCallbacks(int npId, int dataType, const char *service, int dataPtr, int dataSize);
	void ReceiveNotificationPacket(SceUInt32 sessionId, void **pktRef);
	__attribute__((noinline)) void NotifyNotification(SceUInt32 sessionId, void **pktRef);
	__attribute__((noinline)) void DispatchCommCallbacks(void *service, void *npId, void *titleId, char *dataType, void *dataPtr, int dataSize);
	__attribute__((noinline)) void DispatchQueryCallbacks(void *service, void *npId, void *dataType, void *titleId, void *extra, int eventType, char *str, void *dataPtr, int dataSize);
	void ReceiveCommPacket(SceUInt32 sessionId, void **pktRef);
	void ReceiveQueryRequestPacket(SceUInt32 sessionId, void **pktRef);
	void ReceiveQueryResponsePacket(SceUInt32 sessionId, void (*cb)(int, void *, void *, void *, void *,
		int, int, int, int, void *, int, int, int), int userdata, int resultCode, void **pktRef);

	SceUInt8 m_mutex[12];       /* +0x08 */
	ListHead m_serviceList;     /* +0x14 */
	ListHead m_titleList;       /* +0x20 */
	ListHead m_commCbList;      /* +0x2C */
	ListHead m_queryCbList;     /* +0x38 */
	ListHead m_ipcCtxList;      /* +0x44 */
};

struct IpcServerBase {
	virtual ~IpcServerBase() {}
	virtual int GetProcessId() = 0;
};

struct IpcListNode {
	IpcListNode *prev;
	IpcListNode *next;
	void *value;
};

struct IpcRefPtrList {
	IpcListNode *sentinel;
	SceUInt32 count;
	void *allocator;

	void Init() {
		sentinel = 0;
		count = 0;
		allocator = GetAllocator();
	}
	void ClearWithRelease();
	void ClearRaw();
	void PeekFront(void **out) const;
	void PopFront(void **out);
};

struct IpcProcessContext {
	void *refData;
	IpcServerBase *m_server;
	int m_processId;
	IpcRefPtrList m_userList;
	IpcRefPtrList m_regList;
	IpcRefPtrList m_dataPktList;

	IpcProcessContext(IpcServerBase *server);
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	virtual ~IpcProcessContext();

	void FindIpcUserContext(void **out, const void *onlineId);
	int CreateIpcUserContext(const void *onlineId);
	int DestroyIpcUserContext(const void *onlineId);
	int ReceiveNotificationDataTypePacket(void *const *pktPtr);
	int ReceiveNotificationUserPacket(void *const *pktPtr);
	int ReceiveNotificationPacket(void *const *pktPtr);
	void PeekNotificationUserPacket(void **out);
	void PopNotificationUserPacket(void **out);
	int RegisterService(const void *info, int matchMode);
	int UnregisterService(const void *info);
	void PeekNotificationDataTypePacket(void **out);
	void PopNotificationDataTypePacket(void **out);
};

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */

#endif /* NP_PUSH_DISPATCHER_H */
