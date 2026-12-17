#include "host_import_view.h"

#include <string.h>
#include <common/string_util.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_list_view.h>
#include <widget/w_scroll_view_base.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

/* External plugin helpers (gamedata_util.cpp / gamedata_host.cpp / gamedata_furl.cpp) */
void gamedataSetHostPageHeader(const paf::wstring &title);
void gamedataShowBackButton(int32_t mode, bool show);
void gamedataSetFocusBackButton(void);
void gamedataShowBusyPage(bool show);
void gamedataHideHostStatusBar(paf::ui::Widget *widget);
void gamedataPlayCommonSE(int32_t seId);
bool gamedataIsHostTransferMode(void);
bool gamedataIsHostUsbMode(void);
paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);
int32_t gamedataAppInfoCheckUpdate(AppInfoSClientG *client, bool flag);

/* Sub-confirm controller for category 9 (PS1/PSP memory card confirm, Wave 5+) */
class VmcListView {
public:
	typedef void (*SelectCallback)(const char *destPath, bool confirmed, void *userData);
	static VmcListView *GetInstance();
	void Open(bool pickerMode, SelectCallback cb, void *userData);
};

/* Widget / string resource ID hashes */
static const uint32_t kHashPageContainer     = 0xB590A21Fu;
static const uint32_t kHashInfoButton        = 0x274A95B7u;
static const uint32_t kHashEmptyText         = 0x4C2F26ADu;
static const uint32_t kHashEmptyTemplate     = 0x420670B2u;
static const uint32_t kHashActionBarPage     = 0xEF5A9EA5u;
static const uint32_t kHashMsgWait           = 0x632B6733u;
static const uint32_t kHashMsgNoItems        = 0x86A8C1ABu;
static const uint32_t kHashMsgNoItemsSave    = 0x6C015092u;
static const uint32_t kHashMsgErrorGeneral   = 0xC51AA4A4u;
static const uint32_t kHashMsgError540017    = 0x59D5975Fu;
static const uint32_t kHashMsgError540018    = 0xADAF0EBAu;
static const uint32_t kHashMsgError540019    = 0xCFA85A67u;

static const uint32_t kHashTitleVitaCopy     = 0xA67B438Cu;
static const uint32_t kHashTitlePs3Copy      = 0x45FC6EF9u;
static const uint32_t kHashTitleVitaApps     = 0x727A2558u;
static const uint32_t kHashTitlePspApps      = 0x104C1034u;
static const uint32_t kHashTitlePs1Apps      = 0x91F7CB28u;
static const uint32_t kHashTitleSavedData    = 0xDD8CE5E8u;
static const uint32_t kHashTitleSavedDataSub = 0x194EE2E4u;
static const uint32_t kHashTitlePsmApps      = 0xA1BABE73u;
static const uint32_t kHashTitleHostMenu     = 0xD1B68A06u;
static const uint32_t kHashTitleUsbDefault   = 0x99118D6Fu;
static const uint32_t kHashTitleWifiDefault  = 0x3AB23104u;

HostImportView *g_hostImportView = NULL;

static inline HostImportCellSource *GetHostImportCellSource(paf::ui::FileList *fileList)
{
	paf::intrusive_ptr<paf::ui::filelist::CellSource> src = fileList->GetCellSource(0);
	if (src.get() != NULL) {
		paf::intrusive_ptr<paf::ui::filelist::CellSource> chk =
			fileList->GetCellSource(0);
		if (chk->IsInherit(HostImportCellSource::TypeName())) {
			paf::intrusive_ptr<paf::ui::filelist::CellSource> ret =
				fileList->GetCellSource(0);
			return static_cast<HostImportCellSource *>(ret.get());
		}
	}
	return NULL;
}

/* 0x8100F460 */
__attribute__((noinline)) HostImportView::HostImportView()
	: m_fileList(NULL),
	  m_detailDialog(NULL),
	  m_actionBar(NULL),
	  m_hasPendingReload(false),
	  m_cellSource(NULL),
	  m_isClosing(false),
	  m_isOperating(false),
	  m_isSubMode(false),
	  m_dialogId(-1),
	  m_hasFreeSpace(false),
	  m_onCompleteCallback(NULL),
	  m_onCompleteArg(NULL)
{
}

/* 0x8100F4B6 */
HostImportView *HostImportView::GetInstance()
{
	if (g_hostImportView == NULL)
		g_hostImportView = new HostImportView();
	return g_hostImportView;
}

/* 0x8100F4E6 */
paf::vector<paf::common::SharedPtr<HostImportItemEntry> > HostImportView::GetCurrentItems()
{
	paf::vector<paf::common::SharedPtr<HostImportItemEntry> > empty;
	if (g_hostImportView == NULL)
		return empty;

	HostImportCellSource *src = GetHostImportCellSource(g_hostImportView->m_fileList);
	if (src != NULL)
		return src->m_items;
	return empty;
}

/* 0x8100F5B2 */
void HostImportView::SetupList(int32_t category, int32_t hostCategory, uint32_t parentHandle,
			       const char *dirPath)
{
	GameDataFurlManager *furl = g_furlMgr;
	m_selectedItems.clear();
	m_category = category;

	if (dirPath != NULL)
		m_dirPath = paf::string(dirPath);

	m_appInfoClient.Initialize();

	switch (category) {
	case 4:
		if (gamedataIsHostTransferMode())
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleVitaCopy))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleVitaApps))));
		break;
	case 5:
		if (gamedataIsHostTransferMode())
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleVitaCopy))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePspApps))));
		break;
	case 6:
		gamedataSetHostPageHeader(
			paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleSavedData))));
		break;
	case 7:
		if (gamedataIsHostTransferMode())
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleVitaCopy))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePs1Apps))));
		m_isSubMode = true;
		break;
	case 9:
		if (gamedataIsHostTransferMode()) {
			paf::string dirCopy(m_dirPath.c_str());
			paf::wstring wTitle;
			paf::common::Utf8ToUtf16(dirCopy, &wTitle, 0);
			gamedataSetHostPageHeader(wTitle);
		} else {
			m_category = 6;
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleSavedDataSub))));
		}
		m_isSubMode = true;
		break;
	case 10:
		if (gamedataIsHostTransferMode())
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleVitaCopy))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePsmApps))));
		break;
	case 13:
		if (gamedataIsHostTransferMode())
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePs3Copy))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitleVitaApps))));
		break;
	case 14:
		if (gamedataIsHostTransferMode())
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePs3Copy))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePspApps))));
		break;
	case 15:
		if (gamedataIsHostTransferMode())
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePs3Copy))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(furl->plugin->GetString(paf::IDParam(kHashTitlePs1Apps))));
		m_category = 14;
		m_isSubMode = true;
		break;
	default:
		break;
	}

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());

	HostImportItemVisualizerFactoryParam factoryParam(
		furl->plugin, m_category, m_isSubMode, OnVisualizerCreated, this);
	paf::common::SharedPtr<HostImportVisualizerFactoryBase> factory(
		new HostImportItemVisualizerFactory(factoryParam));

	paf::intrusive_ptr<HostImportCellSource> cellSource(
		new HostImportCellSource(factory, category, paf::string("/GAME"),
					 hostCategory, parentHandle));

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
	m_cellSource->SetQueryCallback(OnQueryComplete, this);

	paf::wstring waitText(g_plugin->GetString(paf::IDParam(kHashMsgWait)));
	paf::wstring emptyTitle;
	m_dialogId = SceCommonGuiDialog_6CE14F66(g_plugin, emptyTitle, waitText,
						 &SceCommonGuiDialog_F8B2D7E1,
						 OnWaitDialogEvent, this);

	paf::ui::Widget *container =
		furl->page->FindChild(paf::IDParam(kHashPageContainer), 0);
	paf::string listIdStr = gamedataFurlMakeListId(furl);
	paf::IDParam listId(listIdStr);
	paf::IDParam styleId;
	m_fileList = static_cast<paf::ui::FileList *>(
		furl->plugin->CreateWidget(container, "file_list", listId, styleId));

	m_fileList->SetAlign(0, 2, 0, NULL);
	m_fileList->SetAnchor(0, 2, 0, NULL);

	paf::math::v4 listSize(960.0f, 384.0f, 0.0f, 0.0f);
	m_fileList->SetSize(listSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	paf::math::v4 listPos(0.0f, 0.0f, 0.0f, 0.0f);
	m_fileList->SetPos(listPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	paf::math::v2 genMargin(150.0f, 150.0f);
	m_fileList->SetGenerateMargin(genMargin);

	paf::math::v4 listColor(1.0f, 1.0f, 1.0f, 0.0f);
	m_fileList->SetColor(listColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);

	paf::math::v4 barMargin(9.0f, 9.0f, 9.0f, 0.0f);
	m_fileList->SetVerticalBarMargin(barMargin);

	m_fileList->AddEventListener(0x00100008,
				     new paf::ui::EventCBListener(OnListGenerated, this), false);
	m_fileList->AddEventListener(0x00100002,
				     new paf::ui::EventCBListener(OnBackButton, this), false);
	m_fileList->SetTimerListener(0x02000001, 1000.0f,
				     new paf::ui::EventCBListener(OnAppInfoTimer, this));

	m_fileList->SetScrollType(static_cast<paf::ui::ListView::ScrollType>(0));

	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSegSource(segSource.get());
	m_fileList->SetSegmentSource(baseSegSource);

	gamedataFurlSetTitleWidget(furl, m_fileList);
}

/* 0x810108B8 */
void HostImportView::DeselectAll()
{
	if (m_fileList->GetCellNum(0) == 0)
		return;

	m_selectedItems.clear();

	for (uint32_t i = 0; i < (uint32_t)m_fileList->GetCellNum(0); ++i) {
		paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
		if (item != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			HostImportItemVisualizer *importVis = NULL;
			if (vis.get() != NULL &&
			    vis->IsInherit(HostImportItemVisualizer::TypeName())) {
				importVis = static_cast<HostImportItemVisualizer *>(vis.get());
			}
			filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
			importVis->SetCheckBoxState(0, cbParam);
		}
	}

	if (m_actionBar != NULL) {
		m_actionBar->SetCopyButtonEnabled(false);
		m_actionBar->SetSelectAllMode(true);
	}
}

/* 0x810109F2 */
void HostImportView::ReloadList(bool reloadSource, bool addGenListener)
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
		m_fileList->AddEventListener(
			0x00100008,
			new paf::ui::EventCBListener(OnListGenerated, this), false);
	}

	DeselectAll();
	gamedataPreloadModeTextures(m_category);

	if (reloadSource) {
		if ((m_category == 13 || m_category == 14 || m_category == 15) && !addGenListener) {
			paf::wstring waitText(g_plugin->GetString(paf::IDParam(kHashMsgWait)));
			paf::wstring emptyTitle;
			m_dialogId = SceCommonGuiDialog_6CE14F66(
				g_plugin, emptyTitle, waitText,
				&SceCommonGuiDialog_2A68B4A4, NULL, this);
		}

		HostImportCellSource *src = GetHostImportCellSource(m_fileList);
		if (src != NULL)
			src->Query(false);

		if (m_detailDialog != NULL)
			gamedataFurlPop(g_furlMgr);
	}
}

/* 0x81010C2A */
void HostImportView::RequestClose()
{
	m_isClosing = true;
	if (m_detailDialog != NULL)
		gamedataFurlPop(g_furlMgr);

	if (m_actionBar != NULL && m_isOperating)
		m_actionBar->CancelImport();
	else
		gamedataClosePluginPages();
}

/* 0x81010C5C */
void HostImportView::OnDummyCallback()
{
}

/* 0x81010C5E */
void HostImportView::SelectAll()
{
	if (m_fileList->GetCellNum(0) == 0)
		return;

	m_selectedItems.clear();

	HostImportCellSource *src = GetHostImportCellSource(m_fileList);
	if (src != NULL) {
		paf::vector<paf::common::SharedPtr<HostImportItemEntry> > items = src->m_items;
		for (paf::vector<paf::common::SharedPtr<HostImportItemEntry> >::iterator it =
			     items.begin();
		     it != items.end(); ++it) {
			HostImportItemEntry *entry = it->get();
			HostImportSelectedItem sel;
			sel.itemId = entry->itemId;
			sel.contentId = entry->contentId;
			sel.dateStr = entry->dateStr;
			sel.itemType = entry->itemType;
			sel.objectHandle = entry->objectHandle;
			sel.size = entry->size;
			if (m_category == 9)
				sel.subtitle = entry->subtitle;
			m_selectedItems.push_back(sel);
		}
	}

	for (uint32_t i = 0; i < (uint32_t)m_fileList->GetCellNum(0); ++i) {
		paf::ui::ListItem *item = m_fileList->GetListItem(0, i);
		if (item != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			HostImportItemVisualizer *importVis = NULL;
			if (vis.get() != NULL &&
			    vis->IsInherit(HostImportItemVisualizer::TypeName())) {
				importVis = static_cast<HostImportItemVisualizer *>(vis.get());
			}
			filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
			importVis->SetCheckBoxState(1, cbParam);
		}
	}

	if (m_actionBar != NULL) {
		m_actionBar->SetCopyButtonEnabled(true);
		m_actionBar->SetSelectAllMode(false);
	}
}

/* 0x81010EC2 */
void HostImportView::ShowErrorDialog(int32_t errorCode)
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

/* 0x81011108 */
void HostImportView::OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;

	HostImportView *self = static_cast<HostImportView *>(userData);
	paf::ui::ListItem *listItem =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(listItem);
	HostImportItemVisualizer *importVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(HostImportItemVisualizer::TypeName()))
		importVis = static_cast<HostImportItemVisualizer *>(vis.get());

	paf::vector<HostImportSelectedItem>::iterator it = self->m_selectedItems.begin();
	for (; it != self->m_selectedItems.end(); ++it) {
		if (it->itemId == importVis->m_entry.itemId)
			break;
	}

	if (it == self->m_selectedItems.end()) {
		HostImportSelectedItem sel;
		sel.itemId = importVis->m_entry.itemId;
		sel.contentId = importVis->m_entry.contentId;
		sel.dateStr = importVis->m_entry.dateStr;
		sel.itemType = importVis->m_entry.itemType;
		sel.objectHandle = importVis->m_entry.objectHandle;
		sel.size = importVis->m_entry.size;
		if (self->m_category == 9)
			sel.subtitle = importVis->m_entry.subtitle;
		self->m_selectedItems.push_back(sel);

		filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
		importVis->SetCheckBoxState(1, cbParam);
	} else {
		paf::vector<HostImportSelectedItem>::iterator nextIt = it;
		++nextIt;
		self->m_selectedItems.erase(it, nextIt);

		filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
		importVis->SetCheckBoxState(0, cbParam);
	}

	if (self->m_actionBar != NULL)
		self->m_actionBar->SetCopyButtonEnabled(self->m_selectedItems.size() != 0);

	HostImportCellSource *src = GetHostImportCellSource(self->m_fileList);
	if (src != NULL && self->m_actionBar != NULL) {
		paf::vector<paf::common::SharedPtr<HostImportItemEntry> > items = src->m_items;
		if (items.size() == self->m_selectedItems.size())
			self->m_actionBar->SetSelectAllMode(false);
		else if (!self->m_actionBar->m_selectAllMode)
			self->m_actionBar->SetSelectAllMode(true);
	}
}

/* 0x81011442 */
void HostImportView::OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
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

/* 0x8101152E */
void HostImportView::OnVisualizerCreated(HostImportItemVisualizer *vis, void *userData)
{
	HostImportView *self = static_cast<HostImportView *>(userData);
	paf::ui::ListItem *root = vis->GetListItem();

	paf::ui::Widget *itemBtn =
		root->FindChild(paf::IDParam("filelist_widget_appdata_item_button"), 0);
	if (itemBtn != NULL && itemBtn->IsInherit(paf::ui::Button::TypeName())) {
		itemBtn->AddEventListener(
			0x10000008,
			new paf::ui::EventCBListener(OnItemButtonDecide, self), true);
		itemBtn->SetHitBox(1, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
				   paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}

	vis->AddChildEventCallback(paf::IDParam("filelist_widget_common_check_box_body"),
				   0x10000008, OnCheckBoxDecide, self);

	paf::ui::CheckBox *cbWidget = static_cast<paf::ui::CheckBox *>(
		root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0));
	if (cbWidget != NULL)
		cbWidget->EnableLongPressTextAutoScroll(500);

	paf::ui::Widget *infoBtn = root->FindChild(paf::IDParam(kHashInfoButton), 0);
	if (infoBtn != NULL) {
		infoBtn->AddEventListener(
			0x10000008,
			new paf::ui::EventCBListener(OnInfoButtonDecide, self), true);
		infoBtn->SetParent(infoBtn->m_parent, NULL, 6);
	}

	if (vis->IsCheckBoxVisible()) {
		for (paf::vector<HostImportSelectedItem>::iterator it =
			     self->m_selectedItems.begin();
		     it != self->m_selectedItems.end(); ++it) {
			if (it->itemId == vis->m_entry.itemId) {
				filelist::CheckBoxStateParam cbParam(paf::IDParam(), false, false, NULL);
				vis->SetCheckBoxState(1, cbParam);
				break;
			}
		}

		paf::ui::Widget *cbBody =
			root->FindChild(paf::IDParam("filelist_widget_common_check_box_body"), 0);
		if (cbBody != NULL) {
			cbBody->SetMetaAlpha(0.0f, NULL, 0x00010003, 0, 0.0f, NULL, NULL);
			paf::Timer *timer = new paf::Timer(200.0f, 0, false);
			cbBody->SetMetaAlpha(1.0f, timer, 0x00010003, 0, 0.0f, NULL, NULL);
			cbBody->EnableFocusEvent(false);
		}
	}
}

/* 0x81011A88 */
void HostImportView::OnInfoButtonDecide(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;

	HostImportView *self = static_cast<HostImportView *>(userData);
	gamedataPlayCommonSE(0);
	gamedataShowBackButton(g_mode, true);
	gamedataShowBusyPage(false);

	paf::ui::ListItem *listItem =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(listItem);
	HostImportItemVisualizer *importVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(HostImportItemVisualizer::TypeName()))
		importVis = static_cast<HostImportItemVisualizer *>(vis.get());

	paf::intrusive_ptr<paf::graph::Surface> iconSurf;
	importVis->GetIconTexture(iconSurf);

	ContentDetailInfo detail;
	sce_paf_memset(&detail, 0, sizeof(detail));
	sce_paf_strncpy(detail.title, importVis->m_detail.title, sizeof(detail.title));
	sce_paf_strncpy(detail.subtitle, importVis->m_detail.subtitle, sizeof(detail.subtitle));
	sce_paf_strncpy(detail.description, importVis->m_detail.description,
			sizeof(detail.description));
	detail.dateStr = importVis->m_detail.dateStr;
	detail.size = importVis->m_detail.size;
	detail.isProtected = importVis->m_detail.isCorrupted;

	self->m_detailDialog =
		new ContentDetailDialog(g_plugin, 0, OnDetailDialogClose, self);
	self->m_detailDialog->SetBasicInfo(importVis->m_entry.contentId.c_str(), detail);
	self->m_detailDialog->SetIcon(iconSurf);
	self->m_detailDialog->Open();
}

/* 0x81011F92 */
void HostImportView::OnDetailDialogClose(int32_t result, int32_t button, void *userData)
{
	(void)button;

	if (result != 0)
		return;

	HostImportView *self = static_cast<HostImportView *>(userData);
	if (self->m_detailDialog != NULL) {
		self->m_detailDialog->Close();
		delete self->m_detailDialog;
		self->m_detailDialog = NULL;
	}
	gamedataShowBackButton(g_mode, false);
}

/* 0x81011FC0 */
void HostImportView::OnActionBarEvent(int32_t eventId, void *userData)
{
	HostImportView *self = static_cast<HostImportView *>(userData);
	self->m_isOperating = false;

	if (self->m_isClosing) {
		gamedataClosePluginPages();
		return;
	}

	switch (eventId) {
	case 1:
		if (self->m_actionBar != NULL) {
			self->m_isOperating = true;
			self->m_actionBar->StartImport(self->m_selectedItems, 0,
						       self->m_category, 0);
		}
		break;
	case 2:
		if (self->m_category == 9) {
			if (self->m_onCompleteCallback != NULL) {
				self->m_onCompleteCallback(self->m_onCompleteArg);
				self->m_onCompleteCallback = NULL;
				self->m_onCompleteArg = NULL;
			}
			gamedataFurlPop(g_furlMgr);
		}
		self->ReloadList(true, false);
		break;
	case 3:
		if (self->m_category == 9) {
			gamedataShowBusyPage(false);
			gamedataShowBackButton(g_mode, true);
			VmcListView::GetInstance()->Open(true, OnSubConfirmComplete, self);
		} else if (self->m_actionBar != NULL) {
			self->m_isOperating = true;
			self->m_actionBar->StartImport(self->m_selectedItems, 1,
						       self->m_category, 0);
		}
		break;
	case 4:
	case 6:
		if (self->m_category == 13) {
			self->ReloadList(true, false);
		} else if (self->m_category == 9) {
			self->ReloadList(false, false);
			gamedataFurlPop(g_furlMgr);
		} else {
			self->ReloadList(false, false);
		}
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

/* 0x81012152 */
void HostImportView::OnBackButton(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;

	HostImportView *self = static_cast<HostImportView *>(userData);
	if (self->m_actionBar != NULL)
		gamedataShowBackButton(g_mode, true);

	if (self->m_hasFreeSpace)
		gamedataHideHostStatusBar(NULL);

	if (gamedataIsHostTransferMode()) {
		switch (self->m_category) {
		case 4:
		case 13:
			gamedataSetHostPageHeader(
				paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitleVitaApps))));
			break;
		case 5:
		case 14:
			if (self->m_isSubMode)
				gamedataSetHostPageHeader(
					paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitlePs1Apps))));
			else
				gamedataSetHostPageHeader(
					paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitlePspApps))));
			break;
		case 7:
		case 15:
			gamedataSetHostPageHeader(
				paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitlePs1Apps))));
			break;
		case 9:
			gamedataSetHostPageHeader(
				paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitleSavedDataSub))));
			break;
		default:
			gamedataSetHostPageHeader(
				paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitleHostMenu))));
			break;
		}
	} else {
		if (gamedataIsHostUsbMode())
			gamedataSetHostPageHeader(
				paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitleUsbDefault))));
		else
			gamedataSetHostPageHeader(
				paf::wstring(g_plugin->GetString(paf::IDParam(kHashTitleWifiDefault))));
	}

	if (g_hostImportView != NULL) {
		if (g_hostImportView->m_dialogId >= 0) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			SceCommonGuiDialog_BC311DC0(g_hostImportView->m_dialogId);
			paf::thread::RMutex::main_thread_mutex.Unlock();
			g_hostImportView->m_dialogId = -1;
		}
		delete g_hostImportView;
		g_hostImportView = NULL;
	}
}

/* 0x8101278E */
void HostImportView::OnAppInfoTimer(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;

	HostImportView *self = static_cast<HostImportView *>(userData);
	if (self != NULL && self->m_appInfoClient.CheckUpdate(true))
		self->ReloadList(true, false);
}

/* 0x810127AE */
void HostImportView::OnQueryComplete(int32_t result, uint32_t count, void *userData)
{
	g_runningMutex.Lock();
	if (!g_isRunning) {
		g_runningMutex.Unlock();
		return;
	}
	g_runningMutex.Unlock();

	HostImportView *self = static_cast<HostImportView *>(userData);
	if (self == NULL || self->m_fileList == NULL)
		return;

	if (self->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_dialogId);
		self->m_dialogId = -1;
	}

	if (result < 0)
		self->ShowErrorDialog(result);

	if (count == 0) {
		self->m_fileList->DeleteEventCallback(0x00100008, NULL, NULL);

		paf::ui::Widget *emptyText =
			self->m_fileList->FindChild(paf::IDParam(kHashEmptyText), 0);
		if (emptyText == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			g_plugin->TemplateOpen(self->m_fileList,
					       paf::IDParam(kHashEmptyTemplate), openParam);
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
			self->m_actionBar->Close();

		gamedataShowBackButton(g_mode, true);
		gamedataSetFocusBackButton();
	}
}

/* 0x81012AB0 */
void HostImportView::OnErrorDialogButton(int32_t dialogId, int32_t button, void *userData)
{
	(void)button;

	HostImportView *self = static_cast<HostImportView *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	self->m_dialogId = -1;
}

/* 0x81012AC0 */
void HostImportView::OnSubConfirmComplete(const char *destPath, bool confirmed, void *userData)
{
	HostImportView *self = static_cast<HostImportView *>(userData);
	if (self->m_isClosing)
		return;

	if (confirmed) {
		if (self->m_actionBar != NULL) {
			self->m_isOperating = true;
			self->m_actionBar->StartImport(self->m_selectedItems, 1,
						       self->m_category, destPath);
		}
		return;
	}

	paf::wstring wTitle;
	paf::common::Utf8ToUtf16(self->m_dirPath, &wTitle, 0);
	gamedataSetHostPageHeader(wTitle);

	if (self->m_actionBar != NULL) {
		if (g_plugin->PageRoot(paf::IDParam(kHashActionBarPage)) == NULL)
			self->m_actionBar->Open(self->m_category);
		gamedataShowBusyPage(true);
	}

	if (self->m_selectedItems.size() != 0 && self->m_actionBar != NULL)
		self->m_actionBar->SetCopyButtonEnabled(true);

	if (self->m_fileList != NULL) {
		HostImportCellSource *src = GetHostImportCellSource(self->m_fileList);
		if (src != NULL) {
			paf::vector<paf::common::SharedPtr<HostImportItemEntry> > items =
				src->m_items;
			if (self->m_actionBar != NULL) {
				if (items.size() == self->m_selectedItems.size())
					self->m_actionBar->SetSelectAllMode(false);
				else if (!self->m_actionBar->m_selectAllMode)
					self->m_actionBar->SetSelectAllMode(true);
				self->m_actionBar->SetSelectAllButtonEnabled(true);
			}
		}
	}

	gamedataShowBackButton(g_mode, false);
}

/* 0x81012C9E */
void HostImportView::OnListGenerated(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;

	paf::ui::ListView *listView = static_cast<paf::ui::ListView *>(handler);
	HostImportView *self = static_cast<HostImportView *>(userData);
	if (listView == NULL)
		return;

	listView->DeleteEventCallback(0x00100008, NULL, NULL);

	if (listView->GetGeneratedNum() <= 0 || self == NULL)
		return;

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

	static_cast<paf::ui::Widget *>(listView)->SetFocus(NULL);
}

/* 0x81012E68 */
void HostImportView::OnWaitDialogEvent(int32_t dialogId, int32_t button, void *userData)
{
	(void)dialogId;

	if (button == 3)
		OnActionBarEvent(7, userData);
}

/* 0x81012E7A / 0x81012EE0 */
HostImportView::~HostImportView()
{
	if (m_cellSource != NULL)
		m_cellSource->SetQueryCallback(NULL, NULL);

	if (m_detailDialog != NULL) {
		delete m_detailDialog;
		m_detailDialog = NULL;
	}

	if (m_actionBar != NULL) {
		delete m_actionBar;
		m_actionBar = NULL;
	}
}
