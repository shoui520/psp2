/*
 * tel_reg_gui_page_base.cpp: TelRegGuiPageBase (3.650.011-CEX: 0x81001C7E..0x81002BFF).
 */
#include <stddef.h>
#include <skeleton.h>
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

bool TelRegGuiPageBase::s_stopped;

/* 0x81001CE6 */
STUB_FUNC(TelephonyResult, TelRegGuiPageBase::Prepare, (paf::Plugin *plugin))

/* 0x81001FC6 */
STUB_FUNC(TelephonyResult, TelRegGuiPageBase::Initialize, ())

/* 0x8100209E */
STUB_FUNC(TelephonyResult, TelRegGuiPageBase::Terminate, ())

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
