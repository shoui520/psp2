/*
 * Sony CalendarCore AD network tick helper and NP auth check helper
 * (0x81053aa0..0x81053c3e).
 */
#include <std/stdio.h>
#include <thread/thread.h>

#include "calendar_nsx_types.h"

extern "C" {
int SceNpManager_27112D01(void);
int SceNpManager_E41932D4(int *outReqId, int threadPriority);
int SceNpManager_D1D191FB(int reqId);
int SceNpManager_96534006(int reqId, int *outResult);
int SceNpManager_FAEA7A73(void);
}

bool CalGetAdNetworkTick(SceRtcTick *out)
{
	return sceRtcGetCurrentAdNetworkTick(out) >= 0;
}

CalendarNpAuthHelper::CalendarNpAuthHelper()
{
}

CalendarNpAuthHelper::~CalendarNpAuthHelper()
{
}

int CalendarNpAuthHelper::ExecuteAuth()
{
	int ret = SceNpManager_27112D01();
	if (ret < 0) {
		sce_paf_printf_dummy();
		return ret;
	}

	ret = SceNpManager_E41932D4(&m_handle, 0);
	if (ret < 0) {
		sce_paf_printf_dummy();
		if (SceNpManager_FAEA7A73() < 0)
			sce_paf_printf_dummy();
		return ret;
	}

	while (SceNpManager_D1D191FB(m_handle) != 2)
		paf::thread::Sleep(500);

	int authResult = 0;
	ret = SceNpManager_96534006(m_handle, &authResult);
	if (ret >= 0) {
		ret = (authResult <= 0) ? authResult : 0;
	} else {
		sce_paf_printf_dummy();
	}

	m_handle = 0;
	if (SceNpManager_FAEA7A73() < 0)
		sce_paf_printf_dummy();
	return ret;
}

int CalendarNpAuthHelper::RunAuth()
{
	CalendarNpAuthHelper helper;
	helper.m_handle = 0;
	return helper.ExecuteAuth();
}
