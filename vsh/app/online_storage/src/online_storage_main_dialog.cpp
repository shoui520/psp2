/*
 * online_storage_main_dialog.cpp: OnlineStorageFurlManager, OnlineStorageDetailPage,
 * and overwrite/join dialogs (0x810078EC..0x810091A8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <timer/timer.h>
#include <graphics/drawobj/text_obj.h>
#include <common/char_encoding.h>
#include <widget/w_box.h>
#include <widget/w_dialog.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "online_storage_controller.h"

void shellSizeText(paf::wstring *text, SceUInt64 size);

OnlineStorageFurlManager *g_onlineStorageFurlManager = NULL;

static const CommonGuiDialogPage s_overwriteDialogPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0x454D454Eu }
};

static const CommonGuiDialogButton s_overwriteDialogButtons[] = {
	{ 12, 0x805BECA6u, 2, 0x20413274u },
	{ 13, 0x2F85F1E9u, 1, 0x20413274u },
	{ 0, 0, 0, 0 }
};

static const paf::ui::Dialog::PartsList s_overwriteDialogParts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 24, paf::IDParam(0x2A35777Au) },
	{ 25, paf::IDParam(0x6649ECD9u) },
	{ 26, paf::IDParam(0x0AD90632u) },
	{ 27, paf::IDParam(0x86707EFBu) },
	{ 28, paf::IDParam(0x89736D7Eu) },
	{ 29, paf::IDParam(0x9B015082u) },
	{ 30, paf::IDParam(0xEFE5EEDEu) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 13, paf::IDParam(0xBD559A97u) },
	{ 0,  paf::IDParam() }
};

/* 0x8103B54C / 0x8103B5DC / 0x8103B76C */
class OverwriteButtonReadyListener : public paf::ui::EventListener {
public:
	explicit OverwriteButtonReadyListener(int dialogId)
		: m_dialogId(dialogId)
	{
	}

	virtual ~OverwriteButtonReadyListener()
	{
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = (paf::ui::Widget *)self;
		paf::graph::DrawObj *obj = w->GetDrawObj(1);
		if (obj == NULL || !obj->IsInherit(paf::graph::TextObj::DrawObjType()))
			return 0;
		paf::graph::TextObj *text = (paf::graph::TextObj *)obj;
		float point = 0.0f;
		text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, point);
		if (point == 22.0f) {
			paf::math::v4 col = text->GetColor();
			col.set_w(1.0f);
			text->SetColor(col);
			return 0;
		}
		uint32_t lines = 0;
		if (text->GetLineCount(lines) != 0)
			return 0;
		if (lines > 1) {
			for (int i = 12; i <= 14; ++i) {
				paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, i);
				if (btn == NULL)
					continue;
				paf::graph::DrawObj *bobj = btn->GetDrawObj(1);
				if (bobj != NULL && bobj->IsInherit(paf::graph::TextObj::DrawObjType())) {
					((paf::graph::TextObj *)bobj)->SetStyleAttribute(
						paf::graph::TextStyleAttribute_Point, 0, 0, 22.0f);
				}
			}
		} else {
			for (int i = 12; i <= 14; ++i) {
				paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, i);
				if (btn == NULL)
					continue;
				paf::graph::DrawObj *bobj = btn->GetDrawObj(1);
				if (bobj != NULL) {
					paf::math::v4 col = bobj->GetColor();
					col.set_w(1.0f);
					bobj->SetColor(col);
				}
			}
		}
		return 0;
	}

private:
	int m_dialogId;
};

/* 0x81007ABE */
static void onFurlPopAnimComplete(paf::Timer *timer, paf::ui::Widget *widget, void *userData)
{
	(void)timer;
	(void)userData;
	if (widget != NULL)
		widget->DestroyWidget();
}

OnlineStorageFurlManager::OnlineStorageFurlManager(paf::Plugin *plugin, void *owner)
	: m_plugin(plugin),
	  m_owner(owner),
	  m_stack(false),
	  m_popCb(NULL),
	  m_popUserData(NULL),
	  m_locked(false)
{
}

OnlineStorageFurlManager::~OnlineStorageFurlManager()
{
}

/* 0x81007A64 */
OnlineStorageFurlManager *OnlineStorageFurlManager::Create(paf::Plugin *plugin, void *owner)
{
	g_onlineStorageFurlManager = new OnlineStorageFurlManager(plugin, owner);
	return g_onlineStorageFurlManager;
}

/* 0x81007A9E */
void OnlineStorageFurlManager::Destroy(void)
{
	if (g_onlineStorageFurlManager != NULL) {
		delete g_onlineStorageFurlManager;
		g_onlineStorageFurlManager = NULL;
	}
}

/* 0x810078EC */
void OnlineStorageFurlManager::PushWidget(paf::ui::Widget *widget)
{
	if (widget == NULL)
		return;
	paf::Timer *timer = new paf::Timer();
	widget->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
	m_stack.Push(widget);
}

/* 0x810079A4 */
void OnlineStorageFurlManager::PopWidget(void)
{
	if (m_locked)
		return;
	if (m_popCb != NULL)
		m_popCb(&m_stack, m_popUserData);
	paf::ui::Widget *w = m_stack.Pop();
	if (w != NULL) {
		paf::Timer *timer = new paf::Timer();
		w->SetMetaAlpha(0.0f, timer, 0x10003, 0, 0.0f, (paf::ui::AnimCB)onFurlPopAnimComplete, NULL);
	}
}

/* Detail page back button callback (0x81008AD2) */
void OnlineStorageDetailPage::OnBackPressed(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	OnlineStorageDetailPage *page = (OnlineStorageDetailPage *)userData;
	if (page != NULL && page->m_callback != NULL)
		page->m_callback(0, page->m_userData);
}

/* Detail ListView item factory */
class DetailListItemFactory : public paf::ui::listview::ItemFactory {
public:
	DetailListItemFactory(paf::Plugin *plugin, OnlineStorageDetailPage *page)
		: m_plugin(plugin), m_page(page)
	{
	}

	virtual ~DetailListItemFactory()
	{
	}

	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		paf::Plugin::TemplateOpenParam openParam;
		paf::IDParam tmplId(0x72463716u);
		m_plugin->TemplateOpen(param.m_parent, tmplId, openParam);

		paf::IDParam itemId(0x56D3D98Eu);
		paf::ui::Widget *itemWidget = param.m_parent->FindChild(itemId, 0);
		if (itemWidget == NULL)
			return NULL;

		itemWidget->SetName("");
		paf::math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		itemWidget->SetSize(cellSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

		paf::IDParam boxId(0xD27D3DDDu);
		paf::ui::Widget *box = itemWidget->FindChild(boxId, 0);
		if (box != NULL) {
			paf::IDParam labelId(0x7778E013u);
			paf::ui::Widget *labelWidget = box->FindChild(labelId, 0);
			const paf::vector<OnlineStorageDetailRow> &rows = m_page->GetRows();
			if (labelWidget != NULL && (size_t)param.m_cell < rows.size()) {
				SceUInt32 hash = 0;
				switch (rows[param.m_cell].kind) {
				case 0:
					hash = 0x7DC5822Fu;
					break;
				case 1:
					hash = 0xD9856323u;
					break;
				case 2:
					hash = 0xBCD53A45u;
					break;
				case 3:
					hash = 0x93CB7D8Bu;
					break;
				case 4:
					hash = 0x29C686ECu;
					break;
				default:
					break;
				}
				paf::IDParam strId(hash);
				const wchar_t *labelStr = m_plugin->GetString(strId);
				paf::wstring wlabel((labelStr != NULL) ? labelStr : L"");
				labelWidget->SetString(wlabel);
			}

			paf::IDParam valId(0xA7122E02u);
			paf::ui::Widget *valWidget = box->FindChild(valId, 0);
			if (valWidget != NULL && (size_t)param.m_cell < rows.size()) {
				paf::wstring val = rows[param.m_cell].text;
				if (val.empty())
					val = L"-";
				valWidget->SetString(val);
			}
		}

		return (paf::ui::ListItem *)itemWidget;
	}

private:
	paf::Plugin *m_plugin;
	OnlineStorageDetailPage *m_page;
};

/* 0x81007ACC */
OnlineStorageDetailPage::OnlineStorageDetailPage(paf::Plugin *plugin, CloseCallback cb, void *userData)
	: m_plugin(plugin),
	  m_callback(cb),
	  m_userData(userData),
	  m_iconSurface(),
	  m_title(),
	  m_rows()
{
	m_title.clear();
	m_rows.clear();
}

/* 0x81007B6A */
OnlineStorageDetailPage::~OnlineStorageDetailPage()
{
}

/* 0x81007BD6 */
void OnlineStorageDetailPage::SetServerItem(const OnlineStorageServerItemInfo &item)
{
	m_rows.clear();
	m_title = item.titleName;
	m_iconSurface = item.iconSurface;

	paf::IDParam locId(0x7DC5822Fu);
	const wchar_t *locStr = m_plugin->GetString(locId);
	OnlineStorageDetailRow row0;
	row0.kind = 0;
	row0.text = (locStr != NULL) ? locStr : L"";
	m_rows.push_back(row0);

	OnlineStorageDetailRow row2;
	row2.kind = 2;
	paf::common::Utf8ToUtf16(item.subTitle, &row2.text, 8);
	m_rows.push_back(row2);

	OnlineStorageDetailRow row3;
	row3.kind = 3;
	paf::common::Utf8ToUtf16(item.detail, &row3.text, 8);
	m_rows.push_back(row3);

	OnlineStorageDetailRow row4;
	row4.kind = 4;
	shellSizeText(&row4.text, (SceUInt64)item.fileSize);
	m_rows.push_back(row4);
}

/* 0x81007F24 */
void OnlineStorageDetailPage::SetLocalItem(const OnlineStorageItemInfo &item)
{
	m_rows.clear();
	m_title = item.titleName;
	m_iconSurface = item.iconSurface;

	paf::IDParam locId((item.storageType == 0) ? 0xB6A0A693u : 0xE1CAD422u);
	const wchar_t *locStr = m_plugin->GetString(locId);
	OnlineStorageDetailRow row0;
	row0.kind = 0;
	row0.text = (locStr != NULL) ? locStr : L"";
	m_rows.push_back(row0);

	OnlineStorageDetailRow row1;
	row1.kind = 1;
	paf::common::Utf8ToUtf16(item.shortTitle, &row1.text, 8);
	m_rows.push_back(row1);

	OnlineStorageDetailRow row2;
	row2.kind = 2;
	paf::common::Utf8ToUtf16(item.subTitle, &row2.text, 8);
	m_rows.push_back(row2);

	OnlineStorageDetailRow row3;
	row3.kind = 3;
	paf::common::Utf8ToUtf16(item.detail, &row3.text, 8);
	m_rows.push_back(row3);

	OnlineStorageDetailRow row4;
	row4.kind = 4;
	shellSizeText(&row4.text, (SceUInt64)item.fileSize);
	m_rows.push_back(row4);
}

/* 0x810082FA */
void OnlineStorageDetailPage::PopulatePage(paf::ui::Scene *scene)
{
	if (scene == NULL)
		return;

	paf::IDParam bgId(0x9FA39B7Du);
	paf::ui::Widget *bg = scene->FindChild(bgId, 0);
	if (bg != NULL) {
		paf::math::v4 bgColor(0.0f, 0.21568628f, 0.56862748f, 1.0f);
		bg->SetColor(bgColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}

	paf::IDParam backBtnId(0x81FC913Cu);
	paf::ui::Widget *backBtn = scene->FindChild(backBtnId, 0);
	if (backBtn != NULL)
		backBtn->AddEventListener(0x10000008, new paf::ui::EventCBListener(OnBackPressed, this), true);

	paf::IDParam titleId(0x377CAD88u);
	paf::ui::Widget *titleWidget = scene->FindChild(titleId, 0);
	if (titleWidget != NULL) {
		paf::wstring wtitle;
		paf::common::Utf8ToUtf16(m_title, &wtitle, 8);
		titleWidget->SetString(wtitle);
	}

	paf::IDParam iconId(0x9D59DB18u);
	paf::ui::Widget *iconWidget = scene->FindChild(iconId, 0);
	if (iconWidget != NULL) {
		if (m_iconSurface.get() != NULL) {
			iconWidget->SetTexture(m_iconSurface);
		} else {
			paf::IDParam defTexId(0x264C5084u);
			paf::intrusive_ptr<paf::graph::Surface> defSurf = m_plugin->GetTexture(defTexId);
			iconWidget->SetTexture(defSurf);
		}
	}

	paf::IDParam listId(0x088F1D0Du);
	paf::ui::Widget *listWidget = scene->FindChild(listId, 0);
	if (listWidget != NULL) {
		paf::ui::ListView *listView = (paf::ui::ListView *)listWidget;
		listView->Clear();
		if (!m_rows.empty()) {
			paf::math::v4 sz(960.0f, (float)(75 * m_rows.size() + 10), 0.0f, 0.0f);
			listView->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			listView->SetScrollType((paf::ui::ListView::ScrollType)0);
			listView->SetItemFactory(new DetailListItemFactory(m_plugin, this));
			listView->InsertSegment(0, 1);
			listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST);
			paf::math::v4 cellSz(660.0f, 70.0f, 0.0f, 0.0f);
			listView->SetCellSizeDefault(0, cellSz);
			listView->InsertCell(0, 0, m_rows.size());
		}
	}

	paf::IDParam rootId(0x9C9138BFu);
	paf::ui::Widget *root = scene->FindChild(rootId, 0);
	if (root != NULL && OnlineStorageFurlManager::Instance() != NULL)
		OnlineStorageFurlManager::Instance()->PushWidget(root);
}

/* 0x8100897A */
void OnlineStorageDetailPage::Open(void)
{
	paf::Plugin::PageOpenParam openParam;
	openParam.draw_layer = 40;
	openParam.fade = true;
	paf::IDParam pageId(0x7E7AB560u);
	paf::ui::Scene *scene = m_plugin->PageOpen(pageId, openParam);
	if (scene != NULL)
		PopulatePage(scene);
}

/* 0x81008A2E */
void OnlineStorageDetailPage::Close(void)
{
	paf::Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	paf::IDParam pageId(0x7E7AB560u);
	m_plugin->PageClose(pageId, closeParam);
}

/* 0x81008AE4 */
int onlineStorageOpenOverwriteDialog(const OnlineStorageOverwriteParam *param)
{
	CommonGuiLayoutDialogParam dlg;
	dlg.resourcePlugin = param->base.resourcePlugin;
	dlg.heading = param->heading;
	dlg.text = param->message;
	dlg.layout.page = &s_overwriteDialogPage;
	dlg.layout.parts = s_overwriteDialogParts;
	dlg.layout.buttons = s_overwriteDialogButtons;
	dlg.priority = 33;
	dlg.handler = param->handler;

	int id = SceCommonGuiDialog_CCFCD9A6(&dlg);
	if (id >= 0) {
		paf::ui::Widget *w;
		w = SceCommonGuiDialog_8947FC23(id, 24);
		if (w != NULL)
			w->SetTexture(param->headerIcon);
		w = SceCommonGuiDialog_8947FC23(id, 25);
		if (w != NULL)
			w->SetTexture(param->srcIcon);
		w = SceCommonGuiDialog_8947FC23(id, 26);
		if (w != NULL)
			w->SetString(param->srcTitle);
		w = SceCommonGuiDialog_8947FC23(id, 27);
		if (w != NULL)
			w->SetString(param->srcDetail);
		w = SceCommonGuiDialog_8947FC23(id, 28);
		if (w != NULL)
			w->SetTexture(param->dstIcon);
		w = SceCommonGuiDialog_8947FC23(id, 29);
		if (w != NULL)
			w->SetString(param->dstTitle);
		w = SceCommonGuiDialog_8947FC23(id, 30);
		if (w != NULL)
			w->SetString(param->dstDetail);
		w = SceCommonGuiDialog_8947FC23(id, 12);
		if (w != NULL)
			w->AddEventListener(0x10000010, new OverwriteButtonReadyListener(id), true);
	}
	return id;
}
