/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Shared internal architecture for the legacy Friend List common dialog:
 *   - FriendsImageCacheManager & FriendsCacheImage (paf::cache::CacheImage)
 *   - SceFriendFoFProfileManager & contacts_profile_plugin launcher
 *   - SceFriendStorage & 4 SceFriendStorageJobBase subclasses
 *   - SceFriendPresenceMgr, SceFriendTrophyManager & embedded Trophy/TrophyNet client
 *   - ContactsListPageBase + 5 concrete list page controllers
 *   - FolderDBCellSource, DBCountIterator, DBRowCacheIterator, 8 visualizers & 7 factories
 */
#ifndef FRIENDLIST_DIALOG_COMMON_H
#define FRIENDLIST_DIALOG_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <np/np_common.h>
#include <libhttp.h>
#include <np_friendlist_dialog.h>
#include <plugin.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <thread/thread.h>
#include <job/job.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <memory/heap_allocator.h>
#include <cache/cache_image.h>
#include <cache/cache_manager.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_file_list.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/rowid_result.h>
#include <dbutil/record.h>
#include <dbutil/row_cache.h>
#include <filelist/db_filelist.h>
#include <popup_list_view.h>
#include "friendlist_dialog_plugin.h"

extern "C" {
int sceSysmoduleLoadModuleInternal(SceUInt32 id);
int sceSysmoduleUnloadModuleInternal(SceUInt32 id);
SceUInt32 SceLibKernel_9F793F84(void);
int sceRegMgrGetKeyStr(const char *category, const char *name, char *buf, SceSize size);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *val);
int sceMd5Digest(const void *plain, SceSize len, SceUInt8 digest[16]);
int sceNpCmpNpId(const SceNpId *npId1, const SceNpId *npId2);
int sceAppMgrAppDataMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrGetUserDirPath(int id, char *path, SceSize size);
int SceNpFriendPrivacyLevel_9AB5E611(const void *alloc);
int SceNpFriendPrivacyLevel_553802EA(int *ctxIdOut);
int SceNpFriendPrivacyLevel_0DBE63D7(int ctxId);
int SceNpFriendPrivacyLevel_75AD3F62(int ctxId);
int SceNpFriendPrivacyLevel_0FCF5624(int ctxId, int *levelOut);
int SceNpFriendPrivacyLevel_4FCC8C4F(void);
int SceNpManager_B24FC028(int *value);
int SceNpManager_A775A452(void);
}

void shellRegMgrLogError(int errorCode, int showErrorDialog);

namespace fl_dlg {

/* --- Error codes from Sony's binary --- */
static const SceInt32 kErrDialogState     = static_cast<SceInt32>(0x80100E04u);
static const SceInt32 kErrPluginLoad      = static_cast<SceInt32>(0x80101E03u);
static const SceInt32 kErrListInit        = static_cast<SceInt32>(0x80101C01u);
static const SceInt32 kErrListParam       = static_cast<SceInt32>(0x80101C02u);
static const SceInt32 kErrListBusy        = static_cast<SceInt32>(0x80101C33u);
static const SceInt32 kErrPresenceInit    = static_cast<SceInt32>(0x80101C61u);
static const SceInt32 kErrPresenceTerm    = static_cast<SceInt32>(0x80101C62u);
static const SceInt32 kErrPresenceQueue   = static_cast<SceInt32>(0x80101C70u);
static const SceInt32 kErrPresenceState   = static_cast<SceInt32>(0x80101C71u);
static const SceInt32 kErrPresenceArg     = static_cast<SceInt32>(0x80101C72u);
static const SceInt32 kErrProfileLaunch   = static_cast<SceInt32>(0x80101CA3u);
static const SceInt32 kErrCacheParam      = static_cast<SceInt32>(0x80101CB0u);
static const SceInt32 kErrCacheInit       = static_cast<SceInt32>(0x80101CB1u);
static const SceInt32 kErrCacheMemory     = static_cast<SceInt32>(0x80101CB2u);
static const SceInt32 kErrCacheNotFound   = static_cast<SceInt32>(0x80101CB3u);
static const SceInt32 kErrTrophyResume    = static_cast<SceInt32>(0x80101CB5u);
static const SceInt32 kErrStorageInvalid  = static_cast<SceInt32>(0x80104401u);
static const SceInt32 kErrStorageNotInit  = static_cast<SceInt32>(0x80104402u);
static const SceInt32 kErrStorageAlloc    = static_cast<SceInt32>(0x80104403u);
static const SceInt32 kErrStorageNotFound = static_cast<SceInt32>(0x80104404u);
static const SceInt32 kErrStorageNoPath   = static_cast<SceInt32>(0x80104405u);
static const SceInt32 kErrStorageOpen     = static_cast<SceInt32>(0x80104406u);
static const SceInt32 kErrStorageBusy     = static_cast<SceInt32>(0x80104407u);
static const SceInt32 kErrHistoryEmpty    = static_cast<SceInt32>(0x80A718CCu);
static const SceInt32 kErrCacheBusy       = static_cast<SceInt32>(0x80AF5404u);
static const SceInt32 kErrCacheDecode     = static_cast<SceInt32>(0x80AF5405u);
static const SceInt32 kErrCacheIo         = static_cast<SceInt32>(0x80AF5406u);
static const SceInt32 kErrCacheTimeout    = static_cast<SceInt32>(0x80AF5408u);
static const SceInt32 kErrCacheAbort      = static_cast<SceInt32>(0x80AF5409u);
static const SceInt32 kErrCacheLimit      = static_cast<SceInt32>(0x80AF542Fu);
static const SceInt32 kErrListOverlay     = static_cast<SceInt32>(0x80EBA3B7u);
static const SceInt32 kErrDialogAbortCode = static_cast<SceInt32>(0x80F87C88u);

/* --- Friend / player record stored in contacts_storage DB --- */
struct FriendRecord {
	paf::string onlineId;
	SceNpId npId;
	SceInt32 playerType;
	SceInt32 onlineStatus;
	SceInt32 platformType;
	SceInt32 trophyLevel;
	SceInt32 trophyProgress;
	SceInt32 plusFlag;
	SceUInt32 panelColor;
	SceInt32 sortIndex;
	paf::string avatarUrl;
	paf::string panelUrl;
	paf::string currentGameTitle;
	paf::string currentGameTitleId;
	paf::string currentGameCommId;
	paf::string gamePresenceStatus;
	paf::string inGameStatusComment;
	paf::string systemPartyRoomName;
	SceInt32 systemPartyRoomStatus;
	SceInt32 systemPartyRoomType;
	paf::string message;
	paf::string receivedDate;
	paf::string updateTime;
	SceInt32 bronze;
	SceInt32 silver;
	SceInt32 gold;
	SceInt32 platinum;

	FriendRecord()
		: playerType(0),
		  onlineStatus(0),
		  platformType(0),
		  trophyLevel(0),
		  trophyProgress(0),
		  plusFlag(0),
		  panelColor(0xFF808080u),
		  sortIndex(0),
		  systemPartyRoomStatus(0),
		  systemPartyRoomType(0),
		  bronze(0),
		  silver(0),
		  gold(0),
		  platinum(0)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
	}
};

struct HistoryLogRecord {
	SceInt64 logId;
	paf::string onlineId;
	SceNpId npId;
	paf::string titleId;
	paf::string shortTitleName;
	paf::string longTitleName;
	paf::string dateStr;
	paf::string description;
	paf::string otherAvatarUrl;
	paf::string otherPlateUrl;
	SceUInt32 otherColor;
	SceInt32 otherPlus;
	bool isCache;

	HistoryLogRecord()
		: logId(0),
		  otherColor(0xFF808080u),
		  otherPlus(0),
		  isCache(false)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
	}
};

/* --- contacts_list_plugin interface (0x81000a96 / 0x8100244e..0x8100262e) --- */
struct ContactsListParam {
	ContactsListParam()
		: reserved(0), type(0), mode(0)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
		listType = 0;
		selected = NULL;
		reservedA = 0;
		reservedB = 0;
		bgPlane = NULL;
		reservedC = 0;
	}

	SceInt64 reserved;
	paf::string title;
	SceInt32 type;
	SceInt32 mode;
	SceNpId npId;
	SceInt32 listType;
	void (*selected)(SceInt32 result, SceInt32 status, const SceNpId *npId);
	SceInt32 reservedA;
	SceInt32 reservedB;
	paf::ui::Widget *bgPlane;
	SceInt32 reservedC;
};
typedef char ContactsListParamSize[sizeof(ContactsListParam) == 88 ? 1 : -1];

struct ContactsListInterface {
	void (*open)(ContactsListParam *param);
};

/* --- Image cache manager (fl_image_cache.cpp, 0x81000dd0..0x8100244e) --- */
class FriendsImageCacheManager {
public:
	FriendsImageCacheManager(paf::memory::HeapAllocator *instantHeap,
				 paf::memory::HeapAllocator *longlifeHeap,
				 paf::memory::HeapAllocator *instanceHeap,
				 paf::graph::SurfacePool *pool);
	~FriendsImageCacheManager();

	static SceInt32 Initialize(paf::memory::HeapAllocator *instantHeap,
				   paf::memory::HeapAllocator *longlifeHeap,
				   paf::memory::HeapAllocator *instanceHeap,
				   paf::graph::SurfacePool *pool);
	static SceInt32 Terminate();
	static inline __attribute__((always_inline)) FriendsImageCacheManager *GetInstance()
	{
		return s_instance;
	}
	static paf::cache::CacheManager *GetCacheManager();
	static void OnJobFinish(int32_t result, const paf::string &path, void *userdata);

	SceInt32 CreateCache(const paf::string &path,
			     paf::intrusive_ptr<paf::cache::CacheImageInterface> &ptr,
			     const paf::cache::CacheImage::Option *option);
	SceInt32 CancelCache(const paf::string &path);

	static FriendsImageCacheManager *s_instance;

	paf::cache::CacheManager *m_cacheManager;
	paf::memory::HeapAllocator *m_instantHeap;
	paf::memory::HeapAllocator *m_longlifeHeap;
	paf::memory::HeapAllocator *m_instanceHeap;
	paf::graph::SurfacePool *m_surfacePool;
};
typedef char FriendsImageCacheManagerSize[sizeof(FriendsImageCacheManager) == 20 ? 1 : -1];

/* --- FoF profile & contacts_profile_plugin bridge (fl_profile_mgr.cpp) --- */
class ProfilePluginLauncher {
public:
	ProfilePluginLauncher();
	~ProfilePluginLauncher();

	SceInt32 LaunchAction(const char *action, const SceNpId *targetNpId);
	SceInt32 ShowLocal(const SceNpId *npId);
	SceInt32 RequestFriend(const SceNpId *npId);
	SceInt32 AcceptFriend(const SceNpId *npId);
	SceInt32 ShowMe(const SceNpId *npId);
	SceInt32 OpenMessage(const SceNpId *npId);
	SceInt32 RemoveFriend(const SceNpId *npId);

private:
	paf::string m_lastPlugin;
	paf::string m_lastAction;
};

class SceFriendFoFProfileManager {
public:
	SceFriendFoFProfileManager();
	~SceFriendFoFProfileManager();

	SceInt32 Initialize(const char *titleId);
	void Terminate();
	SceInt32 EnqueueProfileFetch(const SceNpId &npId);
	SceInt32 SetMode(const char *execMode, bool execAuto);
	SceInt32 GetActiveListTarget(SceInt32 tabIndex, paf::string &outTableName,
				     paf::string &outListName);
	const char *GetManagerName() const { return m_managerName.c_str(); }
	ProfilePluginLauncher &GetLauncher() { return m_launcher; }

private:
	paf::thread::Mutex m_dataLock;
	paf::job::JobQueue *m_profileQueue;
	paf::job::JobQueue *m_listQueue;
	paf::string m_managerName;
	paf::string m_titleId;
	paf::string m_execMode;
	bool m_execAuto;
	bool m_inited;
	ProfilePluginLauncher m_launcher;
};

/* --- Environment, mount & clock helpers (fl_presence_trophy.cpp, 0x8102acf4..0x8102b2f0) --- */
typedef void (*ClockJumpCallback)(SceInt32 event, void *userdata);

SceInt32 OpenFriendsStorageDb(const char *dbPath);
SceInt32 CloseFriendsStorageDb();
SceInt32 GetFriendsStorageDbConnId(SceInt32 *outConnId);
SceInt32 InitFriendsSystem();
SceInt32 TermFriendsSystem();
void ReplaceNewlinesWithSpaces(paf::wstring &text);
paf::wstring FormatRfc3339LocalTime(paf::Plugin *plugin, const char *rfc3339);
bool IsAccountSignedIn();
SceInt32 RefreshAccountSignedIn();
SceInt32 IsNpOnline();
SceInt32 GetRegMgrKeyString(const char *category, const char *name, paf::string &outStr);
SceInt32 RegisterClockJumpCallback(ClockJumpCallback callback, void *userdata);
void UnregisterClockJumpCallback(ClockJumpCallback callback, void *userdata);
SceInt32 InitFriendsDcnClient();
SceInt32 TermFriendsDcnClient();
SceInt32 MountFriendsDbPath(paf::string &outDbPath);
void UnmountFriendsDbPath();
SceInt32 GetFriendsDbMountPoint(paf::string &outMountPoint);

/* contacts_list_plugin lifecycle callbacks (fl_profile_mgr.cpp, 0x8100244e..0x8100262e) */
void ContactsListPluginInit(paf::Plugin *plugin);
void ContactsListPluginStart(paf::Plugin *plugin);
void ContactsListPluginStop(paf::Plugin *plugin);
void ContactsListPluginExit(paf::Plugin *plugin);

class SceFriendPresenceMgr {
public:
	SceFriendPresenceMgr();
	~SceFriendPresenceMgr();

	SceInt32 Initialize();
	void Terminate();
	SceInt32 EnqueueOnlineStatus(const SceNpId &npId, SceInt32 status);
	SceInt32 EnqueueGamePresenceDetail(const SceNpId &npId, const char *title,
					   const char *titleId, const char *statusText);
	SceInt32 EnqueuePartyPresence(const SceNpId &npId, const char *roomName,
				      SceInt32 roomStatus, SceInt32 roomType);
	void FlushQueues();
	const char *GetManagerName() const { return m_mgrName.c_str(); }

private:
	paf::thread::Mutex m_onlineLock;
	paf::thread::Mutex m_gameLock;
	paf::thread::Mutex m_partyLock;
	paf::job::JobQueue *m_onlineQueue;
	paf::job::JobQueue *m_gameQueue;
	paf::job::JobQueue *m_partyQueue;
	paf::string m_mgrName;
	SceUInt64 m_lastUpdateTime;
	bool m_inited;
};

class SceFriendTrophyManager {
public:
	SceFriendTrophyManager();
	~SceFriendTrophyManager();

	SceInt32 Initialize();
	void Terminate();
	SceInt32 RequestMeTrophyInfo();
	SceInt32 RequestFriendTrophyInfo(const SceNpId &npId);
	SceInt32 NotifyResume();

private:
	paf::thread::Mutex m_mgrLock;
	paf::thread::Mutex m_resumeLock;
	paf::job::JobQueue *m_trophyQueue;
	FriendRecord m_meInfo;
	SceInt32 m_netCtxId;
	bool m_npEnvValid;
	bool m_inited;
};

/* Embedded SceNpTrophy + SceNpTrophyNet client (fl_trophy_client.cpp) */
SceInt32 TrophyClientInit(const void *opt);
SceInt32 TrophyClientTerm();
SceInt32 TrophyNetInit(const void *opt);
SceInt32 TrophyNetTerm();
SceInt32 TrophyNetCreateContext(SceInt32 *outCtxId);
SceInt32 TrophyNetDestroyContext(SceInt32 ctxId);
SceInt32 TrophyNetCreateHandle(SceInt32 *outHandleId);
SceInt32 TrophyNetDestroyHandle(SceInt32 handleId);
SceInt32 TrophyNetAbortHandle(SceInt32 handleId);
SceInt32 TrophyNetGetMultiUserInfo(SceInt32 ctxId, SceInt32 handleId, const SceNpId *npId,
				   SceInt32 *outLevel, SceInt32 *outProgress);
SceInt32 TrophyNetCheckNpEnv(bool *outValid);

paf::wstring FormatFriendTimestamp(SceInt32 month, SceInt32 day,
				   SceInt32 hour, SceInt32 minute);
paf::wstring FormatSignedCount(SceInt64 count);

/* --- Friend storage DB layer & 4 job subclasses (fl_storage.cpp) --- */
class SceFriendStorage;

class SceFriendStorageJobBase : public paf::job::JobItem {
public:
	SceFriendStorageJobBase(SceFriendStorage *storage, const char *jobName);
	virtual ~SceFriendStorageJobBase();

	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual SceInt32 InsertRow(dbutil::Connection *conn) = 0;
	virtual SceInt32 UpdateRow(dbutil::Connection *conn) = 0;

protected:
	SceFriendStorage *m_storage;
	bool m_isUpdate;
};

class SceFriendStorage {
public:
	SceFriendStorage();
	~SceFriendStorage();

	static paf::string GetDefaultFriendsDbPath();

	SceInt32 Open(const char *dbPath);
	void Close();
	bool IsOpened() const { return m_opened; }
	dbutil::Connection *GetConnection() const { return m_conn; }
	const paf::string &GetDbPath() const { return m_dbPath; }

	SceInt32 UpsertPlayer(const FriendRecord &rec);
	SceInt32 UpdatePresence(const char *onlineId, SceInt32 status,
				const char *gameTitle, const char *gameTitleId);
	SceInt32 UpdatePartyPresence(const char *onlineId, SceInt32 status,
				     const char *roomName, SceInt32 roomStatus,
				     SceInt32 roomType);
	SceInt32 UpdateTrophy(const char *onlineId, SceInt32 level, SceInt32 progress,
			      SceInt32 bronze, SceInt32 silver, SceInt32 gold, SceInt32 platinum);
	SceInt32 InsertFriendReqMsg(const char *onlineId, const char *msg, const char *recvDate);
	SceInt32 QuerySingleColumn(const char *tableName, const char *colName,
				   const char *keyCol, SceInt64 keyId, paf::string &outVal);
	SceInt32 DeleteByOnlineId(const char *tableName, const char *onlineId);
	SceInt32 FindRowId(const char *tableName, const char *keyCol, const char *keyVal,
			   SceInt64 *outRowId);
	SceInt32 FindLatestRowIdById(const char *tableName, const char *keyCol, SceInt64 keyId,
				     const char *orderCol, SceInt64 *outRowId);
	SceInt32 ClearHistory();
	SceInt32 QueryPlayers(const char *tableName, const char *whereClause,
			      const char *orderBy, paf::vector<FriendRecord> &out);
	SceInt32 QueryHistory(const char *whereClause, paf::vector<HistoryLogRecord> &out);
	SceInt32 EnqueueStorageJob(paf::job::JobItem *job, bool lowPriority);
	SceInt32 EnqueuePlayersSync(const FriendRecord &rec, bool isUpdate);
	SceInt32 EnqueuePresenceSync(const FriendRecord &rec, bool isUpdate);
	SceInt32 EnqueuePartySync(const FriendRecord &rec, bool isUpdate);
	SceInt32 EnqueueDeletePresence(const char *onlineId);

private:
	paf::thread::Mutex m_mutex;
	paf::job::JobQueue *m_jobQueue;
	paf::job::JobQueue *m_jobQueueLower;
	dbutil::Connection *m_conn;
	paf::string m_dbPath;
	bool m_opened;
};

/* --- Real Sony FileList iterators, cell source, visualizers & factories (fl_visualizers.cpp) --- */
class FolderDBCellSource : public filelist::DBCellSource {
public:
	static const char *TypeName();

	FolderDBCellSource(paf::common::SharedPtr<filelist::DBVisualizerFactory> factory,
			   const paf::string &sql, const paf::string &dbPath, SceInt32 openFlags);
	virtual ~FolderDBCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
};

class DBRowCacheIterator : public filelist::DBResultIterator {
public:
	static const char *TypeName();

	DBRowCacheIterator(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
			   const paf::string &sql, const paf::string &countSql, SceInt32 pageSize);
	virtual ~DBRowCacheIterator();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<filelist::DBConnectionHolder> GetConnectionHolder();
	virtual SceInt32 GetCount();
	virtual SceInt64 GetID(SceInt32 index);
	virtual SceInt32 FindIndex(SceInt64 id);
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordById(
		SceInt64 id, const paf::string &columns, void *heap);
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordByIndex(
		SceInt32 index, const paf::string &columns, void *heap);
	virtual bool IsChanged();
	virtual bool IsDraggable();
	virtual void MoveItem(SceInt32 from, SceInt32 to);
	virtual void Refresh(filelist::DBSyncController *controller);

private:
	static paf::thread::RMutex s_dcnMutex;
	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	dbutil::RowCache *m_rowCache;
	paf::thread::Mutex m_lock;
	paf::string m_sql;
};

class DBRowCacheIteratorFactory : public filelist::DBIteratorFactory {
public:
	static const char *TypeName();

	DBRowCacheIteratorFactory(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
				  const paf::string &sql, const paf::string &countSql,
				  SceInt32 pageSize);
	virtual ~DBRowCacheIteratorFactory();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<filelist::DBResultIterator> CreateIterator();

private:
	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	paf::string m_sql;
	paf::string m_countSql;
	SceInt32 m_pageSize;
};

/* Concrete Sony visualizer factories */
class MeVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	explicit MeVisualizerFactory(paf::Plugin *plugin) : m_plugin(plugin) {}
	virtual ~MeVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index);
	virtual paf::math::v4 GetCellSize(void);

private:
	paf::Plugin *m_plugin;
};

class SubscribedFolderVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit SubscribedFolderVisualizerFactory(paf::Plugin *plugin)
		: m_plugin(plugin), m_notified(false) {}
	virtual ~SubscribedFolderVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
	bool m_notified;
};

class FriendDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	FriendDBVisualizerFactory(paf::Plugin *plugin, SceInt32 mode)
		: m_plugin(plugin), m_mode(mode) {}
	virtual ~FriendDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
	SceInt32 m_mode;
};

class HistoryMeDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit HistoryMeDBVisualizerFactory(paf::Plugin *plugin) : m_plugin(plugin) {}
	virtual ~HistoryMeDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

class HistoryFriendDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit HistoryFriendDBVisualizerFactory(paf::Plugin *plugin) : m_plugin(plugin) {}
	virtual ~HistoryFriendDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

class SubscribedDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit SubscribedDBVisualizerFactory(paf::Plugin *plugin) : m_plugin(plugin) {}
	virtual ~SubscribedDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

class BlockedDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit BlockedDBVisualizerFactory(paf::Plugin *plugin) : m_plugin(plugin) {}
	virtual ~BlockedDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

/* --- Contacts list pages & view controller (fl_list_pages.cpp) --- */
class ContactsListPageBase {
public:
	ContactsListPageBase(paf::Plugin *plugin, paf::Plugin *contactsPlugin,
			     const char *pageName);
	virtual ~ContactsListPageBase();

	virtual SceInt32 SetupList() = 0;
	virtual void OnClose();
	virtual void SetVisible(bool visible);
	virtual void Refresh();
	virtual void OnActivated();
	virtual void OnDeactivated();

protected:
	paf::ui::Widget *FindFileListWidget();

	paf::Plugin *m_plugin;
	paf::Plugin *m_contactsPlugin;
	paf::string m_pageName;
	paf::intrusive_ptr<filelist::BasicSegmentSource> m_segmentSource;
	paf::intrusive_ptr<filelist::DBCellSource> m_cellSource;
	bool m_visible;
};

class FriendListViewController {
public:
	FriendListViewController();
	~FriendListViewController();

	SceInt32 Initialize(paf::Plugin *plugin, paf::Plugin *contactsPlugin,
			    const SceNpFriendListDialogParam *param);
	void Terminate();
	void RefreshActiveTab(SceInt32 tabIndex);
	SceInt32 OnItemSelected(const SceNpId &npId);
	void RequestClearHistory();
	void RequestCheckNewSubscribed();
	paf::string BuildExclusionFilter(const paf::vector<paf::string> &excludedIds) const;
	paf::string BuildSortOrderClause(SceInt32 tabIndex) const;
	paf::string BuildContactsListQuery(SceInt32 tabIndex, bool countOnly,
					   const paf::string &exclusionClause) const;

	SceInt32 GetSelectedCount() const { return static_cast<SceInt32>(m_selectedIds.size()); }
	const paf::vector<SceNpId> &GetSelectedIds() const { return m_selectedIds; }

private:
	paf::Plugin *m_plugin;
	paf::Plugin *m_contactsPlugin;
	SceNpFriendListDialogParam m_param;
	paf::vector<SceNpId> m_selectedIds;
	ContactsListPageBase *m_pages[5];
	SceInt32 m_activeTab;
	bool m_inited;
};

/* Global subsystem accessors */
extern SceFriendFoFProfileManager *g_profileMgr;
extern SceFriendPresenceMgr *g_presenceMgr;
extern SceFriendTrophyManager *g_trophyMgr;
extern SceFriendStorage *g_storage;
extern FriendListViewController *g_viewCtrl;

static inline __attribute__((always_inline)) SceFriendFoFProfileManager *GetProfileMgr()
{
	return g_profileMgr;
}
static inline __attribute__((always_inline)) SceFriendPresenceMgr *GetPresenceMgr()
{
	return g_presenceMgr;
}
static inline __attribute__((always_inline)) SceFriendTrophyManager *GetTrophyMgr()
{
	return g_trophyMgr;
}
static inline __attribute__((always_inline)) SceFriendStorage *GetStorage()
{
	return g_storage;
}

} /* namespace fl_dlg */

#endif /* FRIENDLIST_DIALOG_COMMON_H */
