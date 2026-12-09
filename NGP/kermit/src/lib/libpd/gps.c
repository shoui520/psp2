/*
 * NGP/kermit/src/lib/libpd/gps.c
 *
 * Factory GPS receiver event-thread controller over _sceGps*.
 */

#include "libpd.h"

#define PD_GPS_ERR_STATE ((int)0x80EE7802)
#define PD_GPS_ERR_BUSY  ((int)0x80010078)

static SceUID    s_gpsThreadId = -1;
static SceUID    s_gpsCbId     = -1;
static SceUID    s_gpsEvfId    = -1;
static SceUInt32 s_gpsState    = 0;
static int       s_gpsThreadErr = 0;
static int       s_gpsMode     = 0;
static SceUInt8  s_gpsSatData[0x104];
static SceUInt8  s_gpsPosData[0x40];

static int gps_callback(int notifyId, int notifyCount, int event, void *common)
{
	SceUInt32 bits = 0;
	int ret;
	(void)notifyId; (void)notifyCount; (void)common;

	PD_LOG_DBG("gps.c", 499, "[GPS CB] event:0x%08x\n", event);
	if (event == 0x10000 || event == 0x12000000)      bits = 0x0100u;
	else if (event == 0x20000 || event == 0x70000)    bits = 0x0200u;
	else if (event == 0x30000)                        bits = 0x0800u;
	else if (event == 0x40000)                        bits = 0x0400u;
	else if (event == 0x60000)                        bits = 0x1000u;
	else return 0;

	ret = sceKernelSetEventFlag(s_gpsEvfId, bits);
	if (ret < 0)
		PD_LOG_ERR("gps.c", 523, "sceKernelSetEventFlag(), ret=0x%08x\n", ret);
	return 0;
}

static int gps_event_thread(SceSize args, void *argp)
{
	SceUInt32 outBits = 0;
	int ret;
	(void)args; (void)argp;

	s_gpsCbId = sceKernelCreateCallback("pdLibComGpsCallback", 0, gps_callback, SCE_NULL);
	if (s_gpsCbId < 0) {
		ret = s_gpsCbId;
		PD_LOG_ERR("gps.c", 374, "sceKernelCreateCallback(), ret0x%08x\n", ret);
		goto exit_thread;
	}

	ret = sceKernelSetEventFlag(s_gpsEvfId, 2u);
	if (ret < 0)
		goto exit_thread;

	s_gpsState = 1;
	for (;;) {
		ret = sceKernelWaitEventFlagCB(s_gpsEvfId, 0x1F01u, 5u, &outBits, SCE_NULL);
		if (ret < 0)
			continue;
		if ((outBits & 1u) != 0u)
			break;

		if ((outBits & 0x100u) != 0u && s_gpsState == 1u)
			s_gpsState = (s_gpsMode != 0) ? 3u : 2u;
		if ((outBits & 0x200u) != 0u) {
			if (_sceGpsClose() >= 0)
				s_gpsState = 1u;
		}
		if ((outBits & 0x400u) != 0u)
			_sceGpsGetData(s_gpsSatData);
		if ((outBits & 0x800u) != 0u)
			_sceGpsGetData(s_gpsPosData);
		if ((outBits & 0x1000u) != 0u)
			sceKernelSetEventFlag(s_gpsEvfId, 0x10u);
	}

exit_thread:
	if (s_gpsCbId != -1) {
		sceKernelDeleteCallback(s_gpsCbId);
		s_gpsCbId = -1;
	}
	s_gpsThreadErr = ret;
	s_gpsState = 0;
	sceKernelExitThread(0);
	return 0;
}

int pdLibComGpsInitInternal(void)
{
	SceUInt32 outBits = 0;
	SceUInt timeout = 1000000u;
	int ret;

	if (s_gpsThreadId != -1 || s_gpsCbId != -1 || s_gpsEvfId != -1)
		return PD_GPS_ERR_BUSY;

	s_gpsState = 0;
	s_gpsThreadErr = 0;
	memset(s_gpsSatData, 0, sizeof(s_gpsSatData));
	memset(s_gpsPosData, 0, sizeof(s_gpsPosData));

	s_gpsEvfId = sceKernelCreateEventFlag("pdLibComGpsEvent", 0x1000, 0, SCE_NULL);
	if (s_gpsEvfId < 0)
		return s_gpsEvfId;

	s_gpsThreadId = sceKernelCreateThread("pdLibComGpsThread", gps_event_thread,
	                                      64, 0x40000u, 0, 0x20000, SCE_NULL);
	if (s_gpsThreadId < 0)
		return s_gpsThreadId;

	ret = sceKernelStartThread(s_gpsThreadId, 0, SCE_NULL);
	if (ret < 0)
		return ret;

	ret = sceKernelWaitEventFlag(s_gpsEvfId, 2u, 5u, &outBits, &timeout);
	if (s_gpsThreadErr < 0) {
		ret = s_gpsThreadErr;
		s_gpsThreadErr = 0;
		return ret;
	}
	return ret;
}

int pdLibComGpsTermInternal(void)
{
	SceUInt timeout = 10000000u;

	if (s_gpsThreadId != -1) {
		sceKernelSetEventFlag(s_gpsEvfId, 1u);
		sceKernelWaitThreadEnd(s_gpsThreadId, SCE_NULL, &timeout);
		sceKernelDeleteThread(s_gpsThreadId);
		s_gpsThreadId = -1;
	}
	if (s_gpsEvfId != -1) {
		sceKernelDeleteEventFlag(s_gpsEvfId);
		s_gpsEvfId = -1;
	}
	return SCE_OK;
}

int pdLibComGpsStart(int mode, int param)
{
	int ret;
	(void)param;
	s_gpsMode = mode;
	ret = _sceGpsOpen(&s_gpsCbId);
	if (ret < 0) return ret;
	ret = _sceGpsStart();
	if (ret >= 0) s_gpsState = (mode != 0) ? 3u : 2u;
	return ret;
}

int pdLibComGpsStop(void)
{
	int ret = _sceGpsStop();
	_sceGpsClose();
	s_gpsState = 1u;
	return ret;
}

int pdLibComGpsGetSatData(void *outBuf)
{
	if (outBuf == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	if (s_gpsState < 2u || s_gpsState > 3u) {
		PD_LOG_ERR("gps.c", 183, "pdLibComGpsStop() GpsState Failed, gpsState=%u\n", s_gpsState);
		return PD_GPS_ERR_STATE;
	}
	memcpy(outBuf, s_gpsSatData, sizeof(s_gpsSatData));
	return SCE_OK;
}

int pdLibComGpsGetState(SceUInt32 *outState)
{
	if (outState == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	*outState = s_gpsState;
	return SCE_OK;
}

int pdLibGpsOpen(void)
{
	return pdLibComGpsStart(0, 0);
}

int pdLibGpsClose(void)
{
	return pdLibComGpsStop();
}

int pdLibGpsGetData(void *outData)
{
	if (outData == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;
	return _sceGpsGetData(outData);
}
