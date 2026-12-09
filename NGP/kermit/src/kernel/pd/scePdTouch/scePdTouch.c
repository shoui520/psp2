#include "pd_common.h"

/* SceSysconPacket layout used by touch syscon commands (0x80 bytes) */
typedef struct ScePdTouchSysconPacket {
	SceUInt8 header[0x10];
	SceUInt8 tx[0x20];
	SceUInt8 rx[0x24];
	void *extraBuf;
	SceSize extraSize;
	SceUInt8 reserved[0x24];
} ScePdTouchSysconPacket;

typedef struct ScePdTouchDeviceInfo {
	SceUInt16 info[4];
} ScePdTouchDeviceInfo;

typedef struct ScePdTouchVendorInfo {
	SceUInt8 data[20];
} ScePdTouchVendorInfo;

typedef struct ScePdTouchFwPacket {
	SceUInt16 addrLo;
	SceUInt16 addrHi;
	SceUInt8 dataLen;
	SceUInt8 data[23];
} ScePdTouchFwPacket;

typedef struct ScePdTouchRawReq {
	SceUInt8 port;
	SceUInt8 mode;
	SceUInt16 offset;
	SceUInt8 param4;
	SceUInt8 param5;
} ScePdTouchRawReq;

/* Imported SceSysconForDriver functions */
extern int SceSysconForDriver_030D447F(void *outBuf);
extern int SceSysconForDriver_0396BA09(void);
extern int SceSysconForDriver_1C5D466C(SceUInt32 reg, SceUInt8 *buf, SceUInt32 len);
extern int SceSysconForDriver_23558805(void);
extern int sceSysconCtrlDeviceReset(SceUInt32 device, SceUInt32 mode);
extern int SceSysconForDriver_6D408E30(SceUInt32 reg, SceUInt8 *buf, SceUInt32 len);
extern int SceSysconForDriver_856DFC0E(SceUInt32 reg, const SceUInt8 *buf, SceUInt32 len);
extern int SceSysconForDriver_998ECD6D(SceUInt32 *outVal);
extern int sceSysconCmdExec(ScePdTouchSysconPacket *pkt, SceUInt32 flags);
extern int SceSysconForDriver_9B6B8BB9(SceUInt32 *outVal);
extern int SceSysconForDriver_C4A61241(SceUInt32 *outVal);
extern int SceSysconForDriver_CEE2B8F7(SceUInt32 *outVal);
extern int SceSysconForDriver_E38045F5(SceUInt32 reg, const SceUInt8 *buf, SceUInt32 len);
extern int sceSysconGetTouchpanelDeviceInfo(ScePdTouchDeviceInfo *outInfo);

/* Imported SceTouchForDriver functions */
extern int SceTouchForDriver_062A11A2(void);
extern int SceTouchForDriver_384F6C68(SceUInt32 port);
extern int SceTouchForDriver_423F26D3(void);
extern int sceTouchUpdateRestart(void);
extern int SceTouchForDriver_845E2115(void);
extern int SceTouchForDriver_9C8CCB66(SceUInt32 port);
extern int sceTouchUpdateInit(void);

int module_start(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	return SCE_KERNEL_START_SUCCESS;
}

static int pdTouchGetDeviceInfoInternal(ScePdTouchDeviceInfo *outInfo)
{
	ScePdTouchDeviceInfo localInfo;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outInfo == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceSysconGetTouchpanelDeviceInfo(&localInfo);
		if (ret >= 0) {
			*outInfo = localInfo;
		}
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchGetVendorInfoInternal(ScePdTouchVendorInfo *outInfo)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outInfo == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceSysconForDriver_030D447F(outInfo);
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchReadRegByteInternal(SceUInt32 port, SceUInt32 reg, SceUInt8 *outVal)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_1C5D466C(reg, outVal, 1U);
	} else if (port == 1U) {
		ret = SceSysconForDriver_6D408E30(reg, outVal, 1U);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchWriteRegByteInternal(SceUInt32 port, SceUInt32 reg, const SceUInt8 *inVal)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (inVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_856DFC0E(reg, inVal, 1U);
	} else if (port == 1U) {
		ret = SceSysconForDriver_E38045F5(reg, inVal, 1U);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchReadRegBytesInternal(SceUInt32 port, SceUInt32 reg, SceUInt8 *outBuf, SceUInt32 len)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outBuf == NULL || (len - 1U) > 9U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_1C5D466C(reg, outBuf, len);
	} else if (port == 1U) {
		ret = SceSysconForDriver_6D408E30(reg, outBuf, len);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchWriteRegBytesInternal(SceUInt32 port, SceUInt32 reg, const SceUInt8 *inBuf, SceUInt32 len)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (inBuf == NULL || (len - 1U) > 9U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_856DFC0E(reg, inBuf, len);
	} else if (port == 1U) {
		ret = SceSysconForDriver_E38045F5(reg, inBuf, len);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_F1753EA7(SceUInt32 port, SceUInt32 mode)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 dev = (port != 0U) ? 4U : 8U;
	SceUInt32 resetVal = (mode == 1U) ? 0U : 1U;

	ret = sceSysconCtrlDeviceReset(dev, resetVal);
	sceSyscallLeave(state);
	return ret;
}

static int pdTouchFwCmdA0Internal(SceUInt32 port, SceUInt8 *outStatus)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = (port != 0U) ? 0xB0U : 0xA0U;
	pkt.tx[1] = 3U;
	pkt.tx[2] = 1U;
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		*outStatus = pkt.rx[4];
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchFwCmdA1Internal(SceUInt32 port, SceUInt8 *outStatus)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = (port != 0U) ? 0xB1U : 0xA1U;
	pkt.tx[1] = 3U;
	pkt.tx[2] = 1U;
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		*outStatus = pkt.rx[4];
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchFwCmdA2Internal(SceUInt32 port, const ScePdTouchFwPacket *inPkt, SceUInt8 *outStatus)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = (port != 0U) ? 0xB2U : 0xA2U;
	pkt.tx[1] = 3U;
	pkt.tx[2] = (SceUInt8)(inPkt->dataLen + 6U);
	pkt.tx[3] = (SceUInt8)(inPkt->addrLo & 0xFFU);
	pkt.tx[4] = (SceUInt8)(inPkt->addrLo >> 8);
	pkt.tx[5] = (SceUInt8)(inPkt->addrHi & 0xFFU);
	pkt.tx[6] = (SceUInt8)(inPkt->addrHi >> 8);
	pkt.tx[7] = inPkt->dataLen;
	if (inPkt->dataLen != 0U) {
		memcpy(&pkt.tx[8], inPkt->data, inPkt->dataLen);
	}
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		*outStatus = pkt.rx[6];
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchFwCmdA3Internal(SceUInt32 port, SceUInt16 param, SceUInt8 *outStatus)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = (port != 0U) ? 0xB3U : 0xA3U;
	pkt.tx[1] = 3U;
	pkt.tx[2] = 3U;
	pkt.tx[3] = (SceUInt8)(param & 0xFFU);
	pkt.tx[4] = (SceUInt8)(param >> 8);
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		*outStatus = pkt.rx[6];
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchFwCmdA4Internal(SceUInt32 port, SceUInt8 *outStatus)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = (port != 0U) ? 0xB4U : 0xA4U;
	pkt.tx[1] = 3U;
	pkt.tx[2] = 1U;
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		*outStatus = pkt.rx[3];
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_19EB9114(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceTouchForDriver_062A11A2();
	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_1B7927AB(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceTouchForDriver_845E2115();
	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_0FB13D24(SceUInt32 port)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceTouchForDriver_9C8CCB66(port);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_FFB9AB5D(SceUInt32 port)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = SceTouchForDriver_384F6C68(port);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_4CA60A34(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceTouchUpdateInit();
	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_0F5848A6(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = SceTouchForDriver_423F26D3();
	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_E84C0074(void)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceTouchUpdateRestart();
	sceSyscallLeave(state);
	return ret;
}

static int pdTouchGetCfgAInternal(SceUInt32 port, SceUInt32 *outVal)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_998ECD6D(outVal);
	} else if (port == 1U) {
		ret = SceSysconForDriver_CEE2B8F7(outVal);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_FF1E7736(SceUInt32 port)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port == 0U) {
		ret = SceSysconForDriver_0396BA09();
	} else if (port == 1U) {
		ret = SceSysconForDriver_23558805();
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchGetCfgBInternal(SceUInt32 port, SceUInt32 *outVal)
{
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U) {
		ret = SceSysconForDriver_9B6B8BB9(outVal);
	} else if (port == 1U) {
		ret = SceSysconForDriver_C4A61241(outVal);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchGetPanelIdInternal(SceUInt32 port, SceUInt8 *outBuf, SceSize size)
{
	ScePdTouchSysconPacket pkt;
	SceUInt8 cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outBuf == NULL || size != 8U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U || port == 1U) {
		cmd = (port == 0U) ? 0xA8U : 0xB8U;
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = cmd;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 1U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			memcpy(outBuf, &pkt.rx[4], 8U);
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchGetSelfTestModeInternal(SceUInt32 port, SceUInt32 *outVal)
{
	ScePdTouchSysconPacket pkt;
	SceUInt8 cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else if (port == 0U || port == 1U) {
		cmd = (port == 0U) ? 0xA9U : 0xB9U;
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = cmd;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 3U;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			*outVal = pkt.rx[4];
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_17952C80(SceUInt32 port)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x92U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)port;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_3D3A557D(SceUInt32 port)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x93U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)port;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_2E9F320D(SceUInt32 port, SceUInt8 param)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x94U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 3U;
		pkt.tx[3] = (SceUInt8)port;
		pkt.tx[4] = param;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_245ED490(SceUInt32 port, SceUInt8 param)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x95U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 3U;
		pkt.tx[3] = (SceUInt8)port;
		pkt.tx[4] = param;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchReadRaw34Internal(const ScePdTouchRawReq *req, SceUInt8 *outBuf)
{
	ScePdTouchSysconPacket pkt;
	SceUInt8 extraRx[64];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (req == NULL || outBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x96U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 7U;
		pkt.tx[3] = req->port;
		pkt.tx[4] = req->mode;
		pkt.tx[5] = (SceUInt8)(req->offset & 0xFFU);
		pkt.tx[6] = (SceUInt8)(req->offset >> 8);
		pkt.tx[7] = req->param4;
		pkt.tx[8] = req->param5;
		pkt.extraBuf = extraRx;
		pkt.extraSize = sizeof(extraRx);
		ret = sceSysconCmdExec(&pkt, 0x400U);
		if (ret >= 0) {
			memcpy(outBuf, extraRx, 34U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_1A0EDF60(SceUInt32 port, SceUInt8 param)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x97U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 3U;
		pkt.tx[3] = (SceUInt8)port;
		pkt.tx[4] = param;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchReadRaw18Internal(const ScePdTouchRawReq *req, SceUInt8 *outBuf)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (req == NULL || outBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x98U;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 7U;
		pkt.tx[3] = req->port;
		pkt.tx[4] = req->mode;
		pkt.tx[5] = (SceUInt8)(req->offset & 0xFFU);
		pkt.tx[6] = (SceUInt8)(req->offset >> 8);
		pkt.tx[7] = req->param4;
		pkt.tx[8] = req->param5;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			memcpy(outBuf, &pkt.rx[4], 18U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchReadStatus18Internal(SceUInt32 port, SceUInt8 *outBuf)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x9AU;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 2U;
		pkt.tx[3] = (SceUInt8)port;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			memcpy(outBuf, &pkt.rx[4], 18U);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_1705AD11(SceUInt32 port, SceUInt32 enable)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U || enable > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x9BU;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 3U;
		pkt.tx[3] = (SceUInt8)port;
		pkt.tx[4] = (SceUInt8)enable;
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_634C414B(SceUInt32 port, SceUInt8 param1, SceUInt8 param2, SceUInt16 param3)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (port > 1U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = 0x9CU;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 6U;
		pkt.tx[3] = (SceUInt8)port;
		pkt.tx[4] = param1;
		pkt.tx[5] = param2;
		pkt.tx[6] = (SceUInt8)(param3 & 0xFFU);
		pkt.tx[7] = (SceUInt8)(param3 >> 8);
		ret = sceSysconCmdExec(&pkt, 0U);
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchRunSelfTestInternal(SceUInt32 port, SceUInt32 mode, SceUInt32 *outResult)
{
	ScePdTouchSysconPacket pkt;
	SceUInt8 cmd;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (outResult == NULL || port > 1U || mode > 4U || (((1U << mode) & 0x1BU) == 0U)) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		cmd = (port == 0U) ? 0xA9U : 0xB9U;
		memset(&pkt, 0, sizeof(pkt));
		pkt.tx[0] = cmd;
		pkt.tx[1] = 3U;
		pkt.tx[2] = 3U;
		pkt.tx[3] = (SceUInt8)mode;
		ret = sceSysconCmdExec(&pkt, 0U);
		if (ret >= 0) {
			*outResult = pkt.rx[4];
		}
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchReadCommand9EInternal(SceUInt32 port, SceUInt8 *ioCmd, SceUInt8 *outLen, SceUInt8 *outData)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = 0x9EU;
	pkt.tx[1] = 3U;
	pkt.tx[2] = 3U;
	pkt.tx[3] = (SceUInt8)port;
	pkt.tx[4] = *ioCmd;
	ret = sceSysconCmdExec(&pkt, 0U);
	if (ret >= 0) {
		*ioCmd = pkt.rx[4];
		*outLen = pkt.rx[5];
		memcpy(outData, &pkt.rx[6], pkt.rx[5]);
	}

	sceSyscallLeave(state);
	return ret;
}

static int pdTouchWriteCommand9FInternal(SceUInt32 port, const SceUInt8 *inCmd, const SceUInt8 *inLen, const SceUInt8 *inData)
{
	ScePdTouchSysconPacket pkt;
	SceUInt8 len;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	len = *inLen;
	pkt.tx[0] = 0x9FU;
	pkt.tx[1] = 3U;
	pkt.tx[2] = 8U;
	pkt.tx[3] = (SceUInt8)port;
	pkt.tx[4] = *inCmd;
	pkt.tx[5] = len;
	memcpy(&pkt.tx[6], inData, len);
	pkt.extraBuf = NULL;
	pkt.extraSize = 0U;
	ret = sceSysconCmdExec(&pkt, 0U);

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_F1B036F7(SceUInt8 val)
{
	ScePdTouchSysconPacket pkt;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&pkt, 0, sizeof(pkt));
	pkt.tx[0] = 0xD0U;
	pkt.tx[1] = 8U;
	pkt.tx[2] = 2U;
	pkt.tx[3] = val;
	ret = sceSysconCmdExec(&pkt, 0U);

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_D2617D40(ScePdTouchDeviceInfo *userOutInfo)
{
	ScePdTouchDeviceInfo kInfo;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutInfo == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchGetDeviceInfoInternal(&kInfo);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutInfo, &kInfo, sizeof(kInfo));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_4D51BE0A(ScePdTouchVendorInfo *userOutInfo)
{
	ScePdTouchVendorInfo kInfo;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutInfo == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchGetVendorInfoInternal(&kInfo);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutInfo, &kInfo, sizeof(kInfo));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_56BB8EB5(SceUInt32 port, SceUInt32 reg, SceUInt8 *userOutVal)
{
	SceUInt8 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchReadRegByteInternal(port, reg, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_7C0C1FF2(SceUInt32 port, SceUInt32 reg, const SceUInt8 *userInVal)
{
	SceUInt8 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(&kVal, userInVal, sizeof(kVal));
		if (ret >= 0) {
			ret = pdTouchWriteRegByteInternal(port, reg, &kVal);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_68F44DB5(SceUInt32 port, SceUInt32 reg, SceUInt8 *userOutBuf, SceUInt32 len)
{
	SceUInt8 kBuf[10];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL || (len - 1U) > 9U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(kBuf, 0, sizeof(kBuf));
		ret = pdTouchReadRegBytesInternal(port, reg, kBuf, len);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, len);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_FF6B89BB(SceUInt32 port, SceUInt32 reg, const SceUInt8 *userInBuf, SceUInt32 len)
{
	SceUInt8 kBuf[10];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInBuf == NULL || (len - 1U) > 9U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		memset(kBuf, 0, sizeof(kBuf));
		ret = sceKernelCopyFromUser(kBuf, userInBuf, len);
		if (ret >= 0) {
			ret = pdTouchWriteRegBytesInternal(port, reg, kBuf, len);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_DA51AC7A(SceUInt32 port, const ScePdTouchFwPacket *userInPkt, SceUInt8 *userOutStatus)
{
	ScePdTouchFwPacket kPkt;
	SceUInt8 kStatus;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userInPkt == NULL || userOutStatus == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(&kPkt, userInPkt, sizeof(kPkt));
		if (ret >= 0) {
			ret = pdTouchFwCmdA2Internal(port, &kPkt, &kStatus);
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOutStatus, &kStatus, sizeof(kStatus));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_8BE05B9A(SceUInt32 port, SceUInt8 *userOutStatus)
{
	SceUInt8 kStatus;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutStatus == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchFwCmdA0Internal(port, &kStatus);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutStatus, &kStatus, sizeof(kStatus));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_9375816D(SceUInt32 port, SceUInt8 *userOutStatus)
{
	SceUInt8 kStatus;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutStatus == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchFwCmdA1Internal(port, &kStatus);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutStatus, &kStatus, sizeof(kStatus));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_3DDED8E3(SceUInt32 port, SceUInt16 param, SceUInt8 *userOutStatus)
{
	SceUInt8 kStatus;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutStatus == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchFwCmdA3Internal(port, param, &kStatus);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutStatus, &kStatus, sizeof(kStatus));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_EEDF2132(SceUInt32 port, SceUInt8 *userOutStatus)
{
	SceUInt8 kStatus;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutStatus == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchFwCmdA4Internal(port, &kStatus);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutStatus, &kStatus, sizeof(kStatus));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_A785F985(SceUInt32 port, SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchGetCfgAInternal(port, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_6019B82A(SceUInt32 port, SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchGetCfgBInternal(port, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_F1A98599(SceUInt32 port, SceUInt8 *userOutBuf, SceSize size)
{
	SceUInt8 kBuf[8];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutBuf == NULL || size != 8U) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchGetPanelIdInternal(port, kBuf, size);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kBuf, size);
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_014DF470(SceUInt32 port, SceUInt32 *userOutVal)
{
	SceUInt32 kVal;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutVal == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchGetSelfTestModeInternal(port, &kVal);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutVal, &kVal, sizeof(kVal));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_BC3EBAC4(const ScePdTouchRawReq *userInReq, SceUInt8 *userOutBuf)
{
	ScePdTouchRawReq kReq;
	SceUInt8 kOut[34];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&kReq, 0, sizeof(kReq));
	memset(kOut, 0, sizeof(kOut));
	if (userInReq == NULL || userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(&kReq, userInReq, sizeof(kReq));
		if (ret >= 0) {
			ret = pdTouchReadRaw34Internal(&kReq, kOut);
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_4C2BF081(const ScePdTouchRawReq *userInReq, SceUInt8 *userOutBuf)
{
	ScePdTouchRawReq kReq;
	SceUInt8 kOut[18];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&kReq, 0, sizeof(kReq));
	memset(kOut, 0, sizeof(kOut));
	if (userInReq == NULL || userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(&kReq, userInReq, sizeof(kReq));
		if (ret >= 0) {
			ret = pdTouchReadRaw18Internal(&kReq, kOut);
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_FD64E0E7(const ScePdTouchRawReq *userInReq, SceUInt8 *userOutBuf)
{
	ScePdTouchRawReq kReq;
	SceUInt8 kOut[18];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(&kReq, 0, sizeof(kReq));
	memset(kOut, 0, sizeof(kOut));
	if (userInReq == NULL || userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(&kReq, userInReq, sizeof(kReq));
		if (ret >= 0) {
			ret = pdTouchReadRaw18Internal(&kReq, kOut);
			if (ret >= 0) {
				ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_794D61F6(SceUInt32 port, SceUInt8 *userOutBuf)
{
	SceUInt8 kOut[18];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	memset(kOut, 0, sizeof(kOut));
	if (userOutBuf == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchReadStatus18Internal(port, kOut);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutBuf, kOut, sizeof(kOut));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_B10D70E7(SceUInt32 port, SceUInt32 mode, SceUInt32 *userOutResult)
{
	SceUInt32 kResult = 0U;
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userOutResult == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = pdTouchRunSelfTestInternal(port, mode, &kResult);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userOutResult, &kResult, sizeof(kResult));
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_3F80F2CC(SceUInt32 port, SceUInt8 *userIoCmd, SceUInt8 *userIoLen, SceUInt8 *userOutData)
{
	SceUInt8 kCmd;
	SceUInt8 kLen;
	SceUInt8 kData[4];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	if (userIoCmd == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		ret = sceKernelCopyFromUser(&kCmd, userIoCmd, sizeof(kCmd));
		if (ret >= 0) {
			ret = sceKernelCopyFromUser(&kLen, userIoLen, sizeof(kLen));
			if (ret >= 0) {
				ret = pdTouchReadCommand9EInternal(port, &kCmd, &kLen, kData);
				if (ret >= 0) {
					ret = sceKernelCopyToUser(userIoCmd, &kCmd, sizeof(kCmd));
					if (ret >= 0) {
						ret = sceKernelCopyToUser(userIoLen, &kLen, sizeof(kLen));
						if (ret >= 0) {
							ret = sceKernelCopyToUser(userOutData, kData, sizeof(kData));
						}
					}
				}
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdTouch_D78A1D60(SceUInt32 port, SceUInt8 *userIoCmd, SceUInt8 *userIoLen, const SceUInt8 *userInData)
{
	SceUInt8 kCmd;
	SceUInt8 kLen;
	SceUInt8 kData[4];
	int ret;
	SceUInt32 state = sceSyscallEnter();

	ret = sceKernelCopyFromUser(&kCmd, userIoCmd, sizeof(kCmd));
	if (ret >= 0) {
		ret = sceKernelCopyFromUser(&kLen, userIoLen, sizeof(kLen));
		if (ret >= 0) {
			ret = sceKernelCopyFromUser(kData, userInData, sizeof(kData));
			if (ret >= 0) {
				ret = pdTouchWriteCommand9FInternal(port, &kCmd, &kLen, kData);
				if (ret >= 0) {
					ret = sceKernelCopyToUser(userIoCmd, &kCmd, sizeof(kCmd));
					if (ret >= 0) {
						ret = sceKernelCopyToUser(userIoLen, &kLen, sizeof(kLen));
					}
				}
			}
		}
	}

	sceSyscallLeave(state);
	return ret;
}
