/*
 * NGP/kermit/src/application/factTest/motionCalib.c
 *
 * Motion sensor (Barkley STM32 / Syscon block storage) calibration and
 * measurement Jig commands for SDK 4.00 factTest.
 */

#include "factTest.h"

#define MOTION_CALIB_ERR_BUSY            ((int)0x80EE8461)
#define MOTION_CALIB_ERR_COMPARE         ((int)0x80EE8462)
#define MOTION_CALIB_ERR_TIMEOUT         ((int)0x80EE8463)
#define MOTION_CALIB_ERR_FLASH_CHUNK     ((int)0x80EE8464)
#define MOTION_CALIB_ERR_FLASH_VERIFY    ((int)0x80EE8465)
#define MOTION_CALIB_ERR_INVALID_TARGET  ((int)0x80EE8466)
#define MOTION_CALIB_ERR_DIV_ZERO        ((int)0x80EE8467)
#define MOTION_CALIB_ERR_GYRO_REF_FW     ((int)0x80EE846A)
#define MOTION_CALIB_ERR_USER_BREAK      ((int)0x80EE846B)
#define MOTION_CALIB_ERR_SYSCON_BLOCK    ((int)0x80EE846C)
#define MOTION_CALIB_ERR_DISABLE_REC_FW  ((int)0x80EE846D)
#define MOTION_CALIB_ERR_NOMEM           ((int)0x8001000C)

#define MOTION_MAX_SAMPLES               510

typedef struct MotionCalibBlockData {
	SceUInt32 blockId;
	SceUInt32 dataSize;
	SceUInt8  data[512];
} MotionCalibBlockData;

typedef struct MotionCalibWork {
	SceUID               threadId;        /* +0x000 */
	SceUID               mutexId;         /* +0x004 */
	SceUInt32            reserved08;      /* +0x008 */
	SceUInt32            totalSeq;        /* +0x00C */
	SceUInt32            currentSeq;      /* +0x010 */
	SceInt32             errorReport;     /* +0x014 */
	SceInt32             target;          /* +0x018 */
	SceInt32             gyroRefFix;      /* +0x01C */
	SceInt32             disableRecovery; /* +0x020 */
	SceInt32             axis;            /* +0x024 */
	SceInt32             applyVal;        /* +0x028 */
	SceUInt32            sampleCount;     /* +0x02C */
	SceInt32             disposeCount;    /* +0x030 */
	float                avg[3];          /* +0x034 */
	float                stddev[3];       /* +0x040 */
	SceInt32             execState;       /* +0x04C (0=idle, 1=busy, 2=error) */
	SceInt32             stepCode;        /* +0x050 */
	SceInt32             lastRet;         /* +0x054 */
	MotionCalibBlockData writeBlock;      /* +0x058 (520B) */
	MotionCalibBlockData readBlock;       /* +0x260 (520B) */
} MotionCalibWork;

typedef struct MotionCalibSamples {
	SceInt32 count;
	SceInt32 reserved;
	double   axis[3][MOTION_MAX_SAMPLES];
} MotionCalibSamples;

typedef struct MotionDevSampleRecord {
	SceUInt16 timestamp;
	SceUInt16 flags;
	SceUInt16 gyro[3];
	SceUInt16 acc[3];
	SceUInt16 raw2[3];
	SceInt16  magn[3];
	SceUInt16 temp;
	SceUInt16 pad;
} MotionDevSampleRecord;

typedef struct MotionDevPacket {
	SceUInt32             header0;
	SceUInt8              hdrBytes[5];
	SceUInt8              mode;
	SceUInt8              statusFlags;
	SceUInt8              sampleCount;
	SceUInt8              pad[16];
	MotionDevSampleRecord records[6];
} MotionDevPacket;

static MotionCalibWork    s_motionWork;
static SceInt32           s_motionBreakFlag;
static MotionCalibSamples s_motionSamples;

static int _cast_dtof(double val, float *outVal)
{
	if (val > 3.4028234663852886e38 || val < -3.4028234663852886e38)
		return FACT_ERR_INVALID_ARG;
	*outVal = (float)val;
	return 0;
}

static int _dispMotionCalibError(int errCode)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;
	SceUInt32 netCfg[11];
	char text[32];
	int ret;

	style.sizeOrAlign = 0;
	style.fgColor = 0xFFFFFF;
	style.bgColor = 0;
	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;

	if (errCode >= 0)
		return 0;

	memset(netCfg, 0, sizeof(netCfg));
	ret = pdLibIdStorageGetNetConfig(3, netCfg);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetNetConfig(), ret=0x%08x\n", "motionCalib.c", 2110, ret);

	pdTestClearMainFb();
	memset(text, 0, sizeof(text));
	snprintf(text, sizeof(text) - 1, "%d.%d.%d.%d",
	         (unsigned)((netCfg[2] >> 24) & 0xFF),
	         (unsigned)((netCfg[2] >> 16) & 0xFF),
	         (unsigned)((netCfg[2] >> 8) & 0xFF),
	         (unsigned)(netCfg[2] & 0xFF));
	pdLibSetPoint(&pt, 480, 100);
	style.fgColor = 0xFFFFFF;
	pdLibFontDrawCenter(&surf, &pt, text, &style);

	pdLibSetPoint(&pt, 480, 200);
	style.fgColor = 0x0000FF;
	pdLibFontDrawCenter(&surf, &pt, "FAIL", &style);

	style.fgColor = 0xFFFFFF;
	pdLibSetPoint(&pt, 480, 400);
	memset(text, 0, sizeof(text));
	snprintf(text, sizeof(text) - 1, "ErrReport = 0x%08x", errCode);
	pdLibFontDrawCenter(&surf, &pt, text, &style);
	return 0;
}

static int _getMotionCalibStatus(MotionCalibWork *outWork)
{
	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	if (outWork != NULL)
		memcpy(outWork, &s_motionWork, sizeof(MotionCalibWork));
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);
	return 0;
}

static int _setMotionBreakFlag(int flag)
{
	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	s_motionBreakFlag = flag;
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);
	return 0;
}

static int _setMotionExecStatus(const SceInt32 statusTriplet[3])
{
	if (statusTriplet == NULL)
		return FACT_ERR_INVALID_ARG;
	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	s_motionWork.execState = statusTriplet[0];
	s_motionWork.stepCode = statusTriplet[1];
	s_motionWork.lastRet = statusTriplet[2];
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);
	return 0;
}

static int _makeReadStatusFrame(SceUInt8 *frame)
{
	if (frame == NULL) {
		pdDbgPrint("%s:%d: error: ret=0x%x\n", "motionCalib.c", 1419, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	memset(frame, 0, 0x3B);
	frame[0] = 3;
	frame[2] = 3;
	return 0;
}

static int _readCalibrationData(MotionCalibBlockData *blk)
{
	SceUInt32 devInfo = 0;
	SceUInt8 txFrame[60];
	SceUInt8 rxFrame[64];
	int ret;

	ret = pdLibMotionDevGetDeviceInfo(&devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMotionDevGetDeviceInfo(), ret=0x%08x\n", "motionCalib.c", 1709, ret);
		return ret;
	}

	if ((SceUInt16)devInfo < 0x1000u) {
		SceUInt32 totalRead = 0;
		SceUInt32 expectedLen = 0;
		int seq = 0;

		for (;;) {
			int poll;
			sceKernelDelayThread(1000);
			memset(txFrame, 0, 0x3B);
			txFrame[0] = 7;
			txFrame[1] = 4;
			txFrame[2] = 4;
			txFrame[3] = (SceUInt8)blk->blockId;
			txFrame[4] = (SceUInt8)seq;
			txFrame[6] = (SceUInt8)(seq + (SceUInt8)blk->blockId + 15);
			ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n", "motionCalib.c", 1798, ret);
				pdDbgPrint("%s:%d: error: __readCalibrationDataFromBarkley(), ret=0x%08x\n", "motionCalib.c", 1719, ret);
				return ret;
			}
			for (poll = 10; poll != 0; poll--) {
				sceKernelDelayThread(1000);
				_makeReadStatusFrame(txFrame);
				ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n", "motionCalib.c", 1807, ret);
					pdDbgPrint("%s:%d: error: __readCalibrationDataFromBarkley(), ret=0x%08x\n", "motionCalib.c", 1719, ret);
					return ret;
				}
				if (rxFrame[1] == 4) {
					SceUInt32 chunkLen = rxFrame[8];
					expectedLen = (SceUInt32)rxFrame[4] | ((SceUInt32)rxFrame[5] << 8);
					if (chunkLen != 0 && totalRead + chunkLen <= sizeof(blk->data))
						memcpy(&blk->data[totalRead], &rxFrame[9], chunkLen);
					totalRead += chunkLen;
					break;
				}
			}
			if (totalRead >= expectedLen)
				break;
			if (++seq == 50) {
				ret = MOTION_CALIB_ERR_TIMEOUT;
				pdDbgPrint("%s:%d: error: BarkleyTimeout!\n", "motionCalib.c", 1831);
				pdDbgPrint("%s:%d: error: __readCalibrationDataFromBarkley(), ret=0x%08x\n", "motionCalib.c", 1719, ret);
				return ret;
			}
		}
		blk->dataSize = totalRead;
		return ret;
	} else {
		SceUInt32 availBlocks = 0;
		ret = pdLibMotionDevSysconBlockStorageAvailableBlocks(&availBlocks);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevSysconBlockStorageAvailableBlocks(), ret=0x%08x\n", "motionCalib.c", 1753, ret);
		} else if (blk->blockId >= availBlocks) {
			ret = MOTION_CALIB_ERR_SYSCON_BLOCK;
			pdDbgPrint("%s:%d: error: SysconBlockStorageInvaild! ret=0x%08x\n", "motionCalib.c", 1759, ret);
		} else {
			ret = pdLibMotionSysconReadCalibData(blk->blockId, blk->data, blk->dataSize);
			if (ret >= 0)
				return ret;
			pdDbgPrint("%s:%d: error: pdLibMotionSysconReadCalibData(), ret=0x%08x\n", "motionCalib.c", 1765, ret);
		}
		pdDbgPrint("%s:%d: error: __readCalibrationDataFromSysconBlockStorage(), ret=0x%08x\n", "motionCalib.c", 1726, ret);
		return ret;
	}
}

static int _writeCalibrationData(const MotionCalibBlockData *blk)
{
	SceUInt32 devInfo = 0;
	SceUInt8 txFrame[60];
	SceUInt8 rxFrame[64];
	int ret;

	ret = pdLibMotionDevGetDeviceInfo(&devInfo);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMotionDevGetDeviceInfo(), ret=0x%08x\n", "motionCalib.c", 1245, ret);
		return ret;
	}

	if (((devInfo >> 8) & 0xFF) > 0x0Fu) {
		ret = pdLibMotionSysconWriteCalibData(blk->blockId, blk->data, blk->dataSize);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibMotionSysconWriteCalibData(), ret=0x%08x\n", "motionCalib.c", 1280, ret);
		return ret;
	}

	SceUInt32 numChunks = (blk->dataSize + 47u) / 48u;
	SceUInt32 offset = 0;
	SceUInt32 chunk;
	for (chunk = 0; chunk < numChunks; chunk++) {
		SceUInt32 remain = blk->dataSize - offset;
		SceUInt32 chunkLen = (remain >= 48u) ? 48u : remain;
		SceUInt8 sum = 0;
		SceUInt32 i;
		int poll;

		sceKernelDelayThread(1000);
		memset(txFrame, 0, 0x3B);
		txFrame[0] = (SceUInt8)(chunkLen + 11u);
		txFrame[1] = 5;
		txFrame[2] = (SceUInt8)(chunkLen + 8u);
		txFrame[3] = (SceUInt8)blk->blockId;
		txFrame[4] = (SceUInt8)(blk->dataSize & 0xFF);
		txFrame[5] = (SceUInt8)((blk->dataSize >> 8) & 0xFF);
		txFrame[6] = (SceUInt8)(offset & 0xFF);
		txFrame[7] = (SceUInt8)((offset >> 8) & 0xFF);
		txFrame[8] = (SceUInt8)chunkLen;
		for (i = 0; i < chunkLen; i++)
			txFrame[9 + i] = blk->data[offset + i];
		for (i = 0; i < (SceUInt32)txFrame[0] - 1u; i++)
			sum = (SceUInt8)(sum + txFrame[i]);
		txFrame[txFrame[0] - 1u] = sum;

		ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n", "motionCalib.c", 1322, ret);
			return ret;
		}
		for (poll = 10; poll != 0; poll--) {
			sceKernelDelayThread(1000);
			_makeReadStatusFrame(txFrame);
			ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n", "motionCalib.c", 1331, ret);
				return ret;
			}
			if (rxFrame[1] == 5 && rxFrame[2] == 3)
				break;
		}
		if (poll == 0) {
			pdDbgPrint("%s:%d: error: BarkleyTimeout!\n", "motionCalib.c", 1345);
			return MOTION_CALIB_ERR_TIMEOUT;
		}
		if ((SceUInt32)(rxFrame[3] - 1) > 1u)
			return MOTION_CALIB_ERR_FLASH_CHUNK;
		offset += 48u;
	}

	sceKernelDelayThread(100000);
	int retry = 50;
	for (;;) {
		int poll;
		sceKernelDelayThread(1000);
		memset(txFrame, 0, 0x3B);
		txFrame[0] = 5;
		txFrame[1] = 10;
		txFrame[2] = 2;
		txFrame[4] = 17;
		ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n", "motionCalib.c", 1364, ret);
			return ret;
		}
		for (poll = 10; poll != 0; poll--) {
			sceKernelDelayThread(1000);
			_makeReadStatusFrame(txFrame);
			ret = pdLibMotionDevFrameIO(txFrame, rxFrame);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibMotionDevFrameIO(), ret=0x%08x\n", "motionCalib.c", 1374, ret);
				return ret;
			}
			if (rxFrame[1] == 5 && rxFrame[2] == 3)
				break;
		}
		if (poll == 0) {
			pdDbgPrint("%s:%d: error: BarkleyTimeout!\n", "motionCalib.c", 1392);
			return MOTION_CALIB_ERR_TIMEOUT;
		}
		if (rxFrame[3] == 0)
			return ret;
		if (rxFrame[3] == 2) {
			if (--retry != 0)
				continue;
			pdDbgPrint("%s:%d: error: BarkleyTimeout!\n", "motionCalib.c", 1401);
			return MOTION_CALIB_ERR_TIMEOUT;
		}
		return MOTION_CALIB_ERR_FLASH_VERIFY;
	}
}

static int _measurementDataThread(SceSize args, void *argp)
{
	double *buf[3] = { NULL, NULL, NULL };
	MotionDevPacket *devBuf = NULL;
	MotionCalibWork *work = NULL;
	MotionCalibSamples *sampleCopy = NULL;
	SceUInt16 devInfoAll[22];
	SceUInt32 readInfo = 0;
	SceUInt32 mode;
	SceUInt32 totalNeeded;
	SceUInt32 collected = 0;
	SceInt32 prevMagnTs = 0;
	double mean[3];
	double stddev[3];
	int ret;
	int i;
	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: [MotionCalib] Sampling Start!\n", "motionCalib.c", 574);
	_setMotionBreakFlag(0);

	ret = pdLibMotionDevGetDeviceInfoAll(devInfoAll);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMotionDevGetDeviceInfoAll(), ret=0x%08x\n", "motionCalib.c", 603, ret);
		goto cleanup;
	}

	work = (MotionCalibWork *)malloc(sizeof(MotionCalibWork));
	if (work == NULL) {
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!(malloc)\n", "motionCalib.c", 609);
		ret = MOTION_CALIB_ERR_NOMEM;
		goto cleanup;
	}
	_getMotionCalibStatus(work);

	pdDbgPrint("%s:%d: debug: FwVersion = 0x%04x\n", "motionCalib.c", 621, devInfoAll[0]);
	totalNeeded = work->sampleCount + (SceUInt32)work->disposeCount;

	if (work->gyroRefFix != 0) {
		if ((SceUInt32)(devInfoAll[0] - 0x1010u) > 0x1F0u) {
			ret = MOTION_CALIB_ERR_GYRO_REF_FW;
			pdDbgPrint("%s:%d: error: This BarkleyFWVersion can not work [GYRO_REF_FIX].\n", "motionCalib.c", 627);
			goto cleanup;
		}
		mode = 7;
	} else if (work->disableRecovery != 0) {
		if (devInfoAll[0] < 0x2200u) {
			ret = MOTION_CALIB_ERR_DISABLE_REC_FW;
			pdDbgPrint("%s:%d: error: This BarkleyFirmwareVersion can not work [DISABLE_ERROR_RECOVERY]. FwVer=0x%02x\n",
			           "motionCalib.c", 635, devInfoAll[0]);
			goto cleanup;
		}
		mode = 2;
	} else {
		mode = 1;
	}

	if (work->sampleCount == 0) {
		ret = MOTION_CALIB_ERR_DIV_ZERO;
		pdDbgPrint("%s:%d: error: ParameterError!(Division by Zero)\n", "motionCalib.c", 646);
		goto cleanup;
	}

	for (i = 0; i < 3; i++) {
		buf[i] = (double *)malloc(sizeof(double) * totalNeeded);
		if (buf[i] == NULL) {
			pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!\n", "motionCalib.c", 655);
			ret = MOTION_CALIB_ERR_NOMEM;
			goto cleanup;
		}
		memset(buf[i], 0, sizeof(double) * totalNeeded);
	}

	devBuf = (MotionDevPacket *)malloc(0x3C00u);
	if (devBuf == NULL) {
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!\n", "motionCalib.c", 665);
		ret = MOTION_CALIB_ERR_NOMEM;
		goto cleanup;
	}
	memset(devBuf, 0, 0x3C00u);

	pdDbgPrint("%s:%d: debug: [MotionCalib] TARGET = %d, COUNT = %d\n",
	           "motionCalib.c", 672, work->target, (int)totalNeeded);
	work->execState = 1;
	work->stepCode = 2;
	work->lastRet = 0;
	_setMotionExecStatus(&work->execState);

	ret = sceMotionDevMagnSamplingStart();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionDevMagnSamplingStart(), ret=0x%08x\n", "motionCalib.c", 683, ret);
		goto cleanup;
	}
	ret = sceMotionDevSetSamplingMode(mode);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionDevSetSamplingMode(), ret=0x%08x\n", "motionCalib.c", 690, ret);
		goto cleanup;
	}
	ret = sceMotionDevSamplingStart();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionDevSamplingStart(), ret=0x%08x\n", "motionCalib.c", 696, ret);
		goto cleanup;
	}

	while (collected < totalNeeded) {
		int brk;
		int readCnt;
		int p;

		sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
		brk = s_motionBreakFlag;
		sceKernelUnlockMutex(s_motionWork.mutexId, 1);
		if (brk == 1) {
			ret = MOTION_CALIB_ERR_USER_BREAK;
			pdDbgPrint("%s:%d: error: MotionCalib:BreakFlagOn by User!\n", "motionCalib.c", 709);
			goto cleanup;
		}

		readCnt = sceMotionDevRead(devBuf, 64, &readInfo);
		if (readCnt < 0) {
			ret = readCnt;
			goto cleanup;
		}
		for (p = 0; p < readCnt && collected < totalNeeded; p++) {
			const SceUInt8 *pkt = ((const SceUInt8 *)devBuf) + p * 240;
			SceUInt8 pktMode = pkt[9];
			SceUInt8 pktStatus = pkt[10];
			SceUInt8 pktCnt = pkt[11];
			int s;

			if (pktMode != (SceUInt8)mode)
				continue;
			for (s = 0; s < (int)pktCnt && collected < totalNeeded; s++) {
				const SceUInt8 *rec = pkt + 28 + s * 36;
				SceUInt16 ts = (SceUInt16)(rec[0] | (rec[1] << 8));
				SceUInt16 flg = (SceUInt16)(rec[2] | (rec[3] << 8));
				SceUInt16 g0 = (SceUInt16)(rec[4] | (rec[5] << 8));
				SceUInt16 g1 = (SceUInt16)(rec[6] | (rec[7] << 8));
				SceUInt16 g2 = (SceUInt16)(rec[8] | (rec[9] << 8));
				SceUInt16 a0 = (SceUInt16)(rec[10] | (rec[11] << 8));
				SceUInt16 a1 = (SceUInt16)(rec[12] | (rec[13] << 8));
				SceUInt16 a2 = (SceUInt16)(rec[14] | (rec[15] << 8));
				SceUInt16 r0 = (SceUInt16)(rec[16] | (rec[17] << 8));
				SceUInt16 r1 = (SceUInt16)(rec[18] | (rec[19] << 8));
				SceUInt16 r2 = (SceUInt16)(rec[20] | (rec[21] << 8));
				SceInt16  m0 = (SceInt16)(rec[22] | (rec[23] << 8));
				SceInt16  m1 = (SceInt16)(rec[24] | (rec[25] << 8));
				SceInt16  m2 = (SceInt16)(rec[26] | (rec[27] << 8));
				SceUInt16 tp = (SceUInt16)(rec[30] | (rec[31] << 8));

				switch (work->target) {
				case 0:
					if ((flg & 4) != 0) {
						buf[0][collected] = (double)r0;
						buf[1][collected] = (double)r1;
						buf[2][collected] = (double)r2;
						collected++;
					}
					break;
				case 1:
					if (mode == 7 && (pktMode != 7 || (pktStatus & 0x40) == 0 || (pktStatus & 0x80) != 0))
						break;
					if ((flg & 1) != 0) {
						buf[0][collected] = (double)g0;
						buf[1][collected] = (double)g1;
						buf[2][collected] = (double)g2;
						collected++;
					}
					break;
				case 2:
					if ((flg & 8) != 0) {
						if (collected == 0) {
							prevMagnTs = ts;
							buf[0][0] = (double)m0;
							buf[1][0] = (double)m1;
							buf[2][0] = (double)m2;
							collected = 1;
						} else if ((int)ts > prevMagnTs) {
							work->stepCode = 4;
							_setMotionExecStatus(&work->execState);
							if ((int)ts - prevMagnTs > 9) {
								prevMagnTs = ts;
								buf[0][collected] = (double)m0;
								buf[1][collected] = (double)m1;
								buf[2][collected] = (double)m2;
								collected++;
							}
						} else if ((int)ts < prevMagnTs) {
							work->stepCode = 5;
							_setMotionExecStatus(&work->execState);
							if (0x10000 - prevMagnTs + (int)ts > 9) {
								prevMagnTs = ts;
								buf[0][collected] = (double)m0;
								buf[1][collected] = (double)m1;
								buf[2][collected] = (double)m2;
								collected++;
							}
						} else {
							work->stepCode = 6;
							_setMotionExecStatus(&work->execState);
							buf[0][collected - 1] = (double)m0;
							buf[1][collected - 1] = (double)m1;
							buf[2][collected - 1] = (double)m2;
						}
					} else {
						work->stepCode = 7;
						_setMotionExecStatus(&work->execState);
					}
					break;
				case 3:
					if ((flg & 2) != 0) {
						buf[0][collected] = (double)a0;
						buf[1][collected] = (double)a1;
						buf[2][collected] = (double)a2;
						collected++;
					}
					break;
				case 4:
					if ((flg & 0x10) != 0) {
						buf[1][collected] = (double)tp;
						collected++;
					}
					break;
				default:
					ret = MOTION_CALIB_ERR_INVALID_TARGET;
					pdDbgPrint("%s:%d: error: Invalid Target! (%d)\n", "motionCalib.c", 844, work->target);
					goto cleanup;
				}
			}
		}
		if (collected < totalNeeded)
			sceKernelDelayThread(8000);
	}

	_getMotionCalibStatus(work);
	work->execState = 1;
	work->stepCode = 3;
	work->lastRet = 0;
	_setMotionExecStatus(&work->execState);

	for (i = 0; i < 3; i++) {
		double sum = 0.0;
		double var = 0.0;
		SceUInt32 k;
		for (k = (SceUInt32)work->disposeCount; k < totalNeeded; k++)
			sum += buf[i][k];
		mean[i] = sum / (double)work->sampleCount;
		for (k = (SceUInt32)work->disposeCount; k < totalNeeded; k++) {
			double d = buf[i][k] - mean[i];
			var += d * d;
		}
		stddev[i] = sqrt(var / (double)work->sampleCount);
	}

	for (i = 0; i < 3; i++) {
		ret = _cast_dtof(mean[i], &work->avg[i]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _cast_dtof(), ret=0x%08x\n", "motionCalib.c", 889 + i * 5, ret);
			goto cleanup;
		}
	}
	for (i = 0; i < 3; i++) {
		ret = _cast_dtof(stddev[i], &work->stddev[i]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _cast_dtof(), ret=0x%08x\n", "motionCalib.c", 904 + i * 5, ret);
			goto cleanup;
		}
	}

	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	memcpy(s_motionWork.avg, work->avg, sizeof(work->avg));
	memcpy(s_motionWork.stddev, work->stddev, sizeof(work->stddev));
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);

	sampleCopy = (MotionCalibSamples *)malloc(sizeof(MotionCalibSamples));
	if (sampleCopy == NULL) {
		ret = MOTION_CALIB_ERR_NOMEM;
		pdDbgPrint("%s:%d: error: Cannnot Allocate Memory!\n", "motionCalib.c", 924);
		goto cleanup;
	}
	memset(sampleCopy, 0, sizeof(MotionCalibSamples));
	sampleCopy->count = (SceInt32)totalNeeded;
	for (i = 0; i < 3; i++) {
		SceUInt32 k;
		SceUInt32 lim = (totalNeeded < MOTION_MAX_SAMPLES) ? totalNeeded : MOTION_MAX_SAMPLES;
		for (k = 0; k < lim; k++)
			sampleCopy->axis[i][k] = buf[i][k];
	}
	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	memcpy(&s_motionSamples, sampleCopy, sizeof(MotionCalibSamples));
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);
	ret = 0;

cleanup:
	sceMotionDevSamplingStop();
	pdDbgPrint("%s:%d: debug: [MotionCalib] Sampling Stop!\n", "motionCalib.c", 946);
	for (i = 0; i < 3; i++) {
		if (buf[i] != NULL)
			free(buf[i]);
	}
	if (devBuf != NULL)
		free(devBuf);
	if (sampleCopy != NULL)
		free(sampleCopy);
	if (work != NULL) {
		_getMotionCalibStatus(work);
		work->execState = (ret != 0) ? 2 : 0;
		work->lastRet = ret;
		_setMotionExecStatus(&work->execState);
		_dispMotionCalibError(ret);
		free(work);
	} else {
		_dispMotionCalibError(ret);
	}
	s_motionWork.threadId = -1;
	sceKernelExitDeleteThread(ret);
	return ret;
}

static int _reqFlashWriteBarkleyThread(SceSize args, void *argp)
{
	MotionCalibWork *work = NULL;
	MotionCalibBlockData *readBlk = NULL;
	int ret;
	(void)args;
	(void)argp;

	work = (MotionCalibWork *)malloc(sizeof(MotionCalibWork));
	if (work == NULL) {
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!(malloc)\n", "motionCalib.c", 1158);
		ret = MOTION_CALIB_ERR_NOMEM;
		goto done_nomem;
	}
	readBlk = (MotionCalibBlockData *)malloc(sizeof(MotionCalibBlockData));
	if (readBlk == NULL) {
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!(malloc)\n", "motionCalib.c", 1165);
		ret = MOTION_CALIB_ERR_NOMEM;
		goto done_nomem;
	}
	memset(readBlk, 0, sizeof(MotionCalibBlockData));

	pdDbgPrint("%s:%d: debug: [MotionCalib] %s thread start!\n",
	           "motionCalib.c", 1172, "_reqFlashWriteBarkleyThread");
	_getMotionCalibStatus(work);
	work->execState = 1;
	work->stepCode = 8;
	work->lastRet = 0;
	_setMotionExecStatus(&work->execState);

	ret = _writeCalibrationData(&work->writeBlock);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _writeCalibrationData(), ret=0x%08x\n", "motionCalib.c", 1184, ret);
		goto done;
	}

	readBlk->blockId = work->writeBlock.blockId;
	readBlk->dataSize = work->writeBlock.dataSize;
	sceKernelDelayThread(100000);
	ret = _readCalibrationData(readBlk);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _readCalibrationData(), ret=0s%08x\n", "motionCalib.c", 1195, ret);
		goto done;
	}

	if (work->writeBlock.dataSize != 0) {
		SceUInt32 i;
		int mismatch = 0;
		for (i = 0; i < work->writeBlock.dataSize; i++) {
			if (work->writeBlock.data[i] != readBlk->data[i]) {
				mismatch = 1;
				pdDbgPrint("%s:%d: error: wdat[%d]:0x%02x , rdat[%d]:0x%02x\n",
				           "motionCalib.c", 1202, i, work->writeBlock.data[i], i, readBlk->data[i]);
			}
		}
		if (mismatch) {
			ret = MOTION_CALIB_ERR_COMPARE;
			pdDbgPrint("%s:%d: error: CompareError! ret=0x%08x\n", "motionCalib.c", 1209, ret);
		}
	}

done:
	pdDbgPrint("%s:%d: debug: [MotionCalib] %s End! ret=0x%08x \n",
	           "motionCalib.c", 1215, "_reqFlashWriteBarkleyThread", ret);
	_getMotionCalibStatus(work);
	work->execState = (ret < 0) ? 2 : 0;
	work->stepCode = 8;
	work->lastRet = ret;
	_setMotionExecStatus(&work->execState);
	free(work);
	free(readBlk);
	s_motionWork.threadId = -1;
	_dispMotionCalibError(ret);
	sceKernelExitDeleteThread(ret);
	return ret;

done_nomem:
	pdDbgPrint("%s:%d: debug: [MotionCalib] %s End! ret=0x%08x \n",
	           "motionCalib.c", 1215, "_reqFlashWriteBarkleyThread", ret);
	if (work != NULL) {
		_getMotionCalibStatus(work);
		work->execState = 2;
		work->stepCode = 8;
		work->lastRet = ret;
		_setMotionExecStatus(&work->execState);
		free(work);
	}
	s_motionWork.threadId = -1;
	_dispMotionCalibError(ret);
	sceKernelExitDeleteThread(ret);
	return ret;
}

int pdTestMotionCalibInit(void)
{
	SceUID mtx;
	int ret = 0;

	s_motionBreakFlag = 0;
	memset(&s_motionWork, 0, sizeof(s_motionWork));
	memset(&s_motionSamples, 0, sizeof(s_motionSamples));
	s_motionWork.threadId = -1;

	mtx = sceKernelCreateMutex("MotionCalibMutex", 0, 0, NULL);
	s_motionWork.mutexId = mtx;
	if (mtx < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateMutex() failed. ret=%08x\n", "motionCalib.c", 198, mtx);
		s_motionWork.execState = 2;
		s_motionWork.lastRet = mtx;
		ret = mtx;
	} else {
		s_motionWork.execState = 0;
		s_motionWork.lastRet = 0;
		ret = 0;
	}
	s_motionWork.stepCode = 1;
	_dispMotionCalibError(ret);
	return ret;
}

int pdTestMotionCalibCmdGetDeviceId(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt8 mac[6];
	SceUInt8 kibanId[32];
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 227, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=0x%08lx\n",
		           "motionCalib.c", 234, FACT_ERR_INVALID_ARG, (unsigned long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
		goto fail;
	}
	ret = pdLibIdStorageReadMacAddress(mac);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageReadMacAddress(), ret=0x%08x\n", "motionCalib.c", 241, ret);
		goto fail;
	}
	ret = pdLibIdStorageGetKibanId(kibanId, sizeof(kibanId));
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _getKibanId(), ret=0x%08x\n", "motionCalib.c", 248, ret);
		goto fail;
	}
	memcpy(&prmBuf[4], mac, 6);
	memcpy(&prmBuf[10], kibanId, 32);
	*prmLen = 38;
	_dispMotionCalibError(0);
	return 0;

fail:
	_dispMotionCalibError(ret);
	*prmLen = 0;
	return ret;
}

int pdTestMotionCalibCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	MotionCalibWork *work;
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 288, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 295, FACT_ERR_INVALID_ARG, (long)*prmLen);
		_dispMotionCalibError(FACT_ERR_INVALID_ARG);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	work = (MotionCalibWork *)malloc(sizeof(MotionCalibWork));
	if (work == NULL) {
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!(malloc)\n", "motionCalib.c", 301);
		_dispMotionCalibError(MOTION_CALIB_ERR_NOMEM);
		*prmLen = 0;
		return MOTION_CALIB_ERR_NOMEM;
	}
	ret = _getMotionCalibStatus(work);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _getMotionCalibStatus(), ret=0x%08x\n", "motionCalib.c", 308, ret);
		_dispMotionCalibError(ret);
		free(work);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = (SceUInt8)((work->stepCode & 0x3F) | ((work->execState & 3) << 6));
	prmBuf[5] = 0;
	prmBuf[6] = 0;
	prmBuf[7] = 0;
	*prmLen = 4;
	_dispMotionCalibError(ret);
	free(work);
	return ret;
}

int pdTestMotionCalibCmdSetSeqStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 totalSeq;
	SceUInt32 curSeq;
	SceInt32 errReport;
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;
	SceUInt32 netCfg[11];
	char text[32];
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 351, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 6) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 358, FACT_ERR_INVALID_ARG, (long)*prmLen);
		_dispMotionCalibError(FACT_ERR_INVALID_ARG);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}

	totalSeq = prmBuf[0];
	curSeq = prmBuf[1];
	errReport = (SceInt32)((SceUInt32)prmBuf[2] | ((SceUInt32)prmBuf[3] << 8) |
	                       ((SceUInt32)prmBuf[4] << 16) | ((SceUInt32)prmBuf[5] << 24));
	pdDbgPrint("%s:%d: debug: total=%d current=%d errorReport=0x%08X\n",
	           "motionCalib.c", 370, (int)totalSeq, (int)curSeq, (unsigned)errReport);

	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	s_motionWork.totalSeq = totalSeq;
	s_motionWork.currentSeq = curSeq;
	s_motionWork.errorReport = errReport;
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);

	if (curSeq == 255)
		_setMotionBreakFlag(1);

	if (curSeq == 255 || totalSeq >= curSeq) {
		pdDbgPrint("%s:%d: debug: [MotionCalib] TotalSequenceNo = 0x%02x , SequenceNo = 0x%02x\n",
		           "motionCalib.c", 2179, totalSeq, curSeq);
		pdTestClearMainFb();
		memset(netCfg, 0, sizeof(netCfg));
		ret = pdLibIdStorageGetNetConfig(3, netCfg);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibIdStorageGetNetConfig(), ret=0x%08x\n", "motionCalib.c", 2186, ret);

		surf.fb = pdTestGetCurrentFrameBuffer();
		surf.height = 544;
		surf.width = 960;
		surf.pitch = 960;
		style.sizeOrAlign = 0;
		style.fgColor = 0xFFFFFF;
		style.bgColor = 0;

		memset(text, 0, sizeof(text));
		snprintf(text, sizeof(text) - 1, "%d.%d.%d.%d",
		         (unsigned)((netCfg[2] >> 24) & 0xFF),
		         (unsigned)((netCfg[2] >> 16) & 0xFF),
		         (unsigned)((netCfg[2] >> 8) & 0xFF),
		         (unsigned)(netCfg[2] & 0xFF));
		pdLibSetPoint(&pt, 480, 100);
		pdLibFontDrawCenter(&surf, &pt, text, &style);

		snprintf(text, sizeof(text) - 1, "%d / %d", (int)curSeq, (int)totalSeq);
		pdLibSetPoint(&pt, 480, 140);
		pdLibFontDrawCenter(&surf, &pt, text, &style);

		pdLibSetPoint(&pt, 480, 200);
		if (totalSeq == curSeq) {
			style.fgColor = 0x00FF00;
			pdLibFontDrawCenter(&surf, &pt, "PASS", &style);
		} else if (curSeq == 255) {
			style.fgColor = 0x0000FF;
			pdLibFontDrawCenter(&surf, &pt, "FAIL", &style);
			style.fgColor = 0xFFFFFF;
			pdLibSetPoint(&pt, 480, 400);
			snprintf(text, sizeof(text) - 1, "ErrReport = 0x%08x", (unsigned)errReport);
			pdLibFontDrawCenter(&surf, &pt, text, &style);
		} else {
			style.fgColor = 0xFFFFFF;
			pdLibFontDrawCenter(&surf, &pt, "Running...", &style);
		}
	} else {
		pdDbgPrint("%s:%d: error: Sequenceno Invalid!\n", "motionCalib.c", 2171);
	}

	*prmLen = 0;
	_dispMotionCalibError(0);
	return 0;
}

int pdTestMotionCalibCmdStartMeasure(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 devInfoAll[24];
	MotionCalibWork *work = NULL;
	SceUInt32 sensor;
	SceInt32 axis;
	SceInt32 applyVal;
	SceUInt32 sampleCount;
	SceInt32 disposeCount;
	int gyroRefFix;
	int disableRecovery;
	SceUID thid;
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 427, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 5) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 434, FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
		goto fail_no_free;
	}

	sensor = (SceUInt32)(prmBuf[0] >> 4);
	axis = prmBuf[0] & 3;
	gyroRefFix = (prmBuf[0] & 4) != 0;
	disableRecovery = (prmBuf[0] & 8) != 0;
	applyVal = (SceInt16)(prmBuf[1] | (prmBuf[2] << 8));
	sampleCount = prmBuf[3];
	disposeCount = prmBuf[4];

	pdDbgPrint("%s:%d: debug: sensor=%d axis=%d apply=%d sample_count=%d dispose_count=%d\n",
	           "motionCalib.c", 447, (int)sensor, axis, applyVal, (int)sampleCount, disposeCount);

	ret = pdLibMotionDevGetDeviceInfoAll(devInfoAll);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceMotionDevGetDeviceInfoAll(), ret=0x%08x\n", "motionCalib.c", 452, ret);
		goto fail_no_free;
	}
	if (gyroRefFix && (SceUInt32)(devInfoAll[0] - 0x1010u) > 0x1F0u) {
		ret = MOTION_CALIB_ERR_GYRO_REF_FW;
		pdDbgPrint("%s:%d: error: This BarkleyFWVersion can not work [GYRO_REF_FIX]. FwVer=0x%04x\n",
		           "motionCalib.c", 460, devInfoAll[0]);
		goto fail_no_free;
	}
	if (disableRecovery && devInfoAll[0] < 0x2200u) {
		ret = MOTION_CALIB_ERR_DISABLE_REC_FW;
		pdDbgPrint("%s:%d: error: This BarkleyFirmwareVersion can not work [DISABLE_ERROR_RECOVERY]. fwv=0x%02x\n",
		           "motionCalib.c", 468, devInfoAll[0]);
		goto fail_no_free;
	}
	if (sensor == 3 || sensor > 4) {
		ret = FACT_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument <sensorNo=%d> ret=0x%08x\n",
		           "motionCalib.c", 478, (int)sensor, ret);
		goto fail_no_free;
	}
	if (sampleCount == 0) {
		ret = FACT_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 484, ret, (long)*prmLen);
		goto fail_no_free;
	}

	work = (MotionCalibWork *)malloc(sizeof(MotionCalibWork));
	if (work == NULL) {
		ret = MOTION_CALIB_ERR_NOMEM;
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!(malloc)\n", "motionCalib.c", 490);
		goto fail_no_free;
	}

	if (s_motionWork.threadId > 0) {
		ret = MOTION_CALIB_ERR_BUSY;
		pdDbgPrint("%s:%d: error: Now Processing...ret=0x%08x\n", "motionCalib.c", 497, ret);
	} else {
		thid = sceKernelCreateThread("MeasurementDataThread", _measurementDataThread,
		                             FACT_THREAD_PRIO_LOW, 0x1000, 0, FACT_CPU_AFFINITY_ALL, NULL);
		if (thid < 0) {
			ret = thid;
			pdDbgPrint("%s:%d: error: sceKernelCreateThread(), ret=0x%08x\n", "motionCalib.c", 511, thid);
		} else {
			s_motionWork.threadId = thid;
			sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
			memset(&s_motionSamples, 0, sizeof(s_motionSamples));
			sceKernelUnlockMutex(s_motionWork.mutexId, 1);

			_getMotionCalibStatus(work);
			work->target = (SceInt32)sensor;
			work->gyroRefFix = gyroRefFix;
			work->disableRecovery = disableRecovery;
			work->axis = axis;
			work->applyVal = applyVal;
			work->sampleCount = sampleCount;
			work->disposeCount = disposeCount;
			work->execState = 1;
			work->stepCode = 2;
			work->lastRet = 0;
			_setMotionExecStatus(&work->execState);

			sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
			s_motionWork.target = work->target;
			s_motionWork.gyroRefFix = work->gyroRefFix;
			s_motionWork.disableRecovery = work->disableRecovery;
			s_motionWork.axis = work->axis;
			s_motionWork.applyVal = work->applyVal;
			s_motionWork.sampleCount = work->sampleCount;
			s_motionWork.disposeCount = work->disposeCount;
			sceKernelUnlockMutex(s_motionWork.mutexId, 1);

			ret = sceKernelStartThread(thid, 0, NULL);
			if (ret < 0) {
				work->execState = 2;
				work->stepCode = 2;
				work->lastRet = ret;
				_setMotionExecStatus(&work->execState);
				s_motionWork.threadId = -1;
				pdDbgPrint("%s:%d: error: sceKernelStartThread() failed, ret=%08x\n", "motionCalib.c", 546, ret);
			} else {
				*prmLen = 0;
			}
		}
	}

	_dispMotionCalibError(ret);
	free(work);
	if (ret < 0)
		*prmLen = 0;
	return ret;

fail_no_free:
	_dispMotionCalibError(ret);
	*prmLen = 0;
	return ret;
}

int pdTestMotionCalibCmdGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	MotionCalibWork *work;
	int i;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 981, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 4) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 988, FACT_ERR_INVALID_ARG, (long)*prmLen);
		_dispMotionCalibError(FACT_ERR_INVALID_ARG);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	work = (MotionCalibWork *)malloc(sizeof(MotionCalibWork));
	if (work == NULL) {
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!!(malloc)\n", "motionCalib.c", 994);
		_dispMotionCalibError(MOTION_CALIB_ERR_NOMEM);
		*prmLen = 0;
		return MOTION_CALIB_ERR_NOMEM;
	}
	_getMotionCalibStatus(work);
	for (i = 0; i < 6; i++) {
		union { float f; SceUInt32 u; } cvt;
		cvt.f = (i < 3) ? work->avg[i] : work->stddev[i - 3];
		prmBuf[4 + i * 4 + 0] = (SceUInt8)((cvt.u >> 24) & 0xFF);
		prmBuf[4 + i * 4 + 1] = (SceUInt8)((cvt.u >> 16) & 0xFF);
		prmBuf[4 + i * 4 + 2] = (SceUInt8)((cvt.u >> 8) & 0xFF);
		prmBuf[4 + i * 4 + 3] = (SceUInt8)(cvt.u & 0xFF);
	}
	*prmLen = 24;
	_dispMotionCalibError(0);
	free(work);
	return 0;
}

int pdTestMotionCalibCmdReqFlashWrite(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	MotionCalibBlockData blk;
	SceInt32 blockId;
	SceUInt32 dataSize;
	SceUID thid;
	int ret;

	memset(&blk, 0, sizeof(blk));
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 1069, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0x203u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 1076, FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
		goto fail;
	}

	blockId = (SceInt8)prmBuf[0];
	dataSize = (SceUInt32)prmBuf[1] | ((SceUInt32)prmBuf[2] << 8);
	pdDbgPrint("%s:%d: debug: blockID=%d data_size=0x%04X\n", "motionCalib.c", 1086, blockId, dataSize);
	if ((SceUInt32)blockId > 1u || dataSize > sizeof(blk.data)) {
		ret = FACT_ERR_INVALID_ARG;
		goto fail;
	}

	blk.blockId = (SceUInt32)blockId;
	blk.dataSize = dataSize;
	if (dataSize != 0)
		memcpy(blk.data, &prmBuf[3], dataSize);

	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	memcpy(&s_motionWork.writeBlock, &blk, sizeof(blk));
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);

	if (s_motionWork.threadId > 0) {
		ret = MOTION_CALIB_ERR_BUSY;
		pdDbgPrint("%s:%d: error: Now Processing...ret=0x%08x\n", "motionCalib.c", 1106, ret);
		goto fail;
	}

	thid = sceKernelCreateThread("ReqFlashWriteBarkleyThread", _reqFlashWriteBarkleyThread,
	                             FACT_THREAD_PRIO_LOW, 0x1000, 0, FACT_CPU_AFFINITY_ALL, NULL);
	if (thid < 0) {
		ret = thid;
		pdDbgPrint("%s:%d: error: sceKernelCreateThread(), ret=0x%08x\n", "motionCalib.c", 1119, thid);
		goto fail;
	}
	s_motionWork.threadId = thid;
	ret = sceKernelStartThread(thid, 0, NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelStartThread() failed, ret=%08x\n", "motionCalib.c", 1127, ret);
		s_motionWork.threadId = -1;
		goto fail;
	}

	*prmLen = 0;
	_dispMotionCalibError(0);
	return 0;

fail:
	_dispMotionCalibError(ret);
	*prmLen = 0;
	return ret;
}

int pdTestMotionCalibCmdReadCalibData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	MotionCalibBlockData blk;
	SceInt32 blockId;
	SceUInt32 dataSize;
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 1571, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 3) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 1578, FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
		goto fail;
	}
	blockId = (SceInt8)prmBuf[0];
	dataSize = (SceUInt32)prmBuf[1] | ((SceUInt32)prmBuf[2] << 8);
	pdDbgPrint("%s:%d: debug: blockID=%d data_size=0x%04X\n", "motionCalib.c", 1584, blockId, dataSize);
	if ((SceUInt32)blockId > 1u) {
		ret = FACT_ERR_INVALID_ARG;
		goto fail;
	}

	memset(&blk, 0, sizeof(blk));
	blk.blockId = (SceUInt32)blockId;
	blk.dataSize = dataSize;
	ret = _readCalibrationData(&blk);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _readCalibrationData(), ret=0x%08x\n", "motionCalib.c", 1598, ret);
		goto fail;
	}

	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	memcpy(&s_motionWork.readBlock, &blk, sizeof(blk));
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);

	prmBuf[4] = (SceUInt8)(blk.dataSize & 0xFF);
	prmBuf[5] = (SceUInt8)((blk.dataSize >> 8) & 0xFF);
	memset(&prmBuf[6], 0, 512);
	if (blk.dataSize != 0) {
		SceUInt32 copyLen = (blk.dataSize <= 512u) ? blk.dataSize : 512u;
		memcpy(&prmBuf[6], blk.data, copyLen);
	}
	*prmLen = 514;
	_dispMotionCalibError(ret);
	return ret;

fail:
	_dispMotionCalibError(ret);
	*prmLen = 0;
	return ret;
}

int pdTestMotionCalibCmdGetRawSamples(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	MotionCalibSamples *samples;
	SceUInt32 outBytes = 0;
	int i;
	int a;
	int ret = 0;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 1642, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 4) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 1649, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	samples = (MotionCalibSamples *)malloc(sizeof(MotionCalibSamples));
	if (samples == NULL) {
		pdDbgPrint("%s:%d: error: Cannot Allocate Memory!\n", "motionCalib.c", 1655);
		*prmLen = 0;
		return MOTION_CALIB_ERR_NOMEM;
	}
	memset(samples, 0, sizeof(MotionCalibSamples));
	sceKernelLockMutex(s_motionWork.mutexId, 1, NULL);
	memcpy(samples, &s_motionSamples, sizeof(MotionCalibSamples));
	sceKernelUnlockMutex(s_motionWork.mutexId, 1);

	for (i = 0; i < samples->count && i < MOTION_MAX_SAMPLES; i++) {
		for (a = 0; a < 3; a++) {
			union { float f; SceUInt32 u; } cvt;
			ret = _cast_dtof(samples->axis[a][i], &cvt.f);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: _cast_dtof(), ret=0x%08x\n", "motionCalib.c", 1674, ret);
				free(samples);
				*prmLen = 0;
				return ret;
			}
			prmBuf[4 + outBytes + 0] = (SceUInt8)((cvt.u >> 24) & 0xFF);
			prmBuf[4 + outBytes + 1] = (SceUInt8)((cvt.u >> 16) & 0xFF);
			prmBuf[4 + outBytes + 2] = (SceUInt8)((cvt.u >> 8) & 0xFF);
			prmBuf[4 + outBytes + 3] = (SceUInt8)(cvt.u & 0xFF);
			outBytes += 4;
		}
	}

	*prmLen = outBytes;
	free(samples);
	return 0;
}

int pdTestMotionCalibCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "motionCalib.c", 2254);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 2262, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	g_factJigStopFlag = 1;
	*prmLen = 0;
	return 0;
}

int pdTestMotionCalibCmdUpdateFuncTest(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 2289, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 2296, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	ret = pdLibMotionDevUpdateFunctionTest();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibMotionDevUpdateFunctionTest(), ret=0x%08x\n", "motionCalib.c", 2302, ret);
	*prmLen = 0;
	return ret;
}

int pdTestMotionCalibCmdReadInternalData(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt16 catId;
	SceUInt16 regId;
	SceUInt16 val = 0;
	int ret;

	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x\n", "motionCalib.c", 2325, FACT_ERR_INVALID_ARG);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 4) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "motionCalib.c", 2332, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	catId = (SceUInt16)(prmBuf[0] | (prmBuf[1] << 8));
	regId = (SceUInt16)(prmBuf[2] | (prmBuf[3] << 8));
	pdDbgPrint("%s:%d: debug: CategoryId = 0x%04x , registerId = 0x%04x\n", "motionCalib.c", 2339, catId, regId);
	ret = pdLibMotionDevBarkleyReadInternalData(catId, regId, &val);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibMotionDevBarkleyReadInternalData(), ret=0x%08x\n", "motionCalib.c", 2343, ret);
		*prmLen = 0;
		return ret;
	}
	pdDbgPrint("%s:%d: debug: internalStatus = 0x%04x\n", "motionCalib.c", 2347, val);
	prmBuf[4] = (SceUInt8)(val & 0xFF);
	prmBuf[5] = (SceUInt8)((val >> 8) & 0xFF);
	*prmLen = 2;
	return ret;
}

int pdTestMotionCalibRun(int axisMode)
{
	(void)axisMode;
	return pdTestMotionCalibInit();
}

int pdTestMotionCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 buf[528];
	SceUInt32 len = (inLen <= 520u) ? (SceUInt32)inLen : 520u;
	int ret;

	memset(buf, 0, sizeof(buf));
	if (inBuf != NULL && len != 0)
		memcpy(buf, inBuf, len);

	switch (cmd) {
	case 0x01: ret = pdTestMotionCalibCmdGetDeviceId(buf, &len); break;
	case 0x02: ret = pdTestMotionCalibCmdGetStatus(buf, &len); break;
	case 0x03: ret = pdTestMotionCalibCmdSetSeqStatus(buf, &len); break;
	case 0x04: ret = pdTestMotionCalibCmdStartMeasure(buf, &len); break;
	case 0x05: ret = pdTestMotionCalibCmdGetResult(buf, &len); break;
	case 0x06: ret = pdTestMotionCalibCmdReqFlashWrite(buf, &len); break;
	case 0x07: ret = pdTestMotionCalibCmdReadCalibData(buf, &len); break;
	case 0x08: ret = pdTestMotionCalibCmdGetRawSamples(buf, &len); break;
	case 0x09: ret = pdTestMotionCalibCmdEnd(buf, &len); break;
	case 0x0A: ret = pdTestMotionCalibCmdUpdateFuncTest(buf, &len); break;
	case 0x0B: ret = pdTestMotionCalibCmdReadInternalData(buf, &len); break;
	default:   ret = FACT_ERR_INVALID_CMD; len = 0; break;
	}
	if (outBuf != NULL && outLen != NULL) {
		if (len != 0)
			memcpy(outBuf, &buf[4], len);
		*outLen = len;
	}
	return ret;
}
