/*
 * NGP/kermit/src/lib/libpd/libpdtouch.c
 *
 * High-level touch panel sampling wrapper over SceTouch.
 */

#include "libpd.h"

#define PD_TOUCH_ERR_PARAM ((int)0x80EE6401)

static SceUInt32 s_samplingState[2] = { 0, 0 };

int pdLibTouchModuleStart(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	s_samplingState[0] = 0;
	s_samplingState[1] = 0;
	return SCE_OK;
}

int pdLibTouchModuleStop(void)
{
	return SCE_OK;
}

int pdLibTouchGetPanelInfo(SceUInt8 port, SceTouchPanelInfo *info, SceSize size)
{
	int ret;

	if (port > 1 || info == SCE_NULL || size != sizeof(SceTouchPanelInfo)) {
		PD_LOG_ERR("libpdtouch.c", 243, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = sceTouchGetPanelInfo(port, info);
	if (ret < 0)
		PD_LOG_ERR("libpdtouch.c", 257, "ret=0x%x\n", ret);
	return ret;
}

int pdLibTouchSetSamplingState(SceUInt8 port, int state)
{
	int ret;

	if (port > 1) {
		PD_LOG_ERR("libpdtouch.c", 298, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = sceTouchSetSamplingState(port, (SceUInt32)state);
	if (ret < 0)
		PD_LOG_ERR("libpdtouch.c", 304, "ret=0x%x\n", ret);
	else
		s_samplingState[port] = (SceUInt32)state;
	return ret;
}

int pdLibTouchGetSamplingState(SceUInt8 port, SceUInt8 *outState)
{
	SceUInt32 state = 0;
	int ret;

	if (port > 1 || outState == SCE_NULL) {
		PD_LOG_ERR("libpdtouch.c", 338, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = sceTouchGetSamplingState(port, &state);
	if (ret < 0) {
		PD_LOG_ERR("libpdtouch.c", 348, "ret=0x%x\n", ret);
		return ret;
	}

	state = (state != 0) ? 1u : 0u;
	*outState = (SceUInt8)state;
	s_samplingState[port] = state;
	return ret;
}

int pdLibTouchRead(SceUInt8 port, SceTouchData *data, int count)
{
	int ret;

	if (port > 1 || data == SCE_NULL) {
		PD_LOG_ERR("libpdtouch.c", 385, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = sceTouchRead(port, data, (SceUInt32)count);
	if (ret < 0)
		PD_LOG_ERR("libpdtouch.c", 396, "ret=0x%x\n", ret);
	return ret;
}

int pdLibTouchPeek(SceUInt32 port, SceTouchData *data, SceUInt32 count)
{
	int ret;

	if (port > 1 || data == SCE_NULL) {
		PD_LOG_ERR("libpdtouch.c", 427, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = sceTouchPeek(port, data, count);
	if (ret < 0)
		PD_LOG_ERR("libpdtouch.c", 438, "ret=0x%x\n", ret);
	return ret;
}

int pdLibTouchEnableForce(SceUInt32 port)
{
	int ret;
	if (port > 1) {
		PD_LOG_ERR("libpdtouch.c", 468, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}
	ret = sceTouchEnableTouchForce(port);
	if (ret < 0)
		PD_LOG_ERR("libpdtouch.c", 474, "ret=0x%x\n", ret);
	return ret;
}

int pdLibTouchDisableForce(SceUInt32 port)
{
	int ret;
	if (port > 1) {
		PD_LOG_ERR("libpdtouch.c", 504, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}
	ret = sceTouchDisableTouchForce(port);
	if (ret < 0)
		PD_LOG_ERR("libpdtouch.c", 510, "ret=0x%x\n", ret);
	return ret;
}
