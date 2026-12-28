#include "plus_auto_upload.h"

#include <string.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
extern "C" {
#include <kernel/openpsid.h>
}
#include <std/stdio.h>
#include <std/string.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <datetime/datetime.h>

extern "C" {
SceInt32 sceAppMgrGetUserDirPath(SceInt32 type, char *path, SceSize size);
SceInt32 sceRegMgrGetKeyInt(const char *category, const char *name, SceInt32 *buf);
SceInt32 sceRegMgrGetKeyBin(const char *category, const char *name, void *buf, SceSize size);
}

#define PLUS_ERR_INVALID_ARG   ((SceInt32)0x801048C0)
#define PLUS_ERR_NOT_FOUND     ((SceInt32)0x801048C1)
#define PLUS_ERR_IO_SHORT      ((SceInt32)0x801048C2)
#define PLUS_ERR_UNIQUE_NAME   ((SceInt32)0x801048C3)
#define PLUS_ERR_LIST_FULL     ((SceInt32)0x801048C4)
#define PLUS_ERR_BAD_MAGIC     ((SceInt32)0x801048C5)
#define PLUS_ERR_DUPLICATE     ((SceInt32)0x801048C6)
#define PLUS_ERR_NO_MEMORY     ((SceInt32)0x801048C7)
#define PLUS_ERR_CANCELED      ((SceInt32)0x801048C8)
#define PLUS_ERR_PATH_TOO_LONG ((SceInt32)0x801048C9)
#define PLUS_ERR_SLOT_BROKEN   ((SceInt32)0x801048D0)
#define PLUS_ERR_MAX_DEPTH     ((SceInt32)0x801048D1)
#define PLUS_ERR_EXIST         ((SceInt32)0x80010011)
#define PLUS_ERR_PAF_NOENT     ((SceInt32)0x80AF5022)

typedef struct PlusDevInfoOut {
	SceUInt64 maxSize;
	SceUInt64 freeSize;
	SceUInt32 clusterSize;
	SceUInt32 extra;
} PlusDevInfoOut;

typedef struct PlusSdSlotHeader {
	SceUInt8 headerInfo[8];
	SceUInt32 slotCount;
	SceUInt8 headerBody[0x1F4];
	SceUInt8 slotUsed[0x200];
} PlusSdSlotHeader;

static SceUInt8 s_dirSizeCancelFlag = 0;
static SceUInt64 s_dirSizeClusterSize = 0;
static SceUInt64 s_dirSizeTotal = 0;
static SceUInt32 s_dirSizePathLen = 0;
static char s_dirSizePathBuf[0x401];
#ifdef PLUS_GAMEDATA_EXTRA
static paf::thread::RMutex *s_sdListMutexPtr = NULL;
static inline paf::thread::RMutex &getSdListMutex(void)
{
	if (s_sdListMutexPtr == NULL)
		s_sdListMutexPtr = new paf::thread::RMutex("SceGameDataSDList", 0);
	return *s_sdListMutexPtr;
}
#define s_sdListMutex (getSdListMutex())
#else
static paf::thread::RMutex s_sdListMutex("SceGameDataSDList", 0);
#endif

static inline __attribute__((always_inline)) SceInt32 validateShortId(const char *str)
{
	if (str == NULL || str[0] == '\0')
		return PLUS_ERR_INVALID_ARG;
	for (SceUInt32 i = 1; i < 16; ++i) {
		if (str[i] == '\0')
			return 0;
	}
	return PLUS_ERR_INVALID_ARG;
}

static inline __attribute__((always_inline)) SceInt32 buildSavedataPlusRoot(char *outPath)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	SceInt32 ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret >= 0) {
		(void)sce_paf_strlen(userDir);
		sce_paf_strncat(outPath, userDir, sce_paf_strlen(userDir));
		outPath[sce_paf_strlen(outPath)] = '/';
		sce_paf_strncat(outPath, "savedata_plus", sce_paf_strlen("savedata_plus"));
	}
	return ret;
}

static SceInt32 calcDirSizeStep(char *pathBuf, SceUInt32 *pathLen,
				SceUInt32 *entryIndices, SceInt32 *depth, SceInt32 *outErr)
{
	paf::LocalFileStat st;
	SceInt32 ret = paf::LocalFile::Getstat(pathBuf, &st);
	if (ret < 0) {
		if (outErr != NULL)
			*outErr = ret;
		return 2;
	}

	if (st.st_mode == 0x2000 || st.st_mode == 0x4000) {
		paf::LocalFileStat fileSt;
		ret = paf::LocalFile::Getstat(pathBuf, &fileSt);
		if (ret < 0) {
			if (outErr != NULL)
				*outErr = ret;
			return 2;
		}
		SceUInt64 sz = (SceUInt64)fileSt.st_size;
		if (s_dirSizeClusterSize != 0)
			sz = ((sz + s_dirSizeClusterSize - 1) / s_dirSizeClusterSize) * s_dirSizeClusterSize;
		s_dirSizeTotal += sz;
		return 1;
	}

	SceUID dfd = sceIoDopen(pathBuf);
	if (dfd < 0) {
		if (outErr != NULL)
			*outErr = dfd;
		return 2;
	}

	SceIoDirent dirent;
	SceUInt32 idx = 0;
	for (;;) {
		SceInt32 dreadRet = sceIoDread(dfd, &dirent);
		if (dreadRet <= 0)
			break;
		SceUInt32 skipCount = entryIndices[*depth];
		if (skipCount != 0 && idx < skipCount) {
			++idx;
			continue;
		}
		if ((dirent.d_stat.st_mode & 0x1000) != 0) {
			if (sce_paf_strncmp(dirent.d_name, ".", 2) == 0 ||
			    sce_paf_strncmp(dirent.d_name, "..", 3) == 0) {
				++idx;
				continue;
			}
			sceIoDclose(dfd);
			entryIndices[*depth] = idx + 1;
			SceSize nameLen = sce_paf_strlen(dirent.d_name);
			SceInt32 pushErr = PLUS_ERR_PATH_TOO_LONG;
			if ((SceSize)(SceUInt8)pathBuf[0] + nameLen + 1 <= 0xFE) {
				sce_paf_strncat(pathBuf, "/", 2);
				sce_paf_strncpy(&pathBuf[*pathLen + 1], dirent.d_name, nameLen);
				SceUInt32 newLen = *pathLen + (SceUInt32)nameLen + 1;
				*pathLen = newLen;
				pathBuf[newLen] = '\0';
				pushErr = 0;
			}
			if (pushErr < 0) {
				if (outErr != NULL)
					*outErr = pushErr;
				return 2;
			}
			++(*depth);
			return 0;
		}

		SceUInt64 sz = (SceUInt64)dirent.d_stat.st_size;
		if (s_dirSizeClusterSize != 0)
			sz = ((sz + s_dirSizeClusterSize - 1) / s_dirSizeClusterSize) * s_dirSizeClusterSize;
		s_dirSizeTotal += sz;
		++idx;
	}

	sceIoDclose(dfd);
	entryIndices[*depth] = 0;
	--(*depth);
	if (*depth < 0) {
		if (outErr != NULL)
			*outErr = 0;
		return 1;
	}

	char *slash = sce_paf_strrchr(pathBuf, '/');
	if (slash == NULL) {
		if (outErr != NULL)
			*outErr = PLUS_ERR_PATH_TOO_LONG;
		return 2;
	}
	*slash = '\0';
	*pathLen = (SceUInt32)(slash - pathBuf);
	return 0;
}

extern "C" SceInt32 plusCalcDirSize(const char *devPath, const char *dirPath,
				    SceUInt64 *outSize, SceUInt64 defaultClusterSize)
{
	s_dirSizeClusterSize = defaultClusterSize;
	s_dirSizeCancelFlag = 0;
	s_dirSizeTotal = 0;
	sce_paf_memset(s_dirSizePathBuf, 0, sizeof(s_dirSizePathBuf));

	const char *colon = sce_paf_strchr(devPath, ':');
	if (colon == NULL)
		return PLUS_ERR_INVALID_ARG;

	char devName[32];
	SceSize prefixLen = (SceSize)(colon - devPath);
	sce_paf_strncpy(devName, devPath, prefixLen + 1);
	devName[prefixLen + 1] = '\0';

	PlusDevInfoOut devInfo;
	SceInt32 err = sceIoDevctl(devName, 0x3001, NULL, 0, &devInfo, sizeof(devInfo));
	if (err >= 0)
		s_dirSizeClusterSize = devInfo.clusterSize;

	s_dirSizePathLen = (SceUInt32)sce_paf_strlen(dirPath);
	if (s_dirSizePathLen > 0x400)
		return PLUS_ERR_INVALID_ARG;

	sce_paf_strncpy(s_dirSizePathBuf, dirPath, 0x400);
	SceInt32 depth = 0;
	SceUInt32 *entryIndices = new SceUInt32[128];
	if (entryIndices == NULL)
		return PLUS_ERR_NO_MEMORY;

	sce_paf_memset(entryIndices, 0, sizeof(SceUInt32) * 128);
	s_dirSizeTotal += s_dirSizeClusterSize;

	for (;;) {
		if (depth >= 128) {
			err = PLUS_ERR_MAX_DEPTH;
			break;
		}
		if (s_dirSizeCancelFlag != 0) {
			err = PLUS_ERR_CANCELED;
			break;
		}
		SceInt32 step = calcDirSizeStep(s_dirSizePathBuf, &s_dirSizePathLen,
						entryIndices, &depth, &err);
		if (step == 1 || step == 2)
			break;
	}

	*outSize = s_dirSizeTotal;
	delete[] entryIndices;
	return err;
}

static SceInt32 readSlotChunk(char *workBuf, SceUID fd, SceUInt32 offset,
			      SceInt32 *outOffsetInChunk, SceUInt32 *ioCurChunk)
{
	if (workBuf == NULL)
		return PLUS_ERR_INVALID_ARG;

	SceUInt32 chunk = 0;
	SceInt32 inChunk = 0;
	if (offset != 0) {
		chunk = offset >> 15;
		inChunk = (SceInt32)(offset & 0x7FFF);
	}

	if (*ioCurChunk != chunk) {
		SceOff seekRet = sceIoLseek(fd, (SceOff)(chunk << 15), SCE_SEEK_SET);
		if (seekRet < 0)
			return (SceInt32)seekRet;
		SceInt32 rd = sceIoRead(fd, workBuf, 0x8000);
		if (rd < 0)
			return rd;
		if (rd < 0x8000) {
			for (SceInt32 i = rd; i < 0x8000; ++i)
				workBuf[i] = 0;
		}
	}

	*ioCurChunk = chunk;
	*outOffsetInChunk = inChunk;
	return 0;
}

extern "C" SceInt32 plusCheckSavedataSlotBroken(const char *saveDirPath, char *workBuf)
{
	if (workBuf == NULL || saveDirPath == NULL)
		return PLUS_ERR_INVALID_ARG;

	SceUInt32 slotStatus = 0;
	SceInt32 chunkOffset = 0;
	SceUInt32 curChunk = 0xFFFFFFFF;
	char slotPath[260];
	sceClibMemset(slotPath, 0, 256);
	sce_paf_snprintf(slotPath, 256, "%s%s/%s", saveDirPath, "sce_sys", "sdslot.dat");

	SceUID fd = sceIoOpen(slotPath, SCE_O_RDONLY, 0);
	if (fd < 0)
		return fd;

	SceInt32 ret = readSlotChunk(workBuf, fd, 0, &chunkOffset, &curChunk);
	if (ret == 0) {
		PlusSdSlotHeader hdr;
		sceClibMemcpy_safe(&hdr, &workBuf[chunkOffset], sizeof(hdr));
		for (SceUInt32 i = 0; i < hdr.slotCount; ++i) {
			if (hdr.slotUsed[i] == 1) {
				ret = readSlotChunk(workBuf, fd, (i + 1) * 0x400, &chunkOffset, &curChunk);
				if (ret != 0)
					break;
				sceClibMemcpy_safe(&slotStatus, &workBuf[chunkOffset], sizeof(slotStatus));
				if (slotStatus != 0) {
					ret = PLUS_ERR_SLOT_BROKEN;
					break;
				}
			}
		}
	}

	sceIoClose(fd);
	return ret;
}

static SceInt32 generateUniqueSdTrashName(const char *dirPath, const char *prefix,
					  char *outName, SceSize maxLen)
{
	if (outName == NULL || maxLen < sce_paf_strlen(prefix) + 23)
		return PLUS_ERR_UNIQUE_NAME;

	paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
	char fullPath[288];
	for (SceInt32 i = 0; i < 1000; ++i) {
		dt = paf::datetime::DateTime::UTC();
		sce_paf_snprintf(outName, maxLen, "%s%04u%02u%02u%02u%02u%02u%08u",
				 prefix,
				 (unsigned int)dt.m_year,
				 (unsigned int)dt.m_month,
				 (unsigned int)dt.m_day,
				 (unsigned int)dt.m_hour,
				 (unsigned int)dt.m_minute,
				 (unsigned int)dt.m_second,
				 (unsigned int)dt.m_microsecond);
		sce_paf_snprintf(fullPath, sizeof(fullPath), "%s%c%s", dirPath, '/', outName);
		paf::LocalFileStat st;
		if (paf::LocalFile::Getstat(fullPath, &st) != 0)
			return 0;
	}
	sce_paf_memset(outName, 0, maxLen);
	return PLUS_ERR_UNIQUE_NAME;
}

extern "C" SceInt32 plusInitSdusHeader(PlusSdusHeader *header)
{
	if (header == NULL)
		return PLUS_ERR_INVALID_ARG;

	sce_paf_memset(header, 0, sizeof(*header));
	sce_paf_memcpy(header->magic, "SDUS", 4);
	header->version = 1;

	if (sceRegMgrGetKeyInt("/CONFIG/NP2", "current_account2", &header->currentAccount) < 0)
		header->currentAccount = 0;

	SceKernelOpenPsId openPsId;
	memset(&openPsId, 0, sizeof(openPsId));
	SceInt32 ret = sceKernelGetOpenPsId(&openPsId);
	if (ret >= 0)
		sce_paf_memcpy(header->openPsId, &openPsId, sizeof(openPsId));
	if (ret != 0)
		return ret;

	header->accountId = 0;
	SceUInt8 accountBuf[8];
	ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", accountBuf, sizeof(accountBuf));
	if (ret >= 0)
		sce_paf_memcpy(&header->accountId, accountBuf, sizeof(accountBuf));
	return ret;
}

#if defined(PLUS_GAMEDATA_EXTRA) || defined(PLUS_AUTO_UPLOAD_ENABLE_ERROR_LOG)
int plusCreateDirRecursive(const char *path)
{
	return paf::Dir::CreateRecursive(path, 6);
}
#endif

extern "C" SceInt32 plusCreateAutoUploadSavedataList(SceUInt8 *outCorrupted)
{
	char path[256];
	sce_paf_memset(path, 0, sizeof(path));

	paf::LocalFileStat st;
	paf::common::SharedPtr<paf::File> file;
	SceInt32 err = buildSavedataPlusRoot(path);
	SceUInt8 corrupted = 0;

	if (err == 0) {
		path[sce_paf_strlen(path)] = '/';
		sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
		err = paf::Dir::CreateRecursive(path, 6);
		if (err == 0 || err == PLUS_ERR_EXIST) {
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "up_savedata_list.dat", sce_paf_strlen("up_savedata_list.dat"));
			err = paf::LocalFile::Getstat(path, &st);
			if (err != 0) {
				file = paf::LocalFile::Open(path, 0x203, 6, &err);
				if (err == 0 || err == PLUS_ERR_EXIST) {
					PlusSdusHeader header;
					err = plusInitSdusHeader(&header);
					if (err == 0 && file.get() != NULL) {
						SceInt32 wr = file->Write(&header, sizeof(header));
						if (wr < 0) {
							err = wr;
							corrupted = 1;
						} else if (wr != (SceInt32)sizeof(header)) {
							err = PLUS_ERR_IO_SHORT;
							corrupted = 1;
						}
					}
				} else {
					corrupted = 1;
				}
				if (file.get() != NULL)
					file->Close();
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

extern "C" SceInt32 plusResetAutoUploadSavedataList(SceUInt8 *outCorrupted)
{
	char trashPath[288];
	char srcPath[256];
	sce_paf_memset(trashPath, 0, 256);
	sce_paf_memset(srcPath, 0, sizeof(srcPath));

	paf::LocalFileStat st;
	paf::common::SharedPtr<paf::File> file;
	SceInt32 err = buildSavedataPlusRoot(srcPath);
	SceUInt8 corrupted = 0;

	if (err == 0) {
		err = paf::Dir::CreateRecursive(srcPath, 6);
		if (err == 0 || err == PLUS_ERR_EXIST) {
			sce_paf_strncpy(trashPath, srcPath, 0x11F);
			trashPath[sce_paf_strlen(trashPath)] = '/';
			sce_paf_strncat(trashPath, "trash", sce_paf_strlen("trash"));
			err = paf::Dir::CreateRecursive(trashPath, 6);
			if (err == 0 || err == PLUS_ERR_EXIST) {
				srcPath[sce_paf_strlen(srcPath)] = '/';
				sce_paf_strncat(srcPath, "auto_upload", sce_paf_strlen("auto_upload"));
				srcPath[sce_paf_strlen(srcPath)] = '/';
				sce_paf_strncat(srcPath, "up_savedata_list.dat", sce_paf_strlen("up_savedata_list.dat"));

				err = paf::LocalFile::Getstat(srcPath, &st);
				bool canRecreate = true;
				if (err == 0) {
					char trashName[32];
					err = generateUniqueSdTrashName(trashPath, "_SDUS_", trashName, sizeof(trashName));
					if (err == 0) {
						trashPath[sce_paf_strlen(trashPath)] = '/';
						sce_paf_strncat(trashPath, trashName, 31);
						err = paf::LocalFile::RenameFile(srcPath, trashPath);
						if (err != 0)
							canRecreate = false;
					} else {
						canRecreate = false;
					}
				}

				if (canRecreate) {
					file = paf::LocalFile::Open(srcPath, 0x203, 6, &err);
					if (err == 0 || err == PLUS_ERR_EXIST) {
						PlusSdusHeader header;
						err = plusInitSdusHeader(&header);
						if (err == 0) {
							SceInt32 wr = file->Write(&header, sizeof(header));
							if (wr < 0) {
								err = wr;
								corrupted = 1;
							} else if (wr != (SceInt32)sizeof(header)) {
								err = PLUS_ERR_IO_SHORT;
								corrupted = 1;
							}
						}
					} else {
						corrupted = 1;
					}
					if (file.get() != NULL)
						file->Close();
				}
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

extern "C" SceInt32 plusAddAutoUploadSavedataEntry(const char *titleId, const char *dirName,
						   const char *subTitle, SceUInt32 param)
{
	s_sdListMutex.Lock();
	SceInt32 err = 0;
	paf::LocalFileStat st;
	paf::common::SharedPtr<paf::File> file;

	err = validateShortId(titleId);
	if (err == 0) {
		err = validateShortId(dirName);
		if (err == 0) {
			char path[256];
			sce_paf_memset(path, 0, sizeof(path));
			err = buildSavedataPlusRoot(path);
			if (err == 0) {
				err = paf::Dir::CreateRecursive(path, 6);
				if (err == 0 || err == PLUS_ERR_EXIST) {
					path[sce_paf_strlen(path)] = '/';
					sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
					err = paf::Dir::CreateRecursive(path, 6);
					if (err == 0 || err == PLUS_ERR_EXIST) {
						path[sce_paf_strlen(path)] = '/';
						sce_paf_strncat(path, "up_savedata_list.dat", sce_paf_strlen("up_savedata_list.dat"));
						err = paf::LocalFile::Getstat(path, &st);
						bool existed = (err == 0);
						file = paf::LocalFile::Open(path, 0x203, 6, &err);

						SceInt32 corrupted = 0;
						if (err != 0 && err != PLUS_ERR_EXIST) {
							corrupted = 1;
						} else {
							PlusSdusHeader header;
							PlusSdusEntry entry;
							sce_paf_memset(&header, 0, sizeof(header));
							sce_paf_memset(&entry, 0, sizeof(entry));
							err = 0;

							bool readyToWrite = false;
							SceUInt32 count = 0;
							if (existed) {
								SceInt32 rd = file->Read(&header, sizeof(header));
								if (rd < 0) {
									err = rd;
									corrupted = 1;
								} else if (rd != (SceInt32)sizeof(header)) {
									err = PLUS_ERR_IO_SHORT;
									corrupted = 1;
								} else if (sce_paf_strncmp(header.magic, "SDUS", 4) != 0) {
									err = PLUS_ERR_BAD_MAGIC;
								} else if (header.entryCount >= 100) {
									err = PLUS_ERR_LIST_FULL;
								} else {
									readyToWrite = true;
									while (count < header.entryCount) {
										sce_paf_memset(&entry, 0, sizeof(entry));
										rd = file->Read(&entry, sizeof(entry));
										if (rd < 0) {
											err = rd;
											corrupted = 1;
											readyToWrite = false;
											break;
										}
										if (rd != (SceInt32)sizeof(entry)) {
											err = PLUS_ERR_IO_SHORT;
											corrupted = 1;
											readyToWrite = false;
											break;
										}
										if (entry.titleId[0] != '\0') {
											if (sce_paf_strncmp(entry.titleId, titleId, 16) == 0 &&
											    sce_paf_strncmp(entry.dirName, dirName, 16) == 0) {
												err = PLUS_ERR_DUPLICATE;
												readyToWrite = false;
												break;
											}
											++count;
										}
									}
								}
							} else {
								err = plusInitSdusHeader(&header);
								if (err == 0) {
									header.entryCount = 1;
									SceInt32 wr = file->Write(&header, sizeof(header));
									if (wr < 0) {
										err = wr;
										corrupted = 1;
									} else if (wr != (SceInt32)sizeof(header)) {
										err = PLUS_ERR_IO_SHORT;
										corrupted = 1;
									} else {
										readyToWrite = true;
									}
								}
							}

							if (readyToWrite) {
								sce_paf_memset(&entry, 0, sizeof(entry));
								sce_paf_strncpy(entry.titleId, titleId, 15);
								if (dirName != NULL)
									sce_paf_strncpy(entry.dirName, dirName, 15);
								if (subTitle != NULL)
									sce_paf_strncpy(entry.subTitle, subTitle, 63);
								entry.param = param;

								SceInt32 wr = file->Write(&entry, sizeof(entry));
								if (wr < 0) {
									err = wr;
									corrupted = 1;
								} else if (wr != (SceInt32)sizeof(entry)) {
									err = PLUS_ERR_IO_SHORT;
									corrupted = 1;
								} else if (existed) {
									SceInt64 seekRet = file->Seek(0, 0);
									if (seekRet < 0) {
										err = (SceInt32)seekRet;
										corrupted = 1;
									} else {
										header.entryCount = count + 1;
										wr = file->Write(&header, sizeof(header));
										if (wr < 0) {
											err = wr;
											corrupted = 1;
										} else if (wr != (SceInt32)sizeof(header)) {
											err = PLUS_ERR_IO_SHORT;
											corrupted = 1;
										}
									}
								}
							}
						}

						if (file.get() != NULL)
							file->Close();
						if (corrupted != 0) {
							SceUInt8 resetCorrupted = 0;
							plusResetAutoUploadSavedataList(&resetCorrupted);
						}
					}
				}
			}
		}
	}

	s_sdListMutex.Unlock();
	return err;
}

extern "C" SceInt32 plusRemoveAutoUploadSavedataByDirName(const char *dirName, SceUInt8 *outCorrupted)
{
	s_sdListMutex.Lock();
	SceInt32 err = validateShortId(dirName);
	bool corrupted = false;
	paf::common::SharedPtr<paf::File> file;

	if (err == 0) {
		char path[256];
		sce_paf_memset(path, 0, sizeof(path));
		err = buildSavedataPlusRoot(path);
		if (err == 0) {
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "up_savedata_list.dat", sce_paf_strlen("up_savedata_list.dat"));

			file = paf::LocalFile::Open(path, 3, 6, &err);
			if (err != 0) {
				corrupted = (err != PLUS_ERR_PAF_NOENT);
			} else {
				PlusSdusHeader header;
				sce_paf_memset(&header, 0, sizeof(header));
				SceInt32 rd = file->Read(&header, sizeof(header));
				if (rd < 0) {
					err = rd;
					corrupted = true;
				} else if (rd != (SceInt32)sizeof(header)) {
					err = PLUS_ERR_IO_SHORT;
					corrupted = true;
				} else if (sce_paf_strncmp(header.magic, "SDUS", 4) != 0) {
					err = PLUS_ERR_BAD_MAGIC;
				} else {
					PlusSdusEntry entry;
					sce_paf_memset(&entry, 0, sizeof(entry));
					SceInt64 filePos = sizeof(header);
					SceUInt32 validSeen = 0;
					bool found = false;
					bool ioErr = false;

					while (validSeen < header.entryCount) {
						sce_paf_memset(&entry, 0, sizeof(entry));
						rd = file->Read(&entry, sizeof(entry));
						if (rd < 0) {
							err = rd;
							corrupted = true;
							ioErr = true;
							break;
						}
						if (rd != (SceInt32)sizeof(entry)) {
							err = PLUS_ERR_IO_SHORT;
							corrupted = true;
							ioErr = true;
							break;
						}
						filePos += sizeof(entry);
						if (entry.titleId[0] != '\0') {
							if (sce_paf_strncmp(entry.dirName, dirName, 16) == 0) {
								found = true;
								break;
							}
							++validSeen;
						}
					}

					if (!ioErr) {
						if (!found) {
							err = PLUS_ERR_NOT_FOUND;
						} else {
							SceInt64 seekRet = file->Seek(filePos - (SceInt64)sizeof(entry), 0);
							if (seekRet < 0) {
								err = (SceInt32)seekRet;
								corrupted = true;
							} else {
								sce_paf_memset(&entry, 0, sizeof(entry));
								SceInt32 wr = file->Write(&entry, sizeof(entry));
								if (wr < 0) {
									err = wr;
									corrupted = true;
								} else if (wr != (SceInt32)sizeof(entry)) {
									err = PLUS_ERR_IO_SHORT;
									corrupted = true;
								} else {
									--header.entryCount;
									seekRet = file->Seek(0, 0);
									if (seekRet < 0) {
										err = (SceInt32)seekRet;
										corrupted = true;
									} else {
										wr = file->Write(&header, sizeof(header));
										if (wr < 0) {
											err = wr;
											corrupted = true;
										} else if (wr != (SceInt32)sizeof(header)) {
											err = PLUS_ERR_IO_SHORT;
											corrupted = true;
										}
									}
								}
							}
						}
					}
				}
			}

			if (file.get() != NULL)
				file->Close();
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted ? 1 : 0;

	if (err == PLUS_ERR_IO_SHORT || err == PLUS_ERR_PAF_NOENT || corrupted) {
		SceUInt8 resetCorrupted = 0;
		plusResetAutoUploadSavedataList(&resetCorrupted);
		if (err == PLUS_ERR_PAF_NOENT)
			err = PLUS_ERR_NOT_FOUND;
	}

	s_sdListMutex.Unlock();
	return err;
}

static SceInt32 removeAutoUploadSavedataFromFile(const char *dirName, const char *filePath, SceUInt8 *outCorrupted)
{
	SceUInt8 corrupted = 0;
	paf::LocalFileStat st;
	paf::common::SharedPtr<paf::File> file;

	SceInt32 err = paf::LocalFile::Getstat(filePath, &st);
	if (err == 0) {
		file = paf::LocalFile::Open(filePath, 3, 6, &err);
		if (err != 0) {
			corrupted = 1;
		} else {
			PlusSdusHeader header;
			sce_paf_memset(&header, 0, sizeof(header));
			SceInt32 rd = file->Read(&header, sizeof(header));
			if (rd < 0) {
				err = rd;
				corrupted = 1;
			} else if (rd != (SceInt32)sizeof(header)) {
				err = PLUS_ERR_IO_SHORT;
				corrupted = 1;
			} else if (sce_paf_strncmp(header.magic, "SDUS", 4) != 0) {
				err = PLUS_ERR_BAD_MAGIC;
			} else {
				PlusSdusEntry entry;
				sce_paf_memset(&entry, 0, sizeof(entry));
				SceInt64 filePos = sizeof(header);
				SceUInt32 validSeen = 0;
				bool found = false;
				bool ioErr = false;

				while (validSeen < header.entryCount) {
					sce_paf_memset(&entry, 0, sizeof(entry));
					rd = file->Read(&entry, sizeof(entry));
					if (rd < 0) {
						err = rd;
						corrupted = 1;
						ioErr = true;
						break;
					}
					if (rd != (SceInt32)sizeof(entry)) {
						err = PLUS_ERR_IO_SHORT;
						corrupted = 1;
						ioErr = true;
						break;
					}
					filePos += sizeof(entry);
					if (entry.titleId[0] != '\0') {
						if (sce_paf_strncmp(entry.dirName, dirName, 16) == 0) {
							found = true;
							break;
						}
						++validSeen;
					}
				}

				if (!ioErr) {
					if (!found) {
						err = PLUS_ERR_NOT_FOUND;
					} else {
						SceInt64 seekRet = file->Seek(filePos - (SceInt64)sizeof(entry), 0);
						if (seekRet < 0) {
							err = (SceInt32)seekRet;
							corrupted = 1;
						} else {
							sce_paf_memset(&entry, 0, sizeof(entry));
							SceInt32 wr = file->Write(&entry, sizeof(entry));
							if (wr < 0) {
								err = wr;
								corrupted = 1;
							} else if (wr != (SceInt32)sizeof(entry)) {
								err = PLUS_ERR_IO_SHORT;
								corrupted = 1;
							} else {
								--header.entryCount;
								seekRet = file->Seek(0, 0);
								if (seekRet < 0) {
									err = (SceInt32)seekRet;
									corrupted = 1;
								} else {
									wr = file->Write(&header, sizeof(header));
									if (wr < 0) {
										err = wr;
										corrupted = 1;
									} else if (wr != (SceInt32)sizeof(header)) {
										err = PLUS_ERR_IO_SHORT;
										corrupted = 1;
									}
								}
							}
						}
					}
				}
			}
		}

		if (file.get() != NULL)
			file->Close();
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

extern "C" SceInt32 plusRemoveAutoUploadSavedataEntry(const char *dirName, SceUInt8 *outCorrupted)
{
	s_sdListMutex.Lock();
	SceUInt8 corrupted = 0;
	SceInt32 err = validateShortId(dirName);
	if (err == 0) {
		char path[256];
		sce_paf_memset(path, 0, sizeof(path));
		err = buildSavedataPlusRoot(path);
		if (err >= 0) {
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "up_savedata_list.dat", sce_paf_strlen("up_savedata_list.dat"));
			err = removeAutoUploadSavedataFromFile(dirName, path, &corrupted);
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	s_sdListMutex.Unlock();
	return err;
}

#ifdef PLUS_GAMEDATA_EXTRA
/* 0x810a3670 in gamedata_plugin */
extern "C" SceInt32 plusRemoveAutoUploadSavedataEntryForUser(const char *dirName,
							     SceUInt8 *outCorrupted)
{
	s_sdListMutex.Lock();
	SceUInt8 corrupted = 0;
	SceInt32 err = validateShortId(dirName);
	if (err != 0) {
		s_sdListMutex.Unlock();
		return err;
	}
	for (int i = 0; i < 64; ++i) {
		char path[128];
		sce_paf_memset(path, 0, sizeof(path));
		sce_paf_snprintf(path, sizeof(path), "%suser/%02d/%s/%s/%s",
				 "ux0:", i, "savedata_plus", "auto_upload",
				 "up_savedata_list.dat");
		err = removeAutoUploadSavedataFromFile(dirName, path, &corrupted);
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	s_sdListMutex.Unlock();
	return err;
}
#endif

#ifdef PLUS_AUTO_UPLOAD_ENABLE_READ
/* 0x8102c084 in NPXS10079: removes trash/ and compacts empty slots in up_savedata_list.dat */
extern "C" SceInt32 plusCompactAutoUploadSavedataList(void)
{
	s_sdListMutex.Lock();
	SceInt32 err = 0;
	char path[256];
	char trashPath[256];
	sce_paf_memset(path, 0, sizeof(path));
	sce_paf_memset(trashPath, 0, sizeof(trashPath));

	err = buildSavedataPlusRoot(path);
	bool corrupted = false;
	paf::common::SharedPtr<paf::File> file;

	if (err == 0) {
		path[sce_paf_strlen(path)] = '/';
		sce_paf_strncpy(trashPath, path, 0xFF);
		sce_paf_strncat(trashPath, "trash", sce_paf_strlen("trash"));
		err = paf::Dir::RemoveRecursive(trashPath);

		sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
		path[sce_paf_strlen(path)] = '/';
		sce_paf_strncat(path, "up_savedata_list.dat", sce_paf_strlen("up_savedata_list.dat"));

		file = paf::LocalFile::Open(path, 3, 6, &err);
		if (err != 0) {
			corrupted = (err != PLUS_ERR_PAF_NOENT);
		} else {
			PlusSdusHeader header;
			sce_paf_memset(&header, 0, sizeof(header));
			SceInt32 rd = file->Read(&header, sizeof(header));
			if (rd < 0) {
				err = rd;
				corrupted = true;
			} else if (rd != (SceInt32)sizeof(header)) {
				err = PLUS_ERR_IO_SHORT;
				corrupted = true;
			} else if (sce_paf_strncmp(header.magic, "SDUS", 4) != 0) {
				err = PLUS_ERR_BAD_MAGIC;
			} else {
				if (header.entryCount > 100)
					header.entryCount = 100;
				PlusSdusEntry *entries = NULL;
				bool hasEmpty = false;
				if (header.entryCount != 0) {
					entries = new PlusSdusEntry[header.entryCount];
					if (entries == NULL) {
						err = PLUS_ERR_PATH_TOO_LONG;
					} else {
						SceUInt32 validCount = 0;
						while (validCount < header.entryCount) {
							sce_paf_memset(&entries[validCount], 0,
								       sizeof(PlusSdusEntry));
							rd = file->Read(&entries[validCount],
									sizeof(PlusSdusEntry));
							if (rd < 0) {
								err = rd;
								corrupted = true;
								break;
							}
							if (rd != (SceInt32)sizeof(PlusSdusEntry)) {
								err = PLUS_ERR_IO_SHORT;
								corrupted = true;
								break;
							}
							if (entries[validCount].titleId[0] != '\0')
								++validCount;
							else
								hasEmpty = true;
						}
					}
				}
				if (file.get() != NULL)
					file->Close();
				if (!corrupted && err == 0 && (hasEmpty || header.entryCount == 0)) {
					file = paf::LocalFile::Open(path, 0x403, 6, &err);
					if (err != 0) {
						corrupted = true;
					} else {
						SceInt32 wr = file->Write(&header, sizeof(header));
						if (wr < 0) {
							err = wr;
							corrupted = true;
						} else if (wr != (SceInt32)sizeof(header)) {
							err = PLUS_ERR_IO_SHORT;
							corrupted = true;
						} else {
							for (SceUInt32 i = 0; i < header.entryCount; ++i) {
								wr = file->Write(&entries[i],
										 sizeof(PlusSdusEntry));
								if (wr < 0) {
									err = wr;
									corrupted = true;
									break;
								}
								if (wr != (SceInt32)sizeof(PlusSdusEntry)) {
									err = PLUS_ERR_IO_SHORT;
									corrupted = true;
									break;
								}
							}
						}
					}
				}
				if (entries != NULL)
					delete[] entries;
			}
		}
		if (file.get() != NULL)
			file->Close();
	}

	if (err == PLUS_ERR_IO_SHORT || err == PLUS_ERR_PAF_NOENT || corrupted) {
		SceUInt8 resetCorrupted = 0;
		plusResetAutoUploadSavedataList(&resetCorrupted);
		if (err == PLUS_ERR_PAF_NOENT)
			err = 0;
	}

	s_sdListMutex.Unlock();
	return err;
}

/* 0x8102b562 in NPXS10079: returns dirName at index in up_savedata_list.dat */
extern "C" SceInt32 plusListAutoUploadSavedata(SceUInt32 index, char *outDirName, SceSize bufSize)
{
	s_sdListMutex.Lock();
	SceInt32 err = 0;
	bool corrupted = false;
	paf::common::SharedPtr<paf::File> file;

	if (bufSize != 16) {
		err = PLUS_ERR_INVALID_ARG;
	} else {
		char path[256];
		sce_paf_memset(path, 0, sizeof(path));
		err = buildSavedataPlusRoot(path);
		if (err == 0) {
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "up_savedata_list.dat",
					sce_paf_strlen("up_savedata_list.dat"));

			file = paf::LocalFile::Open(path, 3, 6, &err);
			if (err != 0) {
				corrupted = (err != PLUS_ERR_PAF_NOENT);
			} else {
				PlusSdusHeader header;
				sce_paf_memset(&header, 0, sizeof(header));
				SceInt32 rd = file->Read(&header, sizeof(header));
				if (rd < 0) {
					err = rd;
					corrupted = true;
				} else if (rd != (SceInt32)sizeof(header)) {
					err = PLUS_ERR_IO_SHORT;
					corrupted = true;
				} else if (sce_paf_strncmp(header.magic, "SDUS", 4) != 0) {
					err = PLUS_ERR_BAD_MAGIC;
				} else if (header.entryCount <= index) {
					err = PLUS_ERR_NOT_FOUND;
				} else {
					for (SceUInt32 i = 0; i < header.entryCount; ++i) {
						PlusSdusEntry entry;
						sce_paf_memset(&entry, 0, sizeof(entry));
						rd = file->Read(&entry, sizeof(entry));
						if (rd < 0) {
							err = rd;
							corrupted = true;
							break;
						}
						if (rd != (SceInt32)sizeof(entry)) {
							err = PLUS_ERR_IO_SHORT;
							corrupted = true;
							break;
						}
						if (i == index) {
							sce_paf_strncpy(outDirName, entry.dirName, 16);
							outDirName[15] = '\0';
							break;
						}
					}
				}
			}
			if (file.get() != NULL)
				file->Close();
		}
	}

	if (err == PLUS_ERR_IO_SHORT || err == PLUS_ERR_PAF_NOENT || corrupted) {
		SceUInt8 resetCorrupted = 0;
		plusResetAutoUploadSavedataList(&resetCorrupted);
		if (err == PLUS_ERR_PAF_NOENT)
			err = PLUS_ERR_NOT_FOUND;
	}

	s_sdListMutex.Unlock();
	return err;
}

/* 0x8102b8a6 in NPXS10079: finds entry matching dirName in up_savedata_list.dat */
extern "C" SceInt32 plusGetAutoUploadSavedata(const char *dirName, PlusSdusEntry *outEntry)
{
	s_sdListMutex.Lock();
	SceInt32 err = 0;
	bool corrupted = false;
	paf::common::SharedPtr<paf::File> file;

	if (dirName == NULL || outEntry == NULL) {
		s_sdListMutex.Unlock();
		return PLUS_ERR_INVALID_ARG;
	}

	err = validateShortId(dirName);
	if (err == 0) {
		char path[256];
		sce_paf_memset(path, 0, sizeof(path));
		err = buildSavedataPlusRoot(path);
		if (err == 0) {
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "up_savedata_list.dat",
					sce_paf_strlen("up_savedata_list.dat"));

			file = paf::LocalFile::Open(path, 3, 6, &err);
			if (err != 0) {
				corrupted = (err != PLUS_ERR_PAF_NOENT);
			} else {
				PlusSdusHeader header;
				sce_paf_memset(&header, 0, sizeof(header));
				SceInt32 rd = file->Read(&header, sizeof(header));
				if (rd < 0) {
					err = rd;
					corrupted = true;
				} else if (rd != (SceInt32)sizeof(header)) {
					err = PLUS_ERR_IO_SHORT;
					corrupted = true;
				} else if (sce_paf_strncmp(header.magic, "SDUS", 4) != 0) {
					err = PLUS_ERR_BAD_MAGIC;
				} else {
					bool found = false;
					for (SceUInt32 i = 0; i < header.entryCount; ++i) {
						PlusSdusEntry entry;
						sce_paf_memset(&entry, 0, sizeof(entry));
						rd = file->Read(&entry, sizeof(entry));
						if (rd < 0) {
							err = rd;
							corrupted = true;
							break;
						}
						if (rd != (SceInt32)sizeof(entry)) {
							err = PLUS_ERR_IO_SHORT;
							corrupted = true;
							break;
						}
						if (sce_paf_strncmp(entry.dirName, dirName, 16) == 0) {
							sce_paf_memcpy(outEntry, &entry,
								       sizeof(entry));
							found = true;
							break;
						}
					}
					if (!corrupted && err == 0 && !found)
						err = PLUS_ERR_NOT_FOUND;
				}
			}
			if (file.get() != NULL)
				file->Close();
		}
	}

	if (err == PLUS_ERR_IO_SHORT || err == PLUS_ERR_PAF_NOENT || corrupted) {
		SceUInt8 resetCorrupted = 0;
		plusResetAutoUploadSavedataList(&resetCorrupted);
		if (err == PLUS_ERR_PAF_NOENT)
			err = PLUS_ERR_NOT_FOUND;
	}

	s_sdListMutex.Unlock();
	return err;
}
#endif

#ifdef PLUS_AUTO_UPLOAD_ENABLE_ERROR_LOG

#define PLUS_ERROR_LOG_MAX_ENTRIES 100u

struct PlusSdErrorLogHeader {
	PlusSdErrorLogHeader() : version(0), count(0), dateTime(0, 0, 0, 0, 0, 0, 0) {}

	char magic[4];
	SceUInt32 version;
	SceUInt32 count;
	paf::datetime::DateTime dateTime;
	SceUInt8 reserved[32];
};
typedef char PlusSdErrorLogHeaderSize[sizeof(PlusSdErrorLogHeader) == 0x44 ? 1 : -1];

struct PlusSdErrorLogRecord {
	PlusSdErrorLogRecord() : dateTime(0, 0, 0, 0, 0, 0, 0) {}

	char dirName[16];
	char subTitle[64];
	SceInt32 errorCode;
	paf::datetime::DateTime dateTime;
	SceUInt8 tail[0x16C - 0x54 - sizeof(paf::datetime::DateTime)];
};
typedef char PlusSdErrorLogRecordSize[sizeof(PlusSdErrorLogRecord) == 0x16C ? 1 : -1];

int32_t plusGetSavedataPlusDir(paf::string *outPath);

/* 0x8102daf0 */
extern "C" SceInt32 plusInitUpErrorLog(SceUInt8 *outIoError)
{
	paf::string baseDir;
	SceInt32 ret = plusGetSavedataPlusDir(&baseDir);
	if (ret < 0)
		return ret;

	paf::string workDir = baseDir + "/work";
	if (!paf::LocalFile::Exists(workDir.c_str())) {
		ret = paf::Dir::CreateRecursive(workDir.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	paf::string path = workDir + "/up_error_log.dat";
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path.c_str(), &st) == 0) {
		ret = paf::LocalFile::RemoveFile(path.c_str());
		if (ret < 0) {
			char trashName[32];
			ret = generateUniqueSdTrashName(path.c_str(), "_SDUE_", trashName,
							sizeof(trashName));
			if (ret < 0) {
				if (outIoError != NULL)
					*outIoError = 1;
				return ret;
			}
			paf::string trashPath = workDir + "/" + trashName;
			ret = paf::LocalFile::RenameFile(path.c_str(), trashPath.c_str());
			if (ret < 0) {
				if (outIoError != NULL)
					*outIoError = 1;
				return ret;
			}
		}
	}

	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(path.c_str(), 515, 6, &ret);
	if (ret < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	PlusSdErrorLogHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	sce_paf_memcpy(hdr.magic, "SDUE", 4);
	hdr.version = 1;
	hdr.dateTime = paf::datetime::DateTime::UTC();
	SceInt32 nw = file->Write(&hdr, sizeof(hdr));
	file->Close();
	if (nw != (SceInt32)sizeof(hdr)) {
		ret = (nw < 0) ? nw : PLUS_ERR_IO_SHORT;
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}
	return 0;
}

/* 0x8102e306 */
extern "C" SceInt32 plusCommitUpErrorLog(SceUInt8 *outIoError)
{
	paf::string baseDir;
	SceInt32 ret = plusGetSavedataPlusDir(&baseDir);
	if (ret < 0)
		return ret;

	paf::string autoUploadDir = baseDir + "/auto_upload";
	if (!paf::LocalFile::Exists(autoUploadDir.c_str())) {
		ret = paf::Dir::CreateRecursive(autoUploadDir.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	paf::string dstPath = autoUploadDir + "/up_error_log.dat";
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(dstPath.c_str(), &st) == 0) {
		ret = paf::LocalFile::RemoveFile(dstPath.c_str());
		if (ret < 0) {
			char trashName[32];
			ret = generateUniqueSdTrashName(autoUploadDir.c_str(), "_SDUE_", trashName,
							sizeof(trashName));
			if (ret < 0) {
				if (outIoError != NULL)
					*outIoError = 1;
				return ret;
			}
			paf::string trashPath = autoUploadDir + "/" + trashName;
			ret = paf::LocalFile::RenameFile(dstPath.c_str(), trashPath.c_str());
			if (ret < 0) {
				if (outIoError != NULL)
					*outIoError = 1;
				return ret;
			}
		}
	}

	paf::string srcPath = baseDir + "/work/up_error_log.dat";
	ret = paf::LocalFile::RenameFile(srcPath.c_str(), dstPath.c_str());
	if (ret < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}
	return 0;
}

/* 0x8102ea68 */
extern "C" SceInt32 plusAppendWorkErrorLog(const void *record, SceUInt8 *outIoError)
{
	const PlusSdErrorLogRecord *rec = static_cast<const PlusSdErrorLogRecord *>(record);
	paf::string baseDir;
	SceInt32 ret = plusGetSavedataPlusDir(&baseDir);
	if (ret < 0)
		return ret;

	paf::string path = baseDir + "/work/up_error_log.dat";
	paf::LocalFileStat st;
	ret = paf::LocalFile::Getstat(path.c_str(), &st);
	if (ret != 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(path.c_str(), 515, 6, &ret);
	if (ret < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	PlusSdErrorLogHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	SceInt32 nr = file->Read(&hdr, sizeof(hdr));
	if (nr != (SceInt32)sizeof(hdr)) {
		file->Close();
		ret = (nr < 0) ? nr : PLUS_ERR_IO_SHORT;
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}
	if (sce_paf_strncmp(hdr.magic, "SDUE", 4) != 0) {
		file->Close();
		return PLUS_ERR_BAD_MAGIC;
	}
	if (hdr.count >= PLUS_ERROR_LOG_MAX_ENTRIES) {
		file->Close();
		return PLUS_ERR_LIST_FULL;
	}

	for (SceUInt32 i = 0; i < hdr.count; ++i) {
		PlusSdErrorLogRecord tmp;
		sce_paf_memset(&tmp, 0, sizeof(tmp));
		nr = file->Read(&tmp, sizeof(tmp));
		if (nr != (SceInt32)sizeof(tmp)) {
			file->Close();
			ret = (nr < 0) ? nr : PLUS_ERR_IO_SHORT;
			if (outIoError != NULL)
				*outIoError = 1;
			return ret;
		}
		if (sce_paf_strncmp(tmp.dirName, rec->dirName, 16) == 0) {
			SceInt64 pos = file->Seek(-(SceInt64)sizeof(tmp), SCE_SEEK_CUR);
			if (pos < 0) {
				file->Close();
				if (outIoError != NULL)
					*outIoError = 1;
				return (SceInt32)pos;
			}
			SceInt32 nw = file->Write(rec, sizeof(*rec));
			file->Close();
			if (nw != (SceInt32)sizeof(*rec)) {
				ret = (nw < 0) ? nw : PLUS_ERR_IO_SHORT;
				if (outIoError != NULL)
					*outIoError = 1;
				return ret;
			}
			return 0;
		}
	}

	SceInt32 nw = file->Write(rec, sizeof(*rec));
	if (nw != (SceInt32)sizeof(*rec)) {
		file->Close();
		ret = (nw < 0) ? nw : PLUS_ERR_IO_SHORT;
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}
	SceInt64 pos = file->Seek(0, SCE_SEEK_SET);
	if (pos < 0) {
		file->Close();
		if (outIoError != NULL)
			*outIoError = 1;
		return (SceInt32)pos;
	}
	++hdr.count;
	nw = file->Write(&hdr, sizeof(hdr));
	file->Close();
	if (nw != (SceInt32)sizeof(hdr)) {
		ret = (nw < 0) ? nw : PLUS_ERR_IO_SHORT;
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}
	return 0;
}

/* 0x8102f5e8 */
extern "C" SceInt32 plusUpdateUpErrorLog(const void *record, SceUInt8 *outIoError)
{
	const PlusSdErrorLogRecord *rec = static_cast<const PlusSdErrorLogRecord *>(record);
	paf::string baseDir;
	SceInt32 ret = plusGetSavedataPlusDir(&baseDir);
	if (ret < 0)
		return ret;

	paf::string path = baseDir + "/auto_upload/up_error_log.dat";
	paf::LocalFileStat st;
	ret = paf::LocalFile::Getstat(path.c_str(), &st);
	if (ret != 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(path.c_str(), 515, 6, &ret);
	if (ret < 0) {
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}

	PlusSdErrorLogHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	SceInt32 nr = file->Read(&hdr, sizeof(hdr));
	if (nr != (SceInt32)sizeof(hdr)) {
		file->Close();
		ret = (nr < 0) ? nr : PLUS_ERR_IO_SHORT;
		if (outIoError != NULL)
			*outIoError = 1;
		return ret;
	}
	if (sce_paf_strncmp(hdr.magic, "SDUE", 4) != 0) {
		file->Close();
		return PLUS_ERR_BAD_MAGIC;
	}

	for (SceUInt32 i = 0; i < hdr.count; ++i) {
		PlusSdErrorLogRecord tmp;
		sce_paf_memset(&tmp, 0, sizeof(tmp));
		nr = file->Read(&tmp, sizeof(tmp));
		if (nr != (SceInt32)sizeof(tmp)) {
			file->Close();
			ret = (nr < 0) ? nr : PLUS_ERR_IO_SHORT;
			if (outIoError != NULL)
				*outIoError = 1;
			return ret;
		}
		if (sce_paf_strncmp(tmp.dirName, rec->dirName, 16) == 0) {
			SceInt64 pos = file->Seek(-(SceInt64)sizeof(tmp), SCE_SEEK_CUR);
			if (pos < 0) {
				file->Close();
				if (outIoError != NULL)
					*outIoError = 1;
				return (SceInt32)pos;
			}
			SceInt32 nw = file->Write(rec, sizeof(*rec));
			file->Close();
			if (nw != (SceInt32)sizeof(*rec)) {
				ret = (nw < 0) ? nw : PLUS_ERR_IO_SHORT;
				if (outIoError != NULL)
					*outIoError = 1;
				return ret;
			}
			return 0;
		}
	}

	file->Close();
	return PLUS_ERR_NOT_FOUND;
}
#endif
