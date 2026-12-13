/*
 * tel_net_ctrl_adapter.cpp: TelNetCtrlAdapter (SceTelReg 3.650.011-CEX: 0x810351BE..).
 */
#include <stddef.h>
#include <skeleton.h>
#include "tel_net_ctrl_adapter.h"

namespace telephony {
namespace gui {
namespace common {

TelNetCtrlAdapter *TelNetCtrlAdapter::s_instance = NULL;

/* 0x810351BE */
STUB_FUNC(TelephonyResult, TelNetCtrlAdapter::Initialize, ())

/* 0x81035294 */
STUB_FUNC(TelephonyResult, TelNetCtrlAdapter::Terminate, ())

/* 0x81035326 */
TelNetCtrlAdapter *TelNetCtrlAdapter::GetInstance()
{
	return s_instance;
}

/* 0x81035332 */
STUB_FUNC(TelephonyResult, TelNetCtrlAdapter::Abort, ())

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
