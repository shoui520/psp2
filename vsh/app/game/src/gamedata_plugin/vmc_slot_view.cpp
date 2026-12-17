#include "vmc_views.h"

#include <string.h>
#include <common/string_util.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <livespace_db/lsdb_keys.h>

void gamedataSetHostPageHeader(const paf::wstring &title);
void gamedataShowBackButton(int32_t mode, bool show);
void gamedataShowBusyPage(bool show);
void gamedataPlayCommonSE(int32_t seId);
paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);
int32_t gamedataAppInfoCheckUpdate(AppInfoSClientG *client, bool flag);
void gamedataActionBarForceCancel(HostExportActionBar *bar);

static const uint32_t kHashPageContainer = 0xB590A21Fu;
static const uint32_t kHashEmptyText = 0x4C2F26ADu;
static const uint32_t kHashEmptyTemplate = 0x420670B2u;
static const uint32_t kHashActionBarPage = 0xEF5A9EA5u;
static const uint32_t kHashTitleSavedDataSub = 0x194EE2E4u;
static const uint32_t kHashMsgNoItems = 0x86A8C1ABu;
static const uint32_t kHashMsgNoItemsSave = 0x6C015092u;

VmcSlotView *g_vmcSlotView = NULL;

static inline VmcSlotCellSource *GetVmcSlotCellSource(paf::ui::FileList *fileList)
{
	paf::intrusive_ptr<paf::ui::filelist::CellSource> src = fileList->GetCellSource(0);
	if (src.get() != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::CellSource> chk = fileList->GetCellSource(0);
		if (chk->IsInherit(VmcSlotCellSource::TypeName())) {
			paf::intrusive_ptr<paf::ui::filelist::CellSource> ret =
				fileList->GetCellSource(0);
			return static_cast<VmcSlotCellSource *>(ret.get());
		}
	}
	return NULL;
}

VmcSlotView::VmcSlotView()
	: m_fileList(NULL),
	  m_detailDialog(NULL),
	  m_actionBar(NULL),
	  m_hasPendingReload(false),
	  m_cellSource(NULL),
	  m_isClosing(false),
	  m_isOperating(false),
	  m_closeCallback(NULL),
	  m_closeCallbackArg(NULL)
{
}

VmcSlotView *VmcSlotView::GetInstance()
{
	if (g_vmcSlotView == NULL)
		g_vmcSlotView = new VmcSlotView();
	return g_vmcSlotView;
}

void VmcSlotView::Open(const char *title, const char *dirPath)
{
	GameDataFurlManager *furl = g_furlMgr;
	m_selectedItems.clear();
	m_category = 9;
	m_dirPath = paf::string(dirPath);
	m_title = paf::string(title);
	m_appInfoClient.Initialize();

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());

	paf::string titleUtf8(title);
	paf::wstring titleW;
	paf::common::Utf8ToUtf16(titleUtf8, &titleW, 0);
	gamedataSetHostPageHeader(titleW);

	VmcSlotVisualizerFactoryParam facParam(furl->plugin, OnVisualizerCreated, this);
	paf::common::SharedPtr<VmcSlotVisualizerFactoryBase> factory(
		new VmcSlotVisualizerFactory(facParam));

	paf::intrusive_ptr<VmcSlotCellSource> cellSource(
		new VmcSlotCellSource(factory, paf::string(dirPath), paf::string()));

	paf::ui::filelist::SegmentListAccessor::OptionParam optParam;
	optParam.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
	optParam.m_header = NULL;
	optParam.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	optParam.m_header_floating = false;
	optParam.m_header_disappearance = true;
	optParam.m_column_num = 0;
	optParam.m_min_size = paf::math::v2(0.0f, 0.0f);
	optParam.m_joined = false;
	paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCellSource(cellSource.get());
	segSource->InsertSegment(0, baseCellSource, optParam);
	m_cellSource = cellSource.get();
	cellSource->SetCountCallback(OnQueryCount, this);
	static_cast<VmcSlotVisualizerFactory *>(factory.get())->SetCheckBoxEnabled(1);

	paf::ui::Widget *container = furl->page->FindChild(paf::IDParam(kHashPageContainer), 0);
	paf::string listIdStr = gamedataFurlMakeListId(furl);
	paf::IDParam listId(listIdStr);
	paf::IDParam styleId;
	m_fileList = static_cast<paf::ui::FileList *>(
		furl->plugin->CreateWidget(container, "file_list", listId, styleId));

	m_fileList->SetAlign(0, 2, 0, NULL);
	m_fileList->SetAnchor(0, 2, 0, NULL);
	m_fileList->SetSize(paf::math::v4(960.0f, 384.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL,
			    NULL);
	m_fileList->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL,
			   NULL);
	m_fileList->SetGenerateMargin(paf::math::v2(150.0f, 150.0f));
	m_fileList->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL,
			     NULL);
	m_fileList->SetVerticalBarMargin(paf::math::v4(9.0f, 9.0f, 9.0f, 0.0f));

	m_fileList->AddEventListener(0x00100008, new paf::ui::EventCBListener(OnListGenerated, this),
				     false);
	m_fileList->AddEventListener(0x00100002, new paf::ui::EventCBListener(OnBackButton, this),
				     false);
	m_fileList->SetTimerListener(0x02000001, 1000.0f,
				     new paf::ui::EventCBListener(OnAppInfoTimer, this));
	m_fileList->SetScrollType(static_cast<paf::ui::ListView::ScrollType>(0));
	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSegSource(segSource.get());
	m_fileList->SetSegmentSource(baseSegSource);
	gamedataFurlSetTitleWidget(furl, m_fileList);
}

void VmcSlotView::DeselectAll()
{
	if (m_fileList->GetCellNum(0) == 0)
		return;

	m_selectedItems.clear();
	for (uint32_t i = 0; i < (uint32_t)m_fileList->GetCellNum(0); ++i) {
		paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
		if (item != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			VmcSlotItemVisualizer *slotVis = NULL;
			if (vis.get() != NULL && vis->IsInherit(VmcSlotItemVisualizer::TypeName()))
				slotVis = static_cast<VmcSlotItemVisualizer *>(vis.get());
			filelist::CheckBoxStateParam param(paf::IDParam(), false, false, NULL);
			slotVis->SetCheckBoxState(0, param);
		}
	}

	if (m_actionBar != NULL) {
		m_actionBar->SetCopyButtonEnabled(false);
		m_actionBar->SetSelectAllMode(true);
		m_actionBar->m_totalSelectedSize = 0;
	}
}

void VmcSlotView::ReloadList(bool addGenListener)
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	if (m_fileList == NULL)
		return;

	if (addGenListener) {
		m_fileList->AddEventListener(0x00100008,
					     new paf::ui::EventCBListener(OnListGenerated, this),
					     false);
	}
	DeselectAll();
	gamedataPreloadModeTextures(m_category);

	VmcSlotCellSource *src = GetVmcSlotCellSource(m_fileList);
	if (src != NULL)
		src->StartQuery(0);
	if (m_detailDialog != NULL)
		gamedataFurlPop(g_furlMgr);
}

void VmcSlotView::RequestClose()
{
	m_isClosing = true;
	if (m_detailDialog != NULL)
		gamedataFurlPop(g_furlMgr);
	if (m_actionBar != NULL && m_isOperating)
		m_actionBar->CancelOperation();
	else
		gamedataClosePluginPages();
}

void VmcSlotView::RefreshIfIdle()
{
	if (g_hostImportGroupView == NULL && !m_isOperating)
		ReloadList(true);
}

void VmcSlotView::SelectAll()
{
	if (m_fileList->GetCellNum(0) == 0)
		return;

	m_selectedItems.clear();
	VmcSlotCellSource *src = GetVmcSlotCellSource(m_fileList);
	if (src != NULL) {
		paf::vector<paf::common::SharedPtr<VmcSlotEntry> > entries = src->m_entries;
		for (paf::vector<paf::common::SharedPtr<VmcSlotEntry> >::iterator it =
			     entries.begin();
		     it != entries.end(); ++it) {
			HostBackupItem item;
			item.itemType = (*it)->slotType;
			item.contentId = paf::string((*it)->title);
			item.dirName = paf::string((*it)->dirName);
			m_selectedItems.push_back(item);
		}
	}

	for (uint32_t i = 0; i < (uint32_t)m_fileList->GetCellNum(0); ++i) {
		paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
		if (item != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			VmcSlotItemVisualizer *slotVis = NULL;
			if (vis.get() != NULL && vis->IsInherit(VmcSlotItemVisualizer::TypeName()))
				slotVis = static_cast<VmcSlotItemVisualizer *>(vis.get());
			filelist::CheckBoxStateParam param(paf::IDParam(), false, false, NULL);
			slotVis->SetCheckBoxState(1, param);
		}
	}

	if (m_actionBar != NULL) {
		m_actionBar->SetCopyButtonEnabled(true);
		m_actionBar->SetSelectAllMode(false);
		m_actionBar->m_totalSelectedSize = 0;
	}
}

void VmcSlotView::OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				   void *userData)
{
	(void)type;
	(void)event;
	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	paf::ui::ListItem *listItem =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(listItem);
	VmcSlotItemVisualizer *slotVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(VmcSlotItemVisualizer::TypeName()))
		slotVis = static_cast<VmcSlotItemVisualizer *>(vis.get());

	paf::vector<HostBackupItem>::iterator it = self->m_selectedItems.begin();
	for (; it != self->m_selectedItems.end(); ++it) {
		if (it->dirName == paf::string(slotVis->m_entry.dirName))
			break;
	}

	if (it == self->m_selectedItems.end()) {
		HostBackupItem item;
		item.itemType = slotVis->m_entry.slotType;
		item.contentId = paf::string(slotVis->m_entry.title);
		item.dirName = paf::string(slotVis->m_entry.dirName);
		self->m_selectedItems.push_back(item);
		filelist::CheckBoxStateParam param(paf::IDParam(), false, false, NULL);
		slotVis->SetCheckBoxState(1, param);
	} else {
		paf::vector<HostBackupItem>::iterator nextIt = it;
		++nextIt;
		self->m_selectedItems.erase(it, nextIt);
		filelist::CheckBoxStateParam param(paf::IDParam(), false, false, NULL);
		slotVis->SetCheckBoxState(0, param);
	}

	if (self->m_actionBar != NULL) {
		self->m_actionBar->SetCopyButtonEnabled(self->m_selectedItems.size() != 0);
		self->m_actionBar->m_totalSelectedSize = 0;
	}

	VmcSlotCellSource *src = GetVmcSlotCellSource(self->m_fileList);
	if (src != NULL && self->m_actionBar != NULL) {
		paf::vector<paf::common::SharedPtr<VmcSlotEntry> > entries = src->m_entries;
		if (entries.size() == self->m_selectedItems.size())
			self->m_actionBar->SetSelectAllMode(false);
		else if (!self->m_actionBar->m_selectAllMode)
			self->m_actionBar->SetSelectAllMode(true);
	}
}

void VmcSlotView::OnItemButtonDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				     void *userData)
{
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
	if (widget != NULL && widget->m_parent != NULL) {
		paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(
			widget->m_parent->FindChild(
				paf::IDParam("filelist_widget_common_check_box_body"), 0));
		if (cb != NULL && cb->m_enable && cb->m_active)
			gamedataPlayCommonSE(cb->m_is_checked ? 1 : 0);
	}
	OnCheckBoxDecide(type, handler, event, userData);
}

void VmcSlotView::OnVisualizerCreated(VmcSlotItemVisualizer *vis, void *userData)
{
	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	paf::ui::ListItem *root = vis->GetListItem();

	paf::ui::Widget *btnWidget =
		root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
	if (btnWidget != NULL && btnWidget->IsInherit(paf::ui::Button::TypeName())) {
		btnWidget->AddEventListener(
			0x10000008, new paf::ui::EventCBListener(OnItemButtonDecide, self), true);
		btnWidget->SetHitBox(1, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
				     paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}

	vis->AddChildEventCallback(paf::IDParam("filelist_widget_common_check_box_body"), 0x10000008,
				   OnCheckBoxDecide, self);

	paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(
		root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0));
	if (cb != NULL)
		cb->EnableLongPressTextAutoScroll(500);

	if (vis->IsCheckBoxVisible()) {
		for (paf::vector<HostBackupItem>::iterator it = self->m_selectedItems.begin();
		     it != self->m_selectedItems.end(); ++it) {
			if (it->dirName == paf::string(vis->m_entry.dirName)) {
				filelist::CheckBoxStateParam param(paf::IDParam(), false, false,
								   NULL);
				vis->SetCheckBoxState(1, param);
				break;
			}
		}

		paf::ui::Widget *cbFade =
			root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0);
		if (cbFade != NULL) {
			cbFade->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			paf::Timer *timer = new paf::Timer(200.0f, 0, false);
			cbFade->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
			cbFade->EnableFocusEvent(false);
		}
	}
}

void VmcSlotView::OnActionBarEvent(int32_t eventId, void *userData)
{
	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	self->m_isOperating = false;
	if (self->m_isClosing) {
		gamedataClosePluginPages();
		return;
	}

	switch (eventId) {
	case 1:
		if (self->m_actionBar != NULL) {
			HostImportGroupSelection emptySel;
			self->m_isOperating = true;
			self->m_actionBar->StartVmcCopy(self->m_selectedItems, 0, self->m_dirPath,
							&emptySel);
		}
		break;
	case 2:
	case 4:
	case 6:
		if (self->m_closeCallback != NULL) {
			self->m_closeCallback(self->m_closeCallbackArg);
			self->m_closeCallback = NULL;
			self->m_closeCallbackArg = NULL;
		}
		self->ReloadList(false);
		gamedataFurlPop(g_furlMgr);
		break;
	case 3:
		gamedataShowBusyPage(false);
		gamedataShowBackButton(g_mode, true);
		HostImportGroupView::GetInstance()->Open(
			true,
			reinterpret_cast<HostImportGroupView::SelectCallback>(OnGroupSelected),
			self);
		break;
	case 5:
		if (self->m_actionBar != NULL) {
			if (self->m_actionBar->m_selectAllMode) {
				gamedataPlayCommonSE(0);
				self->SelectAll();
			} else {
				gamedataPlayCommonSE(1);
				self->DeselectAll();
			}
		}
		break;
	case 7:
		gamedataShowBusyPage(false);
		self->m_fileList = NULL;
		if (g_furlMgr != NULL)
			gamedataFurlPop(g_furlMgr);
		break;
	default:
		break;
	}
}

void VmcSlotView::OnBackButton(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
			       void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	if (self->m_actionBar != NULL)
		gamedataShowBackButton(g_mode, true);
	if (g_vmcSlotView != NULL) {
		delete g_vmcSlotView;
		g_vmcSlotView = NULL;
	}
	paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleSavedDataSub)));
	gamedataSetHostPageHeader(title);
}

void VmcSlotView::OnAppInfoTimer(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	if (self != NULL && self->m_appInfoClient.CheckUpdate(true))
		self->ReloadList(false);
}

void VmcSlotView::OnQueryCount(uint32_t count, void *userData)
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	if (self == NULL || self->m_fileList == NULL || count != 0)
		return;

	self->m_fileList->DeleteEventCallback(0x00100008, NULL, NULL);
	paf::ui::Widget *emptyText = self->m_fileList->FindChild(paf::IDParam(kHashEmptyText), 0);
	if (emptyText == NULL) {
		paf::Plugin::TemplateOpenParam openParam;
		g_plugin->TemplateOpen(self->m_fileList, paf::IDParam(kHashEmptyTemplate),
				       openParam);
		emptyText = self->m_fileList->FindChild(paf::IDParam(kHashEmptyText), 0);
	}

	if (emptyText != NULL) {
		paf::IDParam msgId(kHashMsgNoItems);
		if (self->m_category == 9 || self->m_category == 6)
			msgId.SetIDHash(kHashMsgNoItemsSave);
		paf::wstring msg(g_plugin->GetString(msgId));
		emptyText->SetString(msg);
		emptyText->Show(0xFF, NULL, NULL, 0.0f);
	}

	if (self->m_actionBar != NULL)
		self->m_actionBar->SetSelectAllButtonEnabled(false);
}

void VmcSlotView::OnGroupSelected(const void *groupResult, bool selected, void *userData)
{
	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	if (self->m_isClosing)
		return;

	if (selected) {
		if (self->m_actionBar != NULL) {
			self->m_isOperating = true;
			self->m_actionBar->StartVmcCopy(self->m_selectedItems, 1, self->m_dirPath,
							groupResult);
		}
		return;
	}

	paf::wstring titleW;
	paf::common::Utf8ToUtf16(self->m_title, &titleW, 0);
	gamedataSetHostPageHeader(titleW);

	if (self->m_actionBar != NULL) {
		if (g_plugin->PageRoot(paf::IDParam(kHashActionBarPage)) == NULL)
			self->m_actionBar->Open(self->m_category);
		gamedataShowBusyPage(true);
	}

	if (self->m_selectedItems.size() != 0 && self->m_actionBar != NULL)
		self->m_actionBar->SetCopyButtonEnabled(true);

	if (self->m_fileList != NULL) {
		VmcSlotCellSource *src = GetVmcSlotCellSource(self->m_fileList);
		if (src != NULL && self->m_actionBar != NULL) {
			paf::vector<paf::common::SharedPtr<VmcSlotEntry> > entries = src->m_entries;
			if (entries.size() == self->m_selectedItems.size())
				self->m_actionBar->SetSelectAllMode(false);
			else if (!self->m_actionBar->m_selectAllMode)
				self->m_actionBar->SetSelectAllMode(true);
			self->m_actionBar->SetSelectAllButtonEnabled(true);
		}
	}

	gamedataShowBackButton(g_mode, false);
}

void VmcSlotView::OnListGenerated(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				  void *userData)
{
	(void)type;
	(void)event;
	if (handler == NULL)
		return;

	paf::ui::ListView *listView = static_cast<paf::ui::ListView *>(handler);
	listView->DeleteEventCallback(0x00100008, NULL, NULL);
	if (listView->GetGeneratedNum() <= 0 || userData == NULL)
		return;

	VmcSlotView *self = static_cast<VmcSlotView *>(userData);
	gamedataShowBackButton(g_mode, false);
	if (self->m_actionBar == NULL)
		self->m_actionBar = new HostExportActionBar(OnActionBarEvent, self);

	if (self->m_actionBar != NULL) {
		if (g_plugin->PageRoot(paf::IDParam(kHashActionBarPage)) == NULL)
			self->m_actionBar->Open(self->m_category);
		gamedataShowBusyPage(true);
		self->m_actionBar->SetSelectAllButtonEnabled(true);
	}

	paf::ui::Widget *emptyText = listView->FindChild(paf::IDParam(kHashEmptyText), 0);
	if (emptyText != NULL)
		emptyText->Hide(0.0f, 0.0f);
	listView->SetFocusRootState(0);
}

VmcSlotView::~VmcSlotView()
{
	if (m_cellSource != NULL)
		m_cellSource->SetCountCallback(NULL, NULL);
	if (m_detailDialog != NULL) {
		delete m_detailDialog;
		m_detailDialog = NULL;
	}
	if (m_actionBar != NULL) {
		delete m_actionBar;
		m_actionBar = NULL;
	}
}
