/*
 * SceSaveDataDialogPlugin: SaveDataDetailView and DetailItemFactory implementation.
 */
#include <scetypes.h>
#include <std/string.h>
#include <math/math.h>
#include <timer/timer.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_list_item.h>
#include "savedata_detail_view.h"

using namespace paf;

namespace {

/* Page and widget ID hashes for SaveDataDetailView */
static const SceUInt32 kPageListHash = 0x7E7AB560u;
static const SceUInt32 kPageBgNewSdkHash = 0x84629321u;
static const SceUInt32 kPageBgOldSdkHash = 0x9573096Eu;
static const SceUInt32 kWidgetBackButtonHash = 0xC3E20ECFu;
static const SceUInt32 kWidgetCancelButtonHash = 0x1B5E327Fu;
static const SceUInt32 kWidgetDetailListHash = 0xE72FDD61u;
static const SceUInt32 kWidgetListContainerHash = 0x6062F24Bu;
static const SceUInt32 kWidgetItemBodyHash = 0xD27D3DDDu;
static const SceUInt32 kWidgetHeaderTitleHash = 0x72A5B778u;
static const SceUInt32 kWidgetHeaderIconHash = 0xB5279328u;
static const SceUInt32 kWidgetRowLabelHash = 0x377CAD88u;
static const SceUInt32 kWidgetRowValueHash = 0x0AA5684Cu;

/* Template and item widget hashes */
static const SceUInt32 kTmplHeaderNewSdkHash = 0xAE2FA428u;
static const SceUInt32 kTmplHeaderOldSdkHash = 0xB9CF4CC1u;
static const SceUInt32 kItemHeaderHash = 0x6C1F5839u;
static const SceUInt32 kTmplRowNewSdkHash = 0x4D395136u;
static const SceUInt32 kTmplRowOldSdkHash = 0x72463716u;
static const SceUInt32 kItemRowHash = 0x56D3D98Eu;

/* String and texture resource hashes */
static const SceUInt32 kDefaultIconTexHash = 0x850A3D14u;
static const SceUInt32 kStrDateHash = 0xBCD53A45u;
static const SceUInt32 kStrSizeHash = 0x29C686ECu;
static const SceUInt32 kStrDetailHash = 0x05FB0FF1u;
static const SceUInt32 kStrSubTitleHash = 0x0BB94ACAu;
static const SceUInt32 kStrDashHash = 0xAF471967u;

static const SceInt32 kEventButtonDecide = 0x10000008;
static const SceInt32 kEventTextSizeChanged = 0x100004;

static bool s_detailViewDestroyed = false;

struct DetailTextLayoutArg {
	ui::listview::ItemFactory::CreateParam createParam;
	Plugin *plugin;
};

class DetailItemFactory : public ui::listview::ItemFactory {
public:
	DetailItemFactory(Plugin *plugin, SaveDataDetailView *detailView)
		: m_plugin(plugin)
		, m_detailView(detailView)
		, m_reserved(0)
	{
		s_detailViewDestroyed = false;
	}

	virtual ~DetailItemFactory()
	{
	}

	virtual ui::ListItem *Create(CreateParam &param)
	{
		Plugin *plugin = m_plugin;
		DetailTextLayoutArg *arg = new DetailTextLayoutArg();
		arg->createParam = param;
		arg->plugin = plugin;

		ui::Widget *itemWidget = NULL;
		if (param.m_cell != 0) {
			Plugin::TemplateOpenParam openParam;
			SceUInt32 tmplHash = (GetSaveDataSdkVersionLevel() != 0)
				? kTmplRowNewSdkHash : kTmplRowOldSdkHash;
			plugin->TemplateOpen(param.m_parent, IDParam(tmplHash), openParam);
			itemWidget = param.m_parent->FindChild(IDParam(kItemRowHash), 0);
		} else {
			Plugin::TemplateOpenParam openParam;
			SceUInt32 tmplHash = (GetSaveDataSdkVersionLevel() != 0)
				? kTmplHeaderNewSdkHash : kTmplHeaderOldSdkHash;
			plugin->TemplateOpen(param.m_parent, IDParam(tmplHash), openParam);
			itemWidget = param.m_parent->FindChild(IDParam(kItemHeaderHash), 0);
		}

		ui::ListItem *listItem = static_cast<ui::ListItem *>(itemWidget);
		if (s_detailViewDestroyed)
			return listItem;

		listItem->m_name = IDParam("");
		math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		listItem->SetSize(cellSize, NULL, 65540, 0, 0.0f, NULL, NULL);

		ui::Widget *body = listItem->FindChild(IDParam(kWidgetItemBodyHash), 0);
		body->m_draw_before_children = true;

		if (param.m_cell != 0) {
			ui::Widget *labelWidget = body->FindChild(IDParam(kWidgetRowLabelHash), 0);
			static_cast<ui::Text *>(labelWidget)->SetLayoutAttribute(
				(graph::TextLayoutAttribute)15, true);
			wstring labelText;
			common::Utf8ToUtf16(m_detailView->m_labels[param.m_cell], &labelText, 8);
			labelWidget->SetString(labelText);

			ui::Widget *valueWidget = body->FindChild(IDParam(kWidgetRowValueHash), 0);
			wstring valueText;
			common::Utf8ToUtf16(m_detailView->m_values[param.m_cell], &valueText, 8);
			valueWidget->SetString(valueText);
			static_cast<ui::Text *>(valueWidget)->SetLayoutAttribute(
				(graph::TextLayoutAttribute)13, true);
			valueWidget->AddEventListener(kEventTextSizeChanged,
				new ui::EventCBListener(SaveDataDetailView::OnDetailTextSizeChanged, arg),
				false);
		} else {
			ui::Widget *titleWidget = body->FindChild(IDParam(kWidgetHeaderTitleHash), 0);
			wstring titleText;
			common::Utf8ToUtf16(m_detailView->m_values[param.m_cell], &titleText, 8);
			titleWidget->SetString(titleText);
			titleWidget->AddEventListener(kEventTextSizeChanged,
				new ui::EventCBListener(SaveDataDetailView::OnDetailTextSizeChanged, arg),
				false);

			ui::Widget *iconWidget = body->FindChild(IDParam(kWidgetHeaderIconHash), 0);
			m_detailView->LoadDetailIcon(iconWidget);
		}

		return listItem;
	}

	Plugin *m_plugin;
	SaveDataDetailView *m_detailView;
	SceInt32 m_reserved;
};

static inline __attribute__((always_inline)) string GetPluginUtf8String(
	Plugin *plugin, SceUInt32 strHash)
{
	const wchar_t *ws = plugin->GetString(IDParam(strHash));
	wstring wide(ws != NULL ? ws : L"");
	string utf8;
	common::Utf16ToUtf8(wide, &utf8);
	return utf8;
}

} /* anonymous namespace */

void SaveDataDetailView::LoadDetailIcon(ui::Widget *iconWidget)
{
	intrusive_ptr<graph::Surface> cachedSurface = m_iconSurface;
	if (cachedSurface.get() != NULL) {
		iconWidget->SetTexture(cachedSurface);
		math::v4 size((float)cachedSurface->GetWidth(), (float)cachedSurface->GetHeight(), 0.0f, 0.0f);
		iconWidget->SetSize(size, NULL, 65540, 0, 0.0f, NULL, NULL);
		PluginJobQueue::CancelSlotJob(PluginJobQueue::SLOT_IMAGE_DECODE);
	} else {
		common::SharedPtr<SaveDataImageRequest> req(new SaveDataImageRequest());
		if (req.get() != NULL)
			req->path = m_iconPath;

		intrusive_ptr<graph::Surface> fallback = m_plugin->GetTexture(IDParam(kDefaultIconTexHash));
		Job_ImageDecode *job = new Job_ImageDecode(req, NULL, -1, fallback,
			PluginJobQueue::Instance());
		if (job != NULL) {
			SaveDataImageDecodeOption opt;
			sce_paf_memset(&opt, 0, sizeof(opt));
			opt.scale.w = 160;
			opt.scale.h = 90;
			opt.resizeType = (GetSaveDataSdkVersionLevel() >= 5) ? 1 : 2;
			job->SetOption(opt);
			job->SetCallback(OnIconDecoded, this);
			job->Enqueue();
		}

		intrusive_ptr<graph::Surface> nullSurf;
		iconWidget->SetTexture(nullSurf);
		iconWidget->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

SaveDataDetailView::SaveDataDetailView(Plugin *plugin, ui::Widget *parentWidget,
	SaveDataDetailCloseCallback closeCb, void *closeUserData)
	: m_rowCount(0)
	, m_vitaEntry(NULL)
	, m_unusedArg(NULL)
	, m_plugin(plugin)
	, m_parentWidget(parentWidget)
	, m_unusedWidget(NULL)
	, m_listView(NULL)
	, m_unusedFactory(NULL)
	, m_backButton(NULL)
	, m_unusedPtr(NULL)
	, m_iconPath("")
	, m_iconSurface()
	, m_unusedState(0)
	, m_unusedFlag(0)
	, m_closeCb(closeCb)
	, m_closeUserData(closeUserData)
{
}

SaveDataDetailView::~SaveDataDetailView()
{
	m_unusedFactory = NULL;
	s_detailViewDestroyed = true;
}

void SaveDataDetailView::BuildDetailList(void)
{
	SceUInt32 rowCount;
	if (m_vitaEntry != NULL)
		rowCount = (m_vitaEntry->slotParam.sizeKiB != 0) ? 4u : 3u;
	else
		rowCount = (SceUInt32)m_rowCount;

	m_listView->Hide(0xff, new Timer(0.0f), NULL, 0.0f);
	m_listView->Clear();
	m_listView->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
	math::v2 margin(480.0f, 480.0f);
	m_listView->SetGenerateMargin(margin);

	DetailItemFactory *factory = new DetailItemFactory(m_plugin, this);
	m_listView->SetItemFactory(factory);
	m_listView->InsertSegment(0, 1);
	m_listView->SetSegmentLayoutType(0, ui::ListView::LAYOUT_TYPE_LIST);
	math::v4 defaultSize(660.0f, 70.0f, 0.0f, 0.0f);
	m_listView->SetCellSizeDefault(0, defaultSize);
	m_listView->InsertCell(0, 0, rowCount);
	m_listView->Show(0xff, new Timer(0.0f), NULL, 0.0f);
}

void SaveDataDetailView::InitVitaLabels(void)
{
	if (m_vitaEntry == NULL)
		return;

	m_labels[1] = GetPluginUtf8String(m_plugin, kStrDateHash);
	SceInt32 detailRow = 2;
	if (m_vitaEntry->slotParam.sizeKiB != 0) {
		m_labels[2] = GetPluginUtf8String(m_plugin, kStrSizeHash);
		detailRow = 3;
	}
	m_labels[detailRow] = GetPluginUtf8String(m_plugin, kStrDetailHash);
}

void SaveDataDetailView::UpdateRightFocusLink(bool enable, Plugin *plugin)
{
	if (plugin == NULL)
		return;

	ui::Widget *backButton = NULL;
	ui::Widget *listPage = plugin->PageRoot(IDParam(kPageListHash));
	if (listPage != NULL)
		backButton = listPage->FindChild(IDParam(kWidgetBackButtonHash), 0);

	SceUInt32 bgHash = (GetSaveDataSdkVersionLevel() != 0)
		? kPageBgNewSdkHash : kPageBgOldSdkHash;
	ui::Widget *cancelButton = NULL;
	ui::Widget *bgPage = plugin->PageRoot(IDParam(bgHash));
	if (bgPage != NULL)
		cancelButton = bgPage->FindChild(IDParam(kWidgetCancelButtonHash), 0);

	if (backButton != NULL && backButton->m_focuser != NULL) {
		ui::FocusDirectionWidget *dir = backButton->m_focuser->GetDirectionWidget();
		dir->m_widget[3] = enable ? cancelButton : NULL;
	}
	if (cancelButton != NULL && cancelButton->m_focuser != NULL) {
		ui::FocusDirectionWidget *dir = cancelButton->m_focuser->GetDirectionWidget();
		dir->m_widget[3] = enable ? cancelButton : NULL;
	}
}

void SaveDataDetailView::UpdateCancelLeftFocusLink(bool enable)
{
	ui::Widget *backButton = NULL;
	if (enable) {
		ui::Widget *listPage = m_plugin->PageRoot(IDParam(kPageListHash));
		if (listPage != NULL)
			backButton = listPage->FindChild(IDParam(kWidgetBackButtonHash), 0);
	}

	SceUInt32 bgHash = (GetSaveDataSdkVersionLevel() != 0)
		? kPageBgNewSdkHash : kPageBgOldSdkHash;
	ui::Widget *bgPage = m_plugin->PageRoot(IDParam(bgHash));
	if (bgPage != NULL) {
		ui::Widget *cancelButton = bgPage->FindChild(IDParam(kWidgetCancelButtonHash), 0);
		if (cancelButton != NULL && cancelButton->m_focuser != NULL) {
			ui::FocusDirectionWidget *dir = cancelButton->m_focuser->GetDirectionWidget();
			dir->m_widget[2] = backButton;
		}
	}
}

void SaveDataDetailView::AttachPageWidgets(ui::Widget *listPage)
{
	if (listPage == NULL)
		return;

	ui::Widget *backWidget = listPage->FindChild(IDParam(kWidgetBackButtonHash), 0);
	m_backButton = (backWidget != NULL && backWidget->IsInherit(ui::Button::TypeName()))
		? static_cast<ui::Button *>(backWidget) : NULL;
	if (m_backButton == NULL)
		return;

	m_backButton->AddEventListener(kEventButtonDecide,
		new ui::EventCBListener(OnBackButtonDecide, this), false);
	ScePafWidget_44B22ACA(m_backButton, (common::transition::Type)255, 0.0f, NULL, NULL);

	ui::Widget *listWidget = listPage->FindChild(IDParam(kWidgetDetailListHash), 0);
	m_listView = (listWidget != NULL && listWidget->IsInherit(ui::ListView::TypeName()))
		? static_cast<ui::ListView *>(listWidget) : NULL;
	if (m_listView == NULL)
		return;

	math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
	m_listView->SetColor(white, NULL, 65537, 0, 0.0f, NULL, NULL);

	ui::Widget *focusBack = listPage->FindChild(IDParam(kWidgetBackButtonHash), 0);
	if (focusBack != NULL)
		focusBack->SetFocus(0);

	UpdateCancelLeftFocusLink(true);
	UpdateRightFocusLink(true, m_plugin);
	InitVitaLabels();
	BuildDetailList();
}

ui::Widget *SaveDataDetailView::Show(void)
{
	ui::Widget *listPage = m_plugin->PageRoot(IDParam(kPageListHash));
	if (listPage != NULL) {
		ui::Widget *container = listPage->FindChild(IDParam(kWidgetListContainerHash), 0);
		if (container != NULL) {
			ui::Widget *detailWidget = listPage->FindChild(IDParam(kWidgetDetailListHash), 0);
			ui::ListView *detailList = (detailWidget != NULL &&
				detailWidget->IsInherit(ui::ListView::TypeName()))
				? static_cast<ui::ListView *>(detailWidget) : NULL;
			if (detailList != NULL) {
				math::v4 pos(0.0f, container->GetSize(0)->extract_y() * 0.5f, 0.0f, 0.0f);
				detailList->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
				detailList->m_sync_enabled = false;
				ScePafWidget_44B22ACA(detailList, (common::transition::Type)255, 0.0f, NULL, NULL);
			}

			ui::Widget *backWidget = listPage->FindChild(IDParam(kWidgetBackButtonHash), 0);
			if (backWidget != NULL)
				ScePafWidget_44B22ACA(backWidget, (common::transition::Type)255, 0.0f, NULL, NULL);
		}
	}

	AttachPageWidgets(listPage);
	return listPage != NULL ? listPage->FindChild(IDParam(kWidgetDetailListHash), 0) : NULL;
}

void SaveDataDetailView::Close(void)
{
	UpdateCancelLeftFocusLink(false);
	UpdateRightFocusLink(false, m_plugin);

	ui::Widget *listPage = m_plugin->PageRoot(IDParam(kPageListHash));
	if (listPage != NULL) {
		ui::Widget *backWidget = listPage->FindChild(IDParam(kWidgetBackButtonHash), 0);
		if (backWidget != NULL) {
			backWidget->DeleteEventCallback(kEventButtonDecide, NULL, NULL);
			ScePafWidget_F1176ACC(backWidget, (common::transition::Type)255, 0.0f, NULL, NULL);
		}

		ui::Widget *detailWidget = listPage->FindChild(IDParam(kWidgetDetailListHash), 0);
		if (detailWidget != NULL)
			ScePafWidget_F1176ACC(detailWidget, (common::transition::Type)0, 0.0f, NULL, NULL);
	}

	PluginJobQueue::CancelSlotJob(PluginJobQueue::SLOT_IMAGE_DECODE);
}

void SaveDataDetailView::SetVitaSlot(SceInt32 unused, const SaveDataVitaSlotEntry *entry)
{
	(void)unused;
	m_vitaEntry = entry;
	m_values[0] = (const char *)entry->slotParam.title;

	wstring dateWide(L"");
	FormatModifiedTimeAndSize(&dateWide, &entry->slotParam.modifiedTime, 0);
	string dateUtf8;
	common::Utf16ToUtf8(dateWide, &dateUtf8);
	m_values[1] = dateUtf8;

	SceInt32 detailRow = 2;
	if (entry->slotParam.sizeKiB != 0) {
		wstring sizeWide(L"");
		SaveDataFormatBytes64(&sizeWide, (SceUInt64)entry->slotParam.sizeKiB * 1024ULL);
		string sizeUtf8;
		common::Utf16ToUtf8(sizeWide, &sizeUtf8);
		m_values[2] = sizeUtf8;
		detailRow = 3;
	}

	m_values[detailRow] = (const char *)entry->slotParam.subTitle;
	m_values[detailRow] += "\n";
	m_values[detailRow] += (const char *)entry->slotParam.detail;
}

void SaveDataDetailView::SetIconSurface(const intrusive_ptr<graph::Surface> &surface,
	const char *iconPath)
{
	string nextPath(iconPath != NULL ? iconPath : "");
	if (sce_paf_strcmp(m_iconPath.c_str(), nextPath.c_str()) != 0) {
		m_iconSurface = surface;
		m_iconPath = nextPath;
	}
}

void SaveDataDetailView::SetPspSlot(SceInt32 unused, const SceAppUtilPspSaveDataParamSfo *paramSfo,
	const SaveDataPspStatInfo *statInfo)
{
	(void)unused;
	m_vitaEntry = NULL;
	m_labels[0].assign("", 0);
	m_values[0] = (const char *)paramSfo->title;

	m_labels[1] = GetPluginUtf8String(m_plugin, kStrSubTitleHash);
	if (paramSfo->saveDataTitle[0] != '\0')
		m_values[1] = (const char *)paramSfo->saveDataTitle;
	else
		m_values[1] = GetPluginUtf8String(m_plugin, kStrDashHash);

	m_labels[2] = GetPluginUtf8String(m_plugin, kStrDetailHash);
	if (paramSfo->detail[0] != '\0')
		m_values[2] = (const char *)paramSfo->detail;
	else
		m_values[2] = GetPluginUtf8String(m_plugin, kStrDashHash);

	m_labels[3] = GetPluginUtf8String(m_plugin, kStrDateHash);
	wstring dateWide(L"");
	FormatModifiedTimeAndSize(&dateWide, &statInfo->modifiedTime, 0);
	string dateUtf8;
	common::Utf16ToUtf8(dateWide, &dateUtf8);
	m_values[3] = dateUtf8;

	SceInt32 rowCount = 4;
	if (statInfo->sizeKiB != 0) {
		m_labels[4] = GetPluginUtf8String(m_plugin, kStrSizeHash);
		wstring sizeWide(L"");
		SaveDataFormatBytes64(&sizeWide, (SceUInt64)statInfo->sizeKiB * 1024ULL);
		string sizeUtf8;
		common::Utf16ToUtf8(sizeWide, &sizeUtf8);
		m_values[4] = sizeUtf8;
		rowCount = 5;
	}

	m_rowCount = rowCount;
}

void SaveDataDetailView::OnDetailTextSizeChanged(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	DetailTextLayoutArg *arg = static_cast<DetailTextLayoutArg *>(userData);
	if (arg == NULL)
		return;

	if (handler != NULL) {
		ui::Text *textWidget = static_cast<ui::Text *>(handler);
		textWidget->DeleteEventCallback(kEventTextSizeChanged, NULL, NULL);

		uint32_t lineCount = 0;
		textWidget->GetLineCount(lineCount);
		float extraHeight = (float)(lineCount - 1) * 40.0f;

		math::v4 cellSize;
		if (arg->createParam.m_cell != 0) {
			cellSize = math::v4(660.0f, extraHeight + 70.0f, 0.0f, 0.0f);
		} else {
			if (extraHeight < 90.0f)
				extraHeight = 90.0f;
			float pad = (GetSaveDataSdkVersionLevel() == 0) ? 34.0f : 16.0f;
			cellSize = math::v4(660.0f, extraHeight + pad, 0.0f, 0.0f);
		}

		arg->createParam.m_list_view->SetCellSize(0, arg->createParam.m_cell, cellSize);
		if (arg->createParam.m_list_view->IsTextEventEnabled())
			UpdateRightFocusLink(false, arg->plugin);
	}

	delete arg;
}

void SaveDataDetailView::OnBackButtonDecide(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SaveDataDetailView *self = static_cast<SaveDataDetailView *>(userData);
	if (self != NULL && self->m_closeCb != NULL)
		self->m_closeCb(SCE_OK, self->m_unusedArg, self->m_closeUserData);
}

void SaveDataDetailView::OnIconDecoded(SceInt32 result, Job_ImageDecode *job,
	intrusive_ptr<graph::Surface> surface, void *userData)
{
	(void)result;
	(void)job;
	SaveDataDetailView *self = static_cast<SaveDataDetailView *>(userData);
	if (self == NULL)
		return;

	self->m_iconSurface = surface;
	ui::ListItem *headerItem = self->m_listView->GetListItem(0, 0);
	if (headerItem == NULL)
		return;

	ui::Widget *body = headerItem->FindChild(IDParam(kWidgetItemBodyHash), 0);
	if (body == NULL)
		return;

	ui::Widget *iconWidget = body->FindChild(IDParam(kWidgetHeaderIconHash), 0);
	if (iconWidget != NULL) {
		iconWidget->SetTexture(surface);
		iconWidget->SetMetaAlpha(1.0f, new Timer(200.0f), ui::Widget::ANIM_META_ALPHA,
			0, 0.0f, NULL, NULL);
	}
}
