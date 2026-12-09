/*
 * NGP/kermit/src/lib/libpd/libpdmotiondev.c
 *
 * Factory Barkley STM32 motion controller device library:
 *   - Frame I/O, hardware info, register access
 *   - Syscon block storage transaction read/write (64-byte chunks)
 *   - Barkley sensor packet (type 0x02) unpacking
 */

#include "libpd.h"

#define PD_MOTION_ERR_TIMEOUT       ((int)0x80EE5C01)
#define PD_MOTION_ERR_PACKET_ID     ((int)0x80EE5C02)
#define PD_MOTION_ERR_NULL_ARG      ((int)0x80EE5C03)
#define PD_MOTION_ERR_UNSUPPORTED   ((int)0x80EE5C04)

int sceMotionDevGetDeviceInfo(void *deviceInfo);

typedef struct PdMotionCalibSetReq {
	SceUInt8  sensor;
	SceUInt8  axis;
	SceInt16  offset;
	SceInt32  gain0;
	SceInt32  gain1;
	SceInt16  temp;
	SceInt16  reserved;
} PdMotionCalibSetReq;

typedef struct PdMotionHwInfo {
	SceUInt16 fwVersion;
	SceUInt16 hwVersion;
	SceUInt32 serial;
	SceUInt16 accChipId;
	SceUInt16 gyroChipId;
	SceUInt16 magChipId;
	SceUInt16 flags;
	SceUInt32 extra0;
	SceUInt32 extra1;
	SceUInt32 extra2;
	SceUInt32 extra3;
	SceUInt32 extra4[3];
} PdMotionHwInfo;

static inline SceUInt16 rd_u16(const SceUInt8 *p)
{
	return (SceUInt16)((SceUInt16)p[0] | ((SceUInt16)p[1] << 8));
}

static inline SceUInt32 rd_u32(const SceUInt8 *p)
{
	return (SceUInt32)p[0] | ((SceUInt32)p[1] << 8) |
	       ((SceUInt32)p[2] << 16) | ((SceUInt32)p[3] << 24);
}

int pdLibMotionDevInit(void)
{
	return sceMotionDevSamplingStart();
}

int pdLibMotionDevTerm(void)
{
	return sceMotionDevSamplingStop();
}

int pdLibMotionDevGetDeviceInfo(SceUInt32 *outVersionWord)
{
	SceUInt32 info[11];
	int ret;

	memset(info, 0, sizeof(info));
	ret = sceMotionDevGetDeviceInfo(info);
	if (ret < 0)
		PD_LOG_ERR("libpdmotiondev.c", 89, "sceMotionDevGetDeviceInfo = 0x%08x\n", ret);
	else if (outVersionWord != SCE_NULL)
		*outVersionWord = ((info[0] & 0xFFFFu) << 16) | ((info[0] >> 16) & 0xFFFFu);
	return ret;
}

int pdLibMotionDevStartCalibMode(void)
{
	return ScePdMotion_9C621FB5();
}

int pdLibMotionDevSetCalibParam(SceUInt8 sensor, SceUInt8 axis, SceInt16 offset,
                                SceInt32 gain0, SceInt32 gain1, SceInt16 temp)
{
	PdMotionCalibSetReq req;
	req.sensor   = sensor;
	req.axis     = axis;
	req.offset   = offset;
	req.gain0    = gain0;
	req.gain1    = gain1;
	req.temp     = temp;
	req.reserved = 0;
	return ScePdMotion_79AF291A(&req);
}

int pdLibMotionDevStopCalibMode(void)
{
	return ScePdMotion_22BB26CF();
}

int pdLibMotionDevFrameIO(const void *txBuf, void *rxBuf)
{
	return ScePdMotion_07428CCA(txBuf, rxBuf);
}

int pdLibMotionDevGetHardwareInfo(PdMotionHwInfo *outInfo)
{
	SceUInt8 tx[60], rx[60];
	PdMotionHwInfo hw;
	int tries, ret;

	memset(&hw, 0, sizeof(hw));
	memset(tx, 0, 59);
	memset(rx, 0, 59);
	tx[0] = 5;
	tx[1] = 12;
	tx[2] = 2;
	tx[4] = 19;

	ret = ScePdMotion_07428CCA(tx, rx);
	if (ret < 0) {
		PD_LOG_ERR("libpdmotiondev.c", 266, "pdLibMotionDevFrameIO = 0x%08x\n", ret);
		PD_LOG_ERR("libpdmotiondev.c", 187, "pdLibMotionGetHardwareInfo = 0x%08x\n", ret);
		return ret;
	}

	for (tries = 10; tries > 0; --tries) {
		sceKernelDelayThread(8000);
		memset(tx, 0, 59);
		memset(rx, 0, 59);
		tx[0] = 3;
		tx[2] = 3;
		ret = ScePdMotion_07428CCA(tx, rx);
		if (ret < 0) {
			PD_LOG_ERR("libpdmotiondev.c", 284, "pdLibMotionDevFrameIO = 0x%08x\n", ret);
			PD_LOG_ERR("libpdmotiondev.c", 187, "pdLibMotionGetHardwareInfo = 0x%08x\n", ret);
			return ret;
		}
		if (rx[0] != 3 && rx[1] == 7)
			break;
	}

	if (tries == 0) {
		PD_LOG_ERR("libpdmotiondev.c", 295, "pdLibMotionDevGetHardwareInfo:timeout!\n");
		PD_LOG_ERR("libpdmotiondev.c", 187, "pdLibMotionGetHardwareInfo = 0x%08x\n",
		           PD_MOTION_ERR_TIMEOUT);
		return PD_MOTION_ERR_TIMEOUT;
	}

	hw.fwVersion  = rd_u16(&rx[3]);
	hw.hwVersion  = rd_u16(&rx[5]);
	hw.serial     = rd_u32(&rx[7]);
	hw.accChipId  = rd_u16(&rx[11]);
	hw.gyroChipId = rd_u16(&rx[13]);
	hw.magChipId  = rd_u16(&rx[15]);
	hw.flags      = rd_u16(&rx[17]);

	if (hw.fwVersion > 0x1Fu) {
		hw.extra0 = rd_u32(&rx[19]);
		hw.extra1 = (SceUInt32)rd_u16(&rx[23]) | ((SceUInt32)rd_u16(&rx[25]) << 16);
		hw.extra2 = (SceUInt32)rd_u16(&rx[27]) | ((SceUInt32)rd_u16(&rx[30]) << 16);
		hw.extra3 = (SceUInt32)rd_u16(&rx[32]) | ((SceUInt32)rd_u16(&rx[34]) << 16);
		hw.extra4[0] = rx[29];
	} else {
		hw.extra0 = (SceUInt32)rd_u16(&rx[19]) | ((SceUInt32)rd_u16(&rx[21]) << 16);
		hw.extra1 = (SceUInt32)rd_u16(&rx[23]) | ((SceUInt32)rd_u16(&rx[25]) << 16);
	}

	if (outInfo != SCE_NULL)
		memcpy(outInfo, &hw, sizeof(hw));
	return ret;
}

int pdLibMotionDevGetSysconBlockAvail(int *blocks)
{
	int ret;
	if (blocks == SCE_NULL) {
		PD_LOG_ERR("libpdmotiondev.c", 368, "Invalid Argument!(NULL), ret=0x%08x\n",
		           PD_MOTION_ERR_NULL_ARG);
		return PD_MOTION_ERR_NULL_ARG;
	}
	ret = ScePdMotion_5713C38C(blocks);
	if (ret < 0)
		PD_LOG_ERR("libpdmotiondev.c", 374,
		           "scePdMotionSysconGetBlockStorageAvailableBlocks(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibMotionDevReadSysconBlock(int blockIdx, void *buf, SceSize size)
{
	SceUInt8 *dst = (SceUInt8 *)buf;
	SceSize offset = 0;
	int ret = -1;

	if (buf == SCE_NULL) {
		PD_LOG_ERR("libpdmotiondev.c", 397, "Invalid Argument!(NULL), ret=0x%08x\n",
		           PD_MOTION_ERR_NULL_ARG);
		return PD_MOTION_ERR_NULL_ARG;
	}

	while (offset < size) {
		SceSize chunk = (size - offset >= 64u) ? 64u : (size - offset);
		ret = ScePdMotion_DBEEDAB5(blockIdx, offset, dst + offset, chunk);
		if (ret < 0) {
			PD_LOG_ERR("libpdmotiondev.c", 418,
			           "scePdMotionSysconReadBlockStorageData(), ret=0x%08x\n", ret);
			return ret;
		}
		offset += chunk;
	}
	return ret;
}

int pdLibMotionDevWriteSysconBlock(int blockIdx, const void *buf, SceSize size)
{
	const SceUInt8 *src = (const SceUInt8 *)buf;
	SceSize offset = 0;
	int ret;

	if (buf == SCE_NULL) {
		PD_LOG_ERR("libpdmotiondev.c", 442, "Invalid Argument!(NULL), ret=0x%08x\n",
		           PD_MOTION_ERR_NULL_ARG);
		return PD_MOTION_ERR_NULL_ARG;
	}

	ret = ScePdMotion_825277DA(blockIdx, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdmotiondev.c", 453,
		           "scePdMotionSysconBeginBlockStorageTransaction(), ret=0x%08x\n", ret);
		return ret;
	}

	while (offset < size) {
		SceSize chunk = (size - offset >= 64u) ? 64u : (size - offset);
		ret = ScePdMotion_EC2F13FE(blockIdx, offset, src + offset, chunk);
		if (ret < 0) {
			PD_LOG_ERR("libpdmotiondev.c", 468,
			           "scePdMotionSysconWriteBlockStorageData(), ret=0x%08x\n", ret);
			return ret;
		}
		offset += chunk;
	}

	ret = ScePdMotion_58262F26(blockIdx);
	if (ret < 0) {
		PD_LOG_ERR("libpdmotiondev.c", 475,
		           "scePdMotionSysconCommitBlockStorageTransaction(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = ScePdMotion_D4875687(blockIdx);
	if (ret < 0)
		PD_LOG_ERR("libpdmotiondev.c", 481,
		           "scePdMotionSysconEndBlockStorageTransaction(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibMotionDevGetBarkleyType(void)
{
	SceUInt32 info[11];
	int ret;

	memset(info, 0, sizeof(info));
	ret = sceMotionDevGetDeviceInfo(info);
	if (ret < 0) {
		PD_LOG_ERR("libpdmotiondev.c", 89, "sceMotionDevGetDeviceInfo = 0x%08x\n", ret);
		PD_LOG_ERR("libpdmotiondev.c", 613, "pdLibMotionDevGetDeviceInfo(), ret=0x%08x\n", ret);
		return ret;
	}
	return ((info[0] >> 16) >= 0x1000u) ? 1 : 0;
}

int pdLibMotionDevReadRaw(void *buf, int count)
{
	return sceMotionDevRead(buf, count);
}

int pdLibMotionDevReadCalib(void *accBuf, void *gyroBuf)
{
	int ret = 0;
	if (accBuf != SCE_NULL)
		ret = ScePdMotion_54AA5646(accBuf);
	if (ret >= 0 && gyroBuf != SCE_NULL)
		ret = ScePdMotion_7C5E2C88(gyroBuf);
	return ret;
}

int pdLibMotionDevWriteCalib(const void *accBuf, const void *gyroBuf)
{
	int ret = 0;
	if (accBuf != SCE_NULL)
		ret = ScePdMotion_9E21C92A(accBuf);
	if (ret >= 0 && gyroBuf != SCE_NULL)
		ret = ScePdMotion_0706EFB8(gyroBuf);
	return ret;
}
