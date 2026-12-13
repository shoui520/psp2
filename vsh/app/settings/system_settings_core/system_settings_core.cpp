#include <scetypes.h>
#include "app_settings_internal.h"

extern "C" int module_start(SceSize arglen, const void *argp)
{
	appSettingsRunInitArray();
	return SCE_OK;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	appSettingsRunFiniArray();
	return SCE_OK;
}
