#ifndef NEAR_COMMON_H
#define NEAR_COMMON_H

#include <scetypes.h>
#include <np/np_common.h>
#include <std/string>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <thread/thread.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <vsh/app/common/include/ini_file_processor/ini_file_processor.h>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/value.h>
#include <vsh/app/common/src/playlog/playlog_service_ipc_client.h>

#define NEAR_COMMON_ERROR_TYPE_MISMATCH	((int)0x80104502)
#define NEAR_COMMON_ERROR_INVALID_ARG	((int)0x80104503)
#define NEAR_COMMON_ERROR_NULL_CONN	((int)0x80104504)

#define NEAR_MOUNT_ERROR_INVALID_ARG	((int)0x80801000)
#define NEAR_MOUNT_ERROR_NOT_MOUNTED	((int)0x80801004)
#define NEAR_MOUNT_ERROR_ALREADY	((int)0x80800003)

#define NEAR_INI_ERROR_GENERAL		((int)0x80106C02)
#define NEAR_INI_ERROR_OUT_OF_MEMORY	((int)0x80106C05)
#define NEAR_INI_ERROR_INVALID_ARG	((int)0x80106C07)

namespace near_common {

/* Playlog activity level calculation */
float calcPlayLevelFloat(const PlaylogStats *stats, int windowDays);
int calcPlayLevel(const PlaylogStats *stats, int windowDays);

/* NP ID <-> JID conversion and auth ticket manager */
int npIdToJidString(const SceNpId *npId, paf::string *outJid);

class AuthManager {
public:
	AuthManager();
	virtual ~AuthManager();

	int getSelfJid(paf::string *outJid);
	int getTicket(paf::string *outTicket);
	int cancel();

private:
	paf::thread::Mutex m_mutex;
	int m_ticketReqId;
};

/* AppData mount singleton (mount id 103) */
class AppDataMount {
public:
	static AppDataMount *GetInstance();
	static void ReleaseInstance();

	virtual ~AppDataMount();

	int Mount(paf::string *outMountPoint);
	int Umount();
	int GetMountPoint(paf::string *outMountPoint);

private:
	AppDataMount();

	bool m_mounted;
	char m_mountPoint[16];
};

/* Power lock helpers */
int powerLock();
int powerUnlock();

/* dbutil helpers */
paf::vector<dbutil::Value> &appendStringParam(paf::vector<dbutil::Value> &params, const char *str);
paf::vector<dbutil::Value> &appendStringParam(paf::vector<dbutil::Value> &params, const paf::string &str);
void logSql(const paf::string &sql);
void logSqlWithParams(const paf::string &sql, const paf::vector<dbutil::Value> &params);

int getRecordInt(dbutil::RefPtr<dbutil::Record> &record, const char *column, int *outVal);
int getRecordFloat(dbutil::RefPtr<dbutil::Record> &record, const char *column, float *outVal);
int getRecordString(dbutil::RefPtr<dbutil::Record> &record, const char *column, paf::string *outVal);

int beginDbTransaction(dbutil::Connection *conn, int mode);
int endDbTransaction(dbutil::Connection *conn, int err);

/* Playlog wrapper with optional override table */
int getRecentApps(SceUInt32 *count, int sortType, PlaylogTitleId *outTitleIds);
int getPlayStats(const char *titleId, SceUInt32 windowDays, PlaylogStats *outStats);

/* Debug flags singleton */
struct DebugFlags {
	bool debugMode;		/* what IsDebugMode reports */
	bool dummyServer;	/* use dummy giftdata.db server API */
	bool dummyLocation;	/* use dummy giftdata.db location provider */
	bool dummyGift;		/* use dummy gift/package provider */
	bool dummyTitle;	/* use dummy title/icon provider */
	bool dummyDatabase;	/* initialize dummy giftdata.db on startup */
	bool useUx0Dummy;	/* use ux0:data/near/gift instead of host0:near/gift */
	bool allowNearTest;	/* QAF AllowNearTest enabled */

	DebugFlags()
		: allowNearTest(false), useUx0Dummy(false), dummyDatabase(false), dummyTitle(false)
		, dummyGift(false), dummyLocation(false), dummyServer(false), debugMode(false)
	{
	}
	~DebugFlags();

	static DebugFlags *GetInstance();
	bool IsDebugMode();
};

/* Preservation INI file (mirrored backup 0/1 with CHECKSUM/VERSION/BODYSIZE) */
struct IniKeyDef {
	int type;
	const char *key;
	const char *defaultValue;
	int maxLen;
};

struct IniKeySpec {
	int type;
	paf::string key;
	paf::string defaultValue;
	int maxLen;
};

struct IniKeyEntry {
	int type;
	paf::string value;
	int maxLen;
};

class PreservationIniFile {
public:
	PreservationIniFile(const char *fileName);
	virtual ~PreservationIniFile();

	int Initialize(const IniKeyDef *defs, paf::memory::HeapAllocator *heap);
	int Finalize();
	int Load(int *outValidFiles, bool *outRecreated, int *outMissingKeys);
	int GetInt(const char *key, int *outVal);
	int GetBool(const char *key, bool *outVal);
	int GetString(const char *key, paf::string *outVal);

private:
	int disposeLocked();
	int resetToDefaults();
	int buildFilePath(paf::string *outPath, int slot);
	int renameSlot(int srcSlot, int dstSlot);
	int calcBodySize(paf::string *outStr);
	int calcChecksum(paf::string *outStr);
	int writeMetadata(IniFileProcessor *ini);
	int createSlotFile(int slot);
	int removeSlotFile(int slot);
	int flushDirtyKeys();
	int calcFileBodySize(int slot, paf::string *outStr, SceSize *outErrorCount);
	int calcFileChecksum(int slot, paf::string *outStr, SceSize *outErrorCount);
	int selectValidSlot(SceSize *outSlot, int *outValidFiles);
	int loadLocked(int *outValidFiles, bool *outRecreated, int *outMissingKeys);

	static void *allocCallback(SceSize size, void *context);
	static void freeCallback(void *ptr, void *context);

	paf::string m_fileName;
	paf::string m_filePath;
	paf::thread::Mutex m_mutex;
	char *m_checksumBuf;
	char *m_versionBuf;
	char *m_bodySizeBuf;
	paf::map<paf::string, IniKeyEntry> m_defaultMap;
	paf::map<paf::string, IniKeyEntry> m_currentMap;
	paf::list<paf::string> m_dirtyKeys;
	IniConfig m_iniConfig;
	paf::memory::HeapAllocator *m_heap;
	IniAllocatorOps *m_allocOps;
};

class IniFileManager {
public:
	static IniFileManager *s_instance;

	IniFileManager();
	virtual ~IniFileManager();

	virtual int Initialize(paf::memory::HeapAllocator *heap, bool useJobQueue);
	virtual void Finalize();
	virtual void Dispose();
	virtual int EnqueueJob(paf::common::SharedPtr<paf::job::JobItem> &job);
	virtual int CancelJob(paf::common::SharedPtr<paf::job::JobItem> &job);

	static void ReleaseInstance();

	paf::job::JobQueue *m_jobQueue;
	PreservationIniFile *m_systemIni;
	PreservationIniFile *m_settingIni;
};

} /* namespace near_common */

#endif
