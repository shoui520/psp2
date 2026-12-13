/*
 * tel_reg_dialog_callback_object.cpp: TelRegDialogCallbackObject
 * (3.650.011-CEX: 0x81026DB8..0x81026F6F).
 */
#include <stddef.h>
#include "tel_reg_dialog_callback_object.h"
#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the buttons of the common dialogs */
enum {
	kButtonAccept = 2,
	kButtonCancel = 3,
	kButtonAcceptOther = 4,
	kButtonCancelOther = 5
};

} /* namespace */

/* 0x81026DB8 */
TelRegDialogCallbackObject::TelRegDialogCallbackObject()
	: telephony::gui::common::TelObservableImpl<TelObservableInterface>("SceTelRegDialogCbObj")
{
}

/* 0x81026E30 */
TelRegDialogCallbackObject::~TelRegDialogCallbackObject()
{
}

/* 0x81026EA8 */
void TelRegDialogCallbackObject::operator()(SceInt32 value, SceInt32 button)
{
	if (button == kButtonCancel || button == kButtonCancelOther)
		NotifyObservers(TelEventInfo(TEL_REG_GUI_EVENT_CANCELED, value, -1));
	else if (button == kButtonAccept || button == kButtonAcceptOther)
		NotifyObservers(TelEventInfo(TEL_REG_GUI_EVENT_ACCEPTED, value, -1));
}

/* 0x81026F26 */
void TelRegDialogCallbackObject::operator()(SceInt32 id)
{
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
