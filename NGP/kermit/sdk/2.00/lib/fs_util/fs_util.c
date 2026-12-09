/* SceFsUtil (SDK 2.00) - FAT12/16/32 & exFAT formatter and device size utilities */
#include "fs_util_internal.h"
#include "sce_sbl_libc_stub.h"

/* Default exFAT VBR layout constants (.data 0x81022024..0x81022047) */
static SceUInt32 s_defaultExfatRootCluster  = 0x00000004u;
static SceUInt32 s_defaultExfatFatOffset    = 0x00000080u;
static SceUInt32 s_defaultExfatPad0         = 0x00000000u;
static SceUInt64 s_defaultExfatVolumeLen    = 0x000000000000F76DuLL;
static SceUInt32 s_defaultExfatHeapOffset   = 0x00000100u;
static SceUInt32 s_defaultExfatSpcShift     = 0x00000003u;
static SceUInt32 s_defaultExfatClusterCount = 0x00001ECDu;
static SceUInt32 s_defaultExfatFatLength    = 0x00000040u;

/* Static sector-aligned staging buffer for streamed exFAT up-case table (.bss 0x810220D8, 0x1800B) */
static SceUInt8 s_exfatUpcaseSectorBuf[SCE_FS_UTIL_EXFAT_UPCASE_SECTOR_BUF];

/* Max cluster size per filesystem type [0..4] (0x8101DD08) */
static const SceUInt32 s_maxClusterSizeByFs[5] = {
    0x00008000u, /* 0: auto */
    0x00008000u, /* 1: FAT12 */
    0x00008000u, /* 2: FAT16 */
    0x00008000u, /* 3: FAT32 */
    0x02000000u, /* 4: exFAT (32 MB) */
};

/* Base reserved sector count per filesystem type [0..4] (0x8101F438) */
static const SceUInt16 s_rsvdSectorsByFs[5] = {
    32u, /* 0: auto */
    1u,  /* 1: FAT12 */
    1u,  /* 2: FAT16 */
    32u, /* 3: FAT32 */
    24u, /* 4: exFAT */
};

/* DOS MBR partition type IDs for fsType 1..4 (0x8101F3F0) */
static const SceUInt32 s_fsTypeToDosPartId[4] = {
    SCE_MBR_PART_TYPE_FAT12, /* 1: FAT12 -> 0x01 */
    SCE_MBR_PART_TYPE_FAT16, /* 2: FAT16 -> 0x06 */
    SCE_MBR_PART_TYPE_FAT32, /* 3: FAT32 -> 0x0B */
    SCE_MBR_PART_TYPE_EXFAT, /* 4: exFAT -> 0x07 */
};

static const char s_suffixEntire[] = "-entire";
static const char s_prefixInt[]    = "sdstor0:int-";
static const char s_prefixXmc[]    = "sdstor0:xmc-";
static const char s_prefixGcd[]    = "sdstor0:gcd-";
static const char s_prefixExt[]    = "sdstor0:ext-";

/* Internal helpers */
static int strHasPrefix(const char *str, const char *prefix)
{
    if (str == NULL)
        return 0;
    while (*prefix != '\0') {
        if (*str++ != *prefix++)
            return 0;
    }
    return 1;
}

static int strHasSuffix(const char *str, const char *suffix)
{
    SceSize sLen = 0;
    SceSize fLen = 0;
    SceSize i;

    if (str == NULL)
        return 0;
    while (str[sLen] != '\0')
        sLen++;
    while (suffix[fLen] != '\0')
        fLen++;
    if (sLen < fLen)
        return 0;
    for (i = 0; i < fLen; i++) {
        if (str[sLen - fLen + i] != suffix[i])
            return 0;
    }
    return 1;
}

static SceUInt32 exfatChecksumUpdate(SceUInt32 sum, const SceUInt8 *data, SceSize len, int skipVbrFlags)
{
    SceSize i;
    for (i = 0; i < len; i++) {
        if (skipVbrFlags && (i == 106u || i == 107u || i == 112u))
            continue;
        sum = ((sum & 1u) ? 0x80000000u : 0u) + (sum >> 1) + (SceUInt32)data[i];
    }
    return sum;
}

static SceUInt64 partRelToDeviceOffset(const FsFormatCtx *ctx, SceUInt64 relOff)
{
    if (ctx->deviceBaseLba != (SceUInt64)ctx->part1StartLba)
        relOff += ((SceUInt64)ctx->part1StartLba - ctx->deviceBaseLba) * (SceUInt64)ctx->sectorSize;
    return relOff;
}

static SceUInt64 calcFatRegionBytes(const FsFormatCtx *ctx)
{
    SceUInt64 fatBytes = (SceUInt64)(ctx->part1ClusCount + 2u) * 4u;
    SceUInt64 fatUnits = (fatBytes + (SceUInt64)ctx->alignBytes - 1u) / (SceUInt64)ctx->alignBytes;
    return fatUnits * (SceUInt64)ctx->alignBytes * (SceUInt64)ctx->part1NumFats;
}

static SceUInt64 calcClusterByteOffset(const FsFormatCtx *ctx, SceUInt32 cluster)
{
    SceUInt64 heapBase = (SceUInt64)ctx->part1RsvdSec * (SceUInt64)ctx->sectorSize + calcFatRegionBytes(ctx);
    return heapBase + (SceUInt64)(cluster - 2u) * (SceUInt64)ctx->param->clusterSize;
}

static SceInt32 writeChunkWithProgress(FsFormatCtx *ctx, SceUInt64 relOff, const void *buf, SceSize len)
{
    SceOff   seekPos;
    SceInt32 written;
    SceUInt64 devOff = partRelToDeviceOffset(ctx, relOff);

    seekPos = sceIoLseek(ctx->fd, (SceOff)devOff, SCE_SEEK_SET);
    if (seekPos < 0) {
        if (ctx->progressCb != NULL)
            ctx->progressCb(ctx->param);
        ctx->param->phase = SCE_FS_UTIL_STATE_ERROR;
        return (SceInt32)seekPos;
    }

    written = (SceInt32)sceIoWrite(ctx->fd, buf, len);
    if (written < 0) {
        if (ctx->progressCb != NULL)
            ctx->progressCb(ctx->param);
        ctx->param->phase = SCE_FS_UTIL_STATE_ERROR;
        return written;
    }

    ctx->param->writtenBytes += (SceUInt32)written;
    if (ctx->progressCb != NULL) {
        SceInt32 cbRet = ctx->progressCb(ctx->param);
        if (cbRet < 0) {
            ctx->param->phase = SCE_FS_UTIL_STATE_ERROR;
            return cbRet;
        }
    }
    return written;
}

static void fillExfatBitmapAllocatedBits(SceUInt8 *bitmap, SceUInt32 nextFreeCluster)
{
    SceUInt32 cl = 2u;
    SceSize   byteIdx = 0;

    while (nextFreeCluster > cl + 7u) {
        bitmap[byteIdx++] = 0xFFu;
        cl += 8u;
    }
    while (cl < nextFreeCluster) {
        bitmap[byteIdx] = (SceUInt8)((bitmap[byteIdx] << 1) | 1u);
        cl++;
    }
}

/* 0x8100FFEC: Query total and free bytes of a mounted filesystem via devctl 0x3001 */
int sceFsUtilGetDevSize(const char *dev, SceUInt64 *outTotalBytes, SceUInt64 *outFreeBytes)
{
    SceUInt64 info[3];
    int       ret;

    sceClibMemset(info, 0, sizeof(info));
    ret = sceIoDevctl(dev, 0x3001u, NULL, 0, info, sizeof(info));
    if (ret == 0) {
        *outTotalBytes = info[0];
        *outFreeBytes  = info[1];
    }
    return ret;
}

/* 0x8101004C: Convert SceDateTime to packed 32-bit FAT date/time stamp */
SceUInt32 sceFsUtilDateTimeToFat(const SceDateTime *dt)
{
    return (SceUInt32)(((dt->year - 80u) << 25) |
                       ((SceUInt32)dt->month << 21) |
                       ((SceUInt32)dt->day << 16) |
                       ((SceUInt32)dt->hour << 11) |
                       ((SceUInt32)dt->minute << 5) |
                       ((SceUInt32)dt->second >> 1));
}

/* 0x81010078: Default no-op progress callback */
static int fsFormatDefaultProgress(SceFsUtilFormatParam *param)
{
    (void)param;
    return 0;
}

/* 0x8101007C: Build FAT32 FSInfo sector at param->workBuf + bufOffset */
static SceUInt32 fsBuildFat32FsInfo(FsFormatCtx *ctx, SceUInt32 bufOffset)
{
    SceUInt8          *base   = (SceUInt8 *)ctx->param->workBuf;
    Fat32FsInfoSector *fsinfo = (Fat32FsInfoSector *)(base + bufOffset);
    SceUInt32          freeCnt = ctx->part1ClusCount - 1u;

    memset(fsinfo, 0, ctx->sectorSize);
    fsinfo->leadSig   = 0x41615252u; /* "RRaA" */
    fsinfo->strucSig  = 0x61417272u; /* "rrAa" */
    fsinfo->freeCount = freeCnt;
    fsinfo->nxtFree   = 0xFFFFFFFFu;
    fsinfo->sig55     = 0x55u;
    fsinfo->sigAA     = 0xAAu;
    return freeCnt;
}

/* 0x81010108: Build FAT12/FAT16/FAT32 boot sector (VBR) in param->workBuf */
static SceInt32 fsBuildFatBootSector(FsFormatCtx *ctx)
{
    SceFsUtilFormatParam *param  = ctx->param;
    FatBootSector        *vbr    = (FatBootSector *)param->workBuf;
    SceUInt64             totSec = param->volumeSize / (SceUInt64)ctx->sectorSize;

    memset(vbr, 0, ctx->sectorSize);
    vbr->jmpBoot[0] = 0xEBu;
    vbr->jmpBoot[1] = 0xFEu;
    vbr->jmpBoot[2] = 0x90u;
    sceClibMemcpy(vbr->oemName, "SCEI    ", 8u);
    vbr->bytesPerSec = ctx->sectorSize;
    vbr->secPerClus  = (SceUInt8)(param->clusterSize / ctx->sectorSize);
    vbr->rsvdSecCnt  = (SceUInt16)ctx->part1RsvdSec;
    vbr->numFats     = ctx->part1NumFats;
    vbr->rootEntCnt  = ctx->part1RootEnt;
    if (totSec < 0x10000uLL)
        vbr->totSec16 = (SceUInt16)totSec;
    else
        vbr->totSec32 = (SceUInt32)totSec;
    vbr->media     = 0xF8u;
    vbr->secPerTrk = 63u;
    vbr->numHeads  = 255u;
    vbr->hiddSec   = ctx->part1StartLba;

    if (param->fsType == SCE_FS_UTIL_TYPE_FAT12 || param->fsType == SCE_FS_UTIL_TYPE_FAT16) {
        vbr->fatSz16            = (SceUInt16)ctx->part1SecPerFat;
        vbr->ext.fat16.drvNum   = 0x80u;
        vbr->ext.fat16.bootSig  = 0x29u;
        vbr->ext.fat16.volId    = param->volumeId;
        sceClibMemcpy(vbr->ext.fat16.volLab, "NO NAME    ", 11u);
        sceClibMemcpy(vbr->ext.fat16.filSysType,
                      (param->fsType == SCE_FS_UTIL_TYPE_FAT16) ? "FAT16   " : "FAT12   ", 8u);
        if (param->volumeLabel != NULL) {
            memset(vbr->ext.fat16.volLab, ' ', 11u);
            strncpy(vbr->ext.fat16.volLab, param->volumeLabel, 11u);
        }
    } else if (param->fsType == SCE_FS_UTIL_TYPE_FAT32) {
        vbr->ext.fat32.fatSz32   = ctx->part1SecPerFat;
        vbr->ext.fat32.rootClus  = ctx->part1RootClus;
        vbr->ext.fat32.fsInfo    = 1u;
        vbr->ext.fat32.bkBootSec = 6u;
        vbr->ext.fat32.drvNum    = 0x80u;
        vbr->ext.fat32.bootSig   = 0x29u;
        vbr->ext.fat32.volId     = param->volumeId;
        sceClibMemcpy(vbr->ext.fat32.volLab, "NO NAME    ", 11u);
        sceClibMemcpy(vbr->ext.fat32.filSysType, "FAT32   ", 8u);
        if (param->volumeLabel != NULL) {
            memset(vbr->ext.fat32.volLab, ' ', 11u);
            strncpy(vbr->ext.fat32.volLab, param->volumeLabel, 11u);
        }
    } else {
        return SCE_FS_UTIL_ERR_ENOSYS;
    }

    vbr->sig55 = 0x55u;
    vbr->sigAA = 0xAAu;
    return 0;
}

/* 0x81010388: Calculate valid FAT32 cluster count (0 if out of FAT32 range) */
static SceUInt32 fsCalcFat32Clusters(SceUInt64 volBytes, SceUInt32 clusSize,
                                     SceUInt32 secSize, SceUInt64 startLba,
                                     SceUInt32 alignBytes, SceUInt32 fatAlignBytes)
{
    SceUInt64 rsvdEnd    = ((startLba + 32uLL) * secSize + alignBytes - 1uLL) / alignBytes * alignBytes;
    SceUInt64 rsvdBytes  = rsvdEnd - startLba * secSize;
    SceUInt64 maxFatUnit = (1073741791uLL + fatAlignBytes) / fatAlignBytes;
    SceUInt64 maxVol     = 268435446uLL * clusSize + maxFatUnit * 2uLL * fatAlignBytes + rsvdBytes;
    SceUInt64 minFatUnit = (262107uLL + fatAlignBytes) / fatAlignBytes;
    SceUInt64 minVol     = 65525uLL * clusSize + minFatUnit * 2uLL * fatAlignBytes + rsvdBytes;
    SceUInt32 entPerUnit = fatAlignBytes >> 2;
    SceUInt64 twoUnits   = (SceUInt64)fatAlignBytes * 2uLL;
    SceUInt32 firstCap   = entPerUnit - 2u;
    SceUInt64 avail;
    SceUInt64 clus;

    if (volBytes >= maxVol || volBytes < minVol)
        return 0;

    avail = volBytes - twoUnits - rsvdBytes;
    clus  = avail / clusSize;
    if (clus >= firstCap) {
        SceUInt64 rem      = avail - (SceUInt64)firstCap * clusSize;
        SceUInt64 stepByte = (SceUInt64)clusSize * entPerUnit + twoUnits;
        SceUInt64 steps    = rem / stepByte;
        SceUInt64 tail     = rem - steps * stepByte;
        clus = (SceUInt64)firstCap + steps * entPerUnit;
        if (tail > twoUnits)
            clus += (tail - twoUnits) / clusSize;
    }
    return (SceUInt32)clus;
}

/* 0x81010544: Calculate valid FAT16 cluster count (0 if out of FAT16 range) */
static SceUInt32 fsCalcFat16Clusters(SceUInt64 volBytes, SceUInt32 clusSize,
                                     SceUInt32 secSize, SceUInt64 startLba,
                                     SceUInt32 alignBytes, SceUInt32 fatAlignBytes)
{
    SceUInt32 rootBytes  = secSize * ((secSize + 0x3FFFu) / secSize);
    SceUInt64 rsvdEnd    = ((startLba + 1uLL) * secSize + alignBytes - 1uLL) / alignBytes * alignBytes;
    SceUInt64 fixedBytes = (SceUInt64)rootBytes + rsvdEnd - startLba * secSize;
    SceUInt64 maxFatUnit = (131053uLL + fatAlignBytes) / fatAlignBytes;
    SceUInt64 maxVol     = 65525uLL * clusSize + maxFatUnit * 2uLL * fatAlignBytes + fixedBytes;
    SceUInt64 minFatUnit = (8173uLL + fatAlignBytes) / fatAlignBytes;
    SceUInt64 minVol     = 4085uLL * clusSize + minFatUnit * 2uLL * fatAlignBytes + fixedBytes;
    SceUInt32 entPerUnit = fatAlignBytes >> 1;
    SceUInt64 twoUnits   = (SceUInt64)fatAlignBytes * 2uLL;
    SceUInt32 firstCap   = entPerUnit - 2u;
    SceUInt64 avail;
    SceUInt64 clus;

    if (volBytes >= maxVol || volBytes < minVol)
        return 0;

    avail = volBytes - twoUnits - fixedBytes;
    clus  = avail / clusSize;
    if (clus < firstCap)
        return (SceUInt16)clus;

    {
        SceUInt64 rem      = avail - (SceUInt64)firstCap * clusSize;
        SceUInt64 stepByte = (SceUInt64)clusSize * entPerUnit + twoUnits;
        SceUInt64 steps    = rem / stepByte;
        SceUInt64 tail     = rem - steps * stepByte;
        SceUInt16 total    = (SceUInt16)(firstCap + entPerUnit * steps);
        if (tail > twoUnits)
            total = (SceUInt16)(total + (tail - twoUnits) / clusSize);
        return total;
    }
}

/* 0x81010710: Calculate valid FAT12 cluster count (0 if out of FAT12 range) */
static SceUInt32 fsCalcFat12Clusters(SceUInt64 volBytes, SceUInt32 clusSize,
                                     SceUInt32 secSize, SceUInt64 startLba,
                                     SceUInt32 alignBytes, SceUInt32 fatAlignBytes)
{
    SceUInt32 rootBytes  = secSize * ((secSize + 0x3FFFu) / secSize);
    SceUInt64 rsvdEnd    = ((startLba + 1uLL) * secSize + alignBytes - 1uLL) / alignBytes * alignBytes;
    SceUInt64 fixedBytes = (SceUInt64)rootBytes + rsvdEnd - startLba * secSize;
    SceUInt64 maxFatUnit = (6130uLL + fatAlignBytes) / fatAlignBytes;
    SceUInt64 maxVol     = 4085uLL * clusSize + 2uLL * fatAlignBytes * maxFatUnit + fixedBytes;
    SceUInt64 twoUnits   = (SceUInt64)fatAlignBytes * 2uLL;
    SceUInt32 basePairs  = 2u * (fatAlignBytes / 3u);
    SceUInt32 remMod3    = fatAlignBytes % 3u;
    SceInt32  batchCap   = (remMod3 == 2u) ? ((SceInt32)basePairs - 1) : ((SceInt32)basePairs - 2);
    SceUInt64 avail;
    SceUInt16 total      = 0;
    SceUInt32 modAccum   = remMod3;

    if (volBytes >= maxVol || volBytes < twoUnits + fixedBytes)
        return 0;

    avail = volBytes - twoUnits - fixedBytes;
    for (;;) {
        SceUInt64 fit = avail / clusSize;
        if (fit < (SceUInt64)(SceUInt32)batchCap)
            return (SceUInt16)(total + fit);

        total = (SceUInt16)(total + batchCap);
        avail -= (SceUInt64)(SceUInt32)batchCap * clusSize;
        modAccum += remMod3;
        if (avail <= twoUnits)
            return total;

        avail -= twoUnits;
        switch (modAccum) {
        case 2u:
        case 4u:
            batchCap = (SceInt32)(basePairs + 1u);
            break;
        case 3u:
            modAccum = 0;
            batchCap = (SceInt32)(basePairs + 1u);
            break;
        case 6u:
            modAccum = 0;
            batchCap = (SceInt32)(basePairs + 2u);
            break;
        default:
            batchCap = (SceInt32)basePairs;
            break;
        }
        if (avail <= clusSize)
            return total;
    }
}

/* 0x810108F0: Auto-detect FAT32 / FAT16 / FAT12 from volume geometry */
static SceUInt32 fsAutoDetectFatType(SceUInt64 volBytes, SceUInt32 clusSize,
                                     SceUInt32 secSize, SceUInt64 startLba,
                                     SceUInt32 alignBytes)
{
    if (fsCalcFat32Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes) != 0)
        return SCE_FS_UTIL_TYPE_FAT32;
    if (fsCalcFat16Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes) != 0)
        return SCE_FS_UTIL_TYPE_FAT16;
    return (fsCalcFat12Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes) != 0)
               ? SCE_FS_UTIL_TYPE_FAT12 : 0u;
}

/* 0x81010954: Zero-fill a byte range on partition `partIndex` (0=dev, 1=part1, 2=part2) */
static SceInt32 fsZeroPartitionRegion(FsFormatCtx *ctx, SceUInt32 bufOff, SceSize totalBytes,
                                      SceUInt32 unusedAlign, SceUInt64 relOff, SceInt32 partIndex)
{
    SceUInt64 partLba;
    SceUInt64 seekOff = relOff;
    SceOff    seekRet;
    SceSize   availBuf;
    SceSize   chunkSize;
    SceUInt8 *bufPtr;
    SceSize   totalWritten = 0;

    (void)unusedAlign;
    if (partIndex == 1)
        partLba = (SceUInt64)ctx->part1StartLba;
    else if (partIndex == 2)
        partLba = ctx->part2StartLba;
    else if (partIndex == 0)
        partLba = 0;
    else
        partLba = (SceUInt64)-1LL;

    if (partLba != ctx->deviceBaseLba)
        seekOff = relOff + (partLba - ctx->deviceBaseLba) * (SceUInt64)ctx->sectorSize;

    seekRet = sceIoLseek(ctx->fd, (SceOff)seekOff, SCE_SEEK_SET);
    if (seekRet < 0)
        return (SceInt32)seekRet;

    availBuf = ctx->param->workBufSize - bufOff;
    bufPtr   = (SceUInt8 *)ctx->param->workBuf + bufOff;
    if (availBuf <= totalBytes)
        chunkSize = ctx->sectorSize * (availBuf / ctx->sectorSize);
    else
        chunkSize = totalBytes;

    memset(bufPtr, 0, chunkSize);
    if (totalBytes == 0)
        return 0;

    while (totalBytes != 0) {
        SceSize  toWrite = (chunkSize < totalBytes) ? chunkSize : totalBytes;
        SceSSize ret     = sceIoWrite(ctx->fd, bufPtr, toWrite);
        if (ret < 0)
            return (SceInt32)ret;
        if (ret == 0 || (SceSize)ret > totalBytes)
            return -1;
        totalWritten += (SceSize)ret;
        totalBytes   -= (SceSize)ret;
    }

    return (SceInt32)totalWritten;
}

/* 0x81010A70: Zero-fill root directory cluster, skipping bad clusters if writes fail */
static SceInt32 fsAllocRootCluster(FsFormatCtx *ctx)
{
    SceUInt32 maxCluster;
    SceUInt32 bufOff;
    SceUInt64 off;
    SceInt32  ret;

    if (ctx->part1ClusCount == 0)
        return SCE_FS_UTIL_ERR_EINVAL;

    maxCluster = ctx->part1ClusCount + 2u;
    bufOff     = (ctx->param->workBufSize > ctx->sectorSize) ? ctx->sectorSize : 0u;
    off        = calcClusterByteOffset(ctx, ctx->part1RootClus);

    for (;;) {
        ret = fsZeroPartitionRegion(ctx, bufOff, ctx->param->clusterSize, 0, off, 1);
        if (ret >= 0)
            break;
        ctx->part1RootClus++;
        off += ctx->param->clusterSize;
        if (ctx->part1RootClus >= maxCluster)
            break;
    }

    ctx->part1NextFree = ctx->part1RootClus + 1u;
    return ret;
}

/* 0x81010B44: Compute filesystem geometry (reserved, FAT, cluster count, exFAT bitmaps/upcase/root) */
static SceInt32 fsComputePartitionLayout(FsFormatCtx *ctx, SceInt32 partIndex,
                                         SceUInt32 fsType, SceUInt32 clusSize)
{
    SceUInt32 secSize    = ctx->sectorSize;
    SceUInt32 alignBytes = ctx->alignBytes;
    SceUInt64 startLba;
    SceUInt64 volBytes;
    SceUInt32 clusCount  = 0;

    if (partIndex == 1) {
        startLba = (SceUInt64)ctx->part1StartLba;
        volBytes = ctx->part1SecCount * secSize;
    } else if (partIndex == 2) {
        startLba = ctx->part2StartLba;
        volBytes = ctx->part2SecCount * secSize;
    } else if (partIndex == 0) {
        startLba = 0;
        volBytes = ctx->param->volumeSize;
    } else {
        startLba = (SceUInt64)-1LL;
        volBytes = 0;
    }

    if (secSize == 0 || (secSize & 0x1FFu) != 0 || secSize > 0x1000u)
        return SCE_FS_UTIL_ERR_EINVAL;
    if (clusSize == 0 || (clusSize % secSize) != 0)
        return SCE_FS_UTIL_ERR_EINVAL;
    if (fsType > SCE_FS_UTIL_TYPE_EXFAT || clusSize > s_maxClusterSizeByFs[fsType])
        return SCE_FS_UTIL_ERR_EINVAL;

    if (fsType == SCE_FS_UTIL_TYPE_AUTO) {
        clusCount = fsCalcFat32Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes);
        if (clusCount != 0) {
            fsType = SCE_FS_UTIL_TYPE_FAT32;
        } else {
            clusCount = fsCalcFat16Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes);
            if (clusCount != 0) {
                fsType = SCE_FS_UTIL_TYPE_FAT16;
            } else {
                clusCount = fsCalcFat12Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes);
                if (clusCount == 0)
                    return SCE_FS_UTIL_ERR_EINVAL;
                fsType = SCE_FS_UTIL_TYPE_FAT12;
            }
        }
    } else {
        switch (fsType) {
        case SCE_FS_UTIL_TYPE_FAT12:
            clusCount = fsCalcFat12Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes);
            break;
        case SCE_FS_UTIL_TYPE_FAT16:
            clusCount = fsCalcFat16Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes);
            break;
        case SCE_FS_UTIL_TYPE_FAT32:
            clusCount = fsCalcFat32Clusters(volBytes, clusSize, secSize, startLba, alignBytes, alignBytes);
            break;
        case SCE_FS_UTIL_TYPE_EXFAT: {
            SceUInt64 twoUnits   = (SceUInt64)alignBytes * 2uLL;
            SceUInt32 entPerUnit = alignBytes >> 2;
            SceUInt32 firstCap   = entPerUnit - 2u;
            SceUInt64 rsvdEnd;
            SceUInt64 avail;
            SceUInt64 c;

            if (volBytes < 0x100000uLL)
                return SCE_FS_UTIL_ERR_EINVAL;
            rsvdEnd = ((startLba + 24uLL) * secSize + alignBytes - 1uLL) / alignBytes * alignBytes;
            avail   = volBytes - twoUnits + startLba * secSize - rsvdEnd;
            c       = avail / clusSize;
            if (c >= firstCap) {
                SceUInt64 rem      = avail - (SceUInt64)firstCap * clusSize;
                SceUInt64 stepByte = (SceUInt64)entPerUnit * clusSize + twoUnits;
                SceUInt64 steps    = rem / stepByte;
                SceUInt64 tail     = rem - steps * stepByte;
                c = (SceUInt64)firstCap + steps * entPerUnit;
                if (tail > twoUnits)
                    c += (tail - twoUnits) / clusSize;
            }
            clusCount = (SceUInt32)c;
            break;
        }
        default:
            return SCE_FS_UTIL_ERR_EINVAL;
        }
        if (clusCount == 0)
            return SCE_FS_UTIL_ERR_EINVAL;
    }

    if (partIndex == 1 || partIndex == 2) {
        SceUInt64 baseRsvd  = s_rsvdSectorsByFs[fsType];
        SceUInt64 rsvdEnd   = ((startLba + baseRsvd) * secSize + alignBytes - 1uLL) / alignBytes * alignBytes;
        SceUInt32 rsvdSec   = (SceUInt32)((rsvdEnd - startLba * secSize) / secSize);
        SceUInt16 rootEnt   = (fsType == SCE_FS_UTIL_TYPE_FAT12 || fsType == SCE_FS_UTIL_TYPE_FAT16) ? 512u : 0u;
        SceUInt8  numFats   = 2u;
        SceUInt64 fatBytes  = 0;
        SceUInt32 secPerFat;
        SceUInt32 upcaseSz  = 0;
        SceUInt32 bm1       = 0;
        SceUInt32 bm2       = 0;
        SceUInt32 upClus    = 0;
        SceUInt32 rootClus  = 0;
        SceUInt32 nextFree  = 2u;

        if (fsType == SCE_FS_UTIL_TYPE_FAT12)
            fatBytes = clusCount + 3u + (clusCount >> 1) + (clusCount & 1u);
        else if (fsType == SCE_FS_UTIL_TYPE_FAT16)
            fatBytes = (SceUInt64)(clusCount + 2u) * 2u;
        else if (fsType == SCE_FS_UTIL_TYPE_FAT32 || fsType == SCE_FS_UTIL_TYPE_EXFAT)
            fatBytes = (SceUInt64)(clusCount + 2u) * 4u;

        secPerFat = (SceUInt32)(((fatBytes + alignBytes - 1uLL) / alignBytes * alignBytes) / secSize);

        if (fsType == SCE_FS_UTIL_TYPE_EXFAT) {
            SceUInt32 bmBytes = (clusCount + 7u) >> 3;
            SceUInt32 bmClus  = (bmBytes + clusSize - 1u) / clusSize;
            SceUInt32 upClCnt = (SCE_FS_UTIL_EXFAT_UPCASE_SIZE + clusSize - 1u) / clusSize;

            upcaseSz = SCE_FS_UTIL_EXFAT_UPCASE_SIZE;
            bm1      = 2u;
            if (numFats == 2u) {
                bm2    = bm1 + bmClus;
                upClus = bm2 + bmClus;
            } else {
                bm2    = 0u;
                upClus = bm1 + bmClus;
            }
            rootClus = upClus + upClCnt;
            nextFree = rootClus + 1u;
        } else if (rootEnt == 0) {
            rootClus = 2u;
            nextFree = 3u;
        }

        if (partIndex == 1) {
            ctx->part1FsType     = (SceUInt8)fsType;
            ctx->part1NumFats    = numFats;
            ctx->part1RsvdSec    = rsvdSec;
            ctx->part1Rsvd16     = (SceUInt16)rsvdSec;
            ctx->part1RootEnt    = rootEnt;
            ctx->part1ClusCount  = clusCount;
            ctx->part1SecPerFat  = secPerFat;
            ctx->part1UpcaseSz   = upcaseSz;
            ctx->part1Bitmap1    = bm1;
            ctx->part1Bitmap2    = bm2;
            ctx->part1UpcaseCl   = upClus;
            ctx->part1RootClus   = rootClus;
            ctx->part1NextFree   = nextFree;
            ctx->param->clusterSize = clusSize;
        } else {
            ctx->part2FsType     = (SceUInt8)fsType;
            ctx->part2NumFats    = numFats;
            ctx->part2RsvdSec    = rsvdSec;
            ctx->part2RootEnt    = rootEnt;
            ctx->part2ClusCount  = clusCount;
            ctx->part2SecPerFat  = secPerFat;
            ctx->part2ClusSize   = clusSize;
            ctx->part2UpcaseSz   = upcaseSz;
            ctx->part2Bitmap1    = bm1;
            ctx->part2Bitmap2    = bm2;
            ctx->part2UpcaseCl   = upClus;
            ctx->part2RootClus   = rootClus;
            ctx->part2NextFree   = nextFree;
        }
    }

    return 0;
}

/* 0x810112C4: Build exFAT extended boot sectors (1..10) and VBR checksum sector (11) in memory */
static SceInt32 fsFinishExfatBootRegionInMem(SceFsUtilFormatParam *param, const SceUInt16 *pSecSize)
{
    SceUInt32 secSize = *pSecSize;
    SceUInt8 *base    = (SceUInt8 *)param->workBuf;
    SceUInt32 checksum;
    SceUInt32 i;

    if (param->workBufSize < 12u * secSize)
        return SCE_FS_UTIL_ERR_ENOSPC;

    /* Extended boot sectors 1..8: zeros + 00 00 55 AA signature */
    for (i = 1u; i <= 8u; i++) {
        SceUInt8 *sec = base + i * secSize;
        memset(sec, 0, secSize - 4u);
        sec[secSize - 4u] = 0x00u;
        sec[secSize - 3u] = 0x00u;
        sec[secSize - 2u] = 0x55u;
        sec[secSize - 1u] = 0xAAu;
    }

    /* Sector 9 (OEM parameters) and Sector 10 (reserved): all zeros */
    memset(base + 9u * secSize, 0, secSize);
    memset(base + 10u * secSize, 0, secSize);

    /* Boot checksum over sectors 0..10 (skipping volumeFlags & percentInUse at bytes 106, 107, 112) */
    checksum = exfatChecksumUpdate(0u, base, 11u * secSize, 1);

    /* Sector 11: repeating 32-bit checksum */
    {
        SceUInt32 *ckSec = (SceUInt32 *)(base + 11u * secSize);
        SceUInt32  words = secSize >> 2;
        for (i = 0; i < words; i++)
            ckSec[i] = checksum;
    }

    return 0;
}

/* Helper: emit a contiguous cluster chain (or EOC) into a FAT32/exFAT table buffer */
static void writeFatChainInMem(SceUInt32 *fat, SceUInt32 fatEntries, SceUInt32 *curClus,
                               SceUInt32 byteLen, SceUInt32 clusSize, SceUInt32 eoc)
{
    SceUInt32 cl = *curClus;
    SceUInt64 rem = byteLen;

    while (rem > clusSize && cl < fatEntries) {
        fat[cl] = cl + 1u;
        cl++;
        rem -= clusSize;
    }
    if (rem != 0 && cl < fatEntries) {
        fat[cl] = eoc;
        cl++;
    }
    *curClus = cl;
}

/* Helper: mark skipped clusters [curClus .. targetClus) as bad (0x0FFFFFF7) */
static void markBadGapInMem(SceUInt32 *fat, SceUInt32 fatEntries, SceUInt32 *curClus,
                            SceUInt32 targetClus)
{
    SceUInt32 cl = *curClus;
    if (cl == 0 && targetClus > 0) {
        fat[0] = 0xFFFFFFF8u;
        fat[1] = 0xFFFFFFFFu;
        cl = 2u;
    }
    while (cl < targetClus && cl < fatEntries)
        fat[cl++] = 0x0FFFFFF7u;
    *curClus = targetClus;
}

/* 0x8101160C: Build FAT32 or exFAT FAT tables in param->workBuf */
static SceInt32 fsBuildFat32OrExfatTableInMem(FsFormatCtx *ctx)
{
    SceFsUtilFormatParam *param   = ctx->param;
    SceUInt32             secSize = ctx->sectorSize;
    SceUInt32             fatSize = ctx->part1SecPerFat * secSize;
    SceUInt32             fatOff  = ctx->part1RsvdSec * secSize;
    SceUInt32             fatEnt  = fatSize >> 2;
    SceUInt32             eoc     = (ctx->part1FsType == SCE_FS_UTIL_TYPE_EXFAT)
                                        ? 0xFFFFFFFFu : 0x0FFFFFFFu;
    SceUInt32             copy;

    if (fatOff + (SceUInt32)ctx->part1NumFats * fatSize > param->workBufSize)
        return SCE_FS_UTIL_ERR_ENOSPC;

    for (copy = 0; copy < ctx->part1NumFats; copy++) {
        SceUInt32 *fat    = (SceUInt32 *)((SceUInt8 *)param->workBuf + fatOff + copy * fatSize);
        SceUInt32  curCl  = 2u;
        SceUInt32  bmLen  = 0;
        SceUInt32  upLen  = 0;

        memset(fat, 0, fatSize);
        fat[0] = 0xFFFFFFF8u;
        fat[1] = 0xFFFFFFFFu;

        if (ctx->part1FsType == SCE_FS_UTIL_TYPE_EXFAT) {
            SceUInt32 clusSz = param->clusterSize;
            bmLen = (((ctx->part1ClusCount + 7u) >> 3) + clusSz - 1u) / clusSz * clusSz;
            upLen = ((SCE_FS_UTIL_EXFAT_UPCASE_SIZE + clusSz - 1u) / clusSz) * clusSz;
        }

        if (ctx->part1Bitmap1 > 2u)
            markBadGapInMem(fat, fatEnt, &curCl, ctx->part1Bitmap1);
        if (ctx->part1Bitmap1 != 0 && ctx->part1FsType == SCE_FS_UTIL_TYPE_EXFAT)
            writeFatChainInMem(fat, fatEnt, &curCl, bmLen, param->clusterSize, eoc);

        if (ctx->part1Bitmap2 != 0) {
            if (curCl < ctx->part1Bitmap2)
                markBadGapInMem(fat, fatEnt, &curCl, ctx->part1Bitmap2);
            if (ctx->part1FsType == SCE_FS_UTIL_TYPE_EXFAT)
                writeFatChainInMem(fat, fatEnt, &curCl, bmLen, param->clusterSize, eoc);
        }

        if (ctx->part1UpcaseCl != 0) {
            if (curCl < ctx->part1UpcaseCl)
                markBadGapInMem(fat, fatEnt, &curCl, ctx->part1UpcaseCl);
            if (ctx->part1FsType == SCE_FS_UTIL_TYPE_EXFAT)
                writeFatChainInMem(fat, fatEnt, &curCl, upLen, param->clusterSize, eoc);
        }

        if (curCl < ctx->part1RootClus)
            markBadGapInMem(fat, fatEnt, &curCl, ctx->part1RootClus);

        writeFatChainInMem(fat, fatEnt, &curCl, param->clusterSize, param->clusterSize, eoc);
    }

    return 0;
}

/* 0x81011F00: Compute FAT32/exFAT system area size (root + exFAT bitmaps + exFAT up-case table) */
static SceUInt32 fsCalcExfatOrFat32SystemAreaBytes(const FsFormatCtx *ctx, SceInt32 partIndex)
{
    SceUInt32 clusSize;
    SceUInt8  fsType;
    SceUInt8  numFats;
    SceUInt32 clusCount;
    SceUInt32 total;

    if (partIndex == 1) {
        clusSize  = ctx->param->clusterSize;
        fsType    = ctx->part1FsType;
        numFats   = ctx->part1NumFats;
        clusCount = ctx->part1ClusCount;
    } else if (partIndex == 2) {
        clusSize  = ctx->part2ClusSize;
        fsType    = ctx->part2FsType;
        numFats   = ctx->part2NumFats;
        clusCount = ctx->part2ClusCount;
    } else {
        return 0;
    }

    if (fsType == SCE_FS_UTIL_TYPE_FAT32)
        return clusSize;
    if (fsType != SCE_FS_UTIL_TYPE_EXFAT)
        return 0;

    /* Root cluster + allocation bitmap(s) + compressed up-case table */
    {
        SceUInt32 bmClus = (((clusCount + 7u) >> 3) + clusSize - 1u) / clusSize;
        SceUInt32 upClus = (SCE_FS_UTIL_EXFAT_UPCASE_SIZE + clusSize - 1u) / clusSize;
        total = clusSize + numFats * bmClus * clusSize + upClus * clusSize;
    }
    return total;
}

/* 0x81012058: Stream FAT32 / exFAT FAT tables to disk in workBuf-sized chunks */
static SceInt32 fsWriteFat32OrExfatTableStreamed(FsFormatCtx *ctx)
{
    SceFsUtilFormatParam *param   = ctx->param;
    SceUInt32             secSize = ctx->sectorSize;
    SceUInt32             fatSize = ctx->part1SecPerFat * secSize;
    SceUInt64             fatBase = (SceUInt64)ctx->part1RsvdSec * secSize;
    SceUInt32             eoc     = (ctx->part1FsType == SCE_FS_UTIL_TYPE_EXFAT)
                                        ? 0xFFFFFFFFu : 0x0FFFFFFFu;
    SceUInt32             clusSz  = param->clusterSize;
    SceUInt32             bmClus  = 0;
    SceUInt32             upClus  = 0;
    SceInt32              lastRet = 0;
    SceUInt32             copy;

    if (ctx->part1NumFats == 0)
        return SCE_FS_UTIL_ERR_EINVAL;

    if (ctx->part1FsType == SCE_FS_UTIL_TYPE_EXFAT) {
        bmClus = (((ctx->part1ClusCount + 7u) >> 3) + clusSz - 1u) / clusSz;
        upClus = (SCE_FS_UTIL_EXFAT_UPCASE_SIZE + clusSz - 1u) / clusSz;
    }

    /* Helper lambda-equivalent: compute value of FAT entry `cl` deterministically */
    for (copy = 0; copy < ctx->part1NumFats; copy++) {
        SceUInt32 bufOff   = (param->workBufSize > secSize) ? secSize : 0u;
        SceSize   bufCap   = param->workBufSize - bufOff;
        SceUInt8 *chunkBuf = (SceUInt8 *)param->workBuf + bufOff;
        SceUInt32 remBytes = fatSize;
        SceUInt32 baseCl   = 0;

        while (remBytes != 0) {
            SceSize    chunkLen = (bufCap < remBytes) ? bufCap : remBytes;
            SceUInt32  entCnt   = chunkLen >> 2;
            SceUInt32 *entries  = (SceUInt32 *)chunkBuf;
            SceUInt32  i;

            for (i = 0; i < entCnt; i++) {
                SceUInt32 cl  = baseCl + i;
                SceUInt32 val = 0u;

                if (cl == 0u) {
                    val = 0xFFFFFFF8u;
                } else if (cl == 1u) {
                    val = 0xFFFFFFFFu;
                } else if (ctx->part1Bitmap1 != 0 && cl < ctx->part1Bitmap1) {
                    val = 0x0FFFFFF7u;
                } else if (ctx->part1Bitmap1 != 0 && bmClus != 0 &&
                           cl >= ctx->part1Bitmap1 && cl < ctx->part1Bitmap1 + bmClus) {
                    val = (cl + 1u < ctx->part1Bitmap1 + bmClus) ? (cl + 1u) : eoc;
                } else if (ctx->part1Bitmap2 != 0 && cl < ctx->part1Bitmap2) {
                    val = 0x0FFFFFF7u;
                } else if (ctx->part1Bitmap2 != 0 && bmClus != 0 &&
                           cl >= ctx->part1Bitmap2 && cl < ctx->part1Bitmap2 + bmClus) {
                    val = (cl + 1u < ctx->part1Bitmap2 + bmClus) ? (cl + 1u) : eoc;
                } else if (ctx->part1UpcaseCl != 0 && cl < ctx->part1UpcaseCl) {
                    val = 0x0FFFFFF7u;
                } else if (ctx->part1UpcaseCl != 0 && upClus != 0 &&
                           cl >= ctx->part1UpcaseCl && cl < ctx->part1UpcaseCl + upClus) {
                    val = (cl + 1u < ctx->part1UpcaseCl + upClus) ? (cl + 1u) : eoc;
                } else if (cl < ctx->part1RootClus) {
                    val = 0x0FFFFFF7u;
                } else if (cl == ctx->part1RootClus) {
                    val = eoc;
                }
                entries[i] = val;
            }

            lastRet = writeChunkWithProgress(ctx, fatBase + (SceUInt64)baseCl * 4u, chunkBuf, chunkLen);
            if (lastRet < 0)
                return lastRet;

            remBytes -= chunkLen;
            baseCl   += entCnt;
        }

        fatBase += fatSize;
    }

    return lastRet;
}

/* 0x810135A8: Stream exFAT extended boot sectors (1..10) + checksum sector (11) to main & backup */
static SceInt32 fsWriteExfatBootRegionStreamed(FsFormatCtx *ctx, SceUInt32 checksum)
{
    SceUInt32 secSize    = ctx->sectorSize;
    SceUInt64 backupBase = (SceUInt64)12u * secSize;
    SceUInt8 *secBuf     = (SceUInt8 *)ctx->param->workBuf;
    SceUInt64 relOff     = 0;
    SceInt32  ret        = 0;
    SceUInt32 i;

    /* Sectors 1..8: extended boot sectors ending with 00 00 55 AA */
    memset(secBuf, 0, secSize - 4u);
    secBuf[secSize - 4u] = 0x00u;
    secBuf[secSize - 3u] = 0x00u;
    secBuf[secSize - 2u] = 0x55u;
    secBuf[secSize - 1u] = 0xAAu;

    for (i = 0; i < 8u; i++) {
        relOff  += secSize;
        checksum = exfatChecksumUpdate(checksum, secBuf, secSize, 0);
        ret      = writeChunkWithProgress(ctx, relOff, secBuf, secSize);
        if (ret < 0)
            return ret;
        if ((SceUInt32)ret == secSize) {
            ret = writeChunkWithProgress(ctx, relOff + backupBase, secBuf, secSize);
            if (ret < 0)
                return ret;
        }
    }

    /* Sector 9 (OEM parameters) and Sector 10 (reserved): all zeros */
    for (i = 0; i < 2u; i++) {
        relOff  += secSize;
        memset(secBuf, 0, secSize);
        checksum = exfatChecksumUpdate(checksum, secBuf, secSize, 0);
        ret      = writeChunkWithProgress(ctx, relOff, secBuf, secSize);
        if (ret < 0)
            return ret;
        if ((SceUInt32)ret == secSize) {
            ret = writeChunkWithProgress(ctx, relOff + backupBase, secBuf, secSize);
            if (ret < 0)
                return ret;
        }
    }

    /* Sector 11: repeating 32-bit VBR checksum */
    relOff += secSize;
    {
        SceUInt32 *ckWords = (SceUInt32 *)secBuf;
        SceUInt32  count   = secSize >> 2;
        for (i = 0; i < count; i++)
            ckWords[i] = checksum;
    }

    ret = writeChunkWithProgress(ctx, relOff, secBuf, secSize);
    if (ret < 0)
        return ret;
    if ((SceUInt32)ret == secSize) {
        ret = writeChunkWithProgress(ctx, relOff + backupBase, secBuf, secSize);
        if (ret < 0)
            return ret;
    }

    return ret;
}

/* 0x81013F80: Open block device, query geometry, generate MBR if "-entire", compute layouts */
static SceInt32 fsInitFormatContext(SceFsUtilFormatParam *param, FsFormatCtx *ctx, int requireWorkBuf)
{
    SceUID           fd;
    SceOff           endPos;
    SceOff           startPos;
    SceUInt64        devBytes;
    SceSdstorPartInfo partInfo;
    SceUInt32        secSize;
    SceInt32         ret = 0;
    int              isEntireDevice = 0;

    param->phase = SCE_FS_UTIL_STATE_INIT;
    memset(ctx, 0, sizeof(*ctx));
    ctx->param      = param;
    ctx->progressCb = fsFormatDefaultProgress;
    ctx->fd         = -1;
    ctx->sectorSize = 512u;
    ctx->alignBytes = param->clusterSize;
    if (param->writtenBytes != 0)
        param->writtenBytes = 0;

    fd = sceIoOpen(param->blockDevice, 0x04000003, 0);
    if (fd < 0) {
        param->phase = SCE_FS_UTIL_STATE_ERROR;
        return fd;
    }

    endPos   = sceIoLseek(fd, 0, SCE_SEEK_END);
    startPos = sceIoLseek(fd, 0, SCE_SEEK_SET);
    ctx->fd  = fd;

    if (sceFsUtilSdstorGetInfoSized(param->blockDevice, &partInfo, sizeof(partInfo)) == 0) {
        ctx->deviceBaseLba = (SceUInt64)partInfo.startLba;
        ctx->part1StartLba = partInfo.startLba;
        if (!strHasPrefix(param->blockDevice, s_prefixInt))
            ctx->alignBytes = partInfo.alignBytes;
    }

    secSize = ctx->sectorSize;
    if ((param->volumeSize % secSize) != 0) {
        ret = SCE_FS_UTIL_ERR_EINVAL;
        goto fail_close;
    }

    devBytes = (SceUInt64)(endPos - startPos);
    if (devBytes < param->volumeSize) {
        ret = SCE_FS_UTIL_ERR_ENOSPC;
        goto fail_close;
    }

    if (strHasSuffix(param->blockDevice, s_suffixEntire)) {
        if (strHasPrefix(param->blockDevice, s_prefixGcd) ||
            strHasPrefix(param->blockDevice, s_prefixXmc)) {
            isEntireDevice = 1;
        } else if (strHasPrefix(param->blockDevice, s_prefixExt)) {
            isEntireDevice = 1;
            if (devBytes != param->volumeSize && param->fsType == SCE_FS_UTIL_TYPE_AUTO) {
                SceUInt64 effBytes = (param->volumeSize != 0) ? param->volumeSize : (devBytes - ctx->alignBytes);
                SceUInt32 startLba = ctx->alignBytes / secSize;
                param->fsType = fsAutoDetectFatType(effBytes, param->clusterSize, secSize,
                                                    startLba, ctx->alignBytes);
                if (param->fsType == 0) {
                    ret = SCE_FS_UTIL_ERR_EINVAL;
                    goto fail_close;
                }
            }
        }
    }

    if (!isEntireDevice) {
        if (param->imageSize != 0)
            param->imageSize = 0;
        if (param->volumeSize == 0)
            param->volumeSize = devBytes;
        if (requireWorkBuf) {
            if (param->workBuf == NULL || param->workBufSize < secSize) {
                ret = SCE_FS_UTIL_ERR_EINVAL;
                goto fail_close;
            }
            param->workBufSize -= (param->workBufSize % secSize);
        }
        ctx->part1SecCount = param->volumeSize / secSize;
        ret = fsComputePartitionLayout(ctx, 1, param->fsType, param->clusterSize);
        if (ret != 0)
            goto fail_check;
        if (param->fsType != ctx->part1FsType)
            param->fsType = ctx->part1FsType;
        return 0;
    }

    /* Entire-device mode: validate workBuf and generate MBR */
    if (param->imageSize != 0 && param->imageSize != 512u) {
        ret = SCE_FS_UTIL_ERR_EINVAL;
        goto fail_close;
    }
    if (param->workBuf == NULL || param->workBufSize < secSize) {
        ret = SCE_FS_UTIL_ERR_EINVAL;
        goto fail_close;
    }
    param->workBufSize -= (param->workBufSize % secSize);
    param->phase = SCE_FS_UTIL_STATE_MBR;

    if (param->fsType < 1u || param->fsType > 4u) {
        ret = SCE_FS_UTIL_ERR_EINVAL;
        goto fail_check;
    }

    ret = sceFsUtilMbrGenerate(param->blockDevice,
                               (SceUInt8)s_fsTypeToDosPartId[param->fsType - 1u],
                               param->workBuf, 512u, param->volumeSize);
    if (ret == 0) {
        SceUInt64 sonySec = sceFsUtilMbrGetSonySectorCount(param->workBuf, 0);
        if (sonySec != 0) {
            SceInt32 idx = 0;
            SceInt32 partNum = 1;
            while (sonySec != 0) {
                SceUInt32 clusSz = sceFsUtilMbrGetSonyClusterSize(param->workBuf, idx);
                if (clusSz != 0) {
                    SceUInt64 lba = sceFsUtilMbrGetSonyStartLba(param->workBuf, idx);
                    if (partNum == 1) {
                        ctx->part1StartLba = (SceUInt32)lba;
                        ctx->part1SecCount = sonySec;
                    } else if (partNum == 2) {
                        ctx->part2StartLba = lba;
                        ctx->part2SecCount = sonySec;
                    }
                    ret = fsComputePartitionLayout(ctx, partNum++,
                                                   (SceUInt32)sceFsUtilMbrGetSonyFsType(param->workBuf, idx),
                                                   clusSz);
                }
                idx++;
                sonySec = sceFsUtilMbrGetSonySectorCount(param->workBuf, idx);
            }
        } else {
            int p;
            for (p = 0; p < 4; p++) {
                SceUInt64 dosSec = sceFsUtilMbrGetDosSectorCount(param->workBuf, p);
                if (dosSec == 0)
                    break;
                {
                    SceUInt64 lba = sceFsUtilMbrGetDosStartLba(param->workBuf, p);
                    if (p == 0) {
                        ctx->part1StartLba = (SceUInt32)lba;
                        ctx->part1SecCount = dosSec;
                    } else if (p == 1) {
                        ctx->part2StartLba = lba;
                        ctx->part2SecCount = dosSec;
                    }
                    ret = fsComputePartitionLayout(ctx, p + 1, param->fsType, param->clusterSize);
                }
            }
        }
    }

    if (param->volumeSize == 0)
        param->volumeSize = ctx->part1SecCount * secSize;

fail_check:
    if (ret == 0) {
        if (param->fsType != ctx->part1FsType)
            param->fsType = ctx->part1FsType;
        return 0;
    }
    if (ret >= 0) {
        param->phase = SCE_FS_UTIL_STATE_ERROR;
        return ret;
    }

fail_close:
    if (sceIoClose(ctx->fd) >= 0)
        ctx->fd = -1;
    param->phase = SCE_FS_UTIL_STATE_ERROR;
    return ret;
}

/* 0x810144B0: Fill dynamic exFAT VBR fields from FsFormatCtx */
static SceUInt8 fsFillExfatVbrFields(ExfatBootSector *vbr, const FsFormatCtx *ctx)
{
    const SceFsUtilFormatParam *param = ctx->param;
    SceUInt32 secSize  = ctx->sectorSize;
    SceUInt8  secShift = 9u;
    SceUInt8  spcShift = 0u;

    vbr->partitionOffset    = (SceUInt64)ctx->part1StartLba;
    vbr->volumeLength       = param->volumeSize / secSize;
    vbr->fatOffset          = ctx->part1RsvdSec;
    vbr->fatLength          = ctx->part1SecPerFat;
    vbr->clusterHeapOffset  = ctx->part1RsvdSec + ctx->part1SecPerFat * (SceUInt32)ctx->part1NumFats;
    vbr->clusterCount       = ctx->part1ClusCount;
    vbr->firstClusterOfRoot = ctx->part1RootClus;
    vbr->volumeSerialNumber = param->volumeId;

    if (secSize > 0x200u) {
        SceUInt32 s = secSize >> 9;
        while (s > 1u) {
            s >>= 1;
            secShift++;
        }
    }
    vbr->bytesPerSectorShift = secShift;

    if (param->clusterSize > secSize) {
        SceUInt32 spc = param->clusterSize / secSize;
        while (spc > 1u) {
            spc >>= 1;
            spcShift++;
        }
    }
    vbr->sectorsPerClusterShift = spcShift;
    vbr->numberOfFats           = ctx->part1NumFats;
    return vbr->numberOfFats;
}

/* 0x81014628: Build a 512-byte exFAT Volume Boot Record */
void sceFsUtilBuildExfatVbr(ExfatBootSector *vbr, const FsFormatCtx *ctx)
{
    vbr->jmpBoot[0] = 0xEBu;
    vbr->jmpBoot[1] = 0x76u;
    vbr->jmpBoot[2] = 0x90u;
    sceClibMemcpy(vbr->fsName, "EXFAT   ", 8u);
    memset(vbr->mustBeZero, 0, sizeof(vbr->mustBeZero));

    if (ctx != NULL) {
        fsFillExfatVbrFields(vbr, ctx);
    } else {
        (void)s_defaultExfatPad0;
        vbr->partitionOffset        = 0uLL;
        vbr->volumeLength           = s_defaultExfatVolumeLen;
        vbr->fatOffset              = s_defaultExfatFatOffset;
        vbr->fatLength              = s_defaultExfatFatLength;
        vbr->clusterHeapOffset      = s_defaultExfatHeapOffset;
        vbr->clusterCount           = s_defaultExfatClusterCount;
        vbr->firstClusterOfRoot     = s_defaultExfatRootCluster;
        vbr->volumeSerialNumber     = 0u;
        vbr->bytesPerSectorShift    = 9u;
        vbr->sectorsPerClusterShift = (SceUInt8)s_defaultExfatSpcShift;
        vbr->numberOfFats           = 1u;
    }

    vbr->fsRevision   = 0x0100u;
    vbr->volumeFlags  = 0u;
    vbr->driveSelect  = 0x80u;
    vbr->percentInUse = 0xFFu;
    memset(vbr->reserved, 0, sizeof(vbr->reserved));
    memset(vbr->bootCode, 0xF4u, sizeof(vbr->bootCode));
    vbr->sig55 = 0x55u;
    vbr->sigAA = 0xAAu;
}

/* Helper: populate exFAT root directory entries (bitmap 1/2, upcase table, volume label) */
static void buildExfatRootDirEntries(SceUInt8 *rootSec, const FsFormatCtx *ctx)
{
    SceUInt32 entIdx   = 0;
    SceUInt64 bmBytes  = (SceUInt64)((ctx->part1ClusCount + 7u) >> 3);

    if (ctx->part1Bitmap1 != 0) {
        ExfatBitmapDirEntry *bm = (ExfatBitmapDirEntry *)(rootSec + entIdx * 32u);
        bm->entryType    = 0x81u;
        bm->bitmapFlags  = 0u;
        memset(bm->reserved, 0, sizeof(bm->reserved));
        bm->firstCluster = ctx->part1Bitmap1;
        bm->dataLength   = bmBytes;
        entIdx++;
    }

    if (ctx->part1Bitmap2 != 0) {
        ExfatBitmapDirEntry *bm = (ExfatBitmapDirEntry *)(rootSec + entIdx * 32u);
        bm->entryType    = 0x81u;
        bm->bitmapFlags  = 1u;
        memset(bm->reserved, 0, sizeof(bm->reserved));
        bm->firstCluster = ctx->part1Bitmap2;
        bm->dataLength   = bmBytes;
        entIdx++;
    }

    if (ctx->part1UpcaseCl != 0) {
        ExfatUpcaseDirEntry *up = (ExfatUpcaseDirEntry *)(rootSec + entIdx * 32u);
        SceUInt32 upSum = exfatChecksumUpdate(0u, g_sceFsUtilExfatUpcaseTable,
                                              SCE_FS_UTIL_EXFAT_UPCASE_SIZE, 0);
        up->entryType     = 0x82u;
        memset(up->reserved0, 0, sizeof(up->reserved0));
        up->tableChecksum = upSum;
        memset(up->reserved1, 0, sizeof(up->reserved1));
        up->firstCluster  = ctx->part1UpcaseCl;
        up->dataLength    = SCE_FS_UTIL_EXFAT_UPCASE_SIZE;
        entIdx++;
    }

    if (ctx->param->volumeLabel != NULL) {
        ExfatVolLabelDirEntry *vl = (ExfatVolLabelDirEntry *)(rootSec + entIdx * 32u);
        const char *src = ctx->param->volumeLabel;
        SceUInt8 len = 0;

        vl->entryType = 0x83u;
        memset(&vl->label, 0, sizeof(vl->label) + sizeof(vl->reserved));
        while (len < 11u && src[len] != '\0') {
            vl->label[len] = (SceUInt16)(SceUInt8)src[len];
            len++;
        }
        vl->charCount = len;
    }
}

/* 0x81014808: Full FAT12/FAT16/FAT32/exFAT formatter state machine */
int sceFsUtilFatFormat(SceFsUtilFormatParam *param)
{
    FsFormatCtx ctx;
    SceInt32    ret;
    SceUInt32   secSize;

    ret = fsInitFormatContext(param, &ctx, 1);
    if (ret != 0)
        return ret;

    secSize = ctx.sectorSize;

    /* Phase 8: MBR write (for "-entire" devices) */
    if (param->phase == SCE_FS_UTIL_STATE_MBR) {
        int writeFullParts = (param->imageSize != 512u);
        int zeroPartitions = (param->imageSize == 0u);
        SceInt32 mbrRet;

        if (zeroPartitions)
            param->imageSize = secSize;

        if (strHasPrefix(param->blockDevice, s_prefixXmc) &&
            sceFsUtilSdstorNotifyChange(param->blockDevice) >= 0) {
            ret = sceFsUtilMbrValidateOrRebuild(param->blockDevice, ctx.fd, param->volumeSize,
                                                secSize, param->workBuf, param->workBufSize);
            if (ret < 0)
                goto fail_phase_err;

            {
                SceUInt64 sonySec = sceFsUtilMbrGetSonySectorCount(param->workBuf, 0);
                SceInt32  idx = 0;
                SceInt32  partNum = 1;
                while (sonySec != 0) {
                    SceUInt32 clusSz = sceFsUtilMbrGetSonyClusterSize(param->workBuf, idx);
                    if (clusSz != 0) {
                        SceUInt64 lba = sceFsUtilMbrGetSonyStartLba(param->workBuf, idx);
                        if (partNum == 1) {
                            ctx.part1StartLba = (SceUInt32)lba;
                            ctx.part1SecCount = sonySec;
                            param->volumeSize = sonySec * secSize;
                        } else if (partNum == 2) {
                            ctx.part2StartLba = lba;
                            ctx.part2SecCount = sonySec;
                            param->volumeSize = sonySec * secSize;
                        } else {
                            param->volumeSize = 0;
                        }
                        ret = fsComputePartitionLayout(&ctx, partNum++,
                                                       (SceUInt32)sceFsUtilMbrGetSonyFsType(param->workBuf, idx),
                                                       clusSz);
                    }
                    idx++;
                    sonySec = sceFsUtilMbrGetSonySectorCount(param->workBuf, idx);
                }
            }
            if (ret != 0)
                goto fail_phase_err;
        }

        /* Write 512-byte MBR at device LBA 0 */
        {
            SceOff seekRet = sceIoLseek(ctx.fd, 0, SCE_SEEK_SET);
            if (seekRet >= 0)
                mbrRet = (SceInt32)sceIoWrite(ctx.fd, param->workBuf, 512u);
            else
                mbrRet = (SceInt32)seekRet;

            if (mbrRet < 0) {
                if (ctx.progressCb != NULL)
                    ctx.progressCb(param);
                ret = mbrRet;
                goto fail_phase_err;
            }
            param->writtenBytes += (SceUInt32)mbrRet;
            if (ctx.progressCb != NULL) {
                SceInt32 cbRet = ctx.progressCb(param);
                if (cbRet < 0) {
                    ret = cbRet;
                    goto fail_phase_err;
                }
            }
            if (mbrRet != 512 && mbrRet != 0) {
                ret = mbrRet;
                goto fail_phase_err;
            }
        }

        if (writeFullParts) {
            param->phase = SCE_FS_UTIL_STATE_INIT;
            if (!zeroPartitions) {
                param->phase = SCE_FS_UTIL_STATE_ZERO;
            } else {
                SceUInt32 meta1 = 32u * ctx.part1RootEnt +
                                  secSize * (ctx.part1RsvdSec + ctx.part1SecPerFat * ctx.part1NumFats);
                SceInt32  numParts = 1;
                SceInt32  p;
                SceInt32  zErr = 0;

                if (meta1 == 0) {
                    ret = SCE_FS_UTIL_ERR_EINVAL;
                    goto finish_close;
                }
                param->imageSize += meta1 + fsCalcExfatOrFat32SystemAreaBytes(&ctx, 1);

                if (ctx.part2SecCount * secSize != 0) {
                    SceUInt32 meta2 = 32u * ctx.part2RootEnt +
                                      secSize * (ctx.part2RsvdSec + ctx.part2SecPerFat * ctx.part2NumFats);
                    if (meta2 == 0) {
                        ret = SCE_FS_UTIL_ERR_EINVAL;
                        goto finish_close;
                    }
                    numParts = 2;
                    param->imageSize += meta2 + fsCalcExfatOrFat32SystemAreaBytes(&ctx, 2);
                }

                param->phase = SCE_FS_UTIL_STATE_ZERO;
                for (p = numParts; p >= 1; p--) {
                    SceUInt32 rsvdBytes = (p == 1) ? (ctx.part1RsvdSec * secSize)
                                                   : (ctx.part2RsvdSec * secSize);
                    SceInt32 zRet = fsZeroPartitionRegion(&ctx, 0, rsvdBytes, secSize, 0, p);
                    if (zRet < 0) {
                        zErr = zRet;
                        param->phase = SCE_FS_UTIL_STATE_ERROR;
                    }
                }
                if (zErr != 0) {
                    ret = zErr;
                    goto finish_close;
                }
            }
        }
    }

    /* Compute total metadata imageSize if not yet populated */
    if (param->imageSize == 0) {
        SceUInt32 metaBytes = 32u * ctx.part1RootEnt +
                              secSize * (ctx.part1RsvdSec + ctx.part1SecPerFat * ctx.part1NumFats);
        if (metaBytes == 0) {
            ret = SCE_FS_UTIL_ERR_EINVAL;
            goto finish_close;
        }
        param->imageSize = metaBytes + fsCalcExfatOrFat32SystemAreaBytes(&ctx, 1);
    }

    /* Phase 1: Zero reserved sectors of partition 1 */
    if (param->phase == SCE_FS_UTIL_STATE_INIT) {
        param->phase = SCE_FS_UTIL_STATE_ZERO;
        ret = fsZeroPartitionRegion(&ctx, 0, ctx.part1RsvdSec * secSize, ctx.part1RsvdSec, 0, 1);
        if (ret < 0) {
            param->phase = SCE_FS_UTIL_STATE_ERROR;
            goto finish_close;
        }
    }

    /* Phase 2: Build VBR (and full in-memory image when workBufSize >= imageSize) */
    if (param->phase == SCE_FS_UTIL_STATE_ZERO) {
        param->phase = SCE_FS_UTIL_STATE_BUILD_META;
        if (param->fsType >= SCE_FS_UTIL_TYPE_FAT12 && param->fsType <= SCE_FS_UTIL_TYPE_FAT32) {
            ret = fsBuildFatBootSector(&ctx);
            if (ret < 0)
                goto fail_phase_err;
        } else if (param->fsType == SCE_FS_UTIL_TYPE_EXFAT) {
            memset(param->workBuf, 0, secSize);
            sceFsUtilBuildExfatVbr((ExfatBootSector *)param->workBuf, &ctx);
        } else {
            ret = SCE_FS_UTIL_ERR_ENOSYS;
            goto fail_phase_err;
        }

        if (param->workBufSize >= param->imageSize) {
            SceUInt8 *base = (SceUInt8 *)param->workBuf;
            if (ctx.part1RsvdSec > 1u)
                memset(base + secSize, 0, secSize * (ctx.part1RsvdSec - 1u));

            switch (ctx.part1FsType) {
            case SCE_FS_UTIL_TYPE_FAT12:
            case SCE_FS_UTIL_TYPE_FAT16: {
                SceUInt32 fatSize = ctx.part1SecPerFat * secSize;
                SceUInt32 fatOff  = ctx.part1RsvdSec * secSize;
                SceUInt32 allFats = (SceUInt32)ctx.part1NumFats * fatSize;
                SceUInt32 rootOff = (ctx.part1Rsvd16 + ctx.part1SecPerFat * (SceUInt32)ctx.part1NumFats) * secSize;
                SceUInt32 rootSz  = 32u * ctx.part1RootEnt;
                SceUInt32 f;

                if (fatOff + allFats > param->workBufSize || rootOff + rootSz > param->workBufSize) {
                    ret = SCE_FS_UTIL_ERR_ENOSPC;
                    goto fail_phase_err;
                }
                memset(base + fatOff, 0, allFats);
                for (f = 0; f < ctx.part1NumFats; f++) {
                    SceUInt8 *fp = base + fatOff + f * fatSize;
                    fp[0] = 0xF8u;
                    fp[1] = 0xFFu;
                    fp[2] = 0xFFu;
                    fp[3] = (ctx.part1FsType == SCE_FS_UTIL_TYPE_FAT16) ? 0xFFu : 0x00u;
                }
                memset(base + rootOff, 0, rootSz);
                ret = 0;
                break;
            }
            case SCE_FS_UTIL_TYPE_FAT32: {
                SceUInt64 heapOff = calcClusterByteOffset(&ctx, 2u);
                FatBootSector *vbr = (FatBootSector *)base;
                SceUInt32 fsInfoOff;
                SceUInt32 bkBootOff;

                if (heapOff + param->clusterSize > param->workBufSize) {
                    ret = SCE_FS_UTIL_ERR_ENOSPC;
                    goto fail_phase_err;
                }
                memset(base + (SceSize)heapOff, 0, param->clusterSize);
                ret = fsBuildFat32OrExfatTableInMem(&ctx);
                if (ret < 0)
                    goto fail_phase_err;

                fsInfoOff = secSize * vbr->ext.fat32.fsInfo;
                bkBootOff = secSize * vbr->ext.fat32.bkBootSec;
                if (fsInfoOff + bkBootOff + secSize > param->workBufSize ||
                    bkBootOff + secSize > param->workBufSize) {
                    ret = SCE_FS_UTIL_ERR_ENOSPC;
                    goto fail_phase_err;
                }
                fsBuildFat32FsInfo(&ctx, fsInfoOff);
                memcpy(base + fsInfoOff + bkBootOff, base + fsInfoOff, secSize);
                memcpy(base + bkBootOff, base, secSize);
                ret = 0;
                break;
            }
            case SCE_FS_UTIL_TYPE_EXFAT: {
                SceUInt64 heapBase = calcClusterByteOffset(&ctx, 2u);
                SceUInt32 sysBytes = fsCalcExfatOrFat32SystemAreaBytes(&ctx, 1);
                SceUInt32 clusSz   = param->clusterSize;
                SceUInt32 rootOff;

                if (heapBase + sysBytes > param->workBufSize) {
                    ret = SCE_FS_UTIL_ERR_ENOSPC;
                    goto fail_phase_err;
                }
                rootOff = (SceUInt32)heapBase + clusSz * (ctx.part1RootClus - 2u);
                memset(base + rootOff, 0, clusSz);

                if (ctx.part1Bitmap1 != 0) {
                    SceUInt32 bmLen = (((ctx.part1ClusCount + 7u) >> 3) + clusSz - 1u) / clusSz * clusSz;
                    SceUInt8 *bmPtr = base + (SceSize)heapBase + clusSz * (ctx.part1Bitmap1 - 2u);
                    memset(bmPtr, 0, bmLen);
                    fillExfatBitmapAllocatedBits(bmPtr, ctx.part1NextFree);
                }
                if (ctx.part1Bitmap2 != 0) {
                    SceUInt32 bmLen = (((ctx.part1ClusCount + 7u) >> 3) + clusSz - 1u) / clusSz * clusSz;
                    SceUInt8 *bmPtr = base + (SceSize)heapBase + clusSz * (ctx.part1Bitmap2 - 2u);
                    memset(bmPtr, 0, bmLen);
                    fillExfatBitmapAllocatedBits(bmPtr, ctx.part1NextFree);
                }
                if (ctx.part1UpcaseCl != 0) {
                    SceUInt8 *upPtr = base + (SceSize)heapBase + clusSz * (ctx.part1UpcaseCl - 2u);
                    memcpy(upPtr, g_sceFsUtilExfatUpcaseTable, SCE_FS_UTIL_EXFAT_UPCASE_SIZE);
                }

                buildExfatRootDirEntries(base + rootOff, &ctx);
                fsFillExfatVbrFields((ExfatBootSector *)base, &ctx);

                ret = fsBuildFat32OrExfatTableInMem(&ctx);
                if (ret < 0)
                    goto fail_phase_err;
                ret = fsFinishExfatBootRegionInMem(param, &ctx.sectorSize);
                if (ret < 0)
                    goto fail_phase_err;
                if (24u * secSize > param->workBufSize) {
                    ret = SCE_FS_UTIL_ERR_ENOSPC;
                    goto fail_phase_err;
                }
                memcpy(base + 12u * secSize, base, 12u * secSize);
                ret = 0;
                break;
            }
            default:
                ret = SCE_FS_UTIL_ERR_EINVAL;
                goto fail_phase_err;
            }
        }
    }

    /* Phase 3: Write metadata (in-memory single write OR streamed per-FS write) */
    if (param->phase == SCE_FS_UTIL_STATE_BUILD_META) {
        param->phase = SCE_FS_UTIL_STATE_WRITE_META;
        if (param->workBufSize >= param->imageSize) {
            ret = writeChunkWithProgress(&ctx, secSize,
                                         (SceUInt8 *)param->workBuf + secSize,
                                         param->imageSize - secSize);
            if (ret < 0)
                goto finish_close;
        } else {
            switch (ctx.part1FsType) {
            case SCE_FS_UTIL_TYPE_FAT12:
            case SCE_FS_UTIL_TYPE_FAT16: {
                SceUInt64 fatOff  = (SceUInt64)ctx.part1RsvdSec * secSize;
                SceUInt32 bufOff  = (param->workBufSize > secSize) ? secSize : 0u;
                SceSize   bufCap  = param->workBufSize - bufOff;
                SceUInt8 *bufPtr  = (SceUInt8 *)param->workBuf + bufOff;
                SceOff    seekRet = sceIoLseek(ctx.fd, (SceOff)partRelToDeviceOffset(&ctx, fatOff), SCE_SEEK_SET);
                SceUInt32 f;

                if (seekRet < 0) {
                    ret = (SceInt32)seekRet;
                    goto fail_phase_err;
                }
                memset(bufPtr, 0, bufCap);
                ret = 0;
                for (f = 0; f < ctx.part1NumFats; f++) {
                    SceUInt32 rem = ctx.part1SecPerFat * secSize;
                    SceSize   first = (bufCap < rem) ? bufCap : rem;
                    SceSSize  w;

                    bufPtr[0] = 0xF8u;
                    bufPtr[1] = 0xFFu;
                    bufPtr[2] = 0xFFu;
                    bufPtr[3] = (param->fsType == SCE_FS_UTIL_TYPE_FAT16) ? 0xFFu : 0x00u;

                    w = sceIoWrite(ctx.fd, bufPtr, first);
                    if (w < 0) {
                        if (ctx.progressCb != NULL)
                            ctx.progressCb(param);
                        ret = (SceInt32)w;
                        goto fail_phase_err;
                    }
                    param->writtenBytes += (SceUInt32)w;
                    if (ctx.progressCb != NULL) {
                        SceInt32 cbRet = ctx.progressCb(param);
                        if (cbRet < 0) {
                            ret = cbRet;
                            goto fail_phase_err;
                        }
                    }

                    bufPtr[0] = 0;
                    bufPtr[1] = 0;
                    bufPtr[2] = 0;
                    bufPtr[3] = 0;
                    rem -= (SceUInt32)w;
                    ret = (SceInt32)w;

                    while (rem != 0) {
                        SceSize chunk = (bufCap < rem) ? bufCap : rem;
                        w = sceIoWrite(ctx.fd, bufPtr, chunk);
                        if (w < 0) {
                            if (ctx.progressCb != NULL)
                                ctx.progressCb(param);
                            ret = (SceInt32)w;
                            goto fail_phase_err;
                        }
                        param->writtenBytes += (SceUInt32)w;
                        if (ctx.progressCb != NULL) {
                            SceInt32 cbRet = ctx.progressCb(param);
                            if (cbRet < 0) {
                                ret = cbRet;
                                goto fail_phase_err;
                            }
                        }
                        rem -= (SceUInt32)w;
                        ret  = (SceInt32)w;
                    }
                }

                if (ret > 0) {
                    SceUInt64 rootOff = (SceUInt64)(ctx.part1Rsvd16 + ctx.part1SecPerFat * (SceUInt32)ctx.part1NumFats) * secSize;
                    ret = fsZeroPartitionRegion(&ctx, bufOff, 32u * ctx.part1RootEnt, secSize, rootOff, 1);
                    if (ret < 0) {
                        if (ctx.progressCb != NULL)
                            ctx.progressCb(param);
                        goto fail_phase_err;
                    }
                    param->writtenBytes += (SceUInt32)ret;
                    if (ctx.progressCb != NULL) {
                        SceInt32 cbRet = ctx.progressCb(param);
                        if (cbRet < 0) {
                            ret = cbRet;
                            goto fail_phase_err;
                        }
                    }
                }
                break;
            }
            case SCE_FS_UTIL_TYPE_FAT32: {
                SceUInt32 fsInfoBufOff;
                SceUInt64 fsInfoDiskOff;
                SceUInt64 bkBootDiskOff;
                SceUInt8 *base = (SceUInt8 *)param->workBuf;

                ctx.part1RootClus = 2u;
                ret = fsAllocRootCluster(&ctx);
                if (ret < 0) {
                    if (ctx.progressCb != NULL)
                        ctx.progressCb(param);
                    goto fail_phase_err;
                }
                ret += (SceInt32)(secSize * (ctx.part1Rsvd16 - 4u));
                param->writtenBytes += (SceUInt32)ret;
                if (ctx.progressCb != NULL) {
                    SceInt32 cbRet = ctx.progressCb(param);
                    if (cbRet < 0) {
                        ret = cbRet;
                        goto fail_phase_err;
                    }
                }
                if (ret < 0)
                    goto fail_phase_err;

                ret = fsWriteFat32OrExfatTableStreamed(&ctx);
                if (ret < 0)
                    goto fail_phase_err;

                if (param->workBufSize > secSize) {
                    FatBootSector *vbr = (FatBootSector *)base;
                    fsInfoBufOff  = secSize;
                    fsInfoDiskOff = (SceUInt64)secSize * vbr->ext.fat32.fsInfo;
                    bkBootDiskOff = (SceUInt64)secSize * vbr->ext.fat32.bkBootSec;
                } else {
                    fsInfoBufOff  = 0u;
                    fsInfoDiskOff = secSize;
                    bkBootDiskOff = 6uLL * secSize;
                }

                fsBuildFat32FsInfo(&ctx, fsInfoBufOff);
                ret = writeChunkWithProgress(&ctx, fsInfoDiskOff, base + fsInfoBufOff, secSize);
                if (ret < 0)
                    goto finish_close;
                ret = writeChunkWithProgress(&ctx, bkBootDiskOff + fsInfoDiskOff, base + fsInfoBufOff, secSize);
                if (ret < 0)
                    goto finish_close;

                /* Rebuild VBR if workBuf was single-sector, then write backup VBR */
                if (param->workBufSize == secSize) {
                    if (param->fsType >= SCE_FS_UTIL_TYPE_FAT12 && param->fsType <= SCE_FS_UTIL_TYPE_FAT32) {
                        ret = fsBuildFatBootSector(&ctx);
                        if (ret != 0)
                            goto finish_close;
                    } else if (param->fsType == SCE_FS_UTIL_TYPE_EXFAT) {
                        memset(base, 0, secSize);
                        sceFsUtilBuildExfatVbr((ExfatBootSector *)base, &ctx);
                    } else {
                        ret = SCE_FS_UTIL_ERR_ENOSYS;
                        goto finish_close;
                    }
                }
                {
                    FatBootSector *vbr = (FatBootSector *)base;
                    SceUInt64 bkOff = (SceUInt64)secSize * vbr->ext.fat32.bkBootSec;
                    ret = writeChunkWithProgress(&ctx, bkOff, base, secSize);
                    if (ret < 0)
                        goto finish_close;
                }
                break;
            }
            case SCE_FS_UTIL_TYPE_EXFAT: {
                SceUInt32 bufOff       = (param->workBufSize > secSize) ? secSize : 0u;
                SceUInt8 *bufPtr       = (SceUInt8 *)param->workBuf + bufOff;
                SceUInt32 clusSz       = param->clusterSize;
                SceUInt32 origNextFree = ctx.part1NextFree;
                SceUInt32 bmBytesAll;
                SceUInt32 bmWriteSec;
                SceUInt64 bm1Off;

                if (ctx.part1Bitmap1 == 0) {
                    ret = SCE_FS_UTIL_ERR_EPERM;
                    goto fail_phase_err;
                }

                bmBytesAll = (((ctx.part1ClusCount + 7u) >> 3) + clusSz - 1u) / clusSz * clusSz * ctx.part1NumFats;
                bm1Off     = calcClusterByteOffset(&ctx, ctx.part1Bitmap1);
                ret        = fsZeroPartitionRegion(&ctx, bufOff, bmBytesAll, 1u, bm1Off, 1);
                if (ret < 0) {
                    if (ctx.progressCb != NULL)
                        ctx.progressCb(param);
                    goto fail_exfat_after_root;
                }

                bmWriteSec = secSize * ((((origNextFree + 5u) >> 3) + secSize - 1u) / secSize);
                ret -= (SceInt32)(ctx.part1NumFats * bmWriteSec);
                param->writtenBytes += (SceUInt32)ret;
                if (ctx.progressCb != NULL) {
                    SceInt32 cbRet = ctx.progressCb(param);
                    if (cbRet < 0) {
                        ret = cbRet;
                        goto fail_exfat_after_root;
                    }
                }
                if (ret < 0)
                    goto fail_exfat_after_root;

                if (param->workBufSize - bufOff < bmWriteSec) {
                    ret = SCE_FS_UTIL_ERR_ENOMEM;
                    goto fail_exfat_after_root;
                }

                memset(bufPtr, 0, bmWriteSec);
                fillExfatBitmapAllocatedBits(bufPtr, ctx.part1NextFree);

                ret = writeChunkWithProgress(&ctx, bm1Off, bufPtr, bmWriteSec);
                if (ret < 0)
                    goto fail_exfat_after_root;

                if (ctx.part1Bitmap2 != 0) {
                    SceUInt64 bm2Off = bm1Off + (SceUInt64)(ctx.part1Bitmap2 - ctx.part1Bitmap1) * clusSz;
                    ret = writeChunkWithProgress(&ctx, bm2Off, bufPtr, bmWriteSec);
                    if (ret < 0)
                        goto fail_exfat_after_root;
                }

                if (ctx.part1UpcaseCl != 0) {
                    SceUInt64 upOff = calcClusterByteOffset(&ctx, ctx.part1UpcaseCl);
                    memset(s_exfatUpcaseSectorBuf, 0, sizeof(s_exfatUpcaseSectorBuf));
                    memcpy(s_exfatUpcaseSectorBuf, g_sceFsUtilExfatUpcaseTable,
                                 SCE_FS_UTIL_EXFAT_UPCASE_SIZE);
                    ret = writeChunkWithProgress(&ctx, upOff, s_exfatUpcaseSectorBuf,
                                                 sizeof(s_exfatUpcaseSectorBuf));
                    if (ret < 0)
                        goto fail_exfat_after_root;
                }

                ret = fsAllocRootCluster(&ctx);
                if (ret < 0) {
                    if (ctx.progressCb != NULL)
                        ctx.progressCb(param);
                    goto fail_exfat_after_root;
                }

                ret -= (SceInt32)secSize;
                param->writtenBytes += (SceUInt32)ret;
                if (ctx.progressCb != NULL) {
                    SceInt32 cbRet = ctx.progressCb(param);
                    if (cbRet < 0) {
                        ret = cbRet;
                        goto fail_exfat_after_root;
                    }
                }
                if (ret >= 0) {
                    SceUInt64 rootOff = calcClusterByteOffset(&ctx, ctx.part1RootClus);
                    memset(bufPtr, 0, secSize);
                    buildExfatRootDirEntries(bufPtr, &ctx);
                    ret = writeChunkWithProgress(&ctx, rootOff, bufPtr, secSize);
                }

fail_exfat_after_root:
                /* If bad clusters shifted root cluster, rewrite allocation bitmap(s) */
                if (origNextFree != ctx.part1NextFree) {
                    SceUInt32 newBmSec = secSize * ((((ctx.part1NextFree + 5u) >> 3) + secSize - 1u) / secSize);
                    memset(bufPtr, 0, newBmSec);
                    fillExfatBitmapAllocatedBits(bufPtr, ctx.part1NextFree);
                    ret = writeChunkWithProgress(&ctx, calcClusterByteOffset(&ctx, ctx.part1Bitmap1),
                                                 bufPtr, newBmSec);
                    if (ret == 0 && ctx.part1Bitmap2 != 0) {
                        ret = writeChunkWithProgress(&ctx, calcClusterByteOffset(&ctx, ctx.part1Bitmap2),
                                                     bufPtr, newBmSec);
                    }
                    fsFillExfatVbrFields((ExfatBootSector *)param->workBuf, &ctx);
                }

                if (ret < 0)
                    goto fail_phase_err;

                ret = fsWriteFat32OrExfatTableStreamed(&ctx);
                if (ret < 0)
                    goto fail_phase_err;

                /* Write extended boot sectors (1..11) + backup boot region (12..23) */
                {
                    SceUInt32 regionHalf = 12u * secSize;
                    SceUInt8 *base       = (SceUInt8 *)param->workBuf;

                    if (secSize >= param->workBufSize) {
                        SceUInt32 cksum;
                        memset(base, 0, secSize);
                        sceFsUtilBuildExfatVbr((ExfatBootSector *)base, &ctx);
                        cksum = exfatChecksumUpdate(0u, base, secSize, 1);
                        ret = fsWriteExfatBootRegionStreamed(&ctx, cksum);
                        if (ret < 0)
                            goto finish_close;
                        memset(base, 0, secSize);
                        sceFsUtilBuildExfatVbr((ExfatBootSector *)base, &ctx);
                        ret = writeChunkWithProgress(&ctx, regionHalf, base, secSize);
                        if (ret < 0)
                            goto finish_close;
                    } else if (regionHalf <= param->workBufSize) {
                        fsFinishExfatBootRegionInMem(param, &ctx.sectorSize);
                        if (2u * regionHalf <= param->workBufSize) {
                            memcpy(base + regionHalf, base, regionHalf);
                            ret = writeChunkWithProgress(&ctx, secSize, base + secSize,
                                                         2u * regionHalf - secSize);
                            if (ret < 0)
                                goto finish_close;
                        } else {
                            ret = writeChunkWithProgress(&ctx, secSize, base + secSize,
                                                         regionHalf - secSize);
                            if (ret < 0)
                                goto finish_close;
                            ret = writeChunkWithProgress(&ctx, regionHalf, base, regionHalf);
                            if (ret < 0)
                                goto finish_close;
                        }
                    } else {
                        SceUInt32 cksum = exfatChecksumUpdate(0u, base, secSize, 1);
                        ret = fsWriteExfatBootRegionStreamed(&ctx, cksum);
                        if (ret < 0)
                            goto finish_close;
                        ret = writeChunkWithProgress(&ctx, regionHalf, base, secSize);
                        if (ret < 0)
                            goto finish_close;
                    }
                }
                break;
            }
            default:
                ret = SCE_FS_UTIL_ERR_EINVAL;
                goto fail_phase_err;
            }
        }
    }

    /* Phase 4 -> 5: Write primary VBR at partition sector 0 */
    if (param->phase == SCE_FS_UTIL_STATE_WRITE_META) {
        param->phase = SCE_FS_UTIL_STATE_WRITE_VBR;
        if (param->workBufSize == secSize) {
            if (param->fsType >= SCE_FS_UTIL_TYPE_FAT12 && param->fsType <= SCE_FS_UTIL_TYPE_FAT32) {
                ret = fsBuildFatBootSector(&ctx);
                if (ret != 0)
                    goto finish_close;
            } else if (param->fsType == SCE_FS_UTIL_TYPE_EXFAT) {
                memset(param->workBuf, 0, secSize);
                sceFsUtilBuildExfatVbr((ExfatBootSector *)param->workBuf, &ctx);
            } else {
                ret = SCE_FS_UTIL_ERR_ENOSYS;
                goto finish_close;
            }
        }
        ret = writeChunkWithProgress(&ctx, 0, param->workBuf, secSize);
        if (ret < 0)
            goto finish_close;
        ret = (ctx.part2StartLba != 0) ? SCE_FS_UTIL_ERR_EPERM : 0;
    } else if (ret == 0) {
        ret = (ctx.part2StartLba != 0) ? SCE_FS_UTIL_ERR_EPERM : 0;
    }
    goto finish_close;

fail_phase_err:
    param->phase = SCE_FS_UTIL_STATE_ERROR;

finish_close:
    if (param->phase != SCE_FS_UTIL_STATE_ERROR)
        param->phase = SCE_FS_UTIL_STATE_CLOSING;
    if (sceIoClose(ctx.fd) < 0) {
        param->phase = SCE_FS_UTIL_STATE_ERROR;
    } else if (param->phase == SCE_FS_UTIL_STATE_CLOSING) {
        param->phase = SCE_FS_UTIL_STATE_DONE;
    }
    return ret;
}
