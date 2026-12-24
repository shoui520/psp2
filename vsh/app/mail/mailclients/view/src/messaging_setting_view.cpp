/*
 * MessagingSettingView (0x81026278..0x810276B0).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <std/stdio.h>
#include <widget/w_plane.h>
#include "controller/include/mail_tasks.h"
#include "view/include/header_footer_view.h"
#include "view/include/messaging_setting_view.h"
#include "vsh/app/shell/shell_text_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

static const math::v4 s_enabledColor(1.0f, 1.0f, 1.0f, 1.0f);
static const math::v4 s_disabledColor(200.0f / 255.0f, 200.0f / 255.0f, 200.0f / 255.0f, 1.0f);

/* what is shown while notifications are turned off for the application */
static const uint32_t ID_NOTIFY_OFF_TEXT = 0x5991782Au;

MessagingSettingView::MessagingSettingView()
	: m_list(NULL)
	, m_returnViewId(0)
	, m_returnData()
	, m_interval(0)
	, m_intervalNames()
	, m_isIntervalChosen(false)
{
}

MessagingSettingView::~MessagingSettingView()
{
}

int32_t MessagingSettingView::OnEvent(intrusive_ptr<MailEvent> event)
{
	if (event->m_eventId == 4) {
		intrusive_ptr<MailTask> task = static_pointer_cast<MailTask>(event->GetObj());

		if (task.get() == NULL)
			return 0;

		switch (task->GetTaskType()) {
		case 12: {
			int32_t interval = static_cast<int32_t>(event->m_valueB);
			if (!m_isIntervalChosen)
				m_interval = interval;

			ui::Text *text = FindWidget<ui::Text>(m_page, IDParam(rco::text_setting_value));
			if (text != NULL)
				text->SetString(m_intervalNames[m_interval]);
			break;
		}
		case 13:
			if (static_cast<int32_t>(event->m_valueA) == 0) {
				ui::ListItem *item = m_list->GetListItem(1, 0);
				if (item != NULL) {
					bool isNotifyOn = event->m_valueB != 0;

					SetWidgetVisible(m_page, IDParam(ID_NOTIFY_OFF_TEXT),
							 !isNotifyOn);
					EnableButton(item, IDParam(rco::button_setting), isNotifyOn);

					math::v4 color = s_enabledColor;
					float alpha = 1.0f;
					if (!isNotifyOn) {
						color = s_disabledColor;
						alpha = 0.5f;
						CloseAllPopupsOrDispatch();
					}
					SetWidgetColor(item, IDParam(rco::text_setting_menu), color);
					SetWidgetMetaAlpha(item, IDParam(rco::text_setting_menu),
							   alpha);
					SetWidgetColor(item, IDParam(rco::text_setting_value), color);
					SetWidgetMetaAlpha(item, IDParam(rco::text_setting_value),
							   alpha);
				}
			}
			break;
		}
	}
	return 0;
}

int32_t MessagingSettingView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	switch (type) {
	case ui::ButtonBase::CB_BTN_DECIDE:
		switch (widget->m_name.GetIDHash()) {
		case rco::button_header_close:
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, m_returnViewId, 0, m_returnData);
			break;
		case rco::button_setting: {
			vector<PopupListItemData> items;
			for (size_t i = 0; i < m_intervalNames.size(); ++i) {
				PopupListItemData data;

				data.label = m_intervalNames[i];
				items.push_back(data);
			}

			Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
			OpenPopupMenu(this, widget, items, 1,
				      wstring(plugin->GetString(IDParam(rco::msg_add_to))),
				      m_interval, 50.0f, 0);
			break;
		}
		}
		break;
	case EVENT_TEXT_LAYOUT:
		/* the name takes more than a line: the item grows, and the note below moves down */
		if (widget->m_name.GetIDHash() == rco::text_setting_menu && widget != NULL) {
			ui::Text *text = static_cast<ui::Text *>(widget);
			uint32_t lineCount = 0;

			text->GetLineCount(lineCount);
			if (lineCount > 1 && m_list != NULL) {
				ui::ListItem *item = m_list->GetListItem(1, 0);
				if (item != NULL) {
					float height = text->GetSize(0)->extract_y() + 10.0f;

					math::v4 cellSize = m_list->GetCellSize(1, 0);
					cellSize.set_y(height);
					m_list->SetCellSize(item->GetSegmentIndex(),
							    item->GetCellIndex(), cellSize);

					math::v4 size = *item->GetSize(0);
					size.set_y(height);
					item->SetSize(size);

					ui::Text *note = FindWidget<ui::Text>(
						m_page, IDParam(ID_NOTIFY_OFF_TEXT));
					if (note != NULL) {
						math::v4 pos = note->GetPos(
							0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
						pos.set_y(-(height + 100.0f));
						note->SetPos(pos);
					}
				}
			}
		}
		break;
	}
	return 0;
}

int32_t MessagingSettingView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj> data)
{
	m_returnData = data;

	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));
	if (base == NULL)
		return 0;
	if (OpenTemplate(base, IDParam(rco::root_messaging_setting_template)) != 0)
		return 0;

	m_page = FindWidget<ui::Plane>(base, IDParam(rco::root_messaging_setting));
	if (m_page == NULL)
		return 0;
	if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
		return 0;

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header == NULL)
		return 0;
	if (OpenHeaderTitle(header, IDParam(rco::msg_settings), true) != 0)
		return 0;
	if (OpenTemplate(header, IDParam(rco::template_header_close)) != 0)
		return 0;

	m_list = FindWidget<ui::ListView>(m_page, IDParam(rco::list_setting));
	if (m_list == NULL)
		return 0;

	ItemFactory *factory = new ItemFactory(this);
	if (factory == NULL)
		return 0;
	SetupListView(m_list, factory, math::v2(480.0f, 480.0f), math::v4(0.0f, 70.0f, 0.0f, 0.0f),
		      GetViewId());
	SetScrollBarMargin(m_list, 9.0f, GetScrollBarBottomMargin(0), 12.0f);
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID))->SetCornerButtonsVisible(
		false);

	m_isIntervalChosen = false;
	if (FetchIntervalSettingTask::Submit(false, 4) != 0)
		return 0;
	SetWidgetVisible(m_page, IDParam(ID_NOTIFY_OFF_TEXT), false);
	if (CheckNotifySettingTask::Submit() != 0)
		return 0;

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	if (plugin == NULL)
		return 0;

	wchar_t minutes[4];
	m_intervalNames.clear();
	m_intervalNames.push_back(wstring(plugin->GetString(IDParam(rco::msg_off))));
	sce_paf_swprintf(minutes, 4, L"%d", 15);
	m_intervalNames.push_back(shellFormatText(
		plugin->GetString(IDParam(rco::msg_every_variable_minutes)), minutes));
	sce_paf_swprintf(minutes, 4, L"%d", 30);
	m_intervalNames.push_back(shellFormatText(
		plugin->GetString(IDParam(rco::msg_every_variable_minutes)), minutes));
	m_intervalNames.push_back(wstring(plugin->GetString(IDParam(rco::msg_every_one_hour))));

	m_list->InsertCell(1, 0, 1);
	return 1;
}

int32_t MessagingSettingView::OnClose(uint32_t)
{
	return 1;
}

intrusive_ptr<ViewTransition> MessagingSettingView::CreateTransition(uint32_t fromId, uint32_t toId)
{
	if (toId == GetViewId()) {
		m_returnViewId = fromId;
		return intrusive_ptr<ViewTransition>(new PageSlideInTransition(3));
	}
	return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(3));
}

void MessagingSettingView::OnMenuItemBind(ui::Widget *, ui::Widget *item, int32_t,
					  const PopupListItemData *)
{
	ui::Widget *bg = item->m_parent->FindChild(
		IDParam(rco::_common_template_popup_list_view_popup_bg), 0);

	if (bg != NULL)
		bg->SetColor(math::v4(71.0f / 255.0f, 7.0f / 255.0f, 151.0f / 255.0f, 1.0f));
}

void MessagingSettingView::OnMenuItemSelect(ui::Widget *anchor, int32_t index,
					    const PopupListItemData *)
{
	if (anchor->m_name.GetIDHash() == rco::button_setting &&
	    static_cast<uint32_t>(index) < 4 && index != m_interval) {
		m_interval = index;
		m_isIntervalChosen = true;
		FetchIntervalSettingTask::Submit(true, index);
	}
}

ui::ListItem *MessagingSettingView::ItemFactory::Create(CreateParam &param)
{
	ui::ListItem *item = NULL;

	if (param.m_segment == 1) {
		OpenTemplate(param.m_parent, IDParam(rco::template_item_setting));
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam(rco::item_setting), 0));

		char name[0x10];
		sce_paf_snprintf(name, sizeof(name), "Item%p", item);
		item->SetName(string(name));

		ui::Button *button = FindWidget<ui::Button>(item, IDParam(rco::button_setting));
		button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, m_view, true);
		ui::Text *text = FindWidget<ui::Text>(item, IDParam(rco::text_setting_menu));
		text->AddEventListener(EVENT_TEXT_LAYOUT, m_view, true);
	}
	return item;
}

} /* namespace mail */
