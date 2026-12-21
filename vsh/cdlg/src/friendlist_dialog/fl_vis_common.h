/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Shared visualizer widget helpers, async image jobs, and visualizer class
 * declarations shared across friendlist_dialog visualizer TUs.
 * Intentionally does NOT include appinfo_sclient_g.h / lsdb_keys.h so TUs that
 * do not query AppInfo (e.g. BlockedDBVisualizerFactory) omit LsdbKeyHash init.
 */
#ifndef FRIENDLIST_DIALOG_VIS_COMMON_H
#define FRIENDLIST_DIALOG_VIS_COMMON_H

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
#include "fl_common.h"

paf::wstring shellFormatText(const wchar_t *format, const wchar_t *first,
			     const wchar_t *second, const wchar_t *third,
			     const wchar_t *fourth, const wchar_t *fifth,
			     const wchar_t *sixth, const wchar_t *seventh,
			     const wchar_t *eighth, const wchar_t *ninth,
			     const wchar_t *tenth, const wchar_t *eleventh);

namespace fl_dlg {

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

/* Default neutral grey RGBA color (0x989898FF -> 152/255, 152/255, 152/255, 1.0) */
static const SceUInt32 kDefaultPanelColor    = 0x989898FFu;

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

/* --- Async image load jobs (methods in fl_list_pages_base.cpp, 0x81027440..0x81027b48) --- */

class JobImageLoad : public paf::common::SlotJobItem {
public:
	explicit JobImageLoad(const char *url);
	inline JobImageLoad(const char *url, SceInt32 width, SceInt32 height)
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
	virtual ~JobImageLoad();

	virtual void Cancel();
	static bool CancelCheckCallback(void *userdata);
	paf::intrusive_ptr<paf::graph::Surface> LoadSurface(
		const char *url, paf::graph::SurfacePool *pool);
	virtual int32_t Run();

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
	explicit JobCacheImageLoad(const char *url);
	inline JobCacheImageLoad(const char *url, SceInt32 width, SceInt32 height)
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
	virtual ~JobCacheImageLoad();

	virtual void Cancel();
	virtual int32_t Run();

	paf::string m_url;
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_cacheImage;
	bool m_hasResize;
	SceInt32 m_resizeW;
	SceInt32 m_resizeH;
};
typedef char JobCacheImageLoadSize[sizeof(JobCacheImageLoad) == 60 ? 1 : -1];

static inline __attribute__((always_inline)) void EnqueueImageLoadJob(
	paf::common::JobSlots &slots, SceUInt32 rawSlot,
	SceUInt32 cacheSlot, const char *url,
	paf::job::JobQueue *queue)
{
	if (g_friendsImageCacheInitialized == 1) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new JobCacheImageLoad(url));
		slots.Enqueue(cacheSlot, queue, job);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new JobImageLoad(url));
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
			new JobCacheImageLoad(url, width, height));
		slots.Enqueue(cacheSlot, queue, job);
	} else {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new JobImageLoad(url, width, height));
		slots.Enqueue(rawSlot, queue, job);
	}
}

/* --- Cross-TU Visualizer Declarations --- */

/* FriendDBVisualizer (fl_visualizers.cpp, 408B, vtable 0x81066dc0) */
class FriendDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName();

	void InitVisualizer();
	FriendDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			   const paf::IDParam &templateId,
			   paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			   SceInt32 listKind);
	virtual ~FriendDBVisualizer();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual void OnAccessorUpdated();
	virtual void RequestRefresh();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

protected:
	void InitCommonWidgets(bool registerDecide);
	void ApplyRecord();
	static void OnGameTitleLayoutWithPlat(int32_t type, paf::ui::Handler *self,
					      paf::ui::Event *e, void *userdata);
	static void OnGameTitleLayoutNoPlat(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userdata);
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata);
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata);
	static void OnTrophyNeedUpdate(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userdata);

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

/* FriendSelectDBVisualizer (fl_friend_select_vis.cpp, 408B, vtable 0x81066e50) */
class FriendSelectDBVisualizer : public FriendDBVisualizer {
public:
	FriendSelectDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				 const paf::IDParam &templateId,
				 paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
				 SceInt32 listKind);
	void InitSelectWidgets();
	virtual ~FriendSelectDBVisualizer();
	virtual void OnAccessorUpdated();

	static void OnCheckBoxChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userdata);
	static void OnRowDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
};
typedef char FriendSelectDBVisualizerSize[sizeof(FriendSelectDBVisualizer) == 408 ? 1 : -1];

/* HistoryMeDBVisualizer (fl_history_me_vis.cpp, 368B, vtable 0x81066ec4) */
class HistoryMeDBVisualizer : public filelist::DBVisualizer {
public:
	static inline const char *TypeName() { return kVisHistoryMe; }

	HistoryMeDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
			      SceInt32 listKind);
	virtual ~HistoryMeDBVisualizer();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual void OnAccessorUpdated();
	virtual void RequestRefresh();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

private:
	void ApplyRecord();
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata);
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata);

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

/* HistoryFriendDBVisualizer (fl_history_friend_vis.cpp, 116B, vtable 0x81066f50) */
class HistoryFriendDBVisualizer : public filelist::DBVisualizer {
public:
	static inline const char *TypeName() { return kVisHistoryFriend; }

	HistoryFriendDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				  paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual ~HistoryFriendDBVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual void OnAccessorUpdated();
	virtual void RequestRefresh();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

private:
	void ApplyAppIconSurface(paf::ui::Button *btn,
				 const paf::intrusive_ptr<paf::graph::Surface> &surf);
	void ApplyRecord();
	static void OnIconReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
	static void OnIconError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata);

	paf::ui::Widget *m_parentWidget;
	paf::string m_titleId;
	paf::string m_iconPath;
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_iconCacheImage;
};
typedef char HistoryFriendDBVisualizerSize[sizeof(HistoryFriendDBVisualizer) == 116 ? 1 : -1];

/* SubscribedDBVisualizer (fl_subscribed_vis.cpp, 352B, vtable 0x81066fbc) */
class SubscribedDBVisualizer : public filelist::DBVisualizer {
public:
	static inline const char *TypeName() { return kVisSubscribed; }

	SubscribedDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			       paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual ~SubscribedDBVisualizer();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual void OnAccessorUpdated();
	virtual void RequestRefresh();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

private:
	void ApplyRecord();
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata);
	static void OnRowClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata);
	static void OnAcceptClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnOpenMessageClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userdata);

	paf::ui::Widget *m_parentWidget;
	paf::Plugin *m_subPlugin;
	char m_avatarPath[127];
	char m_panelPath[128];
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
};
typedef char SubscribedDBVisualizerSize[sizeof(SubscribedDBVisualizer) == 352 ? 1 : -1];

/* BlockedDBVisualizer (fl_blocked_vis.cpp, 348B, vtable 0x810670e4) */
class BlockedDBVisualizer : public filelist::DBVisualizer {
public:
	static inline const char *TypeName() { return kVisBlocked; }

	BlockedDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			    paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	virtual ~BlockedDBVisualizer();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
	virtual void OnAccessorUpdated();
	virtual void RequestRefresh();
	virtual void OnAccessorJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job);

private:
	void ApplyRecord();
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata);
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata);

	paf::ui::Widget *m_parentWidget;
	char m_avatarPath[127];
	char m_panelPath[128];
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
};
typedef char BlockedDBVisualizerSize[sizeof(BlockedDBVisualizer) == 348 ? 1 : -1];

} /* namespace fl_dlg */

#endif /* FRIENDLIST_DIALOG_VIS_COMMON_H */
