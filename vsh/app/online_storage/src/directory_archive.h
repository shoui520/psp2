/*
 * directory_archive.h: DirectoryArchive encrypted tar+zlib streaming pipeline
 * (0x8101F7A8..0x81023D88 and 0x810246F8..0x810251D0).
 * Shared by online_storage_plugin.suprx and gamedata_plugin.suprx.
 */
#ifndef ONLINE_STORAGE_DIRECTORY_ARCHIVE_H
#define ONLINE_STORAGE_DIRECTORY_ARCHIVE_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <host_collabo/backup_restore/backup_restore_internal.h>

#define DA_ERR_NOT_STARTED		-2146411519	/* 0x80105C01 */
#define DA_ERR_INVALID_ARG		-2146411518	/* 0x80105C02 */
#define DA_ERR_NAME_TOO_LONG		-2146411517	/* 0x80105C03 */
#define DA_ERR_CORRUPTED		-2146411513	/* 0x80105C07 */
#define DA_ERR_CANCELED			-2146411509	/* 0x80105C0B */
#define DA_ERR_ZLIB_ERRNO		-2146411503	/* 0x80105C11 */
#define DA_ERR_ZLIB_STREAM		-2146411502	/* 0x80105C12 */
#define DA_ERR_ZLIB_DATA		-2146411501	/* 0x80105C13 */
#define DA_ERR_ZLIB_MEM			-2146411500	/* 0x80105C14 */
#define DA_ERR_ZLIB_BUF			-2146411499	/* 0x80105C15 */
#define DA_ERR_ZLIB_VERSION		-2146411498	/* 0x80105C16 */

typedef void (*DaProgressCallback)(SceUInt64 current, SceUInt64 total, void *userData);
typedef int (*DaBeforeCallback)(bool *isFatal);
typedef int (*DaFinalCallback)(bool *isFatal, int status);

struct DaFilterPattern {
#if defined(DIRECTORY_ARCHIVE_SKIP_SEALED_KEY)
	explicit DaFilterPattern(const char **paths) : tokens(paths) {}
#endif
	const char **tokens;
};

struct DaFilterList {
#if defined(DIRECTORY_ARCHIVE_SKIP_SEALED_KEY)
	explicit DaFilterList(const DaFilterPattern **items) : patterns(items) {}
#endif
	const DaFilterPattern **patterns;
};

struct DaWhiteListEntry {
	const char *path;			/* +0x00 */
	const char *imagePath;			/* +0x04 */
	const SceMode *dirModes;		/* +0x08 */
	SceUInt32 attr;				/* +0x0C */
	const DaFilterList *skipList;		/* +0x10 */
	const DaFilterList *psidBoundList;	/* +0x14 */
	int enabled;				/* +0x18 */
	DaBeforeCallback fpBefore;		/* +0x1C */
	DaFinalCallback fpFinal;		/* +0x20 */
	int (*fpRestoreBefore)(int attr);	/* +0x24 */
	int (*fpRestoreFinal)(int attr, int res); /* +0x28 */
};

struct DaWhiteList {
	const DaWhiteListEntry **entries;	/* +0x00 */
	SceUInt64 dirSize;			/* +0x08 (naturally 8-byte aligned) */
};

struct DaKeySpec {
	SceUInt8 keyHint[16];			/* +0x00 */
	SceInt32 aesKeyId;			/* +0x10 */
	SceInt32 hmacKeyId;			/* +0x14 */
};

struct DaDirScanner {
	SceInt32 depth;				/* +0x000 */
	SceUID dirFds[64];			/* +0x004 */
	char currentPath[1024];			/* +0x104 */

	int init(const char *topDirectory);
	int final(void);
	void incrementDepth(const char *name);
	void decrementDepth(void);
	int getEntry(SceIoDirent *dirEnt, bool *isEmpty);
	int getDirSize(const char *topDirectory, SceUInt64 *outSize);
};

class DaPipe {
public:
	DaPipe(SceSize ringBufSize, const char *pipeName, int *error);
	~DaPipe();

	int read(void *addr, SceSize size, SceSize *readSize);
	int read2(void *addr, SceSize size, SceSize *readSize);
	int write(const void *addr, SceSize size, SceSize *writtenSize);
	int write2(const void *addr, SceSize size, SceSize *writtenSize);
	int setAndNotifyStatus(int newStatus, int err);
	void getStatus(int *outStatus, int *outError);
	bool isMoreData(SceSize requiredSize);

	RingBuffer *ring;			/* +0x00 */
	SceUID cond;				/* +0x04 */
	SceUID mutex;				/* +0x08 */
	char name[32];				/* +0x0C */
	int status;				/* +0x2C */
	bool waiterActive;			/* +0x30 */
	SceSize dataSize;			/* +0x34 */
	SceSize freeSize;			/* +0x38 */
	int postedError;			/* +0x3C */
	SceUInt64 totalReadSize;		/* +0x40 */
	SceUInt64 totalWrittenSize;		/* +0x48 */
};

/* Public DirectoryArchive API */
int daEncryptDirectory(const char *srcDir, SceUID outFd, SceOff outOffset,
		       const DaKeySpec *keySpec, DaProgressCallback progressCb,
		       void *userData, void *outHash, SceUInt64 *outDirSize);
int daDecryptDirectory(SceUID inFd, const char *dstDir, SceOff inOffset,
		       const DaKeySpec *keySpec, DaProgressCallback progressCb,
		       void *userData, void *outHash);
int daCancelBackup(void);
int daCancelRestore(void);

#endif /* ONLINE_STORAGE_DIRECTORY_ARCHIVE_H */
