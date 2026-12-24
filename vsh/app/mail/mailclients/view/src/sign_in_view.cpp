/*
 * SignInView (0x810239DA..0x8102422C).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <common/transition.h>
#include <widget/w_plane.h>
#include "common/include/mail_dialogs_ext.h"
#include "view/include/sign_in_view.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;

extern "C" {
/* whether an account is linked to the system, and whether it is signed in (no names found) */
int32_t SceNpManager_B24FC028(int32_t *isLinked);
int32_t SceNpManager_A775A452(void);
}

namespace mail {

SignInView::SignInView()
	: m_scene(NULL)
	, m_panel()
	, m_busyDialogId("NetworkCheck_BusyDialog")
	, m_prevViewId(0)
{
	m_viewFlags |= 0x10000000;
}

SignInView::~SignInView()
{
}

void SignInView::Leave(int32_t eventId)
{
	if (eventId != 0)
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(eventId, 0, 0,
								       intrusive_ptr<RefObj>(NULL));
	if (eventId == 18)
		OnCloseDone();
	else
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(12, GetViewId(), 0,
								       intrusive_ptr<RefObj>(NULL));
}

int32_t SignInView::OnEvent(intrusive_ptr<MailEvent> event)
{
	if (event->m_eventId == 47) {
		if (event->m_valueA == 0) {
			intrusive_ptr<MailDialogBase> dialog =
				PsnMailPlugin::GetInstance()->m_dialogMgr->m_currentDialog;

			if (dialog.get() != NULL && dialog->GetDialogId() == 0x101)
				static_pointer_cast<NetCheckDialog>(dialog)->AbortIfRunning();
			Leave(17);
		} else if (event->m_valueA == 1) {
			m_panel.Open(this, IDParam(rco::template_signin), IDParam(rco::root_signin));
		} else {
			Leave(17);
		}
	}
	return 0;
}

int32_t SignInView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	if (type == ui::ButtonBase::CB_BTN_DECIDE) {
		switch (static_cast<ui::Widget *>(handler)->m_name.GetIDHash()) {
		case rco::button_psn_bound:
			m_panel.Close();
			Leave(18);
			break;
		case rco::button_signin:
			m_panel.Close();
			CloseAllPopupsOrDispatch();
			NetCheckDialog::Show();
			break;
		}
	}
	return 0;
}

int32_t SignInView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	{
		IDParam pageId(0xCC0C7E86u);
		Plugin::PageOpenParam param;

		param.overwrite_draw_priority = 140;
		m_scene = PsnMailPlugin::GetInstance()->m_plugin->PageOpen(pageId, param);
	}
	if (m_scene == NULL)
		return 0;

	ScePafWidget_42C5A4D4(m_scene, 0, 0);
	OpenTemplate(m_scene, IDParam(rco::root_initialize_template));
	m_page = WidgetCast<ui::Plane>(m_scene->GetChild(m_scene->m_children.size() - 1));
	return m_page != NULL ? 1 : 0;
}

void SignInView::Start()
{
	int32_t isLinked;

	if (SceNpManager_B24FC028(&isLinked) != 0)
		return;

	if (isLinked != 0) {
		CloseAllPopupsOrDispatch();
		if (SceNpManager_A775A452() == 0)
			OpenTemplate(m_page, IDParam(rco::root_initialize_template_bg));
		NetCheckDialog::Show();
	} else {
		m_panel.Open(this, IDParam(rco::template_psn_bound), IDParam(rco::root_psn_bound));
	}
}

void SignInView::OnOpenDone()
{
	Start();
}

int32_t SignInView::OnClose(uint32_t)
{
	m_panel.Close();
	return 1;
}

void SignInView::OnCloseDone()
{
	if (m_scene != NULL) {
		PsnMailPlugin::GetInstance()->m_plugin->PageClose(IDParam(0xCC0C7E86u),
								  Plugin::PageCloseParam());
		m_scene = NULL;
		m_page = NULL;
	}
}

intrusive_ptr<ViewTransition> SignInView::CreateTransition(uint32_t fromId, uint32_t toId)
{
	if (toId == GetViewId()) {
		m_prevViewId = fromId;
		return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
	}
	return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
}

} /* namespace mail */
