/*
 * plus_file_copy.h: Path/SFO helpers and double-buffered recursive FileCopier
 * (0x81023D88..0x810246F8 and 0x8102A060..0x8102AB7C).
 */
#ifndef ONLINE_STORAGE_PLUS_FILE_COPY_H
#define ONLINE_STORAGE_PLUS_FILE_COPY_H

#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <allocator/allocator.h>
#include <file/localfile.h>
#include <buffer/buffer.h>
#include <std/string>

struct SfoHandle;
int sfoOpen(const void *sfo, SceSize size, SfoHandle **handle);
int sfoClose(SfoHandle *handle);
int sfoFindParam(SfoHandle *handle, const char *key, void **param);
int sfoGetParamInfo(SfoHandle *handle, void *param, const char **key, SceSize *length,
		    SceSize *maxLength);
int sfoGetParamValue(SfoHandle *handle, void *param, const void **value);

typedef int (*PlusCopyCancelCallback)(void *userData);

struct PlusFileCopyConfig {
	void *heapCtx;				/* +0x00 */
	PlusCopyCancelCallback cancelCb;	/* +0x04 */
	void *cancelUserData;			/* +0x08 */
	SceUInt32 maxDepth;			/* +0x0C */
	bool createParentDir;			/* +0x10 */
	bool overwrite;				/* +0x11 */
	bool keepTimestamp;			/* +0x12 */
	void *workBuf;				/* +0x14 */
	SceSize workBufSize;			/* +0x18 */
	void *progressCb;			/* +0x1C */
	void *progressUserData;			/* +0x20 */
};

struct PlusSfoLoader {
	paf::common::SharedPtr<paf::Buffer> buffer; /* +0x00 */
	SfoHandle *sfoCtx;			/* +0x08 */
};

class PlusFileCopier {
public:
	PlusFileCopier(const PlusFileCopyConfig *cfg);
	virtual ~PlusFileCopier();

	int copyFile(const SceIoStat *stat);
	int copyDirRecursive(void);
	int copy(const paf::string &srcPath, const paf::string &dstPath, SceUInt64 *outCopied);

	SceIoDirent dirent;			/* +0x008 (0x160 bytes, 8-byte aligned) */
	char srcPathBuf[1024];			/* +0x168 */
	char dstPathBuf[1024];			/* +0x568 */
	PlusCopyCancelCallback cancelCb;	/* +0x968 (2408) */
	void *cancelUserData;			/* +0x96C (2412) */
	bool overwrite;				/* +0x970 (2416) */
	bool keepTimestamp;			/* +0x971 (2417) */
	SceUInt32 maxDepth;			/* +0x974 (2420) */
	SceUInt32 curDepth;			/* +0x978 (2424) */
	void *buffers[2];			/* +0x97C (2428) */
	SceSize bufSize;			/* +0x984 (2436) */
	void *progressCb;			/* +0x988 (2440) */
	SceUInt64 totalBytes;			/* +0x990 (2448, 8-byte aligned) */
	SceUInt64 copiedBytes;			/* +0x998 (2456) */
	void *progressUserData;			/* +0x9A0 (2464) */
	void *heapCtx;				/* +0x9A4 (2468) */
	SceInt32 activeBuf;			/* +0x9A8 (2472) */
	SceInt64 remainingBytes;		/* +0x9B0 (2480, 8-byte aligned) */
	SceInt64 readTotal;			/* +0x9B8 (2488) */
	SceInt64 chunkBytes[2];			/* +0x9C0 (2496) */
};

int plusCheckTitleId(const char *titleId);
int plusCheckPathPrefix(const char *path, const char *prefix);
int plusCheckPathSuffix(const char *path, const char *suffix);
int plusVerifySpsfo(const char *path, void *buf, SceSize *ioSize);
int plusLoadSfoFile(const char *path, PlusSfoLoader *loader, bool verifySpsfo);
void plusCloseSfo(PlusSfoLoader *loader);
int plusGetSfoParam(PlusSfoLoader *loader, const char *key, const void **outVal);
int plusCopyWithBuffer(const char *srcPath, const char *dstPath,
		       PlusCopyCancelCallback cancelCb, void *cancelUserData,
		       void *workBuf, SceSize workBufSize);
int plusCopyPath(const char *srcPath, const char *dstPath,
		 PlusCopyCancelCallback cancelCb, void *cancelUserData);

#endif /* ONLINE_STORAGE_PLUS_FILE_COPY_H */
