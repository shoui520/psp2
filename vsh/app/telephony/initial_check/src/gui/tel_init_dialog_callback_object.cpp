/*
 * tel_init_dialog_callback_object.cpp: TelInitDialogCallbackObject ("SceTelInitDialogCbObj")
 * (3.650.011-CEX: 0x81005754..0x81005913).
 */
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::gui::common;
using namespace telephony::initial_check;

TelInitDialogCallbackObject::TelInitDialogCallbackObject()
	: TelObservableImpl<TelObservableInterface>("SceTelInitDialogCbObj")
{
}

TelInitDialogCallbackObject::~TelInitDialogCallbackObject()
{
}

void TelInitDialogCallbackObject::operator()(SceInt32 value, SceInt32 button)
{
	switch (button) {
	case 3:
	case 5: {
		TelEventInfo ev(TEL_INIT_EVENT_DIALOG_CANCELED, value, button);
		NotifyObservers(ev);
		break;
	}
	case 2:
	case 4: {
		TelEventInfo ev(TEL_INIT_EVENT_DIALOG_ACCEPTED, value, button);
		NotifyObservers(ev);
		break;
	}
	default:
		break;
	}
}

void TelInitDialogCallbackObject::operator()(SceInt32 id)
{
	(void)id;
}
