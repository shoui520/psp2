/*
 * Widget helpers shared by the mail views, and the parts of a group and a message they have in
 * common: the group header with its members' avatars, the sender, the text and the balloon of a
 * message (0x8102C630..0x81032764).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <std/stdio.h>
#include <std/string.h>
#include <cache/cache_image.h>
#include <cache/cache_manager.h>
#include <common/char_encoding.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_check_box.h>
#include <widget/w_composite_drawer.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text_box.h>
#include "activity_drawobj.h"
#include "common/include/util.h"
#include "data/include/message_info.h"
#include "fl_common.h"
#include "manager/include/account.h"
#include "manager/include/avatar_cache_helper.h"
#include "manager/include/group_info.h"
#include "view/include/header_footer_view.h"
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;

extern "C" int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);

namespace mail {

void ClosePopupMenu()
{
	PopupListViewPopTo(0);
}

PopupMenuListener::PopupMenuListener()
{
}

PopupMenuListener::~PopupMenuListener()
{
}

/* What the popup menu's callbacks need: its listener, the widget it was opened from, the value
   of the item chosen and the items */
struct PopupMenuContext {
	PopupMenuContext() : listener(NULL), anchor(NULL), value(0), items(0, PopupListItemData())
	{
	}

	PopupMenuListener *listener;
	ui::Widget *anchor;
	int32_t value;
	vector<PopupListItemData> items;
};

static void OnPopupItemBind(ui::Widget *item, int32_t index, void *userdata)
{
	PopupMenuContext *context = static_cast<PopupMenuContext *>(userdata);

	if (context != NULL)
		context->listener->OnMenuItemBind(context->anchor, item, index,
						  &context->items[index]);
}

static void OnPopupItemSelect(int32_t index, const PopupListItemData *item, void *userdata)
{
	PopupMenuContext *context = static_cast<PopupMenuContext *>(userdata);

	if (context != NULL) {
		if (item != NULL)
			context->value = item->userValue;
		context->listener->OnMenuItemSelect(context->anchor, index, item);
	}
}

static void OnPopupClose(int32_t index, void *userdata)
{
	PopupMenuContext *context = static_cast<PopupMenuContext *>(userdata);

	if (context == NULL)
		return;

	PsnMailPlugin::GetInstance()->m_viewStack->UnlockInput();
	intrusive_ptr<MailView> view = PsnMailPlugin::GetInstance()->m_viewStack->m_currentView;
	view->ResumeInput();
	view = intrusive_ptr<MailView>(NULL);
	context->listener->OnMenuClose(context->anchor, index, context->value);
	delete context;
}

void OpenPopupMenu(PopupMenuListener *listener, ui::Widget *anchor,
		   const vector<PopupListItemData> &items, int32_t style, const wstring &title,
		   int32_t selectedIndex, float anchorRadius, uint32_t dirMask)
{
	intrusive_ptr<MailView> view = PsnMailPlugin::GetInstance()->m_viewStack->m_currentView;
	PopupMenuContext *context = new PopupMenuContext;

	if (context == NULL)
		return;

	context->listener = listener;
	context->anchor = anchor;
	vector<PopupListItemData>(items).swap(context->items);

	PopupListViewConfig cfg;
	cfg.plugin = PsnMailPlugin::GetInstance()->m_plugin;
	switch (style) {
	case 0:
		cfg.leftPad = 80.0f;
		cfg.rightPad = 32.0f;
		cfg.minSize = math::v4(760.0f, 440.0f, 0.0f, 0.0f);
		cfg.maxSize = math::v4(760.0f, 440.0f, 0.0f, 0.0f);
		cfg.titleText = title;
		cfg.leftPad = 0.0f;
		cfg.rightPad = 0.0f;
		break;
	case 1:
		cfg.style = style;
		cfg.leftPad = 70.0f;
		cfg.rightPad = 70.0f;
		cfg.minSize = math::v4(300.0f, 0.0f, 0.0f, 0.0f);
		cfg.maxSize = math::v4(800.0f, 0.0f, 0.0f, 0.0f);
		break;
	default:
		cfg.style = 3;
		cfg.checkMarkSide = 0;
		cfg.leftPad = 20.0f;
		cfg.rightPad = 20.0f;
		cfg.anchorRadius = anchorRadius;
		cfg.dirMask = dirMask;
		cfg.minSize.set_x(200.0f);
		cfg.anchorWidget = anchor;
		cfg.maxSize.set_x(760.0f);
		break;
	}
	cfg.initialSelectIndex = selectedIndex;
	vector<PopupListItemData>(items).swap(cfg.items);
	PopupListViewSetSelectCallback(&cfg, OnPopupItemSelect, context);
	PopupListViewSetCloseCallback(&cfg, OnPopupClose, context);
	PopupListViewSetBindCallback(&cfg, OnPopupItemBind, context);

	view->PauseInput();
	if (PopupListViewOpen(cfg, 0, 0) == 0)
		PsnMailPlugin::GetInstance()->m_viewStack->LockInput();
	else
		view->ResumeInput();
}

int32_t SetProgressBarValue(ui::Widget *root, const IDParam &id, int32_t value, bool anim,
			    ui::ProgressBar::BarId bar)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::ProgressBar::TypeName()))
			return static_cast<ui::ProgressBar *>(widget)->SetValue(value, anim, bar);
	}
	return 0;
}

int32_t GetTextLength(ui::Widget *root, const IDParam &id, uint32_t &length)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Text::TypeName()))
			return static_cast<ui::Text *>(widget)->GetLength(length);
	}
	return 0;
}

int32_t BeginTextEdit(ui::Widget *root, const IDParam &id)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::TextBox::TypeName()))
			return static_cast<ui::TextBox *>(widget)->BeginEdit();
	}
	return 0;
}

bool IsTextEditing(ui::Widget *root, const IDParam &id)
{
	if (root == NULL)
		return false;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::TextBox::TypeName()))
		return static_cast<ui::TextBox *>(widget)->IsEditing();
	return false;
}

void EndTextEdit(ui::Widget *root, const IDParam &id)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::TextBox::TypeName())) {
			ui::TextBox *textBox = static_cast<ui::TextBox *>(widget);
			if (textBox->IsEditing())
				textBox->EndEdit();
		}
	}
}

ui::ListItem *FindParentListItem(ui::Widget *widget)
{
	if (widget == NULL)
		return NULL;

	for (ui::Widget *parent = widget->m_parent; parent != NULL; parent = parent->m_parent) {
		if (parent->IsInherit(ui::ListItem::TypeName()))
			return static_cast<ui::ListItem *>(parent);
	}
	return NULL;
}

void StartBusyIndicator(ui::Widget *root, const IDParam &id)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::BusyIndicator::TypeName()))
			static_cast<ui::BusyIndicator *>(widget)->Start();
	}
}

void StopBusyIndicator(ui::Widget *root, const IDParam &id)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::BusyIndicator::TypeName()))
			static_cast<ui::BusyIndicator *>(widget)->Stop();
	}
}

/* The plane turns once a second while its button is taken away */
void StartUpdateIndicator(ui::Widget *root, const IDParam &planeId, const IDParam &buttonId)
{
	if (root == NULL)
		return;

	ui::Widget *plane = root->FindChild(planeId, 0);
	if (plane != NULL && plane->IsInherit(ui::Plane::TypeName())) {
		Timer *timer = new Timer(1000.0f);
		if (timer == NULL)
			return;
		plane->SetRot(math::v4(0.0f, 0.0f, -6.2831855f, 0.0f), 0, timer,
			      ui::Widget::ANIM_OPTION_LOOP | ui::Widget::ANIM_ROT, 0, 0.0f, NULL,
			      NULL);
	}

	ui::Widget *button = root->FindChild(buttonId, 0);
	if (button != NULL && button->IsInherit(ui::Button::TypeName())) {
		button->m_not_hit_target = true;
		button->ReleaseFocus();
		ScePafWidget_F1176ACC(button, transition::Type_Reset, 0.0f, NULL, NULL);
	}
}

void StopUpdateIndicator(ui::Widget *root, const IDParam &planeId, const IDParam &buttonId)
{
	if (root == NULL)
		return;

	ui::Widget *plane = root->FindChild(planeId, 0);
	if (plane != NULL && plane->IsInherit(ui::Plane::TypeName()))
		plane->SetRot(math::v4(0.0f, 0.0f, -6.2831855f, 0.0f), 0, NULL,
			      ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);

	ui::Widget *button = root->FindChild(buttonId, 0);
	if (button != NULL && button->IsInherit(ui::Button::TypeName())) {
		ScePafWidget_44B22ACA(button, transition::Type_Reset, 0.0f, NULL, NULL);
		button->m_not_hit_target = false;
	}
}

int32_t SetWidgetInterval(ui::Widget *root, const IDParam &id, int32_t timerId, float interval,
			  ui::HandlerCB func, void *data)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget == NULL || !widget->IsInherit(ui::Widget::TypeName()))
		return MAIL_ERROR_GENERIC;
	return widget->SetTimerListener(ui::Handler::CB_INTERVAL | (timerId & 0xFFFF), interval,
					new ui::EventCBListener(func, data));
}

int32_t KillWidgetInterval(ui::Widget *root, const IDParam &id, int32_t timerId)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget == NULL || !widget->IsInherit(ui::Widget::TypeName()))
		return MAIL_ERROR_GENERIC;
	return widget->KillIntervalEvent(timerId);
}

graph::DrawObj *GetWidgetDrawObj(ui::Widget *root, const IDParam &id, int32_t obj)
{
	if (root == NULL)
		return NULL;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->GetDrawObj(obj);
	return NULL;
}

void AddToExclusiveList(ui::Widget *root, const IDParam &boxId, const IDParam &id)
{
	if (root != NULL) {
		ui::Widget *box = root->FindChild(boxId, 0);
		if (box != NULL && box->IsInherit(ui::Box::TypeName())) {
			ui::Widget *widget = root->FindChild(id, 0);
			if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
				static_cast<ui::Box *>(box)->AddToExclusiveList(widget);
		}
	}
}

void DeleteFromExclusiveList(ui::Widget *root, const IDParam &boxId, const IDParam &id)
{
	if (root != NULL) {
		ui::Widget *box = root->FindChild(boxId, 0);
		if (box != NULL && box->IsInherit(ui::Box::TypeName())) {
			ui::Widget *widget = root->FindChild(id, 0);
			if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
				static_cast<ui::Box *>(box)->DeleteFromExclusiveList(widget);
		}
	}
}

void DestroyChildWidget(ui::Widget *root, const IDParam &id)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
			widget->DestroyWidget();
	}
}

void AddWidgetEventListener(ui::Widget *root, const IDParam &id, int32_t type,
			    ui::EventListener *listener)
{
	if (root != NULL && listener != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
			widget->AddEventListener(type, listener, true);
	}
}

void SetCheckBoxState(ui::Widget *root, const IDParam &id, bool on, float time, bool anim)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::CheckBox::TypeName()))
			static_cast<ui::CheckBox *>(widget)->SetCheck(on, time, anim);
	}
}

void ShowWidget(ui::Widget *root, const IDParam &id, bool enable, float time, float delay)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && enable) {
			if (time > 0.0f || delay > 0.0f)
				widget->Show(transition::Type_Reset, new Timer(time), NULL, delay);
			else
				widget->Show(transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}
}

void HideWidget(ui::Widget *root, const IDParam &id, bool enable, float time, float delay)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && enable) {
			if (time > 0.0f || delay > 0.0f)
				widget->Hide(transition::Type_Reset, new Timer(time), NULL, delay);
			else
				widget->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}
}

void SetWidgetVisible(ui::Widget *root, const IDParam &id, bool visible, float time, float delay)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL) {
			if (visible) {
				if (time > 0.0f || delay > 0.0f)
					widget->Show(transition::Type_Reset, new Timer(time), NULL,
						     delay);
				else
					widget->Show(transition::Type_Reset, NULL, NULL, 0.0f);
			} else {
				if (time > 0.0f || delay > 0.0f)
					widget->Hide(transition::Type_Reset, new Timer(time), NULL,
						     delay);
				else
					widget->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
			}
		}
	}
}

void EnableButton(ui::Widget *root, const IDParam &id, bool enable)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Button::TypeName())) {
			ui::Button *button = static_cast<ui::Button *>(widget);
			if (button->IsButtonEnabled() != enable) {
				if (enable)
					button->Enable(false);
				else
					button->Disable(false);
			}
		}
	}
}

void EnableButtonEvent(ui::Widget *root, const IDParam &id, bool enable, uint32_t mask)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Button::TypeName())) {
			if (enable)
				widget->EnableEvent(mask);
			else
				widget->DisableEvent(mask);
		}
	}
}

void SetWidgetText(ui::Widget *root, const IDParam &id, const string &text)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Text::TypeName())) {
			widget->SetString(Utf8ToWString(text));
		}
	}
}

void SetWidgetText(ui::Widget *root, const IDParam &id, const wstring &text)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Text::TypeName()))
			widget->SetString(text);
	}
}

void SetButtonText(ui::Widget *root, const IDParam &id, const wstring &text)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Button::TypeName()))
			widget->SetString(text);
	}
}

static inline graph::TextObj *GetWidgetTextObj(ui::Widget *widget, int32_t obj)
{
	graph::DrawObj *drawObj = widget->GetDrawObj(obj);

	if (drawObj != NULL && drawObj->IsInherit(graph::TextObj::DrawObjType()))
		return static_cast<graph::TextObj *>(drawObj);
	return NULL;
}

/* The point is the only style attribute ever set through these, whatever attr says */
void SetWidgetTextPoint(ui::Widget *root, const IDParam &id, const wstring &text,
			graph::TextStyleAttribute, uint32_t index, uint32_t length, float point)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Widget::TypeName())) {
			graph::TextObj *textObj;

			widget->SetString(text);
			if (ui::Button::TypeName() == widget->GetTypeName())
				textObj = GetWidgetTextObj(widget, 1);
			else if (ui::Text::TypeName() == widget->GetTypeName())
				textObj = GetWidgetTextObj(widget, 0);
			else
				return;
			if (textObj != NULL)
				textObj->SetStyleAttribute(graph::TextStyleAttribute_Point, index,
							   length, point);
		}
	}
}

void SetWidgetTextPoint(ui::Widget *root, const IDParam &id, graph::TextStyleAttribute,
			uint32_t index, uint32_t length, float point)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Widget::TypeName())) {
			graph::TextObj *textObj;

			if (ui::Button::TypeName() == widget->GetTypeName())
				textObj = GetWidgetTextObj(widget, 1);
			else if (ui::Text::TypeName() == widget->GetTypeName())
				textObj = GetWidgetTextObj(widget, 0);
			else
				return;
			if (textObj != NULL)
				textObj->SetStyleAttribute(graph::TextStyleAttribute_Point, index,
							   length, point);
		}
	}
}

void SetWidgetColor(ui::Widget *root, const IDParam &id, const math::v4 &color)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
			widget->SetColor(color);
	}
}

void SetWidgetMetaAlpha(ui::Widget *root, const IDParam &id, float alpha, Timer *timer,
			int32_t animId, int32_t opt, float delay, ui::AnimCB func, void *data)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
			widget->SetMetaAlpha(alpha, timer, animId, opt, delay, func, data);
	}
}

int32_t SetWidgetSize(ui::Widget *root, const IDParam &id, const math::v4 &size, Timer *timer,
		      int32_t animId, int32_t opt, float delay, ui::AnimCB func, void *data)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->SetSize(size, timer, animId, opt, delay, func, data);
	return MAIL_ERROR_GENERIC;
}

int32_t SetWidgetSize(ui::Widget *root, const IDParam &id, float x, float y, float z,
		      Timer *timer, int32_t animId, int32_t opt, float delay, ui::AnimCB func,
		      void *data)
{
	return SetWidgetSize(root, id, math::v4(x, y, z, 0.0f), timer, animId, opt, delay, func,
			     data);
}

math::v4 GetWidgetSize(ui::Widget *root, const IDParam &id, int32_t opt)
{
	if (root == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return *widget->GetSize(opt);
	return math::v4(0.0f, 0.0f, 0.0f, 0.0f);
}

math::v4 GetWidgetWorldPos(ui::Widget *root, const IDParam &id)
{
	if (root == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->GetWorldMatrix().w();
	return math::v4(0.0f, 0.0f, 0.0f, 0.0f);
}

int32_t SetWidgetAdjustX(ui::Widget *root, const IDParam &id, uint32_t adjust)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->SetAdjust(adjust);
	return MAIL_ERROR_GENERIC;
}

int32_t SetWidgetAdjustY(ui::Widget *root, const IDParam &id, uint32_t adjust)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->SetAdjustY(adjust);
	return MAIL_ERROR_GENERIC;
}

int32_t SetWidgetAlignX(ui::Widget *root, const IDParam &id, uint32_t align, Timer *timer)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->SetAlign(align, widget->m_align_y, widget->m_align_z, timer);
	return MAIL_ERROR_GENERIC;
}

int32_t SetWidgetAnchorX(ui::Widget *root, const IDParam &id, uint32_t anchor, Timer *timer)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->SetAnchor(anchor, widget->m_anchor_y, widget->m_anchor_z, timer);
	return MAIL_ERROR_GENERIC;
}

float GetScrollBarBottomMargin(int32_t mode)
{
	float margin = 9.0f;

	if (mode == 2)
		margin = 81.0f;
	else if (mode == 3)
		margin = 17.0f;
	return margin;
}

void SetScrollBarMargin(ui::ScrollViewBase *view, float x, float y, float z)
{
	if (view != NULL) {
		math::v4 margin = view->m_vertical_bar_margin;
		margin.set_x(x);
		margin.set_y(y);
		margin.set_z(z);
		view->SetVerticalBarMargin(margin);
	}
}

int32_t SetWidgetTexture(ui::Widget *root, const IDParam &id,
			 intrusive_ptr<graph::Surface> surface)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	int32_t ret = MAIL_ERROR_GENERIC;
	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL)
		ret = widget->SetTexture(surface, 0, 0);
	return ret;
}

int32_t SetWidgetPos(ui::Widget *widget, const math::v4 &pos, Timer *timer, int32_t animId,
		     int32_t opt, float delay, ui::AnimCB func, void *data)
{
	if (widget == NULL)
		return MAIL_ERROR_GENERIC;
	return widget->SetPos(pos, timer, animId, opt, delay, func, data);
}

int32_t SetWidgetPos(ui::Widget *root, const IDParam &id, const math::v4 &pos, Timer *timer,
		     int32_t animId, int32_t opt, float delay, ui::AnimCB func, void *data)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName()))
		return widget->SetPos(pos, timer, animId, opt, delay, func, data);
	return MAIL_ERROR_GENERIC;
}

int32_t MoveWidget(ui::Widget *root, const IDParam &id, const math::v4 &offset, float time)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Widget *widget = root->FindChild(id, 0);
	if (widget != NULL && widget->IsInherit(ui::Widget::TypeName())) {
		math::v4 pos = widget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f)) + offset;
		return widget->SetPos(pos, new Timer(time));
	}
	return MAIL_ERROR_GENERIC;
}

/* Show the group's title in place of the members' names */
void SetGroupTitleWidget(ui::Widget *plane, intrusive_ptr<GroupInfo> group)
{
	if (plane == NULL)
		return;
	ui::Plane *ellipsis = FindWidget<ui::Plane>(plane, IDParam(rco::plane_ellipsis));
	if (ellipsis == NULL)
		return;

	ui::Widget *box = plane->GetChild(1);
	ui::Widget *avatar = box->GetChild(0);
	if (avatar == NULL)
		return;
	avatar->Hide(transition::Type_Reset, NULL, NULL, 0.0f);

	ui::Text *title = WidgetCast<ui::Text>(box->GetChild(1));
	if (title == NULL)
		return;
	title->SetString(group->m_title);

	ui::Text *onlineId = FindWidget<ui::Text>(plane, IDParam(rco::text_member_onlin_id));
	if (onlineId->m_align_y != 6) {
		onlineId->SetAlign(onlineId->m_align_x, 6, onlineId->m_align_z, NULL);
		onlineId->SetAnchor(onlineId->m_anchor_x, 2, onlineId->m_anchor_z, NULL);

		math::v4 pos = onlineId->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(20.0f);
		pos.set_y(-40.0f);
		onlineId->SetPos(pos);
		scePafWidgetSetFontSize(onlineId, 24.0f, graph::TextStyleAttribute_Point, 0, 0);

		Timer *timer = new Timer(200.0f);
		if (timer != NULL)
			box->SetMetaAlpha(1.0f, timer);
	}
}

/* Lay the members' names out in a row, up to the width of the plane, with an ellipsis for the
   members left out */
void LayoutMemberNames(ui::Widget *plane, uint32_t memberCount, int32_t childCount,
		       uint32_t maxMembers)
{
	if (plane == NULL)
		return;

	ui::Plane *ellipsis = FindWidget<ui::Plane>(plane, IDParam(rco::plane_ellipsis));
	if (ellipsis == NULL)
		return;

	math::v4 pos(0.0f, 0.0f, 0.0f, 0.0f);
	for (int32_t i = 1; i < childCount; ++i) {
		ui::Widget *child = plane->GetChild(i);
		math::v4 childPos = child->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		if (childCount == 2) {
			sce::Vectormath::Simd::floatInVec width =
				plane->GetSize(0)->getImpl().getX();
			width = select(width, sce::Vectormath::Simd::floatInVec(637.0f),
				       plane->GetSize(0)->getImpl().getX() ==
					       sce::Vectormath::Simd::floatInVec(530.0f));
			if ((child->GetSize(0)->getImpl().getX() > width).getAsBool()) {
				ui::Text *text = WidgetCast<ui::Text>(child->GetChild(1));
				if (text == NULL)
					break;
				if (text->m_adjust_x != 0) {
					GetWidgetTextObj(text, 0)->SetLayoutAttribute(
						graph::TextLayoutAttribute_AlignX, 0);
					text->SetAdjust(0);
					break;
				}
				math::v4 size = *text->GetSize(0);
				ui::Box *box = WidgetCast<ui::Box>(child);
				size.getImpl().setX(
					width - child->GetChild(0)->GetSize(0)->getImpl().getX() -
					sce::Vectormath::Simd::floatInVec(box->m_layout_vars.space) -
					sce::Vectormath::Simd::floatInVec(
						box->m_layout_vars.left_margin) -
					sce::Vectormath::Simd::floatInVec(
						box->m_layout_vars.right_margin));
				text->SetSize(size);
			}
		} else if (i > 1) {
			if ((pos.getImpl().getX() + child->GetSize(0)->getImpl().getX() >
			     plane->GetSize(0)->getImpl().getX()).getAsBool()) {
				pos.set_x(pos.extract_x() + 9.0f);
				SetWidgetPos(ellipsis, pos);
				ellipsis->SetMetaAlpha(1.0f, new Timer(200.0f));
				for (; i < childCount; ++i)
					child->SetMetaAlpha(0.0f, new Timer(200.0f));
				return;
			}
			childPos = pos;
			SetWidgetPos(child, childPos);
		}

		if (i == 1) {
			bool isOver = (pos.getImpl().getX() + child->GetSize(0)->getImpl().getX() >
				       plane->GetSize(0)->getImpl().getX()).getAsBool();
			ui::Widget *parent = plane->m_parent;
			if (isOver)
				SetWidgetMetaAlpha(parent, IDParam(rco::group_list_time), 0.0f,
						   new Timer(200.0f));
			else
				SetWidgetMetaAlpha(parent, IDParam(rco::group_list_time), 1.0f,
						   new Timer(200.0f));
		}

		pos.getImpl().setX(childPos.getImpl().getX() +
				   child->GetSize(0)->getImpl().getX());
		Timer *timer = new Timer(200.0f);
		if (timer == NULL)
			break;
		child->SetMetaAlpha(1.0f, timer);

		if (childCount == static_cast<int32_t>(maxMembers) + 1 && i == childCount - 1 &&
		    memberCount > maxMembers) {
			pos.set_x(pos.extract_x() + 9.0f);
			SetWidgetPos(ellipsis, pos);
			ellipsis->SetMetaAlpha(1.0f, new Timer(200.0f));
			return;
		}
	}
	ellipsis->SetMetaAlpha(0.0f);
}

void SetTextWidth(ui::Text *text, float width)
{
	if (text != NULL) {
		math::v4 size = *text->GetSize(0);
		size.set_x(width);
		text->SetSize(size, new Timer(300.0f));
		text->SetMetaAlpha(1.0f, new Timer(300.0f));
	}
}

void SetTitleWidth(ui::Widget *plane, float width)
{
	ui::Plane *ellipsis = FindWidget<ui::Plane>(plane, IDParam(rco::plane_ellipsis));

	if (ellipsis != NULL) {
		ellipsis->SetMetaAlpha(0.0f);

		ui::Widget *box = plane->GetChild(1);
		if (box != NULL) {
			SetTextWidth(WidgetCast<ui::Text>(box->GetChild(1)), width);
			box->SetMetaAlpha(1.0f, new Timer(300.0f));
		}
	}
}

void SaveWidgetLayout(ui::Widget *widget, WidgetLayoutMap &layouts, bool includeSelf)
{
	if (widget == NULL)
		return;

	if (includeSelf) {
		WidgetLayout layout;
		layout.pos = widget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		layout.size = *widget->GetSize(0);
		layouts[IDParam(widget->m_name.GetIDHash())] = layout;
	}

	for (list<ui::Widget *>::iterator it = widget->m_children.begin();
	     it != widget->m_children.end(); ++it) {
		ui::Widget *child = *it;

		if (child != NULL) {
			WidgetLayout layout;
			layout.pos = child->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			layout.size = *child->GetSize(0);
			layouts[IDParam(child->m_name.GetIDHash())] = layout;
		}
		if (static_cast<int32_t>(child->m_children.size()) > 0)
			SaveWidgetLayout(child, layouts, false);
	}
}

void AddButtonListener(ui::Widget *root, ui::EventListener *listener, int32_t type)
{
	if (root == NULL || listener == NULL)
		return;

	for (list<ui::Widget *>::iterator it = root->m_children.begin();
	     it != root->m_children.end(); ++it) {
		ui::Widget *child = *it;

		if (child->IsInherit(ui::Button::TypeName()))
			child->AddEventListener(type, listener, true);
		if (static_cast<int32_t>(child->m_children.size()) > 0)
			AddButtonListener(child, listener, type);
	}
}

void DeleteButtonListener(ui::Widget *root, ui::EventListener *listener, int32_t type)
{
	if (root == NULL)
		return;

	for (list<ui::Widget *>::iterator it = root->m_children.begin();
	     it != root->m_children.end(); ++it) {
		ui::Widget *child = *it;

		if (child->IsInherit(ui::Button::TypeName()))
			child->DeleteEventListener(type, listener);
		if (static_cast<int32_t>(child->m_children.size()) > 0)
			DeleteButtonListener(child, listener, type);
	}
}

void EndAllTextEdits(ui::Widget *root)
{
	if (root == NULL)
		return;

	for (list<ui::Widget *>::iterator it = root->m_children.begin();
	     it != root->m_children.end(); ++it) {
		ui::Widget *child = *it;

		if (child->IsInherit(ui::TextBox::TypeName())) {
			ui::TextBox *textBox = static_cast<ui::TextBox *>(child);
			if (textBox->IsEditing())
				textBox->EndEdit();
		}
		if (static_cast<int32_t>(child->m_children.size()) > 0)
			EndAllTextEdits(child);
	}
}

/* A list of two segments: a header area and the items, laid out as the view needs */
void SetupListView(ui::ListView *list, ui::listview::ItemFactory *factory, const math::v2 &margin,
		   const math::v4 &cellSize, int32_t viewId)
{
	if (list == NULL)
		return;

	list->ScePafWidget_40347A42(true);
	list->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
	list->SetItemFactory(factory);
	list->InsertSegment(0, 2);
	list->SetGenerateMargin(margin);
	list->SetCellSizeDefault(1, cellSize);
	switch (viewId) {
	case 3:
		list->SetSegmentLayoutType(1, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		break;
	case 7:
		list->SetSegmentLayoutType(1, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		list->ScePafWidget_7E9DC5B1(0, math::v2(0.0f, 20.0f));
		list->EnableAnchor(true);
		list->SetHorizontalScrollBar(NULL);
		break;
	case 10:
		list->SetSegmentLayoutType(1, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		break;
	}
}

void SetWidgetInputEnabled(ui::Widget *widget, bool enabled)
{
	if (widget != NULL) {
		uint8_t mode = enabled ? 2 : 3;
		widget->m_hit_find_mode = !enabled;
		widget->m_hit_detect_mode = mode;
		widget->m_hit_detect_b_mode = mode;
	}
}

int32_t OpenTemplate(ui::Widget *parent, const IDParam &id)
{
	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;

	if (plugin == NULL)
		return MAIL_ERROR_GENERIC;
	return plugin->TemplateOpen(parent, id, Plugin::TemplateOpenParam());
}

enum {
	/* a surface pool this full is made room in before another avatar is asked for */
	AVATAR_CACHE_LIMIT = 90,
	MAX_LIST_MEMBERS = 5,
	MAX_HEADER_MEMBERS = 6,
	MAX_GROUP_MEMBERS = 100
};

static void OnAvatarImageFailed(int32_t type, ui::Handler *self, ui::Event *event, void *userdata);

int32_t OpenAvatarHeader(ui::Widget *header)
{
	if (header == NULL)
		return MAIL_ERROR_GENERIC;
	if (OpenTemplate(header, IDParam(rco::template_avatar_header)) != 0)
		return MAIL_ERROR_GENERIC;

	ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
	if (plane == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Plane *ellipsis = FindWidget<ui::Plane>(plane, IDParam(rco::plane_ellipsis));
	if (ellipsis == NULL)
		return MAIL_ERROR_GENERIC;
	ellipsis->SetMetaAlpha(0.0f);
	return 0;
}

int32_t OpenAvatarHeaderButton(ui::Widget *header, intrusive_ptr<GroupInfo> group)
{
	if (header == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
	if (plane == NULL)
		return MAIL_ERROR_GENERIC;
	if (OpenTemplate(plane, IDParam(rco::template_avatar_header_item_button)) != 0)
		return MAIL_ERROR_GENERIC;

	if (!group->IsNormalOrGroup()) {
		ui::Button *button = FindWidget<ui::Button>(plane, IDParam(0x12122FBAu));
		if (button != NULL)
			button->DisableEvent(0x440);
	}
	return 0;
}

/* Whether the header's names are no longer those of the group's members */
bool IsHeaderMembersChanged(ui::Widget *header, intrusive_ptr<GroupInfo> group, int32_t viewId)
{
	if (group.get() == NULL)
		return false;

	vector<intrusive_ptr<Address> > members =
		group->GetDisplayMembers(viewId == 3 ? MAX_LIST_MEMBERS : MAX_HEADER_MEMBERS);
	ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
	if (plane == NULL)
		return false;

	bool changed;
	size_t boxNum = 0;
	for (int32_t i = 0; i < static_cast<int32_t>(plane->m_children.size()); ++i) {
		if (plane->GetChild(i)->GetTypeName() == ui::Box::TypeName())
			++boxNum;
	}
	if (boxNum != members.size()) {
		changed = true;
	} else {
		changed = false;
		for (size_t i = 0; i < members.size(); ++i) {
			ui::Widget *box = plane->GetChild(i + 1);
			intrusive_ptr<Address> member = members[i];
			string onlineId(member->m_onlineId);
			if (!(box->m_name.GetID() == onlineId)) {
				changed = true;
				break;
			}
		}
	}
	return changed;
}

/* The avatar of the account's URL table, or the message's own when the server gives one */
void SetAvatarImage(ui::Widget *widget, int32_t urlId, intrusive_ptr<MessageInfo> msg)
{
	if (fl_dlg::FriendsImageCacheManager::GetCacheManager()->GetCacheCount() >=
	    AVATAR_CACHE_LIMIT)
		fl_dlg::FriendsImageCacheManager::GetCacheManager()->MakeSpaceSurfacePool();

	if (msg.get() != NULL && !msg->HasSystemAvatar1() && urlId == -1)
		return;

	cache::CacheBase::OpenFunc openFunc = AvatarCacheHelper::OpenAvatarUrlCallback;
	string url(PsnMailPlugin::GetInstance()->GetAccount()->GetAvatarUrl(urlId));
	if (msg.get() != NULL && msg->HasSystemAvatar1()) {
		openFunc = AvatarCacheHelper::OpenSystemAvatarIconCallback;
		url = msg->m_key + "_1";
	}
	if (url.size() == 0)
		return;

	intrusive_ptr<cache::CacheImageInterface> image;
	cache::CacheImage::Option option;
	option.auto_delete = true;
	option.retry = true;
	option.retry_count = 1;
	option.reserved = true;
	option.read_size = 0;
	option.read_offset = 0;
	option.max_size_kb = 0;
	option.open_func = openFunc;
	option.open_userdata = reinterpret_cast<void *>(1);
	option.sub_rect = image::ImageRect(image::ImagePoint(0, 0), image::ImageExtent(0, 0));
	option.scale = image::ImageExtent(64, 64);
	option.resize_type = image::ImageResizeType_Linear;
	option.direct_load = false;
	option.image_order = ImageOrder_NONE;
	option.image_order_param = 0;
	option.check_image = NULL;
	option.check_image_userdata = NULL;
	option.surface_flag = false;

	int32_t ret = fl_dlg::FriendsImageCacheManager::GetInstance()->CreateCache(url, image,
										   &option);
	widget->SetEventCallback(ui::Handler::CB_STATE_READY_CACHEIMAGE + 1, OnAvatarImageFailed);
	if (ret != 0)
		return;
	widget->SetDrawObjMaskBit(&image, 0, 0);
}

/* Make the header's boxes anew, one for each member shown */
int32_t SetHeaderMembers(ui::Widget *header, intrusive_ptr<GroupInfo> group, int32_t viewId)
{
	if (header == NULL)
		return MAIL_ERROR_GENERIC;
	if (group.get() == NULL)
		return MAIL_ERROR_GENERIC;

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	size_t maxNum = MAX_HEADER_MEMBERS;
	IDParam templateId(rco::template_avatar_header_item);
	if (viewId == 3) {
		maxNum = MAX_LIST_MEMBERS;
		if (group->IsNamedLocalSpecialGroup() || group->IsSystemGroup())
			templateId.SetIDHash(0xEF8796C2u);
		else
			templateId.SetIDHash(rco::template_avatar_item);
	} else if (group->m_title.size() != 0) {
		templateId.SetIDHash(0x6163F2ABu);
	}

	ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
	if (plane == NULL)
		return MAIL_ERROR_GENERIC;

	plane->m_user_data[0] = reinterpret_cast<void *>(templateId.GetIDHash());
	if (!IsHeaderMembersChanged(header, group, viewId))
		return 0;

	for (int32_t i = 0; i < static_cast<int32_t>(plane->m_children.size()); ++i) {
		ui::Widget *child = plane->GetChild(i);
		if (child != NULL && child->GetTypeName() == ui::Box::TypeName())
			child->DestroyWidget();
	}

	vector<intrusive_ptr<Address> > members = group->GetDisplayMembers(maxNum);
	size_t memberNum = members.size();
	for (size_t i = 0; i < memberNum && i < maxNum; ++i) {
		intrusive_ptr<Address> member = members[i];
		string onlineId(member->m_onlineId);
		wstring name;

		Utf8ToUtf16(onlineId, &name, 0);
		if (OpenTemplate(plane, templateId) != 0)
			return MAIL_ERROR_GENERIC;

		ui::Widget *box = plane->FindChild(IDParam(rco::box_member), 0);
		if (box == NULL)
			return MAIL_ERROR_GENERIC;
		box->SetName(IDParam(onlineId));
		box->m_user_data[0] = reinterpret_cast<void *>(viewId);

		ui::Text *label = FindWidget<ui::Text>(box, IDParam(rco::text_member_onlin_id));
		if (label == NULL)
			return MAIL_ERROR_GENERIC;
		if (group->IsNormalOrGroup()) {
			label->SetString(name);
		} else {
			string title = group->GetSpecialGroupTitleUtf8();
			wstring wideTitle;

			Utf8ToUtf16(title, &wideTitle, 0);
			label->SetString(wideTitle);
		}

		ui::Plane *avatar = FindWidget<ui::Plane>(box, IDParam(rco::plane_member_avatar_icon));
		if (avatar == NULL)
			return MAIL_ERROR_GENERIC;

		if (viewId == 3) {
			if (group->IsNormalOrGroup()) {
				member->SetAvatarWidget(avatar, group);
			} else if (group->IsLocalSpecialGroup()) {
				SetGroupIconTexture(avatar, group);
				SetAvatarImage(avatar, group->m_groupImageId,
					       intrusive_ptr<MessageInfo>(NULL));
			} else if (group->IsSystemGroup()) {
				SetGroupIconTexture(avatar, group);
				intrusive_ptr<MessageInfo> latest = PsnMailPlugin::GetInstance()
									    ->GetAccount()
									    ->m_systemLatestMessage;
				SetAvatarImage(avatar, group->m_groupImageId, latest);
			} else {
				avatar->DestroyWidget();
				box->SetPos(math::v4(11.0f, 0.0f, 0.0f, 0.0f));
			}
		} else if (group->IsSystemGroup()) {
			avatar->SetTexture(plugin->GetTexture(IDParam(0xE96E6DB7u)));
			avatar->SetSize(math::v4(42.0f, 19.0f, 0.0f, 0.0f));
		} else if (group->IsLocalSpecialGroup()) {
			avatar->SetTexture(plugin->GetTexture(IDParam(0x4BE8013Eu)));
			avatar->SetSize(math::v4(44.0f, 27.0f, 0.0f, 0.0f));
		} else if (group->IsInvitationGroup()) {
			avatar->SetTexture(plugin->GetTexture(IDParam(0x73FF28D8u)));
			avatar->SetSize(math::v4(43.0f, 30.0f, 0.0f, 0.0f));
		} else if (group->IsGameDataGroup()) {
			avatar->SetTexture(plugin->GetTexture(IDParam(0xFFB4E82Cu)));
			avatar->SetSize(math::v4(44.0f, 34.0f, 0.0f, 0.0f));
		} else {
			member->SetAvatarWidget(avatar, group);
		}
		box->SetMetaAlpha(0.0f);
	}
	return 0;
}

ui::Widget *CreateGroupHeader(intrusive_ptr<GroupInfo> group, int32_t viewId,
			      ui::EventListener *listener)
{
	intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	char name[0x80];

	sce_paf_snprintf(name, sizeof(name), "GmPageHeader_%d", viewId);
	ui::Widget *header = view->OpenFloatingHeader(IDParam(rco::template_mail_floating_header),
						      IDParam(rco::mail_floating_header), name);
	if (header == NULL)
		return NULL;
	if (OpenAvatarHeader(header) != 0)
		return NULL;
	if (SetHeaderMembers(header, group, viewId) != 0)
		return NULL;
	if (OpenAvatarHeaderButton(header, group) != 0)
		return NULL;

	ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
	if (plane == NULL)
		return NULL;
	plane->AddEventListener(EVENT_MEMBER_LAYOUT, listener, true);
	view->RegisterHeader(viewId, header, plane, group->IsNormalOrGroup());
	view->SetMemberCount(group->GetMemberIdCount());
	return header;
}

void UpdateGroupHeader(intrusive_ptr<GroupInfo> group, int32_t viewId, ui::Widget *&header,
		       ui::EventListener *listener)
{
	if (group.get() == NULL)
		return;

	bool isTitleChanged = false;
	if (group->IsNormalOrGroup()) {
		wstring text;
		ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
		ui::Widget *box = plane->GetChild(1);
		if (box == NULL)
			return;
		ui::Widget *label = box->GetChild(1);
		if (label == NULL || !label->IsInherit(ui::Text::TypeName()))
			return;
		label->GetString(text);
		if (reinterpret_cast<uint32_t>(plane->m_user_data[0]) == 0x6163F2ABu ||
		    group->m_title.size() != 0) {
			if (!(text == group->m_title))
				isTitleChanged = true;
		}
	}

	if (group->IsNormalOrGroup()) {
		vector<string> memberIds(group->GetMemberIds());
		int32_t memberNum = memberIds.size();
		for (int32_t i = MAX_LIST_MEMBERS; i < MAX_GROUP_MEMBERS && i < memberNum; ++i)
			group->AddMember(CreateAddressFromString(memberIds[i]));
	}

	if (isTitleChanged || IsHeaderMembersChanged(header, group, viewId)) {
		if (header != NULL)
			header->DestroyWidget();
		header = CreateGroupHeader(group, viewId, listener);
		AddButtonListener(header, listener, ui::ButtonBase::CB_BTN_DECIDE);
	} else {
		intrusive_ptr<HeaderFooterView> view =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		view->SetMemberCount(group->GetMemberIdCount());
	}
}

int32_t UpdateMemberAvatar(ui::Widget *plane, intrusive_ptr<Address> member,
			   intrusive_ptr<GroupInfo> group)
{
	if (plane == NULL)
		return MAIL_ERROR_GENERIC;
	if (member.get() == NULL)
		return MAIL_ERROR_GENERIC;

	string onlineId(member->m_onlineId);
	ui::Widget *box = plane->FindChild(IDParam(onlineId), 0);
	if (box == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Plane *avatar = FindWidget<ui::Plane>(box, IDParam(rco::plane_member_avatar_icon));
	if (avatar == NULL)
		return MAIL_ERROR_GENERIC;

	if (group->IsNormalOrGroup()) {
		member->SetAvatarWidget(avatar, group);
	} else if (reinterpret_cast<int32_t>(box->m_user_data[0]) == 3) {
		if (group->IsLocalSpecialGroup()) {
			SetGroupIconTexture(avatar, group);
			SetAvatarImage(avatar, group->m_groupImageId, intrusive_ptr<MessageInfo>(NULL));
		} else if (group->IsSystemGroup()) {
			SetGroupIconTexture(avatar, group);
			intrusive_ptr<MessageInfo> latest = PsnMailPlugin::GetInstance()
								    ->GetAccount()
								    ->m_systemLatestMessage;
			SetAvatarImage(avatar, group->m_groupImageId, latest);
		}
	} else {
		return MAIL_ERROR_GENERIC;
	}
	return 0;
}

int32_t UpdateHeaderAvatars(ui::Widget *header, intrusive_ptr<GroupInfo> group)
{
	if (header == NULL)
		return MAIL_ERROR_GENERIC;
	if (group.get() == NULL)
		return MAIL_ERROR_GENERIC;

	if (group->IsNormalOrGroup()) {
		ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
		if (plane == NULL)
			return MAIL_ERROR_GENERIC;

		vector<intrusive_ptr<Address> > members = group->GetDisplayMembers(MAX_HEADER_MEMBERS);
		size_t memberNum = members.size();
		for (size_t i = 0; i < memberNum; ++i) {
			intrusive_ptr<Address> member = members[i];
			UpdateMemberAvatar(plane, member, group);
		}
	}
	return 0;
}

int32_t UpdateHeaderAvatar(ui::Widget *header, intrusive_ptr<Address> member,
			   intrusive_ptr<GroupInfo> group)
{
	if (header == NULL)
		return MAIL_ERROR_GENERIC;
	if (member.get() == NULL)
		return MAIL_ERROR_GENERIC;

	ui::Plane *plane = FindWidget<ui::Plane>(header, IDParam(rco::plane_member));
	if (plane == NULL)
		return MAIL_ERROR_GENERIC;
	return UpdateMemberAvatar(plane, member, group);
}

bool IsSenderSelectable(intrusive_ptr<MessageInfo> msg, intrusive_ptr<Address> sender)
{
	intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(msg->m_groupId);

	if (group.get() == NULL)
		return false;
	if (group->IsSystemGroup())
		return msg->m_titleId.size() != 0 && !(msg->m_titleId == "NPXS10063");
	if (group->IsLocalSpecialGroup())
		return false;
	return sender->m_avatarState == 2;
}

int32_t UpdateMessageSender(ui::Widget *item, intrusive_ptr<Address> address,
			    intrusive_ptr<MessageInfo> msg)
{
	if (item == NULL)
		return MAIL_ERROR_GENERIC;
	if (address.get() == NULL)
		return MAIL_ERROR_GENERIC;
	if (msg.get() == NULL)
		return MAIL_ERROR_GENERIC;

	if (!msg->IsSpecialInviteKind()) {
		ui::Button *avatar = FindWidget<ui::Button>(item, IDParam(rco::plane_avatar_icon));
		if (avatar != NULL) {
			msg->ApplyAvatarBg(avatar);
			if (IsSenderSelectable(msg, address))
				avatar->EnableEvent(0x440);
		}

		bool isSender = intrusive_ptr<Address>(msg->m_sender)->m_onlineId ==
				address->m_onlineId;
		if (isSender) {
			ui::Widget *balloon =
				FindWidget<ui::Widget>(item, IDParam(rco::speech_balloon_panel));
			if (balloon != NULL) {
				address->LoadAvatarImage(balloon);
				graph::DrawObj *drawObj = balloon->GetDrawObj(0);
				if (drawObj != NULL)
					drawObj->m_color = address->m_color;
			}
		}
	}
	return 0;
}

int32_t SetAddressItem(ui::Widget *item, intrusive_ptr<Address> address, const IDParam &buttonId)
{
	if (item == NULL)
		return MAIL_ERROR_GENERIC;
	if (address.get() == NULL)
		return MAIL_ERROR_GENERIC;

	EnableButtonEvent(item, buttonId, true, 0x440);

	ui::Widget *avatar = FindWidget<ui::Widget>(item, IDParam(rco::plane_avatar_icon));
	if (avatar != NULL)
		address->SetAvatarWidget(avatar, intrusive_ptr<GroupInfo>(NULL));

	ui::Plane *panel = FindWidget<ui::Plane>(item, IDParam(rco::plane_item_panel));
	if (panel != NULL) {
		address->LoadAvatarImage(panel);

		ui::Plane *bg = FindWidget<ui::Plane>(item, IDParam(rco::plane_item_bg));
		if (bg != NULL) {
			bg->SetColor(GetColorVector(address->m_color), new Timer(200.0f));
		}
	}
	return 0;
}

void SetMessageSenderText(ui::Widget *root, const IDParam &id, intrusive_ptr<MessageInfo> msg)
{
	if (root != NULL) {
		intrusive_ptr<Address> sender = msg->m_sender;

		SetWidgetText(root, id, Utf8ToWString(sender->m_onlineId));
	}
}

void SetMessageSubjectText(ui::Widget *root, const IDParam &id, intrusive_ptr<MessageInfo> msg,
			   int32_t maxLines)
{
	if (root != NULL) {
		ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL && widget->IsInherit(ui::Text::TypeName())) {
			if (msg->m_subject.size() != 0) {
				static_cast<ui::Text *>(widget)->SetLayoutAttribute(
					graph::TextLayoutAttribute_MaxLineCount, maxLines);
				widget->SetString(msg->m_subject);
			} else {
				widget->DestroyWidget();
			}
		}
	}
}

void SetMessageBodyText(ui::Widget *root, const IDParam &id, intrusive_ptr<MessageInfo> msg,
			int32_t maxLines)
{
	if (root == NULL)
		return;

	wstring text;
	if ((msg->m_stateFlags & 0x20) != 0) {
		text = text + msg->m_body + L"\n\n" +
		       PsnMailPlugin::GetInstance()->m_plugin->GetString(IDParam(0x415CD0EEu));
		maxLines += 3;
	} else {
		text = msg->m_body;
	}

	/* a text cut at the server's limit may end in the middle of a line break */
	if (text.size() >= 0x1FE && text[text.size() - 1] == L'\n') {
		size_t crlf = text.size() - 2;
		if (text.rfind(L"\r\n", wstring::npos, 2) == crlf) {
			text[text.size() - 2] = L'\0';
			text[text.size() - 1] = L'\0';
		} else {
			text[text.size() - 1] = L'\0';
		}
	}

	ui::Text *label = FindWidget<ui::Text>(root, id);
	if (maxLines > 0)
		label->SetLayoutAttribute(graph::TextLayoutAttribute_MaxLineCount, maxLines);

	intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(msg->m_groupId);
	if (group.get() == NULL)
		return;
	if (group->IsLocalSpecialGroup() || group->IsSystemGroup())
		label->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, false);
	SetWidgetText(root, id, text);
}

void SetMessageDateText(ui::Widget *root, const IDParam &id, intrusive_ptr<MessageInfo> msg)
{
	if (root == NULL)
		return;

	intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(msg->m_groupId);
	if (group.get() == NULL)
		return;

	bool isFull = false;
	if (group->IsLocalSpecialGroup() || group->IsSystemGroup())
		isFull = true;
	SetWidgetText(root, id, FormatRelativeDateTime(msg->m_recvDate, isFull));
}

int32_t OpenHeaderTitle(ui::Widget *header, const IDParam &textId, bool enlarge)
{
	if (header == NULL)
		return MAIL_ERROR_GENERIC;
	if (OpenTemplate(header, IDParam(rco::template_header_title)) != 0)
		return MAIL_ERROR_GENERIC;

	ui::Text *title = FindWidget<ui::Text>(header, IDParam(rco::header_title));
	if (title == NULL)
		return MAIL_ERROR_GENERIC;

	Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;
	if (plugin == NULL)
		return MAIL_ERROR_GENERIC;
	title->SetStyleAttribute(graph::TextStyleAttribute_EnlargeFontSize, 0, 0, enlarge);
	return title->SetString(plugin->GetString(textId));
}

int32_t LaunchAppByTitleId(const string &titleId)
{
	return sceAppMgrLaunchAppByName(0x20000, titleId.c_str(), NULL);
}

/* The balloon points to the sender's avatar, which stands to the right of what is sent and to
   the left of what is received */
void SetupMessageBalloon(ui::Widget *item, intrusive_ptr<MessageInfo> msg, bool isSent,
			 bool hasClip, bool loadPanel)
{
	if (msg->IsSpecialInviteKind())
		return;

	SharedPtr<graph::DrawObj> balloonObj(new ActivityDrawObj);
	if (item != NULL) {
		ui::Widget *balloon = item->FindChild(IDParam(rco::speech_balloon_panel), 0);
		if (balloon != NULL && balloon->IsInherit(ui::CompositeDrawer::TypeName()))
			static_cast<ui::CompositeDrawer *>(balloon)->InsertDrawObj(balloonObj, 0,
										   true);
	}

	ActivityDrawObj *drawObj = static_cast<ActivityDrawObj *>(
		GetWidgetDrawObj(item, IDParam(rco::speech_balloon_panel), 0));
	if (drawObj != NULL) {
		drawObj->SetMode(0);
		drawObj->m_color = msg->GetDisplayColor(false);
		drawObj->SetVariant(1);
	}

	float balloonX = 0.0f;
	float avatarX = GetWidgetSize(item, IDParam(rco::speech_balloon_panel)).extract_x() + 14.0f;
	float clipOffset = 1.0f;
	uint32_t textureId = 0x8CC51018u;
	if (!isSent) {
		balloonX = GetWidgetSize(item, IDParam(rco::plane_avatar_icon)).extract_x() + 14.0f;
		avatarX = 0.0f;
		clipOffset = 2.0f;
		textureId = 0x8A745617u;
	}

	math::v4 avatarPos = GetWidgetPos<ui::Button>(item, IDParam(rco::plane_avatar_icon));
	avatarPos.set_x(avatarX);
	SetWidgetPos(item, IDParam(rco::plane_avatar_icon), avatarPos);

	math::v4 balloonPos =
		GetWidgetPos<ui::CompositeDrawer>(item, IDParam(rco::speech_balloon_panel));
	balloonPos.set_x(balloonX);
	SetWidgetPos(item, IDParam(rco::speech_balloon_panel), balloonPos);

	SetWidgetTexture(item, IDParam(rco::speech_balloon_panel),
			 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(IDParam(textureId)));

	if (hasClip) {
		math::v4 clipPos = GetWidgetPos<ui::Plane>(item, IDParam(rco::mail_list_Email_Clip));
		clipPos.set_x(clipPos.extract_x() - clipOffset);
		clipPos.set_y(clipPos.extract_y() + 1.0f);
		SetWidgetPos(item, IDParam(rco::mail_list_Email_Clip), clipPos);
	}
	if (loadPanel)
		msg->LoadAvatarTexture(item->FindChild(IDParam(rco::speech_balloon_panel), 0));
}

static void OnAvatarImageFailed(int32_t, ui::Handler *self, ui::Event *, void *)
{
	if (self != NULL)
		self->DeleteEventCallback(ui::Handler::CB_STATE_READY_CACHEIMAGE + 1,
					  OnAvatarImageFailed, NULL);
}

/* Leave the icon of the platform that the message's application does not run on out */
void SetPlatformIcons(intrusive_ptr<MessageInfo> msg, ui::Widget *root)
{
	if (msg.get() == NULL)
		return;

	switch (msg->m_messageKind) {
	case 10:
	case 11:
	case 13:
		if (!msg->IsPartyInvitation() && (!msg->IsPs4Supported() || !msg->IsVitaSupported())) {
			if (msg->IsPs4Supported()) {
				DestroyChildWidget(root, IDParam(ID_VITA_ICON));
			} else if (msg->IsVitaSupported()) {
				DestroyChildWidget(root, IDParam(ID_PS4_ICON));
			} else {
				DestroyChildWidget(root, IDParam(ID_PS4_ICON));
				DestroyChildWidget(root, IDParam(ID_VITA_ICON));
			}
		}
		break;
	default:
		DestroyChildWidget(root, IDParam(ID_PS4_ICON));
		DestroyChildWidget(root, IDParam(ID_VITA_ICON));
		break;
	}
}

} /* namespace mail */
