/*
 * Single-select list view shared by the first-boot and initial-setup pages.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "initialsetup_plugin.h"

using namespace paf;

#define VIEW_FIND_CHILD_OF_TYPE(parent, hash, type)                                                \
	((parent)->FindChild(paf::IDParam(hash), 0) != NULL &&                                     \
	 (parent)->FindChild(paf::IDParam(hash), 0)->IsInherit(type::TypeName()) ?                 \
		 static_cast<type *>((parent)->FindChild(paf::IDParam(hash), 0)) :                 \
		 NULL)

namespace {

void onItemDecide(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);
void onBoxLayout(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);

class SelectListItemFactory : public ui::listview::ItemFactory {
public:
	explicit SelectListItemFactory(SystemLanguageView *view) : m_view(view)
	{
	}
	virtual ~SelectListItemFactory()
	{
	}
	virtual ui::ListItem *Create(CreateParam &param);

	SystemLanguageView *m_view;
};

} /* namespace */

SystemLanguageView::SystemLanguageView(FirstBootPageBase *owner)
	: m_owner(owner),
	  m_mode(0),
	  m_listView(NULL),
	  m_width(0.0f),
	  m_maxWidth(0.0f),
	  m_selected(0),
	  m_darkTheme(true)
{
}

SystemLanguageView::~SystemLanguageView()
{
}

void SystemLanguageView::ResetCells(int32_t count)
{
	int32_t existing = m_listView->GetCellNum(0);
	m_listView->DeleteCell(0, 0, existing);
	m_listView->InsertCell(0, 0, count);
	float parentHeight = m_listView->m_parent->GetSize(0)->extract_y();
	ui::ListView *listView = m_listView;
	float listHeight = static_cast<float>(count) * 70.0f;
	if (listHeight > parentHeight)
		listHeight = parentHeight;
	math::v4 size = *listView->GetSize(0);
	size.set_y(listHeight);
	listView->SetSize(size);
}

void SystemLanguageView::Build(ui::Widget *parent, int32_t count, int32_t mode, float width)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	if (parent == NULL || count < 0)
		return;
	m_mode = mode;
	m_selected = -1;
	if (width <= 0.0f)
		width = parent->GetSize(0)->extract_x();
	m_width = width;
	m_maxWidth = 0.0f;
	plugin->TemplateOpen(parent, IDParam(0xCA31C9F8u), Plugin::TemplateOpenParam());
	m_listView = VIEW_FIND_CHILD_OF_TYPE(parent, 0x6AED0151u, ui::ListView);
	math::v4 listSize(parent->GetSize(0)->extract_x() + 60.0f, 0.0f, 0.0f, 0.0f);
	m_listView->SetSize(listSize);
	math::v4 barMargin = m_listView->m_vertical_bar_margin;
	barMargin.set_z(0.0f);
	m_listView->SetVerticalBarMargin(barMargin);
	m_listView->SetScrollType(static_cast<ui::ListView::ScrollType>(0));
	m_listView->SetItemFactory(new SelectListItemFactory(this));
	if (!m_darkTheme)
		m_listView->m_draw_target = 1;
	m_listView->InsertSegment(0, 1);
	m_listView->SetCellSizeDefault(0, math::v4(0.0f, 70.0f, 0.0f, 0.0f));
	m_listView->SetGenerateMargin(math::v2(0.0f, 0.0f));
	ResetCells(count);
}

void SystemLanguageView::AddCheckMark(ui::Widget *item)
{
	if (m_mode == 2)
		return;
	ui::Widget *label = item->FindChild(IDParam(0xB5BD3561u), 0);
	ui::Plane *check = new ui::Plane(label, NULL);
	check->SetName("check");
	check->SetAlign(0, check->m_align_y, check->m_align_z, NULL);
	check->SetAnchor(1, check->m_anchor_y, check->m_anchor_z, NULL);
	check->SetPos(math::v4(-27.0f, 0.0f, 0.0f, 0.0f));
	check->SetSize(math::v4(46.0f, 46.0f, 0.0f, 0.0f));
	if (m_darkTheme) {
		Plugin *plugin = Plugin::Find("initialsetup_plugin");
		static_cast<ui::Widget *>(check)->SetTexture(
			plugin->GetTexture(IDParam(0x9C889D31u)));
	} else {
		Plugin *plugin = Plugin::Find("initialsetup_plugin");
		static_cast<ui::Widget *>(check)->SetTexture(
			plugin->GetTexture(IDParam(0x7897906Du)));
	}
}

void SystemLanguageView::RemoveCheckMark(ui::Widget *item)
{
	if (m_mode == 2)
		return;
	ui::Widget *check = item->FindChild(IDParam("check"), 0);
	if (check != NULL)
		check->DestroyWidget();
}

void SystemLanguageView::Select(int32_t index)
{
	m_listView->SetFocus(0, index, static_cast<ui::ListView::FocusAlignType>(1), NULL);
	ui::ListItem *prevItem = m_listView->GetListItem(0, m_selected);
	if (prevItem != NULL)
		RemoveCheckMark(prevItem->FindChild(IDParam(0x56692522u), 0));
	m_selected = index;
	ui::ListItem *nextItem = m_listView->GetListItem(0, index);
	if (nextItem != NULL)
		AddCheckMark(nextItem->FindChild(IDParam(0x56692522u), 0));
}

void SystemLanguageView::ScrollToSelected()
{
	static_cast<ui::Widget *>(m_listView)
		->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
	m_listView->SetFocus(0, m_selected, static_cast<ui::ListView::FocusAlignType>(3), NULL);
}

void SystemLanguageView::OnItemDecide(ui::Widget *button)
{
	int32_t index = reinterpret_cast<int32_t>(button->m_user_data[0]);
	if (m_mode != 2 && index != m_selected) {
		ui::ListItem *item = m_listView->GetListItem(0, index);
		if (item == NULL)
			return;
		AddCheckMark(item->FindChild(IDParam(0x56692522u), 0));
		ui::ListItem *prevItem = m_listView->GetListItem(0, m_selected);
		if (prevItem != NULL &&
		    m_selected == reinterpret_cast<int32_t>(prevItem->m_user_data[0])) {
			RemoveCheckMark(prevItem->FindChild(IDParam(0x56692522u), 0));
		}
	}
	ui::listview::ListPos firstPos = m_listView->GetGeneratedPos(0);
	ui::ListItem *firstItem = m_listView->GetListItem(firstPos.m_segment, firstPos.m_cell);
	int32_t firstIndex = -1;
	int32_t lastIndex = -1;
	if (firstItem != NULL)
		firstIndex = reinterpret_cast<int32_t>(firstItem->m_user_data[0]);
	int32_t genNum = m_listView->GetGeneratedNum();
	ui::listview::ListPos lastPos = m_listView->GetGeneratedPos(genNum - 1);
	ui::ListItem *lastItem = m_listView->GetListItem(lastPos.m_segment, lastPos.m_cell);
	if (lastItem != NULL)
		lastIndex = reinterpret_cast<int32_t>(lastItem->m_user_data[0]);
	if (index == firstIndex) {
		m_listView->SetFocus(0, index, static_cast<ui::ListView::FocusAlignType>(0),
				     new Timer(200.0f));
	} else if (lastIndex == index) {
		m_listView->SetFocus(0, index, static_cast<ui::ListView::FocusAlignType>(2),
				     new Timer(200.0f));
	}
	m_owner->SelectLanguage(index);
	m_selected = index;
}

void SystemLanguageView::AdjustItemText(ui::Widget *box)
{
	float boxWidth = box->GetSize(0)->extract_x();
	if (boxWidth > m_width) {
		ui::Text *mainText = VIEW_FIND_CHILD_OF_TYPE(box, 0xB5BD3561u, ui::Text);
		if (m_mode == 1) {
			if (mainText != NULL) {
				float remain = m_width - mainText->GetSize(0)->extract_x() - 54.0f;
				ui::Text *subText =
					VIEW_FIND_CHILD_OF_TYPE(box, 0x9D73C41Au, ui::Text);
				if (subText != NULL) {
					subText->SetAdjust(0);
					math::v4 size = *subText->GetSize(0);
					size.set_x(remain - 15.0f);
					subText->SetSize(size);
					scePafWidgetSetFontSize(
						subText, 24.0f,
						static_cast<graph::TextStyleAttribute>(1), 0, 0);
					subText->SetLayoutAttribute(
						static_cast<graph::TextLayoutAttribute>(13), true);
				}
				boxWidth = m_width;
			}
		} else if (m_mode == 2) {
			boxWidth = m_width;
			if (mainText != NULL) {
				mainText->SetAdjust(0);
				math::v4 size = *mainText->GetSize(0);
				size.set_x(m_width);
				mainText->SetSize(size);
				scePafWidgetSetFontSize(
					mainText, 24.0f,
					static_cast<graph::TextStyleAttribute>(1), 0, 0);
				mainText->SetLayoutAttribute(
					static_cast<graph::TextLayoutAttribute>(13), true);
				boxWidth = m_width;
			}
		} else {
			box->SetMetaAlpha(1.0f);
		}
	} else {
		box->SetMetaAlpha(1.0f);
	}
	if (boxWidth > m_maxWidth)
		m_maxWidth = boxWidth;
}

void SystemLanguageView::AddArrow(ui::Widget *button)
{
	if (m_mode != 2)
		return;
	ui::Plane *arrow = new ui::Plane(button, NULL);
	arrow->SetAlign(0, arrow->m_align_y, arrow->m_align_z, NULL);
	arrow->SetAnchor(0, arrow->m_anchor_y, arrow->m_anchor_z, NULL);
	arrow->SetPos(math::v4(368.0f, 0.0f, 0.0f, 0.0f));
	arrow->SetSize(math::v4(46.0f, 46.0f, 0.0f, 0.0f));
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	static_cast<ui::Widget *>(arrow)->SetTexture(plugin->GetTexture(IDParam(0x8DEFD921u)));
}

void SystemLanguageView::SetupItem(ui::ListItem *item, int32_t index)
{
	item->m_user_data[0] = reinterpret_cast<void *>(index);
	math::v4 itemSize(m_listView->GetSize(0)->extract_x() - 60.0f, 70.0f, 0.0f, 0.0f);
	item->SetSize(itemSize);
	ui::Button *button = VIEW_FIND_CHILD_OF_TYPE(item, 0x56692522u, ui::Button);
	if (button == NULL)
		return;
	if (static_cast<uint32_t>(m_listView->GetCellNum(0)) > 1u) {
		button->m_user_data[0] = reinterpret_cast<void *>(index);
		button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					 new ui::EventCBListener(onItemDecide, this), false);
	} else {
		button->Disable(false);
	}
	ui::Box *box = VIEW_FIND_CHILD_OF_TYPE(button, 0xA58C3B4Fu, ui::Box);
	if (box != NULL) {
		box->AddEventListener(0x100004, new ui::EventCBListener(onBoxLayout, this), false);
		box->SetMetaAlpha(0.0f);
		if (m_mode != 2) {
			ui::Box::LayoutVars vars = box->GetLayoutVars();
			vars.left_margin = 54.0f;
			box->SetLayoutVars(vars);
		}
		box->SetPos(math::v4(m_width * -0.5f, 0.0f, 0.0f, 0.0f));
		ui::Text *mainText = VIEW_FIND_CHILD_OF_TYPE(button, 0xB5BD3561u, ui::Text);
		if (!m_darkTheme) {
			mainText->SetStyleAttribute(static_cast<graph::TextStyleAttribute>(7), 0, 0,
						    false);
			mainText->SetStyleAttribute(static_cast<graph::TextStyleAttribute>(3), 0, 0,
						    math::v4(0.0f, 0.0f, 0.0f, 0.4f));
		}
		if (mainText != NULL) {
			const wchar_t *str = NULL;
			if (m_owner != NULL)
				str = m_owner->GetLanguageString(index);
			mainText->SetString(wstring(str));
			ui::Text *subText =
				VIEW_FIND_CHILD_OF_TYPE(button, 0x9D73C41Au, ui::Text);
			if (!m_darkTheme) {
				subText->SetStyleAttribute(
					static_cast<graph::TextStyleAttribute>(7), 0, 0, false);
				subText->SetStyleAttribute(
					static_cast<graph::TextStyleAttribute>(3), 0, 0,
					math::v4(0.0f, 0.0f, 0.0f, 0.4f));
			}
			if (m_mode == 1) {
				ui::Box::LayoutVars vars = box->GetLayoutVars();
				vars.space = 15.0f;
				box->SetLayoutVars(vars);
				if (subText != NULL) {
					const wchar_t *subStr = NULL;
					if (m_owner != NULL)
						subStr = m_owner->GetSubString(index);
					subText->SetString(wstring(subStr));
				}
			} else if (subText != NULL) {
				subText->DestroyWidget();
			}
		}
	}
	if (index == m_selected)
		AddCheckMark(button);
	else
		RemoveCheckMark(button);
	AddArrow(button);
}

namespace {

void onItemDecide(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)event;
	static_cast<SystemLanguageView *>(userdata)->OnItemDecide(static_cast<ui::Widget *>(handler));
}

void onBoxLayout(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)event;
	static_cast<SystemLanguageView *>(userdata)->AdjustItemText(
		static_cast<ui::Widget *>(handler));
}

ui::ListItem *SelectListItemFactory::Create(CreateParam &param)
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	int32_t index = param.m_cell;
	ui::Widget *parent = param.m_parent;
	plugin->TemplateOpen(parent, IDParam(0x595F9AA8u), Plugin::TemplateOpenParam());
	ui::ListItem *item = VIEW_FIND_CHILD_OF_TYPE(param.m_parent, 0x71429801u, ui::ListItem);
	if (item != NULL) {
		item->SetName("");
		m_view->SetupItem(item, index);
	}
	return item;
}

} /* namespace */
