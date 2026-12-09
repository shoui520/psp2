/*
 * NGP/kermit/src/application/factTest/power.c
 *
 * ARM multi-core memory stress threads, VNZ/VIP video decode stress commands,
 * and power configuration mode handlers for Sony's SDK 4.00 PlayStation Vita
 * factory test application.
 */

#include "factTest.h"

#define PWR_ERR_INVALID_ARG     ((int)0x80EE8401)
#define PWR_ERR_BAD_TID         ((int)0x80EE84C0)
#define PWR_ERR_STOPPING        ((int)0x80EE84C2)
#define PWR_ERR_ALREADY_RUNNING ((int)0x80EE84C3)
#define PWR_ERR_NOT_RUNNING     ((int)0x80EE84C4)
#define PWR_ERR_NOMEM           ((int)0x8001000C)

#define PWR_LOAD_THREADS        3
#define PWR_LOAD_BUF_SIZE       0x800000u /* 8 MiB */

static char      s_streamPathBuf[128];
static SceUID    s_armLoadTid[PWR_LOAD_THREADS] = { -1, -1, -1 };
static volatile SceInt32 s_armLoadStopReq = 0;
static SceInt32  s_armLoadResult[PWR_LOAD_THREADS] = { 0, 0, 0 };
static volatile SceInt32 s_armLoadActive[PWR_LOAD_THREADS] = { 0, 0, 0 };
static volatile SceInt32 s_armLoadLowCount = 0;

static char      s_vipStreamPath[128];
static void     *s_vipStreamBuf = SCE_NULL;
static SceInt32  s_vipStreamSize = 0;
static void     *s_vipInfoBuf = SCE_NULL;
static SceInt32  s_vipInfoSize = 0;
static char      s_vnzStreamPaths[2][64];

static int _getVideoStreamOnMemory(char **outBuf, SceInt32 *outSize)
{
	SceIoStat st;
	char *buf, *cursor;
	SceUID fd;
	SceInt32 remain;
	int ret;

	ret = sceIoGetstat(s_streamPathBuf, &st);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceIoGetstat(), ret=0x%08x\n", "power.c", 1000, ret);
		return ret;
	}
	*outSize = (SceInt32)st.st_size;
	buf = (char *)malloc((SceSize)st.st_size);
	if (buf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: malloc Error\n", "power.c", 1008);
		return -1;
	}
	*outBuf = buf;
	pdDbgPrint("%s:%d: debug: malloc, size=%d\n", "power.c", 1013, *outSize);

	fd = sceIoOpen(s_streamPathBuf, 1, 0);
	if (fd < 0) {
		pdDbgPrint("%s:%d: error: sceIoOpen(), ret=0x%08x\n", "power.c", 1017, fd);
		return fd;
	}

	remain = *outSize;
	cursor = buf;
	ret = fd;
	while (remain > 0) {
		SceSSize n = sceIoRead(fd, cursor, (SceSize)remain);
		ret = (int)n;
		if (n < 0 || n > remain) {
			pdDbgPrint("%s:%d: error: sceIoRead(), ret=0x%08x\n", "power.c", 1026, (int)n);
			break;
		}
		remain -= (SceInt32)n;
		cursor += n;
		pdDbgPrint("%s:%d: debug: sceIoRead(), ret=0x%08x, restSize=%d\n",
		           "power.c", 1031, (int)n, remain);
	}
	sceIoClose(fd);
	return ret;
}

static int _armCoreLoadBusyVerify(const volatile SceUInt32 *a, const volatile SceUInt32 *b)
{
	SceUInt32 i;
	SceUInt32 v = 0;
	SceUInt32 b0, b1;
	int err;

	for (i = 23860929u; i != 0u; --i)
		v = a[1];
	b0 = b[-2];
	b1 = b[-1];
	err = (b0 != 0x55555555u || v != 0xAAAAAAAAu) ? 1 : 0;
	if (b1 != 0x55555555u)
		err |= 1;
	return err;
}

static int _armCoreLoadProcessThreadLowPriority(SceSize args, void *argp)
{
	SceUID self = sceKernelGetThreadId();
	SceUInt32 *buf = SCE_NULL;
	int idx, ret;
	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: %s() : thread start\n", "power.c", 534, "_armCoreLoadProcessThreadLowPriority");
	for (idx = 0; idx < PWR_LOAD_THREADS; ++idx) {
		if (self == s_armLoadTid[idx])
			break;
	}
	if (idx == PWR_LOAD_THREADS) {
		pdDbgPrint("%s:%d: error: Invalid SystemPowerTest ThreadId!\n", "power.c", 548);
		ret = PWR_ERR_BAD_TID;
		goto done;
	}

	s_armLoadResult[idx] = 0;
	buf = (SceUInt32 *)malloc(PWR_LOAD_BUF_SIZE);
	if (buf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Err: malloc 8MiB failed!!\n", "power.c", 557);
		ret = PWR_ERR_NOMEM;
	} else {
		s_armLoadActive[idx] = 1;
		for (;;) {
			memset(buf, 0, PWR_LOAD_BUF_SIZE);
			buf[699042]  = 0xAAAAAAAAu;
			buf[1398084] = 0x55555555u;
			_armCoreLoadBusyVerify(&buf[699050], &buf[1398100]);
			s_armLoadLowCount++;
			if (s_armLoadStopReq == 1)
				break;
			sceKernelDelayThread(200);
		}
		ret = 0;
	}

	free(buf);
	s_armLoadTid[idx] = -1;
	s_armLoadResult[idx] = ret;
	s_armLoadActive[idx] = 0;

done:
	pdDbgPrint("%s:%d: debug: %s() : thread end\n", "power.c", 594, "_armCoreLoadProcessThreadLowPriority");
	sceKernelExitDeleteThread(ret);
	return ret;
}

static int _armCoreLoadProcessThread(SceSize args, void *argp)
{
	SceUID self = sceKernelGetThreadId();
	SceUInt32 *buf = SCE_NULL;
	int idx, ret;
	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: %s() : thread start\n", "power.c", 458, "_armCoreLoadProcessThread");
	for (idx = 0; idx < PWR_LOAD_THREADS; ++idx) {
		if (self == s_armLoadTid[idx])
			break;
	}
	if (idx == PWR_LOAD_THREADS) {
		pdDbgPrint("%s:%d: error: Invalid SystemPowerTest ThreadId!\n", "power.c", 472);
		ret = PWR_ERR_BAD_TID;
		goto done;
	}

	s_armLoadResult[idx] = 0;
	buf = (SceUInt32 *)malloc(PWR_LOAD_BUF_SIZE);
	if (buf == SCE_NULL) {
		pdDbgPrint("%s:%d: error: Err: malloc 8MiB failed!!\n", "power.c", 481);
		ret = PWR_ERR_NOMEM;
	} else {
		s_armLoadActive[idx] = 1;
		sceKernelDelayThread(100000);
		do {
			memset(buf, 0, PWR_LOAD_BUF_SIZE);
			buf[699042]  = 0xAAAAAAAAu;
			buf[1398084] = 0x55555555u;
			_armCoreLoadBusyVerify(&buf[699050], &buf[1398100]);
		} while (s_armLoadStopReq != 1);
		ret = 0;
	}

	free(buf);
	s_armLoadTid[idx] = -1;
	s_armLoadResult[idx] = ret;
	s_armLoadActive[idx] = 0;

done:
	pdDbgPrint("%s:%d: debug: %s() : thread end\n", "power.c", 515, "_armCoreLoadProcessThread");
	sceKernelExitDeleteThread(ret);
	return ret;
}

int pdTestPowerInitArmCoreLoad(void)
{
	int i;
	s_armLoadStopReq = 0;
	for (i = 0; i < PWR_LOAD_THREADS; ++i) {
		s_armLoadTid[i] = -1;
		s_armLoadResult[i] = 0;
		s_armLoadActive[i] = 0;
	}
	return 0;
}

int pdTestPowerStopArmCoreLoad(void)
{
	if (s_armLoadStopReq == 1)
		return PWR_ERR_STOPPING;
	if (s_armLoadTid[0] < 0 && s_armLoadTid[1] < 0 && s_armLoadTid[2] < 0)
		return PWR_ERR_NOT_RUNNING;
	s_armLoadStopReq = 1;
	return 0;
}

int pdTestPowerCmdArmCoreLoadCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	char name[32];
	int i, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "power.c", 246);
		return PWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n", "power.c", 252, (long)*prmLen);
		*prmLen = 0;
		return PWR_ERR_INVALID_ARG;
	}

	if (prmBuf[0] == 1u) {
		if (s_armLoadTid[0] >= 0 || s_armLoadTid[1] >= 0 || s_armLoadTid[2] >= 0) {
			ret = PWR_ERR_ALREADY_RUNNING;
		} else if (s_armLoadStopReq == 1) {
			ret = PWR_ERR_STOPPING;
		} else {
			for (i = 0; i < PWR_LOAD_THREADS; ++i) {
				SceKernelThreadEntry entry = (i == 2) ? _armCoreLoadProcessThreadLowPriority
				                                      : _armCoreLoadProcessThread;
				int prio = (i == 2) ? 0x1000011F : FACT_THREAD_PRIO_LOW;
				snprintf(name, sizeof(name), "FactTest_ArmLoad_Process_%d", i);
				s_armLoadTid[i] = sceKernelCreateThread(name, entry, prio, 0x1000u,
				                                        0, FACT_CPU_AFFINITY_ALL, SCE_NULL);
				if (s_armLoadTid[i] < 0) {
					int j;
					ret = s_armLoadTid[i];
					pdDbgPrint("%s:%d: error: sceKernelCreateThread(), ret=0x%08x\n",
					           "power.c", 291, ret);
					for (j = i - 1; j >= 0; --j) {
						sceKernelDeleteThread(s_armLoadTid[j]);
						s_armLoadTid[j] = -1;
					}
					goto done;
				}
			}
			for (i = 0; i < PWR_LOAD_THREADS; ++i) {
				ret = sceKernelStartThread(s_armLoadTid[i], 0, SCE_NULL);
				if (ret < 0) {
					int j;
					pdDbgPrint("%s:%d: error: sceKernelStartThread(), ret=0x%08x\n",
					           "power.c", 304, ret);
					s_armLoadStopReq = 1;
					for (j = i - 1; j >= 0; --j) {
						while (s_armLoadTid[j] >= 0)
							sceKernelDelayThread(1000);
					}
					for (j = i; j < PWR_LOAD_THREADS; ++j) {
						sceKernelDeleteThread(s_armLoadTid[j]);
						s_armLoadTid[j] = -1;
					}
					goto done;
				}
			}
			ret = 0;
		}
	} else if (prmBuf[0] == 0u) {
		ret = pdTestPowerStopArmCoreLoad();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: powerCtrlStopArmCoreLoad(), ret=0x%08x\n", "power.c", 323, ret);
	} else {
		ret = PWR_ERR_INVALID_ARG;
	}

done:
	*prmLen = 0;
	return ret;
}

int pdTestPowerCmdArmCoreLoadStatusEx(SceUInt8 *prmBuf, SceUInt32 *prmLen, int detailed)
{
	int i;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "power.c", 388);
		return PWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n", "power.c", 394, (long)*prmLen);
		*prmLen = 0;
		return PWR_ERR_INVALID_ARG;
	}

	if (s_armLoadTid[0] < 0 && s_armLoadTid[1] < 0 && s_armLoadTid[2] < 0 &&
	    s_armLoadActive[0] == 0 && s_armLoadActive[1] == 0 && s_armLoadActive[2] == 0) {
		prmBuf[4] = 0;
		s_armLoadStopReq = 0;
	} else if (!detailed ||
	           (s_armLoadTid[0] >= 0 && s_armLoadTid[1] >= 0 && s_armLoadTid[2] >= 0 &&
	            s_armLoadActive[0] == 1 && s_armLoadActive[1] == 1 && s_armLoadActive[2] == 1)) {
		prmBuf[4] = 1;
	} else {
		prmBuf[4] = 2;
	}

	for (i = 0; i < PWR_LOAD_THREADS; ++i)
		memcpy(&prmBuf[5 + i * 4], &s_armLoadResult[i], 4u);

	*prmLen = 13u;
	return 0;
}

int pdTestPowerCmdArmCoreLoadStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return pdTestPowerCmdArmCoreLoadStatusEx(prmBuf, prmLen, 0);
}

int pdTestPowerCmdVnzVipAudioCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	struct {
		SceInt32    mode;
		const char *filePath;
	} ap;
	char path[128];
	int ret;

	snprintf(path, sizeof(path), "%s%s", pdFactGetMediaRoot(), "data/audio/stream/at9_48k_2ch.at9");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "power.c", 120);
		return PWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		*prmLen = 0;
		return PWR_ERR_INVALID_ARG;
	}

	if (prmBuf[0] == 0u) {
		ret = pdLibVnzVipAudioStop();
	} else if (prmBuf[0] == 1u) {
		ap.mode     = 1;
		ap.filePath = path;
		ret = pdLibVnzVipAudioStart(&ap);
	} else {
		ret = PWR_ERR_INVALID_ARG;
	}
	*prmLen = 0;
	return ret;
}

int pdTestPowerCmdVipVideoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "power.c", 697);
		return PWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n", "power.c", 703, (long)*prmLen);
		ret = PWR_ERR_INVALID_ARG;
		pdLibVnzVipVideoStop();
		*prmLen = 0;
		return ret;
	}

	if (prmBuf[0] == 0u) {
		ret = pdLibVnzVipVideoStop();
		pdDbgPrint("%s:%d: debug: pdLibVnzVipVideoStop(), ret=0x%08x\n", "power.c", 712, ret);
		if (ret < 0)
			pdLibVnzVipVideoStop();
	} else if (prmBuf[0] == 1u) {
		int tries;
		SceUID fd = -1;
		PdVnzVipStartParam vp;

		snprintf(s_vipStreamPath, sizeof(s_vipStreamPath), "%s%s",
		         pdFactGetMediaRoot(), "data/video/stream/VipTest_1920x1080_50M_ref4.bsf");
		for (tries = 4; tries > 0; --tries) {
			fd = sceIoOpen(s_vipStreamPath, 1, 256);
			if (fd >= 0)
				break;
			pdDbgPrint("%s:%d: error: sceIoOpen(), ret=0x%08x\n", "power.c", 724, fd);
			vshIoUmount(SCE_VSH_MOUNT_UX0, 1, 0, 0);
			vshIoMountWrapper(2048, 0, 0);
		}
		if (fd < 0) {
			ret = fd;
			pdDbgPrint("%s:%d: debug: ERROR : 0x%08x\n", "power.c", 737, ret);
			pdLibVnzVipVideoStop();
			*prmLen = 0;
			return ret;
		}
		sceIoClose(fd);

		memset(&vp, 0, sizeof(vp));
		vp.mode       = 0;
		vp.streamBuf  = s_vipStreamBuf;
		vp.streamSize = s_vipStreamSize;
		vp.infoBuf    = s_vipInfoBuf;
		vp.infoSize   = s_vipInfoSize;
		vp.width      = 1920;
		vp.height     = 1080;
		vp.refFrames  = 4;
		ret = pdLibVnzVipVideoStart(&vp);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibVnzVipVideoStart(), ret=0x%08x\n", "power.c", 756, ret);
			pdLibVnzVipVideoStop();
		} else {
			memset(&vp, 0, sizeof(vp));
			vp.mode      = 3;
			vp.width     = 640;
			vp.height    = 480;
			vp.refFrames = 1;
			ret = pdLibVnzVipVideoStart(&vp);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibVnzVipVideoStart(), ret=0x%08x\n", "power.c", 771, ret);
				pdLibVnzVipVideoStop();
			}
		}
	} else {
		ret = PWR_ERR_INVALID_ARG;
		pdLibVnzVipVideoStop();
	}

	*prmLen = 0;
	return ret;
}

int pdTestPowerCmdVnzVipVideoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "power.c", 812);
		return PWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n", "power.c", 818, (long)*prmLen);
		pdLibVnzVipVideoStop();
		*prmLen = 0;
		return PWR_ERR_INVALID_ARG;
	}

	if (prmBuf[0] == 0u) {
		ret = pdLibVnzVipVideoStop();
		pdDbgPrint("%s:%d: debug: pdLibVnzVipVideoStop(), ret=0x%08x\n", "power.c", 827, ret);
		if (ret < 0)
			pdLibVnzVipVideoStop();
	} else if (prmBuf[0] == 1u) {
		SceUID fd;
		PdVnzVipStartParam vp;

		snprintf(s_vnzStreamPaths[0], sizeof(s_vnzStreamPaths[0]), "%s%s",
		         pdFactGetMediaRoot(), "data/video/stream/VipTest_1920x1080_50M_ref4.bsf");
		fd = sceIoOpen(s_vnzStreamPaths[0], 1, 256);
		if (fd < 0) {
			ret = fd;
			pdDbgPrint("%s:%d: error: sceIoOpen(), ret=0x%08x\n", "power.c", 837, ret);
			pdLibVnzVipVideoStop();
		} else {
			sceIoClose(fd);
			memset(&vp, 0, sizeof(vp));
			vp.mode      = 0;
			vp.filePath  = s_vnzStreamPaths[0];
			vp.width     = 1920;
			vp.height    = 1080;
			vp.refFrames = 4;
			ret = pdLibVnzVipVideoStart(&vp);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibVnzVipVideoStart(), ret=0x%08x\n", "power.c", 850, ret);
				pdLibVnzVipVideoStop();
			} else {
				snprintf(s_vnzStreamPaths[1], sizeof(s_vnzStreamPaths[1]), "%s%s",
				         pdFactGetMediaRoot(), "data/video/stream/VnzTest_1280x720_4M_ref5.bsf");
				fd = sceIoOpen(s_vnzStreamPaths[1], 1, 256);
				if (fd < 0) {
					ret = fd;
					pdDbgPrint("%s:%d: error: sceIoOpen(), ret=0x%08x\n", "power.c", 859, ret);
					pdLibVnzVipVideoStop();
				} else {
					sceIoClose(fd);
					memset(&vp, 0, sizeof(vp));
					vp.mode      = 1;
					vp.filePath  = s_vnzStreamPaths[1];
					vp.width     = 1280;
					vp.height    = 720;
					vp.refFrames = 5;
					ret = pdLibVnzVipVideoStart(&vp);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: pdLibVnzVipVideoStart(), ret=0x%08x\n", "power.c", 872, ret);
						pdLibVnzVipVideoStop();
					}
				}
			}
		}
	} else {
		ret = PWR_ERR_INVALID_ARG;
		pdLibVnzVipVideoStop();
	}

	*prmLen = 0;
	return ret;
}

int pdTestPowerCmdSetConfigMode(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int mode, ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "power.c", 905);
		return PWR_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: invalid argument length(%ld)\n", "power.c", 911, (long)*prmLen);
		*prmLen = 0;
		return PWR_ERR_INVALID_ARG;
	}

	if (prmBuf[0] == 0u) {
		mode = 0x80;
	} else if (prmBuf[0] == 1u) {
		mode = 0x10880;
	} else {
		*prmLen = 0;
		return PWR_ERR_INVALID_ARG;
	}

	ret = scePowerSetConfigurationMode(mode);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: scePowerSetConfigurationMode(), ret=0x%08x\n", "power.c", 933, ret);
	*prmLen = 0;
	return ret;
}

int pdTestPowerGetArmCoreLoadLowCount(void)
{
	return (int)s_armLoadLowCount;
}

int powerGetVideoStreamOnMemory(void)
{
	int ret;

	snprintf(s_streamPathBuf, sizeof(s_streamPathBuf), "%s%s",
	         pdFactGetMediaRoot(), "data/video/stream/VipTest_1920x1080_50M_ref4.bsf");
	ret = _getVideoStreamOnMemory((char **)&s_vipStreamBuf, &s_vipStreamSize);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _getVideoStreamOnMemory(), ret=0x%08x\n", "power.c", 963, ret);
		return ret;
	}

	snprintf(s_streamPathBuf, sizeof(s_streamPathBuf), "%s%s.info",
	         pdFactGetMediaRoot(), "data/video/stream/VipTest_1920x1080_50M_ref4.bsf");
	ret = _getVideoStreamOnMemory((char **)&s_vipInfoBuf, &s_vipInfoSize);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: _getVideoStreamOnMemory(), ret=0x%08x\n", "power.c", 971, ret);
	return ret;
}

int pdTestPowerStartArmCoreLoad(int coreMask, int level)
{
	SceUInt8 prm = 1;
	SceUInt32 len = 1;
	(void)coreMask;
	(void)level;
	return pdTestPowerCmdArmCoreLoadCtrl(&prm, &len);
}

int pdTestPowerGetArmCoreLoadStatus(int *outActive)
{
	if (outActive != SCE_NULL)
		*outActive = (s_armLoadActive[0] || s_armLoadActive[1] || s_armLoadActive[2]) ? 1 : 0;
	return 0;
}

int pdTestPowerPlayVideoStream(void)
{
	SceUInt8 prm = 1;
	SceUInt32 len = 1;
	return pdTestPowerCmdVipVideoCtrl(&prm, &len);
}
