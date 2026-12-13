/*
 * tel_shell_service_client_wrapper_factory.cpp: TelShellServiceClientWrapperFactory
 * (SceTelReg 3.650.011-CEX: 0x81038D42..0x81038E5D).
 */
#include <stddef.h>
#include <skeleton.h>
#include "tel_shell_service_client_wrapper_factory.h"

namespace telephony {
namespace gui {
namespace common {

TelShellServiceClientWrapper *TelShellServiceClientWrapperFactory::s_instance = NULL;

/* 0x81038D42 */
STUB_FUNC(TelephonyResult, TelShellServiceClientWrapperFactory::CreateInstance,
	(TelSyncObject *syncObject))

/* 0x81038DF0 */
STUB_FUNC(TelephonyResult, TelShellServiceClientWrapperFactory::DestroyInstance, ())

/* 0x81038E52 */
TelShellServiceClientWrapper *TelShellServiceClientWrapperFactory::GetInstance()
{
	return s_instance;
}

/* 0x81038E5E */
TelephonyResult TelShellServiceClientWrapper::Abort()
{
	m_syncObject->Cancel();
	return TelephonyResult();
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
