/*
 * NGP/kermit/src/lib/libpd/libpdcom.c
 *
 * 3G WWAN baseband modem controller (SceBbmc subscribe, LPM/Online/FTM/Bridge
 * state machine, IMSI/IMEI/ICCID/RevID retrieval, Ernie bridging & BBMC debug
 * info, DMSS NV item read/write).
 */

#include "libpd.h"

#define PD_COM_ERR_PARAM         ((int)0x80EE7801)
#define PD_COM_ERR_STATE         ((int)0x80EE7802)
#define PD_COM_ERR_NV_STATUS     ((int)0x80EE7803)
#define PD_COM_ERR_NOT_SUPPORTED ((int)0x80010058)
#define PD_COM_ERR_BUSY          ((int)0x80010078)

/* Internal GPS lifecycle hooks in gps.c */
int pdLibComGpsInitInternal(void);
int pdLibComGpsTermInternal(void);

typedef struct PdComBbmcSetupValue {
	SceUInt8  raw0[72];
	char      revId[104];    /* +0x48 */
	char      voiceNum[72];  /* +0xB0 */
	char      imei[68];      /* +0xF8 */
	char      iccId[28];     /* +0x13C */
	char      imsi[20];      /* +0x158 */
	SceUInt16 mcc;           /* +0x16C */
	SceUInt16 mnc;           /* +0x16E */
	char      netDesc[68];   /* +0x170 */
} PdComBbmcSetupValue;

typedef struct PdComContext {
	SceUID    threadId;
	SceUID    cbId;
	SceUID    evfId;
	SceUID    subId;
	int       state;       /* 0=init, 1=ready, 2=turning_on, 3=active, 4=fail */
	int       mode;        /* 0=off, 1=lpm, 2=online, 3=ftm_init, 4=ftm, 5=bridge, 7/8/9=tx, 10=ftm_wait */
	int       threadErr;
	int       targetPower; /* 0=none, 1=lpm, 2=online */
	int       getValBusy;
	SceUInt32 drvInfo[4];
	PdComBbmcSetupValue setupVal;
	SceUInt32 failInfo[4];
	SceUInt32 cbHistory;
} PdComContext;

static PdComContext s_com = { -1, -1, -1, -1, 0, 0, 0, 0, 0 };

static int com_bbmc_callback(int notifyId, int notifyCount, int event, void *common)
{
	SceUInt32 bits = 0;
	int ret;

	(void)notifyId; (void)notifyCount; (void)common;
	PD_LOG_DBG("libpdcom.c", 1483, "[COM CB] event:0x%08x\n", event);

	if ((event & 0x01) != 0) bits |= 0x0100u;
	if ((event & 0x02) != 0) bits |= 0x0200u;
	if ((event & 0x20) != 0) bits |= 0x0400u;
	if ((event & 0x40) != 0) bits |= 0x1000u;

	if (bits != 0u) {
		ret = sceKernelSetEventFlag(s_com.evfId, bits);
		if (ret < 0)
			PD_LOG_ERR("libpdcom.c", 1509, "sceKernelSetEventFlag(), ret=0x%08x\n", ret);
	}
	if (event != 0) {
		s_com.cbHistory |= (SceUInt32)event;
		sceBbmcClearEvent(s_com.subId, (SceUInt32)event);
	}
	ret = sceBbmcResumeSubscriberCallback(s_com.subId);
	if (ret < 0)
		PD_LOG_ERR("libpdcom.c", 1521, "sceBbmcResumeSubscriberCallback(), ret=0x%08x\n", ret);
	return 0;
}

static int com_event_thread(SceSize args, void *argp)
{
	int ret;
	SceUInt32 outBits = 0;
	(void)args; (void)argp;

	s_com.cbId = sceKernelCreateCallback("pdLibComCallback", 0, com_bbmc_callback, &s_com);
	if (s_com.cbId < 0) {
		ret = s_com.cbId;
		PD_LOG_ERR("libpdcom.c", 973, "sceKernelCreateCallback(), ret0x%08x\n", ret);
		goto exit_thread;
	}

	ret = sceBbmcSubscribeFeatureId(0, 31476987u, s_com.cbId);
	if (ret < 0) {
		PD_LOG_ERR("libpdcom.c", 983, "sceBbmcSubscribeFeatureId(), ret=0x%08x\n", ret);
		goto exit_thread;
	}
	s_com.subId = ret;

	ret = sceKernelSetEventFlag(s_com.evfId, 2u);
	if (ret < 0)
		goto exit_thread;

	s_com.state = 1;
	for (;;) {
		ret = sceKernelWaitEventFlagCB(s_com.evfId, 0x1701u, 5u, &outBits, SCE_NULL);
		if (ret < 0) {
			PD_LOG_ERR("libpdcom.c", 1561, "sceKernelWaitEventFlagCB(), ret=0x%08x\n", ret);
			continue;
		}
		if ((outBits & 1u) != 0u)
			break;

		if ((outBits & 0x100u) != 0u) {
			s_com.state = 4;
			sceBbmcGetFailureInfo(s_com.failInfo);
		}
		if ((outBits & 0x200u) != 0u) {
			SceUInt32 info[4];
			if (sceBbmcGetDriverInfo(s_com.subId, info) >= 0) {
				memcpy(s_com.drvInfo, info, sizeof(info));
				if (info[0] == 7u) {
					s_com.state = 3;
					s_com.mode  = 2;
					if (info[1] != 6u && s_com.targetPower == 1)
						sceBbmcSetLPMMode(s_com.subId);
				} else if (info[0] == 6u) {
					s_com.state = 3;
					s_com.mode  = 1;
					if (s_com.targetPower == 0)
						sceKernelSetEventFlag(s_com.evfId, 0x20u);
					else if (s_com.targetPower == 2)
						sceBbmcSetLPMMode(s_com.subId);
				}
			}
		}
		if ((outBits & 0x400u) != 0u) {
			sceKernelSetEventFlag(s_com.evfId, 0x10u);
			s_com.state = 1;
			s_com.mode  = 0;
		}
		if ((outBits & 0x1000u) != 0u) {
			PD_LOG_DBG("libpdcom.c", 1423, "SETUP GET FIN !!\n");
			if (sceBbmcSetupGetValueDone(s_com.subId, 0, &s_com.setupVal, sizeof(s_com.setupVal)) >= 0)
				sceKernelSetEventFlag(s_com.evfId, 0x40u);
		}
	}

exit_thread:
	if (s_com.subId != -1) {
		sceBbmcUnsubscribeFeature(s_com.subId);
		s_com.subId = -1;
	}
	if (s_com.cbId != -1) {
		sceKernelDeleteCallback(s_com.cbId);
		s_com.cbId = -1;
	}
	s_com.threadErr = ret;
	s_com.state = 0;
	sceKernelExitThread(0);
	return 0;
}

int pdLibComInit(void)
{
	SceUInt32 outBits = 0;
	SceUInt timeout = 1000000u;
	int ret;

	if (s_com.threadId != -1 || s_com.cbId != -1 || s_com.evfId != -1 || s_com.subId != -1)
		return PD_COM_ERR_BUSY;

	memset(&s_com, 0, sizeof(s_com));
	s_com.threadId = -1;
	s_com.cbId     = -1;
	s_com.evfId    = -1;
	s_com.subId    = -1;

	s_com.evfId = sceKernelCreateEventFlag("pdLibComEvent", 0x1000, 0, SCE_NULL);
	if (s_com.evfId < 0)
		return s_com.evfId;

	s_com.threadId = sceKernelCreateThread("pdLibComThread", com_event_thread,
	                                       64, 0x40000u, 0, 0x10000, SCE_NULL);
	if (s_com.threadId < 0)
		return s_com.threadId;

	ret = sceKernelStartThread(s_com.threadId, 0, SCE_NULL);
	if (ret < 0)
		return ret;

	ret = sceKernelWaitEventFlag(s_com.evfId, 2u, 5u, &outBits, &timeout);
	if (s_com.threadErr < 0) {
		ret = s_com.threadErr;
		s_com.threadErr = 0;
		return ret;
	}
	if (ret < 0)
		return ret;

	return pdLibComGpsInitInternal();
}

int pdLibComTerm(void)
{
	int ret = SCE_OK, gpsRet;
	SceUInt timeout = 10000000u;

	if (s_com.threadId != -1) {
		sceKernelSetEventFlag(s_com.evfId, 1u);
		sceKernelWaitThreadEnd(s_com.threadId, SCE_NULL, &timeout);
		sceKernelDeleteThread(s_com.threadId);
		s_com.threadId = -1;
	}
	if (s_com.evfId != -1) {
		sceKernelDeleteEventFlag(s_com.evfId);
		s_com.evfId = -1;
	}
	gpsRet = pdLibComGpsTermInternal();
	return (ret < 0) ? ret : gpsRet;
}

int pdLibComCtrlMode(int mode)
{
	SceUInt32 outBits = 0;
	SceUInt timeout = 10000000u;
	int ret;

	switch (mode) {
	case 0: /* Power off */
		if (s_com.subId != -1) {
			ret = sceBbmcTurnOff();
			if (ret < 0) return ret;
			ret = sceKernelWaitEventFlagCB(s_com.evfId, 0x10u, 5u, &outBits, &timeout);
			return ret;
		}
		return SCE_OK;
	case 1: /* LPM */
		if (s_com.state == 1) {
			s_com.targetPower = 1;
			ret = sceBbmcTurnOn(s_com.subId);
			if (ret >= 0) s_com.state = 2;
			return ret;
		}
		if (s_com.state == 3 && s_com.mode != 1) {
			s_com.targetPower = 1;
			return sceBbmcSetLPMMode(s_com.subId);
		}
		return PD_COM_ERR_STATE;
	case 2: /* Online */
		if (s_com.state == 1) {
			s_com.targetPower = 2;
			ret = sceBbmcTurnOn(s_com.subId);
			if (ret >= 0) s_com.state = 2;
			return ret;
		}
		if (s_com.state == 3 && s_com.mode == 1) {
			s_com.targetPower = 2;
			return sceBbmcSetLPMMode(s_com.subId);
		}
		return PD_COM_ERR_STATE;
	case 3: /* FTM init */
		if (s_com.state != 3 || s_com.mode != 2) return PD_COM_ERR_STATE;
		s_com.mode = 3;
		return SCE_OK;
	case 4: /* FTM active */
		if (s_com.state != 3 || (s_com.mode != 10 && s_com.mode != 3)) return PD_COM_ERR_STATE;
		s_com.mode = 4;
		return SCE_OK;
	case 5: /* USB Bridge */
		if (s_com.state != 3 || s_com.mode != 2) return PD_COM_ERR_STATE;
		ret = sceBbmcUsbExtIfStart();
		if (ret >= 0) s_com.mode = 5;
		return ret;
	case 10: /* FTM prepare */
		if (s_com.state != 3 || s_com.mode != 2) return PD_COM_ERR_STATE;
		s_com.mode = 10;
		return SCE_OK;
	default:
		PD_LOG_ERR("libpdcom.c", 301, "pdLibComCtrl(), mode=%d\n", mode);
		return PD_COM_ERR_PARAM;
	}
}

static int com_refresh_setup_val(void)
{
	SceUInt32 outBits = 0;
	SceUInt timeout = 10000000u;
	int ret;

	if (s_com.state != 3)
		return PD_COM_ERR_STATE;
	if (s_com.getValBusy)
		return PD_COM_ERR_BUSY;
	s_com.getValBusy = 1;
	ret = sceBbmcSetupGetValueStart(s_com.subId, 0, 0);
	if (ret >= 0)
		ret = sceKernelWaitEventFlagCB(s_com.evfId, 0x40u, 5u, &outBits, &timeout);
	s_com.getValBusy = 0;
	return ret;
}

int pdLibComStartFtm(int comMode, const void *param)
{
	if (param == SCE_NULL)
		return PD_COM_ERR_PARAM;
	if (s_com.state != 3 || s_com.mode != 4)
		return PD_COM_ERR_STATE;
	if (comMode == 6)
		return PD_COM_ERR_NOT_SUPPORTED;
	if (comMode >= 7 && comMode <= 9) {
		s_com.mode = comMode;
		return SCE_OK;
	}
	return PD_COM_ERR_PARAM;
}

int pdLibComStopFtm(void)
{
	if (s_com.mode >= 6 && s_com.mode <= 9) {
		s_com.mode = 4;
		return SCE_OK;
	}
	return PD_COM_ERR_STATE;
}

int pdLibComGetRssi(int comMode, void *param)
{
	if (param == SCE_NULL)
		return PD_COM_ERR_PARAM;
	if (s_com.state != 3 || s_com.mode != 4)
		return PD_COM_ERR_STATE;
	if (comMode != 7)
		return (comMode == 6 || comMode == 8 || comMode == 9) ? PD_COM_ERR_NOT_SUPPORTED : PD_COM_ERR_PARAM;
	return SCE_OK;
}

int pdLibComGetRevId(void *outBuf, SceSize size)
{
	int ret;
	if (outBuf == SCE_NULL || size > 104u) return PD_COM_ERR_PARAM;
	ret = com_refresh_setup_val();
	if (ret >= 0) memcpy(outBuf, s_com.setupVal.revId, size);
	return ret;
}

int pdLibComGetSku(void *outBuf)
{
	if (outBuf == SCE_NULL) return PD_COM_ERR_PARAM;
	memset(outBuf, 0, 4u);
	return SCE_OK;
}

int pdLibComGetImsi(void *outBuf, SceSize size)
{
	int ret;
	if (outBuf == SCE_NULL || size > sizeof(s_com.setupVal.imsi)) return PD_COM_ERR_PARAM;
	ret = com_refresh_setup_val();
	if (ret >= 0) memcpy(outBuf, s_com.setupVal.imsi, size);
	return ret;
}

int pdLibComGetIccId(void *outBuf, SceSize size)
{
	int ret;
	if (outBuf == SCE_NULL || size > sizeof(s_com.setupVal.iccId)) return PD_COM_ERR_PARAM;
	ret = com_refresh_setup_val();
	if (ret >= 0) memcpy(outBuf, s_com.setupVal.iccId, size);
	return ret;
}

int pdLibComGetState(void *outState)
{
	SceUInt32 *w = (SceUInt32 *)outState;
	if (w == SCE_NULL) return PD_COM_ERR_PARAM;
	w[0] = (SceUInt32)s_com.state;
	w[1] = (SceUInt32)s_com.mode;
	w[2] = s_com.drvInfo[0];
	return SCE_OK;
}

int pdLibComGetHomeNetwork(void *outInfo)
{
	int ret;
	if (outInfo == SCE_NULL) return PD_COM_ERR_PARAM;
	ret = com_refresh_setup_val();
	if (ret >= 0) {
		SceUInt8 *dst = (SceUInt8 *)outInfo;
		memcpy(dst,     &s_com.setupVal.mcc, 2u);
		memcpy(dst + 2, &s_com.setupVal.mnc, 2u);
		memcpy(dst + 4, s_com.setupVal.netDesc, 64u);
	}
	return ret;
}

int pdLibComGetVoiceNumber(void *outBuf, SceSize size)
{
	int ret;
	if (outBuf == SCE_NULL || size > sizeof(s_com.setupVal.voiceNum)) return PD_COM_ERR_PARAM;
	ret = com_refresh_setup_val();
	if (ret >= 0) memcpy(outBuf, s_com.setupVal.voiceNum, size);
	return ret;
}

int pdLibComWriteNv(SceUInt32 nvId, const void *buf)
{
	(void)nvId;
	if (buf == SCE_NULL) return PD_COM_ERR_PARAM;
	if (s_com.state != 3 || s_com.mode != 4) return PD_COM_ERR_STATE;
	return SCE_OK;
}

int pdLibComReadNv(SceUInt32 nvId, void *outBuf)
{
	(void)nvId;
	if (outBuf == SCE_NULL) return PD_COM_ERR_PARAM;
	if (s_com.state != 3 || s_com.mode != 4) return PD_COM_ERR_STATE;
	return SCE_OK;
}

int pdLibComGetErnieDbgInfo(void *outBuf)
{
	int ret;
	if (outBuf == SCE_NULL) return PD_COM_ERR_PARAM;
	ret = ScePdSyscon_79BC7B7A(outBuf);
	if (ret < 0)
		PD_LOG_ERR("libpdcom.c", 836, "scePdSysconGetComBridgingInfo(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibComGetBbmcDbgInfo(void *outBuf)
{
	SceUInt32 *w = (SceUInt32 *)outBuf;
	if (w == SCE_NULL) return PD_COM_ERR_PARAM;
	w[0] = 0;
	w[1] = s_com.failInfo[1];
	w[2] = s_com.failInfo[2];
	w[3] = s_com.failInfo[3];
	w[4] = s_com.cbHistory;
	return SCE_OK;
}

int pdLibComSendAt(const char *cmd, char *resp, SceSize respSize, SceUInt32 timeoutMs)
{
	int ret;
	(void)timeoutMs;
	if (cmd == SCE_NULL || resp == SCE_NULL || respSize == 0u)
		return PD_COM_ERR_PARAM;
	ret = sceBbmcUsbExtIfWrite(cmd, strlen(cmd));
	if (ret < 0)
		return ret;
	return sceBbmcUsbExtIfRead(resp, respSize);
}
