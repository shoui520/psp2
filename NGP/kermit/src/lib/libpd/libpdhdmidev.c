/*
 * NGP/kermit/src/lib/libpd/libpdhdmidev.c
 *
 * Factory HDMI transmitter configuration, HDCP, AKSV check, and CEC test
 * wrappers over ScePdHdmi and SceVshBridge.
 */

#include "libpd.h"

#define PD_HDMI_ERR_AKSV ((int)0x80EE5401)

typedef struct PdHdmiAudioCfg {
	SceUInt16 enable;
	SceUInt16 format;
	SceUInt16 channels;
	SceUInt16 sampleRate;
	SceUInt16 bitWidth;
	SceUInt16 reserved0;
	SceUInt8  reserved1;
	SceUInt8  pad;
	SceUInt16 reserved2;
	SceUInt16 reserved3;
} PdHdmiAudioCfg;

static int s_hdcpMode = 0;

int pdLibHdmiDevGetDeviceId(SceUInt32 *devId)
{
	return ScePdHdmi_4E59C99B(devId);
}

int pdLibHdmiDevSetAudioConfig(int sampleRate)
{
	PdHdmiAudioCfg cfg;
	int ret;

	memset(&cfg, 0, sizeof(cfg));
	cfg.enable     = 1;
	cfg.format     = 1;
	cfg.channels   = 2;
	cfg.sampleRate = (SceUInt16)sampleRate;
	cfg.bitWidth   = 2;

	ret = ScePdHdmi_CB3A360C(&cfg);
	if (ret < 0)
		PD_LOG_ERR("libpdhdmidev.c", 46, "scePdHdmiSetAudioConfig : 0x%08x\n", ret);
	return ret;
}

int pdLibHdmiDevSetVideoConfig(int cfgPtr)
{
	int ret;

	if (cfgPtr == 0) {
		PD_LOG_ERR("libpdhdmidev.c", 75, "Parameter Error\n");
		return SCE_PD_ERROR_INVALID_ARG;
	}

	ret = ScePdHdmi_C09E075B(cfgPtr);
	if (ret < 0)
		PD_LOG_ERR("libpdhdmidev.c", 82, "scePdHdmiSetVideoConfig : 0x%08x\n", ret);
	return ret;
}

int pdLibHdmiDevSetHdcpMode(int enable)
{
	int ret = ScePdHdmi_88EAB9B2(enable);
	if (ret < 0)
		PD_LOG_ERR("libpdhdmidev.c", 100, "scePdHdmiSetHDCPMode : 0x%08x\n", ret);
	else
		s_hdcpMode = enable;
	return ret;
}

int pdLibHdmiDevGetHdcpMode(void)
{
	return s_hdcpMode;
}

int pdLibHdmiDevCheckAksv(void *aksvBuf)
{
	int ret = ScePdHdmi_BFF0BA43(aksvBuf);
	if (ret < 0) {
		PD_LOG_ERR("libpdhdmidev.c", 131, "scePdHdmiCheckAKSV : 0x%08x\n", PD_HDMI_ERR_AKSV);
		return PD_HDMI_ERR_AKSV;
	}
	return ret;
}

int pdLibHdmiDevTestCecPolling(void)
{
	int ret = vshHdmiEnableCec(1);
	if (ret < 0) {
		PD_LOG_ERR("libpdhdmidev.c", 153, "ret=0x%08x\n", ret);
		return ret;
	}
	ret = vshHdmiCecCmdForcedPollingMsg();
	if (ret < 0)
		PD_LOG_ERR("libpdhdmidev.c", 160, "ret=0x%08x\n", ret);
	return ret;
}

int pdLibHdmiCheckAKSV(void)
{
	SceUInt8 aksv[8];
	memset(aksv, 0, sizeof(aksv));
	return pdLibHdmiDevCheckAksv(aksv);
}

int pdLibHdmiStartSpdif(int sampleRate)
{
	return pdLibHdmiDevSetAudioConfig(sampleRate);
}
