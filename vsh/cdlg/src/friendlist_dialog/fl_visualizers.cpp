/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Real Sony FileList DB iterators, cell source, async image/icon jobs,
 * 8 visualizers, 7 visualizer factories, and HistoryPlayerListItemFactory:
 *   - FolderDBCellSource ("folder_db_cellsource")
 *   - JobImageLoad, JobCacheImageLoad, JobGetIconInfo, JobGetMeInfo
 *   - MeVisualizer ("me_visualizer") + MeVisualizerFactory
 *   - SubscribedFolderVisualizer ("subscribed_folder_visualizer") + Factory
 *   - FriendDBVisualizer ("friend_db_visualizer") & FriendSelectDBVisualizer + Factory
 *   - HistoryMeDBVisualizer ("history_me_db_visualizer") + Factory
 *   - HistoryPlayerListItemFactory (32B, vtable 0x81066f30)
 *   - HistoryFriendDBVisualizer ("history_friend_db_visualizer") + Factory
 *   - SubscribedDBVisualizer ("subscribed_db_visualizer") + Factory
 *   - BlockedDBVisualizer ("blocked_db_visualizer") + Factory
 *   - DBCountIteratorFactory, DBRowCacheIterator ("DBRCDisposer"), DBRowCacheIteratorFactory
 * (0x810101a8..0x81024b04, 0x81027440..0x8102a048, 0x8104259e..0x8104353e).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/list>
#include <std/algorithm>
#include <job/job.h>
#include <common/string_util.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_file_list.h>
#include <filelist/db_filelist.h>
#include "appinfo_sclient_g.h"
#include "fl_common.h"

paf::wstring shellFormatText(const wchar_t *format, const wchar_t *first,
			     const wchar_t *second, const wchar_t *third,
			     const wchar_t *fourth, const wchar_t *fifth,
			     const wchar_t *sixth, const wchar_t *seventh,
			     const wchar_t *eighth, const wchar_t *ninth,
			     const wchar_t *tenth, const wchar_t *eleventh);

namespace fl_dlg {

namespace {

static const char kVisFolderCellSource[]     = "folder_db_cellsource";
static const char kVisMe[]                   = "me_visualizer";
static const char kVisSubscribedFolder[]     = "subscribed_folder_visualizer";
static const char kVisFriend[]               = "friend_db_visualizer";
static const char kVisHistoryMe[]            = "history_me_db_visualizer";
static const char kVisHistoryFriend[]        = "history_friend_db_visualizer";
static const char kVisSubscribed[]           = "subscribed_db_visualizer";
static const char kVisBlocked[]              = "blocked_db_visualizer";

static const char kContactsListPluginName[]  = "contacts_list_plugin";
static const char kRegSystemCategory[]       = "/CONFIG/SYSTEM";
static const char kRegUsernameKey[]          = "username";

/* Common PAF event IDs */
static const SceInt32 kEvLayoutUpdated       = 0x00100004;
static const SceInt32 kEvCacheImageReady     = 0x00100005;
static const SceInt32 kEvCacheImageError     = 0x00100006;
static const SceInt32 kEvDecide              = 0x10000008;
static const SceInt32 kEvCheckBoxChanged     = 0x1000000B;

/* Shared textures and strings */
static const SceUInt32 kTexDefaultAvatar     = 0xAA3E58D1u;
static const SceUInt32 kTexPanelMask         = 0x947ACE5Fu;
static const SceUInt32 kTexDefaultAppIcon    = 0x78FCC03Eu;
static const SceUInt32 kTexPsPlus            = 0x94A74EDFu;
static const SceUInt32 kTexGameIcon          = 0x09BB4CF0u;
static const SceUInt32 kTexTrophyIcon        = 0x24650860u;
static const SceUInt32 kTexOnlineGreen       = 0x03E4E78Du;
static const SceUInt32 kTexOnlineAway        = 0xE0BAFF88u;
static const SceUInt32 kTexOfflineGrey       = 0xE9C9F599u;
static const SceUInt32 kTexOnlineUnknown     = 0x5192B4C9u;
static const SceUInt32 kTexPlatformVita      = 0xD81FF802u;
static const SceUInt32 kTexPlatformPs3       = 0x15532446u;
static const SceUInt32 kTexMeBadge           = 0xD3B8BE0Fu;
static const SceUInt32 kTexMeOfflineBg       = 0x29B91F26u;
static const SceUInt32 kTexSubscribedFolder  = 0x07FEE46Au;
static const SceUInt32 kTexSubscribedNew     = 0xA5FFB178u;

static const SceUInt32 kStrDashFallback      = 0xAF471967u;
static const SceUInt32 kStrPendingRequest    = 0x12133A03u;
static const SceUInt32 kStrSubscribedTitle   = 0x70D869B7u;
static const SceUInt32 kStrSubscribedNotice  = 0x185AD731u;
static const SceUInt32 kStrMaxSelectMsg      = 0x59CAB969u;
static const SceUInt32 kStrActionOpenMsg     = 0x113068C8u;
static const SceUInt32 kStrActionAccept      = 0x3C990E33u;

/* Page & container hashes */
static const SceUInt32 kPageSubscribed       = 0xE8EBFCDAu;
static const SceUInt32 kPageFriendList       = 0x1698F452u;
static const SceUInt32 kPageFriendSelect     = 0x911642AEu;
static const SceUInt32 kPageHistoryMe        = 0x44A409E5u;
static const SceUInt32 kPageHistoryPlayer    = 0x5EA7AF6Cu;
static const SceUInt32 kPageHistoryPlayerSub = 0x1C6A89C2u;
static const SceUInt32 kPageHistorySelect    = 0x0A77C9CBu;
static const SceUInt32 kPageBlocked          = 0x6F340A98u;
static const SceUInt32 kWidgetListBoxMain    = 0x51907FC6u;
static const SceUInt32 kWidgetListBoxHistory = 0x1584EC9Eu;
static const SceUInt32 kWidgetListBoxSub     = 0x6648A077u;
static const SceUInt32 kWidgetSelectOkBtn    = 0x1638E903u;
static const SceUInt32 kWidgetHistSelectHost = 0x6ED1492Au;

/* Shared factory cell sizes (0x810691c0 / 0x810691d0 / 0x81069200) */
static const paf::math::v4 kDefaultRowSize(960.0f, 80.0f, 0.0f, 0.0f);

/* Subscribed folder initial auto-open state (0x81069140 / 0x810691b8) */
static bool s_folderStateChecked = false;
static bool s_folderAutoOpenDone = false;

/* Default neutral grey RGBA color (0x989898FF -> 152/255, 152/255, 152/255, 1.0) */
static const SceUInt32 kDefaultPanelColor = 0x989898FFu;

static inline __attribute__((always_inline))
paf::ui::Widget *FindWidgetByHash(paf::ui::Widget *root, SceUInt32 hash)
{
	if (root == NULL)
		return NULL;
	paf::IDParam id(paf::s_empty_name, hash);
	return root->FindChild(id, 0);
}

static inline __attribute__((always_inline))
paf::ui::Button *FindButtonByHash(paf::ui::Widget *root, SceUInt32 hash)
{
	paf::ui::Widget *w = FindWidgetByHash(root, hash);
	if (w != NULL && w->IsInherit(paf::ui::Button::TypeName()))
		return static_cast<paf::ui::Button *>(w);
	return NULL;
}

static inline __attribute__((always_inline))
paf::ui::Plane *FindPlaneByHash(paf::ui::Widget *root, SceUInt32 hash)
{
	paf::ui::Widget *w = FindWidgetByHash(root, hash);
	if (w != NULL && w->IsInherit(paf::ui::Plane::TypeName()))
		return static_cast<paf::ui::Plane *>(w);
	return NULL;
}

static inline __attribute__((always_inline))
paf::ui::Text *FindTextByHash(paf::ui::Widget *root, SceUInt32 hash)
{
	paf::ui::Widget *w = FindWidgetByHash(root, hash);
	if (w != NULL && w->IsInherit(paf::ui::Text::TypeName()))
		return static_cast<paf::ui::Text *>(w);
	return NULL;
}

static inline __attribute__((always_inline))
paf::ui::CheckBox *FindCheckBoxByHash(paf::ui::Widget *root, SceUInt32 hash)
{
	paf::ui::Widget *w = FindWidgetByHash(root, hash);
	if (w != NULL && w->IsInherit(paf::ui::CheckBox::TypeName()))
		return static_cast<paf::ui::CheckBox *>(w);
	return NULL;
}

static inline __attribute__((always_inline))
paf::wstring Utf8ToWString(const char *utf8)
{
	paf::wstring out;
	if (utf8 != NULL) {
		paf::string s(utf8);
		paf::common::String cs(s);
		out = cs.GetWString();
	}
	return out;
}

static inline __attribute__((always_inline))
paf::wstring GetPluginString(paf::Plugin *plugin, SceUInt32 hash)
{
	paf::IDParam id(paf::s_empty_name, hash);
	const wchar_t *raw = (plugin != NULL) ? plugin->GetString(id) : NULL;
	return (raw != NULL) ? paf::wstring(raw) : paf::wstring();
}

static inline __attribute__((always_inline))
paf::intrusive_ptr<paf::graph::Surface> GetPluginTexture(paf::Plugin *plugin,
							 SceUInt32 hash)
{
	if (plugin == NULL)
		return paf::intrusive_ptr<paf::graph::Surface>();
	paf::IDParam id(paf::s_empty_name, hash);
	return plugin->GetTexture(id);
}

static inline __attribute__((always_inline))
void ApplyDefaultButtonHitBox(paf::ui::Button *btn)
{
	if (btn == NULL)
		return;
	btn->SetHitBox(1, paf::math::v4(120.0f, 0.0f, 0.0f, 0.0f),
		       paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

static inline __attribute__((always_inline))
void ApplyDrawObjColorRgba(paf::ui::Widget *widget, SceUInt32 rgba, float alphaScale)
{
	if (widget == NULL)
		return;
	paf::graph::DrawObj *drawObj = widget->GetDrawObj(0);
	if (drawObj == NULL)
		return;
	float r = static_cast<float>((rgba >> 24) & 0xFFu) / 255.0f;
	float g = static_cast<float>((rgba >> 16) & 0xFFu) / 255.0f;
	float b = static_cast<float>((rgba >> 8) & 0xFFu) / 255.0f;
	float a = static_cast<float>(rgba & 0xFFu) * alphaScale / 255.0f;
	paf::math::v4 color(r, g, b, a);
	drawObj->SetColor(color);
}

static inline __attribute__((always_inline))
void ApplyDefaultDrawObjGrey(paf::ui::Widget *widget)
{
	if (widget == NULL)
		return;
	paf::graph::DrawObj *drawObj = widget->GetDrawObj(0);
	if (drawObj == NULL)
		return;
	const float c = 152.0f / 255.0f;
	paf::math::v4 color(c, c, c, 1.0f);
	drawObj->SetColor(color);
}

static inline __attribute__((always_inline))
void ShowWidgetNow(paf::ui::Widget *widget)
{
	if (widget != NULL)
		widget->Show(0xFF, NULL, NULL, 0.0f);
}

static inline __attribute__((always_inline))
void HideWidgetNow(paf::ui::Widget *widget)
{
	if (widget != NULL)
		widget->Hide(0xFF, NULL, NULL, 0.0f);
}

static inline __attribute__((always_inline))
void CancelJobSlot(paf::common::JobSlots &slots, SceUInt32 slotIndex)
{
	if (slots.Contains(slotIndex)) {
		paf::common::SharedPtr<paf::job::JobItem> job = slots.Get(slotIndex);
		if (job)
			job->Cancel();
	}
}

/* --- 3 Async Image / Icon Jobs (0x81027440..0x81027d88) --- */

class JobImageLoad : public paf::common::SlotJobItem {
public:
	/* 0x81027440 */
	__attribute__((noinline)) explicit JobImageLoad(const char *url)
		: paf::common::SlotJobItem("JobImageLoad", NULL),
		  m_url(),
		  m_surface(),
		  m_file(),
		  m_hasResize(false),
		  m_resizeW(0),
		  m_resizeH(0)
	{
		if (url != NULL)
			m_url = url;
	}

	/* 0x810274c0 */
	JobImageLoad(const char *url, SceInt32 width, SceInt32 height)
		: paf::common::SlotJobItem("JobImageLoad", NULL),
		  m_url(),
		  m_surface(),
		  m_file(),
		  m_hasResize(true),
		  m_resizeW(width),
		  m_resizeH(height)
	{
		if (url != NULL)
			m_url = url;
	}

	/* 0x810274dc / 0x81027546 */
	virtual ~JobImageLoad() {}

	/* 0x81027536 */
	virtual void Cancel()
	{
		if (m_file)
			m_file->Abort();
		paf::job::JobItem::Cancel();
	}

	/* 0x810278cc */
	static bool CancelCheckCallback(void *userdata)
	{
		JobImageLoad *job = static_cast<JobImageLoad *>(userdata);
		return (job != NULL) ? job->IsCanceled() : false;
	}

	/* 0x81027556 */
	__attribute__((noinline)) paf::intrusive_ptr<paf::graph::Surface> LoadSurface(
		const char *url, paf::graph::SurfacePool *pool)
	{
		if (IsCanceled())
			return paf::intrusive_ptr<paf::graph::Surface>();

		paf::string path(url != NULL ? url : "");
		SceInt32 openErr = 0;
		paf::common::SharedPtr<paf::File> fp = OpenCachedHttpFile(path.c_str(), &openErr);
		if (!fp)
			return paf::intrusive_ptr<paf::graph::Surface>();

		m_file = fp;
		paf::graph::Surface::LoadOption opt;
		if (m_hasResize) {
			opt.resize_type = paf::image::ImageResizeType_NearestNeighbor;
			opt.scale.w = m_resizeW;
			opt.scale.h = m_resizeH;
		}
		opt.cancel = CancelCheckCallback;
		opt.cancel_userdata = this;

		paf::graph::SurfacePool *targetPool =
			(pool != NULL) ? pool : paf::gutil::GetDefaultSurfacePool();
		paf::intrusive_ptr<paf::graph::Surface> surf =
			paf::graph::Surface::Load(targetPool, fp, &opt);

		if (m_file) {
			m_file->Close();
			m_file.reset();
		}
		return surf;
	}

	/* 0x8102785e */
	__attribute__((noinline)) virtual int32_t Run()
	{
		if (!m_url.empty()) {
			paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
			if (plugin != NULL) {
				m_surface = LoadSurface(m_url.c_str(), plugin->m_surface_pool);
			}
		}
		return 0;
	}

	paf::string m_url;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	paf::common::SharedPtr<paf::File> m_file;
	bool m_hasResize;
	SceInt32 m_resizeW;
	SceInt32 m_resizeH;
};
typedef char JobImageLoadSize[sizeof(JobImageLoad) == 68 ? 1 : -1];

class JobCacheImageLoad : public paf::common::SlotJobItem {
public:
	/* 0x810278de */
	__attribute__((noinline)) explicit JobCacheImageLoad(const char *url)
		: paf::common::SlotJobItem("JobCacheImageLoad", NULL),
		  m_url(),
		  m_cacheImage(),
		  m_hasResize(false),
		  m_resizeW(0),
		  m_resizeH(0)
	{
		if (url != NULL)
			m_url = url;
	}

	/* 0x8102797a */
	JobCacheImageLoad(const char *url, SceInt32 width, SceInt32 height)
		: paf::common::SlotJobItem("JobCacheImageLoad", NULL),
		  m_url(),
		  m_cacheImage(),
		  m_hasResize(true),
		  m_resizeW(width),
		  m_resizeH(height)
	{
		if (url != NULL)
			m_url = url;
	}

	/* 0x81027996 / 0x810279f6 */
	virtual ~JobCacheImageLoad() {}

	/* 0x81027a06 */
	virtual void Cancel()
	{
		FriendsImageCacheManager *mgr = FriendsImageCacheManager::GetInstance();
		if (mgr != NULL && !m_url.empty())
			mgr->CancelCache(m_url);
		paf::job::JobItem::Cancel();
	}

	/* 0x81027a5a */
	virtual int32_t Run()
	{
		if (!m_url.empty() && !IsCanceled()) {
			FriendsImageCacheManager *mgr = FriendsImageCacheManager::GetInstance();
			if (mgr != NULL) {
				paf::cache::CacheImage::Option opt;
				if (m_hasResize) {
					opt.resize_type =
						paf::image::ImageResizeType_NearestNeighbor;
					opt.scale.w = m_resizeW;
					opt.scale.h = m_resizeH;
				}
				mgr->CreateCache(m_url, m_cacheImage, &opt);
			}
		}
		return 0;
	}

	paf::string m_url;
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_cacheImage;
	bool m_hasResize;
	SceInt32 m_resizeW;
	SceInt32 m_resizeH;
};
typedef char JobCacheImageLoadSize[sizeof(JobCacheImageLoad) == 60 ? 1 : -1];

class JobGetIconInfo : public paf::common::SlotJobItem {
public:
	/* 0x81027b48 */
	__attribute__((noinline)) explicit JobGetIconInfo(const char *titleId)
		: paf::common::SlotJobItem("JobGetIconInfo", NULL),
		  m_titleId(),
		  m_iconInfo()
	{
		if (titleId != NULL)
			m_titleId = titleId;
		LsdbIcon *rawIcon = new LsdbIcon();
		m_iconInfo.reset(rawIcon);
		if (rawIcon != NULL)
			sce_paf_memset(rawIcon, 0, sizeof(LsdbIcon));
	}

	/* 0x81027c26 / 0x81027cb6 */
	virtual ~JobGetIconInfo() {}

	/* 0x81027cc6 */
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
	}

	/* 0x81027cce */
	virtual int32_t Run()
	{
		SceInt32 ret = 0;
		if (!m_titleId.empty()) {
			AppInfoSClientG *client = new AppInfoSClientG();
			if (client != NULL) {
				ret = client->Initialize();
				if (ret >= 0)
					ret = client->FindTitleIcon(&m_titleId, &m_iconInfo, false);
				delete client;
			}
		}
		return ret;
	}

	paf::string m_titleId;
	LsdbIconPtr m_iconInfo;
};
typedef char JobGetIconInfoSize[sizeof(JobGetIconInfo) == 52 ? 1 : -1];

/* Helper to enqueue either JobCacheImageLoad or JobImageLoad into a JobSlots */
static inline __attribute__((always_inline)) void EnqueueImageLoadJob(
	paf::common::JobSlots &slots, SceUInt32 rawSlot,
	SceUInt32 cacheSlot, const char *url,
	paf::job::JobQueue *queue)
{
	if (g_friendsImageCacheInitialized == 1) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			static_cast<paf::job::JobItem *>(new JobCacheImageLoad(url)));
		slots.Enqueue(cacheSlot, queue, job);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			static_cast<paf::job::JobItem *>(new JobImageLoad(url)));
		slots.Enqueue(rawSlot, queue, job);
	}
}

static inline __attribute__((always_inline)) void EnqueueResizedImageLoadJob(
	paf::common::JobSlots &slots, SceUInt32 rawSlot,
	SceUInt32 cacheSlot, const char *url,
	SceInt32 width, SceInt32 height,
	paf::job::JobQueue *queue)
{
	if (g_friendsImageCacheInitialized == 1) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			static_cast<paf::job::JobItem *>(new JobCacheImageLoad(url, width, height)));
		slots.Enqueue(cacheSlot, queue, job);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			static_cast<paf::job::JobItem *>(new JobImageLoad(url, width, height)));
		slots.Enqueue(rawSlot, queue, job);
	}
}

/* 328B NP profile payload returned by SceNpManager_E45E4003 */
struct MeProfilePayload {
	SceNpId npId;         /* +0x00 (36B) */
	char onlineId[20];    /* +0x24 (20B) */
	char avatarUrl[128];  /* +0x38 (128B) */
	SceUInt32 color;      /* +0xB8 (4B) */
	SceInt32 panelType;   /* +0xBC (4B) */
	SceInt32 reserved;    /* +0xC0 (4B) */
	char panelUrl[128];   /* +0xC4 (128B) */
	SceUInt32 tail;       /* +0x144 (4B) */
};
typedef char MeProfilePayloadSize[sizeof(MeProfilePayload) == 328 ? 1 : -1];

/* 360B JobGetMeInfo (vtable 0x81066e2c) */
class JobGetMeInfo : public paf::common::SlotJobItem {
public:
	JobGetMeInfo()
		: paf::common::SlotJobItem("JobGetMeInfo", NULL)
	{
		sce_paf_memset(&m_profile, 0, sizeof(m_profile));
	}

	virtual ~JobGetMeInfo() {}

	/* 0x810498b0 */
	virtual int32_t Run()
	{
		return SceNpManager_E45E4003(
			reinterpret_cast<NpManagerAccountInfo *>(&m_profile));
	}

	MeProfilePayload m_profile;
};
typedef char JobGetMeInfoSize[sizeof(JobGetMeInfo) == 360 ? 1 : -1];

/* Helper to apply panel texture + mask on layer 1 */
static inline __attribute__((always_inline)) void ApplyPanelSurfaceWithMask(
	paf::ui::Plane *plane, paf::Plugin *plugin,
	const paf::intrusive_ptr<paf::graph::Surface> &surf)
{
	if (plane == NULL || surf.get() == NULL)
		return;
	plane->SetTexture(surf, 0, 0);
	paf::intrusive_ptr<paf::graph::Surface> mask = GetPluginTexture(plugin, kTexPanelMask);
	plane->SetTexture(mask, 0, 1);
	ShowWidgetNow(plane);
}

/* --- 1. MeVisualizer (380B, 0x81010b08..0x8101422e, vtable 0x81066d2c) --- */
class MeVisualizer : public filelist::BasicVisualizer {
public:
	static const char *TypeName() { return kVisMe; }

	/* 0x81010ebc */
	MeVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin)
		: filelist::BasicVisualizer(parent, plugin,
					    paf::IDParam(paf::s_empty_name, 0x33A6BC5Eu),
					    paf::IDParam(paf::s_empty_name, 0x95B0D92Au)),
		  m_parentWidget(parent),
		  m_userdata(NULL),
		  m_presenceHandle(-1),
		  m_activityHandle(-1),
		  m_jobSlots(),
		  m_panelCacheImage()
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
		sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
		sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
		m_jobSlots.SetRemovedFunction(OnJobRemovedBridge, this);

		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;

		paf::wstring displayName;
		SceInt32 initialStatus = 0;
		MeActivityInfo initialActivity;
		sce_paf_memset(&initialActivity, 0, sizeof(initialActivity));

		ApplyDefaultButtonHitBox(btn);

		if (IsAccountSignedIn()) {
			paf::common::SharedPtr<paf::job::JobItem> job(new JobGetMeInfo());
			m_jobSlots.Enqueue(
				0,
				paf::ui::filelist::Manager::GetJobQueue(
					paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
				job);
			m_presenceHandle = RegisterMePresenceObserver(&initialStatus,
								      OnPresenceChanged, this);
			m_activityHandle = RegisterMeActivityObserver(&initialActivity,
								      OnActivityChanged, this);
			RegisterClockJumpCallback(OnClockJump, this);
			ApplyDefaultDrawObjGrey(btn);
		} else {
			paf::string regName;
			if (GetRegMgrKeyString(kRegSystemCategory, kRegUsernameKey, regName) == SCE_OK)
				displayName = Utf8ToWString(regName.c_str());
			paf::intrusive_ptr<paf::graph::Surface> bgTex =
				GetPluginTexture(m_plugin, kTexMeOfflineBg);
			btn->SetTexture(bgTex);
			btn->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
				      NULL, 0x10001, 0, 0.0f, NULL, NULL);
		}

		paf::ui::Plane *panelPlane = FindPlaneByHash(btn, 0x2E42D1B8u);
		HideWidgetNow(panelPlane);

		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);

		int isPlus = 0;
		if (SceNpManager_BF8921C8(&isPlus) < 0)
			isPlus = 0;

		paf::ui::Plane *badgePlane = FindPlaneByHash(btn, 0x6F214EA1u);
		if (badgePlane != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> badgeTex =
				GetPluginTexture(m_plugin, kTexMeBadge);
			badgePlane->SetTexture(badgeTex);
			badgePlane->SetPos(paf::math::v4(isPlus != 0 ? -396.0f : -360.0f,
							 0.0f, 0.0f, 0.0f),
					   NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}

		paf::ui::Plane *plusPlane = FindPlaneByHash(btn, 0xF7F5FD94u);
		if (plusPlane != NULL) {
			if (isPlus != 0) {
				paf::intrusive_ptr<paf::graph::Surface> plusTex =
					GetPluginTexture(m_plugin, kTexPsPlus);
				plusPlane->SetTexture(plusTex);
			} else {
				HideWidgetNow(plusPlane);
			}
		}

		paf::ui::Plane *statusPlane = FindPlaneByHash(btn, 0x8B3F74B0u);
		if (statusPlane != NULL) {
			UpdateOnlineStatus(initialStatus);
			if (!IsAccountSignedIn())
				HideWidgetNow(statusPlane);
		}

		paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
		if (avatarPlane != NULL) {
			if (IsAccountSignedIn()) {
				HideWidgetNow(avatarPlane);
			} else {
				paf::intrusive_ptr<paf::graph::Surface> defTex =
					GetPluginTexture(m_plugin, kTexDefaultAvatar);
				if (defTex.get() != NULL) {
					avatarPlane->SetTexture(defTex);
					ShowWidgetNow(avatarPlane);
				}
			}
		}

		paf::ui::Text *nameText = FindTextByHash(btn, 0xEBA56501u);
		if (nameText != NULL) {
			nameText->SetString(displayName);
			if (!IsAccountSignedIn()) {
				nameText->SetPos(paf::math::v4(-210.0f, 0.0f, 0.0f, 0.0f),
						 NULL, 0x10000, 0, 0.0f, NULL, NULL);
				nameText->SetAlign(nameText->m_align_x, 0, nameText->m_align_z,
						   NULL);
			}
		}

		paf::ui::Text *activityText = FindTextByHash(btn, 0x4297D0F3u);
		paf::ui::Plane *gameIconPlane = FindPlaneByHash(btn, 0x356A8063u);
		paf::wstring actWide = Utf8ToWString(initialActivity.title);
		ReplaceNewlinesWithSpaces(actWide);
		if (activityText != NULL) {
			activityText->SetString(actWide);
			activityText->SetLayoutAttribute(
				static_cast<paf::graph::TextLayoutAttribute>(15), true);
			activityText->SetAdjust(activityText->m_adjust_x, 2,
						activityText->m_adjust_z);
			ShowWidgetNow(activityText);
			if (gameIconPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> gameTex =
					GetPluginTexture(m_plugin, kTexGameIcon);
				gameIconPlane->SetTexture(gameTex);
				if (!actWide.empty())
					ShowWidgetNow(gameIconPlane);
				else
					HideWidgetNow(gameIconPlane);
			}
		}

		HideWidgetNow(FindPlaneByHash(btn, 0xE91B8390u));
		HideWidgetNow(FindTextByHash(btn, 0x8EAE6A23u));

		AddChildEventCallback(paf::IDParam(paf::s_empty_name, 0xAA9450B3u),
				      kEvDecide, OnClick, this);
	}

	virtual ~MeVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisMe)
			return true;
		return filelist::BasicVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisMe; }

	/* 0x81011f9a */
	virtual void Stop()
	{
		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Widget *btn = FindWidgetByHash(item, 0xAA9450B3u);
			if (btn != NULL)
				UnregisterMeTrophyWidgetObserver(btn);
		}
		CancelJobSlot(m_jobSlots, 1);
		CancelJobSlot(m_jobSlots, 2);
		CancelJobSlot(m_jobSlots, 3);
		CancelJobSlot(m_jobSlots, 4);
		if (m_presenceHandle != -1)
			UnregisterMePresenceObserver(m_presenceHandle);
		if (m_activityHandle != -1)
			UnregisterMeActivityObserver(m_activityHandle);
		UnregisterClockJumpCallback(OnClockJump, this);
		m_jobSlots.CancelAll();
		filelist::BasicVisualizer::Stop();
	}

	/* 0x81012fa6 (virtual slot 14) */
	virtual void OnJobRemoved(uint32_t slotIndex,
				  paf::common::SharedPtr<paf::job::JobItem> job)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;

		switch (slotIndex) {
		case 0: {
			JobGetMeInfo *meJob = static_cast<JobGetMeInfo *>(job.get());
			if (meJob == NULL)
				return;
			sce_paf_memcpy(&m_npId, &meJob->m_profile.npId, sizeof(m_npId));

			SceUInt32 color = kDefaultPanelColor;
			if (meJob->m_profile.panelType == 1) {
				color = meJob->m_profile.color;
			} else if (meJob->m_profile.panelType == 2) {
				color = meJob->m_profile.color;
				if (sce_paf_strncmp(meJob->m_profile.panelUrl, m_panelPath, 0x7Fu) != 0) {
					EnqueueImageLoadJob(
						m_jobSlots, 3, 4, meJob->m_profile.panelUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}
			}

			item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
				       NULL, 0x10001, 0, 0.0f, NULL, NULL);
			ApplyDrawObjColorRgba(btn, color, 1.0f);

			paf::ui::Plane *trophyPlane = FindPlaneByHash(btn, 0xE91B8390u);
			if (trophyPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tTex =
					GetPluginTexture(m_plugin, kTexTrophyIcon);
				trophyPlane->SetTexture(tTex);
				ShowWidgetNow(trophyPlane);
			}

			if (IsTrophyObserverEnabled() != 0) {
				MeTrophySummary summary;
				paf::rtc::Tick tick;
				GetMeTrophySummary(&summary, &tick);
				RegisterMeTrophyWidgetObserver(btn, &m_npId, &tick,
							       OnTrophyUpdated, this);
				paf::ui::Text *lvlText = FindTextByHash(btn, 0x8EAE6A23u);
				if (lvlText != NULL) {
					SceInt32 lvl = (summary.level > 999) ? 999 : summary.level;
					wchar_t buf[4];
					sce_paf_memset(buf, 0, sizeof(buf));
					sce_paf_swprintf(buf, 4, L"%d", lvl);
					lvlText->SetString(paf::wstring(buf));
					ShowWidgetNow(lvlText);
				}
			} else {
				paf::ui::Text *lvlText = FindTextByHash(btn, 0x8EAE6A23u);
				if (lvlText != NULL) {
					wchar_t buf[4];
					sce_paf_memset(buf, 0, sizeof(buf));
					sce_paf_swprintf(buf, 4, L"%d", 1);
					lvlText->SetString(paf::wstring(buf));
					ShowWidgetNow(lvlText);
				}
			}

			paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
			if (avatarPlane != NULL) {
				if (meJob->m_profile.avatarUrl[0] != '\0') {
					if (sce_paf_strncmp(meJob->m_profile.avatarUrl,
							    m_avatarPath, 0x7Fu) != 0) {
						EnqueueImageLoadJob(
							m_jobSlots, 1, 2,
							meJob->m_profile.avatarUrl,
							paf::ui::filelist::Manager::GetJobQueue(
								paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
					}
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
					if (defTex.get() != NULL) {
						avatarPlane->SetTexture(defTex);
						ShowWidgetNow(avatarPlane);
					}
				}
			}

			paf::ui::Text *nameText = FindTextByHash(btn, 0xEBA56501u);
			if (nameText != NULL)
				nameText->SetString(Utf8ToWString(meJob->m_profile.onlineId));

			sce_paf_strncpy(m_avatarPath, meJob->m_profile.avatarUrl, 0x7Fu);
			sce_paf_strncpy(m_panelPath, meJob->m_profile.panelUrl, 0x80u);
			break;
		}
		case 1: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				JobImageLoad *imgJob = static_cast<JobImageLoad *>(job.get());
				surf = imgJob->m_surface;
			}
			if (surf.get() == NULL)
				surf = GetPluginTexture(m_plugin, kTexDefaultAvatar);
			paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
			if (avatarPlane != NULL && surf.get() != NULL) {
				avatarPlane->SetTexture(surf);
				ShowWidgetNow(avatarPlane);
			}
			break;
		}
		case 2: {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
			if (job) {
				if (job->IsCanceled())
					return;
				JobCacheImageLoad *cJob =
					static_cast<JobCacheImageLoad *>(job.get());
				cacheImg = cJob->m_cacheImage;
			}
			paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
			if (avatarPlane != NULL) {
				if (cacheImg.get() != NULL) {
					avatarPlane->SetDrawObjMaskBit(&cacheImg, 0, 0);
					avatarPlane->AddEventCallback(kEvCacheImageReady,
								      OnAvatarReady, NULL);
					avatarPlane->AddEventCallback(kEvCacheImageError,
								      OnAvatarError, m_plugin);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
					avatarPlane->SetTexture(defTex);
					ShowWidgetNow(avatarPlane);
				}
			}
			break;
		}
		case 3: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				JobImageLoad *imgJob = static_cast<JobImageLoad *>(job.get());
				surf = imgJob->m_surface;
			}
			paf::ui::Plane *panelPlane = FindPlaneByHash(btn, 0x2E42D1B8u);
			ApplyPanelSurfaceWithMask(panelPlane, m_plugin, surf);
			break;
		}
		case 4: {
			if (job) {
				if (job->IsCanceled())
					return;
				JobCacheImageLoad *cJob =
					static_cast<JobCacheImageLoad *>(job.get());
				m_panelCacheImage = cJob->m_cacheImage;
			}
			paf::ui::Plane *panelPlane = FindPlaneByHash(btn, 0x2E42D1B8u);
			if (panelPlane != NULL && m_panelCacheImage.get() != NULL) {
				panelPlane->SetDrawObjMaskBit(&m_panelCacheImage, 0, 0);
				panelPlane->AddEventCallback(kEvCacheImageReady, OnPanelReady,
							     this);
			}
			break;
		}
		default:
			break;
		}
	}

	/* 0x81010b34 */
	void UpdateOnlineStatus(SceInt32 status)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::ui::Plane *plane = FindPlaneByHash(btn, 0x8B3F74B0u);
		if (plane == NULL)
			return;

		paf::intrusive_ptr<paf::graph::Surface> tex;
		if (status == 1)
			tex = GetPluginTexture(m_plugin, kTexOfflineGrey);
		else if (status == 2)
			tex = GetPluginTexture(m_plugin, kTexOnlineAway);
		else if (status == 3)
			tex = GetPluginTexture(m_plugin, kTexOnlineGreen);

		if (tex.get() != NULL) {
			plane->SetTexture(tex);
			ShowWidgetNow(plane);
		} else {
			HideWidgetNow(plane);
		}
	}

	/* 0x8101223c */
	void RefreshUsername()
	{
		if (IsAccountSignedIn())
			return;
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::wstring wideName;
		paf::string utf8Name;
		if (GetRegMgrKeyString(kRegSystemCategory, kRegUsernameKey, utf8Name) == SCE_OK)
			wideName = Utf8ToWString(utf8Name.c_str());
		paf::ui::Text *text = FindTextByHash(btn, 0xEBA56501u);
		if (text != NULL) {
			text->SetString(wideName);
			text->SetPos(paf::math::v4(-210.0f, 0.0f, 0.0f, 0.0f),
				     NULL, 0x10000, 0, 0.0f, NULL, NULL);
			text->SetAlign(text->m_align_x, 0, text->m_align_z, NULL);
		}
	}

	/* 0x810128b6 */
	__attribute__((noinline)) void UpdateActivity(const MeActivityInfo *activity)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::ui::Text *actText = FindTextByHash(btn, 0x4297D0F3u);
		paf::ui::Plane *gameIcon = FindPlaneByHash(btn, 0x356A8063u);

		if (activity != NULL) {
			paf::wstring wide = Utf8ToWString(activity->title);
			ReplaceNewlinesWithSpaces(wide);
			if (actText != NULL) {
				actText->SetString(wide);
				actText->SetLayoutAttribute(
					static_cast<paf::graph::TextLayoutAttribute>(15), true);
				actText->SetAdjust(actText->m_adjust_x, 2, actText->m_adjust_z);
				ShowWidgetNow(actText);
				if (gameIcon != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> tex =
						GetPluginTexture(m_plugin, kTexGameIcon);
					gameIcon->SetTexture(tex);
					if (!wide.empty())
						ShowWidgetNow(gameIcon);
					else
						HideWidgetNow(gameIcon);
				}
			}
		} else {
			HideWidgetNow(actText);
			HideWidgetNow(gameIcon);
		}
	}

	/* 0x81012d10 */
	__attribute__((noinline)) void UpdateTrophyLevel(const MeTrophySummary *summary)
	{
		if (summary == NULL)
			return;
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::ui::Text *lvlText = FindTextByHash(btn, 0x8EAE6A23u);
		if (lvlText == NULL)
			return;
		SceInt32 lvl = (summary->level > 999) ? 999 : summary->level;
		wchar_t buf[4];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_swprintf(buf, 4, L"%d", lvl);
		lvlText->SetString(paf::wstring(buf));
		ShowWidgetNow(lvlText);
	}

	/* 0x81012464 */
	static void OnClockJump(SceInt32 event, void *userdata)
	{
		(void)event;
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self == NULL)
			return;
		paf::common::SharedPtr<paf::job::JobItem> job(new JobGetMeInfo());
		self->m_jobSlots.Enqueue(
			0,
			paf::ui::filelist::Manager::GetJobQueue(
				paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
			job);
	}

	/* 0x8101256e */
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
	}

	/* 0x810125b2 */
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		paf::Plugin *plugin = static_cast<paf::Plugin *>(userdata);
		if (w == NULL || plugin == NULL)
			return;
		w->DeleteEventCallback(kEvCacheImageError, OnAvatarError, NULL);
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			GetPluginTexture(plugin, kTexDefaultAvatar);
		w->SetTexture(defTex);
		ShowWidgetNow(w);
	}

	/* 0x810126b2 */
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		MeVisualizer *vis = static_cast<MeVisualizer *>(userdata);
		if (w == NULL)
			return;
		ShowWidgetNow(w);
		if (vis != NULL && vis->m_panelCacheImage.get() != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> surf =
				vis->m_panelCacheImage->GetImage();
			if (surf.get() != NULL) {
				w->SetTexture(surf, 0, 0);
				paf::intrusive_ptr<paf::graph::Surface> mask =
					GetPluginTexture(vis->m_plugin, kTexPanelMask);
				w->SetTexture(mask, 0, 1);
			}
		}
	}

	/* 0x810127e0 */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisMe))
			return;
		MeVisualizer *me = static_cast<MeVisualizer *>(vis.get());
		if (IsAccountSignedIn() && sce_paf_strlen(me->m_npId.handle.data) == 0)
			return;
		ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
		ContactsPageStack *stack = ContactsPageStack::GetInstance();
		if (launcher != NULL && stack != NULL) {
			stack->ShowBusyOverlay();
			if (launcher->ShowMe(&me->m_npId) < 0)
				stack->HideBusyOverlay();
		}
	}

	/* 0x810128a6 */
	static void OnPresenceChanged(SceInt32 status, void *userdata)
	{
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->UpdateOnlineStatus(status);
	}

	/* 0x81012d00 */
	static void OnActivityChanged(const MeActivityInfo *activity, void *userdata)
	{
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->UpdateActivity(activity);
	}

	/* 0x81012ef0 */
	static void OnTrophyUpdated(const MeTrophySummary *summary, const paf::rtc::Tick *tick,
				    void *userdata)
	{
		(void)tick;
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->UpdateTrophyLevel(summary);
	}

	/* 0x81012f02 */
	static void OnJobRemovedBridge(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userdata)
	{
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->OnJobRemoved(slotIndex, job);
	}

	paf::ui::Widget *m_parentWidget;
	SceNpId m_npId;
	void *m_userdata;
	SceInt32 m_presenceHandle;
	SceInt32 m_activityHandle;
	paf::common::JobSlots m_jobSlots;
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
	char m_avatarPath[127];
	char m_panelPath[128];
};
typedef char MeVisualizerSize[sizeof(MeVisualizer) == 380 ? 1 : -1];

/* --- 2. SubscribedFolderVisualizer (88B, 0x8101422e..0x81014a82, vtable 0x81066d70) --- */
class SubscribedFolderVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisSubscribedFolder; }

	/* 0x81014252 */
	SubscribedFolderVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				   paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	virtual ~SubscribedFolderVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisSubscribedFolder)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisSubscribedFolder; }

	/* 0x81014786 */
	virtual void OnAccessorUpdated()
	{
		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			SceInt64 cnt = (m_recordAccessor.get() != NULL)
					       ? m_recordAccessor->GetInt64("count", 0)
					       : 0;
			paf::ui::Button *btn = FindButtonByHash(item, 0x8A32EB06u);
			if (btn != NULL) {
				paf::ui::Text *cntText = FindTextByHash(btn, 0xDE61DBCAu);
				if (cntText != NULL) {
					char buf[8];
					sce_paf_snprintf(buf, 5, "%lld",
							 static_cast<long long>(cnt));
					paf::common::String cs(buf);
					cntText->SetString(cs.GetWString());
				}
			}
			SceInt32 state = 0;
			if (ContactsListController::GetInstance() != NULL)
				ContactsListController::GetInstance()->GetState(&state, NULL, NULL);
			ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
			if ((launcher == NULL || !launcher->m_launched) &&
			    item->GetListView() != NULL &&
			    item->GetListView()->IsInherit(paf::ui::FileList::TypeName())) {
				ShowWidgetNow(item->GetListView());
			}
		}
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x810149cc */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)self;
		(void)e;
		(void)userdata;
		ContactsPageManager *pageMgr = ContactsPageManager::GetInstance();
		if (pageMgr != NULL) {
			paf::Plugin::PageOpenParam openParam;
			openParam.option = 0x91;
			pageMgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageSubscribed),
					  openParam);
		}
	}

	paf::ui::Widget *m_parentWidget;
};
typedef char SubscribedFolderVisualizerSize[sizeof(SubscribedFolderVisualizer) == 88 ? 1 : -1];

SubscribedFolderVisualizer::SubscribedFolderVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0x66B0E37Au),
				 paf::IDParam(paf::s_empty_name, 0xFE840A84u),
				 accessor),
	  m_parentWidget(parent)
{
	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x8A32EB06u);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			paf::ui::Plane *iconPlane = FindPlaneByHash(btn, 0x916BB68Bu);
			if (iconPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					GetPluginTexture(plugin, kTexSubscribedFolder);
				iconPlane->SetTexture(tex);
			}
			paf::ui::Text *titleText = FindTextByHash(btn, 0x310157C0u);
			if (titleText != NULL)
				titleText->SetString(
					GetPluginString(plugin, kStrSubscribedTitle));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x8A32EB06u),
				kEvDecide, OnClick, this);
		}
	}
	paf::string cols("count");
	RequestUpdate(cols);
}

/* 0x8101077c */
static void OnSubscribedNoticeDialogClosed(int dialogId, int result, void *userdata)
{
	(void)userdata;
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (result == 2 && ContactsPageManager::GetInstance() != NULL) {
		paf::Plugin::PageOpenParam openParam;
		openParam.option = 0x91;
		ContactsPageManager::GetInstance()->OpenPage(
			paf::IDParam(paf::s_empty_name, kPageSubscribed), openParam);
	}
}

/* --- 3 & 4. FriendDBVisualizer & FriendSelectDBVisualizer (408B, 0x81014a82..0x81019968) --- */

/* 0x81014aae */
__attribute__((noinline)) static paf::string BuildFriendColumns()
{
	paf::string cols("tbl_game_psn_players_online_id");
	cols += ", ";
	cols += "online_id";
	cols += ", ";
	cols += "player_type";
	cols += ", ";
	cols += "avatar_url";
	cols += ", ";
	cols += "color";
	cols += ", ";
	cols += "sce_np_id";
	cols += ", ";
	cols += "online_status";
	cols += ", ";
	cols += "current_game_title";
	cols += ", ";
	cols += "current_game_title_id";
	cols += ", ";
	cols += "level";
	cols += ", ";
	cols += "updatetime";
	cols += ", ";
	cols += "plus";
	cols += ", ";
	cols += "panel_url";
	cols += ", ";
	cols += "platform_type";
	cols += ", ";
	cols += "game_presence_status";
	cols += ", ";
	cols += "system_party_room_type";
	return cols;
}

class MaxSelectionDialogListener : public CommonGuiDialogHandler {
public:
	virtual ~MaxSelectionDialogListener() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

class FriendDBVisualizer : public filelist::DBVisualizer {
public:
	/* 0x81014aa4 */
	__attribute__((noinline)) static const char *TypeName() { return kVisFriend; }

	/* 0x8101569a */
	__attribute__((noinline)) void InitVisualizer()
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
		sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
		sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
		InitCommonWidgets(true);
		paf::string cols = BuildFriendColumns();
		RequestUpdate(cols);
	}

	/* 0x81015f30 */
	__attribute__((noinline)) FriendDBVisualizer(
		paf::ui::Widget *parent, paf::Plugin *plugin,
		const paf::IDParam &templateId,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
		SceInt32 listKind)
		: filelist::DBVisualizer(parent, plugin, templateId,
					 paf::IDParam(paf::s_empty_name, 0x219BD06Au),
					 accessor),
		  m_parentWidget(parent),
		  m_clickCb(NULL),
		  m_clickUd(NULL),
		  m_listKind(listKind),
		  m_panelCacheImage(),
		  m_prevPlayerType(-2)
	{
		InitVisualizer();
	}

	virtual ~FriendDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == TypeName())
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return TypeName(); }

	/* 0x81016016 */
	virtual void Stop()
	{
		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Widget *btn = FindWidgetByHash(item, 0x65BC308Du);
			if (btn != NULL)
				UnregisterFriendTrophyWidgetObserver(btn);
		}
		CancelJobSlot(m_accessorJobSlots, 1);
		CancelJobSlot(m_accessorJobSlots, 2);
		CancelJobSlot(m_accessorJobSlots, 3);
		CancelJobSlot(m_accessorJobSlots, 4);
		filelist::DBVisualizer::Stop();
	}

	/* 0x8101796a */
	virtual void OnAccessorUpdated()
	{
		ApplyRecord();
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x81017c24 */
	virtual void RequestRefresh()
	{
		paf::string cols = BuildFriendColumns();
		RequestUpdate(cols);
	}

	/* 0x81017988 */
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}
		paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
		if (btn == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}

		switch (slotIndex) {
		case 1: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			if (surf.get() == NULL)
				surf = GetPluginTexture(m_plugin, kTexDefaultAvatar);
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xDC401A27u);
			if (avatar != NULL && surf.get() != NULL) {
				avatar->SetTexture(surf);
				ShowWidgetNow(avatar);
			}
			break;
		}
		case 2: {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
			if (job) {
				if (job->IsCanceled())
					return;
				cacheImg = static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xDC401A27u);
			if (avatar != NULL) {
				if (cacheImg.get() != NULL) {
					avatar->SetDrawObjMaskBit(&cacheImg, 0, 0);
					avatar->AddEventCallback(kEvCacheImageReady,
								 OnAvatarReady, NULL);
					avatar->AddEventCallback(kEvCacheImageError,
								 OnAvatarError, m_plugin);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
					avatar->SetTexture(defTex);
					ShowWidgetNow(avatar);
				}
			}
			break;
		}
		case 3: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0x48EA3550u);
			ApplyPanelSurfaceWithMask(panel, m_plugin, surf);
			break;
		}
		case 4: {
			if (job) {
				if (job->IsCanceled())
					return;
				m_panelCacheImage =
					static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0x48EA3550u);
			if (panel != NULL && m_panelCacheImage.get() != NULL) {
				panel->SetDrawObjMaskBit(&m_panelCacheImage, 0, 0);
				panel->AddEventCallback(kEvCacheImageReady, OnPanelReady,
							this);
			}
			break;
		}
		default:
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			break;
		}
	}

protected:
	/* 0x810156b4 */
	void InitCommonWidgets(bool registerDecide)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
		if (btn == NULL)
			return;
		ApplyDefaultButtonHitBox(btn);
		ApplyDefaultDrawObjGrey(btn);
		if (registerDecide) {
			AddChildEventCallback(paf::IDParam(paf::s_empty_name, 0x65BC308Du),
					      kEvDecide, OnClick, this);
		}
		HideWidgetNow(FindPlaneByHash(btn, 0xDC401A27u));
		HideWidgetNow(FindPlaneByHash(btn, 0x48EA3550u));
		HideWidgetNow(FindPlaneByHash(btn, 0xF24F76E1u));
		HideWidgetNow(FindPlaneByHash(btn, 0x6CD7B01Du));
		HideWidgetNow(FindPlaneByHash(btn, 0x6253EEAEu));
		HideWidgetNow(FindPlaneByHash(btn, 0x0320F59Fu));
		HideWidgetNow(FindTextByHash(btn, 0x963A6467u));
		HideWidgetNow(FindPlaneByHash(btn, 0xB7EE5233u));
		HideWidgetNow(FindTextByHash(btn, 0x15182698u));
	}

	/* 0x8101628c */
	__attribute__((noinline)) void ApplyRecord()
	{
		if (m_recordAccessor.get() == NULL)
			return;
		SceInt64 colorVal = m_recordAccessor->GetInt64("color", 0);
		SceInt64 playerType = m_recordAccessor->GetInt64("player_type", 0);
		SceInt64 onlineStatus = m_recordAccessor->GetInt64("online_status", -1);
		SceInt64 level = m_recordAccessor->GetInt64("level", 0);
		SceInt64 plusFlag = m_recordAccessor->GetInt64("plus", 0);
		SceInt64 platformType = m_recordAccessor->GetInt64("platform_type", 0);
		SceInt64 gamePresStatus = m_recordAccessor->GetInt64("game_presence_status", 0);
		SceInt64 partyRoomType = m_recordAccessor->GetInt64("system_party_room_type", 0);

		const char *tblOnlineId =
			m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
		const char *onlineId = m_recordAccessor->GetString("online_id", NULL);
		const char *avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
		const char *panelUrl = m_recordAccessor->GetString("panel_url", NULL);
		const char *gameTitle = m_recordAccessor->GetString("current_game_title", NULL);
		const char *updateTime = m_recordAccessor->GetString("updatetime", NULL);
		const void *npIdBlob = m_recordAccessor->GetBlob("sce_np_id", NULL);
		if (npIdBlob != NULL)
			sce_paf_memcpy(&m_npId, npIdBlob, sizeof(m_npId));

		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
			if (btn != NULL) {
				if (playerType == 4 &&
				    (gamePresStatus == 1 || partyRoomType == 2)) {
					btn->SetGlowAnim(7, true);
				} else {
					btn->SetGlowAnim(0, true);
				}

				item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
					       NULL, 0x10001, 0, 0.0f, NULL, NULL);

				SceUInt32 rgba = (colorVal != 0)
							 ? static_cast<SceUInt32>(colorVal)
							 : kDefaultPanelColor;
				ApplyDrawObjColorRgba(btn, rgba, 1.0f);

				paf::ui::Text *onlineIdText = FindTextByHash(btn, 0xE5AD32EFu);
				if (onlineIdText != NULL) {
					if (tblOnlineId != NULL)
						onlineIdText->SetString(Utf8ToWString(tblOnlineId));
					else if (onlineId != NULL)
						onlineIdText->SetString(Utf8ToWString(onlineId));
				}

				paf::ui::Plane *statusPlane = FindPlaneByHash(btn, 0xF24F76E1u);
				if (statusPlane != NULL) {
					if (playerType == 4) {
						SceUInt32 stHash = kTexOnlineUnknown;
						if (onlineStatus == 2)
							stHash = kTexOnlineGreen;
						else if (onlineStatus == 1)
							stHash = kTexOnlineAway;
						else if (onlineStatus == 0)
							stHash = kTexOfflineGrey;
						paf::intrusive_ptr<paf::graph::Surface> stTex =
							GetPluginTexture(m_plugin, stHash);
						statusPlane->SetTexture(stTex);
						ShowWidgetNow(statusPlane);
					} else {
						HideWidgetNow(statusPlane);
					}
				}

				paf::ui::Plane *plusPlane = FindPlaneByHash(btn, 0x6CD7B01Du);
				if (plusPlane != NULL) {
					if (plusFlag != 0) {
						paf::intrusive_ptr<paf::graph::Surface> pTex =
							GetPluginTexture(m_plugin, kTexPsPlus);
						plusPlane->SetTexture(pTex);
						ShowWidgetNow(plusPlane);
					} else {
						HideWidgetNow(plusPlane);
					}
				}

				paf::ui::Text *gameText = FindTextByHash(btn, 0xB244DF22u);
				paf::ui::Plane *gameIcon = FindPlaneByHash(btn, 0x6253EEAEu);
				paf::ui::Plane *platPlane = FindPlaneByHash(btn, 0x0320F59Fu);
				paf::ui::Text *reqText = FindTextByHash(btn, 0x963A6467u);

				if (playerType == 2) {
					HideWidgetNow(gameText);
					HideWidgetNow(gameIcon);
					HideWidgetNow(platPlane);
					if (reqText != NULL) {
						reqText->SetString(
							GetPluginString(m_plugin, kStrPendingRequest));
						ShowWidgetNow(reqText);
					}
				} else {
					HideWidgetNow(reqText);
					paf::wstring gameWide = Utf8ToWString(gameTitle);
					ReplaceNewlinesWithSpaces(gameWide);
					if (gameText != NULL) {
						gameText->SetString(gameWide);
						gameText->SetLayoutAttribute(
							static_cast<paf::graph::TextLayoutAttribute>(15),
							true);
						gameText->SetAdjust(gameText->m_adjust_x, 2,
								    gameText->m_adjust_z);
						gameText->AddEventCallback(
							kEvLayoutUpdated,
							(platformType != 0) ? OnGameTitleLayoutWithPlat
									    : OnGameTitleLayoutNoPlat,
							btn);
						ShowWidgetNow(gameText);
					}
					if (gameIcon != NULL) {
						if (!gameWide.empty() && onlineStatus > 0) {
							paf::intrusive_ptr<paf::graph::Surface> gTex =
								GetPluginTexture(m_plugin,
										 kTexGameIcon);
							gameIcon->SetTexture(gTex);
							ShowWidgetNow(gameIcon);
						} else {
							HideWidgetNow(gameIcon);
						}
					}
					if (platPlane != NULL) {
						if (platformType == 1) {
							paf::intrusive_ptr<paf::graph::Surface> pTex =
								GetPluginTexture(m_plugin,
										 kTexPlatformVita);
							platPlane->SetTexture(pTex);
							platPlane->SetSize(
								paf::math::v4(82.0f, 22.0f, 0.0f, 0.0f),
								NULL, 0x10004, 0, 0.0f, NULL, NULL);
							ShowWidgetNow(platPlane);
						} else if (platformType == 2) {
							paf::intrusive_ptr<paf::graph::Surface> pTex =
								GetPluginTexture(m_plugin,
										 kTexPlatformPs3);
							platPlane->SetTexture(pTex);
							platPlane->SetSize(
								paf::math::v4(58.0f, 22.0f, 0.0f, 0.0f),
								NULL, 0x10004, 0, 0.0f, NULL, NULL);
							ShowWidgetNow(platPlane);
						} else {
							HideWidgetNow(platPlane);
						}
					}
				}

				paf::ui::Plane *trophyIcon = FindPlaneByHash(btn, 0xB7EE5233u);
				paf::ui::Text *trophyLvl = FindTextByHash(btn, 0x15182698u);
				if (playerType == 4) {
					if (trophyIcon != NULL) {
						paf::intrusive_ptr<paf::graph::Surface> tTex =
							GetPluginTexture(m_plugin, kTexTrophyIcon);
						trophyIcon->SetTexture(tTex);
						ShowWidgetNow(trophyIcon);
					}
					if (trophyLvl != NULL) {
						if (level <= 0) {
							trophyLvl->SetString(
								GetPluginString(m_plugin,
										kStrDashFallback));
						} else {
							SceInt64 clamped = (level > 999) ? 999 : level;
							trophyLvl->SetString(
								FormatSignedCount(clamped));
						}
						ShowWidgetNow(trophyLvl);
					}
					if (IsTrophyObserverEnabled() != 0 && updateTime != NULL) {
						paf::rtc::Tick tick;
						tick = 0;
						paf::rtc::ParseRFC3339(&tick, updateTime);
						RegisterFriendTrophyWidgetObserver(
							btn, &tick, OnTrophyNeedUpdate, this);
					}
				} else {
					HideWidgetNow(trophyIcon);
					HideWidgetNow(trophyLvl);
					UnregisterFriendTrophyWidgetObserver(btn);
				}

				if (avatarUrl != NULL) {
					if (sce_paf_strncmp(avatarUrl, m_avatarPath, 0x7Fu) != 0) {
						EnqueueImageLoadJob(
							m_accessorJobSlots, 1, 2, avatarUrl,
							paf::ui::filelist::Manager::GetJobQueue(
								paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
					}
				} else {
					paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xDC401A27u);
					if (avatar != NULL) {
						paf::intrusive_ptr<paf::graph::Surface> defTex =
							GetPluginTexture(m_plugin, kTexDefaultAvatar);
						avatar->SetTexture(defTex);
						ShowWidgetNow(avatar);
					}
				}

				if (panelUrl != NULL &&
				    sce_paf_strncmp(panelUrl, m_panelPath, 0x80u) != 0) {
					EnqueueImageLoadJob(
						m_accessorJobSlots, 3, 4, panelUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}

				m_prevPlayerType = playerType;
			}
		}

		if (avatarUrl != NULL)
			sce_paf_strncpy(m_avatarPath, avatarUrl, 0x7Fu);
		else
			sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));

		if (panelUrl != NULL)
			sce_paf_strncpy(m_panelPath, panelUrl, 0x80u);
		else
			sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
	}

	/* 0x8101844c */
	static void OnGameTitleLayoutWithPlat(int32_t type, paf::ui::Handler *self,
					      paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);
		paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(userdata);
		if (text == NULL)
			return;
		text->DeleteEventCallback(kEvLayoutUpdated, OnGameTitleLayoutWithPlat, btn);
		float width = text->m_size.extract_x();
		if (width > 440.0f) {
			text->SetSize(paf::math::v4(440.0f, text->m_size.extract_y(), 0.0f, 0.0f),
				      NULL, 0x10004, 0, 0.0f, NULL, NULL);
			width = 440.0f;
		}
		if (btn != NULL) {
			paf::ui::Plane *plat = FindPlaneByHash(btn, 0x0320F59Fu);
			if (plat != NULL) {
				plat->SetPos(paf::math::v4(text->m_pos.extract_x() + width + 8.0f,
							   plat->m_pos.extract_y(), 0.0f, 0.0f),
					     NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
		}
	}

	/* 0x810187de */
	static void OnGameTitleLayoutNoPlat(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);
		text->DeleteEventCallback(kEvLayoutUpdated, OnGameTitleLayoutNoPlat, userdata);
		if (text != NULL && text->m_size.extract_x() > 440.0f) {
			text->SetSize(paf::math::v4(440.0f, text->m_size.extract_y(), 0.0f, 0.0f),
				      NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
	}

	/* 0x8101889c */
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
	}

	/* 0x810188e0 */
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		paf::Plugin *plugin = static_cast<paf::Plugin *>(userdata);
		if (w == NULL || plugin == NULL)
			return;
		w->DeleteEventCallback(kEvCacheImageError, OnAvatarError, NULL);
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			GetPluginTexture(plugin, kTexDefaultAvatar);
		w->SetTexture(defTex);
		ShowWidgetNow(w);
	}

	/* 0x810189e0 */
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		FriendDBVisualizer *vis = static_cast<FriendDBVisualizer *>(userdata);
		if (w == NULL)
			return;
		ShowWidgetNow(w);
		if (vis != NULL && vis->m_panelCacheImage.get() != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> surf =
				vis->m_panelCacheImage->GetImage();
			if (surf.get() != NULL) {
				w->SetTexture(surf, 0, 0);
				paf::intrusive_ptr<paf::graph::Surface> mask =
					GetPluginTexture(vis->m_plugin, kTexPanelMask);
				w->SetTexture(mask, 0, 1);
			}
		}
	}

	/* 0x81018b14 */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisFriend))
			return;
		FriendDBVisualizer *fv = static_cast<FriendDBVisualizer *>(vis.get());
		ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
		if (launcher == NULL || fv->m_plugin == NULL)
			return;

		if (fv->m_listKind == 5) {
			paf::ui::Scene *scene = fv->m_plugin->PageRoot(
				paf::IDParam(paf::s_empty_name, kPageHistorySelect));
			paf::ui::Widget *host = FindWidgetByHash(scene, kWidgetHistSelectHost);
			if (host != NULL)
				launcher->ScheduleSelectTimer(host, 0, &fv->m_npId, 0.2f);
		} else {
			paf::ui::Scene *scene = fv->m_plugin->PageRoot(
				paf::IDParam(paf::s_empty_name, kPageFriendList));
			paf::ui::Widget *box = FindWidgetByHash(scene, kWidgetListBoxMain);
			launcher->ShowWithTransition(2, box, item->GetListView(), NULL,
						     &fv->m_npId, fv->m_listKind);
		}
	}

	/* 0x81018f36 */
	static void OnTrophyNeedUpdate(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userdata)
	{
		(void)type;
		(void)self;
		(void)e;
		FriendDBVisualizer *fv = static_cast<FriendDBVisualizer *>(userdata);
		if (fv != NULL) {
			const SceNpId *npId = static_cast<const SceNpId *>(
				fv->m_recordAccessor->GetBlob("sce_np_id", NULL));
			RequestFriendTrophyByNpId(npId);
		}
	}

	paf::ui::Widget *m_parentWidget;
	void *m_clickCb;
	void *m_clickUd;
	SceInt32 m_listKind;
	SceNpId m_npId;
	char m_avatarPath[127];
	char m_panelPath[128];
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
	SceInt64 m_prevPlayerType;
};
typedef char FriendDBVisualizerSize[sizeof(FriendDBVisualizer) == 408 ? 1 : -1];

class FriendSelectDBVisualizer : public FriendDBVisualizer {
public:
	/* 0x81019092 */
	__attribute__((noinline)) FriendSelectDBVisualizer(
		paf::ui::Widget *parent, paf::Plugin *plugin,
		const paf::IDParam &templateId,
		paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
		SceInt32 listKind);

	/* 0x81018f50 */
	__attribute__((noinline)) void InitSelectWidgets()
	{
		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::CheckBox *cb = FindCheckBoxByHash(item, 0x2EC71343u);
			if (cb != NULL) {
				cb->AddEventCallback(kEvCheckBoxChanged, OnCheckBoxChanged,
						     item);
			}
			paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
			if (btn != NULL) {
				btn->AddEventCallback(kEvDecide, OnRowDecide, item);
			}
		}
	}

	virtual ~FriendSelectDBVisualizer() {}

	/* 0x81019102 */
	virtual void OnAccessorUpdated()
	{
		FriendDBVisualizer::OnAccessorUpdated();
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL || m_recordAccessor.get() == NULL)
			return;
		paf::ui::CheckBox *cb = FindCheckBoxByHash(item, 0x2EC71343u);
		if (cb == NULL)
			return;
		const void *npIdBlob = m_recordAccessor->GetBlob("sce_np_id", NULL);
		if (npIdBlob != NULL && SceFriendListData::GetInstance() != NULL) {
			SceInt32 st = SceFriendListData::GetInstance()->GetEntryStatus(
				static_cast<const SceNpId *>(npIdBlob));
			cb->SetCheck(st == 1, 0.0f, false);
		}
	}

	/* 0x81019236 */
	static void OnCheckBoxChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(self);
		paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(userdata);
		if (cb == NULL || item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisFriend))
			return;
		FriendDBVisualizer *fv = static_cast<FriendDBVisualizer *>(vis.get());
		SceFriendListData *listData = SceFriendListData::GetInstance();
		if (listData == NULL)
			return;

		const void *npIdBlob = (fv->m_recordAccessor.get() != NULL)
					       ? fv->m_recordAccessor->GetBlob("sce_np_id", NULL)
					       : NULL;
		if (cb->IsChecked()) {
			if (fv->m_plugin != NULL && npIdBlob != NULL)
				listData->SelectEntry(static_cast<const SceNpId *>(npIdBlob));
			SceInt32 maxSel = listData->GetMaxSelection();
			if (maxSel > 0 && listData->GetSelectedCount() > maxSel) {
				cb->SetCheck(false, -0.1f, false);
				wchar_t numBuf[4];
				sce_paf_memset(numBuf, 0, sizeof(numBuf));
				sce_paf_swprintf(numBuf, 4, L"%ld", static_cast<long>(maxSel));
				paf::wstring fmt = GetPluginString(fv->m_plugin, kStrMaxSelectMsg);
				paf::wstring msg = shellFormatText(
					fmt.c_str(), numBuf, L"", L"", L"", L"",
					L"", L"", L"", L"", L"", L"");
				CommonGuiMessageDialogParam dlgParam;
				dlgParam.message = msg;
				dlgParam.defaultButton = 0;
				dlgParam.cancelButton = 0;
				dlgParam.modal = true;
				dlgParam.handler = new MaxSelectionDialogListener();
				SceCommonGuiDialog_20B141F1(&dlgParam);
			}
		} else if (fv->m_plugin != NULL && npIdBlob != NULL) {
			listData->DeselectEntry(static_cast<const SceNpId *>(npIdBlob));
		}

		if (fv->m_plugin != NULL) {
			paf::ui::Scene *scene = fv->m_plugin->PageRoot(
				paf::IDParam(paf::s_empty_name, kPageFriendSelect));
			paf::ui::Button *okBtn = FindButtonByHash(scene, kWidgetSelectOkBtn);
			if (okBtn != NULL) {
				if (listData->GetDeltaSelectedCount() != 0)
					okBtn->Enable(false);
				else
					okBtn->Disable(false);
			}
		}
	}

	/* 0x8101970a */
	static void OnRowDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(userdata);
		if (self == NULL || item == NULL)
			return;
		paf::ui::CheckBox *cb = FindCheckBoxByHash(item, 0x2EC71343u);
		if (cb == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisFriend))
			return;
		cb->SetCheck(!cb->IsChecked(), -0.1f, false);
	}
};
typedef char FriendSelectDBVisualizerSize[sizeof(FriendSelectDBVisualizer) == 408 ? 1 : -1];

FriendSelectDBVisualizer::FriendSelectDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 listKind)
	: FriendDBVisualizer(parent, plugin, templateId, accessor, listKind)
{
	InitSelectWidgets();
}

/* --- 5. HistoryMeDBVisualizer (368B, 0x81019968..0x8101d2dc, vtable 0x81066ec4) --- */

/* 0x81019ac4 */
__attribute__((noinline)) static paf::string BuildHistoryMeColumns()
{
	paf::string cols("date");
	cols += ", ";
	cols += "log_id";
	cols += ", ";
	cols += "tbl_game_psn_players_online_id";
	cols += ", ";
	cols += "sce_np_id";
	cols += ", ";
	cols += "tbl_game_title_title_id";
	cols += ", ";
	cols += "short_title_name";
	cols += ", ";
	cols += "long_title_name";
	cols += ", ";
	cols += "description";
	cols += ", ";
	cols += "player_type";
	cols += ", ";
	cols += "avatar_url";
	cols += ", ";
	cols += "color";
	cols += ", ";
	cols += "panel_url";
	cols += ", ";
	cols += "plus";
	return cols;
}

class HistoryMeDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisHistoryMe; }

	/* 0x8101a530 */
	HistoryMeDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			      SceInt32 listKind);

	virtual ~HistoryMeDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisHistoryMe)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisHistoryMe; }

	/* 0x8101ac24 */
	virtual void Stop()
	{
		CancelJobSlot(m_accessorJobSlots, 1);
		CancelJobSlot(m_accessorJobSlots, 2);
		CancelJobSlot(m_accessorJobSlots, 3);
		CancelJobSlot(m_accessorJobSlots, 4);
		CancelJobSlot(m_accessorJobSlots, 5);
		filelist::DBVisualizer::Stop();
	}

	/* 0x8101c102 */
	virtual void OnAccessorUpdated()
	{
		ApplyRecord();
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x8101bc64 */
	virtual void RequestRefresh()
	{
		paf::string cols = BuildHistoryMeColumns();
		RequestUpdate(cols);
	}

	/* 0x8101c120 */
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}
		paf::ui::Button *btn = FindButtonByHash(item, 0x80A718CCu);
		if (btn == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}

		switch (slotIndex) {
		case 1: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			if (surf.get() == NULL)
				surf = GetPluginTexture(m_plugin, kTexDefaultAvatar);
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xF6D9DF06u);
			if (avatar != NULL && surf.get() != NULL) {
				avatar->SetTexture(surf);
				ShowWidgetNow(avatar);
			}
			break;
		}
		case 3: {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
			if (job) {
				if (job->IsCanceled())
					return;
				cacheImg = static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xF6D9DF06u);
			if (avatar != NULL) {
				if (cacheImg.get() != NULL) {
					avatar->SetDrawObjMaskBit(&cacheImg, 0, 0);
					avatar->AddEventCallback(kEvCacheImageReady,
								 OnAvatarReady, NULL);
					avatar->AddEventCallback(kEvCacheImageError,
								 OnAvatarError, m_plugin);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
					avatar->SetTexture(defTex);
					ShowWidgetNow(avatar);
				}
			}
			break;
		}
		case 4: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0x059EF33Fu);
			ApplyPanelSurfaceWithMask(panel, m_plugin, surf);
			break;
		}
		case 5: {
			if (job) {
				if (job->IsCanceled())
					return;
				m_panelCacheImage =
					static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0x059EF33Fu);
			if (panel != NULL && m_panelCacheImage.get() != NULL) {
				panel->SetDrawObjMaskBit(&m_panelCacheImage, 0, 0);
				panel->AddEventCallback(kEvCacheImageReady, OnPanelReady,
							this);
			}
			break;
		}
		default:
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			break;
		}
	}

private:
	/* 0x8101ae78 */
	__attribute__((noinline)) void ApplyRecord()
	{
		if (m_recordAccessor.get() == NULL)
			return;
		SceInt64 playerType = m_recordAccessor->GetInt64("player_type", 0);
		const char *onlineId =
			m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
		const char *dateStr = m_recordAccessor->GetString("date", NULL);
		const char *shortTitle = m_recordAccessor->GetString("short_title_name", NULL);
		const char *longTitle = m_recordAccessor->GetString("long_title_name", NULL);
		const void *npIdBlob = m_recordAccessor->GetBlob("sce_np_id", NULL);

		const char *avatarUrl = NULL;
		const char *panelUrl = NULL;
		SceUInt32 color = kDefaultPanelColor;
		SceInt32 plusFlag = 0;

		bool isKnownRelation =
			(playerType == 2 || playerType == 3 || playerType == 4 || playerType == 5);
		if (isKnownRelation) {
			SceInt64 colVal = m_recordAccessor->GetInt64("color", 0);
			color = (colVal != 0) ? static_cast<SceUInt32>(colVal) : kDefaultPanelColor;
			plusFlag = static_cast<SceInt32>(m_recordAccessor->GetInt64("plus", 0));
			avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
			panelUrl = m_recordAccessor->GetString("panel_url", NULL);
		} else {
			m_otherfriendCache = static_cast<SceInt32>(
				m_recordAccessor->GetInt64("otherfriend_is_cache", 0));
			if (m_otherfriendCache != 0) {
				SceInt64 colVal = m_recordAccessor->GetInt64("otherfriend_color", 0);
				color = (colVal != 0) ? static_cast<SceUInt32>(colVal)
						      : kDefaultPanelColor;
				plusFlag = static_cast<SceInt32>(
					m_recordAccessor->GetInt64("otherfriend_plus", 0));
				avatarUrl = m_recordAccessor->GetString("otherfriend_avatarurl",
									NULL);
				panelUrl = m_recordAccessor->GetString("otherfriend_plateurl",
								       NULL);
			} else if (!m_fofEnqueued && npIdBlob != NULL &&
				   SceFriendFoFProfileManager::GetInstance() != NULL) {
				SceFriendFoFProfileManager::GetInstance()->EnqueueNpId(
					static_cast<const SceNpId *>(npIdBlob));
				m_fofEnqueued = true;
			}
		}

		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Button *btn = FindButtonByHash(item, 0x80A718CCu);
			if (btn != NULL) {
				if (color != m_prevColor) {
					ApplyDrawObjColorRgba(btn, color, 1.0f);
					m_prevColor = color;
				}
				if (plusFlag != m_prevPlus) {
					paf::ui::Plane *plusPlane = FindPlaneByHash(btn, 0x6CD7B01Du);
					if (plusPlane != NULL) {
						if (plusFlag != 0) {
							paf::intrusive_ptr<paf::graph::Surface> pTex =
								GetPluginTexture(m_plugin,
										 kTexPsPlus);
							plusPlane->SetTexture(pTex);
							ShowWidgetNow(plusPlane);
						} else {
							HideWidgetNow(plusPlane);
						}
					}
					m_prevPlus = plusFlag;
				}

				paf::ui::Plane *blockedPlane = FindPlaneByHash(btn, 0xA81D3312u);
				paf::ui::Text *nameText = FindTextByHash(btn, 0x6EADF519u);
				if (playerType == 5) {
					ShowWidgetNow(blockedPlane);
					if (nameText != NULL) {
						nameText->SetPos(
							paf::math::v4(-210.0f,
								      nameText->m_pos.extract_y(),
								      0.0f, 0.0f),
							NULL, 0x10000, 0, 0.0f, NULL, NULL);
					}
				} else {
					HideWidgetNow(blockedPlane);
				}

				if (nameText != NULL && onlineId != NULL)
					nameText->SetString(Utf8ToWString(onlineId));

				paf::ui::Text *dateText = FindTextByHash(btn, 0xB2D95A40u);
				if (dateText != NULL && dateStr != NULL) {
					dateText->SetString(
						FormatRfc3339LocalTime(m_plugin, dateStr));
				}

				paf::ui::Text *titleText = FindTextByHash(btn, 0xC0CB5D1Fu);
				if (titleText != NULL) {
					const char *srcTitle =
						(longTitle != NULL && longTitle[0] != '\0')
							? longTitle
							: shortTitle;
					paf::wstring titleWide = Utf8ToWString(srcTitle);
					ReplaceNewlinesWithSpaces(titleWide);
					titleText->SetString(titleWide);
					titleText->SetLayoutAttribute(
						static_cast<paf::graph::TextLayoutAttribute>(15),
						true);
					titleText->SetAdjust(titleText->m_adjust_x, 2,
							     titleText->m_adjust_z);
				}

				if (avatarUrl != NULL && avatarUrl[0] != '\0') {
					if (sce_paf_strncmp(avatarUrl, m_avatarPath, 0x7Fu) != 0) {
						EnqueueImageLoadJob(
							m_accessorJobSlots, 1, 3, avatarUrl,
							paf::ui::filelist::Manager::GetJobQueue(
								paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
					}
				} else {
					paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xF6D9DF06u);
					if (avatar != NULL) {
						paf::intrusive_ptr<paf::graph::Surface> defTex =
							GetPluginTexture(m_plugin,
									 kTexDefaultAvatar);
						avatar->SetTexture(defTex);
						ShowWidgetNow(avatar);
					}
				}

				if (panelUrl != NULL && panelUrl[0] != '\0' &&
				    sce_paf_strncmp(panelUrl, m_panelPath, 0x80u) != 0) {
					EnqueueImageLoadJob(
						m_accessorJobSlots, 4, 5, panelUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}
			}
		}

		if (avatarUrl != NULL)
			sce_paf_strncpy(m_avatarPath, avatarUrl, 0x7Fu);
		else
			sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));

		if (panelUrl != NULL)
			sce_paf_strncpy(m_panelPath, panelUrl, 0x80u);
		else
			sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
	}

	/* 0x8101cb64 */
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
	}

	/* 0x8101cba8 */
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		paf::Plugin *plugin = static_cast<paf::Plugin *>(userdata);
		if (w == NULL || plugin == NULL)
			return;
		w->DeleteEventCallback(kEvCacheImageError, OnAvatarError, NULL);
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			GetPluginTexture(plugin, kTexDefaultAvatar);
		w->SetTexture(defTex);
		ShowWidgetNow(w);
	}

	/* 0x8101cca8 */
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		HistoryMeDBVisualizer *vis = static_cast<HistoryMeDBVisualizer *>(userdata);
		if (w == NULL)
			return;
		ShowWidgetNow(w);
		if (vis != NULL && vis->m_panelCacheImage.get() != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> surf =
				vis->m_panelCacheImage->GetImage();
			if (surf.get() != NULL) {
				w->SetTexture(surf, 0, 0);
				paf::intrusive_ptr<paf::graph::Surface> mask =
					GetPluginTexture(vis->m_plugin, kTexPanelMask);
				w->SetTexture(mask, 0, 1);
			}
		}
	}

	/* 0x8101ce58 */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisHistoryMe))
			return;
		HistoryMeDBVisualizer *hm = static_cast<HistoryMeDBVisualizer *>(vis.get());
		if (hm->m_recordAccessor.get() == NULL || hm->m_plugin == NULL)
			return;
		const void *npIdBlob = hm->m_recordAccessor->GetBlob("sce_np_id", NULL);
		if (npIdBlob == NULL)
			return;
		SceNpId npId;
		sce_paf_memcpy(&npId, npIdBlob, sizeof(npId));

		ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
		if (launcher == NULL)
			return;
		if (hm->m_listKind == 7) {
			paf::ui::Scene *scene = hm->m_plugin->PageRoot(
				paf::IDParam(paf::s_empty_name, kPageHistoryMe));
			paf::ui::Widget *box = FindWidgetByHash(scene, kWidgetListBoxHistory);
			launcher->ShowWithTransition(2, box, item->GetListView(), NULL, &npId, 7);
		} else if (hm->m_listKind == 6) {
			paf::ui::Scene *scene = hm->m_plugin->PageRoot(
				paf::IDParam(paf::s_empty_name, kPageHistorySelect));
			paf::ui::Widget *host = FindWidgetByHash(scene, kWidgetHistSelectHost);
			if (host != NULL)
				launcher->ScheduleSelectTimer(host, 0, &npId, 0.2f);
		}
	}

	paf::ui::Widget *m_parentWidget;
	SceInt32 m_listKind;
	SceUInt32 m_prevColor;
	SceInt32 m_prevPlus;
	char m_avatarPath[127];
	char m_panelPath[128];
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
	bool m_fofEnqueued;
	SceInt32 m_otherfriendCache;
};
typedef char HistoryMeDBVisualizerSize[sizeof(HistoryMeDBVisualizer) == 368 ? 1 : -1];

HistoryMeDBVisualizer::HistoryMeDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 listKind)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0xC13F0EC9u),
				 paf::IDParam(paf::s_empty_name, 0x5652308Eu),
				 accessor),
	  m_parentWidget(parent),
	  m_listKind(listKind),
	  m_prevColor(0),
	  m_prevPlus(2),
	  m_panelCacheImage(),
	  m_fofEnqueued(false),
	  m_otherfriendCache(0)
{
	sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
	sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x80A718CCu);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			ApplyDefaultDrawObjGrey(btn);
			HideWidgetNow(FindPlaneByHash(btn, 0x059EF33Fu));
			HideWidgetNow(FindPlaneByHash(btn, 0xF6D9DF06u));
			HideWidgetNow(FindPlaneByHash(btn, 0xA81D3312u));
			HideWidgetNow(FindPlaneByHash(btn, 0x6CD7B01Du));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x80A718CCu),
				kEvDecide, OnClick, this);
		}
	}

	paf::string cols = BuildHistoryMeColumns();
	RequestUpdate(cols);
}

/* --- 6. HistoryFriendDBVisualizer (116B, 0x8101f800..0x81021bd8, vtable 0x81066f50) --- */

/* 0x8101f828 */
__attribute__((noinline)) static paf::string BuildHistoryFriendColumns()
{
	paf::string cols("date");
	cols += ", ";
	cols += "log_id";
	cols += ", ";
	cols += "tbl_game_psn_players_online_id";
	cols += ", ";
	cols += "sce_np_id";
	cols += ", ";
	cols += "tbl_game_title_title_id";
	cols += ", ";
	cols += "short_title_name";
	cols += ", ";
	cols += "long_title_name";
	cols += ", ";
	cols += "description";
	return cols;
}

/* 0x81021adc */
static void OnHistorySubPageTransitionDone(int32_t type, paf::ui::Handler *self,
					   paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *pageMgr = ContactsPageManager::GetInstance();
	if (pageMgr != NULL) {
		paf::Plugin::PageOpenParam openParam;
		openParam.option = 0x91;
		pageMgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageHistoryPlayerSub),
				  openParam);
	}
}

class HistoryFriendDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisHistoryFriend; }

	/* 0x8101fe14 */
	HistoryFriendDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				  paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	virtual ~HistoryFriendDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisHistoryFriend)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisHistoryFriend; }

	/* 0x810201f0 */
	virtual void Stop()
	{
		CancelJobSlot(m_accessorJobSlots, 1);
		CancelJobSlot(m_accessorJobSlots, 2);
		CancelJobSlot(m_accessorJobSlots, 3);
		filelist::DBVisualizer::Stop();
	}

	/* 0x81020874 */
	virtual void OnAccessorUpdated()
	{
		ApplyRecord();
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x8102097a */
	virtual void RequestRefresh()
	{
		paf::string cols = BuildHistoryFriendColumns();
		RequestUpdate(cols);
	}

	/* 0x81020892 */
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}
		paf::ui::Button *btn = FindButtonByHash(item, 0x54FDE143u);
		if (btn == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}

		switch (slotIndex) {
		case 1: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			if (surf.get() == NULL)
				surf = GetPluginTexture(m_plugin, kTexDefaultAppIcon);
			ApplyAppIconSurface(btn, surf);
			break;
		}
		case 2: {
			if (job) {
				if (job->IsCanceled())
					return;
				m_iconCacheImage =
					static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *iconPlane = FindPlaneByHash(btn, 0xF9D1C12Fu);
			if (iconPlane != NULL) {
				if (m_iconCacheImage.get() != NULL) {
					iconPlane->SetDrawObjMaskBit(&m_iconCacheImage, 0, 0);
					iconPlane->AddEventCallback(kEvCacheImageReady,
								    OnIconReady, this);
					iconPlane->AddEventCallback(kEvCacheImageError,
								    OnIconError, this);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAppIcon);
					ApplyAppIconSurface(btn, defTex);
				}
			}
			break;
		}
		case 3: {
			if (job && !job->IsCanceled()) {
				JobGetIconInfo *infoJob =
					static_cast<JobGetIconInfo *>(job.get());
				if (infoJob->m_iconInfo &&
				    !infoJob->m_iconInfo->iconPath.empty()) {
					m_iconPath = infoJob->m_iconInfo->iconPath;
					EnqueueResizedImageLoadJob(
						m_accessorJobSlots, 1, 2, m_iconPath.c_str(),
						64, 64,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
					return;
				}
			}
			paf::intrusive_ptr<paf::graph::Surface> defTex =
				GetPluginTexture(m_plugin, kTexDefaultAppIcon);
			ApplyAppIconSurface(btn, defTex);
			break;
		}
		default:
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			break;
		}
	}

private:
	void ApplyAppIconSurface(paf::ui::Button *btn,
				 const paf::intrusive_ptr<paf::graph::Surface> &surf)
	{
		paf::ui::Plane *iconPlane = FindPlaneByHash(btn, 0xF9D1C12Fu);
		if (iconPlane == NULL || m_plugin == NULL || surf.get() == NULL)
			return;
		paf::ui::AppIconSimple *appIcon =
			new paf::ui::AppIconSimple(iconPlane, NULL);
		appIcon->SetTexture(surf, 0, 0);
		appIcon->SetSize(*iconPlane->GetSize(0), NULL, 0, 0x10004, 0.0f, NULL, NULL);
		ShowWidgetNow(iconPlane);
		iconPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0,
				    0x10001, 0.0f, NULL, NULL);
	}

	/* 0x81020360 */
	__attribute__((noinline)) void ApplyRecord()
	{
		if (m_recordAccessor.get() == NULL)
			return;
		const char *dateStr = m_recordAccessor->GetString("date", NULL);
		const char *titleId =
			m_recordAccessor->GetString("tbl_game_title_title_id", NULL);
		const char *shortTitle = m_recordAccessor->GetString("short_title_name", NULL);
		const char *longTitle = m_recordAccessor->GetString("long_title_name", NULL);

		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Button *btn = FindButtonByHash(item, 0x54FDE143u);
			if (btn != NULL) {
				paf::ui::Text *dateText = FindTextByHash(btn, 0x81B31C99u);
				if (dateText != NULL && dateStr != NULL) {
					dateText->SetString(
						FormatRfc3339LocalTime(m_plugin, dateStr));
				}

				paf::ui::Text *titleText = FindTextByHash(btn, 0x1FD0A10Bu);
				if (titleText != NULL) {
					const char *srcTitle =
						(longTitle != NULL && longTitle[0] != '\0')
							? longTitle
							: shortTitle;
					paf::wstring titleWide = Utf8ToWString(srcTitle);
					ReplaceNewlinesWithSpaces(titleWide);
					titleText->SetString(titleWide);
				}

				if (titleId != NULL && titleId[0] != '\0') {
					if (m_titleId != titleId) {
						m_titleId = titleId;
						paf::common::SharedPtr<paf::job::JobItem> job(
							new JobGetIconInfo(titleId));
						m_accessorJobSlots.Enqueue(
							3,
							paf::ui::filelist::Manager::GetJobQueue(
								paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL),
							job);
					}
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAppIcon);
					ApplyAppIconSurface(btn, defTex);
				}
			}
		}
	}

	/* 0x810212e4 */
	static void OnIconReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		HistoryFriendDBVisualizer *vis =
			static_cast<HistoryFriendDBVisualizer *>(userdata);
		if (w == NULL || vis == NULL || vis->m_iconCacheImage.get() == NULL)
			return;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			vis->m_iconCacheImage->GetImage();
		paf::ui::ListItem *item = vis->GetListItem();
		paf::ui::Button *btn = FindButtonByHash(item, 0x54FDE143u);
		if (btn != NULL && surf.get() != NULL)
			vis->ApplyAppIconSurface(btn, surf);
	}

	/* 0x8102140a */
	static void OnIconError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		HistoryFriendDBVisualizer *vis =
			static_cast<HistoryFriendDBVisualizer *>(userdata);
		if (w == NULL || vis == NULL)
			return;
		w->DeleteEventCallback(kEvCacheImageError, OnIconError, vis);
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			GetPluginTexture(vis->m_plugin, kTexDefaultAppIcon);
		paf::ui::ListItem *item = vis->GetListItem();
		paf::ui::Button *btn = FindButtonByHash(item, 0x54FDE143u);
		if (btn != NULL && defTex.get() != NULL)
			vis->ApplyAppIconSurface(btn, defTex);
	}

	/* 0x8102157e */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisHistoryFriend))
			return;
		HistoryFriendDBVisualizer *hf =
			static_cast<HistoryFriendDBVisualizer *>(vis.get());
		if (hf->m_recordAccessor.get() == NULL || hf->m_plugin == NULL)
			return;

		ContactsPageStack *stack = ContactsPageStack::GetInstance();
		if (stack != NULL) {
			HistoryPlayerListPage *page =
				static_cast<HistoryPlayerListPage *>(stack->GetPageAt(8));
			if (page != NULL) {
				const char *longTitle =
					hf->m_recordAccessor->GetString("long_title_name", NULL);
				const char *shortTitle =
					hf->m_recordAccessor->GetString("short_title_name", NULL);
				const char *dateStr =
					hf->m_recordAccessor->GetString("date", NULL);
				const char *descStr =
					hf->m_recordAccessor->GetString("description", NULL);
				page->m_iconPath = hf->m_iconPath;
				page->m_longTitle = Utf8ToWString(longTitle);
				page->m_shortTitle = Utf8ToWString(shortTitle);
				page->m_dateStr = FormatRfc3339LocalTime(hf->m_plugin, dateStr);
				page->m_description = Utf8ToWString(descStr);
			}
		}

		paf::ui::Scene *scene = hf->m_plugin->PageRoot(
			paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
		paf::ui::Widget *box = FindWidgetByHash(scene, kWidgetListBoxMain);
		if (box != NULL && stack != NULL) {
			stack->RunTransition(2, NULL, item->GetListView(), NULL,
					     OnHistorySubPageTransitionDone, NULL);
		}
	}

	paf::ui::Widget *m_parentWidget;
	paf::string m_titleId;
	paf::string m_iconPath;
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_iconCacheImage;
};
typedef char HistoryFriendDBVisualizerSize[sizeof(HistoryFriendDBVisualizer) == 116 ? 1 : -1];

HistoryFriendDBVisualizer::HistoryFriendDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0x6663E8F8u),
				 paf::IDParam(paf::s_empty_name, 0x0EF591F2u),
				 accessor),
	  m_parentWidget(parent),
	  m_titleId(),
	  m_iconPath(),
	  m_iconCacheImage()
{
	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x54FDE143u);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			HideWidgetNow(FindPlaneByHash(btn, 0xF9D1C12Fu));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x54FDE143u),
				kEvDecide, OnClick, this);
		}
	}

	paf::string cols = BuildHistoryFriendColumns();
	RequestUpdate(cols);
}

/* --- 7. SubscribedDBVisualizer (352B, 0x81021bd8..0x81024b04, vtable 0x81066fbc) --- */

/* 0x81021d2c */
__attribute__((noinline)) static paf::string BuildSubscribedColumns()
{
	paf::string cols("tbl_game_psn_players_online_id");
	cols += ", ";
	cols += "online_id";
	cols += ", ";
	cols += "player_type";
	cols += ", ";
	cols += "avatar_url";
	cols += ", ";
	cols += "color";
	cols += ", ";
	cols += "sce_np_id";
	cols += ", ";
	cols += "friend_req_received_date";
	cols += ", ";
	cols += "panel_url";
	cols += ", ";
	cols += "msg_flg";
	return cols;
}

class SubscribedDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisSubscribed; }

	/* 0x810223d8 */
	SubscribedDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			       paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	virtual ~SubscribedDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisSubscribed)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisSubscribed; }

	/* 0x81022a54 */
	virtual void Stop()
	{
		CancelJobSlot(m_accessorJobSlots, 1);
		CancelJobSlot(m_accessorJobSlots, 2);
		CancelJobSlot(m_accessorJobSlots, 3);
		CancelJobSlot(m_accessorJobSlots, 4);
		filelist::DBVisualizer::Stop();
	}

	/* 0x81023dee */
	virtual void OnAccessorUpdated()
	{
		ApplyRecord();
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x81023dfe */
	virtual void RequestRefresh()
	{
		paf::string cols = BuildSubscribedColumns();
		RequestUpdate(cols);
	}

	/* 0x81023e0c */
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}
		paf::ui::Button *btn = FindButtonByHash(item, 0x7F419E8Au);
		if (btn == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}

		switch (slotIndex) {
		case 1: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			if (surf.get() == NULL)
				surf = GetPluginTexture(m_subPlugin, kTexDefaultAvatar);
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x4A5C153Eu);
			if (avatar != NULL && surf.get() != NULL) {
				avatar->SetTexture(surf);
				ShowWidgetNow(avatar);
			}
			break;
		}
		case 2: {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
			if (job) {
				if (job->IsCanceled())
					return;
				cacheImg = static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x4A5C153Eu);
			if (avatar != NULL) {
				if (cacheImg.get() != NULL) {
					avatar->SetDrawObjMaskBit(&cacheImg, 0, 0);
					avatar->AddEventCallback(kEvCacheImageReady,
								 OnAvatarReady, NULL);
					avatar->AddEventCallback(kEvCacheImageError,
								 OnAvatarError, m_subPlugin);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_subPlugin, kTexDefaultAvatar);
					avatar->SetTexture(defTex);
					ShowWidgetNow(avatar);
				}
			}
			break;
		}
		case 3: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0xD2C775D3u);
			ApplyPanelSurfaceWithMask(panel, m_subPlugin, surf);
			break;
		}
		case 4: {
			if (job) {
				if (job->IsCanceled())
					return;
				m_panelCacheImage =
					static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0xD2C775D3u);
			if (panel != NULL && m_panelCacheImage.get() != NULL) {
				panel->SetDrawObjMaskBit(&m_panelCacheImage, 0, 0);
				panel->AddEventCallback(kEvCacheImageReady, OnPanelReady,
							this);
			}
			break;
		}
		default:
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			break;
		}
	}

private:
	/* 0x81022c4a */
	__attribute__((noinline)) void ApplyRecord()
	{
		if (m_recordAccessor.get() == NULL)
			return;
		SceInt64 colorVal = m_recordAccessor->GetInt64("color", 0);
		(void)m_recordAccessor->GetInt64("player_type", 0);
		const char *tblOnlineId =
			m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
		const char *onlineId = m_recordAccessor->GetString("online_id", NULL);
		const char *avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
		const char *recvDate =
			m_recordAccessor->GetString("friend_req_received_date", NULL);
		const char *panelUrl = m_recordAccessor->GetString("panel_url", NULL);
		SceInt64 msgFlag = m_recordAccessor->GetInt64("msg_flg", 0);

		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Button *btn = FindButtonByHash(item, 0x7F419E8Au);
			if (btn != NULL) {
				paf::ui::Button *actionBtn = FindButtonByHash(btn, 0x849FF3FCu);
				paf::ui::Widget *badge = FindWidgetByHash(btn, 0x368ED0CEu);
				if (actionBtn != NULL) {
					if (msgFlag == 2) {
						actionBtn->AddEventCallback(
							kEvDecide, OnOpenMessageClick, NULL);
						actionBtn->SetString(
							GetPluginString(m_subPlugin,
									kStrActionOpenMsg));
						ShowWidgetNow(actionBtn);
						HideWidgetNow(badge);
					} else if (msgFlag == 1) {
						actionBtn->AddEventCallback(
							kEvDecide, OnAcceptClick, NULL);
						actionBtn->SetString(
							GetPluginString(m_subPlugin,
									kStrActionAccept));
						ShowWidgetNow(actionBtn);
						HideWidgetNow(badge);
					} else {
						HideWidgetNow(actionBtn);
						ShowWidgetNow(badge);
					}
				}

				if (panelUrl != NULL &&
				    sce_paf_strncmp(panelUrl, m_panelPath, 0x80u) != 0) {
					EnqueueImageLoadJob(
						m_accessorJobSlots, 3, 4, panelUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}

				item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
					       NULL, 0x10001, 0, 0.0f, NULL, NULL);
				SceUInt32 rgba = (colorVal != 0)
							 ? static_cast<SceUInt32>(colorVal)
							 : kDefaultPanelColor;
				ApplyDrawObjColorRgba(btn, rgba, 1.0f);

				paf::ui::Plane *newPlane = FindPlaneByHash(btn, 0x49F01AD7u);
				if (newPlane != NULL) {
					bool isNew = false;
					if (recvDate != NULL) {
						paf::rtc::Tick reqTick;
						paf::rtc::Tick lastTick;
						reqTick = 0;
						lastTick = 0;
						if (paf::rtc::ParseRFC3339(&reqTick,
									   recvDate) == 0 &&
						    AppGetLastSubscribedTick(&lastTick) == 0 &&
						    reqTick > lastTick) {
							isNew = true;
						}
					}
					if (isNew) {
						paf::intrusive_ptr<paf::graph::Surface> nTex =
							GetPluginTexture(m_subPlugin,
									 kTexSubscribedNew);
						newPlane->SetTexture(nTex);
						ShowWidgetNow(newPlane);
					} else {
						HideWidgetNow(newPlane);
					}
				}

				paf::ui::Text *nameText = FindTextByHash(btn, 0xC688EB05u);
				if (nameText != NULL) {
					if (tblOnlineId != NULL)
						nameText->SetString(Utf8ToWString(tblOnlineId));
					else if (onlineId != NULL)
						nameText->SetString(Utf8ToWString(onlineId));
				}

				if (avatarUrl != NULL) {
					if (sce_paf_strncmp(avatarUrl, m_avatarPath, 0x7Fu) != 0) {
						EnqueueImageLoadJob(
							m_accessorJobSlots, 1, 2, avatarUrl,
							paf::ui::filelist::Manager::GetJobQueue(
								paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
					}
				} else {
					paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x4A5C153Eu);
					if (avatar != NULL) {
						paf::intrusive_ptr<paf::graph::Surface> defTex =
							GetPluginTexture(m_subPlugin,
									 kTexDefaultAvatar);
						avatar->SetTexture(defTex);
						ShowWidgetNow(avatar);
					}
				}
			}
		}

		if (avatarUrl != NULL)
			sce_paf_strncpy(m_avatarPath, avatarUrl, 0x7Fu);
		else
			sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));

		if (panelUrl != NULL)
			sce_paf_strncpy(m_panelPath, panelUrl, 0x80u);
		else
			sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
	}

	/* 0x8102460c */
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
	}

	/* 0x81024650 */
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		paf::Plugin *plugin = static_cast<paf::Plugin *>(userdata);
		if (w == NULL || plugin == NULL)
			return;
		w->DeleteEventCallback(kEvCacheImageError, OnAvatarError, NULL);
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			GetPluginTexture(plugin, kTexDefaultAvatar);
		w->SetTexture(defTex);
		ShowWidgetNow(w);
	}

	/* 0x81024750 */
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SubscribedDBVisualizer *vis = static_cast<SubscribedDBVisualizer *>(userdata);
		if (w == NULL)
			return;
		ShowWidgetNow(w);
		if (vis != NULL && vis->m_panelCacheImage.get() != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> surf =
				vis->m_panelCacheImage->GetImage();
			if (surf.get() != NULL) {
				w->SetTexture(surf, 0, 0);
				paf::intrusive_ptr<paf::graph::Surface> mask =
					GetPluginTexture(vis->m_subPlugin, kTexPanelMask);
				w->SetTexture(mask, 0, 1);
			}
		}
	}

	/* 0x8102489e */
	static void OnRowClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisSubscribed))
			return;
		SubscribedDBVisualizer *sv = static_cast<SubscribedDBVisualizer *>(vis.get());
		if (sv->m_recordAccessor.get() == NULL)
			return;
		if (sv->m_recordAccessor->GetInt64("msg_flg", 0) == 0)
			return;
		const void *npIdBlob = sv->m_recordAccessor->GetBlob("sce_np_id", NULL);
		if (npIdBlob == NULL)
			return;
		ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
		ContactsPageStack *stack = ContactsPageStack::GetInstance();
		if (launcher != NULL && stack != NULL) {
			stack->ShowBusyOverlay();
			if (launcher->ShowLocal(static_cast<const SceNpId *>(npIdBlob)) < 0)
				stack->HideBusyOverlay();
		}
	}

	/* 0x81024982 */
	static void OnAcceptClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisSubscribed))
			return;
		SubscribedDBVisualizer *sv = static_cast<SubscribedDBVisualizer *>(vis.get());
		if (sv->m_recordAccessor.get() == NULL)
			return;
		const void *npIdBlob = sv->m_recordAccessor->GetBlob("sce_np_id", NULL);
		if (npIdBlob != NULL && ProfilePluginLauncher::GetInstance() != NULL)
			ProfilePluginLauncher::GetInstance()->AcceptFriend(
				static_cast<const SceNpId *>(npIdBlob));
	}

	/* 0x81024a0a */
	static void OnOpenMessageClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisSubscribed))
			return;
		SubscribedDBVisualizer *sv = static_cast<SubscribedDBVisualizer *>(vis.get());
		if (sv->m_recordAccessor.get() == NULL)
			return;
		const void *npIdBlob = sv->m_recordAccessor->GetBlob("sce_np_id", NULL);
		if (npIdBlob != NULL && ProfilePluginLauncher::GetInstance() != NULL)
			ProfilePluginLauncher::GetInstance()->OpenMessage(
				static_cast<const SceNpId *>(npIdBlob));
	}

	paf::ui::Widget *m_parentWidget;
	paf::Plugin *m_subPlugin;
	char m_avatarPath[127];
	char m_panelPath[128];
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
};
typedef char SubscribedDBVisualizerSize[sizeof(SubscribedDBVisualizer) == 352 ? 1 : -1];

SubscribedDBVisualizer::SubscribedDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0x3E651FD7u),
				 paf::IDParam(paf::s_empty_name, 0xB5A41800u),
				 accessor),
	  m_parentWidget(parent),
	  m_subPlugin(plugin),
	  m_panelCacheImage()
{
	sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
	sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x7F419E8Au);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			ApplyDefaultDrawObjGrey(btn);
			HideWidgetNow(FindPlaneByHash(btn, 0x4A5C153Eu));
			HideWidgetNow(FindPlaneByHash(btn, 0xD2C775D3u));
			HideWidgetNow(FindPlaneByHash(btn, 0x49F01AD7u));
			HideWidgetNow(FindButtonByHash(btn, 0x849FF3FCu));
			HideWidgetNow(FindWidgetByHash(btn, 0x368ED0CEu));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x7F419E8Au),
				kEvDecide, OnRowClick, this);
		}
	}

	paf::string cols = BuildSubscribedColumns();
	RequestUpdate(cols);
}

/* --- 8. BlockedDBVisualizer (348B, 0x81027d88..0x8102a048, vtable 0x810670e4) --- */

/* 0x81027e6c */
__attribute__((noinline)) static paf::string BuildBlockedColumns()
{
	paf::string cols("tbl_game_psn_players_online_id");
	cols += ", ";
	cols += "online_id";
	cols += ", ";
	cols += "player_type";
	cols += ", ";
	cols += "avatar_url";
	cols += ", ";
	cols += "color";
	cols += ", ";
	cols += "sce_np_id";
	cols += ", ";
	cols += "panel_url";
	return cols;
}

class BlockedDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisBlocked; }

	/* 0x81028398 */
	BlockedDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			    paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	virtual ~BlockedDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisBlocked)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisBlocked; }

	/* 0x81028820 */
	virtual void Stop()
	{
		CancelJobSlot(m_accessorJobSlots, 1);
		CancelJobSlot(m_accessorJobSlots, 2);
		CancelJobSlot(m_accessorJobSlots, 3);
		CancelJobSlot(m_accessorJobSlots, 4);
		filelist::DBVisualizer::Stop();
	}

	/* 0x81029380 */
	virtual void OnAccessorUpdated()
	{
		ApplyRecord();
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x81029390 */
	virtual void RequestRefresh()
	{
		paf::string cols = BuildBlockedColumns();
		RequestUpdate(cols);
	}

	/* 0x8102939e */
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}
		paf::ui::Button *btn = FindButtonByHash(item, 0x713FDACEu);
		if (btn == NULL) {
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			return;
		}

		switch (slotIndex) {
		case 1: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			if (surf.get() == NULL)
				surf = GetPluginTexture(m_plugin, kTexDefaultAvatar);
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x3EE8E441u);
			if (avatar != NULL && surf.get() != NULL) {
				avatar->SetTexture(surf);
				ShowWidgetNow(avatar);
			}
			break;
		}
		case 2: {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
			if (job) {
				if (job->IsCanceled())
					return;
				cacheImg = static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x3EE8E441u);
			if (avatar != NULL) {
				if (cacheImg.get() != NULL) {
					avatar->SetDrawObjMaskBit(&cacheImg, 0, 0);
					avatar->AddEventCallback(kEvCacheImageReady,
								 OnAvatarReady, NULL);
					avatar->AddEventCallback(kEvCacheImageError,
								 OnAvatarError, m_plugin);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
					avatar->SetTexture(defTex);
					ShowWidgetNow(avatar);
				}
			}
			break;
		}
		case 3: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				surf = static_cast<JobImageLoad *>(job.get())->m_surface;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0xC8A9FD02u);
			ApplyPanelSurfaceWithMask(panel, m_plugin, surf);
			break;
		}
		case 4: {
			if (job) {
				if (job->IsCanceled())
					return;
				m_panelCacheImage =
					static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
			}
			paf::ui::Plane *panel = FindPlaneByHash(btn, 0xC8A9FD02u);
			if (panel != NULL && m_panelCacheImage.get() != NULL) {
				panel->SetDrawObjMaskBit(&m_panelCacheImage, 0, 0);
				panel->AddEventCallback(kEvCacheImageReady, OnPanelReady,
							this);
			}
			break;
		}
		default:
			filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
			break;
		}
	}

private:
	/* 0x81028a16 */
	__attribute__((noinline)) void ApplyRecord()
	{
		if (m_recordAccessor.get() == NULL)
			return;
		SceInt64 colorVal = m_recordAccessor->GetInt64("color", 0);
		(void)m_recordAccessor->GetInt64("player_type", 0);
		const char *tblOnlineId =
			m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
		const char *onlineId = m_recordAccessor->GetString("online_id", NULL);
		const char *avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
		const char *panelUrl = m_recordAccessor->GetString("panel_url", NULL);

		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Button *btn = FindButtonByHash(item, 0x713FDACEu);
			if (btn != NULL) {
				SceUInt32 rgba = (colorVal != 0)
							 ? static_cast<SceUInt32>(colorVal)
							 : kDefaultPanelColor;
				ApplyDrawObjColorRgba(btn, rgba, 0.8f);

				paf::ui::Text *nameText = FindTextByHash(btn, 0x551EC9A2u);
				if (nameText != NULL) {
					if (tblOnlineId != NULL)
						nameText->SetString(Utf8ToWString(tblOnlineId));
					else if (onlineId != NULL)
						nameText->SetString(Utf8ToWString(onlineId));
				}

				if (avatarUrl != NULL) {
					if (sce_paf_strncmp(avatarUrl, m_avatarPath, 0x7Fu) != 0) {
						EnqueueImageLoadJob(
							m_accessorJobSlots, 1, 2, avatarUrl,
							paf::ui::filelist::Manager::GetJobQueue(
								paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
					}
				} else {
					paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x3EE8E441u);
					if (avatar != NULL) {
						paf::intrusive_ptr<paf::graph::Surface> defTex =
							GetPluginTexture(m_plugin,
									 kTexDefaultAvatar);
						avatar->SetTexture(defTex);
						ShowWidgetNow(avatar);
					}
				}

				if (panelUrl != NULL &&
				    sce_paf_strncmp(panelUrl, m_panelPath, 0x80u) != 0) {
					EnqueueImageLoadJob(
						m_accessorJobSlots, 3, 4, panelUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}
			}
		}

		if (avatarUrl != NULL)
			sce_paf_strncpy(m_avatarPath, avatarUrl, 0x7Fu);
		else
			sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));

		if (panelUrl != NULL)
			sce_paf_strncpy(m_panelPath, panelUrl, 0x80u);
		else
			sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
	}

	/* 0x81029b82 */
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
	}

	/* 0x81029bc6 */
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		paf::Plugin *plugin = static_cast<paf::Plugin *>(userdata);
		if (w == NULL || plugin == NULL)
			return;
		w->DeleteEventCallback(kEvCacheImageError, OnAvatarError, NULL);
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			GetPluginTexture(plugin, kTexDefaultAvatar);
		w->SetTexture(defTex);
		ShowWidgetNow(w);
	}

	/* 0x81029cc6 */
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		BlockedDBVisualizer *vis = static_cast<BlockedDBVisualizer *>(userdata);
		if (w == NULL)
			return;
		ShowWidgetNow(w);
		if (vis != NULL && vis->m_panelCacheImage.get() != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> surf =
				vis->m_panelCacheImage->GetImage();
			if (surf.get() != NULL) {
				w->SetTexture(surf, 0, 0);
				paf::intrusive_ptr<paf::graph::Surface> mask =
					GetPluginTexture(vis->m_plugin, kTexPanelMask);
				w->SetTexture(mask, 0, 1);
			}
		}
	}

	/* 0x81029e14 */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		paf::ui::ListItem *item =
			paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() == NULL || !vis->IsInherit(kVisBlocked))
			return;
		BlockedDBVisualizer *bv = static_cast<BlockedDBVisualizer *>(vis.get());
		if (bv->m_recordAccessor.get() == NULL || bv->m_plugin == NULL)
			return;
		const void *npIdBlob = bv->m_recordAccessor->GetBlob("sce_np_id", NULL);
		if (npIdBlob == NULL)
			return;
		SceNpId npId;
		sce_paf_memcpy(&npId, npIdBlob, sizeof(npId));
		ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
		if (launcher != NULL) {
			paf::ui::Scene *scene = bv->m_plugin->PageRoot(
				paf::IDParam(paf::s_empty_name, kPageBlocked));
			paf::ui::Widget *box = FindWidgetByHash(scene, kWidgetListBoxMain);
			launcher->ShowWithTransition(2, box, item->GetListView(), NULL, &npId, 4);
		}
	}

	paf::ui::Widget *m_parentWidget;
	char m_avatarPath[127];
	char m_panelPath[128];
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
};
typedef char BlockedDBVisualizerSize[sizeof(BlockedDBVisualizer) == 348 ? 1 : -1];

BlockedDBVisualizer::BlockedDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0x2070DC65u),
				 paf::IDParam(paf::s_empty_name, 0x6095C60Bu),
				 accessor),
	  m_parentWidget(parent),
	  m_panelCacheImage()
{
	sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
	sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x713FDACEu);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			ApplyDefaultDrawObjGrey(btn);
			HideWidgetNow(FindPlaneByHash(btn, 0x3EE8E441u));
			HideWidgetNow(FindPlaneByHash(btn, 0xC8A9FD02u));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x713FDACEu),
				kEvDecide, OnClick, this);
		}
	}

	paf::string cols = BuildBlockedColumns();
	RequestUpdate(cols);
}

/* Async disposer matching Sony's DBRCDisposer (0x81042b64 / 0x8104fd80) */
struct RowCacheDisposeArg {
	dbutil::RowCache *cache;
};

static void DisposeResultRowCache(void *userdata)
{
	RowCacheDisposeArg *arg = static_cast<RowCacheDisposeArg *>(userdata);
	if (arg != NULL) {
		if (arg->cache != NULL)
			delete arg->cache;
		delete arg;
	}
}

/* 0x81010a36 */
static void OnFriendVisualizerUpdated(filelist::DBVisualizer *visualizer, void *userdata)
{
	if (userdata == NULL || visualizer == NULL)
		return;
	if (!visualizer->IsInherit(FriendDBVisualizer::TypeName()))
		return;
	FriendDBVisualizerFactory *factory = static_cast<FriendDBVisualizerFactory *>(userdata);
	typedef void (*FriendUpdateFn)(filelist::DBVisualizer *, void *);
	FriendUpdateFn cb = reinterpret_cast<FriendUpdateFn>(factory->GetCallback());
	if (cb != NULL)
		cb(visualizer, factory->GetCallbackUserdata());
}

} /* namespace */

/* --- HistoryPlayerListItemFactory (32B, 0x8101d37c..0x8101f776, vtable 0x81066f30) --- */

HistoryPlayerListItemFactory::~HistoryPlayerListItemFactory()
{
}

/* 0x8101d37c */
__attribute__((noinline)) paf::ui::ListItem *HistoryPlayerListItemFactory::CreateDescItem(
	paf::Plugin *plugin, paf::ui::Widget *parent)
{
	paf::ui::Widget *w = NULL;
	if (plugin != NULL && parent != NULL) {
		w = FindWidgetByHash(parent, 0xC931F058u);
		if (w == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			plugin->TemplateOpen(parent, paf::IDParam(paf::s_empty_name, 0x3DC1E1FAu),
					     openParam);
			w = FindWidgetByHash(parent, 0xC931F058u);
		}
		if (w != NULL)
			w->AddEventListener(kEvLayoutUpdated, new paf::ui::EventCBListener(OnDescItemLayout, NULL), true);
	}
	return static_cast<paf::ui::ListItem *>(w);
}

/* 0x8101d548 */
__attribute__((noinline)) paf::ui::ListItem *HistoryPlayerListItemFactory::CreateSpacerItem(
	paf::Plugin *plugin, paf::ui::Widget *parent)
{
	paf::ui::Widget *w = NULL;
	if (plugin != NULL && parent != NULL) {
		w = FindWidgetByHash(parent, 0x8AC616B9u);
		if (w == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			plugin->TemplateOpen(parent, paf::IDParam(paf::s_empty_name, 0xE377C9FEu),
					     openParam);
			w = FindWidgetByHash(parent, 0x8AC616B9u);
		}
	}
	return static_cast<paf::ui::ListItem *>(w);
}

/* 0x8101d6b6 */
__attribute__((noinline)) paf::ui::ListItem *HistoryPlayerListItemFactory::CreateDateItem(
	paf::Plugin *plugin, paf::ui::Widget *parent)
{
	paf::ui::Widget *w = NULL;
	if (plugin != NULL && parent != NULL) {
		w = FindWidgetByHash(parent, 0x0FE86D7Au);
		if (w == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			plugin->TemplateOpen(parent, paf::IDParam(paf::s_empty_name, 0x2197008Au),
					     openParam);
			w = FindWidgetByHash(parent, 0x0FE86D7Au);
		}
		if (w != NULL)
			w->AddEventListener(kEvLayoutUpdated, new paf::ui::EventCBListener(OnDateItemLayout, NULL), true);
	}
	return static_cast<paf::ui::ListItem *>(w);
}

/* 0x8101d880 */
__attribute__((noinline)) paf::ui::ListItem *HistoryPlayerListItemFactory::CreateTitleItem(
	paf::Plugin *plugin, paf::ui::Widget *parent)
{
	paf::ui::Widget *w = NULL;
	if (plugin != NULL && parent != NULL) {
		w = FindWidgetByHash(parent, 0x6887084Au);
		if (w == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			plugin->TemplateOpen(parent, paf::IDParam(paf::s_empty_name, 0xA0FF61E2u),
					     openParam);
			w = FindWidgetByHash(parent, 0x6887084Au);
		}
		if (w != NULL)
			w->AddEventListener(kEvLayoutUpdated, new paf::ui::EventCBListener(OnTitleItemLayout, this), true);
		paf::ui::Plane *iconPlane = FindPlaneByHash(w, 0xC26C6076u);
		if (iconPlane != NULL)
			HideWidgetNow(iconPlane);
	}
	return static_cast<paf::ui::ListItem *>(w);
}

/* 0x8101daf6 */
paf::ui::ListItem *HistoryPlayerListItemFactory::Create(CreateParam &param)
{
	paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
	if (plugin == NULL || param.m_parent == NULL)
		return NULL;

	switch (param.m_cell) {
	case 0:
	case 2:
	case 4:
		return CreateSpacerItem(plugin, param.m_parent);
	case 1:
		return CreateTitleItem(plugin, param.m_parent);
	case 3:
		return CreateDateItem(plugin, param.m_parent);
	case 5:
		return CreateDescItem(plugin, param.m_parent);
	default:
		return NULL;
	}
}

/* 0x8101dbc4 */
void HistoryPlayerListItemFactory::Dispose(DisposeParam &param)
{
	CancelJobSlot(m_jobSlots, 0);
	CancelJobSlot(m_jobSlots, 1);
	m_jobSlots.CancelAll();
	paf::ui::listview::ItemFactory::Dispose(param);
}

/* 0x8101df84 */
void HistoryPlayerListItemFactory::OnTitleItemLayout(int32_t type, paf::ui::Handler *self,
						     paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *item = static_cast<paf::ui::Widget *>(self);
	HistoryPlayerListItemFactory *factory =
		static_cast<HistoryPlayerListItemFactory *>(userdata);
	if (item == NULL || factory == NULL)
		return;
	item->DeleteEventCallback(kEvLayoutUpdated, OnTitleItemLayout, factory);

	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	HistoryPlayerListPage *page =
		(stack != NULL) ? static_cast<HistoryPlayerListPage *>(stack->GetPageAt(8))
				: NULL;
	if (page == NULL)
		return;

	paf::ui::Text *titleText = FindTextByHash(item, 0xEBA9BED7u);
	if (titleText != NULL) {
		const paf::wstring &srcTitle =
			!page->m_longTitle.empty() ? page->m_longTitle : page->m_shortTitle;
		titleText->SetString(srcTitle);
		titleText->AddEventCallback(kEvLayoutUpdated, OnTitleTextLayout, item);
	}

	if (!page->m_iconPath.empty() && FriendListJobQueue::GetInstance() != NULL &&
	    FriendListJobQueue::GetInstance()->m_queue != NULL) {
		EnqueueResizedImageLoadJob(factory->m_jobSlots, 0, 1,
					   page->m_iconPath.c_str(), 64, 64,
					   FriendListJobQueue::GetInstance()->m_queue);
	} else {
		paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
		paf::ui::Plane *iconPlane = FindPlaneByHash(item, 0xC26C6076u);
		if (plugin != NULL && iconPlane != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> defTex =
				GetPluginTexture(plugin, kTexDefaultAppIcon);
			paf::ui::AppIconSimple *appIcon =
				new paf::ui::AppIconSimple(iconPlane, NULL);
			appIcon->SetTexture(defTex, 0, 0);
			appIcon->SetSize(*iconPlane->GetSize(0), NULL, 0, 0x10004,
					 0.0f, NULL, NULL);
			ShowWidgetNow(iconPlane);
			iconPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
					    0, 0x10001, 0.0f, NULL, NULL);
		}
	}
}

/* 0x8101e3ba */
void HistoryPlayerListItemFactory::OnDateItemLayout(int32_t type, paf::ui::Handler *self,
						    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(self);
	if (item == NULL)
		return;
	item->DeleteEventCallback(kEvLayoutUpdated, OnDateItemLayout, userdata);

	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	HistoryPlayerListPage *page =
		(stack != NULL) ? static_cast<HistoryPlayerListPage *>(stack->GetPageAt(8))
				: NULL;
	if (page == NULL)
		return;

	paf::ui::Text *dateText = FindTextByHash(item, 0xB9269714u);
	if (dateText != NULL)
		dateText->SetString(page->m_dateStr);

	paf::ui::ListView *lv = item->GetListView();
	if (lv != NULL)
		lv->SetCellSize(0, 3, paf::math::v4(960.0f, 34.0f, 0.0f, 0.0f));
}

/* 0x8101e66a */
void HistoryPlayerListItemFactory::OnDescItemLayout(int32_t type, paf::ui::Handler *self,
						    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *item = static_cast<paf::ui::Widget *>(self);
	if (item == NULL)
		return;
	item->DeleteEventCallback(kEvLayoutUpdated, OnDescItemLayout, userdata);

	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	HistoryPlayerListPage *page =
		(stack != NULL) ? static_cast<HistoryPlayerListPage *>(stack->GetPageAt(8))
				: NULL;
	if (page == NULL)
		return;

	paf::ui::Text *descText = FindTextByHash(item, 0x93B59AD4u);
	if (descText != NULL) {
		if (!page->m_description.empty()) {
			descText->SetString(page->m_description);
		} else {
			paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
			descText->SetString(GetPluginString(plugin, kStrDashFallback));
		}
		descText->AddEventCallback(kEvLayoutUpdated, OnDescTextLayout, item);
	}
}

/* 0x8101ea00 */
void HistoryPlayerListItemFactory::OnTitleTextLayout(int32_t type, paf::ui::Handler *self,
						     paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(self);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(userdata);
	if (item == NULL)
		return;
	paf::ui::ListView *lv = item->GetListView();
	if (lv == NULL || text == NULL)
		return;

	paf::math::v4 textSize = *text->GetSize(0);
	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	float height = static_cast<float>(lineCount) * 34.0f;
	float halfH;
	paf::math::v4 cellSize;

	if (height > 64.0f) {
		cellSize = paf::math::v4(0.0f, height, 0.0f, 0.0f);
		halfH = height * 0.5f;
		paf::ui::Widget *icon = FindWidgetByHash(item, 0xC26C6076u);
		if (icon != NULL) {
			paf::math::v4 iconPos = icon->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			icon->SetPos(paf::math::v4(iconPos.extract_x(), halfH, 0.0f, 0.0f),
				     NULL, 0x10000, 0, 0.0f, NULL, NULL);
			icon->SetAlign(icon->m_align_x, 2, icon->m_align_z, NULL);
		}
	} else {
		height = 64.0f;
		cellSize = paf::math::v4(0.0f, 64.0f, 0.0f, 0.0f);
		halfH = 64.0f * 0.5f;
	}

	paf::math::v4 textPos = text->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	if (lineCount == 1) {
		text->SetPos(paf::math::v4(textPos.extract_x(), halfH - 21.0f, 0.0f, 0.0f),
			     NULL, 0x10000, 0, 0.0f, NULL, NULL);
	} else {
		text->SetPos(paf::math::v4(textPos.extract_x(), halfH, 0.0f, 0.0f),
			     NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	text->SetAlign(text->m_align_x, 2, text->m_align_z, NULL);
	text->SetSize(paf::math::v4(textSize.extract_x(), height, 0.0f, 0.0f),
		      NULL, 0x10004, 0, 0.0f, NULL, NULL);
	(void)text->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	(void)text->GetSize(0);
	ShowWidgetNow(text);

	lv->SetCellSize(0, 1, cellSize);
	paf::math::v4 applied = lv->GetCellSize(0, 1);
	item->SetSize(applied, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);
	(void)lv->GetCellSize(0, 1);
}

/* 0x8101ed64 */
void HistoryPlayerListItemFactory::OnDescTextLayout(int32_t type, paf::ui::Handler *self,
						    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(self);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(userdata);
	if (item == NULL)
		return;
	paf::ui::ListView *lv = item->GetListView();
	if (lv == NULL || text == NULL)
		return;

	paf::math::v4 textSize = *text->GetSize(0);
	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	float height = static_cast<float>(lineCount) * 34.0f;

	if (textSize.extract_y() > 0.0f)
		ShowWidgetNow(lv);

	paf::ui::Widget *bg = FindWidgetByHash(item, 0xB47409F9u);
	if (bg != NULL) {
		paf::math::v4 bgPos = bg->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		float halfH = height * 0.5f;
		bg->SetPos(paf::math::v4(bgPos.extract_x(), halfH, 0.0f, 0.0f),
			   NULL, 0x10000, 0, 0.0f, NULL, NULL);
		bg->SetAlign(bg->m_align_x, 2, bg->m_align_z, NULL);

		paf::math::v4 textPos = text->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		text->SetPos(paf::math::v4(textPos.extract_x(), halfH, 0.0f, 0.0f),
			     NULL, 0x10000, 0, 0.0f, NULL, NULL);
		text->SetAlign(text->m_align_x, 2, text->m_align_z, NULL);
		ShowWidgetNow(bg);
	}

	text->SetSize(paf::math::v4(textSize.extract_x(), height, 0.0f, 0.0f),
		      NULL, 0x10004, 0, 0.0f, NULL, NULL);
	ShowWidgetNow(text);

	lv->SetCellSize(0, 5, paf::math::v4(0.0f, height, 0.0f, 0.0f));
	paf::math::v4 applied = lv->GetCellSize(0, 5);
	item->SetSize(applied, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);
	(void)lv->GetCellSize(0, 5);

	if (lv->IsTextEventEnabled()) {
		ContactsPageManager *mgr = ContactsPageManager::GetInstance();
		if (mgr != NULL && mgr->m_plugin != NULL) {
			paf::ui::Scene *scene = mgr->m_plugin->PageRoot(
				paf::IDParam(paf::s_empty_name, kPageHistoryPlayerSub));
			if (scene != NULL) {
				paf::ui::Widget *backBtn = FindWidgetByHash(scene, 0x6648A077u);
				if (backBtn != NULL)
					backBtn->SetFocusDirectionWidget(3, lv);
			}
		}
	}
}

/* 0x8101f07a */
void HistoryPlayerListItemFactory::OnIconReady(int32_t type, paf::ui::Handler *self,
					       paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Plane *iconPlane = static_cast<paf::ui::Plane *>(self);
	HistoryPlayerListItemFactory *factory =
		static_cast<HistoryPlayerListItemFactory *>(userdata);
	if (iconPlane == NULL || factory == NULL || factory->m_iconCacheImage.get() == NULL)
		return;
	paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
	paf::intrusive_ptr<paf::graph::Surface> surf = factory->m_iconCacheImage->GetImage();
	if (plugin != NULL && surf.get() != NULL) {
		paf::ui::AppIconSimple *appIcon =
			new paf::ui::AppIconSimple(iconPlane, NULL);
		appIcon->SetTexture(surf, 0, 0);
		appIcon->SetSize(*iconPlane->GetSize(0), NULL, 0, 0x10004, 0.0f, NULL, NULL);
		ShowWidgetNow(iconPlane);
		iconPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0,
				    0x10001, 0.0f, NULL, NULL);
	}
}

/* 0x8101f120 */
void HistoryPlayerListItemFactory::OnIconError(int32_t type, paf::ui::Handler *self,
					       paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Plane *iconPlane = static_cast<paf::ui::Plane *>(self);
	if (iconPlane == NULL)
		return;
	iconPlane->DeleteEventCallback(kEvCacheImageError, OnIconError, userdata);
	paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
	if (plugin != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> defTex =
			GetPluginTexture(plugin, kTexDefaultAppIcon);
		paf::ui::AppIconSimple *appIcon =
			new paf::ui::AppIconSimple(iconPlane, NULL);
		appIcon->SetTexture(defTex, 0, 0);
		appIcon->SetSize(*iconPlane->GetSize(0), NULL, 0, 0x10004, 0.0f, NULL, NULL);
		ShowWidgetNow(iconPlane);
		iconPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0,
				    0x10001, 0.0f, NULL, NULL);
	}
}

/* 0x8101f1a6 */
void HistoryPlayerListItemFactory::OnIconJobRemoved(uint32_t slotIndex,
						    paf::common::SharedPtr<paf::job::JobItem> job,
						    void *userdata)
{
	HistoryPlayerListItemFactory *factory =
		static_cast<HistoryPlayerListItemFactory *>(userdata);
	if (factory == NULL)
		return;
	paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
	if (plugin == NULL)
		return;
	paf::ui::Scene *scene = plugin->PageRoot(
		paf::IDParam(paf::s_empty_name, kPageHistoryPlayerSub));
	paf::ui::Plane *iconPlane = FindPlaneByHash(scene, 0xC26C6076u);
	if (iconPlane == NULL)
		return;

	if (slotIndex == 0) {
		paf::intrusive_ptr<paf::graph::Surface> surf;
		if (job && !job->IsCanceled())
			surf = static_cast<JobImageLoad *>(job.get())->m_surface;
		if (surf.get() == NULL)
			surf = GetPluginTexture(plugin, kTexDefaultAppIcon);
		paf::ui::AppIconSimple *appIcon =
			new paf::ui::AppIconSimple(iconPlane, NULL);
		appIcon->SetTexture(surf, 0, 0);
		appIcon->SetSize(*iconPlane->GetSize(0), NULL, 0, 0x10004, 0.0f, NULL, NULL);
		ShowWidgetNow(iconPlane);
		iconPlane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0,
				    0x10001, 0.0f, NULL, NULL);
	} else if (slotIndex == 1) {
		if (job) {
			if (job->IsCanceled())
				return;
			factory->m_iconCacheImage =
				static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
		}
		if (factory->m_iconCacheImage.get() != NULL) {
			iconPlane->SetDrawObjMaskBit(&factory->m_iconCacheImage, 0, 0);
			iconPlane->AddEventCallback(kEvCacheImageReady, OnIconReady,
						    factory);
			iconPlane->AddEventCallback(kEvCacheImageError, OnIconError,
						    factory);
		} else {
			OnIconError(kEvCacheImageError, iconPlane, NULL, factory);
		}
	}
}

/* --- FolderDBCellSource (84B, 0x810101a8..0x81010358, vtable 0x81066c60) --- */

/* 0x810101ca */
__attribute__((noinline)) const char *FolderDBCellSource::TypeName()
{
	return kVisFolderCellSource;
}

/* 0x810101d4 */
FolderDBCellSource::FolderDBCellSource(
	paf::ui::FileList *fileList,
	paf::common::SharedPtr<filelist::DBVisualizerFactory> factory,
	paf::intrusive_ptr<filelist::DBIteratorFactory> iteratorFactory)
	: filelist::DBCellSource(factory, iteratorFactory),
	  m_fileList(fileList)
{
}

FolderDBCellSource::~FolderDBCellSource() {}

bool FolderDBCellSource::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBCellSource::IsInherit(type);
}

const char *FolderDBCellSource::GetTypeName() const { return TypeName(); }

/* 0x81010298 */
void FolderDBCellSource::OnCountChanged()
{
	if (m_iterator.get() == NULL || m_iterator->GetCount() == 0) {
		if (ContactsListController::GetInstance() != NULL) {
			SceInt32 state = 0;
			ContactsListController::GetInstance()->GetState(&state, NULL, NULL);
			if (m_fileList != NULL)
				ShowWidgetNow(m_fileList);
		}
		if (m_visualizerFactory.get() != NULL) {
			s_folderAutoOpenDone = true;
			if (ContactsListController::GetInstance() != NULL)
				s_folderStateChecked = true;
		}
	}
}

/* --- DBCountIterator & DBCountIteratorFactory (0x81042410..0x810429a4) --- */

namespace {

/* 104B (0x68): DBListControlIterator + cached row count at +0x64 (vtable 0x810677e4) */
class DBCountRowidResult : public filelist::DBListControlIterator {
public:
	explicit DBCountRowidResult(const RowidAllocator &alloc)
		: filelist::DBListControlIterator(alloc)
	{
	}

	SceInt32 m_count;
};
typedef char DBCountRowidResultSize[sizeof(DBCountRowidResult) == 104 ? 1 : -1];

struct DBCountDisposeArg {
	DBCountRowidResult *result;
};

/* 0x8104d9d8 */
static void DBCountDisposerTaskFunc(void *arg)
{
	DBCountDisposeArg *disp = static_cast<DBCountDisposeArg *>(arg);
	if (disp->result != NULL)
		delete disp->result;
	delete disp;
}

struct DBCountSyncContext {
	filelist::DBSyncController *controller;
	DBCountRowidResult *result;
	SceInt32 newCount;
};

/* 0x8104d9f4 */
static void ApplyCountDiffCallback(paf::ui::filelist::CellListAccessor &accessor, void *userdata)
{
	DBCountSyncContext *ctx = static_cast<DBCountSyncContext *>(userdata);
	SceUInt32 want = (ctx->newCount != 0) ? 1u : 0u;
	if (want != accessor.GetNum() || ctx->newCount != ctx->result->m_count) {
		accessor.Delete(0, accessor.GetNum());
		accessor.Insert(0, want);
		ctx->result->m_count = ctx->newCount;
	}
}

/* 16B: single-row count iterator (0x81042410..0x81042870, vtable 0x81067780) */
class DBCountIterator : public filelist::DBResultIterator {
public:
	static const char *TypeName() { return "db_basic_result_iterator"; }

	/* 0x81042434 */
	__attribute__((noinline)) DBCountIterator(
		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
		const paf::string &sql,
		const filelist::OwnedValueList *bindValues,
		void *heap)
		: m_connHolder(connHolder),
		  m_result(NULL)
	{
		dbutil::RowidResult::RowidAllocator alloc(heap);
		m_result = new DBCountRowidResult(alloc);

		paf::vector<dbutil::Value> values;
		const dbutil::Value *valPtr = NULL;
		SceUInt32 valCount = 0;
		if (bindValues != NULL && !bindValues->empty()) {
			dbutil::Value zeroVal;
			sce_paf_memset(&zeroVal, 0, sizeof(zeroVal));
			values.resize(bindValues->size(), zeroVal);
			for (size_t i = 0; i < values.size(); ++i)
				values[i] = (*bindValues)[i];
			valPtr = &values[0];
			valCount = static_cast<SceUInt32>(values.size());
		}

		m_connHolder->GetConnection()->Execute(sql, static_cast<int>(valCount),
						       valPtr, m_result, NULL, NULL);
		m_result->m_count = static_cast<SceInt32>(m_result->m_rowids.size());
		dbutil::RowidResult::RowidList empty(m_result->m_rowids.alloc);
		m_result->m_rowids.swap(empty);
		m_result->m_changed = false;
	}

	/* 0x8104259e / 0x810425f4 */
	virtual ~DBCountIterator()
	{
		if (m_result != NULL) {
			DBCountDisposeArg *arg = new DBCountDisposeArg();
			if (arg != NULL)
				arg->result = m_result;
			paf::ui::filelist::Manager::PostTask(
				paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
				"DBCountDisposer", DBCountDisposerTaskFunc, arg);
		}
	}

	/* 0x81042410 */
	virtual bool IsInherit(const char *type) const
	{
		if (type == TypeName())
			return true;
		return filelist::DBResultIterator::IsInherit(type);
	}

	/* 0x81042428 */
	virtual const char *GetTypeName() const { return TypeName(); }

	/* 0x81042650 */
	virtual paf::intrusive_ptr<filelist::DBConnectionHolder> GetConnectionHolder()
	{
		return m_connHolder;
	}

	/* 0x8104267c */
	virtual SceInt32 GetCount()
	{
		return (m_result->m_count != 0) ? 1 : 0;
	}

	/* 0x81042688 */
	virtual SceInt64 GetID(SceInt32 index)
	{
		return static_cast<SceInt64>(index);
	}

	/* 0x8104d4d4 */
	virtual SceInt32 FindIndex(SceInt64 id)
	{
		(void)id;
		return -1;
	}

	/* 0x81042692 */
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordById(
		SceInt64 id, const paf::string &columns, void *heap)
	{
		(void)id;
		(void)columns;
		dbutil::Value val;
		val.type = SQLITE_INTEGER;
		val.name = "count";
		val.size = 8;
		val.data.integer = static_cast<SceInt64>(m_result->m_count);

		paf::common::SharedStringSet names;
		dbutil::ColumnValueList::ValueAllocator alloc(heap);
		paf::common::SharedPtr<dbutil::ColumnValueList> list(
			new dbutil::ColumnValueList(alloc));
		dbutil::RefPtr<dbutil::ColumnValue> cv(
			new dbutil::ColumnValue(val, heap, &names, NULL, NULL));
		list->push_back(cv);
		return list;
	}

	/* 0x8104d4dc */
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordByIndex(
		SceInt32 index, const paf::string &columns, void *heap)
	{
		(void)index;
		(void)columns;
		(void)heap;
		return paf::common::SharedPtr<dbutil::ColumnValueList>();
	}

	/* 0x81042660 */
	virtual bool IsChanged()
	{
		m_result->m_lock.Lock();
		bool changed = m_result->m_changed;
		m_result->m_lock.Unlock();
		return changed;
	}

	/* 0x810427ea */
	virtual void Refresh(filelist::DBSyncController *controller)
	{
		DBCountSyncContext ctx;
		ctx.controller = controller;
		ctx.result = m_result;
		ctx.newCount = 0;

		m_result->ClearChanged();
		dbutil::RowidResult::RowidList rows(m_result->GetRowids()->alloc);
		if (m_result->ReloadRows(rows) >= 0) {
			ctx.newCount = static_cast<SceInt32>(rows.size());
			dbutil::RowidResult::RowidList empty(rows.alloc);
			rows.swap(empty);
			ctx.controller->WaitForApply(ApplyCountDiffCallback, &ctx);
		}
	}

	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	DBCountRowidResult *m_result;
};
typedef char DBCountIteratorSize[sizeof(DBCountIterator) == 16 ? 1 : -1];

} /* anonymous namespace */

/* 0x81042870..0x810429a4, D1=0x8104d840, D0=0x8104d908 */
DBCountIteratorFactory::~DBCountIteratorFactory() {}

bool DBCountIteratorFactory::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBIteratorFactory::IsInherit(type);
}

const char *DBCountIteratorFactory::GetTypeName() const { return TypeName(); }

/* 0x81042894 */
paf::intrusive_ptr<filelist::DBResultIterator> DBCountIteratorFactory::CreateIterator()
{
	if (m_connHolder.get() != NULL) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBCountIterator(m_connHolder, m_sql, m_bindValues.get(), m_heap));
	}
	paf::intrusive_ptr<filelist::DBConnectionHolder> holder(
		new filelist::DBConnectionHolder());
	if (holder.get() != NULL &&
	    holder->GetConnection()->Open(m_dbPath, m_openFlags) == 0) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBCountIterator(holder, m_sql, m_bindValues.get(), m_heap));
	}
	return paf::intrusive_ptr<filelist::DBResultIterator>();
}

/* --- DBRowCacheIterator (80B, 0x810429c8..0x81043412, vtable 0x81067850) --- */

/* 0x810429c8 */
DBRowCacheIterator::DBRowCacheIterator(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
				       const dbutil::RowCacheParam &param,
				       const paf::string &keyColumns)
	: m_connHolder(connHolder),
	  m_rowCache(NULL),
	  m_keyColumns(),
	  m_lock("ScePafFileListDBRCResultIterator", 0),
	  m_rowMap()
{
	m_rowCache = new dbutil::RowCache(m_connHolder->GetConnection(), param);
	m_connHolder->GetConnection()->SetBusyTimeout(3000000);
	if (!keyColumns.empty()) {
		paf::list<paf::string> tokens;
		paf::common::string_util::tokenize(tokens, keyColumns, 0, ',');
		for (paf::list<paf::string>::iterator it = tokens.begin();
		     it != tokens.end(); ++it) {
			dbutil::ColumnName colName(*it);
			m_keyColumns.push_back(colName);
		}
	}
	m_rowCache->GetRowCount();
}

/* 0x81042b64 */
DBRowCacheIterator::~DBRowCacheIterator()
{
	RowCacheDisposeArg *arg = new RowCacheDisposeArg();
	if (arg != NULL)
		arg->cache = m_rowCache;
	paf::ui::filelist::Manager::PostTask(
		paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
		"DBRCDisposer", DisposeResultRowCache, arg);
	m_rowCache = NULL;
}

bool DBRowCacheIterator::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBResultIterator::IsInherit(type);
}

const char *DBRowCacheIterator::GetTypeName() const { return TypeName(); }

/* 0x81042bf6 */
paf::intrusive_ptr<filelist::DBConnectionHolder> DBRowCacheIterator::GetConnectionHolder()
{
	return m_connHolder;
}

/* 0x81042c06 */
bool DBRowCacheIterator::IsChanged()
{
	return m_rowCache->IsChanged();
}

/* 0x81042c10 */
SceInt32 DBRowCacheIterator::GetCount()
{
	return m_rowCache->GetRowCount();
}

namespace {

/* 0x81042c1a */
__attribute__((noinline)) paf::map<SceInt64, RowCacheEntry>::iterator FindSnapshotByIndex(
	paf::map<SceInt64, RowCacheEntry> &rowMap, SceInt32 index)
{
	for (paf::map<SceInt64, RowCacheEntry>::iterator it = rowMap.begin();
	     it != rowMap.end(); ++it) {
		if (it->second.rowIndex == index)
			return it;
	}
	return rowMap.end();
}

struct RowCacheEntryIndexLess {
	bool operator()(const RowCacheEntry &a, const RowCacheEntry &b) const
	{
		return a.rowIndex < b.rowIndex;
	}
};

struct RowCacheRefreshState {
	DBRowCacheIterator *iterator;
	paf::vector<dbutil::ColumnName> *keyColumns;
	paf::thread::Mutex *lock;
	paf::map<SceInt64, RowCacheEntry> *rowMap;
};

struct RowCacheSyncRunner {
	filelist::DBSyncController *controller;
	RowCacheRefreshState *state;
	paf::vector<SceInt32> removedIndices;
	SceInt32 stepMode;
	SceInt32 stepArg;

	/* 0x8104f284 */
	__attribute__((noinline)) RowCacheSyncRunner(filelist::DBSyncController *ctrl,
						     RowCacheRefreshState *st);
	/* 0x8104fd9c */
	__attribute__((noinline)) static void ApplyDiffCallback(
		paf::ui::filelist::CellListAccessor &accessor, void *userdata);
};

static inline bool ColumnsEqual(dbutil::ColumnValueList &a, dbutil::ColumnValueList &b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); ++i) {
		dbutil::ColumnValue *va = a[i].m_ptr;
		dbutil::ColumnValue *vb = b[i].m_ptr;
		if (va != NULL && vb != NULL) {
			if (!(*va == *vb))
				return false;
		} else if (va != vb) {
			return false;
		}
	}
	return true;
}

static inline void RefreshVisibleVisualizers(paf::ui::filelist::CellListAccessor &accessor)
{
	paf::vector<paf::ui::filelist::IDPair> visible;
	accessor.GetExists(visible);
	for (size_t i = 0; i < visible.size(); ++i) {
		paf::ui::ListItem *item = accessor.ScePafWidget_95A143BF(visible[i].m_index);
		if (item != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			if (vis.get() != NULL &&
			    vis->IsInherit(filelist::DBVisualizer::TypeName())) {
				filelist::DBVisualizer *dbVis =
					static_cast<filelist::DBVisualizer *>(vis.get());
				paf::intrusive_ptr<filelist::DBRecordAccessor> acc =
					dbVis->m_recordAccessor;
				if (acc.get() != NULL && acc->m_locked)
					dbVis->RequestRefresh();
			}
		}
	}
}

/* 0x8104fd9c */
void RowCacheSyncRunner::ApplyDiffCallback(paf::ui::filelist::CellListAccessor &accessor,
					   void *userdata)
{
	RowCacheSyncRunner *runner = static_cast<RowCacheSyncRunner *>(userdata);
	SceInt32 mode = runner->controller->GetRefreshMode();
	if (mode == 1) {
		dbutil::RowCache *cache = runner->state->iterator->m_rowCache;
		accessor.Delete(0, accessor.GetNum());
		accessor.Insert(0, static_cast<uint32_t>(cache->GetRowCount()));
	} else if (mode == 2) {
		for (size_t i = 0; i < runner->removedIndices.size(); ++i) {
			SceInt32 idx = runner->removedIndices[i];
			paf::map<SceInt64, RowCacheEntry>::iterator it =
				FindSnapshotByIndex(*runner->state->rowMap, idx);
			bool removed = false;
			if (it != runner->state->rowMap->end() && it->second.values) {
				accessor.Delete(idx, 1);
				for (paf::map<SceInt64, RowCacheEntry>::iterator mit =
					     runner->state->rowMap->begin();
				     mit != runner->state->rowMap->end(); ++mit) {
					if (mit->second.rowIndex > idx)
						--mit->second.rowIndex;
				}
				removed = true;
			}
			if (removed) {
				for (size_t j = i + 1; j < runner->removedIndices.size(); ++j)
					--runner->removedIndices[j];
			}
		}
		uint32_t targetCount = static_cast<uint32_t>(
			runner->state->iterator->m_rowCache->GetRowCount());
		uint32_t curCount = accessor.GetNum();
		if (curCount < targetCount)
			accessor.Insert(static_cast<int32_t>(curCount), targetCount - curCount);
		else if (curCount > targetCount)
			accessor.Delete(static_cast<int32_t>(targetCount), curCount - targetCount);
		RefreshVisibleVisualizers(accessor);
	} else if (mode == 3) {
		SceInt32 arg = runner->stepArg;
		if (runner->stepMode != 0) {
			paf::map<SceInt64, RowCacheEntry>::iterator it =
				FindSnapshotByIndex(*runner->state->rowMap, arg);
			if (it != runner->state->rowMap->end() && it->second.values) {
				accessor.Delete(arg, 1);
				for (paf::map<SceInt64, RowCacheEntry>::iterator mit =
					     runner->state->rowMap->begin();
				     mit != runner->state->rowMap->end(); ++mit) {
					if (mit->second.rowIndex > arg)
						--mit->second.rowIndex;
				}
			}
		} else {
			uint32_t targetCount = static_cast<uint32_t>(arg);
			uint32_t curCount = accessor.GetNum();
			if (curCount < targetCount)
				accessor.Insert(static_cast<int32_t>(curCount),
						targetCount - curCount);
			else if (curCount > targetCount)
				accessor.Delete(static_cast<int32_t>(targetCount),
						curCount - targetCount);
			RefreshVisibleVisualizers(accessor);
		}
	}
}

/* 0x8104f284 */
RowCacheSyncRunner::RowCacheSyncRunner(filelist::DBSyncController *ctrl,
				       RowCacheRefreshState *st)
	: controller(ctrl),
	  state(st),
	  removedIndices(),
	  stepMode(0),
	  stepArg(0)
{
	SceInt32 mode = controller->GetRefreshMode();
	if (mode == 1) {
		dbutil::RowCache *cache = state->iterator->m_rowCache;
		cache->ClearChanged();
		cache->Reset();
		cache->GetRowCount();
		controller->WaitForApply(ApplyDiffCallback, this);
	} else if (mode == 2) {
		dbutil::RowCache *cache = state->iterator->m_rowCache;
		cache->ClearChanged();
		cache->Reset();
		cache->GetRowCount();

		paf::vector<RowCacheEntry> entries;
		{
			paf::map<SceInt64, RowCacheEntry> mapCopy;
			state->lock->Lock();
			paf::map<SceInt64, RowCacheEntry> tmp(*state->rowMap);
			mapCopy.swap(tmp);
			state->lock->Unlock();

			entries.clear();
			if (entries.capacity() < state->rowMap->size())
				entries.reserve(state->rowMap->size());
			for (paf::map<SceInt64, RowCacheEntry>::iterator it = mapCopy.begin();
			     it != mapCopy.end(); ++it) {
				if (it->second.values)
					entries.push_back(it->second);
			}
			paf::sort(entries.begin(), entries.end(), RowCacheEntryIndexLess());
		}

		for (paf::vector<RowCacheEntry>::iterator it = entries.begin();
		     it != entries.end(); ++it) {
			SceInt32 origIdx = it->rowIndex;
			paf::common::SharedPtr<dbutil::CachedRow> row =
				cache->GetRow(origIdx - static_cast<SceInt32>(removedIndices.size()));
			bool same = false;
			if (row && row->values) {
				dbutil::ColumnValueList::ValueAllocator alloc(
					GetGlobalHeapAllocator());
				dbutil::ColumnValueList curCols(alloc);
				DBRowCacheIterator::CopyColumns(&curCols, row->values,
								*state->keyColumns);
				if (ColumnsEqual(*it->values, curCols))
					same = true;
			}
			if (!same)
				removedIndices.push_back(origIdx);
		}
		controller->WaitForApply(ApplyDiffCallback, this);
	} else if (mode == 3) {
		dbutil::RowCache *cache = state->iterator->m_rowCache;
		cache->ClearChanged();
		cache->Reset();
		SceInt32 rowCount = cache->GetRowCount();

		paf::vector<RowCacheEntry> entries;
		{
			paf::map<SceInt64, RowCacheEntry> mapCopy;
			state->lock->Lock();
			paf::map<SceInt64, RowCacheEntry> tmp(*state->rowMap);
			mapCopy.swap(tmp);
			state->lock->Unlock();

			entries.clear();
			if (entries.capacity() < state->rowMap->size())
				entries.reserve(state->rowMap->size());
			for (paf::map<SceInt64, RowCacheEntry>::iterator it = mapCopy.begin();
			     it != mapCopy.end(); ++it) {
				if (it->second.values)
					entries.push_back(it->second);
			}
			paf::sort(entries.begin(), entries.end(), RowCacheEntryIndexLess());
		}

		paf::vector<RowCacheEntry>::iterator it = entries.begin();
		while (it != entries.end()) {
			paf::common::SharedPtr<dbutil::CachedRow> row =
				cache->GetRow(it->rowIndex);
			bool same = false;
			if (row && row->values) {
				dbutil::ColumnValueList::ValueAllocator alloc(
					GetGlobalHeapAllocator());
				dbutil::ColumnValueList curCols(alloc);
				DBRowCacheIterator::CopyColumns(&curCols, row->values,
								*state->keyColumns);
				if (ColumnsEqual(*it->values, curCols))
					same = true;
			}
			if (same) {
				++it;
			} else {
				stepMode = 1;
				stepArg = it->rowIndex;
				controller->WaitForApply(ApplyDiffCallback, this);

				paf::map<SceInt64, RowCacheEntry> mapCopy;
				state->lock->Lock();
				paf::map<SceInt64, RowCacheEntry> tmp(*state->rowMap);
				mapCopy.swap(tmp);
				state->lock->Unlock();

				entries.clear();
				if (entries.capacity() < state->rowMap->size())
					entries.reserve(state->rowMap->size());
				for (paf::map<SceInt64, RowCacheEntry>::iterator mit =
					     mapCopy.begin();
				     mit != mapCopy.end(); ++mit) {
					if (mit->second.values)
						entries.push_back(mit->second);
				}
				paf::sort(entries.begin(), entries.end(),
					  RowCacheEntryIndexLess());
				it = entries.begin();
			}
		}

		stepMode = 0;
		stepArg = rowCount;
		controller->WaitForApply(ApplyDiffCallback, this);
	}
}

} /* anonymous namespace */

/* 0x81042c84 */
SceInt64 DBRowCacheIterator::GetID(SceInt32 index)
{
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = FindSnapshotByIndex(m_rowMap, index);
	if (it != m_rowMap.end()) {
		SceInt64 id = it->first;
		m_lock.Unlock();
		return id;
	}
	SceInt64 newId = ScePafCommon_AC2F3710();
	RowCacheEntry entry;
	entry.rowIndex = index;
	m_rowMap.insert(paf::pair<SceInt64, RowCacheEntry>(newId, entry));
	m_lock.Unlock();
	return newId;
}

/* 0x81042d62 */
SceInt32 DBRowCacheIterator::FindIndex(SceInt64 id)
{
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = m_rowMap.find(id);
	if (it == m_rowMap.end()) {
		m_lock.Unlock();
		return -1;
	}
	SceInt32 idx = it->second.rowIndex;
	m_lock.Unlock();
	return idx;
}

/* 0x81042dde */
paf::common::SharedPtr<dbutil::ColumnValueList> DBRowCacheIterator::OpenRecordById(
	SceInt64 id, const paf::string &columns, void *heap)
{
	(void)columns;
	(void)heap;
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = m_rowMap.find(id);
	if (it == m_rowMap.end()) {
		m_lock.Unlock();
		return paf::common::SharedPtr<dbutil::ColumnValueList>();
	}
	SceInt32 idx = it->second.rowIndex;
	m_lock.Unlock();
	paf::common::SharedPtr<dbutil::CachedRow> row = m_rowCache->GetRow(idx);
	if (row)
		return row->values;
	return paf::common::SharedPtr<dbutil::ColumnValueList>();
}

/* 0x81042f0a */
paf::common::SharedPtr<dbutil::ColumnValueList> DBRowCacheIterator::OpenRecordByIndex(
	SceInt32 index, const paf::string &columns, void *heap)
{
	(void)columns;
	(void)heap;
	paf::common::SharedPtr<dbutil::CachedRow> row = m_rowCache->GetRow(index);
	if (row)
		return row->values;
	return paf::common::SharedPtr<dbutil::ColumnValueList>();
}

/* 0x81042fb4 */
void DBRowCacheIterator::CopyColumns(
	dbutil::ColumnValueList *dst,
	const paf::common::SharedPtr<dbutil::ColumnValueList> &src,
	const paf::vector<dbutil::ColumnName> &keyCols)
{
	if (!src || dst == NULL)
		return;
	if (!keyCols.empty()) {
		if (dst->capacity() < keyCols.size())
			dst->reserve(keyCols.size());
		for (size_t i = 0; i < keyCols.size(); ++i) {
			dbutil::RefPtr<dbutil::ColumnValue> val = src->Find(keyCols[i]);
			dst->push_back(val);
		}
	} else {
		if (dst->capacity() < src->size())
			dst->reserve(src->size());
		for (size_t i = 0; i < src->size(); ++i)
			dst->push_back((*src)[i]);
	}
}

/* 0x810430ea */
void DBRowCacheIterator::Refresh(filelist::DBSyncController *controller)
{
	RowCacheRefreshState st;
	st.iterator = this;
	st.keyColumns = &m_keyColumns;
	st.lock = &m_lock;
	st.rowMap = &m_rowMap;
	RowCacheSyncRunner runner(controller, &st);
}

/* 0x81043130 */
void DBRowCacheIterator::SnapshotRow(SceInt64 id)
{
	m_lock.Lock();
	paf::map<SceInt64, RowCacheEntry>::iterator it = m_rowMap.find(id);
	if (it == m_rowMap.end() || it->second.values) {
		m_lock.Unlock();
		return;
	}
	paf::common::SharedPtr<dbutil::CachedRow> row =
		m_rowCache->GetRow(it->second.rowIndex);
	if (!row) {
		m_lock.Unlock();
		return;
	}
	dbutil::ColumnValueList::ValueAllocator alloc(m_rowCache->m_param.heap);
	paf::common::SharedPtr<dbutil::ColumnValueList> copy(
		new dbutil::ColumnValueList(alloc));
	it->second.values = copy;
	CopyColumns(it->second.values.get(), row->values, m_keyColumns);
	m_lock.Unlock();
}

/* 0x8104336e */
void DBRowCacheIterator::ReleaseRow(SceInt64 id)
{
	m_lock.Lock();
	m_rowMap.erase(id);
	m_lock.Unlock();
}

/* --- DBRowCacheIteratorFactory (92B, vtable 0x81067898) --- */

DBRowCacheIteratorFactory::~DBRowCacheIteratorFactory() {}

bool DBRowCacheIteratorFactory::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBIteratorFactory::IsInherit(type);
}

const char *DBRowCacheIteratorFactory::GetTypeName() const { return TypeName(); }

/* 0x81043436 */
paf::intrusive_ptr<filelist::DBResultIterator> DBRowCacheIteratorFactory::CreateIterator()
{
	if (m_connHolder.get() != NULL) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBRowCacheIterator(m_connHolder, m_param, m_keyColumn));
	}
	paf::intrusive_ptr<filelist::DBConnectionHolder> holder(
		new filelist::DBConnectionHolder());
	if (holder.get() != NULL &&
	    holder->GetConnection()->Open(m_dbPath, m_openFlags) == 0) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBRowCacheIterator(holder, m_param, m_keyColumn));
	}
	return paf::intrusive_ptr<filelist::DBResultIterator>();
}

/* --- 7 Sony Visualizer Factory Implementations --- */

/* 0x81010358 */
MeVisualizerFactory::MeVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

MeVisualizerFactory::~MeVisualizerFactory() {}

const char *MeVisualizerFactory::MeVisualizerTypeName()
{
	return MeVisualizer::TypeName();
}

void MeVisualizerFactory::RefreshMeVisualizer(paf::ui::filelist::Visualizer *visualizer)
{
	if (visualizer != NULL && visualizer->IsInherit(MeVisualizer::TypeName()))
		static_cast<MeVisualizer *>(visualizer)->RefreshUsername();
}

/* 0x8101036c */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> MeVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, SceInt32 index)
{
	(void)index;
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new MeVisualizer(parent, m_plugin));
}

/* 0x810103b8 */
paf::math::v4 MeVisualizerFactory::GetCellSize(void)
{
	return kDefaultRowSize;
}

/* 0x810103ca */
SubscribedFolderVisualizerFactory::SubscribedFolderVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

SubscribedFolderVisualizerFactory::~SubscribedFolderVisualizerFactory() {}

/* 0x810103de */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> SubscribedFolderVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<SubscribedFolderVisualizer> vis(
		new SubscribedFolderVisualizer(parent, m_plugin, accessor));
	SceInt32 state = 0;
	ContactsListController *ctrl = ContactsListController::GetInstance();
	if (ctrl != NULL) {
		ctrl->GetState(&state, NULL, NULL);
		if (!s_folderStateChecked) {
			if (state == 1 || state == 3)
				s_folderAutoOpenDone = true;
			else if (state == 2)
				s_folderAutoOpenDone = false;
			s_folderStateChecked = true;
		}
		ContactsListParam param;
		ctrl->GetCurrentParam(&param);
		if (param.listType == 1 || param.listType == 2)
			s_folderAutoOpenDone = true;
	}

	if (s_folderAutoOpenDone) {
		if (vis.get() != NULL) {
			paf::ui::ListItem *item = vis->GetListItem();
			if (item != NULL) {
				(void)item->GetSegmentIndex();
				if (item->GetListView() != NULL &&
				    item->GetListView()->IsInherit(paf::ui::FileList::TypeName())) {
					ShowWidgetNow(item->GetListView());
				}
			}
		}
	} else {
		if (state == 2) {
			if (ContactsPageManager::GetInstance() != NULL) {
				paf::Plugin::PageOpenParam openParam;
				openParam.option = 0x91;
				ContactsPageManager::GetInstance()->OpenPage(
					paf::IDParam(paf::s_empty_name, kPageSubscribed),
					openParam);
			}
		} else if (ctrl != NULL && ctrl->HasNewSubscribed()) {
			paf::wstring emptyTitle;
			paf::wstring body = GetPluginString(m_plugin, kStrSubscribedNotice);
			SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, body,
				&SceCommonGuiDialog_AF75CA6D,
						    OnSubscribedNoticeDialogClosed, NULL);
		}
		s_folderAutoOpenDone = true;
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

/* 0x8101076a */
paf::math::v4 SubscribedFolderVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

/* 0x8101083c */
FriendDBVisualizerFactory::FriendDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin), m_callback(NULL), m_userdata(NULL), m_listKind(0)
{
}

FriendDBVisualizerFactory::~FriendDBVisualizerFactory() {}

/* 0x81010a5e */
void FriendDBVisualizerFactory::SetCallback(void *callback, void *userdata)
{
	m_callback = callback;
	m_userdata = userdata;
}

/* 0x81010858 */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> FriendDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	SceInt32 mode = 0;
	SceFriendListData *listData = SceFriendListData::GetInstance();
	if (listData != NULL && listData->GetMode(&mode) == 0 && mode == 2) {
		paf::intrusive_ptr<FriendSelectDBVisualizer> vis(
			new FriendSelectDBVisualizer(parent, m_plugin,
						     paf::IDParam(paf::s_empty_name, 0xA4C4C6D6u),
						     accessor, m_listKind));
		vis->SetUpdatedCallback(OnFriendVisualizerUpdated, this);
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
	}
	paf::intrusive_ptr<FriendDBVisualizer> vis(
		new FriendDBVisualizer(parent, m_plugin,
				       paf::IDParam(paf::s_empty_name, 0x098AF1C2u),
				       accessor, m_listKind));
	vis->SetUpdatedCallback(OnFriendVisualizerUpdated, this);
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

/* 0x81010a24 */
paf::math::v4 FriendDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

/* 0x81019968 */
HistoryMeDBVisualizerFactory::HistoryMeDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin), m_listKind(0)
{
}

HistoryMeDBVisualizerFactory::~HistoryMeDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HistoryMeDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new HistoryMeDBVisualizer(parent, m_plugin, accessor, m_listKind));
}

paf::math::v4 HistoryMeDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

/* 0x8101d2dc */
HistoryFriendDBVisualizerFactory::HistoryFriendDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

HistoryFriendDBVisualizerFactory::~HistoryFriendDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HistoryFriendDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new HistoryFriendDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 HistoryFriendDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

/* 0x81021bd8 */
SubscribedDBVisualizerFactory::SubscribedDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

SubscribedDBVisualizerFactory::~SubscribedDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> SubscribedDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new SubscribedDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 SubscribedDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

/* 0x81027d88 */
BlockedDBVisualizerFactory::BlockedDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

BlockedDBVisualizerFactory::~BlockedDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> BlockedDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new BlockedDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 BlockedDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

} /* namespace fl_dlg */
