/*
 * OnlineIdInputPage (Page 7, 0xE9C8176F): text entry page allowing the user
 * to type a PSN Online ID manually, validating format, resolving NP ID,
 * and checking block status before returning the UserItem to AddressListPage.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <timer/timer.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

__attribute__((noinline)) bool ValidateOnlineId(const char *str)
{
	if (str == NULL)
		return false;

	SceInt32 len = static_cast<SceInt32>(sce_paf_strlen(str));
	if (len < 3 || len > 16)
		return false;

	char first = str[0];
	if (!((first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z')))
		return false;

	for (SceInt32 i = 1; i < len; ++i) {
		char c = str[i];
		if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		      (c >= '0' && c <= '9') || c == '_' || c == '-')) {
			return false;
		}
	}
	return true;
}

OnlineIdInputPage::OnlineIdInputPage()
	: m_okBtn(NULL),
	  m_backBtn(NULL),
	  m_labelText(NULL),
	  m_textBox(NULL)
{
}

OnlineIdInputPage::~OnlineIdInputPage()
{
}

inline void OnlineIdInputPage::ShiftInputWidgets(float deltaY)
{
	paf::ui::Widget *widgets[3] = { m_labelText, m_textBox, m_okBtn };
	for (SceInt32 i = 0; i < 3; ++i) {
		if (widgets[i] == NULL)
			continue;
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 pos = widgets[i]->GetPos(0, NULL, zero);
		pos.set_y(pos.extract_y() + deltaY);
		paf::Timer *timer = new paf::Timer();
		if (timer != NULL)
			timer->InitTimer(0.0f, 0, 0, -1, NULL);
		widgets[i]->SetPos(pos, timer, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

SceInt32 OnlineIdInputPage::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	NpMessageDialogApp *app = GetApp();

	switch (ev->m_id) {
	case EV_NET_CHECK_BLOCKED_DONE:
		app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
		if (ev->m_valueA != 0) {
			const wchar_t *msgText =
				app->GetPlugin()->GetString(paf::IDParam(0xB84276B7u));
			paf::wstring body(msgText != NULL ? msgText : L"");
			msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
				new ErrorDialogCtrl(0, body, 0, 0));
			app->GetDialogMgr()->OpenDialog(ctrl, msg_api::IntrusivePtr<PageBase>(this));
		} else {
			app->GetEventBus().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST, 0,
						    ev->m_obj);
		}
		break;

	case EV_NET_LOOKUP_NPIDS_DONE:
		if (ev->m_valueB == 0 && ev->m_obj) {
			UserItemListPayload *list =
				static_cast<UserItemListPayload *>(ev->m_obj.Get());
			if (!list->m_items.empty()) {
				msg_api::IntrusivePtr<UserItem> user = list->m_items[0];
				if (ev->m_valueA != 0) {
					app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
					paf::wstring onlineIdW =
						msg_api::Utf8ToUtf16(user->m_onlineId);
					const wchar_t *fmtText = app->GetPlugin()->GetString(
						paf::IDParam(0x74D14C19u));
					wchar_t fmtBuf[512];
					sce_paf_swprintf(fmtBuf, 512, L"%s\n%s",
							 fmtText != NULL ? fmtText : L"",
							 onlineIdW.c_str());
					paf::wstring msgBody(fmtBuf);
					msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
						new ErrorDialogCtrl(
							static_cast<SceInt32>(ev->m_valueA),
							msgBody, EV_ONLINE_ID_ERROR_OK, 0));
					app->GetDialogMgr()->OpenDialog(
						ctrl, msg_api::IntrusivePtr<PageBase>(this));
				} else {
					app->GetEventBus().PostSub(
						EV_NET_CHECK_BLOCKED, 0, 0,
						msg_api::IntrusivePtr<msg_api::RefObj>(user.Get()));
				}
			}
		}
		break;

	case EV_ONLINE_ID_ERROR_OK:
		if (m_textBox != NULL)
			m_textBox->BeginEdit();
		break;

	default:
		break;
	}
	return 0;
}

int32_t OnlineIdInputPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	if (widget == NULL)
		return 0;

	SceUInt32 widgetHash = widget->m_name.m_idhash;
	NpMessageDialogApp *app = GetApp();

	if (type == paf::ui::ButtonBase::CB_BTN_DECIDE) {
		if (widgetHash == 0x3719F795u) {
			if (m_textBox != NULL && m_textBox->IsEditing())
				m_textBox->EndEdit();

			paf::wstring textW;
			if (m_textBox != NULL)
				m_textBox->GetString(textW);
			paf::string onlineId = msg_api::Utf16ToUtf8(textW);
			msg_api::IntrusivePtr<UserItem> user =
				app->GetTaskMgr()->GetOrCreateUser(onlineId.c_str());

			if (user->HasResolvedNpId()) {
				app->GetEventBus().PostSub(
					EV_NET_CHECK_BLOCKED, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(user.Get()));
				msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
					new MsgDialogCtrl(0x632B6733u,
							  SceCommonGuiDialog_2A68B4A4, 0, 0));
				app->GetDialogMgr()->OpenDialog(
					ctrl, msg_api::IntrusivePtr<PageBase>(this));
			} else if (ValidateOnlineId(user->m_onlineId.c_str())) {
				paf::vector<msg_api::IntrusivePtr<UserItem> > users;
				users.push_back(user);
				msg_api::IntrusivePtr<UserItemListPayload> payload(
					new UserItemListPayload(users));
				app->GetEventBus().PostSub(
					EV_NET_LOOKUP_NPIDS, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
				msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
					new MsgDialogCtrl(0x632B6733u,
							  SceCommonGuiDialog_2A68B4A4, 0, 0));
				app->GetDialogMgr()->OpenDialog(
					ctrl, msg_api::IntrusivePtr<PageBase>(this));
			} else {
				paf::Plugin *plugin = app->GetPlugin();
				const wchar_t *bullet =
					plugin->GetString(paf::IDParam(0xB4953820u));
				const wchar_t *hdr = plugin->GetString(paf::IDParam(0x61E9A49Cu));
				const wchar_t *rule1 = plugin->GetString(paf::IDParam(0xE38ABDC6u));
				const wchar_t *rule2 = plugin->GetString(paf::IDParam(0xF95C5E43u));
				const wchar_t *rule3 = plugin->GetString(paf::IDParam(0x780F5C22u));

				wchar_t fmtBuf[512];
				sce_paf_swprintf(fmtBuf, 512,
						 L"%s\n\n%s%s\n%s%s\n%s%s",
						 hdr != NULL ? hdr : L"",
						 bullet != NULL ? bullet : L"",
						 rule1 != NULL ? rule1 : L"",
						 bullet != NULL ? bullet : L"",
						 rule2 != NULL ? rule2 : L"",
						 bullet != NULL ? bullet : L"",
						 rule3 != NULL ? rule3 : L"");
				paf::wstring msgBody(fmtBuf);

				msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
					new ErrorDialogCtrl(0, msgBody, 0, 0));
				app->GetDialogMgr()->OpenDialog(
					ctrl, msg_api::IntrusivePtr<PageBase>(this));
			}
		} else if (widgetHash == 0x0505EB40u) {
			if (m_textBox != NULL && m_textBox->IsEditing())
				m_textBox->EndEdit();
			app->GetEventBus().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
		}
	}

	if (widgetHash == 0xA705B78Du) {
		if (type == paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED) {
			paf::wstring textW;
			if (m_textBox != NULL)
				m_textBox->GetString(textW);
			if (m_okBtn != NULL) {
				if (!textW.empty())
					m_okBtn->Enable(false);
				else
					m_okBtn->Disable(true);
			}
		} else if (type == paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN) {
			ShiftInputWidgets(93.0f);
		} else if (type == paf::ui::TextBox::CB_TEXT_BOX_EDIT_END) {
			ShiftInputWidgets(-93.0f);
		}
	}
	return 0;
}

void OnlineIdInputPage::OnClose()
{
	if (m_textBox != NULL) {
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this);
		m_textBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END, this);
	}
}

SceInt32 OnlineIdInputPage::OnActivate(SceInt32 fromPageId,
				       msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	(void)fromPageId;
	(void)param;

	paf::Plugin *plugin = GetApp()->GetPlugin();

	if (m_pageWidget == NULL) {
		paf::Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = -1;
		openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
		paf::ui::Widget *scene = plugin->PageOpen(GetPageResId(), openParam);

		paf::Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(scene, paf::IDParam(0xB03C8012u), tplParam);

		paf::ui::Widget *root = scene->FindChild(paf::IDParam(0xF964E292u), 0);
		if (root != NULL && root->IsInherit(paf::ui::Plane::TypeName()))
			m_pageWidget = root;
		if (m_pageWidget == NULL)
			return;

		paf::ui::Widget *label = m_pageWidget->FindChild(paf::IDParam(0x4172A067u), 0);
		if (label != NULL && label->IsInherit(paf::ui::Text::TypeName()))
			m_labelText = static_cast<paf::ui::Text *>(label);

		paf::ui::Widget *tb = m_pageWidget->FindChild(paf::IDParam(0xA705B78Du), 0);
		if (tb != NULL && tb->IsInherit(paf::ui::TextBox::TypeName()))
			m_textBox = static_cast<paf::ui::TextBox *>(tb);

		if (m_textBox != NULL) {
			paf::ui::TextBox::ImeParam imeParam;
			imeParam.type = 1;
			imeParam.filter = reinterpret_cast<int32_t (*)(
				wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
				ScePafWidget_48D5B0D2);
			m_textBox->SetImeParam(imeParam);
			m_textBox->SetEditAutoTransitionMode(false);
			m_textBox->SetEditMode(true);
			m_textBox->SetMaxLength(16);
			m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED,
						    this, true);
			m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN,
						    this, true);
			m_textBox->AddEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END,
						    this, true);
		}

		paf::ui::Widget *ok = m_pageWidget->FindChild(paf::IDParam(0x3719F795u), 0);
		if (ok != NULL && ok->IsInherit(paf::ui::Button::TypeName()))
			m_okBtn = static_cast<paf::ui::Button *>(ok);
		if (m_okBtn != NULL) {
			m_okBtn->Disable(true);
			m_okBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
		}

		plugin->TemplateOpen(m_pageWidget, paf::IDParam(0x51057E17u), tplParam);
		paf::ui::Widget *hdr = m_pageWidget->FindChild(paf::IDParam(0xF801F00Eu), 0);
		if (hdr != NULL && hdr->IsInherit(paf::ui::Plane::TypeName())) {
			paf::ui::Widget *back = hdr->FindChild(paf::IDParam(0x0505EB40u), 0);
			if (back != NULL && back->IsInherit(paf::ui::PlaneButton::TypeName())) {
				m_backBtn = static_cast<paf::ui::PlaneButton *>(back);
				m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
							    this, true);
			}
			paf::ui::Widget *title = hdr->FindChild(paf::IDParam(0xE9FAA7B3u), 0);
			if (title != NULL && title->IsInherit(paf::ui::Text::TypeName())) {
				const wchar_t *str = plugin->GetString(paf::IDParam(0x40010FBFu));
				static_cast<paf::ui::Text *>(title)->SetString(
					paf::wstring(str != NULL ? str : L""));
			}
		}
	}

	if (m_textBox != NULL) {
		m_textBox->SetString(paf::wstring(L""));
		m_textBox->BeginEdit();
	}
	return 1;
}

SceInt32 OnlineIdInputPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace psm_proxy */
