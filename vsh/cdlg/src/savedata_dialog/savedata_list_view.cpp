/*
 * SceSaveDataDialogPlugin: SaveDataItemVisualizer, SaveDataCellSource, and SaveDataListView.
 */
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <math/ngp/v4.h>
#include <timer/timer.h>
#include <common/encoded_string.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <widget/w_image_button.h>
#include <widget/w_text.h>
#include <widget/w_button_base.h>
#include "../msg_dialog/msg_dialog_util.h"
#include "savedata_list_view.h"

using namespace paf;

static const char kSaveDataItemVisualizerTypeName[] = "savedata_item_visualizer";

static const SceUInt32 kCellTitleWidgetHash = 0xDEB0EA64u;
static const SceUInt32 kCellEmptyTitleWidgetHash = 0x5544716Du;
static const SceUInt32 kCellDateWidgetHash = 0xA1D2927Eu;
static const SceUInt32 kCellSubTitleWidgetHash = 0x99FA32BEu;
static const SceUInt32 kCellImageButtonHash = 0x7C79BF10u;
static const SceUInt32 kCellDetailButtonHash = 0x8E563B41u;
static const SceUInt32 kCellListItemHash = 0xDFE9956Du;
static const SceUInt32 kEmptySlotStringHash = 0xB2B1575Fu;
static const SceUInt32 kDefaultIconTextureHash = 0x850A57C4u;
static const SceUInt32 kEmptyIconTextureHash = 0x232BF0B9u;
static const SceUInt32 kListContainerHash = 0x60634ECBu;

static const SceUInt32 kTemplateLegacyStyle0 = 0x57688AC8u;
static const SceUInt32 kTemplateLegacyStyle1 = 0x2D3878C7u;
static const SceUInt32 kTemplateLegacyStyle2 = 0x011290D7u;
static const SceUInt32 kTemplateModernStyle0 = 0xD5B0C294u;
static const SceUInt32 kTemplateModernStyle1 = 0xCC7094E7u;
static const SceUInt32 kTemplateModernStyle2 = 0xB7A7F0B1u;

static string s_iconSrcDir;
static string s_iconDstDir;
static SceInt32 s_iconMountIndex = 0;

static SaveDataListItemCallback s_vitaItemCallback = NULL;
static SaveDataListItemCallback s_pspItemCallback = NULL;
static void *s_itemCallbackUserData = NULL;
static SceBool s_activeListIsPsp = SCE_FALSE;

static void ShowCellChild(ui::Widget *widget)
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

static void HideCellChild(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	widget->m_transition_complete = false;
	widget->m_transition = 0xff;
	widget->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(widget, NULL, 2, 0.0f, NULL);
}

static void DecodeUtf8ToWide(const char *utf8, wstring *outWide)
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

static const char *SelectVitaTitleUtf8(const SaveDataListEntry *entry)
{
	if (entry == NULL)
		return NULL;
	if (entry->existState == 1)
		return (const char *)entry->rawSlotParam.title;
	if (entry->existState == 2 && entry->isEmptyCustom &&
	    entry->emptyParam.title != NULL)
		return (const char *)entry->emptyParam.title;
	return NULL;
}

void SaveDataItemVisualizer::SetIconPathConfig(const string &srcDir,
	const string &dstDir, SceInt32 mountIndex)
{
	s_iconSrcDir = srcDir;
	s_iconDstDir = dstDir;
	s_iconMountIndex = mountIndex;
}

SaveDataItemVisualizer::SaveDataItemVisualizer(ui::Widget *parent, Plugin *plugin,
	const IDParam &templateId, const IDParam &itemId,
	const SaveDataListEntry *entry, SceBool isPsp, SceInt32 itemStyle)
	: FileListVisualizer(parent, plugin, templateId, itemId)
	, m_iconSize(0.0f, 0.0f)
	, m_vitaEntry(isPsp ? NULL : entry)
	, m_pspEntry(isPsp ? entry : NULL)
	, m_itemStyle(itemStyle)
	, m_isPsp(isPsp)
{
	InitCellWidget(isPsp != SCE_FALSE);
	if (isPsp) {
		LoadPspCellIcon();
		UpdatePspCell();
	} else {
		LoadVitaCellIcon();
		UpdateVitaCell();
	}
}

SaveDataItemVisualizer::~SaveDataItemVisualizer()
{
	m_extraJobs.CancelAll();
}

const char *SaveDataItemVisualizer::TypeName(void)
{
	return kSaveDataItemVisualizerTypeName;
}

bool SaveDataItemVisualizer::IsInherit(const char *typeName) const
{
	if (typeName == kSaveDataItemVisualizerTypeName ||
	    (typeName != NULL && sce_paf_strcmp(typeName, kSaveDataItemVisualizerTypeName) == 0))
		return true;
	return FileListVisualizer::IsInherit(typeName);
}

const char *SaveDataItemVisualizer::GetTypeName(void) const
{
	return kSaveDataItemVisualizerTypeName;
}

void SaveDataItemVisualizer::Stop(void)
{
	m_extraJobs.CancelAll();
	FileListVisualizer::Stop();
}

void SaveDataItemVisualizer::UpdateCellText(void)
{
	if (m_isPsp)
		UpdatePspCell();
	else
		UpdateVitaCell();
}

void SaveDataItemVisualizer::LoadCellIcon(void)
{
	if (m_isPsp)
		LoadPspCellIcon();
	else
		LoadVitaCellIcon();
}

void SaveDataItemVisualizer::PositionTitleWidget(ui::Widget *titleWidget, bool hasDetails)
{
	if (titleWidget == NULL)
		return;
	math::v4 pos;
	if (hasDetails) {
		float posY = (m_itemStyle > 1) ? 11.0f : 25.0f;
		pos = math::v4(-150.0f, posY, 0.0f, 0.0f);
	} else {
		pos = math::v4(-150.0f, 0.0f, 0.0f, 0.0f);
	}
	titleWidget->SetPos(pos);
}

void SaveDataItemVisualizer::InitCellWidget(bool isPsp)
{
	ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	ui::Widget *btnWidget = item->FindChild(IDParam(kCellImageButtonHash), 0);
	if (btnWidget == NULL || !btnWidget->IsInherit(ui::ImageButton::TypeName()))
		return;

	ui::ImageButton *imgBtn = (ui::ImageButton *)btnWidget;
	imgBtn->SetTextureCrossFadeAnim(0.0f, 0);

	graph::DrawObj *drawObj = imgBtn->GetDrawObj(ui::ImageButton::OBJ_IMAGE);
	if (drawObj != NULL) {
		math::v3 objSize = drawObj->m_size;
		if (isPsp) {
			math::v3 padded(objSize.extract_x() + 2.0f, objSize.extract_y() + 2.0f, 0.0f);
			drawObj->SetSize(padded);
			objSize = drawObj->m_size;
		}
		m_iconSize = math::v2(objSize.extract_x(), objSize.extract_y());
	}

	ui::Widget *titleWidget = btnWidget->FindChild(IDParam(kCellTitleWidgetHash), 0);
	ui::Widget *subTitleWidget = btnWidget->FindChild(IDParam(kCellSubTitleWidgetHash), 0);
	if (titleWidget != NULL && subTitleWidget != NULL) {
		ScePafWidget_B9F3F203((ui::Text *)titleWidget, IDParam(kCellSubTitleWidgetHash));
		ScePafWidget_B9F3F203((ui::Text *)subTitleWidget, IDParam(kCellTitleWidgetHash));
	}
}

void SaveDataItemVisualizer::UpdateVitaCell(void)
{
	if (m_vitaEntry == NULL)
		return;

	const char *titleUtf8 = SelectVitaTitleUtf8(m_vitaEntry);
	IDParam titleId(kCellTitleWidgetHash);
	IDParam emptyTitleId(kCellEmptyTitleWidgetHash);
	IDParam dateId(kCellDateWidgetHash);
	IDParam subTitleId(kCellSubTitleWidgetHash);

	if (SaveDataGetSdkLevel() < 4) {
		if (m_vitaEntry->existState == 1) {
			wstring titleStr;
			DecodeUtf8ToWide(titleUtf8, &titleStr);
			SetItemText(titleId, titleStr, -1);
			SetItemText(emptyTitleId, wstring(L""), -1);

			wstring dateStr;
			SaveDataFormatModifiedTime(&dateStr, m_vitaEntry->modifiedTime);
			SetItemText(dateId, dateStr, -1);

			wstring subStr;
			DecodeUtf8ToWide((const char *)m_vitaEntry->rawSlotParam.subTitle, &subStr);
			SetItemText(subTitleId, subStr, -1);
		} else if (m_vitaEntry->existState == 2) {
			if (titleUtf8 != NULL) {
				wstring titleStr;
				DecodeUtf8ToWide(titleUtf8, &titleStr);
				SetItemText(emptyTitleId, titleStr, -1);
			} else if (m_plugin != NULL) {
				const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotStringHash));
				SetItemText(emptyTitleId, wstring((res != NULL) ? res : L""), -1);
			}
			SetItemText(titleId, wstring(L""), -1);
			SetItemText(dateId, wstring(L""), -1);
			SetItemText(subTitleId, wstring(L""), -1);
		}
		return;
	}

	ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	ui::Widget *titleWidget = item->FindChild(titleId, 0);
	if (titleWidget != NULL) {
		if (m_vitaEntry->existState == 1) {
			PositionTitleWidget(titleWidget, true);
			wstring titleStr;
			DecodeUtf8ToWide(titleUtf8, &titleStr);
			titleWidget->SetString(titleStr);
		} else {
			PositionTitleWidget(titleWidget, false);
			if (titleUtf8 != NULL) {
				wstring titleStr;
				DecodeUtf8ToWide(titleUtf8, &titleStr);
				titleWidget->SetString(titleStr);
			} else if (m_plugin != NULL) {
				const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotStringHash));
				titleWidget->SetString(wstring((res != NULL) ? res : L""));
			}
		}
		ShowCellChild(titleWidget);
	}

	ui::Widget *dateWidget = item->FindChild(dateId, 0);
	if (dateWidget != NULL) {
		HideCellChild(dateWidget);
		if (m_vitaEntry->existState == 1 && m_itemStyle != 1) {
			wstring dateStr;
			SaveDataFormatModifiedTime(&dateStr, m_vitaEntry->modifiedTime);
			dateWidget->SetString(dateStr);
			ShowCellChild(dateWidget);
		} else {
			dateWidget->SetString(wstring(L""));
		}
	}

	ui::Widget *subTitleWidget = item->FindChild(subTitleId, 0);
	if (subTitleWidget != NULL) {
		HideCellChild(subTitleWidget);
		if (m_vitaEntry->existState == 1 && m_itemStyle != 2) {
			wstring subStr;
			DecodeUtf8ToWide((const char *)m_vitaEntry->rawSlotParam.subTitle, &subStr);
			SaveDataStripLineBreaks(&subStr);
			subTitleWidget->SetString(subStr);
			ShowCellChild(subTitleWidget);
		} else {
			subTitleWidget->SetString(wstring(L""));
		}
	}

	ui::Widget *detailBtn = item->FindChild(IDParam(kCellDetailButtonHash), 0);
	if (detailBtn != NULL) {
		if (m_vitaEntry->existState == 1)
			ShowCellChild(detailBtn);
		else
			HideCellChild(detailBtn);
	}
}

void SaveDataItemVisualizer::LoadVitaCellIcon(void)
{
	if (m_vitaEntry == NULL ||
	    (m_iconSize.extract_x() == 0.0f && m_iconSize.extract_y() == 0.0f))
		return;

	intrusive_ptr<graph::Surface> fallback;
	string resolvedPath;
	void *rawBuf = NULL;
	SceSize rawBufSize = 0;

	if (m_vitaEntry->existState == 1) {
		SaveDataResolveIconPath(s_iconSrcDir, s_iconDstDir, s_iconMountIndex,
			(const char *)m_vitaEntry->rawSlotParam.iconPath, &resolvedPath);
		if (m_plugin != NULL)
			fallback = m_plugin->GetTexture(IDParam(kDefaultIconTextureHash));
	} else if (m_vitaEntry->existState == 2) {
		const char *emptyIcon = m_vitaEntry->isEmptyCustom
			? (const char *)m_vitaEntry->emptyParam.iconPath : NULL;
		SaveDataResolveIconPath(s_iconSrcDir, s_iconDstDir, s_iconMountIndex,
			emptyIcon, &resolvedPath);
		rawBuf = (void *)m_vitaEntry->iconBuf;
		rawBufSize = m_vitaEntry->iconBufSize;
		if (m_plugin != NULL)
			fallback = m_plugin->GetTexture(IDParam(kEmptyIconTextureHash));
	}

	IDParam btnId(kCellImageButtonHash);
	if (!resolvedPath.empty() || (rawBuf != NULL && rawBufSize != 0)) {
		graph::Surface::LoadOption loadOpt;
		if (m_plugin != NULL) {
			loadOpt.decode_heap = m_plugin->m_decode_heap;
			loadOpt.data_load_heap = loadOpt.decode_heap;
		}
		if (SaveDataGetSdkLevel() >= 5) {
			loadOpt.scale.w = (int32_t)m_iconSize.extract_x();
			loadOpt.scale.h = (int32_t)m_iconSize.extract_y();
			loadOpt.resize_type = image::ImageResizeType_NearestNeighbor;
		} else {
			loadOpt.resize_type = image::ImageResizeType_Linear;
		}
		loadOpt.direct_load = true;
		RequestImageDefault(btnId, resolvedPath, NULL, &loadOpt,
			ui::ImageButton::OBJ_IMAGE, fallback, rawBuf, rawBufSize);
	} else {
		SetItemTexture(btnId, fallback, ui::ImageButton::OBJ_IMAGE);
	}
}

void SaveDataItemVisualizer::UpdatePspCell(void)
{
	if (m_pspEntry == NULL)
		return;

	IDParam titleId(kCellTitleWidgetHash);
	IDParam emptyTitleId(kCellEmptyTitleWidgetHash);
	IDParam dateId(kCellDateWidgetHash);
	IDParam subTitleId(kCellSubTitleWidgetHash);

	if (SaveDataGetSdkLevel() < 4) {
		if (m_pspEntry->existState == 1) {
			wstring titleStr = m_pspEntry->title;
			SaveDataStripLineBreaks(&titleStr);
			SetItemText(titleId, titleStr, -1);
			SetItemText(emptyTitleId, wstring(L""), -1);

			wstring dateStr;
			SaveDataFormatModifiedTime(&dateStr, m_pspEntry->modifiedTime);
			SetItemText(dateId, dateStr, -1);

			wstring subStr = m_pspEntry->subTitle;
			SaveDataStripLineBreaks(&subStr);
			SetItemText(subTitleId, subStr, -1);
		} else if (m_pspEntry->existState == 2) {
			wstring emptyStr = m_pspEntry->title;
			if (emptyStr.empty() && m_plugin != NULL) {
				const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotStringHash));
				if (res != NULL)
					emptyStr = res;
			} else {
				SaveDataStripLineBreaks(&emptyStr);
			}
			SetItemText(emptyTitleId, emptyStr, -1);
			SetItemText(titleId, wstring(L""), -1);
			SetItemText(dateId, wstring(L""), -1);
			SetItemText(subTitleId, wstring(L""), -1);
		}
		return;
	}

	ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;

	wstring workStr;
	ui::Widget *titleWidget = item->FindChild(titleId, 0);
	if (titleWidget != NULL) {
		HideCellChild(titleWidget);
		if (m_pspEntry->existState == 1) {
			PositionTitleWidget(titleWidget, true);
			workStr = m_pspEntry->title;
		} else {
			PositionTitleWidget(titleWidget, false);
			if (m_plugin != NULL) {
				const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotStringHash));
				workStr = (res != NULL) ? res : L"";
			}
		}
		SaveDataStripLineBreaks(&workStr);
		titleWidget->SetString(workStr);
		ShowCellChild(titleWidget);
	}

	ui::Widget *dateWidget = item->FindChild(dateId, 0);
	if (dateWidget != NULL) {
		HideCellChild(dateWidget);
		if (m_pspEntry->existState == 1 && m_itemStyle != 1) {
			SaveDataFormatModifiedTime(&workStr, m_pspEntry->modifiedTime);
			dateWidget->SetString(workStr);
			ShowCellChild(dateWidget);
		} else {
			dateWidget->SetString(wstring(L""));
		}
	}

	ui::Widget *subTitleWidget = item->FindChild(subTitleId, 0);
	if (subTitleWidget != NULL) {
		HideCellChild(subTitleWidget);
		if (m_pspEntry->existState == 1 && m_itemStyle != 2) {
			workStr = m_pspEntry->subTitle;
			SaveDataStripLineBreaks(&workStr);
			subTitleWidget->SetString(workStr);
			ShowCellChild(subTitleWidget);
		} else {
			subTitleWidget->SetString(wstring(L""));
		}
	}

	ui::Widget *detailBtn = item->FindChild(IDParam(kCellDetailButtonHash), 0);
	if (detailBtn != NULL) {
		if (m_pspEntry->existState == 1)
			ShowCellChild(detailBtn);
		else
			HideCellChild(detailBtn);
	}
}

void SaveDataItemVisualizer::LoadPspCellIcon(void)
{
	if (m_pspEntry == NULL ||
	    (m_iconSize.extract_x() == 0.0f && m_iconSize.extract_y() == 0.0f))
		return;

	intrusive_ptr<graph::Surface> fallback;
	string resolvedPath;

	if (m_pspEntry->existState == 1) {
		SaveDataResolveIconPath(s_iconSrcDir, s_iconDstDir, s_iconMountIndex,
			m_pspEntry->iconPath.c_str(), &resolvedPath);
		if (m_plugin != NULL)
			fallback = m_plugin->GetTexture(IDParam(kDefaultIconTextureHash));
	}

	IDParam btnId(kCellImageButtonHash);
	if (!resolvedPath.empty()) {
		graph::Surface::LoadOption loadOpt;
		if (m_plugin != NULL) {
			loadOpt.decode_heap = m_plugin->m_decode_heap;
			loadOpt.data_load_heap = loadOpt.decode_heap;
		}
		if (SaveDataGetSdkLevel() >= 5) {
			loadOpt.scale.w = (int32_t)m_iconSize.extract_x();
			loadOpt.scale.h = (int32_t)m_iconSize.extract_y();
			loadOpt.resize_type = image::ImageResizeType_NearestNeighbor;
		} else {
			loadOpt.resize_type = image::ImageResizeType_Linear;
		}
		loadOpt.direct_load = true;
		RequestImageDefault(btnId, resolvedPath, NULL, &loadOpt,
			ui::ImageButton::OBJ_IMAGE, fallback, NULL, 0);
	} else {
		SetItemTexture(btnId, fallback, ui::ImageButton::OBJ_IMAGE);
	}
}

void SaveDataItemVisualizer::BindVitaCellEvents(void)
{
	UpdateCellText();
	LoadCellIcon();

	ui::ListItem *item = GetListItem();
	ui::Widget *detailBtn = (item != NULL)
		? item->FindChild(IDParam(kCellDetailButtonHash), 0) : NULL;

	SetItemEventCallback(IDParam(kCellImageButtonHash), ui::ButtonBase::CB_BTN_DECIDE,
		SaveDataCellSource::OnItemClicked, (void *)m_vitaEntry);

	if (m_vitaEntry != NULL && m_vitaEntry->existState == 1) {
		ShowCellChild(detailBtn);
		SetItemEventCallback(IDParam(kCellDetailButtonHash), ui::ButtonBase::CB_BTN_DECIDE,
			SaveDataCellSource::OnDetailButtonClicked, (void *)m_vitaEntry);
	} else {
		HideCellChild(detailBtn);
		SetItemEventCallback(IDParam(kCellDetailButtonHash), ui::ButtonBase::CB_BTN_DECIDE,
			NULL, NULL);
	}
}

void SaveDataItemVisualizer::RefreshVitaEntry(const SaveDataListEntry *entry)
{
	m_vitaEntry = entry;
	BindVitaCellEvents();
}

SaveDataCellSource::SaveDataCellSource(
	const common::SharedPtr<SaveDataSlotList> &slotList,
	SaveDataListItemCallback callback, void *userData)
	: m_slotList(slotList)
{
	if (slotList.get() != NULL && slotList->IsPsp())
		s_pspItemCallback = callback;
	else
		s_vitaItemCallback = callback;
	s_itemCallbackUserData = userData;
	s_activeListIsPsp = (slotList.get() != NULL) ? slotList->IsPsp() : SCE_FALSE;
}

SaveDataCellSource::~SaveDataCellSource()
{
}

intrusive_ptr<ui::filelist::Visualizer> SaveDataCellSource::GetVisualizer(
	ui::filelist::VisualizerBindParam &param)
{
	if (g_saveDataDialogPlugin == NULL || m_slotList.get() == NULL)
		return intrusive_ptr<ui::filelist::Visualizer>();

	SceInt32 style = m_slotList->GetItemStyle();
	SceUInt32 templateHash;
	if (SaveDataGetSdkLevel() < 4) {
		if (style == 1)
			templateHash = kTemplateLegacyStyle1;
		else if (style == 2)
			templateHash = kTemplateLegacyStyle2;
		else
			templateHash = kTemplateLegacyStyle0;
	} else {
		if (style == 1)
			templateHash = kTemplateModernStyle1;
		else if (style == 2)
			templateHash = kTemplateModernStyle2;
		else
			templateHash = kTemplateModernStyle0;
	}

	const SaveDataListEntry *entry = m_slotList->GetEntry((SceSize)param.m_index);
	if (entry == NULL)
		return intrusive_ptr<ui::filelist::Visualizer>();

	intrusive_ptr<SaveDataItemVisualizer> vis(new SaveDataItemVisualizer(
		param.m_parent, g_saveDataDialogPlugin, IDParam(templateHash),
		IDParam(kCellListItemHash), entry, m_slotList->IsPsp(), style));

	if (vis.get() != NULL) {
		vis->SetItemEventCallback(IDParam(kCellImageButtonHash),
			ui::ButtonBase::CB_BTN_DECIDE, OnItemClicked, (void *)entry);
		if (entry->existState == 1) {
			vis->SetItemEventCallback(IDParam(kCellDetailButtonHash),
				ui::ButtonBase::CB_BTN_DECIDE, OnDetailButtonClicked, (void *)entry);
		} else {
			ui::ListItem *item = vis->GetListItem();
			if (item != NULL) {
				ui::Widget *detailBtn = item->FindChild(IDParam(kCellDetailButtonHash), 0);
				HideCellChild(detailBtn);
			}
		}
	}

	return intrusive_ptr<ui::filelist::Visualizer>(vis.get());
}

void SaveDataCellSource::OnItemClicked(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)type;
	(void)ev;
	ui::ListItem *item = ui::ListItem::GetListItem((ui::Widget *)handler);
	const SaveDataListEntry *entry = (const SaveDataListEntry *)userData;
	if (s_activeListIsPsp) {
		if (s_pspItemCallback != NULL)
			s_pspItemCallback(item, 0, entry, s_itemCallbackUserData);
	} else {
		if (s_vitaItemCallback != NULL)
			s_vitaItemCallback(item, 0, entry, s_itemCallbackUserData);
	}
}

void SaveDataCellSource::OnDetailButtonClicked(SceInt32 type, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)type;
	(void)ev;
	ui::ListItem *item = ui::ListItem::GetListItem((ui::Widget *)handler);
	const SaveDataListEntry *entry = (const SaveDataListEntry *)userData;
	if (s_activeListIsPsp) {
		if (s_pspItemCallback != NULL)
			s_pspItemCallback(item, 1, entry, s_itemCallbackUserData);
	} else {
		if (s_vitaItemCallback != NULL)
			s_vitaItemCallback(item, 1, entry, s_itemCallbackUserData);
	}
}

SaveDataListView::SaveDataListView(Plugin *plugin, ui::Widget *parentPage)
	: m_plugin(plugin)
	, m_parentPage(parentPage)
	, m_listWidget(NULL)
	, m_furlStack(false)
	, m_itemCb(NULL)
	, m_itemUserData(NULL)
	, m_viewSerial(0)
	, m_initialized(SCE_FALSE)
{
}

SaveDataListView::~SaveDataListView()
{
	Close();
}

string SaveDataListView::BuildViewWidgetName(void)
{
	char nameBuf[64];
	sce_paf_snprintf(nameBuf, sizeof(nameBuf), "view_%p_%p_%p_%u",
		this, m_plugin, m_parentPage, m_viewSerial++);
	return string(nameBuf);
}

SceInt32 SaveDataListView::BindSlotList(
	const common::SharedPtr<SaveDataSlotList> &slotList,
	SaveDataListItemCallback itemCb, void *userData)
{
	m_slotList = slotList;
	m_itemCb = itemCb;
	m_itemUserData = userData;

	if (m_plugin == NULL || m_parentPage == NULL || slotList.get() == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	SaveDataItemVisualizer::SetIconPathConfig(
		slotList->GetAppSrcDir(), slotList->GetAppDstDir(), slotList->GetMountIndex());

	if (m_listWidget == NULL) {
		m_segmentSource = intrusive_ptr<BasicSegmentSource>(new BasicSegmentSource());
		m_cellSource = intrusive_ptr<SaveDataCellSource>(
			new SaveDataCellSource(slotList, itemCb, userData));
		m_cellSource->SetCellCount((SceUInt32)slotList->GetCount(), 3);
		m_segmentSource->SetSegment(0, intrusive_ptr<ui::filelist::CellSource>(m_cellSource.get()));

		ui::Widget *container = m_parentPage->FindChild(IDParam(kListContainerHash), 0);
		if (container != NULL) {
			container->SetSize(math::v4(960.0f, 448.0f, 0.0f, 0.0f));
			container->SetPos(math::v4(0.0f, -48.0f, 0.0f, 0.0f));
		} else {
			container = m_parentPage;
		}

		string viewName = BuildViewWidgetName();
		IDParam widgetId(viewName.c_str());
		IDParam styleId((uint32_t)0);
		m_listWidget = m_plugin->CreateWidget(container, "file_list",
			widgetId, styleId);
		if (m_listWidget != NULL) {
			ui::Widget *parentCheck = (m_listWidget->m_parent != NULL)
				? m_listWidget->m_parent->FindChild(IDParam(kListContainerHash), 0)
				: NULL;
			if (parentCheck != NULL) {
				ui::Widget *detailList = m_parentPage->FindChild(
					IDParam(0xE7300FA1u), 0);
				if (detailList != NULL)
					m_listWidget->SetBehind(detailList);
				m_listWidget->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			} else {
				m_listWidget->SetPos(math::v4(0.0f, -48.0f, 0.0f, 0.0f));
			}
			m_listWidget->SetSize(math::v4(960.0f, 448.0f, 0.0f, 0.0f));
			m_listWidget->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
			ui::FileList *fileList = (ui::FileList *)m_listWidget;
			fileList->SetSegmentSource(
				intrusive_ptr<ui::filelist::SegmentSource>(m_segmentSource.get()));
			m_furlStack.Push(m_listWidget);
		}
		m_initialized = SCE_TRUE;
	} else if (m_cellSource.get() != NULL) {
		m_cellSource->SetCellCount((SceUInt32)slotList->GetCount(), 3);
	}
	return SCE_OK;
}

void SaveDataListView::Show(void)
{
	if (!m_initialized || m_listWidget == NULL)
		return;
	Timer *timer = new Timer(0.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	if (!m_listWidget->m_transition_complete) {
		m_listWidget->m_transition = 0xff;
		m_listWidget->m_transition_complete = true;
		m_listWidget->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(m_listWidget, timer, 2, 0.0f, NULL);
}

void SaveDataListView::Hide(void)
{
	if (!m_initialized || m_listWidget == NULL)
		return;
	Timer *timer = new Timer(0.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	m_listWidget->m_transition_complete = false;
	m_listWidget->m_transition = 0xff;
	m_listWidget->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(m_listWidget, timer, 2, 0.0f, NULL);
}

void SaveDataListView::FocusIndex(SceInt32 index)
{
	if (!m_initialized || m_listWidget == NULL || index < 0)
		return;
	ui::FileList *fileList = (ui::FileList *)m_listWidget;
	fileList->SetFocus(0, index, ui::ListView::FOCUS_ALIGN_TYPE_CENTER, NULL);
}

void SaveDataListView::Refresh(void)
{
	if (!m_initialized || m_listWidget == NULL || m_slotList.get() == NULL)
		return;
	if (m_cellSource.get() != NULL)
		m_cellSource->SetCellCount((SceUInt32)m_slotList->GetCount(), 3);
}

void SaveDataListView::RefreshEntry(SceSize index)
{
	if (!m_initialized || m_listWidget == NULL || m_slotList.get() == NULL)
		return;
	const SaveDataListEntry *entry = m_slotList->GetEntry(index);
	if (entry == NULL)
		return;
	ui::FileList *fileList = (ui::FileList *)m_listWidget;
	ui::ListItem *item = fileList->GetListItem(0, (int32_t)index);
	if (item != NULL) {
		intrusive_ptr<ui::filelist::Visualizer> vis = ui::filelist::GetVisualizer(item);
		if (vis.get() != NULL && vis->IsInherit(SaveDataItemVisualizer::TypeName())) {
			SaveDataItemVisualizer *sdVis = (SaveDataItemVisualizer *)vis.get();
			sdVis->RefreshVitaEntry(entry);
		}
	}
}

void SaveDataListView::PushDetailWidget(ui::Widget *widget)
{
	if (widget != NULL)
		m_furlStack.Push(widget);
}

void SaveDataListView::PopDetailWidget(void)
{
	m_furlStack.Pop();
}

void SaveDataListView::Close(void)
{
	m_furlStack.Clear();
	m_listWidget = NULL;
	m_cellSource = intrusive_ptr<SaveDataCellSource>();
	m_segmentSource = intrusive_ptr<BasicSegmentSource>();
	m_slotList = common::SharedPtr<SaveDataSlotList>();
	m_initialized = SCE_FALSE;
}
