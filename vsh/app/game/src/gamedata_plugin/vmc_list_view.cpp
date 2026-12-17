#include "vmc_views.h"

#include <string.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <livespace_db/lsdb_keys.h>

void gamedataSetHostPageHeader(const paf::wstring &title);
void gamedataSetFocusBackButton(void);
void gamedataHideHostStatusBar(paf::ui::Widget *widget);
void gamedataPlayCommonSE(int32_t seId);
bool gamedataIsHostTransferMode(void);
bool gamedataIsHostUsbMode(void);
paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);

static const uint32_t kHashPageContainer = 0xB590A21Fu;
static const uint32_t kHashHeaderPage = 0x0BC6169Bu;
static const uint32_t kHashHeaderText = 0x234D29A9u;
static const uint32_t kHashPickerBgTex = 0xE9113433u;
static const uint32_t kHashPickerTemplate = 0xEBEDA25Bu;
static const uint32_t kHashPickerTitleBg = 0xC495053Bu;
static const uint32_t kHashPickerTitleText = 0x8E5B8E75u;
static const uint32_t kHashBackButtonPage = 0x5FC861D1u;
static const uint32_t kHashBackButtonWidget = 0xA5E6544Eu;
static const uint32_t kHashEmptyText = 0x4C2F26ADu;
static const uint32_t kHashEmptyTemplate = 0x6AB22A04u;
static const uint32_t kHashTitleSavedDataSub = 0x194EE2E4u;
static const uint32_t kHashTitleTransfer = 0x0AD0C22Fu;
static const uint32_t kHashTitleUsb = 0x7D7F3541u;
static const uint32_t kHashTitleWifi = 0x4BD8435Au;
static const uint32_t kHashMsgNoItemsPicker = 0x68FC8DA9u;
static const uint32_t kHashMsgNoItems = 0x86A8C1ABu;

VmcListView *g_vmcListView = NULL;

static inline VmcCellSource *GetVmcCellSource(paf::ui::FileList *fileList)
{
	paf::intrusive_ptr<paf::ui::filelist::CellSource> src = fileList->GetCellSource(0);
	if (src.get() != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::CellSource> chk = fileList->GetCellSource(0);
		if (chk->IsInherit(VmcCellSource::TypeName())) {
			paf::intrusive_ptr<paf::ui::filelist::CellSource> ret =
				fileList->GetCellSource(0);
			return static_cast<VmcCellSource *>(ret.get());
		}
	}
	return NULL;
}

VmcListView *VmcListView::GetInstance()
{
	if (g_vmcListView == NULL)
		g_vmcListView = new VmcListView();
	return g_vmcListView;
}

void VmcListView::ReloadList()
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	paf::ui::Widget *root = g_furlMgr->page;
	if (root == NULL)
		return;

	paf::ui::Widget *child = root->FindChild(paf::IDParam(m_widgetName.c_str()), 0);
	if (child == NULL)
		return;

	VmcCellSource *src = GetVmcCellSource(m_fileList);
	if (src != NULL)
		src->StartQuery(0);
}

void VmcListView::OnSlotViewClosed(void *userData)
{
	VmcListView *self = static_cast<VmcListView *>(userData);
	if (self != NULL)
		self->ReloadList();
}

void VmcListView::Open(bool pickerMode, SelectCallback cb, void *userData)
{
	GameDataFurlManager *furl = g_furlMgr;
	m_selectCallback = cb;
	m_isPickerMode = pickerMode;
	m_selectCallbackArg = userData;

	paf::ui::Widget *parentWidget =
		furl->page->FindChild(paf::IDParam(kHashPageContainer), 0);
	paf::math::v4 listPos(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 listSize(960.0f, 448.0f, 0.0f, 0.0f);
	int32_t anchorY = 2;

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());

	paf::ui::Widget *pickerPlane = NULL;
	if (pickerMode) {
		paf::wstring headerTitle;
		paf::ui::Widget *headerPage = g_plugin->PageRoot(paf::IDParam(kHashHeaderPage));
		if (headerPage != NULL) {
			paf::ui::Widget *headerText =
				headerPage->FindChild(paf::IDParam(kHashHeaderText), 0);
			if (headerText != NULL)
				headerText->GetString(headerTitle);
		}

		paf::string planeIdStr = gamedataFurlMakeListId(furl);
		paf::IDParam planeId(planeIdStr);
		paf::IDParam styleId;
		pickerPlane = g_plugin->CreateWidget(furl->page, "plane", planeId, styleId);
		if (pickerPlane != NULL) {
			pickerPlane->SetSize(paf::math::v4(960.0f, 544.0f, 0.0f, 0.0f), NULL,
					     0x10004, 0, 0.0f, NULL, NULL);
			paf::intrusive_ptr<paf::graph::Surface> bgTex =
				g_plugin->GetTexture(paf::IDParam(kHashPickerBgTex));
			pickerPlane->SetTexture(bgTex);

			parentWidget = pickerPlane;
			anchorY = 0;
			listPos = paf::math::v4(0.0f, 176.0f, 0.0f, 0.0f);
			listSize = paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f);

			paf::Plugin::TemplateOpenParam openParam;
			furl->plugin->TemplateOpen(pickerPlane, paf::IDParam(kHashPickerTemplate),
						   openParam);

			paf::ui::Widget *titleBg =
				pickerPlane->FindChild(paf::IDParam(kHashPickerTitleBg), 0);
			if (titleBg != NULL) {
				if (headerTitle.size() != 0)
					titleBg->Show(0xFF, NULL, NULL, 0.0f);
				else
					titleBg->Hide(0.0f, 0.0f);
			}

			paf::ui::Widget *titleText =
				pickerPlane->FindChild(paf::IDParam(kHashPickerTitleText), 0);
			if (titleText != NULL) {
				if (headerTitle.size() != 0) {
					titleText->SetString(headerTitle);
					titleText->Show(0xFF, NULL, NULL, 0.0f);
				} else {
					titleText->Hide(0.0f, 0.0f);
				}
			}
		}
	} else {
		paf::wstring title(furl->plugin->GetString(paf::IDParam(kHashTitleSavedDataSub)));
		gamedataSetHostPageHeader(title);
	}

	VmcItemVisualizerFactoryParam facParam(furl->plugin, OnVisualizerCreated, this);
	paf::common::SharedPtr<VmcVisualizerFactoryBase> factory(
		new VmcItemVisualizerFactory(facParam));

	paf::intrusive_ptr<VmcCellSource> cellSource(
		new VmcCellSource(factory, paf::string("ux0:pspemu/PSP/SAVEDATA"), paf::string()));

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

	m_widgetName = gamedataFurlMakeListId(furl);
	paf::IDParam listId(m_widgetName);
	paf::IDParam styleId;
	m_fileList = static_cast<paf::ui::FileList *>(
		furl->plugin->CreateWidget(parentWidget, "file_list", listId, styleId));

	m_fileList->SetAlign(0, 2, 0, NULL);
	m_fileList->SetAnchor(0, anchorY, 0, NULL);
	m_fileList->SetSize(listSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	m_fileList->SetPos(listPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	m_fileList->SetGenerateMargin(paf::math::v2(150.0f, 150.0f));
	m_fileList->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL,
			     NULL);
	m_fileList->SetVerticalBarMargin(paf::math::v4(9.0f, 9.0f, 9.0f, 0.0f));

	m_fileList->AddEventListener(0x00100002, new paf::ui::EventCBListener(OnBackButton, this),
				     false);
	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSegSource(segSource.get());
	m_fileList->SetSegmentSource(baseSegSource);

	if (pickerPlane != NULL)
		gamedataFurlSetTitleWidget(furl, pickerPlane);
	else
		gamedataFurlSetTitleWidget(furl, m_fileList);

	paf::ui::Widget *backPage = g_plugin->PageRoot(paf::IDParam(kHashBackButtonPage));
	if (backPage != NULL) {
		paf::ui::Widget *backBtn =
			backPage->FindChild(paf::IDParam(kHashBackButtonWidget), 0);
		if (backBtn != NULL) {
			backBtn->SetFocusDirectionWidget(3, m_fileList);
			m_fileList->SetFocusDirectionWidget(2, backBtn);
		}
	}
}

void gamedataEnqueueShowFreeSpaceJob(void);

void VmcListView::ReloadAndNotify()
{
	ReloadList();
	gamedataEnqueueShowFreeSpaceJob();
}

void VmcListView::OnItemButtonDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
				     void *userData)
{
	(void)type;
	(void)event;
	VmcListView *self = static_cast<VmcListView *>(userData);
	paf::ui::ListItem *listItem =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	gamedataPlayCommonSE(0);

	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(listItem);
	VmcItemVisualizer *vmcVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(VmcItemVisualizer::TypeName()))
		vmcVis = static_cast<VmcItemVisualizer *>(vis.get());

	if (self->m_isPickerMode) {
		if (self->m_selectCallback != NULL)
			self->m_selectCallback(vmcVis->m_fullPath.c_str(), true,
					       self->m_selectCallbackArg);
	} else {
		VmcSlotView *slotView = VmcSlotView::GetInstance();
		slotView->Open(vmcVis->m_detail.title, vmcVis->m_fullPath.c_str());
		slotView->m_closeCallbackArg = self;
		slotView->m_closeCallback = OnSlotViewClosed;
	}
}

void VmcListView::OnVisualizerCreated(VmcItemVisualizer *vis, void *userData)
{
	paf::ui::ListItem *root = vis->GetListItem();
	paf::ui::Widget *btnWidget =
		root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
	if (btnWidget != NULL && btnWidget->IsInherit(paf::ui::Button::TypeName())) {
		btnWidget->AddEventListener(
			0x10000008, new paf::ui::EventCBListener(OnItemButtonDecide, userData),
			true);
		btnWidget->SetHitBox(1, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
				     paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

void VmcListView::OnBackButton(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event,
			       void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	VmcListView *self = static_cast<VmcListView *>(userData);
	if (g_isRunning) {
		if (self->m_hasBackHandler)
			gamedataHideHostStatusBar(NULL);
		if (self->m_isPickerMode) {
			if (self->m_selectCallback != NULL)
				self->m_selectCallback(NULL, false, self->m_selectCallbackArg);
		} else if (gamedataIsHostTransferMode()) {
			paf::wstring title(
				g_plugin->GetString(paf::IDParam(kHashTitleTransfer)));
			gamedataSetHostPageHeader(title);
		} else if (gamedataIsHostUsbMode()) {
			paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleUsb)));
			gamedataSetHostPageHeader(title);
		} else {
			paf::wstring title(g_plugin->GetString(paf::IDParam(kHashTitleWifi)));
			gamedataSetHostPageHeader(title);
		}
	}

	if (g_vmcListView != NULL) {
		delete g_vmcListView;
		g_vmcListView = NULL;
	}
}

void VmcListView::OnQueryCount(uint32_t count, void *userData)
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	VmcListView *self = static_cast<VmcListView *>(userData);
	if (self == NULL)
		return;

	paf::ui::Widget *root = g_furlMgr->page;
	if (root == NULL)
		return;

	if (root->FindChild(paf::IDParam(self->m_widgetName.c_str()), 0) == NULL || count != 0)
		return;

	paf::ui::Widget *emptyText = self->m_fileList->FindChild(paf::IDParam(kHashEmptyText), 0);
	if (emptyText == NULL) {
		paf::Plugin::TemplateOpenParam openParam;
		g_plugin->TemplateOpen(self->m_fileList, paf::IDParam(kHashEmptyTemplate),
				       openParam);
		emptyText = self->m_fileList->FindChild(paf::IDParam(kHashEmptyText), 0);
	}

	if (emptyText != NULL) {
		if (self->m_isPickerMode) {
			paf::wstring msg(
				g_plugin->GetString(paf::IDParam(kHashMsgNoItemsPicker)));
			emptyText->SetString(msg);
		} else {
			paf::wstring msg(g_plugin->GetString(paf::IDParam(kHashMsgNoItems)));
			emptyText->SetString(msg);
		}
		emptyText->Show(0xFF, NULL, NULL, 0.0f);
	}
	gamedataSetFocusBackButton();
}

VmcListView::~VmcListView()
{
	if (m_cellSource != NULL)
		m_cellSource->SetCountCallback(NULL, NULL);
}
