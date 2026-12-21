/*
 * tel_sms_logic_mediator_mini.cpp: minimal no-WWAN SMS mediator
 * (3.650.011-CEX: 0x81252F74..0x812530AF, vtable 0x81536570).
 */
#include <stddef.h>
#include <scetypes.h>
#include "../tel_internal.h"

namespace telephony {

/* 0x81252F74 */
TelSmsLogicMediatorMini::TelSmsLogicMediatorMini()
	: TelSmsLogicMediatorBase()
{
}

/* 0x81252FA0 */
TelSmsLogicMediatorMini::~TelSmsLogicMediatorMini()
{
}

/* 0x81253016 */
void TelSmsLogicMediatorMini::OnNotify(const TelEventInfo &event)
{
	(void)event.GetEventId();
	TelephonyResult(TEL_OK);
}

} /* namespace telephony */
