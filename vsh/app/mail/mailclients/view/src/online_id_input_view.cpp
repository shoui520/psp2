/*
 * OnlineIdInputView (0x810086A0..0x810095A8).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <common/char_encoding.h>
#include <widget/w_plane.h>
#include <widget/w_text_box.h>
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "manager/include/network_mgr.h"
#include "view/include/header_footer_view.h"
#include "view/include/online_id_input_view.h"
#include "view/include/recipient_view.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

static const math::v4 s_caretColor(1.0f, 1.0f, 1.0f, 1.0f);

/* the online ID's label and its text box */
static const uint32_t ID_ONLINE_ID_TEXT = 0xF6778BADu;
static const uint32_t ID_ONLINE_ID_TEXT_BOX = 0x843706DBu;

OnlineIdInputView::OnlineIdInputView() : m_onlineId(L""), m_keepsOnlineId(false)
{
}

OnlineIdInputView::~OnlineIdInputView()
{
}

/* The recipient view takes the online ID once the server knows it */
void OnlineIdInputView::OnRecipientChecked(intrusive_ptr<NetworkRequest> request)
{
	if (request.get() == NULL || (request->m_flags & 2) != 0)
		return;

	int32_t result = request->m_result;
	if (result == 0 || result == MAIL_ERROR_NET_DISCONNECTED) {
		intrusive_ptr<RecipientView> view =
			static_pointer_cast<RecipientView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(RecipientView::VIEW_ID));
		string onlineId;

		Utf16ToUtf8(m_onlineId, &onlineId);
		view->m_newOnlineId = onlineId;
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 4, 0,
								       intrusive_ptr<RefObj>(NULL));
	} else if (result == SCE_NP_COMMUNITY_SERVER_ERROR_NO_SUCH_USER_NPID) {
		intrusive_ptr<ValueBox<vector<string> > > failed(
			static_cast<ValueBox<vector<string> > *>(request->GetObjArg(1).get()));

		if (failed.get() != NULL) {
			vector<string> args;
			args.push_back(failed->m_value[0]);

			ValueBox<vector<string> > *box = new ValueBox<vector<string> >(args);
			if (box != NULL)
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					10, MAIL_ERROR_WRONG_ONLINE_ID, 0, box);
		}
	} else if (result == MAIL_ERROR_BLOCKED_USER) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, MAIL_ERROR_BLOCKED_USER, 0, intrusive_ptr<RefObj>(NULL));
	} else {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(10, result, 0,
								       intrusive_ptr<RefObj>(NULL));
	}
}

int32_t OnlineIdInputView::OnEvent(intrusive_ptr<MailEvent> event)
{
	if (event->m_eventId == 3 && (m_viewFlags & 1) != 0) {
		intrusive_ptr<NetworkRequest> request = static_pointer_cast<NetworkRequest>(event->GetObj());

		if (request.get() != NULL &&
		    request->m_reqType == NetworkRequest::REQ_CHECK_RECIPIENT) {
			OnRecipientChecked(request);
			MailDialogBase::CloseDialogById(0x201);
		}
	}
	return 0;
}

void OnlineIdInputView::CheckRecipient(const string &onlineId)
{
	if (onlineId.size() != 0) {
		if (!IsValidOnlineId(onlineId.c_str())) {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				10, MAIL_ERROR_INVALID_ONLINE_ID, 0, intrusive_ptr<RefObj>(NULL));
		} else {
			ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_wait, 0, 0, 0, 0,
					     false, 0, 100, 0);
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestCheckSingleRecipient(
				onlineId, true);
		}
	}
}

/* Back to the page's middle once the keyboard is gone */
void OnlineIdInputView::SlideDown()
{
	if ((m_viewFlags & 0x100) != 0) {
		m_viewFlags &= ~0x100u;

		uint32_t ids[3] = { ID_ONLINE_ID_TEXT, ID_ONLINE_ID_TEXT_BOX,
				    rco::button_add_member };
		for (int32_t i = 0; i < 3; ++i)
			MoveWidget(m_page, IDParam(ids[i]), math::v4(0.0f, -93.0f, 0.0f, 0.0f),
				   200.0f);
	}
}

/* Up from under the keyboard */
void OnlineIdInputView::SlideUp()
{
	if ((m_viewFlags & 0x100) == 0) {
		m_viewFlags |= 0x100;

		uint32_t ids[3] = { ID_ONLINE_ID_TEXT, ID_ONLINE_ID_TEXT_BOX,
				    rco::button_add_member };
		for (int32_t i = 0; i < 3; ++i)
			MoveWidget(m_page, IDParam(ids[i]), math::v4(0.0f, 93.0f, 0.0f, 0.0f),
				   200.0f);
	}
}

int32_t OnlineIdInputView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	if (type == ui::ButtonBase::CB_BTN_DECIDE) {
		switch (widget->m_name.GetIDHash()) {
		case rco::button_header_close:
			m_keepsOnlineId = true;
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 4, 0, intrusive_ptr<RefObj>(NULL));
			break;
		case rco::button_add_member: {
			CloseAllPopupsOrDispatch();

			string onlineId;
			Utf16ToUtf8(m_onlineId, &onlineId);
			CheckRecipient(onlineId);
			break;
		}
		}
	}

	if (widget->m_name.GetIDHash() == ID_ONLINE_ID_TEXT_BOX) {
		ui::TextBox *textBox = static_cast<ui::TextBox *>(widget);

		switch (type) {
		case ui::TextBox::CB_TEXT_BOX_STRING_CHANGED:
			textBox->GetString(m_onlineId);
			EnableButton(m_page, IDParam(rco::button_add_member),
				     m_onlineId.size() != 0);
			break;
		case ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED: {
			textBox->EndEdit();

			string onlineId;
			Utf16ToUtf8(m_onlineId, &onlineId);
			CheckRecipient(onlineId);
			break;
		}
		case ui::TextBox::CB_TEXT_BOX_EDIT_END:
			SlideDown();
			if (m_onlineId.size() != 0) {
				ui::Button *addButton = FindWidget<ui::Button>(m_page, IDParam(rco::button_add_member));
				addButton->SetFocus(NULL);
			}
			break;
		case ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN:
			SlideUp();
			break;
		}
	}
	return 0;
}

void OnlineIdInputView::ClearOnlineId()
{
	m_onlineId.assign(static_cast<const wchar_t *>(NULL), 0);
}

int32_t OnlineIdInputView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));

	if (base == NULL)
		return 0;
	if (OpenTemplate(base, IDParam(0x456788B3u)) != 0)
		return 0;

	m_page = FindWidget<ui::Plane>(base, IDParam(0xE9768C46u));
	if (m_page == NULL)
		return 0;
	if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
		return 0;

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header == NULL)
		return 0;
	if (OpenHeaderTitle(header, IDParam(rco::msg_online_id), true) != 0)
		return 0;
	if (OpenTemplate(header, IDParam(rco::template_header_close)) != 0)
		return 0;

	ui::TextBox *textBox = FindWidget<ui::TextBox>(m_page, IDParam(ID_ONLINE_ID_TEXT_BOX));
	if (textBox == NULL)
		return 0;

	ui::TextBox::ImeParam param;
	param.type = 1;
	textBox->SetImeParam(param);
	textBox->SetEditMode(true);
	textBox->SetEditAutoTransitionMode(false);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, this, false);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this, true);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END, this, true);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_STRING_CHANGED, this, false);
	textBox->SetCaretColor(s_caretColor);
	textBox->SetMaxLength(16);
	textBox->SetString(m_onlineId);
	textBox->BeginEdit();
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	EnableButton(m_page, IDParam(rco::button_add_member), m_onlineId.size() != 0);
	m_keepsOnlineId = false;

	static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID))->SetCornerButtonsVisible(
		false);
	return 1;
}

int32_t OnlineIdInputView::OnClose(uint32_t)
{
	EndTextEdit(m_page, IDParam(ID_ONLINE_ID_TEXT_BOX));
	if (!m_keepsOnlineId)
		m_onlineId.assign(static_cast<const wchar_t *>(NULL), 0);
	return 1;
}

intrusive_ptr<ViewTransition> OnlineIdInputView::CreateTransition(uint32_t, uint32_t toId)
{
	if (toId == GetViewId())
		return intrusive_ptr<ViewTransition>(new PageSlideInTransition(3));
	return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(3));
}

} /* namespace mail */
