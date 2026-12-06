/*
 * ErrorOnlyPage (Page 1, 0xC922E3B3): displays a single error dialog
 * (e.g., not signed in to PSN) and closes the NP message dialog on OK.
 */
#include <stddef.h>
#include <scetypes.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

ErrorOnlyPage::ErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId)
	: m_errorCode(errorCode),
	  m_msgResId(msgResId)
{
}

ErrorOnlyPage::~ErrorOnlyPage()
{
}

SceInt32 ErrorOnlyPage::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_id == EV_ERROR_ONLY_OK) {
		NpMessageDialogApp *app = GetApp();
		app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_ERROR);
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(), 4, 0, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
	}
	return 0;
}

int32_t ErrorOnlyPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;
	return 0;
}

SceInt32 ErrorOnlyPage::OnActivate(SceInt32 fromPageId,
				   msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	(void)fromPageId;
	(void)param;

	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = -1;
	openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
	plugin->PageOpen(GetPageResId(), openParam);

	const wchar_t *msgText = plugin->GetString(paf::IDParam(m_msgResId));
	paf::wstring body(msgText != NULL ? msgText : L"");

	msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
		new ErrorDialogCtrl(m_errorCode, body, EV_ERROR_ONLY_OK, 0));
	app->GetDialogMgr()->OpenDialog(ctrl, msg_api::IntrusivePtr<PageBase>(this));
	return 1;
}

SceInt32 ErrorOnlyPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace psm_proxy */
