/*
 * SceNpProfile2DialogPlugin (vs0:sys/external/libcdlg_npprofile2.suprx):
 * module entry points, launcher plugin (InitLauncherPlugin / LoadMainPlugin /
 * OnFinishMainPlugin / OnUpdate / CommonDialogMain work bridge),
 * friend_profile_plugin (ProfileApp, 12-state ProfileFlow, ProfileHeaderBar /
 * ProfileHeader, ProfileEnv, ProfileTaskBase / ProfilePageBase,
 * ProfileInitTask / ProfileCloseTask / ProfileContactsPaTask /
 * ProfileContactsNearTask, ContactsCacheCompat, SubPluginHost,
 * ProfileTargetInfo / ProfileTargetStack / ProfileSessionBase /
 * ProfileSessionInfo, 5 data singletons, AppLaunchJobQueue, NpBasicSys,
 * SysmoduleGroup, ProfileSys, and concrete page hosts).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <libssl.h>
#include <common_dialog.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <math/ngp/v4.h>
#include <memory/heap_allocator.h>
#include <module/module.h>
#include <plugin.h>
#include <system/system.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/environment.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

#include "npp2_common.h"

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"
}

using namespace paf;

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

namespace npp2 {

/* ---------------- Exact Sony Structs: ProfileSessionBase / Info / TargetInfo / Stack ---------------- */

/* 0x8100d1d0: ProfileSessionBase::ProfileSessionBase() */
ProfileSessionBase::ProfileSessionBase()
	: m_sessionId(),
	  m_sessionName(),
	  m_createTimestamp(0),
	  m_availablePlatforms(),
	  m_maxUser(0),
	  m_members()
{
}

/* 0x8100d240: ProfileSessionBase::~ProfileSessionBase() */
ProfileSessionBase::~ProfileSessionBase()
{
}

/* 0x8100d308: ProfileSessionBase::Reset() */
void ProfileSessionBase::Reset()
{
	m_sessionName.assign(NULL, 0);
	m_availablePlatforms.clear();
	m_createTimestamp = 0;
	m_maxUser = 0;
	m_members.clear();
}

/* 0x81019f34: ProfileSessionInfo::ProfileSessionInfo() */
ProfileSessionInfo::ProfileSessionInfo()
	: ProfileSessionBase(),
	  m_npTitleId(),
	  m_altTitleIds(),
	  m_titleName(),
	  m_platform(3),
	  m_imageUrl(),
	  m_image(),
	  m_extraTitles(),
	  m_lockFlag(false)
{
}

/* 0x81019f90: ProfileSessionInfo::~ProfileSessionInfo() */
ProfileSessionInfo::~ProfileSessionInfo()
{
}

/* 0x8101a236: ProfileSessionInfo::Reset() */
void ProfileSessionInfo::Reset()
{
	m_npTitleId.assign(NULL, 0);
	m_altTitleIds.assign(NULL, 0);
	m_titleName.assign(NULL, 0);
	m_platform = 3;
	m_imageUrl.assign(NULL, 0);
	m_image.clear();
	m_extraTitles.clear();
	m_lockFlag = false;
	ProfileSessionBase::Reset();
}

/* 0x8100c530: ProfileTargetInfo::ProfileTargetInfo() */
ProfileTargetInfo::ProfileTargetInfo()
	: FriendUserProfile(),
	  m_aboutMe(),
	  m_languagesUsed(),
	  m_trophyProgress(-1),
	  m_trophyPlatinum(-1),
	  m_trophyGold(-1),
	  m_trophySilver(-1),
	  m_trophyBronze(-1),
	  m_trophyTotal(-1),
	  m_gameStatus(),
	  m_npTitleId(),
	  m_friendCount(-1),
	  m_activityCount(-1),
	  m_historyCount(-1),
	  m_presenceFlags(0),
	  m_presenceCommId(),
	  m_presenceTitleId(),
	  m_presenceTitleName(),
	  m_presenceData(),
	  m_presenceStatus(),
	  m_presenceExtra(),
	  m_requestMessage(),
	  m_presenceItems(),
	  m_primarySession(),
	  m_joinableSession(),
	  m_sessionFlags(0),
	  m_nearFlags(0),
	  m_activityPrivacy(1),
	  m_activityOption(0),
	  m_extraFlagsA(0),
	  m_extraFlagsB(0)
{
}

/* 0x8100c630: ProfileTargetInfo::~ProfileTargetInfo() */
ProfileTargetInfo::~ProfileTargetInfo()
{
}

/* 0x8100c7ac: ProfileTargetInfo::Reset() */
void ProfileTargetInfo::Reset()
{
	FriendUserProfile::Reset();
	m_aboutMe.assign(NULL, 0);
	m_languagesUsed.clear();
	m_trophyProgress = -1;
	m_trophyPlatinum = -1;
	m_trophyGold = -1;
	m_trophySilver = -1;
	m_trophyBronze = -1;
	m_trophyTotal = -1;
	m_gameStatus.assign(NULL, 0);
	m_npTitleId.assign(NULL, 0);
	m_friendCount = -1;
	m_activityCount = -1;
	m_historyCount = -1;
	m_presenceFlags = 0;
	m_presenceCommId.assign(NULL, 0);
	m_presenceTitleId.assign(NULL, 0);
	m_presenceTitleName.assign(NULL, 0);
	m_presenceData.assign(NULL, 0);
	m_presenceStatus.assign(NULL, 0);
	m_presenceExtra.assign(NULL, 0);
	m_requestMessage.assign(NULL, 0);
	m_presenceItems.clear();
	m_primarySession.Reset();
	m_joinableSession.Reset();
	m_sessionFlags = 0;
	m_nearFlags = 0;
	m_activityPrivacy = 1;
	m_extraFlagsA = 0;
	m_extraFlagsB = 0;
}

/* 0x8100c8ec: ProfileTargetInfo::SetNpId(const SceNpId *) */
void ProfileTargetInfo::SetNpId(const SceNpId *npId)
{
	Reset();
	sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
}

/* 0x8100c908: ProfileTargetInfo::AssignFromFriendProfile(const FriendUserProfile *) */
void ProfileTargetInfo::AssignFromFriendProfile(const FriendUserProfile *user)
{
	m_relation = user->m_relation;
	m_npId = user->m_npId;
	m_avatarUrl = user->m_avatarUrl;
	m_panelBgColor = user->m_panelBgColor;
	m_panelUrl = user->m_panelUrl;
	m_onlineStatus = user->m_onlineStatus;
	m_platform = user->m_platform;
	m_gameTitleName = user->m_gameTitleName;
	m_trophyLevel = user->m_trophyLevel;
	m_isPlus = user->m_isPlus;
	m_hasRequestMessage = user->m_hasRequestMessage;
	m_relation = 0;
	m_aboutMe.assign(NULL, 0);
	m_languagesUsed.clear();
	m_trophyProgress = -1;
	m_trophyPlatinum = -1;
	m_trophyGold = -1;
	m_trophySilver = -1;
	m_trophyBronze = -1;
	m_trophyTotal = -1;
	m_gameStatus.assign(NULL, 0);
	m_npTitleId.assign(NULL, 0);
	m_friendCount = -1;
	m_activityCount = -1;
	m_historyCount = -1;
	m_presenceFlags = 0;
	m_presenceCommId.assign(NULL, 0);
	m_presenceTitleId.assign(NULL, 0);
	m_presenceTitleName.assign(NULL, 0);
	m_presenceData.assign(NULL, 0);
	m_presenceStatus.assign(NULL, 0);
	m_presenceExtra.assign(NULL, 0);
	m_requestMessage.assign(NULL, 0);
	m_presenceItems.clear();
	m_primarySession.Reset();
	m_joinableSession.Reset();
	m_sessionFlags = 0;
	m_nearFlags = 0;
	m_activityPrivacy = 1;
	m_extraFlagsA = 0;
	m_extraFlagsB = 0;
}

/* 0x8100ccf0 helper ctor / 0x8100cd70 dtor: ProfileTargetStack */
ProfileTargetStack::ProfileTargetStack()
	: m_current(),
	  m_backStack()
{
}

ProfileTargetStack::~ProfileTargetStack()
{
}

/* 0x8100ce42: ProfileTargetStack::PushFromFriendProfile */
void ProfileTargetStack::PushFromFriendProfile(int32_t sourceKind, const FriendUserProfile *user)
{
	if (user != NULL && user->m_relation != 0) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = 0;
		m_backStack.push_front(entry);
		m_current.AssignFromFriendProfile(user);
	}
}

/* 0x8100ceee: ProfileTargetStack::PushNpId */
void ProfileTargetStack::PushNpId(int32_t sourceKind, const SceNpId *npId)
{
	if (npId != NULL) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = 0;
		m_backStack.push_front(entry);
		m_current.SetNpId(npId);
	}
}

/* 0x8100cf94: ProfileTargetStack::PushActivity */
void ProfileTargetStack::PushActivity(int32_t sourceKind, const SceNpId *npId, uint64_t activityId)
{
	if (npId != NULL) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = activityId;
		m_backStack.push_front(entry);
		m_current.SetNpId(npId);
	}
}

/* 0x8100d042: ProfileTargetStack::PushSession */
void ProfileTargetStack::PushSession(int32_t sourceKind, const SceNpId *npId,
				     const paf::string &sessionId)
{
	if (npId != NULL) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = 0;
		entry.m_sessionId = sessionId;
		m_backStack.push_front(entry);
		m_current.SetNpId(npId);
	}
}

/* 0x8100d0fe: ProfileTargetStack::Pop */
bool ProfileTargetStack::Pop(int32_t *outKind, uint64_t *outActivityId, paf::string *outSessionId)
{
	if (m_backStack.size() == 0) {
		*outKind = 0;
		*outActivityId = 0;
		return false;
	}
	const ProfileTargetBackEntry &top = m_backStack.front();
	*outKind = top.m_sourceKind;
	*outActivityId = top.m_activityId;
	*outSessionId = top.m_sessionId;
	m_current.SetNpId(&top.m_npId);
	m_backStack.pop_front();
	return true;
}

/* 0x8100d18e: ProfileTargetStack::IsFull */
bool ProfileTargetStack::IsFull() const
{
	return m_backStack.size() >= 99u;
}

/* 0x8100d19c: ProfileTargetStack::HasBack */
bool ProfileTargetStack::HasBack() const
{
	return m_backStack.size() != 0;
}

namespace {

/* ---------------- Internal Constants & Interfaces ---------------- */

enum {
	kHttpMinFreePool          = 0x18000u,
	kSslMinFreePool           = 0x20000u,
	kLauncherDrawPriority     = 80,
	kMainPluginPriority       = 70,
	kProfileSubDrawPriority   = 100,
	kProfileSubGraphicsFlag   = 6,
	kInputDeviceMaskAll       = 127,
	kHeaderKeycodeCancel      = 32,

	/* RCO hashes verified from IDA (0x8100127c..0x8100e130) */
	kRcoPageHeader            = 0x8E7551ECu,
	kRcoBtnHeaderClose        = 0xDA38860Cu,
	kRcoBtnHeaderBack         = 0x61BB8D29u,
	kRcoBtnHeaderOption       = 0x14EB14ECu,
	kRcoPageGroupTop          = 0x594FD161u,
	kRcoPageGroupBody         = 0x02083F45u,
	kRcoPageGroupBottom       = 0xD7EB6B34u,

	/* Concrete page RCO hashes verified from IDA (0x81002294..0x810083a8) */
	kRcoPageAboutMe           = 0xB3AF1549u,
	kRcoPageFriendList        = 0xBC296B25u,
	kRcoPageSession           = 0xC50BB1F5u,
	kRcoPageHistory           = 0xAEE287BFu,
	kRcoPageMyHistoryDetail   = 0x51D6541Fu,
	kRcoPageMain              = 0xBD87ADD9u,

	/* Sysmodule IDs loaded by SysmoduleGroupInit (0x81010dc8) */
	kSysmodNpTrophy           = 0x80000009u,
	kSysmodNpBasic            = 0x8000000Au,
	kSysmodNpUtil             = 0x80000023u,
	kSysmodNpActivity         = 0x8000001Au
};

struct ProfileSubInterface {
	void (*abort)(void);
};

struct ContactsPaPluginInterface {
	void *reserved;
	int (*openView)(const SubPluginHostArg *arg);
	int (*closeView)(const char *viewName, int flags);
};

struct ContactsNearPluginInterface {
	int (*openView)(const SubPluginHostArg *arg);
	int (*closeView)(const char *viewName, int flags);
};

struct ProfileHeaderParam {
	bool showClose;
	bool showBack;
	bool showOption;
	Callback1<int32_t> *callback;
};

/* ---------------- Forward Declarations ---------------- */

class ProfileApp;
class ProfileFlow;
class ProfileFlowStateBase;
class ProfileHeader;
class ProfileTaskBase;
class ProfilePageBase;
class ContactsCacheCompatJob;
class AppLaunchJobBase;
class ProfileContactsPaData;
class ProfileFriendListData;
class ProfileMyHistoryData;
class ProfileHistoryData;
class ProfileSessionMembersData;

/* ---------------- Module Globals (matching Sony .data/.bss layout) ---------------- */

static Plugin *s_launcherPlugin = NULL;
static bool s_poolReady = false;
static Plugin::ModuleInterface s_moduleInterface;

static ProfileApp *s_app = NULL;
static ProfileHeader *s_activeHeader = NULL;
static ui::Widget *s_headerPage = NULL;
static ui::Widget *s_headerCloseBtn = NULL;
static ui::Widget *s_headerBackBtn = NULL;
static ui::Widget *s_headerOptionBtn = NULL;
static bool s_headerBackVisible = false;
static bool s_headerOptionVisible = false;

static job::JobQueue *s_contactsCacheQueue = NULL;
static SubPluginHost *s_activeSubPluginHost = NULL;
static void (*s_subPluginClockCb)(int32_t, void *) = NULL;
static void *s_subPluginClockArg = NULL;

static ProfileContactsPaData *s_contactsPaData = NULL;
static ProfileFriendListData *s_friendListData = NULL;
static ProfileMyHistoryData *s_myHistoryData = NULL;
static ProfileHistoryData *s_historyData = NULL;
static ProfileSessionMembersData *s_sessionMembersData = NULL;
static ProfileTargetStack *s_targetStack = NULL;

static int32_t s_transitionMode = 1;
static job::JobQueue *s_appLaunchQueue = NULL;
static Callback0 *s_appLaunchPendingDoneCb = NULL;

static memory::HeapAllocator *s_profileHeap = NULL;
static graph::SurfacePool *s_profileSurfacePool = NULL;
static job::JobQueue *s_profileJobQueue = NULL;
static bool s_npBasicInitialized = false;

/* Legacy M1 bridge pointer kept alive until M2B replaces WebAPI/data consumers */

static void ProfileAppAbort();
static ProfileSubInterface s_profileSubInterface = {
	ProfileAppAbort
};

static void ProfileEnvInit();
static void ProfileEnvTerm();
static void CloseAllProfilePages();
static void CloseAllProfileOverlays();
static void ProfileHeaderBarInit();
static void ProfileHeaderBarTerm();
static void ProfileHeaderBarShow(int32_t mode);
static void ProfileHeaderBarHide(int32_t mode);
static ui::Widget *ProfileHeaderBarGetButton(int32_t id);
static void ProfileHeaderBarDisableBackButton();
static void ProfileHeaderBarRestoreBackButton();
static void ContactsCacheCompatInit(job::JobQueue *queue);
static void ContactsCacheCompatTerm();
static void ContactsCacheCompatEnqueue(ContactsCacheCompatJob *job);
static void AppLaunchInit(job::JobQueue *queue);
static void AppLaunchTerm();
static bool AppLaunchIsBusy();
static void AppLaunchWaitOrInvoke(Callback0 *cb);
static void AppLaunchEnqueue(AppLaunchJobBase *job);
static void NpBasicSysInit();
static void NpBasicSysTerm();
static void SysmoduleGroupInit();
static void SysmoduleGroupTerm();
static void DestroyAllDataSingletons();
static void CreateTargetStack();
static void DestroyTargetStack();
static void CreateContactsPaData();
static void DestroyContactsPaData();
static void CreateFriendListData();
static void DestroyFriendListData();
static void CreateMyHistoryData();
static void DestroyMyHistoryData();
static void CreateHistoryData();
static void DestroyHistoryData();
static void CreateSessionMembersData(const ProfileSessionBase *session);
static void DestroySessionMembersData();

/* ---------------- Data Singletons & List Caches (0x8100ad24..0x8100dc96) ---------------- */

/* 48B (align 8): contacts PA selected user + activity ID (0x8100ad24..0x8100adcc) */
class ProfileContactsPaData {
public:
	ProfileContactsPaData()
		: m_activityId(0)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~ProfileContactsPaData() {}

	void SetNpId(const SceNpId *npId)
	{
		sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	}

	void SetActivityId(const uint64_t *activityId)
	{
		m_activityId = *activityId;
	}

	SceNpId m_npId;
	uint64_t m_activityId;
};
typedef char ProfileContactsPaDataSize[sizeof(ProfileContactsPaData) == 48 ? 1 : -1];

/* 88B (align 8): friend list data singleton (0x8100adee..0x8100aeec) */
class ProfileFriendListData {
public:
	ProfileFriendListData()
		: m_cache(),
		  m_selectedIndex(-1)
	{
		m_cache.SetSortMode(6);
	}
	virtual ~ProfileFriendListData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		const FriendUserProfile &prof = m_cache.GetProfileAt(index);
		if (prof.m_relation == 0)
			return kErrLibNotReady;
		if (s_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const FriendUserProfile *GetSelected()
	{
		return &m_cache.GetProfileAt(m_selectedIndex);
	}

	FriendListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileFriendListDataSize[sizeof(ProfileFriendListData) == 88 ? 1 : -1];

/* 56B (align 8): history item in SceFriendProfileHistoryList (0x8100aeec..0x8100afe6) */
struct HistoryListItem {
	HistoryListItem()
		: m_valid(false),
		  m_titleName(),
		  m_commId(),
		  m_iconUrl(),
		  m_timestamp(0)
	{
	}
	virtual ~HistoryListItem() {}

	bool m_valid;
	paf::string m_titleName;
	paf::string m_commId;
	paf::string m_iconUrl;
	uint64_t m_timestamp;
};
typedef char HistoryListItemSize[sizeof(HistoryListItem) == 56 ? 1 : -1];

static HistoryListItem s_emptyHistoryItem;

/* 24B: cached page inside HistoryListCache */
struct HistoryListPage {
	HistoryListPage()
		: m_startOffset(-1),
		  m_items()
	{
	}
	virtual ~HistoryListPage() {}

	void Clear()
	{
		m_items.clear();
		m_startOffset = -1;
	}

	int32_t m_startOffset;
	paf::vector<HistoryListItem> m_items;
};

/* 64B (align 8): SceFriendProfileHistoryList LRU page cache (0x8100b18e..0x8100b4d2) */
class HistoryListCache {
public:
	HistoryListCache()
		: m_mutex("SceFriendProfileHistoryList", 0),
		  m_pages(),
		  m_fetchingPage(NULL),
		  m_totalCount(-1)
	{
		for (int i = 0; i < 3; ++i)
			m_pages.push_back(new HistoryListPage());
	}

	virtual ~HistoryListCache()
	{
		for (paf::list<HistoryListPage *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		if (m_fetchingPage != NULL)
			delete m_fetchingPage;
	}

	const HistoryListItem &GetAt(int32_t index)
	{
		m_mutex.Lock();
		if (m_totalCount >= 0) {
			for (paf::list<HistoryListPage *>::iterator it = m_pages.begin();
			     it != m_pages.end(); ++it) {
				HistoryListPage *page = *it;
				if (page->m_startOffset >= 0 && index >= page->m_startOffset &&
				    index < page->m_startOffset +
						    static_cast<int32_t>(page->m_items.size())) {
					HistoryListItem &item =
						page->m_items[static_cast<size_t>(
							index - page->m_startOffset)];
					m_pages.erase(it);
					m_pages.push_front(page);
					m_mutex.Unlock();
					return item;
				}
			}
		}
		m_mutex.Unlock();
		return s_emptyHistoryItem;
	}

	paf::thread::RMutex m_mutex;
	paf::list<HistoryListPage *> m_pages;
	HistoryListPage *m_fetchingPage;
	int32_t m_totalCount;
};

/* 80B (align 8): my-history data singleton (0x8100b4fc..0x8100b5f0) */
class ProfileMyHistoryData {
public:
	ProfileMyHistoryData()
		: m_cache(),
		  m_selectedIndex(-1)
	{
	}
	virtual ~ProfileMyHistoryData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		if (!m_cache.GetAt(index).m_valid)
			return kErrLibNotReady;
		if (s_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const HistoryListItem &GetSelected()
	{
		return m_cache.GetAt(m_selectedIndex);
	}

	HistoryListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileMyHistoryDataSize[sizeof(ProfileMyHistoryData) == 80 ? 1 : -1];

/* 96B (align 8): played-with user item in SceFriendProfileMyHistoryList (0x8100b5f0..0x8100b6f8) */
struct MyHistoryListItem {
	MyHistoryListItem()
		: m_relation(0),
		  m_avatarUrl(),
		  m_panelBgColor(FRIEND_SELECT_DEFAULT_PANEL_COLOR),
		  m_panelUrl(),
		  m_isPlus(false),
		  m_titleName(),
		  m_timestamp(0)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~MyHistoryListItem() {}

	int32_t m_relation;
	SceNpId m_npId;
	paf::string m_avatarUrl;
	uint32_t m_panelBgColor;
	paf::string m_panelUrl;
	bool m_isPlus;
	paf::string m_titleName;
	uint64_t m_timestamp;
};
typedef char MyHistoryListItemSize[sizeof(MyHistoryListItem) == 96 ? 1 : -1];

static MyHistoryListItem s_emptyMyHistoryItem;

/* 28B: cached page inside MyHistoryListCache */
struct MyHistoryListPage {
	MyHistoryListPage()
		: m_startOffset(-1),
		  m_items(),
		  m_scratchItem(NULL)
	{
	}
	virtual ~MyHistoryListPage()
	{
		Clear();
	}

	void Clear()
	{
		m_items.clear();
		m_startOffset = -1;
		if (m_scratchItem != NULL) {
			delete m_scratchItem;
			m_scratchItem = NULL;
		}
	}

	int32_t m_startOffset;
	paf::vector<MyHistoryListItem> m_items;
	MyHistoryListItem *m_scratchItem;
};

/* 64B (align 8): SceFriendProfileMyHistoryList LRU page cache (0x8100bb5a..0x8100be28) */
class MyHistoryListCache {
public:
	MyHistoryListCache()
		: m_mutex("SceFriendProfileMyHistoryList", 0),
		  m_pages(),
		  m_fetchingPage(NULL),
		  m_totalCount(-1)
	{
		for (int i = 0; i < 3; ++i)
			m_pages.push_back(new MyHistoryListPage());
	}

	virtual ~MyHistoryListCache()
	{
		for (paf::list<MyHistoryListPage *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		if (m_fetchingPage != NULL)
			delete m_fetchingPage;
	}

	const MyHistoryListItem &GetAt(int32_t index)
	{
		m_mutex.Lock();
		if (m_totalCount >= 0) {
			for (paf::list<MyHistoryListPage *>::iterator it = m_pages.begin();
			     it != m_pages.end(); ++it) {
				MyHistoryListPage *page = *it;
				if (page->m_startOffset >= 0 && index >= page->m_startOffset &&
				    index < page->m_startOffset +
						    static_cast<int32_t>(page->m_items.size())) {
					MyHistoryListItem &item =
						page->m_items[static_cast<size_t>(
							index - page->m_startOffset)];
					m_pages.erase(it);
					m_pages.push_front(page);
					m_mutex.Unlock();
					return item;
				}
			}
		}
		m_mutex.Unlock();
		return s_emptyMyHistoryItem;
	}

	paf::thread::RMutex m_mutex;
	paf::list<MyHistoryListPage *> m_pages;
	MyHistoryListPage *m_fetchingPage;
	int32_t m_totalCount;
};

/* 80B (align 8): played-with history data singleton (0x8100be50..0x8100bf4e) */
class ProfileHistoryData {
public:
	ProfileHistoryData()
		: m_cache(),
		  m_selectedIndex(-1)
	{
	}
	virtual ~ProfileHistoryData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		if (m_cache.GetAt(index).m_relation == 0)
			return kErrLibNotReady;
		if (s_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const SceNpId *GetSelectedNpId()
	{
		const MyHistoryListItem &item = m_cache.GetAt(m_selectedIndex);
		if (item.m_relation != 0)
			return &item.m_npId;
		return NULL;
	}

	MyHistoryListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileHistoryDataSize[sizeof(ProfileHistoryData) == 80 ? 1 : -1];

/* 72B: session member item in SceFriendProfileSessionMemberList (0x8100d50a..0x8100d5f8) */
struct SessionMemberListItem {
	SessionMemberListItem()
		: m_avatarUrl(),
		  m_panelBgColor(FRIEND_SELECT_DEFAULT_PANEL_COLOR),
		  m_panelUrl(),
		  m_platform(3)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~SessionMemberListItem() {}

	SceNpId m_npId;
	paf::string m_avatarUrl;
	uint32_t m_panelBgColor;
	paf::string m_panelUrl;
	int32_t m_platform;
};
typedef char SessionMemberListItemSize[sizeof(SessionMemberListItem) == 72 ? 1 : -1];

static SessionMemberListItem s_emptySessionMemberItem;

/* 32B: cached page inside SessionMemberListCache */
struct SessionMemberListPage {
	explicit SessionMemberListPage(const paf::vector<ProfileSessionMemberBasic> *members)
		: m_members(members),
		  m_startOffset(-1),
		  m_items(),
		  m_scratchItem(NULL)
	{
	}
	virtual ~SessionMemberListPage()
	{
		Clear();
	}

	void Clear()
	{
		m_items.clear();
		m_startOffset = -1;
		if (m_scratchItem != NULL) {
			delete m_scratchItem;
			m_scratchItem = NULL;
		}
	}

	const paf::vector<ProfileSessionMemberBasic> *m_members;
	int32_t m_startOffset;
	paf::vector<SessionMemberListItem> m_items;
	SessionMemberListItem *m_scratchItem;
};

/* 56B (align 8): SceFriendProfileSessionMemberList LRU cache (0x8100d998..0x8100dc6c) */
class SessionMemberListCache {
public:
	explicit SessionMemberListCache(const paf::vector<ProfileSessionMemberBasic> *members)
		: m_members(members),
		  m_mutex("SceFriendProfileSessionMemberList", 0),
		  m_pages(),
		  m_fetchingPage(NULL)
	{
		for (int i = 0; i < 3; ++i)
			m_pages.push_back(new SessionMemberListPage(m_members));
	}

	virtual ~SessionMemberListCache()
	{
		for (paf::list<SessionMemberListPage *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			if (*it != NULL)
				delete *it;
		}
		if (m_fetchingPage != NULL)
			delete m_fetchingPage;
	}

	const SessionMemberListItem &GetAt(int32_t index)
	{
		m_mutex.Lock();
		for (paf::list<SessionMemberListPage *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			SessionMemberListPage *page = *it;
			if (page->m_startOffset >= 0 && index >= page->m_startOffset &&
			    index < page->m_startOffset +
					    static_cast<int32_t>(page->m_items.size())) {
				SessionMemberListItem &item =
					page->m_items[static_cast<size_t>(
						index - page->m_startOffset)];
				m_pages.erase(it);
				m_pages.push_front(page);
				m_mutex.Unlock();
				return item;
			}
		}
		m_mutex.Unlock();
		return s_emptySessionMemberItem;
	}

	const paf::vector<ProfileSessionMemberBasic> *m_members;
	paf::thread::RMutex m_mutex;
	paf::list<SessionMemberListPage *> m_pages;
	SessionMemberListPage *m_fetchingPage;
};

/* 72B (align 8): session members data singleton (0x8100bf4e..0x8100c058) */
class ProfileSessionMembersData {
public:
	explicit ProfileSessionMembersData(const paf::vector<ProfileSessionMemberBasic> *members)
		: m_cache(members),
		  m_selectedIndex(-1)
	{
	}
	virtual ~ProfileSessionMembersData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		if (m_cache.GetAt(index).m_npId.handle.data[0] == '\0')
			return kErrLibNotReady;
		if (s_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const SceNpId *GetSelectedNpId()
	{
		const SessionMemberListItem &item = m_cache.GetAt(m_selectedIndex);
		if (item.m_npId.handle.data[0] != '\0')
			return &item.m_npId;
		return NULL;
	}

	SessionMemberListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileSessionMembersDataSize[sizeof(ProfileSessionMembersData) == 72 ? 1 : -1];

/* Singleton lifecycle helpers (0x8100ad24..0x8100cd70) */
static void CreateContactsPaData()
{
	if (s_contactsPaData == NULL)
		s_contactsPaData = new ProfileContactsPaData();
}

static void DestroyContactsPaData()
{
	if (s_contactsPaData != NULL) {
		delete s_contactsPaData;
		s_contactsPaData = NULL;
	}
}

static void CreateFriendListData()
{
	if (s_friendListData == NULL)
		s_friendListData = new ProfileFriendListData();
}

static void DestroyFriendListData()
{
	if (s_friendListData != NULL) {
		delete s_friendListData;
		s_friendListData = NULL;
	}
}

static void CreateMyHistoryData()
{
	if (s_myHistoryData == NULL)
		s_myHistoryData = new ProfileMyHistoryData();
}

static void DestroyMyHistoryData()
{
	if (s_myHistoryData != NULL) {
		delete s_myHistoryData;
		s_myHistoryData = NULL;
	}
}

static void CreateHistoryData()
{
	if (s_historyData == NULL)
		s_historyData = new ProfileHistoryData();
}

static void DestroyHistoryData()
{
	if (s_historyData != NULL) {
		delete s_historyData;
		s_historyData = NULL;
	}
}

static void CreateSessionMembersData(const ProfileSessionBase *session)
{
	if (s_sessionMembersData == NULL)
		s_sessionMembersData = new ProfileSessionMembersData(&session->m_members);
}

static void DestroySessionMembersData()
{
	if (s_sessionMembersData != NULL) {
		delete s_sessionMembersData;
		s_sessionMembersData = NULL;
	}
}

static void CreateTargetStack()
{
	if (s_targetStack == NULL)
		s_targetStack = new ProfileTargetStack();
}

static void DestroyTargetStack()
{
	if (s_targetStack != NULL) {
		delete s_targetStack;
		s_targetStack = NULL;
	}
}

/* 0x8100adce: Destroy all 6 global data singletons */
static void DestroyAllDataSingletons()
{
	DestroySessionMembersData();
	DestroyContactsPaData();
	DestroyFriendListData();
	DestroyHistoryData();
	DestroyMyHistoryData();
	DestroyTargetStack();
}

/* ---------------- ProfileHeaderBar & ProfileHeader (0x8100127c..0x81001f38) ---------------- */

static void OnHeaderBarButton(int32_t type, ui::Handler *self, ui::Event *e, void *userData);

/* 0x81001da0: Text auto-fit listener reducing font size to 24pt when wrapping > 1 line */
class ProfileTextFitListener : public ui::EventListener {
public:
	ProfileTextFitListener(float expandedWidth, float shiftX)
		: m_expandedWidth(expandedWidth),
		  m_shiftX(shiftX)
	{
	}
	virtual ~ProfileTextFitListener() {}

	virtual int32_t Do(int32_t type, ui::Handler *self, ui::Event *e)
	{
		(void)type;
		(void)e;
		ui::Text *text = static_cast<ui::Text *>(self);
		float fontSize = 0.0f;
		text->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, fontSize);
		uint32_t lines = 0;
		if (fontSize != 24.0f) {
			text->GetLineCount(lines);
			if (lines > 1u) {
				scePafWidgetSetFontSize(text, 24.0f,
							graph::TextStyleAttribute_Point, 0, 0);
				math::v4 sz = *text->GetSize(0);
				sz.set_x(m_expandedWidth);
				text->SetSize(sz, NULL, 0, 0x10004, 0.0f, NULL, NULL);
				if (m_shiftX > 0.0f) {
					math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
					math::v4 pos = text->GetPos(0, NULL, zero);
					pos.set_x(pos.extract_x() + m_shiftX);
					text->SetPos(pos, NULL, 0, 0x10000, 0.0f, NULL, NULL);
				}
				return 0;
			}
		}
		text->DeleteEventListener(ui::Handler::CB_STATE_READY, this);
		text->Show(0xff, NULL, NULL, 0.0f);
		return 0;
	}

	float m_expandedWidth;
	float m_shiftX;
};

/* 0x81001b4a..0x81001da0: ProfileHeader (8 bytes) */
class ProfileHeader {
public:
	ProfileHeader()
		: m_callback(NULL)
	{
		s_activeHeader = this;
	}

	virtual ~ProfileHeader()
	{
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
		if (s_activeHeader == this)
			s_activeHeader = NULL;
	}

	/* 0x81001bea */
	void SetOptionVisible(bool visible)
	{
		if (visible) {
			if (!s_headerOptionVisible) {
				s_headerOptionVisible = true;
				ScePafWidget_44B22ACA(s_headerOptionBtn,
						      common::transition::Type_Reset,
						      0.0f, NULL, NULL);
			}
		} else if (s_headerOptionVisible) {
			FriendLibPopupDismiss(-1);
			s_headerOptionVisible = false;
			ScePafWidget_F1176ACC(s_headerOptionBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}
	}

	/* 0x81001c58 */
	void Configure(const ProfileHeaderParam &param)
	{
		if (m_callback != NULL)
			delete m_callback;
		m_callback = param.callback;
		if (s_activeHeader != this)
			return;

		if (param.showClose) {
			ScePafWidget_44B22ACA(s_headerCloseBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		} else {
			ScePafWidget_F1176ACC(s_headerCloseBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}

		if (param.showBack) {
			if (!s_headerBackVisible) {
				s_headerBackVisible = true;
				ScePafWidget_44B22ACA(s_headerBackBtn,
						      common::transition::Type_Reset,
						      0.0f, NULL, NULL);
			}
		} else if (s_headerBackVisible) {
			s_headerBackVisible = false;
			ScePafWidget_F1176ACC(s_headerBackBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}

		if (param.showClose && !param.showBack)
			ScePafWidget_21125870(s_headerCloseBtn, kHeaderKeycodeCancel);
		else
			ScePafWidget_164BFFA5(s_headerCloseBtn, kHeaderKeycodeCancel);

		if (param.showOption) {
			if (!s_headerOptionVisible) {
				s_headerOptionVisible = true;
				ScePafWidget_44B22ACA(s_headerOptionBtn,
						      common::transition::Type_Reset,
						      0.0f, NULL, NULL);
			}
		} else if (s_headerOptionVisible) {
			FriendLibPopupDismiss(-1);
			s_headerOptionVisible = false;
			ScePafWidget_F1176ACC(s_headerOptionBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}
	}

	Callback1<int32_t> *m_callback;
};

/* 0x81001b2e: Header bar button click callback forwarding to active ProfileHeader */
static void OnHeaderBarButton(int32_t type, ui::Handler *self, ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (s_activeHeader != NULL && s_activeHeader->m_callback != NULL) {
		s_activeHeader->m_callback->Invoke(
			static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
	}
}

/* 0x8100127c */
static void ProfileHeaderBarInit()
{
	s_headerPage = OpenProfilePage(IDParam(kRcoPageHeader), 3);
	s_headerCloseBtn = s_headerPage->FindChild(IDParam(kRcoBtnHeaderClose), 0);
	s_headerCloseBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
					   OnHeaderBarButton, (void *)0);
	s_headerBackBtn = s_headerPage->FindChild(IDParam(kRcoBtnHeaderBack), 0);
	s_headerBackBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
					  OnHeaderBarButton, (void *)1);
	s_headerOptionBtn = s_headerPage->FindChild(IDParam(kRcoBtnHeaderOption), 0);
	s_headerOptionBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
					    OnHeaderBarButton, (void *)2);
	s_headerBackBtn->Hide(0xff, NULL, NULL, 0.0f);
	s_headerOptionBtn->Hide(0xff, NULL, NULL, 0.0f);
	s_headerBackVisible = false;
	s_headerOptionVisible = false;
	s_headerPage->Hide(0xff, NULL, NULL, 0.0f);
}

/* 0x81001644 */
static void ProfileHeaderBarTerm()
{
	CloseProfilePage(IDParam(kRcoPageHeader));
	s_activeHeader = NULL;
	s_headerPage = NULL;
	s_headerCloseBtn = NULL;
	s_headerBackBtn = NULL;
	s_headerOptionBtn = NULL;
}

/* 0x810016fa */
static void ProfileHeaderBarShow(int32_t mode)
{
	if (s_headerPage != NULL && mode == 1) {
		s_headerPage->Show(0xff, NULL, NULL, 0.0f);
		ScePafCommon_6CF3A3C8(0.0f, s_headerPage,
				      common::transition::Type_SlideFromBottom1,
				      false, false);
	}
}

/* 0x81001770 */
static void ProfileHeaderBarHide(int32_t mode)
{
	if (s_headerPage != NULL && mode == 2) {
		float delay = ScePafCommon_B48C9BDC(0.0f, s_headerPage,
						    common::transition::Type_SlideFromBottom1,
						    false, false);
		s_headerPage->Hide(0.0f, delay);
	}
}

/* 0x810018a0 */
static void SetHeaderTitleWithFit(ui::Widget *widget, const wchar_t *text, float extraWidth)
{
	wstring cur;
	widget->GetString(cur, 0);
	wstring next(text);
	if (cur == next)
		return;

	float shiftX = 0.0f;
	widget->Hide(0xff, NULL, NULL, 0.0f);
	float width = widget->GetSize(0)->extract_x();
	if (extraWidth > 0.0f) {
		width += extraWidth;
		shiftX = extraWidth * 0.5f;
	}
	widget->AddEventListener(ui::Handler::CB_STATE_READY,
				 new ProfileTextFitListener(width, shiftX), false);
	widget->SetString(wstring(text));
}

/* 0x81001a52 */
static ui::Widget *ProfileHeaderBarGetButton(int32_t id)
{
	if (id > 0) {
		if (id <= 1)
			return s_headerBackBtn;
		if (id <= 2)
			return s_headerOptionBtn;
	} else if (id >= 0) {
		return s_headerCloseBtn;
	}
	return NULL;
}

/* 0x81001a8e */
static void ProfileHeaderBarDisableBackButton()
{
	if (s_headerBackBtn != NULL)
		s_headerBackBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
}

/* 0x81001aac */
static void ProfileHeaderBarRestoreBackButton()
{
	if (s_headerBackBtn != NULL) {
		s_headerBackBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		s_headerBackBtn->SetFocusDirectionWidget(3, NULL);
		s_headerBackBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
						  OnHeaderBarButton, (void *)1);
	}
}

/* ---------------- ContactsCacheCompat (0x8100a624..0x8100a826) ---------------- */

/* 32B: base job item for contacts cache compat (0x8100a74a..0x8100a806) */
class ContactsCacheCompatJob : public job::JobItem {
public:
	explicit ContactsCacheCompatJob(Callback1<int32_t> *cb)
		: job::JobItem("SceFriendProfileContactsCacheCompat", NULL),
		  m_callback(cb)
	{
	}

	virtual ~ContactsCacheCompatJob()
	{
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			result = -1;
		NotifyCallback(result);
	}

	virtual void NotifyCallback(int32_t result)
	{
		if (m_callback != NULL) {
			Callback1<int32_t> *cb = m_callback;
			m_callback = NULL;
			cb->Invoke(result);
			delete cb;
		}
	}

	Callback1<int32_t> *m_callback;
};

/* 0x8100a806: init FriendsImageCache on worker queue */
class ContactsCacheInitJob : public ContactsCacheCompatJob {
public:
	explicit ContactsCacheInitJob(Callback1<int32_t> *cb)
		: ContactsCacheCompatJob(cb)
	{
	}
	virtual ~ContactsCacheInitJob() {}

	virtual int32_t Run()
	{
		paf::string mountPoint;
		if (GetFriendsDbMountPoint(mountPoint) >= 0) {
			return GetFriendsImageCache()->Initialize(
				ProfileGetSurfacePool(), mountPoint.c_str());
		}
		return GetFriendsImageCache()->Initialize(ProfileGetSurfacePool(), NULL);
	}
};

/* 0x8100a81a: term FriendsImageCache on worker queue */
class ContactsCacheTermJob : public ContactsCacheCompatJob {
public:
	explicit ContactsCacheTermJob(Callback1<int32_t> *cb)
		: ContactsCacheCompatJob(cb)
	{
	}
	virtual ~ContactsCacheTermJob() {}

	virtual int32_t Run()
	{
		return GetFriendsImageCache()->Terminate();
	}
};

/* 0x8100a624 */
static void ContactsCacheCompatInit(job::JobQueue *queue)
{
	s_contactsCacheQueue = queue;
	if (s_contactsCacheQueue == NULL)
		s_contactsCacheQueue = ProfileGetJobQueue();
}

/* 0x8100a642 */
static void ContactsCacheCompatTerm()
{
	if (s_contactsCacheQueue->NumItems() != 0)
		s_contactsCacheQueue->WaitEmpty();
	s_contactsCacheQueue = NULL;
}

/* 0x8100a674 */
static void ContactsCacheCompatEnqueue(ContactsCacheCompatJob *job)
{
	if (job == NULL)
		return;
	if (s_contactsCacheQueue != NULL) {
		common::SharedPtr<job::JobItem> item(job);
		s_contactsCacheQueue->Enqueue(item);
	} else {
		job->NotifyCallback(kErrLibBusy);
		delete job;
	}
}

/* ---------------- AppLaunchJobQueue (0x8100e348..0x8100e560) ---------------- */

class AppLaunchJobBase : public job::JobItem {
public:
	explicit AppLaunchJobBase(Callback1<int32_t> *cb)
		: job::JobItem("SceFriendProfileAppLaunch", NULL),
		  m_callback(cb)
	{
	}

	virtual ~AppLaunchJobBase()
	{
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			result = -1;
		NotifyCallback(result);
	}

	virtual void NotifyCallback(int32_t result)
	{
		if (m_callback != NULL) {
			Callback1<int32_t> *cb = m_callback;
			m_callback = NULL;
			cb->Invoke(result);
			delete cb;
		}
	}

	Callback1<int32_t> *m_callback;
};

/* 0x8100e348 */
static void AppLaunchInit(job::JobQueue *queue)
{
	s_appLaunchQueue = queue;
	if (s_appLaunchQueue == NULL)
		s_appLaunchQueue = ProfileGetJobQueue();
	s_appLaunchPendingDoneCb = NULL;
}

/* 0x8100e372 */
static void AppLaunchTerm()
{
	if (s_appLaunchQueue->NumItems() != 0)
		s_appLaunchQueue->WaitEmpty();
	s_appLaunchQueue = NULL;
	if (s_appLaunchPendingDoneCb != NULL) {
		delete s_appLaunchPendingDoneCb;
		s_appLaunchPendingDoneCb = NULL;
	}
}

/* 0x8100e3c4 */
static bool AppLaunchIsBusy()
{
	if (s_appLaunchQueue != NULL)
		return s_appLaunchQueue->NumItems() != 0;
	return false;
}

/* 0x8100e3e2 */
static void AppLaunchWaitOrInvoke(Callback0 *cb)
{
	if (cb == NULL)
		return;
	if (s_appLaunchQueue != NULL && s_appLaunchQueue->NumItems() != 0) {
		if (s_appLaunchPendingDoneCb != NULL)
			delete s_appLaunchPendingDoneCb;
		s_appLaunchPendingDoneCb = cb;
	} else {
		cb->Invoke();
		delete cb;
	}
}

/* 0x8100e430 */
static void AppLaunchEnqueue(AppLaunchJobBase *job)
{
	if (job == NULL)
		return;
	if (s_appLaunchQueue != NULL) {
		common::SharedPtr<job::JobItem> item(job);
		s_appLaunchQueue->Enqueue(item);
	} else {
		job->NotifyCallback(kErrLibBusy);
		delete job;
	}
}

/* ---------------- NpBasicSys & SysmoduleGroup (0x8100f19c..0x81010e20) ---------------- */

/* 0x8100f19c */
static void NpBasicSysInit()
{
	if (IsProfileNormalMode()) {
		int mode = IsProfileAppMode() ? 1 : 0;
		if (SceNpBasic_999CC1E9(&mode) >= 0)
			s_npBasicInitialized = true;
	}
}

/* 0x8100f1ec */
static void NpBasicSysTerm()
{
	if (s_npBasicInitialized) {
		sceNpBasicTerm();
		s_npBasicInitialized = false;
	}
}

/* 0x81010dc8 */
static void SysmoduleGroupInit()
{
	ProfileLoadSysmodule(kSysmodNpTrophy);
	ProfileLoadSysmodule(kSysmodNpBasic);
	ProfileLoadSysmodule(kSysmodNpUtil);
	ProfileLoadSysmodule(kSysmodNpActivity);
}

/* 0x81010df4 */
static void SysmoduleGroupTerm()
{
	ProfileUnloadSysmodule(kSysmodNpActivity);
	ProfileUnloadSysmodule(kSysmodNpUtil);
	ProfileUnloadSysmodule(kSysmodNpBasic);
	ProfileUnloadSysmodule(kSysmodNpTrophy);
}

/* ---------------- ProfileTaskBase & ProfilePageBase (0x8100dc9a..0x8100e348) ---------------- */

/* 16B: base class for flow tasks and pages (vtable 5 slots: D1, D0, Start, Finish, Abort) */
class ProfileTaskBase {
public:
	ProfileTaskBase()
		: m_finishCb(NULL),
		  m_result(0x7FFFFFFF),
		  m_closing(false)
	{
	}

	virtual ~ProfileTaskBase() {}

	/* 0x8100dce4 (slot 2) */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		m_finishCb = finishCb;
	}

	/* 0x8100dce8 (slot 3) */
	virtual void Finish()
	{
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		CloseAllProfileOverlays();
		if (m_finishCb != NULL) {
			Callback1<int32_t> *cb = m_finishCb;
			int32_t res = m_result;
			m_finishCb = NULL;
			cb->Invoke(res);
			delete cb;
		}
	}

	/* 0x8100dd1a (slot 4) */
	virtual void Abort()
	{
		m_result = -2;
		Finish();
	}

	Callback1<int32_t> *m_finishCb;
	int32_t m_result;
	bool m_closing;
};
typedef char ProfileTaskBaseSize[sizeof(ProfileTaskBase) == 16 ? 1 : -1];

/* 0x8100dd2c */
static void SetPageTransitionMode(int32_t mode)
{
	s_transitionMode = mode;
}

/* 48B: base class for the 8 profile UI pages (vtable 12 slots) */
class ProfilePageBase : public ProfileTaskBase {
public:
	explicit ProfilePageBase(const IDParam &pageId)
		: ProfileTaskBase(),
		  m_pageId(pageId),
		  m_page(NULL),
		  m_topGroup(NULL),
		  m_bodyGroup(NULL),
		  m_bottomGroup(NULL)
	{
	}

	virtual ~ProfilePageBase() {}

	/* 0x8100de18 (slot 2) */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		EnterPage();
	}

	/* 0x8100de2a (slot 3) */
	virtual void Finish()
	{
		if (FriendLibHasPendingImages()) {
			FriendLibCancelAllImages(
				new MemberCallback0<ProfilePageBase>(
					this, &ProfilePageBase::OnCancelImagesDone));
		} else if (AppLaunchIsBusy()) {
			AppLaunchWaitOrInvoke(
				new MemberCallback0<ProfilePageBase>(
					this, &ProfilePageBase::OnAppLaunchDone));
		} else {
			ProfileTaskBase::Finish();
		}
	}

	/* 0x8100deb6 (slot 4) */
	virtual void Abort()
	{
		if (m_result == 0x7FFFFFFF)
			ExitPage(-2);
		else
			m_result = -2;
	}

	/* 0x8100df94 (slot 5) */
	virtual void EnterPage()
	{
		m_page = OpenProfilePage(m_pageId, 2);
		m_topGroup = m_page->FindChild(IDParam(kRcoPageGroupTop), 0);
		m_bodyGroup = m_page->FindChild(IDParam(kRcoPageGroupBody), 0);
		m_bottomGroup = m_page->FindChild(IDParam(kRcoPageGroupBottom), 0);
		OnOpen();
		FriendLibClockRegister(
			new MemberClockListener<ProfilePageBase>(
				this, &ProfilePageBase::OnClockChanged));
		PlayEnterTransition();
	}

	/* 0x8100e272 (slot 6) */
	virtual void ExitPage(int32_t result)
	{
		m_result = result;
		m_closing = true;
		FriendLibCancelAllImages(NULL);
		FriendLibClockUnregister(this);
		inputdevice::Lock(kInputDeviceMaskAll);
		UpdateTransitionModeOnExit();
		PlayExitTransition();
	}

	/* slot 7 */
	virtual void OnOpen() = 0;

	/* 0x8100e29e (slot 8) */
	virtual void OnExitFinished()
	{
		m_page->KillTimer(ui::Handler::CB_TIMEOUT);
		CloseProfilePage(m_pageId);
		m_page = NULL;
		m_topGroup = NULL;
		m_bodyGroup = NULL;
		m_bottomGroup = NULL;
		inputdevice::Unlock(kInputDeviceMaskAll);
		m_closing = false;
		Finish();
	}

	/* 0x8100e2d0 (slot 9) */
	virtual void UpdateTransitionModeOnExit()
	{
		int32_t mode = 0;
		if (m_result != -2) {
			mode = 2;
			if (m_result >= 0) {
				mode = 3;
				if (m_result == 2)
					mode = 4;
			}
		}
		s_transitionMode = mode;
	}

	/* 0x8100e300 (slot 10) */
	virtual void OnHeaderButton(int32_t buttonId, void *userArg)
	{
		(void)userArg;
		if (m_result != 0x7FFFFFFF)
			return;
		if (buttonId > 0) {
			if (buttonId <= 1)
				ExitPage(2);
		} else if (buttonId >= 0) {
			ExitPage(-1);
		}
	}

	/* 0x8100e332 (slot 11) */
	virtual void OnClockChanged() {}

	/* 0x8100ded6 */
	void PlayEnterTransition()
	{
		if (s_transitionMode <= 2) {
			if (s_transitionMode == 1) {
				ProfileBgShow();
				ProfileHeaderBarShow(1);
				ScePafCommon_6CF3A3C8(0.0f, m_page,
						      common::transition::Type_SlideFromBottom1,
						      false, false);
			}
			return;
		}
		if (s_transitionMode <= 3) {
			if (m_topGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_bodyGroup,
						      common::transition::Type_3D_SlideFromFront,
						      false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		} else if (s_transitionMode <= 4) {
			if (m_topGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_bodyGroup,
						      common::transition::Type_3D_SlideToBack2,
						      false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		}
	}

	/* 0x8100e130 */
	void PlayExitTransition()
	{
		float waitTime = 0.0f;
		if (s_transitionMode <= 2) {
			if (s_transitionMode > 1) {
				ProfileBgHide();
				ProfileHeaderBarHide(2);
				waitTime = ScePafCommon_B48C9BDC(
					0.0f, m_page,
					common::transition::Type_SlideFromBottom1,
					false, false);
			}
		} else if (s_transitionMode <= 3) {
			if (m_topGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				waitTime = ScePafCommon_6CF3A3C8(
					0.0f, m_bodyGroup,
					common::transition::Type_3D_SlideToBack2,
					false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		} else if (s_transitionMode <= 4) {
			if (m_topGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				waitTime = ScePafCommon_B48C9BDC(
					0.0f, m_bodyGroup,
					common::transition::Type_3D_SlideFromFront,
					false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		}

		if (waitTime > 0.0f) {
			m_page->SetTimerListener(
				ui::Handler::CB_TIMEOUT, waitTime,
				new MemberEventListener<ProfilePageBase>(
					this, &ProfilePageBase::OnExitTimer, NULL));
		} else {
			OnExitFinished();
		}
	}

	/* 0x8100e2f6 */
	void OnExitTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userData)
	{
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		OnExitFinished();
	}

	/* 0x8100e334 */
	void OnCancelImagesDone(void *arg)
	{
		(void)arg;
		Finish();
	}

	/* 0x8100e33e */
	void OnAppLaunchDone(void *arg)
	{
		(void)arg;
		Finish();
	}

	IDParam m_pageId;
	ui::Widget *m_page;
	ui::Widget *m_topGroup;
	ui::Widget *m_bodyGroup;
	ui::Widget *m_bottomGroup;
};
typedef char ProfilePageBaseSize[sizeof(ProfilePageBase) == 48 ? 1 : -1];

/* ---------------- Concrete Tasks: Init / Close / ContactsPa / ContactsNear ---------------- */

/* 16B: ProfileInitTask (0x8100219c..0x81002294) */
class ProfileInitTask : public ProfileTaskBase {
public:
	ProfileInitTask() : ProfileTaskBase() {}
	virtual ~ProfileInitTask() {}

	/* 0x8100219c */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		TaskMemberCallback1<ProfileInitTask, int32_t> *cb =
			new TaskMemberCallback1<ProfileInitTask, int32_t>(
				this, &ProfileInitTask::OnSelfNpIdDone);
		FriendLibStartTask(new FriendLibGetSelfNpIdTask(&g_selfNpId, cb));
	}

	/* 0x81002210 */
	void OnSelfNpIdDone(int32_t result, void *arg)
	{
		(void)arg;
		if (result == kErrNpOffline) {
			m_result = kErrNpOffline;
			Finish();
		} else if (result >= 0) {
			m_result = 0;
			Finish();
		} else {
			ProfileErrorShow(
				result,
				new MemberCallback0<ProfileInitTask>(
					this, &ProfileInitTask::OnErrorDismissed));
		}
	}

	/* 0x81002284 */
	void OnErrorDismissed(void *arg)
	{
		(void)arg;
		m_result = -3;
		Finish();
	}
};

/* 16B: ProfileCloseTask (0x8100a5d4..0x8100a624) */
class ProfileCloseTask : public ProfileTaskBase {
public:
	ProfileCloseTask() : ProfileTaskBase() {}
	virtual ~ProfileCloseTask() {}

	/* 0x8100a5d4 */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		FriendLibCancelAllImages(
			new MemberCallback0<ProfileCloseTask>(
				this, &ProfileCloseTask::OnCancelImagesDone));
	}

	/* 0x8100a614 */
	virtual void Abort() {}

	/* 0x8100a616 */
	void OnCancelImagesDone(void *arg)
	{
		(void)arg;
		m_result = 1;
		Finish();
	}
};

/* 156B: ProfileContactsPaTask (0x81002fe0..0x810034ec) */
class ProfileContactsPaTask : public ProfileTaskBase {
public:
	ProfileContactsPaTask()
		: ProfileTaskBase(),
		  m_header(),
		  m_host()
	{
	}
	virtual ~ProfileContactsPaTask() {}

	/* 0x81002fe0 */
	void OnPluginLoaded(Plugin *plugin)
	{
		if (m_result == -2) {
			Plugin *found = Plugin::Find("contacts_pa_plugin");
			if (found != NULL)
				Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
			return;
		}
		sce_paf_memcpy(&m_host.m_arg.m_npId, &s_targetStack->m_current.m_npId,
			       sizeof(SceNpId));
		sce_paf_strncpy(m_host.m_arg.m_pluginName, "contacts_pa_plugin",
				sizeof(m_host.m_arg.m_pluginName));
		sce_paf_strncpy(m_host.m_arg.m_viewName, "t_pa_list",
				sizeof(m_host.m_arg.m_viewName));
		uint64_t actId = s_contactsPaData->m_activityId;
		uint32_t extraSize = 0;
		if (actId != 0) {
			sce_paf_memcpy(m_host.m_arg.m_extraData, &actId, sizeof(actId));
			extraSize = sizeof(actId);
		}
		m_host.m_arg.m_extraDataSize = extraSize;
		ContactsPaPluginInterface *iface =
			static_cast<ContactsPaPluginInterface *>(plugin->GetInterface(1));
		if (iface != NULL)
			iface->openView(&m_host.m_arg);
	}

	/* 0x810030b6 */
	static void OnPluginLoadedStatic(Plugin *plugin)
	{
		ProfileContactsPaTask *self =
			static_cast<ProfileContactsPaTask *>(plugin->m_param);
		self->OnPluginLoaded(plugin);
	}

	/* 0x810030c4 */
	static void OnSubPluginEvent(int32_t eventCode, void *userArg)
	{
		ProfileContactsPaTask *self = static_cast<ProfileContactsPaTask *>(userArg);
		if (self->m_result != -2) {
			self->m_result = eventCode;
			self->m_closing = true;
			if (eventCode == 0) {
				s_contactsPaData->SetNpId(&self->m_host.m_arg.m_npId);
				uint64_t actId = 0;
				sce_paf_memcpy(&actId, self->m_host.m_arg.m_extraData,
					       sizeof(actId));
				s_contactsPaData->SetActivityId(&actId);
			}
		}
		Plugin *found = Plugin::Find("contacts_pa_plugin");
		if (found != NULL)
			Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
	}

	/* 0x8100313c */
	void OnPluginUnloaded()
	{
		ContactsCacheCompatEnqueue(
			new ContactsCacheTermJob(
				new MemberCallback1<ProfileContactsPaTask, int32_t>(
					this, &ProfileContactsPaTask::OnCacheTermDone)));
	}

	/* 0x8100319c */
	static void OnPluginUnloadedStatic(void *userdata)
	{
		static_cast<ProfileContactsPaTask *>(userdata)->OnPluginUnloaded();
	}

	/* 0x810031a4 */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = false;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = NULL;
		m_header.Configure(hdrParam);

		ProfileTargetInfo &cur = s_targetStack->m_current;
		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}
		m_host.Start(OnSubPluginEvent, this);
		FriendLibClearImageCache();
		ContactsCacheCompatEnqueue(
			new ContactsCacheInitJob(
				new MemberCallback1<ProfileContactsPaTask, int32_t>(
					this, &ProfileContactsPaTask::OnCacheInitDone)));
	}

	/* 0x81003314 */
	virtual void Finish()
	{
		m_host.Stop();
		ProfileTaskBase::Finish();
	}

	/* 0x81003328 */
	virtual void Abort()
	{
		m_result = -2;
		m_closing = true;
		Plugin *found = Plugin::Find("contacts_pa_plugin");
		if (found != NULL) {
			ContactsPaPluginInterface *iface =
				static_cast<ContactsPaPluginInterface *>(found->GetInterface(1));
			if (iface != NULL)
				iface->closeView("t_pa_list", 0);
		}
	}

	/* 0x81003360 */
	void OnPanelFetched(int32_t result, void *arg)
	{
		(void)arg;
		if (result >= 0) {
			ProfileTargetInfo &cur = s_targetStack->m_current;
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}
	}

	/* 0x8100337e */
	void LoadSubPlugin()
	{
		Plugin::InitParam initParam;
		initParam.name = "contacts_pa_plugin";
		initParam.caller_name = "friend_profile_plugin";
		initParam.resource_file = "vs0:data/external/cdlg/contacts_pa_plugin.rco";
		initParam.set_param_func = ContactsPaSetParam;
		initParam.init_func = ContactsPaInit;
		initParam.start_func = ContactsPaStart;
		initParam.stop_func = ContactsPaStop;
		initParam.exit_func = ContactsPaExit;
		Plugin *hostPlg = GetFriendProfilePlugin();
		initParam.draw_priority = hostPlg->m_draw_priority - 2;
		initParam.unload_callback = OnPluginUnloadedStatic;
		initParam.param = this;
		initParam.graphics_flag = kProfileSubGraphicsFlag;
		Plugin::LoadAsync(initParam, OnPluginLoadedStatic, Plugin::LoadUnloadOption_None);
	}

	/* 0x810034d2 */
	void OnCacheInitDone(int32_t result, void *arg)
	{
		(void)result;
		(void)arg;
		LoadSubPlugin();
	}

	/* 0x810034da */
	void OnCacheTermDone(int32_t result, void *arg)
	{
		(void)result;
		(void)arg;
		m_closing = false;
		Finish();
	}

	ProfileHeader m_header;
	SubPluginHost m_host;
};
typedef char ProfileContactsPaTaskSize[sizeof(ProfileContactsPaTask) == 156 ? 1 : -1];

/* 156B: ProfileContactsNearTask (0x81007548..0x81007824) */
class ProfileContactsNearTask : public ProfileTaskBase {
public:
	ProfileContactsNearTask()
		: ProfileTaskBase(),
		  m_header(),
		  m_host()
	{
	}
	virtual ~ProfileContactsNearTask() {}

	/* 0x81007548 */
	void OnPluginLoaded(Plugin *plugin)
	{
		if (m_result == -2) {
			Plugin *found = Plugin::Find("contacts_near_plugin");
			if (found != NULL)
				Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
			return;
		}
		sce_paf_memcpy(&m_host.m_arg.m_npId, &s_targetStack->m_current.m_npId,
			       sizeof(SceNpId));
		sce_paf_strncpy(m_host.m_arg.m_pluginName, "contacts_near_plugin",
				sizeof(m_host.m_arg.m_pluginName));
		sce_paf_strncpy(m_host.m_arg.m_viewName, "near_view",
				sizeof(m_host.m_arg.m_viewName));
		sce_paf_strncpy(reinterpret_cast<char *>(m_host.m_arg.m_extraData), "data",
				sizeof(m_host.m_arg.m_extraData));
		m_host.m_arg.m_extraDataSize = sce_paf_strlen("data");
		ContactsNearPluginInterface *iface =
			static_cast<ContactsNearPluginInterface *>(plugin->GetInterface(1));
		if (iface != NULL)
			iface->openView(&m_host.m_arg);
	}

	/* 0x810075e8 */
	static void OnPluginLoadedStatic(Plugin *plugin)
	{
		ProfileContactsNearTask *self =
			static_cast<ProfileContactsNearTask *>(plugin->m_param);
		self->OnPluginLoaded(plugin);
	}

	/* 0x810075f6 */
	static void OnSubPluginEvent(int32_t eventCode, void *userArg)
	{
		ProfileContactsNearTask *self = static_cast<ProfileContactsNearTask *>(userArg);
		if (self->m_result != -2)
			self->m_result = eventCode;
		Plugin *found = Plugin::Find("contacts_near_plugin");
		if (found != NULL)
			Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
	}

	/* 0x81007620 */
	static void OnPluginUnloadedStatic(void *userdata)
	{
		static_cast<ProfileContactsNearTask *>(userdata)->Finish();
	}

	/* 0x8100762a */
	void LoadSubPlugin()
	{
		Plugin::InitParam initParam;
		initParam.name = "contacts_near_plugin";
		initParam.caller_name = "friend_profile_plugin";
		initParam.resource_file = "vs0:data/external/cdlg/contacts_near_plugin.rco";
		initParam.set_param_func = ContactsNearSetParam;
		initParam.init_func = ContactsNearInit;
		initParam.start_func = ContactsNearStart;
		initParam.stop_func = ContactsNearStop;
		initParam.exit_func = ContactsNearExit;
		Plugin *hostPlg = GetFriendProfilePlugin();
		initParam.draw_priority = hostPlg->m_draw_priority - 2;
		initParam.unload_callback = OnPluginUnloadedStatic;
		initParam.param = this;
		initParam.graphics_flag = kProfileSubGraphicsFlag;
		Plugin::LoadAsync(initParam, OnPluginLoadedStatic, Plugin::LoadUnloadOption_None);
	}

	/* 0x8100777e */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = false;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = NULL;
		m_header.Configure(hdrParam);
		m_host.Start(OnSubPluginEvent, this);
		LoadSubPlugin();
	}

	/* 0x810077da */
	virtual void Finish()
	{
		m_host.Stop();
		ProfileTaskBase::Finish();
	}

	/* 0x810077ee */
	virtual void Abort()
	{
		m_result = -2;
		Plugin *found = Plugin::Find("contacts_near_plugin");
		if (found != NULL) {
			ContactsNearPluginInterface *iface =
				static_cast<ContactsNearPluginInterface *>(found->GetInterface(1));
			if (iface != NULL)
				iface->closeView("near_view", 0);
		}
	}

	ProfileHeader m_header;
	SubPluginHost m_host;
};
typedef char ProfileContactsNearTaskSize[sizeof(ProfileContactsNearTask) == 156 ? 1 : -1];

/* ---------------- 8 Concrete Profile Page Classes (M2A shells, fleshed out in M2B) ---------------- */

static void SyncLegacyProfileFromCurrent()
{
	if (g_activeProfileData == NULL)
		return;
	const SceNpId &npId = s_targetStack->m_current.m_npId;
	g_activeProfileData->npId = npId;
	sce_paf_strncpy(g_activeProfileData->onlineId, npId.handle.data,
			sizeof(g_activeProfileData->onlineId) - 1);
	g_activeProfileData->onlineId[sizeof(g_activeProfileData->onlineId) - 1] = '\0';
}

/* 0x81002294: ProfileAboutMePage */
class ProfileAboutMePage : public ProfilePageBase {
public:
	ProfileAboutMePage()
		: ProfilePageBase(IDParam(kRcoPageAboutMe)),
		  m_header(),
		  m_titleWidget(NULL),
		  m_bodyWidget(NULL),
		  m_langWidget(NULL),
		  m_extraWidget(NULL)
	{
	}
	virtual ~ProfileAboutMePage() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);
		ProfileTargetInfo &cur = s_targetStack->m_current;
		ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		if (m_titleWidget != NULL)
			SetHeaderTitleWithFit(m_titleWidget, GetProfileString(0x6F000000u), 0.0f);
	}

	virtual void ExitPage(int32_t result)
	{
		ProfilePageBase::ExitPage(result);
	}

	virtual void OnClockChanged() {}

	ProfileHeader m_header;
	ui::Widget *m_titleWidget;
	ui::Widget *m_bodyWidget;
	ui::Widget *m_langWidget;
	ui::Widget *m_extraWidget;
};

/* 0x810034ec: ProfileFriendListPage */
class ProfileFriendListPage : public ProfilePageBase {
public:
	ProfileFriendListPage()
		: ProfilePageBase(IDParam(kRcoPageFriendList)),
		  m_header(),
		  m_listView(NULL),
		  m_factory(NULL),
		  m_emptyText(NULL),
		  m_count(-1),
		  m_titleWidget(NULL)
	{
	}
	virtual ~ProfileFriendListPage() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);
		if (m_titleWidget != NULL)
			SetHeaderTitleWithFit(m_titleWidget, GetProfileString(0x6F000000u), 0.0f);
	}

	virtual void OnExitFinished()
	{
		ProfilePageBase::OnExitFinished();
	}

	virtual void OnClockChanged() {}

	ProfileHeader m_header;
	ui::Widget *m_listView;
	void *m_factory;
	ui::Widget *m_emptyText;
	int32_t m_count;
	ui::Widget *m_titleWidget;
};

/* 0x81004244: ProfileSession2Page */
class ProfileSession2Page : public ProfilePageBase {
public:
	ProfileSession2Page()
		: ProfilePageBase(IDParam(kRcoPageSession)),
		  m_header(),
		  m_listView(NULL),
		  m_factory(NULL),
		  m_joinBtn(NULL)
	{
	}
	virtual ~ProfileSession2Page() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);
		SyncLegacyProfileFromCurrent();
		if (g_activeProfileData != NULL) {
			paf::vector<SessionMemberEntry> members;
			FetchSessionMemberProfiles(g_activeProfileData, &members);
		}
	}

	virtual void OnExitFinished()
	{
		ProfilePageBase::OnExitFinished();
	}

	virtual void OnClockChanged() {}

	ProfileHeader m_header;
	ui::Widget *m_listView;
	void *m_factory;
	ui::Widget *m_joinBtn;
};

/* 0x81004fbc: ProfileMyHistoryPage */
class ProfileMyHistoryPage : public ProfilePageBase {
public:
	ProfileMyHistoryPage()
		: ProfilePageBase(IDParam(kRcoPageHistory)),
		  m_header(),
		  m_listView(NULL),
		  m_factory(NULL),
		  m_emptyText(NULL),
		  m_count(-1),
		  m_titleWidget(NULL)
	{
	}
	virtual ~ProfileMyHistoryPage() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);
		paf::vector<PlayedGameEntry> played;
		FetchPlayedGamesHistory(&g_selfNpId, true, &played);
	}

	virtual void OnExitFinished()
	{
		ProfilePageBase::OnExitFinished();
	}

	virtual void OnClockChanged() {}

	ProfileHeader m_header;
	ui::Widget *m_listView;
	void *m_factory;
	ui::Widget *m_emptyText;
	int32_t m_count;
	ui::Widget *m_titleWidget;
};

/* 0x81005a68: ProfileMyHistoryDetailPage */
class ProfileMyHistoryDetailPage : public ProfilePageBase {
public:
	ProfileMyHistoryDetailPage()
		: ProfilePageBase(IDParam(kRcoPageMyHistoryDetail)),
		  m_header(),
		  m_iconWidget(NULL),
		  m_timeWidget(NULL)
	{
	}
	virtual ~ProfileMyHistoryDetailPage() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);
		if (m_timeWidget != NULL) {
			SceDateTime dt;
			sce_paf_memset(&dt, 0, sizeof(dt));
			FriendLibSetTimeText(m_timeWidget, &dt);
		}
	}

	ProfileHeader m_header;
	ui::Widget *m_iconWidget;
	ui::Widget *m_timeWidget;
};

/* 0x810064e0: ProfileHistoryPage */
class ProfileHistoryPage : public ProfilePageBase {
public:
	ProfileHistoryPage()
		: ProfilePageBase(IDParam(kRcoPageHistory)),
		  m_header(),
		  m_listView(NULL),
		  m_factory(NULL),
		  m_emptyText(NULL),
		  m_count(-1),
		  m_titleWidget(NULL),
		  m_hasCleared(false)
	{
	}
	virtual ~ProfileHistoryPage() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = true;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);
		paf::vector<PlayedGameEntry> played;
		FetchPlayedGamesHistory(&s_targetStack->m_current.m_npId, false, &played);
	}

	virtual void OnExitFinished()
	{
		ProfilePageBase::OnExitFinished();
	}

	virtual void OnHeaderButton(int32_t buttonId, void *userArg)
	{
		if (buttonId == 2) {
			m_header.SetOptionVisible(!m_hasCleared);
			m_hasCleared = !m_hasCleared;
			return;
		}
		ProfilePageBase::OnHeaderButton(buttonId, userArg);
	}

	virtual void OnClockChanged() {}

	ProfileHeader m_header;
	ui::Widget *m_listView;
	void *m_factory;
	ui::Widget *m_emptyText;
	int32_t m_count;
	ui::Widget *m_titleWidget;
	bool m_hasCleared;
};

/* 0x81007824: ProfileSession1Page */
class ProfileSession1Page : public ProfilePageBase {
public:
	ProfileSession1Page()
		: ProfilePageBase(IDParam(kRcoPageSession)),
		  m_header(),
		  m_listView(NULL),
		  m_factory(NULL),
		  m_joinBtn(NULL)
	{
	}
	virtual ~ProfileSession1Page() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);
		SyncLegacyProfileFromCurrent();
		if (g_activeProfileData != NULL && !g_activeProfileData->sessionId.empty()) {
			WebApiFetchSessionDetail(g_activeProfileData->sessionId.c_str(),
						 "en", 0, g_activeProfileData);
		}
	}

	virtual void OnExitFinished()
	{
		ProfilePageBase::OnExitFinished();
	}

	virtual void OnClockChanged() {}

	ProfileHeader m_header;
	ui::Widget *m_listView;
	void *m_factory;
	ui::Widget *m_joinBtn;
};

/* 0x810083a8: ProfileMainPage */
class ProfileMainPage : public ProfilePageBase {
public:
	ProfileMainPage()
		: ProfilePageBase(IDParam(kRcoPageMain)),
		  m_header(),
		  m_listView(NULL),
		  m_factory(NULL),
		  m_updateBtn(NULL),
		  m_isSelf(false)
	{
	}
	virtual ~ProfileMainPage() {}

	virtual void OnOpen()
	{
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = s_targetStack->HasBack();
		hdrParam.showOption = true;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		SyncLegacyProfileFromCurrent();
		if (g_activeProfileData != NULL) {
			WebApiFetchProfile(g_activeProfileData->onlineId, g_activeProfileData);
			int privacyLevel = 0;
			if (CheckActivityNetPrivacy(g_activeProfileData->onlineId,
						    &privacyLevel) >= 0) {
				g_activeProfileData->activityPrivacyLevel = privacyLevel;
			}
		}
	}

	virtual void OnExitFinished()
	{
		ProfilePageBase::OnExitFinished();
	}

	virtual void OnHeaderButton(int32_t buttonId, void *userArg)
	{
		if (buttonId == 2) {
			/* Option actions: friend ops, privacy, app launch, grief report */
			if (g_activeProfileData != NULL) {
				if (g_activeProfileData->relation == kRelationSelf) {
					SetActivityNetPrivacy(
						g_activeProfileData->activityPrivacyLevel);
				} else if (g_activeProfileData->relation == kRelationBlocked) {
					ExecuteFriendOp(kFriendOpUnblockUser,
							g_activeProfileData->onlineId, NULL);
				} else if (m_isSelf) {
					LaunchProfileApp(kAppLaunchMessage, g_activeProfileData);
				} else {
					filelist::activityGriefReportProfile(
						&g_activeProfileData->npId);
				}
			}
			ProfileModalShow(0, paf::wstring(), &s_targetStack->m_current, NULL);
			return;
		}
		ProfilePageBase::OnHeaderButton(buttonId, userArg);
	}

	virtual void OnClockChanged() {}

	ProfileHeader m_header;
	ui::Widget *m_listView;
	void *m_factory;
	ui::Widget *m_updateBtn;
	bool m_isSelf;
};

/* ---------------- 12-State ProfileFlow State Machine (0x8100092c..0x81001278) ---------------- */

/* 8B: base state node (vtable 4 slots: D1, D0, CreateTask, NextState) */
class ProfileFlowStateBase {
public:
	ProfileFlowStateBase() : m_task(NULL) {}
	virtual ~ProfileFlowStateBase() {}

	virtual void CreateTask() = 0;
	virtual ProfileFlowStateBase *NextState(int32_t *result) = 0;

	ProfileTaskBase *m_task;
};

class InitFlowState;
class MainPageFlowState;
class FriendListFlowState;
class ContactsNearFlowState;
class HistoryFlowState;
class MyHistoryFlowState;
class MyHistoryDetailFlowState;
class ContactsPaFlowState;
class AboutMeFlowState;
class Session1FlowState;
class Session2FlowState;
class CloseFlowState;

/* 0x8108a748 / 0x81001278: CloseFlowState */
class CloseFlowState : public ProfileFlowStateBase {
public:
	virtual ~CloseFlowState() {}
	virtual void CreateTask() { m_task = new ProfileCloseTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result)
	{
		(void)result;
		return NULL;
	}
};

/* 0x8108a640 / 0x81000ba6: InitFlowState */
class InitFlowState : public ProfileFlowStateBase {
public:
	virtual ~InitFlowState() {}
	virtual void CreateTask() { m_task = new ProfileInitTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a658 / 0x81000bd6: MainPageFlowState */
class MainPageFlowState : public ProfileFlowStateBase {
public:
	virtual ~MainPageFlowState() {}
	virtual void CreateTask() { m_task = new ProfileMainPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a670 / 0x81000f26: FriendListFlowState */
class FriendListFlowState : public ProfileFlowStateBase {
public:
	virtual ~FriendListFlowState() {}
	virtual void CreateTask() { m_task = new ProfileFriendListPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a688 / 0x81000f9c: ContactsNearFlowState */
class ContactsNearFlowState : public ProfileFlowStateBase {
public:
	virtual ~ContactsNearFlowState() {}
	virtual void CreateTask() { m_task = new ProfileContactsNearTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6a0 / 0x81000fc8: HistoryFlowState */
class HistoryFlowState : public ProfileFlowStateBase {
public:
	virtual ~HistoryFlowState() {}
	virtual void CreateTask() { m_task = new ProfileHistoryPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6b8 / 0x8100103e: MyHistoryFlowState */
class MyHistoryFlowState : public ProfileFlowStateBase {
public:
	virtual ~MyHistoryFlowState() {}
	virtual void CreateTask() { m_task = new ProfileMyHistoryPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6d0 / 0x81001090: MyHistoryDetailFlowState */
class MyHistoryDetailFlowState : public ProfileFlowStateBase {
public:
	virtual ~MyHistoryDetailFlowState() {}
	virtual void CreateTask() { m_task = new ProfileMyHistoryDetailPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6e8 / 0x810010bc: ContactsPaFlowState */
class ContactsPaFlowState : public ProfileFlowStateBase {
public:
	virtual ~ContactsPaFlowState() {}
	virtual void CreateTask() { m_task = new ProfileContactsPaTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a700 / 0x81001156: AboutMeFlowState */
class AboutMeFlowState : public ProfileFlowStateBase {
public:
	virtual ~AboutMeFlowState() {}
	virtual void CreateTask() { m_task = new ProfileAboutMePage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a718 / 0x81001184: Session1FlowState */
class Session1FlowState : public ProfileFlowStateBase {
public:
	virtual ~Session1FlowState() {}
	virtual void CreateTask() { m_task = new ProfileSession1Page(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a730 / 0x810011fe: Session2FlowState */
class Session2FlowState : public ProfileFlowStateBase {
public:
	virtual ~Session2FlowState() {}
	virtual void CreateTask() { m_task = new ProfileSession2Page(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x81000ba6 */
ProfileFlowStateBase *InitFlowState::NextState(int32_t *result)
{
	if (*result != 0)
		return NULL;
	SetPageTransitionMode(1);
	return new MainPageFlowState();
}

/* 0x81000bd6 */
ProfileFlowStateBase *MainPageFlowState::NextState(int32_t *result)
{
	switch (*result) {
	case 0:
		CreateFriendListData();
		return new FriendListFlowState();
	case 3:
		return new AboutMeFlowState();
	case 4:
		CreateContactsPaData();
		return new ContactsPaFlowState();
	case 5:
		return new ContactsNearFlowState();
	case 6:
		CreateHistoryData();
		return new HistoryFlowState();
	case 7:
		CreateMyHistoryData();
		return new MyHistoryFlowState();
	case 8:
		CreateSessionMembersData(&s_targetStack->m_current.m_joinableSession);
		return new Session2FlowState();
	case 9:
		CreateSessionMembersData(&s_targetStack->m_current.m_primarySession);
		return new Session1FlowState();
	case 2: {
		int32_t backKind = 0;
		uint64_t backActId = 0;
		paf::string backSessionId;
		s_targetStack->Pop(&backKind, &backActId, &backSessionId);
		switch (backKind) {
		case 1:
			CreateFriendListData();
			return new FriendListFlowState();
		case 2:
			CreateContactsPaData();
			s_contactsPaData->SetActivityId(&backActId);
			return new ContactsPaFlowState();
		case 3:
			CreateHistoryData();
			return new HistoryFlowState();
		case 4:
			s_targetStack->m_current.m_primarySession.m_sessionId =
				backSessionId.c_str();
			CreateSessionMembersData(&s_targetStack->m_current.m_primarySession);
			return new Session1FlowState();
		case 5:
			s_targetStack->m_current.m_joinableSession.m_sessionId =
				backSessionId.c_str();
			CreateSessionMembersData(&s_targetStack->m_current.m_joinableSession);
			return new Session2FlowState();
		default:
			return NULL;
		}
	}
	default:
		return NULL;
	}
}

/* 0x81000f26 */
ProfileFlowStateBase *FriendListFlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const FriendUserProfile *sel = s_friendListData->GetSelected();
		s_targetStack->PushFromFriendProfile(1, sel);
		DestroyFriendListData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroyFriendListData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x81000f9c */
ProfileFlowStateBase *ContactsNearFlowState::NextState(int32_t *result)
{
	if (*result != 2)
		return NULL;
	return new MainPageFlowState();
}

/* 0x81000fc8 */
ProfileFlowStateBase *HistoryFlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const SceNpId *npId = s_historyData->GetSelectedNpId();
		s_targetStack->PushNpId(3, npId);
		DestroyHistoryData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroyHistoryData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x8100103e */
ProfileFlowStateBase *MyHistoryFlowState::NextState(int32_t *result)
{
	if (*result == 0)
		return new MyHistoryDetailFlowState();
	if (*result == 2) {
		DestroyMyHistoryData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x81001090 */
ProfileFlowStateBase *MyHistoryDetailFlowState::NextState(int32_t *result)
{
	if (*result != 2)
		return NULL;
	return new MyHistoryFlowState();
}

/* 0x810010bc */
ProfileFlowStateBase *ContactsPaFlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		uint64_t actId = s_contactsPaData->m_activityId;
		s_targetStack->PushActivity(2, &s_contactsPaData->m_npId, actId);
		DestroyContactsPaData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroyContactsPaData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x81001156 */
ProfileFlowStateBase *AboutMeFlowState::NextState(int32_t *result)
{
	if (*result != 0 && *result != 2)
		return NULL;
	return new MainPageFlowState();
}

/* 0x81001184 */
ProfileFlowStateBase *Session1FlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const SceNpId *npId = s_sessionMembersData->GetSelectedNpId();
		s_targetStack->PushSession(4, npId,
					   s_targetStack->m_current.m_primarySession.m_sessionId);
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x810011fe */
ProfileFlowStateBase *Session2FlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const SceNpId *npId = s_sessionMembersData->GetSelectedNpId();
		s_targetStack->PushSession(5, npId,
					   s_targetStack->m_current.m_joinableSession.m_sessionId);
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 16B: ProfileFlow state driver (0x8100092c..0x81000ba6) */
class ProfileFlow {
public:
	/* 0x8100092c */
	ProfileFlow()
		: m_finishCb(NULL),
		  m_state(NULL),
		  m_exitResult(0)
	{
		ProfileEnvInit();
	}

	/* 0x81000950 / 0x8100096e */
	virtual ~ProfileFlow()
	{
		CloseAllProfilePages();
		ProfileEnvTerm();
	}

	/* 0x81000992 */
	void Start(Callback1<int32_t> *finishCb)
	{
		m_finishCb = finishCb;
		bool exists = false;
		Plugin *plg = GetFriendProfilePlugin();
		const SceNpId *npIdArg = reinterpret_cast<const SceNpId *>(
			static_cast<intptr_t>(
				static_cast<int32_t>(plg->GetArg("npid", &exists))));
		if (!exists || npIdArg == NULL) {
			m_exitResult = -4;
			DestroyTargetStack();
			DestroyAllDataSingletons();
			if (m_finishCb != NULL) {
				Callback1<int32_t> *cb = m_finishCb;
				m_finishCb = NULL;
				cb->Invoke(m_exitResult);
				delete cb;
			}
			return;
		}
		CreateTargetStack();
		s_targetStack->m_current.SetNpId(npIdArg);
		m_state = new InitFlowState();
		MemberCallback1<ProfileFlow, int32_t> *cb =
			new MemberCallback1<ProfileFlow, int32_t>(
				this, &ProfileFlow::OnStateFinished);
		m_state->CreateTask();
		m_state->m_task->Start(cb);
	}

	/* 0x81000ab2 */
	void Abort()
	{
		if (m_state != NULL && m_state->m_task != NULL)
			m_state->m_task->Abort();
	}

	/* 0x81000ac2 */
	void OnStateFinished(int32_t result, void *arg)
	{
		(void)arg;
		int32_t res = result;
		if (m_state->m_task != NULL) {
			delete m_state->m_task;
			m_state->m_task = NULL;
		}
		ProfileFlowStateBase *next = m_state->NextState(&res);
		if (m_state != NULL)
			delete m_state;
		m_state = next;
		if (m_state == NULL) {
			if (res == 1) {
				DestroyTargetStack();
				DestroyAllDataSingletons();
				if (m_finishCb != NULL) {
					Callback1<int32_t> *cb = m_finishCb;
					int32_t code = m_exitResult;
					m_finishCb = NULL;
					cb->Invoke(code);
					delete cb;
				}
				return;
			}
			m_exitResult = res;
			m_state = new CloseFlowState();
		}
		MemberCallback1<ProfileFlow, int32_t> *cb =
			new MemberCallback1<ProfileFlow, int32_t>(
				this, &ProfileFlow::OnStateFinished);
		m_state->CreateTask();
		m_state->m_task->Start(cb);
	}

	Callback1<int32_t> *m_finishCb;
	ProfileFlowStateBase *m_state;
	int32_t m_exitResult;
};
typedef char ProfileFlowSize[sizeof(ProfileFlow) == 16 ? 1 : -1];

/* ---------------- ProfileApp & friend_profile_plugin (0x810005e4..0x8100092c) ---------------- */

/* 56B (align 8): ProfileApp singleton host (0x8100064c..0x8100092c) */
class ProfileApp {
public:
	/* 0x8100064c */
	explicit ProfileApp(Plugin *plugin)
		: m_plugin(plugin),
		  m_flow(NULL),
		  m_mutex("SceFriendProfile", 0),
		  m_bgColor(FRIEND_SELECT_DEFAULT_PANEL_COLOR),
		  m_mode(0)
	{
		bool exists = false;
		m_bgColor = static_cast<uint32_t>(
			static_cast<int32_t>(plugin->GetArg("bg_color", &exists)));
		if (!exists)
			m_bgColor = FRIEND_SELECT_DEFAULT_PANEL_COLOR;

		m_mode = static_cast<int32_t>(plugin->GetArg("mode", &exists));
		if (!exists)
			m_mode = 0;
	}

	/* 0x810008ea / 0x8100090a */
	virtual ~ProfileApp() {}

	/* 0x8100078e */
	void OnFlowFinished(int32_t result, void *arg)
	{
		(void)arg;
		if (m_flow != NULL) {
			delete m_flow;
			m_flow = NULL;
		}
		switch (result) {
		case 0:
		case -1:
			result = 0;
			break;
		case -2:
			result = -2;
			break;
		case -3:
			result = -3;
			break;
		case kErrNpOffline:
			result = -5;
			break;
		default:
			break;
		}
		m_plugin->Notify(result);
		m_mutex.Unlock();
	}

	/* 0x810007f2 */
	void Start()
	{
		m_mutex.Lock();
		m_flow = new ProfileFlow();
		if (m_flow == NULL) {
			OnFlowFinished(kErrLibNoMem, NULL);
			return;
		}
		m_flow->Start(new MemberCallback1<ProfileApp, int32_t>(
			this, &ProfileApp::OnFlowFinished));
	}

	Plugin *m_plugin;
	ProfileFlow *m_flow;
	thread::Mutex m_mutex;
	uint32_t m_bgColor;
	int32_t m_mode;
};
typedef char ProfileAppSize[sizeof(ProfileApp) == 56 ? 1 : -1];

/* 0x81000716 */
static void ProfileAppCreate(Plugin *plugin)
{
	g_friendProfilePlugin = plugin;
	s_app = new ProfileApp(plugin);
	ProfileSysInit();
	ContactsCacheCompatInit(NULL);
}

/* 0x81000744 */
static void ProfileAppDestroy()
{
	if (s_app != NULL) {
		s_app->m_mutex.Lock();
		s_app->m_mutex.Unlock();
	}
	ContactsCacheCompatTerm();
	ProfileSysTerm();
	if (s_app != NULL) {
		delete s_app;
		s_app = NULL;
	}
	g_friendProfilePlugin = NULL;
}

/* 0x81000864 */
static void ProfileAppStart()
{
	if (s_app != NULL)
		s_app->Start();
}

/* 0x81000878 */
static void ProfileAppAbort()
{
	if (s_app != NULL && s_app->m_flow != NULL)
		s_app->m_flow->Abort();
}

/* 0x810005e4 */
static void ProfileSubAbortEntry()
{
	ProfileAppAbort();
}

/* 0x810005ec */
static void OnProfileSubSetParam(Plugin::InitParam2 *param)
{
	FriendLibRegisterWidgetFactory();
	param->draw_priority = kProfileSubDrawPriority;
	param->graphics_flag = kProfileSubGraphicsFlag;
}

/* 0x810005fe */
static void OnProfileSubInit(Plugin *plugin)
{
	s_profileSubInterface.abort = ProfileSubAbortEntry;
	plugin->SetInterface(1, &s_profileSubInterface);
	FriendLibInit(plugin->m_private_heap, plugin->m_surface_pool);
	ProfileAppCreate(plugin);
}

/* 0x81000624 */
static void OnProfileSubStart(Plugin *plugin)
{
	(void)plugin;
	FriendLibStart();
	ProfileAppStart();
}

/* 0x81000630 */
static void OnProfileSubStop(Plugin *plugin)
{
	(void)plugin;
	ProfileAppAbort();
	FriendLibStop();
}

/* 0x8100063c */
static void OnProfileSubExit(Plugin *plugin)
{
	(void)plugin;
	ProfileAppDestroy();
	FriendLibTerm();
	FriendLibUnregisterWidgetFactory();
}

/* ---------------- ProfileEnv Helpers (0x81001f38..0x8100219c) ---------------- */

/* 0x81001f38 */
static void ProfileEnvInit()
{
	ProfileBgCreate();
	ProfileHeaderBarInit();
	ProfileErrorInit();
	ProfileModalInit();

	Plugin *plg = GetFriendProfilePlugin();
	uint32_t prio = static_cast<uint32_t>(plg->m_draw_priority);
	ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
	ui::EntryRange range;
	range.m_first = prio - 3u;
	range.m_last = prio;
	ScePafWidget_094DF388(env, &range);
}

/* 0x81001f92 */
static void ProfileEnvTerm()
{
	ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
	Plugin *plg = GetFriendProfilePlugin();
	uint32_t prio = static_cast<uint32_t>(plg->m_draw_priority);
	const ui::EntryRange *found = NULL;
	if (ScePafWidget_F5842A6B(env, prio - 3u, &found) >= 0) {
		paf::vector<ui::EntryRange>::iterator it(const_cast<ui::EntryRange *>(found));
		paf::vector<ui::EntryRange>::iterator nextIt = it;
		++nextIt;
		env->m_entry_ranges.erase(it, nextIt);
	}
	ProfileModalTerm();
	ProfileErrorTerm();
	ProfileHeaderBarTerm();
	ProfileBgDestroy();
}

/* 0x8100211c */
static void CloseAllProfilePages()
{
	Plugin *plg = GetFriendProfilePlugin();
	plg->PageCloseAll();
}

/* 0x81002134 */
static void OpenProfileTemplate(ui::Widget *parent, const IDParam &id,
				const Plugin::TemplateOpenParam &param)
{
	Plugin *plg = GetFriendProfilePlugin();
	plg->TemplateOpen(parent, id, param);
}

/* 0x8100215c */
static ui::Widget *CreateProfileWidget(ui::Widget *parent, const char *type,
				       const IDParam &id, const IDParam &style)
{
	Plugin *plg = GetFriendProfilePlugin();
	return plg->CreateWidget(parent, type, id, style);
}

/* 0x8100218c */
static void CloseAllProfileOverlays()
{
	FriendLibPopupClose();
	ProfileModalCloseNoCallback();
	ProfileErrorCloseNoCallback();
}

/* ---------------- Launcher Plugin & CommonDialogMain Work Bridge (0x810000c0..0x810005e4) ---------------- */

/* 0x81000568 */
__attribute__((noinline))
static SceInt32 LockWorkMemory(CommonDialogNpProfileParam **outWork, const char *apiName, int line)
{
	(void)line;
	SceInt32 ret = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_NPPROFILE2);
	if (ret >= 0) {
		CommonDialogNpProfileParam *work = static_cast<CommonDialogNpProfileParam *>(
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_NPPROFILE2));
		if (work == NULL) {
			ret = kErrDialogLockFail;
		} else {
			sce_paf_strncpy(work->apiName, apiName, sizeof(work->apiName) - 1);
			work->apiName[sizeof(work->apiName) - 1] = '\0';
			*outWork = work;
		}
		if (ret < 0)
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NPPROFILE2);
	}
	return ret;
}

/* 0x810005b4 */
__attribute__((noinline))
static SceInt32 UnlockWorkMemory(CommonDialogNpProfileParam *work, const char *apiName, int line)
{
	(void)line;
	if (sce_paf_strncmp(work->apiName, apiName, sizeof(work->apiName)) != 0)
		return kErrDialogUnlockFail;
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	return SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NPPROFILE2);
}

/* 0x8100050e */
static void OnMainPluginUnloaded(const char *name)
{
	(void)name;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NPPROFILE2);
}

/* 0x81000518 */
static void OnUpdate(void *userData)
{
	if (!s_poolReady) {
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NPPROFILE2);
		common::MainThreadCallList::Unregister(OnUpdate, userData);
		return;
	}
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_NPPROFILE2) != 0) {
		Plugin *mainPlg = Plugin::Find("friend_profile_plugin");
		if (mainPlg != NULL) {
			ProfileSubInterface *iface =
				static_cast<ProfileSubInterface *>(mainPlg->GetInterface(1));
			if (iface != NULL) {
				iface->abort();
				common::MainThreadCallList::Unregister(OnUpdate, userData);
			}
		}
	}
}

/* 0x81000446 */
static void OnFinishMainPlugin(int32_t exitCode, void *userdata)
{
	(void)userdata;
	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "OnFinishMainPlugin", 107) >= 0) {
		switch (exitCode) {
		case -5:
			work->result.result = kErrDialogAborted;
			break;
		case -4:
		case -3:
			work->result.result = kErrDialogCanceled;
			break;
		case -2:
			work->result.result = 2;
			break;
		case -1:
			work->result.result = 1;
			break;
		case 0:
			work->result.result = 0;
			break;
		default:
			break;
		}
		common::MainThreadCallList::Unregister(OnUpdate, s_launcherPlugin);
		if (Plugin::Find("friend_profile_plugin") != NULL) {
			Plugin::UnloadAsync("friend_profile_plugin", OnMainPluginUnloaded,
					    Plugin::LoadUnloadOption_None);
		}
		UnlockWorkMemory(work, "OnFinishMainPlugin", 143);
	}
}

/* 0x81000186 */
static void LoadMainPlugin()
{
	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "LoadMainPlugin", 63) < 0)
		return;

	Plugin::InitParam initParam;
	initParam.name = "friend_profile_plugin";
	initParam.caller_name = "npprofile2_dialog_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/friend_profile_plugin.rco";
	initParam.set_param_func = OnProfileSubSetParam;
	initParam.init_func = OnProfileSubInit;
	initParam.start_func = OnProfileSubStart;
	initParam.stop_func = OnProfileSubStop;
	initParam.exit_func = OnProfileSubExit;
	initParam.notify_callback = OnFinishMainPlugin;
	initParam.draw_priority = kMainPluginPriority;

	initParam.arguments[paf::string("npid")] = Plugin::Argument(
		static_cast<int32_t>(reinterpret_cast<intptr_t>(&work->param.npid)));

	if (work->param.mode != 0) {
		uint32_t bgRgba =
			(static_cast<uint32_t>(work->bgColor.a) << 24) |
			(static_cast<uint32_t>(work->bgColor.b) << 16) |
			(static_cast<uint32_t>(work->bgColor.g) << 8) |
			static_cast<uint32_t>(work->bgColor.r);
		initParam.arguments[paf::string("bg_color")] =
			Plugin::Argument(static_cast<int32_t>(bgRgba));
	}

	Plugin::LoadAsync(initParam, NULL, Plugin::LoadUnloadOption_None);
	UnlockWorkMemory(work, "LoadMainPlugin", 97);
}

/* 0x81000440 */
static void npProfile2PluginSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = kLauncherDrawPriority;
}

/* 0x810000c0 */
static void npProfile2PluginInit(Plugin *plugin)
{
	s_launcherPlugin = plugin;
	s_poolReady = false;

	SceHttpMemoryPoolStats httpStat;
	SceSslMemoryPoolStats sslStat;
	SceInt32 err = sceHttpGetMemoryPoolStats(&httpStat);
	if (err >= 0) {
		if (httpStat.poolSize - httpStat.currentInuseSize < kHttpMinFreePool) {
			err = kErrHttpPool;
		} else {
			err = sceSslGetMemoryPoolStats(&sslStat);
			if (err >= 0) {
				if (sslStat.poolSize - sslStat.currentInuseSize < kSslMinFreePool) {
					err = kErrSslPool;
				} else if (SceNpManager_A6964218() != 0) {
					s_poolReady = true;
					return;
				} else {
					err = kErrNotSignedIn;
				}
			}
		}
	}

	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "InitLauncherPlugin", 254) >= 0) {
		work->result.result = err;
		UnlockWorkMemory(work, "InitLauncherPlugin", 256);
	}
}

/* 0x8100040c */
static void npProfile2PluginStart(Plugin *plugin)
{
	if (s_poolReady)
		LoadMainPlugin();
	common::MainThreadCallList::Register(OnUpdate, plugin);
}

/* 0x81000430 */
static void npProfile2PluginStop(Plugin *plugin)
{
	(void)plugin;
}

/* 0x81000432 */
static void npProfile2PluginExit(Plugin *plugin)
{
	(void)plugin;
	s_launcherPlugin = NULL;
}

} /* namespace */

/* ---------------- SubPluginHost Methods & Global Bridge (0x8100a826..0x8100ab20) ---------------- */

/* 0x8100a826 */
SubPluginHost::SubPluginHost()
	: m_eventCb(NULL),
	  m_eventArg(NULL),
	  m_arg()
{
}

/* 0x8100a87a / 0x8100a896 */
SubPluginHost::~SubPluginHost()
{
}

/* 0x8100a8b8 */
void SubPluginHost::Start(EventCallback cb, void *arg)
{
	s_activeSubPluginHost = this;
	m_eventCb = cb;
	m_eventArg = arg;
	ProfileHeaderBarDisableBackButton();
	FriendLibClockRegister(
		new MemberClockListener<SubPluginHost>(this, &SubPluginHost::OnClockChanged));
}

/* 0x8100a904 */
int32_t SubPluginHost::Stop()
{
	FriendLibClockUnregister(this);
	ProfileHeaderBarRestoreBackButton();
	m_eventCb = NULL;
	m_eventArg = NULL;
	s_activeSubPluginHost = NULL;
	return 0;
}

/* 0x8100a922 */
void SubPluginHost::OnClockChanged()
{
	if (s_subPluginClockCb != NULL)
		s_subPluginClockCb(0, s_subPluginClockArg);
}

/* 0x8100a942 */
int32_t SubPluginIsSupported()
{
	return 1;
}

/* 0x8100a946 */
int32_t SubPluginOnVisibleChanged(bool visible)
{
	if (!visible) {
		ProfileBgHide();
		ProfileHeaderBarHide(2);
		ui::Widget *backBtn = ProfileHeaderBarGetButton(1);
		if (backBtn != NULL)
			backBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
	}
	return 0;
}

/* 0x8100a972 */
int32_t SubPluginSetBackground(const math::v4 *color, const char *panelUrl)
{
	uint32_t r = static_cast<uint32_t>(color->extract_x() * 255.0f) & 0xFFu;
	uint32_t g = static_cast<uint32_t>(color->extract_y() * 255.0f) & 0xFFu;
	uint32_t b = static_cast<uint32_t>(color->extract_z() * 255.0f) & 0xFFu;
	uint32_t a = static_cast<uint32_t>(color->extract_w() * 255.0f) & 0xFFu;
	uint32_t rgba = r | (g << 8) | (b << 16) | (a << 24);
	paf::string url;
	if (panelUrl != NULL)
		url.assign(panelUrl, sce_paf_strlen(panelUrl));
	ProfileBgApply(rgba, url);
	return 0;
}

/* 0x8100a9fc */
int32_t SubPluginSetBackButtonCallback(int32_t type, ui::HandlerCB fn, void *arg)
{
	ui::Widget *backBtn = ProfileHeaderBarGetButton(1);
	if (backBtn != NULL) {
		ui::EventListener *listener = new ui::EventCBListener(fn, arg);
		return backBtn->AddEventListener(type, listener, true);
	}
	return 0;
}

/* 0x8100aa50 */
int32_t SubPluginDeleteBackButtonCallback(int32_t type, ui::HandlerCB fn, void *arg)
{
	ui::Widget *backBtn = ProfileHeaderBarGetButton(1);
	if (backBtn != NULL)
		return backBtn->DeleteEventCallback(type, fn, arg);
	return 0;
}

/* 0x8100aa6e */
ui::Widget *SubPluginGetBackButton()
{
	return ProfileHeaderBarGetButton(1);
}

/* 0x8100aa78 */
int32_t SubPluginNotifyBack()
{
	if (s_activeSubPluginHost != NULL && s_activeSubPluginHost->m_eventCb != NULL)
		s_activeSubPluginHost->m_eventCb(2, s_activeSubPluginHost->m_eventArg);
	return 0;
}

/* 0x8100aa96 */
int32_t SubPluginNotifyClose()
{
	if (s_activeSubPluginHost != NULL && s_activeSubPluginHost->m_eventCb != NULL)
		s_activeSubPluginHost->m_eventCb(-1, s_activeSubPluginHost->m_eventArg);
	return 0;
}

/* 0x8100aab6 */
bool SubPluginCanPushTarget()
{
	return !s_targetStack->IsFull();
}

/* 0x8100aad2 */
int32_t SubPluginNotifySelectProfile(const SubPluginHostArg *arg)
{
	if (s_activeSubPluginHost != NULL) {
		if (arg != NULL) {
			sce_paf_memcpy(&s_activeSubPluginHost->m_arg.m_npId, &arg->m_npId,
				       sizeof(SceNpId));
			s_activeSubPluginHost->m_arg.m_extraDataSize = arg->m_extraDataSize;
			sce_paf_memcpy(s_activeSubPluginHost->m_arg.m_extraData,
				       arg->m_extraData, arg->m_extraDataSize);
		}
		if (s_activeSubPluginHost->m_eventCb != NULL)
			s_activeSubPluginHost->m_eventCb(0, s_activeSubPluginHost->m_eventArg);
	}
	return 0;
}

/* 0x8100ab10 */
SceInt32 SubPluginLoadSysmodule(SceUInt32 id)
{
	return ProfileLoadSysmodule(id);
}

/* 0x8100ab18 */
SceInt32 SubPluginUnloadSysmodule(SceUInt32 id)
{
	return ProfileUnloadSysmodule(id);
}

/* ---------------- Cross-TU Accessors & ProfileEnv (0x81000890..0x8100211c) ---------------- */

paf::Plugin *g_friendProfilePlugin = NULL;
ProfileData *g_activeProfileData = NULL;

/* 0x81000890 */
SceUInt32 GetProfileBgColor()
{
	return (s_app != NULL) ? s_app->m_bgColor : FRIEND_SELECT_DEFAULT_PANEL_COLOR;
}

/* 0x810008a8 */
bool IsProfileNormalMode()
{
	return s_app == NULL || s_app->m_mode == 0;
}

/* 0x810008c2 */
bool IsProfileAppMode()
{
	return Framework::Instance()->GetMode() == 5;
}

/* 0x810008d8 */
bool IsProfileHandheldModel()
{
	return system::Model::GetType() != system::Model::Type_Dolce;
}

/* 0x8100200c */
const wchar_t *GetProfileString(SceUInt32 hash)
{
	Plugin *plg = GetFriendProfilePlugin();
	return plg->GetString(IDParam(hash));
}

/* 0x81002028 */
intrusive_ptr<graph::Surface> GetProfileTexture(SceUInt32 hash)
{
	Plugin *plg = GetFriendProfilePlugin();
	return plg->GetTexture(IDParam(hash));
}

/* 0x81002046 */
ui::Widget *OpenProfilePage(const IDParam &pageId, SceInt32 priorityOffset)
{
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = priorityOffset;
	Plugin *plg = GetFriendProfilePlugin();
	Plugin::PageCloseParam closeParam;
	plg->PageClose(pageId, closeParam);
	if (openParam.overwrite_draw_priority >= 0)
		openParam.overwrite_draw_priority =
			plg->m_draw_priority - openParam.overwrite_draw_priority;
	return plg->PageOpen(pageId, openParam);
}

/* 0x810020c8 */
void CloseProfilePage(const IDParam &pageId)
{
	Plugin *plg = GetFriendProfilePlugin();
	Plugin::PageCloseParam closeParam;
	plg->PageClose(pageId, closeParam);
}

/* ---------------- ProfileSys & Sysmodule Helpers (0x81010f98..0x8101114c, 0x8106b300) ---------------- */

/* 0x8106b300 */
SceInt32 SysmoduleLoadInternalWithArg(SceUInt32 id, SceSize args, void *argp,
				      SceUInt32 flags, int *result)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = result;
	return sceSysmoduleLoadModuleInternalWithArg(
		static_cast<SceSysmoduleInternalModuleId>(id), args, argp, &opt);
}

/* 0x8106b314 */
SceInt32 SysmoduleUnloadInternalWithArg(SceUInt32 id, SceSize args, void *argp,
					SceUInt32 flags, int *result)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = result;
	return sceSysmoduleUnloadModuleInternalWithArg(
		static_cast<SceSysmoduleInternalModuleId>(id), args, argp, &opt);
}

/* 0x81010f98 */
void ProfileSysInit()
{
	Plugin *plg = GetFriendProfilePlugin();
	s_profileHeap = plg->m_private_heap;
	if (s_profileHeap == NULL)
		s_profileHeap = GetGlobalHeapAllocator();
	plg = GetFriendProfilePlugin();
	s_profileSurfacePool = plg->m_surface_pool;
	s_profileJobQueue = new job::JobQueue("SceFriendProfileJobQueue", NULL);
	AppLaunchInit(NULL);
	WebApiSystemInit();
	NpBasicSysInit();
	SysmoduleGroupInit();
	ProfileActivityEnvInit();
}

/* 0x81011024 */
void ProfileSysTerm()
{
	ProfileActivityEnvTerm();
	SysmoduleGroupTerm();
	NpBasicSysTerm();
	WebApiSystemTerm();
	AppLaunchTerm();
	if (s_profileJobQueue != NULL) {
		if (s_profileJobQueue->NumItems() != 0) {
			s_profileJobQueue->CancelAllItems();
			s_profileJobQueue->WaitEmpty();
		}
		delete s_profileJobQueue;
		s_profileJobQueue = NULL;
	}
	s_profileSurfacePool = NULL;
	s_profileHeap = NULL;
}

/* 0x8101109a */
void *ProfileAlloc(SceSize size)
{
	return s_profileHeap->sce_paf_malloc(size);
}

/* 0x810110b0 */
void *ProfileRealloc(void *ptr, SceSize size)
{
	return s_profileHeap->sce_paf_realloc(ptr, size);
}

/* 0x810110c8 */
void ProfileFree(void *ptr)
{
	s_profileHeap->sce_paf_free(ptr);
}

/* 0x810110e0 */
graph::SurfacePool *ProfileGetSurfacePool()
{
	return s_profileSurfacePool;
}

/* 0x810110ec */
job::JobQueue *ProfileGetJobQueue()
{
	return s_profileJobQueue;
}

/* 0x810110f8 */
SceInt32 ProfileLoadSysmodule(SceUInt32 id)
{
	if (IsProfileAppMode())
		return SysmoduleLoadInternalWithArg(id, 0, NULL, 16, NULL);
	return sceSysmoduleLoadModuleInternal(static_cast<SceSysmoduleInternalModuleId>(id));
}

/* 0x81011122 */
SceInt32 ProfileUnloadSysmodule(SceUInt32 id)
{
	if (IsProfileAppMode())
		return SysmoduleUnloadInternalWithArg(id, 0, NULL, 0, NULL);
	return sceSysmoduleUnloadModuleInternal(static_cast<SceSysmoduleInternalModuleId>(id));
}

ProfileTargetStack *GetProfileTargetStack()
{
	return s_targetStack;
}

/* Legacy M1 accessors retained for contacts_pa / contacts_near / npp2_data_webapi */
ProfileData *GetActiveProfileData()
{
	return g_activeProfileData;
}

const SceNpId *GetSelfNpId()
{
	return &g_selfNpId;
}

void RequestFlowTransition(ProfileFlowState nextState, SceInt32 resultCode)
{
	(void)nextState;
	(void)resultCode;
	/* Keep sub-plugin bridge helpers referenced for M3 wiring */
	if (SubPluginIsSupported() && nextState == kFlowStateContactsPa) {
		OpenProfileTemplate(NULL, IDParam(static_cast<uint32_t>(0)),
				    Plugin::TemplateOpenParam());
		CreateProfileWidget(NULL, "", IDParam(static_cast<uint32_t>(0)),
				    IDParam(static_cast<uint32_t>(0)));
	}
}

void NotifyProfileExit(SceInt32 exitCode)
{
	(void)exitCode;
	ProfileAppAbort();
}

} /* namespace npp2 */

/* ---------------- Module Entry Points (0x81000000..0x810000c0) ---------------- */

/* 0x81000014 */
static SceInt32 npProfile2ModuleStart(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zpreinit_array; fn < __stop__Zpreinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	Module *module = *(Module *const *)argp;
	npp2::s_moduleInterface.init_func = npp2::npProfile2PluginInit;
	npp2::s_moduleInterface.start_func = npp2::npProfile2PluginStart;
	npp2::s_moduleInterface.stop_func = npp2::npProfile2PluginStop;
	npp2::s_moduleInterface.exit_func = npp2::npProfile2PluginExit;
	npp2::s_moduleInterface.set_param_func = npp2::npProfile2PluginSetParam;
	module->SetInterface(0, &npp2::s_moduleInterface);
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x810000ae */
static SceInt32 npProfile2ModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
	return SCE_KERNEL_STOP_SUCCESS;
}

/* 0x81000000 */
extern "C" int module_start(SceSize arglen, const void *argp)
{
	npProfile2ModuleStart(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x8100000a */
extern "C" int module_stop(SceSize arglen, const void *argp)
{
	npProfile2ModuleStop(arglen, argp);
	return SCE_KERNEL_STOP_SUCCESS;
}
