/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * HistoryFriendDBVisualizerFactory & HistoryPlayerListItemFactory (0x8101d2dc..0x8101f804).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

static const paf::math::v4 kDefaultRowSize(960.0f, 80.0f, 0.0f, 0.0f);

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

void HistoryPlayerListItemFactory::Start(StartParam &)
{
}

/* 0x8101dbc4 */
void HistoryPlayerListItemFactory::Stop(StopParam &)
{
	CancelJobSlot(m_jobSlots, 0);
	CancelJobSlot(m_jobSlots, 1);
	m_jobSlots.CancelAll();
}

void HistoryPlayerListItemFactory::Dispose(DisposeParam &)
{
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
	(void)userdata;
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(self);
	if (item == NULL)
		return;

	paf::ui::Widget *bg = FindWidgetByHash(item, 0xD03771EBu);
	if (bg != NULL)
		bg->Show(0xff, NULL, NULL, 0.0f);

	struct HistoryPlayerInfo {
		paf::string iconPath;
		paf::wstring longTitle;
		paf::wstring shortTitle;
		paf::wstring dateStr;
		paf::wstring description;
	} info;

	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack != NULL) {
		HistoryPlayerListPage *page =
			static_cast<HistoryPlayerListPage *>(stack->GetPageAt(8));
		if (page != NULL) {
			info.iconPath = page->m_iconPath;
			info.longTitle = page->m_longTitle;
			info.shortTitle = page->m_shortTitle;
			info.dateStr = page->m_dateStr;
			info.description = page->m_description;
		}
	}

	paf::ui::Text *dateText = FindTextByHash(item, 0xB9269714u);
	if (dateText != NULL)
		dateText->SetString(info.dateStr);

	paf::ui::ListView *lv = item->GetListView();
	if (lv != NULL) {
		lv->SetCellSize(0, 3, paf::math::v4(0.0f, 34.0f, 0.0f, 0.0f));
		paf::math::v4 cellSize = lv->GetCellSize(0, 3);
		item->SetSize(cellSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);
		(void)lv->GetCellSize(0, 3);
	}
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

} /* namespace fl_dlg */
