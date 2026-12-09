#ifndef NGP_KERMIT_FIW_PRIVATE_H
#define NGP_KERMIT_FIW_PRIVATE_H

#include "sce_kernel_driver.h"

/* Error codes used by SceSblFirstImageWriter */
#define SCE_SBL_FIW_ERROR_NOENT              ((int)0x800f0202u)
#define SCE_SBL_FIW_ERROR_IO                 ((int)0x800f0205u)
#define SCE_SBL_FIW_ERROR_NOMEM              ((int)0x800f020cu)
#define SCE_SBL_FIW_ERROR_INVAL              ((int)0x800f0216u)
#define SCE_SBL_FIW_ERROR_BAD_MAGIC          ((int)0x800f0224u)
#define SCE_SBL_FIW_ERROR_UNSUPPORTED        ((int)0x800f0225u)
#define SCE_SBL_FIW_ERROR_PERM               ((int)0x800f022cu)

#define SCE_SBL_FIW_DEV_ERROR_NOT_FOUND      ((int)0x800f0d02u)
#define SCE_SBL_FIW_DEV_ERROR_IO             ((int)0x800f0d05u)
#define SCE_SBL_FIW_DEV_ERROR_NOMEM          ((int)0x800f0d0cu)
#define SCE_SBL_FIW_DEV_ERROR_INVAL          ((int)0x800f0d16u)

#define SCE_POWER_ERROR_INVALID_VALUE        ((int)0x802b0000u)

#define SCE_KERNEL_PROCESS_ID                0x10005
#define SCE_FIW_TABLE_SLOTS                  8
#define SCE_FIW_SLB2_MAGIC                   0x32424c53u /* "SLB2" */
#define SCE_FIW_SLSK_MAGIC                   0x64b2c8e5u
#define SCE_FIW_SLSK_PERSONALIZATION_SIZE    0x1e0u
#define SCE_SBL_SM_COMM_FID_SM_ENCIND_SLSK   0x00050002u

#define SCE_FIW_NAND_VENDOR_TOSHIBA          0
#define SCE_FIW_NAND_VENDOR_SAMSUNG          1

/* Debug info record passed to SceDebugForDriver::sceKernelPrintfWithInfo */
typedef struct SceKernelDebugInfo {
	SceUInt32 fileHash;
	SceUInt32 lineHash;
	SceUInt32 funcHash;
	const char *file;
	int line;
	const char *func;
} SceKernelDebugInfo;

/* Kernel fast mutex object (0x40 bytes) */
typedef struct SceKernelFastMutex {
	SceUInt8 opaque[0x40];
} SceKernelFastMutex;

typedef struct SceKernelMutexOptParam {
	SceSize size;
	int ceilingPriority;
} SceKernelMutexOptParam;

typedef struct SceKernelHeapCreateOpt {
	SceSize size;
	SceUInt32 attr;
	SceUInt32 reserved[5];
} SceKernelHeapCreateOpt;

typedef struct SceKernelAllocHeapMemoryOpt {
	SceSize size;
	SceUInt32 reserved0;
	SceSize align;
	SceUInt32 reserved1[2];
} SceKernelAllocHeapMemoryOpt;

typedef struct SceKernelAllocMemBlockKernelOpt {
	SceSize size;
	SceUInt32 field4;
	SceUInt32 attr;
	SceUInt32 fieldC;
	SceUInt32 paddr;
	SceSize alignment;
	SceUInt32 extraLow;
	SceUInt32 extraHigh;
	SceUID mirrorBlockId;
	SceUID pid;
	SceUInt32 reserved[12];
} SceKernelAllocMemBlockKernelOpt;

typedef struct SceIoStatRaw {
	SceMode st_mode;
	SceUInt32 st_attr;
	SceOff st_size;
	SceUInt8 timestamps[0x48];
} SceIoStatRaw;

typedef struct SceSlb2Entry {
	SceUInt32 sectorOffset;
	SceUInt32 byteSize;
	SceUInt32 reserved[2];
	char fileName[32];
} SceSlb2Entry;

typedef struct SceSlb2Header {
	SceUInt32 magic;
	SceUInt32 version;
	SceUInt32 flags;
	SceUInt32 fileCount;
	SceUInt32 totalBlocks;
	SceUInt32 reserved[3];
	SceSlb2Entry entryList[1];
} SceSlb2Header;

typedef struct SceSlskHeader {
	SceUInt32 magic;
	SceUInt32 headerSize;
	SceUInt32 reserved[2];
	SceUInt32 bodySize;
} SceSlskHeader;

typedef struct SceSblPARangeEntry {
	SceUInt32 paddr;
	SceUInt32 length;
} SceSblPARangeEntry;

typedef struct SceSblPARangeVector {
	SceUInt32 size;
	SceUInt32 listSize;
	SceUInt32 totalLength;
	SceUInt32 count;
	SceSblPARangeEntry *entries;
} SceSblPARangeVector;

typedef struct SceSblEncIndSlskPacket {
	SceUInt64 reserved0;
	SceUInt64 mode;
	SceSblPARangeVector vectorVec;
	SceSblPARangeVector dataVec;
	SceSblPARangeEntry entries[497];
} SceSblEncIndSlskPacket;

typedef struct SceSblSmCommContext130 {
	SceUInt32 unk0;
	SceUInt32 selfType;
	SceUInt8 selfAuthInfo[0x90];
	SceUInt8 reserved[0x90];
	SceUInt32 mediaType;
	SceUInt32 unk12c;
} SceSblSmCommContext130;

typedef struct SceSblFIWMemEntry {
	void *kernelBase;
	void *userBase;
	SceSize size;
	int inUse;
	int busy;
	SceUID pid;
	SceUID kernelBlockUid;
	SceUID userBlockUid;
} SceSblFIWMemEntry;

typedef struct SceSblFIWPartitionEntry {
	SceUInt64 size;
	SceUInt8 enhanced;
	SceUInt8 pad[7];
} SceSblFIWPartitionEntry;

typedef struct SceSblFIWGpPartitionConfig {
	SceSblFIWPartitionEntry gp[4];
} SceSblFIWGpPartitionConfig;

typedef struct SceSblFIWEnhancedAreaConfig {
	SceUInt64 size;
	SceUInt32 startAddr;
	SceUInt8 enhanced;
	SceUInt8 pad[3];
} SceSblFIWEnhancedAreaConfig;

typedef struct SceSdifHostInfo {
	SceUInt32 cardType;
	SceUInt32 flags;
	SceUInt16 rca;
	SceUInt16 reserved;
} SceSdifHostInfo;

typedef struct SceSdifCardContext {
	void *hostCtx;
	SceUInt32 flags;
	SceUInt16 sectorSize;
	SceUInt16 reserved0;
	SceUInt32 reserved1;
	SceUInt8 cid[16];
} SceSdifCardContext;

typedef struct SceSdifCommand {
	SceUInt32 flags;
	SceUInt32 opcode;
	SceUInt32 arg;
	void *buffer;
	SceUInt16 blockSize;
	SceUInt16 blockCount;
	SceUInt32 response[4];
} SceSdifCommand;

typedef struct ScePervasiveVidRegisters {
	SceUInt32 regs[44];
} ScePervasiveVidRegisters;

typedef struct ScePervasiveMiscRegisters {
	volatile SceUInt32 regs[16];
} ScePervasiveMiscRegisters;

typedef struct SceFiwPowerClockState {
	SceUInt32 busClockFrequency;
	SceUInt32 dmac5ClockFrequency;
	SceUInt32 cameraBusClockFrequency;
	SceUInt32 sysClockFrequency;
	SceUInt32 busSelector;
	SceUInt32 dmac5Selector;
	SceUInt32 cameraBusSelector;
	SceUInt32 sysSelector;
	SceUInt32 armClockFrequency;
	SceUInt32 armSelector;
	SceUInt32 veneziaClockFrequency;
	SceUInt32 veneziaSelector;
	SceUInt32 vipClockFrequency;
	SceUInt32 vipSelector;
	SceUInt32 compatClockFrequency;
	SceUInt32 compatSelector;
	SceUInt32 gpuXbarClockFrequency;
	SceUInt32 gpuXbarSelector;
	SceUInt32 gpuClockFrequency[2];
} SceFiwPowerClockState;

typedef struct SceFiwPowerClockControl {
	SceUID mutex;
	SceUInt32 hardwareInfo;
	SceUInt32 busVoltageTable[3];
	SceUInt32 armVoltageTable[6];
	SceUInt32 mediaVoltageTable[4];
	SceUInt32 compatVoltageTable[2];
	SceUInt32 gpuVoltageTable[2];
	SceUInt32 voltageDemand[10];
	SceUInt32 railVoltage[4];
	SceFiwPowerClockState frequencies;
	SceUInt32 gpuSelector[2];
	void (*beforeGpuClockChange)(SceUInt32, SceUInt32, int, void *);
	void *beforeGpuClockArgument;
	void (*afterGpuClockChange)(SceUInt32, SceUInt32, int, void *);
	void *afterGpuClockArgument;
	SceUInt32 lockBypass;
} SceFiwPowerClockControl;

/* ARM synchronization barriers */
static inline void fiwDsb(void)
{
	__asm__ volatile("dsb sy" : : : "memory");
}

static inline void fiwDmb(void)
{
	__asm__ volatile("dmb sy" : : : "memory");
}

static inline void fiwSev(void)
{
	__asm__ volatile("sev" : : : "memory");
}

static inline void fiwWfe(void)
{
	__asm__ volatile("wfe" : : : "memory");
}

/* Kernel driver imports */
/* SceCpuForDriver */
void sceKernelDcacheInvalidateRange(void *ptr, SceSize len);
void sceKernelDcacheCleanRange(const void *ptr, SceSize len);
int sceKernelCpuId(void);
int sceKernelCpuSuspendIntr(void);
SceUInt32 sceKernelAtomicOrAndGet32(volatile SceUInt32 *ptr, SceUInt32 val);
void sceKernelCpuResumeIntr(int state);

/* SceSysclibForDriver */
size_t strnlen(const char *s, size_t maxlen);

/* SceSysmemForDriver */
int sceKernelUserUnmap(SceUID uid, const void *userAddr, SceSize size);
int sceKernelFreeMemBlock(SceUID uid);
SceUID sceKernelUserMap(const char *name, int perm, const void *userAddr, SceSize size,
			void **kernelAddr, SceSize *mappedSize, SceSize *offset);
void sceKernelFreeHeapMemory(SceUID heapUid, void *ptr);
void *sceKernelAllocHeapMemoryWithOption(SceUID heapUid, SceSize size,
					 const SceKernelAllocHeapMemoryOpt *opt);
void *sceKernelAllocHeapMemory(SceUID heapUid, SceSize size);
SceUID sceKernelCreateHeap(const char *name, SceSize size, const SceKernelHeapCreateOpt *opt);
int sceKernelIsAccessibleRangeProc(SceUID pid, SceUInt32 perm, const void *addr, SceSize size);
int sceKernelGetMemBlockBase(SceUID uid, void **base);
SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type, SceSize size,
				       const SceKernelAllocMemBlockKernelOpt *opt);
int sceKernelDeleteHeap(SceUID heapUid);

/* SceDebugForDriver */
int sceKernelPrintfWithInfo(int level, const SceKernelDebugInfo *info, const char *fmt, ...);

/* SceDipswForDriver */
int sceKernelCheckDipsw(SceUInt32 bit);

/* SceThreadmgrForDriver */
int sceKernelSetThreadAccessLevel(int level);
int sceKernelDeleteMutex(SceUID mutexId);
int sceKernelFinalizeFastMutex(SceKernelFastMutex *mutex);
int sceKernelLockMutex(SceUID mutexId, int lockCount, SceUInt32 *timeout);
int sceKernelUnlockMutex(SceUID mutexId, int unlockCount);
SceUInt32 sceKernelGetSystemTimeLowForDriver(void);
int sceKernelLockFastMutex(SceKernelFastMutex *mutex);
SceUID sceKernelGetProcessId(void);
int sceKernelInitializeFastMutex(SceKernelFastMutex *mutex, const char *name,
				 SceUInt32 attr, void *opt);
int sceKernelUnlockFastMutex(SceKernelFastMutex *mutex);
SceUID sceKernelCreateMutex(const char *name, SceUInt32 attr, int initCount,
			    const SceKernelMutexOptParam *opt);

/* SceIofilemgrForDriver */
int sceIoWrite(SceUID fd, const void *data, SceSize size);
SceOff sceIoLseek(SceUID fd, SceOff offset, int whence);
SceUID sceIoOpen(const char *file, int flags, SceMode mode);
int sceIoGetstat(const char *file, SceIoStatRaw *stat);
int sceIoSync(const char *device, SceUInt32 unk);
int sceIoRead(SceUID fd, void *data, SceSize size);
int sceIoClose(SceUID fd);

/* SceSblACMgrForKernel */
int sceSblACMgrIsSystemProgramForKernel(SceUID pid);
int sceSblACMgrGetMediaTypeForKernel(const char *path, SceUInt32 *mediaType);

/* SceSblSsMgrForDriver */
int sceSblSsInfraAllocatePARangeVector(void *vaddr, SceSize size, SceUID heapUid,
				       SceSblPARangeVector *vec);

/* SceQafMgrForDriver */
int sceSblQafMgrIsAllowHost0(void);

/* SceSblSmCommForKernel */
int sceSblSmCommStopSm(int smId, int *stopRes);
int sceSblSmCommStartSm(int priority, const char *elfPath, int cmdId,
			const SceSblSmCommContext130 *ctx, int *smId);
int sceSblSmCommCallFunc(int smId, SceUInt32 serviceId, int *f00dResp,
			 void *data, SceSize size);

/* SceKernelSuspendForDriver */
int sceKernelSuspendCpuContext(int arg);

/* SceIntrmgrForDriver */
int sceKernelGenerateSoftIntr(int intrCode, int filter, SceUInt32 targetList);
int sceKernelRegisterIntrHandler(int intrCode, const char *name, int interruptType,
				 void (*handler)(void), void *userCtx,
				 int priority, int targetCpu, void *opt);

/* ScePervasiveForDriver */
int scePervasiveVipClockDisable(void);
int scePervasiveVipClockSelect(SceUInt32 sel);
int scePervasiveDmac5ClockDisable(int port);
int scePervasiveVeneziaClockDisable(void);
ScePervasiveVidRegisters *scePervasiveGetVidRegisters(void);
int scePervasiveCameraBusClockSelect(SceUInt32 sel);
int scePervasiveGpuClockSelect(SceUInt32 first, SceUInt32 second);
SceUInt32 scePervasiveGetSocRevision(void);
int scePervasiveVeneziaClockSelect(SceUInt32 sel);
int scePervasiveShutdownSubsystem(int index);
int scePervasiveGpuXbarClockSelect(SceUInt32 sel);
ScePervasiveMiscRegisters *scePervasiveGetMiscRegisters(void);
int scePervasiveSysClockSelect(SceUInt32 sel);
int scePervasiveDmac5ClockSelect(SceUInt32 sel);
int scePervasiveBusClockSelect(SceUInt32 sel);
int scePervasiveGpuClockDisable(SceUInt32 mask);
int scePervasiveArmClockSelect(SceUInt32 sel, SceUInt32 speed);

/* SceGpioForDriver */
int sceGpioSetPortMode(int bus, int port, int mode);
int sceGpioPortSet(int bus, int port);
int sceGpioPortClear(int bus, int port);

/* SceGrabForDriver */
SceUInt32 sceGrabSetGpuClockGate(SceUInt32 mask, SceUInt32 enable);

/* SceSysconForDriver */
int sceSysconCtrlLED(int led, int enable);
int sceSysconNvsWriteData(SceUInt32 offset, const void *buf, SceSize size);
int sceSysconSetRailVoltage(int rail, SceUInt32 value);
int sceSysconSetPowerMode(int mode, int arg);
int sceSysconNvsReadData(SceUInt32 offset, void *buf, SceSize size);

/* SceSdifForDriver */
int sceMmcWriteSectorInternal(SceSdifCardContext *ctx, SceUInt32 sector,
			      const void *buf, SceUInt16 count);
int sceSdifGetCardStatus(void *hostCtx, SceUInt32 *status);
SceSdifCardContext *sceSdifGetSdContextPartValidateMmc(int port);
int sceSdifGetHostInfo(int port, SceSdifHostInfo *info);
int sceSdifSendCmd(int port, SceSdifCommand *cmd);

/* SceSblSmSchedProxyForKernel */
int sceSblSmSchedProxySuspendForUpdate(int arg0, int arg1, int arg2, int arg3);

/* Shared module state */
extern int g_fiwSmId;
extern SceUID g_fiwHeapUid;
extern int g_fiwNandVendor;
extern SceSdifHostInfo g_fiwSdifHostInfo;

/* fiw_smc.S */
void fiwSmcResumePrimary(void);
void fiwSmcSuspendSecondary(void);
void fiwSmcResumeSecondary(int value);

/* fiw_core.c */
int fiwAllocateBuffer(SceOff length, void **outKernelBase);
int fiwReleaseBuffer(void *kernelBase);
int fiwReadDevice(SceOff offset, SceOff length, void *buf);
int fiwWriteDevice(SceOff offset, SceOff length, const void *buf);
int fiwGetDeviceStat(SceIoStatRaw *stat);
int fiwInit(void);
int fiwFini(void);
int fiwLookupUserAddr(void *kernelBase, void **outUserBase);
int fiwLookupKernelAddr(void *userBase, void **outKernelBase);
int fiwDoPersonalize(SceSlb2Header *slb2);
int fiwShutdown(void);
int fiwReadNvs(SceUInt32 offset, void *buf, SceSize length);
int fiwWriteNvs(SceUInt32 offset, const void *buf, SceSize length);
int fiwSetPsLed(SceBool enable);

/* fiw_emmc.c */
int fiwIsSupportPartitioning(SceUInt64 *outUnitSize);
int fiwCheckPartitionInfo(const SceSblFIWGpPartitionConfig *gpCfg,
			  const SceSblFIWEnhancedAreaConfig *enhCfg);
int fiwConfigurePartitions(const SceSblFIWGpPartitionConfig *gpCfg,
			   const SceSblFIWEnhancedAreaConfig *enhCfg);
int fiwGetVendorId(SceUInt8 *outVendorId);
int fiwGetCid(void *outCid, SceSize length);
int fiwNandFirmInitUpdate(void);
int fiwNandFirmDoUpdate(const void *data, SceSize length);
int fiwNandFirmGetVersion(SceUInt32 *outVer1, SceUInt32 *outVer2);

/* fiw_power.c */
int fiwPowerClockInit(void);
int fiwPowerClockFini(void);
int fiwPowerShutdownInit(void);
int fiwPowerShutdownCores(void);

#endif /* NGP_KERMIT_FIW_PRIVATE_H */
