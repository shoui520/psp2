/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * ErrorDialogCtrl, MsgDialogCtrl, and DialogManager wrapping SceCommonGuiDialog.
 */
#include <stddef.h>
#include <scetypes.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "gcd_common.h"

namespace gcd_dlg {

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

} /* namespace */

/* --- ErrorDialogCtrl --- */

ErrorDialogCtrl::ErrorDialogCtrl()
	: m_okEventId(EV_NONE),
	  m_cancelEventId(EV_NONE)
{
}

ErrorDialogCtrl::~ErrorDialogCtrl()
{
	Close();
}

void ErrorDialogCtrl::OnDialogCallback(SceInt32 eventId, void *userData)
{
	ErrorDialogCtrl *ctrl = static_cast<ErrorDialogCtrl *>(userData);
	if (ctrl != NULL)
		ctrl->HandleCallback(0, eventId);
}

void ErrorDialogCtrl::HandleCallback(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (GetApp() == NULL)
		return;

	GetApp()->GetEventMgr().PostMainEvent(EV_DIALOG_CLOSE, DIALOG_TYPE_ERROR);

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEventId != EV_NONE)
			GetApp()->GetEventMgr().PostMainEvent(m_cancelEventId, button);
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEventId != EV_NONE)
			GetApp()->GetEventMgr().PostMainEvent(m_okEventId, button);
		break;
	default:
		break;
	}
}

SceInt32 ErrorDialogCtrl::Open(const IntrusivePtr<DialogOpenPayload> &param)
{
	if (param.Get() == NULL || GetApp() == NULL)
		return -1;

	m_okEventId = param->m_okEventId;
	m_cancelEventId = param->m_cancelEventId;

	CommonGuiMessageDialogParam dlgParam;
	dlgParam.type = param->m_errorCode;
	dlgParam.title.format = param->m_message;
	dlgParam.modal = true;
	dlgParam.buttonCount = 0;
	dlgParam.defaultButton = 0;
	dlgParam.cancelButton = 0;

	CommonGuiDialogHandler *handler =
		new MemberDialogHandler<ErrorDialogCtrl>(this, &ErrorDialogCtrl::HandleCallback);
	m_handle = SceCommonGuiDialog_A6422883(GetApp()->GetPlugin(), &dlgParam, handler, NULL);
	return m_handle;
}

void ErrorDialogCtrl::Close()
{
	if (m_handle >= 0) {
		SceCommonGuiDialog_BC311DC0(m_handle);
		m_handle = -1;
	}
}

/* --- MsgDialogCtrl --- */

MsgDialogCtrl::MsgDialogCtrl()
	: m_okEventId(EV_NONE),
	  m_cancelEventId(EV_NONE),
	  m_hasProgress(false),
	  m_hideCancel(false)
{
}

MsgDialogCtrl::~MsgDialogCtrl()
{
	Close();
}

void MsgDialogCtrl::OnDialogCallback(SceInt32 eventId, void *userData)
{
	MsgDialogCtrl *ctrl = static_cast<MsgDialogCtrl *>(userData);
	if (ctrl != NULL)
		ctrl->HandleCallback(0, eventId);
}

void MsgDialogCtrl::HandleCallback(SceInt32 value, SceInt32 button)
{
	(void)value;
	if (GetApp() == NULL)
		return;

	GetApp()->GetEventMgr().PostMainEvent(EV_DIALOG_CLOSE, DIALOG_TYPE_MSG);

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEventId != EV_NONE)
			GetApp()->GetEventMgr().PostMainEvent(m_cancelEventId, button);
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEventId != EV_NONE)
			GetApp()->GetEventMgr().PostMainEvent(m_okEventId, button);
		break;
	default:
		break;
	}
}

SceInt32 MsgDialogCtrl::Open(const IntrusivePtr<DialogOpenPayload> &param)
{
	if (param.Get() == NULL || GetApp() == NULL)
		return -1;

	m_okEventId = param->m_okEventId;
	m_cancelEventId = param->m_cancelEventId;
	m_hasProgress = param->m_hasProgress;
	m_hideCancel = param->m_hideCancel;

	paf::Plugin *plugin = GetApp()->GetPlugin();
	paf::wstring heading;
	paf::wstring body = param->m_message;
	if (body.empty() && param->m_msgResId != 0 && plugin != NULL) {
		const wchar_t *res = plugin->GetString(paf::IDParam(param->m_msgResId));
		if (res != NULL)
			body = res;
	}

	CommonGuiDialogLayout layout = param->m_layout;
	CommonGuiDialogHandler *handler =
		new MemberDialogHandler<MsgDialogCtrl>(this, &MsgDialogCtrl::HandleCallback);

	SceInt32 dialogId = SceCommonGuiDialog_FA31832E(plugin, heading, body, &layout, handler);
	if (dialogId >= 0) {
		m_handle = dialogId;
		if (m_hasProgress) {
			paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_handle, 18);
			if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName())) {
				paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
				bar->SetMaxValue(100.0f);
				bar->SetMinValue(0.0f);
				bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
			}
		}
		if (m_hideCancel)
			SetCancelButtonVisible(false);
	}
	return dialogId;
}

void MsgDialogCtrl::Close()
{
	if (m_handle >= 0) {
		SceCommonGuiDialog_BC311DC0(m_handle);
		m_handle = -1;
	}
}

void MsgDialogCtrl::SetProgress(SceInt32 percent)
{
	if (m_handle < 0 || !m_hasProgress)
		return;

	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_handle, 18);
	if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName())) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
		bar->SetValue(static_cast<float>(percent), true, paf::ui::ProgressBar::BAR_FORE);
	}
}

void MsgDialogCtrl::SetCancelButtonVisible(bool visible)
{
	if (m_handle < 0)
		return;

	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_handle, 12);
	if (w != NULL) {
		if (visible)
			w->Show(0xff, NULL, NULL, 0.0f);
		else
			w->Hide(0xff, NULL, NULL, 0.0f);
	}
}

/* --- DialogManager --- */

DialogManager::DialogManager()
{
}

DialogManager::~DialogManager()
{
	CloseDialog(DIALOG_TYPE_ANY_B);
	m_pending.clear();
}

void DialogManager::OpenDialog(const IntrusivePtr<DialogOpenPayload> &param)
{
	if (param.Get() == NULL)
		return;

	if (m_active.Get() != NULL) {
		m_pending.push_back(param);
		return;
	}

	IntrusivePtr<DialogCtrlBase> ctrl;
	if (param->m_dialogType == DIALOG_TYPE_ERROR)
		ctrl.Reset(new ErrorDialogCtrl());
	else
		ctrl.Reset(new MsgDialogCtrl());

	if (ctrl.Get() != NULL && ctrl->OpenWithParam(param) >= 0)
		m_active = ctrl;
}

void DialogManager::CloseDialog(SceInt32 type)
{
	if (m_active.Get() != NULL && m_active->IsMatchingType(type)) {
		m_active->CloseAndClear();
		m_active.Reset(NULL);
	}

	if (m_active.Get() == NULL && m_pending.size() > 0) {
		IntrusivePtr<DialogOpenPayload> next = m_pending.front();
		m_pending.pop_front();
		OpenDialog(next);
	}
}

void DialogManager::UpdateProgress(SceInt32 percent)
{
	if (m_active.Get() != NULL && m_active->GetDialogType() == DIALOG_TYPE_MSG) {
		MsgDialogCtrl *msg = static_cast<MsgDialogCtrl *>(m_active.Get());
		msg->SetProgress(percent);
	}
}

void DialogManager::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	if (ev.Get() == NULL)
		return;

	switch (ev->m_id) {
	case EV_DIALOG_OPEN:
		OpenDialog(IntrusivePtr<DialogOpenPayload>(
			static_cast<DialogOpenPayload *>(ev->m_obj.Get())));
		break;
	case EV_DIALOG_CLOSE:
		CloseDialog(static_cast<SceInt32>(ev->m_valueA));
		break;
	case EV_DIALOG_PROGRESS:
		UpdateProgress(static_cast<SceInt32>(ev->m_valueA));
		break;
	default:
		break;
	}
}

} /* namespace gcd_dlg */
