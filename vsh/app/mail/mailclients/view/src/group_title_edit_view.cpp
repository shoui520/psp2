/*
 * GroupTitleEditView (0x81000670..0x810012B0).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <widget/w_plane.h>
#include <widget/w_text_box.h>
#include "controller/include/mail_tasks.h"
#include "manager/include/group_info.h"
#include "view/include/group_title_edit_view.h"
#include "view/include/header_footer_view.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

static const math::v4 s_caretColor(1.0f, 1.0f, 1.0f, 1.0f);

/* the title's label, its text box and the button that takes it */
static const uint32_t ID_TITLE_TEXT = 0xD14DFA22u;
static const uint32_t ID_TITLE_TEXT_BOX = 0x0FC56F05u;
static const uint32_t ID_TITLE_BUTTON = 0x931FFB4Cu;

GroupTitleEditView::GroupTitleEditView() : m_title(L"")
{
}

GroupTitleEditView::~GroupTitleEditView()
{
}

int32_t GroupTitleEditView::OnEvent(intrusive_ptr<MailEvent>)
{
	return 0;
}

/* Back to the page's middle once the keyboard is gone */
void GroupTitleEditView::SlideDown()
{
	if ((m_viewFlags & 0x100) != 0) {
		m_viewFlags &= ~0x100u;

		uint32_t ids[3] = { ID_TITLE_TEXT, ID_TITLE_TEXT_BOX, ID_TITLE_BUTTON };
		for (int32_t i = 0; i < 3; ++i)
			MoveWidget(m_page, IDParam(ids[i]), math::v4(0.0f, -93.0f, 0.0f, 0.0f),
				   200.0f);
	}
}

/* Up from under the keyboard */
void GroupTitleEditView::SlideUp()
{
	if ((m_viewFlags & 0x100) == 0) {
		m_viewFlags |= 0x100;

		uint32_t ids[3] = { ID_TITLE_TEXT, ID_TITLE_TEXT_BOX, ID_TITLE_BUTTON };
		for (int32_t i = 0; i < 3; ++i)
			MoveWidget(m_page, IDParam(ids[i]), math::v4(0.0f, 93.0f, 0.0f, 0.0f),
				   200.0f);
	}
}

int32_t GroupTitleEditView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	if (type == ui::ButtonBase::CB_BTN_DECIDE) {
		switch (widget->m_name.GetIDHash()) {
		case rco::button_header_close:
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 7, 0, intrusive_ptr<RefObj>(NULL));
			break;
		case ID_TITLE_BUTTON: {
			ui::TextBox *textBox =
				FindWidget<ui::TextBox>(m_page, IDParam(ID_TITLE_TEXT_BOX));
			textBox->EndEdit();
			textBox->GetString(m_title);
			CloseAllPopupsOrDispatch();
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 7, 0, intrusive_ptr<RefObj>(NULL));

			/* a title of nothing but spaces is no title */
			int32_t last = m_title.size() - 1;
			for (; last >= 0; --last) {
				if (m_title[last] != L' ' && m_title[last] != 0x3000)
					break;
			}
			if (last < 0)
				m_title = L"";

			if (GetCurrentGroup()->m_groupId == 0)
				GetCurrentGroup()->m_title = wstring(m_title);
			else if (!(m_title == GetCurrentGroup()->m_title))
				ChangeGroupTitleTask::Submit(GetCurrentGroup(), m_title.c_str());
			break;
		}
		}
	}

	if (widget->m_name.GetIDHash() == ID_TITLE_TEXT_BOX) {
		ui::TextBox *textBox = static_cast<ui::TextBox *>(widget);

		switch (type) {
		case ui::TextBox::CB_TEXT_BOX_STRING_CHANGED:
			textBox->GetString(m_title);
			break;
		case ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED:
			textBox->EndEdit();
			break;
		case ui::TextBox::CB_TEXT_BOX_EDIT_END:
			SlideDown();
			FindWidget<ui::Button>(m_page, IDParam(ID_TITLE_BUTTON))->SetFocus(NULL);
			break;
		case ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN:
			SlideUp();
			break;
		}
	}
	return 0;
}

int32_t GroupTitleEditView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));

	if (base == NULL)
		return 0;
	if (OpenTemplate(base, IDParam(0x4738AAB1u)) != 0)
		return 0;

	m_page = FindWidget<ui::Plane>(base, IDParam(0xB78D4B0Cu));
	if (m_page == NULL)
		return 0;
	if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
		return 0;

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header == NULL)
		return 0;
	if (OpenHeaderTitle(header, IDParam(rco::msg_change_title), true) != 0)
		return 0;
	if (OpenTemplate(header, IDParam(rco::template_header_close)) != 0)
		return 0;

	m_title = GetCurrentGroup()->m_title;

	ui::TextBox *textBox = FindWidget<ui::TextBox>(m_page, IDParam(ID_TITLE_TEXT_BOX));
	if (textBox == NULL)
		return 0;

	textBox->SetImeParam(ui::TextBox::ImeParam());
	textBox->SetEditMode(true);
	textBox->SetEditAutoTransitionMode(false);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED, this, false);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this, true);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END, this, true);
	textBox->AddEventListener(ui::TextBox::CB_TEXT_BOX_STRING_CHANGED, this, false);
	textBox->SetCaretColor(s_caretColor);
	textBox->SetMaxLength(32);
	textBox->SetString(m_title);
	textBox->BeginEdit();
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);

	static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID))->SetCornerButtonsVisible(
		false);
	return 1;
}

int32_t GroupTitleEditView::OnClose(uint32_t)
{
	EndTextEdit(m_page, IDParam(ID_TITLE_TEXT_BOX));
	m_title.assign(static_cast<const wchar_t *>(NULL), 0);
	return 1;
}

intrusive_ptr<ViewTransition> GroupTitleEditView::CreateTransition(uint32_t, uint32_t toId)
{
	if (toId == GetViewId())
		return intrusive_ptr<ViewTransition>(new PageSlideInTransition(3));
	return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(3));
}

} /* namespace mail */
