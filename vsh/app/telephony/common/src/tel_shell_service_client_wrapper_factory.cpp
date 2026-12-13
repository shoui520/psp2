/*
 * tel_shell_service_client_wrapper_factory.cpp: TelShellServiceClientWrapperFactory
 * (SceTelReg 3.650.011-CEX: 0x81038D42..0x81038E5D).
 */
#include <stddef.h>
#include "tel_shell_service_client_wrapper_factory.h"

namespace telephony {
namespace gui {
namespace common {

TelShellServiceClientWrapper *TelShellServiceClientWrapperFactory::s_instance = NULL;

/* 0x81038D42 */
TelephonyResult TelShellServiceClientWrapperFactory::CreateInstance(TelSyncObject *syncObject)
{
	TelephonyResult ret;

	if (syncObject == NULL) {
		ret.SetCode(TEL_ERR_IO_FAILED);
		return ret;
	}

	s_instance = new (telGetAllocator()) TelShellServiceClientWrapper(syncObject);
	if (s_instance == NULL) {
		ret.SetCode(TEL_ERR_NO_MEMORY);
		return ret;
	}

	int err = sceTelephonyInternalInitialize();
	if (err != SCE_OK) {
		ret.SetCode(err);
		return ret;
	}
	err = sceTelephonyInternalRegisterGeneralLogicCallback(
		TelShellServiceClientWrapper::OnGeneralLogicEvent, s_instance);
	if (err != SCE_OK) {
		ret.SetCode(err);
		return ret;
	}
	err = sceTelephonyInternalRegisterSmsLogicCallback(
		TelShellServiceClientWrapper::OnSmsLogicEvent, s_instance);
	if (err != SCE_OK) {
		ret.SetCode(err);
		return ret;
	}
	return ret;
}

/* 0x81038DF0 */
TelephonyResult TelShellServiceClientWrapperFactory::DestroyInstance()
{
	TelephonyResult ret;

	if (s_instance == NULL) {
		ret.SetCode(TEL_ERR_NOT_INITIALIZED);
		return ret;
	}

	sceTelephonyInternalRegisterSmsLogicCallback(TelShellServiceClientWrapper::OnSmsLogicEvent,
						     s_instance);
	sceTelephonyInternalRegisterGeneralLogicCallback(
		TelShellServiceClientWrapper::OnGeneralLogicEvent, s_instance);
	sceTelephonyInternalTerminate();
	delete s_instance;
	s_instance = NULL;
	return ret;
}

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
