#include "pd_common.h"

#define SCE_PD_SDIF_ERROR_INVALID_ARG       ((int)0x80020005)
#define SCE_PD_SDIF_ERROR_NO_CONTEXT        ((int)0x80EE2001)
#define SCE_SDIF_ERROR_TIMEOUT              ((int)0x80320002)
#define SCE_SDIF_ERROR_CMD8_PATTERN         ((int)0x80320160)
#define SCE_SDIF_ERROR_CMD8_VOLTAGE         ((int)0x80320161)

typedef struct SceSdifHostInfo {
    SceUInt32 field_0;
    SceUInt32 ocr;
    SceUInt16 rca;
    SceUInt16 field_A;
} SceSdifHostInfo;

typedef struct SceSdifDeviceInfo {
    SceUInt32 words[10];
} SceSdifDeviceInfo;

typedef struct SceSdifContextPart {
    void *host;
} SceSdifContextPart;

typedef struct SceSdifCmd {
    SceUInt32 flags;
    SceUInt32 cmd;
    SceUInt32 arg;
    void *buf;
    SceUInt16 blockSize;
    SceUInt16 numBlocks;
    SceUInt32 resp[4];
    SceUInt32 reserved[2];
} SceSdifCmd;

typedef struct ScePdPfsMountParam {
    SceUInt8 hasKey;
    SceUInt8 pad[3];
    SceUInt32 mode;
    char path[64];
    char mountPoint[16];
    SceUInt8 key[16];
} ScePdPfsMountParam;

/* Imported kernel functions */
extern int SceSysrootForDriver_8AA268D6(int id);
extern SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type, SceSize size, void *opt);
extern int sceKernelGetMemBlockBase(SceUID uid, void **basep);
extern int sceKernelFreeMemBlock(SceUID uid);
extern int sceKernelDelayThread(SceUInt32 delay);
extern int sceGpioSetPortMode(int bus, int port, int mode);
extern int sceGpioPortSet(int bus, int port);
extern int sceGpioPortClear(int bus, int port);
extern int sceMmcWriteSectorInternal(SceSdifContextPart *ctx, SceUInt32 sector, const void *buf, SceUInt16 nSectors);
extern int SceSdifForDriver_22C82E79(SceUInt32 idx, SceSdifContextPart **outCtx);
extern int SceSdifForDriver_36A2B01B(int a0, int a1, int a2, int a3);
extern int SceSdifForDriver_3DF7E207(int idx, SceSdifDeviceInfo *outInfo);
extern int SceSdifForDriver_475D8E45(int a0, int a1, int a2, int a3);
extern int sceSdifGetCardStatus(void *host, SceUInt32 *outStatus);
extern SceSdifContextPart *sceSdifGetSdContextPartValidateMmc(SceUInt32 idx);
extern int sceMmcReadSector(SceSdifContextPart *ctx, SceUInt32 sector, void *buf, SceUInt16 nSectors);
extern int sceSdifGetHostInfo(int idx, SceSdifHostInfo *outInfo);
extern int sceSdifSendCmd(int idx, SceSdifCmd *cmd);
extern int SceSdifForDriver_B9593652(SceSdifContextPart *ctx, SceUInt32 sector, void *buf, SceUInt16 nSectors);
extern SceSdifContextPart *SceSdifForDriver_B9EA5B1E(SceUInt32 idx);
extern int SceSdifForDriver_C1271539(SceUInt32 idx, SceSdifContextPart **outCtx);
extern int sceSdWriteSectorInternal(SceSdifContextPart *ctx, SceUInt32 sector, const void *buf, SceUInt16 nSectors);
extern int SceSblGcAuthMgrGcAuthForDriver_68781760(int a0, int a1, int a2, int a3);
extern int scePfsMount2(const char *path, const char *mountPoint, const void *key, SceUInt32 mode);
extern int scePfsDisapprove(const char *mountPoint, SceUInt64 authId);
extern int scePfsUnmount(const char *mountPoint);
extern int scePfsApprove(const char *mountPoint, SceUInt64 authId);

static const SceUInt64 g_pfsAuthIds[7] = {
    0x2F00000000000001ULL,
    0x2200000000000001ULL,
    0x2800000000000001ULL,
    0x2800000000007001ULL,
    0x2800F00000000001ULL,
    0x2801000000000001ULL,
    0x2801000000000029ULL
};

static SceSdifHostInfo g_hostInfo3;
static SceSdifHostInfo g_hostInfo0;
static SceSdifHostInfo g_sdHostInfo0;
static SceSdifDeviceInfo g_devInfo0;
static SceSdifDeviceInfo g_devInfo1;
static SceSdifHostInfo g_hostInfo1;
static SceSdifHostInfo g_sdHostInfo1;
static SceSdifDeviceInfo g_devInfo3;
static SceSdifContextPart *g_mmcCtx[2];
static SceSdifContextPart *g_sdCtx;

static SceSize calcUserMapSize(SceUInt32 byteLen)
{
    if (byteLen <= 4096U)
        return 4096U;
    return (((byteLen - 4097U) >> 12) + 2U) << 12;
}

static int sendSimpleMmcCmd(SceUInt32 idx, SceUInt32 flags, SceUInt32 cmdIdx, SceUInt32 arg)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (idx > 1U) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        cmd.flags = flags;
        cmd.cmd = cmdIdx;
        cmd.arg = arg;
        cmd.buf = NULL;
        cmd.blockSize = 512;
        cmd.numBlocks = 1;
        ret = sceSdifSendCmd((int)idx, &cmd);
    }

    sceSyscallLeave(state);
    return ret;
}

int module_start(SceSize arglen, const void *argp)
{
    SceUInt32 outer = sceSyscallEnter();
    SceUInt32 inner;

    inner = sceSyscallEnter();
    SceSdifForDriver_3DF7E207(0, &g_devInfo0);
    sceSyscallLeave(inner);

    inner = sceSyscallEnter();
    SceSdifForDriver_3DF7E207(1, &g_devInfo1);
    sceSyscallLeave(inner);

    if (SceSysrootForDriver_8AA268D6(11) != 0) {
        inner = sceSyscallEnter();
        SceSdifForDriver_3DF7E207(3, &g_devInfo3);
        sceSyscallLeave(inner);
    }

    inner = sceSyscallEnter();
    sceSdifGetHostInfo(0, &g_hostInfo0);
    sceSyscallLeave(inner);

    inner = sceSyscallEnter();
    sceSdifGetHostInfo(1, &g_hostInfo1);
    sceSyscallLeave(inner);

    if (SceSysrootForDriver_8AA268D6(11) != 0) {
        inner = sceSyscallEnter();
        sceSdifGetHostInfo(3, &g_hostInfo3);
        sceSyscallLeave(inner);
    }

    sceSyscallLeave(outer);
    return SCE_KERNEL_START_SUCCESS;
}

int ScePdSdif_04433803(int idx, void *userOut)
{
    SceSdifDeviceInfo info;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL) {
        ret = SCE_PD_SDIF_ERROR_INVALID_ARG;
    } else {
        ret = SceSdifForDriver_3DF7E207(idx, &info);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userOut, &info, sizeof(info));
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_2F3B53F5(int a0, int a1, int a2, int a3)
{
    SceUInt32 state = sceSyscallEnter();
    int ret = SceSdifForDriver_475D8E45(a0, a1, a2, a3);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_4EB5EA50(const void *userParam)
{
    SceUInt64 authIds[7];
    ScePdPfsMountParam param;
    SceUInt32 state = sceSyscallEnter();
    int i, ret;

    for (i = 0; i < 7; i++)
        authIds[i] = g_pfsAuthIds[i];

    if (userParam == NULL) {
        sceSyscallLeave(state);
        return SCE_PD_SDIF_ERROR_INVALID_ARG;
    }

    memset(&param, 0, sizeof(param));
    ret = sceKernelCopyFromUser(&param, userParam, sizeof(param));
    if (ret >= 0) {
        ret = scePfsMount2(param.path, param.mountPoint, param.hasKey ? param.key : NULL, param.mode);
        if (ret == 0) {
            for (i = 0; i < 7; i++) {
                ret = scePfsApprove(param.mountPoint, authIds[i]);
                if (ret != 0)
                    break;
            }
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_CCEA76C6(const char *userMountPoint, SceSize len)
{
    SceUInt64 authIds[7];
    char mountPoint[16];
    SceUInt32 state = sceSyscallEnter();
    int i, ret;

    for (i = 0; i < 7; i++)
        authIds[i] = g_pfsAuthIds[i];

    memset(mountPoint, 0, sizeof(mountPoint));
    if (userMountPoint == NULL || (SceUInt32)(len - 1U) > 14U) {
        sceSyscallLeave(state);
        return SCE_PD_SDIF_ERROR_INVALID_ARG;
    }

    ret = sceKernelCopyFromUser(mountPoint, userMountPoint, len);
    if (ret >= 0) {
        for (i = 0; i < 7; i++) {
            ret = scePfsDisapprove(mountPoint, authIds[i]);
            if (ret != 0)
                break;
        }
        if (ret == 0) {
            ret = scePfsUnmount(mountPoint);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_56C48847(SceUInt32 idx, void *userOut)
{
    SceUInt32 state = sceSyscallEnter();
    SceSdifContextPart *ctx;
    int ret;

    if (userOut == NULL || idx > 1U) {
        sceSyscallLeave(state);
        return SCE_PD_SDIF_ERROR_INVALID_ARG;
    }

    ctx = sceSdifGetSdContextPartValidateMmc(idx);
    g_mmcCtx[idx] = ctx;
    if (ctx == NULL) {
        ret = SCE_PD_SDIF_ERROR_NO_CONTEXT;
    } else {
        ret = sceKernelCopyToUser(userOut, ctx, 0x398);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_52369B35(SceUInt32 idx, void *userOut)
{
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL || idx > 1U) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    ret = SceSdifForDriver_22C82E79(idx, &g_mmcCtx[idx]);
    if (ret >= 0) {
        ret = sceKernelCopyToUser(userOut, g_mmcCtx[idx], 0x398);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_0E8AF752(SceUInt32 idx, SceUInt32 *userOut)
{
    SceUInt32 status;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL || idx > 1U) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        ret = sceSdifGetCardStatus(g_mmcCtx[idx]->host, &status);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userOut, &status, sizeof(status));
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_AFC6971F(SceUInt32 idx, SceUInt32 sector, void *userBuf, SceUInt32 nSectors)
{
    SceUInt32 byteLen = nSectors << 9;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userBuf == NULL || ((SceInt32)byteLen < 0) || idx > 1U || nSectors >= 0x10000U) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        SceSize mapSize = calcUserMapSize(byteLen);
        void *kbuf = NULL;
        SceSize ksize = 0;
        SceUInt32 kofs = 0;
        SceUID mapUid = sceKernelUserMap("ScePdMmcReadSector", 2, userBuf, mapSize, &kbuf, &ksize, &kofs);
        if (mapUid < 0) {
            ret = mapUid;
        } else {
            ret = sceMmcReadSector(g_mmcCtx[idx], sector, (SceUInt8 *)kbuf + kofs, (SceUInt16)nSectors);
            sceKernelUserUnmap(mapUid, userBuf, mapSize);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_04589B93(SceUInt32 idx, SceUInt32 sector, const void *userBuf, SceUInt32 nSectors)
{
    SceUInt32 byteLen = nSectors << 9;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userBuf == NULL || ((SceInt32)byteLen < 0) || idx > 1U || nSectors >= 0x10000U) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        SceSize mapSize = calcUserMapSize(byteLen);
        void *kbuf = NULL;
        SceSize ksize = 0;
        SceUInt32 kofs = 0;
        SceUID mapUid = sceKernelUserMap("ScePdMmcWriteSector", 2, userBuf, mapSize, &kbuf, &ksize, &kofs);
        if (mapUid < 0) {
            ret = mapUid;
        } else {
            ret = sceMmcWriteSectorInternal(g_mmcCtx[idx], sector, (const SceUInt8 *)kbuf + kofs, (SceUInt16)nSectors);
            sceKernelUserUnmap(mapUid, userBuf, mapSize);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_47DBC4A1(int idx)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUInt32 ocr;
    int tries = 100;
    int ret;

    if (idx == 0) {
        ocr = g_hostInfo0.ocr | 0x40000000U;
    } else if (idx == 1) {
        ocr = g_hostInfo1.ocr | 0x40000000U;
    } else {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    cmd.flags = 0x42;
    cmd.cmd = 1;
    cmd.arg = ocr;
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    for (;;) {
        ret = sceSdifSendCmd(idx, &cmd);
        if (ret < 0)
            break;
        if ((SceInt32)cmd.resp[0] < 0) {
            ret = 0;
            break;
        }
        sceKernelDelayThread(10000);
        if (--tries == 0) {
            ret = SCE_SDIF_ERROR_TIMEOUT;
            break;
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_D97F609F(SceUInt32 idx, void *userOut)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL || idx > 1U) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        cmd.flags = 0x32;
        cmd.cmd = 2;
        cmd.arg = 0;
        cmd.buf = NULL;
        cmd.blockSize = 512;
        cmd.numBlocks = 1;
        ret = sceSdifSendCmd((int)idx, &cmd);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userOut, cmd.resp, 16);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_09894FB6(SceUInt32 idx)
{
    return sendSimpleMmcCmd(idx, 0x13, 3, 0x00010000U);
}

int ScePdSdif_DE3EC647(int idx, SceUInt32 sleepFlag)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    cmd.flags = 0x2B;
    cmd.cmd = 5;
    if (idx == 0) {
        cmd.arg = ((SceUInt32)g_hostInfo0.rca << 16) | (sleepFlag << 15);
    } else if (idx == 1) {
        cmd.arg = ((SceUInt32)g_hostInfo1.rca << 16) | (sleepFlag << 15);
    } else {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd(idx, &cmd);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_73769427(int idx, int select)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (select != 0) {
        cmd.flags = 0x13;
        cmd.cmd = 7;
        if (idx == 0) {
            cmd.arg = (SceUInt32)g_hostInfo0.rca << 16;
        } else if (idx == 1) {
            cmd.arg = (SceUInt32)g_hostInfo1.rca << 16;
        } else {
            sceSyscallLeave(state);
            return SCE_ERROR_ERRNO_EINVAL;
        }
    } else {
        cmd.flags = 0x03;
        cmd.cmd = 7;
        if (idx != 0 && idx != 1) {
            sceSyscallLeave(state);
            return SCE_ERROR_ERRNO_EINVAL;
        }
        cmd.arg = 0;
    }

    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;
    ret = sceSdifSendCmd(idx, &cmd);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_BE4642EF(SceUInt32 idx, void *userOut)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUID memId;
    void *base = NULL;
    int ret;

    if (userOut == NULL || idx > 1U) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    memId = sceKernelAllocMemBlockForKernel("mmcGetExtCSD", 0x10208006U, 0x1000U, NULL);
    if (memId < 0) {
        sceSyscallLeave(state);
        return memId;
    }

    sceKernelGetMemBlockBase(memId, &base);
    cmd.flags = 0x114;
    cmd.cmd = 8;
    cmd.arg = 0;
    cmd.buf = base;
    cmd.blockSize = 512;
    cmd.numBlocks = 0;

    ret = sceSdifSendCmd((int)idx, &cmd);
    if (ret >= 0) {
        ret = sceKernelCopyToUser(userOut, base, 512);
    }
    if (memId != 0) {
        sceKernelFreeMemBlock(memId);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_E570AE3B(int idx, void *userOut)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    cmd.flags = 0x33;
    cmd.cmd = 10;
    if (idx == 0) {
        cmd.arg = (SceUInt32)g_hostInfo0.rca << 16;
    } else if (idx == 1) {
        cmd.arg = (SceUInt32)g_hostInfo1.rca << 16;
    } else {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd(idx, &cmd);
    if (ret >= 0) {
        ret = sceKernelCopyToUser(userOut, cmd.resp, 16);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_73C95E51(int idx)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    cmd.flags = 0x03;
    cmd.cmd = 15;
    if (idx == 0) {
        cmd.arg = (SceUInt32)g_hostInfo0.rca << 16;
    } else if (idx == 1) {
        cmd.arg = (SceUInt32)g_hostInfo1.rca << 16;
    } else {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd(idx, &cmd);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_E6442E37(SceUInt32 idx, void *userOut)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUID memId;
    void *base = NULL;
    int ret;

    if (userOut == NULL || idx > 1U) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    memId = sceKernelAllocMemBlockForKernel("mmcSanRead", 0x10208006U, 0x1000U, NULL);
    if (memId < 0) {
        sceSyscallLeave(state);
        return memId;
    }

    sceKernelGetMemBlockBase(memId, &base);
    cmd.flags = 0x10114U;
    cmd.cmd = 21;
    cmd.arg = 0;
    cmd.buf = base;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd((int)idx, &cmd);
    if (ret >= 0) {
        ret = sceKernelCopyToUser(userOut, base, 512);
    }
    if (memId != 0) {
        sceKernelFreeMemBlock(memId);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_AA236063(SceUInt32 idx, SceUInt32 arg)
{
    return sendSimpleMmcCmd(idx, 0x13, 23, arg);
}

int ScePdSdif_3171D492(SceUInt32 idx, SceUInt32 arg)
{
    return sendSimpleMmcCmd(idx, 0x2B, 28, arg);
}

int ScePdSdif_F20B3BBE(SceUInt32 idx, SceUInt32 arg)
{
    return sendSimpleMmcCmd(idx, 0x13, 35, arg);
}

int ScePdSdif_0914C338(SceUInt32 idx, SceUInt32 arg)
{
    return sendSimpleMmcCmd(idx, 0x13, 36, arg);
}

int ScePdSdif_CB487893(SceUInt32 idx, SceUInt32 arg)
{
    return sendSimpleMmcCmd(idx, 0x2B, 38, arg);
}

int ScePdSdif_E025713D(SceUInt32 idx, const void *userBuf)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUID memId;
    void *base = NULL;
    int ret;

    if (userBuf == NULL || idx > 1U) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    memId = sceKernelAllocMemBlockForKernel("mmcSanWrite", 0x10208006U, 0x1000U, NULL);
    if (memId < 0) {
        sceSyscallLeave(state);
        return memId;
    }

    sceKernelGetMemBlockBase(memId, &base);
    ret = sceKernelCopyFromUser(base, userBuf, 512);
    if (ret >= 0) {
        cmd.flags = 0x10214U;
        cmd.cmd = 50;
        cmd.arg = 0;
        cmd.buf = base;
        cmd.blockSize = 512;
        cmd.numBlocks = 1;
        ret = sceSdifSendCmd((int)idx, &cmd);
    }
    if (memId != 0) {
        sceKernelFreeMemBlock(memId);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_10DABA22(SceUInt32 idx, void *userBuf, int dir)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUID memId;
    void *base = NULL;
    int ret;

    if (userBuf == NULL || idx > 1U) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    memId = sceKernelAllocMemBlockForKernel("mmcTsbGenCmd", 0x10208006U, 0x1000U, NULL);
    if (memId < 0) {
        sceSyscallLeave(state);
        return memId;
    }

    sceKernelGetMemBlockBase(memId, &base);
    if (dir == 0) {
        ret = sceKernelCopyFromUser(base, userBuf, 512);
        if (ret >= 0) {
            cmd.flags = 0x10214U;
            cmd.cmd = 56;
            cmd.arg = 0;
            cmd.buf = base;
            cmd.blockSize = 512;
            cmd.numBlocks = 1;
            ret = sceSdifSendCmd((int)idx, &cmd);
        }
    } else if (dir == 1) {
        cmd.flags = 0x10114U;
        cmd.cmd = 56;
        cmd.arg = 1;
        cmd.buf = base;
        cmd.blockSize = 512;
        cmd.numBlocks = 1;
        ret = sceSdifSendCmd((int)idx, &cmd);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userBuf, base, 512);
        }
    } else {
        ret = SCE_ERROR_ERRNO_EINVAL;
    }

    if (memId != 0) {
        sceKernelFreeMemBlock(memId);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_B3FBAD27(SceUInt32 idx, SceUInt32 arg)
{
    return sendSimpleMmcCmd(idx, 0x2B, 60, arg);
}

int ScePdSdif_1E050AB0(SceUInt32 idx, SceUInt32 arg)
{
    return sendSimpleMmcCmd(idx, 0x2B, 62, arg);
}

int ScePdSdif_15D39D8C(SceUInt32 idx, void *userOut, SceUInt32 arg)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUID memId;
    void *base = NULL;
    int ret;

    if (userOut == NULL || idx > 1U) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EINVAL;
    }

    memId = sceKernelAllocMemBlockForKernel("mmcMicGenCmd", 0x10208006U, 0x1000U, NULL);
    if (memId < 0) {
        sceSyscallLeave(state);
        return memId;
    }

    sceKernelGetMemBlockBase(memId, &base);
    cmd.flags = 0x10114U;
    cmd.cmd = 63;
    cmd.arg = arg;
    cmd.buf = base;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd((int)idx, &cmd);
    if (ret >= 0) {
        ret = sceKernelCopyToUser(userOut, base, 512);
    }
    if (memId != 0) {
        sceKernelFreeMemBlock(memId);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_156D35E1(int clearPort)
{
    SceUInt32 state = sceSyscallEnter();
    int ret = sceGpioSetPortMode(0, 29, 0);

    if (ret >= 0) {
        if (clearPort == 1) {
            sceGpioPortClear(0, 29);
            ret = 0;
        } else if (clearPort == 0) {
            sceGpioPortSet(0, 29);
            ret = 0;
        } else {
            ret = SCE_ERROR_ERRNO_EINVAL;
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_41D21E73(int a0, int a1, int a2, int a3)
{
    SceUInt32 state = sceSyscallEnter();
    int ret = SceSblGcAuthMgrGcAuthForDriver_68781760(a0, a1, a2, a3);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_75B8F0DE(int a0, int a1, int a2, int a3)
{
    SceUInt32 state = sceSyscallEnter();
    int ret = SceSdifForDriver_36A2B01B(a0, a1, a2, a3);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_E67619B1(int idx)
{
    SceSdifDeviceInfo info;
    SceUInt32 state = sceSyscallEnter();
    int ret = SceSdifForDriver_3DF7E207(idx, &info);

    if (ret >= 0) {
        ret = (int)info.words[8];
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_58D94D9F(void *userOut)
{
    SceUInt32 state = sceSyscallEnter();
    SceSdifContextPart *ctx;
    int ret;

    if (userOut == NULL) {
        sceSyscallLeave(state);
        return SCE_PD_SDIF_ERROR_INVALID_ARG;
    }

    ctx = SceSdifForDriver_B9EA5B1E(1);
    g_sdCtx = ctx;
    if (ctx == NULL) {
        ret = SCE_PD_SDIF_ERROR_NO_CONTEXT;
    } else {
        ret = sceKernelCopyToUser(userOut, ctx, 0xC0);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_877BCB62(void *userOut)
{
    SceUInt32 state = sceSyscallEnter();
    SceSdifContextPart *ctx;
    int ret;

    if (userOut == NULL) {
        sceSyscallLeave(state);
        return SCE_PD_SDIF_ERROR_INVALID_ARG;
    }

    ctx = SceSdifForDriver_B9EA5B1E(3);
    g_sdCtx = ctx;
    if (ctx == NULL) {
        ret = SCE_PD_SDIF_ERROR_NO_CONTEXT;
    } else {
        ret = sceKernelCopyToUser(userOut, ctx, 0xC0);
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_FBD8922F(void *userOut)
{
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        ret = SceSdifForDriver_C1271539(1, &g_sdCtx);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userOut, g_sdCtx, 0xC0);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_C3D8C301(void *userOut)
{
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        ret = SceSdifForDriver_C1271539(3, &g_sdCtx);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userOut, g_sdCtx, 0xC0);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_20F1A55A(SceUInt32 *userOut)
{
    SceUInt32 status;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        ret = sceSdifGetCardStatus(g_sdCtx->host, &status);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userOut, &status, sizeof(status));
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_DA2CDB09(SceUInt32 sector, void *userBuf, SceUInt32 nSectors)
{
    SceUInt32 byteLen = nSectors << 9;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userBuf == NULL || ((SceInt32)byteLen < 0) || nSectors >= 0x10000U) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        SceSize mapSize = calcUserMapSize(byteLen);
        void *kbuf = NULL;
        SceSize ksize = 0;
        SceUInt32 kofs = 0;
        SceUID mapUid = sceKernelUserMap("ScePdSdifReadSector", 2, userBuf, mapSize, &kbuf, &ksize, &kofs);
        if (mapUid < 0) {
            ret = mapUid;
        } else {
            ret = SceSdifForDriver_B9593652(g_sdCtx, sector, (SceUInt8 *)kbuf + kofs, (SceUInt16)nSectors);
            sceKernelUserUnmap(mapUid, userBuf, mapSize);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_BF7776ED(SceUInt32 sector, const void *userBuf, SceUInt32 nSectors)
{
    SceUInt32 byteLen = nSectors << 9;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userBuf == NULL || ((SceInt32)byteLen < 0) || nSectors >= 0x10000U) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        SceSize mapSize = calcUserMapSize(byteLen);
        void *kbuf = NULL;
        SceSize ksize = 0;
        SceUInt32 kofs = 0;
        SceUID mapUid = sceKernelUserMap("ScePdSdifWriteSector", 2, userBuf, mapSize, &kbuf, &ksize, &kofs);
        if (mapUid < 0) {
            ret = mapUid;
        } else {
            ret = sceSdWriteSectorInternal(g_sdCtx, sector, (const SceUInt8 *)kbuf + kofs, (SceUInt16)nSectors);
            sceKernelUserUnmap(mapUid, userBuf, mapSize);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_79C206B3(void *userOut)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        cmd.flags = 0x32;
        cmd.cmd = 2;
        cmd.arg = 0;
        cmd.buf = NULL;
        cmd.blockSize = 512;
        cmd.numBlocks = 1;
        ret = sceSdifSendCmd(1, &cmd);
        if (ret >= 0) {
            ret = sceKernelCopyToUser(userOut, cmd.resp, 16);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_315477BC(SceUInt16 *userOut)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (userOut == NULL) {
        ret = SCE_ERROR_ERRNO_EINVAL;
    } else {
        cmd.flags = 0x82;
        cmd.cmd = 3;
        cmd.arg = 0;
        cmd.buf = NULL;
        cmd.blockSize = 512;
        cmd.numBlocks = 1;
        ret = sceSdifSendCmd(1, &cmd);
        if (ret >= 0) {
            SceUInt16 rca = (SceUInt16)(cmd.resp[0] >> 16);
            ret = sceKernelCopyToUser(userOut, &rca, sizeof(rca));
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_C0E91D61(int select)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (select != 0) {
        cmd.flags = 0x13;
        cmd.arg = (SceUInt32)g_sdHostInfo1.rca << 16;
    } else {
        cmd.flags = 0x03;
        cmd.arg = 0;
    }
    cmd.cmd = 7;
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd(1, &cmd);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_385D5E19(void)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUInt32 vhs = ((g_sdHostInfo0.ocr & 0x00FF8000U) != 0) ? 1U : 0U;
    int ret;

    cmd.flags = 0x92;
    cmd.cmd = 8;
    cmd.arg = (vhs << 8) | 0xAAU;
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd(1, &cmd);
    if (ret >= 0) {
        if ((cmd.resp[0] & 0xFFU) != 0xAAU) {
            ret = SCE_SDIF_ERROR_CMD8_PATTERN;
        } else if ((vhs & (cmd.resp[0] >> 8)) == 0) {
            ret = SCE_SDIF_ERROR_CMD8_VOLTAGE;
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_A235F4C9(void)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    int ret;

    cmd.flags = 0x03;
    cmd.cmd = 15;
    cmd.arg = (SceUInt32)g_sdHostInfo1.rca << 16;
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    ret = sceSdifSendCmd(1, &cmd);
    sceSyscallLeave(state);
    return ret;
}

int ScePdSdif_AA6D5C81(void)
{
    SceSdifCmd cmd;
    SceUInt32 state = sceSyscallEnter();
    SceUInt32 ocr = g_sdHostInfo1.ocr;
    int ret;

    cmd.flags = 0x42;
    cmd.cmd = 41;
    cmd.arg = ocr;
    cmd.buf = NULL;
    cmd.blockSize = 512;
    cmd.numBlocks = 1;

    if (ocr != 0) {
        int tries = 100;
        for (;;) {
            ret = sceSdifSendCmd(1, &cmd);
            if (ret < 0)
                break;
            if ((SceInt32)cmd.resp[0] < 0) {
                ret = 0;
                break;
            }
            sceKernelDelayThread(10000);
            if (--tries == 0) {
                ret = SCE_SDIF_ERROR_TIMEOUT;
                break;
            }
        }
    } else {
        ret = sceSdifSendCmd(1, &cmd);
        if (ret > 0)
            ret = 0;
    }

    sceSyscallLeave(state);
    return ret;
}
