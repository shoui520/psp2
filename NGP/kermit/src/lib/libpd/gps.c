/*
 * NGP/kermit/src/lib/libpd/gps.c
 *
 * Factory GPS receiver control wrapper over SceGps (3G models).
 */

#include "libpd.h"

static int s_gpsOpened = 0;

int pdLibGpsOpen(void)
{
	int arg = 0;
	int ret;

	if (s_gpsOpened)
		return SCE_OK;

	ret = _sceGpsOpen(&arg);
	if (ret < 0) {
		PD_LOG_ERR("gps.c", 52, "_sceGpsOpen() failed: 0x%08x\n", ret);
		return ret;
	}
	ret = _sceGpsStart();
	if (ret < 0) {
		PD_LOG_ERR("gps.c", 58, "_sceGpsStart() failed: 0x%08x\n", ret);
		_sceGpsClose();
		return ret;
	}
	s_gpsOpened = 1;
	return SCE_OK;
}

int pdLibGpsClose(void)
{
	if (!s_gpsOpened)
		return SCE_OK;
	_sceGpsStop();
	_sceGpsClose();
	s_gpsOpened = 0;
	return SCE_OK;
}

int pdLibGpsGetData(void *outData)
{
	if (outData == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	return _sceGpsGetData(outData);
}
