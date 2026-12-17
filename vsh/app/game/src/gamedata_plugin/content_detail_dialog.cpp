#include "host_export_view.h"

#include <livespace_db/lsdb_keys.h>
#include <widget/w_box.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_text.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/surface/surface.h>
#include <common/string_util.h>
#include <timer/timer.h>

extern "C" int32_t SceCommonGuiDialog_BC311DC0(int32_t id);

void gamedataSetupPageBg(paf::ui::Widget *bgWidget);
void gamedataSetFocusWidget(paf::ui::Widget *widget);
paf::ui::Widget *gamedataSetOptionButtonLeftFocus(paf::ui::Widget *widget);
void gamedataSetFocusBackButton(void);
void shellSizeText(paf::wstring *out, SceUInt64 bytes);
paf::wstring shellFormatText(const wchar_t *fmt, const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"");

namespace {

static void SetWidgetIdString(paf::ui::Widget *w, const char *idStr)
{
	if (idStr != NULL) {
		paf::string s(idStr);
		w->m_name.m_id = s;
		w->m_name.m_idhash = w->m_name.ID2IDHash(s);
	} else {
		w->m_name.m_idhash = 0;
	}
}

class HeaderDetailItemFactory : public paf::ui::listview::ItemFactory {
public:
	HeaderDetailItemFactory(paf::Plugin *plugin, ContentDetailDialog *dialog)
		: m_plugin(plugin), m_dialog(dialog)
	{
	}

	virtual ~HeaderDetailItemFactory();
	virtual paf::ui::ListItem *Create(CreateParam &param);

	paf::Plugin *m_plugin;
	ContentDetailDialog *m_dialog;
};

HeaderDetailItemFactory::~HeaderDetailItemFactory()
{
}

paf::ui::ListItem *HeaderDetailItemFactory::Create(CreateParam &param)
{
	CreateParam *cbParam = new CreateParam(param);
	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(param.m_parent, paf::IDParam(0x72463716u), openParam);
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(
		param.m_parent->FindChild(paf::IDParam(0x56D3D98Eu), 0));
	SetWidgetIdString(item, "");
	paf::math::v4 cellSize =
		param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);

	paf::ui::Widget *box = item->FindChild(paf::IDParam(0xD27D3DDDu), 0);
	box->m_draw_before_children = 1;

	paf::ui::Text *labelText =
		static_cast<paf::ui::Text *>(box->FindChild(paf::IDParam(0x377CAD88u), 0));
	labelText->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, true);
	{
		paf::wstring wlabel;
		paf::common::Utf8ToUtf16(m_dialog->m_headerLabels[param.m_cell], &wlabel, 0);
		labelText->SetString(wlabel);
	}

	paf::ui::Text *valueText =
		static_cast<paf::ui::Text *>(box->FindChild(paf::IDParam(0x0AA5684Cu), 0));
	paf::wstring wval;
	paf::common::Utf8ToUtf16(m_dialog->m_headerValues[param.m_cell], &wval, 2);
	valueText->SetString(wval);
	valueText->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
	valueText->AddEventCallback(0x100004, ContentDetailDialog::OnRowTextUpdate, cbParam);
	return item;
}

class SimpleDetailItemFactory : public paf::ui::listview::ItemFactory {
public:
	SimpleDetailItemFactory(paf::Plugin *plugin, ContentDetailDialog *dialog)
		: m_plugin(plugin), m_dialog(dialog)
	{
	}

	virtual ~SimpleDetailItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		CreateParam *cbParam = new CreateParam(param);
		paf::Plugin::TemplateOpenParam openParam;
		m_plugin->TemplateOpen(param.m_parent, paf::IDParam(0x1ADC3706u), openParam);
		paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(
			param.m_parent->FindChild(paf::IDParam(0x56D3D98Eu), 0));
		SetWidgetIdString(item, "");
		paf::math::v4 cellSize =
			param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		item->SetSize(cellSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);

		paf::ui::Widget *box = item->FindChild(paf::IDParam(0xD27D3DDDu), 0);
		box->m_draw_before_children = 1;

		paf::ui::Text *labelText =
			static_cast<paf::ui::Text *>(box->FindChild(paf::IDParam(0x377CAD88u), 0));
		labelText->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, true);
		{
			paf::wstring wlabel;
			paf::common::Utf8ToUtf16(m_dialog->m_headerLabels[param.m_cell], &wlabel, 0);
			labelText->SetString(wlabel);
		}

		paf::ui::Text *valueText =
			static_cast<paf::ui::Text *>(box->FindChild(paf::IDParam(0x0AA5684Cu), 0));
		paf::wstring wval;
		paf::common::Utf8ToUtf16(m_dialog->m_headerValues[param.m_cell], &wval, 2);
		valueText->SetString(wval);
		valueText->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
		valueText->AddEventCallback(0x100004, ContentDetailDialog::OnRowTextUpdate, cbParam);
		return item;
	}

	paf::Plugin *m_plugin;
	ContentDetailDialog *m_dialog;
};

class NormalDetailItemFactory : public paf::ui::listview::ItemFactory {
public:
	NormalDetailItemFactory(paf::Plugin *plugin, ContentDetailDialog *dialog)
		: m_plugin(plugin), m_dialog(dialog)
	{
	}

	virtual ~NormalDetailItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		paf::ui::ListItem *item = NULL;
		const ContentDetailRow &row = m_dialog->m_rows[param.m_cell];
		switch (row.type) {
		case 0:
		case 3: {
			paf::IDParam tplId(0x1ADC3706u);
			if (row.type == 3)
				tplId.m_idhash = 0x8AE91D8Bu;
			paf::Plugin::TemplateOpenParam openParam;
			m_plugin->TemplateOpen(param.m_parent, tplId, openParam);
			item = static_cast<paf::ui::ListItem *>(
				param.m_parent->FindChild(paf::IDParam(0x56D3D98Eu), 0));
			SetWidgetIdString(item, "");
			paf::math::v4 cellSize =
				param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
			item->SetSize(cellSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);

			paf::ui::Widget *box = item->FindChild(paf::IDParam(0xD27D3DDDu), 0);
			box->m_draw_before_children = 1;

			paf::ui::Text *labelText = static_cast<paf::ui::Text *>(
				box->FindChild(paf::IDParam(0x377CAD88u), 0));
			if (labelText != NULL) {
				labelText->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_Ellipsis, true);
				paf::wstring wlabel(m_plugin->GetString(
					m_dialog->m_rows[param.m_cell].labelId));
				labelText->SetString(wlabel);
			}

			paf::ui::Text *valueText = static_cast<paf::ui::Text *>(
				box->FindChild(paf::IDParam(0x0AA5684Cu), 0));
			if (valueText != NULL) {
				valueText->SetString(m_dialog->m_rows[param.m_cell].value);
				valueText->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_WordWrap, true);
				CreateParam *cbParam = new CreateParam(param);
				valueText->AddEventCallback(
					0x100004, ContentDetailDialog::OnRowTextUpdate, cbParam);
			}
			break;
		}
		case 1: {
			paf::Plugin::TemplateOpenParam openParam;
			m_plugin->TemplateOpen(param.m_parent, paf::IDParam(0x35FEA1FFu), openParam);
			item = static_cast<paf::ui::ListItem *>(
				param.m_parent->FindChild(paf::IDParam(0x56D3D98Eu), 0));
			SetWidgetIdString(item, "");
			const paf::math::v4 &sz = *item->GetSize(0);
			param.m_list_view->SetCellSize(param.m_segment, param.m_cell, sz);
			break;
		}
		case 2: {
			paf::Plugin::TemplateOpenParam openParam;
			m_plugin->TemplateOpen(param.m_parent, paf::IDParam(0x0523107Fu), openParam);
			item = static_cast<paf::ui::ListItem *>(
				param.m_parent->FindChild(paf::IDParam(0x56D3D98Eu), 0));
			SetWidgetIdString(item, "");
			paf::math::v4 cellSize =
				param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
			item->SetSize(cellSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);

			paf::ui::Text *valueText = static_cast<paf::ui::Text *>(
				item->FindChild(paf::IDParam(0x0AA5684Cu), 0));
			if (valueText != NULL) {
				valueText->SetString(m_dialog->m_rows[param.m_cell].value);
				valueText->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_WordWrap, true);
				CreateParam *cbParam = new CreateParam(param);
				valueText->AddEventCallback(
					0x100004, ContentDetailDialog::OnRowTextUpdate, cbParam);
			}
			break;
		}
		case 4: {
			paf::Plugin::TemplateOpenParam openParam;
			m_plugin->TemplateOpen(param.m_parent, paf::IDParam(0xE618DF94u), openParam);
			item = static_cast<paf::ui::ListItem *>(
				param.m_parent->FindChild(paf::IDParam(0x56D3D98Eu), 0));
			SetWidgetIdString(item, "");
			paf::math::v4 cellSize =
				param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
			item->SetSize(cellSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);

			paf::ui::Widget *box = item->FindChild(paf::IDParam(0xD27D3DDDu), 0);
			box->m_draw_before_children = 1;

			paf::ui::Text *valueText = static_cast<paf::ui::Text *>(
				box->FindChild(paf::IDParam(0x0AA5684Cu), 0));
			if (valueText != NULL) {
				paf::wstring wlabel(m_plugin->GetString(
					m_dialog->m_rows[param.m_cell].labelId));
				valueText->SetString(wlabel);
				valueText->SetLayoutAttribute(
					paf::graph::TextLayoutAttribute_WordWrap, true);
				CreateParam *cbParam = new CreateParam(param);
				valueText->AddEventCallback(
					0x100004, ContentDetailDialog::OnRowTextUpdate, cbParam);
			}
			break;
		}
		default: {
			paf::Plugin::TemplateOpenParam openParam;
			m_plugin->TemplateOpen(param.m_parent, paf::IDParam(0x1ADC3706u), openParam);
			item = static_cast<paf::ui::ListItem *>(
				param.m_parent->FindChild(paf::IDParam(0x56D3D98Eu), 0));
			break;
		}
		}
		return item;
	}

	paf::Plugin *m_plugin;
	ContentDetailDialog *m_dialog;
};

} // namespace

ContentDetailDialog::ContentDetailDialog(paf::Plugin *plugin, int32_t mode, CloseCallback cb,
					 void *userData)
	: m_plugin(plugin),
	  m_dialogId(-1),
	  m_mode(mode),
	  m_listView(NULL),
	  m_icon(),
	  m_detailFlags(0),
	  m_attrFlags(0),
	  m_hasDetailInfo(false),
	  m_callback(cb),
	  m_userData(userData),
	  m_page(NULL)
{
	sce_paf_memset(m_info.title, 0, sizeof(m_info.title));
	sce_paf_memset(m_info.subtitle, 0, sizeof(m_info.subtitle));
	sce_paf_memset(m_info.description, 0, sizeof(m_info.description));
	m_info.dateStr = "";
	m_info.sizeStr = "";
	m_info.size = 0;
	m_info.isProtected = false;
	m_info.isAddcont = false;
	m_info.hasSaveData = false;
	m_info.appType = 0;
	m_info.detailTextPrimary = L"";
	m_info.detailTextSecondary = L"";
	m_info.detailTextTertiary = L"";
	m_info.detailTextQuaternary = L"";
	m_info.dirPath = "";
	m_info.subDirPath = "";
}

ContentDetailDialog::~ContentDetailDialog()
{
	if (m_job.get() != NULL)
		m_job->Cancel();
	m_userData = NULL;
	m_page = NULL;
	m_plugin = NULL;
	m_callback = NULL;
	if (m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
}

void ContentDetailDialog::SetupNormalPage(paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	paf::ui::Widget *iconWidget = page->FindChild(paf::IDParam(0x78B56629u), 0);
	if (iconWidget != NULL) {
		iconWidget->Hide(0xff, NULL, NULL, 0.0f);
		iconWidget->SetTexture(m_icon);
		iconWidget->Show(0xff, NULL, NULL, 0.0f);
		iconWidget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		iconWidget->SetMetaAlpha(1.0f, new paf::Timer(0.0f, 0, -1, 0), 0x10003, 0, 0.0f,
					 NULL, NULL);
	}

	paf::ui::Widget *titleWidget = page->FindChild(paf::IDParam(0x8C3603E1u), 0);
	if (titleWidget != NULL) {
		paf::wstring title;
		if (m_info.isProtected) {
			title = m_plugin->GetString(paf::IDParam(0x8F2B09B2u));
			titleWidget->SetString(title);
		} else {
			paf::common::Utf8ToUtf16(m_info.title, &title, 2);
			titleWidget->SetString(title);
		}
		titleWidget->AddEventCallback(0x100004, OnNormalTitleUpdate, this);
	}

	m_listView->Hide(0xff, NULL, NULL, 0.0f);
	m_listView->Clear();
	m_listView->BlockSync();
	m_listView->SetScrollType(static_cast<paf::ui::ListView::ScrollType>(0));
	m_listView->SetGenerateMargin(paf::math::v2(210.0f, 210.0f));
	m_listView->m_clip_mode = 1;
	m_listView->SetVerticalBarMargin(paf::math::v4(9.0f, 9.0f, 9.0f, 0.0f));
	m_listView->SetItemFactory(new NormalDetailItemFactory(m_plugin, this));
	m_listView->InsertSegment(0, 1);
	m_listView->SetSegmentLayoutType(0, static_cast<paf::ui::ListView::LayoutType>(2));
	m_listView->SetCellSizeDefault(0, paf::math::v4(760.0f, 70.0f, 0.0f, 0.0f));
	m_listView->InsertCell(0, 0, m_rows.size());
	m_listView->m_effector_enabled = false;
	m_listView->UnblockSync();
	m_listView->Show(0xff, NULL, NULL, 0.0f);
}

void ContentDetailDialog::SetupSimplePage(paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	paf::ui::Widget *titleWidget = page->FindChild(paf::IDParam(0xCD0735D3u), 0);
	if (titleWidget != NULL) {
		paf::wstring title;
		paf::common::Utf8ToUtf16(m_info.title, &title, 2);
		titleWidget->SetString(title);
		titleWidget->AddEventCallback(0x100004, OnSimpleTitleUpdate, this);
	}

	m_listView->Hide(0xff, NULL, NULL, 0.0f);
	m_listView->Clear();
	m_listView->SetScrollType(static_cast<paf::ui::ListView::ScrollType>(0));
	m_listView->SetGenerateMargin(paf::math::v2(480.0f, 480.0f));
	SimpleDetailItemFactory *factory = new SimpleDetailItemFactory(m_plugin, this);
	factory->m_plugin = m_plugin;
	m_listView->SetItemFactory(factory);
	m_listView->SetSize(paf::math::v4(960.0f, 385.0f, 0.0f, 0.0f), NULL, 0, 0x10004, 0.0f,
			    NULL, NULL);
	m_listView->InsertSegment(0, 1);
	m_listView->SetSegmentLayoutType(0, static_cast<paf::ui::ListView::LayoutType>(2));
	m_listView->SetCellSizeDefault(0, paf::math::v4(660.0f, 70.0f, 0.0f, 0.0f));
	m_listView->InsertCell(0, 0, 5);
	m_listView->m_effector_enabled = false;
	m_listView->Show(0xff, NULL, NULL, 0.0f);
	m_listView->SetVerticalBarMargin(paf::math::v4(6.0f, 6.0f, 9.0f, 0.0f));
	m_listView->m_clip_mode = 1;
}

int32_t ContentDetailDialog::OpenTemplate(paf::ui::Widget *parent)
{
	if (parent == NULL)
		return -1;

	uint32_t tplHash = 0x20E72D94u;
	if (m_mode == 2 || m_mode == 3 || m_mode == 4) {
		tplHash = 0xA8AD99E5u;
	} else if (m_mode == 0 || m_mode == 1) {
		tplHash = 0xD475D5DEu;
	}

	paf::Plugin::TemplateOpenParam openParam;
	return g_plugin->TemplateOpen(parent, paf::IDParam(tplHash), openParam);
}

void ContentDetailDialog::BuildPage(paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	paf::ui::Widget *bg = page->FindChild(paf::IDParam(0x3C15CCB1u), 0);
	if (bg == NULL)
		return;
	gamedataSetupPageBg(bg);

	paf::ui::Widget *container = page->FindChild(paf::IDParam(0xAED46D0Bu), 0);
	if (container != NULL) {
		if (OpenTemplate(container) < 0)
			return;
	}

	paf::ui::Widget *w = page->FindChild(paf::IDParam(0xE72FDD61u), 0);
	m_listView = (w != NULL && w->IsInherit(paf::ui::ListView::TypeName()))
			     ? static_cast<paf::ui::ListView *>(
				       page->FindChild(paf::IDParam(0xE72FDD61u), 0))
			     : NULL;
	if (m_listView == NULL)
		return;

	m_listView->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, 0, 0x10001, 0.0f, NULL,
			     NULL);
	gamedataSetFocusWidget(m_listView);
	gamedataSetOptionButtonLeftFocus(m_listView);
	gamedataSetFocusBackButton();

	if (m_mode == 5)
		SetupSimplePage(page);
	else
		SetupNormalPage(page);
}

void ContentDetailDialog::Open()
{
	paf::Plugin::PageOpenParam openParam;
	openParam.fade = true;

	paf::ui::Widget *page;
	if (m_mode == 5)
		page = m_plugin->PageOpen(paf::IDParam(0xB955E9DCu), openParam);
	else
		page = m_plugin->PageOpen(paf::IDParam(0x7E7AB560u), openParam);

	BuildPage(page);
	m_page = page;

	paf::ui::Widget *backBtn = page->FindChild(paf::IDParam(0x6062F24Bu), 0);
	if (backBtn != NULL) {
		backBtn->AddEventCallback(0x100002, OnBackPressed, this);
		gamedataFurlSetTitleWidget(g_furlMgr, backBtn);
	}
}

void ContentDetailDialog::Close()
{
	paf::Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	if (m_plugin != NULL) {
		if (m_mode == 5)
			m_plugin->PageClose(paf::IDParam(0xB955E9DCu), closeParam);
		else
			m_plugin->PageClose(paf::IDParam(0x7E7AB560u), closeParam);
	}
}

void ContentDetailDialog::AddRowW(int32_t type, const paf::IDParam &labelId,
				  const paf::wstring &value)
{
	ContentDetailRow row;
	row.type = type;
	row.labelId = labelId;
	row.value = value;
	m_rows.push_back(row);
}

void ContentDetailDialog::AddRow(int32_t type, const paf::IDParam &labelId,
				 const paf::string &value)
{
	ContentDetailRow row;
	row.type = type;
	row.labelId = labelId;
	paf::wstring wval;
	paf::common::Utf8ToUtf16(value, &wval, 2);
	row.value = wval;
	m_rows.push_back(row);
}

void ContentDetailDialog::BuildDefaultRows(const ContentDetailInfo &info)
{
	{
		paf::string sub("-");
		paf::string desc("-");
		if (!info.isProtected) {
			if (info.subtitle[0] != '\0')
				sub = info.subtitle;
			if (info.description[0] != '\0')
				desc = info.description;
		}
		AddRow(0, paf::IDParam(0x0BB94ACAu), sub);
		AddRow(0, paf::IDParam(0x05FB0FF1u), desc);
	}

	AddRow(0, paf::IDParam(0xBCD53A45u), info.dateStr);

	paf::wstring sizeStr(L"-");
	if (info.size != 0)
		shellSizeText(&sizeStr, info.size);
	AddRowW(0, paf::IDParam(0x29C686ECu), sizeStr);
}

void ContentDetailDialog::BuildSimpleRows(const ContentDetailInfo &info)
{
	static const uint32_t kLabelHashes[5] = {
		0xBCD53A45u, 0x29C686ECu, 0x40D2B66Cu, 0x1C2C0E54u, 0x5747EC79u
	};
	for (int32_t i = 0; i < 5; ++i) {
		paf::wstring wlabel(m_plugin->GetString(paf::IDParam(kLabelHashes[i])));
		paf::string utf8;
		paf::common::Utf16ToUtf8(wlabel, &utf8);
		m_headerLabels[i] = utf8;
	}
	for (int32_t i = 0; i < 5; ++i)
		m_headerValues[i] = "-";

	if (!info.detailTextPrimary.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(info.detailTextPrimary, &utf8);
		m_headerValues[0] = utf8;
	}
	if (info.size != 0) {
		paf::wstring wsize;
		shellSizeText(&wsize, info.size);
		paf::string utf8;
		paf::common::Utf16ToUtf8(wsize, &utf8);
		m_headerValues[1] = utf8;
	}
	if (!info.detailTextSecondary.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(info.detailTextSecondary, &utf8);
		m_headerValues[2] = utf8;
	}
	if (!info.detailTextTertiary.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(info.detailTextTertiary, &utf8);
		m_headerValues[3] = utf8;
	}
	if (!info.detailTextQuaternary.empty()) {
		paf::string utf8;
		paf::common::Utf16ToUtf8(info.detailTextQuaternary, &utf8);
		m_headerValues[4] = utf8;
	}
}

void ContentDetailDialog::BuildMode4Rows(const ContentDetailInfo &info)
{
	m_hasDetailInfo = true;
	{
		paf::string val("-");
		if (!info.sizeStr.empty())
			val = info.sizeStr;
		AddRow(0, paf::IDParam(0xBCD53A45u), val);
	}
	{
		paf::string val("-");
		if (info.size != 0)
			val = info.dateStr;
		AddRow(0, paf::IDParam(0x93CB7D8Bu), val);
	}
	paf::wstring sizeStr(m_plugin->GetString(paf::IDParam(0xAF471967u)));
	if (info.size != 0)
		shellSizeText(&sizeStr, info.size);
	AddRowW(0, paf::IDParam(0x29C686ECu), sizeStr);
}

void ContentDetailDialog::BuildMode3Rows(const ContentDetailInfo &info)
{
	m_hasDetailInfo = true;
	uint32_t saveHash = info.hasSaveData ? 0xB6A0A693u : 0xE1CAD422u;
	AddRowW(0, paf::IDParam(0xAC750388u),
		paf::wstring(m_plugin->GetString(paf::IDParam(saveHash))));

	{
		paf::string appTypeStr("-");
		if (info.appType == 0) {
			paf::wstring w(m_plugin->GetString(paf::IDParam(0x18C0105Au)));
			paf::string u;
			paf::common::Utf16ToUtf8(w, &u);
			appTypeStr = u;
		} else if (info.appType == 1) {
			paf::wstring w(m_plugin->GetString(paf::IDParam(0xEABB577Au)));
			paf::string u;
			paf::common::Utf16ToUtf8(w, &u);
			appTypeStr = u;
		}
		AddRow(0, paf::IDParam(0xD9856323u), appTypeStr);
	}
	{
		paf::string dateVal("-");
		if (info.size != 0)
			dateVal = info.dateStr;
		AddRow(0, paf::IDParam(0xBCD53A45u), dateVal);
	}
	{
		paf::string verVal("-");
		if (!info.sizeStr.empty())
			verVal = info.sizeStr;
		AddRow(0, paf::IDParam(0x93CB7D8Bu), verVal);
	}
	paf::wstring sizeStr(m_plugin->GetString(paf::IDParam(0xAF471967u)));
	if (info.size != 0)
		shellSizeText(&sizeStr, info.size);
	AddRowW(0, paf::IDParam(0x29C686ECu), sizeStr);
}

void ContentDetailDialog::SetBasicInfo(const char *contentId, const ContentDetailInfo &info)
{
	m_info = info;
	m_detailType = reinterpret_cast<int32_t>(contentId);
	switch (m_mode) {
	case 3:
		BuildMode3Rows(info);
		break;
	case 4:
		BuildMode4Rows(info);
		break;
	case 5:
		BuildSimpleRows(info);
		break;
	default:
		BuildDefaultRows(info);
		break;
	}
}

void ContentDetailDialog::SetIcon(const paf::intrusive_ptr<paf::graph::Surface> &icon)
{
	m_icon = icon;
}

void ContentDetailDialog::SetDetailInfo(int32_t category, const ContentDetailInfo &info,
					int32_t detailType, const char *versionStr,
					uint32_t count)
{
	m_hasDetailInfo = true;
	m_info = info;
	m_detailType = detailType;

	if (category == 4) {
		uint32_t typeHash = 0x18C0105Au;
		if (info.appType != 2 && info.appType != 3) {
			typeHash = (info.appType == 1) ? 0xEABB577Au : 0xAF471967u;
		}
		paf::wstring wtype(m_plugin->GetString(paf::IDParam(typeHash)));
		AddRowW(0, paf::IDParam(0xD9856323u), wtype);
	}

	{
		paf::wstring countStr(m_plugin->GetString(paf::IDParam(0xAF471967u)));
		if (count != 0) {
			char buf[64];
			sceClibMemset(buf, 0, sizeof(buf));
			sceClibSnprintf(buf, sizeof(buf), "%u", count);
			paf::common::Utf8ToUtf16(buf, &countStr, 0);
			countStr = shellFormatText(
				m_plugin->GetString(paf::IDParam(0x3C165504u)), countStr.c_str());
		}
		AddRowW(0, paf::IDParam(0x672AAF09u), countStr);
	}

	AddRow(0, paf::IDParam(0xBCD53A45u), info.sizeStr);

	{
		paf::wstring sizeStr(m_plugin->GetString(paf::IDParam(0xAF471967u)));
		if (info.size != 0)
			shellSizeText(&sizeStr, info.size);
		AddRowW(0, paf::IDParam(0x29C686ECu), sizeStr);
	}

	AddRow(0, paf::IDParam(0x2A6326F2u), paf::string(versionStr));
}

void ContentDetailDialog::SetSubLabels(const paf::string &parental,
				       const paf::string &expiration,
				       const paf::string &license)
{
	AddRow(0, paf::IDParam(0x40D2B66Cu), parental);
	AddRow(0, paf::IDParam(0x1C2C0E54u), expiration);
	AddRow(0, paf::IDParam(0x5747EC79u), license);
}

void ContentDetailDialog::AddSubItem(const ContentDetailInfo &item)
{
	if (!m_hasDetailInfo)
		return;

	AddRow(1, paf::IDParam(0u), paf::string(""));
	AddRow(2, paf::IDParam(0x29C686ECu), paf::string(item.title));
	AddRowW(3, paf::IDParam(0xBCD53A45u), item.detailTextPrimary);
	{
		paf::wstring sizeStr;
		shellSizeText(&sizeStr, item.size);
		AddRowW(3, paf::IDParam(0x29C686ECu), sizeStr);
	}
	AddRowW(3, paf::IDParam(0x40D2B66Cu), item.detailTextSecondary);
	AddRowW(3, paf::IDParam(0x1C2C0E54u), item.detailTextTertiary);
	AddRowW(3, paf::IDParam(0x5747EC79u), item.detailTextQuaternary);
}

void ContentDetailDialog::SetStatusInfo(uint32_t status, uint64_t size)
{
	if (!m_hasDetailInfo || status == 0)
		return;

	AddRow(1, paf::IDParam(0u), paf::string(""));

	paf::IDParam statusId(0u);
	if (status == 1)
		statusId.m_idhash = 0x00940C25u;
	else if (status == 2)
		statusId.m_idhash = 0x9789C77Du;

	AddRow(4, statusId, paf::string(""));

	paf::wstring sizeStr;
	shellSizeText(&sizeStr, size);
	AddRowW(3, paf::IDParam(0x29C686ECu), sizeStr);
}

void ContentDetailDialog::SetAddcontInfo(const char *contentId, const ContentDetailInfo &info)
{
	m_hasDetailInfo = true;
	m_info = info;
	m_detailType = reinterpret_cast<int32_t>(contentId);

	AddRow(0, paf::IDParam(0xA2145E55u), paf::string(""));
	AddRow(0, paf::IDParam(0xBCD53A45u), info.dateStr);

	paf::wstring sizeStr;
	shellSizeText(&sizeStr, info.size);
	AddRowW(0, paf::IDParam(0x29C686ECu), sizeStr);
}

void ContentDetailDialog::Refresh()
{
	if (m_page == NULL)
		return;
	if (m_job.get() != NULL)
		m_job->Cancel();
	if (m_mode == 5)
		SetupSimplePage(m_page);
	else
		SetupNormalPage(m_page);
}

void ContentDetailDialog::OnSimpleTitleUpdate(int32_t type, paf::ui::Handler *handler,
					      paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	ContentDetailDialog *self = static_cast<ContentDetailDialog *>(userData);
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	if (text == NULL || self == NULL)
		return;

	text->DeleteEventCallback(0x100004, NULL, NULL);
	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	if (lineCount >= 3) {
		float h = (float)(lineCount - 2) * 40.0f + 80.0f;
		text->SetSize(paf::math::v4(596.0f, h, 0.0f, 0.0f), NULL, 0, 0x10004, 0.0f, NULL,
			      NULL);
		float y = (float)(146.0 - (double)((float)(lineCount - 2) * 40.0f));
		self->m_listView->SetPos(paf::math::v4(0.0f, y, 0.0f, 0.0f), NULL, 0, 0x10000,
					 0.0f, NULL, NULL);
	}
}

void ContentDetailDialog::OnNormalTitleUpdate(int32_t type, paf::ui::Handler *handler,
					      paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	ContentDetailDialog *self = static_cast<ContentDetailDialog *>(userData);
	paf::ui::Widget *title = static_cast<paf::ui::Widget *>(handler);
	if (self == NULL || title == NULL)
		return;

	title->DeleteEventCallback(0x100004, NULL, NULL);

	paf::ui::Widget *parent = title->m_parent;
	paf::ui::Box *box = (parent != NULL && parent->IsInherit(paf::ui::Box::TypeName()))
				    ? static_cast<paf::ui::Box *>(parent)
				    : NULL;

	float iconH = 0.0f;
	paf::ui::Widget *icon = NULL;
	if (box != NULL) {
		icon = box->FindChild(paf::IDParam(0x78B56629u), 0);
		if (icon != NULL)
			iconH = icon->GetSize(0)->extract_y();
	}

	float titleH = title->GetSize(0)->extract_y();
	if (iconH < titleH) {
		float delta = titleH - iconH;
		paf::math::v4 pos = self->m_listView->GetPos(
			0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(pos.extract_y() - delta);
		self->m_listView->SetPos(pos, NULL, 0, 0x10000, 0.0f, NULL, NULL);

		paf::math::v4 sz = *self->m_listView->GetSize(0);
		sz.set_y(sz.extract_y() - delta);
		self->m_listView->SetSize(sz, NULL, 0, 0x10004, 0.0f, NULL, NULL);

		title->SetAlign(title->m_align_x, 2, title->m_align_z, NULL);
		icon->SetAlign(icon->m_align_x, 2, icon->m_align_z, NULL);
		self->m_listView->SetFocus(
			0, 0, static_cast<paf::ui::ListView::FocusAlignType>(0), NULL);
	}
}

void ContentDetailDialog::OnRowTextUpdate(int32_t type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	paf::ui::listview::ItemFactory::CreateParam *param =
		static_cast<paf::ui::listview::ItemFactory::CreateParam *>(userData);
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	if (param == NULL)
		return;

	if (text != NULL) {
		text->DeleteEventCallback(0x100004, NULL, NULL);
		uint32_t lineCount = 0;
		text->GetLineCount(lineCount);
		float extraH = 0.0f;
		if (lineCount > 1) {
			float fontSize = 0.0f;
			float lineSpace = 0.0f;
			if (text->GetDrawObj(0) != NULL &&
			    text->GetDrawObj(0)->IsInherit(paf::graph::TextObj::DrawObjType())) {
				paf::graph::TextObj *textObj =
					static_cast<paf::graph::TextObj *>(text->GetDrawObj(0));
				if (textObj != NULL) {
					if (textObj->GetStyleAttribute(
						    paf::graph::TextStyleAttribute_Point, 0,
						    fontSize) >= 0) {
						extraH += fontSize;
					}
					if (textObj->GetLayoutAttribute(
						    paf::graph::TextLayoutAttribute_LineSpace,
						    lineSpace) >= 0) {
						extraH += lineSpace;
					}
					extraH *= (float)(lineCount - 1);
				}
			}
		}

		paf::ui::ListItem *item =
			param->m_list_view->GetListItem(param->m_segment, param->m_cell);
		if (item != NULL) {
			paf::math::v4 sz =
				param->m_list_view->GetCellSizeDefault(param->m_segment);
			sz.set_y(sz.extract_y() + extraH);
			item->SetSize(sz, NULL, 0, 0x10004, 0.0f, NULL, NULL);
			param->m_list_view->SetCellSize(param->m_segment, param->m_cell, sz);
		}
	}

	delete param;
}

void ContentDetailDialog::OnBackPressed(int32_t type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	ContentDetailDialog *self = static_cast<ContentDetailDialog *>(userData);
	if (self != NULL && self->m_callback != NULL)
		self->m_callback(0, self->m_detailType, self->m_userData);
}
