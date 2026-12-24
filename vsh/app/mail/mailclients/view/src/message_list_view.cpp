/*
 * MessageListView (0x8100ACA4..0x8101A4B0).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <common/char_encoding.h>
#include <graphics/drawobj/plane_obj.h>
#include <std/stdio.h>
#include <system/system.h>
#include <timer/timer.h>
#include <widget/core/show_held.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_check_box.h>
#include <widget/w_composite_drawer.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text_box.h>
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "controller/include/mail_tasks.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "manager/include/image_surface_pool.h"
#include "view/include/header_footer_view.h"
#include "view/include/message_list_view.h"
#include "view/include/root_view.h"
#include "view/include/voice_message_view.h"

using namespace paf;
using namespace paf::common;

namespace mail {

/* the parts of the panel a message is written on: the clip of each kind of file, the bar shown
   while it is sent and the button that stops that */
static const uint32_t ID_CLIP_IMAGE = 0xB1CB2A45u;
static const uint32_t ID_CLIP_VOICE = 0x40138C07u;
static const uint32_t ID_CLIP_CALENDAR = 0x166F2EC0u;
static const uint32_t ID_SEND_PROGRESS_BAR = 0x13214158u;
static const uint32_t ID_SEND_CANCEL_BUTTON = 0x11A7F6FDu;
static const uint32_t ID_SELECT_ALL_BUTTON = 0x2FFB9B42u;
static const uint32_t ID_SENDING_BALLOON = 0xD9931357u;
/* the header's button for the group's members, and the list of a group no message is sent to */
static const uint32_t ID_MEMBERS_BUTTON = 0x12122FBAu;
static const uint32_t ID_READ_ONLY_LIST = 0x7F3920C0u;
/* the parts of a message's item */
static const uint32_t ID_ITEM_SENDING_TEXT = 0xD71DAF23u;
static const uint32_t ID_ITEM_SENDING_PLANE = 0xF28C8A3Du;
static const uint32_t ID_ITEM_BUSY = 0x531E99E7u;
static const uint32_t ID_ITEM_SUBJECT = 0x002EB8F1u;

/* the draw objects of the text box that show nothing has been written yet */
enum {
	TEXT_BOX_OBJ_FRAME = 0,
	TEXT_BOX_OBJ_GUIDE = 2,
	ANIM_OBJ_COLOR = 0x20300
};

enum {
	TIMER_SENDING_BALLOON = 1
};

static const math::v4 s_caretColor(0.0f, 0.0f, 0.0f, 1.0f);

MessageListView::MessageListView()
	: m_header(NULL)
	, m_selectHeader(NULL)
	, m_list(NULL)
	, m_footer(NULL)
	, m_writePanel(NULL)
	, m_mode(MODE_NORMAL)
	, m_layouts()
	, m_scrollIndex(-1)
	, m_listId(rco::mail_list)
	, m_nextViewId(0)
	, m_items()
	, m_progressDialogId("SceMailList_ProgressDialog")
	, m_deleteMenuItem(NULL)
	, m_addMemberMenuItem(NULL)
	, m_changeTitleMenuItem(NULL)
	, m_attachmentPath()
	, m_launchParam()
	, m_viewedMessage()
	, m_sendingMessage()
	, m_openedMessage()
	, m_isWritingStarted(false)
	, m_isListKept(false)
	, m_prevViewId(0)
{
	m_viewFlags |= 2;
	m_items.clear();

	/* the balloons' tails are left as they are when the pictures are stretched */
	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	intrusive_ptr<graph::Surface> texture = plugin->GetTexture(IDParam(0x8A745617u));
	texture->SetMargin(14, 10, 0, 5);
	texture = plugin->GetTexture(IDParam(0x8CC51018u));
	texture->SetMargin(0, 10, 14, 5);
}

MessageListView::~MessageListView()
{
}

void MessageListView::ShowTextBoxFrame(ui::Widget *textBox)
{
	if (textBox != NULL) {
		graph::DrawObj *obj = textBox->GetDrawObj(TEXT_BOX_OBJ_FRAME);
		if (obj != NULL) {
			math::v4 color = obj->GetColor();
			math::v4 target = color;
			target.set_w(1.0f);
			textBox->SetAnimListener(
				ANIM_OBJ_COLOR + TEXT_BOX_OBJ_FRAME,
				new ui::AnimListenerObj(new Timer(400.0f, 21), textBox, obj, color, target,
							&ui::AnimListenerObj::s_prop_obj_color, NULL,
							NULL),
				2);
		}
	}
}

void MessageListView::BlinkTextBoxFrame(ui::Widget *textBox)
{
	if (textBox != NULL) {
		graph::DrawObj *obj = textBox->GetDrawObj(TEXT_BOX_OBJ_FRAME);
		if (obj != NULL) {
			math::v4 color = obj->GetColor();
			math::v4 bright = color;
			math::v4 dark = color;
			bright.set_w(1.044f);
			dark.set_w(0.298f);
			textBox->SetAnimListener(
				ANIM_OBJ_COLOR + TEXT_BOX_OBJ_FRAME,
				new ui::AnimListenerObj(new Timer(200.0f, 21), textBox, obj, color, bright,
							&ui::AnimListenerObj::s_prop_obj_color, NULL,
							NULL),
				2);
			textBox->SetAnimListener(
				ANIM_OBJ_COLOR + TEXT_BOX_OBJ_FRAME,
				new ui::AnimListenerObj(new Timer(1000.0f, 21), textBox, obj, bright, dark,
							&ui::AnimListenerObj::s_prop_obj_color,
							OnFrameBlinkDone, NULL),
				0);
		}
	}
}

void MessageListView::HideTextBoxGuide(ui::Widget *textBox)
{
	if (textBox != NULL) {
		graph::DrawObj *obj = textBox->GetDrawObj(TEXT_BOX_OBJ_GUIDE);
		if (obj != NULL) {
			math::v4 color = obj->GetColor();
			math::v4 target = color;
			target.set_w(0.0f);
			textBox->SetAnimListener(
				ANIM_OBJ_COLOR + TEXT_BOX_OBJ_GUIDE,
				new ui::AnimListenerObj(new Timer(400.0f, 21), textBox, obj, color, target,
							&ui::AnimListenerObj::s_prop_obj_color, NULL,
							NULL),
				2);
		}
	}
}

void MessageListView::BlinkTextBoxGuide(ui::Widget *textBox)
{
	if (textBox != NULL) {
		graph::DrawObj *obj = textBox->GetDrawObj(TEXT_BOX_OBJ_GUIDE);
		if (obj != NULL) {
			math::v4 color = obj->GetColor();
			math::v4 bright = color;
			math::v4 dark = color;
			bright.set_w(0.85f);
			dark.set_w(0.2f);
			textBox->SetAnimListener(
				ANIM_OBJ_COLOR + TEXT_BOX_OBJ_GUIDE,
				new ui::AnimListenerObj(new Timer(200.0f, 21), textBox, obj, color, bright,
							&ui::AnimListenerObj::s_prop_obj_color, NULL,
							NULL),
				2);
			textBox->SetAnimListener(
				ANIM_OBJ_COLOR + TEXT_BOX_OBJ_GUIDE,
				new ui::AnimListenerObj(new Timer(1000.0f, 21), textBox, obj, bright, dark,
							&ui::AnimListenerObj::s_prop_obj_color,
							OnGuideBlinkDone, NULL),
				0);
		}
	}
}

inline void MessageListView::UpdateTextBoxGuide(ui::Widget *root, const IDParam &id, bool isEmpty)
{
	if (root != NULL) {
		ui::Widget *textBox = root->FindChild(id, 0);
		if (textBox != NULL) {
			if (isEmpty)
				BlinkTextBoxGuide(textBox);
			else
				HideTextBoxGuide(textBox);
		}
	}
}

inline void MessageListView::UpdateTextBoxFrame(ui::Widget *root, const IDParam &id, bool isEmpty)
{
	if (root != NULL) {
		ui::Text *textBox = FindWidget<ui::Text>(root, id);
		if (textBox != NULL) {
			if (isEmpty)
				BlinkTextBoxFrame(textBox);
			else
				ShowTextBoxFrame(textBox);
		}
	}
}

inline bool MessageListView::IsOwnMessage(intrusive_ptr<MessageInfo> msg)
{
	bool isOwn = false;

	if (GetCurrentGroup()->IsNormalOrGroup()) {
		intrusive_ptr<Address> sender = msg->m_sender;
		intrusive_ptr<Address> self =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		isOwn = sender->m_onlineId == self->m_onlineId;
	}
	return isOwn;
}

inline int32_t MessageListView::FindItem(intrusive_ptr<MessageInfo> msg)
{
	for (size_t i = 0; i < m_items.size(); ++i) {
		if (msg->m_messageId == m_items[i].message->m_messageId)
			return i;
	}
	return -1;
}

/* The clip of a message that can still be answered is another color */
void MessageListView::UpdateClipIcon(intrusive_ptr<MessageInfo> msg, ui::Widget *item)
{
	uint32_t textureId = 0x2A688D77u;
	if (!msg->m_isActionable)
		textureId = 0xDB39B570u;
	SetWidgetTexture(item, IDParam(rco::mail_list_Email_Clip),
			 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(textureId)));
}

/* The sender, the time and the balloon, which grows out of the writing panel when the message
   has just been sent */
void MessageListView::UpdateMessageItem(ui::Widget *item, intrusive_ptr<MessageInfo> msg)
{
	if (item == NULL || msg->IsSpecialInviteKind())
		return;

	SetMessageDateText(item, IDParam(rco::balloon_time), msg);
	if (msg.get() == NULL)
		return;

	ui::Button *avatar = FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
	if (avatar != NULL)
		msg->ApplyAvatarBg(avatar);

	ui::Widget *balloon = FindWidget<ui::Widget>(item, IDParam(rco::speech_balloon_panel));
	intrusive_ptr<Address> sender = msg->m_sender;
	if (sender.get() != NULL && balloon != NULL) {
		msg->LoadAvatarTexture(balloon);
		graph::DrawObj *drawObj = balloon->GetDrawObj(0);
		if (drawObj != NULL)
			drawObj->m_color = msg->GetDisplayColor(false);
	}

	switch (msg->m_messageKind) {
	case 10:
	case 11:
	case 13:
		UpdateClipIcon(msg, item);
		break;
	}

	if (msg->m_isNewlySent) {
		ui::BusyIndicator *busy = FindWidget<ui::BusyIndicator>(item, IDParam(ID_ITEM_BUSY));
		if (busy != NULL)
			busy->SetMetaAlpha(0.0f, new Timer(260.0f));
		SetWidgetMetaAlpha(item, IDParam(ID_ITEM_SENDING_TEXT), 0.0f, new Timer(230.0f),
				   ui::Widget::ANIM_META_ALPHA, 0, 30.0f);
		SetWidgetMetaAlpha(item, IDParam(ID_ITEM_SENDING_PLANE), 0.5f, NULL,
				   ui::Widget::ANIM_META_ALPHA, 0, 260.0f);
		SetWidgetSize(item, IDParam(ID_ITEM_SENDING_PLANE), 20.0f, 20.0f, 0.0f, NULL,
			      ui::Widget::ANIM_SIZE, 0, 260.0f);
		SetWidgetPos(item, IDParam(ID_ITEM_SENDING_PLANE), math::v4(132.0f, 12.0f, 0.0f, 0.0f),
			     NULL, ui::Widget::ANIM_MOVE, 0, 260.0f);
		SetWidgetVisible(item, IDParam(ID_ITEM_SENDING_PLANE), true, 0.0f, 260.0f);

		balloon = FindWidget<ui::Widget>(item, IDParam(rco::speech_balloon_panel));
		if (balloon != NULL) {
			math::v4 size = *balloon->GetSize(0);
			size.set_x(size.extract_x() + 64.0f + 5.0f);
			SetWidgetSize(item, IDParam(ID_ITEM_SENDING_PLANE), size, new Timer(230.0f, 22),
				      ui::Widget::ANIM_SIZE, 0, 260.0f);
			SetWidgetMetaAlpha(item, IDParam(ID_ITEM_SENDING_PLANE), 0.0f,
					   new Timer(180.0f), ui::Widget::ANIM_META_ALPHA, 0, 480.0f,
					   OnSendingEffectDone, NULL);
			balloon->SetMetaAlpha(0.0f);
			balloon->Show(transition::Type_Reset, NULL, NULL, 0.0f);
			balloon->SetMetaAlpha(1.0f, new Timer(180.0f), ui::Widget::ANIM_META_ALPHA, 0,
					      480.0f);
		}

		ui::Box *box = FindWidget<ui::Box>(item, IDParam(rco::balloon_item_box));
		if (box != NULL)
			box->SetMetaAlpha(1.0f);

		avatar = FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
		if (avatar != NULL) {
			avatar->SetMetaAlpha(0.0f);
			avatar->SetMetaAlpha(1.0f, new Timer(180.0f), ui::Widget::ANIM_META_ALPHA, 0,
					     480.0f);
		}
		if (sender->m_avatarState == 2)
			EnableButtonEvent(item, IDParam(rco::plane_avatar_icon), true, 0x440);
		EnableButtonEvent(item, IDParam(rco::button_thumbnail), true, 0x440);
		EnableButtonEvent(item, IDParam(rco::button_clip), true, 0x440);
		EnableButtonEvent(item, IDParam(rco::button_item_balloon), true, 0x440);
	}
}

/* Bring the list's cells in line with the group's messages, keeping those already made */
void MessageListView::UpdateMessageList()
{
	if (m_list != NULL) {
		m_list->ScePafWidget_40347A42(m_mode == MODE_NORMAL);

		vector<intrusive_ptr<MessageInfo> > messages;
		PsnMailPlugin::GetInstance()->GetAccount()->GetGroupMessages(GetCurrentGroup(),
									     messages);

		vector<Item> items;
		size_t messageNum = messages.size();
		size_t itemNum = m_items.size();
		size_t cell = 0;
		size_t index = 0;

		m_list->BlockSync();
		while (cell < messageNum && index < itemNum) {
			intrusive_ptr<MessageInfo> msg = messages[cell];
			intrusive_ptr<MessageInfo> shown = m_items[index].message;

			if (shown->m_isDeleted) {
				m_list->DeleteCell(1, cell, 1);
				++index;
			} else if (msg.get() == shown.get()) {
				items.push_back(m_items[index]);
				++cell;
				++index;
			} else {
				m_list->InsertCell(1, cell, 1);
				++cell;
				if ((msg->m_flags & 1) == 0) {
					msg->m_flags |= 1;
					m_scrollIndex = messages.size() - 1;
				}

				Item item;
				item.message = msg;
				items.push_back(item);
			}
		}
		for (; cell < messageNum; ++cell) {
			intrusive_ptr<MessageInfo> msg = messages[cell];

			m_list->InsertCell(1, cell, 1);
			if ((msg->m_flags & 1) == 0) {
				msg->m_flags |= 1;
				m_scrollIndex = messages.size() - 1;
			}

			Item item;
			item.message = msg;
			items.push_back(item);
		}
		for (; index < itemNum; ++index)
			m_list->DeleteCell(1, cell, 1);
		m_items = vector<Item>(items);
		m_list->UnblockSync();

		size_t cellNum = m_list->GetCellNum(1);
		for (size_t i = 0; i < cellNum; ++i) {
			ui::ListItem *item = m_list->GetListItem(1, i);
			intrusive_ptr<MessageInfo> msg = m_items[i].message;

			UpdateMessageItem(item, msg);
			if (msg->m_isNewlySent)
				msg->SetIsNewlySent(false);
		}
	}

	if (m_writePanel != NULL) {
		ui::TextBox *textBox =
			FindWidget<ui::TextBox>(m_writePanel, IDParam(rco::text_box_message));
		if (textBox != NULL && !textBox->IsEditing()) {
			bool isEmpty = false;
			if (m_items.size() == 0) {
				uint32_t length = 0;
				GetTextLength(m_writePanel, IDParam(rco::text_box_message), length);
				isEmpty = length == 0;
			}
			UpdateTextBoxGuide(m_writePanel, IDParam(rco::text_box_message), isEmpty);
			UpdateTextBoxFrame(m_writePanel, IDParam(rco::text_box_message), isEmpty);
		}
	}
}

/* What can be done while a message is being written, sent or none is */
void MessageListView::UpdateButtons()
{
	if (m_footer == NULL || m_writePanel == NULL)
		return;

	intrusive_ptr<Account> account = PsnMailPlugin::GetInstance()->GetAccount();
	bool hasAttachment = m_attachmentPath.size() != 0;
	int32_t category = GetAttachmentCategory(string(m_attachmentPath));

	SetWidgetVisible(m_writePanel, IDParam(rco::balloon_clip),
			 !hasAttachment && account->m_sendState == 0);
	SetWidgetVisible(m_writePanel, IDParam(ID_CLIP_IMAGE),
			 hasAttachment && account->m_sendState == 0 &&
				 category == ATTACH_CATEGORY_IMAGE);
	SetWidgetVisible(m_writePanel, IDParam(ID_CLIP_VOICE),
			 hasAttachment && account->m_sendState == 0 &&
				 category == ATTACH_CATEGORY_VOICE);
	SetWidgetVisible(m_writePanel, IDParam(ID_CLIP_CALENDAR),
			 hasAttachment && account->m_sendState == 0 &&
				 category == ATTACH_CATEGORY_CALENDAR);

	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	ui::Button *back =
		FindWidget<ui::Button>(view->GetSidebar(), IDParam(rco::button_Email_Back));
	if (back != NULL) {
		if (!hasAttachment && account->m_sendState == 0) {
			back->SetFocusDirectionWidget(
				3, m_writePanel->FindChild(IDParam(rco::balloon_clip), 0));
		} else {
			switch (category) {
			case ATTACH_CATEGORY_IMAGE:
				back->SetFocusDirectionWidget(
					3, m_writePanel->FindChild(IDParam(ID_CLIP_IMAGE), 0));
				break;
			case ATTACH_CATEGORY_VOICE:
				back->SetFocusDirectionWidget(
					3, m_writePanel->FindChild(IDParam(ID_CLIP_VOICE), 0));
				break;
			case ATTACH_CATEGORY_CALENDAR:
				back->SetFocusDirectionWidget(
					3, m_writePanel->FindChild(IDParam(ID_CLIP_CALENDAR), 0));
				break;
			}
		}
	}

	SetWidgetVisible(m_writePanel, IDParam(ID_SEND_PROGRESS_BAR), account->m_sendState == 2);
	if (account->m_sendState == 0)
		SetProgressBarValue(m_writePanel, IDParam(ID_SEND_PROGRESS_BAR), 0, true,
				    ui::ProgressBar::BAR_FORE);

	ui::ScrollView *scrollView =
		FindWidget<ui::ScrollView>(m_writePanel, IDParam(rco::scroll_view));
	if (scrollView == NULL)
		return;

	SetWidgetVisible(m_writePanel, IDParam(rco::scroll_view), account->m_sendState != 2);
	if (account->m_sendState != 0) {
		if (!ui::IsShowHeld(scrollView))
			ScePafWidget_A96A0B4A(scrollView, 1);
	} else {
		SetWidgetMetaAlpha(m_writePanel, IDParam(rco::scroll_view), 1.0f);
		if (ui::IsShowHeld(scrollView))
			ScePafWidget_A96A0B4A(scrollView, -1);
	}

	uint32_t length = 0;
	GetTextLength(m_writePanel, IDParam(rco::text_box_message), length);
	SetWidgetVisible(m_writePanel, IDParam(rco::button_send),
			 m_mode == MODE_NORMAL && account->m_sendState == 0);
	EnableButton(m_writePanel, IDParam(rco::button_send),
		     (length != 0 || hasAttachment) && m_mode == MODE_NORMAL &&
			     account->m_sendState == 0);
	SetWidgetVisible(m_writePanel, IDParam(ID_SEND_CANCEL_BUTTON),
			 m_mode == MODE_NORMAL && account->m_sendState != 0);
	EnableButton(m_writePanel, IDParam(ID_SEND_CANCEL_BUTTON),
		     m_mode == MODE_NORMAL && account->m_sendState == 2);

	ui::Button *option =
		FindWidget<ui::Button>(view->GetSidebar(), IDParam(rco::button_Email_Option));
	if (option != NULL) {
		if (m_mode == MODE_NORMAL && account->m_sendState == 0)
			option->SetFocusDirectionWidget(
				2, m_writePanel->FindChild(IDParam(rco::button_send), 0));
		else
			option->SetFocusDirectionWidget(
				2, m_writePanel->FindChild(IDParam(ID_SEND_CANCEL_BUTTON), 0));
	}

	bool isAnyChecked = false;
	if (m_mode == MODE_SELECT) {
		bool isAllChecked = true;
		for (size_t i = 0; i < m_items.size(); ++i) {
			if ((m_items[i].flags & Item::FLAG_CHECKED) != 0)
				isAnyChecked = true;
			else
				isAllChecked = false;
		}

		Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
		ui::Button *selectAll =
			FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
		wstring shown;
		selectAll->GetString(shown);
		if (plugin != NULL && selectAll != NULL) {
			uint32_t textId = rco::msg_select_all;
			if (isAllChecked)
				textId = rco::msg_clear_all;
			if (sce_paf_wcscmp(shown.c_str(),
					   wstring(plugin->GetString(IDParam(textId))).c_str()) != 0)
				selectAll->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
			selectAll->SetString(wstring(plugin->GetString(IDParam(textId))));
		}
	}
	EnableButton(m_footer, IDParam(rco::button_footer_right), isAnyChecked);

	if (m_deleteMenuItem != NULL && (m_viewFlags & 1) != 0) {
		if (account->m_sendState != 0 || m_list->GetCellNum(1) == 0)
			m_deleteMenuItem->Disable(false);
		else
			m_deleteMenuItem->Enable(false);
	}
	if (m_addMemberMenuItem != NULL && (m_viewFlags & 1) != 0) {
		if (account->m_sendState != 0 || (GetCurrentGroup()->GetMemberIds().size() >= 100 &&
						  !GetCurrentGroup()->m_isMarked))
			m_addMemberMenuItem->Disable(false);
		else
			m_addMemberMenuItem->Enable(false);
	}
	if (m_changeTitleMenuItem != NULL && (m_viewFlags & 1) != 0) {
		if (account->m_sendState != 0 || m_list->GetCellNum(1) == 0)
			m_changeTitleMenuItem->Disable(false);
		else
			m_changeTitleMenuItem->Enable(false);
	}
}

void MessageListView::SetItemsCheckable(bool checkable)
{
	if (checkable) {
		int32_t cellNum = m_list->GetCellNum(1);
		for (int32_t i = 0; i < cellNum; ++i) {
			intrusive_ptr<MessageInfo> msg = m_items[i].message;

			if (!msg->m_isSending) {
				ui::ListItem *item = m_list->GetListItem(1, i);
				if (item != NULL) {
					ShowWidget(item, IDParam(rco::mail_list_select_chkbox), true);
					SetCheckBoxState(item, IDParam(rco::mail_list_select_chkbox),
							 false, -0.1f, false);
					ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
					balloon->m_not_hit_target = true;
				}
				m_items[i].flags &= ~Item::FLAG_CHECKED;
			}
		}

		intrusive_ptr<HeaderFooterView> view =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		ui::Widget *footer = view->OpenFooter();
		ui::Button *cancelButton = FindWidget<ui::Button>(footer, IDParam(rco::button_footer_left));
		cancelButton->SetFocus(NULL);
	} else {
		int32_t cellNum = m_list->GetCellNum(1);
		for (int32_t i = 0; i < cellNum; ++i) {
			ui::ListItem *item = m_list->GetListItem(1, i);

			if (item != NULL) {
				ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
				balloon->m_not_hit_target = false;
				HideWidget(item, IDParam(rco::mail_list_select_chkbox), true);
			}
		}
	}
}

/* The list moves aside for the check boxes, and the footer takes the writing panel's place */
void MessageListView::SetMode(int32_t mode)
{
	if (m_mode == mode)
		return;
	m_mode = mode;
	m_viewFlags ^= 0x100;

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	if (m_footer == NULL)
		return;
	if (m_writePanel == NULL)
		return;

	switch (mode) {
	case MODE_NORMAL: {
		m_header->Show(transition::Type_Reset, NULL, NULL, 0.0f);
		m_selectHeader->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		float time = ScePafWidget_F1176ACC(m_footer, transition::Type_SlideFromBottom3, 0.0f,
						   NULL, NULL);
		m_footer->Hide(transition::Type_Reset, new Timer(time), NULL, 0.0f);

		if (!CanWrite()) {
			math::v4 size = *m_list->GetSize(0);
			size.set_y(size.extract_y() + 64.0f);
			m_list->SetSize(size);

			math::v4 pos = m_list->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(0.0f);
			SetWidgetPos(m_page, IDParam(m_listId), pos);
		}
		if (CanWrite()) {
			math::v4 pos =
				m_writePanel->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(0.0f);
			SetWidgetPos(m_writePanel, pos);
			ScePafWidget_44B22ACA(m_writePanel, transition::Type_SlideFromBottom3, 0.0f,
					      NULL, NULL);
		}
		if (!CanWrite()) {
			math::v2 focus = m_list->GetViewFocus();
			focus.set_y(focus.extract_y() - 64.0f);
			m_list->SetViewFocus(focus, NULL, true, true);
		}

		math::v4 pos = m_list->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(0.0f);
		SetWidgetPos(m_page, IDParam(m_listId), pos, new Timer(200.0f));

		math::v4 margin = m_list->m_vertical_bar_margin;
		float bottom = margin.extract_y();
		if (!CanWrite())
			bottom += 64.0f;
		SetScrollBarMargin(m_list, margin.extract_x(), bottom, 72.0f);
		SetItemsCheckable(false);
		view->SetCornerButtonsVisible(true);

		size_t cellNum = m_list->GetCellNum(1);
		for (size_t i = 0; i < cellNum; ++i) {
			ui::ListItem *item = m_list->GetListItem(1, i);
			if (item == NULL)
				continue;
			ui::Button *avatar =
				FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
			if (avatar == NULL)
				continue;

			intrusive_ptr<Address> sender = m_items[i].message->m_sender;
			bool isSelectable = IsSenderSelectable(m_items[i].message, sender);
			if (isSelectable)
				avatar->EnableEvent(0x440);
			else
				avatar->DisableEvent(0x440);
			SetWidgetFocusDirectionOff(FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon)),
				     isSelectable);
		}

		ui::Button *selectAll =
			FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
		if (selectAll != NULL)
			selectAll->SetString(
				wstring(plugin->GetString(IDParam(rco::msg_select_all))));
		break;
	}
	case MODE_SELECT: {
		m_header->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		m_selectHeader->Show(transition::Type_Reset, NULL, NULL, 0.0f);

		math::v4 footerPos = m_footer->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		footerPos.set_y(0.0f);
		SetWidgetPos(m_footer, footerPos);
		ScePafWidget_44B22ACA(m_footer, transition::Type_SlideFromBottom3, 0.0f, NULL, NULL);

		if (!CanWrite()) {
			math::v4 size = *m_list->GetSize(0);
			size.set_y(size.extract_y() - 64.0f);
			m_list->SetSize(size);

			math::v4 pos = m_list->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(64.0f);
			SetWidgetPos(m_page, IDParam(m_listId), pos);
		}
		float time = ScePafWidget_F1176ACC(m_writePanel, transition::Type_SlideFromBottom3,
						   0.0f, NULL, NULL);
		m_writePanel->Hide(transition::Type_Reset, new Timer(time), NULL, 0.0f);
		if (!CanWrite()) {
			math::v2 focus = m_list->GetViewFocus();
			focus.set_y(focus.extract_y() + 64.0f);
			m_list->SetViewFocus(focus, NULL, true, true);
		}

		math::v4 pos = m_list->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(63.0f);
		SetWidgetPos(m_page, IDParam(m_listId), pos, new Timer(200.0f));

		math::v4 margin = m_list->m_vertical_bar_margin;
		float bottom = margin.extract_y();
		if (!CanWrite())
			bottom -= 64.0f;
		SetScrollBarMargin(m_list, margin.extract_x(), bottom, 135.0f);
		SetItemsCheckable(true);
		view->SetCornerButtonsVisible(false);

		size_t cellNum = m_list->GetCellNum(1);
		for (size_t i = 0; i < cellNum; ++i) {
			ui::ListItem *item = m_list->GetListItem(1, i);
			if (item == NULL)
				continue;
			ui::Button *avatar =
				FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
			if (avatar == NULL)
				continue;

			avatar->EnableEvent(0x440);
			SetWidgetFocusDirectionOff(FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon)), true);
		}
		break;
	}
	}
	UpdateButtons();
}

/* To the message that came last, unless the user left the list where it is */
void MessageListView::ScrollToNewMessage()
{
	if (m_prevViewId == 3 || m_prevViewId == 11 || (m_prevViewId == 8 && m_isListKept)) {
		if (m_items.size() != 0) {
			m_prevViewId = 0;
			m_scrollIndex = m_items.size() - 1;
		}
		m_isListKept = false;
	}

	if (m_mode != MODE_SELECT && m_scrollIndex != -1 && m_list != NULL) {
		m_list->SetFocus(1, m_scrollIndex, ui::ListView::FOCUS_ALIGN_TYPE_NEAR, new Timer(5.0f));
		m_scrollIndex = -1;

		Timer *timer = new Timer(550.0f, 12);
		if (timer != NULL)
			m_list->Show(transition::Type_Reset, timer, NULL, 0.0f);
	}
}

/* Where the focus goes from a message's button: out to the clip or the avatar on its side */
void MessageListView::LinkItemFocus(intrusive_ptr<MessageInfo> msg, ui::Widget *item,
				    uint32_t buttonId)
{
	ui::Button *button = FindWidget<ui::Button>(item, IDParam(buttonId));
	button->m_not_hit_target = true;

	if ((item->FindChild(IDParam(buttonId), 0)->m_event_enable & 0x400) != 0) {
		ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
		balloon->SetFocusDirectionWidget(3, item->FindChild(IDParam(buttonId), 0));
		if (IsOwnMessage(msg)) {
			ui::Button *button = FindWidget<ui::Button>(item, IDParam(buttonId));
			button->SetFocusDirectionWidget(3, item->FindChild(IDParam(rco::plane_avatar_icon), 0));
		} else {
			intrusive_ptr<HeaderFooterView> view =
				static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
			ui::Button *button = FindWidget<ui::Button>(item, IDParam(buttonId));
			button->SetFocusDirectionWidget(
				3, view->GetSidebar()->FindChild( IDParam(rco::button_Email_Option), 0));
		}
	} else {
		if (IsOwnMessage(msg)) {
			ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
			balloon->SetFocusDirectionWidget(3, item->FindChild(IDParam(rco::plane_avatar_icon), 0));
		} else {
			ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
			balloon->SetFocusDirectionWidget(2, item->FindChild(IDParam(rco::plane_avatar_icon), 0));
		}
	}
}

/* The balloon takes the attached picture in, and its text moves over */
void MessageListView::LayoutThumbnail(ui::Widget *item, intrusive_ptr<MessageInfo> msg)
{
	DestroyChildWidget(item, IDParam(rco::mail_list_Email_Clip));
	HideWidget(item, IDParam(rco::button_clip), true);
	ShowWidget(item, IDParam(rco::button_thumbnail), true);
	DeleteFromExclusiveList(item, IDParam(rco::balloon_box), IDParam(rco::button_thumbnail));

	SetWidgetAdjustX(item, IDParam(rco::balloon_message), 0);
	SetWidgetAlignX(item, IDParam(rco::balloon_message), 1);
	SetWidgetAnchorX(item, IDParam(rco::balloon_message), 1);
	math::v4 size = GetWidgetSize(item, IDParam(rco::balloon_message));
	size.set_x(605.0f);
	size.set_y(78.0f);
	SetWidgetSize(item, IDParam(rco::balloon_message), size);

	if (FindWidget<ui::Text>(item, IDParam(ID_ITEM_SUBJECT)) != NULL) {
		SetWidgetAdjustX(item, IDParam(ID_ITEM_SUBJECT), 0);
		SetWidgetAlignX(item, IDParam(ID_ITEM_SUBJECT), 1);
		SetWidgetAnchorX(item, IDParam(ID_ITEM_SUBJECT), 1);
		math::v4 subjectSize = GetWidgetSize(item, IDParam(ID_ITEM_SUBJECT));
		subjectSize.set_x(605.0f);
		SetWidgetSize(item, IDParam(ID_ITEM_SUBJECT), subjectSize);
	}

	SetWidgetAdjustY(item, IDParam(rco::speech_balloon_panel), 0);
	math::v4 balloonSize = GetWidgetSize(item, IDParam(rco::speech_balloon_panel));
	balloonSize.set_y(159.0f);
	SetWidgetSize(item, IDParam(rco::speech_balloon_panel), balloonSize);
	SetWidgetAdjustY(item, IDParam(rco::button_item_balloon), 0);
	SetWidgetSize(item, IDParam(rco::button_item_balloon), balloonSize);

	switch (static_cast<uint32_t>(msg->m_attachmentState)) {
	case MAIL_ERROR_UNSUPPORTED_FILE:
		SetWidgetTexture(item, IDParam(rco::plane_thumbnail),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					 IDParam(0x8398A97Cu)));
		EnableButton(item, IDParam(rco::button_thumbnail), false);
		EnableButtonEvent(item, IDParam(rco::button_thumbnail), false, 0x400);
		break;
	case MAIL_ERROR_PLAY_IMAGE:
		SetWidgetTexture(item, IDParam(rco::plane_thumbnail),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					 IDParam(0xCD053860u)));
		EnableButton(item, IDParam(rco::button_thumbnail), false);
		EnableButtonEvent(item, IDParam(rco::button_thumbnail), false, 0x400);
		break;
	default:
		SetWidgetTexture(item, IDParam(rco::plane_thumbnail),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					 IDParam(rco::Messages_Attached_Photo)));
		msg->LoadThumbnail(item->FindChild(IDParam(rco::plane_thumbnail), 0));
		break;
	}

	math::v4 cellSize = GetWidgetSize(item, IDParam(rco::balloon_item_box));
	cellSize.set_y(179.0f);
	m_list->SetCellSize(1, FindItem(msg), cellSize);
}

void MessageListView::UpdateThumbnail(intrusive_ptr<MessageInfo> msg)
{
	ui::ListItem *item = m_list->GetListItem(1, FindItem(msg));
	if (item != NULL) {
		LayoutThumbnail(item, msg);
		LinkItemFocus(msg, item, rco::button_thumbnail);
	}

	/* the last item shown has grown: keep it in sight */
	ui::ListItem *last = m_list->ScePafWidget_E744731A(m_list->ScePafWidget_9D5DB5D6() - 1);
	if (last != NULL && item == last) {
		m_scrollIndex = FindItem(msg);
		ScrollToNewMessage();
	}
}

void MessageListView::UpdateMessageAvatar(intrusive_ptr<MessageInfo> msg)
{
	size_t cellNum = m_list->GetCellNum(1);

	for (size_t i = 0; i < cellNum; ++i) {
		ui::ListItem *item = m_list->GetListItem(1, i);

		if (item != NULL && msg.get() == m_items[i].message.get()) {
			ui::Button *avatar =
				FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
			if (avatar != NULL)
				msg->ApplyAvatarBg(avatar);
			break;
		}
	}
}

/* The focus moves between the balloon and the avatar, which the sender's side has on the right,
   and past them to the buttons at the page's sides */
void MessageListView::LinkMessageFocus(intrusive_ptr<MessageInfo> msg, ui::Widget *item,
				       bool isSenderSelectable)
{
	if (msg->IsSpecialInviteKind())
		return;

	if (m_mode == MODE_NORMAL) {
		ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
		balloon->m_not_hit_target = false;
	} else {
		ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
		balloon->m_not_hit_target = true;
	}
	ui::Button *avatar = FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
	avatar->m_not_hit_target = true;

	if (isSenderSelectable) {
		if (IsOwnMessage(msg)) {
			ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
			balloon->SetFocusDirectionWidget(3, item->FindChild(IDParam(rco::plane_avatar_icon), 0));
			ui::Button *avatar = FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
			avatar->SetFocusDirectionWidget(2, item->FindChild(IDParam(rco::button_item_balloon), 0));
		} else {
			ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
			balloon->SetFocusDirectionWidget(2, item->FindChild(IDParam(rco::plane_avatar_icon), 0));
			ui::Button *avatar = FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
			avatar->SetFocusDirectionWidget(3, item->FindChild(IDParam(rco::button_item_balloon), 0));
		}
	} else {
		intrusive_ptr<HeaderFooterView> view =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		if (IsOwnMessage(msg)) {
			ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
			balloon->SetFocusDirectionWidget(
				3, view->GetSidebar()->FindChild( IDParam(rco::button_Email_Option), 0));
		} else {
			ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
			balloon->SetFocusDirectionWidget(
				2, view->GetSidebar()->FindChild( IDParam(rco::button_Email_Back), 0));
		}
	}

	if (IsOwnMessage(msg)) {
		ui::FocusShape shape;
		shape.m_offset = math::v3(1.0f, 0.0f, 0.0f);
		ScePafWidget_13B246E0(
			FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon)), &shape);
	} else {
		ui::FocusShape shape;
		shape.m_offset = math::v3(-1.0f, 0.0f, 0.0f);
		ScePafWidget_13B246E0(
			FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon)), &shape);
	}
}

void MessageListView::UpdateMember(intrusive_ptr<Address> member)
{
	size_t generatedNum = m_list->GetGeneratedNum();

	for (size_t i = 0; i < generatedNum; ++i) {
		ui::ListView *list = m_list;
		ui::listview::ListPos pos = list->GetGeneratedPos(i);
		ui::ListItem *item = list->GetListItem(pos.m_segment, pos.m_cell);

		if (item != NULL) {
			intrusive_ptr<MessageInfo> msg = m_items[item->GetCellIndex()].message;
			bool isSelectable = IsSenderSelectable(msg, member);

			UpdateMessageSender(item, member, msg);
			LinkMessageFocus(msg, item, isSelectable);

			ui::Widget *avatar = item->FindChild(IDParam(rco::plane_avatar_icon), 0);
			if (avatar != NULL)
				SetWidgetFocusDirectionOff(WidgetCast<ui::Button>(avatar), isSelectable);
		}
	}
	UpdateHeaderAvatar(m_header, member, GetCurrentGroup());
}

int32_t MessageListView::DeleteCheckedMessages()
{
	int32_t ret = 0;
	vector<intrusive_ptr<MessageInfo> > messages;

	for (size_t i = 0; i < m_items.size(); ++i) {
		if ((m_items[i].flags & Item::FLAG_CHECKED) != 0)
			messages.push_back(m_items[i].message);
	}
	if (messages.size() != 0) {
		if (DeleteMessagesTask::Submit(messages) != 0)
			return MAIL_ERROR_GENERIC;

		intrusive_ptr<RootView> view =
			static_pointer_cast<RootView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(RootView::VIEW_ID));
		ret = ProgressDialog::Show(SceCommonGuiDialog_446F8B49, rco::msg_wait, 0, 0, 38, 0, true,
					   view->GetProgressDialogId().GetIDHash(), messages.size(), 1);
	}
	return ret;
}

/* A balloon in the text box's place, which goes up to the list as the message is sent */
void MessageListView::ShowSendingBalloon()
{
	math::v4 size = GetWidgetSize(m_writePanel, IDParam(rco::text_box_message));
	math::v4 pos = GetWidgetPos<ui::ScrollView>(m_writePanel, IDParam(rco::scroll_view));
	math::v4 panelSize = *m_writePanel->GetSize(0);

	pos.set_x(pos.extract_x() - (panelSize.extract_x() - size.extract_x()) * 0.5f + 5.0f);
	pos.set_y(pos.extract_y() - size.extract_y() * 0.5f + 2.0f - 5.0f);
	SetWidgetPos(m_writePanel, IDParam(ID_SENDING_BALLOON), pos);
	SetWidgetSize(m_writePanel, IDParam(ID_SENDING_BALLOON), size);
	SetWidgetMetaAlpha(m_writePanel, IDParam(ID_SENDING_BALLOON), 1.0f);
	ShowWidget(m_writePanel, IDParam(ID_SENDING_BALLOON), true);
}

/* The message being sent is in the list: scroll to it, and hide what it was written in */
void MessageListView::StartSendingEffect()
{
	UpdateMessageList();
	m_scrollIndex = -1;
	m_sendingMessage = NULL;

	for (int32_t i = m_items.size() - 1; i >= 0; --i) {
		intrusive_ptr<MessageInfo> msg = m_items[i].message;

		if (msg->m_isSending) {
			m_scrollIndex = i;
			m_sendingMessage = msg;
			ScrollToNewMessage();
			if (m_list->GetListItem(1, m_scrollIndex) != NULL) {
				if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState == 1) {
					PsnMailPlugin::GetInstance()->GetAccount()->SetSendStateSending();
					UpdateButtons();
				}
				return;
			}
			break;
		}
	}

	ui::Button *cancelButton = FindWidget<ui::Button>(m_writePanel, IDParam(ID_SEND_CANCEL_BUTTON));
	cancelButton->SetFocus(NULL);
	SetWidgetMetaAlpha(m_writePanel, IDParam(rco::scroll_view), 0.0f, new Timer(230.0f, 11));
	ShowSendingBalloon();
	SetWidgetInterval(m_writePanel, IDParam(ID_SENDING_BALLOON), TIMER_SENDING_BALLOON, 10.0f,
			  OnSendingBalloonTimer, NULL);
}

void MessageListView::OpenAttachedImage()
{
	intrusive_ptr<MessageDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(m_viewedMessage->m_key,
									     false);

	if (detail.get() != NULL && detail->m_state == 2 &&
	    PsnMailPlugin::GetInstance()->GetAccount()->m_currentMessageKey ==
		    m_viewedMessage->m_key) {
		if (detail->GetAttachmentPath().size() != 0) {
			if (m_viewedMessage->m_attachmentState !=
			    static_cast<int32_t>(MAIL_ERROR_UNSUPPORTED_FILE)) {
				CreateThumbnailTask::Submit(m_viewedMessage, GetViewId());
				PhotoReviewDialog::Show(detail->GetAttachmentPath(),
							string(static_cast<const char *>(NULL)), false);
			} else {
				UpdateThumbnail(m_viewedMessage);
			}
		} else {
			ExtractAttachmentTask::Submit(intrusive_ptr<MessageInfo>(detail->m_owner),
						      GetViewId(), 0);
		}
	} else {
		if (ProgressDialog::Show(SceCommonGuiDialog_446F8B49, rco::msg_downloading, 0, 0, 26, 0,
					 true, m_progressDialogId.GetIDHash(), 100, 0) ==
		    static_cast<int32_t>(MAIL_ERROR_GENERIC))
			return;
		if (GetMessageDetailTask::Submit(m_viewedMessage).get() == NULL)
			MailDialogBase::CloseDialogById(0x201);
	}
}

/* Everything the group has is on the page now */
void MessageListView::MarkMessagesSeen()
{
	intrusive_ptr<GroupInfo> group = GetCurrentGroup();

	if (group.get() != NULL) {
		group->m_unreadCount = 0;

		vector<intrusive_ptr<MessageInfo> > messages;
		PsnMailPlugin::GetInstance()->GetAccount()->GetGroupMessages(group, messages);

		size_t messageNum = messages.size();
		if (messageNum != 0) {
			vector<const char *> messageIds;
			for (size_t i = 0; i < messageNum; ++i) {
				intrusive_ptr<MessageInfo> msg = messages[i];
				messageIds.push_back(msg->m_messageId.c_str());
			}

			ValueBox<vector<const char *> > *box =
				new ValueBox<vector<const char *> >(messageIds);
			if (box != NULL)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
					65, group->m_groupId, 0, 0, 0, box);
		}
	}
}

int32_t MessageListView::OnEvent(intrusive_ptr<MailEvent> event)
{
	switch (event->m_eventId) {
	case 4: {
		intrusive_ptr<MailTask> task = static_pointer_cast<MailTask>(event->GetObj());
		if (task.get() == NULL)
			break;

		int32_t result = static_cast<int32_t>(event->m_valueA);
		switch (task->GetTaskType()) {
		case 2:
			if ((m_viewFlags & 1) != 0) {
				intrusive_ptr<GroupInfo> group =
					PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(
						GetCurrentGroup()->m_groupId);

				if (group.get() != NULL) {
					UpdateReadStateTask::Submit(GetCurrentGroup());
					UpdateGroupHeader(group, GetViewId(), m_header, this);
				} else {
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						11, 3, 0, intrusive_ptr<RefObj>(NULL));
				}
			}
			break;
		case 3:
			if ((m_viewFlags & 1) != 0) {
				intrusive_ptr<GroupInfo> group =
					PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(
						GetCurrentGroup()->m_groupId);

				if (group.get() != NULL) {
					MarkMessagesSeen();
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						21, 0, 0, intrusive_ptr<RefObj>(NULL));
				}
			}
			break;
		case 4:
			if ((m_viewFlags & 1) != 0 && m_viewedMessage.get() != NULL) {
				if (result == 0) {
					intrusive_ptr<MessageInfo> msg = m_viewedMessage;

					if (m_viewedMessage->m_attachmentState == 0) {
						ProgressDialog::UpdateProgress(m_progressDialogId, 100,
									       true, true);
						OpenAttachedImage();
					} else if (m_viewedMessage->m_attachmentState ==
						   static_cast<int32_t>(
							   MAIL_ERROR_UNSUPPORTED_FILE)) {
						PsnMailPlugin::GetInstance()
							->m_eventMgr.PostMainEvent(
								10, MAIL_ERROR_UNSUPPORTED_FILE, 0,
								intrusive_ptr<RefObj>(NULL));
						PsnMailPlugin::GetInstance()
							->m_eventMgr.PostMainEvent(
								27, 0, 0,
								intrusive_ptr<RefObj>(
									m_viewedMessage.get()));
						m_viewedMessage = NULL;
					}
				} else if (result != static_cast<int32_t>(MAIL_ERROR_PENDING) &&
					   result != static_cast<int32_t>(MAIL_ERROR_ABORTED)) {
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, MAIL_ERROR_NOT_FOUND, 0,
						intrusive_ptr<RefObj>(NULL));
					m_viewedMessage = NULL;
				}
			}
			break;
		case 5: {
			uint32_t viewId = static_cast<uint32_t>(event->m_valueB);
			if ((m_viewFlags & 1) != 0 && viewId == GetViewId()) {
				if (result != 0) {
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, MAIL_ERROR_NOT_FOUND, 0,
						intrusive_ptr<RefObj>(NULL));
					m_viewedMessage = NULL;
				} else if (m_viewedMessage.get() != NULL) {
					OpenAttachedImage();
				}
			}
			break;
		}
		case 6:
			if (static_cast<int32_t>(event->m_valueA) == 0) {
				intrusive_ptr<MessageInfo> msg(
					intrusive_ptr<MessageInfo>(task->m_message).get());
				if (msg.get() != NULL)
					UpdateThumbnail(msg);
			}
			break;
		case 7: {
			intrusive_ptr<Account> account = PsnMailPlugin::GetInstance()->GetAccount();
			int32_t error = static_cast<int32_t>(event->m_valueA);

			if (error == 0) {
				account->SetSendStateIdle();
				UpdateMessageList();
				SetProgressBarValue(m_writePanel, IDParam(ID_SEND_PROGRESS_BAR), 100,
						    true, ui::ProgressBar::BAR_FORE);

				ui::ProgressBar *bar = FindWidget<ui::ProgressBar>(
					m_writePanel, IDParam(ID_SEND_PROGRESS_BAR));
				if (bar != NULL)
					bar->SetTimerListener(
						ui::Handler::CB_TIMEOUT, 500.0f,
						new ui::EventCBListener(OnSendProgressTimer, NULL));
			} else if (error == static_cast<int32_t>(MAIL_ERROR_ABORTED)) {
				account->SetSendStateIdle();
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					21, 0, 0, intrusive_ptr<RefObj>(NULL));
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					14, 0, 0, intrusive_ptr<RefObj>(NULL));
			} else {
				account->SetSendStateIdle();
				if (error == static_cast<int32_t>(MAIL_ERROR_WRONG_ONLINE_ID)) {
					intrusive_ptr<RefObj> names(
						new ValueBox<vector<string> >(task->m_stringList));
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, MAIL_ERROR_WRONG_ONLINE_ID, 21, names);
				} else if (error == static_cast<int32_t>(MAIL_ERROR_FILE_DELETED) ||
					   error == static_cast<int32_t>(MAIL_ERROR_FILE_SIZE_OVER) ||
					   error == static_cast<int32_t>(MAIL_ERROR_CHAT_RESTRICTED)) {
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, error, 21, intrusive_ptr<RefObj>(NULL));
				} else {
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, MAIL_ERROR_SEND_MESSAGE, 21,
						intrusive_ptr<RefObj>(NULL));
				}
			}
			break;
		}
		case 9:
			if ((m_viewFlags & 1) != 0) {
				CloseAllPopupsOrDispatch();
				MailDialogBase::CloseDialogById(0x201);
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					14, 0, 0, intrusive_ptr<RefObj>(NULL));
				if (m_mode != MODE_NORMAL) {
					UpdateMessageList();
					SetMode(MODE_NORMAL);
				}
				if (result == static_cast<int32_t>(MAIL_ERROR_DELETE_SOME))
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						10, result, 0, intrusive_ptr<RefObj>(NULL));
				if (m_list->GetCellNum(1) == 0)
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						11, 3, 0, intrusive_ptr<RefObj>(NULL));
			}
			SyncServerTask::Submit(true, false, 31);
			break;
		case 15: {
			MailDialogBase::CloseDialogById(0x201);

			int32_t error = static_cast<int32_t>(event->m_valueA);
			if (error == static_cast<int32_t>(MAIL_ERROR_CHAT_RESTRICTED)) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, error, 0, intrusive_ptr<RefObj>(NULL));
			} else if (error != 0) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_ADD_RECIPIENTS, 0, intrusive_ptr<RefObj>(NULL));
			} else if (GetCurrentGroup()->m_type == 0) {
				/* two have become a group, with an ID of its own */
				intrusive_ptr<GroupInfo> group =
					PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(
						event->m_valueB);
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					11, 7, 0, group);
			}
			break;
		}
		case 16: {
			MailDialogBase::CloseDialogById(0x201);

			int32_t error = static_cast<int32_t>(event->m_valueA);
			if (error == static_cast<int32_t>(MAIL_ERROR_CHAT_RESTRICTED))
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, error, 0, intrusive_ptr<RefObj>(NULL));
			else if (error != 0)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_CHANGE_TITLE, 0, intrusive_ptr<RefObj>(NULL));
			else if ((m_viewFlags & 1) != 0)
				UpdateGroupHeader(GetCurrentGroup(), GetViewId(), m_header, this);
			break;
		}
		}
		break;
	}
	case 13:
		if (event->m_valueA == GetViewId() && event->m_valueB == 1)
			m_launchParam = static_pointer_cast<LaunchParam>(event->GetObj());
		break;
	case 21:
		UpdateMessageList();
		UpdateButtons();
		ScrollToNewMessage();
		break;
	case 22: {
		EndTextEdit(m_writePanel, IDParam(rco::text_box_message));

		ui::TextBox *textBox =
			FindWidget<ui::TextBox>(m_writePanel, IDParam(rco::text_box_message));
		if (textBox != NULL) {
			wstring body;
			textBox->GetString(body);
			if (SendMessageTask::Submit(body, GetCurrentGroup(), m_attachmentPath) == 0)
				UpdateButtons();
		}
		break;
	}
	case 23:
		StartSendingEffect();
		break;
	case 25:
		DeleteCheckedMessages();
		break;
	case 26:
		if (m_viewedMessage.get() != NULL) {
			PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(4);
			m_viewedMessage = NULL;
		}
		break;
	case 27: {
		intrusive_ptr<MessageInfo> msg = static_pointer_cast<MessageInfo>(event->GetObj());
		if (msg.get() != NULL)
			UpdateThumbnail(msg);
		break;
	}
	case 34:
		SetProgressBarValue(m_writePanel, IDParam(ID_SEND_PROGRESS_BAR),
				    static_cast<int32_t>(event->m_valueA), true,
				    ui::ProgressBar::BAR_FORE);
		break;
	case 35:
		if ((m_viewFlags & 1) != 0)
			ProgressDialog::UpdateProgress(m_progressDialogId,
						       static_cast<int32_t>(event->m_valueA), true,
						       false);
		break;
	case 38:
		if (m_mode != MODE_NORMAL) {
			SetMode(MODE_NORMAL);
			UpdateMessageList();
		}
		break;
	case 45:
	case 46:
		if (PsnMailPlugin::GetInstance()->m_networkMgr.IsSignedIn())
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				21, 0, 0, intrusive_ptr<RefObj>(NULL));
		break;
	case 48:
		if (PhotoImportDialog::GetImportedFilePath(
			    event->GetObj(), &m_attachmentPath) ==
		    0)
			UpdateButtons();
		break;
	case 49:
		if ((m_viewFlags & 1) != 0 && m_viewedMessage.get() != NULL) {
			int32_t error = static_cast<int32_t>(event->m_valueA);

			switch (error) {
			case 0:
			case 1:
			case 2:
				break;
			case static_cast<int32_t>(PHOTO_REVIEW_ERROR_DECODE):
			case static_cast<int32_t>(PHOTO_REVIEW_ERROR_NO_SPACE):
			case static_cast<int32_t>(PHOTO_REVIEW_ERROR_UNSUPPORTED_FILE):
				m_viewedMessage->SetAttachmentState(MAIL_ERROR_PLAY_IMAGE);
				break;
			default:
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, event->m_valueA, 0, intrusive_ptr<RefObj>(NULL));
				break;
			}

			if (m_viewedMessage->m_attachmentState != 0)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					27, 0, 0, m_viewedMessage);
			m_viewedMessage = NULL;
		} else {
			m_viewedMessage = NULL;
		}
		break;
	case 51:
		if (CameraImportDialog::GetImportedFilePath(
			    event->GetObj(), &m_attachmentPath) ==
		    0)
			UpdateButtons();
		break;
	case 52: {
		intrusive_ptr<VoiceMessageView> view = static_pointer_cast<VoiceMessageView>(event->GetObj());
		m_attachmentPath = view->GetPath();
		UpdateButtons();
		break;
	}
	case 53:
		if ((m_viewFlags & 1) != 0) {
			intrusive_ptr<RefObj> member = event->GetObj();
			UpdateMember(static_cast<Address *>(member.get()));
		}
		break;
	case 54:
		if (m_list != NULL) {
			intrusive_ptr<RefObj> msg = event->GetObj();
			UpdateMessageAvatar(static_cast<MessageInfo *>(msg.get()));
		}
		break;
	}
	return 0;
}

/* The balloon is brighter while its button is pressed */
void MessageListView::SetBalloonPressed(ui::ListItem *item, bool isPressed)
{
	if (item != NULL) {
		graph::DrawObj *drawObj =
			GetWidgetDrawObj(item, IDParam(rco::speech_balloon_panel), 0);

		if (drawObj != NULL) {
			int32_t index = item->GetCellIndex();
			if (index >= 0 && index < static_cast<int32_t>(m_items.size())) {
				intrusive_ptr<MessageInfo> msg = m_items[index].message;

				if (isPressed)
					drawObj->SetColor(GetColorVector(msg->GetDisplayColor(false)) +
							  math::v4(0.1f, 0.1f, 0.1f, 0.0f));
				else
					drawObj->m_color = msg->GetDisplayColor(false);
			}
		}
	}
}

/* The keyboard is gone: everything goes back where it was */
void MessageListView::EndWriting()
{
	if ((m_viewFlags & 0x200) == 0)
		return;

	m_isWritingStarted = false;
	m_viewFlags &= ~0x200u;

	SetWidgetPos(m_writePanel, IDParam(rco::balloon_clip),
		     m_layouts[IDParam(rco::balloon_clip)].pos);
	SetWidgetPos(m_writePanel, IDParam(ID_CLIP_IMAGE), m_layouts[IDParam(ID_CLIP_IMAGE)].pos);
	SetWidgetPos(m_writePanel, IDParam(ID_CLIP_VOICE), m_layouts[IDParam(ID_CLIP_VOICE)].pos);
	SetWidgetPos(m_writePanel, IDParam(ID_CLIP_CALENDAR),
		     m_layouts[IDParam(ID_CLIP_CALENDAR)].pos);
	SetWidgetAdjustY(m_writePanel, IDParam(rco::box_message), 0);
	SetWidgetAdjustX(m_writePanel, IDParam(rco::text_box_message), 0);
	SetWidgetAdjustY(m_writePanel, IDParam(rco::text_box_message), 0);
	SetWidgetSize(m_writePanel, IDParam(rco::box_message),
		      m_layouts[IDParam(rco::box_message)].size);
	SetWidgetSize(m_writePanel, IDParam(rco::scroll_view),
		      m_layouts[IDParam(rco::scroll_view)].size);
	SetWidgetPos(m_writePanel, IDParam(rco::scroll_view),
		     m_layouts[IDParam(rco::scroll_view)].pos);
	SetWidgetSize(m_writePanel, IDParam(rco::text_box_message),
		      m_layouts[IDParam(rco::text_box_message)].size);
	ui::ScrollView *scrollView = FindWidget<ui::ScrollView>(m_writePanel, IDParam(rco::scroll_view));
	scrollView->SetViewFocus(math::v2(259.5f, 21.0f), NULL, true, true);
	SetWidgetSize(m_writePanel, IDParam(rco::button_send),
		      m_layouts[IDParam(rco::button_send)].size);
	SetWidgetPos(m_writePanel, IDParam(rco::button_send),
		     m_layouts[IDParam(rco::button_send)].pos);
	SetWidgetSize(m_writePanel, IDParam(ID_SEND_CANCEL_BUTTON),
		      m_layouts[IDParam(ID_SEND_CANCEL_BUTTON)].size);
	SetWidgetPos(m_writePanel, IDParam(ID_SEND_CANCEL_BUTTON),
		     m_layouts[IDParam(ID_SEND_CANCEL_BUTTON)].pos);
	SetWidgetSize(m_page, IDParam(m_listId), m_layouts[IDParam(m_listId)].size);
	SetWidgetPos(m_page, IDParam(m_listId), m_layouts[IDParam(m_listId)].pos, new Timer(200.0f));
	m_header->Show(transition::Type_Reset, NULL, NULL, 0.0f);
	SetWidgetPos(m_writePanel, m_layouts[IDParam(rco::plane_write_message_bg)].pos);

	if ((m_viewFlags & 1) != 0) {
		intrusive_ptr<HeaderFooterView> view =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		view->SetCornerButtonVisible(0, true);
		view->SetCornerButtonVisible(1, true);
	}

	bool isEmpty = false;
	if (GetCurrentGroup()->m_flags == 0) {
		uint32_t length = 0;
		GetTextLength(m_writePanel, IDParam(rco::text_box_message), length);
		isEmpty = length == 0;
	}
	UpdateTextBoxGuide(m_writePanel, IDParam(rco::text_box_message), isEmpty);
	UpdateTextBoxFrame(m_writePanel, IDParam(rco::text_box_message), isEmpty);

	uint32_t length = 0;
	GetTextLength(m_writePanel, IDParam(rco::text_box_message), length);
	if ((length != 0 || m_attachmentPath.size() != 0) && m_mode == MODE_NORMAL &&
	    PsnMailPlugin::GetInstance()->GetAccount()->m_sendState == 0) {
		ui::Button *sendButton = FindWidget<ui::Button>(m_writePanel, IDParam(rco::button_send));
		sendButton->SetFocus(NULL);
	}
}

/* The keyboard is up: the text box takes the page's width, and the buttons go off its sides */
void MessageListView::BeginWriting()
{
	if (m_footer == NULL || m_writePanel == NULL || (m_viewFlags & 0x200) != 0)
		return;
	m_viewFlags |= 0x200;

	float time = 200.0f;
	if (m_isWritingStarted)
		time = 0.0f;

	MoveWidget(m_writePanel, IDParam(rco::balloon_clip), math::v4(-95.0f, 0.0f, 0.0f, 0.0f), time);
	MoveWidget(m_writePanel, IDParam(ID_CLIP_IMAGE), math::v4(-95.0f, 0.0f, 0.0f, 0.0f), time);
	MoveWidget(m_writePanel, IDParam(ID_CLIP_VOICE), math::v4(-95.0f, 0.0f, 0.0f, 0.0f), time);
	MoveWidget(m_writePanel, IDParam(ID_CLIP_CALENDAR), math::v4(-95.0f, 0.0f, 0.0f, 0.0f), time);

	ui::ScrollView *scrollView =
		FindWidget<ui::ScrollView>(m_writePanel, IDParam(rco::scroll_view));
	MoveWidget(m_writePanel, IDParam(rco::scroll_view), math::v4(-105.0f, -30.0f, 0.0f, 0.0f), time);
	SetWidgetAdjustX(m_writePanel, IDParam(rco::text_box_message), 1);
	SetWidgetAdjustY(m_writePanel, IDParam(rco::text_box_message), 2);

	math::v4 size = *scrollView->GetSize(0);
	size.set_x(size.extract_x() + 205.0f);
	SetWidgetSize(m_writePanel, IDParam(rco::scroll_view), size);
	scrollView->SetViewFocus(math::v2(362.0f, 21.0f), NULL, true, true);
	scrollView->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	scrollView->Show(transition::Type_Reset, new Timer(200.0f), NULL, 0.0f);
	MoveWidget(m_writePanel, IDParam(rco::button_send), math::v4(96.0f, 0.0f, 0.0f, 0.0f), time);
	MoveWidget(m_writePanel, IDParam(ID_SEND_CANCEL_BUTTON), math::v4(96.0f, 0.0f, 0.0f, 0.0f), time);

	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	view->SetCornerButtonVisible(0, false);
	view->SetCornerButtonVisible(1, false);
	UpdateTextBoxGuide(m_writePanel, IDParam(rco::text_box_message), false);
	UpdateTextBoxFrame(m_writePanel, IDParam(rco::text_box_message), false);
}

void MessageListView::ToggleItem(ui::ListItem *listItem)
{
	Item &item = m_items[listItem->GetCellIndex()];

	item.flags ^= Item::FLAG_CHECKED;
	SetCheckBoxState(listItem, IDParam(rco::mail_list_select_chkbox),
			 (item.flags & Item::FLAG_CHECKED) != 0, -0.1f, true);
}

void MessageListView::OnAvatarDecide(ui::ListItem *item)
{
	EndTextEdit(m_writePanel, IDParam(rco::text_box_message));
	if (item == NULL)
		return;

	switch (m_mode) {
	case MODE_NORMAL: {
		PlayCommonSE();
		intrusive_ptr<MessageInfo> msg = m_items[item->GetCellIndex()].message;
		OpenSenderProfile(msg,
				  FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon)));
		break;
	}
	case MODE_SELECT:
		ToggleItem(item);
		UpdateButtons();
		break;
	}
}

int32_t MessageListView::Do(int32_t type, ui::Handler *handler, ui::Event *ev)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	switch (type) {
	case ui::ButtonBase::CB_BTN_DECIDE:
		switch (widget->m_name.GetIDHash()) {
		case rco::button_item_balloon: {
			ui::ListItem *item = FindParentListItem(widget);
			if (item == NULL)
				break;

			int32_t index = item->GetCellIndex();
			if (index < 0 || index >= static_cast<int32_t>(m_items.size()))
				break;
			switch (m_mode) {
			case MODE_NORMAL: {
				CloseAllPopupsOrDispatch();
				PlayCommonSE();

				intrusive_ptr<MessageInfo> msg = m_items[index].message;
				m_openedMessage = msg;
				if (!msg->IsSpecialInviteKind())
					PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
						11, 8, 0, msg);
				break;
			}
			case MODE_SELECT:
				ToggleItem(item);
				UpdateButtons();
				break;
			}
			break;
		}
		case rco::mail_list_select_chkbox: {
			ui::ListItem *item = FindParentListItem(widget);
			if (item != NULL) {
				ToggleItem(item);
				UpdateButtons();
			}
			break;
		}
		case rco::button_update_indicator_base:
			SyncServerTask::Submit(true, true, 31);
			break;
		case rco::button_Email_Back: {
			SetWidgetText(m_writePanel, IDParam(rco::text_box_message), wstring(L""));
			m_attachmentPath.assign(static_cast<const char *>(NULL), 0);

			/* a group nothing was sent to is not kept */
			intrusive_ptr<GroupInfo> group = GetCurrentGroup();
			if (group.get() != NULL && group->m_isMarked)
				PsnMailPlugin::GetInstance()->GetAccount()->RemoveGroup(group);
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 3, 0, intrusive_ptr<RefObj>(NULL));
			break;
		}
		case rco::button_Email_Option: {
			uint32_t textIds[4] = { rco::msg_add_to, rco::msg_delete,
						rco::msg_change_title, rco::msg_settings };
			vector<PopupListItemData> items;

			for (size_t i = 0; i < 4; ++i) {
				PopupListItemData data;
				uint32_t textId = textIds[i];

				data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(textId));
				switch (textId) {
				case rco::msg_delete: {
					if (GetCurrentGroup()->IsNormalOrGroup() == true)
						continue;
					bool isDisabled =
						PsnMailPlugin::GetInstance()->GetAccount()->m_sendState !=
							0 ||
						m_list->GetCellNum(1) == 0;
					if (isDisabled)
						data.disabled = true;
					break;
				}
				case rco::msg_add_to: {
					if (!GetCurrentGroup()->IsNormalOrGroup())
						continue;
					bool isDisabled =
						PsnMailPlugin::GetInstance()->GetAccount()->m_sendState !=
							0 ||
						(GetCurrentGroup()->GetMemberIds().size() >= 100 &&
						 !GetCurrentGroup()->m_isMarked);
					if (isDisabled)
						data.disabled = true;
					break;
				}
				case rco::msg_change_title:
					if (GetCurrentGroup()->m_groupId == 0) {
						/* a draft: two or more others make it a group */
						intrusive_ptr<Address> self =
							PsnMailPlugin::GetInstance()
								->GetAccount()
								->GetSelfAddress();
						vector<string> &memberIds =
							GetCurrentGroup()->GetMemberIds();
						int32_t otherNum = 0;

						for (vector<string>::iterator it =
							     memberIds.begin();
						     it != memberIds.end(); ++it) {
							if (!(self->m_onlineId == *it))
								++otherNum;
						}
						if (otherNum <= 1)
							continue;
					} else if (GetCurrentGroup()->m_type !=
						   GroupInfo::TYPE_GROUP) {
						continue;
					}
					if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState != 0)
						data.disabled = true;
					break;
				}
				data.userValue = textId;
				items.push_back(data);
			}
			OpenPopupMenu(this, widget, items, 3, wstring(static_cast<const wchar_t *>(NULL)),
				      -1, 50.0f, 0);
			break;
		}
		case rco::plane_avatar_icon:
			OnAvatarDecide(FindParentListItem(widget));
			break;
		case rco::button_send:
			if (PsnMailPlugin::GetInstance()->m_isChatRestricted) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_CHAT_RESTRICTED, 0, intrusive_ptr<RefObj>(NULL));
			} else {
				m_sendingTime = 0.0f;
				PsnMailPlugin::GetInstance()->GetAccount()->SetSendStateStarting();
				UpdateButtons();
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					22, 0, 0, intrusive_ptr<RefObj>(NULL));
			}
			break;
		case ID_SEND_CANCEL_BUTTON:
			PsnMailPlugin::GetInstance()->m_sendTaskMgr->CancelTasksByType(7);
			break;
		case rco::balloon_clip:
			if (PsnMailPlugin::GetInstance()->m_isChatRestricted) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_CHAT_RESTRICTED, 0, intrusive_ptr<RefObj>(NULL));
			} else {
				EndTextEdit(m_writePanel, IDParam(rco::text_box_message));
				if ((m_viewFlags & 0x200) != 0)
					EndWriting();

				vector<uint32_t> textIds;
				textIds.reserve(2);
				if (paf::system::Capability::HasCamera())
					textIds.push_back(rco::msg_take_photo);
				textIds.push_back(rco::msg_select_image);
				textIds.push_back(rco::msg_record_voice);

				vector<PopupListItemData> items;
				for (size_t i = 0; i < textIds.size(); ++i) {
					PopupListItemData data;

					data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(textIds[i]));
					data.userValue = textIds[i];
					items.push_back(data);
				}
				OpenPopupMenu(this, widget, items, 3,
					      wstring(static_cast<const wchar_t *>(NULL)), -1, 50.0f, 0);
			}
			break;
		case ID_CLIP_IMAGE:
		case ID_CLIP_CALENDAR: {
			EndTextEdit(m_writePanel, IDParam(rco::text_box_message));
			if ((m_viewFlags & 0x200) != 0)
				EndWriting();

			uint32_t textIds[2] = { rco::msg_view_vb, rco::msg_delete };
			vector<PopupListItemData> items;
			for (int32_t i = 0; i < 2; ++i) {
				PopupListItemData data;

				data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(textIds[i]));
				data.userValue = textIds[i];
				items.push_back(data);
			}
			OpenPopupMenu(this, widget, items, 3, wstring(static_cast<const wchar_t *>(NULL)),
				      -1, 50.0f, 0);
			break;
		}
		case ID_CLIP_VOICE: {
			EndTextEdit(m_writePanel, IDParam(rco::text_box_message));
			if ((m_viewFlags & 0x200) != 0)
				EndWriting();

			uint32_t textIds[2] = { rco::msg_play, rco::msg_delete };
			vector<PopupListItemData> items;
			for (int32_t i = 0; i < 2; ++i) {
				PopupListItemData data;

				data.label = PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(textIds[i]));
				data.userValue = textIds[i];
				items.push_back(data);
			}
			OpenPopupMenu(this, widget, items, 3, wstring(static_cast<const wchar_t *>(NULL)),
				      -1, 50.0f, 0);
			break;
		}
		case rco::button_footer_left:
			SetMode(MODE_NORMAL);
			break;
		case ID_SELECT_ALL_BUTTON: {
			ui::Button *selectAll =
				FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
			if (selectAll == NULL)
				return 0;

			wstring shown;
			selectAll->GetString(shown);
			Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
			selectAll->Hide(transition::Type_Reset, NULL, NULL, 0.0f);

			bool checked;
			if (shown == plugin->GetString(IDParam(rco::msg_select_all))) {
				selectAll->SetString(
					wstring(plugin->GetString(IDParam(rco::msg_clear_all))));
				checked = true;
			} else {
				selectAll->SetString(
					wstring(plugin->GetString(IDParam(rco::msg_select_all))));
				checked = false;
			}

			size_t cellNum = m_list->GetCellNum(1);
			for (size_t i = 0; i < cellNum; ++i) {
				ui::ListItem *item = m_list->GetListItem(1, i);

				if (item != NULL)
					SetCheckBoxState(item, IDParam(rco::mail_list_select_chkbox),
							 checked, -0.1f, false);
				m_items[i].SetChecked(checked);
			}
			UpdateButtons();
			break;
		}
		case rco::button_footer_right:
			ProgressDialog::Show(SceCommonGuiDialog_92752DE2, rco::msg_delete_message_conf, 0,
					     25, 0, 0, false, 0, 100, 0);
			break;
		case rco::button_thumbnail:
		case rco::button_clip: {
			EndTextEdit(m_writePanel, IDParam(rco::text_box_message));

			ui::ListItem *item = FindParentListItem(widget);
			if (item == NULL)
				break;
			switch (m_mode) {
			case MODE_NORMAL: {
				PlayCommonSE();
				int32_t index = item->GetCellIndex();
				if (index >= 0) {
					m_viewedMessage = m_items[index].message;
					OpenAttachedImage();
				}
				break;
			}
			case MODE_SELECT:
				ToggleItem(item);
				UpdateButtons();
				break;
			}
			break;
		}
		case ID_MEMBERS_BUTTON:
			if (GetCurrentGroup()->IsNormalOrGroup())
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					11, 6, 0, intrusive_ptr<RefObj>(NULL));
			break;
		}
		break;
	case EVENT_TEXT_LAYOUT:
		switch (widget->m_name.GetIDHash()) {
		case rco::balloon_message: {
			ui::Text *text = static_cast<ui::Text *>(widget);
			uint32_t lineCount = 0;

			text->GetLineCount(lineCount);
			if (!PsnMailPlugin::GetInstance()->m_isEnterCircle) {
				if (lineCount < 3) {
					math::v4 size = *widget->GetSize(0);
					size.set_y(52.0f);
					widget->SetSize(size);
				}
			} else {
				if (widget->m_parent != NULL) {
					ui::Text *subject =
						WidgetCast<ui::Text>(widget->m_parent->FindChild(
							IDParam(ID_ITEM_SUBJECT), 0));
					float oneLine = 52.0f;
					float twoLines = 78.0f;
					if (subject != NULL) {
						oneLine = 44.0f;
						twoLines = 70.0f;
					}
					math::v4 size = *widget->GetSize(0);
					size.set_y(lineCount > 1 ? twoLines : oneLine);
					widget->SetSize(size);
				}
			}

			break;
		}
		case rco::balloon_item_box: {
			math::v4 size = *widget->GetSize(0);
			ui::ListItem *item = WidgetCast<ui::ListItem>(widget->m_parent);
			if (item == NULL)
				return 0;
			m_list->SetCellSize(item->GetSegmentIndex(), item->GetCellIndex(), size);
			break;
		}
		case rco::button_item_balloon: {
			float height = widget->GetSize(0)->extract_y();
			ui::CompositeDrawer *drawer =
				WidgetCast<ui::CompositeDrawer>(widget->m_parent);
			if (drawer != NULL) {
				math::v4 size = *drawer->GetSize(0);
				size.set_y(height);
				drawer->SetSize(size);
			}
			break;
		}
		case rco::box_message: {
			ui::Box *box = WidgetCast<ui::Box>(
				m_writePanel->FindChild(IDParam(rco::box_message), 0));
			if (box == NULL)
				return 0;
			ui::Plane *plane = WidgetCast<ui::Plane>(
				m_writePanel->FindChild(IDParam(rco::plane_box_message), 0));
			if (plane == NULL)
				return 0;
			plane->SetSize(*box->GetSize(0));
			break;
		}
		case ID_SELECT_ALL_BUTTON:
			if (widget != NULL)
				widget->Show(transition::Type_Reset, NULL, NULL, 0.0f);
			break;
		}
		break;
	case EVENT_MEMBER_LAYOUT:
		switch (widget->m_name.GetIDHash()) {
		case rco::plane_member:
			if (GetCurrentGroup()->m_title.size() == 0 ||
			    !GetCurrentGroup()->IsNormalOrGroup())
				LayoutMemberNames(widget, GetCurrentGroup()->GetMemberIdCount() - 1,
						  widget->m_children.size() - 1, 6);
			else
				SetGroupTitleWidget(widget, GetCurrentGroup());
			break;
		case rco::mail_list:
		case ID_READ_ONLY_LIST:
			ScrollToNewMessage();
			break;
		}
		break;
	}

	switch (widget->m_name.GetIDHash()) {
	case rco::text_box_message: {
		ui::TextBox *textBox = static_cast<ui::TextBox *>(widget);

		switch (type) {
		case EVENT_TEXT_LAYOUT: {
			/* the text box grows with its text, up to the room above the keyboard */
			uint32_t lineCount = 0;
			textBox->GetLineCount(lineCount);
			int32_t messageNum = m_list->GetCellNum(1);

			if (textBox->IsEditing()) {
				SetWidgetAdjustY(m_writePanel, IDParam(rco::box_message), 2);
				if (lineCount != 0) {
					if ((messageNum != 0 && lineCount < 7) ||
					    (messageNum == 0 && lineCount < 4)) {
						math::v4 size = *textBox->GetSize(0);
						ui::Widget *scrollView = m_writePanel->FindChild(
							IDParam(rco::scroll_view), 0);
						if (scrollView != NULL)
							scrollView->SetSize(size);
					} else {
						math::v4 size = *textBox->GetSize(0);
						if (messageNum == 0)
							size.set_y(115.0f);
						else
							size.set_y(194.0f);
						ui::Widget *scrollView = m_writePanel->FindChild(
							IDParam(rco::scroll_view), 0);
						if (scrollView != NULL)
							scrollView->SetSize(size);
					}
				}
			}
			break;
		}
		case ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN:
			BeginWriting();
			break;
		case ui::TextBox::CB_TEXT_BOX_EDIT_END:
			EndWriting();
			break;
		case ui::TextBox::CB_TEXT_BOX_STRING_CHANGED:
			UpdateButtons();
			break;
		case ui::TextBox::CB_TEXT_BOX_STRING_REPLACED:
			UpdateButtons();
			break;
		case ui::TextBox::CB_TEXT_BOX_IME_OPEN:
			if ((m_viewFlags & 1) == 0)
				break;
			if (PsnMailPlugin::GetInstance()->m_isChatRestricted)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_CHAT_RESTRICTED, 0, intrusive_ptr<RefObj>(NULL));

			{
				math::v4 pos =
					m_list->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				if (m_layouts[IDParam(m_listId)].pos == pos) {
					int32_t imeY = ev->m_data[1];
					int32_t imeHeight = ev->m_data[3];

					math::v4 panelPos =
						m_layouts[IDParam(rco::plane_write_message_bg)].pos;
					panelPos.set_y(panelPos.extract_y() + imeHeight);
					SetWidgetPos(m_writePanel, panelPos);

					math::v4 size = m_layouts[IDParam(m_listId)].size;
					size.set_y(imeY - 96);
					if (m_list->GetCellNum(1) != 0)
						m_header->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
					else
						size.set_y(size.extract_y() -
							   m_header->GetSize(0)->extract_y());
					m_list->SetSize(size);

					pos.set_y(pos.extract_y() + imeY + 64.0f);
					SetWidgetPos(m_page, IDParam(m_listId), pos);
				}
			}
			break;
		}
		break;
	}
	case rco::button_item_balloon:
		switch (type) {
		case ui::ButtonBase::CB_BTN_PRESS_OUT:
		case ui::ButtonBase::CB_BTN_NORMAL:
			SetBalloonPressed(FindParentListItem(widget), false);
			break;
		case ui::ButtonBase::CB_BTN_PRESS:
			SetBalloonPressed(FindParentListItem(widget), true);
			break;
		}
		break;
	}
	return 0;
}

/* The picture is not here yet: a clip in its place */
void MessageListView::LayoutClip(ui::Widget *item, intrusive_ptr<MessageInfo>)
{
	DestroyChildWidget(item, IDParam(rco::mail_list_Email_Clip));
	ShowWidget(item, IDParam(rco::button_clip), true);
	HideWidget(item, IDParam(rco::button_thumbnail), true);
	AddToExclusiveList(item, IDParam(rco::balloon_box), IDParam(rco::button_thumbnail));
}

void MessageListView::ShowSendingItem(ui::Widget *item)
{
	SetWidgetVisible(item, IDParam(ID_ITEM_SENDING_TEXT), true, 300.0f);
	ShowWidget(item, IDParam(ID_ITEM_BUSY), true, 300.0f);
	StartBusyIndicator(item, IDParam(ID_ITEM_BUSY));
}

/* The message view goes back to the list as it was left */
void MessageListView::KeepList(bool keep)
{
	m_isListKept = keep;

	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	m_header = view->GetHeader(GetViewId());
}

void MessageListView::SetButtonsFocusDirectionOff(bool off)
{
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));

	ui::Button *update = view->GetUpdateButton(GetViewId());
	if (update != NULL)
		SetWidgetFocusDirectionOff(update, off);

	ui::Button *back = FindWidget<ui::Button>(view->GetSidebar(), IDParam(rco::button_Email_Back));
	if (back != NULL)
		SetWidgetFocusDirectionOff(back, off);

	ui::Button *option =
		FindWidget<ui::Button>(view->GetSidebar(), IDParam(rco::button_Email_Option));
	if (option != NULL)
		SetWidgetFocusDirectionOff(option, off);

	if (GetCurrentGroup()->IsNormalOrGroup() && m_header != NULL) {
		ui::Button *members = FindWidget<ui::Button>(m_header, IDParam(ID_MEMBERS_BUTTON));
		if (members != NULL)
			SetWidgetFocusDirectionOff(members, off);
	}
}

int32_t MessageListView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj> data)
{
	bool isListHidden = true;
	intrusive_ptr<Account> account = PsnMailPlugin::GetInstance()->GetAccount();
	intrusive_ptr<GroupInfo> group = static_pointer_cast<GroupInfo>(data);
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));

	if (group.get() != NULL) {
		if ((PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId() == 8 &&
		     m_isListKept) ||
		    PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId() != 8) {
			m_items.clear();
			if (m_page != NULL) {
				m_page->DestroyWidget();
				m_page = NULL;
			}
			if (m_selectHeader != NULL) {
				m_selectHeader->DestroyWidget();
				m_selectHeader = NULL;
			}
			if (PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId() ==
			    VIEW_ID)
				isListHidden = false;
		} else {
			isListHidden = false;
		}

		m_header = view->GetHeader(GetViewId());
		if (group.get() != GetCurrentGroup().get()) {
			if (m_header != NULL) {
				m_header->DestroyWidget();
				m_header = NULL;
			}
			ClearGroupAvatarCaches(GetCurrentGroup());
			account->ClearMessages();
			TruncateGroupMembers(GetCurrentGroup(), 5);
			if (group->IsNormalOrGroup()) {
				vector<string> memberIds(group->GetMemberIds());
				int32_t memberNum = memberIds.size();

				for (int32_t i = 5; i < 100; ++i) {
					if (i >= memberNum)
						break;
					intrusive_ptr<Address> member =
						CreateAddressFromString(memberIds[i]);
					group->AddMember(member);
				}
			}
			PsnMailPlugin::GetInstance()->m_imagePool->MakeSpace();
		}
		SetCurrentGroup(group);
	} else {
		group = GetCurrentGroup();
		if (PsnMailPlugin::GetInstance()->m_receiveTaskMgr->HasTaskOfType(15) == true)
			ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_wait, 0, 0, 0, 2,
					     false, 0, 100, 0);
		if (PsnMailPlugin::GetInstance()->m_receiveTaskMgr->HasTaskOfType(16) == true)
			ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_wait, 0, 0, 0, 2,
					     false, 0, 100, 0);
		isListHidden = false;
	}
	UpdateReadStateTask::Submit(group);

	if (m_page == NULL) {
		ui::Scene *base = PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(
			IDParam(rco::page_base));
		if (base == NULL)
			return 0;
		if (OpenTemplate(base, IDParam(rco::root_mail_list_template)) != 0)
			return 0;

		m_page = FindWidget<ui::Plane>(base, IDParam(rco::root_mail_list));
		if (m_page == NULL)
			return 0;

		if (group->IsNormalOrGroup() && !group->IsSelfOnlyGroup()) {
			m_listId = rco::mail_list;
			DestroyChildWidget(m_page, IDParam(ID_READ_ONLY_LIST));
		} else {
			m_listId = ID_READ_ONLY_LIST;
			DestroyChildWidget(m_page, IDParam(rco::mail_list));
		}
		m_list = FindWidget<ui::ListView>(m_page, IDParam(m_listId));
		if (m_list == NULL)
			return 0;

		ItemFactory *factory = new ItemFactory(this);
		if (factory == NULL)
			return 0;
		factory->m_self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		SetupListView(m_list, factory, math::v2(400.0f, 400.0f),
			      math::v4(0.0f, 179.0f, 0.0f, 0.0f), GetViewId());

		int32_t marginMode = 2;
		if (group->IsNormalOrGroup() && !group->IsSelfOnlyGroup())
			marginMode = 3;
		SetScrollBarMargin(m_list, 9.0f, GetScrollBarBottomMargin(marginMode), 72.0f);
		m_list->AddEventListener(EVENT_MEMBER_LAYOUT, this, true);
		SaveWidgetLayout(m_page, m_layouts, false);
	}
	if (isListHidden)
		m_list->Hide(transition::Type_Reset, NULL, NULL, 0.0f);

	if (m_header == NULL) {
		m_header = CreateGroupHeader(group, GetViewId(), this);
		if (m_header == NULL)
			return 0;
	} else {
		UpdateGroupHeader(group, GetViewId(), m_header, this);
		if (m_header == NULL)
			return 0;
		UpdateHeaderAvatars(m_header, group);
	}
	SetButtonsFocusDirectionOff(false);
	view->LinkUpdateButtonFocus(GetViewId());

	if (m_selectHeader == NULL) {
		if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
			return 0;
		m_selectHeader = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
		if (OpenHeaderTitle(m_selectHeader, IDParam(rco::msg_delete), true) != 0)
			return 0;
		SetWidgetVisible(m_page, IDParam(rco::mail_floating_header), false);
	}

	m_footer = view->OpenFooter();
	m_footer->Hide(transition::Type_Reset, NULL, NULL, 0.0f);

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	if (m_writePanel == NULL) {
		m_writePanel = view->OpenWriteMessageBg();

		ui::ScrollView *scrollView =
			FindWidget<ui::ScrollView>(m_writePanel, IDParam(rco::scroll_view));
		if (scrollView == NULL)
			return 0;
		scrollView->SetVerticalScrollBar(NULL);
		scrollView->SetHorizontalScrollBar(NULL);
		scrollView->m_clip_mode = 1;

		ui::TextBox *textBox =
			FindWidget<ui::TextBox>(m_writePanel, IDParam(rco::text_box_message));
		if (textBox == NULL)
			return 0;

		ui::TextBox::ImeParam param;
		param.option = 1;
		textBox->SetImeParam(param);
		textBox->SetEditMode(true);
		textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_STRING_REPLACED, this, true);
		textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_STRING_CHANGED, this, true);
		textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this, true);
		textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END, this, true);
		textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_IME_OPEN, this, true);
		textBox->AddEventListener(EVENT_TEXT_LAYOUT, this, true);
		textBox->SetCaretColor(s_caretColor);
		ScePafWidget_3EB376F2(textBox, RemoveCR);

		graph::TextStyle style;
		math::v4 color;
		textBox->GetStyle(0, style);
		style.GetStyleAttribute(graph::TextStyleAttribute_Color, color);
		color.set_w(0.67f);
		style.SetStyleAttribute(graph::TextStyleAttribute_Color, color);
		ScePafWidget_BC74324A(textBox, style);
		textBox->SetMaxLength(512);

		AddWidgetEventListener(m_writePanel, IDParam(rco::box_message), EVENT_TEXT_LAYOUT, this);
		SetWidgetTextPoint(m_writePanel, IDParam(rco::button_send),
				   wstring(plugin->GetString(IDParam(rco::msg_send_vb))),
				   graph::TextStyleAttribute_Point, 0, 0, 22.0f);
		SetWidgetTextPoint(m_writePanel, IDParam(ID_SEND_CANCEL_BUTTON),
				   wstring(plugin->GetString(IDParam(rco::msg_cancel_vb))),
				   graph::TextStyleAttribute_Point, 0, 0, 22.0f);
		SaveWidgetLayout(m_writePanel, m_layouts, true);
		m_writePanel->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	}

	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	AddButtonListener(m_header, this, ui::ButtonBase::CB_BTN_DECIDE);
	AddButtonListener(m_writePanel, this, ui::ButtonBase::CB_BTN_DECIDE);
	AddButtonListener(m_footer, this, ui::ButtonBase::CB_BTN_DECIDE);
	ui::Button *selectAll = FindWidget<ui::Button>(m_footer, IDParam(ID_SELECT_ALL_BUTTON));
	if (selectAll != NULL)
		selectAll->AddEventListener(EVENT_TEXT_LAYOUT, this, true);
	SetMode(MODE_NORMAL);
	m_viewFlags &= ~0x100u;

	/* what was being written was for another group */
	if (PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId() == 3) {
		SetWidgetText(m_writePanel, IDParam(rco::text_box_message), wstring(L""));
		m_attachmentPath.assign(static_cast<const char *>(NULL), 0);
	}
	if (m_launchParam.get() != NULL) {
		m_attachmentPath = m_launchParam->m_value.GetParam(MailtoParser::PARAM_ATTACH);
		SetWidgetAdjustY(m_writePanel, IDParam(rco::text_box_message), 0);

		SetWidgetText(m_writePanel, IDParam(rco::text_box_message),
			      Utf8ToWString(m_launchParam->m_value.GetParam(MailtoParser::PARAM_BODY)));
		m_launchParam = NULL;
	}
	UpdateMessageList();

	if (group->IsNormalOrGroup() && !group->IsSelfOnlyGroup()) {
		math::v4 pos = m_writePanel->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_y(0.0f);
		SetWidgetPos(m_writePanel, pos);
		ScePafWidget_44B22ACA(m_writePanel, transition::Type_SlideFromBottom3, 0.0f, NULL, NULL);
	} else {
		m_writePanel->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	}

	intrusive_ptr<GroupInfo> found = account->FindGroup(group->m_groupId);
	if (found.get() != NULL) {
		uint32_t prevId = PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId();
		if (account->m_sendState == 0 && found->m_isMarked == true && prevId == 4) {
			if (BeginTextEdit(m_writePanel, IDParam(rco::text_box_message)) !=
			    static_cast<int32_t>(MAIL_ERROR_GENERIC))
				m_isWritingStarted = true;
		}
	} else {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 3, 0,
								       intrusive_ptr<RefObj>(NULL));
	}

	view->OpenCornerButton(0, IDParam(rco::template_Email_Back), IDParam(rco::button_Email_Back),
			       this);
	view->OpenCornerButton(1, IDParam(rco::template_Email_Option),
			       IDParam(rco::button_Email_Option), this);
	if (IsTextEditing(m_writePanel, IDParam(rco::text_box_message))) {
		view->SetCornerButtonVisible(0, false);
		view->SetCornerButtonVisible(1, false);
	}
	MarkMessagesSeen();
	HideWidget(m_writePanel, IDParam(ID_SENDING_BALLOON), true);
	return 1;
}

/* Back to the message that was opened */
void MessageListView::RestoreFocus()
{
	if (m_list == NULL)
		return;

	if (PsnMailPlugin::GetInstance()->m_viewStack->GetPrevView()->GetViewId() == 8) {
		int32_t shownNum = m_list->ScePafWidget_9D5DB5D6();

		for (int32_t i = 0; i < shownNum; ++i) {
			ui::ListItem *item = m_list->ScePafWidget_E744731A(i);

			if (item != NULL && m_openedMessage.get() != NULL &&
			    m_openedMessage.get() == m_items[item->GetCellIndex()].message.get()) {
				ui::Button *balloon = FindWidget<ui::Button>(
					item, IDParam(rco::button_item_balloon));
				if (balloon != NULL)
					balloon->SetFocus(NULL);
				m_openedMessage = NULL;
			}
		}
	}
}

void MessageListView::OnOpenDone()
{
	UpdateButtons();
	RestoreFocus();
	SetButtonsFocusDirectionOff(true);
}

int32_t MessageListView::OnClose(uint32_t)
{
	SetMode(MODE_NORMAL);
	EndTextEdit(m_writePanel, IDParam(rco::text_box_message));
	EndWriting();
	if (m_writePanel != NULL) {
		UpdateTextBoxGuide(m_writePanel, IDParam(rco::text_box_message), false);
		UpdateTextBoxFrame(m_writePanel, IDParam(rco::text_box_message), false);
		ScePafWidget_F1176ACC(m_writePanel, transition::Type_SlideFromBottom3, 0.0f, NULL, NULL);
	}
	if (m_footer != NULL)
		m_footer->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	SetButtonsFocusDirectionOff(true);
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(11);
	return 1;
}

void MessageListView::OnCloseDone()
{
	if (m_nextViewId == 3)
		m_header->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
}

intrusive_ptr<ViewTransition> MessageListView::CreateTransition(uint32_t fromId, uint32_t toId)
{
	m_nextViewId = toId;
	if (toId == GetViewId()) {
		m_prevViewId = fromId;
		switch (fromId) {
		case 0:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 1:
			return intrusive_ptr<ViewTransition>(new FlipInTransition(0, 1, false));
		case 3:
			return intrusive_ptr<ViewTransition>(new FlipInTransition(0, 1, false));
		case 4:
			return intrusive_ptr<ViewTransition>(new FlipInTransition(0, 4, true));
		case 6:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 8:
			return intrusive_ptr<ViewTransition>(new FlipOutTransition(1, 6, false));
		case 10:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 11:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		case 12:
			return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
		default:
			return intrusive_ptr<ViewTransition>(new PageSlideInTransition(2));
		}
	}
	switch (toId) {
	case 0:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 1:
		return intrusive_ptr<ViewTransition>(new FlipOutTransition(0, 3, false));
	case 3:
		return intrusive_ptr<ViewTransition>(new FlipOutTransition(0, 3, false));
	case 4:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 6:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 8:
		return intrusive_ptr<ViewTransition>(new FlipInTransition(3, 6, false));
	case 10:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 11:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	case 12:
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	default:
		return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(0));
	}
}

/* The option menu's items are kept to be turned on and off while it is open */
void MessageListView::OnMenuItemBind(ui::Widget *anchor, ui::Widget *item, int32_t,
				     const PopupListItemData *data)
{
	if (item != NULL && anchor != NULL) {
		Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;

		if (data->label == plugin->GetString(IDParam(rco::msg_delete)) &&
		    anchor->m_name.GetIDHash() == rco::button_Email_Option)
			m_deleteMenuItem = static_cast<ui::ButtonBase *>(item);
		if (data->label == plugin->GetString(IDParam(rco::msg_add_to)) &&
		    anchor->m_name.GetIDHash() == rco::button_Email_Option)
			m_addMemberMenuItem = static_cast<ui::ButtonBase *>(item);
		if (data->label == plugin->GetString(IDParam(rco::msg_change_title)) &&
		    anchor->m_name.GetIDHash() == rco::button_Email_Option)
			m_changeTitleMenuItem = static_cast<ui::ButtonBase *>(item);
	}
}

void MessageListView::OnMenuItemSelect(ui::Widget *anchor, int32_t, const PopupListItemData *data)
{
	if (data == NULL)
		return;

	switch (static_cast<uint32_t>(data->userValue)) {
	case rco::msg_take_photo:
		CameraImportDialog::Show();
		break;
	case rco::msg_select_image:
		PhotoImportDialog::Show();
		break;
	case rco::msg_record_voice:
	case rco::msg_play:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, VoiceMessageView::VIEW_ID, 0,
								       intrusive_ptr<RefObj>(NULL));
		break;
	case rco::msg_view_vb:
		switch (GetAttachmentCategory(string(m_attachmentPath))) {
		case ATTACH_CATEGORY_IMAGE:
			PhotoReviewDialog::Show(m_attachmentPath,
						string(static_cast<const char *>(NULL)), true);
			break;
		case ATTACH_CATEGORY_CALENDAR:
			CalendarReviewDialog::Show(m_attachmentPath, true);
			break;
		}
		break;
	case rco::msg_delete:
		if (anchor != NULL) {
			switch (anchor->m_name.GetIDHash()) {
			case rco::button_Email_Option:
				SetMode(MODE_SELECT);
				break;
			case ID_CLIP_IMAGE:
			case ID_CLIP_VOICE:
			case ID_CLIP_CALENDAR:
				m_attachmentPath.assign(static_cast<const char *>(NULL), 0);
				UpdateButtons();
				break;
			}
		}
		break;
	case rco::msg_add_to:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 4, 0,
								       intrusive_ptr<RefObj>(NULL));
		break;
	case rco::msg_change_title:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 11, 0,
								       intrusive_ptr<RefObj>(NULL));
		break;
	case rco::msg_settings:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 10, 0,
								       intrusive_ptr<RefObj>(NULL));
		break;
	}
}

void MessageListView::OnMenuClose(ui::Widget *, int32_t, int32_t)
{
	m_deleteMenuItem = NULL;
	m_addMemberMenuItem = NULL;
	m_changeTitleMenuItem = NULL;
}

/* The message has gone: the panel is ready for the next one */
void MessageListView::FinishSending()
{
	ui::ProgressBar *bar =
		FindWidget<ui::ProgressBar>(m_writePanel, IDParam(ID_SEND_PROGRESS_BAR));
	if (bar != NULL)
		bar->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	SetProgressBarValue(m_writePanel, IDParam(ID_SEND_PROGRESS_BAR), 0, false,
			    ui::ProgressBar::BAR_FORE);
	UpdateButtons();
	SetWidgetText(m_writePanel, IDParam(rco::text_box_message), wstring(L""));
	m_attachmentPath.assign(static_cast<const char *>(NULL), 0);
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(14, 0, 0, intrusive_ptr<RefObj>(NULL));
}

void MessageListView::OnSendProgressTimer(int32_t, ui::Handler *, ui::Event *, void *)
{
	static_pointer_cast<MessageListView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(MessageListView::VIEW_ID))->FinishSending();
}

void MessageListView::EndSendingEffect()
{
	m_sendingMessage = NULL;
	HideWidget(m_writePanel, IDParam(ID_SENDING_BALLOON), true);
	KillWidgetInterval(m_writePanel, IDParam(ID_SENDING_BALLOON), TIMER_SENDING_BALLOON);
}

/* The balloon fades in over the text box, goes up to the message's item and fades out there;
   true once it is done */
bool MessageListView::MoveSendingBalloon(ui::ListItem *item)
{
	float prevTime = m_sendingTime;
	float alpha = 0.5f;

	m_sendingTime = prevTime + Timer::s_tick_unit * Timer::s_tick_interval;
	if (m_sendingTime < 0.23f)
		alpha = Timer::DoFuncSineIn(m_sendingTime * (1.0f / 0.23f)) * 0.5f;
	else if (m_sendingTime < 0.36f)
		alpha = 0.7f - Timer::DoFuncSineOut((m_sendingTime - 0.23f) * (1.0f / 0.13f)) * 0.2f;
	else if (m_sendingTime < 0.66f)
		alpha = 0.5f;
	else if (m_sendingTime < 0.93f)
		alpha = Timer::DoFuncLinear((m_sendingTime - 0.66f) * (1.0f / 0.27f)) * -0.5f + 0.5f;
	else
		return true;
	SetWidgetMetaAlpha(m_writePanel, IDParam(ID_SENDING_BALLOON), alpha);

	if (m_sendingTime < 0.36f) {
		ShowSendingBalloon();
		return false;
	}

	if (prevTime <= 0.73f && m_sendingTime >= 0.73f) {
		if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState == 0)
			return true;
		PsnMailPlugin::GetInstance()->GetAccount()->SetSendStateSending();
		UpdateButtons();
		ShowSendingItem(item);
	}
	if (prevTime <= 0.36f && m_sendingTime >= 0.36f) {
		m_sendingPos = GetWidgetWorldPos(m_writePanel, IDParam(ID_SENDING_BALLOON));
		m_sendingSize = GetWidgetSize(m_writePanel, IDParam(ID_SENDING_BALLOON));
	}

	math::v4 pos = GetWidgetWorldPos(item, IDParam(ID_ITEM_BUSY));
	math::v4 size = GetWidgetSize(item, IDParam(ID_ITEM_BUSY));
	if (m_sendingTime > 0.36f && m_sendingTime < 0.76f) {
		float posRate = Timer::DoFuncCubicOut((m_sendingTime - 0.36f) * 2.5f);
		float sizeRate = Timer::DoFuncQuadOut((m_sendingTime - 0.36f) * 2.5f);

		size = (size - m_sendingSize) * sizeRate + m_sendingSize;
		pos = (pos - m_sendingPos) * posRate + m_sendingPos;
	}

	pos = pos - m_writePanel->GetWorldMatrix().w();
	SetWidgetPos(m_writePanel, IDParam(ID_SENDING_BALLOON),
		     math::v4(pos.extract_x(), pos.extract_y(), 0.0f, 0.0f));
	SetWidgetSize(m_writePanel, IDParam(ID_SENDING_BALLOON),
		      math::v4(size.extract_x(), size.extract_y(), 0.0f, 0.0f));
	return false;
}

void MessageListView::UpdateSendingEffect()
{
	size_t generatedNum = m_list->GetGeneratedNum();

	for (size_t i = 0; i < generatedNum; ++i) {
		ui::ListView *list = m_list;
		ui::listview::ListPos pos = list->GetGeneratedPos(i);
		ui::ListItem *item = list->GetListItem(pos.m_segment, pos.m_cell);

		if (item != NULL) {
			intrusive_ptr<MessageInfo> msg = m_items[item->GetCellIndex()].message;
			bool isSending = m_sendingMessage.get() == msg.get();

			if (isSending) {
				if (MoveSendingBalloon(item))
					EndSendingEffect();
				return;
			}
		}
	}

	/* the message is not in the list, or not in sight */
	if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState == 1) {
		PsnMailPlugin::GetInstance()->GetAccount()->SetSendStateSending();
		UpdateButtons();
	}
	EndSendingEffect();
}

void MessageListView::OnSendingBalloonTimer(int32_t, ui::Handler *, ui::Event *, void *)
{
	static_pointer_cast<MessageListView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(MessageListView::VIEW_ID))->UpdateSendingEffect();
}

void MessageListView::OnSendingEffectDone(Timer *, ui::AnimListener *, void *widget, void *, void *)
{
	if (widget != NULL)
		static_cast<ui::Widget *>(widget)->DestroyWidget();
}

/* The picture, or a clip after the kind of what the message has with it */
void MessageListView::UpdateAttachment(intrusive_ptr<MessageInfo> msg, ui::Widget *item)
{
	switch (msg->m_messageKind) {
	case 2:
	case 14:
	case 21: {
		uint32_t buttonId = rco::button_thumbnail;
		if (msg->m_attachmentState != 0 || msg->m_thumbnailKey.size() != 0) {
			LayoutThumbnail(item, msg);
		} else {
			LayoutClip(item, msg);
			buttonId = rco::button_clip;
		}
		LinkItemFocus(msg, item, buttonId);
		break;
	}
	case 4:
		SetWidgetTexture(item, IDParam(rco::mail_list_Email_Clip),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					 IDParam(0x96C4FB87u)));
		break;
	case 5:
		SetWidgetTexture(item, IDParam(rco::mail_list_Email_Clip),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					 IDParam(0xA4EBB3EEu)));
		break;
	case 17:
		SetWidgetTexture(item, IDParam(rco::mail_list_Email_Clip),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					 IDParam(0xC138C359u)));
		break;
	case 3:
	case 15:
	case 16:
	case 18:
	case 22:
		SetWidgetTexture(item, IDParam(rco::mail_list_Email_Clip),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
					 IDParam(0xCF415368u)));
		break;
	case 10:
	case 11:
	case 13:
		UpdateClipIcon(msg, item);
		break;
	default:
		DestroyChildWidget(item, IDParam(rco::mail_list_Email_Clip));
		break;
	}
}

void MessageListView::OnGuideBlinkDone(Timer *, ui::AnimListener *, void *widget, void *, void *)
{
	if (widget != NULL)
		BlinkTextBoxGuide(static_cast<ui::Widget *>(widget));
}

void MessageListView::OnFrameBlinkDone(Timer *, ui::AnimListener *, void *widget, void *, void *)
{
	if (widget != NULL)
		BlinkTextBoxFrame(static_cast<ui::Widget *>(widget));
}

ui::ListItem *MessageListView::ItemFactory::Create(CreateParam &param)
{
	ui::ListItem *item = NULL;

	if (param.m_segment == 1) {
		intrusive_ptr<MessageInfo> msg;
		if (static_cast<size_t>(param.m_cell) < m_view->m_items.size())
			msg = m_view->m_items[param.m_cell].message;
		intrusive_ptr<Address> sender = msg->m_sender;

		if (msg->IsSpecialInviteKind())
			OpenTemplate(param.m_parent, IDParam(0x644A957Bu));
		else
			OpenTemplate(param.m_parent, IDParam(rco::template_balloon));
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam(rco::mail_balloon_item), 0));

		char name[0x10];
		sce_paf_snprintf(name, sizeof(name), "Item%p", item);
		item->SetName(string(name));

		if (msg->IsSpecialInviteKind()) {
			AddWidgetEventListener(item, IDParam(rco::balloon_item_box), EVENT_TEXT_LAYOUT,
					       m_view);
			AddWidgetEventListener(item, IDParam(rco::button_item_balloon),
					       ui::ButtonBase::CB_BTN_DECIDE, m_view);
			ui::Button *balloon = FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon));
			balloon->m_not_hit_target = false;
			SetWidgetFocusDirectionOff(
				FindWidget<ui::Button>(item, IDParam(rco::button_item_balloon)), true);
		} else {
			SetMessageSenderText(item, IDParam(rco::balloon_from), msg);
			SetMessageSubjectText(item, IDParam(ID_ITEM_SUBJECT), msg, 1);
			SetMessageBodyText(item, IDParam(rco::balloon_message), msg, 0);
			SetMessageDateText(item, IDParam(rco::balloon_time), msg);
			SetCheckBoxState(item, IDParam(rco::mail_list_select_chkbox),
					 static_cast<size_t>(param.m_cell) < m_view->m_items.size() &&
						 (m_view->m_items[param.m_cell].flags &
						  Item::FLAG_CHECKED) != 0,
					 -0.1f, false);
			HideWidget(item, IDParam(rco::mail_list_select_chkbox),
				   (m_view->m_viewFlags & 0x100) == 0 || msg->m_isSending);
			AddWidgetEventListener(item, IDParam(rco::mail_list_select_chkbox),
					       ui::ButtonBase::CB_BTN_DECIDE, m_view);
			if ((m_view->m_viewFlags & 1) != 0)
				msg->ApplyAvatarBg(item->FindChild(IDParam(rco::plane_avatar_icon), 0));

			bool isSelectable = true;
			if (m_view->m_mode != MODE_SELECT)
				isSelectable = IsSenderSelectable(msg, sender);
			m_view->LinkMessageFocus(msg, item, isSelectable);
			EnableButtonEvent(item, IDParam(rco::plane_avatar_icon), isSelectable, 0x440);
			SetWidgetFocusDirectionOff(
				FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon)),
				isSelectable);
			m_view->UpdateAttachment(msg, item);
			SetupMessageBalloon(item, msg, sender->m_onlineId == m_self->m_onlineId, true,
					    (m_view->m_viewFlags & 1) != 0);

			AddWidgetEventListener(item, IDParam(rco::plane_avatar_icon),
					       ui::ButtonBase::CB_BTN_DECIDE, m_view);
			AddWidgetEventListener(item, IDParam(rco::balloon_item_box), EVENT_TEXT_LAYOUT,
					       m_view);
			AddWidgetEventListener(item, IDParam(rco::button_item_balloon),
					       ui::ButtonBase::CB_BTN_DECIDE, m_view);
			AddWidgetEventListener(item, IDParam(rco::button_item_balloon),
					       ui::ButtonBase::CB_BTN_PRESS, m_view);
			AddWidgetEventListener(item, IDParam(rco::button_item_balloon),
					       ui::ButtonBase::CB_BTN_PRESS_OUT, m_view);
			AddWidgetEventListener(item, IDParam(rco::button_item_balloon),
					       ui::ButtonBase::CB_BTN_NORMAL, m_view);
			AddWidgetEventListener(item, IDParam(rco::button_item_balloon), EVENT_TEXT_LAYOUT,
					       m_view);
			AddWidgetEventListener(item, IDParam(rco::balloon_message), EVENT_TEXT_LAYOUT,
					       m_view);
			if (msg->m_messageKind == 2 || msg->m_messageKind == 14 ||
			    msg->m_messageKind == 21) {
				AddWidgetEventListener(item, IDParam(rco::button_thumbnail),
						       ui::ButtonBase::CB_BTN_DECIDE, m_view);
				AddWidgetEventListener(item, IDParam(rco::button_clip),
						       ui::ButtonBase::CB_BTN_DECIDE, m_view);
			} else {
				DestroyChildWidget(item, IDParam(rco::button_thumbnail));
				DestroyChildWidget(item, IDParam(rco::button_clip));
			}
			HideWidget(item, IDParam(ID_ITEM_SENDING_TEXT), true);
			HideWidget(item, IDParam(ID_ITEM_SENDING_PLANE), true);

			if (msg->m_isSending) {
				EnableButtonEvent(item, IDParam(rco::button_thumbnail), false, 0x440);
				EnableButtonEvent(item, IDParam(rco::button_clip), false, 0x440);
				EnableButtonEvent(item, IDParam(rco::plane_avatar_icon), false, 0x440);
				EnableButtonEvent(item, IDParam(rco::button_item_balloon), false, 0x440);
				SetWidgetMetaAlpha(item, IDParam(rco::balloon_item_box), 0.0f);
				if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState == 2)
					m_view->ShowSendingItem(item);
			}
			SetPlatformIcons(msg, item);

			/* the sender's name makes room for the marks of the platforms */
			if (msg->m_messageKind == 13) {
				ui::Plane *vitaIcon = FindWidget<ui::Plane>(item, IDParam(ID_VITA_ICON));
				ui::Plane *ps4Icon = FindWidget<ui::Plane>(item, IDParam(ID_PS4_ICON));
				math::v4 size = GetWidgetSize(item, IDParam(rco::balloon_from));

				if (vitaIcon != NULL && ps4Icon != NULL) {
					size.set_x(320.0f);
					SetWidgetSize(item, IDParam(rco::balloon_from), size);
				} else if (vitaIcon != NULL || ps4Icon != NULL) {
					size.set_x(390.0f);
					SetWidgetSize(item, IDParam(rco::balloon_from), size);
				}
			}
		}
	}
	return item;
}

} /* namespace mail */
