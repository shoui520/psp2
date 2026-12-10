/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * HistoryFriendDBVisualizer (0x8101f804..0x81021bd8).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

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

} /* namespace */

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

HistoryFriendDBVisualizer::~HistoryFriendDBVisualizer() {}

bool HistoryFriendDBVisualizer::IsInherit(const char *type) const
{
	if (type == kVisHistoryFriend)
		return true;
	return filelist::DBVisualizer::IsInherit(type);
}

const char *HistoryFriendDBVisualizer::GetTypeName() const { return kVisHistoryFriend; }

/* 0x810201f0 */
void HistoryFriendDBVisualizer::Stop()
{
	CancelJobSlot(m_accessorJobSlots, 1);
	CancelJobSlot(m_accessorJobSlots, 2);
	CancelJobSlot(m_accessorJobSlots, 3);
	filelist::DBVisualizer::Stop();
}

/* 0x81020874 */
void HistoryFriendDBVisualizer::OnAccessorUpdated()
{
	ApplyRecord();
	filelist::DBVisualizer::OnAccessorUpdated();
}

/* 0x8102097a */
void HistoryFriendDBVisualizer::RequestRefresh()
{
	paf::string cols = BuildHistoryFriendColumns();
	RequestUpdate(cols);
}

/* 0x81020892 */
void HistoryFriendDBVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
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

inline void HistoryFriendDBVisualizer::ApplyAppIconSurface(paf::ui::Button *btn,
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
__attribute__((noinline)) void HistoryFriendDBVisualizer::ApplyRecord()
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
void HistoryFriendDBVisualizer::OnIconReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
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
void HistoryFriendDBVisualizer::OnIconError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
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
void HistoryFriendDBVisualizer::OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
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

} /* namespace fl_dlg */
