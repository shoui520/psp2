#ifndef NGP_KERMIT_SDK_200_UPDATER_CORE_INTERNAL_H
#define NGP_KERMIT_SDK_200_UPDATER_CORE_INTERNAL_H

#include <stdarg.h>
#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_updater_core.h"
#include "sce_fs_util.h"
#include "sce_sbl_libc_stub.h"

/* Error codes used across SceUpdaterCore (0x8018xxxx / 0x800Fxxxx) */
#define SCE_UPDATER_ERR_NOMEM            ((int)0x80180001u)
#define SCE_UPDATER_ERR_INVALID_STATE    ((int)0x80180002u)
#define SCE_UPDATER_ERR_NOT_FOUND        ((int)0x80180004u)
#define SCE_UPDATER_ERR_INVALID_ARG      ((int)0x80180006u)
#define SCE_UPDATER_ERR_CANCELED         ((int)0x80180008u)
#define SCE_UPDATER_ERR_QUEUE_FULL       ((int)0x8018000Bu)
#define SCE_UPDATER_ERR_QUEUE_EMPTY      ((int)0x8018000Cu)
#define SCE_UPDATER_ERR_OPEN_PUP         ((int)0x80180018u)
#define SCE_UPDATER_ERR_OPEN_DEV         ((int)0x8018001Bu)
#define SCE_UPDATER_ERR_OPEN_FILE        ((int)0x8018001Cu)
#define SCE_UPDATER_ERR_CLOSE_PUP        ((int)0x80180028u)
#define SCE_UPDATER_ERR_CLOSE_DEV        ((int)0x8018002Bu)
#define SCE_UPDATER_ERR_CLOSE_FILE       ((int)0x8018002Cu)
#define SCE_UPDATER_ERR_READ_PUP         ((int)0x80180038u)
#define SCE_UPDATER_ERR_PREAD_PUP        ((int)0x80180039u)
#define SCE_UPDATER_ERR_READ_FILE        ((int)0x8018003Cu)
#define SCE_UPDATER_ERR_LOG_WRITE        ((int)0x80180041u)
#define SCE_UPDATER_ERR_WRITE_DEV        ((int)0x8018004Bu)
#define SCE_UPDATER_ERR_LSEEK_PUP        ((int)0x80180058u)
#define SCE_UPDATER_ERR_MOUNT            ((int)0x801800EBu)
#define SCE_UPDATER_ERR_ALLOC_MEMBLOCK   ((int)0x80180760u)
#define SCE_UPDATER_ERR_FREE_MEMBLOCK    ((int)0x80180761u)
#define SCE_UPDATER_ERR_MEMBLOCK_BASE    ((int)0x80180762u)
#define SCE_UPDATER_ERR_TAR_NOT_FOUND    ((int)0x80180767u)
#define SCE_UPDATER_ERR_SERIAL_PARSE     ((int)0x80180768u)
#define SCE_UPDATER_ERR_NO_MORE_TAR      ((int)0x80180769u)
#define SCE_UPDATER_ERR_MEMFS_CLUSTER    ((int)0x80180770u)
#define SCE_UPDATER_ERR_MEMFS_NOSPACE    ((int)0x80180771u)
#define SCE_UPDATER_ERR_MEMFS_BOUNDS     ((int)0x80180772u)
#define SCE_UPDATER_ERR_MEMFS_DIR_ATTR   ((int)0x80180773u)
#define SCE_UPDATER_ERR_MEMFS_FILE_ATTR  ((int)0x80180774u)
#define SCE_UPDATER_ERR_MEMFS_TYPE       ((int)0x80180775u)
#define SCE_UPDATER_ERR_MEMFS_NAME_LEN   ((int)0x80180776u)
#define SCE_UPDATER_ERR_MEMFS_NAME_CHAR  ((int)0x80180777u)
#define SCE_UPDATER_ERR_MEMFS_NAME_EMPTY ((int)0x80180778u)
#define SCE_UPDATER_ERR_RELEASE_MODE     ((int)0x80182802u)
#define SCE_UPDATER_ERR_VERSION_MISMATCH ((int)0x80182804u)
#define SCE_UPDATER_ERR_DVT1_UNSUPPORTED ((int)0x8018280Au)

/* SBL error codes translated by SceUpdaterCore */
#define SCE_SBL_ERR_NOT_SUPPORTED        ((int)0x800F0201u)
#define SCE_SBL_ERR_NOENT                ((int)0x800F0202u)
#define SCE_SBL_ERR_BAD_FORMAT           ((int)0x800F0205u)
#define SCE_SBL_ERR_NOMEM                ((int)0x800F020Cu)
#define SCE_SBL_ERR_BUSY                 ((int)0x800F0210u)
#define SCE_SBL_ERR_INVAL                ((int)0x800F0216u)
#define SCE_SBL_ERR_VERIFY_FAIL          ((int)0x800F0223u)
#define SCE_SBL_ERR_CORRUPT              ((int)0x800F0224u)
#define SCE_SBL_ERR_VERSION              ((int)0x800F0227u)
#define SCE_SBL_ERR_SAME_VERSION         ((int)0x800F0236u)
#define SCE_SBL_ERR_OLDER_VERSION        ((int)0x800F0237u)

/* Sony source-file log hash tags (exact constants from manu_updater_peri1.elf) */
#define UPDATER_LOG_TAG_API              0xFCE750E3u
#define UPDATER_LOG_TAG_PUP_VERIFIER     0xBEFD7CB5u
#define UPDATER_LOG_TAG_UPDATE_MGR       0xF107F5C4u
#define UPDATER_LOG_TAG_UPDATE_MODE      0xA64DB9AEu
#define UPDATER_LOG_TAG_CHANNEL          0xD2DF6E1Du
#define UPDATER_LOG_TAG_PARALLEL_OP      0xEEEDC1AAu
#define UPDATER_LOG_TAG_SPKG_BASE        0xB4631B5Au
#define UPDATER_LOG_TAG_SPKG_FS          0xA5370423u
#define UPDATER_LOG_TAG_SPKG_DIRECT      0x9A9BFAD8u

/* VSH mount IDs used inside SceUpdaterCore */
#define UPDATER_VSH_MOUNT_VS0            0x300
#define UPDATER_VSH_MOUNT_PD0            0x800
#define UPDATER_VSH_MOUNT_SA0            0xF00

/* Operation modes */
#define UPDATER_OP_NONE                  0
#define UPDATER_OP_UPDATE                1
#define UPDATER_OP_INSPECT               2

/* SPKG item inspection/update states */
#define SPKG_STATE_PENDING               0
#define SPKG_STATE_SKIPPED               1
#define SPKG_STATE_INSPECTED             2
#define SPKG_STATE_UPDATED               3

#ifdef __cplusplus
extern "C" {
#endif

extern int vshIoUmount(int id, int force, int unk2, int unk3);
extern int vshSblAimgrIsCEX(void);
extern int vshSblAimgrIsTool(void);
extern int vshSblAimgrIsTest(void);

#ifdef __cplusplus
}
#endif

/* Forward declarations */
class UpdateManager;
class SpkgGroupBase;
class UpdateTask;
class UpdateParallelOperation;

/* Global state shared across SceUpdaterCore TUs */
extern SceUID                     g_updaterLogFd;
extern int                        g_updaterState;
extern SceUpdaterMallocFunc       g_updaterMalloc;
extern SceUpdaterFreeFunc         g_updaterFree;
extern SceUpdaterMemalignFunc     g_updaterMemalign;
extern UpdateManager             *g_updateManager;
extern SceUInt32                  g_progressIntervalMs;
extern int                        g_updatePhaseCounter;
extern SceUpdaterProgressCallback g_progressCallback;
extern void                      *g_channelSentinel;
extern SceUInt32                  g_progressElapsedAccumMs;
extern int                      (*g_releaseCheckModeFunc)(void);

/* Global logging & allocator helpers (updater_core.cpp) */
unsigned int updaterLog(const char *fmt, ...);
void        *updaterAlloc(SceSize size);
void         updaterFree(void *ptr);
const char  *updaterGetDefaultPupPath(void);
const char  *updaterGetDefaultSwuPath(void);
void         updaterSyncPreHook(void);
void         updaterSyncPostHook(void);

/* Worker thread helpers (producer_consumer_channel.cpp) */
int updaterStartWorkerThread(SceKernelThreadEntry entry, void *arg, SceUID *outThid);
int updaterJoinWorkerThread(SceUID thid, int *outExitStatus);

/* Common SceUpdaterCore data structures */
struct PupFileHeader {
	SceUInt64 magic;           /* +0x00 */
	SceUInt64 packageVersion;  /* +0x08 */
	SceUInt64 imageVersion;    /* +0x10 */
	SceUInt64 fileCount;       /* +0x18 */
	SceUInt64 headerLength;    /* +0x20 */
	SceUInt64 packageLength;   /* +0x28 */
	SceUInt8  reserved[0x50];  /* +0x30..0x80 */
};

struct PupSegmentEntry {
	SceUInt64 entryId;         /* +0x00 */
	SceUInt64 dataOffset;      /* +0x08 */
	SceUInt64 dataLength;      /* +0x10 */
	SceUInt64 flags;           /* +0x18 */
};

struct SceSelfHeaderPrefix {
	SceUInt8  magic[16];       /* +0x00 */
	SceUInt32 headerSize;      /* +0x10 */
	SceUInt8  rest[28];        /* +0x14..0x30 */
};

struct SpkgHeader64 {
	SceUInt32 magic;           /* +0x00 */
	SceUInt32 type;            /* +0x04 */
	SceUInt64 flags;           /* +0x08 */
	SceUInt32 version;         /* +0x10 */
	SceUInt32 partIndex;       /* +0x14 */
	SceUInt64 unpackedSize;    /* +0x18 */
	SceUInt64 packedSize;      /* +0x20 */
	SceUInt8  reserved[0x18];  /* +0x28..0x40 */
};

struct SpkgExtraHeader64 {
	SceUInt64 field0;          /* +0x00 */
	SceUInt64 field1;          /* +0x08 */
	SceUInt64 field2;          /* +0x10 */
	SceUInt64 field3;          /* +0x18 */
	SceUInt64 sequenceNumber;  /* +0x20 */
	SceUInt64 field5;          /* +0x28 */
	SceUInt64 field6;          /* +0x30 */
	SceUInt64 field7;          /* +0x38 */
};

struct SpkgEntry {
	SceUInt32 spkgType;        /* +0x00 */
	SceUInt32 state;           /* +0x04 */
	SceUInt32 version;         /* +0x08 */
	SceUInt32 reserved0;       /* +0x0C */
	SceUInt32 partIndex;       /* +0x10 */
	SceUInt32 reserved1;       /* +0x14 */
	SceUInt64 fileOffset;      /* +0x18 */
	SceUInt64 fileSize;        /* +0x20 */
	SceUInt64 flags;           /* +0x28 */
	SceUInt64 sequenceNumber;  /* +0x30 */
	SceUInt64 packedSize;      /* +0x38 */
	SceUInt64 unpackedSize;    /* +0x40 */
};

struct SpkgTimeEstimate {
	SceUInt64 inspectMs;
	SceUInt64 updateMs;
};

struct SpkgDeviceInfo {
	SceUInt32 field0;
	SceUInt32 version;
	SceUInt8  reserved[16];
};

struct ScePscodeInfo {
	SceUInt16 companyCode;
	SceUInt16 productCode;
	SceUInt16 productSubCode;
	SceUInt16 factoryCode;
};

struct MemFsStat {
	SceUInt32 mode;            /* +0x00 (0x1000=dir, 0x2000=file) */
	SceUInt32 attr;            /* +0x04 (6 or 262) */
	SceUInt64 size;            /* +0x08 */
};

struct TarDirRecord {
	char      path[512];       /* +0x000 */
	SceUInt32 mode;            /* +0x200 */
};

struct TarFileRecord {
	char      path[512];       /* +0x000 */
	SceUInt32 size;            /* +0x200 */
	SceUInt32 dataOffset;      /* +0x204 */
	SceUInt32 mode;            /* +0x208 */
};

/* Base class with virtual destructor (vtable 0x810204C0) */
class UpdaterObjectBase {
public:
	virtual ~UpdaterObjectBase();
};

/* Dynamic pointer array (vtable 0x8101D808) */
class PointerList : public UpdaterObjectBase {
public:
	explicit PointerList(SceUInt32 initialCapacity);
	virtual ~PointerList();

	virtual int   append(void *item);
	virtual int   appendRange(void **items, SceUInt32 count);
	virtual void *get(SceUInt32 index);
	virtual int   set(SceUInt32 index, void *item);
	virtual int   ensureCapacity(SceUInt32 index);
	virtual int   shift(SceUInt32 index, int shiftRight);

	SceUInt32 count() const { return m_count; }
	void      resetCount() { m_count = 0; }

private:
	void    **m_items;         /* +0x04 */
	SceUInt32 m_count;         /* +0x08 */
	SceUInt32 m_capacity;      /* +0x0C */
};

/* Thread-safe ring queue using LwMutex + LwCond (vtable 0x8101D830) */
class ProducerConsumerChannel : public UpdaterObjectBase {
public:
	explicit ProducerConsumerChannel(SceUInt32 capacity);
	virtual ~ProducerConsumerChannel();

	int  initialize(void **initialItems, SceUInt32 initialCount);
	int  enqueue(void *item, int blocking);
	int  dequeue(void **outItem, int blocking);
	int  cancel();
	bool isCanceled() const { return m_canceled != 0; }

private:
	void                **m_ring;       /* +0x04 */
	SceUInt32             m_capacity;   /* +0x08 */
	SceUInt32             m_count;      /* +0x0C */
	SceUInt32             m_writeIdx;   /* +0x10 */
	SceUInt32             m_readIdx;    /* +0x14 */
	SceKernelLwMutexWork  m_mutex;      /* +0x18 (32 bytes) */
	SceKernelLwCondWork   m_cond;       /* +0x38 (16 bytes) */
	SceUInt8              m_canceled;   /* +0x48 */
};

/* Asynchronous task executed on SceUpdaterSub worker thread (vtable 0x8101D7F0) */
class UpdateTask : public UpdaterObjectBase {
public:
	UpdateTask();
	virtual ~UpdateTask();

	virtual int execute();

	int   ensureBuffer(SceSize size);
	int   configure(SceSize bufSize, int opMode, SpkgGroupBase *group, int entryIndex);

	void          *buffer() const { return m_buffer; }
	int            entryIndex() const { return m_entryIndex; }

private:
	SceUInt32      m_reserved0;  /* +0x04 */
	void          *m_buffer;     /* +0x08 */
	SceSize        m_bufferSize; /* +0x0C */
	SpkgGroupBase *m_group;      /* +0x10 */
	int            m_opMode;     /* +0x14 */
	int            m_entryIndex; /* +0x18 */
};

/* Double-buffered producer/consumer runner (vtable 0x8101D840) */
class ParallelOperationBase : public UpdaterObjectBase {
public:
	ParallelOperationBase();
	virtual ~ParallelOperationBase();

	virtual int createTask(UpdateTask **outTask) = 0;
	virtual int produce(void *arg) = 0;

	int initialize();
	int run(void *arg);

	ProducerConsumerChannel &workChannel() { return m_workChannel; }
	ProducerConsumerChannel &freeChannel() { return m_freeChannel; }

protected:
	int        workerLoop();
	static int workerThreadEntry(SceSize args, void *argp);

	SceUInt32               m_pad0;         /* +0x04 */
	ProducerConsumerChannel m_workChannel;  /* +0x08 (80 bytes) */
	ProducerConsumerChannel m_freeChannel;  /* +0x58 (80 bytes) */
	UpdateTask             *m_tasks[2];     /* +0xA8 */
	int                     m_workerError;  /* +0xB0 */
};

/* Concrete parallel operation owned by UpdateManager (vtable 0x8101D7D8) */
class UpdateParallelOperation : public ParallelOperationBase {
public:
	UpdateParallelOperation();
	virtual ~UpdateParallelOperation();

	virtual int createTask(UpdateTask **outTask);
	virtual int produce(void *arg);

	void   setOp(int mode, SceUID pupFd) { m_opMode = mode; m_pupFd = pupFd; }
	SceUID pupFd() const { return m_pupFd; }

private:
	int    m_opMode;  /* +0xB4 */
	SceUID m_pupFd;   /* +0xB8 */
};

/* Base class for a group of SPKGs belonging to one target slot (vtable 0x8101D930) */
class SpkgGroupBase : public UpdaterObjectBase {
public:
	SpkgGroupBase();
	virtual ~SpkgGroupBase();

	virtual int  estimateTime(SpkgTimeEstimate *outEst) = 0;
	virtual int  enqueueUpdateTasks(SceUID pupFd) = 0;
	virtual void setFileListSpkg(const SpkgEntry *entry) = 0;
	virtual int  executeUpdateTask(UpdateTask *task);
	virtual void markEntrySkipped(SpkgEntry *entry) = 0;

	int   addEntry(const SpkgEntry *entry);
	int   readEntryData(SceUID pupFd, const SpkgEntry *entry, void *dst);
	int   enqueueInspectTasks(SceUID pupFd);
	int   getTargetType();
	int   getInspectFlags();
	int   inspectEntry(UpdateTask *task);
	void  sortAndFilterEntries(SceUInt8 *outHasWork);
	int   getPrimarySpkgType(SceUInt32 *outType);
	int   getInspectedCount(SceUInt32 *outCount);

protected:
	float getWriteSpeed(const SpkgEntry *entry);
	int   mapInspectStartError(int target, int sblErr);
	int   mapInspectStatusError(int target, int sblErr);
	int   mapInspectResultError(int target, int sblErr);
	void  notifyProgress(int mode);
	int   pollStatus(int mode, int id, int *outDetailErr);

	PointerList m_entries;          /* +0x04 */
	SceUInt32   m_inspectedCount;   /* +0x14 */
	SceUInt64   m_totalFileSize;    /* +0x18 */
	SceUInt64   m_inspectedBytes;   /* +0x20 */
	SceUInt64   m_processedBytes;   /* +0x28 */
	SceUInt64   m_estInspectMs;     /* +0x30 */
	SceUInt64   m_estUpdateMs;      /* +0x38 */
};

/* USTAR / GNU-longname TAR archive index (vtable 0x8101DCE0) */
class TarArchive : public UpdaterObjectBase {
public:
	TarArchive();
	virtual ~TarArchive();

	int resetCounts();
	int clear();
	int parse(const void *tarData, SceUInt32 tarSize);
	int getFileCount(SceUInt32 *outCount);
	int findFile(const char *path, SceUInt32 *outSize, SceUInt32 *outOffset);
	int getRemainingFiles() const { return m_remainingFiles; }

private:
	PointerList m_dirs;             /* +0x04 */
	PointerList m_files;            /* +0x14 */
	int         m_remainingFiles;   /* +0x24 */
};

/* In-memory FAT12/16/32 filesystem builder (vtable 0x8101DCF0) */
class MemoryFileSystem : public UpdaterObjectBase {
public:
	MemoryFileSystem();
	virtual ~MemoryFileSystem();

	int       initialize(SceUInt32 sectorSize, SceUInt32 clusterSize, SceInt64 volumeSize,
	                     const char *volumeLabel, SceUInt32 serialNumber, void *imageBase);
	int       finalize();
	int       addFileFromMemory(const char *name, const MemFsStat *st, const void *data);
	int       addFileFromStorage(const char *name, const char *srcPath, const MemFsStat *st);
	int       createDirectory(const char *name, const MemFsStat *st, SceUInt32 *outCluster);
	void      setDirState(SceUInt64 entryCount, SceUInt64 curCluster, SceUInt64 dirHeadCluster);
	void      getDirState(SceUInt64 *outEntryCount, SceUInt64 *outCurCluster, SceUInt64 *outDirHeadCluster);
	SceUInt64 getUsedImageSize() const { return m_usedImageSize; }

private:
	int       writeSectors(const void *src, SceUInt32 startSector, SceUInt32 sectorCount);
	int       formatImage(SceUInt32 sectorSize, SceUInt32 clusterSize, SceInt64 volumeSize,
	                      const char *volumeLabel);
	SceUInt32 readFatEntry(SceUInt32 cluster);
	int       writeFatEntry(SceUInt32 cluster, SceUInt32 value);
	int       shortNameExists(const void *shortName11);
	int       buildShortAndLongName(const char *name, int *outLfnLen);
	SceUInt32 allocateCluster(int *outError);
	int       writeDirEntries(const char *name, const MemFsStat *st, int needLfn, int lfnLen,
	                          SceUInt32 timestamp, SceUInt32 firstCluster);
	SceUInt32 clusterToByteOffset(SceUInt32 cluster) const;

	SceUInt8  m_shortName[12];       /* +0x004 (11 bytes + pad) */
	SceUInt16 m_lfnChars[256];       /* +0x010 */
	SceUInt32 m_reserved0;           /* +0x210 */
	SceUInt8 *m_clusterBuf;          /* +0x214 */
	SceUInt8 *m_fatBuf;              /* +0x218 */
	SceUInt8  m_sectorBuf[512];      /* +0x21C */
	SceUInt32 m_serialNumber;        /* +0x41C */
	SceUInt32 m_reservedSectors;     /* +0x420 */
	SceUInt32 m_rootDirSector;       /* +0x424 */
	SceUInt32 m_dataStartSector;     /* +0x428 */
	SceUInt32 m_sectorsPerFat;       /* +0x42C */
	SceUInt32 m_sectorsPerCluster;   /* +0x430 */
	SceUInt32 m_clusterCount;        /* +0x434 */
	SceUInt32 m_totalSectors;        /* +0x438 */
	SceUInt32 m_fatBitsMode;         /* +0x43C (1=FAT12, 16=FAT16, 256=FAT32) */
	SceUInt32 m_sectorSize;          /* +0x440 */
	SceUInt32 m_clusterSize;         /* +0x444 */
	SceUInt64 m_dirEntryCount;       /* +0x448 */
	SceUInt64 m_curDirCluster;       /* +0x450 */
	SceUInt64 m_dirHeadCluster;      /* +0x458 */
	SceUInt64 m_nextFreeCluster;     /* +0x460 */
	SceUInt32 m_downgradedFatMode;   /* +0x468 */
	SceUInt8 *m_imageBase;           /* +0x46C */
	SceUInt32 m_imageCapacity;       /* +0x470 */
	SceUInt64 m_usedImageSize;       /* +0x478 */
};

/* Filesystem-image SPKG group (os0: / vs0:) (vtable 0x8101DBF0) */
class SpkgGroupFsImage : public SpkgGroupBase {
public:
	SpkgGroupFsImage();
	virtual ~SpkgGroupFsImage();

	virtual int  estimateTime(SpkgTimeEstimate *outEst);
	virtual int  enqueueUpdateTasks(SceUID pupFd);
	virtual void setFileListSpkg(const SpkgEntry *entry);
	virtual int  executeUpdateTask(UpdateTask *task);
	virtual void markEntrySkipped(SpkgEntry *entry);

private:
	int allocMemFsBlock();
	int initMemFs();
	int parseSerialNumber();
	int allocExtractBuffer();
	int mountPartition();
	int unmountPartition();
	int mapExtractStartError(int spkgType, int sblErr);
	int mapExtractResultError(int spkgType, int sblErr);
	int extractSpkg(SceUID pupFd, const SpkgEntry *entry, void *outBuf);
	int extractFileList(SceUID pupFd);
	int populateDirectory(SceUID pupFd);
	int mapCommitStartError(int target, int sblErr);
	int mapCommitResultError(int target, int sblErr);
	int commitPartitionSpkg(SceUID pupFd);
	int flushImageAndCommit(SceUID pupFd);

	char            *m_fileListBuf;      /* +0x040 */
	SceUInt32        m_padFs;            /* +0x044 */
	SpkgEntry        m_fileListEntry;    /* +0x048 (72 bytes) */
	SceUID           m_memBlockUid;      /* +0x090 */
	void            *m_memBlockBase;     /* +0x094 */
	int              m_fileListOffset;   /* +0x098 */
	SceUInt32        m_serialNumber;     /* +0x09C */
	char             m_currentDir[1024]; /* +0x0A0 */
	SceUInt8        *m_extractBuf;       /* +0x4A0 */
	SceUInt32        m_tarEntryIndex;    /* +0x4A4 */
	SceUInt32        m_reservedFs;       /* +0x4A8 */
	SceUInt32        m_padFs2;           /* +0x4AC */
	MemoryFileSystem m_memFs;            /* +0x4B0 */
	TarArchive       m_tarArchive;       /* +0x930 */
};

/* Direct SBL-flashed SPKG group (vtable 0x8101DCB8) */
class SpkgGroupDirect : public SpkgGroupBase {
public:
	SpkgGroupDirect();
	virtual ~SpkgGroupDirect();

	virtual int  estimateTime(SpkgTimeEstimate *outEst);
	virtual int  enqueueUpdateTasks(SceUID pupFd);
	virtual void setFileListSpkg(const SpkgEntry *entry);
	virtual int  executeUpdateTask(UpdateTask *task);
	virtual void markEntrySkipped(SpkgEntry *entry);

private:
	int mapUpdateStartError(int target, int sblErr);
	int mapUpdateStatusError(int target, int sblErr);
	int mapUpdateResultError(int target, int sblErr);

	SceUInt32 m_updatedCount;            /* +0x40 */
};

/* PUP verifier (0x81002d30..0x81002e10, 0x810044a8) */
class PupVerifier {
public:
	PupVerifier();
	~PupVerifier();

	int checkPrerequisites();
	int verifyPup(const char *pupPath);
};

/* Update mode / reboot / power controller (0x81004224..0x810044a8) */
class UpdateModeController {
public:
	UpdateModeController();
	~UpdateModeController();

	int setUpdateMode(int mode);
	int finalizePower(SceUInt32 mode, int powerFlags);
};

/* Top-level update orchestrator (vtable 0x8101D740) */
class UpdateManager : public UpdaterObjectBase {
public:
	UpdateManager();
	virtual ~UpdateManager();

	int  unmountSystemPartitions();
	int  updateAllSpackage(const char *pupPath);
	int  enqueueAllUpdates(SceUID pupFd);
	int  enqueueAllInspections(SceUID pupFd);
	int  getPowerFlags() const { return m_powerFlags; }
	int  parsePup(SceUID pupFd);
	int  inspectAllSpackage(const char *pupPath);
	int  getProgress(SceUpdaterProgressInfo *outInfo);
	void adjustEstimatedTime(SceInt64 inspectDeltaMs, SceInt64 updateDeltaMs);
	void clearGroups();
	UpdateParallelOperation *parallelOp() const { return m_parallelOp; }

private:
	PointerList              m_activeGroups;       /* +0x004 */
	SceUInt32                m_activeGroupCursor;  /* +0x014 */
	SceUInt8                 m_pupParsed;          /* +0x018 */
	SpkgGroupBase           *m_groups[20];         /* +0x01C */
	UpdateParallelOperation *m_parallelOp;         /* +0x06C */
	int                      m_powerFlags;         /* +0x070 */
	SceUInt32                m_totalInspected;     /* +0x074 */
	SceUInt64                m_totalInspectMs;     /* +0x078 */
	SceUInt64                m_totalUpdateMs;      /* +0x080 */
	SceUpdaterProgressInfo   m_lastProgress;       /* +0x088 */
	SceUInt64                m_inspectStartUs;     /* +0x0C8 */
	SceUInt64                m_updateStartUs;      /* +0x0D0 */
	SceUInt8                 m_reservedTail[0x84]; /* +0x0D8..0x15C */
	int                      m_hasFsGroup;         /* +0x15C */
};

#endif /* NGP_KERMIT_SDK_200_UPDATER_CORE_INTERNAL_H */
