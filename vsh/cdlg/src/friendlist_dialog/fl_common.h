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
#include <std/set>

PAF_VECTOR_INLINE_DTOR(SceNpId)
PAF_VECTOR_INLINE_DTOR(int)
PAF_VECTOR_INLINE_DTOR(unsigned int)
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <thread/thread.h>
#include <job/job.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <allocator/heap_allocator.h>
#include <cache/cache_image.h>
#include <cache/cache_manager.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_file_list.h>
#include <inputdevice/inputdevice.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/rowid_result.h>
#include <dbutil/record.h>
#include <dbutil/row_cache.h>
namespace paf {
template<>
inline __attribute__((always_inline))
vector<dbutil::RefPtr<dbutil::ColumnValue>,
       dbutil::Allocator<dbutil::RefPtr<dbutil::ColumnValue> > >::~vector()
{
	typedef dbutil::RefPtr<dbutil::ColumnValue> _Elem;
	PAF_VECTOR_DESTROY_ALL
}
template<>
inline __attribute__((always_inline))
vector<SceInt64, dbutil::Allocator<SceInt64> >::~vector()
{
	typedef SceInt64 _Elem;
	PAF_VECTOR_DESTROY_ALL
}
}
#include <filelist/db_filelist.h>
#include <popup_list_view.h>
#include "friendlist_dialog_plugin.h"

#include <kernel/pfsmgr.h>
#include <kernel/appmgr.h>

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
int SceNpManager_B24FC028(int *value);
int SceNpManager_A775A452(void);
int SceNpManager_8D7981D4(void);
int SceNpManager_82DA7CFD(int ctxId, SceNpId *npId);
int SceNpManager_80036A44(int ctxId);
int SceNpManager_BF8921C8(int *isPlus);
SceUInt64 ScePafCommon_AC2F3710(void);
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
typedef void (*ContactsListSelectedExtCb)(SceInt32 result, SceInt32 status,
					  const SceNpId *npId, void *userdata);

struct ContactsListParam {
	ContactsListParam()
		: reserved(0), type(0), mode(0)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
		listType = 0;
		selected = NULL;
		itemCallback = NULL;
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
	void *itemCallback;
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
	void (*updateState)(SceInt32 state, const SceNpId *npId, bool hideTop);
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

extern SceInt32 g_friendsImageCacheInitialized;
paf::common::SharedPtr<paf::File> OpenCachedHttpFile(const char *url, SceInt32 *outError);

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

class ContactsListPageBase;

} /* namespace fl_dlg */

PAF_VECTOR_INLINE_DTOR(fl_dlg::FriendListDataEntry *)
PAF_VECTOR_INLINE_DTOR(fl_dlg::ContactsListParam)
PAF_VECTOR_INLINE_DTOR(fl_dlg::ContactsListPageBase *)
PAF_VECTOR_INLINE_DTOR(dbutil::Value)
PAF_VECTOR_INLINE_DTOR(paf::ui::filelist::IDPair)

namespace fl_dlg {

class SceFriendListData {
public:
	SceFriendListData()
		: m_param(NULL),
		  m_result(NULL),
		  m_stateFlags(0),
		  m_resultCode(2),
		  m_mutex("SceFriendListDataMutex", 0)
	{
	}
	~SceFriendListData() {}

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
	SceInt32 ShowWithTransition(SceInt32 transitionType, paf::ui::Widget *prevWidget,
				    paf::ui::Widget *nextWidget, paf::ui::Widget *extraWidget,
				    const SceNpId *npId, SceInt32 listKind);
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
	~ContactsPageManager() {}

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

/* Plugin transition & app bridge helpers (0x8102a776..0x8102a810) */
SceInt32 AppHasBackTarget();
void AppSetBackButtonCallback(SceInt32 eventId, paf::ui::HandlerCB cb, void *userdata);
void AppNotifyTransitionSound(SceInt32 eventId, SceInt32 soundType, SceInt32 flags);
paf::ui::Widget *AppGetBackButtonWidget();
SceInt32 AppGetLastSubscribedTick(paf::rtc::Tick *outTick);
SceInt32 AppSetLastSubscribedTick(const paf::rtc::Tick &tick);
SceInt32 FriendPluginRouterCanLaunch();
SceInt32 FriendPluginRouterDispatch(const ProfileTransitionParam *param, SceInt32 flags);
SceInt32 FriendPluginRouterReturn(SceInt32 resultCode, SceInt32 flags);
SceInt32 FriendPluginRouterPushReturn(const ProfileTransitionParam *param, SceInt32 flags);
SceInt32 FriendPluginRouterFinish();
void AppPluginOnExit();
SceInt32 FriendPluginRouterInit();
SceInt32 FriendPluginRouterTerm();
void AppPresenceAttach();
void AppPresenceDetach();
SceInt32 RegisterImpsPresenceObserver();

/* Wave 3 presence/activity/trophy widget observer bridges (0x8102a048..0x8102a898) */
struct GamePresenceDetailData {
	SceUInt32 reserved;
	char titleId[12];
	char contentId[60];
	char commId[12];
	SceUInt32 commReserved;
	char title[132];
	SceInt32 inGamePresenceType;
	char statusComment[192];
	SceUInt8 inGameData[128];
	SceUInt32 inGameDataSize;
};
typedef char GamePresenceDetailDataSize[sizeof(GamePresenceDetailData) == 552 ? 1 : -1];

typedef GamePresenceDetailData MeActivityInfo;

struct PartyPresenceData {
	SceUInt32 reserved;
	SceInt32 roomType;
	char roomName[128];
	char roomStatus[324];
};
typedef char PartyPresenceDataSize[sizeof(PartyPresenceData) == 460 ? 1 : -1];

struct MeTrophySummary {
	SceNpId npId;
	SceUInt32 padding;
	SceUInt64 point;
	SceUInt64 levelBase;
	SceUInt64 levelNext;
	SceUInt32 level;
	SceUInt32 levelProgress;
	SceUInt32 platinum;
	SceUInt32 gold;
	SceUInt32 silver;
	SceUInt32 bronze;
};
typedef char MeTrophySummarySize[sizeof(MeTrophySummary) == 88 ? 1 : -1];

typedef void (*MePresenceObserverCb)(SceInt32 status, void *userdata);
typedef void (*MeActivityObserverCb)(const MeActivityInfo *activity, void *userdata);
typedef void (*MeTrophyObserverCb)(const MeTrophySummary *summary, const paf::rtc::Tick *tick,
				   void *userdata);
typedef paf::ui::HandlerCB FriendTrophyNeedUpdateCb;

SceInt32 RegisterMePresenceObserver(SceInt32 *outStatus, MePresenceObserverCb cb, void *userdata);
SceInt32 UnregisterMePresenceObserver(SceInt32 handle);
SceInt32 RegisterMeActivityObserver(MeActivityInfo *outActivity, MeActivityObserverCb cb, void *userdata);
SceInt32 UnregisterMeActivityObserver(SceInt32 handle);
SceInt32 IsTrophyObserverEnabled();
void RequestFriendTrophyByNpId(const SceNpId *npId);
void RegisterFriendTrophyWidgetObserver(paf::ui::Widget *widget, const paf::rtc::Tick *updateTick,
					FriendTrophyNeedUpdateCb cb, void *userdata);
void UnregisterFriendTrophyWidgetObserver(paf::ui::Widget *widget);
void GetMeTrophySummary(MeTrophySummary *outSummary, paf::rtc::Tick *outTick);
void RegisterMeTrophyWidgetObserver(paf::ui::Widget *widget, const SceNpId *npId,
				    const paf::rtc::Tick *tick, MeTrophyObserverCb cb,
				    void *userdata);
void UnregisterMeTrophyWidgetObserver(paf::ui::Widget *widget);

/* IMPS storage observer callbacks (fl_storage.cpp, 0x8102df50..0x8102df78) */
void StorageOnFriendListEvent(int count, const void *entries, void *arg);
void StorageOnFriendOnlineStatus(const void *message, int status, void *arg);
void StorageOnFriendPartyPresence(const void *message, const void *presence, void *arg);
void StorageOnPlatformFriendGamePresence(const void *message, int platform,
					 const void *detail, void *arg);

struct FriendPresenceEntry {
	SceNpId npId;
	SceInt32 presence;
};
typedef char FriendPresenceEntrySize[sizeof(FriendPresenceEntry) == 40 ? 1 : -1];

} /* namespace fl_dlg */

PAF_VECTOR_INLINE_DTOR(fl_dlg::FriendPresenceEntry)

namespace fl_dlg {

/* ContactsListController (104B, 0x810046de..0x81006570) */
class ContactsListController {
public:
	ContactsListController(paf::Plugin *plugin);
	~ContactsListController();

	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static ContactsListController *GetInstance() { return s_instance; }
	static void OnResumeEvent();
	static void OnCheckNewSubscribedRemoved(uint32_t slotIndex,
						paf::common::SharedPtr<paf::job::JobItem> job,
						void *userdata);

	SceInt32 Open(ContactsListParam *param);
	SceInt32 Close();
	SceInt32 NotifyAction(const char *action);
	SceInt32 OnReturnToFriendList(ContactsListParam *param);
	SceInt32 OnReturnFromProfile(ContactsListParam *param);
	void UpdateState(SceInt32 state, const SceNpId *npId, bool hideTop);
	void GetState(SceInt32 *outState, SceNpId *outNpId, bool *outHideTop);
	void InvokeCallbackAndPop(SceInt32 reason, SceInt32 status, const SceNpId *npId);
	void GetCurrentParam(ContactsListParam *outParam);
	void PopCurrentParam();
	void SetTransitionFlag(SceInt32 flag) { m_transitionFlag = flag; }
	void SetInfoDialogId(SceInt32 dialogId) { m_infoDialogId = dialogId; }
	bool HasNewSubscribed() const { return m_hasNewSubscribed; }
	void SetSubscribedCount(SceInt32 count) { m_subscribedCount = count; }
	SceInt32 GetSubscribedCount() const { return m_subscribedCount; }

	SceInt32 HandleBackHistoryMe();
	SceInt32 HandleBackHistoryPlayer();
	SceInt32 HandleBackHistoryPlayerSub();
	SceInt32 HandleBackFoFMe();

	static ContactsListController *s_instance;
	static bool s_listActive;

	paf::Plugin *m_plugin;
	SceInt32 m_state;
	SceNpId m_stateNpId;
	bool m_hideTopOnOpen;
	paf::vector<ContactsListParam> m_paramStack;
	SceInt32 m_transitionFlag;
	SceInt32 m_infoDialogId;
	bool m_hasNewSubscribed;
	paf::common::JobSlots m_jobSlots;
	SceInt32 m_subscribedCount;
};
typedef char ContactsListControllerSize[sizeof(ContactsListController) == 104 ? 1 : -1];

/* ContactsPageStack (36B, 0x8100b436..0x8100bcec) */
class ContactsPageStack {
public:
	explicit ContactsPageStack(paf::Plugin *plugin);
	~ContactsPageStack();

	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static ContactsPageStack *GetInstance() { return s_instance; }

	void PushPage(paf::ui::Widget *root, SceInt32 listKind);
	void PopPage(bool recordTick);
	void PopAllPages();
	ContactsListPageBase *GetTopPage();
	ContactsListPageBase *GetPageAt(SceUInt32 index);
	void SetDirtyFlag(bool dirty) { m_dirty = dirty; }
	bool IsDirty() const { return m_dirty; }
	const char *GetTopPageName();
	paf::ui::Widget *GetTopPageWidget();
	paf::ui::Widget *GetSubPageContainer(SceUInt32 index);
	void GetConnectionHolder(paf::intrusive_ptr<filelist::DBConnectionHolder> &outHolder);
	void RunTransition(SceInt32 transitionType, paf::ui::Widget *prevWidget,
			   paf::ui::Widget *nextWidget, paf::ui::Widget *extraWidget,
			   paf::ui::HandlerCB cb, void *userdata);
	void PushFurlWidget();
	void PopFurlWidget();
	void ShowBusyOverlay();
	void HideBusyOverlay();

	static ContactsPageStack *s_instance;

	paf::Plugin *m_plugin;
	paf::vector<ContactsListPageBase *> m_pages;
	bool m_dirty;
	void *m_furlStack;
	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	bool m_presenceJobStarted;
	bool m_presenceJobDone;
};
typedef char ContactsPageStackSize[sizeof(ContactsPageStack) == 36 ? 1 : -1];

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

#ifndef FL_FRIENDS_SYSTEM_OPEN
SceInt32 OpenFriendsStorageDb(const char *dbPath);
SceInt32 CloseFriendsStorageDb();
#endif
SceInt32 GetFriendsStorageDbConn(dbutil::Connection **outConn);
#ifndef FL_FRIENDS_SYSTEM_OPEN
SceInt32 InitFriendsSystem();
SceInt32 TermFriendsSystem();
#endif
#ifdef FL_FRIENDS_SYSTEM_OPEN
SceInt32 OpenFriendsSystem();
SceInt32 CloseFriendsSystem();
#endif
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
#ifndef FL_FRIENDS_SYSTEM_OPEN
void UnmountFriendsDbPath();
#endif
SceInt32 GetFriendsDbMountPoint(paf::string &outMountPoint);

/* contacts_list_plugin lifecycle callbacks (fl_profile_mgr.cpp, 0x8100244e..0x8100262e) */
void ContactsListPluginInit(paf::Plugin *plugin);
void ContactsListPluginStart(paf::Plugin *plugin);
void ContactsListPluginStop(paf::Plugin *plugin);
void ContactsListPluginExit(paf::Plugin *plugin);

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
SceInt32 TrophyNetGetMultiUserInfo(SceInt32 handleId, SceInt32 ctxId, const SceNpId *npIds,
				   SceUInt32 reqCount, MeTrophySummary *outInfos,
				   SceUInt32 *outCount);
SceInt32 TrophyNetGetPrivacyLevel(SceInt32 handleId, SceInt32 ctxId, SceInt32 *outLevel);
SceInt32 TrophyNetSetPrivacyLevel(SceInt32 handleId, SceInt32 ctxId, SceInt32 level);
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

/* --- Friend storage DB layer & 4 job subclasses (fl_storage.cpp, 0x8102d6b8..0x810363c8) --- */
class SceFriendStorageJobBase : public paf::job::JobItem {
public:
	SceFriendStorageJobBase(dbutil::Connection *conn, paf::thread::RMutex *mutex,
				const SceNpId *npId);
	virtual ~SceFriendStorageJobBase();

	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual SceInt32 InsertRow() = 0;
	virtual SceInt32 UpdateRow() = 0;

protected:
	SceInt32 CheckPresenceRowExists(bool *outExists);

	dbutil::Connection *m_conn;
	paf::thread::RMutex *m_mutex;
	SceNpId m_npId;
};
typedef char SceFriendStorageJobBaseSize[sizeof(SceFriendStorageJobBase) == 72 ? 1 : -1];

class SceFriendStorage {
public:
	inline SceFriendStorage(const paf::string &dbPath, dbutil::Connection *conn,
				SceInt32 dbMode, void *schemaToken)
		: m_dbPath(dbPath),
		  m_conn(conn),
		  m_mutex("SceFriendStorageMutex", 0),
		  m_dbMode(dbMode),
		  m_schemaToken(schemaToken)
	{
	}
	virtual ~SceFriendStorage();

	static SceFriendStorage *GetInstance();
	static SceInt32 Open(const paf::string &dbPath, dbutil::Connection **outConn,
			     SceInt32 dbMode, SceInt32 busyTimeout);
	static SceInt32 Close();

	SceInt32 StartPresenceJobs();
	SceInt32 StopPresenceJobs();
	SceInt32 MarkFoFProfilesFailed(const FriendProfileDbRecord *records, SceUInt32 count,
				       SceInt32 isCache);
	SceInt32 UpdateFoFProfiles(const FriendProfileDbRecord *records, SceUInt32 count,
				   SceInt32 isCache);
	SceInt32 UpdateTrophyBatch(const MeTrophySummary *infos, SceUInt32 count);
	SceInt32 GetLatestFriendReqDate(paf::rtc::Tick *outTick);
	SceInt32 UpdateFriendPresenceList(paf::vector<FriendPresenceEntry> list);
	SceInt32 GetFriendPresenceList(paf::vector<FriendPresenceEntry> *outList);

	dbutil::Connection *GetConnection() const { return m_conn; }
	const paf::string &GetDbPath() const { return m_dbPath; }

private:
	static void OnDbErrorCallback(void *arg, int err);

	static SceFriendStorage *s_instance;

	paf::string m_dbPath;
	dbutil::Connection *m_conn;
	paf::thread::RMutex m_mutex;
	SceInt32 m_dbMode;
	void *m_schemaToken;
};
typedef char SceFriendStorageSize[sizeof(SceFriendStorage) == 64 ? 1 : -1];

class SceFriendPresenceMgr {
public:
	SceFriendPresenceMgr();
	virtual ~SceFriendPresenceMgr();

	static SceFriendPresenceMgr *GetInstance();
	void AddNpId(const SceNpId *npId);

private:
	paf::thread::RMutex m_mutex;
	paf::set<paf::string> m_onlineIds;
};
typedef char SceFriendPresenceMgrSize[sizeof(SceFriendPresenceMgr) == 56 ? 1 : -1];

/* --- Real Sony FileList iterators, cell source, visualizers & factories (fl_visualizers.cpp) --- */
class FolderDBCellSource : public filelist::DBCellSource {
public:
	static const char *TypeName();

	FolderDBCellSource(paf::ui::FileList *fileList,
			   paf::common::SharedPtr<filelist::DBVisualizerFactory> factory,
			   paf::intrusive_ptr<filelist::DBIteratorFactory> iteratorFactory);
	virtual ~FolderDBCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void OnCountChanged();

	paf::ui::FileList *m_fileList;
};
typedef char FolderDBCellSourceSize[sizeof(FolderDBCellSource) == 84 ? 1 : -1];

class DBCountIteratorFactory : public filelist::DBIteratorFactory {
public:
	static inline __attribute__((always_inline)) const char *TypeName()
	{
		return "db_basic_iterator_factory";
	}

	inline __attribute__((always_inline)) DBCountIteratorFactory(
		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
		const paf::string &sql,
		const paf::common::SharedPtr<filelist::OwnedValueList> &bindValues,
		void *heap = NULL)
		: m_connHolder(connHolder),
		  m_sql(sql),
		  m_dbPath(),
		  m_openFlags(0),
		  m_heap(heap),
		  m_bindValues(bindValues)
	{
	}
	virtual ~DBCountIteratorFactory() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<filelist::DBResultIterator> CreateIterator();

	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	paf::string m_sql;
	paf::string m_dbPath;
	SceInt32 m_openFlags;
	void *m_heap;
	paf::common::SharedPtr<filelist::OwnedValueList> m_bindValues;
};
typedef char DBCountIteratorFactorySize[sizeof(DBCountIteratorFactory) == 52 ? 1 : -1];

struct RowCacheEntry {
	SceInt32 rowIndex;
	paf::common::SharedPtr<dbutil::ColumnValueList> values;
};

} /* namespace fl_dlg */

namespace paf {
template<>
inline __attribute__((noinline))
void _Tree<_Tmap_traits<SceInt64, fl_dlg::RowCacheEntry, less<SceInt64> > >::erase(
	const key_type &key)
{
	_Node *node = _Find(key);
	if (node != head)
		_Erase(node);
}
}

namespace fl_dlg {

class DBRowCacheIterator : public filelist::DBResultIterator {
public:
	static inline __attribute__((always_inline)) const char *TypeName()
	{
		return "db_rc_result_iterator";
	}

	DBRowCacheIterator(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
			   const dbutil::RowCacheParam &param,
			   const paf::string &keyColumns);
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
	virtual void Lock(SceInt64 id);
	virtual void Unlock(SceInt64 id);

	static void CopyColumns(dbutil::ColumnValueList *dst,
				const paf::common::SharedPtr<dbutil::ColumnValueList> &src,
				const paf::vector<dbutil::ColumnName> &keyCols);

	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	dbutil::RowCache *m_rowCache;
	paf::vector<dbutil::ColumnName> m_keyColumns;
	paf::thread::Mutex m_lock;
	paf::map<SceInt64, RowCacheEntry> m_rowMap;
};
typedef char DBRowCacheIteratorSize[sizeof(DBRowCacheIterator) == 80 ? 1 : -1];

class DBRowCacheIteratorFactory : public filelist::DBIteratorFactory {
public:
	static inline __attribute__((always_inline)) const char *TypeName()
	{
		return "db_rc_iterator_factory";
	}

	inline __attribute__((always_inline)) DBRowCacheIteratorFactory(
		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
		const dbutil::RowCacheParam &param,
		const paf::string &keyColumn)
		: m_connHolder(connHolder),
		  m_param(param),
		  m_keyColumn(keyColumn),
		  m_dbPath(),
		  m_openFlags(0)
	{
	}
	virtual ~DBRowCacheIteratorFactory() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual paf::intrusive_ptr<filelist::DBResultIterator> CreateIterator();

	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	dbutil::RowCacheParam m_param;
	paf::string m_keyColumn;
	paf::string m_dbPath;
	SceInt32 m_openFlags;
};
typedef char DBRowCacheIteratorFactorySize[sizeof(DBRowCacheIteratorFactory) == 92 ? 1 : -1];

/* HistoryPlayerListItemFactory (32B, vtable 0x81066f30, 0x8101d37c..0x8101f776) */
class HistoryPlayerListItemFactory : public paf::ui::listview::ItemFactory {
public:
	inline __attribute__((always_inline)) HistoryPlayerListItemFactory()
		: m_jobSlots(),
		  m_iconCacheImage()
	{
		m_jobSlots.SetRemovedFunction(OnIconJobRemoved, this);
	}
	virtual ~HistoryPlayerListItemFactory();

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Start(StartParam &param);
	virtual void Stop(StopParam &param);
	virtual void Dispose(DisposeParam &param);

	paf::ui::ListItem *CreateDescItem(paf::Plugin *plugin, paf::ui::Widget *parent);
	paf::ui::ListItem *CreateSpacerItem(paf::Plugin *plugin, paf::ui::Widget *parent);
	paf::ui::ListItem *CreateDateItem(paf::Plugin *plugin, paf::ui::Widget *parent);
	paf::ui::ListItem *CreateTitleItem(paf::Plugin *plugin, paf::ui::Widget *parent);

	static void OnTitleItemLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userdata);
	static void OnDateItemLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userdata);
	static void OnDescItemLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userdata);
	static void OnTitleTextLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userdata);
	static void OnDescTextLayout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userdata);
	static void OnIconReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
	static void OnIconError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
	static void OnIconJobRemoved(uint32_t slotIndex,
				     paf::common::SharedPtr<paf::job::JobItem> job,
				     void *userdata);

	paf::common::JobSlots m_jobSlots;
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_iconCacheImage;
};
typedef char HistoryPlayerListItemFactorySize[sizeof(HistoryPlayerListItemFactory) == 32 ? 1 : -1];

/* Concrete Sony visualizer factories */
class MeVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	explicit MeVisualizerFactory(paf::Plugin *plugin);
	virtual ~MeVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index);
	virtual paf::math::v4 GetCellSize(void);

	static const char *MeVisualizerTypeName();
	static void RefreshMeVisualizer(paf::ui::filelist::Visualizer *visualizer);

private:
	paf::Plugin *m_plugin;
};

class SubscribedFolderVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit SubscribedFolderVisualizerFactory(paf::Plugin *plugin);
	virtual ~SubscribedFolderVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

class FriendDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit FriendDBVisualizerFactory(paf::Plugin *plugin);
	virtual ~FriendDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

	void SetCallback(void *callback, void *userdata);
	void *GetCallback() const { return m_callback; }
	void *GetCallbackUserdata() const { return m_userdata; }
	void SetListKind(SceInt32 listKind) { m_listKind = listKind; }

private:
	paf::Plugin *m_plugin;
	void *m_callback;
	void *m_userdata;
	SceInt32 m_listKind;
};

class HistoryMeDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit HistoryMeDBVisualizerFactory(paf::Plugin *plugin);
	virtual ~HistoryMeDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

	void SetListKind(SceInt32 listKind) { m_listKind = listKind; }

private:
	paf::Plugin *m_plugin;
	SceInt32 m_listKind;
};

class HistoryFriendDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit HistoryFriendDBVisualizerFactory(paf::Plugin *plugin);
	virtual ~HistoryFriendDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

class SubscribedDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit SubscribedDBVisualizerFactory(paf::Plugin *plugin);
	virtual ~SubscribedDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

class BlockedDBVisualizerFactory : public filelist::DBVisualizerFactory {
public:
	explicit BlockedDBVisualizerFactory(paf::Plugin *plugin);
	virtual ~BlockedDBVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual paf::math::v4 GetVisualSize();

private:
	paf::Plugin *m_plugin;
};

/* --- Contacts list base page (68B, 0x81024b04..0x81026acc, vtable 0x81067018) --- */
class ContactsListPageBase {
public:
	ContactsListPageBase(paf::Plugin *plugin, paf::ui::Widget *parent, SceInt32 listKind);
	virtual ~ContactsListPageBase();

	virtual void Create(const ContactsListParam *param) = 0;
	virtual void Destroy() {}
	virtual void Show();
	virtual void Hide();
	virtual paf::ui::FileList *GetFileList() { return m_fileList; }
	virtual void SetEmptyText(const paf::wstring &text) { m_emptyText = text; }
	virtual void UpdateEmptyState(SceInt32 segment);
	virtual void UpdateEmptyStateRange(SceInt32 seg1, SceInt32 seg2);

	void BuildSqlQuery(SceInt32 listKind, SceInt32 selectMode,
			   paf::string *outSql, const char *extraWhere);
	void SetNpId(const SceNpId *npId);
	void PlayTransitionAnim(SceInt32 transitionType, paf::ui::Widget *prevWidget,
				paf::ui::Widget *nextWidget, paf::ui::Widget *extraWidget,
				paf::ui::HandlerCB cb, void *userdata);
	void ShowEmptyNotice(bool hasItems);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentWidget;
	paf::ui::FileList *m_fileList;
	paf::wstring m_emptyText;
	SceNpId m_npId;
	SceInt32 m_listKind;
};
typedef char ContactsListPageBaseSize[sizeof(ContactsListPageBase) == 68 ? 1 : -1];

/* HistoryPlayerListPage (128B, 0x8100e8c0..0x8100f5f4) - shared with HistoryFriendDBVisualizer & HistoryPlayerListItemFactory */
class HistoryPlayerListPage : public ContactsListPageBase {
public:
	HistoryPlayerListPage(paf::Plugin *plugin, paf::ui::Widget *parent, SceInt32 listKind);
	virtual ~HistoryPlayerListPage();

	virtual void Create(const ContactsListParam *param);
	virtual void UpdateEmptyState(SceInt32 segment);

	void SetupSubPageListView();
	static void OnCountChanged(filelist::DBCellSource *source, SceInt32 count, void *userdata);

	paf::string m_iconPath;
	paf::wstring m_longTitle;
	paf::wstring m_shortTitle;
	paf::wstring m_dateStr;
	paf::wstring m_description;
};
typedef char HistoryPlayerListPageSize[sizeof(HistoryPlayerListPage) == 128 ? 1 : -1];

/* Global subsystem accessors */
extern SceFriendFoFProfileManager *g_profileMgr;

/* IMPS presence lifecycle helpers (fl_presence_mgr.cpp) */
SceInt32 InitImpsPresence(SceInt32 memoryType);
SceInt32 TermImpsPresence();
void UnregisterImpsObserver();

static inline __attribute__((always_inline)) SceFriendFoFProfileManager *GetProfileMgr()
{
	return g_profileMgr;
}
static inline __attribute__((always_inline)) SceFriendStorage *GetStorage()
{
	return SceFriendStorage::GetInstance();
}

} /* namespace fl_dlg */

#endif /* FRIENDLIST_DIALOG_COMMON_H */
