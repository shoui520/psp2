/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * ErrorOnlyPage (Page 1, 0x11CABCA8): standalone modal error screen shown on fatal
 * initialization errors (not signed in, parental control, or invalid mode).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

ErrorOnlyPage::ErrorOnlyPage(SceInt32 errorCode, SceUInt32 msgResId)
	: m_errorCode(errorCode),
	  m_msgResId(msgResId)
{
}

ErrorOnlyPage::~ErrorOnlyPage()
{
}

SceInt32 ErrorOnlyPage::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	if (ev->m_id == EV_ERROR_ONLY_OK) {
		GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_ERROR);
		GetApp()->SetResult(IntrusivePtr<SiInvitationEntry>(),
				    IntrusivePtr<SiSessionEntry>(), m_errorCode, 0, 1);
		GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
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

SceInt32 ErrorOnlyPage::OnActivate(SceInt32 fromPageId, IntrusivePtr<RefObj> param)
{
	(void)fromPageId;
	(void)param;

	OpenPageDefault(GetPageResId());

	paf::Plugin *plugin = GetApp()->GetPlugin();
	const wchar_t *msgText = plugin->GetString(paf::IDParam(m_msgResId));
	paf::wstring body(msgText != NULL ? msgText : L"");

	ErrorDialogCtrl *ctrl = new ErrorDialogCtrl(m_errorCode, body, EV_ERROR_ONLY_OK, 0);
	if (ctrl != NULL) {
		GetApp()->GetDialogMgr()->OpenDialog(IntrusivePtr<DialogCtrlBase>(ctrl),
						     IntrusivePtr<PageBase>(this));
		return 1;
	}

	GetApp()->SetResult(IntrusivePtr<SiInvitationEntry>(),
			    IntrusivePtr<SiSessionEntry>(), m_errorCode, 2, 1);
	GetApp()->GetEventMgr().PostMain(EV_APP_FINISH);
	return 0;
}

SceInt32 ErrorOnlyPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

} /* namespace si_dlg */
