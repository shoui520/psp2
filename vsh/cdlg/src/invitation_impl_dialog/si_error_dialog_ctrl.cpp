/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * ErrorDialogCtrl (0x81023e60..0x810241e0).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

namespace {

template <typename T>
class MemberDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (T::*CallbackFunc)(SceInt32 value, SceInt32 button);

	MemberDialogHandler(T *obj, CallbackFunc fn)
		: m_obj(obj), m_fn(fn) {}
	virtual ~MemberDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_obj != NULL && m_fn != NULL)
			(m_obj->*m_fn)(value, button);
	}

private:
	T *m_obj;
	CallbackFunc m_fn;
};

} /* anonymous namespace */

ErrorDialogCtrl::ErrorDialogCtrl(SceInt32 errorCode, const paf::wstring &message,
				 SceInt32 okEvent, SceInt32 cancelEvent)
	: m_unusedId(0),
	  m_message(message),
	  m_errorCode(errorCode),
	  m_okEvent(okEvent),
	  m_cancelEvent(cancelEvent)
{
}

ErrorDialogCtrl::~ErrorDialogCtrl()
{
}

SceInt32 ErrorDialogCtrl::GetTypeId()
{
	return DIALOG_TYPE_ERROR;
}

SceInt32 ErrorDialogCtrl::OpenImpl(PageBase *owner)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	m_activeOwner = owner;

	CommonGuiMessageDialogParam param;
	param.type = m_errorCode;
	param.title.format = m_message;
	param.modal = true;
	param.buttonCount = 0;
	param.defaultButton = 0;
	param.cancelButton = 0;

	CommonGuiDialogHandler *handler =
		new MemberDialogHandler<ErrorDialogCtrl>(this, &ErrorDialogCtrl::OnDialogButton);
	return SceCommonGuiDialog_A6422883(plugin, &param, handler, NULL);
}

SceInt32 ErrorDialogCtrl::CloseImpl()
{
	return 0;
}

void ErrorDialogCtrl::OnDialogButton(SceInt32 value, SceInt32 button)
{
	GetApp()->GetEventMgr().PostMain(EV_DIALOG_CLOSE, GetTypeId());

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEvent != EV_NONE)
			GetApp()->GetEventMgr().PostMain(m_cancelEvent, value);
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEvent != EV_NONE)
			GetApp()->GetEventMgr().PostMain(m_okEvent, value);
		break;
	default:
		break;
	}
}

} /* namespace si_dlg */
