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
#include <std/stdio.h>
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
#include <inputdevice/inputdevice.h>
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
int SceNpManager_8D7981D4(void);
int SceNpManager_82DA7CFD(int ctxId, SceNpId *npId);
int SceNpManager_80036A44(int ctxId);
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

/* --- Selection result & transition structs (0x81002692..0x810042da) --- */
struct SelectionEntry {
	SceInt32 status;
	SceNpId npId;
};
typedef char SelectionEntrySize[sizeof(SelectionEntry) == 40 ? 1 : -1];

struct SelectionResult {
	SelectionResult()
		: type(0), maxNum(0), count(0), entries(NULL) {}

	SceInt32 type;
	SceInt32 maxNum;
	SceUInt32 count;
	SelectionEntry *entries;
};
typedef char SelectionResultSize[sizeof(SelectionResult) == 16 ? 1 : -1];

struct ProfileTransitionParam {
	virtual ~ProfileTransitionParam() {}

	SceNpId npId;
	char pluginName[24];
	char actionName[16];
	char reserved[32];
	SceInt32 optionFlags;
	SceInt32 transitionMode;
};
typedef char ProfileTransitionParamSize[sizeof(ProfileTransitionParam) == 120 ? 1 : -1];

struct FriendProfileDbRecord {
	SceNpId npId;
	paf::string avatarUrl;
	paf::string panelUrl;
	bool isPlus;
	SceUInt64 panelColor;
};
typedef char FriendProfileDbRecordSize[sizeof(FriendProfileDbRecord) == 72 ? 1 : -1];

/* --- contacts_list_plugin interface (0x81000a96 / 0x8100244e..0x81002876) --- */
typedef void (*ContactsListResultCb)(SceInt32 result, SceInt32 status,
				     const SelectionResult *selResult, void *userdata);

struct ContactsListParam {
	ContactsListParam()
		: reserved(0), type(0), mode(0)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
		listType = 0;
		selected = NULL;
		reservedA = 0;
		userdata = NULL;
		bgPlane = NULL;
		selectionResult = NULL;
	}

	SceInt64 reserved;
	paf::string title;
	SceInt32 type;
	SceInt32 mode;
	SceNpId npId;
	SceInt32 listType;
	void (*selected)(SceInt32 result, SceInt32 status, const SceNpId *npId);
	SceInt32 reservedA;
	void *userdata;
	paf::ui::Widget *bgPlane;
	SelectionResult *selectionResult;
};
typedef char ContactsListParamSize[sizeof(ContactsListParam) == 88 ? 1 : -1];

struct ContactsListInterface {
	SceInt32 (*open)(ContactsListParam *param);
	SceInt32 (*onEvent)(SceInt32 event);
	SceInt32 (*close)(void);
	SceInt32 (*openFromTransition)(const ProfileTransitionParam *param);
	void (*updateState)(SceInt32 state, void *data);
	SceInt32 (*notifyAction)(const char *action);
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

/* --- SceFriendFoFProfileManager, SceFriendListData, FriendListJobQueue,
 *     ProfilePluginLauncher & ContactsPageManager (fl_profile_mgr.cpp) --- */
struct FriendListDataEntry {
	FriendListDataEntry();
	~FriendListDataEntry();
	void SetNpId(const SceNpId *npId);

	SceInt32 index;
	SceInt32 status;
	SceNpId npId;
};
typedef char FriendListDataEntrySize[sizeof(FriendListDataEntry) == 44 ? 1 : -1];

class SceFriendFoFProfileManager {
public:
	static SceInt32 Initialize();
	static SceInt32 Terminate();
	static SceFriendFoFProfileManager *GetInstance() { return s_instance; }

	void StartTimer(paf::ui::Handler *handler);
	void StopTimer();
	void EnqueueNpId(const SceNpId *npId);

	static void OnTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);

	static SceFriendFoFProfileManager *s_instance;

	SceInt32 m_titleCtxId;
	paf::ui::Handler *m_timerHost;
	paf::job::JobQueue *m_queue;
	paf::vector<SceNpId> m_pendingNpIds;
};
typedef char SceFriendFoFProfileManagerSize[sizeof(SceFriendFoFProfileManager) == 28 ? 1 : -1];

class SceFriendListData {
public:
	SceFriendListData();
	~SceFriendListData();

	static SceInt32 Create();
	static void Destroy();
	static SceFriendListData *GetInstance();

	void AddEntry(const SceNpId *npId, SceInt32 status);
	FriendListDataEntry *FindEntry(const SceNpId *npId);
	SceInt32 GetSelectedCount();
	SelectionResult *BuildResult();
	SceInt32 GetDeltaSelectedCount();
	SceInt32 GetListType(SceInt32 *outType);
	SceInt32 GetMode(SceInt32 *outMode);
	SceInt32 GetMaxSelection();
	void ClearEntries();
	void Reset();
	SceInt32 SetParam(const ContactsListParam *param);
	void InvokeCallback(SceInt32 status);
	SceInt32 GetEntryStatus(const SceNpId *npId);
	void SelectEntry(const SceNpId *npId);
	void DeselectEntry(const SceNpId *npId);

	static SceFriendListData *s_instance;

	ContactsListParam *m_param;
	SelectionResult *m_result;
	SceInt32 m_stateFlags;
	SceInt32 m_resultCode;
	paf::thread::Mutex m_mutex;
	paf::vector<FriendListDataEntry *> m_entries;
	paf::string m_exclusionCsv;
};
typedef char SceFriendListDataSize[sizeof(SceFriendListData) == 80 ? 1 : -1];

class FriendListJobQueue {
public:
	static SceInt32 Create();
	static SceInt32 Destroy();
	static FriendListJobQueue *GetInstance() { return s_instance; }

	static FriendListJobQueue *s_instance;

	paf::job::JobQueue *m_queue;
};
typedef char FriendListJobQueueSize[sizeof(FriendListJobQueue) == 4 ? 1 : -1];

class ProfilePluginLauncher {
public:
	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static ProfilePluginLauncher *GetInstance() { return s_instance; }

	SceInt32 PushReturnTarget();
	SceInt32 DispatchProfileRequest(const ProfileTransitionParam *param);
	SceInt32 CheckCanLaunchOrShowError();
	SceInt32 ShowLocal(const SceNpId *npId);
	SceInt32 RequestFriend();
	SceInt32 AcceptFriend(const SceNpId *npId);
	SceInt32 ShowMe(const SceNpId *npId);
	SceInt32 OpenMessage(const SceNpId *npId);
	SceInt32 RemoveFriend();
	SceInt32 ShowWithTransition(SceInt32 targetWidget, SceInt32 animType, SceInt32 animDir,
				    SceInt32 animFlags, const SceNpId *npId, SceInt32 listKind);
	SceInt32 ScheduleSelectTimer(paf::ui::Handler *handler, SceInt16 timerId,
				     const SceNpId *npId, float delay);

	static void OnInfoDialogClosed(SceInt32 value, SceInt32 button, void *arg);
	static void OnTransitionDone(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userdata);
	static void OnSelectTimer(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userdata);

	static ProfilePluginLauncher *s_instance;

	paf::Plugin *m_plugin;
	bool m_launched;
	SceNpId m_pendingNpId;
	SceInt32 m_listKind;
};
typedef char ProfilePluginLauncherSize[sizeof(ProfilePluginLauncher) == 48 ? 1 : -1];

class ContactsPageManager {
public:
	~ContactsPageManager();

	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static ContactsPageManager *GetInstance() { return s_instance; }

	paf::ui::Scene *OpenPage(const paf::IDParam &id,
				 const paf::Plugin::PageOpenParam &param);
	paf::ui::Scene *OpenPage(const paf::IDParam &id);
	void ClosePage(const paf::IDParam &id);
	static void CloseAllPages();

	static ContactsPageManager *s_instance;

	paf::Plugin *m_plugin;
	paf::ui::Scene *m_lastPage;
};
typedef char ContactsPageManagerSize[sizeof(ContactsPageManager) == 8 ? 1 : -1];

/* Plugin transition router helpers (0x8102a79a..0x8102a7c0) */
SceInt32 FriendPluginRouterCanLaunch();
SceInt32 FriendPluginRouterDispatch(const ProfileTransitionParam *param, SceInt32 flags);
SceInt32 FriendPluginRouterPushReturn(const ProfileTransitionParam *param, SceInt32 flags);
SceInt32 FriendPluginRouterInit();
SceInt32 FriendPluginRouterTerm();

/* ContactsListController & PageStack bridges (fl_list_pages.cpp) */
class ContactsListController {
public:
	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static ContactsListController *GetInstance() { return s_instance; }
	static void OnResumeEvent();

	SceInt32 Open(ContactsListParam *param);
	SceInt32 Close(SceInt32 reason);
	SceInt32 NotifyAction(const char *action);
	void GetCurrentParam(ContactsListParam *outParam);
	void UpdateState(SceInt32 state, void *data);
	void OnItemTimerSelect(SceInt32 listIndex, SceInt32 flags, const SceNpId *npId);
	void OnTransitionCleanup(void *arg);
	void SetTransitionFlag(SceInt32 flag) { m_transitionFlag = flag; }
	void SetInfoDialogId(SceInt32 dialogId) { m_infoDialogId = dialogId; }

	static ContactsListController *s_instance;

	paf::Plugin *m_plugin;
	SceInt32 m_reserved[15];
	SceInt32 m_transitionFlag;
	SceInt32 m_infoDialogId;
};

class ContactsPageStack {
public:
	static ContactsPageStack *GetInstance() { return s_instance; }

	void SetDirtyFlag(SceInt32 flag);
	const char *GetTopPageName();
	paf::ui::Widget *GetTopPageWidget();
	paf::ui::Widget *GetSubPageContainer(SceInt32 index);
	void RunTransition(SceInt32 targetWidget, SceInt32 animType, SceInt32 animDir,
			   SceInt32 animFlags, paf::ui::HandlerCB cb, void *userdata);

	static ContactsPageStack *s_instance;
};

/* Init event handlers registered on contacts_list_plugin (0x81006570..0x8100aaba) */
void OnInitPage_1698F452(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_2A5D2E66(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_E8EBFCDA(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_6F340A98(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_44A409E5(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_5EA7AF6C(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_1C6A89C2(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_0BCF3740(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_0A77C9CB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_7DE3984D(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnInitPage_911642AE(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);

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

paf::wstring FormatFriendTimestamp(paf::Plugin *plugin, const paf::rtc::Tick *nowTick,
				   const paf::rtc::Tick *targetTick);
inline paf::wstring FormatSignedCount(SceInt64 count)
{
	wchar_t wbuf[64];
	sce_paf_swprintf(wbuf, sizeof(wbuf) / sizeof(wbuf[0]), L"%lld",
			 static_cast<long long>(count));
	return paf::wstring(wbuf);
}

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
	SceInt32 UpdateFoFProfiles(const FriendProfileDbRecord *records, SceUInt32 count,
				   SceInt32 mode);
	SceInt32 MarkFoFProfilesFailed(const FriendProfileDbRecord *records, SceUInt32 count,
				       SceInt32 mode);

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
	inline void Terminate()
	{
		if (!m_inited)
			return;
		for (SceInt32 i = 0; i < 5; ++i) {
			if (m_pages[i] != NULL) {
				m_pages[i]->OnClose();
				delete m_pages[i];
				m_pages[i] = NULL;
			}
		}
		m_selectedIds.clear();
		m_contactsPlugin = NULL;
		m_plugin = NULL;
		m_inited = false;
	}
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
