/*
 * np_push_ipc_server.cpp
 * IPMI server handlers for np_push_vsh.
 */
#include "np_push_dispatcher.h"
#include <ipmi/session.h>

struct PushIpmiDataInfo {
	void *data;
	SceSize size;
	SceSize capacity;
};

struct PushIpmiSession {
	void **vtable;
};

struct PushNotificationEntry {
	int hasData;
	const char *key;
	const void *data;
	PushNotificationEntry() : hasData(0), key(NULL), data(NULL) {}
	__attribute__((noinline)) ~PushNotificationEntry() {
		if (hasData != 0)
			SceNpCommonPs4_93C97239((void *)hasData);
	}
};

extern int shellIncomingDialogServerAsyncDispatch(
	IPMI::Session *session, SceUInt32 requestId, SceUInt32 methodId,
	const IPMI::DataInfo *inData, SceUInt32 inCount);

namespace sce {
namespace Np {
namespace Push {

static const char *const kNpPushIpcServerFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\service\\np_push_ipc_server.cpp";

struct PushNotificationBlob {
	int count;
	struct Item {
		int a;
		int b;
		int c;
		int d;
	} items[5];
};

struct DataType {
	char str[0x41];
	__attribute__((noinline)) DataType() { sceClibMemset(str, 0, sizeof(str)); }
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual ~DataType() {}
	__attribute__((noinline)) int Set(const char *s) {
		if (sceClibStrnlen(s, (SceSize)-1) >= sizeof(str))
			return (int)0x8055A203u;
		sceClibStrlcpy(str, s, sizeof(str));
		return 0;
	}
};

int NotificationBlobAddFirst(PushNotificationBlob *blob, const void *data);
int NotificationBlobAdd(PushNotificationBlob *blob, const char *key, const void *data);
int NotificationBlobSerialize(PushNotificationBlob *blob, int out1, int out2, SceUInt32 *outSize);

static void DestroyNotificationArray(PushNotificationEntry *entries, int count)
{
	for (int i = count - 1; i >= 0; i--)
		entries[i].~PushNotificationEntry();
}

static __attribute__((noinline)) int RegisterNotificationOnlineId(PushIpmiSession *session, const void *onlineIdRaw)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"RegisterNotificationOnlineId", kNpPushIpcServerFile, 109,
			"ASSERT", "dispatcher"));
	}
	unsigned char onlineId[24];
	void *parsed = SceNpCommonPs4_D0787194(onlineId, onlineIdRaw);
	void *ref = const_cast<void *>(parsed);
	int ret = dispatcher->SendNotification(reinterpret_cast<SceUInt32>(session), &ref);
	SceNpCommonPs4_1543D7EE(onlineId);
	return (ret >= 0) ? 0 : ret;
}

static __attribute__((noinline)) int UnregisterNotificationOnlineId(PushIpmiSession *session, const void *onlineIdRaw)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"UnregisterNotificationOnlineId", kNpPushIpcServerFile, 140,
			"ASSERT", "dispatcher"));
	}
	unsigned char onlineId[24];
	void *parsed = SceNpCommonPs4_D0787194(onlineId, onlineIdRaw);
	void *ref = const_cast<void *>(parsed);
	int ret = dispatcher->SendEvent(reinterpret_cast<SceUInt32>(session), &ref);
	SceNpCommonPs4_1543D7EE(onlineId);
	return (ret >= 0) ? 0 : ret;
}

static __attribute__((noinline)) int PeekNotificationOnlineId(
	PushIpmiSession *session, int outNpId, int outDataType, int outTitleId, int outData, int outSize)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"PeekNotificationOnlineId", kNpPushIpcServerFile, 163,
			"ASSERT", "dispatcher"));
	}
	(void)outSize;
	int ret = dispatcher->PopNotification(
		reinterpret_cast<SceUInt32>(session),
		reinterpret_cast<void *>(outNpId),
		reinterpret_cast<void *>(outDataType),
		reinterpret_cast<void *>(outTitleId),
		outData);
	return (ret >= 0) ? 0 : ret;
}

static __attribute__((noinline)) int GetNotificationOnlineId(
	PushIpmiSession *session,
	int reservedCount,
	char *onlineIds,
	int onlineIdCount,
	int outNpId, int outDataType, int outTitleId, int outData,
	int out1, int out2, SceUInt32 *outSize)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"GetNotificationOnlineId", kNpPushIpcServerFile, 192,
			"ASSERT", "dispatcher"));
	}

	*outSize = 0;
	PushNotificationEntry first;
	PushNotificationEntry entries[10];

	(void)onlineIds;
	(void)onlineIdCount;
	int ret = dispatcher->GetNotification(
		reinterpret_cast<SceUInt32>(session), true,
		reinterpret_cast<void *>(outNpId),
		reinterpret_cast<void *>(outDataType),
		reinterpret_cast<void *>(outTitleId),
		outData,
		reinterpret_cast<DataSlice *>(&first),
		reinterpret_cast<DataSlice *>(entries), 10);
	if (ret == NP_PUSH_ERROR_NO_DATA || ret < 0) {
		DestroyNotificationArray(entries, 10);
		return ret;
	}

	PushNotificationBlob blob;
	sceClibMemset(&blob, 0, sizeof(blob));
	if (first.hasData != 0) {
		ret = NotificationBlobAddFirst(&blob, first.data);
		if (ret < 0) {
			DestroyNotificationArray(entries, 10);
			return ret;
		}
	}

	for (int i = 0; i < 10; i++) {
		if (entries[i].hasData == 0 || onlineIdCount <= 0)
			continue;
		for (int j = 0; j < onlineIdCount; j++) {
			bool matched = false;
			for (int k = 0; k < onlineIdCount; k++) {
				if (sceClibStrncmp(onlineIds + k * 33, entries[i].key, 33) == 0) {
					ret = NotificationBlobAdd(&blob, entries[i].key, entries[i].data);
					if (ret < 0) {
						DestroyNotificationArray(entries, 10);
						return ret;
					}
					matched = true;
					break;
				}
			}
			if (matched)
				break;
		}
	}

	ret = NotificationBlobSerialize(&blob, out1, out2, outSize);
	DestroyNotificationArray(entries, 10);
	return (ret >= 0) ? 0 : ret;
}

static __attribute__((noinline)) int RegisterNotificationDataType(PushIpmiSession *session, const char *dataTypeStr, int flags)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"RegisterNotificationDataType", kNpPushIpcServerFile, 259,
			"ASSERT", "dispatcher"));
	}

	DataType dataType;
	int ret = dataType.Set(dataTypeStr);
	if (ret >= 0) {
		ret = dispatcher->SendError(reinterpret_cast<SceUInt32>(session), &dataType, flags);
		if (ret >= 0)
			ret = 0;
	}
	return ret;
}

static __attribute__((noinline)) int UnregisterNotificationDataType(PushIpmiSession *session, const char *dataTypeStr)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"UnregisterNotificationDataType", kNpPushIpcServerFile, 284,
			"ASSERT", "dispatcher"));
	}

	DataType dataType;
	int ret = dataType.Set(dataTypeStr);
	if (ret >= 0) {
		ret = dispatcher->SendCancel(reinterpret_cast<SceUInt32>(session), &dataType);
		if (ret >= 0)
			ret = 0;
	}
	return ret;
}

static __attribute__((noinline)) int PeekNotificationDataType(
	PushIpmiSession *session, int outNpId, int outDataType, int outTitleId, int outData, int outSize)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"PeekNotificationDataType", kNpPushIpcServerFile, 314,
			"ASSERT", "dispatcher"));
	}
	(void)outSize;
	int ret = dispatcher->PopComm(
		reinterpret_cast<SceUInt32>(session),
		reinterpret_cast<void *>(outNpId),
		reinterpret_cast<void *>(outDataType),
		reinterpret_cast<void *>(outTitleId),
		outData);
	return (ret >= 0) ? 0 : ret;
}

static __attribute__((noinline)) int GetNotificationDataType(
	PushIpmiSession *session,
	int reservedCount,
	char *dataTypes,
	int dataTypeCount,
	int outNpId, int outDataType, int outTitleId, int outData,
	int out1, int out2, SceUInt32 *outSize)
{
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"GetNotificationDataType", kNpPushIpcServerFile, 343,
			"ASSERT", "dispatcher"));
	}

	*outSize = 0;
	PushNotificationEntry first;
	PushNotificationEntry entries[10];

	int ret = dispatcher->GetComm(
		reinterpret_cast<SceUInt32>(session), true,
		reinterpret_cast<void *>(outNpId),
		reinterpret_cast<void *>(outDataType),
		reinterpret_cast<void *>(outTitleId),
		outData,
		reinterpret_cast<DataSlice *>(&first),
		reinterpret_cast<DataSlice *>(entries), 10);
	if (ret == NP_PUSH_ERROR_NO_DATA || ret < 0) {
		DestroyNotificationArray(entries, 10);
		return ret;
	}

	PushNotificationBlob blob;
	sceClibMemset(&blob, 0, sizeof(blob));
	if (first.hasData != 0) {
		ret = NotificationBlobAddFirst(&blob, first.data);
		if (ret < 0) {
			DestroyNotificationArray(entries, 10);
			return ret;
		}
	}

	for (int i = 0; i < 10; i++) {
		if (entries[i].hasData == 0 || dataTypeCount <= 0)
			continue;
		for (int k = 0; k < dataTypeCount; k++) {
			if (sceClibStrncmp(dataTypes + k * 33, entries[i].key, 33) == 0) {
				ret = NotificationBlobAdd(&blob, entries[i].key, entries[i].data);
				if (ret < 0) {
					DestroyNotificationArray(entries, 10);
					return ret;
				}
				break;
			}
		}
	}

	ret = NotificationBlobSerialize(&blob, out1, out2, outSize);
	DestroyNotificationArray(entries, 10);
	return (ret >= 0) ? 0 : ret;
}

typedef int (*SessionReplyFn)(PushIpmiSession *, int, PushIpmiDataInfo *, int);

static __attribute__((noinline)) int HandleGetNotificationOnlineId(
	PushIpmiSession *session, const PushIpmiDataInfo *inData, SceUInt32 inCount,
	PushIpmiDataInfo *outData, int outCount)
{
	(void)inCount;
	const int *header = (const int *)inData[0].data;
	SceUInt32 *outSizePtr = (SceUInt32 *)outData[5].data;
	int ret = GetNotificationOnlineId(
		session, header[0], (char *)inData[0].capacity, header[1],
		(int)outData[0].data, (int)outData[1].data, (int)outData[2].data, (int)outData[3].data,
		(int)outData[4].data, header[2], outSizePtr);

	outData[0].capacity = 32;
	outData[1].capacity = 32;
	outData[2].capacity = 12;
	outData[3].capacity = 65;
	outData[4].capacity = *outSizePtr;
	outData[5].capacity = 4;
	return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
}

static __attribute__((noinline)) int HandleGetNotificationDataType(
	PushIpmiSession *session, const PushIpmiDataInfo *inData, SceUInt32 inCount,
	PushIpmiDataInfo *outData, int outCount)
{
	(void)inCount;
	const int *header = (const int *)inData[0].data;
	SceUInt32 *outSizePtr = (SceUInt32 *)outData[5].data;
	int ret = GetNotificationDataType(
		session, header[0], (char *)inData[0].capacity, header[1],
		(int)outData[0].data, (int)outData[1].data, (int)outData[2].data, (int)outData[3].data,
		(int)outData[4].data, header[2], outSizePtr);

	outData[0].capacity = 32;
	outData[1].capacity = 32;
	outData[2].capacity = 12;
	outData[3].capacity = 65;
	outData[4].capacity = *outSizePtr;
	outData[5].capacity = 4;
	return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
}

static __attribute__((noinline)) int DispatchSyncMethod(
	PushIpmiSession *session, SceUInt32 methodId,
	const PushIpmiDataInfo *inData, SceUInt32 inCount,
	PushIpmiDataInfo *outData, int outCount)
{
	int ret;
	switch (methodId) {
	case 0x10000:
		ret = RegisterNotificationOnlineId(session, *(const void **)inData[0].data);
		return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
	case 0x10001:
		ret = UnregisterNotificationOnlineId(session, *(const void **)inData[0].data);
		return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
	case 0x10002:
		ret = PeekNotificationOnlineId(
			session,
			(int)outData[0].data, (int)outData[1].data,
			(int)outData[2].data, (int)outData[3].data, (int)outData[4].data);
		outData[0].capacity = 4;
		outData[1].capacity = 32;
		outData[2].capacity = 32;
		outData[3].capacity = 12;
		outData[4].capacity = 65;
		return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
	case 0x10003:
		return HandleGetNotificationOnlineId(session, inData, inCount, outData, outCount);
	case 0x10004:
		ret = RegisterNotificationDataType(
			session, (const char *)inData[1].data, *(const int *)inData[0].data);
		return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
	case 0x10005:
		ret = UnregisterNotificationDataType(session, (const char *)inData[0].data);
		return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
	case 0x10006:
		ret = PeekNotificationDataType(
			session,
			(int)outData[0].data, (int)outData[1].data,
			(int)outData[2].data, (int)outData[3].data, (int)outData[4].data);
		outData[0].capacity = 4;
		outData[1].capacity = 32;
		outData[2].capacity = 32;
		outData[3].capacity = 12;
		outData[4].capacity = 65;
		return ((SessionReplyFn)session->vtable[8])(session, ret, outData, outCount);
	case 0x10007:
		return HandleGetNotificationDataType(session, inData, inCount, outData, outCount);
	default:
		return (int)0x800205C1u;
	}
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */

int npPushIpcOnClientOpen(IPMI::Session *session)
{
	using namespace sce::Np::Push;
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher != NULL)
		return dispatcher->NewIpcProcessContext(reinterpret_cast<SceUInt32>(session));
	return 0;
}

int npPushIpcOnClientClose(IPMI::Session *session)
{
	using namespace sce::Np::Push;
	Dispatcher *dispatcher = GetDispatcherInstance();
	if (dispatcher != NULL) {
		dispatcher->DeleteIpcProcessContext(reinterpret_cast<SceUInt32>(session));
		return 0;
	}
	return 0;
}

int npPushIpcOnSyncMethod(
	IPMI::Session *session, SceUInt32 methodId,
	const IPMI::DataInfo *inData, SceUInt32 inCount,
	IPMI::BufferInfo *outData, SceUInt32 outCount)
{
	return sce::Np::Push::DispatchSyncMethod(
		(PushIpmiSession *)session, methodId,
		(const PushIpmiDataInfo *)inData, inCount,
		(PushIpmiDataInfo *)outData, (int)outCount);
}

int npPushIpcOnAsyncMethod(
	IPMI::Session *session, SceUInt32 requestId, SceUInt32 methodId,
	const IPMI::DataInfo *inData, SceUInt32 inCount)
{
	return shellIncomingDialogServerAsyncDispatch(
		session, requestId, methodId, inData, inCount);
}
