/*
 * Internal declarations for SceMtpClient (vs0:vsh/common/mtp_client.suprx).
 */
#ifndef MTP_CLIENT_INTERNAL_H
#define MTP_CLIENT_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>
#include <std/vector>
#include <std/map>

#include "../../../../lowlayer/src/ipmi/client.h"
#include "../../../../lowlayer/src/ipmi/ipmi_error.h"
#include "mtp_client_lib.h"

/* Sony's [MTP CLIENT] error log macro */
#define MTP_CLIENT_PRINT_ERROR(line, fmt, ...)					\
	sceClibPrintf("[MTP %s] Error %s(%u): " fmt, "CLIENT", __FUNCTION__, line, \
		      ##__VA_ARGS__)

/* more of the error table's MTP_SERVICE_ERROR_* codes */
#define MTP_SERVICE_ERROR_CANCEL		((int)0x80540108)
#define MTP_SERVICE_ERROR_TIMEOUT		((int)0x80540109)

/* SceMtpService IPMI method IDs (0x12340000..0x1234008C) */
enum MtpClientIpmiMethod {
	MTP_CLI_METHOD_GET_SESSION_ID			= 0x12340000,
	MTP_CLI_METHOD_DISABLE_NOTIFY			= 0x12340001,
	MTP_CLI_METHOD_BEGIN_GET_NUM_OF_OBJECT		= 0x12340002,
	MTP_CLI_METHOD_END_GET_NUM_OF_OBJECT		= 0x12340003,
	MTP_CLI_METHOD_BEGIN_GET_OBJECT_METADATA	= 0x12340004,
	MTP_CLI_METHOD_END_GET_OBJECT_METADATA		= 0x12340005,
	MTP_CLI_METHOD_BEGIN_IMPORT_OBJECT		= 0x12340006,
	MTP_CLI_METHOD_END_IMPORT_OBJECT		= 0x12340007,
	MTP_CLI_METHOD_BEGIN_EXPORT_OBJECT_WITH_CHECK	= 0x12340008,
	MTP_CLI_METHOD_END_EXPORT_OBJECT		= 0x12340009,
	MTP_CLI_METHOD_BEGIN_CREATE_HOST_DIR		= 0x1234000A,
	MTP_CLI_METHOD_END_CREATE_HOST_DIR		= 0x1234000B,
	MTP_CLI_METHOD_BEGIN_RENAME_HOST_DIR		= 0x1234000C,
	MTP_CLI_METHOD_END_RENAME_HOST_DIR		= 0x1234000D,
	MTP_CLI_METHOD_BEGIN_MOVE_HOST_DIR		= 0x1234000E,
	MTP_CLI_METHOD_END_MOVE_HOST_DIR		= 0x1234000F,
	MTP_CLI_METHOD_BEGIN_CREATE_HOST_FILE		= 0x12340010,
	MTP_CLI_METHOD_END_CREATE_HOST_FILE		= 0x12340011,
	MTP_CLI_METHOD_BEGIN_GET_OBJECT_THUMBNAIL	= 0x12340012,
	MTP_CLI_METHOD_END_GET_OBJECT_THUMBNAIL		= 0x12340013,
	MTP_CLI_METHOD_BEGIN_GET_OBJECT_STATUS2		= 0x12340014,
	MTP_CLI_METHOD_END_GET_OBJECT_STATUS		= 0x12340015,
	MTP_CLI_METHOD_BEGIN_DELETE_OBJECT		= 0x12340016,
	MTP_CLI_METHOD_END_DELETE_OBJECT		= 0x12340017,
	MTP_CLI_METHOD_BEGIN_HTTP_GET_DATA_WITH_URL	= 0x12340018,
	MTP_CLI_METHOD_END_HTTP_GET_DATA_WITH_URL	= 0x12340019,
	MTP_CLI_METHOD_BEGIN_HTTP_GET_PROPERTY_WITH_URL	= 0x1234001A,
	MTP_CLI_METHOD_END_HTTP_GET_PROPERTY_WITH_URL	= 0x1234001B,
	MTP_CLI_METHOD_BEGIN_GET_SYSTEM_SETTING		= 0x1234001C,
	MTP_CLI_METHOD_END_GET_SYSTEM_SETTING		= 0x1234001D,
	MTP_CLI_METHOD_BEGIN_SET_SYSTEM_SETTING		= 0x1234001E,
	MTP_CLI_METHOD_END_SET_SYSTEM_SETTING		= 0x1234001F,
	MTP_CLI_METHOD_BEGIN_GET_NP_ACCOUNT_INFO	= 0x12340020,
	MTP_CLI_METHOD_END_GET_NP_ACCOUNT_INFO		= 0x12340021,
	MTP_CLI_METHOD_BEGIN_READ_OBJECT_WITH_OFFSET	= 0x12340022,
	MTP_CLI_METHOD_END_READ_OBJECT_WITH_OFFSET	= 0x12340023,
	MTP_CLI_METHOD_BEGIN_WRITE_OBJECT_WITH_OFFSET	= 0x12340024,
	MTP_CLI_METHOD_END_WRITE_OBJECT_WITH_OFFSET	= 0x12340025,
	MTP_CLI_METHOD_BEGIN_GET_HOST_STORAGE_SIZE	= 0x12340026,
	MTP_CLI_METHOD_END_GET_HOST_STORAGE_SIZE	= 0x12340027,
	MTP_CLI_METHOD_BEGIN_CHECK_SAME_OBJECT_EXIST	= 0x12340028,
	MTP_CLI_METHOD_END_CHECK_SAME_OBJECT_EXIST	= 0x12340029,
	MTP_CLI_METHOD_BEGIN_GET_TOTAL_OBJECT_SIZE	= 0x1234002A,
	MTP_CLI_METHOD_END_GET_TOTAL_OBJECT_SIZE	= 0x1234002B,
	MTP_CLI_METHOD_BEGIN_GET_SPECIFIED_METADATA	= 0x1234002C,
	MTP_CLI_METHOD_END_GET_SPECIFIED_METADATA	= 0x1234002D,
	MTP_CLI_METHOD_BEGIN_NPDRM_GET_RTC		= 0x1234002E,
	MTP_CLI_METHOD_END_NPDRM_GET_RTC		= 0x1234002F,
	MTP_CLI_METHOD_BEGIN_NPDRM_ACTIVATE		= 0x12340030,
	MTP_CLI_METHOD_END_NPDRM_ACTIVATE		= 0x12340031,
	MTP_CLI_METHOD_BEGIN_NPDRM_DEACTIVATE		= 0x12340032,
	MTP_CLI_METHOD_END_NPDRM_DEACTIVATE		= 0x12340033,
	MTP_CLI_METHOD_BEGIN_NPDRM_GET_LICENSE		= 0x12340034,
	MTP_CLI_METHOD_END_NPDRM_GET_LICENSE		= 0x12340035,
	MTP_CLI_METHOD_BEGIN_RECV_DATA			= 0x12340036,
	MTP_CLI_METHOD_END_RECV_DATA			= 0x12340037,
	MTP_CLI_METHOD_BEGIN_SEND_DATA			= 0x12340039,
	MTP_CLI_METHOD_END_SEND_DATA			= 0x1234003A,
	MTP_CLI_METHOD_SEND_DATA_SYNC			= 0x1234003B,
	MTP_CLI_METHOD_SET_DATA_PHASE_RESULT		= 0x1234003C,
	MTP_CLI_METHOD_GET_CONTEXT_PROGRESS		= 0x1234003D,
	MTP_CLI_METHOD_GET_HOST_STATUS			= 0x1234003E,
	MTP_CLI_METHOD_GET_HOST_VERSION			= 0x1234003F,
	MTP_CLI_METHOD_CANCEL_EXECUTION			= 0x12340040,
	MTP_CLI_METHOD_CHECK_HOST_RESET			= 0x12340041,
	MTP_CLI_METHOD_MARLIN_ACTIVATE			= 0x12340042,
	MTP_CLI_METHOD_MARLIN_DEACTIVATE		= 0x12340043,
	MTP_CLI_METHOD_MARLIN_LICENSE_MOVE		= 0x12340044,
	MTP_CLI_METHOD_MARLIN_LICENSE_COPY		= 0x12340045,
	MTP_CLI_METHOD_MARLIN_LICENSE_CHECK		= 0x12340046,
	MTP_CLI_METHOD_MARLIN_SHARED_INFO_ACQ		= 0x12340047,
	MTP_CLI_METHOD_ADD_OBJECT_DATA			= 0x12340048,
	MTP_CLI_METHOD_REMOVE_OBJECT_DATA		= 0x12340049,
	MTP_CLI_METHOD_GET_OBJECT_DATA			= 0x1234004A,
	MTP_CLI_METHOD_FIND_OBJECT_BY_PATH		= 0x1234004B,
	MTP_CLI_METHOD_UPDATE_OBJECT_DATA		= 0x1234004C,
	MTP_CLI_METHOD_RESET_STORAGE			= 0x1234004D,
	MTP_CLI_METHOD_START_HOST_DISCOVERY		= 0x1234004E,
	MTP_CLI_METHOD_STOP_HOST_DISCOVERY		= 0x1234004F,
	MTP_CLI_METHOD_GET_HOST_DISCOVERY_STATE		= 0x12340050,
	MTP_CLI_METHOD_GET_NUM_DISCOVERED_HOSTS		= 0x12340051,
	MTP_CLI_METHOD_GET_DISCOVERED_HOST		= 0x12340052,
	MTP_CLI_METHOD_START_NET_REGISTER		= 0x12340053,
	MTP_CLI_METHOD_SEND_NET_REGISTER_PIN		= 0x12340054,
	MTP_CLI_METHOD_STOP_NET_REGISTER		= 0x12340055,
	MTP_CLI_METHOD_GET_NUM_REGISTERED_HOSTS		= 0x12340056,
	MTP_CLI_METHOD_GET_REGISTERED_HOST		= 0x12340057,
	MTP_CLI_METHOD_UNREGISTER_HOST			= 0x12340058,
	MTP_CLI_METHOD_IS_HOST_ONLINE			= 0x12340059,
	MTP_CLI_METHOD_IS_HOST_REGISTERED		= 0x1234005A,
	MTP_CLI_METHOD_ASSIGN_HOST			= 0x1234005B,
	MTP_CLI_METHOD_UNASSIGN_HOST			= 0x1234005C,
	MTP_CLI_METHOD_IS_HOST_ASSIGNED			= 0x1234005D,
	MTP_CLI_METHOD_GET_ASSIGNED_HOST		= 0x1234005E,
	MTP_CLI_METHOD_GET_CURRENT_INTERFACE		= 0x1234005F,
	MTP_CLI_METHOD_START_INTERFACE			= 0x12340060,
	MTP_CLI_METHOD_STOP_INTERFACE			= 0x12340061,
	MTP_CLI_METHOD_IS_STARTED			= 0x12340062,
	MTP_CLI_METHOD_SWITCH_USB_MODE			= 0x12340063,
	MTP_CLI_METHOD_GET_USB_MODE_STATE		= 0x12340064,
	MTP_CLI_METHOD_GET_PUBLIC_STATUS		= 0x12340065,
	MTP_CLI_METHOD_GET_CAPABILITY			= 0x12340066,
	MTP_CLI_METHOD_SET_CMA_ACTIVE			= 0x12340067,
	MTP_CLI_METHOD_START_CONSOLE_INFO		= 0x12340069,
	MTP_CLI_METHOD_BEGIN_SEND_CONSOLE_INFO_DATA	= 0x1234006A,
	MTP_CLI_METHOD_END_SEND_CONSOLE_INFO_DATA	= 0x1234006B,
	MTP_CLI_METHOD_CANCEL_CONSOLE_INFO		= 0x1234006C,
	MTP_CLI_METHOD_BEGIN_RPC_NET_OPERATION		= 0x1234006D,
	MTP_CLI_METHOD_END_RPC_NET_OPERATION		= 0x1234006E,
	MTP_CLI_METHOD_BEGIN_RPC_NET_OPERATION_SEND	= 0x1234006F,
	MTP_CLI_METHOD_END_RPC_NET_OPERATION_SEND	= 0x12340070,
	MTP_CLI_METHOD_BEGIN_RPC_NET_OPERATION_RECV	= 0x12340071,
	MTP_CLI_METHOD_END_RPC_NET_OPERATION_RECV	= 0x12340072,
	MTP_CLI_METHOD_CHECK_ABORTED			= 0x12340073,
	MTP_CLI_METHOD_BEGIN_SEARCH_OBJECT		= 0x12340074,
	MTP_CLI_METHOD_END_SEARCH_OBJECT		= 0x12340075,
	MTP_CLI_METHOD_BEGIN_CONNECT_TO_HOST		= 0x12340076,
	MTP_CLI_METHOD_END_CONNECT_TO_HOST		= 0x12340077,
	MTP_CLI_METHOD_STOP_INTERFACE_ALT		= 0x12340078,
	MTP_CLI_METHOD_BEGIN_HANDOVER			= 0x12340079,
	MTP_CLI_METHOD_END_HANDOVER			= 0x1234007A,
	MTP_CLI_METHOD_GET_DEVICE_ID			= 0x1234007B,
	MTP_CLI_METHOD_PAUSE_EXPORT_OBJECT		= 0x1234007C,
	MTP_CLI_METHOD_BEGIN_RESUME_EXPORT_OBJECT	= 0x1234007D,
	MTP_CLI_METHOD_END_RESUME_EXPORT_OBJECT		= 0x1234007E,
	MTP_CLI_METHOD_BEGIN_RESUME_IMPORT_OBJECT	= 0x1234007F,
	MTP_CLI_METHOD_END_RESUME_IMPORT_OBJECT		= 0x12340080,
	MTP_CLI_METHOD_BEGIN_LARGE_BUFFER		= 0x12340082,
	MTP_CLI_METHOD_END_LARGE_BUFFER			= 0x12340083,
	MTP_CLI_METHOD_SET_BG_COPY_FLAG			= 0x12340084,
	MTP_CLI_METHOD_SEND_SESSION_INFO		= 0x12340085,
	MTP_CLI_METHOD_BGCOPY_REQUEST_TASK		= 0x12340086,
	MTP_CLI_METHOD_BGCOPY_END_TASK			= 0x12340087,
	MTP_CLI_METHOD_BGCOPY_SET_TASK_INFO		= 0x12340088,
	MTP_CLI_METHOD_BGCOPY_WRITE_DATA		= 0x12340089,
	MTP_CLI_METHOD_BGCOPY_READ_DATA			= 0x1234008A,
	MTP_CLI_METHOD_BGCOPY_GET_TASK_INFO		= 0x1234008B,
	MTP_CLI_METHOD_BGCOPY_NOTIFY_TASK		= 0x1234008C
};

/* TLV parameter serializer/deserializer for NetMtp RPC (0x8100B4D0..0x8100BA43) */
class MtpRpcParamSerializer {
public:
	MtpRpcParamSerializer();
	virtual ~MtpRpcParamSerializer();

	void setReadBuffer(const void *buf, SceSize size);
	SceSize getWriteSize(void) const;
	int copyWriteBuffer(void *dst) const;
	int readU32(SceUInt32 *out);
	int readTaggedInt(int *out);
	int readTaggedUInt(SceUInt32 *out);
	int readArray(void **outBuf, SceSize *outSize);
	int writeU32(SceUInt32 val);
	int writeTaggedInt(int val);
	int writeTaggedUInt(SceUInt32 val);
	int writeArray(int elemType, const void *data, SceSize count);
	int append(const void *data, SceSize size);

private:
	const SceUInt8 *m_readPtr;	/* +0x04 */
	SceSize m_readLeft;		/* +0x08 */
	SceUInt8 *m_writeBuf;		/* +0x0C */
	SceSize m_writeSize;		/* +0x10 */
};

/* Status listener base & subclass (0x8100BA44..0x8100BEE7) */
class MtpStatusListenerBase {
public:
	virtual ~MtpStatusListenerBase() {}
	virtual void onEvent(const void *msg) = 0;
};

struct MtpStatusCallbackEntry {
	void (*onStatus)(const void *status);
	void (*onConnect)(int connected, const void *status);
	int id;
};

class MtpStatusObserver : public MtpStatusListenerBase {
public:
	MtpStatusObserver();
	virtual ~MtpStatusObserver();
	virtual void onEvent(const void *msg);

	MtpClient *m_client;		/* +0x04 */
	SceUInt8 m_connected;		/* +0x08 */
	int m_prevState;		/* +0x0C */
	int m_nextId;			/* +0x10 */
};

/* Generic event listener base & subclass (0x8100BEE8..0x8100BFC1) */
class MtpCallbackListenerBase {
public:
	virtual ~MtpCallbackListenerBase() {}
	virtual void onEvent(const void *msg) = 0;
};

class MtpCallbackObserver : public MtpCallbackListenerBase {
public:
	MtpCallbackObserver();
	virtual ~MtpCallbackObserver();
	virtual void onEvent(const void *msg);

	void (*m_callback)(SceUInt32 eventCode, void *userdata); /* +0x04 */
	MtpClient *m_client;					 /* +0x08 */
	void *m_userdata;					 /* +0x0C */
};

/* Listener registration helpers in mtp_client_api.cpp (0x810084B6 / 0x810084D8) */
int mtpClientSetCallbackListener(MtpClient *self, MtpCallbackListenerBase *listener);
int mtpClientClearCallbackListener(MtpClient *self);

/* Exported MtpClient methods called across TUs */
extern "C" {
int SceMtpClient_C15D8AAB(MtpClient *self, void *listener);
int SceMtpClient_D0C57E1A(MtpClient *self);
int SceMtpClient_BF23FD43(MtpClient *self, void *outStatus);
int SceMtpClient_77A32E52(MtpClient *self, int *outIfMode);
int SceMtpClient_2D784D2F(IPMI::Client *client, int *outState);
const char *SceMtpClient_B31B725B(void *self, SceUInt32 errCode);
int SceMtpClient_C4CDB80A(MtpClient *self, int handle, void *buf, SceSize size,
			  SceSize *outRecv, SceUInt64 *outRemaining);
int SceMtpClient_2E21C90B(MtpClient *self, int handle, const void *buf, SceSize size,
			  SceSize *outSent, SceUInt64 *outRemaining);
int SceMtpClient_16C26F25(MtpClient *self, int rid, int *outErr);
int SceMtpClient_33DE3302(MtpStatusObserver *self, int id);
int SceMtpClient_99E4CEED(MtpClient *self);
int SceMtpClient_8313A28C(MtpClient *self);
int SceMtpClient_B59EF409(MtpClient *self, int parentOhfi, int sortType, int *outHandle);
int SceMtpClient_91EE6358(MtpClient *self, int handle, int *outCount);
int SceMtpClient_D560E789(MtpClient *self, int parentOhfi, int index, int count, int sortType,
			  int *outHandle);
int SceMtpClient_041DE727(MtpClient *self, int handle, int result);
int SceMtpClient_76323C27(MtpClient *self, int handle);
int SceMtpClient_48C9F280(MtpClient *self, const char *name, int nameSize, int parentOhfi,
			  int *outHandle);
int SceMtpClient_302DD6F9(MtpClient *self, int handle, int *outOhfi);
int SceMtpClient_5F67E346(MtpClient *self, const char *name, int nameSize, int ohfi,
			  int *outHandle);
int SceMtpClient_8BEA9700(MtpClient *self, int handle);
int SceMtpClient_25FA91E0(MtpClient *self, const char *name, int nameSize, int parentOhfi,
			  int *outHandle);
int SceMtpClient_A17E7303(MtpClient *self, int handle, int *outOhfi);
int SceMtpClient_13F702BF(MtpClient *self, int ohfi, int *outHandle);
int SceMtpClient_F7AC9BB2(MtpClient *self, int handle);
int SceMtpClient_E59BD57C(MtpClient *self, int ohfi, SceUInt64 offset, SceUInt64 size, int *outHandle);
int SceMtpClient_FD780F8B(MtpClient *self, int handle);
int SceMtpClient_4F90EE05(MtpClient *self, int ohfi, SceUInt64 offset, SceUInt64 size, int *outHandle);
int SceMtpClient_81C63E0D(MtpClient *self, int handle);
int SceMtpClient_D637EAE2(MtpClient *self, int storageId, int *outHandle);
int SceMtpClient_6F043EE9(MtpClient *self, int handle, void *out28);
int SceMtpClient_0ADF80E0(MtpClient *self, int ohfi, const void *list, SceSize count, int *outHandle);
int SceMtpClient_A0607634(MtpClient *self, int handle);
int RecvData2(MtpClient *self, int handle, void *buf, SceSize size, SceSize *outRecv,
	      SceUInt64 *outRemaining);
int SendData2(MtpClient *self, int handle, const void *buf, SceSize size, SceSize *outSent,
	      SceUInt64 *outRemaining);
}

/* Low-level IPMI RPC stubs (mtp_client_rpc.cpp, 0x810085AC..0x8100B44F) */
int mtpRpcGetSessionId(IPMI::Client *client, int *outSessionId);
int mtpRpcDisableNotify(IPMI::Client *client);
int mtpRpcBeginGetNumOfObject(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int parentOhfi, int sortType);
int mtpRpcEndGetNumOfObject(IPMI::Client *client, int reqId, int *outCount);
int mtpRpcBeginGetObjectMetadata(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int parentOhfi, int index, int count, int sortType);
int mtpRpcEndGetObjectMetadata(IPMI::Client *client, int reqId);
int mtpRpcBeginImportObject(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, const char *path, int pathSize, const char *name, int resume);
int mtpRpcEndImportObject(IPMI::Client *client, int reqId, void *out8);
int mtpRpcBeginExportObjectWithCheck(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, SceUInt64 ohfi, int destination, int option, int check);
int mtpRpcEndExportObject(IPMI::Client *client, int reqId);
int mtpRpcBeginCreateHostDir(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const char *name, int nameSize, int parentOhfi);
int mtpRpcEndCreateHostDir(IPMI::Client *client, int reqId, int *out4);
int mtpRpcBeginRenameHostDir(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const char *name, int nameSize, int ohfi);
int mtpRpcEndRenameHostDir(IPMI::Client *client, int reqId);
int mtpRpcBeginMoveHostDir(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, int parentOhfi);
int mtpRpcEndMoveHostDir(IPMI::Client *client, int reqId);
int mtpRpcBeginCreateHostFile(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const char *name, int nameSize, int parentOhfi);
int mtpRpcEndCreateHostFile(IPMI::Client *client, int reqId, int *out4);
int mtpRpcBeginGetObjectThumbnail(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, int thumbnailType);
int mtpRpcEndGetObjectThumbnail(IPMI::Client *client, int reqId);
int mtpRpcBeginGetObjectStatus2(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int parentOhfi, const char *name, int nameSize);
int mtpRpcEndGetObjectStatus(IPMI::Client *client, int reqId);
int mtpRpcBeginDeleteObject(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi);
int mtpRpcEndDeleteObject(IPMI::Client *client, int reqId);
int mtpRpcBeginHttpGetDataWithUrl(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const char *url, SceSize size, SceInt64 offset);
int mtpRpcEndHttpGetDataWithUrl(IPMI::Client *client, int reqId);
int mtpRpcBeginHttpGetPropertyWithUrl(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const char *url, int urlSize);
int mtpRpcEndHttpGetPropertyWithUrl(IPMI::Client *client, int reqId, void *out8, void *out16);
int mtpRpcBeginGetSystemSetting(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int settingType);
int mtpRpcEndGetSystemSetting(IPMI::Client *client, int reqId);
int mtpRpcBeginSetSystemSetting(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int settingType, int size);
int mtpRpcEndSetSystemSetting(IPMI::Client *client, int reqId);
int mtpRpcBeginGetNpAccountInfo(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int size);
int mtpRpcEndGetNpAccountInfo(IPMI::Client *client, int reqId, int *out4);
int mtpRpcBeginReadObjectWithOffset(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, SceUInt64 offset, SceUInt64 size);
int mtpRpcEndReadObjectWithOffset(IPMI::Client *client, int reqId);
int mtpRpcBeginWriteObjectWithOffset(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, SceUInt64 offset, SceUInt64 size);
int mtpRpcEndWriteObjectWithOffset(IPMI::Client *client, int reqId);
int mtpRpcBeginGetHostStorageSize(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int storageId);
int mtpRpcEndGetHostStorageSize(IPMI::Client *client, int reqId, void *out28);
int mtpRpcBeginCheckSameObjectExist(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, SceUInt64 ohfi);
int mtpRpcEndCheckSameObjectExist(IPMI::Client *client, int reqId, int *out4);
int mtpRpcBeginGetTotalObjectSize(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int count);
int mtpRpcEndGetTotalObjectSize(IPMI::Client *client, int reqId, int *out4, void *out8);
int mtpRpcBeginGetSpecifiedMetadata(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, const void *list, SceSize count);
int mtpRpcEndGetSpecifiedMetadata(IPMI::Client *client, int reqId);
int mtpRpcBeginNpDrmGetRtc(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const void *inBuf, SceSize inSize);
int mtpRpcEndNpDrmGetRtc(IPMI::Client *client, int reqId, void *out304, SceSize *outSize);
int mtpRpcBeginNpDrmActivate(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int retry, const void *inBuf, SceSize inSize);
int mtpRpcEndNpDrmActivate(IPMI::Client *client, int reqId, void *out4240, SceSize *outSize, int *out2, int *out3);
int mtpRpcBeginNpDrmDeactivate(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int retry, const void *inBuf, SceSize inSize);
int mtpRpcEndNpDrmDeactivate(IPMI::Client *client, int reqId, int *out0, int *out1, int *out2);
int mtpRpcBeginNpDrmGetLicense(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const void *in48, const void *inBuf, SceSize inSize);
int mtpRpcEndNpDrmGetLicense(IPMI::Client *client, int reqId, void *out516, SceSize *outSize);
int mtpRpcBeginRecvData(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int id, SceSize size);
int mtpRpcEndRecvData(IPMI::Client *client, int reqId, void *buf, SceSize *ioSize, SceUInt64 *outRemaining);
int mtpRpcBeginSendData(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int id, const void *buf, SceSize size);
int mtpRpcEndSendData(IPMI::Client *client, int reqId, SceSize *outSent, SceUInt64 *outRemaining);
int mtpRpcSendDataSync(IPMI::Client *client, int id, const void *buf, SceSize size, SceSize *outSent, SceUInt64 *outRemaining);
int mtpRpcSetDataPhaseResult(IPMI::Client *client, int id, int result);
int mtpRpcGetContextProgress(IPMI::Client *client, int id, void *out24);
int mtpRpcGetHostStatus(IPMI::Client *client, void *out104);
int mtpRpcGetHostVersion(IPMI::Client *client, void *out36);
int mtpRpcCancelExecution(IPMI::Client *client, int id, int session);
int mtpRpcCheckHostReset(IPMI::Client *client, int *out4);
int mtpRpcMarlinActivate(IPMI::Client *client, int request, int *result, int *status);
int mtpRpcMarlinDeactivate(IPMI::Client *client, int request, int *result, int *status);
int mtpRpcMarlinLicenseMove(IPMI::Client *client, const char *path, int option, int flags, int *result);
int mtpRpcMarlinLicenseCopy(IPMI::Client *client, const char *path, int option, int flags, int *result);
int mtpRpcMarlinLicenseCheck(IPMI::Client *client, const char *path, int option, int flags, int *result);
int mtpRpcMarlinSharedInfoAcq(IPMI::Client *client, const char *path, int option, int *result);
int mtpRpcAddObjectData(IPMI::Client *client, const void *in1329, void *out8);
int mtpRpcRemoveObjectData(IPMI::Client *client, SceUInt64 ohfi);
int mtpRpcGetObjectData(IPMI::Client *client, SceUInt64 ohfi, void *out1329);
int mtpRpcFindObjectByPath(IPMI::Client *client, const char *path, void *out8);
int mtpRpcUpdateObjectData(IPMI::Client *client, SceUInt64 ohfi, const void *in306);
int mtpRpcResetStorage(IPMI::Client *client);
int mtpRpcStartHostDiscovery(IPMI::Client *client);
int mtpRpcStopHostDiscovery(IPMI::Client *client);
int mtpRpcGetHostDiscoveryState(IPMI::Client *client, int *out4);
int mtpRpcGetNumDiscoveredHosts(IPMI::Client *client, int *out4);
int mtpRpcGetDiscoveredHost(IPMI::Client *client, int idx, void *out200);
int mtpRpcStartNetRegister(IPMI::Client *client, const void *in200);
int mtpRpcSendNetRegisterPin(IPMI::Client *client, const void *in8);
int mtpRpcStopNetRegister(IPMI::Client *client);
int mtpRpcGetNumRegisteredHosts(IPMI::Client *client, int *out4);
int mtpRpcGetRegisteredHost(IPMI::Client *client, int idx, void *out200);
int mtpRpcUnregisterHost(IPMI::Client *client, const void *in200);
int mtpRpcIsHostOnline(IPMI::Client *client, const void *in200, int *out4);
int mtpRpcIsHostRegistered(IPMI::Client *client, const void *in200, int *out4);
int mtpRpcAssignHost(IPMI::Client *client, const void *in200);
int mtpRpcUnassignHost(IPMI::Client *client);
int mtpRpcIsHostAssigned(IPMI::Client *client, int *out4);
int mtpRpcGetAssignedHost(IPMI::Client *client, void *out200);
int mtpRpcGetCurrentInterface(IPMI::Client *client, int *out4);
int mtpRpcStartInterface(IPMI::Client *client, int mode);
int mtpRpcStopInterface(IPMI::Client *client);
int mtpRpcIsStarted(IPMI::Client *client, int *out4);
int mtpRpcSwitchUsbMode(IPMI::Client *client, int mode);
int mtpRpcGetPublicStatus(IPMI::Client *client, int *out4);
int mtpRpcGetCapability(IPMI::Client *client, int capId, void *out32);
int mtpRpcSetCmaActive(IPMI::Client *client, int active);
int mtpRpcStartConsoleInfo(IPMI::Client *client, int *out4);
int mtpRpcBeginSendConsoleInfoData(IPMI::Client *client, void *outBuf, SceSize bufSize, SceSize *outSize);
int mtpRpcEndSendConsoleInfoData(IPMI::Client *client, int result);
int mtpRpcCancelConsoleInfo(IPMI::Client *client);
int mtpRpcBeginRpcNetOperation(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const void *inBuf, SceSize inSize);
int mtpRpcEndRpcNetOperation(IPMI::Client *client, int reqId, void *out1024, SceSize *outSize);
int mtpRpcBeginRpcNetOperationSend(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int dataSize);
int mtpRpcEndRpcNetOperationSend(IPMI::Client *client, int reqId, void *out1024, SceSize *outSize);
int mtpRpcBeginRpcNetOperationRecv(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const void *inBuf, SceSize inSize);
int mtpRpcEndRpcNetOperationRecv(IPMI::Client *client, int reqId);
int mtpRpcCheckAborted(IPMI::Client *client, int funcId, int id, int flags, int *outResult);
int mtpRpcBeginSearchObject(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, const char *name, int searchFlags);
int mtpRpcEndSearchObject(IPMI::Client *client, int reqId, int *result, int *status);
int mtpRpcBeginConnectToHost(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const void *host, int mode);
int mtpRpcEndConnectToHost(IPMI::Client *client, int reqId);
int mtpRpcStopInterfaceAlt(IPMI::Client *client);
int mtpRpcBeginHandover(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, const void *in16);
int mtpRpcEndHandover(IPMI::Client *client, int reqId);
int mtpRpcGetDeviceId(IPMI::Client *client, void *out16);
int mtpRpcPauseExportObject(IPMI::Client *client, int requestId, int session);
int mtpRpcBeginResumeExportObject(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev);
int mtpRpcEndResumeExportObject(IPMI::Client *client, int reqId);
int mtpRpcBeginResumeImportObject(IPMI::Client *client, int *reqId, const IPMI::EventFlagInfo *ev, int ohfi, SceUInt64 offset, SceUInt64 size, const char *path);
int mtpRpcEndResumeImportObject(IPMI::Client *client, int reqId, void *out8);
int mtpRpcBeginLargeBuffer(IPMI::Client *client);
int mtpRpcEndLargeBuffer(IPMI::Client *client);
int mtpRpcSetBgCopyFlag(IPMI::Client *client, int flag);
int mtpRpcSendSessionInfo(IPMI::Client *client);
int mtpRpcBgCopyRequestTask(IPMI::Client *client, int type, SceUInt64 size, const char *name, void *out1024);
int mtpRpcBgCopyEndTask(IPMI::Client *client);
int mtpRpcBgCopySetTaskInfo(IPMI::Client *client, int status, const char *path, int progress, int copiedCount, int totalCount, int remainingTime);
int mtpRpcBgCopyWriteData(IPMI::Client *client, const void *buf, SceSize size, int option);
int mtpRpcBgCopyReadData(IPMI::Client *client, void *outBuf, int request, SceSize size, int option, SceSize *outRead);
int mtpRpcBgCopyGetTaskInfo(IPMI::Client *client, int *out4, void *out1024);
int mtpRpcBgCopyNotifyTask(IPMI::Client *client, int notification, int type, SceUInt64 size, const char *name, int status, int progress, int doneCount, int totalCount, int remainingTime);

#endif
