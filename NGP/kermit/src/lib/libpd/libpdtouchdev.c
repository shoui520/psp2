/*
 * NGP/kermit/src/lib/libpd/libpdtouchdev.c
 *
 * Factory Atmel maXTouch & ScePdTouch low-level diagnostics:
 *   - Object table (T-descriptor) discovery & caching
 *   - Device info, config version, unique ID, bootloader firmware update
 *   - Register R/W, power config, hard reset, config update & verify
 *   - Self-test v1 / v2 / v4 (FW & host), 2G reference & delta value reports
 *   - INT pin & config-switch pin checks via ScePdSyscon
 */

#include "libpd.h"

#define PD_TOUCH_MAX_OBJECTS      29
#define PD_TOUCH_ERR_PARAM        ((int)0x80EE6401)
#define PD_TOUCH_ERR_NOT_FOUND    ((int)0x80EE6402)
#define PD_TOUCH_ERR_TIMEOUT      ((int)0x80EE6403)
#define PD_TOUCH_ERR_VERIFY       ((int)0x80EE6404)
#define PD_TOUCH_ERR_SELF_TEST    ((int)0x80EE6405)
#define PD_TOUCH_ERR_FW_HEADER    ((int)0x80EE6410)
#define PD_TOUCH_ERR_INT_PIN      ((int)0x80EE6415)
#define PD_TOUCH_ERR_SW_PIN       ((int)0x80EE6416)

/* External Cypress reference scan implemented in cypress.c */
int pdLibTouchDevCypGetReferenceAll(SceUInt32 port, SceUInt32 cmdMode, void *buf, SceUInt32 bufSize,
                                    SceInt32 *outRows, SceInt32 *outCols);

typedef struct TouchObjDesc {
	SceUInt32 size;
	SceUInt16 offset;
	SceUInt8  type;
	SceUInt8  pad;
} TouchObjDesc;

typedef struct TouchObjTable {
	int          count;
	TouchObjDesc entries[PD_TOUCH_MAX_OBJECTS];
} TouchObjTable;

typedef struct TouchRefThreshold {
	SceInt16 frontMin;
	SceInt16 frontMax;
	SceInt16 backMin;
	SceInt16 backMax;
	SceInt16 deltaMin;
	SceInt16 deltaMax;
} TouchRefThreshold;

static TouchObjTable s_objTables[2];
static TouchRefThreshold s_refThresh = { 0, 32767, 0, 32767, -32768, 32767 };
static int s_touchDevInitialized = 0;

static void clear_object_table(SceUInt32 port)
{
	if (port < 2u) {
		memset(&s_objTables[port], 0, sizeof(s_objTables[port]));
	}
}

static int build_object_table(SceUInt32 port)
{
	SceUInt8 hdr[8];
	SceUInt8 desc[8];
	int i, count, ret;
	SceUInt16 addr = 7;

	PD_LOG_DBG("libpdtouchdev.c", 847, "%s() called\n", "_objectTable_make");
	if (port > 1u) {
		PD_LOG_ERR("libpdtouchdev.c", 851, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	if (s_objTables[port].count != 0)
		return (int)0x80010010;

	ret = ScePdTouch_56BB8EB5((SceUInt8)port, 6, hdr);
	if (ret < 0) {
		PD_LOG_ERR("libpdtouchdev.c", 865, "ret=0x%08x\n", ret);
		return ret;
	}

	count = hdr[0];
	PD_LOG_DBG("libpdtouchdev.c", 868, "elem_num=%d\n", count);
	if (count > PD_TOUCH_MAX_OBJECTS) {
		PD_LOG_ERR("libpdtouchdev.c", 873, "ret=0x%x\n", (int)0x8001000C);
		return (int)0x8001000C;
	}

	for (i = 0; i < count; ++i) {
		ret = ScePdTouch_68F44DB5((SceUInt8)port, addr, desc, 4);
		if (ret < 0) {
			PD_LOG_ERR("libpdtouchdev.c", 889, "ret=0x%08x\n", ret);
			return ret;
		}
		s_objTables[port].entries[i].type   = desc[0];
		s_objTables[port].entries[i].offset = (SceUInt16)((SceUInt16)desc[1] | ((SceUInt16)desc[2] << 8));
		s_objTables[port].entries[i].size   = (SceUInt32)desc[3] + 1u;
		PD_LOG_DBG("libpdtouchdev.c", 902, "(%02d) T%d offset=%d(0x%04x) size=%d\n",
		           i + 1, desc[0], s_objTables[port].entries[i].offset,
		           s_objTables[port].entries[i].offset, (int)s_objTables[port].entries[i].size);
		addr = (SceUInt16)(addr + 6);
	}

	s_objTables[port].count = count;
	return SCE_OK;
}

int pdLibTouchDevFindObject(SceUInt32 port, SceUInt8 objType, SceUInt16 *outOffset, SceUInt32 *outSize)
{
	int i, ret;

	if (port > 1u || outOffset == SCE_NULL || outSize == SCE_NULL) {
		PD_LOG_ERR("libpdtouchdev.c", 723, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	if (s_objTables[port].count == 0) {
		ret = build_object_table(port);
		if (ret < 0) {
			PD_LOG_ERR("libpdtouchdev.c", 734, "ret=0x%08x\n", ret);
			return ret;
		}
	}

	for (i = 0; i < s_objTables[port].count; ++i) {
		if (s_objTables[port].entries[i].type == objType) {
			*outOffset = s_objTables[port].entries[i].offset;
			*outSize   = s_objTables[port].entries[i].size;
			PD_LOG_DBG("libpdtouchdev.c", 750, "T%d offset=%d(0x%04x) size = %d\n",
			           objType, *outOffset, *outOffset, (int)*outSize);
			return SCE_OK;
		}
	}
	return PD_TOUCH_ERR_NOT_FOUND;
}

static int touch_read_bytes(SceUInt32 port, SceUInt16 regAddr, SceUInt8 *buf, SceUInt32 len)
{
	if (len == 1u)
		return ScePdTouch_56BB8EB5((SceUInt8)port, regAddr, buf);
	return ScePdTouch_68F44DB5((SceUInt8)port, regAddr, buf, len);
}

static int touch_write_byte(SceUInt32 port, SceUInt16 regAddr, SceUInt8 val)
{
	return ScePdTouch_7C0C1FF2((SceUInt8)port, regAddr, val);
}

static int touch_write_bytes(SceUInt32 port, SceUInt16 regAddr, const SceUInt8 *buf, SceUInt32 len)
{
	SceUInt32 i;
	int ret;

	if (len == 1u)
		return touch_write_byte(port, regAddr, buf[0]);

	ret = ScePdTouch_DA51AC7A((SceUInt8)port, regAddr, buf, len);
	if (ret < 0) {
		for (i = 0; i < len; ++i) {
			ret = touch_write_byte(port, (SceUInt16)(regAddr + i), buf[i]);
			if (ret < 0)
				return ret;
		}
	}
	return SCE_OK;
}

static int touch_poll_object_zero(SceUInt32 port, SceUInt16 regAddr, int maxPolls, SceUInt32 delayUs)
{
	SceUInt8 val = 0xFF;
	int i, ret;

	for (i = 0; i < maxPolls; ++i) {
		ret = touch_read_bytes(port, regAddr, &val, 1u);
		if (ret < 0)
			return ret;
		if (val == 0u)
			return SCE_OK;
		sceKernelDelayThread(delayUs);
	}
	return PD_TOUCH_ERR_TIMEOUT;
}

static int touch_bootloader_write_frames(SceUInt32 port, const SceUInt8 *fwData, SceUInt32 fwSize)
{
	SceUInt32 offset = 0;
	SceUInt8 status = 0;
	int ret;

	if (fwData == SCE_NULL || fwSize < 4u)
		return PD_TOUCH_ERR_FW_HEADER;

	ret = ScePdTouch_EEDF2132((SceUInt8)port);
	if (ret < 0) {
		PD_LOG_ERR("libpdtouchdev.c", 1210, "enter bootloader failed ret=0x%08x\n", ret);
		return ret;
	}

	while (offset + 2u <= fwSize) {
		SceUInt32 frameLen = ((SceUInt32)fwData[offset] << 8) | fwData[offset + 1u];
		SceUInt32 totalLen = frameLen + 2u;
		if (frameLen == 0u || offset + totalLen > fwSize)
			break;

		ret = ScePdTouch_8BE05B9A((SceUInt8)port, &status);
		if (ret < 0)
			return ret;

		ret = ScePdTouch_9375816D((SceUInt8)port, fwData + offset, totalLen);
		if (ret < 0) {
			PD_LOG_ERR("libpdtouchdev.c", 1245, "bootloader frame write failed off=0x%x ret=0x%08x\n",
			           offset, ret);
			return ret;
		}
		offset += totalLen;
	}

	ret = ScePdTouch_3DDED8E3((SceUInt8)port);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 1265, "exit bootloader failed ret=0x%08x\n", ret);

	clear_object_table(port);
	return ret;
}

int pdLibTouchDevInit(void)
{
	clear_object_table(0);
	clear_object_table(1);
	s_touchDevInitialized = 1;
	return SCE_OK;
}

int pdLibTouchDevTerm(void)
{
	clear_object_table(0);
	clear_object_table(1);
	s_touchDevInitialized = 0;
	return SCE_OK;
}

int pdLibTouchSetPowerConfig(int idleAcq, int activeAcq)
{
	int ret = ScePdSyscon_D0D1B3AE(idleAcq, activeAcq);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 2310, "scePdSysconSetTouchPowerConfig() ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchHardReset(SceUInt32 port)
{
	int ret = ScePdTouch_F1753EA7(port);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 1100, "scePdTouchHardReset(), ret=0x%08x\n", ret);
	sceKernelDelayThread(100000);
	clear_object_table(port);
	return ret;
}

int pdLibTouchDevGetDeviceInfo(SceUInt16 outInfo[4])
{
	int ret;

	if (outInfo == SCE_NULL) {
		PD_LOG_ERR("libpdtouchdev.c", 1842, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}
	ret = ScePdTouch_D2617D40(outInfo);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 1850, "scePdTouchGetDeviceInfo(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevGetDeviceInfoAll(void *outInfo)
{
	int ret;
	int wokeUp = 0;

	if (outInfo == SCE_NULL) {
		PD_LOG_ERR("libpdtouchdev.c", 1910, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = ScePdTouch_4D51BE0A(outInfo);
	if (ret < 0) {
		/* Wake T7 power config if touch IC is asleep and retry */
		if (ScePdSyscon_D0D1B3AE(255, 255) >= 0) {
			wokeUp = 1;
			sceKernelDelayThread(50000);
			ret = ScePdTouch_4D51BE0A(outInfo);
		}
		if (wokeUp)
			ScePdSyscon_D0D1B3AE(0, 0);
	}
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 1955, "scePdTouchGetDeviceInfoAll(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevGetConfigVersion(SceUInt8 port, SceUInt32 *outVer)
{
	int ret;

	if (port > 1u || outVer == SCE_NULL) {
		PD_LOG_ERR("libpdtouchdev.c", 2012, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}
	ret = ScePdTouch_6019B82A(port, outVer);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 2020, "scePdTouchGetConfigVersion(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevGetUniqueId(SceUInt8 port, void *outBuf, SceSize size)
{
	SceUInt32 ernieVer = 0;
	int ret;

	if (port > 1u || outBuf == SCE_NULL || size == 0u) {
		PD_LOG_ERR("libpdtouchdev.c", 2060, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = ScePdPower_7AA95DE9(&ernieVer);
	if (ret >= 0 && ernieVer <= 0x000904FFu) {
		PD_LOG_ERR("libpdtouchdev.c", 2075, "unsupported ernie version 0x%08x\n", ernieVer);
		return (int)0x80010030;
	}

	ret = ScePdTouch_F1A98599(port, outBuf, size);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 2088, "scePdTouchGetUniqueId(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevReadReg(SceUInt8 port, SceUInt16 reg, SceUInt8 *outVal)
{
	int ret;

	if (port > 1u || outVal == SCE_NULL)
		return PD_TOUCH_ERR_PARAM;
	ret = ScePdTouch_56BB8EB5(port, reg, outVal);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 5820, "scePdTouchReadReg(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevWriteReg(SceUInt8 port, SceUInt16 reg, const SceUInt8 *val)
{
	int ret;

	if (port > 1u || val == SCE_NULL)
		return PD_TOUCH_ERR_PARAM;
	ret = ScePdTouch_7C0C1FF2(port, reg, *val);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 5850, "scePdTouchWriteReg(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevResetPort(SceUInt8 port)
{
	int ret;

	if (port > 1u)
		return PD_TOUCH_ERR_PARAM;
	ret = ScePdTouch_FF1E7736(port);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 5890, "scePdTouchResetPort(), ret=0x%08x\n", ret);
	clear_object_table(port);
	return ret;
}

int pdLibTouchDevExecSelfTest(SceUInt8 port, int *outResult)
{
	SceUInt16 devInfo[4];
	SceUInt16 t25Off = 0, t6Off = 0;
	SceUInt32 t25Size = 0, t6Size = 0;
	SceUInt8 statusByte = 0;
	int ret;

	if (port > 1u || outResult == SCE_NULL)
		return PD_TOUCH_ERR_PARAM;

	*outResult = 0;
	memset(devInfo, 0, sizeof(devInfo));
	ret = pdLibTouchDevGetDeviceInfo(devInfo);
	if (ret < 0)
		return ret;

	/* Vendor 0x800A FW 0x21AB uses direct T25 self-test register sequence */
	if (devInfo[port * 2u] == 0x800Au && devInfo[port * 2u + 1u] == 0x21ABu) {
		ret = pdLibTouchDevFindObject(port, 25, &t25Off, &t25Size);
		if (ret < 0)
			return ret;
		ret = pdLibTouchDevFindObject(port, 6, &t6Off, &t6Size);
		if (ret < 0)
			return ret;

		ret = touch_write_byte(port, (SceUInt16)(t25Off + 1u), 0xFEu);
		if (ret < 0)
			return ret;
		sceKernelDelayThread(100000);

		ret = touch_read_bytes(port, t6Off, &statusByte, 1u);
		if (ret < 0)
			return ret;
		*outResult = (int)statusByte;
		return SCE_OK;
	}

	ret = ScePdTouch_014DF470(port, outResult);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 2245, "scePdTouchExecSelfTest(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevExecSelfTest2(SceUInt8 port, int *outResult, int modeFlag, int extra)
{
	SceUInt16 t8Off = 0, t51Off = 0, t34Off = 0;
	SceUInt32 t8Size = 0, t51Size = 0, t34Size = 0;
	SceUInt8 t8Saved = 0;
	SceUInt8 resByte = 0;
	int ret, initRet;

	(void)modeFlag;
	(void)extra;

	if (port > 1u || outResult == SCE_NULL)
		return PD_TOUCH_ERR_PARAM;
	*outResult = 0;

	initRet = ScePdTouch_4CA60A34();
	if (initRet < 0)
		return initRet;

	ret = pdLibTouchSetPowerConfig(-1, 255);
	if (ret < 0)
		goto cleanup;

	ret = pdLibTouchDevFindObject(port, 8, &t8Off, &t8Size);
	if (ret < 0)
		goto cleanup;
	ret = pdLibTouchDevFindObject(port, 51, &t51Off, &t51Size);
	if (ret < 0)
		goto cleanup;
	ret = pdLibTouchDevFindObject(port, 34, &t34Off, &t34Size);
	if (ret < 0)
		goto cleanup;

	ret = touch_read_bytes(port, t8Off, &t8Saved, 1u);
	if (ret < 0)
		goto cleanup;

	ret = touch_write_byte(port, t8Off, 6u);
	if (ret < 0)
		goto cleanup;

	ret = touch_write_byte(port, (SceUInt16)(t51Off + 4u), 1u);
	if (ret < 0)
		goto restore_t8;

	ret = touch_poll_object_zero(port, (SceUInt16)(t51Off + 4u), 100, 10000);
	if (ret < 0)
		goto restore_t8;

	ret = touch_read_bytes(port, (SceUInt16)(t34Off + 112u), &resByte, 1u);
	if (ret < 0)
		goto restore_t8;

	*outResult = (int)resByte;
	if (resByte != 0xFEu) {
		PD_LOG_ERR("libpdtouchdev.c", 3180, "selfTest2 failed result=0x%02x\n", resByte);
		ret = PD_TOUCH_ERR_SELF_TEST;
	}

restore_t8:
	touch_write_byte(port, t8Off, t8Saved);
cleanup:
	ScePdTouch_E84C0074(2);
	ScePdTouch_0F5848A6();
	return ret;
}

static int touch_selftest4_by_fw(SceUInt8 port, SceInt32 *outResult, int param0, int param1,
                                 SceInt32 *outErrCnt, int param2)
{
	SceUInt16 t25Off = 0, t5Off = 0;
	SceUInt32 t25Size = 0, t5Size = 0;
	SceUInt8 msg[16];
	int ret;

	(void)param0;
	(void)param1;
	(void)param2;

	ret = pdLibTouchDevFindObject(port, 25, &t25Off, &t25Size);
	if (ret < 0)
		return ret;
	ret = pdLibTouchDevFindObject(port, 5, &t5Off, &t5Size);
	if (ret < 0)
		return ret;

	ret = touch_write_byte(port, (SceUInt16)(t25Off + 1u), 0xFEu);
	if (ret < 0)
		return ret;

	sceKernelDelayThread(150000);
	memset(msg, 0, sizeof(msg));
	ret = touch_read_bytes(port, t5Off, msg, 8u);
	if (ret < 0)
		return ret;

	*outResult = (SceInt32)msg[1];
	if (outErrCnt != SCE_NULL)
		*outErrCnt = (msg[1] == 0xFEu) ? 0 : 1;
	return (msg[1] == 0xFEu) ? SCE_OK : PD_TOUCH_ERR_SELF_TEST;
}

static int touch_selftest4_by_host(SceUInt8 port, SceInt32 *outResult, int param0, int param1,
                                   SceInt32 *outErrCnt, int param2)
{
	SceInt16 refBuf[256];
	SceInt32 rows = 0, cols = 0;
	int i, total, errCnt = 0, ret;
	SceInt16 lo = (SceInt16)param0;
	SceInt16 hi = (SceInt16)param1;

	(void)param2;
	memset(refBuf, 0, sizeof(refBuf));
	ret = pdLibTouchDevGetReferenceData(port, 0x11u, refBuf, 256, &rows, &cols);
	if (ret < 0)
		return ret;

	total = rows * cols;
	if (total > 256)
		total = 256;
	for (i = 0; i < total; ++i) {
		if (hi > lo && (refBuf[i] < lo || refBuf[i] > hi))
			errCnt++;
	}
	if (outErrCnt != SCE_NULL)
		*outErrCnt = errCnt;
	*outResult = (errCnt == 0) ? 0xFE : 0x17;
	return (errCnt == 0) ? SCE_OK : PD_TOUCH_ERR_SELF_TEST;
}

int pdLibTouchDevExecSelfTest4(SceUInt8 port, SceInt32 *outResult, int param0, int param1,
                               SceInt32 *outErrCnt, int param2)
{
	SceUInt16 devInfo[4];
	int ret;

	if (port > 1u || outResult == SCE_NULL)
		return PD_TOUCH_ERR_PARAM;

	memset(devInfo, 0, sizeof(devInfo));
	ret = pdLibTouchDevGetDeviceInfo(devInfo);
	if (ret < 0)
		return ret;

	if (devInfo[port * 2u + 1u] >= 0x3100u)
		return touch_selftest4_by_fw(port, outResult, param0, param1, outErrCnt, param2);
	return touch_selftest4_by_host(port, outResult, param0, param1, outErrCnt, param2);
}

int pdLibTouchDevGetReferenceValue2G(SceUInt32 port, SceInt16 *outBuf, SceUInt32 maxItems)
{
	SceUInt16 t6Off = 0, t37Off = 0;
	SceUInt32 t6Size = 0, t37Size = 0;
	SceUInt32 totalNodes = (port == 0u) ? (19u * 11u) : (20u * 10u);
	SceUInt32 nodeIdx = 0;
	SceUInt8 pageBuf[130];
	int page, ret;

	if (port > 1u || outBuf == SCE_NULL || maxItems < totalNodes)
		return PD_TOUCH_ERR_PARAM;

	ret = pdLibTouchDevFindObject(port, 6, &t6Off, &t6Size);
	if (ret < 0)
		return ret;
	ret = pdLibTouchDevFindObject(port, 37, &t37Off, &t37Size);
	if (ret < 0)
		return ret;

	/* Diagnostic mode 0x11 = references */
	ret = touch_write_byte(port, (SceUInt16)(t6Off + 5u), 0x11u);
	if (ret < 0)
		return ret;

	for (page = 0; nodeIdx < totalNodes && page < 8; ++page) {
		SceUInt32 n;
		sceKernelDelayThread(10000);
		ret = touch_read_bytes(port, t37Off, pageBuf, 130u);
		if (ret < 0)
			return ret;

		for (n = 0; n < 64u && nodeIdx < totalNodes; ++n) {
			SceUInt16 raw = (SceUInt16)((SceUInt16)pageBuf[2u + n * 2u] |
			                            ((SceUInt16)pageBuf[3u + n * 2u] << 8));
			outBuf[nodeIdx++] = (SceInt16)raw;
		}

		/* Advance to next T37 diagnostic page (cmd 0x01) */
		ret = touch_write_byte(port, (SceUInt16)(t6Off + 5u), 0x01u);
		if (ret < 0)
			return ret;
	}
	return SCE_OK;
}

int pdLibTouchDevGetReferenceData(SceUInt8 port, SceUInt8 mode, void *outBuf, int maxItems,
                                  SceInt32 *outRows, SceInt32 *outCols)
{
	SceUInt16 devInfo[4];
	int ret;

	if (port > 1u || outBuf == SCE_NULL || maxItems <= 0)
		return PD_TOUCH_ERR_PARAM;

	memset(devInfo, 0, sizeof(devInfo));
	if (pdLibTouchDevGetDeviceInfo(devInfo) >= 0 && port == 1u && devInfo[2] == 0x4428u) {
		/* Cypress TrueTouch rear panel */
		SceInt32 rows = 0, cols = 0;
		ret = pdLibTouchDevCypGetReferenceAll(port, mode, outBuf, (SceUInt32)maxItems, &rows, &cols);
		if (outRows != SCE_NULL) *outRows = rows;
		if (outCols != SCE_NULL) *outCols = cols;
		return ret;
	}

	ret = pdLibTouchDevGetReferenceValue2G(port, (SceInt16 *)outBuf, (SceUInt32)maxItems);
	if (ret >= 0) {
		if (outRows != SCE_NULL) *outRows = (port == 0u) ? 19 : 20;
		if (outCols != SCE_NULL) *outCols = (port == 0u) ? 11 : 10;
	}
	return ret;
}

int pdLibTouchDevExecReferenceValueReport(void)
{
	SceUInt8 resp[32];
	int ret;

	memset(resp, 0, sizeof(resp));
	ret = ScePdSyscon_162C2D85(17, resp, sizeof(resp));
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 5140, "scePdSysconExecTouchReport(17) ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevExecDeltaValueReport(SceUInt32 port, SceInt16 *minX, SceInt16 *maxX,
                                      SceInt16 *minY, SceInt16 *maxY, SceInt16 *minZ, SceInt16 *maxZ)
{
	SceUInt8 resp[32];
	int cmd = (port == 0u) ? 18 : 19;
	int ret;

	if (port > 1u)
		return PD_TOUCH_ERR_PARAM;

	memset(resp, 0, sizeof(resp));
	ret = ScePdSyscon_162C2D85(cmd, resp, sizeof(resp));
	if (ret < 0) {
		PD_LOG_ERR("libpdtouchdev.c", 5410, "scePdSysconExecTouchReport(%d) ret=0x%08x\n", cmd, ret);
		return ret;
	}
	if (minX != SCE_NULL) *minX = (SceInt16)((SceUInt16)resp[0] | ((SceUInt16)resp[1] << 8));
	if (maxX != SCE_NULL) *maxX = (SceInt16)((SceUInt16)resp[2] | ((SceUInt16)resp[3] << 8));
	if (minY != SCE_NULL) *minY = (SceInt16)((SceUInt16)resp[4] | ((SceUInt16)resp[5] << 8));
	if (maxY != SCE_NULL) *maxY = (SceInt16)((SceUInt16)resp[6] | ((SceUInt16)resp[7] << 8));
	if (minZ != SCE_NULL) *minZ = (SceInt16)((SceUInt16)resp[8] | ((SceUInt16)resp[9] << 8));
	if (maxZ != SCE_NULL) *maxZ = (SceInt16)((SceUInt16)resp[10] | ((SceUInt16)resp[11] << 8));
	return SCE_OK;
}

int pdLibTouchDevSetReferenceThreshold(SceInt16 fMin, SceInt16 fMax, SceInt16 bMin, SceInt16 bMax,
                                       SceInt16 dMin, SceInt16 dMax)
{
	s_refThresh.frontMin = fMin;
	s_refThresh.frontMax = fMax;
	s_refThresh.backMin  = bMin;
	s_refThresh.backMax  = bMax;
	s_refThresh.deltaMin = dMin;
	s_refThresh.deltaMax = dMax;
	return SCE_OK;
}

int pdLibTouchDevGetReferenceThreshold(SceInt16 *fMin, SceInt16 *fMax, SceInt16 *bMin, SceInt16 *bMax,
                                       SceInt16 *dMin, SceInt16 *dMax)
{
	if (fMin) *fMin = s_refThresh.frontMin;
	if (fMax) *fMax = s_refThresh.frontMax;
	if (bMin) *bMin = s_refThresh.backMin;
	if (bMax) *bMax = s_refThresh.backMax;
	if (dMin) *dMin = s_refThresh.deltaMin;
	if (dMax) *dMax = s_refThresh.deltaMax;
	return SCE_OK;
}

int pdLibTouchDevUpdateConfig(SceUInt8 port, const void *cfgBuf, SceUInt32 cfgSize, int *outStatus)
{
	const SceUInt8 *bytes = (const SceUInt8 *)cfgBuf;
	SceUInt16 t6Off = 0, t38Off = 0;
	SceUInt32 t6Size = 0, t38Size = 0;
	SceUInt32 i;
	int ret;

	if (port > 1u || bytes == SCE_NULL || cfgSize < 3u || (cfgSize % 3u) != 0u)
		return PD_TOUCH_ERR_PARAM;
	if (outStatus != SCE_NULL)
		*outStatus = 0;

	ret = ScePdTouch_4CA60A34();
	if (ret < 0)
		return ret;

	ret = pdLibTouchDevFindObject(port, 6, &t6Off, &t6Size);
	if (ret < 0)
		goto cleanup;
	pdLibTouchDevFindObject(port, 38, &t38Off, &t38Size);

	/* Write 3-byte {addr_lo, addr_hi, val} config triplets */
	for (i = 0; i < cfgSize; i += 3u) {
		SceUInt16 regAddr = (SceUInt16)((SceUInt16)bytes[i] | ((SceUInt16)bytes[i + 1u] << 8));
		ret = touch_write_byte(port, regAddr, bytes[i + 2u]);
		if (ret < 0)
			goto cleanup;
	}

	/* Backup config to NVM (T6+1 = 0x55) and soft reset (T6+0 = 0x01) */
	ret = touch_write_byte(port, (SceUInt16)(t6Off + 1u), 0x55u);
	if (ret < 0)
		goto cleanup;
	sceKernelDelayThread(100000);

	ret = touch_write_byte(port, t6Off, 0x01u);
	if (ret < 0)
		goto cleanup;
	sceKernelDelayThread(100000);

	/* Verify written registers (skipping T38 user-data range) */
	for (i = 0; i < cfgSize; i += 3u) {
		SceUInt16 regAddr = (SceUInt16)((SceUInt16)bytes[i] | ((SceUInt16)bytes[i + 1u] << 8));
		SceUInt8 readBack = 0;
		if (t38Size != 0u && regAddr >= t38Off && regAddr < (SceUInt16)(t38Off + t38Size))
			continue;
		ret = touch_read_bytes(port, regAddr, &readBack, 1u);
		if (ret < 0)
			goto cleanup;
		if (readBack != bytes[i + 2u]) {
			PD_LOG_ERR("libpdtouchdev.c", 6420, "config verify mismatch reg=0x%04x exp=0x%02x got=0x%02x\n",
			           regAddr, bytes[i + 2u], readBack);
			if (outStatus != SCE_NULL)
				*outStatus = -1;
			ret = PD_TOUCH_ERR_VERIFY;
			goto cleanup;
		}
	}

	if (outStatus != SCE_NULL)
		*outStatus = 1;
	ret = SCE_OK;

cleanup:
	ScePdTouch_E84C0074(2);
	ScePdTouch_0F5848A6();
	return ret;
}

int pdLibTouchDevExecIntPinCheck(SceUInt8 port)
{
	int ret;

	if (port > 1u)
		return PD_TOUCH_ERR_PARAM;

	ret = ScePdSyscon_3D0C4FCA(port);
	if (ret < 0) {
		PD_LOG_ERR("libpdtouchdev.c", 6810, "scePdSysconCheckTouchIntPin(%u) ret=0x%08x\n", port, ret);
		return ret;
	}
	ret = ScePdSyscon_3469FB35(port);
	if (ret < 0) {
		PD_LOG_ERR("libpdtouchdev.c", 6830, "scePdSysconClearTouchIntPin(%u) ret=0x%08x\n", port, ret);
		return ret;
	}
	return SCE_OK;
}

int pdLibTouchDevExecIntPinCheckAll(void)
{
	SceUInt16 devInfo[4];
	int hwType, ret;

	ret = pdLibTouchDevExecIntPinCheck(0);
	if (ret < 0)
		return ret;

	/* Skip back panel INT check on USS rev2 with Cypress back panel (vendor 0x4428) */
	hwType = pdLibCommonGetHwType();
	memset(devInfo, 0, sizeof(devInfo));
	if ((hwType & PD_HW_TYPE_USS_REV2) != 0 &&
	    pdLibTouchDevGetDeviceInfo(devInfo) >= 0 &&
	    devInfo[2] == 0x4428u) {
		return SCE_OK;
	}
	return pdLibTouchDevExecIntPinCheck(1);
}

int pdLibTouchDevExecTpConfigSwitchPinCheckALL(void)
{
	int ret = ScePdSyscon_10EA7661();
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 7180, "scePdSysconCheckTpConfigSwPin() ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevCtrlBackTpPowerForDeltaTest(int enable)
{
	int ret = ScePdSyscon_7D2BE0FA(enable);
	if (ret < 0)
		PD_LOG_ERR("libpdtouchdev.c", 7556, "ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevGetStatusFlag(void)
{
	return ScePdTouch_1B7927AB();
}

int pdLibTouchCheckIntPin(void)
{
	return pdLibTouchDevExecIntPinCheckAll();
}

int pdLibTouchCheckSwPin(void)
{
	return pdLibTouchDevExecTpConfigSwitchPinCheckALL();
}

int pdLibTouchGetDeviceInfo(int port, void *info)
{
	(void)port;
	if (info == SCE_NULL)
		return PD_TOUCH_ERR_PARAM;
	return pdLibTouchDevGetDeviceInfoAll(info);
}

int pdLibTouchUpdateFirmware(int port, const void *fwData, SceSize fwSize)
{
	int ret;

	if (port < 0 || port > 1 || fwData == SCE_NULL || fwSize == 0u)
		return PD_TOUCH_ERR_PARAM;

	ret = ScePdTouch_4CA60A34();
	if (ret < 0)
		return ret;

	ret = touch_bootloader_write_frames((SceUInt32)port, (const SceUInt8 *)fwData, (SceUInt32)fwSize);
	ScePdTouch_E84C0074(2);
	ScePdTouch_0F5848A6();
	return ret;
}

int pdLibTouchUpdateFirm(SceUInt8 port, const void *fwBuf, SceUInt32 fwSize, int *outStatus)
{
	int ret = pdLibTouchUpdateFirmware((int)port, fwBuf, fwSize);
	if (outStatus != SCE_NULL)
		*outStatus = ret;
	return ret;
}

int pdLibTouchSetJigMode(int enable)
{
	return enable ? ScePdTouch_4CA60A34() : ScePdTouch_0F5848A6();
}
