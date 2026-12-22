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
	  m_messageId(0), m_remainCount(0), m_inputType(0), m_dialogId(-1)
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

	m_messageId = p->messageId;
	m_remainCount = p->remainCount;
	m_inputType = p->inputType;

	TelDialogCallbackObject *cb = new (telGetAllocator()) TelDialogCallbackObject();

	cb->AddObserver(this);

	paf::wstring msg(GetPlugin()->GetString(paf::IDParam(m_messageId)));
	CommonGuiInputDialogParam dlgParam;

	dlgParam.text = msg;
	dlgParam.outId = &m_dialogId;
	dlgParam.handler = cb;
	dlgParam.maxLength = 8;
	dlgParam.imeType = 1;
	dlgParam.resourcePlugin = GetPlugin();

	if (m_remainCount != 0) {
		paf::wstring num = telFormatWString(L"%d", m_remainCount);
		const wchar_t *fmt =
			GetPlugin()->GetString(paf::IDParam(0x12F2BA1Cu)); /* "msg_times_left_variable" */

		dlgParam.subText = replaceFirstArg(fmt, num.c_str());
	}

	if (m_inputType == TEL_PIN_INPUT_TYPE_PIN || m_inputType == TEL_PIN_INPUT_TYPE_PUK)
		dlgParam.maxLength = 8;
	else if (m_inputType == TEL_PIN_INPUT_TYPE_UNLOCK_CODE ||
		 m_inputType == TEL_PIN_INPUT_TYPE_UNBLOCK_CODE)
		dlgParam.maxLength = 16;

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

	if (m_inputType == TEL_PIN_INPUT_TYPE_PIN) {
		TelPinCode pin(text);

		pin.IsValid();
		TelPinEvent ev(kEventPinInput, -1, -1, pin);

		NotifyObservers(ev);
	} else if (m_inputType == TEL_PIN_INPUT_TYPE_PUK) {
		TelPukCode puk(text);

		puk.IsValid();
		TelPukEvent ev(kEventPukInput, -1, -1, puk);

		NotifyObservers(ev);
	} else if (m_inputType == TEL_PIN_INPUT_TYPE_UNLOCK_CODE) {
		TelControlKey key(text);

		key.IsValid();
		TelControlKeyEvent ev(kEventSimUnlockCodeInput, -1, -1, key);

		NotifyObservers(ev);
	} else if (m_inputType == TEL_PIN_INPUT_TYPE_UNBLOCK_CODE) {
		TelCarrierLockKey key(text);

		key.IsValid();
		TelCarrierLockKeyEvent ev(kEventSimUnblockCodeInput, -1, -1, key);

		NotifyObservers(ev);
	}
}

/* 0x81108110 */
void TelPinInputGui::OnNotify(const TelEventInfo &event)
{
	int id = event.GetEventId();

	if (id == kEventDialogCanceled) {
		TelEventInfo ev(kEventInputCanceled, -1, -1);

		NotifyObservers(ev);
	} else if (id == kEventDialogAccepted) {
		OnAccepted();
	}
}

} /* namespace settings */
} /* namespace telephony */
