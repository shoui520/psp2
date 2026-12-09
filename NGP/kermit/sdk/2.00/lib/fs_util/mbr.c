/* SceFsUtil (SDK 2.00) - Sony Master Block (MBR), DOS MBR, XMC & GameCard partition layouts */
#include "fs_util_internal.h"
#include <sce_sbl_libc_stub.h>

static const char s_sonyMbrMagic[32] = "Sony Computer Entertainment Inc.";
static const char s_sdstorPrefix[]   = "sdstor0:";
static const char s_xmcEntirePath[]  = "sdstor0:xmc-lp-act-entire";

/* Maps MBR partition type byte (1..14) -> SceFsUtil filesystem type (0..4) (0x81020170) */
static const SceInt32 s_mbrTypeToFsType[14] = {
    SCE_FS_UTIL_TYPE_FAT12, /* 0x01: FAT12 */
    0,                      /* 0x02 */
    0,                      /* 0x03 */
    SCE_FS_UTIL_TYPE_FAT16, /* 0x04: FAT16 < 32MB */
    0,                      /* 0x05 */
    SCE_FS_UTIL_TYPE_FAT16, /* 0x06: FAT16 >= 32MB */
    SCE_FS_UTIL_TYPE_EXFAT, /* 0x07: exFAT */
    0,                      /* 0x08 */
    0,                      /* 0x09 */
    0,                      /* 0x0A */
    SCE_FS_UTIL_TYPE_FAT32, /* 0x0B: FAT32 CHS */
    SCE_FS_UTIL_TYPE_FAT32, /* 0x0C: FAT32 LBA */
    0,                      /* 0x0D */
    SCE_FS_UTIL_TYPE_FAT16  /* 0x0E: FAT16 LBA */
};

/* Partition code -> default cluster size table (0x8101F468..0x8101F48B) */
typedef struct MbrCodeClusterEntry {
    SceUInt8  code;
    SceUInt8  type;
    SceUInt16 reserved;
    SceUInt32 clusterSize;
    SceUInt32 reserved2;
} MbrCodeClusterEntry;

static const MbrCodeClusterEntry s_gcdClusterTable[3] = {
    { SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    0, 0x8000u, 0u },
    { SCE_MBR_PART_CODE_GCD_RW, SCE_MBR_PART_TYPE_EXFAT,    0, 0x8000u, 0u },
    { SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 0, 0x0000u, 0u },
};

/* XMC (PS Vita Memory Card) MBR layout templates: 4 x 16 entries (0x8101F4B0, 0x440 bytes) */
static const SceMbrPartEntry s_xmcLayoutTemplates[4][16] = {
    {
        { 0x00008000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE,   SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
        { 0x00010000u, 0x00000000u, SCE_MBR_PART_CODE_XMC_USER, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
    },
    {
        { 0x00008000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE,   SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
        { 0x00010000u, 0x00000000u, SCE_MBR_PART_CODE_XMC_USER, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
    },
    {
        { 0x00008000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE,   SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
        { 0x00010000u, 0x00000000u, SCE_MBR_PART_CODE_XMC_USER, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
    },
    {
        { 0x00008000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE,   SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
        { 0x00010000u, 0x00000000u, SCE_MBR_PART_CODE_XMC_USER, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
    },
};

/* GameCard (gcd) MBR layout templates: 8 x 16 entries (0x8101F8F0, 0x880 bytes) */
static const SceMbrPartEntry s_gcdLayoutTemplates[8][16] = {
    /* 2GB GameCard layouts (0..3) */
    {
        { 0x00000040u, 0x0034FFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00350000u, 0x00030000u, SCE_MBR_PART_CODE_GCD_RW, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00380000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
    {
        { 0x00000040u, 0x002EFFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x002F0000u, 0x00090000u, SCE_MBR_PART_CODE_GCD_RW, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00380000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
    {
        { 0x00000040u, 0x0028FFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00290000u, 0x000F0000u, SCE_MBR_PART_CODE_GCD_RW, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00380000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
    {
        { 0x00000040u, 0x0037FFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00380000u, 0x00008000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
    /* 4GB GameCard layouts (4..7) */
    {
        { 0x00000040u, 0x0069FFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x006A0000u, 0x00060000u, SCE_MBR_PART_CODE_GCD_RW, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00700000u, 0x00010000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
    {
        { 0x00000040u, 0x005DFFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x005E0000u, 0x00120000u, SCE_MBR_PART_CODE_GCD_RW, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00700000u, 0x00010000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
    {
        { 0x00000040u, 0x0051FFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00520000u, 0x001E0000u, SCE_MBR_PART_CODE_GCD_RW, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00700000u, 0x00010000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
    {
        { 0x00000040u, 0x006FFFC0u, SCE_MBR_PART_CODE_GCD_RO, SCE_MBR_PART_TYPE_EXFAT,    1, 0x0FFFu, 0 },
        { 0x00700000u, 0x00010000u, SCE_MBR_PART_CODE_ACTIVE, SCE_MBR_PART_TYPE_RAW_DATA, 1, 0x0FFFu, 0 },
    },
};

/* Helper: check "sdstor0:" prefix and compute suffix length (<= 32 incl. NUL) */
static SceInt32 parseSdstorSubpath(const char *devPath, const char **outSubpath, SceSize *outLen)
{
    SceSize i;
    SceSize subLen;

    if (devPath == NULL)
        return SCE_FS_UTIL_ERR_EINVAL;
    for (i = 0; i < 8; i++) {
        if (devPath[i] != s_sdstorPrefix[i])
            return SCE_FS_UTIL_ERR_EINVAL;
    }

    subLen = 0;
    while (devPath[8 + subLen] != '\0') {
        subLen++;
        if (subLen >= 32u)
            return SCE_FS_UTIL_ERR_EINVAL;
    }

    *outSubpath = devPath + 8;
    *outLen = subLen + 1u;
    return 0;
}

/* 0x81016CD0: Select best matching XMC/GameCard MBR template index */
SceInt32 sceFsUtilMbrSelectTemplate(SceInt32 devType, SceUInt64 reqSizeBytes,
                                    const SceSdstorPartInfo *devInfo,
                                    const SceMbrPartEntry *templates, SceSize tableBytes)
{
    SceInt32  bestIdx   = SCE_FS_UTIL_ERR_EINVAL;
    SceUInt64 bestSz    = 0;
    SceUInt64 reqSec    = reqSizeBytes >> 9;
    SceSize   remaining = tableBytes;
    SceInt32  idx       = 0;

    while (remaining >= sizeof(SceMbrPartEntry) * 16u) {
        const SceMbrPartEntry *entries = &templates[idx * 16];
        int exactHit = 0;
        int p;

        for (p = 0; p < 16; p++) {
            const SceMbrPartEntry *e = &entries[p];
            if (reqSizeBytes == 0) {
                if (devType == SCE_MBR_DEV_GCD) {
                    if (e->code == SCE_MBR_PART_CODE_GCD_RO &&
                        (e->off + e->sz) <= devInfo->sectorCount) {
                        bestIdx  = idx;
                        exactHit = 1;
                    }
                } else if (devType == SCE_MBR_DEV_XMC) {
                    if (e->code == SCE_MBR_PART_CODE_XMC_USER) {
                        if (e->sz == 0) {
                            bestIdx  = idx;
                            exactHit = 1;
                        } else if ((e->off + e->sz) <= devInfo->sectorCount &&
                                   bestSz < (SceUInt64)e->sz) {
                            bestIdx = idx;
                            bestSz  = e->sz;
                        }
                    }
                }
            } else {
                if (devType == SCE_MBR_DEV_GCD) {
                    if (e->code == SCE_MBR_PART_CODE_GCD_RO && reqSec == (SceUInt64)e->sz) {
                        bestIdx  = idx;
                        exactHit = 1;
                    }
                } else if (devType == SCE_MBR_DEV_XMC) {
                    if (e->code == SCE_MBR_PART_CODE_XMC_USER) {
                        if (e->sz == 0) {
                            bestIdx  = idx;
                            exactHit = 1;
                        } else if ((e->off + e->sz) <= devInfo->sectorCount &&
                                   reqSec >= (SceUInt64)e->sz &&
                                   bestSz < (SceUInt64)e->sz) {
                            bestIdx = idx;
                            bestSz  = e->sz;
                        }
                    }
                }
            }
        }

        remaining -= sizeof(SceMbrPartEntry) * 16u;
        idx++;
        if (exactHit || remaining < sizeof(SceMbrPartEntry) * 16u)
            break;
    }

    return bestIdx;
}

/* 0x81017F3C: Populate DOS partition entries from Sony partition table (codes 8..10, type 7) */
SceInt32 sceFsUtilMbrSyncDosEntries(SceMasterBlock *mbr)
{
    int dosIdx = 0;
    int p;

    for (p = 0; p < 16; p++) {
        const SceMbrPartEntry *e = &mbr->parts[p];
        if (e->off == 0)
            return 0;
        if (e->code >= SCE_MBR_PART_CODE_XMC_USER &&
            e->code <= SCE_MBR_PART_CODE_GCD_RW &&
            e->type == SCE_MBR_PART_TYPE_EXFAT) {
            SceDosPartEntry *d;
            if (dosIdx == 4)
                return SCE_FS_UTIL_ERR_ENOSPC;
            d = &mbr->dosParts[dosIdx++];
            d->bootIndicator = 0;
            d->partType      = e->type;
            d->startLba      = e->off;
            d->sectorCount   = e->sz;
        }
    }

    return 0;
}

/* 0x8101862C: Build a single-partition DOS MBR (used for external / ext- devices) */
SceInt32 sceFsUtilMbrBuildSingleDos(const SceSdstorPartInfo *devInfo, SceUInt8 partType,
                                    void *dst, SceSize len)
{
    SceMasterBlock *mbr = (SceMasterBlock *)dst;

    if (len != 512u)
        return SCE_FS_UTIL_ERR_EINVAL;

    sceClibMemset(mbr, 0, sizeof(*mbr));
    if (devInfo != NULL) {
        SceUInt32 startLba = devInfo->alignBytes >> 9;
        mbr->dosParts[0].bootIndicator = 0;
        mbr->dosParts[0].partType      = partType;
        mbr->dosParts[0].startLba      = startLba;
        mbr->dosParts[0].sectorCount   = devInfo->sectorCount - startLba;
    }
    mbr->signature = 0xAA55u;
    return 0;
}

/* 0x810186C0: Build a Sony Master Block from a 16-entry layout template */
SceInt32 sceFsUtilMbrBuildSony(const SceSdstorPartInfo *devInfo,
                               const SceMbrPartEntry *layout, void *dst, SceSize len)
{
    SceMasterBlock *mbr = (SceMasterBlock *)dst;
    int p;

    if (len != 512u)
        return SCE_FS_UTIL_ERR_EINVAL;

    sceClibMemset(mbr, 0, sizeof(*mbr));
    sceClibMemcpy(mbr->magic, s_sonyMbrMagic, sizeof(s_sonyMbrMagic));
    mbr->version    = 3u;
    mbr->deviceSize = devInfo->sectorCount;
    sceClibMemcpy(mbr->parts, layout, sizeof(mbr->parts));

    for (p = 0; p < 16; p++) {
        if (mbr->parts[p].off == 0)
            break;
        if (mbr->parts[p].sz == 0)
            mbr->parts[p].sz = devInfo->sectorCount - mbr->parts[p].off;
    }

    mbr->signature = 0xAA55u;
    return 0;
}

/* 0x810188A4: Query sdstor0: partition info via devctl cmd 1 */
SceInt32 sceFsUtilSdstorGetInfo(const char *devPath, SceSdstorPartInfo *outInfo)
{
    const char *subpath = NULL;
    SceSize     subLen  = 0;
    SceInt32    ret;

    ret = parseSdstorSubpath(devPath, &subpath, &subLen);
    if (ret < 0)
        return ret;
    return sceIoDevctl(s_sdstorPrefix, 1u, (void *)subpath, subLen, outInfo, sizeof(*outInfo));
}

/* 0x81018944: Query sdstor0: partition info with explicit output buffer size check (== 16) */
SceInt32 sceFsUtilSdstorGetInfoSized(const char *devPath, SceSdstorPartInfo *outInfo,
                                     SceSize outSize)
{
    const char *subpath = NULL;
    SceSize     subLen  = 0;
    SceInt32    ret;

    if (outSize != sizeof(*outInfo))
        return SCE_FS_UTIL_ERR_EINVAL;
    ret = parseSdstorSubpath(devPath, &subpath, &subLen);
    if (ret < 0)
        return ret;
    return sceIoDevctl(s_sdstorPrefix, 1u, (void *)subpath, subLen, outInfo, sizeof(*outInfo));
}

/* 0x810189E4: Notify sdstor0: of media/partition change via devctl cmd 2 */
SceInt32 sceFsUtilSdstorNotifyChange(const char *devPath)
{
    const char *subpath = NULL;
    SceSize     subLen  = 0;
    SceInt32    ret;

    ret = parseSdstorSubpath(devPath, &subpath, &subLen);
    if (ret < 0)
        return ret;
    return sceIoDevctl(s_sdstorPrefix, 2u, (void *)subpath, subLen, NULL, 0);
}

/* 0x81018A80: Get DOS MBR partition start LBA (index 0..3) */
SceUInt64 sceFsUtilMbrGetDosStartLba(const void *mbrBuf, SceInt32 index)
{
    const SceMasterBlock *mbr = (const SceMasterBlock *)mbrBuf;
    if (mbr == NULL || (index & ~3) != 0)
        return 0;
    return (SceUInt64)mbr->dosParts[index].startLba;
}

/* 0x81018ABC: Get DOS MBR partition sector count (index 0..3) */
SceUInt64 sceFsUtilMbrGetDosSectorCount(const void *mbrBuf, SceInt32 index)
{
    const SceMasterBlock *mbr = (const SceMasterBlock *)mbrBuf;
    if (mbr == NULL || (index & ~3) != 0)
        return 0;
    return (SceUInt64)mbr->dosParts[index].sectorCount;
}

/* 0x81018AF8: Get Sony MBR partition start LBA (index 0..15) */
SceUInt64 sceFsUtilMbrGetSonyStartLba(const void *mbrBuf, SceInt32 index)
{
    const SceMasterBlock *mbr = (const SceMasterBlock *)mbrBuf;
    if (mbr == NULL || index < 0 || index > 15)
        return 0;
    return (SceUInt64)mbr->parts[index].off;
}

/* 0x81018B28: Get Sony MBR partition sector count (index 0..15) */
SceUInt64 sceFsUtilMbrGetSonySectorCount(const void *mbrBuf, SceInt32 index)
{
    const SceMasterBlock *mbr = (const SceMasterBlock *)mbrBuf;
    if (mbr == NULL || index < 0 || index > 15)
        return 0;
    return (SceUInt64)mbr->parts[index].sz;
}

/* 0x81018B58: Map Sony MBR partition type byte to SceFsUtil filesystem type (index 0..15) */
SceInt32 sceFsUtilMbrGetSonyFsType(const void *mbrBuf, SceInt32 index)
{
    const SceMasterBlock *mbr = (const SceMasterBlock *)mbrBuf;
    SceUInt32 idx;

    if (mbr == NULL || index < 0 || index > 15)
        return 0;
    idx = (SceUInt8)(mbr->parts[index].type - 1u);
    if (idx >= 14u)
        return 0;
    return s_mbrTypeToFsType[idx];
}

/* 0x81018B94: Return default cluster size for a Sony MBR partition code (index 0..15) */
SceUInt32 sceFsUtilMbrGetSonyClusterSize(const void *mbrBuf, SceInt32 index)
{
    const SceMasterBlock *mbr = (const SceMasterBlock *)mbrBuf;
    SceUInt8 code;

    if (mbr == NULL || index < 0 || index > 15)
        return 0;
    code = mbr->parts[index].code;
    if (code == SCE_MBR_PART_CODE_XMC_USER)
        return 0x8000u;
    if (code == SCE_MBR_PART_CODE_GCD_RO)
        return s_gcdClusterTable[0].clusterSize;
    if (code == SCE_MBR_PART_CODE_GCD_RW)
        return s_gcdClusterTable[1].clusterSize;
    return 0;
}

/* 0x81018BF4: Read existing MBR on device, validate Sony Master Block, or rebuild for XMC */
SceInt32 sceFsUtilMbrValidateOrRebuild(const char *devPath, SceUID fd, SceUInt64 reqSizeBytes,
                                       SceUInt32 sectorSize, void *buf, SceSize bufSize)
{
    SceSdstorPartInfo devInfo;
    SceSdstorPartInfo xmcInfo;
    SceMasterBlock   *srcMbr;
    SceMasterBlock   *dstMbr = (SceMasterBlock *)buf;
    SceInt32          ret;
    int               valid = 0;

    ret = sceFsUtilSdstorGetInfo(devPath, &devInfo);
    if (ret != 0)
        return ret;

    srcMbr = (bufSize >= 0x400u) ? (dstMbr + 1) : dstMbr;
    ret = (SceInt32)sceIoPread(fd, srcMbr, sizeof(*srcMbr), 0);
    if (ret < 0)
        return ret;

    /* Validate existing Sony Master Block */
    if (srcMbr->signature == 0xAA55u &&
        sceClibMemcmp(srcMbr->magic, s_sonyMbrMagic, sizeof(s_sonyMbrMagic)) == 0 &&
        srcMbr->version == 3u) {
        int i;
        int zeroOk = 1;
        for (i = 0; i < (int)sizeof(srcMbr->reserved1); i++) {
            if (srcMbr->reserved1[i] != 0) {
                zeroOk = 0;
                break;
            }
        }
        if (zeroOk &&
            (devInfo.alignBytes % sectorSize) == 0 &&
            srcMbr->deviceSize <= devInfo.sectorCount) {
            SceUInt32 alignSec = devInfo.alignBytes / sectorSize;
            valid = 1;
            for (i = 0; i < 16; i++) {
                if (srcMbr->parts[i].sz != 0) {
                    if ((SceUInt64)srcMbr->parts[i].off + (SceUInt64)srcMbr->parts[i].sz >
                            (SceUInt64)devInfo.sectorCount ||
                        ((devInfo.startLba + srcMbr->parts[i].off) % alignSec) != 0) {
                        valid = 0;
                        break;
                    }
                }
            }
        }
    }

    if (valid) {
        if (bufSize >= 0x400u)
            sceClibMemcpy(dstMbr, srcMbr, sizeof(*dstMbr));
        return 0;
    }

    if (bufSize < 0x400u) {
        SceInt32 devType = -1;
        switch (devPath[8]) {
        case 'e': devType = SCE_MBR_DEV_EXT; break;
        case 'g': devType = SCE_MBR_DEV_GCD; break;
        case 'i': devType = SCE_MBR_DEV_INT; break;
        case 'x':
            devType = (sceFsUtilSdstorGetInfo(s_xmcEntirePath, &xmcInfo) == 0)
                          ? SCE_MBR_DEV_XMC : -1;
            break;
        default:
            devType = -1;
            break;
        }

        ret = sceFsUtilMbrSelectTemplate(devType, reqSizeBytes, &devInfo,
                                         &s_xmcLayoutTemplates[0][0],
                                         sizeof(s_xmcLayoutTemplates));
        if (ret >= 0) {
            ret = sceFsUtilMbrBuildSony(&devInfo, s_xmcLayoutTemplates[ret],
                                        dstMbr, sizeof(*dstMbr));
            if (ret == 0)
                ret = sceFsUtilMbrSyncDosEntries(dstMbr);
        }
    }

    return ret;
}

/* 0x81019174: Generate a fresh MBR sector for ext-, gcd-, or xmc- entire devices */
SceInt32 sceFsUtilMbrGenerate(const char *devPath, SceUInt8 dosPartType,
                              void *buf, SceSize bufSize, SceUInt64 reqSizeBytes)
{
    SceSdstorPartInfo devInfo;
    SceSdstorPartInfo xmcInfo;
    SceInt32          ret;

    ret = sceFsUtilSdstorGetInfo(devPath, &devInfo);
    if (ret != 0)
        return ret;

    switch (devPath[8]) {
    case 'e':
        if (reqSizeBytes != 0) {
            SceUInt64 totalSec = (reqSizeBytes >> 9) + (devInfo.alignBytes >> 9);
            if ((SceUInt64)devInfo.sectorCount < totalSec)
                return SCE_FS_UTIL_ERR_ENOSPC;
            devInfo.sectorCount = (SceUInt32)totalSec;
        }
        return sceFsUtilMbrBuildSingleDos(&devInfo, dosPartType, buf, bufSize);

    case 'g':
        ret = sceFsUtilMbrSelectTemplate(SCE_MBR_DEV_GCD, reqSizeBytes, &devInfo,
                                         &s_gcdLayoutTemplates[0][0],
                                         sizeof(s_gcdLayoutTemplates));
        if (ret >= 0) {
            ret = sceFsUtilMbrBuildSony(&devInfo, s_gcdLayoutTemplates[ret], buf, bufSize);
            if (ret == 0)
                ret = sceFsUtilMbrSyncDosEntries((SceMasterBlock *)buf);
        }
        return ret;

    case 'i':
        return SCE_FS_UTIL_ERR_ENOSYS;

    case 'x':
        if (sceFsUtilSdstorGetInfo(s_xmcEntirePath, &xmcInfo) != 0)
            return SCE_FS_UTIL_ERR_EINVAL;
        ret = sceFsUtilMbrSelectTemplate(SCE_MBR_DEV_XMC, reqSizeBytes, &devInfo,
                                         &s_xmcLayoutTemplates[0][0],
                                         sizeof(s_xmcLayoutTemplates));
        if (ret >= 0) {
            ret = sceFsUtilMbrBuildSony(&devInfo, s_xmcLayoutTemplates[ret], buf, bufSize);
            if (ret == 0)
                ret = sceFsUtilMbrSyncDosEntries((SceMasterBlock *)buf);
        }
        return ret;

    default:
        return SCE_FS_UTIL_ERR_EINVAL;
    }
}
