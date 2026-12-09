/*
 * NGP/kermit/src/lib/libpd/libpdcamera.c
 *
 * Factory front/rear camera stream controller and ISP property wrapper
 * over SceCamera.
 */

#include "libpd.h"

#define PD_CAM_ERR_PARAM         ((int)0x80EE4801)
#define PD_CAM_ERR_ALREADY_OPEN  ((int)0x80EE4802)
#define PD_CAM_ERR_ALREADY_START ((int)0x80EE4803)
#define PD_CAM_ERR_NOT_OPEN      ((int)0x80EE4804)
#define PD_CAM_ERR_NOT_STARTED   ((int)0x80EE4805)
#define SCE_CAMERA_ERR_NO_FRAME  ((int)0x802E000F)

typedef struct PdCameraState {
	SceUInt32 flags; /* bit0 = open, bit1 = started */
	int       saturation;
	int       brightness;
	int       contrast;
	int       reverse;
	int       effect;
	int       ev;
	int       zoom;
	int       antiFlicker;
	int       iso;
	int       gain;
	int       whiteBalance;
	int       backlight;
	int       nightmode;
	int       exposureCeiling;
	int       autoControlHold;
	SceUInt32 reserved[3];
} PdCameraState;

static PdCameraState s_camState[2];

int pdLibCameraResetState(void)
{
	memset(s_camState, 0, sizeof(s_camState));
	return SCE_OK;
}

int pdLibCameraInitFrameBuf(SceCameraRead *readInfo)
{
	if (readInfo == SCE_NULL) {
		PD_LOG_ERR("libpdcamera.c", 180, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	memset(readInfo, 0, sizeof(*readInfo));
	readInfo->size = sizeof(*readInfo);
	return SCE_OK;
}

int pdLibCameraOpenStart(int devnum, SceCameraInfo *info)
{
	int ret;

	if ((SceUInt32)devnum > 1u || info == SCE_NULL) {
		PD_LOG_ERR("libpdcamera.c", 258, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	if ((s_camState[devnum].flags & 1u) != 0) {
		PD_LOG_ERR("libpdcamera.c", 270, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_ALREADY_OPEN);
		return PD_CAM_ERR_ALREADY_OPEN;
	}

	ret = sceCameraOpen(devnum, info);
	if (ret < 0) {
		PD_LOG_ERR("libpdcamera.c", 276, "cam[%d] ret=0x%x\n", devnum, ret);
		return ret;
	}
	s_camState[devnum].flags |= 1u;

	if ((s_camState[devnum].flags & 2u) != 0) {
		PD_LOG_ERR("libpdcamera.c", 286, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_ALREADY_START);
		return PD_CAM_ERR_ALREADY_START;
	}

	ret = sceCameraStart(devnum);
	if (ret < 0) {
		PD_LOG_ERR("libpdcamera.c", 291, "cam[%d] ret=0x%x\n", devnum, ret);
		return ret;
	}
	s_camState[devnum].flags |= 2u;
	return ret;
}

int pdLibCameraStopClose(int devnum)
{
	int ret;

	if ((SceUInt32)devnum > 1u) {
		PD_LOG_ERR("libpdcamera.c", 323, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	if ((s_camState[devnum].flags & 2u) == 0) {
		PD_LOG_ERR("libpdcamera.c", 331, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_NOT_STARTED);
		return PD_CAM_ERR_NOT_STARTED;
	}

	ret = sceCameraStop(devnum);
	if (ret < 0) {
		PD_LOG_ERR("libpdcamera.c", 337, "cam[%d] ret=0x%x\n", devnum, ret);
		return ret;
	}
	s_camState[devnum].flags &= ~2u;

	if ((s_camState[devnum].flags & 1u) == 0) {
		PD_LOG_ERR("libpdcamera.c", 346, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_NOT_OPEN);
		return PD_CAM_ERR_NOT_OPEN;
	}

	ret = sceCameraClose(devnum);
	if (ret < 0)
		PD_LOG_ERR("libpdcamera.c", 352, "cam[%d] ret=0x%x\n", devnum, ret);
	s_camState[devnum].flags &= ~1u;
	return ret;
}

int pdLibCameraTermAll(void)
{
	int i, lastErr = SCE_OK;
	for (i = 0; i < 2; ++i) {
		if ((s_camState[i].flags & 3u) != 0) {
			int ret = pdLibCameraStopClose(i);
			if (ret < 0) {
				PD_LOG_ERR("libpdcamera.c", 224, "cam[%d] ret=0x%x\n", i, ret);
				lastErr = ret;
			}
		}
	}
	return lastErr;
}

int pdLibCameraReadDummy(int devnum)
{
	SceCameraRead tmp;
	int ret;

	if ((SceUInt32)devnum > 1u) {
		PD_LOG_ERR("libpdcamera.c", 386, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	if ((s_camState[devnum].flags & 3u) != 3u) {
		PD_LOG_ERR("libpdcamera.c", 393, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_NOT_STARTED);
		return PD_CAM_ERR_NOT_STARTED;
	}

	memset(&tmp, 0, sizeof(tmp));
	tmp.size = sizeof(tmp);
	ret = sceCameraRead(devnum, &tmp);
	if (ret < 0)
		PD_LOG_ERR("libpdcamera.c", 403, "ret=0x%x\n", ret);
	return ret;
}

int pdLibCameraReadFrame(int devnum, SceCameraRead *outRead)
{
	int ret;

	if ((SceUInt32)devnum > 1u || outRead == SCE_NULL) {
		PD_LOG_ERR("libpdcamera.c", 440, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	if ((s_camState[devnum].flags & 3u) != 3u) {
		PD_LOG_ERR("libpdcamera.c", 451, "cam[%d] ret=0x%x\n", devnum, PD_CAM_ERR_NOT_STARTED);
		return PD_CAM_ERR_NOT_STARTED;
	}

	outRead->size = sizeof(SceCameraRead);
	ret = sceCameraRead(devnum, outRead);
	if (ret < 0 && ret != SCE_CAMERA_ERR_NO_FRAME)
		PD_LOG_ERR("libpdcamera.c", 460, "ret=0x%x\n", ret);
	return ret;
}

int pdLibCameraRead(int devnum, SceCameraRead *readInfo)
{
	return pdLibCameraReadFrame(devnum, readInfo);
}

int pdLibCameraInit(int devnum, int resolution, int framerate)
{
	SceCameraInfo info;
	memset(&info, 0, sizeof(info));
	info.size       = sizeof(info);
	info.priority   = 0;
	info.format     = 5; /* ABGR / YUV422 */
	info.resolution = (SceUInt16)resolution;
	info.framerate  = (SceUInt16)framerate;
	return pdLibCameraOpenStart(devnum, &info);
}

int pdLibCameraTerm(int devnum)
{
	return pdLibCameraStopClose(devnum);
}

int pdLibCameraStart(int devnum)
{
	return sceCameraStart(devnum);
}

int pdLibCameraStop(int devnum)
{
	return sceCameraStop(devnum);
}

#define DEFINE_CAM_PROP(Name, Field, GetApi, SetApi) \
int pdLibCameraGet##Name(SceUInt32 devnum, int *val) { \
	int ret; \
	if (devnum > 1u || val == SCE_NULL) return PD_CAM_ERR_PARAM; \
	ret = GetApi((int)devnum, val); \
	if (ret >= 0) s_camState[devnum].Field = *val; \
	return ret; \
} \
int pdLibCameraSet##Name(SceUInt32 devnum, int val) { \
	int ret; \
	if (devnum > 1u) return PD_CAM_ERR_PARAM; \
	ret = SetApi((int)devnum, val); \
	if (ret >= 0) s_camState[devnum].Field = val; \
	return ret; \
}

DEFINE_CAM_PROP(Saturation,      saturation,      sceCameraGetSaturation,      sceCameraSetSaturation)
DEFINE_CAM_PROP(Brightness,      brightness,      sceCameraGetBrightness,      sceCameraSetBrightness)
DEFINE_CAM_PROP(Contrast,        contrast,        sceCameraGetContrast,        sceCameraSetContrast)
DEFINE_CAM_PROP(Reverse,         reverse,         sceCameraGetReverse,         sceCameraSetReverse)
DEFINE_CAM_PROP(Effect,          effect,          sceCameraGetEffect,          sceCameraSetEffect)
DEFINE_CAM_PROP(EV,              ev,              sceCameraGetEV,              sceCameraSetEV)
DEFINE_CAM_PROP(Zoom,            zoom,            sceCameraGetZoom,            sceCameraSetZoom)
DEFINE_CAM_PROP(AntiFlicker,     antiFlicker,     sceCameraGetAntiFlicker,     sceCameraSetAntiFlicker)
DEFINE_CAM_PROP(ISO,             iso,             sceCameraGetISO,             sceCameraSetISO)
DEFINE_CAM_PROP(Gain,            gain,            sceCameraGetGain,            sceCameraSetGain)
DEFINE_CAM_PROP(WhiteBalance,    whiteBalance,    sceCameraGetWhiteBalance,    sceCameraSetWhiteBalance)
DEFINE_CAM_PROP(Backlight,       backlight,       sceCameraGetBacklight,       sceCameraSetBacklight)
DEFINE_CAM_PROP(Nightmode,       nightmode,       sceCameraGetNightmode,       sceCameraSetNightmode)
DEFINE_CAM_PROP(ExposureCeiling, exposureCeiling, sceCameraGetExposureCeiling, sceCameraSetExposureCeiling)
DEFINE_CAM_PROP(AutoControlHold, autoControlHold, sceCameraGetAutoControlHold, sceCameraSetAutoControlHold)
