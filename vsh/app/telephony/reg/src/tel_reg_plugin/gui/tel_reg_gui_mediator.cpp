/*
 * tel_reg_gui_mediator.cpp: TelRegGuiMediator, which runs the GUI state machine on its
 * message thread ("SceTelRegGuiMediator") (3.650.011-CEX: 0x810009BC..0x81000CC9).
 */
#include <stddef.h>
#include <skeleton.h>
#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

/* 0x810009BC */
STUB_CTOR(TelRegGuiMediator, (paf::Plugin *plugin, TelRegGuiAction *action))

/* 0x81000A5E */
STUB_DTOR(TelRegGuiMediator, TelRegGuiMediator)

/* 0x81000C40 */
STUB_VOID(TelRegGuiMediator::OnNotify, (const TelEventInfo &event))

/* 0x81000ADA */
STUB_FUNC(TelephonyResult, TelRegGuiMediator::Initialize, ())

/* 0x81000B44 */
STUB_FUNC(TelephonyResult, TelRegGuiMediator::Start, ())

/* 0x81000B94 */
STUB_FUNC(TelephonyResult, TelRegGuiMediator::Stop, ())

/* 0x81000BF6 */
STUB_FUNC(TelephonyResult, TelRegGuiMediator::Terminate, ())

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
