/*
 * plus_file_copy.cpp: Path/SFO helpers and double-buffered recursive FileCopier
 * (0x81023D88..0x810246F8 and 0x8102A060..0x8102AB7C).
 */
#include "plus_file_copy.h"

#include <libkernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <dir/dir.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>

extern "C" {
extern int vshSblAuthMgrVerifySpsfo(const char *path, void *sfo, SceSize size);
extern int sceFiosKernelOverlayResolveSync02(SceUID pid, int resolveFlag, const char *inPath,
					     char *outPath, SceSize maxPath);
extern int sceCesUtf8ToUtf32(const char *src, SceSize srcLen, SceSize *outRead, SceUInt32 *outCode);
extern int sceCesUcsContextInit(void *ctx);
extern int sceCesUtf8StrGetUcs2Len(void *ctx, const char *src, SceSize srcLen, SceSize *outRead,
				   SceSize *outChars);
}

#define PLUS_ERR_INVALID_ARG		-2146416448	/* 0x801048C0 */
#define PLUS_ERR_CANCELED		-2146416440	/* 0x801048C8 */
#define PLUS_ERR_NO_MEMORY		-2146416439	/* 0x801048C9 */
#define PLUS_ERR_DEPTH_LIMIT		-2146416427	/* 0x801048D5 */
#define PLUS_ERR_PATH_TOO_LONG		-2146416426	/* 0x801048D6 */
#define PLUS_ERR_TYPE_MISMATCH		-2146416424	/* 0x801048D8 */
#define PLUS_ERR_BAD_TITLE_ID		-2146416411	/* 0x801048E5 */
#define PLUS_ERR_PATH_MISMATCH		-2146416410	/* 0x801048E6 */

struct SceSpsfoHeader {
	SceUInt32 magic;			/* +0x00 ("SCE\0" big-endian) */
	SceUInt32 version;			/* +0x04 */
	SceUInt16 sdkType;			/* +0x08 */
	SceUInt16 headerType;			/* +0x0A (6) */
	SceUInt32 metadataOffset;		/* +0x0C */
	SceUInt64 headerLen;			/* +0x10 */
};

struct SceSpsfoBodyHeader {
	SceUInt32 version;			/* +0x00 */
	SceUInt32 headerSize;			/* +0x04 */
	SceUInt32 dataSize;			/* +0x08 */
};

/* 0x81023D88 */
int plusCheckTitleId(const char *titleId)
{
	if (titleId == NULL)
		return PLUS_ERR_BAD_TITLE_ID;

	SceSize len = 0;
	for (const char *p = titleId; len < 10U && *p != '\0'; ++p)
		++len;
	if (len != 9U)
		return PLUS_ERR_BAD_TITLE_ID;

	for (int i = 0; i < 9; ++i) {
		char c = titleId[i];
		bool isUpper = (c >= 'A' && c <= 'Z');
		bool isDigit = (c >= '0' && c <= '9');
		if (!isUpper && !isDigit)
			return PLUS_ERR_BAD_TITLE_ID;
	}
	return 0;
}

/* 0x81023DFA */
int plusCheckPathPrefix(const char *path, const char *prefix)
{
	char resolvedPath[256];
	char resolvedPrefix[64];
	sce_paf_memset(resolvedPath, 0, sizeof(resolvedPath));
	sce_paf_memset(resolvedPrefix, 0, sizeof(resolvedPrefix));

	if (path == NULL || prefix == NULL)
		return PLUS_ERR_INVALID_ARG;

	SceSize pathLen = 0;
	for (; pathLen < 256U && path[pathLen] != '\0'; ++pathLen)
		;
	if (pathLen > 255U)
		return PLUS_ERR_INVALID_ARG;

	SceSize prefixLen = 0;
	for (; prefixLen < 64U && prefix[prefixLen] != '\0'; ++prefixLen)
		;
	if (prefixLen > 63U)
		return PLUS_ERR_INVALID_ARG;

	SceSize utf8Read = 0;
	SceSize utf8Chars = 0;
	SceUInt32 firstCode = 0;
	int ret = sceCesUtf8ToUtf32(path, pathLen, &utf8Read, &firstCode);
	if (ret == 0) {
		if (utf8Read == 3U && firstCode == 0xFEFFU) {
			ret = PLUS_ERR_PATH_MISMATCH;
		} else {
			SceUInt8 validateCtx[128];
			sceClibMemset(validateCtx, 0, sizeof(validateCtx));
			ret = sceCesUcsContextInit(validateCtx);
			if (ret == 0)
				ret = sceCesUtf8StrGetUcs2Len(validateCtx, path, pathLen, &utf8Read, &utf8Chars);
		}
	}
	if (ret != 0)
		return ret;

	SceUID pid = sceKernelGetProcessId();
	if (pid < 0)
		return pid;

	ret = sceFiosKernelOverlayResolveSync02(pid, 0, path, resolvedPath, 255U);
	if (ret < 0)
		return ret;

	ret = sceFiosKernelOverlayResolveSync02(pid, 0, prefix, resolvedPrefix, 63U);
	if (ret < 0)
		return ret;

	SceSize rPathLen = 0;
	for (; rPathLen < 256U && resolvedPath[rPathLen] != '\0'; ++rPathLen)
		;
	SceSize rPrefLen = 0;
	for (; rPrefLen < 64U && resolvedPrefix[rPrefLen] != '\0'; ++rPrefLen)
		;

	if (rPrefLen > rPathLen)
		return PLUS_ERR_PATH_MISMATCH;
	if (sce_paf_strncmp(resolvedPath, resolvedPrefix, rPrefLen) != 0)
		return PLUS_ERR_PATH_MISMATCH;
	return 0;
}

/* 0x81023F98 */
int plusCheckPathSuffix(const char *path, const char *suffix)
{
	if (path == NULL || suffix == NULL)
		return PLUS_ERR_INVALID_ARG;

	SceSize pathLen = 0;
	for (; pathLen < 256U && path[pathLen] != '\0'; ++pathLen)
		;
	if (pathLen > 255U)
		return PLUS_ERR_INVALID_ARG;

	SceSize sufLen = 0;
	for (; sufLen < 64U && suffix[sufLen] != '\0'; ++sufLen)
		;
	if (sufLen > 63U)
		return PLUS_ERR_INVALID_ARG;

	if (sufLen > pathLen)
		return PLUS_ERR_PATH_MISMATCH;
	for (SceSize i = 0; i < sufLen; ++i) {
		if (path[pathLen - sufLen + i] != suffix[i])
			return PLUS_ERR_PATH_MISMATCH;
	}
	return 0;
}

/* 0x81024040 */
int plusVerifySpsfo(const char *path, void *buf, SceSize *ioSize)
{
	SceSpsfoHeader *hdr = static_cast<SceSpsfoHeader *>(buf);
	SceUInt32 magic = hdr->magic;
	SceUInt32 swapped = ((magic & 0xFFU) << 24) |
			    ((magic & 0xFF00U) << 8) |
			    ((magic & 0xFF0000U) >> 8) |
			    ((magic & 0xFF000000U) >> 24);
	if (swapped != 0x53434500U)
		return -1;
	if (hdr->headerType != 6U)
		return -1;

	SceUInt32 hdrLen = static_cast<SceUInt32>(hdr->headerLen);
	if (*ioSize < hdrLen)
		return -1;

	SceUInt8 *bytes = static_cast<SceUInt8 *>(buf);
	SceSpsfoBodyHeader *body = reinterpret_cast<SceSpsfoBodyHeader *>(&bytes[hdrLen]);
	SceUInt32 dataSize = *ioSize - (hdrLen + body->headerSize);
	if (dataSize > 0x2000000U || body->dataSize != dataSize)
		return -1;

	int ret = vshSblAuthMgrVerifySpsfo(path, buf, *ioSize);
	if (ret >= 0) {
		*ioSize = dataSize;
		return 0;
	}
	return ret;
}

/* 0x810240CE */
int plusLoadSfoFile(const char *path, PlusSfoLoader *loader, bool verifySpsfo)
{
	paf::LocalFileStat stat;
	int err = paf::LocalFile::Getstat(path, &stat);
	if (err < 0)
		return err;

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (err < 0)
		return err;

	loader->buffer = paf::MallocBuffer::Allocate(static_cast<SceSize>(stat.st_size));
	if (loader->buffer.get() == NULL)
		return -1;

	err = file->Read(loader->buffer->GetAddr(), loader->buffer->GetSize());
	file->Close();
	if (err < 0)
		return err;

	if (verifySpsfo) {
		SceSize sz = loader->buffer->GetSize();
		err = plusVerifySpsfo(path, loader->buffer->GetAddr(), &sz);
	}

	err = sfoOpen(loader->buffer->GetAddr(), loader->buffer->GetSize(), &loader->sfoCtx);
	return (err >= 0) ? 0 : err;
}

/* 0x81024506 */
void plusCloseSfo(PlusSfoLoader *loader)
{
	sfoClose(loader->sfoCtx);
}

/* 0x81024510 */
int plusGetSfoParam(PlusSfoLoader *loader, const char *key, const void **outVal)
{
	void *param = NULL;
	int ret = sfoFindParam(loader->sfoCtx, key, &param);
	if (ret < 0)
		return ret;

	const char *foundKey = NULL;
	SceSize len = 0;
	SceSize maxLen = 0;
	ret = sfoGetParamInfo(loader->sfoCtx, param, &foundKey, &len, &maxLen);
	if (ret < 0)
		return ret;
	if (maxLen < len)
		return -1;

	ret = sfoGetParamValue(loader->sfoCtx, param, outVal);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8102458C */
int plusCopyWithBuffer(const char *srcPath, const char *dstPath,
		       PlusCopyCancelCallback cancelCb, void *cancelUserData,
		       void *workBuf, SceSize workBufSize)
{
	PlusFileCopyConfig cfg;
	cfg.heapCtx = NULL;
	cfg.cancelCb = cancelCb;
	cfg.cancelUserData = cancelUserData;
	cfg.maxDepth = 128;
	cfg.createParentDir = false;
	cfg.overwrite = false;
	cfg.keepTimestamp = false;
	cfg.workBuf = workBuf;
	cfg.workBufSize = workBufSize;
	cfg.progressCb = NULL;
	cfg.progressUserData = NULL;

	PlusFileCopier *copier = new PlusFileCopier(&cfg);
	if (copier == NULL)
		return PLUS_ERR_NO_MEMORY;

	SceUInt64 copied = 0;
	paf::string srcStr(srcPath);
	paf::string dstStr(dstPath);
	int ret = copier->copy(srcStr, dstStr, &copied);
	delete copier;
	return ret;
}

/* 0x810246A4 */
int plusCopyPath(const char *srcPath, const char *dstPath,
		 PlusCopyCancelCallback cancelCb, void *cancelUserData)
{
	SceUInt8 *buf = new SceUInt8[0x8000];
	if (buf == NULL)
		return PLUS_ERR_NO_MEMORY;
	int ret = plusCopyWithBuffer(srcPath, dstPath, cancelCb, cancelUserData, buf, 0x8000);
	delete[] buf;
	return (ret >= 0) ? 0 : ret;
}

/* 0x8102A842 */
static __attribute__((noinline)) int plusAppendPathComponent(char *dst, SceSize dstMax, const char *name, SceSize nameMax)
{
	SceSize dstLen = 0;
	if (dst != NULL) {
		for (; dstLen < dstMax && dst[dstLen] != '\0'; ++dstLen)
			;
	}
	SceSize nameLen = 0;
	if (name != NULL) {
		for (; nameLen < nameMax && name[nameLen] != '\0'; ++nameLen)
			;
	}
	if (dstMax <= dstLen + nameLen + 1U)
		return PLUS_ERR_PATH_TOO_LONG;
	sce_paf_strncat(dst, "/", 1U);
	sce_paf_strncat(dst, name, nameLen);
	return 0;
}

/* 0x8102A060 */
PlusFileCopier::PlusFileCopier(const PlusFileCopyConfig *cfg)
{
	cancelCb = cfg->cancelCb;
	cancelUserData = cfg->cancelUserData;
	overwrite = cfg->overwrite;
	keepTimestamp = cfg->keepTimestamp;
	maxDepth = cfg->maxDepth;
	curDepth = 0;
	bufSize = 4096;
	progressCb = cfg->progressCb;
	totalBytes = 0;
	copiedBytes = 0;
	progressUserData = cfg->progressUserData;
	heapCtx = cfg->heapCtx;
	activeBuf = 0;
	remainingBytes = 0;
	readTotal = 0;

	sce_paf_memset(&dirent, 0, sizeof(dirent));
	sce_paf_memset(srcPathBuf, 0, sizeof(srcPathBuf));
	sce_paf_memset(dstPathBuf, 0, sizeof(dstPathBuf));
	sce_paf_memset(buffers, 0, sizeof(buffers));
	sce_paf_memset(chunkBytes, 0, sizeof(chunkBytes));

	if (heapCtx != NULL) {
		buffers[0] = static_cast<paf::memory::HeapAllocator *>(heapCtx)->sce_paf_malloc(bufSize);
		buffers[1] = static_cast<paf::memory::HeapAllocator *>(heapCtx)->sce_paf_malloc(bufSize);
	} else if (cfg->workBuf != NULL) {
		SceSize half = cfg->workBufSize >> 1;
		SceUInt8 *base = static_cast<SceUInt8 *>(cfg->workBuf);
		buffers[0] = base;
		bufSize = half;
		buffers[1] = &base[half];
	}
}

/* 0x8102A164 / 0x8102A1A4 */
PlusFileCopier::~PlusFileCopier()
{
	if (heapCtx != NULL) {
		if (buffers[0] != NULL)
			static_cast<paf::memory::HeapAllocator *>(heapCtx)->sce_paf_free(buffers[0]);
		if (buffers[1] != NULL)
			static_cast<paf::memory::HeapAllocator *>(heapCtx)->sce_paf_free(buffers[1]);
	} else {
		sce_paf_memset(buffers, 0, sizeof(buffers));
	}
}

/* 0x8102A1EA */
int PlusFileCopier::copyFile(const SceIoStat *stat)
{
	int err = 0;
	paf::common::SharedPtr<paf::File> srcFile =
		paf::LocalFile::Open(srcPathBuf, 1, 0, &err);
	if (srcFile.get() == NULL || err < 0)
		return err;

	paf::common::SharedPtr<paf::File> dstFile =
		paf::LocalFile::Open(dstPathBuf, 1539, 6, &err);
	if (dstFile.get() == NULL || err < 0) {
		srcFile->Close();
		return err;
	}

	activeBuf = 0;
	remainingBytes = stat->st_size;
	readTotal = 0;
	sce_paf_memset(chunkBytes, 0, sizeof(chunkBytes));

	chunkBytes[activeBuf] = static_cast<SceInt64>(bufSize);
	if (remainingBytes < chunkBytes[activeBuf])
		chunkBytes[activeBuf] = remainingBytes;

	int r = srcFile->Read(buffers[activeBuf], static_cast<SceSize>(chunkBytes[activeBuf]));
	if (r < 0) {
		err = r;
		SceInt64 asyncRes = 0;
		srcFile->WaitAsync(&asyncRes);
		srcFile->Close();
		dstFile->Close();
		return err;
	}

	SceInt64 firstChunk = chunkBytes[activeBuf];
	copiedBytes += static_cast<SceUInt64>(firstChunk);
	readTotal += firstChunk;
	remainingBytes -= firstChunk;
	activeBuf ^= 1;
	chunkBytes[activeBuf] = static_cast<SceInt64>(bufSize);

	while (remainingBytes > 0) {
		if (remainingBytes < chunkBytes[activeBuf])
			chunkBytes[activeBuf] = remainingBytes;
		int readAsyncRet = srcFile->ReadAsync(buffers[activeBuf],
						      static_cast<SceSize>(chunkBytes[activeBuf]));
		activeBuf ^= 1;
		if (cancelCb != NULL && cancelCb(cancelUserData) != 0) {
			err = PLUS_ERR_CANCELED;
			break;
		}
		int w = dstFile->Write(buffers[activeBuf], static_cast<SceSize>(chunkBytes[activeBuf]));
		if (w < 0) {
			err = w;
			break;
		}
		if (cancelCb != NULL && cancelCb(cancelUserData) != 0) {
			err = PLUS_ERR_CANCELED;
			break;
		}
		copiedBytes += static_cast<SceUInt64>(chunkBytes[activeBuf]);
		if (readAsyncRet != 0) {
			err = readAsyncRet;
			break;
		}
		SceInt64 asyncRes = 0;
		err = srcFile->WaitAsync(&asyncRes);
		if (err < 0 || asyncRes < 0) {
			if (asyncRes < 0)
				err = static_cast<int>(asyncRes);
			break;
		}
		SceInt64 prevChunk = chunkBytes[activeBuf ^ 1];
		copiedBytes += static_cast<SceUInt64>(prevChunk);
		readTotal += prevChunk;
		remainingBytes -= chunkBytes[activeBuf];
	}

	if (err >= 0) {
		activeBuf ^= 1;
		int w = dstFile->Write(buffers[activeBuf], static_cast<SceSize>(chunkBytes[activeBuf]));
		if (w < 0) {
			err = w;
		} else {
			copiedBytes += static_cast<SceUInt64>(chunkBytes[activeBuf]);
			srcFile->Close();
			srcFile.reset();
			dstFile->Close();
			dstFile.reset();
			return 0;
		}
	}

	if (srcFile.get() != NULL) {
		SceInt64 asyncRes = 0;
		srcFile->WaitAsync(&asyncRes);
		srcFile->Close();
	}
	if (dstFile.get() != NULL)
		dstFile->Close();
	return err;
}

/* 0x8102A8B8 */
int PlusFileCopier::copyDirRecursive(void)
{
	if (maxDepth < curDepth)
		return PLUS_ERR_DEPTH_LIMIT;
	++curDepth;

	SceUID dfd = sceIoDopen(srcPathBuf);
	if (dfd < 0)
		return dfd;

	for (;;) {
		int r = sceIoDread(dfd, &dirent);
		if (r == 0) {
			sceIoDclose(dfd);
			--curDepth;
			return 0;
		}
		if (r < 0) {
			sceIoDclose(dfd);
			return r;
		}
		if (cancelCb != NULL && cancelCb(cancelUserData) != 0) {
			sceIoDclose(dfd);
			return PLUS_ERR_CANCELED;
		}

		if ((dirent.d_stat.st_mode & 0x1000) != 0) {
			if ((dirent.d_name[0] == '.' && dirent.d_name[1] == '\0') ||
			    (dirent.d_name[0] == '.' && dirent.d_name[1] == '.' && dirent.d_name[2] == '\0')) {
				continue;
			}
			int ret = plusAppendPathComponent(srcPathBuf, sizeof(srcPathBuf),
							  dirent.d_name, sizeof(dirent.d_name));
			if (ret < 0) {
				sceIoDclose(dfd);
				return ret;
			}
			ret = plusAppendPathComponent(dstPathBuf, sizeof(dstPathBuf),
						      dirent.d_name, sizeof(dirent.d_name));
			if (ret < 0) {
				sceIoDclose(dfd);
				return ret;
			}
			ret = sceIoMkdir(dstPathBuf, 6);
			if (ret < 0 && ret != static_cast<int>(0x80010011)) {
				sceIoDclose(dfd);
				return ret;
			}
			ret = copyDirRecursive();
			if (ret < 0) {
				sceIoDclose(dfd);
				return ret;
			}
		} else {
			int ret = plusAppendPathComponent(srcPathBuf, sizeof(srcPathBuf),
							  dirent.d_name, sizeof(dirent.d_name));
			if (ret < 0) {
				sceIoDclose(dfd);
				return ret;
			}
			ret = plusAppendPathComponent(dstPathBuf, sizeof(dstPathBuf),
						      dirent.d_name, sizeof(dirent.d_name));
			if (ret < 0) {
				sceIoDclose(dfd);
				return ret;
			}
			ret = copyFile(&dirent.d_stat);
			if (ret < 0) {
				sceIoDclose(dfd);
				return ret;
			}
		}
		*sce_paf_strrchr(srcPathBuf, '/') = '\0';
		*sce_paf_strrchr(dstPathBuf, '/') = '\0';
	}
}

/* 0x8102AA86 */
int PlusFileCopier::copy(const paf::string &srcPath, const paf::string &dstPath, SceUInt64 *outCopied)
{
	(void)outCopied;
	sce_paf_strncpy(srcPathBuf, srcPath.c_str(), sizeof(srcPathBuf) - 1U);
	srcPathBuf[sizeof(srcPathBuf) - 1U] = '\0';
	sce_paf_strncpy(dstPathBuf, dstPath.c_str(), sizeof(dstPathBuf) - 1U);
	dstPathBuf[sizeof(dstPathBuf) - 1U] = '\0';

	if (buffers[0] == NULL || buffers[1] == NULL)
		return PLUS_ERR_NO_MEMORY;

	SceIoStat srcStat;
	int ret = sceIoGetstat(srcPathBuf, &srcStat);
	if (ret < 0)
		return ret;

	SceIoStat dstStat;
	int dstExists = sceIoGetstat(dstPathBuf, &dstStat);
	if (overwrite != 0) {
		if ((dstStat.st_mode & 0x2000) != 0)
			sceIoRemove(dstPath.c_str());
		else
			paf::Dir::RemoveRecursive(dstPath.c_str());
	} else {
		if (dstExists == 0 && ((dstStat.st_mode ^ srcStat.st_mode) & 0xF000) != 0)
			return PLUS_ERR_TYPE_MISMATCH;
	}

	if ((srcStat.st_mode & 0x2000) != 0) {
		ret = copyFile(&srcStat);
		return (ret < 0) ? ret : 0;
	}
	if (!paf::LocalFile::Exists(dstPath.c_str())) {
		ret = paf::Dir::CreateRecursive(dstPath.c_str(), 6);
		if (ret < 0)
			return ret;
	}
	ret = copyDirRecursive();
	return (ret < 0) ? ret : 0;
}
