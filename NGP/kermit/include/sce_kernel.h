#ifndef NGP_KERMIT_SCE_KERNEL_H
#define NGP_KERMIT_SCE_KERNEL_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Memory block types */
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE       0x0C208060
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_RW               0x0C20D060
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW  0x0C80D060
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW 0x0D808060
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW         0x09408060
typedef SceUInt32 SceKernelMemBlockType;

/* File open / seek flags */
#define SCE_O_RDONLY   0x0001
#define SCE_O_WRONLY   0x0002
#define SCE_O_RDWR     0x0003
#define SCE_O_NBLOCK   0x0004
#define SCE_O_APPEND   0x0100
#define SCE_O_CREAT    0x0200
#define SCE_O_TRUNC    0x0400
#define SCE_O_EXCL     0x0800

#define SCE_SEEK_SET   0
#define SCE_SEEK_CUR   1
#define SCE_SEEK_END   2

#define SCE_STM_FDIR   0x1000
#define SCE_STM_FREG   0x2000

/* VSH mount IDs */
#define SCE_VSH_MOUNT_UX0  0x800

/* Event flag wait modes */
#define SCE_KERNEL_EVF_WAITMODE_AND        0x00000000
#define SCE_KERNEL_EVF_WAITMODE_OR         0x00000001
#define SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL  0x00000002
#define SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT  0x00000004

typedef struct SceDateTime {
	SceUInt16 year;
	SceUInt16 month;
	SceUInt16 day;
	SceUInt16 hour;
	SceUInt16 minute;
	SceUInt16 second;
	SceUInt32 microsecond;
} SceDateTime;

typedef struct SceRtcTick {
	SceUInt64 tick;
} SceRtcTick;

typedef struct SceIoStat {
	SceMode     st_mode;
	SceUInt32   st_attr;
	SceOff      st_size;
	SceDateTime st_ctime;
	SceDateTime st_atime;
	SceDateTime st_mtime;
	SceUInt32   st_private[6];
} SceIoStat;

typedef struct SceIoDirent {
	SceIoStat d_stat;
	char      d_name[256];
	void     *d_private;
	int       d_dummy;
} SceIoDirent;

typedef struct SceKernelLwMutexWork {
	SceInt64 data[4];
} SceKernelLwMutexWork;

typedef struct SceKernelLwCondWork {
	SceInt64 data[4];
} SceKernelLwCondWork;

typedef struct SceKernelMemBlockOpt {
	SceSize   size;
	SceUInt32 attr;
	SceSize   alignment;
	SceUID    uidBaseBlock;
	const char *strBaseBlockName;
} SceKernelMemBlockOpt;

typedef struct SceKernelThreadOptParam {
	SceSize size;
	SceUID  attr;
} SceKernelThreadOptParam;

typedef struct SceKernelOpenPsId {
	SceUInt8 id[16];
} SceKernelOpenPsId;

typedef int (*SceKernelThreadEntry)(SceSize args, void *argp);
typedef int (*SceKernelCallbackFunction)(int notifyId, int notifyCount, int notifyArg, void *common);

/* SceSysmem */
SceUID sceKernelAllocMemBlock(const char *name, int type, SceSize size, SceKernelMemBlockOpt *opt);
int    sceKernelFreeMemBlock(SceUID uid);
int    sceKernelGetMemBlockBase(SceUID uid, void **basep);

/* SceThreadmgr / SceLibKernel */
SceUID sceKernelCreateThread(const char *name, SceKernelThreadEntry entry, int initPriority,
                             SceSize stackSize, SceUInt attr, int cpuAffinityMask,
                             const SceKernelThreadOptParam *opt);
int    sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
int    sceKernelWaitThreadEnd(SceUID thid, int *stat, SceUInt *timeout);
int    sceKernelWaitThreadEndCB(SceUID thid, int *stat, SceUInt *timeout);
int    sceKernelDeleteThread(SceUID thid);
int    sceKernelExitThread(int status);
int    sceKernelExitDeleteThread(int status);
SceUID sceKernelGetThreadId(void);
SceUID sceKernelGetProcessId(void);
int    sceKernelChangeThreadPriority2(SceUID thid, int priority);
int    sceKernelDelayThread(SceUInt delay);
int    sceKernelDelayThreadCB(SceUInt delay);

SceUID sceKernelCreateSema(const char *name, SceUInt attr, int initVal, int maxVal, void *opt);
int    sceKernelDeleteSema(SceUID semaid);
int    sceKernelSignalSema(SceUID semaid, int signalCount);
int    sceKernelWaitSema(SceUID semaid, int needCount, SceUInt *timeout);
int    sceKernelPollSema(SceUID semaid, int needCount);

SceUID sceKernelCreateMutex(const char *name, SceUInt attr, int initCount, void *opt);
int    sceKernelDeleteMutex(SceUID mutexid);
int    sceKernelLockMutex(SceUID mutexid, int lockCount, SceUInt *timeout);
int    sceKernelTryLockMutex(SceUID mutexid, int lockCount);
int    sceKernelUnlockMutex(SceUID mutexid, int unlockCount);

int    sceKernelCreateLwMutex(SceKernelLwMutexWork *work, const char *name, SceUInt attr, int initCount, void *opt);
int    sceKernelDeleteLwMutex(SceKernelLwMutexWork *work);
int    sceKernelLockLwMutex(SceKernelLwMutexWork *work, int lockCount, SceUInt *timeout);
int    sceKernelUnlockLwMutex(SceKernelLwMutexWork *work, int unlockCount);
int    sceKernelUnlockLwMutex2(SceKernelLwMutexWork *work, int unlockCount);

int    sceKernelCreateLwCond(SceKernelLwCondWork *work, const char *name, SceUInt attr,
                             SceKernelLwMutexWork *lwMutex, void *opt);
int    sceKernelDeleteLwCond(SceKernelLwCondWork *work);
int    sceKernelWaitLwCond(SceKernelLwCondWork *work, SceUInt *timeout);
int    sceKernelSignalLwCondAll(SceKernelLwCondWork *work);

SceUID sceKernelCreateEventFlag(const char *name, SceUInt attr, SceUInt initPattern, void *opt);
int    sceKernelDeleteEventFlag(SceUID evid);
int    sceKernelSetEventFlag(SceUID evid, SceUInt bitPattern);
int    sceKernelClearEventFlag(SceUID evid, SceUInt bitPattern);
int    sceKernelWaitEventFlag(SceUID evid, SceUInt bitPattern, SceUInt waitMode, SceUInt *resultPat, SceUInt *timeout);
int    sceKernelWaitEventFlagCB(SceUID evid, SceUInt bitPattern, SceUInt waitMode, SceUInt *resultPat, SceUInt *timeout);
int    sceKernelPollEventFlag(SceUID evid, SceUInt bitPattern, SceUInt waitMode, SceUInt *resultPat);

SceUID sceKernelCreateCallback(const char *name, SceUInt attr, SceKernelCallbackFunction func, void *common);
int    sceKernelDeleteCallback(SceUID cbid);
int    sceKernelNotifyCallback(SceUID cbid, int arg);
int    sceKernelCheckCallback(void);

SceUInt32 sceKernelGetProcessTimeLow(void);
SceUInt64 sceKernelGetProcessTimeWide(void);
int       sceKernelGetSystemTime(SceUInt64 *time);
int       sceKernelGetOpenPsId(SceKernelOpenPsId *id);
int       sceKernelExitProcess(int res);
int       sceKernelLoadStartModule(const char *path, SceSize args, void *argp, int flags, void *opt, int *status);
int       sceKernelStopUnloadModule(SceUID modid, SceSize args, void *argp, int flags, void *opt, int *status);

/* SceProcessmgr */
int sceKernelPowerTick(int type);
int sceKernelPowerLock(int type);
int sceKernelPowerUnlock(int type);

/* SceIofilemgr / SceLibKernel I/O */
SceUID sceIoOpen(const char *file, int flags, SceMode mode);
int    sceIoClose(SceUID fd);
int    sceIoRead(SceUID fd, void *data, SceSize size);
int    sceIoWrite(SceUID fd, const void *data, SceSize size);
SceOff sceIoLseek(SceUID fd, SceOff offset, int whence);
int    sceIoPread(SceUID fd, void *data, SceSize size, SceOff offset);
int    sceIoPwrite(SceUID fd, const void *data, SceSize size, SceOff offset);
int    sceIoRemove(const char *file);
int    sceIoMkdir(const char *dir, SceMode mode);
int    sceIoRmdir(const char *path);
SceUID sceIoDopen(const char *dirname);
int    sceIoDread(SceUID fd, SceIoDirent *dir);
int    sceIoDclose(SceUID fd);
int    sceIoGetstat(const char *file, SceIoStat *stat);
int    sceIoChstat(const char *file, SceIoStat *stat, int bits);
int    sceIoRename(const char *oldname, const char *newname);
int    sceIoSync(const char *dev, int flag);
int    sceIoDevctl(const char *dev, unsigned int cmd, void *indata, int inlen, void *outdata, int outlen);
int    sceIoIoctl(SceUID fd, unsigned int cmd, void *indata, int inlen, void *outdata, int outlen);

/* SceRtcUser */
SceUInt32 sceRtcGetTickResolution(void);
int       sceRtcGetCurrentTick(SceRtcTick *tick);
int       sceRtcGetCurrentClockLocalTime(SceDateTime *time);
int       sceRtcGetTick(const SceDateTime *t, SceRtcTick *tick);
int       sceRtcSetTick(SceDateTime *t, const SceRtcTick *tick);
int       sceRtcCheckValid(const SceDateTime *t);

typedef void *SceClibMspace;
SceClibMspace sceClibMspaceCreate(void *base, SceUInt32 capacity);
void          sceClibMspaceDestroy(SceClibMspace mspace);
void         *sceClibMspaceMalloc(SceClibMspace mspace, SceUInt32 size);
void         *sceClibMspaceMemalign(SceClibMspace mspace, SceUInt32 alignment, SceUInt32 size);
void          sceClibMspaceFree(SceClibMspace mspace, void *ptr);
SceBool       sceClibMspaceIsHeapEmpty(SceClibMspace mspace);

/* SceLibKernel sceClib functions */
int           sceClibPrintf(const char *fmt, ...);
int           sceClibVprintf(const char *fmt, va_list args);
int           sceClibSnprintf(char *dst, SceSize size, const char *fmt, ...);
int           sceClibVsnprintf(char *dst, SceSize size, const char *fmt, va_list args);
void         *sceClibMemcpy(void *dst, const void *src, SceSize size);
void         *sceClibMemset(void *dst, int c, SceSize size);
int           sceClibMemcmp(const void *a, const void *b, SceSize size);
void         *sceClibMemchr(const void *s, int c, SceSize size);
char         *sceClibStrncpy(char *dst, const char *src, SceSize size);
char         *sceClibStrncat(char *dst, const char *src, SceSize size);
int           sceClibStrncmp(const char *a, const char *b, SceSize size);
SceSize       sceClibStrnlen(const char *s, SceSize maxlen);
char         *sceClibStrchr(const char *s, int c);
char         *sceClibStrrchr(const char *s, int c);
SceInt64      sceClibStrtoll(const char *s, char **endptr, int base);
SceUInt8      sceClibLookCtypeTable(SceUInt8 ch);
void          sceClibAbort(void);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_KERNEL_H */
