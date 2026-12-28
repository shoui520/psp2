/*
 * directory_archive.cpp: DirectoryArchive encrypted tar+zlib streaming pipeline
 * (0x8101F7A8..0x81023D88 and 0x810246F8..0x810251D0).
 */
extern "C" {
#include <kernel/openpsid.h>
}
#include "directory_archive.h"

#include <libkernel/libkernel.h>
#include <kernel/sysmem.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <sbl/ss_mgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>
#include <zlib.h>

#define DA_PIPE_SIZE		0x10000
#define DA_CRYPT_CHUNK_SIZE	0x4000
#define DA_IO_CHUNK_SIZE	0x8000
#define DA_DEFLATE_STATE_SIZE	5828
#define DA_DMAC5_AES_CBC_ENC	9
#define DA_DMAC5_AES_CBC_DEC	10
#define DA_DMAC5_HMAC_SHA256	51
#define DA_DMAC5_HMAC_INIT	1024
#define DA_DMAC5_HMAC_FINAL	2048
#define DA_DMAC5_HMAC_UPDATE	3072

#define DA_PRINT_ERROR(fn, line) \
	sceClibPrintf("ERROR DirectoryArchive(%s %d):\n\t", fn, line)
#define DA_PRINT_WARN(fn, line) \
	sceClibPrintf("WARNING DirectoryArchive(%s %d):\n\t", fn, line)
#define DA_PRINT_MSG(fn, line) \
	sceClibPrintf("MSG DirectoryArchive(%s %d):\n\t", fn, line)

struct DaDmac5Param {
	const void *src;
	void *dst;
	SceSize size;
	const void *key;
	SceSize keyBits;
	void *ivOrCtx;
};

#if defined(DIRECTORY_ARCHIVE_SKIP_SEALED_KEY)
static const char *s_daSkipTokens[] = { "sce_sys/sealedkey", NULL };
static const DaFilterPattern s_daSkipPattern(s_daSkipTokens);
static const DaFilterPattern *s_daSkipPatterns[] = { &s_daSkipPattern, NULL };
static const DaFilterList s_daSkipList(s_daSkipPatterns);
#else
/* 0x8103CB08 / 0x8103CB0C */
static __attribute__((noinline)) void daSetProgressCallback(DaProgressCallback *dst, DaProgressCallback cb)
{
	*dst = cb;
}

static __attribute__((noinline)) void daSetProgressUserData(void **dst, void *ud)
{
	*dst = ud;
}

#endif

struct DaTarTreeArg {
	const DaWhiteList *whiteList;
	DaPipe *outPipe;
};

struct DaCompressArg {
	int mode;
	DaPipe *inPipe;
	DaPipe *outPipe;
	SceUInt64 totalSize;
	DaProgressCallback progressCb;
	void *userData;
};

struct DaCryptArg {
	DaPipe *inPipe;
	DaPipe *outPipe;
	const void *keyHint;
	SceSize keyHintSize;
	void *outDigest;
	SceInt32 aesKeyId;
	SceInt32 hmacKeyId;
};

struct DaTargetSaveArg {
	DaPipe *inPipe;
	SceUID fd;
	SceOff offset;
	SceUInt64 *outWrittenSize;
};

struct DaTargetLoadArg {
	DaPipe *outPipe;
	SceUID fd;
	SceOff offset;
};

struct DaDecompressArg {
	int mode;
	DaPipe *inPipe;
	DaPipe *outPipe;
};

struct DaRestoreTreeArg {
	const char *dstDir;
	SceUInt64 tarVersion;
	DaPipe *inPipe;
	DaProgressCallback progressCb;
	void *userData;
};

/* Global pipeline state (0x81080E10..0x81080E34) */
static SceUInt32 s_daStateFlags = 0;
static SceUInt32 s_daCancelFlags = 0;
static SceUInt64 s_daBackupReadTotal = 0;
static SceUInt64 s_daBackupEstTotal = 0;
static SceUInt64 s_daRestoreReadTotal = 0;
static SceUInt64 s_daRestoreFileTotal = 0;
static SceUInt32 s_daBackupFlag = 0;

/* Default whitelist templates (0x81053390, 0x810533BC) */
static const DaWhiteListEntry s_daDefaultEncryptEntry = {
#if defined(DIRECTORY_ARCHIVE_SKIP_SEALED_KEY)
	NULL, NULL, 0, 0, &s_daSkipList, NULL, 1, NULL, NULL, 0, 0
#else
	NULL, NULL, 0, 0, NULL, NULL, 0, NULL, NULL, 0, 0
#endif
};
static const DaWhiteListEntry s_daDefaultDecryptEntry = {
	NULL, NULL, 0, 0, NULL, NULL, 0, NULL, NULL, 0, 0
};

/* Crypt/HMAC globals (0x81070D30..0x81070DAC) */
#if !defined(DIRECTORY_ARCHIVE_SHARED_BUFFERS)
static SceUInt8 s_daCryptBufStorage[DA_CRYPT_CHUNK_SIZE + 64];
#endif
static SceUInt8 s_daAesIv[16];
static const void *s_daAesKey = NULL;
static SceSize s_daAesKeyBits = 0;
static SceInt32 s_daAesKeyId = 0;
static SceUInt8 s_daHmacCtx[40];
static SceUInt8 s_daHmacResult[40];
static const void *s_daHmacKey = NULL;
static SceSize s_daHmacKeyBits = 0;
static SceInt32 s_daHmacKeyId = 0;
static SceUInt8 s_daHmacStarted = 0;

SceSize daAlignUp(SceSize value, SceSize align)
{
	return (value + align - 1U) / align * align;
}

#if defined(DIRECTORY_ARCHIVE_SHARED_BUFFERS)
extern SceUInt8 *s_daCryptBuf;
#else
static SceUInt8 *s_daCryptBuf = reinterpret_cast<SceUInt8 *>(
	daAlignUp(reinterpret_cast<SceSize>(s_daCryptBufStorage), 64U));
#endif

/* TargetFile I/O buffer (0x81070DB0) */
static SceUInt8 s_daTargetIoBuf[DA_IO_CHUNK_SIZE];

/* Tar globals (0x810533EC..0x810533F0, 0x81078DC0..0x81078DD0) */
static TarHeader *s_daTarHeader = NULL;
static TarTailer *s_daTarTailer = NULL;
#if defined(DIRECTORY_ARCHIVE_SHARED_BUFFERS)
extern SceUInt8 *s_daTarBuf;
#else
static SceUInt8 s_daTarBufStorage[DA_IO_CHUNK_SIZE + 64];
static SceUInt8 *s_daTarBuf = reinterpret_cast<SceUInt8 *>(
	daAlignUp(reinterpret_cast<SceSize>(s_daTarBufStorage), 64U));
#endif
static SceUInt64 s_daRestoredBytes = 0;

/* Zlib compress/decompress buffers (0x81080E38..0x8108EA04) */
static SceInt32 s_daZlibStateUsed = 0;
static SceUInt8 s_daZlibOutBuf[DA_CRYPT_CHUNK_SIZE];
static SceUInt8 s_daZlibStateBuf[DA_DEFLATE_STATE_SIZE];
static SceUInt8 s_daZlibCopyBuf[DA_CRYPT_CHUNK_SIZE];
static SceUInt8 s_daZlibInBuf[DA_CRYPT_CHUNK_SIZE];

/* Forward declarations */
static int daBackupImage(const DaWhiteList *whiteList, SceUID outFd, SceOff outOffset,
			 SceUInt64 *outWrittenSize, SceUInt64 dirSize, const DaKeySpec *keySpec,
			 DaProgressCallback progressCb, void *userData, void *outHash,
			 bool *hasIoError, SceUInt64 *outSize2, int reserved, int compressMode);
static int daBackup(const DaWhiteList *whiteList, SceUID outFd, SceOff outOffset,
		    SceUInt64 dirSize, const DaKeySpec *keySpec, DaProgressCallback progressCb,
		    void *userData, void *outHash, SceUInt64 *outWrittenSize, bool *hasIoError);
static int daRestoreImage(int reserved, const char *dstDir, SceUID inFd, SceOff inOffset,
			  const DaKeySpec *keySpec, DaProgressCallback progressCb,
			  void *userData, void *outHash, const DaWhiteList *whiteList);
static int daRestore(int reserved, const char *dstDir, SceUID inFd, SceOff inOffset,
		     const DaKeySpec *keySpec, DaProgressCallback progressCb,
		     void *userData, void *outHash, const DaWhiteList *whiteList);
static int daTarTreeThread(SceSize argSize, void *argp);
static int daRestoreTreeThread(SceSize argSize, void *argp);
static int daEncryptThread(SceSize argSize, void *argp);
static int daDecryptThread(SceSize argSize, void *argp);
static int daTargetFileSaveThread(SceSize argSize, void *argp);
static int daTargetFileLoadThread(SceSize argSize, void *argp);
static int daCompressThread(SceSize argSize, void *argp);
static int daDecompressThread(SceSize argSize, void *argp);
static int daLaunchThread(const char *threadName, SceKernelThreadEntry entry,
			  SceUID *outThreadId, void *args, int prioDelta, int cpuAffinity);
static int daMatchFilterList(const DaFilterList *filterList, const char *path);
static int daPreCheck(const DaWhiteList *whiteList, SceUInt32 flags);

static inline int daZlibToErr(int err)
{
	switch (err) {
	case Z_OK:
		return 0;
	case Z_ERRNO:
		return DA_ERR_ZLIB_ERRNO;
	case Z_STREAM_ERROR:
		return DA_ERR_ZLIB_STREAM;
	case Z_DATA_ERROR:
		return DA_ERR_ZLIB_DATA;
	case Z_MEM_ERROR:
		return DA_ERR_ZLIB_MEM;
	case Z_BUF_ERROR:
		return DA_ERR_ZLIB_BUF;
	case Z_VERSION_ERROR:
		return DA_ERR_ZLIB_VERSION;
	default:
		return err;
	}
}

/* 0x8101F7A8 */
int daEncryptDirectory(const char *srcDir, SceUID outFd, SceOff outOffset,
		       const DaKeySpec *keySpec, DaProgressCallback progressCb,
		       void *userData, void *outHash, SceUInt64 *outDirSize)
{
	DaDirScanner scanner;
	scanner.depth = 0;
	scanner.dirFds[0] = -1;
	scanner.currentPath[0] = '\0';

	SceUInt64 dirSize = 0;
	int ret = scanner.getDirSize(srcDir, &dirSize);
	if (ret != 0) {
		DA_PRINT_ERROR("encryptDirectory", 107);
		sceClibPrintf("GetDirSize() returned %#x.\n", ret);
		return ret;
	}

	DaWhiteListEntry entry = s_daDefaultEncryptEntry;
	entry.path = srcDir;
	const DaWhiteListEntry *entries[2] = { &entry, NULL };
	DaWhiteList whiteList;
	whiteList.entries = entries;
	whiteList.dirSize = dirSize;

	bool hasIoError = false;
	SceUInt64 writtenSize = 0;
	ret = daBackup(&whiteList, outFd, outOffset, dirSize, keySpec,
		       progressCb, userData, outHash, &writtenSize, &hasIoError);
	if (outDirSize != NULL)
		*outDirSize = whiteList.dirSize;
	return ret;
}

/* 0x8101F8A4 */
int daDecryptDirectory(SceUID inFd, const char *dstDir, SceOff inOffset,
		       const DaKeySpec *keySpec, DaProgressCallback progressCb,
		       void *userData, void *outHash)
{
	DaWhiteListEntry entry = s_daDefaultDecryptEntry;
	entry.imagePath = dstDir;
	const DaWhiteListEntry *entries[2] = { &entry, NULL };
	DaWhiteList whiteList;
	whiteList.entries = entries;
	whiteList.dirSize = 0;

	return daRestore(0, dstDir, inFd, inOffset, keySpec, progressCb,
			 userData, outHash, &whiteList);
}

/* 0x8101F920 */
static int daBackupImage(const DaWhiteList *whiteList, SceUID outFd, SceOff outOffset,
			 SceUInt64 *outWrittenSize, SceUInt64 dirSize, const DaKeySpec *keySpec,
			 DaProgressCallback progressCb, void *userData, void *outHash,
			 bool *hasIoError, SceUInt64 *outSize2, int reserved, int compressMode)
{
	(void)outWrittenSize;
	(void)reserved;
	SceUID tarThid = 0;
	SceUID compThid = 0;
	SceUID encThid = 0;
	SceUID saveThid = 0;
	int stat = 0;

	if (whiteList == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "DABackupImage", 230, "whiteList");
		for (;;)
			;
	}

	s_daBackupEstTotal = dirSize;
	s_daStateFlags |= 2U;

	if (hasIoError == NULL) {
		DA_PRINT_ERROR("DABackupImage", 236);
		sceClibPrintf("hasIoError=%p.\n", static_cast<void *>(NULL));
		s_daStateFlags &= ~2U;
		return DA_ERR_INVALID_ARG;
	}

	*hasIoError = false;
	stat = daPreCheck(whiteList, static_cast<SceUInt32>(dirSize));
	if (stat != 0) {
		s_daStateFlags &= ~2U;
		return stat;
	}

	if (progressCb != NULL)
		progressCb(0, 0, userData);

	DaPipe *pipe0 = new DaPipe(DA_PIPE_SIZE, "pipe0", &stat);
	if (pipe0 == NULL) {
		DA_PRINT_ERROR("DABackupImage", 256);
		sceClibPrintf("new(Pipe) failed(%#x).\n", stat);
		s_daStateFlags &= ~2U;
		return 12;
	}

	DaPipe *pipe1 = new DaPipe(DA_PIPE_SIZE, "pipe1", &stat);
	if (pipe1 == NULL) {
		DA_PRINT_ERROR("DABackupImage", 262);
		sceClibPrintf("new(Pipe) failed(%#x).\n", stat);
		s_daStateFlags &= ~2U;
		return 12;
	}

	DaPipe *pipe2 = new DaPipe(DA_PIPE_SIZE, "pipe2", &stat);
	if (pipe2 == NULL) {
		DA_PRINT_ERROR("DABackupImage", 268);
		sceClibPrintf("new(Pipe) failed(%#x).\n", stat);
		s_daStateFlags &= ~2U;
		return 12;
	}

	DaTarTreeArg tarArg;
	tarArg.whiteList = whiteList;
	tarArg.outPipe = pipe0;
	stat = daLaunchThread("SceDirectoryArchiveTarTree", daTarTreeThread, &tarThid, &tarArg, 0, 0);
	if (stat == 0) {
		DaCompressArg compArg;
		compArg.mode = compressMode;
		compArg.inPipe = pipe0;
		compArg.outPipe = pipe1;
		compArg.totalSize = dirSize;
#if defined(DIRECTORY_ARCHIVE_SKIP_SEALED_KEY)
		compArg.progressCb = progressCb;
		compArg.userData = userData;
#else
		daSetProgressCallback(&compArg.progressCb, progressCb);
		daSetProgressUserData(&compArg.userData, userData);
#endif
		stat = daLaunchThread("SceDirectoryArchiveCompress", daCompressThread,
				      &compThid, &compArg, 0, 0);
		if (stat == 0) {
			DaCryptArg cryptArg;
			cryptArg.inPipe = pipe1;
			cryptArg.outPipe = pipe2;
			cryptArg.keyHint = keySpec->keyHint;
			cryptArg.keyHintSize = 16;
			cryptArg.outDigest = outHash;
			cryptArg.aesKeyId = keySpec->aesKeyId;
			cryptArg.hmacKeyId = keySpec->hmacKeyId;
			stat = daLaunchThread("SceDirectoryArchiveEncrypt", daEncryptThread,
					      &encThid, &cryptArg, 0, 0);
			if (stat == 0) {
				DaTargetSaveArg saveArg;
				saveArg.inPipe = pipe2;
				saveArg.fd = outFd;
				saveArg.offset = outOffset;
				saveArg.outWrittenSize = outSize2;
				stat = daLaunchThread("SceDirectoryArchiveTargetFileSave",
						      daTargetFileSaveThread, &saveThid, &saveArg, 0, 0);
				if (stat == 0) {
					int w = sceKernelWaitThreadEnd(tarThid, &stat, NULL);
					if (w < 0) {
						DA_PRINT_ERROR("DABackupImage", 345);
						sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
					} else {
						w = sceKernelWaitThreadEnd(compThid, &stat, NULL);
						if (w < 0) {
							DA_PRINT_ERROR("DABackupImage", 351);
							sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
						} else {
							w = sceKernelWaitThreadEnd(encThid, &stat, NULL);
							if (w < 0) {
								DA_PRINT_ERROR("DABackupImage", 357);
								sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
							} else {
								w = sceKernelWaitThreadEnd(saveThid, &stat, NULL);
								if (w < 0) {
									DA_PRINT_ERROR("DABackupImage", 363);
									sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
								}
							}
						}
					}
				}
			}
		}
	}

	if (tarThid > 0) {
		int d = sceKernelDeleteThread(tarThid);
		if (d < 0) {
			DA_PRINT_WARN("DABackupImage", 374);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", tarThid, d);
		}
	}
	if (compThid > 0) {
		int d = sceKernelDeleteThread(compThid);
		if (d < 0) {
			DA_PRINT_WARN("DABackupImage", 382);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", compThid, d);
		}
	}
	if (encThid > 0) {
		int d = sceKernelDeleteThread(encThid);
		if (d < 0) {
			DA_PRINT_WARN("DABackupImage", 390);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", encThid, d);
		}
	}
	if (saveThid > 0) {
		int d = sceKernelDeleteThread(saveThid);
		if (d < 0) {
			DA_PRINT_WARN("DABackupImage", 398);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", saveThid, d);
		}
	}

	delete pipe0;
	delete pipe1;
	delete pipe2;
	s_daStateFlags &= ~2U;
	return stat;
}

/* 0x8101FE2A */
static int daBackup(const DaWhiteList *whiteList, SceUID outFd, SceOff outOffset,
		    SceUInt64 dirSize, const DaKeySpec *keySpec, DaProgressCallback progressCb,
		    void *userData, void *outHash, SceUInt64 *outWrittenSize, bool *hasIoError)
{
	SceUInt64 writtenSize = 0;
	s_daBackupFlag = 0;
	s_daStateFlags = 1;
	s_daCancelFlags = 0;
	if (whiteList == NULL) {
		DA_PRINT_ERROR("DABackup", 447);
		sceClibPrintf("wrong argument: whiteList=%p\n", static_cast<void *>(NULL));
		s_daCancelFlags = 0;
		s_daStateFlags &= ~1U;
		return DA_ERR_INVALID_ARG;
	}
	s_daBackupReadTotal = 0;
	int ret = daBackupImage(whiteList, outFd, outOffset, &writtenSize, dirSize, keySpec,
				progressCb, userData, outHash, hasIoError, &writtenSize, 0, 0);
	if (ret != 0) {
		DA_PRINT_ERROR("DABackup", 462);
		sceClibPrintf("BRBackupImage returned %#x.\n", ret);
	} else if (outWrittenSize != NULL) {
		*outWrittenSize = writtenSize;
	}
	s_daCancelFlags = 0;
	s_daStateFlags &= ~1U;
	return ret;
}

/* 0x8101FF84 */
static int daRestoreImage(int reserved, const char *dstDir, SceUID inFd, SceOff inOffset,
			  const DaKeySpec *keySpec, DaProgressCallback progressCb,
			  void *userData, void *outHash, const DaWhiteList *whiteList)
{
	(void)reserved;
	SceUID loadThid = 0;
	SceUID decThid = 0;
	SceUID decompThid = 0;
	SceUID treeThid = 0;
	int stat = 0;

	s_daStateFlags |= 0x20U;
	stat = daPreCheck(whiteList, s_daStateFlags);
	if (stat != 0) {
		s_daStateFlags &= ~0x20U;
		return stat;
	}

	if (progressCb != NULL)
		progressCb(0, 0, userData);

	DaPipe *pipe0 = new DaPipe(DA_PIPE_SIZE, "pipe0", &stat);
	if (pipe0 == NULL) {
		DA_PRINT_ERROR("DARestoreImage", 507);
		sceClibPrintf("new(Pipe) failed(%#x).\n", stat);
		s_daStateFlags &= ~0x20U;
		return 12;
	}

	DaPipe *pipe1 = new DaPipe(DA_PIPE_SIZE, "pipe1", &stat);
	if (pipe1 == NULL) {
		DA_PRINT_ERROR("DARestoreImage", 513);
		sceClibPrintf("new(Pipe) failed(%#x).\n", stat);
		s_daStateFlags &= ~0x20U;
		return 12;
	}

	DaPipe *pipe2 = new DaPipe(DA_PIPE_SIZE, "pipe2", &stat);
	if (pipe2 == NULL) {
		DA_PRINT_ERROR("DARestoreImage", 519);
		sceClibPrintf("new(Pipe) failed(%#x).\n", stat);
		s_daStateFlags &= ~0x20U;
		return 12;
	}

	DaTargetLoadArg loadArg;
	loadArg.outPipe = pipe0;
	loadArg.fd = inFd;
	loadArg.offset = inOffset;
	stat = daLaunchThread("SceDirectoryArchiveReceiveTargetFileAccess",
			      daTargetFileLoadThread, &loadThid, &loadArg, 0, 0);
	if (stat == 0) {
		DaCryptArg cryptArg;
		cryptArg.inPipe = pipe0;
		cryptArg.outPipe = pipe1;
		cryptArg.keyHint = keySpec->keyHint;
		cryptArg.keyHintSize = 16;
		cryptArg.outDigest = outHash;
		cryptArg.aesKeyId = keySpec->aesKeyId;
		cryptArg.hmacKeyId = keySpec->hmacKeyId;
		stat = daLaunchThread("SceDirectoryArchiveDecrypt", daDecryptThread,
				      &decThid, &cryptArg, 0, 0);
		if (stat == 0) {
			DaDecompressArg decompArg;
			decompArg.mode = 0;
			decompArg.inPipe = pipe1;
			decompArg.outPipe = pipe2;
			stat = daLaunchThread("SceDirectoryArchiveDecompress", daDecompressThread,
					      &decompThid, &decompArg, 0, 0);
			if (stat == 0) {
				DaRestoreTreeArg treeArg;
				treeArg.dstDir = dstDir;
				treeArg.tarVersion = 2ULL;
				treeArg.inPipe = pipe2;
				treeArg.progressCb = progressCb;
				treeArg.userData = userData;
				stat = daLaunchThread("SceDirectoryArchiveTree", daRestoreTreeThread,
						      &treeThid, &treeArg, 0, 0);
				if (stat == 0) {
					int w = sceKernelWaitThreadEnd(loadThid, &stat, NULL);
					if (w != 0) {
						DA_PRINT_ERROR("DARestoreImage", 600);
						sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
					} else {
						w = sceKernelWaitThreadEnd(decThid, &stat, NULL);
						if (w != 0) {
							DA_PRINT_ERROR("DARestoreImage", 606);
							sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
						} else {
							w = sceKernelWaitThreadEnd(decompThid, &stat, NULL);
							if (w != 0) {
								DA_PRINT_ERROR("DARestoreImage", 612);
								sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
							} else {
								w = sceKernelWaitThreadEnd(treeThid, &stat, NULL);
								if (w != 0) {
									DA_PRINT_ERROR("DARestoreImage", 618);
									sceClibPrintf("sceKernelWaitThreadEnd() returned %#x.\n", w);
								}
							}
						}
					}
				}
			}
		}
	}

	if (loadThid > 0) {
		int d = sceKernelDeleteThread(loadThid);
		if (d < 0) {
			DA_PRINT_WARN("DARestoreImage", 629);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", loadThid, d);
		}
	}
	if (decThid > 0) {
		int d = sceKernelDeleteThread(decThid);
		if (d < 0) {
			DA_PRINT_WARN("DARestoreImage", 637);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", decThid, d);
		}
	}
	if (decompThid > 0) {
		int d = sceKernelDeleteThread(decompThid);
		if (d < 0) {
			DA_PRINT_WARN("DARestoreImage", 645);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", decompThid, d);
		}
	}
	if (treeThid > 0) {
		int d = sceKernelDeleteThread(treeThid);
		if (d < 0) {
			DA_PRINT_WARN("DARestoreImage", 653);
			sceClibPrintf("sceKernelDeleteThread(%#x) returned %#x.\n", treeThid, d);
		}
	}

	delete pipe0;
	delete pipe1;
	delete pipe2;
	s_daStateFlags &= ~0x20U;
	return stat;
}

/* 0x81020414 */
static int daRestore(int reserved, const char *dstDir, SceUID inFd, SceOff inOffset,
		     const DaKeySpec *keySpec, DaProgressCallback progressCb,
		     void *userData, void *outHash, const DaWhiteList *whiteList)
{
	s_daStateFlags = 16;
	s_daCancelFlags = 0;
	if (whiteList == NULL) {
		DA_PRINT_ERROR("DARestore", 699);
		sceClibPrintf("wrong argument: whiteList=%p\n", static_cast<void *>(NULL));
		s_daCancelFlags = 0;
		s_daStateFlags &= ~0x10U;
		return DA_ERR_INVALID_ARG;
	}
	s_daRestoreReadTotal = 0;
	int ret = daRestoreImage(reserved, dstDir, inFd, inOffset, keySpec,
				 progressCb, userData, outHash, whiteList);
	if (ret != 0) {
		DA_PRINT_ERROR("DARestore", 707);
		sceClibPrintf("DARestoreImage returned %#x.\n", ret);
	}
	s_daCancelFlags = 0;
	s_daStateFlags &= ~0x10U;
	return ret;
}

/* 0x8102052A */
int daCancelBackup(void)
{
	if ((s_daStateFlags & 1U) != 0) {
		s_daCancelFlags |= 1U;
		DA_PRINT_MSG("DACancelBackup", 749);
		sceClibPrintf("backup will be cancelled.\n");
		return 0;
	}
	DA_PRINT_WARN("DACancelBackup", 743);
	sceClibPrintf("no backup is running. next backup will be cancelled.\n");
	s_daCancelFlags |= 1U;
	return DA_ERR_NOT_STARTED;
}

/* 0x810205B6 */
int daCancelRestore(void)
{
	s_daCancelFlags |= 1U;
	DA_PRINT_MSG("DACancelRestore", 761);
	sceClibPrintf("restore will be cancelled.\n");
	return 0;
}

/* 0x81020628 */
int DaDirScanner::init(const char *topDirectory)
{
	if (sce_paf_strlen(topDirectory) + sce_paf_strlen("/") >= 1024U) {
		DA_PRINT_ERROR("init", 31);
		sceClibPrintf("topDirectory(%s) is too long(%d).\n",
			      topDirectory, sce_paf_strlen(topDirectory));
		return DA_ERR_NAME_TOO_LONG;
	}
	sce_paf_strncpy(currentPath, topDirectory, 1024U);
	if (topDirectory[sce_paf_strlen(topDirectory) - 1] != '/')
		sce_paf_strncat(currentPath, "/", 1024U);
	depth = 0;
	SceUID fd = sceIoDopen(topDirectory);
	if (fd < 0) {
		DA_PRINT_MSG("init", 44);
		sceClibPrintf("sceIoDopen(%s) returned %#x. this directory will be skipped.\n",
			      topDirectory, fd);
	}
	dirFds[depth] = fd;
	return 0;
}

/* 0x810206F8 */
int DaDirScanner::final(void)
{
	while (depth >= 0) {
		SceUID fd = dirFds[depth];
		if (fd < 0)
			break;
		int ret = sceIoDclose(fd);
		if (ret < 0) {
			DA_PRINT_WARN("final", 62);
			sceClibPrintf("sceIoDclose(%s) returned %#x. this directory will be skipped.\n",
				      currentPath, ret);
		}
		--depth;
	}
	return 0;
}

/* 0x8102074E */
void DaDirScanner::incrementDepth(const char *name)
{
	if (depth == 63) {
		DA_PRINT_WARN("incrementDepth", 74);
		sceClibPrintf("depth reached limit(%d) and subdirectories are ignored.\n", depth);
		return;
	}
	if (sce_paf_strlen(name) + sce_paf_strlen(currentPath) + sce_paf_strlen("/") >= 1024U) {
		DA_PRINT_WARN("incrementDepth", 81);
		sceClibPrintf("path length reached limit and it is ignored.\n");
		return;
	}
	sce_paf_strncat(currentPath, name, 1024U - sce_paf_strlen(currentPath));
	sce_paf_strncat(currentPath, "/", 1024U - sce_paf_strlen(currentPath));
	++depth;
	SceUID fd = sceIoDopen(currentPath);
	if (fd < 0) {
		DA_PRINT_WARN("incrementDepth", 94);
		sceClibPrintf("sceIoDopen(%s) returned %#x.\n", currentPath, fd);
	}
	dirFds[depth] = fd;
}

/* 0x8102083E */
void DaDirScanner::decrementDepth(void)
{
	int ret = sceIoDclose(dirFds[depth]);
	if (ret < 0) {
		DA_PRINT_WARN("decrementDepth", 110);
		sceClibPrintf("sceIoDclose(%s) returned %#x.\n", currentPath, ret);
	}
	--depth;
	*sce_paf_strrchr(currentPath, '/') = '\0';
	sce_paf_strrchr(currentPath, '/')[1] = '\0';
}

/* 0x8102089C */
int DaDirScanner::getEntry(SceIoDirent *dirEnt, bool *isEmpty)
{
	if (dirEnt == NULL || isEmpty == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "getEntry", 128, "dirEnt&&isEmpty");
		for (;;)
			;
	}
	*isEmpty = false;
	SceUID fd = dirFds[depth];
	if (fd < 0) {
		if (fd != static_cast<SceUID>(0x80010002)) {
			DA_PRINT_ERROR("getEntry", 135);
			sceClibPrintf("%s is skipped according to filesystem's trouble(%#x).\n",
				      currentPath, dirFds[depth]);
		}
		return dirFds[depth];
	}
	int ret = sceIoDread(fd, dirEnt);
	if (ret < 0) {
		DA_PRINT_WARN("getEntry", 142);
		sceClibPrintf("sceIoDread(%s) returned %#x.\n", currentPath, ret);
		return ret;
	}
	if (ret == 0)
		*isEmpty = true;
	return 0;
}

/* 0x81020958 */
int DaDirScanner::getDirSize(const char *topDirectory, SceUInt64 *outSize)
{
	DaDirScanner local;
	local.depth = 0;
	local.dirFds[0] = -1;
	local.currentPath[0] = '\0';

	TarHeader *header = NULL;
	TarTailer *tailer = NULL;
	SceUInt64 total = 0;
	int ret = createTarHeader(2ULL, &header);
	if (ret == 0) {
		ret = createTarTailer(2ULL, &tailer);
		if (ret == 0) {
			ret = local.init(topDirectory);
			if (ret == 0) {
				SceIoDirent dirEnt;
				char fullPath[1024];
				bool isEmpty = false;
				for (;;) {
					for (;;) {
						int r = local.getEntry(&dirEnt, &isEmpty);
						if (r != 0 || isEmpty)
							break;
						if (sce_paf_strlen(local.currentPath) +
						    sce_paf_strlen(dirEnt.d_name) + 1U > 1024U) {
							DA_PRINT_WARN("GetDirSize", 214);
							sceClibPrintf("%s/%s is skipped because of path's length.\n",
								      local.currentPath, dirEnt.d_name);
							continue;
						}
						sce_paf_strncpy(fullPath, local.currentPath, 1024U);
						sce_paf_strncat(fullPath, dirEnt.d_name,
								1024U - sce_paf_strlen(dirEnt.d_name));
						total += sce_paf_strlen(fullPath);
						if (SCE_STM_ISDIR(dirEnt.d_stat.st_mode)) {
							local.incrementDepth(dirEnt.d_name);
						} else {
							total += static_cast<SceUInt64>(dirEnt.d_stat.st_size);
							total += header->getSize();
							total += tailer->getSize();
						}
					}
					if (local.depth == 0)
						break;
					local.decrementDepth();
				}
				local.final();
				ret = 0;
			}
		}
	}
	*outSize = total;
	if (tailer != NULL)
		delete tailer;
	if (header != NULL)
		delete header;
	return ret;
}

/* 0x81020BAC */
static int daEncryptBlock(void *addr, SceSize size)
{
	if ((reinterpret_cast<SceUInt32>(addr) & 0xFU) != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "encrypt", 151,
			      "(((uint32_t)addr) & 0x0f) == 0", addr);
		for (;;)
			;
	}
	if ((size & 0xFU) != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "encrypt", 152,
			      "(((uint32_t)size) & 0x0f) == 0", size);
		for (;;)
			;
	}
	SceSblDmac5EncDecParam param;
	param.src = addr;
	param.dst = addr;
	param.length = size;
	param.key = s_daAesKey;
	param.keysize = s_daAesKeyBits;
	param.iv = s_daAesIv;
	int ret = sceSblDmac5EncDecKeyGen(&param, s_daAesKeyId, DA_DMAC5_AES_CBC_ENC);
	if (ret != 0) {
		DA_PRINT_ERROR("encrypt", 157);
		sceClibPrintf("sceSblDmac5AesCbcEncKeyGen() returned %#x.\n", ret);
	}
	return ret;
}

/* 0x81020C84 */
static int daDecryptBlock(void *addr, SceSize size)
{
	if ((reinterpret_cast<SceUInt32>(addr) & 0xFU) != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "decrypt", 166,
			      "(((uint32_t)addr) & 0x0f) == 0", addr);
		for (;;)
			;
	}
	if ((size & 0xFU) != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "decrypt", 167,
			      "(((uint32_t)size) & 0x0f) == 0", size);
		for (;;)
			;
	}
	SceSblDmac5EncDecParam param;
	param.src = addr;
	param.dst = addr;
	param.length = size;
	param.key = s_daAesKey;
	param.keysize = s_daAesKeyBits;
	param.iv = s_daAesIv;
	int ret = sceSblDmac5EncDecKeyGen(&param, s_daAesKeyId, DA_DMAC5_AES_CBC_DEC);
	if (ret != 0) {
		DA_PRINT_ERROR("decrypt", 171);
		sceClibPrintf("sceSblDmac5AesCbcDecKeyGen() returned %#x.\n", ret);
	}
	return ret;
}

/* 0x81020D5E */
static int daHashUpdate(const void *addr, SceSize size)
{
	if (addr == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "hashUpdate", 218, "addr");
		for (;;)
			;
	}
	if ((reinterpret_cast<SceUInt32>(addr) & 0x3FU) != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "hashUpdate", 219,
			      "((uint32_t)addr & 0x3f) == 0", addr);
		for (;;)
			;
	}
	int flags = DA_DMAC5_HMAC_UPDATE;
	if (s_daHmacStarted == 0) {
		s_daHmacStarted = 1;
		flags = DA_DMAC5_HMAC_INIT;
	}
	SceSblDmac5HashTransformParam param;
	param.src = addr;
	param.dst = NULL;
	param.length = size;
	param.key = s_daHmacKey;
	param.keysize = s_daHmacKeyBits;
	param.ctx = reinterpret_cast<SceSblDmac5HashTransformContext *>(s_daHmacCtx);
	int ret = sceSblDmac5HmacKeyGen(&param, s_daHmacKeyId, DA_DMAC5_HMAC_SHA256, flags);
	if (ret != 0) {
		DA_PRINT_ERROR("hashUpdate", 264);
		sceClibPrintf("sceSblDmac5Sha256HmacKeyGen(%p, %d, %#x) returned %#x.\n",
			      addr, size, flags, ret);
	}
	return ret;
}

/* 0x81020E62 */
static int daHashFinalize(const void *addr, SceSize size, void *digest)
{
	if (addr == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "hashFinalize", 278, "addr");
		for (;;)
			;
	}
	if ((reinterpret_cast<SceUInt32>(addr) & 0x3FU) != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "hashFinalize", 279,
			      "((uint32_t)addr & 0x3f) == 0", addr);
		for (;;)
			;
	}
	if (digest == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "hashFinalize", 280, "digest");
		for (;;)
			;
	}
	SceSblDmac5HashTransformParam param;
	param.src = addr;
	param.dst = s_daHmacResult;
	param.length = size;
	param.key = s_daHmacKey;
	param.keysize = s_daHmacKeyBits;
	param.ctx = reinterpret_cast<SceSblDmac5HashTransformContext *>(s_daHmacCtx);
	int ret = sceSblDmac5HmacKeyGen(&param, 0x20001, DA_DMAC5_HMAC_SHA256, DA_DMAC5_HMAC_FINAL);
	if (ret != 0) {
		DA_PRINT_ERROR("hashFinalize", 286);
		sceClibPrintf("sceSblDmac5Sha256HmacKeyGen(%p, %d) returned %#x.\n",
			      addr, size, ret);
		return ret;
	}
	for (int i = 0; i < 40; ++i)
		sceClibPrintf("%02x ", s_daHmacResult[i]);
	sceClibPrintf("\n");
	sce_paf_memcpy(digest, s_daHmacResult, 32U);
	return 0;
}

/* 0x81020FB4 */
static int daEncryptThread(SceSize argSize, void *argp)
{
	(void)argSize;
	DaCryptArg *arg = *static_cast<DaCryptArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	DaPipe *outPipe = arg->outPipe;
	const void *keyHint = arg->keyHint;
	SceSize keyHintSize = arg->keyHintSize;
	void *outDigest = arg->outDigest;

	if (keyHint == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "hashInit", 201, "keyHint");
		for (;;)
			;
	}
	s_daHmacKey = keyHint;
	s_daHmacKeyBits = keyHintSize * 8U;
	s_daHmacKeyId = arg->hmacKeyId;
	s_daHmacStarted = 0;
	sce_paf_memset(s_daHmacCtx, 0, sizeof(s_daHmacCtx));
	sce_paf_memset(s_daHmacResult, 0, sizeof(s_daHmacResult));

	if (keyHintSize != 16 && keyHintSize != 24 && keyHintSize != 32) {
		sceClibPrintf("ASSERT(%s %d \"%s\", %d)\n", "cryptInit", 132,
			      "((_aesKeyHintSize == 128/8) || (_aesKeyHintSize == 192/8) || (_aesKeyHintSize == 256/8))",
			      keyHintSize);
		for (;;)
			;
	}
	s_daAesKey = keyHint;
	s_daAesKeyBits = keyHintSize * 8U;
	sce_paf_memset(s_daAesIv, 0, sizeof(s_daAesIv));
	s_daAesKeyId = arg->aesKeyId;

	SceUInt64 totalRead = 0;
	SceSize readSize = 0;
	int ret = 0;
	for (;;) {
		if ((s_daCancelFlags & 1U) != 0) {
			DA_PRINT_MSG("Encrypt", 462);
			sceClibPrintf("archive is canceled.\n");
			ret = DA_ERR_CANCELED;
			break;
		}
		ret = inPipe->read2(s_daCryptBuf, DA_CRYPT_CHUNK_SIZE, &readSize);
		if (ret != 0) {
			DA_PRINT_ERROR("Encrypt", 471);
			sceClibPrintf("pipe::read(%d) returned %#x. totalReadSize=%lld\n",
				      DA_CRYPT_CHUNK_SIZE, ret, totalRead);
			break;
		}
		totalRead += readSize;
		if (readSize == 0)
			break;
		bool isLast = !inPipe->isMoreData(1U);
		SceSize blockSize = readSize;
		if (isLast && (readSize & 0xFU) != 0) {
			SceSize pad = 16U - (readSize & 0xFU);
			sce_paf_memset(s_daCryptBuf + readSize, 0, pad);
			blockSize += pad;
		}
		ret = daEncryptBlock(s_daCryptBuf, blockSize);
		if (ret != 0) {
			DA_PRINT_ERROR("Encrypt", 503);
			sceClibPrintf("enrypt() returned %#x.\n", ret);
			break;
		}
		ret = isLast ? daHashFinalize(s_daCryptBuf, blockSize, outDigest)
			     : daHashUpdate(s_daCryptBuf, blockSize);
		if (ret != 0) {
			DA_PRINT_ERROR("Encrypt", 515);
			sceClibPrintf("calculate hash %#x.\n", ret);
			break;
		}
		ret = outPipe->write2(s_daCryptBuf, blockSize, NULL);
		if (ret != 0) {
			DA_PRINT_ERROR("Encrypt", 522);
			sceClibPrintf("pipeOut::write(%d) returned %#x. totalReadSize=%lld\n",
				      blockSize, ret, totalRead);
			break;
		}
	}

	if (ret == 0) {
		ret = outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
	} else {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* 0x810212CC */
static int daDecryptThread(SceSize argSize, void *argp)
{
	(void)argSize;
	DaCryptArg *arg = *static_cast<DaCryptArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	DaPipe *outPipe = arg->outPipe;
	const void *keyHint = arg->keyHint;
	SceSize keyHintSize = arg->keyHintSize;
	void *outDigest = arg->outDigest;

	if (keyHint == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "hashInit", 201, "keyHint");
		for (;;)
			;
	}
	s_daHmacKey = keyHint;
	s_daHmacKeyBits = keyHintSize * 8U;
	s_daHmacKeyId = arg->hmacKeyId;
	s_daHmacStarted = 0;
	sce_paf_memset(s_daHmacCtx, 0, sizeof(s_daHmacCtx));
	sce_paf_memset(s_daHmacResult, 0, sizeof(s_daHmacResult));

	if (keyHintSize != 16 && keyHintSize != 24 && keyHintSize != 32) {
		sceClibPrintf("ASSERT(%s %d \"%s\", %d)\n", "cryptInit", 132,
			      "((_aesKeyHintSize == 128/8) || (_aesKeyHintSize == 192/8) || (_aesKeyHintSize == 256/8))",
			      keyHintSize);
		for (;;)
			;
	}
	s_daAesKey = keyHint;
	s_daAesKeyBits = keyHintSize * 8U;
	sce_paf_memset(s_daAesIv, 0, sizeof(s_daAesIv));
	s_daAesKeyId = arg->aesKeyId;

	SceUInt64 totalRead = 0;
	SceSize readSize = 0;
	int ret = 0;
	for (;;) {
		if ((s_daCancelFlags & 1U) != 0) {
			DA_PRINT_MSG("Decrypt", 693);
			sceClibPrintf("restore is canceled.\n");
			ret = DA_ERR_CANCELED;
			break;
		}
		bool isLast = !inPipe->isMoreData(DA_CRYPT_CHUNK_SIZE + 1U);
		ret = inPipe->read2(s_daCryptBuf, DA_CRYPT_CHUNK_SIZE, &readSize);
		if (ret != 0) {
			DA_PRINT_ERROR("Decrypt", 709);
			sceClibPrintf("pipe::read(%d) returned %#x. totalReadSize=%lld\n",
				      DA_CRYPT_CHUNK_SIZE, ret, totalRead);
			break;
		}
		totalRead += readSize;
		if (readSize == 0)
			break;
		if ((readSize & 0xFU) != 0) {
			DA_PRINT_ERROR("Decrypt", 719);
			sceClibPrintf("wrong alignment(readSize=%d). image is corrupted.\n", readSize);
			ret = DA_ERR_CORRUPTED;
			break;
		}
		ret = isLast ? daHashFinalize(s_daCryptBuf, readSize, outDigest)
			     : daHashUpdate(s_daCryptBuf, readSize);
		if (ret != 0) {
			DA_PRINT_ERROR("Decrypt", 731);
			sceClibPrintf("calculate hash %#x.\n", ret);
			break;
		}
		ret = daDecryptBlock(s_daCryptBuf, readSize);
		if (ret != 0) {
			DA_PRINT_ERROR("Decrypt", 738);
			sceClibPrintf("decrypt() returned %#x.\n", ret);
			break;
		}
		ret = outPipe->write2(s_daCryptBuf, readSize, NULL);
		if (ret != 0) {
			DA_PRINT_ERROR("Decrypt", 783);
			sceClibPrintf("pipeOut::write(%d) returned %#x. totalReadSize=%lld\n",
				      readSize, ret, totalRead);
			break;
		}
	}

	if (ret == 0) {
		ret = outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
	} else {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* 0x8102162C */
DaPipe::DaPipe(SceSize ringBufSize, const char *pipeName, int *error)
{
	char objName[128];
	status = PIPE_STATUS_INIT;

	if (sce_paf_strlen(pipeName) >= 32U) {
		sceClibPrintf("ASSERT(%s %d \"%s\", %d)\n", "Pipe", 42,
			      "strlen(_name) < nameLenMax", sce_paf_strlen(pipeName));
		for (;;)
			;
	}
	if (sce_paf_strlen("DirectoryArchive_PipeMx_") + sce_paf_strlen(pipeName) >= 128U) {
		sceClibPrintf("ASSERT(%s %d \"%s\", %d)\n", "Pipe", 43,
			      "strlen(mxPrefix) + strlen(_name) < nameBufLen", sce_paf_strlen(pipeName));
		for (;;)
			;
	}
	if (sce_paf_strlen("DirectoryArchive_PipeCv_") + sce_paf_strlen(pipeName) >= 128U) {
		sceClibPrintf("ASSERT(%s %d \"%s\", %d)\n", "Pipe", 44,
			      "strlen(cvPrefix) + strlen(_name) < nameBufLen", sce_paf_strlen(pipeName));
		for (;;)
			;
	}
	if (ringBufSize == 0 || error == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "Pipe", 46, "ringBufSize && error");
		for (;;)
			;
	}

	*error = 0;
	sce_paf_strncpy(name, pipeName, sizeof(name));
	ring = new RingBuffer(ringBufSize, error);
	if (ring == NULL)
		return;

	sce_paf_strncpy(objName, "DirectoryArchive_PipeMx_", sizeof(objName));
	sce_paf_strncat(objName, name, sizeof(objName) - sce_paf_strlen("DirectoryArchive_PipeMx_"));
	mutex = sceKernelCreateMutex(objName, SCE_KERNEL_MUTEX_ATTR_TH_PRIO, 0, NULL);
	if (mutex >= 0) {
		sce_paf_strncpy(objName, "DirectoryArchive_PipeCv_", sizeof(objName));
		sce_paf_strncat(objName, name, sizeof(objName) - sce_paf_strlen("DirectoryArchive_PipeCv_"));
		cond = sceKernelCreateCond(objName, SCE_KERNEL_COND_ATTR_TH_PRIO, mutex, NULL);
		if (cond >= 0) {
			dataSize = ring->getDataSize();
			freeSize = ring->getFreeSize();
			postedError = 0;
			status = PIPE_STATUS_OPEN;
			waiterActive = false;
			totalReadSize = 0;
			totalWrittenSize = 0;
			return;
		}
		DA_PRINT_ERROR("Pipe", 80);
		sceClibPrintf("sceKernelCreateCond() returned %#x. this=%p.\n", cond, this);
		*error = cond;
	} else {
		DA_PRINT_ERROR("Pipe", 67);
		sceClibPrintf("sceKernelCreateMutex() returned %#x. this=%p.\n", mutex, this);
		*error = mutex;
	}
	status = PIPE_STATUS_CLOSED;
	if (mutex >= 0) {
		sceKernelDeleteMutex(mutex);
		mutex = -1;
	}
	if (ring != NULL) {
		delete ring;
		ring = NULL;
	}
}

/* 0x810218A2 */
DaPipe::~DaPipe()
{
	status = PIPE_STATUS_CLOSED;
	if (cond >= 0) {
		sceKernelDeleteCond(cond);
		cond = -1;
	}
	if (mutex >= 0) {
		sceKernelDeleteMutex(mutex);
		mutex = -1;
	}
	if (ring != NULL) {
		delete ring;
		ring = NULL;
	}
}

/* 0x810218E2 */
int DaPipe::read(void *addr, SceSize size, SceSize *readSize)
{
	if (addr == NULL || readSize == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "read", 161, "addr&&readSize");
		for (;;)
			;
	}
	*readSize = 0;
	int ret = sceKernelLockMutex(mutex, 1, NULL);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "read", 167, "!ret", ret);
		for (;;)
			;
	}
	while (dataSize == 0 && status == PIPE_STATUS_OPEN) {
		ret = sceKernelWaitCond(cond, NULL);
		if (ret != 0) {
			sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "read", 175, "!ret", ret);
			for (;;)
				;
		}
	}
	ret = sceKernelUnlockMutex(mutex, 1);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "read", 179, "!ret", ret);
		for (;;)
			;
	}
	if (status != PIPE_STATUS_OPEN && status != PIPE_STATUS_EOF) {
		DA_PRINT_ERROR("read", 185);
		sceClibPrintf("pipe became wrong status(%d). postedError=%#x, this=%p\n",
			      status, postedError, this);
		return (postedError != 0) ? postedError : DA_ERR_NOT_STARTED;
	}

	ring->read(addr, size, readSize);
	ret = sceKernelLockMutex(mutex, 1, NULL);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "read", 195, "!ret", ret);
		for (;;)
			;
	}
	if (freeSize == 0) {
		ret = sceKernelSignalCondAll(cond);
		if (ret != 0) {
			sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "read", 200, "!ret", ret);
			for (;;)
				;
		}
	}
	dataSize = ring->getDataSize();
	freeSize = ring->getFreeSize();
	totalReadSize += *readSize;
	ret = sceKernelUnlockMutex(mutex, 1);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "read", 208, "!ret", ret);
		for (;;)
			;
	}
	return 0;
}

/* 0x81021AB6 */
int DaPipe::read2(void *addr, SceSize size, SceSize *readSize)
{
	if (addr == NULL || readSize == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "read2", 222, "addr && readSize");
		for (;;)
			;
	}
	char *p = static_cast<char *>(addr);
	SceSize total = 0;
	SceSize chunk = 0;
	int ret = 0;
	while (size != 0 && ret == 0) {
		ret = read(p, size, &chunk);
		if (ret == 0 && chunk == 0)
			break;
		size -= chunk;
		total += chunk;
		p += chunk;
	}
	*readSize = total;
	return ret;
}

/* 0x81021B38 */
int DaPipe::write(const void *addr, SceSize size, SceSize *writtenSize)
{
	if (addr == NULL || writtenSize == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "write", 259, "addr && writtenSize");
		for (;;)
			;
	}
	*writtenSize = 0;
	int ret = sceKernelLockMutex(mutex, 1, NULL);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "write", 265, "!ret", ret);
		for (;;)
			;
	}
	while (freeSize == 0 && status == PIPE_STATUS_OPEN) {
		ret = sceKernelWaitCond(cond, NULL);
		if (ret != 0) {
			sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "write", 273, "!ret", ret);
			for (;;)
				;
		}
	}
	ret = sceKernelUnlockMutex(mutex, 1);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "write", 277, "!ret", ret);
		for (;;)
			;
	}
	if (status != PIPE_STATUS_OPEN && status != PIPE_STATUS_EOF) {
		DA_PRINT_ERROR("write", 283);
		sceClibPrintf("pipe is wrong status(%d). postedError=%#x, this=%p.\n",
			      status, postedError, this);
		return (postedError != 0) ? postedError : DA_ERR_NOT_STARTED;
	}

	ring->write(addr, size, writtenSize);
	ret = sceKernelLockMutex(mutex, 1, NULL);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "write", 293, "!ret", ret);
		for (;;)
			;
	}
	if (dataSize == 0 || waiterActive) {
		ret = sceKernelSignalCondAll(cond);
		if (ret != 0) {
			sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "write", 299, "!ret", ret);
			for (;;)
				;
		}
	}
	dataSize = ring->getDataSize();
	freeSize = ring->getFreeSize();
	totalWrittenSize += *writtenSize;
	ret = sceKernelUnlockMutex(mutex, 1);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "write", 307, "!ret", ret);
		for (;;)
			;
	}
	return 0;
}

/* 0x81021D22 */
int DaPipe::write2(const void *addr, SceSize size, SceSize *writtenSize)
{
	if (addr == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "write2", 322, "addr");
		for (;;)
			;
	}
	const char *p = static_cast<const char *>(addr);
	SceSize total = 0;
	SceSize chunk = 0;
	int ret = 0;
	while (size != 0 && ret == 0) {
		ret = write(p, size, &chunk);
		size -= chunk;
		total += chunk;
		p += chunk;
	}
	if (writtenSize != NULL)
		*writtenSize = total;
	return ret;
}

/* 0x81021D9C */
int DaPipe::setAndNotifyStatus(int newStatus, int err)
{
	int ret = sceKernelLockMutex(mutex, 1, NULL);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "setAndNotifyStatus", 358, "!ret", ret);
		for (;;)
			;
	}
	status = newStatus;
	postedError = err;
	ret = sceKernelSignalCondAll(cond);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "setAndNotifyStatus", 363, "!ret", ret);
		for (;;)
			;
	}
	ret = sceKernelUnlockMutex(mutex, 1);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "setAndNotifyStatus", 366, "!ret", ret);
		for (;;)
			;
	}
	return 0;
}

/* 0x81021E40 */
void DaPipe::getStatus(int *outStatus, int *outError)
{
	if (outStatus == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "getStatus", 372, "_status");
		for (;;)
			;
	}
	*outStatus = status;
	if (outError != NULL)
		*outError = postedError;
}

/* 0x81021E72 */
bool DaPipe::isMoreData(SceSize requiredSize)
{
	if (requiredSize == 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "isMoreData", 391, "requiredSize");
		for (;;)
			;
	}
	int ret = sceKernelLockMutex(mutex, 1, NULL);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "isMoreData", 396, "!ret", ret);
		for (;;)
			;
	}
	waiterActive = true;
	while (dataSize < requiredSize && status == PIPE_STATUS_OPEN) {
		ret = sceKernelWaitCond(cond, NULL);
		if (ret != 0) {
			sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "isMoreData", 401, "!ret", ret);
			for (;;)
				;
		}
	}
	waiterActive = false;
	ret = sceKernelUnlockMutex(mutex, 1);
	if (ret != 0) {
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "isMoreData", 406, "!ret", ret);
		for (;;)
			;
	}
	return requiredSize <= dataSize;
}

/* 0x81022138 */
static int daTargetFileSaveThread(SceSize argSize, void *argp)
{
	(void)argSize;
	DaTargetSaveArg *arg = *static_cast<DaTargetSaveArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	SceUID fd = arg->fd;
	SceOff offset = arg->offset;
	SceUInt64 *outWrittenSize = arg->outWrittenSize;

	SceOff seekRet = sceIoLseek(fd, offset, SCE_SEEK_SET);
	int ret = static_cast<int>(seekRet);
	if (seekRet < 0) {
		DA_PRINT_ERROR("TargetFileSave", 64);
		sceClibPrintf("sceIoLseek() returned %#x\n", ret);
	} else {
		SceUInt64 total = 0;
		SceSize nbyte = 0;
		for (;;) {
			if ((s_daCancelFlags & 1U) != 0) {
				DA_PRINT_MSG("TargetFileSave", 74);
				sceClibPrintf("backup is canceled.\n");
				ret = DA_ERR_CANCELED;
				break;
			}
			ret = inPipe->read(s_daTargetIoBuf, DA_IO_CHUNK_SIZE, &nbyte);
			if (ret != 0) {
				DA_PRINT_ERROR("TargetFileSave", 82);
				sceClibPrintf("pipe::read(%d) returned %#x. totalReadSize=%llu\n",
					      DA_IO_CHUNK_SIZE, ret, total);
				break;
			}
			if (nbyte == 0)
				break;
			SceSSize w = sceIoWrite(fd, s_daTargetIoBuf, nbyte);
			if (w < 0) {
				ret = static_cast<int>(w);
				DA_PRINT_ERROR("TargetFileSave", 93);
				sceClibPrintf("sceIoWrite() returned %#x.\n", ret);
				break;
			}
			total += nbyte;
		}
		if (ret == 0 || ret == DA_ERR_CANCELED)
			*outWrittenSize = total;
	}

	if (ret != 0) {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* 0x810222A2 */
static int daTargetFileLoadThread(SceSize argSize, void *argp)
{
	(void)argSize;
	DaTargetLoadArg *arg = *static_cast<DaTargetLoadArg **>(argp);
	DaPipe *outPipe = arg->outPipe;
	SceUID fd = arg->fd;
	SceOff offset = arg->offset;

	SceOff seekRet = sceIoLseek(fd, offset, SCE_SEEK_SET);
	int ret = static_cast<int>(seekRet);
	if (seekRet < 0) {
		DA_PRINT_ERROR("TargetFileLoad", 158);
		sceClibPrintf("sceIoLseek() returned %#x\n", ret);
	} else {
		SceIoStat stat;
		ret = sceIoGetstatByFd(fd, &stat);
		if (ret != 0) {
			DA_PRINT_ERROR("TargetFileLoad", 164);
			sceClibPrintf("sceIoGetstatByFd returned %#x.\n", ret);
		} else {
			s_daRestoreFileTotal = static_cast<SceUInt64>(stat.st_size - offset);
			s_daRestoreReadTotal = 0;
			SceUInt64 totalWritten = 0;
			SceSize chunkWritten = 0;
			for (;;) {
				if ((s_daCancelFlags & 1U) != 0) {
					DA_PRINT_MSG("TargetFileLoad", 177);
					sceClibPrintf("restore is canceled.\n");
					ret = DA_ERR_CANCELED;
					break;
				}
				SceSSize r = sceIoRead(fd, s_daTargetIoBuf, DA_IO_CHUNK_SIZE);
				if (r < 0) {
					ret = static_cast<int>(r);
					DA_PRINT_ERROR("TargetFileLoad", 185);
					sceClibPrintf("sceIoRead() returned %#x.\n", ret);
					break;
				}
				if (r == 0)
					break;
				s_daRestoreReadTotal += static_cast<SceUInt64>(r);
				ret = outPipe->write2(s_daTargetIoBuf, static_cast<SceSize>(r), &chunkWritten);
				if (ret != 0) {
					sceClibPrintf("pipe::write(%d) returned %#x. totalWrittenSize=%lld\n",
						      static_cast<int>(r), ret, totalWritten);
					break;
				}
				totalWritten += chunkWritten;
			}
		}
	}

	if (ret != 0) {
		int st = 0;
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* 0x81022D7E */
static int daGenerateTarData(const char *fullPath, const SceIoDirent *dirEnt, bool psidBound,
			     const DaWhiteListEntry *entry, DaPipe *outPipe)
{
	int ioError = 0;
	SceSize baseLen = sce_paf_strlen(entry->path);
	s_daTarHeader->init();
	if (psidBound)
		s_daTarHeader->setPsidBound();
	s_daTarHeader->setStat(&dirEnt->d_stat);
	s_daTarHeader->setPaths(entry->path, static_cast<int>(entry->attr), fullPath + baseLen);

	int ret = outPipe->write2(s_daTarHeader->getData(), s_daTarHeader->getSize(), NULL);
	if (ret != 0) {
		DA_PRINT_ERROR("GenerateTarData", 99);
		sceClibPrintf("hader of %s is not written.\n", fullPath);
		return ret;
	}

	if (SCE_STM_ISREG(dirEnt->d_stat.st_mode)) {
		SceUInt64 written = 0;
		SceUID fd = sceIoOpen(fullPath, SCE_O_RDONLY, 0);
		if (fd >= 0) {
			for (;;) {
				SceSSize r = sceIoRead(fd, s_daTarBuf, DA_IO_CHUNK_SIZE);
				if (r < 0) {
					DA_PRINT_WARN("GenerateTarData", 120);
					sceClibPrintf("sceIoRead(%s) returned %#x.\n", fullPath,
						      static_cast<int>(r));
					ioError = static_cast<int>(r);
					break;
				}
				if (r == 0)
					break;
				ret = outPipe->write2(s_daTarBuf, static_cast<SceSize>(r), NULL);
				if (ret != 0) {
					DA_PRINT_ERROR("GenerateTarData", 130);
					sceClibPrintf("pipe::write2(%d) retuned %#x.\n",
						      static_cast<int>(r), ret);
					break;
				}
				written += static_cast<SceUInt64>(r);
				s_daBackupReadTotal += static_cast<SceUInt64>(r);
			}
			int closeRet = sceIoClose(fd);
			if (closeRet != 0) {
				DA_PRINT_WARN("GenerateTarData", 139);
				sceClibPrintf("sceIoClose(%s) returned %#x.\n", fullPath, closeRet);
			}
			if (ret != 0)
				return ret;
		} else {
			DA_PRINT_WARN("GenerateTarData", 110);
			sceClibPrintf("sceIoOpen(%s) returned %#x.\n", fullPath, fd);
			ioError = fd;
		}

		if (ioError != 0) {
			while (written < static_cast<SceUInt64>(dirEnt->d_stat.st_size)) {
				SceUInt64 rem = static_cast<SceUInt64>(dirEnt->d_stat.st_size) - written;
				SceSize padChunk = (rem > DA_IO_CHUNK_SIZE) ? DA_IO_CHUNK_SIZE
									    : static_cast<SceSize>(rem);
				ret = outPipe->write2(s_daTarBuf, padChunk, NULL);
				if (ret != 0) {
					DA_PRINT_ERROR("GenerateTarData", 157);
					sceClibPrintf("pipe::write2(%d) returned %#x.\n", padChunk, ret);
					return ret;
				}
				written += padChunk;
			}
		}

		SceSize padSize = ((written & 0x3FFU) != 0) ? (1024U - static_cast<SceSize>(written & 0x3FFU)) : 0U;
		if (padSize != 0) {
			sce_paf_memset(s_daTarBuf, '+', padSize);
			s_daTarBuf[padSize - 1U] = '\n';
			ret = outPipe->write2(s_daTarBuf, padSize, NULL);
			if (ret != 0) {
				DA_PRINT_ERROR("GenerateTarData", 171);
				sceClibPrintf("pipe::write2(%d) returned %#x.\n", padSize, ret);
				return ret;
			}
		}
	}

	s_daTarTailer->init();
	if (ioError != 0)
		s_daTarTailer->setError();
	ret = outPipe->write2(s_daTarTailer->getData(), s_daTarTailer->getSize(), NULL);
	if (ret != 0) {
		DA_PRINT_ERROR("GenerateTarData", 183);
		sceClibPrintf("pipe::write2(%d) returned %#x.\n", 1024, ret);
		return ret;
	}
	return 0;
}

/* 0x81023136 */
static int daTarTreeThread(SceSize argSize, void *argp)
{
	(void)argSize;
	DaTarTreeArg *arg = *static_cast<DaTarTreeArg **>(argp);
	const DaWhiteList *whiteList = arg->whiteList;
	DaPipe *outPipe = arg->outPipe;

	DaDirScanner scanner;
	scanner.depth = 0;
	scanner.dirFds[0] = -1;
	scanner.currentPath[0] = '\0';

	int ret = createTarHeader(2ULL, &s_daTarHeader);
	if (ret != 0) {
		DA_PRINT_ERROR("TarTree", 222);
		sceClibPrintf("TarHeader::Generate() returned %#x.\n", ret);
	} else {
		ret = createTarTailer(2ULL, &s_daTarTailer);
		if (ret != 0) {
			DA_PRINT_ERROR("TarTree", 228);
			sceClibPrintf("TarTailer::Generate() returned %#x.\n", ret);
		} else {
			for (int idx = 0; whiteList->entries[idx] != NULL; ++idx) {
				const DaWhiteListEntry *entry = whiteList->entries[idx];
				bool isFatal = false;
				if (entry->fpBefore != NULL) {
					ret = entry->fpBefore(&isFatal);
					if (ret != 0) {
						DA_PRINT_WARN("TarTree", 263);
						const char *label = (entry->imagePath != NULL) ? entry->imagePath : entry->path;
						sceClibPrintf("%s'sfpBefore() returned %#x and backup is skipped.\n",
							      label, ret);
						if (isFatal)
							break;
						ret = 0;
						continue;
					}
				}

				ret = scanner.init(entry->path);
				if (ret == 0) {
					SceIoDirent dirEnt;
					char fullPath[1024];
					bool isEmpty = false;
					for (;;) {
						if ((s_daCancelFlags & 1U) != 0) {
							DA_PRINT_MSG("TarTree", 282);
							sceClibPrintf("archive is canceled.\n");
							ret = DA_ERR_CANCELED;
							break;
						}
						ret = scanner.getEntry(&dirEnt, &isEmpty);
						if (ret != 0 || isEmpty) {
							if (scanner.depth == 0) {
								ret = 0;
								break;
							}
							scanner.decrementDepth();
							continue;
						}
						if (sce_paf_strlen(scanner.currentPath) +
						    sce_paf_strlen(dirEnt.d_name) + 1U > 1024U) {
							DA_PRINT_WARN("TarTree", 312);
							sceClibPrintf("%s/%s is skipped because of path's length.\n",
								      scanner.currentPath, dirEnt.d_name);
							continue;
						}
						sce_paf_strncpy(fullPath, scanner.currentPath, 1024U);
						sce_paf_strncat(fullPath, dirEnt.d_name,
								1024U - sce_paf_strlen(dirEnt.d_name));
						if (entry->skipList != NULL &&
						    daMatchFilterList(entry->skipList, fullPath) != 0 &&
						    sce_paf_strlen(fullPath) != sce_paf_strlen(entry->path)) {
							continue;
						}
						bool psidBound = (entry->psidBoundList != NULL &&
								  daMatchFilterList(entry->psidBoundList, fullPath) != 0);
						ret = daGenerateTarData(fullPath, &dirEnt, psidBound, entry, outPipe);
						if (ret != 0) {
							DA_PRINT_ERROR("TarTree", 339);
							sceClibPrintf("GenerateTarData(%s) returned %#x.\n",
								      fullPath, ret);
							break;
						}
						if (SCE_STM_ISDIR(dirEnt.d_stat.st_mode))
							scanner.incrementDepth(dirEnt.d_name);
					}
					int finRet = scanner.final();
					if (finRet != 0 && ret == 0)
						ret = finRet;
				}

				if (entry->fpFinal != NULL) {
					isFatal = false;
					int finalRet = entry->fpFinal(&isFatal, ret);
					if (finalRet != 0) {
						DA_PRINT_WARN("TarTree", 370);
						const char *label = (entry->imagePath != NULL) ? entry->imagePath : entry->path;
						sceClibPrintf("%s's fpFinal() returned %#x.\n", label, finalRet);
						if (isFatal || ret != 0) {
							if (ret == 0)
								ret = finalRet;
							break;
						}
					}
				}
				if (ret != 0)
					break;
			}
		}
	}

	int st = 0;
	if (ret != 0) {
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		st = outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
		if (ret == 0)
			ret = st;
	}

	if (s_daTarTailer != NULL) {
		delete s_daTarTailer;
		s_daTarTailer = NULL;
	}
	if (s_daTarHeader != NULL) {
		delete s_daTarHeader;
		s_daTarHeader = NULL;
	}
	return ret;
}

/* 0x810234B8 */
static int daRestorePath(const char *dstDir, TarHeader *header, DaPipe *inPipe,
			 DaProgressCallback progressCb, void *userData)
{
	SceIoStat *stat = NULL;
	char targetPath[1024];
	SceSize readSize = 0;

	header->getStat(&stat);
	char *relPath = NULL;
	header->getRelativePath(&relPath);
	SceSize dstLen = sce_paf_strlen(dstDir);
	if (dstLen + sce_paf_strlen(relPath) >= sizeof(targetPath)) {
		DA_PRINT_ERROR("RestorePath", 544);
		sceClibPrintf("tarHeader::getTargetPath() returned %#x\n", DA_ERR_NAME_TOO_LONG);
		return DA_ERR_CORRUPTED;
	}
	sce_paf_strncpy(targetPath, dstDir, sizeof(targetPath));
	sce_paf_strncat(targetPath, relPath, sizeof(targetPath) - dstLen);

	int ret = 0;
	if (SCE_STM_ISDIR(stat->st_mode)) {
		ret = sceIoMkdir(targetPath, 6);
		if (ret != 0 && ret != static_cast<int>(0x80010011)) {
			DA_PRINT_ERROR("RestorePath", 554);
			sceClibPrintf("sceIoMkdir(%s) returned %#x.\n", targetPath, ret);
			return ret;
		}
		ret = 0;
	} else {
		SceUID fd = sceIoOpen(targetPath, SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 6);
		if (fd < 0) {
			DA_PRINT_ERROR("RestorePath", 563);
			sceClibPrintf("sceIoOpen(%s) returned %#x.\n", targetPath, fd);
			return fd;
		}
		SceUInt64 remaining = static_cast<SceUInt64>(stat->st_size);
		while (remaining != 0) {
			SceSize want = DA_IO_CHUNK_SIZE;
			if (remaining < DA_IO_CHUNK_SIZE)
				want = static_cast<SceSize>((remaining + 1023U) & ~1023U);
			int r = inPipe->read2(s_daTarBuf, want, &readSize);
			if (r != 0 || readSize != want) {
				DA_PRINT_ERROR("RestorePath", 577);
				sceClibPrintf("pipe::read2() retuned %#x. size(rs=%d, rs2=%d).\n",
					      r, want, readSize);
				ret = (r != 0) ? r : DA_ERR_CORRUPTED;
				break;
			}
			SceSize writeLen = (remaining >= readSize) ? readSize
								   : static_cast<SceSize>(remaining);
			SceSSize w = sceIoWrite(fd, s_daTarBuf, writeLen);
			if (w < 0) {
				DA_PRINT_ERROR("RestorePath", 588);
				ret = static_cast<int>(w);
				sceClibPrintf("sceIoWrite(%s, %d) returned %#x.\n",
					      targetPath, writeLen, ret);
				break;
			}
			s_daRestoredBytes += writeLen;
			if (progressCb != NULL)
				progressCb(s_daRestoredBytes, s_daRestoreFileTotal, userData);
			remaining -= writeLen;
		}
		sceIoClose(fd);
		if (ret != 0)
			return ret;
	}

	SceUInt32 chstatBits = ((stat->st_mode & 0x180U) != 0 ? 1U : 0U) | 0x38U;
	if (SCE_STM_ISREG(stat->st_mode))
		chstatBits |= 4U;
	if (stat->st_attr != 0)
		chstatBits |= 0x10000U;
	sceIoChstat(targetPath, stat, chstatBits);

	ret = inPipe->read2(s_daTarTailer->getData(), s_daTarTailer->getSize(), &readSize);
	if (ret != 0 || readSize != 1024U) {
		DA_PRINT_ERROR("RestorePath", 626);
		sceClibPrintf("pipe::read2() retuned %#x. size(rs=%d, rs2=%d).\n", ret, 1024, readSize);
		return (readSize == 4U) ? ret : DA_ERR_CORRUPTED;
	}
	if (!s_daTarTailer->isValid()) {
		DA_PRINT_ERROR("RestorePath", 632);
		sceClibPrintf("image is corrupted. pathBuf=%s\n", targetPath);
		s_daTarTailer->dump();
		return DA_ERR_CORRUPTED;
	}
	if (s_daTarTailer->hasError()) {
		if (SCE_STM_ISREG(stat->st_mode)) {
			ret = sceIoRemove(targetPath);
			if (ret != 0) {
				DA_PRINT_ERROR("RestorePath", 645);
				sceClibPrintf("sceIoRemove(%s) returned %#x.\n", targetPath, ret);
				return ret;
			}
		} else {
			ret = sceIoRmdir(targetPath);
			if (ret != 0) {
				DA_PRINT_ERROR("RestorePath", 651);
				sceClibPrintf("sceIoRmdir(%s) returned %#x.\n", targetPath, ret);
				return ret;
			}
		}
		DA_PRINT_MSG("RestorePath", 655);
		sceClibPrintf("%s was removed because of corrupted image.\n", targetPath);
	}
	return ret;
}

/* 0x81023926 */
static int daRestoreTreeThread(SceSize argSize, void *argp)
{
	(void)argSize;
	DaRestoreTreeArg *arg = *static_cast<DaRestoreTreeArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	const char *dstDir = arg->dstDir;

	TarHeader *header = NULL;
	s_daRestoredBytes = 0;

	int ret = createTarHeader(arg->tarVersion, &header);
	if (ret != 0) {
		DA_PRINT_ERROR("RestoreTree", 781);
		sceClibPrintf("TarHeader::Generate() returned %#x.\n", ret);
	} else {
		ret = createTarTailer(arg->tarVersion, &s_daTarTailer);
		if (ret != 0) {
			DA_PRINT_ERROR("RestoreTree", 788);
			sceClibPrintf("TarTailer::Generate() returned %#x.\n", ret);
		} else {
			SceKernelOpenPsId psid;
			ret = sceKernelGetOpenPsId(&psid);
			if (ret != 0) {
				DA_PRINT_ERROR("RestoreTree", 796);
				sceClibPrintf("sceKernelGetOpenPsId() returned %#x.\n", ret);
			} else {
				SceSize readSize = 0;
				for (;;) {
					if ((s_daCancelFlags & 1U) != 0) {
						DA_PRINT_MSG("RestoreTree", 808);
						sceClibPrintf("archive is canceled.\n");
						ret = DA_ERR_CANCELED;
						break;
					}
					ret = inPipe->read2(header->getData(), header->getSize(), &readSize);
					if (ret != 0) {
						DA_PRINT_ERROR("RestoreTree", 816);
						sceClibPrintf("pipe::read2() returned %#x.\n", ret);
						break;
					}
					if (readSize == 0)
						break;
					if (readSize < header->getSize()) {
						DA_PRINT_ERROR("RestoreTree", 819);
						sceClibPrintf("BackupImage is corrupted(length is short).\n");
						ret = DA_ERR_CORRUPTED;
						break;
					}
					if (!header->isValid()) {
						DA_PRINT_ERROR("RestoreTree", 828);
						sceClibPrintf("BackupImage is corrupted(check sum).\n");
						header->dump();
						ret = DA_ERR_CORRUPTED;
						break;
					}
					char *parentPath = NULL;
					int attr = 0;
					char *relPath = NULL;
					header->getPaths(&parentPath, &attr, &relPath);
					ret = daRestorePath(dstDir, header, inPipe, arg->progressCb, arg->userData);
					if (ret != 0) {
						DA_PRINT_ERROR("RestoreTree", 902);
						sceClibPrintf("RestorePath() returned %#x.\n", ret);
						break;
					}
				}
			}
		}
	}

	if (ret != 0) {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	}
	if (s_daTarTailer != NULL) {
		delete s_daTarTailer;
		s_daTarTailer = NULL;
	}
	if (header != NULL) {
		delete header;
		header = NULL;
	}
	return ret;
}

/* 0x81023C00 */
static int daLaunchThread(const char *threadName, SceKernelThreadEntry entry,
			  SceUID *outThreadId, void *args, int prioDelta, int cpuAffinity)
{
	if (threadName == NULL || entry == NULL || outThreadId == NULL || args == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "launchThread", 230,
			      "threadName && entry && _threadId && pArgs");
		for (;;)
			;
	}
	*outThreadId = -1;
	SceUID thid = sceKernelCreateThread(threadName, entry, prioDelta + 0x10000100,
					    0x2000, 0, cpuAffinity, NULL);
	if (thid < 0) {
		DA_PRINT_ERROR("launchThread", 242);
		sceClibPrintf("sceKernelCreateThread(%s) returned %#x.\n", threadName, thid);
		*outThreadId = thid;
	}
	void *argPtr = args;
	int ret = sceKernelStartThread(thid, sizeof(argPtr), &argPtr);
	if (ret < 0) {
		DA_PRINT_ERROR("launchThread", 248);
		sceClibPrintf("sceKrnelStartThread(%s) returned %#x.\n", threadName, ret);
		sceKernelDeleteThread(thid);
		return ret;
	}
	*outThreadId = thid;
	return 0;
}

/* 0x81023CF8 */
static int daMatchFilterList(const DaFilterList *filterList, const char *path)
{
	char copyBuf[1024];
	sce_paf_strncpy(copyBuf, path, sizeof(copyBuf));

	for (int i = 0; filterList->patterns[i] != NULL; ++i) {
		const DaFilterPattern *pat = filterList->patterns[i];
		char *cur = copyBuf;
		if (pat->tokens[0] == NULL)
			return 1;
		for (int j = 0; pat->tokens[j] != NULL; ++j) {
			cur = sce_paf_private_strtok(cur, pat->tokens[j]);
			if (cur == NULL)
				break;
			if (pat->tokens[j + 1] == NULL)
				return 1;
		}
	}
	return 0;
}

/* 0x81023D82 */
static int daPreCheck(const DaWhiteList *whiteList, SceUInt32 flags)
{
	(void)whiteList;
	(void)flags;
	return 0;
}

/* 0x81025130 */
static voidpf daZalloc(voidpf opaque, uInt items, uInt size)
{
	(void)opaque;
	if (items == 1U && size == DA_DEFLATE_STATE_SIZE) {
		if (s_daZlibStateUsed != 0) {
			sceClibPrintf("ASSERT(%s %d \"%s\")\n", "_zalloc", 74, "zlibStateBufCounter==0");
			for (;;)
				;
		}
		s_daZlibStateUsed = 1;
		return s_daZlibStateBuf;
	}
	return sce_paf_malloc(items * size);
}

/* 0x81025184 */
static void daZfree(voidpf opaque, voidpf address)
{
	(void)opaque;
	if (address == s_daZlibStateBuf) {
		if (s_daZlibStateUsed != 1) {
			sceClibPrintf("ASSERT(%s %d \"%s\")\n", "_zfree", 87, "zlibStateBufCounter==1");
			for (;;)
				;
		}
		s_daZlibStateUsed = 0;
	} else {
		sce_paf_free(address);
	}
}

/* 0x810246F8 */
static int daCompressZlib(SceSize argSize, void *argp)
{
	(void)argSize;
	DaCompressArg *arg = *static_cast<DaCompressArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	DaPipe *outPipe = arg->outPipe;

	z_stream strm;
	strm.zalloc = daZalloc;
	strm.zfree = daZfree;
	strm.opaque = Z_NULL;

	SceUInt64 totalRead = 0;
	SceSize readSize = 0;
	int ret = deflateInit(&strm, Z_DEFAULT_COMPRESSION);
	if (ret != Z_OK) {
		DA_PRINT_ERROR("CompressZlib", 135);
		sceClibPrintf("deflateInit() returned %#x(%#x).\n", ret, daZlibToErr(ret));
	} else {
		int flush = Z_NO_FLUSH;
		do {
			if ((s_daCancelFlags & 1U) != 0) {
				DA_PRINT_MSG("CompressZlib", 145);
				sceClibPrintf("archive is canceled.\n");
				ret = DA_ERR_CANCELED;
				break;
			}
			ret = inPipe->read2(s_daZlibInBuf, DA_CRYPT_CHUNK_SIZE, &readSize);
			totalRead += readSize;
			if (ret != 0) {
				DA_PRINT_ERROR("CompressZlib", 154);
				sceClibPrintf("pipe::read(%d) returned %#x. totalReadSize=%llu\n",
					      DA_CRYPT_CHUNK_SIZE, ret, totalRead);
				break;
			}
			strm.next_in = s_daZlibInBuf;
			strm.avail_in = readSize;
			flush = (readSize != 0) ? Z_NO_FLUSH : Z_FINISH;
			bool writeFailed = false;
			do {
				strm.avail_out = DA_CRYPT_CHUNK_SIZE;
				strm.next_out = s_daZlibOutBuf;
				ret = deflate(&strm, flush);
				if (ret == Z_STREAM_ERROR) {
					sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "CompressZlib", 170,
						      "ret!=Z_STREAM_ERROR", ret);
					for (;;)
						;
				}
				SceSize have = DA_CRYPT_CHUNK_SIZE - strm.avail_out;
				int w = outPipe->write2(s_daZlibOutBuf, have, NULL);
				if (w != 0) {
					DA_PRINT_ERROR("CompressZlib", 175);
					sceClibPrintf("pipe1::write2(%d) returned %#x. totalReadSize=%llu\n",
						      have, w, totalRead);
					ret = w;
					writeFailed = true;
					break;
				}
			} while (strm.avail_out == 0);
			if (writeFailed)
				break;
			if (strm.avail_in != 0) {
				sceClibPrintf("ASSERT(%s %d \"%s\", %d)\n", "CompressZlib", 180,
					      "strm.avail_in==0", strm.avail_in);
				for (;;)
					;
			}
			if (arg->progressCb != NULL && readSize != 0)
				arg->progressCb(totalRead, arg->totalSize, arg->userData);
		} while (flush != Z_FINISH);
		if (ret == Z_OK && flush == Z_FINISH) {
			sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "CompressZlib", 187,
				      "ret==Z_STREAM_END", ret);
			for (;;)
				;
		}
		deflateEnd(&strm);
	}

	if (ret == Z_STREAM_END)
		ret = Z_OK;
	ret = daZlibToErr(ret);
	if (ret != 0) {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* 0x81024A3A */
static int daCompressNon(SceSize argSize, void *argp)
{
	(void)argSize;
	DaCompressArg *arg = *static_cast<DaCompressArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	DaPipe *outPipe = arg->outPipe;
	SceUInt64 totalRead = 0;
	SceSize readSize = 0;
	int ret = 0;

	for (;;) {
		if ((s_daCancelFlags & 1U) != 0) {
			DA_PRINT_MSG("CompressNon", 251);
			sceClibPrintf("archive is canceled.\n");
			ret = DA_ERR_CANCELED;
			break;
		}
		ret = inPipe->read(s_daZlibCopyBuf, DA_CRYPT_CHUNK_SIZE, &readSize);
		if (ret != 0) {
			DA_PRINT_ERROR("CompressNon", 258);
			sceClibPrintf("pipe::read(%d) returned %#x. totalReadSize=%llu\n",
				      DA_CRYPT_CHUNK_SIZE, ret, totalRead);
			break;
		}
		totalRead += readSize;
		if (readSize == 0)
			break;
		ret = outPipe->write2(s_daZlibCopyBuf, readSize, NULL);
		if (ret != 0) {
			DA_PRINT_ERROR("CompressNon", 269);
			sceClibPrintf("pipe1::write(%d) returned %#x. totalReadSize=%llu\n",
				      readSize, ret, totalRead);
			break;
		}
		if (arg->progressCb != NULL)
			arg->progressCb(totalRead, arg->totalSize, arg->userData);
	}

	if (ret == 0) {
		ret = outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
	} else {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* 0x81024BAC */
static int daCompressThread(SceSize argSize, void *argp)
{
	DaCompressArg *arg = *static_cast<DaCompressArg **>(argp);
	switch (arg->mode) {
	case 0:
		return daCompressZlib(argSize, argp);
	case 1:
		return daCompressNon(argSize, argp);
	default:
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "Compress", 319, "0");
		for (;;)
			;
	}
}

/* 0x81024BF0 */
static int daDecompressZlib(SceSize argSize, void *argp)
{
	(void)argSize;
	DaDecompressArg *arg = *static_cast<DaDecompressArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	DaPipe *outPipe = arg->outPipe;

	z_stream strm;
	strm.zalloc = daZalloc;
	strm.zfree = daZfree;
	strm.opaque = Z_NULL;
	strm.avail_in = 0;
	strm.next_in = Z_NULL;

	SceUInt64 totalRead = 0;
	SceSize readSize = 0;
	int ret = inflateInit(&strm);
	if (ret != Z_OK) {
		DA_PRINT_ERROR("DecompressZlib", 366);
		sceClibPrintf("inflateInit() returned %#x(%#x).\n", ret, daZlibToErr(ret));
	} else {
		for (;;) {
			if ((s_daCancelFlags & 1U) != 0) {
				DA_PRINT_MSG("DecompressZlib", 376);
				sceClibPrintf("restore is canceled.\n");
				ret = DA_ERR_CANCELED;
				break;
			}
			ret = inPipe->read(s_daZlibInBuf, DA_CRYPT_CHUNK_SIZE, &readSize);
			totalRead += readSize;
			if (ret != 0) {
				DA_PRINT_ERROR("DecompressZlib", 384);
				sceClibPrintf("pipe::read(%d) returned %#x. totalReadSize=%lld\n",
					      DA_CRYPT_CHUNK_SIZE, ret, totalRead);
				break;
			}
			if (readSize == 0)
				break;
			strm.next_in = s_daZlibInBuf;
			strm.avail_in = readSize;
			bool stopInflate = false;
			do {
				strm.avail_out = DA_CRYPT_CHUNK_SIZE;
				strm.next_out = s_daZlibOutBuf;
				ret = inflate(&strm, Z_NO_FLUSH);
				if (ret == Z_STREAM_ERROR) {
					sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "DecompressZlib", 399,
						      "ret!=Z_STREAM_ERROR", ret);
					for (;;)
						;
				}
				if (ret == Z_NEED_DICT)
					ret = Z_DATA_ERROR;
				if (ret == Z_DATA_ERROR || ret == Z_MEM_ERROR) {
					DA_PRINT_ERROR("DecompressZlib", 405);
					sceClibPrintf("inflate() returned %#x.\n", ret);
					stopInflate = true;
					break;
				}
				if ((s_daCancelFlags & 1U) != 0) {
					DA_PRINT_MSG("DecompressZlib", 411);
					sceClibPrintf("restore is canceled.\n");
					ret = DA_ERR_CANCELED;
					stopInflate = true;
					break;
				}
				int w = outPipe->write2(s_daZlibOutBuf, DA_CRYPT_CHUNK_SIZE - strm.avail_out, NULL);
				if (w != 0) {
					DA_PRINT_ERROR("DecompressZlib", 420);
					sceClibPrintf("pipe1::write2(%d) returned %#x. totalReadSize=%lld\n",
						      readSize, w, totalRead);
					ret = w;
					stopInflate = true;
					break;
				}
			} while (strm.avail_out == 0);
			if (stopInflate)
				break;
		}
		inflateEnd(&strm);
	}

	if (ret == Z_STREAM_END)
		ret = Z_OK;
	int finalErr = daZlibToErr(ret);
	if (finalErr == DA_ERR_ZLIB_DATA) {
		DA_PRINT_MSG("DecompressZlib", 444);
		sceClibPrintf("%#x is replaced with %#x.\n", DA_ERR_ZLIB_DATA, DA_ERR_CORRUPTED);
		finalErr = DA_ERR_CORRUPTED;
	}
	if (finalErr == 0) {
		finalErr = outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
	} else {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, finalErr);
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, finalErr);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(finalErr);
	return 0;
}

/* 0x81024F9A */
static int daDecompressNon(SceSize argSize, void *argp)
{
	(void)argSize;
	DaDecompressArg *arg = *static_cast<DaDecompressArg **>(argp);
	DaPipe *inPipe = arg->inPipe;
	DaPipe *outPipe = arg->outPipe;
	SceUInt64 totalRead = 0;
	SceSize readSize = 0;
	int ret = 0;

	for (;;) {
		if ((s_daCancelFlags & 1U) != 0) {
			DA_PRINT_MSG("DecompressNon", 494);
			sceClibPrintf("archive is canceled.\n");
			ret = DA_ERR_CANCELED;
			break;
		}
		ret = inPipe->read(s_daZlibInBuf, DA_CRYPT_CHUNK_SIZE, &readSize);
		if (ret != 0) {
			DA_PRINT_ERROR("DecompressNon", 501);
			sceClibPrintf("pipe::read(%d) returned %#x. totalReadSize=%lld\n",
				      DA_CRYPT_CHUNK_SIZE, ret, totalRead);
			break;
		}
		totalRead += readSize;
		if (readSize == 0)
			break;
		ret = outPipe->write2(s_daZlibInBuf, readSize, NULL);
		if (ret != 0) {
			DA_PRINT_ERROR("DecompressNon", 512);
			sceClibPrintf("pipe1::write(%d) returned %#x. totalReadSize=%lld\n",
				      readSize, ret, totalRead);
			break;
		}
	}

	if (ret == 0) {
		ret = outPipe->setAndNotifyStatus(PIPE_STATUS_EOF, 0);
	} else {
		int st = 0;
		inPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			inPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
		outPipe->getStatus(&st, NULL);
		if (st == PIPE_STATUS_OPEN)
			outPipe->setAndNotifyStatus(PIPE_STATUS_CLOSED, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* 0x810250EC */
static int daDecompressThread(SceSize argSize, void *argp)
{
	DaDecompressArg *arg = *static_cast<DaDecompressArg **>(argp);
	switch (arg->mode) {
	case 0:
		return daDecompressZlib(argSize, argp);
	case 1:
		return daDecompressNon(argSize, argp);
	default:
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "Decompress", 558, "0");
		for (;;)
			;
	}
}
