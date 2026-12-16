/*
 * SceStoreCheckoutPlugin: 3G/telephony download-limit query helpers
 * (0x81015958..0x81015A03).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/sysmodule.h>
#include "checkout_telephony.h"
#include "checkout_util.h"

extern "C" {
int sceSysmoduleLoadModuleInternalWithArgUser(SceUInt32 id, SceSize args, void *argp,
					      SceUInt32 flags, int *status);
int SceTelephonyUtil_68D0E38D(int32_t mode, int64_t *outLimit);
int SceTelephonyUtil_D7362313(int32_t mode);
}

static int64_t s_telephonyDownloadLimit = 0x01400000LL;
static bool s_telephonyLimited = false;

int CheckoutTelephonyInit()
{
	SceUInt32 flags = 0;
	if (g_checkoutMode == 0x100)
		flags = 0x10;

	int ret = sceSysmoduleLoadModuleInternalWithArgUser(0x3D, 0, NULL, flags, NULL);
	if (ret != 0)
		return ret;

	int64_t limit = 0;
	if (SceTelephonyUtil_68D0E38D(4, &limit) == 0)
		s_telephonyDownloadLimit = limit;
	else
		s_telephonyDownloadLimit = 0;

	s_telephonyLimited = (SceTelephonyUtil_D7362313(4) == 0);
	sceSysmoduleUnloadModuleInternal(0x3D);
	return 0;
}

int CheckoutTelephonyTerm()
{
	return 0;
}

int64_t CheckoutTelephonyGetDownloadLimit()
{
	return s_telephonyDownloadLimit;
}

bool CheckoutTelephonyIsLimited()
{
	return s_telephonyLimited;
}
