/*
 * SceCompatDiagTest (os0:kd/compat_diag.skprx, FW 1.000.000)
 *
 * Self-contained kernel declarations, MMIO register layouts, debug font API,
 * and compat_sm helper interfaces for the ePSP (Kermit PspEmu) factory
 * diagnostic test module.
 */

#ifndef NGP_KERMIT_COMPAT_DIAG_H
#define NGP_KERMIT_COMPAT_DIAG_H

#include <stddef.h>
#include <stdint.h>

typedef int32_t  SceInt32;
typedef uint32_t SceUInt32;
typedef uint64_t SceUInt64;
typedef uint32_t SceSize;
typedef int32_t  SceUID;

/* Module return codes */
#define SCE_KERNEL_START_SUCCESS      0
#define SCE_KERNEL_START_NO_RESIDENT  2

/* Memory block types and allocation flags */
#define SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW_CONTIG 0x40408006U
#define SCE_KERNEL_MEMBLOCK_TYPE_DEVICE_RW_NC     0x20100806U
#define SCE_KERNEL_MEMBLOCK_TYPE_DEVICE_RW_SO     0x20100206U

#define SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_PADDR  0x00000002U

/* Physical MMIO addresses on Kermit SoC */
#define SCE_COMPAT_LCDDMA_PADDR       0xE5071000U
#define SCE_COMPAT_MAILBOX_PADDR      0xE5070000U
#define SCE_COMPAT_SHARED_SRAM_PADDR  0xE8100000U

/* ePSP DRAM window offsets inside the 64 MiB sceCompatMain block */
#define SCE_COMPAT_MAIN_SIZE          0x04000000U
#define SCE_COMPAT_FB_SIZE            0x01000000U
#define SCE_COMPAT_PCBC_OFFSET        0x00600000U
#define SCE_COMPAT_PCBC_MAX_SIZE      0x00A00000U
#define SCE_COMPAT_HANDSHAKE_OFFSET   0x02178000U
#define SCE_COMPAT_FLASH0_OFFSET      0x02F00000U
#define SCE_COMPAT_APP_SIZE_OFFSET    0x03000000U
#define SCE_COMPAT_APP_DATA_OFFSET    0x03000040U

/* Display geometry */
#define SCE_COMPAT_DISPLAY_WIDTH      480
#define SCE_COMPAT_DISPLAY_HEIGHT     272
#define SCE_COMPAT_DISPLAY_PITCH      512
#define SCE_COMPAT_DISPLAY_STRIDE     2048

/* Controller masks */
#define SCE_CTRL_SELECT               0x00000001U
#define SCE_CTRL_RIGHT                0x00000020U
#define SCE_CTRL_LEFT                 0x00000080U
#define SCE_CTRL_CIRCLE               0x00002000U

/* IDStorage factory diagnostic leaf */
#define SCE_COMPAT_IDSTORAGE_LEAF     0x0102U
#define SCE_COMPAT_IDSTORAGE_SIZE     0x0200U

/* IRQ definitions */
#define SCE_COMPAT_IRQ_BASE           0x40U
#define SCE_COMPAT_IRQ_COUNT          16U
#define SCE_COMPAT_IRQ_SKIP_1         0x41U
#define SCE_COMPAT_IRQ_SKIP_14        0x4EU
#define SCE_COMPAT_IRQ_PRIORITY       0xA0U

/* SceDbgFont error codes */
#define SCE_DBGFONT_ERROR_NOT_INITIALIZED   ((int)0x80570000U)
#define SCE_DBGFONT_ERROR_ALREADY_INIT      ((int)0x80570001U)
#define SCE_DBGFONT_ERROR_INVALID_MODE      ((int)0x80570002U)
#define SCE_DBGFONT_ERROR_INVALID_FORMAT    ((int)0x80570003U)
#define SCE_DBGFONT_ERROR_INVALID_FB        ((int)0x80570004U)
#define SCE_DBGFONT_ERROR_QUEUE_FULL        ((int)0x80570005U)
#define SCE_DBGFONT_ERROR_INVALID_ARG       ((int)0x80570006U)
#define SCE_DBGFONT_ERROR_INVALID_DIM       ((int)0x80570007U)

#define SCE_DBGFONT_MODE_8X8          0
#define SCE_DBGFONT_MODE_16X16        1
#define SCE_DBGFONT_MAX_GLYPHS        4096

/* Kernel structures */
typedef struct SceKernelAllocMemBlockOpt {
	SceSize   size;
	SceUInt32 attr;
	SceUInt32 paddrOffset;
	SceUInt32 paddr;
	SceSize   alignment;
	SceUInt32 extraLow;
	SceUInt32 extraHigh;
	SceUInt32 mirror_blockid;
	SceUID    pid;
	SceUInt32 paddr_list;
	SceUInt32 reserved0;
	SceUInt32 reserved1;
} SceKernelAllocMemBlockOpt;

typedef struct SceDisplayFrameBuf {
	SceSize   size;
	void     *base;
	SceUInt32 pitch;
	SceUInt32 pixelformat;
	SceUInt32 width;
	SceUInt32 height;
	SceUInt32 reserved;
} SceDisplayFrameBuf;

typedef struct SceCtrlData {
	SceUInt64 timeStamp;
	SceUInt32 buttons;
	uint8_t   lx;
	uint8_t   ly;
	uint8_t   rx;
	uint8_t   ry;
	uint8_t   reserved[16];
} SceCtrlData;

typedef struct SceKernelIntrOptParam {
	SceSize   size;
	SceUInt32 num;
	void     *opt;
	SceUInt32 flags;
	SceUInt32 sensitivity;
} SceKernelIntrOptParam;

typedef struct SceCompatIrqEntry {
	SceUInt32   irq;
	const char *name;
	SceUInt32   priority;
} SceCompatIrqEntry;

/* Hardware MMIO register maps */
typedef struct SceCompatMailboxRegs {
	volatile uint32_t send[32];  /* +0x00: ARM -> ePSP interrupt/status */
	volatile uint32_t ack[32];   /* +0x80: ePSP -> ARM interrupt ack */
} SceCompatMailboxRegs;

typedef struct SceCompatLcdDmaRegs {
	volatile uint32_t reserved_00;   /* +0x00 */
	volatile uint32_t kick;          /* +0x04 */
	volatile uint32_t reserved_08[7];/* +0x08..+0x20 */
	volatile uint32_t intrMask;      /* +0x24: 0x00FF0000 */
	volatile uint32_t intrStatus;    /* +0x28: 0 */
	volatile uint32_t reserved_2c;   /* +0x2C */
	volatile uint32_t busyStatus;    /* +0x30: bits [1:0] */
	volatile uint32_t width;         /* +0x34: 480 */
	volatile uint32_t srcOffsetX;    /* +0x38: 0 */
	volatile uint32_t height;        /* +0x3C: 272 */
	volatile uint32_t srcOffsetY;    /* +0x40: 0 */
	volatile uint32_t reserved_44[2];/* +0x44..+0x48 */
	volatile uint32_t fbPaddr;       /* +0x4C: framebuffer physical addr */
	volatile uint32_t fbPitchBytes;  /* +0x50: 2048 (512 * 4) */
	volatile uint32_t reserved_54[9];/* +0x54..+0x74 */
	volatile uint32_t dstOffsetX;    /* +0x78: 0 */
	volatile uint32_t reserved_7c[2];/* +0x7C..+0x80 */
	volatile uint32_t dstOffsetY;    /* +0x84: 0 */
	volatile uint32_t reserved_88[3];/* +0x88..+0x90 */
	volatile uint32_t pixelFormat;   /* +0x94: 2 */
	volatile uint32_t enable;        /* +0x98: 1 */
	volatile uint32_t reserved_9c[9];/* +0x9C..+0xBC */
	volatile uint32_t dmaControl;    /* +0xC0: 0x01000000 */
} SceCompatLcdDmaRegs;

typedef struct SceCompatSharedSram {
	uint8_t           pad_000[0x118];
	volatile uint32_t seqBegin;      /* +0x118 */
	uint32_t          pad_11c;       /* +0x11C */
	volatile uint32_t timeStampLo;   /* +0x120 */
	volatile uint32_t buttons;       /* +0x124 */
	volatile uint16_t analogXY;      /* +0x128: (ly << 8) | lx */
	uint8_t           pad_12a[0x16]; /* +0x12A..+0x13F */
	volatile uint32_t seqEnd;        /* +0x140 */
} SceCompatSharedSram;

/* SceSblSmComm auth context (0x130 bytes) */
typedef struct SceSblSmSelfAuthInfo {
	uint32_t reserved_00;
	uint32_t flags;                  /* +0x04: low nibble set to 2 */
	uint32_t programAuthorityIdLo;   /* +0x08: 1 */
	uint32_t programAuthorityIdHi;   /* +0x0C: 0x28080000 */
	uint32_t reserved_10[2];
	uint32_t capability0;            /* +0x18: 0x80 */
	uint32_t capability1;            /* +0x1C: 0x00F000C0 */
	uint32_t capability2;            /* +0x20: 0 */
	uint32_t capability3;            /* +0x24: 0xFFFFFFFF */
	uint32_t reserved_28[4];
	uint32_t attribute0;             /* +0x38: 0x03800980 */
	uint32_t attribute1;             /* +0x3C: 0x00C30000 */
	uint32_t attribute2;             /* +0x40: 0x09800000 */
	uint32_t attribute3;             /* +0x44: 0x80 */
	uint32_t reserved_48[2];
	uint32_t attribute6;             /* +0x50: 0 */
	uint32_t attribute7;             /* +0x54: 0xFFFFFFFF */
	uint32_t reserved_58[52];        /* +0x58..+0x127 */
	int32_t  mediaType;              /* +0x128 */
	uint32_t reserved_12c;           /* +0x12C */
} SceSblSmSelfAuthInfo;

typedef struct SceSblSmCommStopContext {
	uint32_t status;
	uint32_t reserved;
} SceSblSmCommStopContext;

/* SceDbgFont types */
typedef struct SceDbgFontConfig {
	int mode;
} SceDbgFontConfig;

typedef struct SceDbgFontFbInfo {
	void *base;
	int   pitch;
	int   format;
	int   width;
	int   height;
} SceDbgFontFbInfo;

/* Internal helpers */
int compatSmInit(int arg);
int compatSmStart(void);

int sceDbgFontInit(const SceDbgFontConfig *cfg);
int sceDbgFontExit(void);
int sceDbgFontPrint(int x, int y, uint32_t color, const char *str);
int sceDbgFontFlush(const SceDbgFontFbInfo *fb);

/* Embedded ePSP payload symbols (generated at build time from MIPS light.prx & optional flash0) */
extern const unsigned char g_compatFlash0Start[];
extern const unsigned char g_compatFlash0End[];
extern const unsigned char g_compatLightPrxStart[];
extern const unsigned char g_compatLightPrxEnd[];

/* 43 imported kernel functions across 14 libraries */
void *memset(void *dst, int c, size_t n);
void *memcpy(void *dst, const void *src, size_t n);
int   snprintf(char *buf, size_t size, const char *fmt, ...);

int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *pParam, int sync);
int sceDisplayWaitVblankStart(void);

int sceCtrlPeekBufferPositive(int port, SceCtrlData *padData, int count);

SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type, SceSize size,
                                       const SceKernelAllocMemBlockOpt *opt);
int    sceKernelGetMemBlockBase(SceUID uid, void **base);
int    sceKernelFreeMemBlock(SceUID uid);
int    sceKernelVAtoPA(const void *va, uint32_t *pa);

SceUID sceKernelCreateThread(const char *name, int (*entry)(SceSize, void *), int initPriority,
                             SceSize stackSize, SceUInt32 attr, int cpuAffinityMask,
                             const void *option);
int    sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
int    sceKernelDelayThread(SceUInt32 delay);
SceUID sceKernelCreateMutex(const char *name, SceUInt32 attr, int initCount, const void *option);
int    sceKernelDeleteMutex(SceUID mutexId);
int    sceKernelLockMutex(SceUID mutexId, int lockCount, SceUInt32 *timeout);
int    sceKernelUnlockMutex(SceUID mutexId, int unlockCount);

int SceGrabForDriver_072B8D93(int enable);
int SceGrabForDriver_379130B2(void);
int SceGrabForDriver_E9C25A28(int window, uint32_t paddrFlags);
int SceGrabForDriver_F13C63DD(void);

int SceSblSmCommForKernel_992bb9db(int priority, const char *path, int cmd, int arg3, int arg4,
                                   int arg5, const SceSblSmSelfAuthInfo *authInfo, int *smId);
int sceSblSmCommCallFunc(int smId, int serviceId, int *smRet, void *data, SceSize size);
int sceSblSmCommStopSm(int smId, SceSblSmCommStopContext *ctx);

int  sceKernelCpuSuspendIntr(void);
void sceKernelCpuResumeIntr(int prevState);
void SceCpuForDriver_E813EBB2(void);

int sceKernelRegisterIntrHandler(int irq, const char *name, int interruptType,
                                 int (*handler)(int, void *), void *userCtx, int priority,
                                 int targetCpu, const SceKernelIntrOptParam *opt);
int sceKernelEnableIntr(int irq);
int sceKernelDisableIntr(int irq);

int SceKernelSuspendForDriver_4DF40893(int type);
int SceKernelSuspendForDriver_2BB92967(int type);
int sceKernelPowerTick(int type);

int sceSblACMgrGetMediaType(const char *path, int32_t *mediaType);

int sceSblFwLoaderSetPath(const char *path, int flags);
int sceSblFwLoaderLoad(int type, void *buf, SceSize maxSize, SceSize *outSize);
int sceSblFwLoaderClose(void);

int scePowerSetCompatClockFrequency(int freq);
int scePowerCancelRequest(void);
int scePowerRequestStandby(void);

int sceIdStorageLookup(uint16_t key, uint32_t offset, void *buf, uint32_t len);
int sceIdStorageUpdate(uint16_t key, uint32_t offset, const void *buf, uint32_t len);
int sceIdStorageFlush(void);

#endif /* NGP_KERMIT_COMPAT_DIAG_H */
