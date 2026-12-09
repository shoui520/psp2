/*
 * SceSaveDataDialogPlugin: SaveDataItemVisualizer and SaveDataVisualizerFactory implementation.
 */
#include <scetypes.h>
#include <std/string.h>
#include <math/math.h>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/surface/surface.h>
#include <versatileparam/idparam.h>
#include <widget/w_image_button.h>
#include <widget/w_list_item.h>
#include <widget/w_text.h>
#include "savedata_item_visualizer.h"
#include "savedata_list_view.h"

using namespace paf;

namespace {

static const char kSaveDataItemVisualizerTypeName[] = "savedata_item_visualizer";

/* Cell widget ID hashes */
static const SceUInt32 kListItemWidgetHash = 0xDFE97F8Du;
static const SceUInt32 kIconButtonHash = 0x7C7AC910u;
static const SceUInt32 kInfoButtonHash = 0x8E560821u;
static const SceUInt32 kTitleTextHash = 0xDEB0BA64u;
static const SceUInt32 kEmptyTitleTextHash = 0x5544742Du;
static const SceUInt32 kDateSizeTextHash = 0xA1D1357Eu;
static const SceUInt32 kSubTitleTextHash = 0x99FB573Eu;

/* Template ID hashes by itemStyle (0, 1, 2) and SDK version level */
static const SceUInt32 kTmplOldStyle0Hash = 0x57671D68u;
static const SceUInt32 kTmplOldStyle1Hash = 0x2D387FC7u;
static const SceUInt32 kTmplOldStyle2Hash = 0x01128F57u;
static const SceUInt32 kTmplNewStyle0Hash = 0xD5B03194u;
static const SceUInt32 kTmplNewStyle1Hash = 0xCC6FEFA7u;
static const SceUInt32 kTmplNewStyle2Hash = 0xB7A74611u;

/* Resource hashes */
static const SceUInt32 kDefaultIconTexHash = 0x850A3D14u;
static const SceUInt32 kEmptyIconTexHash = 0x232BFBB9u;
static const SceUInt32 kEmptySlotTitleStrHash = 0xB2B0E85Fu;

static const SceInt32 kEventButtonDecide = 0x10000008;

static string s_srcSubDir("");
static string s_dstSubDir("");
static SceInt32 s_mountPointId = 0;
static SaveDataVitaItemEventCallback s_vitaCallback = NULL;
static void *s_callbackUserData = NULL;
static SceInt32 s_isPspMode = 0;

} /* anonymous namespace */

SaveDataPspItemEventCallback SaveDataVisualizerFactory::s_pspCallback = NULL;

const char *SaveDataItemVisualizer::TypeName(void)
{
	return kSaveDataItemVisualizerTypeName;
}

bool SaveDataItemVisualizer::IsInherit(const char *type) const
{
	if (type == kSaveDataItemVisualizerTypeName)
		return true;
	return filelist::BasicVisualizer::IsInherit(type);
}

const char *SaveDataItemVisualizer::GetTypeName(void) const
{
	return kSaveDataItemVisualizerTypeName;
}

SaveDataItemVisualizer::SaveDataItemVisualizer(ui::Widget *parent, Plugin *plugin,
	const IDParam &templateId, const IDParam &itemId,
	const SaveDataVitaSlotEntry *vitaEntry,
	const SaveDataPspSlotEntry *pspEntry,
	SceInt32 itemStyle)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId)
	, m_iconSize(0.0f, 0.0f)
	, m_vitaEntry(vitaEntry)
	, m_pspEntry(pspEntry)
	, m_unusedStr1()
	, m_unusedStr2()
	, m_extraJobSlots()
	, m_itemStyle(itemStyle)
	, m_reserved(0)
{
}

__attribute__((noinline)) void SaveDataItemVisualizer::PositionTitleWidget(
	ui::Widget *titleWidget, bool hasDetails)
{
	if (titleWidget->m_name.GetIDHash() != kTitleTextHash)
		return;

	math::v4 pos;
	if (hasDetails) {
		float posY = ((SceUInt32)m_itemStyle > 1u) ? 11.0f : 25.0f;
		pos = math::v4(-150.0f, posY, 0.0f, 0.0f);
	} else {
		pos = math::v4(-150.0f, 0.0f, 0.0f, 0.0f);
	}
	titleWidget->SetPos(pos);
}

void SaveDataItemVisualizer::UpdateVitaText(void)
{
	const char *titlePtr = GetVitaSlotTitlePtr(m_vitaEntry);
	if (GetSaveDataSdkVersionLevel() < 4) {
		if (m_vitaEntry->existState == 1) {
			{
				common::EncodedString enc;
				ScePafMisc_C11CB5E4(&enc, titlePtr, common::EncodedString::Encoding_Utf8);
				const wchar_t *ws = ScePafMisc_53948F03(&enc);
				wstring title(ws != NULL ? ws : L"");
				ScePafMisc_B45A7521(&enc);
				SetText(IDParam(kTitleTextHash), title, -1);
			}
			SetText(IDParam(kEmptyTitleTextHash), wstring(L""), -1);

			wstring dateText;
			FormatModifiedTimeAndSize(&dateText, &m_vitaEntry->slotParam.modifiedTime,
				m_vitaEntry->slotParam.sizeKiB);
			SetText(IDParam(kDateSizeTextHash), dateText, -1);

			{
				common::EncodedString enc;
				ScePafMisc_C11CB5E4(&enc, (const char *)m_vitaEntry->slotParam.subTitle,
					common::EncodedString::Encoding_Utf8);
				const wchar_t *ws = ScePafMisc_53948F03(&enc);
				wstring subTitle(ws != NULL ? ws : L"");
				ScePafMisc_B45A7521(&enc);
				SetText(IDParam(kSubTitleTextHash), subTitle, -1);
			}
		} else if (m_vitaEntry->existState == 2) {
			if (titlePtr != NULL) {
				common::EncodedString enc;
				ScePafMisc_C11CB5E4(&enc, titlePtr, common::EncodedString::Encoding_Utf8);
				const wchar_t *ws = ScePafMisc_53948F03(&enc);
				wstring title(ws != NULL ? ws : L"");
				ScePafMisc_B45A7521(&enc);
				SetText(IDParam(kEmptyTitleTextHash), title, -1);
			} else {
				const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotTitleStrHash));
				wstring title(res != NULL ? res : L"");
				SetText(IDParam(kEmptyTitleTextHash), title, -1);
			}
			SetText(IDParam(kTitleTextHash), wstring(L""), -1);
			SetText(IDParam(kDateSizeTextHash), wstring(L""), -1);
			SetText(IDParam(kSubTitleTextHash), wstring(L""), -1);
		}
		return;
	}

	ui::ListItem *listItem = GetListItem();
	if (listItem == NULL)
		return;

	ui::Widget *titleWidget = listItem->FindChild(IDParam(kTitleTextHash), 0);
	if (titleWidget != NULL) {
		if (m_vitaEntry->existState == 1) {
			PositionTitleWidget(titleWidget, true);
			common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, titlePtr, common::EncodedString::Encoding_Utf8);
			const wchar_t *ws = ScePafMisc_53948F03(&enc);
			titleWidget->SetString(wstring(ws != NULL ? ws : L""));
			ScePafMisc_B45A7521(&enc);
		} else {
			PositionTitleWidget(titleWidget, false);
			if (titlePtr != NULL) {
				common::EncodedString enc;
				ScePafMisc_C11CB5E4(&enc, titlePtr, common::EncodedString::Encoding_Utf8);
				const wchar_t *ws = ScePafMisc_53948F03(&enc);
				titleWidget->SetString(wstring(ws != NULL ? ws : L""));
				ScePafMisc_B45A7521(&enc);
			} else {
				const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotTitleStrHash));
				titleWidget->SetString(wstring(res != NULL ? res : L""));
			}
		}
		titleWidget->Show(0xff, NULL, NULL, 0.0f);
	}

	ui::Widget *dateWidget = listItem->FindChild(IDParam(kDateSizeTextHash), 0);
	if (dateWidget != NULL) {
		dateWidget->Hide(0xff, NULL, NULL, 0.0f);
		if (m_vitaEntry->existState == 1) {
			wstring dateText;
			FormatModifiedTimeAndSize(&dateText, &m_vitaEntry->slotParam.modifiedTime,
				m_vitaEntry->slotParam.sizeKiB);
			dateWidget->SetString(dateText);
			dateWidget->Show(0xff, NULL, NULL, 0.0f);
		} else {
			dateWidget->SetString(wstring(L""));
		}
	}

	ui::Widget *subTitleWidget = listItem->FindChild(IDParam(kSubTitleTextHash), 0);
	if (subTitleWidget != NULL) {
		subTitleWidget->Hide(0xff, NULL, NULL, 0.0f);
		if (m_vitaEntry->existState == 1) {
			common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, (const char *)m_vitaEntry->slotParam.subTitle,
				common::EncodedString::Encoding_Utf8);
			const wchar_t *ws = ScePafMisc_53948F03(&enc);
			subTitleWidget->SetString(wstring(ws != NULL ? ws : L""));
			ScePafMisc_B45A7521(&enc);
			subTitleWidget->Show(0xff, NULL, NULL, 0.0f);
		} else {
			subTitleWidget->SetString(wstring(L""));
		}
	}
}

void SaveDataItemVisualizer::LoadVitaIcon(void)
{
	if (m_iconSize.extract_x() == 0.0f && m_iconSize.extract_y() == 0.0f)
		return;

	intrusive_ptr<graph::Surface> fallback;
	string iconPath;
	const void *iconBuf = NULL;
	SceSize iconBufSize = 0;

	if (m_vitaEntry->existState == 1) {
		RewriteSaveDataIconPath(&s_srcSubDir, &s_dstSubDir, s_mountPointId,
			(const char *)m_vitaEntry->slotParam.iconPath, &iconPath);
		fallback = m_plugin->GetTexture(IDParam(kDefaultIconTexHash));
	} else if (m_vitaEntry->existState == 2) {
		RewriteSaveDataIconPath(&s_srcSubDir, &s_dstSubDir, s_mountPointId,
			(const char *)m_vitaEntry->emptyParam.iconPath, &iconPath);
		iconBuf = m_vitaEntry->emptyParam.iconBuf;
		iconBufSize = m_vitaEntry->emptyParam.iconBufSize;
		fallback = m_plugin->GetTexture(IDParam(kEmptyIconTexHash));
	} else {
		iconPath = "";
	}

	if (!iconPath.empty() || (iconBuf != NULL && iconBufSize != 0)) {
		graph::Surface::LoadOption loadOpt;
		loadOpt.decode_heap = m_plugin->m_private_heap;
		loadOpt.data_load_heap = m_plugin->m_private_heap;
		if (GetSaveDataSdkVersionLevel() >= 5) {
			loadOpt.scale.w = (int32_t)m_iconSize.extract_x();
			loadOpt.scale.h = (int32_t)m_iconSize.extract_y();
			loadOpt.resize_type = image::ImageResizeType_NearestNeighbor;
		} else {
			loadOpt.resize_type = image::ImageResizeType_Linear;
		}
		loadOpt.direct_load = true;
		SetImageFromPath(IDParam(kIconButtonHash), iconPath, NULL, &loadOpt, 3, fallback,
			iconBuf, iconBufSize);
	} else {
		SetImageSurface(IDParam(kIconButtonHash), fallback, 3);
	}
}

void SaveDataItemVisualizer::SetupIconAndAutoScroll(bool isPsp)
{
	ui::ListItem *listItem = GetListItem();
	if (listItem == NULL)
		return;

	ui::Widget *iconWidget = listItem->FindChild(IDParam(kIconButtonHash), 0);
	if (iconWidget == NULL || !iconWidget->IsInherit(ui::ImageButton::TypeName()))
		return;

	ui::ImageButton *iconBtn = static_cast<ui::ImageButton *>(iconWidget);
	iconBtn->SetTextureCrossFadeAnim(0.0f, 0);

	graph::DrawObj *drawObj = iconBtn->GetDrawObj(3);
	if (drawObj != NULL) {
		math::v3 drawSize = drawObj->m_size;
		if (isPsp) {
			math::v3 expanded(drawSize.extract_x() + 2.0f, drawSize.extract_y() + 2.0f,
				drawSize.extract_z());
			drawObj->SetSize(expanded);
			drawSize = drawObj->m_size;
		}
		m_iconSize = math::v2(drawSize.extract_x(), drawSize.extract_y());
	}

	ui::Widget *titleWidget = iconBtn->FindChild(IDParam(kTitleTextHash), 0);
	ui::Widget *subTitleWidget = iconBtn->FindChild(IDParam(kSubTitleTextHash), 0);
	if (titleWidget != NULL && subTitleWidget != NULL) {
		IDParam friendId(kSubTitleTextHash);
		ScePafWidget_B9F3F203(static_cast<ui::Text *>(titleWidget), friendId);
		friendId = IDParam(kTitleTextHash);
		ScePafWidget_B9F3F203(static_cast<ui::Text *>(subTitleWidget), friendId);
	}
}

void SaveDataItemVisualizer::UpdatePspText(void)
{
	if (GetSaveDataSdkVersionLevel() < 4) {
		if (m_pspEntry->existState == 1) {
			wstring text;
			{
				string utf8(m_pspEntry->meta.title);
				common::Utf8ToUtf16(utf8, &text, 8);
				ReplaceNewlinesWithSpaces(&text);
				SetText(IDParam(kTitleTextHash), text, -1);
			}
			FormatModifiedTimeAndSize(&text, &m_pspEntry->meta.modifiedTime,
				m_pspEntry->meta.sizeKiB);
			SetText(IDParam(kDateSizeTextHash), text, -1);
			{
				string utf8(m_pspEntry->meta.subTitle);
				common::Utf8ToUtf16(utf8, &text, 8);
				ReplaceNewlinesWithSpaces(&text);
				SetText(IDParam(kSubTitleTextHash), text, -1);
			}
		} else if (m_pspEntry->existState == 2) {
			if (m_pspEntry->meta.title[0] != '\0') {
				wstring emptyTitle;
				string utf8(m_pspEntry->meta.title);
				common::Utf8ToUtf16(utf8, &emptyTitle, 8);
				ReplaceNewlinesWithSpaces(&emptyTitle);
				SetText(IDParam(kEmptyTitleTextHash), emptyTitle, -1);
			} else {
				const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotTitleStrHash));
				wstring emptyTitle(res != NULL ? res : L"");
				SetText(IDParam(kEmptyTitleTextHash), emptyTitle, -1);
			}
			SetText(IDParam(kTitleTextHash), wstring(L""), -1);
			SetText(IDParam(kDateSizeTextHash), wstring(L""), -1);
			SetText(IDParam(kSubTitleTextHash), wstring(L""), -1);
		}
		return;
	}

	ui::ListItem *listItem = GetListItem();
	if (listItem == NULL)
		return;

	wstring workStr;
	ui::Widget *titleWidget = listItem->FindChild(IDParam(kTitleTextHash), 0);
	if (titleWidget != NULL) {
		titleWidget->Hide(0xff, NULL, NULL, 0.0f);
		if (m_pspEntry->existState == 1) {
			PositionTitleWidget(titleWidget, true);
			string utf8(m_pspEntry->meta.title);
			common::Utf8ToUtf16(utf8, &workStr, 8);
		} else {
			PositionTitleWidget(titleWidget, false);
			const wchar_t *res = m_plugin->GetString(IDParam(kEmptySlotTitleStrHash));
			workStr.assign(res != NULL ? res : L"");
		}
		ReplaceNewlinesWithSpaces(&workStr);
		titleWidget->SetString(workStr);
		titleWidget->Show(0xff, NULL, NULL, 0.0f);
	}

	ui::Widget *dateWidget = listItem->FindChild(IDParam(kDateSizeTextHash), 0);
	if (dateWidget != NULL) {
		dateWidget->Hide(0xff, NULL, NULL, 0.0f);
		if (m_pspEntry->existState == 1) {
			FormatModifiedTimeAndSize(&workStr, &m_pspEntry->meta.modifiedTime,
				m_pspEntry->meta.sizeKiB);
			dateWidget->SetString(workStr);
			dateWidget->Show(0xff, NULL, NULL, 0.0f);
		} else {
			dateWidget->SetString(wstring(L""));
		}
	}

	ui::Widget *subTitleWidget = listItem->FindChild(IDParam(kSubTitleTextHash), 0);
	if (subTitleWidget != NULL) {
		subTitleWidget->Hide(0xff, NULL, NULL, 0.0f);
		if (m_pspEntry->existState == 1) {
			string utf8(m_pspEntry->meta.subTitle);
			common::Utf8ToUtf16(utf8, &workStr, 8);
			ReplaceNewlinesWithSpaces(&workStr);
			subTitleWidget->SetString(workStr);
			subTitleWidget->Show(0xff, NULL, NULL, 0.0f);
		} else {
			subTitleWidget->SetString(wstring(L""));
		}
	}
}

void SaveDataItemVisualizer::LoadPspIcon(void)
{
	if (m_iconSize.extract_x() == 0.0f && m_iconSize.extract_y() == 0.0f)
		return;

	intrusive_ptr<graph::Surface> fallback;
	string iconPath;

	if (m_pspEntry->existState == 1) {
		RewriteSaveDataIconPath(&s_srcSubDir, &s_dstSubDir, s_mountPointId,
			m_pspEntry->meta.iconPath, &iconPath);
		fallback = m_plugin->GetTexture(IDParam(kDefaultIconTexHash));
	} else {
		iconPath = "";
	}

	if (!iconPath.empty()) {
		graph::Surface::LoadOption loadOpt;
		loadOpt.decode_heap = m_plugin->m_private_heap;
		loadOpt.data_load_heap = m_plugin->m_private_heap;
		if (GetSaveDataSdkVersionLevel() >= 5) {
			loadOpt.scale.w = (int32_t)m_iconSize.extract_x();
			loadOpt.scale.h = (int32_t)m_iconSize.extract_y();
			loadOpt.resize_type = image::ImageResizeType_NearestNeighbor;
		} else {
			loadOpt.resize_type = image::ImageResizeType_Linear;
		}
		loadOpt.direct_load = true;
		SetImageFromPath(IDParam(kIconButtonHash), iconPath, NULL, &loadOpt, 3, fallback,
			NULL, 0);
	} else {
		SetImageSurface(IDParam(kIconButtonHash), fallback, 3);
	}
}

void SaveDataItemVisualizer::SetGlobalPathConfig(const string &srcSubDir,
	const string &dstSubDir, SceInt32 mountPointId)
{
	s_srcSubDir = srcSubDir;
	s_dstSubDir = dstSubDir;
	s_mountPointId = mountPointId;
}

void SaveDataItemVisualizer::Stop()
{
	m_extraJobSlots.CancelAll();
	filelist::BasicVisualizer::Stop();
}

void SaveDataItemVisualizer::RefreshVitaItem(void)
{
	LoadVitaIcon();
	UpdateVitaText();

	ui::ListItem *listItem = GetListItem();
	ui::Widget *infoBtn = (listItem != NULL)
		? listItem->FindChild(IDParam(kInfoButtonHash), 0) : NULL;

	AddChildEventCallback(IDParam(kIconButtonHash), kEventButtonDecide,
		OnItemSelectDecide, (void *)m_vitaEntry);

	if (m_vitaEntry->existState == 1) {
		if (infoBtn != NULL)
			infoBtn->Show(0xff, NULL, NULL, 0.0f);
		AddChildEventCallback(IDParam(kInfoButtonHash), kEventButtonDecide,
			OnItemInfoDecide, (void *)m_vitaEntry);
	} else {
		if (infoBtn != NULL)
			infoBtn->Hide(0xff, NULL, NULL, 0.0f);
		AddChildEventCallback(IDParam(kInfoButtonHash), kEventButtonDecide, NULL, NULL);
	}
}

void SaveDataItemVisualizer::SetVitaEntryAndRefresh(const SaveDataVitaSlotEntry *entry)
{
	m_vitaEntry = entry;
	RefreshVitaItem();
}

void SaveDataItemVisualizer::OnItemSelectDecide(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	if (s_isPspMode == 1) {
		if (SaveDataVisualizerFactory::s_pspCallback != NULL)
			SaveDataVisualizerFactory::s_pspCallback(item, 0,
				static_cast<const SaveDataPspSlotEntry *>(userData),
				s_callbackUserData);
	} else {
		DumpSaveDataVitaSlotEntry(static_cast<const SaveDataVitaSlotEntry *>(userData));
		if (s_vitaCallback != NULL)
			s_vitaCallback(item, 0, static_cast<const SaveDataVitaSlotEntry *>(userData),
				s_callbackUserData);
	}
}

void SaveDataItemVisualizer::OnItemInfoDecide(SceInt32 eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	ui::ListItem *item = ui::ListItem::GetListItem(static_cast<ui::Widget *>(handler));
	if (s_isPspMode == 1) {
		if (SaveDataVisualizerFactory::s_pspCallback != NULL)
			SaveDataVisualizerFactory::s_pspCallback(item, 1,
				static_cast<const SaveDataPspSlotEntry *>(userData),
				s_callbackUserData);
	} else {
		DumpSaveDataVitaSlotEntry(static_cast<const SaveDataVitaSlotEntry *>(userData));
		if (s_vitaCallback != NULL)
			s_vitaCallback(item, 1, static_cast<const SaveDataVitaSlotEntry *>(userData),
				s_callbackUserData);
	}
}

SaveDataVisualizerFactory::SaveDataVisualizerFactory(
	const common::SharedPtr<SaveDataSlotList> &slotList,
	SaveDataVitaItemEventCallback vitaCb, void *userData)
	: m_slotList(slotList)
{
	s_vitaCallback = vitaCb;
	s_callbackUserData = userData;
	s_isPspMode = slotList->m_isPsp;
}

intrusive_ptr<ui::filelist::Visualizer> SaveDataVisualizerFactory::CreateVisualizer(
	ui::Widget *parent, SceInt32 index)
{
	SaveDataFurlView *furlView = SaveDataFurlView::Instance();
	if (furlView == NULL || furlView->m_plugin == NULL || furlView->m_plugin->m_unloading)
		return intrusive_ptr<ui::filelist::Visualizer>();

	Plugin *plugin = furlView->m_plugin;
	SceInt32 itemStyle = m_slotList->m_itemStyle;
	SceUInt32 tmplHash;
	if (GetSaveDataSdkVersionLevel() < 4) {
		if (itemStyle == 1)
			tmplHash = kTmplOldStyle1Hash;
		else if (itemStyle == 2)
			tmplHash = kTmplOldStyle2Hash;
		else
			tmplHash = kTmplOldStyle0Hash;
	} else {
		if (itemStyle == 1)
			tmplHash = kTmplNewStyle1Hash;
		else if (itemStyle == 2)
			tmplHash = kTmplNewStyle2Hash;
		else
			tmplHash = kTmplNewStyle0Hash;
	}

	IDParam templateId(tmplHash);
	IDParam itemId(kListItemWidgetHash);

	intrusive_ptr<SaveDataItemVisualizer> vis;
	void *entryPtr = NULL;
	SceInt32 existState = 0;

	if (m_slotList->m_isPsp == 1) {
		SaveDataPspSlotEntry *pspEntry = m_slotList->GetPspEntry((SceUInt32)index);
		SaveDataItemVisualizer *rawVis = new SaveDataItemVisualizer(parent, plugin, templateId,
			itemId, NULL, pspEntry, itemStyle);
		if (rawVis != NULL) {
			rawVis->SetupIconAndAutoScroll(true);
			rawVis->LoadPspIcon();
			rawVis->UpdatePspText();
			vis = rawVis;
		}
		entryPtr = pspEntry;
		existState = pspEntry->existState;
	} else {
		SaveDataVitaSlotEntry *vitaEntry = m_slotList->GetVitaEntry((SceUInt32)index);
		SaveDataItemVisualizer *rawVis = new SaveDataItemVisualizer(parent, plugin, templateId,
			itemId, vitaEntry, NULL, itemStyle);
		if (rawVis != NULL) {
			rawVis->SetupIconAndAutoScroll(false);
			rawVis->LoadVitaIcon();
			rawVis->UpdateVitaText();
			vis = rawVis;
		}
		entryPtr = vitaEntry;
		existState = vitaEntry->existState;
	}

	if (vis.get() != NULL) {
		vis->AddChildEventCallback(IDParam(kIconButtonHash), kEventButtonDecide,
			SaveDataItemVisualizer::OnItemSelectDecide, entryPtr);
		if (existState == 1) {
			vis->AddChildEventCallback(IDParam(kInfoButtonHash), kEventButtonDecide,
				SaveDataItemVisualizer::OnItemInfoDecide, entryPtr);
		} else {
			ui::ListItem *listItem = vis->GetListItem();
			if (listItem != NULL) {
				ui::Widget *infoBtn = listItem->FindChild(IDParam(kInfoButtonHash), 0);
				if (infoBtn != NULL)
					infoBtn->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
	}

	return intrusive_ptr<ui::filelist::Visualizer>(vis.get());
}
