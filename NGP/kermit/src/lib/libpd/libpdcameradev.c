/*
 * NGP/kermit/src/lib/libpd/libpdcameradev.c
 *
 * Factory camera device control wrapping ScePdCamera and SceCamera.
 */

#include "libpd.h"

#define PD_CAM_ERR_PARAM ((int)0x80EE4801)

typedef struct PdCameraTuning {
	int sharpnessOff;
	int noiseReduction;
	int imageQuality;
} PdCameraTuning;

static PdCameraTuning s_camTuning[2];

int pdLibCameraDevModuleStart(void)
{
	int ret;

	ret = sceKernelGetProcessId();
	if (ret < 0) {
		PD_LOG_ERR("libpdcameradev.c", 203, "ret=0x%08x\n", ret);
		PD_LOG_ERR("libpdcameradev.c", 126, "ret=0x%x\n", ret);
		return 1;
	}

	ret = ScePdCamera_72E42086();
	if (ret < 0) {
		PD_LOG_ERR("libpdcameradev.c", 210, "ret=0x%08x\n", ret);
		PD_LOG_ERR("libpdcameradev.c", 126, "ret=0x%x\n", ret);
		return 1;
	}

	ret = SceCamera_99B5FB62(1, 0);
	if (ret < 0) {
		PD_LOG_ERR("libpdcameradev.c", 216, "ret=0x%08x\n", ret);
		PD_LOG_ERR("libpdcameradev.c", 126, "ret=0x%x\n", ret);
		return 1;
	}
	return SCE_OK;
}

int pdLibCameraDevInit(void)
{
	int ret = sceKernelGetProcessId();
	if (ret < 0) {
		PD_LOG_ERR("libpdcameradev.c", 203, "ret=0x%08x\n", ret);
		return ret;
	}
	ret = ScePdCamera_72E42086();
	if (ret < 0) {
		PD_LOG_ERR("libpdcameradev.c", 210, "ret=0x%08x\n", ret);
		return ret;
	}
	ret = SceCamera_99B5FB62(1, 0);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 216, "ret=0x%08x\n", ret);
	return ret;
}

int pdLibCameraDevReadReg(int devnum, SceUInt16 reg, SceUInt16 *val)
{
	return ScePdCamera_4323AC5A(devnum, reg, val);
}

int pdLibCameraDevWriteReg(int devnum, SceUInt16 reg, SceUInt16 val)
{
	int ret = ScePdCamera_3A94C23E(devnum, reg, val);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 261, "ret=0x%x\n", ret);
	return ret;
}

int pdLibCameraDevPowerCtrl(int enable)
{
	SceUInt32 hwInfo = (SceUInt32)ScePdPower_0C1BD4E1();
	int ret;

	PD_LOG_DBG("libpdcameradev.c", 282, "scePdGetHarfwareInfo = 0x%08x\n", hwInfo);
	if (((hwInfo >> 20) & 0xFu) > 3u && hwInfo == 0x102500u)
		return SCE_OK;

	ret = ScePdPower_2CB4D509(enable);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 287, "ret=0x%0x\n", ret);
	return ret;
}

int pdLibCameraDevSelectActive(int devnum)
{
	int ret = ScePdCamera_E9D6E598(devnum == 1 ? 1 : 0);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 311, "ret=0x%0x\n", ret);
	return ret;
}

int pdLibCameraDevGetSharpnessOff(SceUInt32 devnum, int *level)
{
	int ret;
	if (devnum > 1 || level == SCE_NULL) {
		PD_LOG_ERR("libpdcameradev.c", 344, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	ret = sceCameraGetSharpnessOff((int)devnum, level);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 356, "ret=0x%x\n", ret);
	else
		s_camTuning[devnum].sharpnessOff = *level;
	return ret;
}

int pdLibCameraDevSetSharpnessOff(SceUInt32 devnum, int level)
{
	int ret;
	if (devnum > 1) {
		PD_LOG_ERR("libpdcameradev.c", 389, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	ret = sceCameraSetSharpnessOff((int)devnum, level);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 396, "ret=0x%x\n", ret);
	else
		s_camTuning[devnum].sharpnessOff = level;
	return ret;
}

int pdLibCameraDevGetNoiseReduction(SceUInt32 devnum, int *level)
{
	int ret;
	if (devnum > 1 || level == SCE_NULL) {
		PD_LOG_ERR("libpdcameradev.c", 430, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	ret = sceCameraGetNoiseReduction((int)devnum, level);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 441, "ret=0x%x\n", ret);
	else
		s_camTuning[devnum].noiseReduction = *level;
	return ret;
}

int pdLibCameraDevSetNoiseReduction(SceUInt32 devnum, int level)
{
	int ret;
	if (devnum > 1) {
		PD_LOG_ERR("libpdcameradev.c", 474, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	ret = sceCameraSetNoiseReduction((int)devnum, level);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 480, "ret=0x%x\n", ret);
	else
		s_camTuning[devnum].noiseReduction = level;
	return ret;
}

int pdLibCameraDevGetImageQuality(SceUInt32 devnum, int *level)
{
	int ret;
	if (devnum > 1 || level == SCE_NULL) {
		PD_LOG_ERR("libpdcameradev.c", 514, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	ret = sceCameraGetImageQuality((int)devnum, level);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 525, "ret=0x%x\n", ret);
	else
		s_camTuning[devnum].imageQuality = *level;
	return ret;
}

int pdLibCameraDevSetImageQuality(SceUInt32 devnum, int level)
{
	int ret;
	if (devnum > 1) {
		PD_LOG_ERR("libpdcameradev.c", 558, "ret=0x%x\n", PD_CAM_ERR_PARAM);
		return PD_CAM_ERR_PARAM;
	}
	ret = sceCameraSetImageQuality((int)devnum, level);
	if (ret < 0)
		PD_LOG_ERR("libpdcameradev.c", 564, "ret=0x%x\n", ret);
	else
		s_camTuning[devnum].imageQuality = level;
	return ret;
}
