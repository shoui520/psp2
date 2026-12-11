/*
 * SceAvContentHandler: the handler's connection to SceMtpClient (0x81015B58..0x81016B38).
 *
 * The lock's name ("SceAvchMtpClientManagerLock") and the handler's assert on
 * m_mtpClientManager name the class; its method names are ours (PLACEHOLDER), after the
 * SceMtpService calls each one makes.
 */
#pragma once

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <thread/thread.h>
#include <mtp_client/mtp_client_internal.h>

/* the SceMtpClient calls mtp_client_internal.h does not declare */
/* what SceMtpClient_B0C21E0C returns (36 bytes) */
struct MtpClientHostVersion {
	int result;			/* 0x8054001D/1E: the host software is too old/new */
	char modelName[16];		/* "nasne" for a nasne */
	char version[16];
};

/* what SceMtpClient_84B9E2B5 fills: the transfer under way (24 bytes; names ours) */
struct MtpClientContextProgress {
	SceUInt64 done;
	SceUInt64 total;
	SceUInt64 reserved;
};

/*
 * An object's data as AddObjectData and GetObjectData pass it (1329 bytes, packed; the name and
 * the member names are ours). What follows the path is not known.
 */
struct MtpClientObjectData {
	SceUInt64 size;
	SceUInt16 format;		/* the MTP object format code */
	SceDateTime created;
	SceDateTime modified;
	char path[1287];		/* the local file */
} __attribute__((packed));

/*
 * What UpdateObjectData passes (306 bytes, packed; names ours): MtpClientObjectData's first
 * members. The handler leaves the name empty.
 */
struct MtpClientObjectUpdate {
	SceUInt64 size;
	SceUInt16 format;
	SceDateTime created;
	SceDateTime modified;
	char name[264];
} __attribute__((packed));

/*
 * What GetHostStorageSize gives (28 bytes, packed; names ours): MTP's StorageInfo sizes, then
 * how many objects the storage takes and holds
 */
struct MtpClientStorageSize {
	SceUInt64 capacity;
	SceUInt64 freeSpace;
	SceUInt32 freeObjects;
	SceUInt32 maxObjects;
	SceUInt32 objectCount;
} __attribute__((packed));

/* info emptied (0x8101CC6E; name ours) */
void avchClearObjectData(MtpClientObjectData *info);

class HostAvchCapability;

/* what the background copy service is asked or told about a copy (names ours) */
struct MtpBgCopyTaskReq {
	MtpBgCopyTaskReq() : status(0), progress(0), doneCount(0), totalCount(0), remainingTime(0)
	{
	}

	~MtpBgCopyTaskReq()
	{
	}

	int type;			/* 1..3: the kind of content */
	SceUInt64 size;			/* bytes left to copy */
	int status;			/* an error to report, else 0 */
	paf::string name;
	int progress;			/* in tenths */
	int doneCount;
	int totalCount;
	int remainingTime;
};

/* the copy the background copy service runs */
struct MtpBgCopyTaskInfo {
	int type;
	paf::string path;		/* the folder its contents go to */
};


extern "C" {
int SceMtpClient_0456BF30(MtpClient *self);
int SceMtpClient_0B691312(MtpClient *self, const void *objectData, void *ohfi);
int SceMtpClient_28B9EFE6(MtpClient *self, int ohfi, SceUInt64 offset, SceUInt64 size,
			  int *outHandle, const char *path);
int SceMtpClient_2957D9DA(MtpClient *self, MtpBgCopyTaskInfo *info);
int SceMtpClient_2AC9277A(MtpClient *self, const char *path, void *ohfi);
int SceMtpClient_38241E4E(MtpClient *self, int handle);
int SceMtpClient_3828F8D2(MtpClient *self, const void *list, SceSize count, int *outHandle);
int SceMtpClient_39FD740C(MtpClient *self, int request, int *result, int *status);
int SceMtpClient_402A9AAE(MtpClient *self, const MtpClientNetHost *host, int mode);
int SceMtpClient_406E3F0E(MtpClient *self, void *host);
int SceMtpClient_42ED91E1(MtpClient *self, void *deviceId);
int SceMtpClient_4CFAD42B(MtpClient *self, SceUInt64 ohfi, int destination, int option,
			  int *outHandle, int check);
int SceMtpClient_4FF4AB63(MtpClient *self, void *buf, int request, SceSize size, int option,
			  SceSize *outRead);
int SceMtpClient_513E056C(MtpClient *self, int notification, const MtpBgCopyTaskReq *info);
int SceMtpClient_51AC1C9D(MtpClient *self, int capability, void *value);
int SceMtpClient_55E889EB(MtpStatusObserver *self, void (*onConnect)(bool, const MtpClientStatus *),
			  void (*onStatus)(const MtpClientStatus *));
int SceMtpClient_566A3331(MtpClient *self, SceUInt64 ohfi, void *objectData);
int SceMtpClient_5A91E79A(MtpClient *self, int handle, SceUInt64 *outOhfi);
int SceMtpClient_5D0B186B(MtpClient *self, const char *path, int option, int flags, int *result);
int SceMtpClient_5D58CAC8(MtpClient *self, int ohfi, const char *path, int pathSize,
			  int *outHandle, const char *name, int resume);
int SceMtpClient_618CB42D(MtpClient *self, int *outHandle);
int SceMtpClient_661FE8F7(MtpClient *self, int handle);
int SceMtpClient_6AF22A07(MtpClient *self, int handle);
int SceMtpClient_6C381167(MtpClient *self, SceUInt32 index, MtpClientNetHost *host);
int SceMtpClient_6D71BBD2(MtpClient *self, SceUInt32 *count);
int SceMtpClient_7146806F(MtpClient *self, int handle);
int SceMtpClient_7383EC49(MtpClient *self, int *status);
int SceMtpClient_7B05E3FD(MtpClient *self, int handle, int *count, void *size);
int SceMtpClient_84B9E2B5(MtpClient *self, int handle, void *progress);
int SceMtpClient_8B80B696(MtpClient *self, int handle, int *exist);
int SceMtpClient_8D80C937(MtpClient *self, int handle, int *result0, int *status);
MtpClient *SceMtpClient_90A60690(MtpClient *self);
int SceMtpClient_916AB0C9(MtpClient *self, const char *path, int option, int *result);
int SceMtpClient_916ABAE8(MtpClient *self, SceUInt64 ohfi, int *outHandle);
int SceMtpClient_9C1F2B96(MtpClient *self, int *reset);
int SceMtpClient_9F4CECB6(MtpClient *self);
int SceMtpClient_A1567EB4(MtpClient *self, int ohfi, int thumbnailType, int *outHandle);
int SceMtpClient_AA2F9599(MtpClient *self, const void *handover);
int SceMtpClient_AA493244(MtpClient *self, const char *path, int option, int flags, int *result);
int SceMtpClient_B0C21E0C(MtpClient *self, void *version);
int SceMtpClient_B12F38B8(MtpClient *self, const void *buf, SceSize size, int option);
int SceMtpClient_B33EF208(MtpClient *self, int handle, SceUInt64 *outOhfi);
int SceMtpClient_BE451FA4(MtpClient *self, const void *inBuf, SceSize inSize, int *outHandle);
int SceMtpClient_CE97EADE(MtpClient *self, SceUInt64 ohfi, const void *objectData);
int SceMtpClient_CF20935D(MtpStatusObserver *self, MtpClient *client);
int SceMtpClient_D3DE318D(MtpClient *self, int mode);
int SceMtpClient_D9D5892C(MtpClient *self, const MtpBgCopyTaskReq *req, paf::string *path);
void SceMtpClient_DD5400FF(MtpStatusObserver *self);
int SceMtpClient_E3481E4D(MtpClient *self);
int SceMtpClient_E7ACF409(MtpClient *self);
int SceMtpClient_E8592D2B(MtpClient *self, int handle);
int SceMtpClient_EDE2B35C(MtpClient *self, const char *path, int option, int flags, int *result);
int SceMtpClient_EFC0794A(MtpClient *self, int *started);
int SceMtpClient_F1D7DF6A(MtpClient *self, int request, int *result, int *status);
int SceMtpClient_F7DA2EA7(MtpClient *self, int handle, void *rtc, int *rtcResult);
int SceMtpClient_FDDEF602(MtpClient *self, int ohfi, const char *name, int searchFlags, int *outHandle);
}

/*
 * One SceMtpClient connection shared by the handler's jobs. A call runs as a Begin
 * request and an End request; m_handle is the call under way and m_inProgress says its End
 * is still due. A call that finds the lock taken, or another call under way, returns
 * AVCH BUSY instead of waiting.
 */
class MtpClientManager {
public:
	MtpClientManager();
	~MtpClientManager();

	int Initialize();
	int Finalize();

	int GetNumOfObject(int parentOhfi, int sortType);
	int DeleteObject(int ohfi);
	int CheckSameObjectExist(SceUInt64 ohfi, int *exist);
	int ExportObject(SceUInt64 ohfi, int destination, int option);
	int GetHostStorageSize(int storageId, void *size);
	int ImportObject(int ohfi, const char *path, int pathSize, SceUInt64 *importedOhfi,
			 const char *name);
	int NpDrmGetRtc(const void *inBuf, SceSize inSize, void *rtc, int *rtcResult);
	int PauseExportObject();
	int ResumeExportObject();
	int ResumeImportObject(int ohfi, SceUInt64 offset, SceUInt64 size, const char *path,
			       SceUInt64 *importedOhfi);

	int BeginGetSpecifiedMetadata(int ohfi, const void *list, SceSize count);
	int BeginGetTotalObjectSize(const void *list, SceSize count);
	int BeginReadObject(int ohfi, SceUInt64 offset, SceUInt64 size);
	int BeginGetObjectThumbnail(int ohfi, int thumbnailType);
	int BeginGetObjectMetadata(int parentOhfi, int index, int count, int sortType);
	int CancelExecution();
	int EndGetSpecifiedMetadata();
	int EndGetTotalObjectSize(int *count, void *size);
	int EndReadObject();
	int EndGetObjectThumbnail();
	int EndGetObjectMetadata();
	int RecvData(void *buf, SceSize size, SceSize *received, SceUInt64 *remaining);
	int SetDataPhaseResult(int result);

	int GetHostStatus(MtpClientStatus *status);
	int GetObjectData(SceUInt64 ohfi, void *objectData);
	int FindObjectByPath(const char *path, void *ohfi);
	int AddObjectData(const void *objectData, void *ohfi);
	int UpdateObjectData(SceUInt64 ohfi, const void *objectData);
	int GetContextProgress(void *progress);
	int CheckHostReset(int *reset);
	int GetHostVersion(MtpClientHostVersion *version);
	int GetCurrentInterface(int *ifMode);
	int GetPublicStatus(int *status);
	int GetAssignedHost(MtpClientNetHost *host);
	/* connects to the registered host with this id */
	int ConnectToRegisteredHost(const SceUInt8 *hostId, int option);
	int StartInterface();
	int StopInterface();
	int Handover(const void *handover);
	int GetDeviceId(void *deviceId);
	int MarlinActivate(int request, int *result, int *status);
	int MarlinDeactivate(int request, int *result, int *status);
	int MarlinLicenseMove(const char *path, int option, int flags, int *result);
	int MarlinLicenseCopy(const char *path, int option, int flags, int *result);
	int MarlinLicenseCheck(const char *path, int option, int flags, int *result);
	int MarlinSharedInfoAcq(const char *path, int option, int *result);
	/* the host capability info->m_id names, read into info as its type says (name ours) */
	int GetCapability(HostAvchCapability *info, int contentType);
	int SearchObject(int ohfi, const char *name, int searchFlags, int *result, int *status);
	void RequestCancel();
	int SetStatusCallback(void (*onConnect)(bool, const MtpClientStatus *),
			      void (*onStatus)(const MtpClientStatus *));
	const char *GetErrorString(SceUInt32 error);
	int BeginLargeBuffer();
	int EndLargeBuffer();
	int BgCopyRequestTask(const MtpBgCopyTaskReq *req, paf::string *path);
	int BgCopyEndTask();
	int BgCopyWriteData(const void *buf, SceSize size, int option);
	int BgCopyReadData(void *buf, int request, SceSize size, int option, SceSize *read);
	int BgCopyNotifyTask(int notification, const MtpBgCopyTaskReq *info);
	int BgCopyGetTaskInfo(MtpBgCopyTaskInfo *info);

	MtpClient *m_client;
	paf::thread::Mutex *m_lock;
	int m_handle;			/* the call under way, -1 for none */
	bool m_inProgress;		/* its End request is still due */
	bool m_cancelRequested;		/* cancel it before its End request */
	MtpStatusObserver *m_observer;
};
