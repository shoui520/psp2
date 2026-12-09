/* SceFsUtil (SDK 2.00) - Internal structures and module declarations */
#ifndef SCE_FS_UTIL_INTERNAL_H
#define SCE_FS_UTIL_INTERNAL_H

#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_fs_util.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Standard SCE error codes used by SceFsUtil */
#define SCE_FS_UTIL_ERR_ENOMEM     ((SceInt32)0x8001000C) /* -2147418100 */
#define SCE_FS_UTIL_ERR_EINVAL     ((SceInt32)0x80010016) /* -2147418090 */
#define SCE_FS_UTIL_ERR_ENOSPC     ((SceInt32)0x8001001C) /* -2147418084 */
#define SCE_FS_UTIL_ERR_EPERM      ((SceInt32)0x80010030) /* -2147418064 */
#define SCE_FS_UTIL_ERR_ENOSYS     ((SceInt32)0x80010086) /* -2147417978 */

/* Format state machine stages stored in param->status */
#define SCE_FS_UTIL_STATE_DONE        0
#define SCE_FS_UTIL_STATE_INIT        1
#define SCE_FS_UTIL_STATE_ZERO        2
#define SCE_FS_UTIL_STATE_BUILD_META  3
#define SCE_FS_UTIL_STATE_WRITE_META  4
#define SCE_FS_UTIL_STATE_WRITE_VBR   5
#define SCE_FS_UTIL_STATE_CLOSING     6
#define SCE_FS_UTIL_STATE_ERROR       7
#define SCE_FS_UTIL_STATE_MBR         8

/* Supported filesystem types in param->fsType */
#define SCE_FS_UTIL_TYPE_AUTO         0
#define SCE_FS_UTIL_TYPE_FAT12        1
#define SCE_FS_UTIL_TYPE_FAT16        2
#define SCE_FS_UTIL_TYPE_FAT32        3
#define SCE_FS_UTIL_TYPE_EXFAT        4

/* exFAT up-case table constants */
#define SCE_FS_UTIL_EXFAT_UPCASE_SIZE       5836u
#define SCE_FS_UTIL_EXFAT_UPCASE_SECTOR_BUF 0x1800u

/* Sony Master Block (MBR) device type constants */
#define SCE_MBR_DEV_INT               0
#define SCE_MBR_DEV_EXT               1
#define SCE_MBR_DEV_GCD               2
#define SCE_MBR_DEV_XMC               3

/* Sony MBR partition codes */
#define SCE_MBR_PART_CODE_XMC_USER    8
#define SCE_MBR_PART_CODE_GCD_RO      9
#define SCE_MBR_PART_CODE_GCD_RW      10
#define SCE_MBR_PART_CODE_ACTIVE      13

/* Sony MBR / DOS partition type IDs */
#define SCE_MBR_PART_TYPE_FAT12       0x01
#define SCE_MBR_PART_TYPE_FAT16_SMALL 0x04
#define SCE_MBR_PART_TYPE_FAT16       0x06
#define SCE_MBR_PART_TYPE_EXFAT       0x07
#define SCE_MBR_PART_TYPE_FAT32       0x0B
#define SCE_MBR_PART_TYPE_FAT32_LBA   0x0C
#define SCE_MBR_PART_TYPE_FAT16_LBA   0x0E
#define SCE_MBR_PART_TYPE_RAW_DATA    0xDA

/* sdstor0: devctl info returned by command 1 (16 bytes) */
typedef struct SceSdstorPartInfo {
    SceUInt32 startLba;
    SceUInt32 sectorCount;
    SceUInt32 alignBytes;
    SceUInt32 flags;
} SceSdstorPartInfo;

/* Packed 17-byte Sony partition table entry (16 entries at MBR offset 0x50) */
typedef struct __attribute__((packed)) SceMbrPartEntry {
    SceUInt32 off;
    SceUInt32 sz;
    SceUInt8  code;
    SceUInt8  type;
    SceUInt8  active;
    SceUInt32 flags;
    SceUInt16 unk;
} SceMbrPartEntry;

/* Packed 16-byte DOS MBR partition entry (4 entries at MBR offset 0x1BE) */
typedef struct __attribute__((packed)) SceDosPartEntry {
    SceUInt8  bootIndicator;
    SceUInt8  startChs[3];
    SceUInt8  partType;
    SceUInt8  endChs[3];
    SceUInt32 startLba;
    SceUInt32 sectorCount;
} SceDosPartEntry;

/* 512-byte Sony Master Block + DOS MBR sector */
typedef struct __attribute__((packed)) SceMasterBlock {
    char             magic[32];      /* 0x000: "Sony Computer Entertainment Inc." */
    SceUInt32        version;        /* 0x020: 3 */
    SceUInt32        deviceSize;     /* 0x024: total sectors */
    SceUInt8         reserved0[40];  /* 0x028..0x04F */
    SceMbrPartEntry  parts[16];      /* 0x050..0x15F (16 * 17 = 272 bytes) */
    SceUInt8         reserved1[94];  /* 0x160..0x1BD (must be zero) */
    SceDosPartEntry  dosParts[4];    /* 0x1BE..0x1FD (4 * 16 = 64 bytes) */
    SceUInt16        signature;      /* 0x1FE: 0xAA55 */
} SceMasterBlock;

/* Packed 32-byte exFAT Allocation Bitmap directory entry */
typedef struct __attribute__((packed)) ExfatBitmapDirEntry {
    SceUInt8  entryType;        /* 0x81 */
    SceUInt8  bitmapFlags;      /* 0 = first FAT, 1 = second FAT */
    SceUInt8  reserved[18];
    SceUInt32 firstCluster;
    SceUInt64 dataLength;
} ExfatBitmapDirEntry;

/* Packed 32-byte exFAT Up-Case Table directory entry */
typedef struct __attribute__((packed)) ExfatUpcaseDirEntry {
    SceUInt8  entryType;        /* 0x82 */
    SceUInt8  reserved0[3];
    SceUInt32 tableChecksum;
    SceUInt8  reserved1[12];
    SceUInt32 firstCluster;
    SceUInt64 dataLength;
} ExfatUpcaseDirEntry;

/* Packed 32-byte exFAT Volume Label directory entry */
typedef struct __attribute__((packed)) ExfatVolLabelDirEntry {
    SceUInt8  entryType;        /* 0x83 */
    SceUInt8  charCount;
    SceUInt16 label[11];
    SceUInt8  reserved[8];
} ExfatVolLabelDirEntry;

/* Packed 512-byte FAT12/16/32 Volume Boot Record */
typedef struct __attribute__((packed)) FatBootSector {
    SceUInt8  jmpBoot[3];       /* 0x00: EB FE 90 */
    char      oemName[8];       /* 0x03: "SCEI    " */
    SceUInt16 bytesPerSec;      /* 0x0B */
    SceUInt8  secPerClus;       /* 0x0D */
    SceUInt16 rsvdSecCnt;       /* 0x0E */
    SceUInt8  numFats;          /* 0x10 */
    SceUInt16 rootEntCnt;       /* 0x11 */
    SceUInt16 totSec16;         /* 0x13 */
    SceUInt8  media;            /* 0x15: 0xF8 */
    SceUInt16 fatSz16;          /* 0x16 */
    SceUInt16 secPerTrk;        /* 0x18: 63 */
    SceUInt16 numHeads;         /* 0x1A: 255 */
    SceUInt32 hiddSec;          /* 0x1C */
    SceUInt32 totSec32;         /* 0x20 */
    union {
        struct __attribute__((packed)) {
            SceUInt8  drvNum;       /* 0x24: 0x80 */
            SceUInt8  reserved1;    /* 0x25 */
            SceUInt8  bootSig;      /* 0x26: 0x29 */
            SceUInt32 volId;        /* 0x27 */
            char      volLab[11];   /* 0x2B */
            char      filSysType[8];/* 0x36 */
        } fat16;
        struct __attribute__((packed)) {
            SceUInt32 fatSz32;      /* 0x24 */
            SceUInt16 extFlags;     /* 0x28 */
            SceUInt16 fsVer;        /* 0x2A */
            SceUInt32 rootClus;     /* 0x2C */
            SceUInt16 fsInfo;       /* 0x30: 1 */
            SceUInt16 bkBootSec;    /* 0x32: 6 */
            SceUInt8  reserved[12]; /* 0x34 */
            SceUInt8  drvNum;       /* 0x40: 0x80 */
            SceUInt8  reserved1;    /* 0x41 */
            SceUInt8  bootSig;      /* 0x42: 0x29 */
            SceUInt32 volId;        /* 0x43 */
            char      volLab[11];   /* 0x47 */
            char      filSysType[8];/* 0x52 */
        } fat32;
    } ext;
    SceUInt8  pad[420];         /* 0x5A..0x1FD */
    SceUInt8  sig55;            /* 0x1FE: 0x55 */
    SceUInt8  sigAA;            /* 0x1FF: 0xAA */
} FatBootSector;

/* Packed 512-byte FAT32 FSInfo sector */
typedef struct __attribute__((packed)) Fat32FsInfoSector {
    SceUInt32 leadSig;          /* 0x000: 0x41615252 ("RRaA") */
    SceUInt8  reserved1[480];   /* 0x004..0x1E3 */
    SceUInt32 strucSig;         /* 0x1E4: 0x61417272 ("rrAa") */
    SceUInt32 freeCount;        /* 0x1E8 */
    SceUInt32 nxtFree;          /* 0x1EC: 0xFFFFFFFF */
    SceUInt8  reserved2[12];    /* 0x1F0..0x1FB */
    SceUInt16 trailZero;        /* 0x1FC: 0x0000 */
    SceUInt8  sig55;            /* 0x1FE: 0x55 */
    SceUInt8  sigAA;            /* 0x1FF: 0xAA */
} Fat32FsInfoSector;

/* Packed 512-byte exFAT Volume Boot Record */
typedef struct __attribute__((packed)) ExfatBootSector {
    SceUInt8  jmpBoot[3];           /* 0x00: EB 76 90 */
    char      fsName[8];            /* 0x03: "EXFAT   " */
    SceUInt8  mustBeZero[53];       /* 0x0B..0x3F */
    SceUInt64 partitionOffset;      /* 0x40 */
    SceUInt64 volumeLength;         /* 0x48 */
    SceUInt32 fatOffset;            /* 0x50 */
    SceUInt32 fatLength;            /* 0x54 */
    SceUInt32 clusterHeapOffset;    /* 0x58 */
    SceUInt32 clusterCount;         /* 0x5C */
    SceUInt32 firstClusterOfRoot;   /* 0x60 */
    SceUInt32 volumeSerialNumber;   /* 0x64 */
    SceUInt16 fsRevision;           /* 0x68: 0x0100 */
    SceUInt16 volumeFlags;          /* 0x6A: 0 */
    SceUInt8  bytesPerSectorShift;  /* 0x6C: 9 */
    SceUInt8  sectorsPerClusterShift;/* 0x6D */
    SceUInt8  numberOfFats;         /* 0x6E */
    SceUInt8  driveSelect;          /* 0x6F: 0x80 */
    SceUInt8  percentInUse;         /* 0x70: 0xFF */
    SceUInt8  reserved[7];          /* 0x71..0x77 */
    SceUInt8  bootCode[390];        /* 0x78..0x1FD (filled with 0xF4 HLT) */
    SceUInt8  sig55;                /* 0x1FE: 0x55 */
    SceUInt8  sigAA;                /* 0x1FF: 0xAA */
} ExfatBootSector;

/* Internal 0xA0-byte formatting context used across SceFsUtil */
typedef struct FsFormatCtx {
    SceFsUtilFormatParam *param;        /* +0x00 */
    int (*progressCb)(SceFsUtilFormatParam *); /* +0x04 */
    SceUInt32             reserved08;   /* +0x08 */
    SceUID                fd;           /* +0x0C */
    SceUInt64             deviceBaseLba;/* +0x10 */
    SceUInt32             alignBytes;   /* +0x18 */
    SceUInt32             part1StartLba;/* +0x1C */
    SceUInt64             part1SecCount;/* +0x20 */
    SceUInt32             part1SecPerFat;/* +0x28 */
    SceUInt32             part1ClusCount;/* +0x2C */
    SceUInt32             part1RootClus;/* +0x30 */
    SceUInt16             sectorSize;   /* +0x34 */
    SceUInt16             part1Rsvd16;  /* +0x36 */
    SceUInt16             part1RootEnt; /* +0x38 */
    SceUInt8              part1NumFats; /* +0x3A */
    SceUInt8              part1FsType;  /* +0x3B */
    SceUInt32             part1RsvdSec; /* +0x3C */
    SceUInt32             part1UpcaseSz;/* +0x40 */
    SceUInt32             part1Bitmap1; /* +0x44 */
    SceUInt32             part1Bitmap2; /* +0x48 */
    SceUInt32             part1UpcaseCl;/* +0x4C */
    SceUInt32             part1NextFree;/* +0x50 */
    SceUInt32             pad54;        /* +0x54 */
    SceUInt64             part2StartLba;/* +0x58 */
    SceUInt64             part2SecCount;/* +0x60 */
    SceUInt32             part2RsvdSec; /* +0x68 */
    SceUInt32             part2SecPerFat;/* +0x6C */
    SceUInt32             pad70;        /* +0x70 */
    SceUInt32             part2ClusCount;/* +0x74 */
    SceUInt32             part2ClusSize;/* +0x78 */
    SceUInt32             part2UpcaseSz;/* +0x7C */
    SceUInt32             part2Bitmap1; /* +0x80 */
    SceUInt32             part2Bitmap2; /* +0x84 */
    SceUInt32             part2UpcaseCl;/* +0x88 */
    SceUInt32             part2RootClus;/* +0x8C */
    SceUInt32             part2NextFree;/* +0x90 */
    SceUInt32             pad94;        /* +0x94 */
    SceUInt16             part2RootEnt; /* +0x98 */
    SceUInt8              part2NumFats; /* +0x9A */
    SceUInt8              part2FsType;  /* +0x9B */
    SceUInt32             pad9C;        /* +0x9C */
} FsFormatCtx;

/* exfat_upcase.c */
extern const SceUInt8 g_sceFsUtilExfatUpcaseTable[SCE_FS_UTIL_EXFAT_UPCASE_SIZE];

/* mbr.c - Sony Master Block & sdstor0: partition helpers (0x81016cd0..0x810192b2) */
SceInt32  sceFsUtilMbrSelectTemplate(SceInt32 devType, SceUInt64 reqSizeBytes,
                                     const SceSdstorPartInfo *devInfo,
                                     const SceMbrPartEntry *templates, SceSize tableBytes);
SceInt32  sceFsUtilMbrSyncDosEntries(SceMasterBlock *mbr);
SceInt32  sceFsUtilMbrBuildSingleDos(const SceSdstorPartInfo *devInfo, SceUInt8 partType,
                                     void *dst, SceSize len);
SceInt32  sceFsUtilMbrBuildSony(const SceSdstorPartInfo *devInfo,
                                const SceMbrPartEntry *layout, void *dst, SceSize len);
SceInt32  sceFsUtilSdstorGetInfo(const char *devPath, SceSdstorPartInfo *outInfo);
SceInt32  sceFsUtilSdstorGetInfoSized(const char *devPath, SceSdstorPartInfo *outInfo,
                                      SceSize outSize);
SceInt32  sceFsUtilSdstorNotifyChange(const char *devPath);
SceUInt64 sceFsUtilMbrGetDosStartLba(const void *mbrBuf, SceInt32 index);
SceUInt64 sceFsUtilMbrGetDosSectorCount(const void *mbrBuf, SceInt32 index);
SceUInt64 sceFsUtilMbrGetSonyStartLba(const void *mbrBuf, SceInt32 index);
SceUInt64 sceFsUtilMbrGetSonySectorCount(const void *mbrBuf, SceInt32 index);
SceInt32  sceFsUtilMbrGetSonyFsType(const void *mbrBuf, SceInt32 index);
SceUInt32 sceFsUtilMbrGetSonyClusterSize(const void *mbrBuf, SceInt32 index);
SceInt32  sceFsUtilMbrValidateOrRebuild(const char *devPath, SceUID fd, SceUInt64 reqSizeBytes,
                                        SceUInt32 sectorSize, void *buf, SceSize bufSize);
SceInt32  sceFsUtilMbrGenerate(const char *devPath, SceUInt8 dosPartType,
                               void *buf, SceSize bufSize, SceUInt64 reqSizeBytes);

#ifdef __cplusplus
}
#endif

#endif /* SCE_FS_UTIL_INTERNAL_H */
