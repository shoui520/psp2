/*
 * SceSaveDataDialogPlugin: SaveDataDialog main UI controller and SaveDataDetailView.
 */
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <modulemgr/modulemgr_syscall.h>
#include <appmgr/appmgr.h>
#include <apputil/apputil_internal.h>
#include <std/stdio.h>
#include <std/string.h>
#include <framework.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <common/encoded_string.h>
#include <common/char_encoding.h>
#include <common/transition.h>
#include <widget/w_scene.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_list_view.h>
#include <widget/w_progress_bar.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "../msg_dialog/msg_dialog_util.h"
#include "savedata_dialog_ctrl.h"

using namespace paf;

static SaveDataDialog *s_saveDataDialogInstance = NULL;
static bool s_abortPending = false;
static bool s_detailViewDestroyed = false;

static const SceUInt32 kBgPageModernHash = 0x84644461u;
static const SceUInt32 kBgPageLegacyHash = 0x957229EEu;
static const SceUInt32 kListPageHash = 0x7E7A9360u;
static const SceUInt32 kFixedPageHash = 0x5FCD5F4Eu;
static const SceUInt32 kOverlayPageHash = 0xA9A33A74u;

static const SceUInt32 kFixedTitleHash = 0x6620780Bu;
static const SceUInt32 kFixedEmptyTitleHash = 0x6A57EBF1u;
static const SceUInt32 kFixedDateHash = 0xFD4C13AAu;
static const SceUInt32 kFixedSubTitleHash = 0xD9E97A67u;
static const SceUInt32 kFixedIconHash = 0x7EAFAD65u;
static const SceUInt32 kHeaderTitleHash = 0x20D4F409u;
static const SceUInt32 kSlotInfoPanelHash = 0xB7EF9BA3u;
static const SceUInt32 kEmptyListBannerHash = 0x5D6014AAu;
static const SceUInt32 kHeaderButtonAreaHash = 0x4A66A681u;
static const SceUInt32 kBgCancelAreaHash = 0x1B5E2E5Fu;

static const SceUInt32 kDetailBackButtonHash = 0xC3E2270Fu;
static const SceUInt32 kDetailListViewHash = 0xE7300FA1u;
static const SceUInt32 kDetailListContainerHash = 0x60634ECBu;
static const SceUInt32 kDetailRow0TemplateModern = 0xAE3004A8u;
static const SceUInt32 kDetailRow0TemplateLegacy = 0xB9CFCE21u;
static const SceUInt32 kDetailRow0ItemHash = 0x6C1F91D9u;
static const SceUInt32 kDetailRowNTemplateModern = 0x4D39D5D6u;
static const SceUInt32 kDetailRowNTemplateLegacy = 0x72464696u;
static const SceUInt32 kDetailRowNItemHash = 0x56D4316Eu;
static const SceUInt32 kDetailCellContainerHash = 0xD27C9D3Du;
static const SceUInt32 kDetailRow0TitleHash = 0x72A6D778u;
static const SceUInt32 kDetailRow0IconHash = 0xB5286248u;
static const SceUInt32 kDetailRowNLabelHash = 0x377C75C8u;
static const SceUInt32 kDetailRowNValueHash = 0x0AA586CCu;

static const SceUInt32 kLabelUpdatedDateHash = 0xBCD52B85u;
static const SceUInt32 kLabelSizeHash = 0x29C6A0ECu;
static const SceUInt32 kLabelDetailHash = 0x05FB0291u;
static const SceUInt32 kLabelPspSubTitleHash = 0x0BB934CAu;
static const SceUInt32 kLabelNoneHash = 0xAF46D267u;

static const SceUInt32 kDefaultIconTextureHash = 0x850A57C4u;
static const SceUInt32 kEmptyIconTextureHash = 0x232BF0B9u;

static const SceInt32 kGuiWidgetRoot = 1;
static const SceInt32 kGuiWidgetTextBody = 6;
static const SceInt32 kGuiWidgetButtonOk = 12;
static const SceInt32 kGuiWidgetProgressBar = 18;
static const SceInt32 kEventTextBoundsChanged = 0x100004;

/*
 * Sony's resource hash table indexed by [messageCategory][dispType (0..3)].
 */
static const SceUInt32 kSaveDataResHashes[15][4] = {
	{0x00000000u, 0x3928B074u, 0xDF5C87C2u, 0xF1811D32u}, /* 0: header title */
	{0x00000000u, 0xE385CA9Bu, 0xA87F8405u, 0x6E27AEA7u}, /* 1: CONFIRM */
	{0x00000000u, 0xD4124B4Cu, 0x1FA2F412u, 0xC0DC8778u}, /* 2: FINISHED */
	{0x00000000u, 0x5DA6CA98u, 0x5DA6CA98u, 0x5DA6CA98u}, /* 3: OVERWRITE */
	{0x00000000u, 0xEB243C4Cu, 0xEDAF5B81u, 0x632B6733u}, /* 4: PROGRESS (SDK < 2) */
	{0x00000000u, 0x461CAB40u, 0xEDAF5B81u, 0x632B6733u}, /* 5: PROGRESS (SDK >= 2) */
	{0x00000000u, 0x5A036228u, 0x88A7E424u, 0xC51AA4A4u}, /* 6: ERROR title */
	{0x00000000u, 0x8F12F051u, 0x40F5DE7Eu, 0x856D442Cu}, /* 7: CONFIRM_CANCEL */
	{0x00000000u, 0xC8FAD0B6u, 0xC8FAD0B6u, 0xC8FAD0B6u}, /* 8: FILE_CORRUPTED */
	{0x00000000u, 0x6C015092u, 0x6C015092u, 0x6C015092u}, /* 9: NODATA */
	{0x00000000u, 0x5BCB9248u, 0x5BCB9248u, 0x5BCB9248u}, /* 10: NOSPACE */
	{0x00000000u, 0xF9106F83u, 0xF9106F83u, 0xF9106F83u}, /* 11: NOSPACE_CONTINUABLE */
	{0x00000000u, 0x168C16F5u, 0x168C16F5u, 0x168C16F5u}, /* 12: sysmsg 10 */
	{0x00000000u, 0x1AC16F95u, 0x1AC16F95u, 0x1AC16F95u}, /* 13: sysmsg 11 */
	{0x00000000u, 0x1B884F44u, 0x1B884F44u, 0x1B884F44u}, /* 14: NODATA_IMPORT */
};

static const CommonGuiDialogPage kNoDataImportPage = {
	{0x3A918C2Cu, 0x438C7285u, 0x0F8CF7F4u}
};

static const CommonGuiDialogButton kNoDataImportButtons[] = {
	{12, 0x805BECA6u, 2, 0x20413274u},
	{0, 0, 0, 0}
};

struct SysMsgNotificationEntry {
	SceInt32 sysMsgType;
	const char *label;
};

static const SysMsgNotificationEntry kSysMsgNotifications[] = {
	{SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE, "NOSPACE"},
	{SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE, "NOSPC_CONTINUABLE"},
	{0, NULL}
};

static void ShowWidgetImmediate(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	if (!widget->m_transition_complete) {
		widget->m_transition = 0xff;
		widget->m_transition_complete = true;
		widget->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(widget, NULL, 2, 0.0f, NULL);
}

static void HideWidgetImmediate(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	widget->m_transition_complete = false;
	widget->m_transition = 0xff;
	widget->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(widget, NULL, 2, 0.0f, NULL);
}

static void DecodeUtf8String(const char *utf8, wstring *outWide)
{
	if (outWide == NULL)
		return;
	outWide->clear();
	if (utf8 == NULL || utf8[0] == '\0')
		return;
	common::EncodedString encoded;
	ScePafMisc_C11CB5E4(&encoded, utf8, common::EncodedString::Encoding_Utf8);
	const wchar_t *wide = ScePafMisc_53948F03(&encoded);
	if (wide != NULL)
		*outWide = wide;
	ScePafMisc_B45A7521(&encoded);
}

static void ResourceWideToUtf8(Plugin *plugin, SceUInt32 hash, string *outUtf8)
{
	if (outUtf8 == NULL)
		return;
	outUtf8->clear();
	if (plugin == NULL)
		return;
	const wchar_t *wide = plugin->GetString(IDParam(hash));
	if (wide != NULL) {
		wstring wideStr(wide);
		common::Utf16ToUtf8(wideStr, outUtf8);
	}
}

struct DetailCellResizeContext {
	ui::ListView *listView;
	SceInt32 segmentIndex;
	SceInt32 cellIndex;
	ui::Widget *parent;
	bool hasFocus;
	Plugin *plugin;
};

static void OnDetailTextBoundsChanged(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)type;
	(void)ev;
	DetailCellResizeContext *ctx = (DetailCellResizeContext *)userData;
	if (ctx == NULL)
		return;

	ui::Text *textWidget = (ui::Text *)handler;
	if (textWidget != NULL && ctx->listView != NULL) {
		textWidget->DeleteEventCallback(kEventTextBoundsChanged, NULL, NULL);
		uint32_t lineCount = 1;
		textWidget->GetLineCount(lineCount);
		float height = (float)(lineCount > 0 ? (lineCount - 1) : 0) * 40.0f;
		math::v4 cellSize;
		if (ctx->cellIndex != 0) {
			cellSize = math::v4(660.0f, height + 70.0f, 0.0f, 0.0f);
		} else {
			if (height < 90.0f)
				height = 90.0f;
			float pad = (SaveDataGetSdkLevel() == 0) ? 34.0f : 16.0f;
			cellSize = math::v4(660.0f, height + pad, 0.0f, 0.0f);
		}
		ctx->listView->SetCellSize(0, ctx->cellIndex, cellSize);
		if (ctx->listView->IsTextEventEnabled())
			SaveDataDetailView::UpdateFocusLink(false, ctx->plugin);
	}
	delete ctx;
}

class SaveDataDetailItemFactory : public ui::listview::ItemFactory {
public:
	SaveDataDetailItemFactory(Plugin *plugin, SaveDataDetailView *owner)
		: m_plugin(plugin)
		, m_owner(owner)
		, m_reserved(0)
	{
		s_detailViewDestroyed = false;
	}

	virtual ~SaveDataDetailItemFactory()
	{
	}

	virtual ui::ListItem *Create(CreateParam &param)
	{
		if (m_plugin == NULL || m_owner == NULL || param.m_parent == NULL)
			return NULL;

		DetailCellResizeContext *ctx = new DetailCellResizeContext();
		ctx->listView = param.m_list_view;
		ctx->segmentIndex = param.m_segment;
		ctx->cellIndex = param.m_cell;
		ctx->parent = param.m_parent;
		ctx->hasFocus = param.m_cell_size_set;
		ctx->plugin = m_plugin;

		Plugin::TemplateOpenParam openParam;
		ui::Widget *itemWidget = NULL;
		if (param.m_cell != 0) {
			SceUInt32 tmplHash = (SaveDataGetSdkLevel() != 0)
				? kDetailRowNTemplateModern : kDetailRowNTemplateLegacy;
			m_plugin->TemplateOpen(param.m_parent, IDParam(tmplHash), openParam);
			itemWidget = param.m_parent->FindChild(IDParam(kDetailRowNItemHash), 0);
		} else {
			SceUInt32 tmplHash = (SaveDataGetSdkLevel() != 0)
				? kDetailRow0TemplateModern : kDetailRow0TemplateLegacy;
			m_plugin->TemplateOpen(param.m_parent, IDParam(tmplHash), openParam);
			itemWidget = param.m_parent->FindChild(IDParam(kDetailRow0ItemHash), 0);
		}

		if (itemWidget == NULL || s_detailViewDestroyed) {
			delete ctx;
			return (ui::ListItem *)itemWidget;
		}

		itemWidget->SetName("");
		math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		itemWidget->SetSize(cellSize);

		ui::Widget *container = itemWidget->FindChild(IDParam(kDetailCellContainerHash), 0);
		if (container == NULL) {
			delete ctx;
			return (ui::ListItem *)itemWidget;
		}

		if (param.m_cell != 0) {
			ui::Text *labelText = (ui::Text *)container->FindChild(
				IDParam(kDetailRowNLabelHash), 0);
			if (labelText != NULL) {
				labelText->SetLayoutAttribute((graph::TextLayoutAttribute)15, true);
				wstring labelWide;
				common::Utf8ToUtf16(m_owner->GetLabel(param.m_cell), &labelWide, 8);
				labelText->SetString(labelWide);
			}
			ui::Text *valueText = (ui::Text *)container->FindChild(
				IDParam(kDetailRowNValueHash), 0);
			if (valueText != NULL) {
				wstring valueWide;
				common::Utf8ToUtf16(m_owner->GetValue(param.m_cell), &valueWide, 8);
				valueText->SetString(valueWide);
				valueText->SetLayoutAttribute((graph::TextLayoutAttribute)13, true);
				valueText->AddEventListener(kEventTextBoundsChanged,
					new ui::EventCBListener(OnDetailTextBoundsChanged, ctx), false);
			} else {
				delete ctx;
			}
		} else {
			ui::Text *titleText = (ui::Text *)container->FindChild(
				IDParam(kDetailRow0TitleHash), 0);
			if (titleText != NULL) {
				wstring titleWide;
				common::Utf8ToUtf16(m_owner->GetValue(0), &titleWide, 8);
				titleText->SetString(titleWide);
				titleText->AddEventListener(kEventTextBoundsChanged,
					new ui::EventCBListener(OnDetailTextBoundsChanged, ctx), false);
			} else {
				delete ctx;
			}
			ui::Widget *iconWidget = container->FindChild(IDParam(kDetailRow0IconHash), 0);
			if (iconWidget != NULL)
				m_owner->LoadDetailIcon(iconWidget);
		}
		return (ui::ListItem *)itemWidget;
	}

private:
	Plugin *m_plugin;
	SaveDataDetailView *m_owner;
	SceInt32 m_reserved;
};

SaveDataDetailView::SaveDataDetailView(Plugin *plugin, ui::Widget *parentPage,
	SaveDataDetailCloseCallback closeCb, void *userData)
	: m_rowCount(0)
	, m_vitaEntry(NULL)
	, m_sourceWidget(NULL)
	, m_plugin(plugin)
	, m_parentPage(parentPage)
	, m_pageRoot(NULL)
	, m_listView(NULL)
	, m_backButton(NULL)
	, m_closeCb(closeCb)
	, m_closeUserData(userData)
{
}

SaveDataDetailView::~SaveDataDetailView()
{
	s_detailViewDestroyed = true;
	m_pageRoot = NULL;
	m_iconSurface = intrusive_ptr<graph::Surface>();
}

SceInt32 SaveDataDetailView::GetRowCount(void) const
{
	if (m_vitaEntry != NULL)
		return (m_vitaEntry->sizeKiB != 0) ? 4 : 3;
	return m_rowCount;
}

void SaveDataDetailView::SetIconCache(const intrusive_ptr<graph::Surface> &surface,
	const char *iconPath)
{
	string nextPath((iconPath != NULL) ? iconPath : "");
	if (sce_paf_strcmp(m_iconPath.c_str(), nextPath.c_str()) != 0) {
		m_iconSurface = surface;
		m_iconPath = nextPath;
	}
}

void SaveDataDetailView::LoadDetailIcon(ui::Widget *iconWidget)
{
	if (iconWidget == NULL)
		return;

	if (m_iconSurface.get() != NULL) {
		iconWidget->SetTexture(m_iconSurface);
		math::v4 size((float)m_iconSurface->GetWidth(),
			(float)m_iconSurface->GetHeight(), 0.0f, 0.0f);
		iconWidget->SetSize(size);
		PluginJobQueue::CancelSlotJob(0);
		return;
	}

	common::SharedPtr<SaveDataImageRequest> req(new SaveDataImageRequest());
	req->path = m_iconPath;
	req->buffer = NULL;
	req->bufferSize = 0;
	req->state = 0;

	intrusive_ptr<graph::Surface> fallback;
	if (m_plugin != NULL)
		fallback = m_plugin->GetTexture(IDParam(kDefaultIconTextureHash));

	Job_ImageDecode *job = new Job_ImageDecode(req, NULL, -1, fallback,
		PluginJobQueue::Instance());
	if (job != NULL) {
		SaveDataImageDecodeOption opt;
		sce_paf_memset(&opt, 0, sizeof(opt));
		opt.maxWidth = 160;
		opt.maxHeight = 90;
		opt.scaleMode = (SaveDataGetSdkLevel() >= 5) ? 1 : 2;
		job->SetOption(opt);
		job->SetCallback(OnDetailIconDecoded, this);
		job->Enqueue();
	}

	intrusive_ptr<graph::Surface> emptySurf;
	iconWidget->SetTexture(emptySurf);
	iconWidget->SetMetaAlpha(0.0f);
}

void SaveDataDetailView::RebuildListView(void)
{
	if (m_listView == NULL)
		return;

	SceInt32 rows = GetRowCount();
	Timer *hideTimer = new Timer(0.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	m_listView->m_transition_complete = false;
	m_listView->m_transition = 0xff;
	m_listView->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(m_listView, hideTimer, 2, 0.0f, NULL);

	m_listView->Clear();
	m_listView->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
	math::v2 margin(480.0f, 480.0f);
	m_listView->SetGenerateMargin(margin);

	SaveDataDetailItemFactory *factory = new SaveDataDetailItemFactory(m_plugin, this);
	m_listView->SetItemFactory(factory);
	m_listView->InsertSegment(0, 1);
	m_listView->SetSegmentLayoutType(0, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
	math::v4 defaultSize(660.0f, 70.0f, 0.0f, 0.0f);
	m_listView->SetCellSizeDefault(0, defaultSize);
	m_listView->InsertCell(0, 0, (uint32_t)rows);

	Timer *showTimer = new Timer(0.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	if (!m_listView->m_transition_complete) {
		m_listView->m_transition = 0xff;
		m_listView->m_transition_complete = true;
		m_listView->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(m_listView, showTimer, 2, 0.0f, NULL);
}

void SaveDataDetailView::BuildVitaLabels(void)
{
	if (m_vitaEntry == NULL || m_plugin == NULL)
		return;

	SceInt32 nextRow = 2;
	ResourceWideToUtf8(m_plugin, kLabelUpdatedDateHash, &m_labels[1]);
	if (m_vitaEntry->sizeKiB != 0) {
		ResourceWideToUtf8(m_plugin, kLabelSizeHash, &m_labels[2]);
		nextRow = 3;
	}
	ResourceWideToUtf8(m_plugin, kLabelDetailHash, &m_labels[nextRow]);
}

void SaveDataDetailView::UpdateFocusLink(bool enable, Plugin *plugin)
{
	if (plugin == NULL)
		return;

	ui::Widget *listPage = plugin->PageRoot(IDParam(kListPageHash));
	ui::Widget *backBtn = (listPage != NULL)
		? listPage->FindChild(IDParam(kDetailBackButtonHash), 0) : NULL;

	SceUInt32 bgHash = (SaveDataGetSdkLevel() == 0) ? kBgPageLegacyHash : kBgPageModernHash;
	ui::Widget *bgPage = plugin->PageRoot(IDParam(bgHash));
	ui::Widget *cancelBtn = (bgPage != NULL)
		? bgPage->FindChild(IDParam(kBgCancelAreaHash), 0) : NULL;

	if (backBtn != NULL)
		backBtn->SetFocusDirectionWidget(3, enable ? cancelBtn : NULL);
	if (cancelBtn != NULL)
		cancelBtn->SetFocusDirectionWidget(3, enable ? cancelBtn : NULL);
}

void SaveDataDetailView::SetBackFocusTarget(bool enable)
{
	if (m_plugin == NULL)
		return;

	ui::Widget *backBtn = NULL;
	if (enable) {
		ui::Widget *listPage = m_plugin->PageRoot(IDParam(kListPageHash));
		if (listPage != NULL)
			backBtn = listPage->FindChild(IDParam(kDetailBackButtonHash), 0);
	}

	SceUInt32 bgHash = (SaveDataGetSdkLevel() == 0) ? kBgPageLegacyHash : kBgPageModernHash;
	ui::Widget *bgPage = m_plugin->PageRoot(IDParam(bgHash));
	ui::Widget *cancelBtn = (bgPage != NULL)
		? bgPage->FindChild(IDParam(kBgCancelAreaHash), 0) : NULL;
	if (cancelBtn != NULL)
		cancelBtn->SetFocusDirectionWidget(2, backBtn);
}

void SaveDataDetailView::BindPageWidgets(ui::Widget *pageRoot)
{
	if (pageRoot == NULL)
		return;

	ui::Widget *backWidget = pageRoot->FindChild(IDParam(kDetailBackButtonHash), 0);
	if (backWidget != NULL && !backWidget->IsInherit(ui::Button::TypeName()))
		backWidget = NULL;
	m_backButton = backWidget;
	if (m_backButton == NULL)
		return;

	m_backButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
		new ui::EventCBListener(OnDetailBackClicked, this), false);
	ScePafWidget_44B22ACA(m_backButton, (common::transition::Type)255, 0.0f, NULL, NULL);

	ui::Widget *listWidget = pageRoot->FindChild(IDParam(kDetailListViewHash), 0);
	if (listWidget != NULL && !listWidget->IsInherit(ui::ListView::TypeName()))
		listWidget = NULL;
	m_listView = (ui::ListView *)listWidget;
	if (m_listView == NULL)
		return;

	m_listView->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	m_backButton->SetFocus(false);
	SetBackFocusTarget(true);
	UpdateFocusLink(true, m_plugin);
	BuildVitaLabels();
	RebuildListView();
}

ui::Widget *SaveDataDetailView::Open(void)
{
	if (m_plugin == NULL)
		return NULL;

	ui::Widget *pageRoot = m_plugin->PageRoot(IDParam(kListPageHash));
	if (pageRoot != NULL) {
		ui::Widget *container = pageRoot->FindChild(IDParam(kDetailListContainerHash), 0);
		if (container != NULL) {
			ui::Widget *listWidget = pageRoot->FindChild(IDParam(kDetailListViewHash), 0);
			if (listWidget != NULL && listWidget->IsInherit(ui::ListView::TypeName())) {
				math::v4 contSize = *container->GetSize(0);
				listWidget->SetPos(math::v4(0.0f, contSize.extract_y() * 0.5f, 0.0f, 0.0f));
				ScePafWidget_44B22ACA(listWidget, (common::transition::Type)255,
					0.0f, NULL, NULL);
			}
			ui::Widget *backBtn = pageRoot->FindChild(IDParam(kDetailBackButtonHash), 0);
			if (backBtn != NULL) {
				ScePafWidget_44B22ACA(backBtn, (common::transition::Type)255,
					0.0f, NULL, NULL);
			}
		}
	}

	BindPageWidgets(pageRoot);
	if (pageRoot == NULL)
		return NULL;
	return pageRoot->FindChild(IDParam(kDetailListViewHash), 0);
}

void SaveDataDetailView::Close(void)
{
	SetBackFocusTarget(false);
	UpdateFocusLink(false, m_plugin);

	if (m_plugin != NULL) {
		ui::Widget *pageRoot = m_plugin->PageRoot(IDParam(kListPageHash));
		if (pageRoot != NULL) {
			ui::Widget *backBtn = pageRoot->FindChild(IDParam(kDetailBackButtonHash), 0);
			if (backBtn != NULL) {
				backBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
				ScePafWidget_F1176ACC(backBtn, (common::transition::Type)255,
					0.0f, NULL, NULL);
			}
			ui::Widget *listWidget = pageRoot->FindChild(IDParam(kDetailListViewHash), 0);
			if (listWidget != NULL) {
				ScePafWidget_F1176ACC(listWidget, (common::transition::Type)0,
					0.0f, NULL, NULL);
			}
		}
	}
	PluginJobQueue::CancelSlotJob(0);
}

void SaveDataDetailView::SetVitaSlot(SceInt32 index, const SaveDataListEntry *entry)
{
	(void)index;
	m_vitaEntry = entry;
	if (entry == NULL)
		return;

	m_values[0] = (const char *)entry->rawSlotParam.title;

	wstring dateWide;
	SaveDataFormatModifiedTime(&dateWide, entry->modifiedTime);
	common::Utf16ToUtf8(dateWide, &m_values[1]);

	SceInt32 detailRow = 2;
	if (entry->sizeKiB != 0) {
		wstring sizeWide;
		SaveDataFormatBytes(&sizeWide, (SceUInt64)entry->sizeKiB * 1024ULL);
		common::Utf16ToUtf8(sizeWide, &m_values[2]);
		detailRow = 3;
	}

	m_values[detailRow].clear();
	const char *subTitleUtf8 = (const char *)entry->rawSlotParam.subTitle;
	const char *detailUtf8 = (const char *)entry->rawSlotParam.detail;
	if ((subTitleUtf8 != NULL && subTitleUtf8[0] != '\0') ||
	    (detailUtf8 != NULL && detailUtf8[0] != '\0')) {
		if (subTitleUtf8 != NULL && subTitleUtf8[0] != '\0') {
			m_values[detailRow] = subTitleUtf8;
			if (detailUtf8 != NULL && detailUtf8[0] != '\0') {
				m_values[detailRow] += "\n";
				m_values[detailRow] += detailUtf8;
			}
		} else {
			m_values[detailRow] = detailUtf8;
		}
	} else {
		ResourceWideToUtf8(m_plugin, kLabelNoneHash, &m_values[detailRow]);
	}
	m_rowCount = detailRow + 1;
}

void SaveDataDetailView::SetPspSlot(SceInt32 index, const SaveDataListEntry *entry)
{
	(void)index;
	m_vitaEntry = NULL;
	if (entry == NULL)
		return;

	m_labels[0].clear();
	common::Utf16ToUtf8(entry->title, &m_values[0]);

	ResourceWideToUtf8(m_plugin, kLabelPspSubTitleHash, &m_labels[1]);
	if (!entry->subTitle.empty())
		common::Utf16ToUtf8(entry->subTitle, &m_values[1]);
	else
		ResourceWideToUtf8(m_plugin, kLabelNoneHash, &m_values[1]);

	ResourceWideToUtf8(m_plugin, kLabelDetailHash, &m_labels[2]);
	if (!entry->detail.empty())
		common::Utf16ToUtf8(entry->detail, &m_values[2]);
	else
		ResourceWideToUtf8(m_plugin, kLabelNoneHash, &m_values[2]);

	ResourceWideToUtf8(m_plugin, kLabelUpdatedDateHash, &m_labels[3]);
	wstring dateWide;
	SaveDataFormatModifiedTime(&dateWide, entry->modifiedTime);
	common::Utf16ToUtf8(dateWide, &m_values[3]);

	SceInt32 rows = 4;
	if (entry->sizeKiB != 0) {
		ResourceWideToUtf8(m_plugin, kLabelSizeHash, &m_labels[4]);
		wstring sizeWide;
		SaveDataFormatBytes(&sizeWide, (SceUInt64)entry->sizeKiB * 1024ULL);
		common::Utf16ToUtf8(sizeWide, &m_values[4]);
		rows = 5;
	}
	m_rowCount = rows;
}

void SaveDataDetailView::OnDetailBackClicked(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)type;
	(void)handler;
	(void)ev;
	SaveDataDetailView *self = (SaveDataDetailView *)userData;
	if (self != NULL && self->m_closeCb != NULL)
		self->m_closeCb(0, self->m_sourceWidget, self->m_closeUserData);
}

void SaveDataDetailView::OnDetailIconDecoded(SceInt32 result, Job_ImageDecode *job,
	intrusive_ptr<graph::Surface> surface, void *userData)
{
	(void)result;
	(void)job;
	SaveDataDetailView *self = (SaveDataDetailView *)userData;
	if (self == NULL)
		return;

	self->m_iconSurface = surface;
	if (self->m_listView == NULL)
		return;
	ui::ListItem *row0 = self->m_listView->GetListItem(0, 0);
	if (row0 == NULL)
		return;
	ui::Widget *container = row0->FindChild(IDParam(kDetailCellContainerHash), 0);
	if (container == NULL)
		return;
	ui::Widget *iconWidget = container->FindChild(IDParam(kDetailRow0IconHash), 0);
	if (iconWidget == NULL)
		return;

	iconWidget->SetTexture(surface);
	Timer *fadeTimer = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	iconWidget->SetMetaAlpha(1.0f, fadeTimer);
}

class SaveDataGuiDialogHandler : public CommonGuiDialogHandler {
public:
	SaveDataGuiDialogHandler(SaveDataDialog *owner, SaveDataDialogResultCallback cb,
		void *userData)
		: m_owner(owner)
		, m_callback(cb)
		, m_userData(userData)
	{
	}

	virtual ~SaveDataGuiDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_owner != NULL)
			m_owner->HandleGuiDialogButton(value, button);
	}

private:
	SaveDataDialog *m_owner;
	SaveDataDialogResultCallback m_callback;
	void *m_userData;
};

class SaveDataGuiDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	SaveDataGuiDialogOpenHandler(SaveDataDialog *owner, void *userData)
		: m_owner(owner)
		, m_userData(userData)
	{
	}

	virtual ~SaveDataGuiDialogOpenHandler()
	{
	}

	virtual void operator()(SceInt32 dialogId)
	{
		if (s_saveDataDialogInstance != NULL && m_owner != NULL)
			m_owner->HandleGuiDialogOpened(dialogId);
	}

private:
	SaveDataDialog *m_owner;
	void *m_userData;
};

class SaveDataMessageDialogOpenHandler : public CommonGuiMessageDialogOpenHandler {
public:
	SaveDataMessageDialogOpenHandler(SaveDataDialog *owner, void *userData)
		: m_owner(owner)
		, m_userData(userData)
	{
	}

	virtual ~SaveDataMessageDialogOpenHandler()
	{
	}

	virtual void operator()(CommonGuiMessageDialogParam *param)
	{
		(void)param;
	}

private:
	SaveDataDialog *m_owner;
	void *m_userData;
};

SaveDataDialog::SaveDataDialog(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	InitCommonState(callback, userData);
	m_isPsp = SCE_FALSE;
	if (param != NULL) {
		m_mode = param->mode;
		m_dispType = param->dispType;
		SaveDataCheckSdkVersion(param->sdkVersion);
		OpenMainPages();
		AdjustHeaderTitleForSdk();
		UpdateVitaParam(param, callback, userData);
	}
}

SaveDataDialog::SaveDataDialog(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	InitCommonState(callback, userData);
	m_isPsp = SCE_TRUE;
	if (param != NULL) {
		m_mode = (SceSaveDataDialogMode)param->mode;
		m_dispType = (SceSaveDataDialogType)param->dispType;
		OpenMainPages();
		AdjustHeaderTitleForSdk();
		UpdatePspParam(param, callback, userData);
	}
}

SaveDataDialog::~SaveDataDialog()
{
	CloseGuiDialog(m_guiDialogId);
	PluginJobQueue::CancelAllJobs();
	if (m_detailView != NULL) {
		m_detailView->Close();
		delete m_detailView;
		m_detailView = NULL;
	}
	if (m_listView != NULL) {
		delete m_listView;
		m_listView = NULL;
	}
	if (g_saveDataDialogPlugin != NULL) {
		Plugin::PageCloseParam closeParam;
		if (m_overlayPage != NULL) {
			g_saveDataDialogPlugin->PageClose(IDParam(kOverlayPageHash), closeParam);
			m_overlayPage = NULL;
		}
		if (m_pageWidget != NULL) {
			SceUInt32 pageHash = (m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST)
				? kListPageHash : kFixedPageHash;
			g_saveDataDialogPlugin->PageClose(IDParam(pageHash), closeParam);
			m_pageWidget = NULL;
		}
		if (m_bgPage != NULL) {
			SceUInt32 bgHash = (SaveDataGetSdkLevel() == 0)
				? kBgPageLegacyHash : kBgPageModernHash;
			g_saveDataDialogPlugin->PageClose(IDParam(bgHash), closeParam);
			m_bgPage = NULL;
		}
	}
}

void SaveDataDialog::InitCommonState(SaveDataDialogResultCallback callback, void *userData)
{
	m_callback = callback;
	m_callbackUserData = userData;
	m_isPsp = SCE_FALSE;
	m_pspMountInitialized = SCE_FALSE;
	m_mode = SCE_SAVEDATA_DIALOG_MODE_INVALID;
	m_dispType = SCE_SAVEDATA_DIALOG_TYPE_SAVE;
	sce_paf_memset(&m_mountPoint, 0, sizeof(m_mountPoint));
	sce_paf_strncpy((char *)m_mountPoint.data, "savedata0:", sizeof(m_mountPoint.data) - 1);
	sce_paf_memset(m_pspMountRoot, 0, sizeof(m_pspMountRoot));
	m_targetSlotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	m_mountIndex = 0;
	m_bgPage = NULL;
	m_pageWidget = NULL;
	m_overlayPage = NULL;
	m_listView = NULL;
	m_detailView = NULL;
	m_guiDialogId = -1;
	m_guiDialogReady = 0;
	m_progressRate = 0;
	m_isClosing = false;
	m_selectedSlot.slotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	m_selectedSlot.status = 0;
	m_selectedSlot.userParam = 0;
	m_selectedSlot.sizeKiB = 0;
	m_selectedSlot.existState = 0;
	sce_paf_memset(&m_selectedSlot.modifiedTime, 0, sizeof(m_selectedSlot.modifiedTime));
}

void SaveDataDialog::OpenMainPages(void)
{
	if (g_saveDataDialogPlugin == NULL)
		return;

	Plugin::PageOpenParam openParam;
	SceUInt32 bgHash = (SaveDataGetSdkLevel() != 0) ? kBgPageModernHash : kBgPageLegacyHash;
	m_bgPage = g_saveDataDialogPlugin->PageOpen(IDParam(bgHash), openParam);

	SceUInt32 mainHash = (m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST)
		? kListPageHash : kFixedPageHash;
	m_pageWidget = g_saveDataDialogPlugin->PageOpen(IDParam(mainHash), openParam);
	if (m_pageWidget != NULL) {
		ui::Widget *detailList = m_pageWidget->FindChild(IDParam(kDetailListViewHash), 0);
		HideWidgetImmediate(detailList);
		ui::Widget *detailBack = m_pageWidget->FindChild(IDParam(kDetailBackButtonHash), 0);
		HideWidgetImmediate(detailBack);
	}

	openParam.overwrite_draw_priority = 7;
	m_overlayPage = g_saveDataDialogPlugin->PageOpen(IDParam(kOverlayPageHash), openParam);
	sce_paf_memset(m_pspMountRoot, 0, sizeof(m_pspMountRoot));
}

void SaveDataDialog::AdjustHeaderTitleForSdk(void)
{
	if (SaveDataGetSdkLevel() == 0 || m_overlayPage == NULL)
		return;
	ui::Widget *headerTitle = m_overlayPage->FindChild(IDParam(kHeaderTitleHash), 0);
	if (headerTitle != NULL) {
		scePafWidgetSetFontSize(headerTitle, 1.0f, (graph::TextStyleAttribute)0, 0, 0);
		math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
		((ui::Text *)headerTitle)->SetStyleAttribute(
			(graph::TextStyleAttribute)4, 0, 0, zeroColor);
		headerTitle->SetPos(math::v4(0.0f, 224.0f, 0.0f, 0.0f));
	}
}

void SaveDataDialog::SetHeaderTitleText(const char *customTitle)
{
	if (m_overlayPage == NULL)
		return;
	ui::Widget *headerTitle = m_overlayPage->FindChild(IDParam(kHeaderTitleHash), 0);
	if (headerTitle == NULL)
		return;

	if (customTitle != NULL) {
		wstring titleWide;
		DecodeUtf8String(customTitle, &titleWide);
		headerTitle->SetString(titleWide, 0);
	} else if (g_saveDataDialogPlugin != NULL) {
		SceUInt32 dispIdx = ((SceUInt32)m_dispType < 4u) ? (SceUInt32)m_dispType : 1u;
		const wchar_t *res = g_saveDataDialogPlugin->GetString(
			IDParam(kSaveDataResHashes[0][dispIdx]));
		headerTitle->SetString(wstring((res != NULL) ? res : L""), 0);
	}
}

void SaveDataDialog::UpdateFixedSlotTexts(const SaveDataDialogSlotResultInfo *slotInfo)
{
	if (m_overlayPage == NULL)
		return;

	ui::Widget *titleW = m_overlayPage->FindChild(IDParam(kFixedTitleHash), 0);
	ui::Widget *emptyTitleW = m_overlayPage->FindChild(IDParam(kFixedEmptyTitleHash), 0);
	ui::Widget *dateW = m_overlayPage->FindChild(IDParam(kFixedDateHash), 0);
	ui::Widget *subTitleW = m_overlayPage->FindChild(IDParam(kFixedSubTitleHash), 0);

	if (slotInfo == NULL || slotInfo->existState == 0) {
		if (titleW != NULL)
			titleW->SetString(wstring(L""), 0);
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(wstring(L""), 0);
		if (dateW != NULL)
			dateW->SetString(wstring(L""), 0);
		if (subTitleW != NULL)
			subTitleW->SetString(wstring(L""), 0);
		return;
	}

	wstring dateStr;
	SaveDataFormatModifiedTime(&dateStr, slotInfo->modifiedTime);
	if (slotInfo->existState == 1) {
		if (titleW != NULL)
			titleW->SetString(slotInfo->title, 0);
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(wstring(L""), 0);
		if (dateW != NULL)
			dateW->SetString(dateStr, 0);
		if (subTitleW != NULL)
			subTitleW->SetString(slotInfo->subTitle, 0);
	} else {
		if (titleW != NULL)
			titleW->SetString(wstring(L""), 0);
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(slotInfo->title, 0);
		if (dateW != NULL)
			dateW->SetString(wstring(L""), 0);
		if (subTitleW != NULL)
			subTitleW->SetString(wstring(L""), 0);
	}
}

void SaveDataDialog::UpdatePspFixedSlotTexts(const SaveDataDialogSlotResultInfo *slotInfo)
{
	if (m_overlayPage == NULL)
		return;

	ui::Widget *titleW = m_overlayPage->FindChild(IDParam(kFixedTitleHash), 0);
	ui::Widget *emptyTitleW = m_overlayPage->FindChild(IDParam(kFixedEmptyTitleHash), 0);
	ui::Widget *dateW = m_overlayPage->FindChild(IDParam(kFixedDateHash), 0);
	ui::Widget *subTitleW = m_overlayPage->FindChild(IDParam(kFixedSubTitleHash), 0);

	if (slotInfo != NULL && slotInfo->existState == 1) {
		wstring dateStr;
		SaveDataFormatModifiedTime(&dateStr, slotInfo->modifiedTime);
		wstring titleClean = slotInfo->title;
		SaveDataStripLineBreaks(&titleClean);
		wstring subClean = slotInfo->subTitle;
		SaveDataStripLineBreaks(&subClean);

		if (titleW != NULL)
			titleW->SetString(titleClean, 0);
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(wstring(L""), 0);
		if (dateW != NULL)
			dateW->SetString(dateStr, 0);
		if (subTitleW != NULL)
			subTitleW->SetString(subClean, 0);
	} else {
		if (titleW != NULL)
			titleW->SetString(wstring(L""), 0);
		if (emptyTitleW != NULL)
			emptyTitleW->SetString(wstring(L""), 0);
		if (dateW != NULL)
			dateW->SetString(wstring(L""), 0);
		if (subTitleW != NULL)
			subTitleW->SetString(wstring(L""), 0);
	}
}

void SaveDataDialog::ClearFixedSlotIcon(void)
{
	if (m_overlayPage == NULL)
		return;
	ui::Widget *iconW = m_overlayPage->FindChild(IDParam(kFixedIconHash), 0);
	if (iconW != NULL) {
		PluginJobQueue::CancelSlotJob(0);
		intrusive_ptr<graph::Surface> emptySurf;
		iconW->SetTexture(emptySurf);
	}
}

void SaveDataDialog::StartSlotIconDecode(ui::Widget *iconWidget, const string &iconPath,
	const void *iconBuf, SceSize iconBufSize, SceInt32 partIndex,
	const intrusive_ptr<graph::Surface> &fallback)
{
	common::SharedPtr<SaveDataImageRequest> req(new SaveDataImageRequest());
	req->path = iconPath;
	req->buffer = iconBuf;
	req->bufferSize = iconBufSize;
	req->state = 0;

	Job_ImageDecode *job = new Job_ImageDecode(req, iconWidget, partIndex, fallback,
		PluginJobQueue::Instance());
	if (job != NULL) {
		SaveDataImageDecodeOption opt;
		sce_paf_memset(&opt, 0, sizeof(opt));
		if (SaveDataGetSdkLevel() >= 5) {
			opt.maxWidth = 160;
			opt.scaleMode = 1;
		} else {
			opt.maxWidth = 90;
			opt.scaleMode = 2;
		}
		opt.maxHeight = 90;
		job->SetOption(opt);
		job->Enqueue();
	}
}

void SaveDataDialog::LoadFixedSlotIcon(const SaveDataDialogSlotResultInfo *slotInfo)
{
	if (m_overlayPage == NULL || slotInfo == NULL)
		return;
	ui::Widget *iconW = m_overlayPage->FindChild(IDParam(kFixedIconHash), 0);
	if (iconW == NULL)
		return;

	if (slotInfo->existState == 0) {
		intrusive_ptr<graph::Surface> emptySurf;
		iconW->SetTexture(emptySurf);
		return;
	}

	string resolvedPath;
	SaveDataResolveIconPath(m_appSrcDir, m_appDstDir, m_mountIndex,
		slotInfo->iconPath.c_str(), &resolvedPath);

	intrusive_ptr<graph::Surface> fallback;
	if (g_saveDataDialogPlugin != NULL) {
		SceUInt32 fbHash = (slotInfo->existState == 2)
			? kEmptyIconTextureHash : kDefaultIconTextureHash;
		fallback = g_saveDataDialogPlugin->GetTexture(IDParam(fbHash));
	}

	StartSlotIconDecode(iconW, resolvedPath, NULL, 0, -1, fallback);
}

void SaveDataDialog::SetSlotInfoPanelVisible(bool visible)
{
	if (m_overlayPage == NULL)
		return;
	ui::Widget *panel = m_overlayPage->FindChild(IDParam(kSlotInfoPanelHash), 0);
	if (visible)
		ShowWidgetImmediate(panel);
	else
		HideWidgetImmediate(panel);
}

void SaveDataDialog::ShowGuiDialogPart(SceInt32 partId)
{
	if (m_guiDialogId == -1)
		return;
	ui::Widget *part = SceCommonGuiDialog_8947FC23(m_guiDialogId, partId);
	ShowWidgetImmediate(part);
}

void SaveDataDialog::AnimateBusyOrSlotPanel(void)
{
	if (m_overlayPage == NULL)
		return;
	bool hasTarget = (m_targetSlotId != SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID) ||
		!m_targetDirName.empty();
	SceUInt32 widgetHash = hasTarget ? kSlotInfoPanelHash : kEmptyListBannerHash;
	ui::Widget *widget = m_overlayPage->FindChild(IDParam(widgetHash), 0);
	if (widget != NULL) {
		if (widget->FindAnim(0x10000) != NULL) {
			widget->KillAnimType(0x10000);
			widget->KillAnimType(ui::Widget::ANIM_META_ALPHA);
		} else {
			widget->SetMetaAlpha(0.0f);
		}
		ScePafCommon_6CF3A3C8(0.0f, widget, (common::transition::Type)1, true, false);
	}
}

void SaveDataDialog::ShowEmptyListBanner(void)
{
	if (m_overlayPage == NULL)
		return;
	ui::Widget *banner = m_overlayPage->FindChild(IDParam(kEmptyListBannerHash), 0);
	ShowWidgetImmediate(banner);
}

void SaveDataDialog::EnsureListView(const common::SharedPtr<SaveDataSlotList> &list)
{
	if (m_listView == NULL && g_saveDataDialogPlugin != NULL && m_pageWidget != NULL)
		m_listView = new SaveDataListView(g_saveDataDialogPlugin, m_pageWidget);
	if (m_listView != NULL) {
		m_listView->BindSlotList(list, OnListItemActionStatic, this);
		m_listView->Refresh();
		if (list.get() != NULL && list->GetCount() > 0) {
			SceUInt32 focusIdx = list->IsPsp()
				? list->FindPspFocusIndex() : list->FindFocusIndex();
			m_listView->FocusIndex((SceInt32)focusIdx);
		}
	}
}

static SceUInt32 s_savedataSdkVersion = 0;
static SceUInt32 s_savedataAllowedSdkVersion = 0;
static SceInt32 s_savedataSdkLevel = 0;

__attribute__((noinline))
SceInt32 SaveDataCheckSdkVersion(SceUInt32 sdkVersion)
{
	if (s_savedataSdkVersion == 0) {
		s_savedataSdkVersion = SceLibKernel_9F793F84();
		if (s_savedataSdkVersion == 0)
			return -2146432096;
	}
	SceUInt32 allowed = s_savedataAllowedSdkVersion;
	if (allowed == 0) {
		allowed = sceKernelGetAllowedSdkVersionOnSystem();
		s_savedataAllowedSdkVersion = allowed;
		if (allowed == 0)
			return -2146432095;
	}
	if (allowed < sdkVersion)
		return -2146432094;

	SceInt32 level = 0;
	if (sdkVersion >= 0x01500000u) {
		level = 1;
		if (sdkVersion >= 0x01800000u) {
			level = 2;
			if (sdkVersion >= 0x02000000u) {
				level = 3;
				if (sdkVersion >= 0x02100000u) {
					level = (sdkVersion < 0x03300000u) ? 4 : 5;
				}
			}
		}
	}
	s_savedataSdkLevel = level;
	return SCE_OK;
}

__attribute__((noinline))
SceInt32 SaveDataGetSdkLevel(void)
{
	return s_savedataSdkLevel;
}

void SaveDataDialog::OnCancelButtonClickedStatic(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)type;
	(void)handler;
	(void)ev;
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self != NULL)
		self->NotifyResult(SCE_COMMON_DIALOG_RESULT_USER_CANCELED, 0);
}

void SaveDataDialog::UpdateViewState(SceInt32 viewState)
{
	if (m_overlayPage == NULL)
		return;

	ui::Widget *buttonArea = m_overlayPage->FindChild(IDParam(kHeaderButtonAreaHash), 0);
	ui::Widget *headerTitle = m_overlayPage->FindChild(IDParam(kHeaderTitleHash), 0);
	ui::Widget *cancelArea = (m_bgPage != NULL)
		? m_bgPage->FindChild(IDParam(kBgCancelAreaHash), 0) : NULL;
	ui::Widget *slotPanel = m_overlayPage->FindChild(IDParam(kSlotInfoPanelHash), 0);
	ui::Widget *emptyBanner = m_overlayPage->FindChild(IDParam(kEmptyListBannerHash), 0);

	if (m_listView != NULL)
		m_listView->Hide();
	HideWidgetImmediate(emptyBanner);

	if (viewState == 0) {
		HideWidgetImmediate(slotPanel);
		HideWidgetImmediate(buttonArea);
		HideWidgetImmediate(headerTitle);
		if (cancelArea != NULL) {
			HideWidgetImmediate(cancelArea);
			cancelArea->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(NULL, this), true);
		}
	} else if (viewState == 1) {
		if (m_listView != NULL)
			m_listView->Show();
		HideWidgetImmediate(slotPanel);
		ShowWidgetImmediate(buttonArea);
		ShowWidgetImmediate(headerTitle);
		if (cancelArea != NULL) {
			ShowWidgetImmediate(cancelArea);
			cancelArea->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnCancelButtonClickedStatic, this), true);
		}
	} else if (viewState == 2) {
		HideWidgetImmediate(slotPanel);
		ShowWidgetImmediate(buttonArea);
		ShowWidgetImmediate(headerTitle);
		if (cancelArea != NULL) {
			ShowWidgetImmediate(cancelArea);
			cancelArea->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnCancelButtonClickedStatic, this), true);
		}
	} else if (viewState == 3) {
		HideWidgetImmediate(slotPanel);
		HideWidgetImmediate(buttonArea);
		HideWidgetImmediate(headerTitle);
		if (cancelArea != NULL) {
			HideWidgetImmediate(cancelArea);
			cancelArea->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(NULL, this), true);
		}
	}
}

void SaveDataDialog::CloseGuiDialog(SceInt32 expectedDialogId)
{
	SetSlotInfoPanelVisible(false);
	if (m_guiDialogId != -1 && m_guiDialogId == expectedDialogId) {
		SceCommonGuiDialog_BC311DC0(m_guiDialogId);
		m_guiDialogId = -1;
	}
}

void SaveDataDialog::AdjustDialogBoxForSlotPanel(SceInt32 dialogId)
{
	bool showPanel = false;
	SceInt32 sdkLevel = SaveDataGetSdkLevel();
	if (sdkLevel >= 3)
		showPanel = (m_targetSlotId != SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID) ||
			!m_targetDirName.empty();
	else
		showPanel = (m_targetSlotId != SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID);

	if (!showPanel) {
		SetSlotInfoPanelVisible(false);
		return;
	}

	SetSlotInfoPanelVisible(true);
	ui::Widget *body = SceCommonGuiDialog_8947FC23(dialogId, kGuiWidgetTextBody);
	if (body != NULL) {
		body->SetMetaAlpha_core(0.0f);
		Timer *timer = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		body->SetMetaAlpha(1.0f, timer);

		ui::Widget *parent = body->m_parent;
		if (parent != NULL) {
			ui::Box *box = (ui::Box *)parent;
			ui::Box::LayoutVars vars = box->m_layout_vars;
			float minHeight = 120.0f;
			if (SaveDataGetSdkLevel() >= 3) {
				minHeight = (m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
					? 176.0f : 132.0f;
			}
			vars.min_size = math::v4(0.0f, minHeight, 0.0f, 0.0f);
			box->SetLayoutVars(vars);
		}
	}
}

SceInt32 SaveDataDialog::ShowLayoutGuiDialog(const wstring &message,
	const CommonGuiDialogLayout &layout)
{
	if (m_guiDialogId != -1)
		CloseGuiDialog(m_guiDialogId);

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.resourcePlugin = g_saveDataDialogPlugin;
	dlgParam.text = message;
	dlgParam.layout = layout;
	sce_paf_memset(dlgParam.dimmerColor, 0, sizeof(dlgParam.dimmerColor));
	dlgParam.openHandler = new SaveDataGuiDialogOpenHandler(this, m_callbackUserData);
	dlgParam.handler = new SaveDataGuiDialogHandler(this, m_callback, m_callbackUserData);

	m_guiDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);
	if (m_guiDialogId != -1) {
		ui::Widget *rootPart = SceCommonGuiDialog_8947FC23(m_guiDialogId, kGuiWidgetRoot);
		HideWidgetImmediate(rootPart);
	}
	m_guiDialogReady = 0;
	return m_guiDialogId;
}

SceInt32 SaveDataDialog::UpdateVitaParam(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	if (m_guiDialogId != -1)
		return -2146432221;

	m_mode = param->mode;
	if (param->dispType != 0)
		m_dispType = param->dispType;
	m_callback = callback;
	m_callbackUserData = userData;

	SaveDataBuildAppSubDirPaths(param->slotConfParam, &m_appSrcDir, &m_appDstDir);
	SaveDataResolveMountIndex(param->slotConfParam, &m_mountIndex);
	if (param->slotConfParam != NULL && param->slotConfParam->mountPoint != NULL)
		m_mountPoint = *param->slotConfParam->mountPoint;

	const SceAppUtilSaveDataSlot *targetSlot = NULL;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		if (param->fixedParam != NULL)
			targetSlot = &param->fixedParam->targetSlot;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		if (param->listParam != NULL) {
			SetHeaderTitleText((const char *)param->listParam->listTitle);
			if (m_slotList.get() == NULL) {
				m_slotList = common::SharedPtr<SaveDataSlotList>(new SaveDataSlotList());
				m_slotList->SetIsPsp(SCE_FALSE);
				m_slotList->SetItemStyle((SceInt32)param->listParam->itemStyle);
				m_slotList->SetInputSlots(param->listParam->slotList,
					param->listParam->slotListSize);
				m_slotList->Reserve(param->listParam->slotListSize);
				for (SceUInt32 idx = 0; idx < param->listParam->slotListSize; ++idx)
					m_slotList->AddVitaSlot(param->listParam->slotList[idx]);
				m_slotList->SetVitaFocus(param->listParam->focusPos,
					param->listParam->focusId);
			}
			m_slotList->SetSlotConfig(param->slotConfParam);
		}
		break;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		if (param->userMsgParam != NULL)
			targetSlot = &param->userMsgParam->targetSlot;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		if (param->sysMsgParam != NULL)
			targetSlot = &param->sysMsgParam->targetSlot;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		if (param->errorCodeParam != NULL)
			targetSlot = &param->errorCodeParam->targetSlot;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		if (param->progBarParam != NULL)
			targetSlot = &param->progBarParam->targetSlot;
		break;
	default:
		break;
	}

	if (targetSlot != NULL) {
		if (targetSlot->id != m_targetSlotId) {
			ClearFixedSlotIcon();
			UpdateFixedSlotTexts(NULL);
		}
		m_targetSlotId = targetSlot->id;
	}

	if (m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST) {
		UpdateViewState(1);
		if (m_listView != NULL) {
			if (m_slotList.get() != NULL && m_slotList->GetCount() == 0)
				ShowEmptyListBanner();
		} else if (m_slotList.get() != NULL) {
			Job_GetSaveDataList *job = new Job_GetSaveDataList(
				m_slotList, &m_mountPoint, OnVitaListLoaded, this,
				PluginJobQueue::Instance());
			if (job == NULL)
				return -2146432126;
			job->Enqueue();
		}
	} else {
		UpdateViewState((m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED) ? 2 : 3);
		if (targetSlot != NULL) {
			Job_GetSaveDataInfo *job = new Job_GetSaveDataInfo(
				targetSlot->id, &m_mountPoint, targetSlot->emptyParam,
				OnVitaInfoLoaded, this, PluginJobQueue::Instance());
			if (job != NULL)
				job->Enqueue();
		}
	}
	return SCE_OK;
}

SceInt32 SaveDataDialog::UpdatePspParam(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	if (m_guiDialogId != -1)
		return -2146432221;

	m_mode = (SceSaveDataDialogMode)param->mode;
	if (param->dispType != 0) {
		if (param->dispType != 1)
			return SAVEDATA_DIALOG_ERROR_PARAM;
		m_dispType = SCE_SAVEDATA_DIALOG_TYPE_LOAD;
	}
	m_callback = callback;
	m_callbackUserData = userData;

	if (!m_pspMountInitialized) {
		char mountBuf[16];
		SceInt32 mountRet = SceAppUtil_C3CB128B(202, mountBuf);
		if (mountRet != 0 && mountRet != -2146433533)
			return mountRet;
		sce_paf_strncpy(m_pspMountRoot, mountBuf, sizeof(m_pspMountRoot));
		m_pspMountInitialized = SCE_TRUE;
	}

	const char *targetDir = NULL;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		if (param->fixedParam != NULL)
			targetDir = (const char *)param->fixedParam->targetDirName.data;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		if (param->listParam != NULL) {
			SetHeaderTitleText((const char *)param->listParam->listTitle);
			if (m_slotList.get() == NULL) {
				m_slotList = common::SharedPtr<SaveDataSlotList>(new SaveDataSlotList());
				m_slotList->SetIsPsp(SCE_TRUE);
				m_slotList->SetItemStyle((SceInt32)param->listParam->itemStyle);
				m_slotList->Reserve(param->listParam->dirNameListSize);
				for (SceUInt32 idx = 0; idx < param->listParam->dirNameListSize; ++idx) {
					m_slotList->AddPspDirName(
						(const char *)param->listParam->targetDirNameList[idx].data);
				}
				m_slotList->SetPspFocus(param->listParam->focusPos,
					(const char *)param->listParam->focusDirName.data);
			}
		}
		break;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		if (param->userMsgParam != NULL)
			targetDir = (const char *)param->userMsgParam->targetDirName.data;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		if (param->sysMsgParam != NULL)
			targetDir = (const char *)param->sysMsgParam->targetDirName.data;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		if (param->errorCodeParam != NULL)
			targetDir = (const char *)param->errorCodeParam->targetDirName.data;
		break;
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		if (param->progBarParam != NULL)
			targetDir = (const char *)param->progBarParam->targetDirName.data;
		break;
	default:
		break;
	}

	if (targetDir != NULL) {
		if (sce_paf_strncmp(targetDir, m_targetDirName.c_str(), 32) != 0) {
			ClearFixedSlotIcon();
			UpdateFixedSlotTexts(NULL);
		}
		m_targetDirName = targetDir;
	}

	if (m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST) {
		UpdateViewState(1);
		if (m_listView != NULL) {
			if (m_slotList.get() != NULL && m_slotList->GetCount() == 0)
				ShowEmptyListBanner();
		} else if (m_slotList.get() != NULL) {
			Job_GetSaveDataPspInfoList *job = new Job_GetSaveDataPspInfoList(
				m_slotList, m_pspMountRoot, OnPspListLoaded, this,
				PluginJobQueue::Instance());
			if (job == NULL)
				return -2146432126;
			job->Enqueue();
		}
	} else {
		UpdateViewState((m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED) ? 2 : 3);
		if (targetDir != NULL) {
			Job_GetSaveDataPspInfo *job = new Job_GetSaveDataPspInfo(
				targetDir, m_pspMountRoot, 0x7Fu,
				OnPspInfoLoaded, this, PluginJobQueue::Instance());
			if (job != NULL)
				job->Enqueue();
		}
	}
	return SCE_OK;
}

bool SaveDataDialog::IsReadyForMode(SceSaveDataDialogMode mode) const
{
	if (m_pageWidget == NULL)
		return false;
	if (mode == SCE_SAVEDATA_DIALOG_MODE_LIST)
		return (m_slotList.get() != NULL);
	return (mode >= SCE_SAVEDATA_DIALOG_MODE_FIXED &&
		mode <= SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR);
}

SceInt32 SaveDataDialog::ShowUserMessage(const wstring &message, SceUInt32 buttonType)
{
	CommonGuiDialogLayout layout;
	if ((buttonType & SCE_SAVEDATA_DIALOG_BUTTON_TYPE_OK) != 0)
		layout = SceCommonGuiDialog_AF75CA6D;
	else if ((buttonType & SCE_SAVEDATA_DIALOG_BUTTON_TYPE_YESNO) != 0)
		layout = SceCommonGuiDialog_6CD802FC;
	else
		layout = SceCommonGuiDialog_7AEA192C;
	ShowLayoutGuiDialog(message, layout);
	return SCE_OK;
}

SceInt32 SaveDataDialog::FormatSystemMessage(SceSaveDataDialogType dispType,
	SceSaveDataDialogSystemMessageType sysMsgType, SceUInt32 value,
	SaveDataFormattedSystemMessage *outMsg)
{
	if (outMsg == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	outMsg->soundId = 0;
	SceUInt32 dispIdx = ((SceUInt32)dispType < 4u) ? (SceUInt32)dispType : 1u;
	SceUInt32 resHash = 0;

	switch ((SceInt32)sysMsgType) {
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NODATA:
		resHash = kSaveDataResHashes[9][dispIdx];
		outMsg->layout = SceCommonGuiDialog_AF75CA6D;
		outMsg->soundId = 13;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_CONFIRM:
		resHash = kSaveDataResHashes[1][dispIdx];
		outMsg->layout = SceCommonGuiDialog_6CD802FC;
		outMsg->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_OVERWRITE:
		resHash = kSaveDataResHashes[3][dispIdx];
		outMsg->layout = SceCommonGuiDialog_6CD802FC;
		outMsg->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE:
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE: {
		SceUInt32 row = (sysMsgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE) ? 10u : 11u;
		resHash = kSaveDataResHashes[row][dispIdx];
		outMsg->layout = SceCommonGuiDialog_AF75CA6D;
		outMsg->soundId = 13;
		SceUInt32 reqKiB = value;
		if (SaveDataGetSdkLevel() >= 4) {
			SceInt32 cached = sceAppMgrSaveDataGetCachedRequiredSizeKiB();
			reqKiB = (cached >= 0) ? (SceUInt32)cached : 2048u;
		}
		wstring sizeStr;
		MsgDialogFormatSize(&sizeStr, reqKiB);
		if (g_saveDataDialogPlugin != NULL) {
			const wchar_t *fmt = g_saveDataDialogPlugin->GetString(IDParam(resHash));
			if (fmt != NULL)
				outMsg->text = MsgDialogFormat(fmt, sizeStr.c_str());
		}
		return SCE_OK;
	}
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_PROGRESS:
		resHash = (SaveDataGetSdkLevel() >= 2)
			? kSaveDataResHashes[5][dispIdx]
			: kSaveDataResHashes[4][dispIdx];
		outMsg->layout = SceCommonGuiDialog_7AEA192C;
		outMsg->soundId = 0;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_FINISHED:
		resHash = kSaveDataResHashes[2][dispIdx];
		outMsg->layout = SceCommonGuiDialog_AF75CA6D;
		outMsg->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_CONFIRM_CANCEL:
		resHash = kSaveDataResHashes[7][dispIdx];
		outMsg->layout = SceCommonGuiDialog_6CD802FC;
		outMsg->soundId = 12;
		break;
	case SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_FILE_CORRUPTED:
		resHash = kSaveDataResHashes[8][dispIdx];
		outMsg->layout = SceCommonGuiDialog_AF75CA6D;
		outMsg->soundId = 13;
		break;
	case 10:
		resHash = kSaveDataResHashes[12][dispIdx];
		outMsg->layout = SceCommonGuiDialog_AF75CA6D;
		outMsg->soundId = 13;
		break;
	case 11:
		resHash = kSaveDataResHashes[13][dispIdx];
		outMsg->layout = SceCommonGuiDialog_AF75CA6D;
		outMsg->soundId = 13;
		break;
	case 12:
		resHash = kSaveDataResHashes[14][dispIdx];
		outMsg->layout.page = &kNoDataImportPage;
		outMsg->layout.parts = SceCommonGuiDialog_AF75CA6D.parts;
		outMsg->layout.buttons = kNoDataImportButtons;
		outMsg->soundId = 13;
		break;
	default:
		return SAVEDATA_DIALOG_ERROR_PARAM;
	}

	if (g_saveDataDialogPlugin != NULL && resHash != 0) {
		const wchar_t *res = g_saveDataDialogPlugin->GetString(IDParam(resHash));
		outMsg->text = (res != NULL) ? res : L"";
	}
	return SCE_OK;
}

SceInt32 SaveDataDialog::FormatProgressMessage(SceSaveDataDialogType dispType,
	SceSaveDataDialogSystemMessageType sysMsgType, const SceChar8 *userMsg,
	SaveDataFormattedSystemMessage *outMsg)
{
	if (outMsg == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	if (sysMsgType == 0) {
		DecodeUtf8String((const char *)userMsg, &outMsg->text);
		outMsg->layout = SceCommonGuiDialog_A0E0A437;
		return SCE_OK;
	}
	if (sysMsgType != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_PROGRESS)
		return SAVEDATA_DIALOG_ERROR_PARAM;

	SceUInt32 dispIdx = ((SceUInt32)dispType < 4u) ? (SceUInt32)dispType : 1u;
	SceUInt32 resHash = (SaveDataGetSdkLevel() >= 2)
		? kSaveDataResHashes[5][dispIdx]
		: kSaveDataResHashes[4][dispIdx];
	if (g_saveDataDialogPlugin != NULL) {
		const wchar_t *res = g_saveDataDialogPlugin->GetString(IDParam(resHash));
		outMsg->text = (res != NULL) ? res : L"";
	}
	outMsg->layout = SceCommonGuiDialog_A0E0A437;
	return SCE_OK;
}

SceInt32 SaveDataDialog::ShowSystemMessage(SceSaveDataDialogSystemMessageType sysMsgType,
	SceUInt32 value)
{
	if (sysMsgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE ||
	    sysMsgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE) {
		if (!SaveDataIsMediaAvailable("savedata0:")) {
			ShowErrorCode(SAVEDATA_DIALOG_ERROR_NO_MEMORY_CARD);
			return SCE_OK;
		}
	}

	SaveDataFormattedSystemMessage formatted;
	SceInt32 ret = FormatSystemMessage(m_dispType, sysMsgType, value, &formatted);
	if (ret < 0)
		return ret;

	ShowLayoutGuiDialog(formatted.text, formatted.layout);

	if (formatted.soundId != 0 && Framework::Instance() != NULL)
		Framework::Instance()->PlayCommonSE(formatted.soundId, 1.0f, false);

	if (sysMsgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE &&
	    m_guiDialogId != -1) {
		ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_guiDialogId, kGuiWidgetButtonOk);
		HideWidgetImmediate(btn);
	}

	SendSystemMessageNotification(sysMsgType);
	return SCE_OK;
}

SceInt32 SaveDataDialog::ShowErrorCode(SceInt32 errorCode)
{
	CommonGuiMessageDialogParam dlgParam;
	dlgParam.type = errorCode;
	dlgParam.option.flags = 2;
	dlgParam.buttonCount = 1;
	dlgParam.resourcePlugin = g_saveDataDialogPlugin;
	sce_paf_memset(dlgParam.dimmerColor, 0, sizeof(dlgParam.dimmerColor));

	if (g_saveDataDialogPlugin != NULL) {
		SceUInt32 dispIdx = ((SceUInt32)m_dispType < 4u) ? (SceUInt32)m_dispType : 1u;
		const wchar_t *res = g_saveDataDialogPlugin->GetString(
			IDParam(kSaveDataResHashes[6][dispIdx]));
		if (res != NULL)
			dlgParam.message = res;
	}

	if (m_guiDialogId != -1)
		CloseGuiDialog(m_guiDialogId);

	SendErrorCodeNotification(errorCode);
	m_guiDialogReady = 0;
	dlgParam.openHandler = new SaveDataMessageDialogOpenHandler(this, m_callbackUserData);
	dlgParam.handler = new SaveDataGuiDialogHandler(this, m_callback, m_callbackUserData);
	m_guiDialogId = SceCommonGuiDialog_20B141F1(&dlgParam);

	AnimateBusyOrSlotPanel();
	if (m_guiDialogId != -1) {
		ui::Widget *rootPart = SceCommonGuiDialog_8947FC23(m_guiDialogId, kGuiWidgetRoot);
		HideWidgetImmediate(rootPart);
	}
	m_guiDialogReady = 1;
	AdjustDialogBoxForSlotPanel(m_guiDialogId);
	ShowGuiDialogPart(kGuiWidgetRoot);
	if (m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
		ResetProgressBar();
	return SCE_OK;
}

SceInt32 SaveDataDialog::ShowProgressBar(const wstring &message, SceUInt32 barType)
{
	(void)barType;
	m_progressRate = 0;
	ShowLayoutGuiDialog(message, SceCommonGuiDialog_A0E0A437);
	return SCE_OK;
}

void SaveDataDialog::IncrementProgressBar(SceSaveDataDialogProgressBarTarget target,
	SceUInt32 delta)
{
	if (target != SCE_SAVEDATA_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT)
		return;
	SceUInt32 nextRate = m_progressRate + delta;
	if (nextRate > 100)
		nextRate = 100;
	m_progressRate = nextRate;
	if (m_guiDialogId == -1 || m_guiDialogReady != 1)
		return;
	ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(m_guiDialogId, kGuiWidgetProgressBar);
	if (barWidget != NULL)
		((ui::ProgressBar *)barWidget)->SetValue((float)nextRate);
}

void SaveDataDialog::SetProgressBarValue(SceSaveDataDialogProgressBarTarget target,
	SceUInt32 rate)
{
	if (target != SCE_SAVEDATA_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT)
		return;
	if (rate > 100)
		rate = 100;
	m_progressRate = rate;
	if (m_guiDialogId == -1 || m_guiDialogReady != 1)
		return;
	ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(m_guiDialogId, kGuiWidgetProgressBar);
	if (barWidget != NULL)
		((ui::ProgressBar *)barWidget)->SetValue((float)rate);
}

void SaveDataDialog::ResetProgressBar(void)
{
	m_progressRate = 0;
	if (m_guiDialogId == -1 || m_guiDialogReady != 1)
		return;
	ui::Widget *barWidget = SceCommonGuiDialog_8947FC23(m_guiDialogId, kGuiWidgetProgressBar);
	if (barWidget != NULL)
		((ui::ProgressBar *)barWidget)->SetValue(0.0f);
}

void SaveDataDialog::OnSlotUpdated(SceAppUtilSaveDataSlotId slotId)
{
	if (m_isPsp)
		return;
	bool matchesTarget = (m_targetSlotId == slotId);
	bool inList = (m_slotList.get() != NULL && m_slotList->FindSlotIndex(slotId) >= 0);
	if (!matchesTarget && !inList)
		return;
	Job_GetSaveDataSlotParam *job = new Job_GetSaveDataSlotParam(
		slotId, &m_mountPoint, OnSlotParamUpdated, this, PluginJobQueue::Instance());
	if (job != NULL)
		job->Enqueue();
}

void SaveDataDialog::BeginClose(bool isAborted)
{
	if (isAborted)
		s_abortPending = true;
	m_isClosing = true;
	CloseGuiDialog(m_guiDialogId);
	NotifyResult(s_abortPending ? SCE_COMMON_DIALOG_RESULT_ABORTED : SCE_COMMON_DIALOG_RESULT_OK,
		s_abortPending ? 3 : 0);
}

void SaveDataDialog::SendSystemMessageNotification(
	SceSaveDataDialogSystemMessageType sysMsgType)
{
	for (SceSize idx = 0; kSysMsgNotifications[idx].sysMsgType != 0; ++idx) {
		if (kSysMsgNotifications[idx].sysMsgType == (SceInt32)sysMsgType) {
			AppmgrNotificationRequest req;
			sce_paf_memset(&req, 0, sizeof(req));
			sce_paf_snprintf((char *)req.payload, sizeof(req.payload),
				"SaveDataDialog:\nSystem Message -\n%s",
				kSysMsgNotifications[idx].label);
			sceAppMgrSendNotificationRequest(&req, 1);
			break;
		}
	}
}

void SaveDataDialog::SendErrorCodeNotification(SceInt32 errorCode)
{
	AppmgrNotificationRequest req;
	sce_paf_memset(&req, 0, sizeof(req));
	sce_paf_snprintf((char *)req.payload, sizeof(req.payload),
		"SaveDataDialog:\nError Code - 0x%x", (unsigned int)errorCode);
	sceAppMgrSendNotificationRequest(&req, 1);
}

void SaveDataDialog::NotifyResult(SceInt32 result, SceInt32 buttonAction)
{
	if (m_callback != NULL)
		m_callback(result, m_mode, buttonAction, &m_selectedSlot, m_callbackUserData);
}

void SaveDataDialog::HandleGuiDialogButton(SceInt32 dialogValue, SceInt32 button)
{
	CloseGuiDialog(dialogValue);
	NotifyResult(SCE_COMMON_DIALOG_RESULT_OK, button);
}

void SaveDataDialog::HandleGuiDialogOpened(SceInt32 dialogId)
{
	m_guiDialogReady = 1;
	AdjustDialogBoxForSlotPanel(dialogId);
	ShowGuiDialogPart(kGuiWidgetRoot);
	AnimateBusyOrSlotPanel();
	if (m_mode == SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR)
		ResetProgressBar();
}

void SaveDataDialog::HandleListItemAction(ui::ListItem *item, SceInt32 actionType,
	const SaveDataListEntry *entry)
{
	if (entry == NULL)
		return;

	if (actionType == 1) {
		intrusive_ptr<graph::Surface> cachedSurf;
		if (item != NULL) {
			ui::Widget *imgBtn = item->FindChild(IDParam((uint32_t)0x7C79BF10u), 0);
			if (imgBtn != NULL)
				imgBtn->GetTexture(cachedSurf, 3, 0);
		}
		if (m_isPsp) {
			m_pendingDetailIcon = cachedSurf;
			common::EncodedString dirEnc;
			ScePafMisc_7709D1B2(&dirEnc, entry->dirName,
				common::EncodedString::Encoding_Utf16);
			const char *dirUtf8 = ScePafMisc_A7C6AF5C(&dirEnc);
			if (dirUtf8 != NULL) {
				Job_GetSaveDataPspInfo *job = new Job_GetSaveDataPspInfo(
					dirUtf8, m_pspMountRoot, 0x77u,
					OnPspDetailInfoLoaded, this, PluginJobQueue::Instance());
				if (job != NULL) {
					job->Enqueue();
				} else {
					m_pendingDetailIcon = intrusive_ptr<graph::Surface>();
				}
			} else {
				m_pendingDetailIcon = intrusive_ptr<graph::Surface>();
			}
			ScePafMisc_B45A7521(&dirEnc);
			return;
		}
		if (m_detailView == NULL && g_saveDataDialogPlugin != NULL) {
			m_detailView = new SaveDataDetailView(g_saveDataDialogPlugin,
				m_pageWidget, OnDetailClosedStatic, this);
		}
		if (m_detailView != NULL) {
			m_detailView->SetVitaSlot(0, entry);
			string resolvedIcon;
			SaveDataResolveIconPath(m_appSrcDir, m_appDstDir, m_mountIndex,
				entry->iconPath.c_str(), &resolvedIcon);
			m_detailView->SetIconCache(cachedSurf, resolvedIcon.c_str());
			ui::Widget *detailWidget = m_detailView->Open();
			if (m_listView != NULL) {
				m_listView->PushDetailWidget(detailWidget);
				m_listView->Hide();
			}
		}
		return;
	}

	if (m_isPsp)
		SaveDataConvertPspSlotResult(entry, &m_selectedSlot);
	else
		SaveDataConvertVitaSlotResult(entry, &m_selectedSlot);
	NotifyResult(SCE_COMMON_DIALOG_RESULT_OK, 2);
}

void SaveDataDialog::OnPspDetailInfoLoaded(SceInt32 result,
	const SaveDataDialogSlotResultInfo &slotInfo, void *userData)
{
	(void)result;
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self == NULL)
		return;

	if (self->m_detailView == NULL && g_saveDataDialogPlugin != NULL) {
		self->m_detailView = new SaveDataDetailView(g_saveDataDialogPlugin,
			self->m_pageWidget, OnDetailClosedStatic, self);
	}
	if (self->m_detailView != NULL) {
		SaveDataListEntry detailEntry;
		detailEntry.slotId = slotInfo.slotId;
		detailEntry.existState = slotInfo.existState;
		detailEntry.title = slotInfo.title;
		detailEntry.subTitle = slotInfo.subTitle;
		detailEntry.detail = slotInfo.detail;
		detailEntry.dirName = slotInfo.dirName;
		detailEntry.iconPath = slotInfo.iconPath;
		detailEntry.userParam = slotInfo.userParam;
		detailEntry.modifiedTime = slotInfo.modifiedTime;
		detailEntry.sizeKiB = slotInfo.sizeKiB;
		self->m_detailView->SetPspSlot(0, &detailEntry);
		self->m_detailView->SetIconCache(self->m_pendingDetailIcon,
			slotInfo.iconPath.c_str());
		ui::Widget *detailWidget = self->m_detailView->Open();
		if (self->m_listView != NULL) {
			self->m_listView->PushDetailWidget(detailWidget);
			self->m_listView->Hide();
		}
	}
	self->m_pendingDetailIcon = intrusive_ptr<graph::Surface>();
}

void SaveDataDialog::HandleDetailClosed(SceInt32 result, ui::Widget *sourceWidget)
{
	(void)result;
	(void)sourceWidget;
	if (m_detailView != NULL)
		m_detailView->Close();
	if (m_listView != NULL) {
		m_listView->PopDetailWidget();
		m_listView->Show();
	}
}

void SaveDataDialog::OnVitaInfoLoaded(SceInt32 result,
	const SaveDataDialogSlotResultInfo &slotInfo, void *userData)
{
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self == NULL || s_abortPending || result == 1)
		return;

	if (result == -22) {
		result = SCE_OK;
	} else if (self->m_targetSlotId == slotInfo.slotId) {
		self->m_selectedSlot = slotInfo;
		self->LoadFixedSlotIcon(&self->m_selectedSlot);
		self->UpdateFixedSlotTexts(&self->m_selectedSlot);
	}
	if (self->m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED)
		self->NotifyResult(result, 0);
}

void SaveDataDialog::OnSlotParamUpdated(SceInt32 result,
	const SaveDataDialogSlotResultInfo &slotInfo, void *userData)
{
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self == NULL || s_abortPending || result == 1)
		return;

	if (self->m_targetSlotId == slotInfo.slotId) {
		SaveDataListEntry updatedEntry;
		updatedEntry.slotId = slotInfo.slotId;
		updatedEntry.existState = (result == SCE_OK) ? 1 : 0;
		updatedEntry.rawSlotParam.status = (SceAppUtilSaveDataSlotStatus)slotInfo.status;
		updatedEntry.rawSlotParam.userParam = slotInfo.userParam;
		updatedEntry.rawSlotParam.sizeKiB = slotInfo.sizeKiB;
		updatedEntry.rawSlotParam.modifiedTime = slotInfo.modifiedTime;
		string utf8Tmp;
		common::Utf16ToUtf8(slotInfo.title, &utf8Tmp);
		sce_paf_strncpy((char *)updatedEntry.rawSlotParam.title, utf8Tmp.c_str(),
			sizeof(updatedEntry.rawSlotParam.title) - 1);
		common::Utf16ToUtf8(slotInfo.subTitle, &utf8Tmp);
		sce_paf_strncpy((char *)updatedEntry.rawSlotParam.subTitle, utf8Tmp.c_str(),
			sizeof(updatedEntry.rawSlotParam.subTitle) - 1);
		common::Utf16ToUtf8(slotInfo.detail, &utf8Tmp);
		sce_paf_strncpy((char *)updatedEntry.rawSlotParam.detail, utf8Tmp.c_str(),
			sizeof(updatedEntry.rawSlotParam.detail) - 1);
		sce_paf_strncpy((char *)updatedEntry.rawSlotParam.iconPath,
			slotInfo.iconPath.c_str(),
			sizeof(updatedEntry.rawSlotParam.iconPath) - 1);
		SaveDataDialogSlotResultInfo converted;
		if (SaveDataConvertVitaSlotResult(&updatedEntry, &converted) >= 0)
			self->m_selectedSlot = converted;
		if (self->m_selectedSlot.existState != 0) {
			self->LoadFixedSlotIcon(&self->m_selectedSlot);
			self->UpdateFixedSlotTexts(&self->m_selectedSlot);
		}
	}

	if (self->m_slotList.get() != NULL) {
		SceInt32 idx = self->m_slotList->FindSlotIndex(slotInfo.slotId);
		if (idx >= 0) {
			SaveDataListEntry *entry = self->m_slotList->GetEntry((SceSize)idx);
			if (entry != NULL) {
				if (result == SCE_OK) {
					entry->existState = 1;
					entry->title = slotInfo.title;
					entry->subTitle = slotInfo.subTitle;
					entry->detail = slotInfo.detail;
					entry->iconPath = slotInfo.iconPath;
					entry->status = slotInfo.status;
					entry->userParam = slotInfo.userParam;
					entry->modifiedTime = slotInfo.modifiedTime;
					entry->sizeKiB = slotInfo.sizeKiB;
					if (self->m_listView != NULL)
						self->m_listView->RefreshEntry((SceSize)idx);
				} else if (entry->isEmptyCustom) {
					entry->existState = 2;
					if (self->m_listView != NULL)
						self->m_listView->RefreshEntry((SceSize)idx);
				} else {
					entry->existState = 0;
					self->m_slotList->RemoveEntry((SceUInt32)idx);
					if (self->m_listView != NULL)
						self->m_listView->Refresh();
					if (self->m_mode == SCE_SAVEDATA_DIALOG_MODE_LIST &&
					    self->m_slotList->GetCount() == 0)
						self->ShowEmptyListBanner();
				}
			}
		}
	}
}

void SaveDataDialog::OnVitaListLoaded(SceInt32 result,
	common::SharedPtr<SaveDataSlotList> list, void *userData)
{
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self == NULL || s_abortPending || result == 1)
		return;
	if (result >= 0) {
		if (list.get() != NULL && list->GetCount() == 0)
			self->ShowEmptyListBanner();
		self->EnsureListView(list);
	} else {
		self->NotifyResult(result, 0);
	}
}

void SaveDataDialog::OnPspInfoLoaded(SceInt32 result,
	const SaveDataDialogSlotResultInfo &slotInfo, void *userData)
{
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self == NULL || s_abortPending || result == 1)
		return;

	if (result == -22) {
		result = SCE_OK;
	} else if (result == SCE_OK) {
		self->m_selectedSlot = slotInfo;
		self->LoadFixedSlotIcon(&self->m_selectedSlot);
		self->UpdatePspFixedSlotTexts(&self->m_selectedSlot);
	} else if (SaveDataGetSdkLevel() >= 4) {
		self->m_selectedSlot = slotInfo;
	}
	if (self->m_mode == SCE_SAVEDATA_DIALOG_MODE_FIXED)
		self->NotifyResult(result, 0);
}

void SaveDataDialog::OnPspListLoaded(SceInt32 result,
	common::SharedPtr<SaveDataSlotList> list, void *userData)
{
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self == NULL || s_abortPending || result == 1)
		return;
	if (result >= 0) {
		if (list.get() != NULL && list->GetCount() == 0)
			self->ShowEmptyListBanner();
		self->EnsureListView(list);
	} else {
		self->NotifyResult(result, 0);
	}
}

void SaveDataDialog::OnListItemActionStatic(ui::ListItem *item, SceInt32 actionType,
	const SaveDataListEntry *entry, void *userData)
{
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self != NULL)
		self->HandleListItemAction(item, actionType, entry);
}

void SaveDataDialog::OnDetailClosedStatic(SceInt32 result, ui::Widget *sourceWidget,
	void *userData)
{
	SaveDataDialog *self = (SaveDataDialog *)userData;
	if (self != NULL)
		self->HandleDetailClosed(result, sourceWidget);
}

SceInt32 OpenVitaSaveDataDialog(const SceSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	SceInt32 ret = SCE_OK;
	if (s_saveDataDialogInstance != NULL) {
		ret = s_saveDataDialogInstance->UpdateVitaParam(param, callback, userData);
		if (ret < 0)
			return ret;
	} else {
		s_saveDataDialogInstance = new SaveDataDialog(param, callback, userData);
	}
	if (s_saveDataDialogInstance == NULL ||
	    !s_saveDataDialogInstance->IsReadyForMode(param->mode))
		return SAVEDATA_DIALOG_ERROR_NOT_READY;

	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		return SCE_OK;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG: {
		wstring msgText;
		if (param->userMsgParam != NULL)
			DecodeUtf8String((const char *)param->userMsgParam->msg, &msgText);
		return s_saveDataDialogInstance->ShowUserMessage(msgText,
			param->userMsgParam->buttonType);
	}
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG: {
		SceSaveDataDialogSystemMessageType sysType = param->sysMsgParam->sysMsgType;
		if (sysType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE ||
		    sysType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE) {
			if (!SaveDataIsMediaAvailable("savedata0:"))
				return s_saveDataDialogInstance->ShowErrorCode(
					SAVEDATA_DIALOG_ERROR_NO_MEMORY_CARD);
		}
		return s_saveDataDialogInstance->ShowSystemMessage(
			sysType, param->sysMsgParam->value);
	}
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		return s_saveDataDialogInstance->ShowErrorCode(param->errorCodeParam->errorCode);
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR: {
		SaveDataFormattedSystemMessage formatted;
		SceInt32 fmtRet = s_saveDataDialogInstance->FormatProgressMessage(
			s_saveDataDialogInstance->GetDispType(),
			param->progBarParam->sysMsgParam.sysMsgType,
			param->progBarParam->msg, &formatted);
		if (fmtRet < 0)
			return fmtRet;
		return s_saveDataDialogInstance->ShowProgressBar(formatted.text,
			param->progBarParam->barType);
	}
	default:
		return SAVEDATA_DIALOG_ERROR_INTERNAL;
	}
}

SceInt32 OpenPspSaveDataDialog(const ScePspSaveDataDialogParam *param,
	SaveDataDialogResultCallback callback, void *userData)
{
	if (s_saveDataDialogInstance == NULL) {
		s_saveDataDialogInstance = new SaveDataDialog(param, callback, userData);
		if (s_saveDataDialogInstance == NULL)
			return SAVEDATA_DIALOG_ERROR_NOT_READY;
	} else {
		SceInt32 ret = s_saveDataDialogInstance->UpdatePspParam(param, callback, userData);
		if (ret != SCE_OK)
			return ret;
	}

	SceSaveDataDialogMode mode = (SceSaveDataDialogMode)param->mode;
	if (!s_saveDataDialogInstance->IsReadyForMode(mode))
		return SAVEDATA_DIALOG_ERROR_NOT_READY;

	switch (mode) {
	case SCE_SAVEDATA_DIALOG_MODE_LIST:
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		return SCE_OK;
	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG: {
		wstring msgText;
		if (param->userMsgParam != NULL)
			DecodeUtf8String((const char *)param->userMsgParam->msg, &msgText);
		return s_saveDataDialogInstance->ShowUserMessage(msgText,
			param->userMsgParam->buttonType);
	}
	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG: {
		SceSaveDataDialogSystemMessageType sysType =
			(SceSaveDataDialogSystemMessageType)param->sysMsgParam->sysMsgType;
		if (sysType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE ||
		    sysType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE) {
			if (!SaveDataIsMediaAvailable("savedata0:"))
				return s_saveDataDialogInstance->ShowErrorCode(
					SAVEDATA_DIALOG_ERROR_NO_MEMORY_CARD);
		}
		return s_saveDataDialogInstance->ShowSystemMessage(
			sysType, param->sysMsgParam->value);
	}
	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		return s_saveDataDialogInstance->ShowErrorCode(param->errorCodeParam->errorCode);
	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR: {
		SaveDataFormattedSystemMessage formatted;
		SceInt32 fmtRet = s_saveDataDialogInstance->FormatProgressMessage(
			s_saveDataDialogInstance->GetDispType(),
			(SceSaveDataDialogSystemMessageType)param->progBarParam->sysMsgParam.sysMsgType,
			param->progBarParam->msg, &formatted);
		if (fmtRet < 0)
			return fmtRet;
		return s_saveDataDialogInstance->ShowProgressBar(formatted.text,
			param->progBarParam->barType);
	}
	default:
		return SAVEDATA_DIALOG_ERROR_INTERNAL;
	}
}

SceInt32 CloseSaveDataDialog(bool isAborted)
{
	if (s_saveDataDialogInstance != NULL)
		s_saveDataDialogInstance->BeginClose(isAborted);
	return SCE_OK;
}

SceInt32 DestroySaveDataDialog(void)
{
	if (s_saveDataDialogInstance != NULL) {
		delete s_saveDataDialogInstance;
		s_saveDataDialogInstance = NULL;
	}
	s_abortPending = false;
	return SCE_OK;
}

SaveDataDialog *GetSaveDataDialogInstance(void)
{
	return s_saveDataDialogInstance;
}
