/*
 * CalendarSelectView: target calendar selection ListView subview
 * (0x81008090..0x8100a438).
 */
#include <stddef.h>
#include <stdint.h>
#include <common/char_encoding.h>
#include <graphics/drawobj/draw_obj.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_image_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include "calendar_review_dialog_plugin.h"

using namespace paf;

static const uint32_t kHashTmplCalSelect     = 0x7B74DF7Au;
static const uint32_t kHashRootCalSelect     = 0x5B6B7FBEu;
static const uint32_t kHashFooterButtons     = 0x28B627CCu;
static const uint32_t kHashTextPrompt        = 0x8EF29784u;
static const uint32_t kHashListContainer     = 0x73175076u;
static const uint32_t kHashBtnCancel         = 0x3267A4BBu;
static const uint32_t kHashBtnSave           = 0xD5CFF5E3u;
static const uint32_t kHashTmplCalListView   = 0x8B9F2623u;
static const uint32_t kHashCalListView       = 0xE3F67895u;
static const uint32_t kHashTmplCalListItem   = 0x08A8659Fu;
static const uint32_t kHashCalListItem       = 0x889B5BD2u;
static const uint32_t kHashCheckMark         = 0x718E3B0Eu;
static const uint32_t kHashItemButton        = 0x2FEBFB62u;

class CalendarSelectItemFactory : public ui::listview::ItemFactory {
public:
	explicit CalendarSelectItemFactory(CalendarSelectView *view) : m_view(view) {}
	virtual ~CalendarSelectItemFactory() {}

	virtual ui::ListItem *Create(CreateParam &param)
	{
		if (m_view != NULL)
			return m_view->CreateCalendarItem(param.m_parent, param.m_cell);
		ui::ListItem *item = new ui::ListItem(param.m_parent, 0);
		item->SetName("");
		return item;
	}

	virtual void Start(StartParam &param)
	{
		if (param.m_item != NULL) {
			param.m_item->Hide(0xFF, NULL, NULL, 0.0f);
			param.m_item->Show(0xFF, new paf::Timer(0.0f), NULL, 0.0f);
		}
	}

	virtual void Stop(StopParam & /*param*/) {}

private:
	CalendarSelectView *m_view;
};

CalendarSelectView::CalendarSelectView(Plugin *plugin)
	: CalendarViewBase(plugin)
{
}

CalendarSelectView::~CalendarSelectView()
{
}

int CalendarSelectView::Create(ui::Widget *parent)
{
	int ret = OpenTemplate(parent, IDParam(kHashTmplCalSelect), IDParam(kHashRootCalSelect));
	if (m_root == NULL)
		return ret;

	ui::Widget *footer = m_root->FindChild(IDParam(kHashFooterButtons), 2);
	ui::Widget *promptWidget = m_root->FindChild(IDParam(kHashTextPrompt), 2);
	ui::Text *promptText = NULL;
	if (promptWidget != NULL && promptWidget->IsInherit(ui::Text::TypeName()))
		promptText = static_cast<ui::Text *>(promptWidget);
	ui::Widget *listContainer = m_root->FindChild(IDParam(kHashListContainer), 2);

	if (footer != NULL && promptText != NULL && listContainer != NULL) {
		float scale = 1.0f;
		bool hasScale = false;
		promptText->GetStyleAttribute(graph::TextStyleAttribute_EnlargeFontSize, 0, hasScale);
		if (hasScale) {
			float baseSize = 1.0f;
			float adjSize = 1.0f;
			promptText->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, baseSize);
			promptText->GetStyleAttribute(graph::TextStyleAttribute_DrawPoint, 0, adjSize);
			scale = adjSize / baseSize;
		}
		promptText->GetStyleAttribute(graph::TextStyleAttribute_EnlargeFontSize, 0, hasScale);

		ui::Widget *cancelBtn = footer->FindChild(IDParam(kHashBtnCancel), 2);
		if (cancelBtn != NULL) {
			AttachDecideHandler(cancelBtn);
			if (hasScale) {
				math::v4 sz = *cancelBtn->GetSize(0);
				sz.set_x(sz.extract_x() * scale);
				cancelBtn->SetSize(sz);
			}
		}

		ui::Widget *saveBtn = footer->FindChild(IDParam(kHashBtnSave), 2);
		if (saveBtn != NULL) {
			AttachDecideHandler(saveBtn);
			if (hasScale) {
				math::v4 sz = *saveBtn->GetSize(0);
				sz.set_x(sz.extract_x() * scale);
				saveBtn->SetSize(sz);
			}
		}

		math::v4 parentSz = *parent->GetSize(0);
		math::v4 promptSz = *promptText->GetSize(0);
		math::v4 footerSz = *footer->GetSize(0);
		math::v4 listSz(parentSz.extract_x(),
				parentSz.extract_y() - (promptSz.extract_y() + footerSz.extract_y()),
				0.0f, 0.0f);
		listContainer->SetSize(listSz);
	}

	m_root->Hide(0.0f, 0.0f);
	paf::Timer *fadeTimer = new paf::Timer(300.0f, 0, 0, -1, 0);
	m_root->Show(0xFF, fadeTimer, NULL, 0.0f);
	return ret;
}

int CalendarSelectView::Destroy()
{
	return CloseTemplate();
}

void CalendarSelectView::PopulateList()
{
	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL || m_root == NULL)
		return;

	ui::Widget *container = m_root->FindChild(IDParam(kHashListContainer), 2);
	if (container == NULL)
		return;

	Plugin::TemplateOpenParam tmplParam;
	m_plugin->TemplateOpen(container, IDParam(kHashTmplCalListView), tmplParam);

	ui::ListView *listView = static_cast<ui::ListView *>(
		container->FindChild(IDParam(kHashCalListView), 2));
	if (listView == NULL)
		return;

	listView->BlockSync();
	listView->BlockUpdateViewPort();
	listView->Clear();
	listView->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
	listView->SetItemFactory(new CalendarSelectItemFactory(this));
	listView->SetAdjust(1, 1, 0);
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, ui::ListView::LAYOUT_TYPE_LIST);
	math::v4 cellSize(70.0f, 70.0f, 70.0f, 70.0f);
	listView->SetCellSizeDefault(0, cellSize);
	listView->InsertCell(0, 0, model->GetCalendarCount());
	listView->UnblockUpdateViewPort();
	listView->UnblockSync();
}

int CalendarSelectView::Update()
{
	PopulateList();
	return 0;
}

ui::ListItem *CalendarSelectView::CreateCalendarItem(ui::Widget *parent, int index)
{
	Plugin::TemplateOpenParam tmplParam;
	m_plugin->TemplateOpen(parent, IDParam(kHashTmplCalListItem), tmplParam);

	ui::Widget *found = parent->FindChild(IDParam(kHashCalListItem), 2);
	ui::ListItem *item = NULL;
	if (found != NULL && found->IsInherit(ui::ListItem::TypeName()))
		item = static_cast<ui::ListItem *>(found);

	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL) {
		ui::ListItem *fallback = new ui::ListItem(parent, 0);
		fallback->SetName("");
		return fallback;
	}

	if (item == NULL) {
		item = new ui::ListItem(parent, 0);
		item->SetName("");
		return item;
	}

	item->SetName("");

	ui::Widget *checkMark = item->FindChild(IDParam(kHashCheckMark), 2);
	if (checkMark != NULL) {
		if (index == model->GetSelectedCalendarIndex())
			checkMark->Show(0xFF, NULL, NULL, 0.0f);
		else
			checkMark->Hide(0.0f, 0.0f);
	}

	ui::Widget *btnWidget = item->FindChild(IDParam(kHashItemButton), 2);
	ui::ImageButton *btn = NULL;
	if (btnWidget != NULL && btnWidget->IsInherit(ui::ImageButton::TypeName()))
		btn = static_cast<ui::ImageButton *>(btnWidget);

	if (btn != NULL) {
		CalendarCollection *col = model->GetCalendar(index);
		if (col != NULL) {
			wstring label;
			common::Utf8ToUtf16(col->m_displayName, &label, 0);
			btn->SetString(label);
			AttachItemDecideHandler(btn);

			graph::DrawObj *drawObj = btn->GetDrawObj(2);
			if (drawObj != NULL) {
				if (col->m_colorId >= 0) {
					math::v4 colRgba = CalendarGetColorById((int32_t)col->m_colorId);
					drawObj->SetColor(colRgba);
				} else {
					drawObj->SetColor(col->m_color);
				}
			}
		}
	}

	return item;
}

void CalendarSelectView::OnDecide(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)e;
	if (self == NULL)
		return;

	ui::Widget *w = static_cast<ui::Widget *>(self);
	uint32_t idHash = w->m_name.GetIDHash();
	if (idHash == kHashBtnCancel)
		Notify(0, NULL);
	else if (idHash == kHashBtnSave)
		Notify(1, NULL);
}

void CalendarSelectView::OnItemDecide(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)e;
	if (self == NULL)
		return;

	CalendarReviewModel *model = CalendarReviewModelManager::Instance()->GetReviewModel();
	if (model == NULL)
		return;

	ui::ListItem *clickedItem = ui::ListItem::GetListItem(static_cast<ui::Widget *>(self));
	if (clickedItem == NULL)
		return;
	ui::ListView *listView = clickedItem->GetListView();
	if (listView == NULL)
		return;

	ui::ListItem *prevItem = listView->GetListItem(0, model->GetSelectedCalendarIndex());
	if (prevItem != NULL) {
		ui::Widget *prevCheck = prevItem->FindChild(IDParam(kHashCheckMark), 2);
		if (prevCheck != NULL)
			prevCheck->Hide(0.0f, 0.0f);
	}

	ui::Widget *newCheck = clickedItem->FindChild(IDParam(kHashCheckMark), 2);
	if (newCheck != NULL)
		newCheck->Show(0xFF, NULL, NULL, 0.0f);

	model->SetSelectedCalendarIndex(clickedItem->GetCellIndex());
}
