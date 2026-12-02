/*
 * np_push_dispatcher.cpp: Central push packet dispatcher routing incoming WebSocket
 * packets to IPMI client processes and in-process SceShell notification/comm callbacks.
 * Sony path: vsh/app/common/src/np/np_push_vsh/service/np_push_dispatcher.cpp
 * 3.650.011-CEX: 0x813B24C0..0x813B4243
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

static Dispatcher *s_dispatcherInstance = NULL;

/* 0x813B259E: InitInstance */
int Dispatcher::InitInstance(void)
{
	NP_PUSH_ASSERT(s_dispatcherInstance == NULL, "InitInstance",
		       "service\\np_push_dispatcher.cpp", 68, "s_dispatcherInstance == NULL");

	void *rawMem = SceNpCommonPs4_0C922423(sizeof(Dispatcher), GetAllocator());
	if (rawMem == NULL)
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;

	Dispatcher *instance = new (rawMem) Dispatcher();
	int ret = instance->Init();
	if (ret < 0) {
		instance->~Dispatcher();
		SceNpCommonPs4_6B428829(GetAllocator(), instance);
		return ret;
	}

	s_dispatcherInstance = instance;
	return 0;
}

/* 0x813B264E: TermInstance */
void Dispatcher::TermInstance(void)
{
	if (s_dispatcherInstance == NULL)
		return;

	s_dispatcherInstance->Finalize();
	s_dispatcherInstance->~Dispatcher();
	SceNpCommonPs4_6B428829(GetAllocator(), s_dispatcherInstance);
	s_dispatcherInstance = NULL;
}

/* 0x813B2670: GetInstance */
Dispatcher *Dispatcher::GetInstance(void)
{
	return s_dispatcherInstance;
}

/* 0x813B2688 */
Dispatcher::Dispatcher()
	: m_nextCallbackHandle(1), m_initialized(false)
{
	SceNpCommonPs4_4266D870(&m_mutex);
}

/* 0x813B40EC */
Dispatcher::~Dispatcher()
{
	Finalize();
	SceNpCommonPs4_294F0B1A(&m_mutex);
}

/* 0x813B2750: Init */
int Dispatcher::Init(void)
{
	NP_PUSH_ASSERT(!m_initialized, "Init",
		       "service\\np_push_dispatcher.cpp", 118, "!m_initialized");

	int ret = SceNpCommonPs4_8AA7E995(&m_mutex, "SceNpPushDispatcher", 1);
	if (ret < 0)
		return ret;

	m_ipcProcesses.SetAllocator(GetAllocator());
	m_callbacks.SetAllocator(GetAllocator());

	Ctl *ctl = Ctl::GetInstance();
	if (ctl != NULL)
		ctl->RegisterHandler(this);

	m_initialized = true;
	return 0;
}

/* 0x813B2850: Finalize */
inline __attribute__((always_inline)) void Dispatcher::Finalize(void)
{
	if (!m_initialized)
		return;

	Ctl *ctl = Ctl::GetInstance();
	if (ctl != NULL)
		ctl->RegisterHandler(NULL);

	{
		ScopedLock lock(&m_mutex);
		for (ListNode<IpcProcessContext *> *iter = m_ipcProcesses.Begin();
		     iter != m_ipcProcesses.End(); iter = iter->next) {
			IpcProcessContext *procCtx = iter->value;
			if (procCtx != NULL) {
				procCtx->~IpcProcessContext();
				SceNpCommonPs4_6B428829(GetAllocator(), procCtx);
			}
		}
		m_ipcProcesses.Clear();
		m_callbacks.Clear();
	}

	SceNpCommonPs4_63EED478(&m_mutex);
	m_initialized = false;
}

/* 0x813B29E0: NewIpcProcessContext */
int Dispatcher::NewIpcProcessContext(IPMI::Session *session, IpcProcessContext **outContext)
{
	NP_PUSH_ASSERT(session != NULL, "NewIpcProcessContext",
		       "service\\np_push_dispatcher.cpp", 174, "session != NULL");

	ScopedLock lock(&m_mutex);
	if (FindIpcProcessContext(session) != NULL)
		return SCE_NP_PUSH_ERROR_ALREADY_EXISTS;

	void *rawMem = SceNpCommonPs4_0C922423(sizeof(IpcProcessContext), GetAllocator());
	if (rawMem == NULL)
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;

	IpcProcessContext *procCtx = new (rawMem) IpcProcessContext(session);
	if (!m_ipcProcesses.PushBack(procCtx)) {
		procCtx->~IpcProcessContext();
		SceNpCommonPs4_6B428829(GetAllocator(), procCtx);
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;
	}

	if (outContext != NULL)
		*outContext = procCtx;
	return 0;
}

/* 0x813B2B40: DeleteIpcProcessContext */
int Dispatcher::DeleteIpcProcessContext(IPMI::Session *session)
{
	if (session == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	for (ListNode<IpcProcessContext *> *iter = m_ipcProcesses.Begin();
	     iter != m_ipcProcesses.End(); iter = iter->next) {
		if (iter->value->GetSession() == session) {
			IpcProcessContext *procCtx = iter->value;
			m_ipcProcesses.Erase(iter);
			procCtx->~IpcProcessContext();
			SceNpCommonPs4_6B428829(GetAllocator(), procCtx);
			return 0;
		}
	}
	return SCE_NP_PUSH_ERROR_NOT_FOUND;
}

IpcProcessContext *Dispatcher::FindIpcProcessContext(IPMI::Session *session)
{
	for (ListNode<IpcProcessContext *> *iter = m_ipcProcesses.Begin();
	     iter != m_ipcProcesses.End(); iter = iter->next) {
		if (iter->value->GetSession() == session)
			return iter->value;
	}
	return NULL;
}

static void ExtractPacketMetadata(const RefPtr<Packet> &packet, void *outToOnlineId,
				  void *outFromOnlineId, void *outCommId, char *outDataType)
{
	if (outToOnlineId != NULL) {
		sceClibMemset(outToOnlineId, 0, NP_PUSH_IPC_ONLINE_ID_WIRE_SIZE);
		NpPushOnlineIdData toId;
		sceClibMemset(&toId, 0, sizeof(toId));
		if (packet->GetToOnlineId(&toId) >= 0)
			sceClibMemcpy_safe(outToOnlineId, &toId, sizeof(toId));
	}
	if (outFromOnlineId != NULL) {
		sceClibMemset(outFromOnlineId, 0, NP_PUSH_IPC_ONLINE_ID_WIRE_SIZE);
		NpPushOnlineIdData fromId;
		sceClibMemset(&fromId, 0, sizeof(fromId));
		if (packet->GetFromOnlineId(&fromId) >= 0)
			sceClibMemcpy_safe(outFromOnlineId, &fromId, sizeof(fromId));
	}
	if (outCommId != NULL) {
		sceClibMemset(outCommId, 0, NP_PUSH_IPC_COMM_ID_WIRE_SIZE);
		NpPushCommunicationIdData commId;
		sceClibMemset(&commId, 0, sizeof(commId));
		if (packet->GetToCommId(&commId) >= 0)
			sceClibMemcpy_safe(outCommId, &commId, sizeof(commId));
	}
	if (outDataType != NULL) {
		sceClibMemset(outDataType, 0, NP_PUSH_IPC_DATA_TYPE_WIRE_SIZE);
		packet->GetDataType(outDataType, NP_PUSH_IPC_DATA_TYPE_WIRE_SIZE);
	}
}

static inline __attribute__((always_inline)) void ExtractPacketJsonEntries(const RefPtr<Packet> &packet, IpcJsonEntry *outBody,
				     IpcJsonEntry *outExtEntries, SceInt32 maxExtCount)
{
	if (outBody != NULL) {
		NpPushJsonValue *bodyVal = packet->GetBodyData();
		if (bodyVal != NULL) {
			outBody->ownerPacket = packet;
			outBody->keyName = NULL;
			outBody->jsonValue = bodyVal;
		}
	}

	if (outExtEntries != NULL && maxExtCount > 0) {
		NpPushJsonValue *extObj = packet->GetExtendedData();
		if (extObj != NULL) {
			int memberCount = SceNpCommonPs4_9C3F1645(extObj);
			SceInt32 outIdx = 0;
			for (int memberIdx = 0; memberIdx < memberCount && outIdx < maxExtCount;
			     ++memberIdx) {
				char *memberKey = NULL;
				NpPushJsonValue *memberVal =
					SceNpCommonPs4_24D09586(extObj, memberIdx, &memberKey);
				if (memberVal != NULL && memberKey != NULL) {
					outExtEntries[outIdx].ownerPacket = packet;
					outExtEntries[outIdx].keyName = memberKey;
					outExtEntries[outIdx].jsonValue = memberVal;
					++outIdx;
				}
			}
		}
	}
}

/* 0x813B2832: RegisterNotificationOnlineId */
int Dispatcher::RegisterNotificationOnlineId(IPMI::Session *session,
					     const NpPushOnlineId *onlineId)
{
	if (session == NULL || onlineId == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	SceUInt32 assignedId = 0;
	return procCtx->CreateIpcUserContext(onlineId, &assignedId);
}

/* 0x813B28D0: UnregisterNotificationOnlineId */
int Dispatcher::UnregisterNotificationOnlineId(IPMI::Session *session,
					       const NpPushOnlineId *onlineId)
{
	if (session == NULL || onlineId == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	return procCtx->DeleteIpcUserContextByOnlineId(onlineId);
}

/* 0x813B2AE8: PeekNotificationOnlineId */
int Dispatcher::PeekNotificationOnlineId(IPMI::Session *session, SceUInt32 *outHasMore,
					 void *outToOnlineId, void *outFromOnlineId,
					 void *outCommId, char *outDataType)
{
	if (session == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	RefPtr<Packet> packet;
	int ret = procCtx->PeekUserPacket(&packet);
	if (ret < 0)
		return ret;

	if (outHasMore != NULL)
		*outHasMore = 1;
	ExtractPacketMetadata(packet, outToOnlineId, outFromOnlineId, outCommId, outDataType);
	return 0;
}

/* 0x813B2C10: GetNotificationOnlineId */
int Dispatcher::GetNotificationOnlineId(IPMI::Session *session, SceUInt32 flags,
					const char *extKeys, SceInt32 extKeyCount,
					void *outToOnlineId, void *outFromOnlineId,
					void *outCommId, char *outDataType,
					IpcJsonEntry *outBody, IpcJsonEntry *outExtEntries,
					SceInt32 maxExtCount)
{
	(void)flags;
	(void)extKeys;
	(void)extKeyCount;

	if (session == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	RefPtr<Packet> packet;
	int ret = procCtx->DequeueUserPacket(&packet);
	if (ret < 0)
		return ret;

	ExtractPacketMetadata(packet, outToOnlineId, outFromOnlineId, outCommId, outDataType);
	ExtractPacketJsonEntries(packet, outBody, outExtEntries, maxExtCount);
	return 0;
}

/* 0x813B2D40: RegisterNotificationDataType */
int Dispatcher::RegisterNotificationDataType(IPMI::Session *session, const DataType *dataType,
					     SceInt32 matchType)
{
	if (session == NULL || dataType == NULL || dataType->CStr() == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	FilterMatchType mode = (matchType == FILTER_MATCH_PREFIX)
				       ? FILTER_MATCH_PREFIX
				       : FILTER_MATCH_EXACT;
	return procCtx->AddDataTypeFilter(mode, dataType->CStr());
}

/* 0x813B2DE2: UnregisterNotificationDataType */
int Dispatcher::UnregisterNotificationDataType(IPMI::Session *session, const DataType *dataType)
{
	if (session == NULL || dataType == NULL || dataType->CStr() == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	return procCtx->RemoveDataTypeFilterByName(dataType->CStr());
}

/* 0x813B2E80: PeekNotificationDataType */
int Dispatcher::PeekNotificationDataType(IPMI::Session *session, SceUInt32 *outHasMore,
					 void *outToOnlineId, void *outFromOnlineId,
					 void *outCommId, char *outDataType)
{
	if (session == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	RefPtr<Packet> packet;
	int ret = procCtx->PeekDataTypePacket(&packet);
	if (ret < 0)
		return ret;

	if (outHasMore != NULL)
		*outHasMore = 1;
	ExtractPacketMetadata(packet, outToOnlineId, outFromOnlineId, outCommId, outDataType);
	return 0;
}

/* 0x813B2FA8: GetNotificationDataType */
int Dispatcher::GetNotificationDataType(IPMI::Session *session, SceUInt32 flags,
					void *outToOnlineId, void *outFromOnlineId,
					void *outCommId, char *outDataType,
					IpcJsonEntry *outBody, IpcJsonEntry *outExtEntries,
					SceInt32 maxExtCount)
{
	(void)flags;

	if (session == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	IpcProcessContext *procCtx = FindIpcProcessContext(session);
	if (procCtx == NULL)
		return SCE_NP_PUSH_ERROR_NOT_FOUND;

	RefPtr<Packet> packet;
	int ret = procCtx->DequeueDataTypePacket(&packet);
	if (ret < 0)
		return ret;

	ExtractPacketMetadata(packet, outToOnlineId, outFromOnlineId, outCommId, outDataType);
	ExtractPacketJsonEntries(packet, outBody, outExtEntries, maxExtCount);
	return 0;
}

/* 0x813B30DE: RegisterNotificationCallback */
int Dispatcher::RegisterNotificationCallback(const char *dataType, FilterMatchType matchType,
					     PushNotificationCallback callback, void *userContext,
					     int *outHandle)
{
	if (dataType == NULL || callback == NULL || outHandle == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	InternalCallbackEntry entry;
	sceClibMemset(&entry, 0, sizeof(entry));
	entry.handleId = m_nextCallbackHandle++;
	entry.isCommCallback = false;
	entry.matchType = matchType;
	sceClibStrncpy(entry.dataType, dataType, sizeof(entry.dataType) - 1);
	entry.notificationCb = callback;
	entry.userContext = userContext;

	if (!m_callbacks.PushBack(entry))
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;

	*outHandle = entry.handleId;
	return 0;
}

/* 0x813B31D2: RegisterCommCallback */
int Dispatcher::RegisterCommCallback(const char *dataType, FilterMatchType matchType,
				     PushCommCallback callback, void *userContext,
				     int *outHandle)
{
	if (dataType == NULL || callback == NULL || outHandle == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	ScopedLock lock(&m_mutex);
	InternalCallbackEntry entry;
	sceClibMemset(&entry, 0, sizeof(entry));
	entry.handleId = m_nextCallbackHandle++;
	entry.isCommCallback = true;
	entry.matchType = matchType;
	sceClibStrncpy(entry.dataType, dataType, sizeof(entry.dataType) - 1);
	entry.commCb = callback;
	entry.userContext = userContext;

	if (!m_callbacks.PushBack(entry))
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;

	*outHandle = entry.handleId;
	return 0;
}

/* 0x813B32C6: UnregisterCallback */
int Dispatcher::UnregisterCallback(int handleId)
{
	ScopedLock lock(&m_mutex);
	for (ListNode<InternalCallbackEntry> *iter = m_callbacks.Begin();
	     iter != m_callbacks.End(); iter = iter->next) {
		if (iter->value.handleId == handleId) {
			m_callbacks.Erase(iter);
			return 0;
		}
	}
	return SCE_NP_PUSH_ERROR_NOT_FOUND;
}

/* Serialize an embedded JSON DOM subtree (body or extendedData) into a freshly allocated buffer */
int Dispatcher::SerializeJsonValue(NpPushJsonValue *value, char **outBuffer, SceSize *outSize)
{
	*outBuffer = NULL;
	*outSize = 0;
	if (value == NULL)
		return 0;

	NpPushJsonSerializer serializer;
	SceNpCommonPs4_4A1E54C6(&serializer, GetAllocator());
	serializer.root = value;

	SceSize needed = 0;
	int ret = SceNpCommonPs4_4A94BDE6(&serializer, NULL, 0, &needed);
	if (ret >= 0 && needed > 0) {
		char *buf = static_cast<char *>(
			SceNpCommonPs4_AA980113(GetAllocator(), needed + 1));
		if (buf == NULL) {
			ret = SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;
		} else {
			SceSize written = 0;
			ret = SceNpCommonPs4_4A94BDE6(&serializer, buf, needed + 1, &written);
			if (ret >= 0) {
				buf[written] = '\0';
				*outBuffer = buf;
				*outSize = written;
			} else {
				SceNpCommonPs4_6B428829(GetAllocator(), buf);
			}
		}
	}

	serializer.root = NULL;
	SceNpCommonPs4_74F1FA26(&serializer);
	return ret;
}

/* 0x813B377C: OnCtlReceivedPacket */
void Dispatcher::OnCtlReceivedPacket(const RefPtr<Packet> &packet)
{
	if (packet.IsNull())
		return;

	int method = PACKET_METHOD_NONE;
	if (packet->GetMethod(&method) < 0)
		return;

	if (method == PACKET_METHOD_NOTIFICATION) {
		ReceiveNotificationPacket(packet);
	} else if (method == PACKET_METHOD_SERVICE_COMM) {
		if (packet->HasQuery())
			ReceiveServiceQueryRequestPacket(packet);
		else
			ReceiveServiceCommunicationPacket(packet);
	}
}

void Dispatcher::OnCtlDisconnected(int reason)
{
	(void)reason;
}

/* 0x813B3A02: ReceiveNotificationPacket */
int Dispatcher::ReceiveNotificationPacket(const RefPtr<Packet> &packet)
{
	ScopedLock lock(&m_mutex);

	/* Deliver to IPMI client processes */
	for (ListNode<IpcProcessContext *> *iter = m_ipcProcesses.Begin();
	     iter != m_ipcProcesses.End(); iter = iter->next) {
		if (packet->HasDataType())
			iter->value->ReceiveNotificationDataTypePacket(packet);
		iter->value->ReceiveUserNotificationPacket(packet);
	}

	/* Deliver to registered in-process shell notification callbacks */
	if (!packet->HasDataType())
		return 0;

	char dataType[64];
	sceClibMemset(dataType, 0, sizeof(dataType));
	if (packet->GetDataType(dataType, sizeof(dataType)) < 0)
		return 0;

	NpPushOnlineIdData fromId;
	NpPushOnlineIdData toId;
	sceClibMemset(&fromId, 0, sizeof(fromId));
	sceClibMemset(&toId, 0, sizeof(toId));
	packet->GetFromOnlineId(&fromId);
	packet->GetToOnlineId(&toId);

	char *bodyJson = NULL;
	SceSize bodySize = 0;
	SerializeJsonValue(packet->GetBodyData(), &bodyJson, &bodySize);

	for (ListNode<InternalCallbackEntry> *iter = m_callbacks.Begin();
	     iter != m_callbacks.End(); iter = iter->next) {
		const InternalCallbackEntry &cb = iter->value;
		if (cb.isCommCallback || cb.notificationCb == NULL)
			continue;

		bool matched = false;
		if (cb.matchType == FILTER_MATCH_EXACT)
			matched = packet->MatchDataTypeExact(cb.dataType);
		else if (cb.matchType == FILTER_MATCH_PREFIX)
			matched = packet->MatchDataTypePrefix(cb.dataType);

		if (matched) {
			cb.notificationCb(dataType, fromId.text, toId.text,
					  bodyJson, bodySize, cb.userContext);
		}
	}

	if (bodyJson != NULL)
		SceNpCommonPs4_6B428829(GetAllocator(), bodyJson);
	return 0;
}

/* 0x813B3CC4: ReceiveServiceCommunicationPacket */
int Dispatcher::ReceiveServiceCommunicationPacket(const RefPtr<Packet> &packet)
{
	NP_PUSH_ASSERT(!packet.IsNull(), "ReceiveServiceCommunicationPacket",
		       "service\\np_push_dispatcher.cpp", 464, "packet != NULL");

	ScopedLock lock(&m_mutex);
	if (!packet->HasDataType())
		return 0;

	char dataType[64];
	sceClibMemset(dataType, 0, sizeof(dataType));
	if (packet->GetDataType(dataType, sizeof(dataType)) < 0)
		return 0;

	NpPushOnlineIdData fromId;
	NpPushOnlineIdData toId;
	sceClibMemset(&fromId, 0, sizeof(fromId));
	sceClibMemset(&toId, 0, sizeof(toId));
	packet->GetFromOnlineId(&fromId);
	packet->GetToOnlineId(&toId);

	char *bodyJson = NULL;
	SceSize bodySize = 0;
	char *extJson = NULL;
	SceSize extSize = 0;
	SerializeJsonValue(packet->GetBodyData(), &bodyJson, &bodySize);
	SerializeJsonValue(packet->GetExtendedData(), &extJson, &extSize);

	for (ListNode<InternalCallbackEntry> *iter = m_callbacks.Begin();
	     iter != m_callbacks.End(); iter = iter->next) {
		const InternalCallbackEntry &cb = iter->value;
		if (!cb.isCommCallback || cb.commCb == NULL)
			continue;

		bool matched = false;
		if (cb.matchType == FILTER_MATCH_EXACT)
			matched = packet->MatchDataTypeExact(cb.dataType);
		else if (cb.matchType == FILTER_MATCH_PREFIX)
			matched = packet->MatchDataTypePrefix(cb.dataType);

		if (matched) {
			cb.commCb(dataType, NULL, fromId.text, toId.text,
				  bodyJson, bodySize, extJson, extSize, cb.userContext);
		}
	}

	if (bodyJson != NULL)
		SceNpCommonPs4_6B428829(GetAllocator(), bodyJson);
	if (extJson != NULL)
		SceNpCommonPs4_6B428829(GetAllocator(), extJson);
	return 0;
}

/* 0x813B408E: ReceiveServiceQueryRequestPacket */
int Dispatcher::ReceiveServiceQueryRequestPacket(const RefPtr<Packet> &packet)
{
	NP_PUSH_ASSERT(!packet.IsNull(), "ReceiveServiceQueryRequestPacket",
		       "service\\np_push_dispatcher.cpp", 542, "packet != NULL");

	ScopedLock lock(&m_mutex);
	char dataType[64];
	char queryType[64];
	sceClibMemset(dataType, 0, sizeof(dataType));
	sceClibMemset(queryType, 0, sizeof(queryType));
	packet->GetDataType(dataType, sizeof(dataType));
	packet->GetQueryType(queryType, sizeof(queryType));

	NpPushOnlineIdData fromId;
	NpPushOnlineIdData toId;
	sceClibMemset(&fromId, 0, sizeof(fromId));
	sceClibMemset(&toId, 0, sizeof(toId));
	packet->GetFromOnlineId(&fromId);
	packet->GetToOnlineId(&toId);

	char *bodyJson = NULL;
	SceSize bodySize = 0;
	char *extJson = NULL;
	SceSize extSize = 0;
	SerializeJsonValue(packet->GetBodyData(), &bodyJson, &bodySize);
	SerializeJsonValue(packet->GetExtendedData(), &extJson, &extSize);

	for (ListNode<InternalCallbackEntry> *iter = m_callbacks.Begin();
	     iter != m_callbacks.End(); iter = iter->next) {
		const InternalCallbackEntry &cb = iter->value;
		if (!cb.isCommCallback || cb.commCb == NULL)
			continue;

		bool matched = false;
		if (cb.matchType == FILTER_MATCH_EXACT)
			matched = packet->MatchDataTypeExact(cb.dataType);
		else if (cb.matchType == FILTER_MATCH_PREFIX)
			matched = packet->MatchDataTypePrefix(cb.dataType);

		if (matched) {
			cb.commCb(dataType, queryType, fromId.text, toId.text,
				  bodyJson, bodySize, extJson, extSize, cb.userContext);
		}
	}

	if (bodyJson != NULL)
		SceNpCommonPs4_6B428829(GetAllocator(), bodyJson);
	if (extJson != NULL)
		SceNpCommonPs4_6B428829(GetAllocator(), extJson);
	return 0;
}

/* 0x813B3378 */
void Dispatcher::DispatchCommCallbacks(const void *toOnlineId, const void *fromOnlineId,
				       const void *commId, const char *dataType,
				       const void *bodyPtr, SceSize bodySize)
{
	(void)commId;
	ScopedLock lock(&m_mutex);
	SceSize effectiveLen = (bodySize != 0) ? (bodySize - 1) : 0;
	const char *effectiveBody = (bodySize != 0) ? static_cast<const char *>(bodyPtr) : NULL;
	const char *toStr = static_cast<const char *>(toOnlineId);
	const char *fromStr = static_cast<const char *>(fromOnlineId);

	for (ListNode<InternalCallbackEntry> *iter = m_callbacks.Begin();
	     iter != m_callbacks.End(); iter = iter->next) {
		const InternalCallbackEntry &cb = iter->value;
		SceSize patLen = sceClibStrnlen(cb.dataType, 0xFFFFFFFFU);
		bool matched = ((cb.matchType & 1) != 0 &&
				sceClibStrncmp(cb.dataType, dataType, patLen) == 0) ||
			       ((cb.matchType & 2) != 0 &&
				sceClibStrncmp(cb.dataType, dataType, patLen + 1) == 0);
		if (matched && cb.isCommCallback && cb.commCb != NULL) {
			cb.commCb(dataType, NULL, fromStr, toStr, effectiveBody, effectiveLen,
				  NULL, 0, cb.userContext);
		}
	}
}

/* 0x813B3448 */
void Dispatcher::DispatchNotificationCallbacks(const void *toOnlineId, const void *fromOnlineId,
					       const char *dataType, const void *bodyPtr,
					       SceSize bodySize)
{
	ScopedLock lock(&m_mutex);
	SceSize effectiveLen = (bodySize != 0) ? (bodySize - 1) : 0;
	const char *effectiveBody = (bodySize != 0) ? static_cast<const char *>(bodyPtr) : NULL;
	const char *toStr = static_cast<const char *>(toOnlineId);
	const char *fromStr = static_cast<const char *>(fromOnlineId);

	for (ListNode<InternalCallbackEntry> *iter = m_callbacks.Begin();
	     iter != m_callbacks.End(); iter = iter->next) {
		const InternalCallbackEntry &cb = iter->value;
		SceSize patLen = sceClibStrnlen(cb.dataType, 0xFFFFFFFFU);
		bool matched = ((cb.matchType & 1) != 0 &&
				sceClibStrncmp(cb.dataType, dataType, patLen) == 0) ||
			       ((cb.matchType & 2) != 0 &&
				sceClibStrncmp(cb.dataType, dataType, patLen + 1) == 0);
		if (matched && !cb.isCommCallback && cb.notificationCb != NULL) {
			cb.notificationCb(dataType, fromStr, toStr, effectiveBody, effectiveLen,
					  cb.userContext);
		}
	}
}

/* 0x813B3706 */
void Dispatcher::DispatchToIpcProcesses(int sessionId, const RefPtr<Packet> &packet)
{
	(void)sessionId;
	ScopedLock lock(&m_mutex);
	for (ListNode<IpcProcessContext *> *iter = m_ipcProcesses.Begin();
	     iter != m_ipcProcesses.End(); iter = iter->next) {
		iter->value->ReceivePacket(packet);
	}
}

/* 0x813B37DC */
void Dispatcher::DispatchServiceCommCallbacks(int sessionId, const void *toOnlineId,
					      const void *fromOnlineId, const void *commId,
					      const char *dataType, const void *bodyPtr,
					      SceSize bodySize)
{
	(void)sessionId;
	DispatchCommCallbacks(toOnlineId, fromOnlineId, commId, dataType, bodyPtr, bodySize);
}

/* 0x813B3852 */
int Dispatcher::ExtractNotificationPacket(const RefPtr<Packet> &packet,
					  NpPushOnlineIdData *outToOnlineId,
					  NpPushOnlineIdData *outFromOnlineId,
					  NpPushCommunicationIdData *outCommId,
					  char *outDataType, IpcJsonEntry *outBody)
{
	int ret = packet->GetToOnlineId(outToOnlineId);
	if (ret < 0)
		return ret;

	if (packet->HasFrom()) {
		ret = packet->GetFromOnlineId(outFromOnlineId);
		if (ret < 0)
			return ret;
	} else {
		sceClibMemset(outFromOnlineId, 0, sizeof(*outFromOnlineId));
	}

	if (packet->HasToCommId()) {
		ret = packet->GetToCommId(outCommId);
		if (ret < 0)
			return ret;
	} else {
		sceClibMemset(outCommId, 0, sizeof(*outCommId));
	}

	ret = packet->GetDataType(outDataType, NP_PUSH_IPC_DATA_TYPE_WIRE_SIZE);
	if (ret < 0)
		return ret;

	NpPushJsonValue *bodyVal = packet->GetBodyData();
	if (bodyVal != NULL) {
		outBody->ownerPacket = packet;
		outBody->keyName = NULL;
		outBody->jsonValue = bodyVal;
	} else {
		outBody->Reset();
	}
	return 0;
}

/* 0x813B3A02 */
void Dispatcher::OnCtlServiceCommPacket(int sessionId, const RefPtr<Packet> &packet)
{
	(void)sessionId;
	ReceiveServiceCommunicationPacket(packet);
}

/* 0x813B3A44 */
void Dispatcher::DispatchServiceQueryCallbacks(int sessionId, const void *toOnlineId,
					       const void *fromOnlineId,
					       const FromAccountInfo *fromAccount,
					       const void *commId, int queryType,
					       const char *tranId, const char *dataType,
					       const void *bodyPtr, SceSize bodySize)
{
	(void)sessionId;
	(void)fromAccount;
	(void)commId;
	(void)queryType;
	(void)tranId;
	DispatchCommCallbacks(toOnlineId, fromOnlineId, NULL, dataType, bodyPtr, bodySize);
}

/* 0x813B3AD4 */
int Dispatcher::ExtractServiceQueryRequest(const RefPtr<Packet> &packet,
					   NpPushOnlineIdData *outToOnlineId,
					   NpPushOnlineIdData *outFromOnlineId,
					   FromAccountInfo *outFromAccount,
					   bool *outHasCommId,
					   NpPushCommunicationIdData *outCommId,
					   char *outTranId, int *outQueryType,
					   char *outDataType, IpcJsonEntry *outBody)
{
	int ret = packet->GetToOnlineId(outToOnlineId);
	if (ret < 0)
		return ret;
	ret = packet->GetFromOnlineId(outFromOnlineId);
	if (ret < 0)
		return ret;
	ret = packet->GetFromAccountInfo(outFromAccount);
	if (ret < 0)
		return ret;

	if (!packet->HasToCommId()) {
		*outHasCommId = false;
	} else {
		ret = packet->GetToCommId(outCommId);
		if (ret < 0)
			return ret;
		*outHasCommId = true;
	}

	char queryStr[32];
	ret = packet->GetQueryType(queryStr, sizeof(queryStr));
	if (ret < 0)
		return ret;
	*outQueryType = (sceClibStrncmp(queryStr, "request", 8) == 0) ? 1 : 2;

	ret = packet->GetTranIdFixed(outTranId);
	if (ret < 0)
		return ret;
	ret = packet->GetDataType(outDataType, NP_PUSH_IPC_DATA_TYPE_WIRE_SIZE);
	if (ret < 0)
		return ret;

	NpPushJsonValue *bodyVal = packet->GetBodyData();
	if (bodyVal != NULL) {
		outBody->ownerPacket = packet;
		outBody->keyName = NULL;
		outBody->jsonValue = bodyVal;
	} else {
		outBody->Reset();
	}
	return 0;
}

/* 0x813B3CC4 */
void Dispatcher::OnCtlServiceQueryRequest(int sessionId, const RefPtr<Packet> &packet)
{
	(void)sessionId;
	ReceiveServiceQueryRequestPacket(packet);
}

/* 0x813B3D08 */
int Dispatcher::ExtractServiceQueryResponse(const RefPtr<Packet> &packet,
					    NpPushOnlineIdData *outToOnlineId,
					    NpPushOnlineIdData *outFromOnlineId,
					    FromAccountInfo *outFromAccount,
					    bool *outHasCommId,
					    NpPushCommunicationIdData *outCommId,
					    int *outQueryType, int *outErrorSource,
					    int *outReturnCode, char *outDataType,
					    IpcJsonEntry *outBody)
{
	int ret = packet->GetToOnlineId(outToOnlineId);
	if (ret < 0)
		return ret;
	ret = packet->GetFromOnlineId(outFromOnlineId);
	if (ret < 0)
		return ret;
	ret = packet->GetFromAccountInfo(outFromAccount);
	if (ret < 0)
		return ret;

	if (!packet->HasToCommId()) {
		*outHasCommId = false;
	} else {
		ret = packet->GetToCommId(outCommId);
		if (ret < 0)
			return ret;
		*outHasCommId = true;
	}

	char queryStr[32];
	ret = packet->GetQueryType(queryStr, sizeof(queryStr));
	if (ret < 0)
		return ret;
	*outQueryType = (sceClibStrncmp(queryStr, "response", 9) == 0) ? 3 : 4;

	if (packet->HasErrorSource()) {
		char errSrcBuf[32];
		ret = packet->GetErrorSource(errSrcBuf, sizeof(errSrcBuf));
		if (ret < 0)
			return ret;
		*outErrorSource = (sceClibStrncmp(errSrcBuf, "server", 7) == 0) ? 1 : 2;
	} else {
		*outErrorSource = 0;
	}

	if (packet->HasReturnCode()) {
		SceInt32 rc = -1;
		ret = packet->GetReturnCode(&rc);
		if (ret < 0)
			return ret;
		*outReturnCode = rc;
	} else {
		*outReturnCode = -1;
	}

	ret = packet->GetDataType(outDataType, NP_PUSH_IPC_DATA_TYPE_WIRE_SIZE);
	if (ret < 0)
		return ret;

	NpPushJsonValue *bodyVal = packet->GetBodyData();
	if (bodyVal != NULL) {
		outBody->ownerPacket = packet;
		outBody->keyName = NULL;
		outBody->jsonValue = bodyVal;
	} else {
		outBody->Reset();
	}
	return 0;
}

/* 0x813B3E32 */
void Dispatcher::DispatchServiceQueryResponse(int sessionId, void *callback, void *userArg,
					      int errorCode, const RefPtr<Packet> &packet)
{
	typedef void (*QueryRespCallback)(int, const void *, const void *, const void *,
					  const void *, int, int, int, int, const char *,
					  const void *, SceSize, void *);
	QueryRespCallback cb = reinterpret_cast<QueryRespCallback>(callback);

	if (packet.IsNull()) {
		int err = (errorCode < 0) ? errorCode : SCE_NP_PUSH_ERROR_INTERNAL;
		ScopedLock lock(&m_mutex);
		if (cb != NULL)
			cb(sessionId, NULL, NULL, NULL, NULL, 0, err, 0, -1, NULL, NULL, 0, userArg);
		return;
	}

	NpPushOnlineIdData toOnlineId;
	NpPushOnlineIdData fromOnlineId;
	FromAccountInfo fromAccount;
	NpPushCommunicationIdData commId;
	char dataType[NP_PUSH_IPC_DATA_TYPE_WIRE_SIZE];
	bool hasCommId = false;
	int queryType = 0;
	int errorSource = 0;
	int returnCode = -1;
	IpcJsonEntry bodyEntry;

	int ret = ExtractServiceQueryResponse(packet, &toOnlineId, &fromOnlineId, &fromAccount,
					      &hasCommId, &commId, &queryType, &errorSource,
					      &returnCode, dataType, &bodyEntry);
	if (ret < 0) {
		ScopedLock lock(&m_mutex);
		if (cb != NULL)
			cb(sessionId, NULL, NULL, NULL, NULL, 0, ret, 0, -1, NULL, NULL, 0, userArg);
		return;
	}

	char *bodyJson = NULL;
	SceSize bodySize = 0;
	ret = SerializeJsonValue(bodyEntry.jsonValue, &bodyJson, &bodySize);
	if (ret < 0) {
		ScopedLock lock(&m_mutex);
		if (cb != NULL)
			cb(sessionId, NULL, NULL, NULL, NULL, 0, ret, 0, -1, NULL, NULL, 0, userArg);
		return;
	}

	ScopedLock lock(&m_mutex);
	if (cb != NULL) {
		cb(sessionId, &toOnlineId, &fromOnlineId, &fromAccount,
		   hasCommId ? &commId : NULL, queryType, errorCode, errorSource, returnCode,
		   dataType, (bodySize != 0) ? bodyJson : NULL,
		   (bodySize != 0) ? (bodySize - 1) : 0, userArg);
	}
	if (bodyJson != NULL)
		SceNpCommonPs4_6B428829(GetAllocator(), bodyJson);
}

/* 0x813B408E */
void Dispatcher::OnCtlServiceQueryResponse(int sessionId, void *callback, void *userArg,
					   int errorCode, const RefPtr<Packet> &packet)
{
	DispatchServiceQueryResponse(sessionId, callback, userArg, errorCode, packet);
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
