#include "vmc_views.h"

#include <string.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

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
static const uint32_t kHashPickerBgTransfer = 0xAA4DB08Du;
static const uint32_t kHashPickerBgUsb = 0x32DB6CE4u;
static const uint32_t kHashPickerBgWifi = 0xE31456EEu;
static const uint32_t kHashPickerTemplate = 0xF92C7C7Cu;
static const uint32_t kHashPickerTitleBg = 0xC495053Bu;
static const uint32_t kHashPickerTitleText = 0x8E5B8E75u;
static const uint32_t kHashPickerDividerTex = 0xF855A208u;
static const uint32_t kHashBackButtonPage = 0x5FC861D1u;
static const uint32_t kHashBackButtonWidget = 0xA5E6544Eu;
static const uint32_t kHashEmptyText = 0x4C2F26ADu;
static const uint32_t kHashEmptyTemplate = 0x6AB22A04u;
static const uint32_t kHashTitleSavedDataSub = 0x194EE2E4u;
static const uint32_t kHashTitleHostMenu = 0xD1B68A06u;
static const uint32_t kHashMsgWait = 0x632B6733u;
static const uint32_t kHashMsgNoItemsPicker = 0x543C30AFu;
static const uint32_t kHashMsgNoItems = 0x86A8C1ABu;
static const uint32_t kHashMsgErrorGeneral = 0xC51AA4A4u;
static const uint32_t kHashMsgError540017 = 0x59D5975Fu;
static const uint32_t kHashMsgError540018 = 0xADAF0EBAu;
static const uint32_t kHashMsgError540019 = 0xCFA85A67u;

HostImportGroupView *g_hostImportGroupView = NULL;

static inline HostImportCellSource *GetHostImportCellSource(paf::ui::FileList *fileList)
{
	paf::intrusive_ptr<paf::ui::filelist::CellSource> src = fileList->GetCellSource(0);
	if (src.get() != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::CellSource> chk = fileList->GetCellSource(0);
		if (chk->IsInherit(HostImportCellSource::TypeName())) {
			paf::intrusive_ptr<paf::ui::filelist::CellSource> ret =
				fileList->GetCellSource(0);
			return static_cast<HostImportCellSource *>(ret.get());
		}
	}
	return NULL;
}

HostImportGroupView *HostImportGroupView::GetInstance()
{
	if (g_hostImportGroupView == NULL)
		g_hostImportGroupView = new HostImportGroupView();
	return g_hostImportGroupView;
}

void HostImportGroupView::Open(bool pickerMode, SelectCallback cb, void *userData)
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
			if (gamedataIsHostTransferMode()) {
				paf::intrusive_ptr<paf::graph::Surface> bgTex =
					g_plugin->GetTexture(paf::IDParam(kHashPickerBgTransfer));
				pickerPlane->SetTexture(bgTex);
			} else if (gamedataIsHostUsbMode()) {
				paf::intrusive_ptr<paf::graph::Surface> bgTex =
					g_plugin->GetTexture(paf::IDParam(kHashPickerBgUsb));
				pickerPlane->SetTexture(bgTex);
			} else {
				paf::intrusive_ptr<paf::graph::Surface> bgTex =
					g_plugin->GetTexture(paf::IDParam(kHashPickerBgWifi));
				pickerPlane->SetTexture(bgTex);
			}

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

			paf::string divIdStr = gamedataFurlMakeListId(furl);
			paf::IDParam divId(divIdStr);
			paf::IDParam divStyle;
			paf::ui::Widget *divPlane =
				g_plugin->CreateWidget(pickerPlane, "plane", divId, divStyle);
			if (divPlane != NULL) {
				divPlane->SetSize(paf::math::v4(960.0f, 4.0f, 0.0f, 0.0f), NULL,
						  0x10004, 0, 0.0f, NULL, NULL);
				divPlane->SetPos(paf::math::v4(0.0f, 178.0f, 0.0f, 0.0f), NULL,
						 0x10000, 0, 0.0f, NULL, NULL);
				paf::intrusive_ptr<paf::graph::Surface> divTex =
					g_plugin->GetTexture(paf::IDParam(kHashPickerDividerTex));
				divPlane->SetTexture(divTex);
			}
		}
	} else {
		paf::wstring title(furl->plugin->GetString(paf::IDParam(kHashTitleSavedDataSub)));
		gamedataSetHostPageHeader(title);
	}

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());

	HostImportItemVisualizerFactoryParam facParam(furl->plugin, 8, true, OnVisualizerCreated,
						      this);
	facParam.checkBoxMode = 0;
	paf::common::SharedPtr<HostImportVisualizerFactoryBase> factory(
		new HostImportItemVisualizerFactory(facParam));

	paf::intrusive_ptr<HostImportCellSource> cellSource(
		new HostImportCellSource(factory, 8, paf::string("/GAME"), 17, 0));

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
	cellSource->SetQueryCallback(OnQueryComplete, this);

	paf::wstring waitMsg(g_plugin->GetString(paf::IDParam(kHashMsgWait)));
	paf::wstring emptyTitle;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, waitMsg,
						 &SceCommonGuiDialog_F8B2D7E1,
						 OnWaitDialogEvent, this);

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

void HostImportGroupView::ReloadList(bool forceReload)
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	if (!forceReload)
		return;

	paf::ui::Widget *root = g_furlMgr->page;
	if (root == NULL)
		return;

	if (root->FindChild(paf::IDParam(m_widgetName.c_str()), 0) == NULL)
		return;

	HostImportCellSource *src = GetHostImportCellSource(m_fileList);
	if (src != NULL)
		src->Query(false);
}

void gamedataEnqueueShowFreeSpaceJob(void);

void HostImportGroupView::NotifyHostCategory()
{
	gamedataEnqueueShowFreeSpaceJob();
}

void HostImportGroupView::ShowErrorDialog(int32_t errorCode)
{
	paf::IDParam msgId;
	if (errorCode == (int32_t)0x80540017) {
		msgId.SetIDHash(kHashMsgError540017);
	} else if (errorCode == (int32_t)0x80540018) {
		msgId.SetIDHash(kHashMsgError540018);
	} else if (errorCode == (int32_t)0x80540019) {
		msgId.SetIDHash(kHashMsgError540019);
	} else {
		msgId.SetIDHash(kHashMsgErrorGeneral);
		CommonGuiMessageDialogParam param;
		param.resourcePlugin = g_plugin;
		param.type = 2;
		param.cancelButton = 0;
		param.defaultButton = 1;
		param.type = errorCode;
		param.message = g_plugin->GetString(msgId);
		m_dialogId = SceCommonGuiDialog_20B141F1(&param);
		return;
	}

	paf::wstring msg(g_plugin->GetString(msgId));
	paf::wstring emptyTitle;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, msg,
						 &SceCommonGuiDialog_AF75CA6D,
						 OnErrorDialogButton, this);
}

void HostImportGroupView::OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	HostImportGroupView *self = static_cast<HostImportGroupView *>(userData);
	paf::ui::ListItem *listItem =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	gamedataPlayCommonSE(0);

	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(listItem);
	HostImportItemVisualizer *impVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(HostImportItemVisualizer::TypeName()))
		impVis = static_cast<HostImportItemVisualizer *>(vis.get());

	if (self->m_isPickerMode) {
		if (self->m_selectCallback != NULL) {
			HostImportGroupSelection sel;
			sel.objectHandle = impVis->m_entry.itemId;
			sel.size = impVis->m_entry.size;
			self->m_selectCallback(&sel, true, self->m_selectCallbackArg);
		}
	} else {
		HostImportView *importView = HostImportView::GetInstance();
		importView->SetupList(9, impVis->m_entry.itemId, 0, impVis->m_detail.title);
		importView->m_onCompleteArg = self;
		importView->m_onCompleteCallback = OnImportViewClosed;
	}
}

void HostImportGroupView::OnVisualizerCreated(HostImportItemVisualizer *vis, void *userData)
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

void HostImportGroupView::OnBackButton(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	HostImportGroupView *self = static_cast<HostImportGroupView *>(userData);
	if (g_isRunning) {
		if (self->m_hasBackHandler)
			gamedataHideHostStatusBar(NULL);
		if (self->m_isPickerMode) {
			if (self->m_selectCallback != NULL) {
				HostImportGroupSelection emptySel;
				self->m_selectCallback(&emptySel, false,
						       self->m_selectCallbackArg);
			}
		} else {
			paf::wstring title(
				g_plugin->GetString(paf::IDParam(kHashTitleHostMenu)));
			gamedataSetHostPageHeader(title);
		}
	}

	if (g_hostImportGroupView != NULL) {
		if (g_hostImportGroupView->m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(g_hostImportGroupView->m_dialogId);
			g_hostImportGroupView->m_dialogId = -1;
		}
		if (g_hostImportGroupView != NULL)
			delete g_hostImportGroupView;
		g_hostImportGroupView = NULL;
	}
}

void HostImportGroupView::OnImportViewClosed(void *userData)
{
	HostImportGroupView *self = static_cast<HostImportGroupView *>(userData);
	if (self != NULL)
		self->ReloadList(true);
}

void HostImportGroupView::OnQueryComplete(int32_t result, uint32_t count, void *userData)
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	HostImportGroupView *self = static_cast<HostImportGroupView *>(userData);
	if (self == NULL)
		return;

	paf::ui::Widget *root = g_furlMgr->page;
	if (root == NULL)
		return;

	if (root->FindChild(paf::IDParam(self->m_widgetName.c_str()), 0) == NULL)
		return;

	if (self->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_dialogId);
		self->m_dialogId = -1;
	}

	if (result < 0)
		self->ShowErrorDialog(result);

	if (count != 0)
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

void HostImportGroupView::OnErrorDialogButton(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;
	HostImportGroupView *self = static_cast<HostImportGroupView *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	self->m_dialogId = -1;
}

void HostImportGroupView::OnWaitDialogEvent(int32_t dialogId, int32_t button, void *userData)
{
	(void)dialogId;
	(void)userData;
	if (button == 3 && g_furlMgr != NULL)
		gamedataFurlPop(g_furlMgr);
}

HostImportGroupView::~HostImportGroupView()
{
	if (m_cellSource != NULL)
		m_cellSource->SetQueryCallback(NULL, NULL);
}
