#include <stddef.h>
#include "tel_dialog_callback_object.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kButtonAccept = 2,
	kButtonCancel = 3,
	kButtonAcceptOther = 4,
	kButtonCancelOther = 5,
	kEventDialogCanceled = 0x1000C,
	kEventDialogAccepted = 0x1000D
};

} /* namespace */

/* 0x810FA7F4 */
TelDialogCallbackObject::TelDialogCallbackObject()
	: telephony::gui::common::TelObservableImpl<TelObservableInterface>("SceTelSetDlgCbObj")
{
}

/* 0x810FA86C / 0x810FA8D4 */
TelDialogCallbackObject::~TelDialogCallbackObject()
{
}

/* 0x810FA8E4 */
void TelDialogCallbackObject::operator()(SceInt32 value, SceInt32 button)
{
	if (button == kButtonCancel || button == kButtonCancelOther) {
		TelEventInfo ev(kEventDialogCanceled, value, -1);

		NotifyObservers(ev);
	} else if (button == kButtonAccept || button == kButtonAcceptOther) {
		TelEventInfo ev(kEventDialogAccepted, value, -1);

		NotifyObservers(ev);
	}
}

/* 0x810FA9A0 (thunk to nullsub_946) */
void TelDialogCallbackObject::operator()(SceInt32 id)
{
}

} /* namespace settings */
} /* namespace telephony */
