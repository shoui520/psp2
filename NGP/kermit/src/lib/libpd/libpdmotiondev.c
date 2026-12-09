/*
 * NGP/kermit/src/lib/libpd/libpdmotiondev.c
 *
 * Factory Barkley STM32 motion controller device library:
 *   - Sampling control, device info, calibration mode, and register access
 *   - Frame I/O and Barkley hardware info query
 *   - Syscon block storage transaction read/write (64-byte chunks)
 *   - Barkley sensor packet (type 0x02) unpacking and internal data read
 */

#include "libpd.h"

#define PD_MOTION_ERR_TIMEOUT       ((int)0x80EE5C01)
#define PD_MOTION_ERR_PACKET_ID     ((int)0x80EE5C02)
#define PD_MOTION_ERR_NULL_ARG      ((int)0x80EE5C03)
#define PD_MOTION_ERR_UNSUPPORTED   ((int)0x80EE5C04)
#define PD_MOTION_ERR_INTERNAL_STAT ((int)0x80EE5C05)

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

typedef struct PdMotionSampleSlot {
	SceInt16  mag[3];
	SceUInt8  magValid;
	SceUInt8  pad07;
	SceInt16  acc[3];
	SceUInt8  accValid;
	SceUInt8  pad0F;
	SceInt16  gyro[6];
	SceUInt8  gyroValid;
	SceUInt8  pad1D;
	SceInt16  temp[2];
	SceUInt8  tempValid;
	SceUInt8  pad23;
} PdMotionSampleSlot;

typedef struct PdMotionUnpackedPacket {
	SceUInt8           gyroShort;
	SceUInt8           status;
	SceUInt16          seqNo;
	SceUInt32          slotMask;
	PdMotionSampleSlot slots[8];
} PdMotionUnpackedPacket;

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

int pdLibMotionDevSetSamplingMode(SceUInt32 mode)
{
	return sceMotionDevSetSamplingMode(mode);
}

int pdLibMotionDevIsReady(void)
{
	return sceMotionDevIsReady();
}

int pdLibMotionDevUpdateFunctionTest(void)
{
	return ScePdMotion_B1BE2227();
}

int pdLibMotionDevGetDeviceInfo(void *outInfo)
{
	SceUInt32 info[11];
	int ret;

	memset(info, 0, sizeof(info));
	ret = sceMotionDevGetDeviceInfo(info);
	if (ret < 0)
		PD_LOG_ERR("libpdmotiondev.c", 89, "sceMotionDevGetDeviceInfo = 0x%08x\n", ret);
	else if (outInfo != SCE_NULL)
		*(SceUInt32 *)outInfo = ((info[0] & 0xFFFFu) << 16) | ((info[0] >> 16) & 0xFFFFu);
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
		hw.extra0    = rd_u32(&rx[19]);
		hw.extra1    = (SceUInt32)rd_u16(&rx[23]) | ((SceUInt32)rd_u16(&rx[25]) << 16);
		hw.extra2    = (SceUInt32)rd_u16(&rx[27]) | ((SceUInt32)rd_u16(&rx[30]) << 16);
		hw.extra3    = (SceUInt32)rd_u16(&rx[32]) | ((SceUInt32)rd_u16(&rx[34]) << 16);
		hw.extra4[0] = rx[29];
	} else {
		hw.extra0 = (SceUInt32)rd_u16(&rx[19]) | ((SceUInt32)rd_u16(&rx[21]) << 16);
		hw.extra1 = (SceUInt32)rd_u16(&rx[23]) | ((SceUInt32)rd_u16(&rx[25]) << 16);
	}

	if (outInfo != SCE_NULL)
		memcpy(outInfo, &hw, sizeof(hw));
	return ret;
}

int pdLibMotionDevGetDeviceInfoAll(SceUInt16 *outInfo)
{
	return pdLibMotionDevGetHardwareInfo((PdMotionHwInfo *)outInfo);
}

int pdLibMotionDevWriteAccCalib(const void *buf)
{
	return ScePdMotion_9E21C92A(buf);
}

int pdLibMotionDevWriteGyroCalib(const void *buf)
{
	return ScePdMotion_0706EFB8(buf);
}

int pdLibMotionDevReadAccCalib(void *buf)
{
	return ScePdMotion_54AA5646(buf);
}

int pdLibMotionDevReadGyroCalib(void *buf)
{
	return ScePdMotion_7C5E2C88(buf);
}

int pdLibMotionDevResetCalib(void)
{
	return ScePdMotion_C9626B1B();
}

int pdLibMotionDevFrameIO(const void *txBuf, void *rxBuf)
{
	return ScePdMotion_07428CCA(txBuf, rxBuf);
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

int pdLibMotionDevSysconBlockStorageAvailableBlocks(SceUInt32 *outBlocks)
{
	return pdLibMotionDevGetSysconBlockAvail((int *)outBlocks);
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

int pdLibMotionDevUnpackBarkleyPacket(const SceUInt8 *pkt, void *outUnpacked)
{
	PdMotionUnpackedPacket *out = (PdMotionUnpackedPacket *)outUnpacked;
	SceUInt32 gyroLen;
	SceUInt32 pos = 11u;
	SceUInt8 nibbles[8];
	int i;

	if (pkt[1] != 2u) {
		PD_LOG_ERR("libpdmotiondev.c", 502, "BarkleyPacketId Error!\n");
		return PD_MOTION_ERR_PACKET_ID;
	}

	memset(out, 0, sizeof(*out));
	out->gyroShort = pkt[3];
	out->status    = pkt[4];
	out->seqNo     = rd_u16(&pkt[5]);
	out->slotMask  = rd_u32(&pkt[7]);

	gyroLen = (out->gyroShort != 0) ? 6u : 12u;
	for (i = 0; i < 4; ++i) {
		nibbles[i * 2]     = pkt[7 + i] & 0x0Fu;
		nibbles[i * 2 + 1] = pkt[7 + i] >> 4;
	}

	for (i = 0; i < 8; ++i) {
		SceUInt8 flags = nibbles[i];
		PdMotionSampleSlot *slot = &out->slots[i];

		if (pos > 58u)
			return 0;

		if ((flags & 1u) != 0) {
			if (pos + 4u > 57u)
				return 0;
			slot->temp[0]   = (SceInt16)rd_u16(&pkt[pos]);
			slot->temp[1]   = (SceInt16)rd_u16(&pkt[pos + 2]);
			slot->tempValid = 1;
			pos += 4u;
		}
		if ((flags & 2u) != 0) {
			if (pos + gyroLen > 57u)
				return 0;
			slot->gyro[0] = (SceInt16)rd_u16(&pkt[pos]);
			slot->gyro[1] = (SceInt16)rd_u16(&pkt[pos + 2]);
			slot->gyro[2] = (SceInt16)rd_u16(&pkt[pos + 4]);
			if (out->gyroShort == 0) {
				slot->gyro[3] = (SceInt16)rd_u16(&pkt[pos + 6]);
				slot->gyro[4] = (SceInt16)rd_u16(&pkt[pos + 8]);
				slot->gyro[5] = (SceInt16)rd_u16(&pkt[pos + 10]);
			}
			slot->gyroValid = 1;
			pos += gyroLen;
		}
		if ((flags & 4u) != 0) {
			if (pos + 6u > 57u)
				return 0;
			slot->mag[0]   = (SceInt16)rd_u16(&pkt[pos]);
			slot->mag[1]   = (SceInt16)rd_u16(&pkt[pos + 2]);
			slot->mag[2]   = (SceInt16)rd_u16(&pkt[pos + 4]);
			slot->magValid = 1;
			pos += 6u;
		}
		if ((flags & 8u) != 0) {
			if (pos + 6u > 57u)
				return 0;
			slot->acc[0]   = (SceInt16)rd_u16(&pkt[pos]);
			slot->acc[1]   = (SceInt16)rd_u16(&pkt[pos + 2]);
			slot->acc[2]   = (SceInt16)rd_u16(&pkt[pos + 4]);
			slot->accValid = 1;
			pos += 6u;
		}
	}

	return 0;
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

int pdLibMotionDevBarkleyReadInternalData(SceUInt16 categoryId, SceUInt16 registerId, SceUInt16 *outVal)
{
	SceUInt8 tx[60], rx[60];
	int type, tries, ret;

	if (outVal == SCE_NULL) {
		PD_LOG_ERR("libpdmotiondev.c", 639, "Invalid Prameter!, ret=0x%08x\n",
		           PD_MOTION_ERR_NULL_ARG);
		return PD_MOTION_ERR_NULL_ARG;
	}

	type = pdLibMotionDevGetBarkleyType();
	if (type < 0) {
		PD_LOG_ERR("libpdmotiondev.c", 646, "pdLibMotionDevGetBarkleyType(), ret=0x%08x\n", type);
		return type;
	}
	if (type == 0) {
		PD_LOG_ERR("libpdmotiondev.c", 652, "UnSupported BarkleyDevice. ret=0x%08x\n",
		           PD_MOTION_ERR_UNSUPPORTED);
		return PD_MOTION_ERR_UNSUPPORTED;
	}

	memset(tx, 0, 59);
	memset(rx, 0, 59);
	tx[0] = 9;
	tx[1] = 21;
	tx[2] = 6;
	tx[3] = (SceUInt8)(categoryId & 0xFFu);
	tx[4] = (SceUInt8)((categoryId >> 8) & 0xFFu);
	tx[5] = (SceUInt8)(registerId & 0xFFu);
	tx[6] = (SceUInt8)((registerId >> 8) & 0xFFu);
	tx[7] = 0;
	tx[8] = (SceUInt8)(tx[0] + tx[1] + tx[2] + tx[3] + tx[4] + tx[5] + tx[6] + tx[7]);

	ret = ScePdMotion_07428CCA(tx, rx);
	if (ret < 0) {
		PD_LOG_ERR("libpdmotiondev.c", 676, "pdLibMotionDevFrameIO(), ret=0x%08x\n", ret);
		return ret;
	}

	for (tries = 10; rx[1] != 10 || rx[2] != 5; --tries) {
		if (tries == 0) {
			PD_LOG_ERR("libpdmotiondev.c", 715, "Barkley Timeout!, ret=0x%08x\n",
			           PD_MOTION_ERR_TIMEOUT);
			return PD_MOTION_ERR_TIMEOUT;
		}
		sceKernelDelayThread(1000);
		memset(tx, 0, 59);
		memset(rx, 0, 59);
		tx[0] = 3;
		tx[2] = 3;
		ret = ScePdMotion_07428CCA(tx, rx);
		if (ret < 0) {
			PD_LOG_ERR("libpdmotiondev.c", 707, "pdLibMotionDevFrameIO(), ret=0x%08x\n", ret);
			return ret;
		}
	}

	if (rx[3] != 0) {
		PD_LOG_ERR("libpdmotiondev.c", 689, "Barkley InternalData:StatusError Detected!, ret=0x%08x\n",
		           PD_MOTION_ERR_INTERNAL_STAT);
		return PD_MOTION_ERR_INTERNAL_STAT;
	}

	*outVal = rd_u16(&rx[4]);
	return ret;
}

int pdLibMotionDevReadRaw(void *buf, int count)
{
	return sceMotionDevRead(buf, count, SCE_NULL);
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

int pdLibMotionSysconReadCalibData(SceUInt32 blockId, void *buf, SceSize size)
{
	return pdLibMotionDevReadSysconBlock((int)blockId, buf, size);
}

int pdLibMotionSysconWriteCalibData(SceUInt32 blockId, const void *buf, SceSize size)
{
	return pdLibMotionDevWriteSysconBlock((int)blockId, buf, size);
}
