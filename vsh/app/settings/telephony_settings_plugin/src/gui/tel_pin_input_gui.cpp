#define COMMON_GUI_INPUT_DIALOG_PARAM_CTOR

#include <stddef.h>
#include <std/string.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_pin_input_gui.h"
#include "tel_dialog_callback_object.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kEventDialogCanceled = 0x1000C,
	kEventDialogAccepted = 0x1000D,
	kEventPinInput = 0x10018,
	kEventPukInput = 0x10019,
	kEventInputCanceled = 0x1001D,
	kEventSimUnlockCodeInput = 0x1002D,
	kEventSimUnblockCodeInput = 0x1002E
};

static inline paf::wstring replaceFirstArg(const wchar_t *fmt, const wchar_t *arg)
{
	return ::shellFormatText(fmt, arg);
}

} /* namespace */

/* 0x81107B10 */
TelPinInputGui::TelPinInputGui()
	: TelGuiObservable("SceTelSetPinInputGui"),
	  m_param(), m_dialogId(-1)
{
}

/* 0x81107B90 / 0x81107C1C */
TelPinInputGui::~TelPinInputGui()
{
}

/* 0x81107C2C */
const char *TelPinInputGui::GetPageId()
{
	return "telephony_pin_puk_input";
}

/* 0x81107C36 */
void TelPinInputGui::Open(const void *param)
{
	const TelPinInputParam *p = static_cast<const TelPinInputParam *>(param);

	m_param.messageId = p->messageId;
	m_param.remainCount = p->remainCount;
	m_param.inputType = p->inputType;

	TelDialogCallbackObject *cb = new (telGetAllocator()) TelDialogCallbackObject();

	cb->AddObserver(this);

	paf::wstring msg(GetPlugin()->GetString(paf::IDParam(m_param.messageId)));
	CommonGuiInputDialogParam dlgParam;

	dlgParam.text = msg;
	dlgParam.outId = &m_dialogId;
	dlgParam.handler = cb;
	dlgParam.maxLength = 8;
	dlgParam.imeType = 1;
	dlgParam.resourcePlugin = GetPlugin();

	if (m_param.remainCount != 0) {
		paf::wstring num = telFormatWString(L"%d", m_param.remainCount);

		dlgParam.subText = replaceFirstArg(
			GetPlugin()->GetString(paf::IDParam(0x12F2BA1Cu)), /* "msg_times_left_variable" */
			num.c_str());
	}

	switch (m_param.inputType) {
	case TEL_PIN_INPUT_TYPE_PIN:
		dlgParam.maxLength = 8;
		break;
	case TEL_PIN_INPUT_TYPE_PUK:
		dlgParam.maxLength = 8;
		break;
	case TEL_PIN_INPUT_TYPE_UNLOCK_CODE:
		dlgParam.maxLength = 16;
		break;
	case TEL_PIN_INPUT_TYPE_UNBLOCK_CODE:
		dlgParam.maxLength = 16;
		break;
	default:
		break;
	}

	SceCommonGuiDialog_7C019CF0(&dlgParam);
}

/* 0x81107EC4 */
void TelPinInputGui::Close()
{
	SceCommonGuiDialog_11D35CB5(m_dialogId);
	m_dialogId = -1;
}

/* 0x81107ED6 */
void TelPinInputGui::OnAccepted()
{
	paf::string text = SceCommonGuiDialog_1D4E3C83(m_dialogId);

	switch (m_param.inputType) {
	case TEL_PIN_INPUT_TYPE_PIN: {
		TelPinCode pin(text);

		pin.IsValid();
		TelPinEvent ev(kEventPinInput, -1, -1);

		ev.SetData(pin);
		NotifyObservers(ev);
		break;
	}
	case TEL_PIN_INPUT_TYPE_PUK: {
		TelPukCode puk(text);

		puk.IsValid();
		TelPukEvent ev(kEventPukInput, -1, -1);

		ev.SetPuk(puk);
		NotifyObservers(ev);
		break;
	}
	case TEL_PIN_INPUT_TYPE_UNLOCK_CODE: {
		TelCarrierLockKey key(text);

		key.IsValid();
		TelCarrierLockKeyEvent ev(kEventSimUnlockCodeInput, -1, -1);

		ev.SetData(key);
		NotifyObservers(ev);
		break;
	}
	case TEL_PIN_INPUT_TYPE_UNBLOCK_CODE: {
		TelControlKey key(text);

		key.IsValid();
		TelControlKeyEvent ev(kEventSimUnblockCodeInput, -1, -1);

		ev.SetData(key);
		NotifyObservers(ev);
		break;
	}
	default:
		break;
	}
}

/* 0x81108110 */
void TelPinInputGui::OnNotify(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case kEventDialogCanceled: {
		TelEventInfo ev(kEventInputCanceled, -1, -1);

		NotifyObservers(ev);
		break;
	}
	case kEventDialogAccepted:
		OnAccepted();
		break;
	default:
		break;
	}
}

} /* namespace settings */
} /* namespace telephony */
