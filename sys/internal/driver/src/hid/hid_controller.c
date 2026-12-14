#include "hid_internal.h"
#include <driver/hid.h>

int SceHidForDriver_480D225F(SceUID *handles, int maxCount)
{
	return SCE_HID_ERROR_NOT_SUPPORTED;
}

int sceHidControllerEnumerate(SceUID *handles, int maxCount)
{
	return SCE_HID_ERROR_NOT_SUPPORTED;
}

int SceHidForDriver_F7470359(SceUID handle, void *reports, int count)
{
	return SCE_HID_ERROR_NOT_SUPPORTED;
}

int sceHidControllerRead(SceUID handle, void *reports, int count)
{
	return SCE_HID_ERROR_NOT_SUPPORTED;
}
