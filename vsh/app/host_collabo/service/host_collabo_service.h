/*
 * SceHostCollaboService (vs0:app/NPXS10100/eboot.bin): background AV content
 * copy service bridging SceMtpClient and SceHostAvch (av_content_handler.suprx).
 */
#ifndef HOST_COLLABO_SERVICE_H
#define HOST_COLLABO_SERVICE_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <std/new>
#include <datetime/datetime.h>
#include <file/localfile.h>
#include <job/job.h>
#include <thread/thread.h>
#include <memory/heap_allocator.h>

#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/value.h>
#include <dbutil/collation.h>
#include <dbutil/rowid_result.h>
#include <dbutil/dcn_client.h>
#include <dbutil/collator.h>
#include <content_operation/content_operation.h>
#include <mtp_client/mtp_client_internal.h>

/* SceHostCollaboService error codes */
#define HOST_COLLABO_ERROR_INVALID_STATE	((int)0x80540001)
#define HOST_COLLABO_ERROR_INVALID_ARG		((int)0x80540003)
#define HOST_COLLABO_ERROR_NO_MEMORY		((int)0x80540007)
#define HOST_COLLABO_ERROR_DB_NOT_FOUND		((int)0x80540025)
#define HOST_COLLABO_ERROR_TASK_INIT_FAILED	((int)0x80546600)
#define HOST_COLLABO_ERROR_CANCELED		((int)0x80546620)
#define HOST_COLLABO_ERROR_NO_SPACE		((int)0x80546621)
#define HOST_COLLABO_ERROR_DONE			((int)0x80546622)

#define HOST_AVCH_ERROR_INVALID_TYPE		((int)0x80103407)
#define HOST_AVCH_ERROR_CANCELED		((int)0x8010341C)
#define HOST_AVCH_ERROR_NO_SPACE		((int)0x8010340C)
#define HOST_AVCH_ERROR_DB_NOT_OPEN		((int)0x80103402)
#define HOST_AVCH_ERROR_EMPTY_TITLE		((int)0x80103403)
#define HOST_AVCH_ERROR_INSERT_FAILED		((int)0x80103406)
#define HOST_AVCH_ERROR_VIDEO_LIST_FAILED	((int)0x80103108)

/* Content types shared with MTP BgCopy TLV parameters */
enum HostCollaboContentType {
	HOST_COLLABO_CONTENT_PHOTO = 1,
	HOST_COLLABO_CONTENT_MUSIC = 2,
	HOST_COLLABO_CONTENT_VIDEO = 3,
	HOST_COLLABO_CONTENT_MAX = 4
};

/* AVContent.db selection */
enum AvContentDbType {
	AV_CONTENT_DB_PHOTO = 0,
	AV_CONTENT_DB_MUSIC = 1,
	AV_CONTENT_DB_VIDEO = 2,
	AV_CONTENT_DB_COUNT = 3
};

/* Handler callback status codes */
enum HostAvchHandlerStatus {
	HOST_AVCH_STATUS_OK = 1,
	HOST_AVCH_STATUS_OVERWRITE = 3,
	HOST_AVCH_STATUS_ERROR = 4,
	HOST_AVCH_STATUS_SKIP = 5
};

/* BgCopy event codes from MtpCallbackObserver */
enum HostCollaboBgCopyEvent {
	BGCOPY_EVENT_CANCEL = 1,
	BGCOPY_EVENT_PAUSE = 2
};

/* SceAppMgr / SceAppUtil / SceDbrecoveryUtility C APIs */
struct SceAppMgrAppEvent {
	SceInt32 event;
	SceUID appId;
	SceUInt8 param[56];
};

struct SceAppUtilInitParam {
	SceUInt8 reserved[0x40];
};

struct SceAppUtilBootParam {
	SceUInt8 reserved[0x28];
};

extern "C" {
int sceAppMgrAppDataMount(int id, const char *mountPoint);
int sceAppMgrMmsMount(int id, const char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(SceAppMgrAppEvent *event);
int sceAppMgrGetAppParam(char *param);
int sceAppMgrDestroyAppByAppId(SceUID appId);
int sceAppUtilInit(const SceAppUtilInitParam *initParam, SceAppUtilBootParam *bootParam);
int sceAppUtilShutdown(void);
int sceKernelChangeThreadPriority(SceUID threadId, int priority);
int SceDbrecoveryUtility_4AB1DAA9(int sqliteErr, const char *dbPath, int mode);
}

/* SceMtpClient BgCopy structs and APIs */
struct MtpBgCopyTaskInfo {
	MtpBgCopyTaskInfo() : type(0) {}
	~MtpBgCopyTaskInfo() {}

	int type;
	paf::string path;
};

struct MtpBgCopySetInfo {
	MtpBgCopySetInfo() : status(0), progress(0), copiedCount(0), totalCount(0), remainingTime(0) {}
	~MtpBgCopySetInfo() {}

	int status;
	paf::string path;
	int progress;
	int copiedCount;
	int totalCount;
	int remainingTime;
};

extern "C" {
int SceMtpClient_99E4CEED(MtpClient *self);
int SceMtpClient_8313A28C(MtpClient *self);
MtpClient *SceMtpClient_90A60690(MtpClient *self);
int SceMtpClient_55751AC1(MtpCallbackObserver *self);
int SceMtpClient_8A307D8B(MtpCallbackObserver *self, MtpClient *client);
int SceMtpClient_A513AD28(MtpCallbackObserver *self,
			  void (*cb)(SceUInt32 eventCode, void *userdata), void *userdata);
int SceMtpClient_310B7721(MtpClient *self);
int SceMtpClient_6A9B661B(MtpClient *self, void *buf, SceSize bufSize,
			  int *outSize, int *timeoutUs);
int SceMtpClient_2957D9DA(MtpClient *self, MtpBgCopyTaskInfo *info);
int SceMtpClient_93BF786F(MtpClient *self, const MtpBgCopySetInfo *info);
}

/* SceHostAvch data structures (vs0:vsh/common/av_content_handler.suprx) */
struct HostAvchPropertyValue;

extern "C" {
HostAvchPropertyValue *SceHostAvch_8D82A702(HostAvchPropertyValue *self);
HostAvchPropertyValue *SceHostAvch_08734B08(HostAvchPropertyValue *self,
					    const HostAvchPropertyValue *other);
}

struct HostAvchPropertyValue {
	HostAvchPropertyValue()
	{
		SceHostAvch_8D82A702(this);
	}
	HostAvchPropertyValue(const HostAvchPropertyValue &other)
	{
		SceHostAvch_08734B08(this, &other);
	}
	~HostAvchPropertyValue()
	{
	}

	SceUInt64 intVal;
	paf::datetime::DateTime dateVal;
	paf::string strVal;
	paf::vector<SceUInt8, dbutil::Allocator<SceUInt8> > blobVal;
	int isValid;
	int reserved[2];
};

/* a property of one object, as avchGetPropertyValue gives it */
struct HostAvchObjectProperty {
	HostAvchPropertyValue value;
};

typedef paf::vector<HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue> >
	HostAvchPropertyValueVector;

/* an object's properties; the service sees the list as the vector it is */
class HostAvchPropertyList : public HostAvchPropertyValueVector {
public:
	/* over heap, or the default heap without one */
	explicit HostAvchPropertyList(void *heap)
		: HostAvchPropertyValueVector(dbutil::Allocator<HostAvchPropertyValue>(heap))
	{
	}
};

struct HostAvchPropertyRequest {
	paf::vector<SceUInt32> *folderProps;
	paf::vector<SceUInt32> *itemProps;
};

struct HostAvchObjectHandle {
	SceUInt64 ohfi;
};

struct HostAvchPropertyFilter {
	HostAvchPropertyFilter(int propId) : propertyId(propId) {}
	int propertyId;
	int reserved;
};

struct HostAvchFlags {
	HostAvchFlags(SceUInt32 val) : bits(val) {}
	bool IsUnknownFolder() const { return (bits & 0x20000) != 0; }
	SceUInt32 bits;
};

/* what avchInitialize sets the handler up with (field names as SceHostAvch reads them) */
struct HostAvchInitParam {
	int m_contentType;
	dbutil::Connection *m_connection;	/* a database already open, else NULL */
	bool m_loadSqlite;
	bool m_loadDbutil;
	bool m_loadBxce;
	bool m_useMetagen;
	bool m_loadMtpClient;
	bool m_loadContentOperation;
	bool m_loadNp;
	bool m_removeTempDir;
	bool m_runCleanup;
	void *m_heap;
	SceUInt8 m_settings[0x450];		/* cache, job queue and cleanup settings */
};

struct HostAvchTransferList {
	HostAvchTransferList() : mode(0), reserved(0), hostList(NULL), localList(NULL) {}

	int mode;
	int reserved;
	paf::vector<SceUInt64> *hostList;
	paf::vector<SceUInt64> *localList;
};

struct HostAvchProgressInfo {
	void *userdata;
	paf::vector<SceUInt64> stats;
};

typedef int (*HostAvchProgressCallback)(int event, int arg, HostAvchProgressInfo *info);
typedef int (*HostAvchDoneCallback)(void *userdata);

struct HostAvchCallbackParam {
	HostAvchCallbackParam(HostAvchProgressCallback onProg, void *progArg,
			      HostAvchDoneCallback onDone, void *doneArg)
		: progressCb(onProg), progressArg(progArg), doneCb(onDone), doneArg(doneArg)
	{
	}

	HostAvchProgressCallback progressCb;
	void *progressArg;
	HostAvchDoneCallback doneCb;
	void *doneArg;
};

struct HostAvchFilterCallbackArg {
	int reserved;
	int stage;
	paf::vector<SceUInt32> *propIds;
};

typedef void (*HostAvchFilterFunc)(HostAvchFilterCallbackArg *arg);

struct HostAvchFilterEntry {
	HostAvchFilterFunc func;
	void *userdata;
};

struct HostAvchHandlerInitInfo {
	dbutil::Connection *connection;
};

struct HostAvchFolderPrepareInfo {
	SceUInt64 ohfi;
	int flags;
	SceUInt32 itemCount;
};

struct HostAvchFolderPrepareOption {
	int reserved;
	bool checkDuplicate;
};

struct HostAvchFolderCountInfo {
	paf::vector<SceUInt64> *handles;
};

struct HostAvchFolderLookupInfo {
	SceUInt64 ohfi;
	int isExisting;
	HostAvchPropertyList props;
};

struct HostAvchCopiedItemInfo {
	SceUInt64 ohfi;
	SceUInt64 reserved;
	SceInt64 itemId;
	SceInt64 listId;
};

struct HostAvchDuplicateEntry {
	SceUInt64 ohfi;
	int dupAction;
	int pad;
};

/* a file on the host, read through SceHostAvch (its HostAvchFile) */
class HostAvchFile {
public:
	/* what Open() takes */
	class OpenArg {
	public:
		SceUInt32 m_fileType;
		SceUInt64 m_ohfi;
		SceSize m_readUnitSize;
	};

	virtual ~HostAvchFile();
	virtual int Open(SceUInt64 ohfi);
	virtual int Open(const OpenArg *param);
	virtual int Close();
	virtual bool IsOpened() const;
	virtual bool IsEof() const;
	virtual int Abort();
	virtual int Read(void *buf, SceSize nbyte);
	virtual SceInt64 Seek(SceInt64 offset, int whence);
};

/* Base handler hierarchy matching SceHostAvch ABI */
class HostAvchBaseHandler {
public:
	HostAvchBaseHandler() {}
	virtual ~HostAvchBaseHandler() {}
	virtual int OnBegin(const HostAvchHandlerInitInfo *info,
			    HostAvchPropertyRequest *req) = 0;
	virtual int OnEnd() = 0;
};

class HostAvchFolderHandler : public HostAvchBaseHandler {
public:
	HostAvchFolderHandler() {}
	virtual ~HostAvchFolderHandler() {}
	virtual int OnPrepare(const HostAvchFolderPrepareInfo *info,
			      HostAvchFolderPrepareOption *opt) = 0;
	virtual int OnCountItems(const HostAvchFolderCountInfo *info, int *outCount);
	virtual int OnFindFolder(const HostAvchFolderLookupInfo *info, SceInt64 *outListId) = 0;
	virtual int OnCheckDuplicate(const SceUInt64 *ohfi, ContentOperationEntry *outEntry);
	virtual int OnCreateFolder(const void *info, SceInt64 *outListId) = 0;
	virtual int OnItemCopied(const HostAvchCopiedItemInfo *info, SceInt64 *outItemId) = 0;
};

extern "C" {
void SceHostAvch_6A9AF66A(int mode);
void SceHostAvch_99879AA8(HostAvchInitParam *param);
int SceHostAvch_770334A5(const HostAvchInitParam *param);
int SceHostAvch_34940511(void);
int SceHostAvch_5D28DC20(HostAvchTransferList *list);
int SceHostAvch_303CF92B(SceUInt32 ohfiLo, SceUInt32 ohfiHi);
HostAvchFilterEntry *SceHostAvch_164C49FE(HostAvchFilterEntry *entry,
					  HostAvchFilterFunc func, void *userdata);
int SceHostAvch_2B38AEB4(int stage, const HostAvchFilterEntry *entry);
int SceHostAvch_CCCBF05D(HostAvchFolderHandler *handler);
int SceHostAvch_DEC95982(paf::vector<SceUInt64> list, HostAvchProgressCallback onProg,
			 void *progArg, HostAvchDoneCallback onDone, void *doneArg);
int SceHostAvch_371FDBBF(paf::vector<SceUInt64> list, HostAvchProgressCallback onProg,
			 void *progArg, HostAvchDoneCallback onDone, void *doneArg);
int SceHostAvch_88597E68(void);
int SceHostAvch_3786DEE5(void);
int SceHostAvch_5A669157(HostAvchProgressInfo *info, int propId, HostAvchPropertyValue *out);
int SceHostAvch_602684B6(SceUInt32 ohfiLo, SceUInt32 ohfiHi);
int SceHostAvch_8B39FF4E(const HostAvchPropertyFilter *filter, SceUInt64 ohfi,
			 HostAvchPropertyValue *out);
int SceHostAvch_333341C0(const HostAvchPropertyList *props, int propId,
			 HostAvchPropertyValue *out);
HostAvchFile *SceHostAvch_F9B44AA1(HostAvchFile *mem);
void SceHostAvch_56AF04B6(HostAvchFile::OpenArg *param);
}

/* AVContent.db wrapper & static sort-key helpers (av_content_db.cpp) */
class AvContentDb {
public:
	AvContentDb(int dbType) : m_connection(NULL), m_dbType(dbType), m_isOpen(false) {}
	~AvContentDb() {}

	int CreateConnection();
	int DestroyConnection();
	int Open();
	int Close();
	dbutil::Connection *GetConnection() const { return m_connection; }

private:
	static void OnDbError(void *arg, int sqliteErr);
	int ReportError(int sqliteErr);

	dbutil::Connection *m_connection;
	int m_dbType;
	bool m_isOpen;
	paf::string m_dbPath;
};

int GetFolderSortKeySize(const paf::string &title, SceSize *outSize);
int BuildFolderSortKey(const paf::string &title, SceSize size, void *outBuf);

/* Base and AV copy task (av_copy_task.cpp) */
class HostCollaboTask {
public:
	HostCollaboTask(int contentType, MtpClient *mtpClient);
	virtual ~HostCollaboTask();
	virtual int Initialize();
	virtual int Finalize();
	virtual int Execute() = 0;
	virtual int Pause() = 0;
	virtual int Cancel() = 0;
	virtual int ParseParam(const char *data, int size);

	int SetBgCopyInfo(const MtpBgCopySetInfo *info);
	int GetBgCopyPath(paf::string *outPath);

protected:
	int m_contentType;
	MtpClient *m_mtpClient;
	int m_reserved0;
	int m_reserved1;
	int m_taskId;
};

class AvCopyTask : public HostCollaboTask {
public:
	AvCopyTask(int contentType, MtpClient *mtpClient)
		: HostCollaboTask(contentType, mtpClient),
		  m_db(NULL), m_avchInitialized(false), m_mmsMountId(400),
		  m_errorCode(0), m_progressTickCount(0)
	{
		sce_paf_memset(m_mmsMountPoint, 0, sizeof(m_mmsMountPoint));
		sce_paf_memset(m_appDataMountPoint, 0, sizeof(m_appDataMountPoint));
	}
	virtual ~AvCopyTask() {}
	virtual int Initialize();
	virtual int Finalize();
	virtual int Execute();
	virtual int Pause();
	virtual int Cancel();
	virtual int ParseParam(const char *data, int size);

private:
	int LoadModules();
	void UnloadModules();
	int MountAndOpenDb();
	int CloseDbAndUnmount();
	int InitAvch();
	int TermAvch();
	int UpdateMtpContentsFile(const char *path, SceInt64 newSize);
	int MaybeUpdateMtpContents(SceInt64 newSize);

	static int OnProgress(int event, int arg, HostAvchProgressInfo *info);
	static int OnDone(void *userdata);
	static void OnVideoPropertyFilter(HostAvchFilterCallbackArg *arg);
	static void OnMusicPropertyFilter(HostAvchFilterCallbackArg *arg);
	static void OnPhotoPropertyFilter(HostAvchFilterCallbackArg *arg);

	AvContentDb *m_db;
	bool m_avchInitialized;
	int m_mmsMountId;
	int m_errorCode;
	int m_progressTickCount;
	char m_mmsMountPoint[16];
	char m_appDataMountPoint[16];
	paf::vector<SceUID> m_loadedModules;
};

/* Background copy task worker thread (service_task_thread.cpp) */
class ServiceTaskThread {
public:
	ServiceTaskThread(MtpClient *mtpClient, void *owner);
	virtual ~ServiceTaskThread();

	int SetupTask(const char *paramData, int paramSize);
	int RunTask();
	int CancelTask();
	int PauseTask();
	int Start();
	int Stop();
	bool IsTaskFinished() const { return m_taskFinished; }

private:
	static int ThreadEntry(SceSize args, void *argp);
	static HostCollaboTask *CreateTaskFromParam(const char *paramData, int paramSize,
						    MtpClient *mtpClient);

	SceUID m_threadId;
	MtpClient *m_mtpClient;
	bool m_running;
	bool m_taskFinished;
	void *m_owner;
	HostCollaboTask *m_currentTask;
};

/* Music playlist/folder copy handler (music_copy_handler.cpp) */
class MusicCopyHandler : public HostAvchFolderHandler {
public:
	MusicCopyHandler()
		: m_sortKeyFunc(NULL), m_connection(NULL), m_folderTitle(""),
		  m_existingListId(-1), m_orderIndex(-1)
	{
	}
	virtual ~MusicCopyHandler() {}
	virtual int OnBegin(const HostAvchHandlerInitInfo *info,
			    HostAvchPropertyRequest *req);
	virtual int OnEnd();
	virtual int OnPrepare(const HostAvchFolderPrepareInfo *info,
			      HostAvchFolderPrepareOption *opt);
	virtual int OnCountItems(const HostAvchFolderCountInfo *info, int *outCount);
	virtual int OnFindFolder(const HostAvchFolderLookupInfo *info, SceInt64 *outListId);
	virtual int OnCreateFolder(const void *info, SceInt64 *outListId);
	virtual int OnItemCopied(const HostAvchCopiedItemInfo *info, SceInt64 *outItemId);

private:
	int FindListByTitle(const paf::string &title, SceInt64 *outListId);
	int InsertList(const paf::string &title, SceInt64 *outListId);
	int InsertListItem(SceInt64 listId, SceInt64 itemId, int order);
	int GetMaxOrderIndex(int *outIndex);

	dbutil::SortKeyFunction *m_sortKeyFunc;
	dbutil::Connection *m_connection;
	paf::string m_folderTitle;
	SceInt64 m_existingListId;
	int m_orderIndex;
};

/* Photo album/folder copy handler (photo_copy_handler.cpp) */
class PhotoCopyHandler : public HostAvchFolderHandler {
public:
	struct PendingList {
		PendingList() : listId(0), useExisting(false), pendingCreate(true) {}
		~PendingList() {}

		SceInt64 listId;
		paf::string title;
		bool useExisting;
		bool pendingCreate;
	};

	PhotoCopyHandler();
	virtual ~PhotoCopyHandler() {}
	virtual int OnBegin(const HostAvchHandlerInitInfo *info,
			    HostAvchPropertyRequest *req);
	virtual int OnEnd();
	virtual int OnPrepare(const HostAvchFolderPrepareInfo *info,
			      HostAvchFolderPrepareOption *opt);
	virtual int OnFindFolder(const HostAvchFolderLookupInfo *info, SceInt64 *outListId);
	virtual int OnCheckDuplicate(const SceUInt64 *ohfi, ContentOperationEntry *outEntry);
	virtual int OnCreateFolder(const void *info, SceInt64 *outListId);
	virtual int OnItemCopied(const HostAvchCopiedItemInfo *info, SceInt64 *outItemId);

	void SetDuplicateMode(int mode) { m_duplicateMode = mode; }
	int GetDuplicateMode() const { return m_duplicateMode; }

private:
	static int ReadDuplicateData(const ContentOperationReadParam *param,
				     paf::vector<unsigned char> *outData);
	int InsertPhotoList(const paf::string &title, SceInt64 *outListId);
	bool GetDuplicateAction(SceUInt64 ohfi, int *outAction);
	bool FindDuplicateEntry(SceUInt64 ohfi, unsigned int *outIndex);
	bool IsUnknownFolder();

	ContentOperation *m_contentOp;
	HostAvchPropertyList m_folderProps;
	int m_duplicateMode;
	SceInt64 m_existingListId;
	paf::vector<HostAvchDuplicateEntry> m_dupEntries;
	bool m_hasDupAction;
	int m_dupActionValue;
	PendingList m_pendingList;
	SceUInt64 m_currentOhfi;
	dbutil::Connection *m_connection;
};

/* Video folder copy handler (video_copy_handler.cpp) */
class VideoCopyHandler : public HostAvchFolderHandler {
public:
	VideoCopyHandler();
	virtual ~VideoCopyHandler()
	{
		SceContentOperation_AF89DF37(&m_contentOp);
	}
	virtual int OnBegin(const HostAvchHandlerInitInfo *info,
			    HostAvchPropertyRequest *req);
	virtual int OnEnd();
	virtual int OnPrepare(const HostAvchFolderPrepareInfo *info,
			      HostAvchFolderPrepareOption *opt);
	virtual int OnFindFolder(const HostAvchFolderLookupInfo *info, SceInt64 *outListId);
	virtual int OnCheckDuplicate(const SceUInt64 *ohfi, ContentOperationEntry *outEntry);
	virtual int OnCreateFolder(const void *info, SceInt64 *outListId);
	virtual int OnItemCopied(const HostAvchCopiedItemInfo *info, SceInt64 *outItemId);

	void SetUnknownFolderName(const paf::string &name) { m_unknownFolderName = name; }
	void SetDuplicateMode(int mode) { m_duplicateMode = mode; }

private:
	bool FindVideoListByTitle(dbutil::Connection *conn, paf::string title,
				  SceInt64 *outListId);
	int InsertVideoList(dbutil::Connection *conn, const paf::string &title,
			    SceInt64 *outListId);
	bool HasVideoListItem(dbutil::Connection *conn, SceInt64 itemId, SceInt64 listId);
	void InsertVideoListItem(dbutil::Connection *conn, SceInt64 itemId, SceInt64 listId);
	static int ReadDuplicateData(const ContentOperationReadParam *param,
				     paf::vector<unsigned char> *outData);

	ContentOperation m_contentOp;
	int m_contentOpReserved;
	dbutil::Connection *m_connection;
	bool m_foundExistingList;
	int m_duplicateMode;
	int m_reservedFlag;
	HostAvchPropertyList m_folderProps;
	SceInt64 m_existingListId;
	SceUInt64 m_currentOhfi;
	paf::string m_unknownFolderName;
};

/* Startup / load profiling timers (service_main.cpp) */
class StopWatch {
public:
	StopWatch(const char *name);
	~StopWatch();
	void Start();
	void Stop();
	SceUInt64 GetElapsed() const;
	SceUInt64 Lap();
	SceUInt64 GetTotal() const;

protected:
	const char *m_name;
	SceUInt64 m_startTime;
	SceUInt64 m_endTime;
	SceUInt64 m_lapTime;
};

class LapTimer : public StopWatch {
public:
	LapTimer(const char *name);
	~LapTimer();
	void RecordLap(unsigned int index);
	void PrintSummary();

private:
	SceUInt64 m_laps[10];
};

extern LapTimer g_startupTimer;

/* Default job queue accessor matching SceHostCollaboService helper */
static inline paf::job::JobQueue *GetDefaultJobQueue()
{
	return paf::job::JobQueue::default_queue;
}

/* PAF JobQueue main loop wrapper (service_main.cpp) */
class ServiceMainLoop {
public:
	typedef void (*PollCallback)(void *userdata, ServiceMainLoop *loop);

	ServiceMainLoop(int mainPriority, int jobPriority)
		: m_quitRequested(false), m_pollCallback(NULL), m_pollUserdata(NULL),
		  m_mainPriority(mainPriority), m_jobPriority(jobPriority)
	{
	}
	~ServiceMainLoop() {}

	void RequestQuit() { m_quitRequested = true; }
	void SetPollCallback(PollCallback cb, void *userdata)
	{
		m_pollCallback = cb;
		m_pollUserdata = userdata;
	}
	void ClearPollCallback()
	{
		m_pollCallback = NULL;
		m_pollUserdata = NULL;
	}
	void Run()
	{
		InitJobQueue();
		sceKernelChangeThreadPriority(0, m_mainPriority);
		while (!IsFinished()) {
			Update();
			paf::thread::Sleep(16);
		}
		ExitJobQueue();
	}

private:
	void InitJobQueue()
	{
		paf::job::JobQueue::Option opt;
		opt.numThreads = 1;
		opt.priority = m_jobPriority;
		opt.stackSize = 0x4000;
		paf::job::JobQueue::Init(&opt);
	}
	bool IsFinished() const
	{
		if (!m_quitRequested)
			return false;
		if (paf::job::JobQueue::NumQueues() != 0)
			return false;
		return GetDefaultJobQueue()->NumItems() == 0;
	}
	void Update()
	{
		paf::job::JobQueue::CheckAllQueues();
		if (m_pollCallback != NULL)
			m_pollCallback(m_pollUserdata, this);
	}
	void ExitJobQueue()
	{
		paf::job::JobQueue::Exit();
	}

	bool m_quitRequested;
	PollCallback m_pollCallback;
	void *m_pollUserdata;
	int m_mainPriority;
	int m_jobPriority;
};

/* Service manager singleton (service_manager.cpp) */
class ServiceManager {
public:
	ServiceManager()
		: m_heapAllocator(NULL), m_heapBuffer(NULL), m_state(0),
		  m_mtpClient(NULL), m_taskThread(NULL), m_callbackObserver(NULL)
	{
	}
	~ServiceManager() {}

	static int Create();
	static int Destroy();
	static ServiceManager *GetInstance();

	int IsTaskFinished() const;
	int Initialize();
	int Finalize();

private:
	static void OnBgCopyEvent(SceUInt32 eventCode, void *userdata);
	void SetIdleState() { m_state = 0; }

	paf::memory::HeapAllocator *m_heapAllocator;
	void *m_heapBuffer;
	int m_state;
	MtpClient *m_mtpClient;
	ServiceTaskThread *m_taskThread;
	MtpCallbackObserver *m_callbackObserver;
};

/* Helpers shared by copy handlers */
static inline paf::string Int64ToString(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return paf::string(buf);
}

#endif /* HOST_COLLABO_SERVICE_H */
