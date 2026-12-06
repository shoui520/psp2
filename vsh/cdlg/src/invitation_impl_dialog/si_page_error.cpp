/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * ErrorOnlyPage (pageId=1, res=0x11CABCA8) - displays fatal error & exits.
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

class ErrorOnlyPage : public PageBase {
public:
	ErrorOnlyPage() : m_errorCode(SCE_OK) {}
	virtual ~ErrorOnlyPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_ERROR_ONLY; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResErrorOnly); }

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		DialogOpenPayload *pl = static_cast<DialogOpenPayload *>(param.Get());
		m_errorCode = (pl != NULL) ? pl->m_errorCode : GetApp()->GetErrorCode();
		ShowErrorAndFinish(m_errorCode);
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;
		if (ev->m_id == EV_ERROR_FINISH_OK) {
			GetApp()->GetEventMgr().PostMainEvent(
				EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_ABORTED, m_errorCode);
		}
	}

private:
	SceInt32 m_errorCode;
};

} /* namespace */

PageBase *CreateErrorOnlyPage()
{
	return new ErrorOnlyPage();
}

} /* namespace si_dlg */
