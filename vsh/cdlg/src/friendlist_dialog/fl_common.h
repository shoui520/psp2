/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Shared internal architecture for the legacy Friend List common dialog:
 *   - FriendsImageCacheManager (paf::cache::CacheImage + MD5 disk cache)
 *   - SceFriendFoFProfileManager & contacts_profile_plugin actions
 *   - SceFriendStorage (dbutil / SQLite tables for players/presence/trophy/history)
 *   - SceFriendPresenceMgr & SceFriendTrophyManager
 *   - List page controllers & 8 FileList DB visualizers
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
#include <thread/thread.h>
#include <job/job.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <popup_list.h>
#include "friendlist_dialog_plugin.h"

extern "C" {
int sceSysmoduleLoadModuleInternal(SceUInt32 id);
int sceSysmoduleUnloadModuleInternal(SceUInt32 id);
SceUInt32 SceLibKernel_9F793F84(void);
int sceRegMgrGetKeyStr(const char *category, const char *name, char *buf, SceSize size);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *val);
int sceMd5Digest(const void *plain, SceSize len, SceUInt8 digest[16]);
int sceNpCmpNpId(const SceNpId *npId1, const SceNpId *npId2);
int SceNpFriendPrivacyLevel_9AB5E611(const void *alloc);
int SceNpFriendPrivacyLevel_553802EA(int *ctxIdOut);
int SceNpFriendPrivacyLevel_0DBE63D7(int ctxId);
int SceNpFriendPrivacyLevel_75AD3F62(int ctxId);
int SceNpFriendPrivacyLevel_0FCF5624(int ctxId, int *levelOut);
int SceNpFriendPrivacyLevel_4FCC8C4F(void);
}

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

/* --- Image cache manager (fl_image_cache.cpp) --- */
class FriendsImageCacheManager {
public:
	FriendsImageCacheManager();
	~FriendsImageCacheManager();

	SceInt32 Initialize(paf::graph::SurfacePool *pool, const char *cacheRootDir);
	void Terminate();
	SceInt32 BuildCacheFilePath(const char *url, paf::string &outPath);
	SceInt32 RequestImage(const char *url, paf::intrusive_ptr<paf::graph::Surface> *outSurf);
	void ClearMemoryCache();

private:
	paf::thread::Mutex m_lock;
	paf::graph::SurfacePool *m_pool;
	paf::string m_cacheDir;
	paf::map<paf::string, paf::intrusive_ptr<paf::graph::Surface> > m_cache;
	bool m_inited;
};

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
	ProfilePluginLauncher &GetLauncher() { return m_launcher; }

private:
	paf::thread::Mutex m_dataLock;
	paf::job::JobQueue *m_profileQueue;
	paf::job::JobQueue *m_listQueue;
	paf::string m_titleId;
	paf::string m_execMode;
	bool m_execAuto;
	bool m_inited;
	ProfilePluginLauncher m_launcher;
};

/* --- Presence & Trophy managers (fl_presence_trophy.cpp) --- */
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

private:
	paf::thread::Mutex m_onlineLock;
	paf::thread::Mutex m_gameLock;
	paf::thread::Mutex m_partyLock;
	paf::job::JobQueue *m_onlineQueue;
	paf::job::JobQueue *m_gameQueue;
	paf::job::JobQueue *m_partyQueue;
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
	bool m_inited;
};

paf::wstring FormatFriendTimestamp(SceInt32 month, SceInt32 day,
				   SceInt32 hour, SceInt32 minute);
paf::wstring FormatSignedCount(SceInt64 count);

/* --- Friend storage DB layer (fl_storage.cpp) --- */
class SceFriendStorage {
public:
	SceFriendStorage();
	~SceFriendStorage();

	SceInt32 Open(const char *dbPath);
	void Close();
	bool IsOpened() const { return m_opened; }

	SceInt32 UpsertPlayer(const FriendRecord &rec);
	SceInt32 UpdatePresence(const char *onlineId, SceInt32 status,
				const char *gameTitle, const char *gameTitleId);
	SceInt32 UpdateTrophy(const char *onlineId, SceInt32 level, SceInt32 progress,
			      SceInt32 bronze, SceInt32 silver, SceInt32 gold, SceInt32 platinum);
	SceInt32 DeleteByOnlineId(const char *tableName, const char *onlineId);
	SceInt32 FindRowId(const char *tableName, const char *keyCol, const char *keyVal,
			   SceInt64 *outRowId);
	SceInt32 ClearHistory();
	SceInt32 QueryPlayers(const char *tableName, const char *whereClause,
			      const char *orderBy, paf::vector<FriendRecord> &out);
	SceInt32 QueryHistory(const char *whereClause, paf::vector<HistoryLogRecord> &out);
	SceInt32 EnqueueStorageJob(paf::job::JobItem *job, bool lowPriority);

private:
	paf::thread::Mutex m_mutex;
	paf::job::JobQueue *m_jobQueue;
	paf::job::JobQueue *m_jobQueueLower;
	dbutil::Connection *m_conn;
	paf::string m_dbPath;
	bool m_opened;
};

/* --- List pages controller & visualizers (fl_list_pages.cpp, fl_visualizers.cpp) --- */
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

	SceInt32 GetSelectedCount() const { return static_cast<SceInt32>(m_selectedIds.size()); }
	const paf::vector<SceNpId> &GetSelectedIds() const { return m_selectedIds; }

private:
	paf::Plugin *m_plugin;
	paf::Plugin *m_contactsPlugin;
	SceNpFriendListDialogParam m_param;
	paf::vector<SceNpId> m_selectedIds;
	SceInt32 m_activeTab;
	bool m_inited;
};

/* Visualizers registry helper (fl_visualizers.cpp) */
class FriendVisualizerRegistry {
public:
	FriendVisualizerRegistry();
	~FriendVisualizerRegistry();

	SceInt32 RegisterAll(paf::Plugin *contactsPlugin, SceFriendStorage *storage,
			     FriendsImageCacheManager *cache);
	void UnregisterAll();
	void BindRow(const char *visualizerName, paf::ui::Widget *rowWidget,
		     const FriendRecord &rec);
	SceInt32 BindHistoryRow(const char *visualizerName, paf::ui::Widget *rowWidget,
				const HistoryLogRecord &rec);
	void BindFolderRow(paf::ui::Widget *rowWidget, SceInt64 count);
	void BindMeRow(paf::ui::Widget *rowWidget, const FriendRecord &me);

private:
	paf::Plugin *m_plugin;
	SceFriendStorage *m_storage;
	FriendsImageCacheManager *m_cache;
	bool m_registered;
};

/* Global subsystem accessors owned by SceFriendListDialogCtrl */
FriendsImageCacheManager *GetImageCache();
SceFriendFoFProfileManager *GetProfileMgr();
SceFriendPresenceMgr *GetPresenceMgr();
SceFriendTrophyManager *GetTrophyMgr();
SceFriendStorage *GetStorage();
FriendListViewController *GetViewController();
FriendVisualizerRegistry *GetVisualizerRegistry();

} /* namespace fl_dlg */

#endif /* FRIENDLIST_DIALOG_COMMON_H */
