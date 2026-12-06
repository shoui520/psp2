/*
 * MessageListPage (Page 2, 0x30642470): scrollable list of NP messages for
 * SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_LIST, with live diffing, push-notification
 * refresh, per-row avatars/balloons/badges, and transition to MessageDetailPage.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

static const float kSpinnerFullTurnRad = -6.2831855f;

MessageListPage::MessageListPage()
	: m_listView(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_updatedTimeText(NULL)
{
}

MessageListPage::~MessageListPage()
{
}

void MessageListPage::StartSync(bool forceSync)
{
	if (m_pendingEvent)
		return;

	if (m_refreshBtn != NULL)
		m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
	if (m_updatedTimeText != NULL)
		m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);
	if (m_spinnerPlane != NULL) {
		paf::Timer *timer = new paf::Timer();
		if (timer != NULL)
			timer->InitTimer(0.0f, 0, 0, -1, NULL);
		m_spinnerPlane->SetRot(paf::math::v4(0.0f, 0.0f, kSpinnerFullTurnRad, 0.0f),
				       0, timer, 0x10010006, 0, 0.0f, NULL, NULL);
	}
	StartBusySpinner(m_busyHideWidget, m_spinnerPlane, m_refreshBtn);

	msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
		EV_TASK_SYNC, forceSync ? 1 : 0, 0, msg_api::IntrusivePtr<msg_api::RefObj>()));
	m_pendingEvent = req;
	GetApp()->GetEventBus().PostSub(req);
}

inline void MessageListPage::StopBusy()
{
	if (m_spinnerPlane != NULL) {
		m_spinnerPlane->SetRot(paf::math::v4(0.0f, 0.0f, kSpinnerFullTurnRad, 0.0f),
				       0, NULL, 0x10006, 0, 0.0f, NULL, NULL);
	}
	StopBusySpinner(m_busyHideWidget, m_spinnerPlane, m_refreshBtn);
	if (m_updatedTimeText != NULL) {
		paf::wstring ts = FormatCurrentLocalDateTime();
		static_cast<paf::ui::Text *>(m_updatedTimeText)->SetString(ts);
		m_updatedTimeText->Show(0xff, NULL, NULL, 0.0f);
	}
	if (m_refreshBtn != NULL)
		m_refreshBtn->Show(0xff, NULL, NULL, 0.0f);
}

inline void MessageListPage::ApplyListDiff()
{
	NpMessageDialogApp *app = GetApp();
	paf::vector<msg_api::IntrusivePtr<MessageItem> > snapshot;
	app->GetTaskMgr()->GetMessageListSnapshot(snapshot);

	if (m_listView != NULL) {
		m_listView->BlockSync();

		/* Remove old items no longer in snapshot */
		for (SceInt32 i = static_cast<SceInt32>(m_items.size()) - 1; i >= 0; --i) {
			bool keep = false;
			for (SceSize j = 0; j < snapshot.size(); ++j) {
				if (m_items[i].Get() == snapshot[j].Get()) {
					keep = true;
					break;
				}
			}
			if (!keep) {
				m_items.erase(m_items.begin() + i);
				m_listView->DeleteCell(1, i, 1);
			}
		}

		/* Insert new items at matching sorted positions */
		for (SceSize j = 0; j < snapshot.size(); ++j) {
			bool exists = false;
			for (SceSize i = 0; i < m_items.size(); ++i) {
				if (m_items[i].Get() == snapshot[j].Get()) {
					exists = true;
					break;
				}
			}
			if (!exists) {
				SceInt32 insertIdx = static_cast<SceInt32>(j);
				if (insertIdx > static_cast<SceInt32>(m_items.size()))
					insertIdx = static_cast<SceInt32>(m_items.size());
				m_items.insert(m_items.begin() + insertIdx, snapshot[j]);
				m_listView->InsertCell(1, insertIdx, 1);
			}
		}

		m_listView->UnblockSync();

		if (!m_items.empty()) {
			SceInt32 lastIdx = static_cast<SceInt32>(m_items.size()) - 1;
			paf::Timer *timer = new paf::Timer();
			if (timer != NULL)
				timer->InitTimer(0.0f, 0, 0, -1, NULL);
			m_listView->SetFocus(1, lastIdx,
					     paf::ui::ListView::FOCUS_ALIGN_TYPE_NEAR, timer);
		}
	}

	StopBusy();
}

paf::ui::ListItem *MessageListPage::CreateListItem(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	if (param.m_segment != 1 || static_cast<SceSize>(param.m_cell) >= m_items.size())
		return NULL;

	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();
	paf::Plugin::TemplateOpenParam tplParam;

	plugin->TemplateOpen(param.m_parent, paf::IDParam(0x27AD384Au), tplParam);
	paf::ui::Widget *w = param.m_parent->FindChild(paf::IDParam(0x63678FEEu), 0);
	paf::ui::ListItem *item = NULL;
	if (w != NULL && w->IsInherit(paf::ui::ListItem::TypeName()))
		item = static_cast<paf::ui::ListItem *>(w);

	if (item != NULL) {
		char itemName[24];
		sce_paf_memset(itemName, 0, sizeof(itemName));
		sce_paf_snprintf(itemName, sizeof(itemName), "Item%p", item);
		paf::string nameStr(itemName);
		item->m_name.SetID(nameStr);

		msg_api::IntrusivePtr<MessageItem> msg = m_items[param.m_cell];
		msg_api::IntrusivePtr<UserItem> sender = msg->m_sender;

		paf::ui::Widget *rowBtn = item->FindChild(paf::IDParam(0x380EB6DEu), 0);
		if (rowBtn != NULL && rowBtn->IsInherit(paf::ui::Button::TypeName())) {
			rowBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		}

		paf::ui::Widget *senderText = item->FindChild(paf::IDParam(0x069D5500u), 0);
		if (senderText != NULL && senderText->IsInherit(paf::ui::Text::TypeName()) &&
		    sender) {
			static_cast<paf::ui::Text *>(senderText)
				->SetString(sender->GetOnlineIdWide());
		}

		paf::ui::Widget *previewText = item->FindChild(paf::IDParam(0xED05A75Du), 0);
		if (previewText != NULL && previewText->IsInherit(paf::ui::Text::TypeName())) {
			paf::ui::Text *pt = static_cast<paf::ui::Text *>(previewText);
			pt->SetString(msg->m_body);
			paf::math::v4 sz = *pt->GetSize(0);
			sz.set_y(78.0f);
			pt->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			pt->SetAdjust(0, 0, 0);
		}

		paf::ui::Widget *dateText = item->FindChild(paf::IDParam(0x4CFD4F06u), 0);
		if (dateText != NULL && dateText->IsInherit(paf::ui::Text::TypeName())) {
			paf::wstring dt = FormatUtcDateTime(msg->m_recvDate, L"%x %X");
			static_cast<paf::ui::Text *>(dateText)->SetString(dt);
		}

		paf::ui::Widget *balloon = item->FindChild(paf::IDParam(0xFA37F1E4u), 0);
		paf::ui::Widget *avatar = item->FindChild(paf::IDParam(0x8D8581E3u), 0);
		if (avatar != NULL && !avatar->IsInherit(paf::ui::Plane::TypeName()))
			avatar = NULL;

		msg_api::IntrusivePtr<UserItem> selfUser = app->GetTaskMgr()->GetSelfUser();
		bool isSelf = (sender && selfUser && sender.Get() == selfUser.Get());
		if (balloon != NULL && avatar != NULL) {
			paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			paf::math::v4 avatarSize = *avatar->GetSize(0);
			paf::math::v4 balloonSize = *balloon->GetSize(0);
			paf::math::v4 avatarPos = avatar->GetPos(0, NULL, zero);
			paf::math::v4 balloonPos = balloon->GetPos(0, NULL, zero);

			if (isSelf) {
				balloonPos.set_x(0.0f);
				avatarPos.set_x(balloonSize.extract_x() + 14.0f);
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(0x7662DD43u));
				if (tex.get() != NULL)
					balloon->SetTexture(tex, 0, 0);
			} else {
				avatarPos.set_x(0.0f);
				balloonPos.set_x(avatarSize.extract_x() + 14.0f);
			}
			avatar->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE,
				       0, 0.0f, NULL, NULL);
			balloon->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE,
					0, 0.0f, NULL, NULL);
		}

		if (sender)
			sender->ApplyToWidgets(plugin, avatar, balloon, NULL, NULL);

		paf::ui::Widget *badge = item->FindChild(paf::IDParam(0x1E0A1BCEu), 0);
		if (badge != NULL && badge->IsInherit(paf::ui::Plane::TypeName())) {
			SceNpMessageType msgType = app->GetParam().type;
			if (msgType == SCE_NP_MESSAGE_TYPE_STORE_LINK_ATTACHMENT) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(0xEA5419EEu));
				if (tex.get() != NULL)
					badge->SetTexture(tex, 0, 0);
				badge->Show(0xff, NULL, NULL, 0.0f);
			} else if (msgType == SCE_NP_MESSAGE_TYPE_APP_DATA_ATTACHMENT ||
				   msgType == SCE_NP_MESSAGE_TYPE_INVITATION_ATTACHMENT) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					plugin->GetTexture(paf::IDParam(0x1080888Fu));
				if (tex.get() != NULL)
					badge->SetTexture(tex, 0, 0);
				badge->Show(0xff, NULL, NULL, 0.0f);
			} else {
				badge->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
	}

	return item;
}

void MessageListPage::DisposeListItem(paf::ui::listview::ItemFactory::DisposeParam &param)
{
	if (param.m_item == NULL)
		return;
	paf::ui::Widget *rowBtn = param.m_item->FindChild(paf::IDParam(0x380EB6DEu), 0);
	if (rowBtn != NULL && rowBtn->IsInherit(paf::ui::Button::TypeName()))
		rowBtn->DeleteEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this);
}

SceInt32 MessageListPage::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	switch (ev->m_id) {
	case EV_TASK_INIT_DONE:
		if (m_backBtn != NULL)
			static_cast<paf::ui::ButtonBase *>(m_backBtn)->Enable(false);
		break;

	case EV_TASK_SYNC_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			if (ev->m_valueA != 0) {
				StopBusy();
			} else {
				msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
					EV_TASK_GET_LIST, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>()));
				m_pendingEvent = req;
				app->GetEventBus().PostSub(req);
			}
		}
		break;

	case EV_TASK_GET_LIST_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			app->GetEventBus().PostMain(EV_LIST_APPLY_DIFF);
		}
		break;

	case EV_TASK_PUSH_NOTIFY:
		if (!m_pendingEvent)
			StartSync(false);
		break;

	case EV_FATAL_ERROR: {
		const wchar_t *errStr = plugin->GetString(paf::IDParam(0x611188EBu));
		paf::wstring body(errStr != NULL ? errStr : L"");
		msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
			new ErrorDialogCtrl(ev->m_valueA, body, EV_FATAL_ERROR_OK, EV_NONE));
		app->GetDialogMgr()->OpenDialog(ctrl, msg_api::IntrusivePtr<PageBase>(this));
		break;
	}

	case EV_FATAL_ERROR_OK:
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
			       SCE_NP_MESSAGE_DIALOG_USER_ACTION_CANCEL, 0, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
		break;

	case EV_LIST_APPLY_DIFF:
		ApplyListDiff();
		break;

	case EV_NET_FETCH_PROFILE_DONE:
		if (m_listView != NULL) {
			UserItem *target = static_cast<UserItem *>(ev->m_obj.Get());
			SceUInt32 genCount = m_listView->GetGeneratedNum();
			for (SceUInt32 i = 0; i < genCount; ++i) {
				paf::ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
				if (pos.m_segment != 1)
					continue;
				paf::ui::ListItem *item =
					m_listView->GetListItem(pos.m_segment, pos.m_cell);
				if (item != NULL &&
				    static_cast<SceSize>(item->GetCellIndex()) < m_items.size()) {
					msg_api::IntrusivePtr<MessageItem> msg =
						m_items[item->GetCellIndex()];
					if (msg && msg->m_sender &&
					    msg->m_sender.Get() == target) {
						paf::ui::Widget *avatar = item->FindChild(
							paf::IDParam(0x8D8581E3u), 0);
						paf::ui::Widget *balloon = item->FindChild(
							paf::IDParam(0xFA37F1E4u), 0);
						target->ApplyToWidgets(plugin, avatar, balloon,
								       NULL, NULL);
					}
				}
			}
		}
		break;

	default:
		break;
	}

	return 0;
}

void MessageListPage::OnClose()
{
	if (m_listView != NULL)
		m_listView->Clear();
}

SceInt32 MessageListPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

SceInt32 MessageListPage::OnActivate(SceInt32 fromPageId,
				     msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	(void)fromPageId;
	(void)param;
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	if (m_pageWidget == NULL) {
		paf::Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = -1;
		openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
		paf::ui::Widget *scene = plugin->PageOpen(GetPageResId(), openParam);
		m_pageWidget = scene;

		if (scene != NULL) {
			paf::Plugin::TemplateOpenParam tplParam;
			plugin->TemplateOpen(scene, paf::IDParam(0xF5103F60u), tplParam);

			paf::ui::Widget *root = scene->FindChild(paf::IDParam(0xB797BF44u), 0);
			if (root != NULL) {
				paf::ui::Widget *lv =
					root->FindChild(paf::IDParam(0x0F6497C9u), 0);
				if (lv != NULL && lv->IsInherit(paf::ui::ListView::TypeName())) {
					m_listView = static_cast<paf::ui::ListView *>(lv);
					paf::math::v4 clearColor(0.0f, 0.0f, 0.0f, 0.0f);
					m_listView->SetColor(clearColor, NULL, 0x10001, 0, 0.0f,
							     NULL, NULL);
					m_listView->SetScrollType(
						paf::ui::ListView::SCROLL_TYPE_VERTICAL);
					m_listView->SetItemFactory(new ListFactory(this));
					m_listView->ScePafWidget_40347A42(true);
					m_listView->InsertSegment(0, 2);
					paf::math::v4 cellSize(0.0f, 136.0f, 0.0f, 0.0f);
					m_listView->SetCellSizeDefault(1, cellSize);
					m_listView->SetSegmentLayoutType(
						1, paf::ui::ListView::LAYOUT_TYPE_LIST);
					paf::math::v2 segMin(0.0f, 20.0f);
					m_listView->ScePafWidget_7E9DC5B1(0, segMin);
				}
			}

			/* Header */
			plugin->TemplateOpen(scene, paf::IDParam(0x51057E17u), tplParam);
			paf::ui::Widget *hdrPlane = scene->FindChild(paf::IDParam(0xF801F00Eu), 0);
			if (hdrPlane != NULL) {
				plugin->TemplateOpen(hdrPlane, paf::IDParam(0x37DD78B9u), tplParam);

				m_backBtn = hdrPlane->FindChild(paf::IDParam(0x0505EB40u), 0);
				if (m_backBtn != NULL &&
				    m_backBtn->IsInherit(paf::ui::PlaneButton::TypeName())) {
					if (!app->GetTaskMgr()->IsSignedIn())
						static_cast<paf::ui::ButtonBase *>(m_backBtn)
							->Disable(false);
					m_backBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
				}

				m_busyShowWidget =
					hdrPlane->FindChild(paf::IDParam(0xE9FAA7B3u), 0);

				m_refreshBtn = hdrPlane->FindChild(paf::IDParam(0x5A25B92Bu), 0);
				if (m_refreshBtn != NULL &&
				    m_refreshBtn->IsInherit(paf::ui::Button::TypeName())) {
					m_refreshBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
					m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
				}

				m_spinnerPlane = hdrPlane->FindChild(paf::IDParam(0x4DF4C6B3u), 0);
				if (m_spinnerPlane != NULL)
					m_spinnerPlane->Hide(0xff, NULL, NULL, 0.0f);

				paf::ui::Widget *hiddenTitle =
					hdrPlane->FindChild(paf::IDParam(0x22F505E8u), 0);
				if (hiddenTitle != NULL)
					hiddenTitle->Hide(0xff, NULL, NULL, 0.0f);

				m_updatedTimeText =
					hdrPlane->FindChild(paf::IDParam(0x5F63DDFEu), 0);
				if (m_updatedTimeText != NULL)
					m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);

				m_busyHideWidget =
					hdrPlane->FindChild(paf::IDParam(0x5EB2A082u), 0);
				if (m_busyHideWidget != NULL &&
				    m_busyHideWidget->IsInherit(paf::ui::Text::TypeName())) {
					const wchar_t *st =
						plugin->GetString(paf::IDParam(0x5514BA2Du));
					static_cast<paf::ui::Text *>(m_busyHideWidget)
						->SetString(paf::wstring(st != NULL ? st : L""));
					m_busyHideWidget->Hide(0xff, NULL, NULL, 0.0f);
				}
			}
		}
	}

	StartSync(false);
	return 1;
}

int32_t MessageListPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (type != paf::ui::ButtonBase::CB_BTN_DECIDE || self == NULL)
		return 0;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = widget->m_name.m_idhash;
	NpMessageDialogApp *app = GetApp();

	if (hash == 0x5A25B92Bu) {
		StartSync(true);
	} else if (hash == 0x380EB6DEu) {
		paf::ui::Widget *cur = widget;
		while (cur != NULL && !cur->IsInherit(paf::ui::ListItem::TypeName()))
			cur = cur->m_parent;
		if (cur != NULL) {
			SceInt32 cellIdx = static_cast<paf::ui::ListItem *>(cur)->GetCellIndex();
			if (cellIdx >= 0 && static_cast<SceSize>(cellIdx) < m_items.size()) {
				app->GetEventBus().PostMain(
					EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_DETAIL, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(
						m_items[cellIdx].Get()));
			}
		}
	} else if (hash == 0x0505EB40u) {
		if (m_pendingEvent) {
			app->GetEventBus().PostSub(
				EV_TASK_CANCEL, 0,
				reinterpret_cast<SceIntPtr>(m_pendingEvent.Get()));
			m_pendingEvent.Reset();
		}
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
			       SCE_NP_MESSAGE_DIALOG_USER_ACTION_CANCEL, 1, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
	}

	return 0;
}

} /* namespace psm_proxy */
