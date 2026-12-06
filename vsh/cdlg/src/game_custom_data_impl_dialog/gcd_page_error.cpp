/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * ErrorOnlyPage (pageId=1, res=0x250BFA4F) - fatal error message screen before dialog exit.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId = 0x250BFA4Fu;

class ErrorOnlyPage : public PageBase {
public:
	ErrorOnlyPage() {}
	virtual ~ErrorOnlyPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_ERROR_ONLY; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResId); }

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;

		DialogOpenPayload *src = static_cast<DialogOpenPayload *>(param.Get());
		if (src != NULL) {
			IntrusivePtr<DialogOpenPayload> dlg(new DialogOpenPayload(*src));
			dlg->m_okEventId = EV_ERROR_ONLY_OK;
			dlg->m_cancelEventId = EV_ERROR_ONLY_OK;
			GetApp()->GetDialogMgr()->OpenDialog(dlg);
		} else {
			GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_OK);
		}
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;
		if (ev->m_id == EV_ERROR_ONLY_OK)
			GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_OK);
	}
};

} /* namespace */

PageBase *CreateErrorOnlyPage()
{
	return new ErrorOnlyPage();
}

} /* namespace gcd_dlg */
