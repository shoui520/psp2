/*
 * plus_savedata_exec.cpp: Online storage / local backup save data execution engine
 * (0x81011BAC..0x8101B2F8 and 0x8102B070).
 */
#ifdef PLUS_USE_BXCE_MEM_ALLOCATOR
#include <bXCe/bxce_internal.h>
#endif
#include "plus_savedata_exec.h"
#include "online_storage_types.h"
#include "plus_auto_upload.h"
#include "plus_file_copy.h"
#include "plus_local_backup.h"

#include <string.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <kernel/sysmodule.h>
#include <kernel/regmgr.h>
#include <kernel/appmgr.h>
#include <net/net.h>
#include <libhttp.h>
#include <libssl.h>
#include <rtc.h>
#include <libmd5.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/ctype.h>
#include <std/vector>
#include <dir/dir.h>
#include <file/localfile.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <http/http.h>
#include <common/state_check.h>
#include <src/livespace_db/livespace_db.h>
#include <src/livespace_db/livespace_db_internal.h>
#include <src/livespace_db/lsdb_keys.h>

extern "C" {
int sceAppMgrGetUserDirPath(int type, char *path, SceSize size);
int sceAppMgrUpdateSaveDataParam(const char *path);
int sceAppMgrGetSaveDataInfo(const char *appPath, const char *titleId, int flag, void *outInfo);
int sceRegMgrGetKeyInt(const char *category, const char *name, SceInt32 *buf);
int sceRegMgrGetKeyBin(const char *category, const char *name, void *buf, SceSize size);

int SceNpManager_8D7981D4(void);
int SceNpManager_7CE94530(int ctxId, void *buf, SceSize *size);
int SceNpManager_82DA7CFD(int ctxId, SceNpId *npId);
int SceNpManager_80036A44(int ctxId);

int SceTelephonyUtil_68D0E38D(int id, SceUInt64 *outUsage);
int SceTelephonyUtil_D7362313(int id);
int SceNetCtl_C33D7374(int code, void *info);

#ifndef PLUS_USE_BXCE_MEM_ALLOCATOR
int ScebXCe_EB4E6C8D(void *allocator, int flags);
int ScebXCe_EF4AF9F9(int initParam, int flags);
int ScebXCe_2ECC8276(void);
#endif

int vshAppMgrCloudDataCreateHeader(const void *keySpec, SceUInt64 size,
				   const void *hash, void *outHeader);
int vshAppMgrCloudDataSrcMount(int mountType, const char *titleId, char *outMountPoint);
int vshAppMgrCloudDataDstCreateMount(const char *titleId, char *outMountPoint);
int vshAppMgrCloudDataVerifyHeader(const void *header);
int vshAppMgrCloudDataGetMcId(int flag, void *outMcId);
int vshAppMgrIsExclusiveProcessRunning(const char *titleId);
int vshAppMgrLocalBackupVerifyOfflineHeader(const void *header);
}

#define PLUS_EXEC_ERR_INVALID_ARG      ((SceInt32)0x801048C0)
#define PLUS_EXEC_ERR_NOT_FOUND        ((SceInt32)0x801048C1)
#define PLUS_EXEC_ERR_IO_SHORT         ((SceInt32)0x801048C2)
#define PLUS_EXEC_ERR_UNIQUE_NAME      ((SceInt32)0x801048C3)
#define PLUS_EXEC_ERR_NO_MEMORY        ((SceInt32)0x801048C7)
#define PLUS_EXEC_ERR_CANCELED         ((SceInt32)0x801048C8)
#define PLUS_EXEC_ERR_INTERNAL         ((SceInt32)0x801048C9)
#define PLUS_EXEC_ERR_HASH_MISMATCH    ((SceInt32)0x801048CA)
#define PLUS_EXEC_ERR_UNSUPPORTED      ((SceInt32)0x801048CB)
#define PLUS_EXEC_ERR_APP_RUNNING      ((SceInt32)0x801048CC)
#define PLUS_EXEC_ERR_COPY_PROHIBITED  ((SceInt32)0x801048CD)
#define PLUS_EXEC_ERR_NO_CLOUD_SPACE   ((SceInt32)0x801048CE)
#define PLUS_EXEC_ERR_NO_LOCAL_SPACE   ((SceInt32)0x801048CF)
#define PLUS_EXEC_ERR_EMPTY_ARCHIVE    ((SceInt32)0x801048D2)
#define PLUS_EXEC_ERR_MAX_CLOUD_ITEMS  ((SceInt32)0x801048D3)
#define PLUS_EXEC_ERR_SERVER_CONFLICT  ((SceInt32)0x801048D4)
#define PLUS_EXEC_ERR_NULL_INFO        ((SceInt32)0x801048D7)
#define PLUS_EXEC_ERR_NP_SIGNED_OUT    ((SceInt32)0x801048D9)
#define PLUS_EXEC_ERR_APP_NOT_FOUND    ((SceInt32)0x801048DA)
#define PLUS_EXEC_ERR_NO_SAVEDATA      ((SceInt32)0x801048DB)
#define PLUS_EXEC_ERR_DIFFERENT_MC     ((SceInt32)0x801048DD)
#define PLUS_EXEC_ERR_MOBILE_LIMIT     ((SceInt32)0x801048DE)
#define PLUS_EXEC_ERR_BAD_DETAILS      ((SceInt32)0x801048DF)
#define PLUS_EXEC_ERR_PARENT_MISMATCH  ((SceInt32)0x801048E2)
#define PLUS_EXEC_ERR_SFO_READ         ((SceInt32)0x801048E3)
#define PLUS_EXEC_ERR_BAD_ICON_PATH    ((SceInt32)0x801048E6)

#define PLUS_ERR_EXIST                 ((SceInt32)0x80010011)
#define PLUS_ERR_NOENT                 ((SceInt32)0x80010002)
#define PLUS_ERR_NODEV                 ((SceInt32)0x80010013)
#define PLUS_ERR_NOSPC                 ((SceInt32)0x8001001C)
#define PLUS_ERR_PAF_DIR_END           ((SceInt32)0x80AF5902)
#define PLUS_ERR_UBS_ABORTED           ((SceInt32)0x80550707)
#define PLUS_ERR_UBS_CONFLICT          ((SceInt32)0x8055085E)
#define PLUS_ERR_UBS_NOT_FOUND         ((SceInt32)0x8055085F)
#define PLUS_ERR_NP_AUTH               ((SceInt32)0x8014091B)
#define PLUS_ERR_CLOUD_NO_KEY          ((SceInt32)0x80800080)
#define PLUS_ERR_CLOUD_KEY_MISMATCH    ((SceInt32)0x80800084)

#ifdef PLUS_USE_BXCE_MEM_ALLOCATOR
class PlusBxceAllocator : public bXCe::MemAllocator {
public:
	PlusBxceAllocator() {}
	virtual ~PlusBxceAllocator() {}
	virtual void *allocate(size_t size, void *userData)
	{
		(void)userData;
		return sce_paf_malloc(size);
	}
	virtual void deallocate(void *ptr, void *userData)
	{
		(void)userData;
		sce_paf_free(ptr);
	}
};
#else
class PlusBxceAllocatorBase {
public:
	PlusBxceAllocatorBase() {}
	virtual ~PlusBxceAllocatorBase() {}
	virtual void *Alloc(SceSize size) = 0;
	virtual void Free(void *ptr) = 0;
};

class PlusBxceAllocator : public PlusBxceAllocatorBase {
public:
	PlusBxceAllocator() {}
	virtual ~PlusBxceAllocator() {}
	virtual void *Alloc(SceSize size) { return sce_paf_malloc(size); }
	virtual void Free(void *ptr) { sce_paf_free(ptr); }
};
#endif

class PlusHttpJobStateCheck : public StateCheck {
public:
	PlusHttpJobStateCheck(paf::job::JobItem *job) : m_job(job) {}
	virtual ~PlusHttpJobStateCheck() {}
	virtual int IsReady() { return m_job->IsCanceled() == 0; }

	paf::job::JobItem *m_job;
};

static SceInt32 s_ubsReqId = 0;
static SceUInt8 s_cancelRequested = 0;
static void *s_npTicketBuf = NULL;
static SceSize s_npTicketSize = 0;
static SceUInt64 s_transferTotal = 0;
static SceUInt64 s_transferDone = 0;
static SceUInt64 s_requiredSpace = 0;
static SceInt32 s_systemLanguage = 0;
static SceInt32 s_systemLanguageResult = 0;
static SceUInt8 s_forceServerRefresh = 0;

static SceNpUbsSaveDataEntry s_scratchEntry;
static SceNpUbsStorageInfo s_scratchStorage;
static SceNpUbsFolderInfo s_scratchFolder;
static PlusBxceAllocator s_bxceAllocator;
static SceUInt8 s_netPool[0x4000];
static SceNpId s_npId;
static SceUInt8 s_ioChunkBuf[0x400];
static SceNpUbsSaveDataEntry s_serverListBatch[50];

static int generateUniqueExecTrashName(const char *dirPath, const char *prefix,
				       char *outName, SceSize maxLen)
{
	if (outName == NULL || maxLen < sce_paf_strlen(prefix) + 23)
		return PLUS_EXEC_ERR_UNIQUE_NAME;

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
	return PLUS_EXEC_ERR_UNIQUE_NAME;
}

int plusGetDeviceSpace(const char *devName, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize)
{
	struct {
		SceUInt64 maxSize;
		SceUInt64 freeSize;
		SceUInt32 clusterSize;
		SceUInt32 reserved;
	} devInfo;
	sceClibMemset(&devInfo, 0, sizeof(devInfo));
	int ret = sceIoDevctl(devName, 0x3001, NULL, 0, &devInfo, sizeof(devInfo));
	if (ret == 0) {
		*outMaxSize = devInfo.maxSize;
		*outFreeSize = devInfo.freeSize;
	}
	return ret;
}

int plusGetAppIconPathFromLsdb(const paf::string &titleId, paf::string &outIconPath)
{
	AppInfoQClient client;
	SceLsdb_A6D8772C(&client);
	int ret = SceLsdb_E90B81CD(&client);
	if (ret == 0) {
		LsdbIconPtr rec(new LsdbIcon());
		ret = SceLsdb_7AF9008C(&client, &titleId, &rec, 0);
		if (ret == 0)
			outIconPath = rec->iconPath;
	}
	SceLsdb_E2101B03(&client);
	return ret;
}

int plusGetServerListFilePath(paf::string &outPath)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret >= 0) {
		paf::string base(userDir);
		outPath = base + '/' + "savedata_plus" + '/' + "cache" + '/' + "psv_server_list.dat";
	}
	return ret;
}

int plusGetCacheDirPath(paf::string &outPath)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret >= 0) {
		paf::string base(userDir);
		outPath = base + '/' + "savedata_plus" + '/' + "cache";
	}
	return ret;
}

int plusGetSavedataPlusDirPath(paf::string &outPath)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret >= 0) {
		paf::string base(userDir);
		outPath = base + '/' + "savedata_plus";
	}
	return ret;
}

int plusCheckServerListHasTitle(const char *titleId, bool *outFound, bool *outCorrupted)
{
	bool corrupted = false;
	*outFound = false;
	paf::string listPath;
	paf::common::SharedPtr<paf::File> file;
	int err = plusGetServerListFilePath(listPath);
	if (err >= 0) {
		file = paf::LocalFile::Open(listPath.c_str(), 1, 0x200, &err);
		if (err >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			int rd = file->Read(&hdr, sizeof(hdr));
			if (rd < 0) {
				corrupted = true;
				err = rd;
			} else if (rd != (int)sizeof(hdr)) {
				err = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
			} else {
				for (SceUInt32 i = 0; i < hdr.folderInfo.total; ++i) {
					sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
					rd = file->Read(&s_scratchEntry, sizeof(s_scratchEntry));
					if (rd < 0) {
						corrupted = true;
						err = rd;
						break;
					}
					if (rd != (int)sizeof(s_scratchEntry)) {
						err = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
						break;
					}
					char *tok = sce_paf_private_strtok(s_scratchEntry.info.name, "_");
					if (tok != NULL && sce_paf_strncmp(tok + 1, titleId, 16) == 0) {
						*outFound = true;
						break;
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

int plusFindServerListEntry(const char *titleId, SceNpUbsSaveDataEntry *outEntry, bool *outCorrupted)
{
	bool corrupted = false;
	paf::string listPath;
	paf::common::SharedPtr<paf::File> file;
	int err = plusGetServerListFilePath(listPath);
	if (err >= 0) {
		file = paf::LocalFile::Open(listPath.c_str(), 1, 0x200, &err);
		if (err >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			int rd = file->Read(&hdr, sizeof(hdr));
			if (rd < 0) {
				corrupted = true;
				err = rd;
			} else if (rd != (int)sizeof(hdr)) {
				err = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
			} else {
				for (SceUInt32 i = 0; i < hdr.folderInfo.total; ++i) {
					sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
					rd = file->Read(&s_scratchEntry, sizeof(s_scratchEntry));
					if (rd < 0) {
						corrupted = true;
						err = rd;
						break;
					}
					if (rd != (int)sizeof(s_scratchEntry)) {
						err = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
						break;
					}
					char *tok = sce_paf_private_strtok(s_scratchEntry.info.name, "_");
					if (tok != NULL && sce_paf_strncmp(tok + 1, titleId, 16) == 0) {
						sce_paf_memcpy(outEntry, &s_scratchEntry, sizeof(s_scratchEntry));
						break;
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

int plusReadServerListHeader(PlusServerListHeader *outHeader, bool *outCorrupted)
{
	bool corrupted = false;
	paf::string listPath;
	paf::common::SharedPtr<paf::File> file;
	int err = plusGetServerListFilePath(listPath);
	if (err >= 0) {
		file = paf::LocalFile::Open(listPath.c_str(), 1, 0x200, &err);
		if (err >= 0) {
			sce_paf_memset(outHeader, 0, sizeof(*outHeader));
			int rd = file->Read(outHeader, sizeof(*outHeader));
			if (rd < 0) {
				corrupted = true;
				err = rd;
			} else if (rd != (int)sizeof(*outHeader)) {
				err = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
			}
		} else {
			corrupted = true;
		}
		if (file.get() != NULL)
			file->Close();
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

int plusParseServerEntryMtime(const SceNpUbsSaveDataEntry *entry, SceUInt64 *outTick)
{
	*outTick = 0;
	if (sce_paf_strncmp(entry->info.details, "OSPPSV", 6) != 0)
		return 0;

	char verBuf[4];
	sce_paf_memset(verBuf, 0, 2);
	sce_paf_strncpy(verBuf, entry->info.details + 6, 2);
	if (sce_paf_atoi(verBuf) < 2)
		return 0;

	char hexBuf[20];
	sce_paf_memset(hexBuf, 0, 17);
	sce_paf_memcpy(hexBuf, entry->info.details + 32, 16);

	SceUInt64 val = 0;
	for (int i = 0; i < 16; ++i) {
		int ch = (signed char)hexBuf[i];
		int nibble;
		if (ch >= '0' && ch <= '9') {
			nibble = ch - '0';
		} else if (ch >= 'A' && ch <= 'F') {
			nibble = ch - 'A' + 10;
		} else if (ch >= 'a' && ch <= 'f') {
			nibble = ch - 'a' + 10;
		} else {
			val = 0;
			break;
		}
		val += (SceUInt64)nibble;
		if (i < 15)
			val *= 16;
	}
	*outTick = val;
	return 0;
}

int plusCheckServerListFileSize(const paf::string &path, bool *outCorrupted)
{
	*outCorrupted = false;
	SceIoStat st;
	int ret = sceIoGetstat(path.c_str(), &st);
	if (ret == PLUS_ERR_NOENT)
		return 0;

	SceUID fd = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
	if (fd >= 0) {
		PlusServerListHeader hdr;
		sce_paf_memset(&hdr, 0, sizeof(hdr));
		if ((SceUInt32)sceIoRead(fd, &hdr, sizeof(hdr)) < sizeof(hdr) ||
		    st.st_size != (SceOff)(sizeof(SceNpUbsSaveDataEntry) * hdr.folderInfo.total + sizeof(hdr)))
			*outCorrupted = true;
	} else {
		ret = fd;
	}
	if (fd != -1)
		sceIoClose(fd);
	return ret;
}

int plusRemoveOrTrashFile(const paf::string &path)
{
	int ret = sceIoRemove(path.c_str());
	if (ret >= 0 || ret == PLUS_ERR_NOENT)
		return ret;

	paf::string trashDir;
	ret = plusGetSavedataPlusDirPath(trashDir);
	if (ret < 0)
		return ret;

	trashDir += "/";
	trashDir += "trash";
	int dirRet = paf::Dir::CreateRecursive(trashDir.c_str(), 6);
	if (dirRet < 0 && dirRet != PLUS_ERR_EXIST)
		return dirRet;

	char trashName[32];
	ret = generateUniqueExecTrashName(trashDir.c_str(), "_PSV_", trashName, sizeof(trashName));
	if (ret < 0)
		return ret;

	trashDir += "/";
	trashDir += trashName;
	return sceIoRename(path.c_str(), trashDir.c_str());
}

int plusFileExistsWithSize(const paf::string &path, SceUInt64 *outSize)
{
	*outSize = 0;
	if (path.empty())
		return 0;
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path.c_str(), &st) == 0) {
		*outSize = (SceUInt64)st.st_size;
		return 1;
	}
	return 0;
}

int plusClearDirectoryFiles(const paf::string &dirPath)
{
	SceUInt64 sz = 0;
	if (!plusFileExistsWithSize(dirPath, &sz))
		return 0;

	paf::Dir dir;
	int ret = dir.Open(dirPath.c_str());
	if (ret != 0)
		return ret;

	paf::DirEnt entry;
	for (;;) {
		ret = dir.Read(&entry);
		if (ret != 0)
			break;
		if (entry.type == paf::DirEnt::Type_File) {
			paf::string fullPath = dirPath + '/' + entry.name;
			paf::LocalFile::RemoveFile(fullPath.c_str());
		}
	}
	if (ret == PLUS_ERR_PAF_DIR_END)
		ret = 0;
	dir.Close();
	return ret;
}

static int fetchServerListToFile(const paf::string &dstPath, const void *ticketBuf,
				 SceSize ticketSize, const SceNpId *npId, bool *outCorrupted)
{
	int err = 0;
	bool corrupted = false;
	s_ubsReqId = 0;
	PlusServerListHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	paf::common::SharedPtr<paf::File> file;

	SceUInt32 startIndex = 1;
	for (;;) {
		if (s_cancelRequested != 0) {
			err = PLUS_EXEC_ERR_CANCELED;
			corrupted = false;
			break;
		}
		s_ubsReqId = sceNpUbsCreateRequest(npId, NP_UBS_SERVICE_TYPE, NULL);
		if (s_ubsReqId < 0) {
			corrupted = false;
			break;
		}
		sce_paf_memset(&s_scratchStorage, 0, sizeof(s_scratchStorage));
		sce_paf_memset(&s_scratchFolder, 0, sizeof(s_scratchFolder));
		int gotCount = sceNpUbsGetSaveDataInfoList(s_ubsReqId, ticketBuf, ticketSize,
							   NP_UBS_FOLDER_PSP2, NULL, startIndex,
							   &s_scratchStorage, &s_scratchFolder,
							   s_serverListBatch, 50, 0);
		err = gotCount;
		if (s_ubsReqId > 0) {
			sceNpUbsDeleteRequest(s_ubsReqId);
			s_ubsReqId = 0;
		}
		if (gotCount < 0) {
			corrupted = false;
			break;
		}

		if (startIndex == 1) {
			file = paf::LocalFile::Open(dstPath.c_str(), 0x202, 6, &err);
			if (file.get() == NULL) {
				corrupted = false;
				break;
			}
			SceUInt64 accountId = 0;
			SceUInt8 accBuf[8];
			err = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", accBuf, sizeof(accBuf));
			if (err < 0) {
				corrupted = false;
				break;
			}
			sce_paf_memcpy(&accountId, accBuf, sizeof(accBuf));
			sce_paf_memcpy(&hdr.storageInfo, &s_scratchStorage, sizeof(s_scratchStorage));
			sce_paf_memcpy(&hdr.folderInfo, &s_scratchFolder, sizeof(s_scratchFolder));
			hdr.accountId = accountId;
			hdr.version = 1;

			int wr = file->Write(&hdr, sizeof(hdr));
			if (wr < 0) {
				err = wr;
				corrupted = true;
				break;
			}
			if (wr != (int)sizeof(hdr)) {
				err = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
				break;
			}
		}

		bool aborted = false;
		for (int i = 0; i < gotCount; ++i) {
			if ((SceUInt32)file->Write(&s_serverListBatch[i], sizeof(SceNpUbsSaveDataEntry)) < sizeof(SceNpUbsSaveDataEntry)) {
				err = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
				aborted = true;
				break;
			}
			if (s_cancelRequested != 0) {
				err = PLUS_EXEC_ERR_CANCELED;
				corrupted = false;
				aborted = true;
				break;
			}
		}
		if (aborted)
			break;

		startIndex += 50;
		if (startIndex >= hdr.folderInfo.total + 1)
			break;
	}

	if (file.get() != NULL)
		file->Close();
	if (s_ubsReqId > 0) {
		sceNpUbsDeleteRequest(s_ubsReqId);
		s_ubsReqId = 0;
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

static int ensureSavedataPlusDirs(void)
{
	paf::string rootDir;
	paf::string subDir;
	SceIoStat st;
	int ret = plusGetSavedataPlusDirPath(rootDir);
	if (ret < 0)
		return ret;

	subDir = rootDir;
	subDir += "/work";
	if (sceIoGetstat(subDir.c_str(), &st) < 0) {
		int dirRet = paf::Dir::CreateRecursive(subDir.c_str(), 6);
		if (dirRet < 0 && dirRet != PLUS_ERR_EXIST)
			return dirRet;
	}

	subDir = rootDir;
	subDir += "/cache";
	if (sceIoGetstat(subDir.c_str(), &st) < 0) {
		int dirRet = paf::Dir::CreateRecursive(subDir.c_str(), 6);
		if (dirRet < 0 && dirRet != PLUS_ERR_EXIST)
			return dirRet;
	}

	subDir += "/icon";
	if (sceIoGetstat(subDir.c_str(), &st) < 0) {
		int dirRet = paf::Dir::CreateRecursive(subDir.c_str(), 6);
		if (dirRet < 0 && dirRet != PLUS_ERR_EXIST)
			return dirRet;
	}
	return 0;
}

static int fetchRemoteServerHeader(const void *ticketBuf, SceSize ticketSize,
				   const SceNpId *npId, PlusServerListHeader *outHeader)
{
	if (outHeader == NULL || npId == NULL)
		return PLUS_EXEC_ERR_NO_MEMORY;

	int reqId = sceNpUbsCreateRequest(npId, NP_UBS_SERVICE_TYPE, NULL);
	int ret = reqId;
	if (reqId >= 0) {
		s_ubsReqId = reqId;
		sce_paf_memset(&s_scratchStorage, 0, sizeof(s_scratchStorage));
		sce_paf_memset(&s_scratchFolder, 0, sizeof(s_scratchFolder));
		ret = sceNpUbsGetSaveDataInfoList(s_ubsReqId, ticketBuf, ticketSize,
						  NP_UBS_FOLDER_PSP2, NULL, 1,
						  &s_scratchStorage, &s_scratchFolder,
						  NULL, 0, 0);
		if (ret >= 0) {
			sce_paf_memset(outHeader, 0, sizeof(*outHeader));
			sce_paf_memcpy(&outHeader->storageInfo, &s_scratchStorage, sizeof(s_scratchStorage));
			sce_paf_memcpy(&outHeader->folderInfo, &s_scratchFolder, sizeof(s_scratchFolder));
			SceUInt64 accountId = 0;
			SceUInt8 accBuf[8];
			ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", accBuf, sizeof(accBuf));
			if (ret >= 0) {
				sce_paf_memcpy(&accountId, accBuf, sizeof(accBuf));
				outHeader->accountId = accountId;
				outHeader->version = 1;
			}
		}
	}
	if (s_ubsReqId > 0) {
		sceNpUbsDeleteRequest(s_ubsReqId);
		s_ubsReqId = 0;
	}
	return ret;
}

static int readServerHeaderFromPath(const paf::string &path, PlusServerListHeader *outHeader, bool *outCorrupted)
{
	if (outHeader == NULL)
		return PLUS_EXEC_ERR_NO_MEMORY;

	int err = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path.c_str(), 1, 0, &err);
	if (file.get() == NULL)
		return err;

	PlusServerListHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	if ((SceUInt32)file->Read(&hdr, sizeof(hdr)) >= sizeof(hdr)) {
		sce_paf_memset(outHeader, 0, sizeof(*outHeader));
		sce_paf_memcpy(outHeader, &hdr, sizeof(hdr));
	} else {
		err = PLUS_EXEC_ERR_IO_SHORT;
		if (outCorrupted != NULL)
			*outCorrupted = true;
	}
	file->Close();
	return err;
}

int plusRefreshServerListCache(bool *outCorrupted)
{
	bool needRefresh = false;
	bool corrupted = false;
	s_ubsReqId = 0;
	s_cancelRequested = 0;
	paf::string listPath;
	plusGetServerListFilePath(listPath);

	int ret = 0;
	if (s_forceServerRefresh == 0) {
		bool sizeCorrupted = false;
		int chk = plusCheckServerListFileSize(listPath, &sizeCorrupted);
		if (chk < 0 || sizeCorrupted) {
			needRefresh = true;
		} else {
			SceUInt64 fileSize = 0;
			if (plusFileExistsWithSize(listPath, &fileSize)) {
				PlusServerListHeader localHdr;
				PlusServerListHeader remoteHdr;
				sce_paf_memset(&remoteHdr, 0, sizeof(remoteHdr));
				sce_paf_memset(&localHdr, 0, sizeof(localHdr));
				bool hdrCorrupted = false;
				ret = readServerHeaderFromPath(listPath, &localHdr, &hdrCorrupted);
				if (ret >= 0) {
					ret = fetchRemoteServerHeader(s_npTicketBuf, s_npTicketSize, &s_npId, &remoteHdr);
					if (ret >= 0) {
						needRefresh = (remoteHdr.accountId != localHdr.accountId) ||
							      (remoteHdr.version == 0) ||
							      (localHdr.folderInfo.seq != remoteHdr.folderInfo.seq) ||
							      (localHdr.storageInfo.quotaSize != remoteHdr.storageInfo.quotaSize);
					}
				} else {
					corrupted = hdrCorrupted;
				}
			} else {
				needRefresh = true;
				ret = 0;
			}
			if (ret < 0) {
				if (ret == PLUS_ERR_UBS_ABORTED)
					ret = 0;
				s_ubsReqId = 0;
				s_cancelRequested = 0;
				if (outCorrupted != NULL)
					*outCorrupted = corrupted;
				return ret;
			}
		}
	}

	ret = ensureSavedataPlusDirs();
	if (ret >= 0 && (s_forceServerRefresh != 0 || needRefresh)) {
		paf::string tmpPath;
		ret = plusGetSavedataPlusDirPath(tmpPath);
		if (ret >= 0) {
			tmpPath += "/work";
			char tmpName[32];
			ret = generateUniqueExecTrashName(tmpPath.c_str(), "_PSV_", tmpName, sizeof(tmpName));
			if (ret >= 0) {
				tmpPath += "/";
				tmpPath += tmpName;
				ret = fetchServerListToFile(tmpPath, s_npTicketBuf, s_npTicketSize, &s_npId, &corrupted);
				if (ret >= 0) {
					plusRemoveOrTrashFile(listPath);
					ret = sceIoRename(tmpPath.c_str(), listPath.c_str());
					if (ret >= 0) {
						s_forceServerRefresh = 0;
						paf::string iconDir;
						ret = plusGetCacheDirPath(iconDir);
						if (ret >= 0) {
							iconDir += "/icon";
							plusClearDirectoryFiles(iconDir);
						}
					}
				} else {
					if (ret == PLUS_ERR_UBS_ABORTED || ret == PLUS_EXEC_ERR_CANCELED)
						ret = 0;
					plusRemoveOrTrashFile(tmpPath);
				}
			}
		}
	}

	s_ubsReqId = 0;
	s_cancelRequested = 0;
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

int plusCancelActiveTransfer(void)
{
	if (s_ubsReqId != 0)
		sceNpUbsAbortRequest(s_ubsReqId);
	s_cancelRequested = 1;
	daCancelBackup();
	daCancelRestore();
	return 0;
}

#ifdef PLUS_INLINE_INIT_LANGUAGE
static inline __attribute__((always_inline)) int plusInitSystemLanguage(void)
#else
int plusInitSystemLanguage(void)
#endif
{
	s_systemLanguage = 0;
	s_systemLanguageResult = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &s_systemLanguage);
	return s_systemLanguageResult;
}

int plusInitializeServices(SceUInt16 initFlags, int reserved, SceUInt8 loadLanguage)
{
	(void)reserved;
	int ret = 0;
	if ((initFlags & 0x0002) != 0) {
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
		if (ret < 0)
			return ret;
	}
	if ((initFlags & 0x0004) != 0) {
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
		if (ret < 0)
			return ret;
	}
	if ((initFlags & 0x0008) != 0) {
		ret = ScebXCe_EB4E6C8D(&s_bxceAllocator, 0);
		if (ret < 0)
			return ret;
		ret = ScebXCe_EF4AF9F9(0, 0);
		if (ret < 0)
			return ret;
	}
	if ((initFlags & 0x0010) != 0) {
		SceNetInitParam param;
		param.memory = s_netPool;
		param.size = sizeof(s_netPool);
		param.flags = 0;
		ret = sceNetInit(&param);
		if (ret < 0)
			return ret;
	}
	if ((initFlags & 0x0020) != 0) {
		ret = sceHttpInit(0x10000);
		if (ret < 0)
			return ret;
	}
	if ((initFlags & 0x0040) != 0) {
		ret = sceSslInit(0x20000);
		if (ret < 0)
			return ret;
	}
	if ((initFlags & 0x0080) != 0) {
		ret = sceNpUbsInitialize(0x20000);
		if (ret < 0)
			return ret;
	}
	if ((initFlags & 0x0100) != 0) {
		ret = sceNpUbsInitCache();
		if (ret < 0)
			return ret;
	}

	s_npTicketBuf = NULL;
	s_npTicketSize = 0;
	sce_paf_memset(&s_npId, 0, sizeof(s_npId));

	SceSize ticketSize = 0;
	int ctxId = SceNpManager_8D7981D4();
	ret = ctxId;
	if (ctxId >= 0) {
		ret = SceNpManager_7CE94530(ctxId, NULL, &ticketSize);
		if (ret >= 0) {
			void *buf = sce_paf_malloc(ticketSize);
			ret = SceNpManager_7CE94530(ctxId, buf, &ticketSize);
			if (ret >= 0) {
				s_npTicketBuf = buf;
				s_npTicketSize = ticketSize;
				ret = SceNpManager_82DA7CFD(ctxId, &s_npId);
			}
		}
		SceNpManager_80036A44(ctxId);
	}
	if (ret >= 0) {
		ret = sceNpUbsCreateContext(&s_npId);
		if (ret >= 0 && loadLanguage != 0)
			plusInitSystemLanguage();
	}
	return ret;
}

int plusTerminateServices(SceUInt16 termFlags)
{
	if (s_npTicketBuf != NULL && s_npTicketSize != 0) {
		sceNpUbsDeleteContext(&s_npId.handle);
		if (s_npTicketBuf != NULL) {
			sce_paf_free(s_npTicketBuf);
			s_npTicketBuf = NULL;
		}
		s_npTicketSize = 0;
	}
	if ((termFlags & 0x0100) != 0)
		sceNpUbsTermCache();
	if ((termFlags & 0x0080) != 0)
		sceNpUbsTerminate();
	if ((termFlags & 0x0008) != 0) {
		ScebXCe_2ECC8276();
		ScebXCe_EB4E6C8D(NULL, 0);
	}
	if ((termFlags & 0x0020) != 0)
		sceHttpTerm();
	if ((termFlags & 0x0040) != 0)
		sceSslTerm();
	if ((termFlags & 0x0010) != 0)
		sceNetTerm();
	if ((termFlags & 0x0004) != 0)
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
	if ((termFlags & 0x0002) != 0)
		sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
	return 0;
}

int plusTranslateError(int err, int *outErr)
{
	switch (err) {
	case PLUS_ERR_UBS_CONFLICT:
		*outErr = PLUS_EXEC_ERR_SERVER_CONFLICT;
		return PLUS_EXEC_ERR_SERVER_CONFLICT;
	case PLUS_ERR_NP_AUTH:
		*outErr = PLUS_EXEC_ERR_NP_SIGNED_OUT;
		return PLUS_EXEC_ERR_NP_SIGNED_OUT;
	case DA_ERR_CANCELED:
		*outErr = PLUS_EXEC_ERR_CANCELED;
		return PLUS_EXEC_ERR_CANCELED;
	case (int)0x8001008F:
	case (int)0x8001002F:
	case (int)0x80010022:
		return err;
	default:
		*outErr = err;
		return err;
	}
}

int plusClearWorkDirectory(void)
{
	paf::string workDir;
	int ret = plusGetSavedataPlusDirPath(workDir);
	if (ret >= 0) {
		workDir += "/work";
		ret = plusClearDirectoryFiles(workDir);
	}
	return ret;
}

static int updateServerListEntryOnUpload(const SceNpUbsStorageInfo *storageInfo,
					 const SceNpUbsFolderInfo *folderInfo,
					 const SceNpUbsSaveDataEntry *newEntry,
					 bool *outCorrupted)
{
	if (storageInfo == NULL || folderInfo == NULL || newEntry == NULL)
		return PLUS_EXEC_ERR_INVALID_ARG;

	bool corrupted = false;
	paf::string listPath;
	paf::common::SharedPtr<paf::File> file;
	int err = plusGetServerListFilePath(listPath);
	if (err >= 0) {
		file = paf::LocalFile::Open(listPath.c_str(), 3, 6, &err);
		if (err >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			int rd = file->Read(&hdr, sizeof(hdr));
			if (rd < 0) {
				err = rd;
				corrupted = true;
			} else if (rd != (int)sizeof(hdr)) {
				err = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
			} else {
				SceUInt64 curOffset = sizeof(hdr);
				bool found = false;
				bool ioErr = false;
				SceNpUbsSaveDataEntry existing;
				for (int i = 0; i < (int)hdr.folderInfo.total; ++i) {
					sce_paf_memset(&existing, 0, sizeof(existing));
					rd = file->Read(&existing, sizeof(existing));
					if (rd < 0) {
						err = rd;
						corrupted = true;
						ioErr = true;
						break;
					}
					if (rd != (int)sizeof(existing)) {
						err = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
						ioErr = true;
						break;
					}
					if (sce_paf_strncmp(existing.info.name, newEntry->info.name, 31) == 0 &&
					    curOffset >= sizeof(hdr)) {
						found = true;
						break;
					}
					curOffset += sizeof(existing);
				}

				if (!ioErr) {
					int wr;
					if (found) {
						file->Seek((SceInt64)curOffset, 0);
						wr = file->Write(newEntry, sizeof(*newEntry));
					} else {
						wr = file->Write(newEntry, sizeof(*newEntry));
					}
					if (wr < 0) {
						err = wr;
						corrupted = true;
					} else if (wr != (int)sizeof(*newEntry)) {
						err = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
					} else {
						file->Seek(0, 0);
						sce_paf_memcpy(&hdr.storageInfo, storageInfo, sizeof(*storageInfo));
						sce_paf_memcpy(&hdr.folderInfo, folderInfo, sizeof(*folderInfo));
						wr = file->Write(&hdr, sizeof(hdr));
						if (wr < 0) {
							err = wr;
							corrupted = true;
						} else if (wr != (int)sizeof(hdr)) {
							err = PLUS_EXEC_ERR_IO_SHORT;
							corrupted = true;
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

int plusGetTelephonyDataUsage(SceUInt64 *outUsage)
{
	if (outUsage == NULL)
		return PLUS_EXEC_ERR_INVALID_ARG;
	*outUsage = 0;
	return SceTelephonyUtil_68D0E38D(5, outUsage);
}

static inline __attribute__((always_inline)) int checkMobileDataLimit(SceUInt64 dataLimit)
{
	SceUInt32 netInfo[64];
	sce_paf_memset(netInfo, 0, sizeof(netInfo));
	int ret = SceNetCtl_C33D7374(2, netInfo);
	if (ret >= 0 && netInfo[0] == 2) {
		SceUInt64 usage = 0;
		ret = SceTelephonyUtil_68D0E38D(5, &usage);
		if (ret >= 0 && dataLimit != 0 && usage >= dataLimit)
			ret = PLUS_EXEC_ERR_MOBILE_LIMIT;
	}
	return ret;
}

static int streamFileToUbsData(const paf::string &path, SceInt32 reqId, SceUInt64 totalSize,
			       SceUInt64 dataLimit, PlusTransferProgressCb progressCb,
			       void *userData, bool *outCorrupted)
{
	bool corrupted = false;
	SceUID fd = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
	int ret = fd;
	if (fd >= 0) {
		SceIoStat st;
		ret = sceIoGetstat(path.c_str(), &st);
		if (ret >= 0) {
			if (st.st_size == 0) {
				ret = PLUS_EXEC_ERR_EMPTY_ARCHIVE;
			} else {
				SceUInt64 remain = (SceUInt64)st.st_size;
				while (remain != 0) {
					if (s_cancelRequested != 0) {
						ret = PLUS_EXEC_ERR_CANCELED;
						break;
					}
					SceSize chunk = (remain <= sizeof(s_ioChunkBuf)) ? (SceSize)remain : sizeof(s_ioChunkBuf);
					sce_paf_memset(s_ioChunkBuf, 0, sizeof(s_ioChunkBuf));
					SceSSize rd = sceIoRead(fd, s_ioChunkBuf, chunk);
					if (rd < 0) {
						corrupted = true;
						ret = (int)rd;
						break;
					}
					if ((SceSize)rd != chunk) {
						corrupted = true;
						ret = PLUS_EXEC_ERR_IO_SHORT;
						break;
					}
					ret = sceNpUbsUploadData(reqId, s_ioChunkBuf, (SceSize)rd, 0);
					if (ret < 0)
						break;
					s_transferDone += (SceUInt64)rd;
					remain -= (SceUInt64)rd;
					if (progressCb != NULL)
						progressCb(s_transferDone, totalSize, userData);
					ret = checkMobileDataLimit(dataLimit);
					if (ret < 0)
						break;
				}
				if (ret >= 0) {
					ret = sceIoClose(fd);
					fd = -1;
				}
			}
		}
		if (fd != -1)
			sceIoClose(fd);
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

static int streamFileToUbsIcon(const paf::string &path, SceInt32 reqId, SceUInt64 totalSize,
			       SceUInt64 dataLimit, PlusTransferProgressCb progressCb,
			       void *userData, bool *outCorrupted)
{
	bool corrupted = false;
	SceUID fd = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
	int ret = fd;
	if (fd >= 0) {
		SceIoStat st;
		ret = sceIoGetstat(path.c_str(), &st);
		if (ret >= 0) {
			if (st.st_size == 0) {
				ret = PLUS_EXEC_ERR_EMPTY_ARCHIVE;
			} else {
				SceUInt64 remain = (SceUInt64)st.st_size;
				while (remain != 0) {
					if (s_cancelRequested != 0) {
						ret = PLUS_EXEC_ERR_CANCELED;
						break;
					}
					SceSize chunk = (remain <= sizeof(s_ioChunkBuf)) ? (SceSize)remain : sizeof(s_ioChunkBuf);
					sce_paf_memset(s_ioChunkBuf, 0, sizeof(s_ioChunkBuf));
					SceSSize rd = sceIoRead(fd, s_ioChunkBuf, chunk);
					if (rd < 0) {
						corrupted = true;
						ret = (int)rd;
						break;
					}
					if ((SceSize)rd != chunk) {
						corrupted = true;
						ret = PLUS_EXEC_ERR_IO_SHORT;
						break;
					}
					ret = sceNpUbsUploadIcon(reqId, s_ioChunkBuf, (SceSize)rd, 0);
					if (ret < 0)
						break;
					s_transferDone += (SceUInt64)rd;
					remain -= (SceUInt64)rd;
					if (progressCb != NULL)
						progressCb(s_transferDone, totalSize, userData);
					ret = checkMobileDataLimit(dataLimit);
					if (ret < 0)
						break;
				}
				if (ret >= 0) {
					ret = sceIoClose(fd);
					fd = -1;
				}
			}
		}
		if (fd != -1)
			sceIoClose(fd);
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

static int computeFileMd5(const char *path, SceUInt8 *outDigest, SceOff *outSize,
			  SceRtcTick *outMtimeTick, bool *outCorrupted)
{
	SceMd5Context ctx;
	sceMd5BlockInit(&ctx);
	SceIoStat st;
	bool corrupted = false;
	int ret = sceIoGetstat(path, &st);
	if (ret >= 0) {
		if (outSize != NULL)
			*outSize = st.st_size;
		if (outMtimeTick != NULL)
			ret = sceRtcGetTick(&st.st_mtime, outMtimeTick);
		if (ret >= 0) {
			SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
			ret = fd;
			if (fd >= 0) {
				SceOff remain = st.st_size;
				while (remain != 0) {
					SceSize chunk = (remain <= (SceOff)sizeof(s_ioChunkBuf)) ? (SceSize)remain : sizeof(s_ioChunkBuf);
					sce_paf_memset(s_ioChunkBuf, 0, sizeof(s_ioChunkBuf));
					SceSSize rd = sceIoRead(fd, s_ioChunkBuf, chunk);
					if (rd < 0) {
						corrupted = true;
						ret = (int)rd;
						break;
					}
					if ((SceSize)rd != chunk) {
						corrupted = true;
						ret = PLUS_EXEC_ERR_IO_SHORT;
						break;
					}
					sceMd5BlockUpdate(&ctx, s_ioChunkBuf, (SceUInt32)rd);
					remain -= rd;
				}
				if (ret >= 0) {
					sceMd5BlockResult(&ctx, outDigest);
					ret = sceIoClose(fd);
					fd = -1;
				}
				if (fd != -1)
					sceIoClose(fd);
			}
		}
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

static int formatSaveDetailsField(SceNpUbsSaveDataInfo *saveInfo, const paf::string &saveDirPath)
{
	if (saveInfo == NULL)
		return PLUS_EXEC_ERR_NULL_INFO;

	SceUInt32 mcId[2] = { 0, 0 };
	int mcRet = vshAppMgrCloudDataGetMcId(0, mcId);
	if (mcRet < 0) {
		mcId[0] = 0;
		mcId[1] = 0;
	}

	paf::rtc::Tick mtimeTick = 0;
	SceIoStat st;
	paf::rtc::DateTime dt;
	sce_paf_memset(&st, 0, sizeof(st));
	sce_paf_memset(&dt, 0, sizeof(dt));
	if (sceIoGetstat(saveDirPath.c_str(), &st) >= 0) {
		sce_paf_memcpy(&dt, &st.st_mtime, sizeof(dt));
		paf::rtc::ConvertDateTimeToTick(&dt, &mtimeTick);
	}

	char detailsBuf[52];
	sce_paf_memset(detailsBuf, 0, 49);
	SceUInt64 mcId64 = ((SceUInt64)mcId[1] << 32) | (SceUInt64)mcId[0];
	sce_paf_snprintf(detailsBuf, 49, "%s%02d%016llX%08X%016llX",
			 "OSPPSV", 2, mcId64, (unsigned int)mcRet, mtimeTick);
	sce_paf_strncpy(saveInfo->details, detailsBuf, 48);
	return 0;
}

static int queryLsdbAppInfo(const char *titleId, paf::common::SharedPtr<LsdbAppInfo> *outInfo)
{
	AppInfoQClient *client = new AppInfoQClient();
	if (client == NULL)
		return PLUS_EXEC_ERR_INTERNAL;
	SceLsdb_A6D8772C(client);
	int ret = SceLsdb_E90B81CD(client);
	if (ret >= 0) {
		paf::string titleStr(titleId != NULL ? titleId : "");
		ret = SceLsdb_D239031A(client, &titleStr, outInfo);
	}
	SceLsdb_E2101B03(client);
	delete client;
	return (ret >= 0) ? 0 : ret;
}

paf::string plusGetAppTitleFromLsdb(const char *titleId)
{
	static const SceUInt32 kLangTitleKeys[20] = {
		0xCF222A72u, 0xD0222C05u, 0xCD22274Cu, 0xCE2228DFu, 0xCB222426u,
		0xCC2225B9u, 0xC9222100u, 0xCA222293u, 0xD722370Au, 0xD822389Du,
		0x55253BFBu, 0x54253A68u, 0x57253F21u, 0x56253D8Eu, 0x59254247u,
		0x582540B4u, 0x5B25456Du, 0x5A2543DAu, 0x4D252F63u, 0x4C252DD0u
	};
	paf::string result;
	paf::common::SharedPtr<LsdbAppInfo> info(new LsdbAppInfo());
	if (queryLsdbAppInfo(titleId, &info) < 0)
		return result;

	const char *str = "";
	if (s_systemLanguageResult >= 0) {
		if ((SceUInt32)s_systemLanguage < 20) {
			LsdbValue &val = (*info)[kLangTitleKeys[s_systemLanguage]];
			str = (val.type == LSDB_VALUE_TEXT && val.text != NULL) ? val.text->c_str() : "";
		}
		if (str == NULL || str[0] == '\0') {
			LsdbValue &val = (*info)[0x222641E9u];
			str = (val.type == LSDB_VALUE_TEXT && val.text != NULL) ? val.text->c_str() : "";
		}
	} else {
		LsdbValue &val = (*info)[0x222641E9u];
		str = (val.type == LSDB_VALUE_TEXT && val.text != NULL) ? val.text->c_str() : "";
	}
	if (str != NULL)
		result = str;
	return result;
}

static int uploadArchiveAndIcon(const PlusSaveAppTarget *target, const paf::string &saveDirPath,
				const paf::string &archivePath, paf::string *outUnused,
				SceNpUbsSaveDataInfo *saveInfo, SceUInt64 dataLimit,
				PlusTransferProgressCb progressCb, void *userData,
				bool *outCorrupted)
{
	(void)outUnused;
	s_cancelRequested = 0;
	paf::string listPath;
	paf::string nameStr;
	paf::string titleStr;
	paf::string iconPath;
	SceOff archiveSize = 0;
	SceOff iconSize = 0;
	s_transferTotal = 0;
	s_transferDone = 0;
	bool corrupted = false;

	int ret = plusGetServerListFilePath(listPath);
	if (ret >= 0) {
		SceUInt8 dataMd5[16];
		SceRtcTick mtimeTick;
		sce_paf_memset(dataMd5, 0, sizeof(dataMd5));
		ret = computeFileMd5(archivePath.c_str(), dataMd5, &archiveSize, &mtimeTick, &corrupted);
		if (ret >= 0) {
			if (saveInfo == NULL) {
				ret = -1;
			} else {
				nameStr = paf::string(target->saveDataDirName) + "_" + target->titleId;
				sce_paf_strncpy(saveInfo->name, nameStr.c_str(), 31);
				titleStr = plusGetAppTitleFromLsdb(target->titleId);
				sce_paf_strncpy(saveInfo->title, titleStr.c_str(), 127);
				saveInfo->length = (SceUInt64)archiveSize;
				saveInfo->updated = mtimeTick;

				ret = formatSaveDetailsField(saveInfo, saveDirPath);
				if (ret >= 0) {
					paf::string tid(target->titleId);
					plusGetAppIconPathFromLsdb(tid, iconPath);
					SceUInt8 iconMd5[16];
					sce_paf_memset(iconMd5, 0, sizeof(iconMd5));
					SceUInt64 iconSzCheck = 0;
					if (plusFileExistsWithSize(iconPath, &iconSzCheck)) {
						if (plusCheckPathPrefix(iconPath.c_str(), "ur0:appmeta/") < 0 ||
						    plusCheckPathSuffix(iconPath.c_str(), "/icon0.png") < 0) {
							ret = PLUS_EXEC_ERR_BAD_ICON_PATH;
						} else {
							ret = computeFileMd5(iconPath.c_str(), iconMd5, &iconSize, NULL, &corrupted);
						}
					}
					if (ret >= 0) {
						int reqId = sceNpUbsCreateRequest(&s_npId, NP_UBS_SERVICE_TYPE, NULL);
						ret = reqId;
						if (reqId >= 0) {
							s_ubsReqId = reqId;
							sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
							sce_paf_memset(&s_scratchStorage, 0, sizeof(s_scratchStorage));
							sce_paf_memset(&s_scratchFolder, 0, sizeof(s_scratchFolder));

							SceUInt32 seq = 0;
							paf::string seqListPath;
							bool seqCorrupted = false;
							int seqRet = plusGetServerListFilePath(seqListPath);
							if (seqRet >= 0) {
								PlusServerListHeader seqHdr;
								sce_paf_memset(&seqHdr, 0, sizeof(seqHdr));
								seqRet = readServerHeaderFromPath(seqListPath, &seqHdr, &seqCorrupted);
								if (seqRet >= 0)
									seq = seqHdr.folderInfo.seq;
							}

							ret = sceNpUbsStartUpload(s_ubsReqId, s_npTicketBuf, s_npTicketSize,
										  NP_UBS_FOLDER_PSP2, (seqRet >= 0) ? &seq : NULL,
										  0, (SceUInt64)iconSize, iconMd5, dataMd5,
										  saveInfo, &s_scratchStorage, &s_scratchFolder,
										  &s_scratchEntry, 0);
							if (ret >= 0) {
								if (progressCb != NULL)
									progressCb(0, 0, userData);
								s_transferTotal = (SceUInt64)(archiveSize + iconSize);
								if (iconSize != 0)
									ret = streamFileToUbsIcon(iconPath, s_ubsReqId, s_transferTotal,
												  dataLimit, progressCb, userData, &corrupted);
								if (ret >= 0) {
									ret = streamFileToUbsData(archivePath, s_ubsReqId, s_transferTotal,
												  dataLimit, progressCb, userData, &corrupted);
									if (ret >= 0)
										ret = updateServerListEntryOnUpload(&s_scratchStorage,
														    &s_scratchFolder,
														    &s_scratchEntry, &corrupted);
								}
							}
						}
					}
				}
			}
		}
	}

	if (s_ubsReqId > 0) {
		sceNpUbsDeleteRequest(s_ubsReqId);
		s_ubsReqId = 0;
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	s_cancelRequested = 0;
	return ret;
}

static int checkCloudFreeSpace(SceUInt64 neededBytes, bool *outCorrupted)
{
	paf::string listPath;
	bool corrupted = false;
	int ret = plusGetServerListFilePath(listPath);
	if (ret >= 0) {
		PlusServerListHeader hdr;
		sce_paf_memset(&hdr, 0, sizeof(hdr));
		ret = readServerHeaderFromPath(listPath, &hdr, &corrupted);
		if (ret >= 0 && hdr.storageInfo.quotaSize - hdr.storageInfo.totalSize < neededBytes) {
			s_requiredSpace = neededBytes - (hdr.storageInfo.quotaSize - hdr.storageInfo.totalSize);
			ret = PLUS_EXEC_ERR_NO_CLOUD_SPACE;
		}
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

static int createEncryptedUploadArchive(const PlusSaveAppTarget *target, paf::string &outArchivePath,
					const paf::string &saveDirPath, SceUInt64 *outDirSize,
					int skipSlotCheck, DaProgressCallback progressCb,
					void *userData, bool *outCorrupted)
{
	SceUInt64 archiveBodySize = 0;
	SceUID outFd = -1;
	paf::string upperFileName;
	bool corrupted = false;
	char *slotWorkBuf = NULL;

	int ret = plusGetSavedataPlusDirPath(outArchivePath);
	if (ret >= 0) {
		outArchivePath += "/work/";
		int dirRet = paf::Dir::CreateRecursive(outArchivePath.c_str(), 6);
		if (dirRet < 0 && dirRet != PLUS_ERR_EXIST) {
			ret = dirRet;
		} else {
			ret = plusCheckTitleId(target->titleId);
			if (ret >= 0)
				ret = plusCheckTitleId(target->saveDataDirName);
			if (ret >= 0) {
				char rawName[32];
				sce_paf_memset(rawName, 0, sizeof(rawName));
				sce_paf_strncat(rawName, "_UL_", sce_paf_strlen("_UL_"));
				sce_paf_strncat(rawName, target->saveDataDirName, 16);
				sce_paf_strncat(rawName, "_", 1);
				sce_paf_strncat(rawName, target->titleId, 16);
				sce_paf_strncat(rawName, ".TMP", sce_paf_strlen(".TMP"));
				for (int i = 0; i < 31; ++i) {
					if (rawName[i] != '\0')
						upperFileName.append(1, (char)sce_paf_toupper((unsigned char)rawName[i]));
				}
				outArchivePath.append(upperFileName);

				if (target->storageType == 0)
					sceAppMgrUpdateSaveDataParam("grw0:/savedata");

				char mountPoint[16];
				char shortTitleId[16];
				sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
				sce_paf_memset(shortTitleId, 0, sizeof(shortTitleId));
				sce_paf_strncpy(shortTitleId, target->saveDataDirName, 9);

				int mountType = 0;
				if (target->storageType == 0)
					mountType = 1;
				else if (target->storageType == 1)
					mountType = 2;
				else if (target->storageType == 2)
					mountType = 3;

				if (vshAppMgrIsExclusiveProcessRunning(shortTitleId) != 0) {
					ret = PLUS_EXEC_ERR_APP_RUNNING;
				} else {
					ret = vshAppMgrCloudDataSrcMount(mountType, shortTitleId, mountPoint);
					if (ret >= 0) {
						bool unmounted = false;
						if (vshAppMgrIsExclusiveProcessRunning(shortTitleId) != 0) {
							ret = PLUS_EXEC_ERR_APP_RUNNING;
						} else {
							ret = plusCalcDirSize(saveDirPath.c_str(), mountPoint, outDirSize, 1024);
							if (ret >= 0)
								ret = checkCloudFreeSpace(*outDirSize, &corrupted);
							if (ret >= 0) {
								SceUInt64 maxSp = 0, freeSp = 0;
								ret = plusGetDeviceSpace("ux0:", &maxSp, &freeSp);
								if (ret >= 0 && freeSp < *outDirSize) {
									s_requiredSpace = *outDirSize - freeSp;
									ret = PLUS_EXEC_ERR_NO_LOCAL_SPACE;
								}
							}
							if (ret >= 0 && skipSlotCheck == 0) {
								slotWorkBuf = new char[0x8000];
								if (slotWorkBuf == NULL) {
									ret = PLUS_EXEC_ERR_INTERNAL;
								} else {
									ret = plusCheckSavedataSlotBroken(mountPoint, slotWorkBuf);
								}
							}
							if (ret >= 0) {
								SceUID fd = sceIoOpen(outArchivePath.c_str(),
										      SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 0606);
								ret = fd;
								if (fd >= 0) {
									outFd = fd;
									SceIoStat st;
									sce_paf_memset(&st, 0, sizeof(st));
									st.st_size = (SceOff)(*outDirSize + sizeof(PlusCloudDataHeader));
									ret = sceIoChstatByFd(fd, &st, 4);
									if (ret < 0) {
										if (ret == PLUS_ERR_NOSPC)
											ret = PLUS_EXEC_ERR_NO_LOCAL_SPACE;
									} else {
										DaKeySpec keySpec;
										sce_paf_memset(&keySpec, 0, sizeof(keySpec));
										ret = vshAppMgrCloudDataSetupKey((SceAppMgrCloudDataKey *)&keySpec);
										if (ret >= 0) {
											SceUInt8 sha256[32];
											ret = daEncryptDirectory(mountPoint, fd,
														 sizeof(PlusCloudDataHeader),
														 &keySpec, progressCb, userData,
														 sha256, &archiveBodySize);
											if (ret >= 0) {
												ret = sceAppMgrUmount(mountPoint);
												unmounted = true;
												if (ret >= 0) {
													sce_paf_memset(&st, 0, sizeof(st));
													st.st_size = (SceOff)(archiveBodySize + sizeof(PlusCloudDataHeader));
													ret = sceIoChstatByFd(fd, &st, 4);
													if (ret >= 0) {
														PlusCloudDataHeader hdr;
														sce_paf_memset(&hdr, 0, sizeof(hdr));
														ret = vshAppMgrCloudDataCreateHeader(&keySpec, archiveBodySize,
																		     sha256, &hdr);
														if (ret >= 0) {
															ret = (int)sceIoLseek(fd, 0, SCE_SEEK_SET);
															if (ret >= 0) {
																SceSSize wr = sceIoWrite(fd, &hdr, sizeof(hdr));
																ret = (int)wr;
																if (wr < 0) {
																	corrupted = true;
																} else if (wr != (SceSSize)sizeof(hdr)) {
																	corrupted = true;
																	ret = PLUS_EXEC_ERR_IO_SHORT;
																}
															}
														}
													}
												}
											}
										}
									}
								}
							}
						}
						if (!unmounted)
							sceAppMgrUmount(mountPoint);
						if (outFd != -1)
							sceIoClose(outFd);
					}
				}
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	SceIoStat finalSt;
	sce_paf_memset(&finalSt, 0, sizeof(finalSt));
	sceIoGetstat(outArchivePath.c_str(), &finalSt);
	delete[] slotWorkBuf;
	return ret;
}

static int checkServerEntryMcMatch(const SceNpUbsSaveDataEntry *entry, int *outStatus)
{
	*outStatus = 2;
	if (entry == NULL)
		return PLUS_EXEC_ERR_NULL_INFO;

	SceSize len = sce_paf_strlen(entry->info.details);
	if (len == 0)
		return 0;
	if (len != 48)
		return PLUS_EXEC_ERR_BAD_DETAILS;

	char expected[52];
	sce_paf_memset(expected, 0, 49);
	SceUInt32 mcId[2] = { 0, 0 };
	int ret = vshAppMgrCloudDataGetMcId(0, mcId);
	if (ret < 0) {
		mcId[0] = 0;
		mcId[1] = 0;
	}
	SceUInt64 mcId64 = ((SceUInt64)mcId[1] << 32) | (SceUInt64)mcId[0];
	sce_paf_snprintf(expected, 33, "%s%02d%016llX%08X", "OSPPSV", 2, mcId64, (unsigned int)mcId[1]);

	if (sce_paf_strncmp(expected, entry->info.details, 6) != 0)
		return PLUS_EXEC_ERR_BAD_DETAILS;
	if (sce_paf_strncmp(expected + 6, entry->info.details + 6, 2) != 0)
		return PLUS_EXEC_ERR_BAD_DETAILS;

	for (int i = 8; i <= 32; ++i) {
		int ch = (signed char)entry->info.details[i];
		if (ch == 0)
			break;
		if ((ch < 'A' || ch > 'Z') && (ch < '0' || ch > '9'))
			return PLUS_EXEC_ERR_BAD_DETAILS;
	}
	*outStatus = (sce_paf_strncmp(expected, entry->info.details, 24) != 0) ? 1 : 0;
	return ret;
}

int checkServerMcMatchByTitle(const char *titleId, int *outStatus, bool *outCorrupted)
{
	bool corrupted = false;
	paf::string listPath;
	int ret = plusGetServerListFilePath(listPath);
	if (ret >= 0) {
		SceUID fd = sceIoOpen(listPath.c_str(), SCE_O_RDONLY, 0);
		if (fd >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			SceSSize rd = sceIoRead(fd, &hdr, sizeof(hdr));
			if (rd < 0) {
				corrupted = true;
				ret = (int)rd;
			} else if (rd != (SceSSize)sizeof(hdr)) {
				ret = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
			} else {
				bool found = false;
				bool ioErr = false;
				for (SceUInt32 i = 0; i < hdr.folderInfo.total; ++i) {
					sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
					rd = sceIoRead(fd, &s_scratchEntry, sizeof(s_scratchEntry));
					if (rd < 0) {
						corrupted = true;
						ret = (int)rd;
						ioErr = true;
						break;
					}
					if (rd != (SceSSize)sizeof(s_scratchEntry)) {
						ret = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
						ioErr = true;
						break;
					}
					char *tok = sce_paf_private_strtok(s_scratchEntry.info.name, "_");
					if (tok != NULL && sce_paf_strncmp(tok + 1, titleId, 16) == 0) {
						found = true;
						ret = checkServerEntryMcMatch(&s_scratchEntry, outStatus);
						break;
					}
				}
				if (!ioErr && !found)
					ret = PLUS_EXEC_ERR_NOT_FOUND;
			}
			sceIoClose(fd);
		} else {
			ret = fd;
		}
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

static int precheckUploadSaveData(const PlusSaveAppTarget *target, int skipMcCheck,
				  const paf::string &saveDirPath, bool *outCorrupted)
{
	paf::string appPath;
	paf::string listPath;
	bool corrupted = false;
	int ret = 0;

	if (skipMcCheck == 0) {
		int mcStatus = 2;
		checkServerMcMatchByTitle(target->titleId, &mcStatus, &corrupted);
		if (mcStatus == 1)
			return PLUS_EXEC_ERR_DIFFERENT_MC;
	}

	SceIoStat st;
	ret = sceIoGetstat(saveDirPath.c_str(), &st);
	if (ret == PLUS_ERR_NOENT || ret == PLUS_ERR_NODEV) {
		if (outCorrupted != NULL)
			*outCorrupted = corrupted;
		return PLUS_EXEC_ERR_NO_SAVEDATA;
	}
	if (ret >= 0) {
		ret = plusGetServerListFilePath(listPath);
		if (ret >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			ret = readServerHeaderFromPath(listPath, &hdr, &corrupted);
			if (ret >= 0) {
				bool allowUpload = true;
				if (hdr.folderInfo.total >= 1000) {
					bool alreadyOnServer = false;
					ret = plusCheckServerListHasTitle(target->titleId, &alreadyOnServer, &corrupted);
					if (ret < 0)
						allowUpload = false;
					else if (!alreadyOnServer) {
						ret = PLUS_EXEC_ERR_MAX_CLOUD_ITEMS;
						allowUpload = false;
					}
				}
				if (allowUpload) {
					char shortTitleId[16];
					sce_paf_strncpy(shortTitleId, target->saveDataDirName, 9);
					shortTitleId[9] = '\0';

					if ((SceUInt32)target->storageType > 1)
						appPath = "ux0:";
					else
						appPath = "gro0:";
					appPath.append(paf::string("app/") + target->titleId + "/");

					SceUInt8 saveInfoBuf[28];
					sce_paf_memset(saveInfoBuf, 0, sizeof(saveInfoBuf));
					ret = sceAppMgrGetSaveDataInfo(appPath.c_str(), shortTitleId,
								       (target->storageType == 1) ? 1 : 0,
								       saveInfoBuf);
					if (ret >= 0 && (saveInfoBuf[16] & 1) != 0)
						ret = PLUS_EXEC_ERR_COPY_PROHIBITED;
				}
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

#ifndef PLUS_EXPORT_LOCAL_SAVE_PATH
static
#endif
int buildLocalSaveDirPath(const PlusSaveAppTarget *target, paf::string &outPath)
{
	outPath.clear();
	if (target->storageType != 0) {
		char userDir[32];
		sce_paf_memset(userDir, 0, sizeof(userDir));
		int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (ret >= 0)
			outPath = paf::string(userDir) + "/savedata/" + target->saveDataDirName;
		return ret;
	}
	outPath = paf::string("grw0:") + "savedata/" + target->titleId;
	return 0;
}

static int checkTitleSupportedOnServer(const char *titleId, SceUInt64 dataLimit, bool *outSupported)
{
	int reqId = sceNpUbsCreateRequest(&s_npId, NP_UBS_SERVICE_TYPE, NULL);
	int ret = reqId;
	if (reqId >= 0) {
		s_ubsReqId = reqId;
		ret = sceNpUbsIsSupportedTitle(reqId, NP_UBS_FOLDER_PSP2, titleId, 0);
		if (ret >= 0) {
			*outSupported = (ret == 1);
			int limitRet = checkMobileDataLimit(dataLimit);
			if (limitRet < 0)
				ret = limitRet;
		}
	}
	if (s_ubsReqId > 0) {
		sceNpUbsDeleteRequest(s_ubsReqId);
		s_ubsReqId = 0;
	}
	return ret;
}

int plusUploadSaveDataEx(const PlusSaveAppTarget *target, int reserved, SceUInt64 dataLimit,
			 int skipPrecheck, bool cleanWorkAfter, bool *outArchiveCreated,
			 paf::string *outArchivePath, SceUInt64 *outArchiveSize,
			 DaProgressCallback archiveCb, void *archiveUserData,
			 PlusTransferProgressCb uploadCb, void *uploadUserData,
			 bool *outCorrupted)
{
	(void)reserved;
	SceUInt64 dirSize = 0;
	s_requiredSpace = 0;
	bool corrupted = false;
	bool supported = false;
	paf::string saveDirPath;
	paf::string archivePath;
	paf::string unusedStr;
	*outArchiveCreated = false;
	*outArchiveSize = 0;
	SceNpUbsSaveDataInfo saveInfo;
	sce_paf_memset(&saveInfo, 0, sizeof(saveInfo));

	int ret;
	if (target == NULL) {
		ret = PLUS_EXEC_ERR_INVALID_ARG;
	} else {
		ret = plusCheckTitleId(target->titleId);
		if (ret >= 0)
			ret = checkTitleSupportedOnServer(target->titleId, dataLimit, &supported);
		if (ret >= 0) {
			if (!supported) {
				ret = PLUS_EXEC_ERR_UNSUPPORTED;
			} else {
				ret = buildLocalSaveDirPath(target, saveDirPath);
				if (ret >= 0)
					ret = precheckUploadSaveData(target, skipPrecheck, saveDirPath, &corrupted);
				if (ret >= 0)
					ret = createEncryptedUploadArchive(target, archivePath, saveDirPath,
									   &dirSize, skipPrecheck,
									   archiveCb, archiveUserData, &corrupted);
				if (ret >= 0) {
					*outArchiveCreated = true;
					*outArchiveSize = dirSize;
					*outArchivePath = archivePath;
					saveInfo.size = dirSize;
					SceUInt64 effectiveLimit = (skipPrecheck == 0) ? dirSize : dataLimit;
					ret = uploadArchiveAndIcon(target, saveDirPath, archivePath, &unusedStr,
								   &saveInfo, effectiveLimit,
								   uploadCb, uploadUserData, &corrupted);
				}
			}
		}
	}

	if (cleanWorkAfter) {
		plusClearWorkDirectory();
		*outArchiveCreated = false;
	}
	int translated = 0;
	plusTranslateError(ret, &translated);
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return translated;
}

int plusUploadSaveData(const PlusSaveAppTarget *target, int reserved, SceUInt64 dataLimit,
		       int skipPrecheck, DaProgressCallback archiveCb, void *archiveUserData,
		       PlusTransferProgressCb uploadCb, void *uploadUserData,
		       bool *outCorrupted)
{
	bool archiveCreated = false;
	paf::string archivePath;
	SceUInt64 archiveSize = 0;
	return plusUploadSaveDataEx(target, reserved, dataLimit, skipPrecheck, true,
				    &archiveCreated, &archivePath, &archiveSize,
				    archiveCb, archiveUserData, uploadCb, uploadUserData,
				    outCorrupted);
}

static int removeServerListEntry(SceNpUbsStorageInfo *storageInfo, const SceNpUbsFolderInfo *folderInfo,
				 const paf::string &entryName, bool *outCorrupted, bool updateLocalCounts)
{
	if (storageInfo == NULL || folderInfo == NULL || entryName.empty())
		return PLUS_EXEC_ERR_INVALID_ARG;

	bool corrupted = false;
	paf::string listPath;
	int ret = plusGetServerListFilePath(listPath);
	if (ret >= 0) {
		SceUID fd = sceIoOpen(listPath.c_str(), SCE_O_RDWR, 0606);
		ret = fd;
		if (fd >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			SceSSize rd = sceIoRead(fd, &hdr, sizeof(hdr));
			if (rd < 0) {
				corrupted = true;
				ret = (int)rd;
			} else if (rd != (SceSSize)sizeof(hdr)) {
				ret = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
			} else {
				SceNpUbsSaveDataEntry lastEntry;
				SceNpUbsSaveDataEntry removedEntry;
				SceOff matchOffset = 0;
				SceOff curPos = sizeof(hdr);
				bool found = false;
				bool ioErr = false;

				for (int i = 0; i < (int)hdr.folderInfo.total; ++i) {
					if (!found)
						matchOffset = curPos;
					sce_paf_memset(&lastEntry, 0, sizeof(lastEntry));
					rd = sceIoRead(fd, &lastEntry, sizeof(lastEntry));
					if (rd < 0) {
						corrupted = true;
						ret = (int)rd;
						ioErr = true;
						break;
					}
					if (rd != (SceSSize)sizeof(lastEntry)) {
						ret = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
						ioErr = true;
						break;
					}
					curPos += sizeof(lastEntry);
					if (!found && sce_paf_strncmp(lastEntry.info.name, entryName.c_str(), 31) == 0) {
						sce_paf_memcpy(&removedEntry, &lastEntry, sizeof(lastEntry));
						found = true;
					}
				}

				if (!ioErr && found) {
					ret = (int)sceIoLseek(fd, matchOffset, SCE_SEEK_SET);
					if (ret >= 0) {
						SceSSize wr = sceIoWrite(fd, &lastEntry, sizeof(lastEntry));
						ret = (int)wr;
						if (wr < 0) {
							corrupted = true;
							ioErr = true;
						} else if (wr != (SceSSize)sizeof(lastEntry)) {
							ret = PLUS_EXEC_ERR_IO_SHORT;
							corrupted = true;
							ioErr = true;
						}
					} else {
						ioErr = true;
					}
				}

				if (!ioErr) {
					if (updateLocalCounts) {
						if (found) {
							hdr.storageInfo.totalSize -= removedEntry.info.size;
							hdr.folderInfo.totalSize -= removedEntry.info.size;
							--hdr.folderInfo.total;
						}
						sce_paf_memcpy(storageInfo, &hdr.storageInfo, sizeof(*storageInfo));
					} else {
						sce_paf_memcpy(&hdr.storageInfo, storageInfo, sizeof(*storageInfo));
						sce_paf_memcpy(&hdr.folderInfo, folderInfo, sizeof(*folderInfo));
					}
					ret = (int)sceIoLseek(fd, 0, SCE_SEEK_SET);
					if (ret >= 0) {
						SceSSize wr = sceIoWrite(fd, &hdr, sizeof(hdr));
						ret = (int)wr;
						if (wr < 0) {
							corrupted = true;
						} else if (wr != (SceSSize)sizeof(hdr)) {
							ret = PLUS_EXEC_ERR_IO_SHORT;
							corrupted = true;
						} else {
							SceIoStat st;
							sce_paf_memset(&st, 0, sizeof(st));
							st.st_size = (SceOff)(sizeof(SceNpUbsSaveDataEntry) * hdr.folderInfo.total + sizeof(hdr));
							ret = sceIoChstatByFd(fd, &st, 4);
						}
					}
				}
			}
			sceIoClose(fd);
		}
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

static int updateServerListAfterDownload(const SceNpUbsStorageInfo *storageInfo,
					 const SceNpUbsFolderInfo *folderInfo,
					 const paf::string &entryName, bool *outCorrupted)
{
	if (storageInfo == NULL || folderInfo == NULL || entryName.empty())
		return PLUS_EXEC_ERR_INVALID_ARG;

	bool corrupted = false;
	paf::string listPath;
	paf::common::SharedPtr<paf::File> file;
	int err = plusGetServerListFilePath(listPath);
	if (err >= 0) {
		file = paf::LocalFile::Open(listPath.c_str(), 3, 6, &err);
		if (err >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			int rd = file->Read(&hdr, sizeof(hdr));
			if (rd < 0) {
				err = rd;
				corrupted = true;
			} else if (rd != (int)sizeof(hdr)) {
				err = PLUS_EXEC_ERR_IO_SHORT;
				corrupted = true;
			} else {
				SceInt64 curPos = sizeof(hdr);
				bool found = false;
				bool ioErr = false;
				SceNpUbsSaveDataEntry curEntry;
				SceNpUbsSaveDataEntry savedEntry;
				for (int i = 0; i < (int)hdr.folderInfo.total; ++i) {
					sce_paf_memset(&curEntry, 0, sizeof(curEntry));
					rd = file->Read(&curEntry, sizeof(curEntry));
					if (rd < 0) {
						err = rd;
						corrupted = true;
						ioErr = true;
						break;
					}
					if (rd != (int)sizeof(curEntry)) {
						err = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
						ioErr = true;
						break;
					}
					curPos += sizeof(curEntry);
					if (sce_paf_strncmp(curEntry.info.name, entryName.c_str(), 31) == 0) {
						sce_paf_memcpy(&savedEntry, &curEntry, sizeof(curEntry));
						found = true;
						break;
					}
				}
				if (!ioErr && found) {
					file->Seek(curPos - (SceInt64)sizeof(curEntry), 0);
					int wr = file->Write(&curEntry, sizeof(curEntry));
					if (wr < 0) {
						err = wr;
						corrupted = true;
					} else if (wr != (int)sizeof(curEntry)) {
						err = PLUS_EXEC_ERR_IO_SHORT;
						corrupted = true;
					} else {
						sce_paf_memcpy(&hdr.storageInfo, storageInfo, sizeof(*storageInfo));
						sce_paf_memcpy(&hdr.folderInfo, folderInfo, sizeof(*folderInfo));
						file->Seek(0, 0);
						wr = file->Write(&hdr, sizeof(hdr));
						if (wr < 0) {
							err = wr;
							corrupted = true;
						} else if (wr != (int)sizeof(hdr)) {
							err = PLUS_EXEC_ERR_IO_SHORT;
							corrupted = true;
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

static int applyServerEntryMtimeToDir(const SceNpUbsSaveDataEntry *entry, const paf::string &dirPath)
{
	if (entry == NULL || dirPath.empty())
		return 0;

	if (sce_paf_strncmp(entry->info.details, "OSPPSV", 6) != 0)
		return 0;

	char verBuf[4] = { 0, 0, 0, 0 };
	sce_paf_strncpy(verBuf, entry->info.details + 6, 2);
	if (sce_paf_atoi(verBuf) < 2)
		return 0;

	char hexBuf[20];
	memset(hexBuf, 0, 17);
	sce_paf_memcpy(hexBuf, entry->info.details + 32, 16);

	paf::rtc::Tick tick = 0;
	for (int i = 0; i < 16; ++i) {
		int ch = (signed char)hexBuf[i];
		if (ch >= '0' && ch <= '9')
			tick += (paf::rtc::Tick)(ch - '0');
		else if (ch >= 'A' && ch <= 'F')
			tick += (paf::rtc::Tick)(ch - 'A' + 10);
		else if (ch >= 'a' && ch <= 'f')
			tick += (paf::rtc::Tick)(ch - 'a' + 10);
		else
			return 0;
		if (i < 15)
			tick *= 16;
	}

	paf::rtc::DateTime dt;
	sce_paf_memset(&dt, 0, sizeof(dt));
	if (paf::rtc::ConvertTickToDateTime(&tick, &dt, NULL) >= 0) {
		SceIoStat st;
		sce_paf_memset(&st, 0, sizeof(st));
		sce_paf_memcpy(&st.st_mtime, &dt, sizeof(dt));
		sceIoChstat(dirPath.c_str(), &st, 0x20);
	}
	return 0;
}

static int swapRestoredSaveDir(const paf::string &dstDir, const paf::string &stagedDir)
{
	paf::string backupDir = stagedDir + "_";
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;

	paf::string saveRoot = paf::string(userDir) + '/' + "savedata";
	int dirRet = paf::Dir::CreateRecursive(saveRoot.c_str(), 6);
	if (dirRet < 0 && dirRet != PLUS_ERR_EXIST)
		return dirRet;

	ret = sceIoRename(dstDir.c_str(), backupDir.c_str());
	if (ret == PLUS_ERR_NOENT || ret >= 0) {
		ret = sceIoRename(stagedDir.c_str(), dstDir.c_str());
		if (ret >= 0)
			ret = paf::Dir::RemoveRecursive(backupDir.c_str());
	}
	return ret;
}

static int rewriteRestoredParamSfo(const char *mountPoint, bool *outCorrupted)
{
	SceUID fd = 0;
	bool corrupted = false;
	if (mountPoint == NULL) {
		if (outCorrupted != NULL)
			*outCorrupted = false;
		return PLUS_EXEC_ERR_NO_MEMORY;
	}

	char sfoPath[64];
	sce_paf_memset(sfoPath, 0, sizeof(sfoPath));
	sce_paf_snprintf(sfoPath, sizeof(sfoPath), "%s/%s/%s", mountPoint, "sce_sys", "param.sfo");

	SceIoStat st;
	sce_paf_memset(&st, 0, sizeof(st));
	int ret = sceIoGetstat(sfoPath, &st);
	if (ret >= 0) {
		void *buf = sce_paf_malloc((SceSize)st.st_size);
		if (buf == NULL) {
			ret = PLUS_EXEC_ERR_INTERNAL;
		} else {
			fd = sceIoOpen(sfoPath, SCE_O_RDONLY, 0);
			if (fd >= 0) {
				ret = (int)sceIoRead(fd, buf, (SceSize)st.st_size);
				if (ret < 0) {
					corrupted = true;
				} else if (ret != (int)st.st_size) {
					ret = PLUS_EXEC_ERR_IO_SHORT;
					corrupted = true;
				} else {
					ret = sceIoClose(fd);
					if (ret >= 0) {
						fd = 0;
						ret = sceIoRemove(sfoPath);
						if (ret >= 0) {
							fd = sceIoOpen(sfoPath, SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 0x100006);
							if (fd >= 0) {
								ret = (int)sceIoWrite(fd, buf, (SceSize)st.st_size);
								if (ret < 0) {
									corrupted = true;
								} else if (ret != (int)st.st_size) {
									ret = PLUS_EXEC_ERR_IO_SHORT;
									corrupted = true;
								} else {
									sce_paf_free(buf);
									buf = NULL;
									ret = sceIoClose(fd);
									if (ret >= 0)
										fd = 0;
								}
							} else {
								ret = fd;
							}
						}
					}
				}
			} else {
				ret = fd;
			}
			if (buf != NULL)
				sce_paf_free(buf);
			if (fd > 0)
				sceIoClose(fd);
		}
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}

static int extractDownloadedArchive(const paf::string &archivePath, const char *titleId,
				    const paf::string &dstSaveDir, const int *storageType,
				    const PlusCloudDataHeader *cloudHeader,
				    DaProgressCallback progressCb, void *userData,
				    bool *outCorrupted)
{
	bool corrupted = false;
	paf::string workDir;
	paf::string stagedDir;
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));

	int ret = plusGetSavedataPlusDirPath(workDir);
	if (ret >= 0) {
		workDir += "/work";
		int dirRet = paf::Dir::CreateRecursive(workDir.c_str(), 6);
		if (dirRet < 0 && dirRet != PLUS_ERR_EXIST) {
			ret = dirRet;
		} else {
			stagedDir = workDir + "/" + titleId;
			ret = vshAppMgrCloudDataDstCreateMount(titleId, mountPoint);
			if (ret >= 0) {
				bool needUmount = true;
				DaKeySpec keySpec;
				sce_paf_memset(&keySpec, 0, sizeof(keySpec));
				ret = vshAppMgrCloudDataSetupKey((SceAppMgrCloudDataKey *)&keySpec);
				if (ret >= 0) {
					SceUID fd = sceIoOpen(archivePath.c_str(), SCE_O_RDONLY, 0);
					ret = fd;
					if (fd >= 0) {
						SceUInt8 sha256[32];
						ret = daDecryptDirectory(fd, mountPoint, sizeof(PlusCloudDataHeader),
									 &keySpec, progressCb, userData, sha256);
						if (ret >= 0)
							ret = rewriteRestoredParamSfo(mountPoint, &corrupted);
						if (ret >= 0) {
							ret = sceAppMgrUmount(mountPoint);
							if (ret >= 0) {
								needUmount = false;
								if (sce_paf_memcmp(sha256, cloudHeader->sha256Hash, 32) != 0)
									ret = PLUS_EXEC_ERR_HASH_MISMATCH;
								if (ret >= 0) {
									if (*storageType == 1) {
										ret = paf::Dir::RemoveRecursive(dstSaveDir.c_str());
										if (ret >= 0)
											ret = plusCopyPath(stagedDir.c_str(), dstSaveDir.c_str(), NULL, NULL);
										if (ret >= 0)
											ret = paf::Dir::RemoveRecursive(stagedDir.c_str());
									} else {
										ret = swapRestoredSaveDir(dstSaveDir, stagedDir);
									}
								}
							}
						}
						sceIoClose(fd);
					}
				}
				if (needUmount)
					sceAppMgrUmount(mountPoint);
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	paf::Dir::RemoveRecursive(workDir.c_str());
	return ret;
}

static int streamUbsDataToFile(const paf::string &dstPath, SceInt32 reqId, SceUInt64 totalSize,
			       SceUInt64 dataLimit, PlusTransferProgressCb progressCb, void *userData)
{
	if (progressCb != NULL)
		progressCb(0, 0, userData);

	SceUID fd = sceIoOpen(dstPath.c_str(), SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 0606);
	int ret = fd;
	if (fd >= 0) {
		SceUInt64 remain = totalSize;
		while (remain != 0) {
			if (s_cancelRequested != 0) {
				ret = PLUS_ERR_UBS_ABORTED;
				break;
			}
			SceSize chunk = (remain <= sizeof(s_ioChunkBuf)) ? (SceSize)remain : sizeof(s_ioChunkBuf);
			sce_paf_memset(s_ioChunkBuf, 0, sizeof(s_ioChunkBuf));
			ret = sceNpUbsDownloadData(reqId, s_ioChunkBuf, chunk, 0);
			if (ret < 0)
				break;
			remain -= chunk;
			ret = (int)sceIoWrite(fd, s_ioChunkBuf, chunk);
			if (ret < 0)
				break;
			s_transferDone += chunk;
			if (progressCb != NULL)
				progressCb(s_transferDone, totalSize, userData);
			ret = checkMobileDataLimit(dataLimit);
			if (ret < 0)
				break;
		}
		if (ret >= 0) {
			ret = sceIoClose(fd);
			fd = -1;
		}
		if (fd != -1)
			sceIoClose(fd);
	}
	return ret;
}

static int downloadArchiveFromUbs(const paf::string &dstPath, const paf::string &entryName,
				  SceUInt64 dataLimit, PlusTransferProgressCb progressCb,
				  void *userData, bool *outCorrupted)
{
	s_cancelRequested = 0;
	bool corrupted = false;
	s_transferTotal = 0;
	s_transferDone = 0;

	int reqId = sceNpUbsCreateRequest(&s_npId, NP_UBS_SERVICE_TYPE, NULL);
	int ret = reqId;
	if (reqId >= 0) {
		s_ubsReqId = reqId;
		sce_paf_memset(&s_scratchStorage, 0, sizeof(s_scratchStorage));
		sce_paf_memset(&s_scratchFolder, 0, sizeof(s_scratchFolder));
		sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));

		SceUInt32 seq = 0;
		paf::string seqListPath;
		bool seqCorrupted = false;
		int seqRet = plusGetServerListFilePath(seqListPath);
		if (seqRet >= 0) {
			PlusServerListHeader seqHdr;
			sce_paf_memset(&seqHdr, 0, sizeof(seqHdr));
			seqRet = readServerHeaderFromPath(seqListPath, &seqHdr, &seqCorrupted);
			if (seqRet >= 0)
				seq = seqHdr.folderInfo.seq;
		}

		ret = sceNpUbsStartDownload(s_ubsReqId, s_npTicketBuf, s_npTicketSize,
					    NP_UBS_FOLDER_PSP2, (seqRet >= 0) ? &seq : NULL,
					    entryName.c_str(), &s_scratchStorage,
					    &s_scratchFolder, &s_scratchEntry, 0);
		if (ret == PLUS_ERR_UBS_NOT_FOUND) {
			removeServerListEntry(&s_scratchStorage, &s_scratchFolder, entryName, &corrupted, true);
		} else if (ret >= 0) {
			s_transferTotal = s_scratchEntry.info.length;
			ret = streamUbsDataToFile(dstPath, s_ubsReqId, s_scratchEntry.info.length,
						  dataLimit, progressCb, userData);
			if (ret >= 0) {
				SceRtcTick downloadableDate;
				ret = sceNpUbsNotifyDownloaded(s_ubsReqId, &s_scratchFolder, &downloadableDate, 0);
				if (ret >= 0)
					ret = updateServerListAfterDownload(&s_scratchStorage, &s_scratchFolder,
									    entryName, &corrupted);
			}
		}
	}

	if (s_ubsReqId > 0) {
		sceNpUbsDeleteRequest(s_ubsReqId);
		s_ubsReqId = 0;
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	s_cancelRequested = 0;
	return ret;
}

static int makeDownloadTempName(const char *entryName, paf::string &outName)
{
	char raw[32];
	char upper[32];
	sce_paf_memset(raw, 0, sizeof(raw));
	sce_paf_memset(upper, 0, sizeof(upper));

	SceSize prefixLen = sce_paf_strlen("_DL_");
	sce_paf_strncat(raw, "_DL_", prefixLen);
	sce_paf_strncat(raw, entryName, 31 - prefixLen);
	sce_paf_strncat(raw, ".TMP", sce_paf_strlen(".TMP"));

	for (int i = 0; i < 31 && raw[i] != '\0'; ++i)
		upper[i] = (char)sce_paf_toupper((unsigned char)raw[i]);
	outName = upper;
	return 0;
}

static int resolveAppSaveDestination(const paf::string &titleId, AppInfoQClient *client,
				     int *outStorageType, paf::string &outAppPath,
				     paf::string &outSaveDirPath)
{
	int ret = plusCheckTitleId(titleId.c_str());
	if (ret < 0)
		return ret;

	paf::common::SharedPtr<LsdbAppInfo> info(new LsdbAppInfo());
	paf::string titleCopy(titleId.c_str());
	ret = SceLsdb_D239031A(client, &titleCopy, &info);
	if (ret < 0)
		return ret;

	LsdbValue &pathVal = (*info)[0x9A9B3542u];
	const char *appPathStr = (pathVal.type == LSDB_VALUE_TEXT && pathVal.text != NULL)
				 ? pathVal.text->c_str() : "";
	outAppPath = appPathStr;

	if (sce_paf_strncmp(appPathStr, "gro0:", sce_paf_strlen("gro0:")) != 0) {
		*outStorageType = 3;
		char userDir[32];
		ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (ret >= 0) {
			LsdbValue &saveIdVal = (*info)[0x10954174u];
			const char *saveId = (saveIdVal.type == LSDB_VALUE_TEXT && saveIdVal.text != NULL)
					     ? saveIdVal.text->c_str() : "";
			ret = plusCheckTitleId(saveId);
			if (ret >= 0)
				outSaveDirPath = paf::string(userDir) + "/savedata/" + saveId;
		}
	} else {
		LsdbValue &attrVal = (*info)[0x19FAFFCFu];
		SceInt64 attr = (attrVal.type == LSDB_VALUE_INTEGER) ? attrVal.integer : 0;
		if ((attr & 1) != 0) {
			*outStorageType = 2;
			char userDir[32];
			ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
			if (ret >= 0) {
				LsdbValue &saveIdVal = (*info)[0x10954174u];
				const char *saveId = (saveIdVal.type == LSDB_VALUE_TEXT && saveIdVal.text != NULL)
						     ? saveIdVal.text->c_str() : "";
				ret = plusCheckTitleId(saveId);
				if (ret >= 0)
					outSaveDirPath = paf::string(userDir) + "/savedata/" + saveId;
			}
		} else {
			*outStorageType = 1;
			outSaveDirPath = paf::string("grw0:") + "savedata/" + titleId;
		}
	}
	return ret;
}

static int selectBestAppDestination(const paf::vector<paf::string> &candidates, AppInfoQClient *client,
				    int *outStorageType, paf::string &outAppPath, paf::string &outSaveDirPath)
{
	if (candidates.empty())
		return PLUS_EXEC_ERR_APP_NOT_FOUND;

	int fallbackStorage = 0;
	paf::string fallbackAppPath;
	paf::string fallbackSaveDir;
	int ret = 0;

	for (SceSize i = 0; i < candidates.size(); ++i) {
		ret = resolveAppSaveDestination(candidates[i], client, outStorageType, outAppPath, outSaveDirPath);
		if (ret < 0)
			return ret;
		if (*outStorageType == 1) {
			SceIoStat st;
			ret = sceIoGetstat(outAppPath.c_str(), &st);
			if (ret == 0)
				break;
		} else {
			fallbackStorage = *outStorageType;
			fallbackAppPath = outAppPath;
			fallbackSaveDir = outSaveDirPath;
		}
	}

	if (*outStorageType == 1 && ret < 0) {
		if (candidates.size() == 1) {
			ret = PLUS_EXEC_ERR_APP_NOT_FOUND;
		} else {
			*outStorageType = fallbackStorage;
			outAppPath = fallbackAppPath;
			outSaveDirPath = fallbackSaveDir;
		}
	}
	return ret;
}

static int findAppSaveDestinationByEntryName(const char *entryName, int *outStorageType,
					     paf::string &outAppPath, paf::string &outSaveDirPath)
{
	AppInfoQClient client;
	SceLsdb_A6D8772C(&client);

	LsdbQueryCondition cond;
	cond.key = 0x9A9B3542u;
	cond.op = 1;
	cond.mask = 0;
	cond.next = NULL;

	paf::common::SharedPtr<LsdbAppInfo> info(new LsdbAppInfo());
	paf::vector<paf::string> allTitles;
	paf::vector<paf::string> matchingTitles;

	paf::string saveIdPrefix;
	paf::string fullName(entryName != NULL ? entryName : "");
	SceSize underPos = fullName.find("_");
	if (underPos != paf::string::npos)
		saveIdPrefix = fullName.substr(0, underPos);

	cond.values.push_back(LsdbValue("gro0:app"));
	cond.values.push_back(LsdbValue("ux0:app"));

	int ret = SceLsdb_E90B81CD(&client);
	if (ret >= 0) {
		ret = SceLsdb_76B75713(&client, &cond, &allTitles, 0);
		if (ret >= 0) {
			for (SceSize i = 0; i < allTitles.size(); ++i) {
				paf::string titleCopy(allTitles[i].c_str());
				ret = SceLsdb_D239031A(&client, &titleCopy, &info);
				if (ret < 0)
					break;
				LsdbValue &saveIdVal = (*info)[0x10954174u];
				const char *saveId = (saveIdVal.type == LSDB_VALUE_TEXT && saveIdVal.text != NULL)
						     ? saveIdVal.text->c_str() : "";
				if (sce_paf_strncmp(saveIdPrefix.c_str(), saveId, 15) == 0)
					matchingTitles.push_back(allTitles[i]);
			}
			if (ret >= 0)
				ret = selectBestAppDestination(matchingTitles, &client, outStorageType,
							       outAppPath, outSaveDirPath);
		}
	}

	SceLsdb_E2101B03(&client);
	return ret;
}

static int precheckDownloadSpace(const SceNpUbsSaveDataEntry *entry, paf::string &outSaveDirPath,
				 int *outStorageType)
{
	paf::string appPath;
	int ret = findAppSaveDestinationByEntryName(entry->info.name, outStorageType, appPath, outSaveDirPath);
	if (ret >= 0) {
		SceUInt64 needed = entry->info.size + entry->info.length;
		SceUInt64 maxSp = 0, freeSp = 0;
		ret = plusGetDeviceSpace("ux0:", &maxSp, &freeSp);
		if (ret >= 0 && freeSp < needed) {
			s_requiredSpace = needed - freeSp;
			ret = PLUS_EXEC_ERR_NO_LOCAL_SPACE;
		}
	}
	return ret;
}

int plusDownloadSaveData(const char *titleId, int reserved, SceUInt64 dataLimit,
			 DaProgressCallback extractCb, void *extractUserData,
			 PlusTransferProgressCb downloadCb, void *downloadUserData,
			 bool *outCorrupted)
{
	(void)reserved;
	bool corrupted = false;
	s_requiredSpace = 0;
	paf::string entryName;
	paf::string workArchivePath;
	paf::string tmpFileName;
	paf::string dstSaveDir;
	int storageType = 0;
	PlusCloudDataHeader cloudHeader;
	sce_paf_memset(&cloudHeader, 0, sizeof(cloudHeader));

	int ret = plusCheckTitleId(titleId);
	if (ret >= 0) {
		sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
		ret = plusFindServerListEntry(titleId, &s_scratchEntry, &corrupted);
		if (ret >= 0) {
			entryName = s_scratchEntry.info.name;
			ret = precheckDownloadSpace(&s_scratchEntry, dstSaveDir, &storageType);
			if (ret >= 0)
				ret = makeDownloadTempName(entryName.c_str(), tmpFileName);
			if (ret >= 0)
				ret = plusGetSavedataPlusDirPath(workArchivePath);
			if (ret >= 0) {
				workArchivePath += "/work";
				int dirRet = paf::Dir::CreateRecursive(workArchivePath.c_str(), 6);
				if (dirRet < 0 && dirRet != PLUS_ERR_EXIST) {
					ret = dirRet;
				} else {
					workArchivePath += "/";
					workArchivePath.append(tmpFileName);
					ret = downloadArchiveFromUbs(workArchivePath, entryName, dataLimit,
								     downloadCb, downloadUserData, &corrupted);
					if (ret >= 0) {
						SceUID fd = sceIoOpen(workArchivePath.c_str(), SCE_O_RDONLY, 0);
						ret = fd;
						if (fd >= 0) {
							ret = (int)sceIoRead(fd, &cloudHeader, sizeof(cloudHeader));
							if (ret >= 0)
								ret = vshAppMgrCloudDataVerifyHeader(&cloudHeader);
							sceIoClose(fd);
						}
						if (ret >= 0) {
							ret = extractDownloadedArchive(workArchivePath, titleId, dstSaveDir,
										       &storageType, &cloudHeader,
										       extractCb, extractUserData, &corrupted);
							if (ret >= 0)
								ret = applyServerEntryMtimeToDir(&s_scratchEntry, dstSaveDir);
						}
					}
				}
			}
		}
	}

	int translated = 0;
	plusTranslateError(ret, &translated);
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return translated;
}

static int findCachedIconSuffix(const paf::string &iconDir, const paf::string &titleId, paf::string &outSuffix)
{
	outSuffix.clear();
	paf::Dir dir;
	int ret = dir.Open(iconDir.c_str());
	if (ret != 0)
		return ret;

	paf::DirEnt entry;
	for (;;) {
		ret = dir.Read(&entry);
		if (ret != 0)
			break;
		if (entry.type == paf::DirEnt::Type_Dir)
			continue;
		paf::string name(entry.name.c_str());
		paf::string prefix = titleId + "_";
		if (prefix.size() + 1 < name.size() && name.find(prefix.c_str()) != paf::string::npos) {
			outSuffix = name.substr(prefix.size(), paf::string::npos);
			break;
		}
	}
	dir.Close();
	return ret;
}

int plusDownloadIconToCache(const char *titleId, paf::string &outIconPath,
			    paf::job::JobItem *jobItem, bool *outCorrupted)
{
	paf::string iconUrl;
	paf::string titleStr(titleId != NULL ? titleId : "");
	bool corrupted = false;

	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;

	paf::string iconDir = paf::string(userDir) + '/' + "savedata_plus" + '/' + "cache" + '/' + "icon";
	sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
	ret = plusFindServerListEntry(titleId, &s_scratchEntry, &corrupted);
	if (ret < 0) {
		if (outCorrupted != NULL)
			*outCorrupted = corrupted;
		return ret;
	}

	iconUrl = s_scratchEntry.iconUrl;
	paf::string urlFileName;
	const char *lastSlash = sce_paf_strrchr(iconUrl.c_str(), '/');
	if (lastSlash != NULL) {
		urlFileName = lastSlash;
		urlFileName.erase(0, 1);
	}

	paf::string cachedSuffix;
	ret = findCachedIconSuffix(iconDir, titleStr, cachedSuffix);
	if (ret < 0 && ret != PLUS_ERR_PAF_DIR_END)
		return ret;

	outIconPath = iconDir + '/' + titleStr + "_" + cachedSuffix;
	if (cachedSuffix != urlFileName) {
		paf::http::Client::Param clientParam;
		paf::http::Client client(clientParam);
		paf::http::Transaction tx(client);
		PlusHttpJobStateCheck stateCheck(jobItem);
		ScePafMisc_A86A5D0E(&tx, iconUrl.c_str(), "GET", &stateCheck);
		tx.SendRequest(NULL, 0);
		if (jobItem->IsCanceled())
			return 0;

		paf::string contentLenStr;
		tx.GetResponseHeader("Content-Length", contentLenStr);
		SceUInt64 contentLen = (SceUInt64)sce_paf_atoi(contentLenStr.c_str());
		SceUInt64 maxSp = 0, freeSp = 0;
		ret = plusGetDeviceSpace("ux0:", &maxSp, &freeSp);
		if (ret >= 0 && freeSp < contentLen) {
			s_requiredSpace = contentLen - freeSp;
			ret = PLUS_EXEC_ERR_NO_LOCAL_SPACE;
		}
		if (ret < 0)
			return ret;

		paf::string remoteFileName;
		tx.GetFileName(remoteFileName);
		paf::string oldIconPath = outIconPath;
		outIconPath = iconDir + '/' + titleStr + "_" + remoteFileName;

		paf::common::SharedPtr<paf::File> outFile = paf::LocalFile::Open(outIconPath.c_str(), 0x203, 6, &ret);
		if (ret < 0)
			return ret;
		if (jobItem->IsCanceled()) {
			paf::LocalFile::RemoveFile(outIconPath.c_str());
			return 0;
		}
		if (outFile.get() != NULL) {
			ret = ScePafMisc_EE1CA56C(&tx, outFile, (SceUInt64)-1);
			outFile->Close();
			if (ret != 0)
				paf::LocalFile::RemoveFile(outIconPath.c_str());
			else
				paf::LocalFile::RemoveFile(oldIconPath.c_str());
		}
	}
	return ret;
}

paf::string plusGetAppShortTitleFromLsdb(const char *titleId)
{
	static const SceUInt32 kLangShortTitleKeys[20] = {
		0x11F082E9u, 0x10F08156u, 0x0FF07FC3u, 0x0EF07E30u, 0x15F08935u,
		0x14F087A2u, 0x13F0860Fu, 0x12F0847Cu, 0x19F08F81u, 0x18F08DEEu,
		0x0BEE3AE0u, 0x0CEE3C73u, 0x0DEE3E06u, 0x0EEE3F99u, 0x0FEE412Cu,
		0x10EE42BFu, 0x11EE4452u, 0x12EE45E5u, 0x13EE4778u, 0x14EE490Bu
	};
	paf::string result;
	paf::common::SharedPtr<LsdbAppInfo> info(new LsdbAppInfo());
	if (queryLsdbAppInfo(titleId, &info) < 0)
		return result;

	const char *str = "";
	if (s_systemLanguageResult >= 0) {
		if ((SceUInt32)s_systemLanguage < 20) {
			LsdbValue &val = (*info)[kLangShortTitleKeys[s_systemLanguage]];
			str = (val.type == LSDB_VALUE_TEXT && val.text != NULL) ? val.text->c_str() : "";
		}
		if (str == NULL || str[0] == '\0') {
			LsdbValue &val = (*info)[0xEED70EC4u];
			str = (val.type == LSDB_VALUE_TEXT && val.text != NULL) ? val.text->c_str() : "";
		}
	} else {
		LsdbValue &val = (*info)[0xEED70EC4u];
		str = (val.type == LSDB_VALUE_TEXT && val.text != NULL) ? val.text->c_str() : "";
	}
	if (str != NULL)
		result = str;
	return result;
}

int plusLoadTelephonyUtil(void)
{
	return sceSysmoduleLoadModule(SCE_SYSMODULE_TELEPHONY_UTIL);
}

int plusUnloadTelephonyUtil(void)
{
	return sceSysmoduleUnloadModule(SCE_SYSMODULE_TELEPHONY_UTIL);
}

int plusResetTelephonyDataUsage(void)
{
	return SceTelephonyUtil_D7362313(5);
}

SceUInt64 plusGetLastRequiredSpace(void)
{
	return s_requiredSpace;
}

#ifdef PLUS_GAMEDATA_EXTRA
/* 0x81094d3c in gamedata_plugin */
int plusGetServerListEntryByIndex(SceUInt32 index, SceNpUbsSaveDataEntry *outEntry,
				  bool *outCorrupted)
{
	bool corrupted = false;
	paf::string path;
	int err = plusGetServerListFilePath(path);
	paf::common::SharedPtr<paf::File> file;

	if (err >= 0) {
		file = paf::LocalFile::Open(path.c_str(), 1, 0x200, &err);
		if (err >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			int r = file->Read(&hdr, sizeof(hdr));
			if (r < 0) {
				corrupted = true;
				err = r;
			} else if (r != (int)sizeof(hdr)) {
				err = (int)0x801048C2;
				corrupted = true;
			} else if (hdr.folderInfo.total <= index) {
				return (int)0x801048C1;
			} else {
				for (SceUInt32 i = 0; i < hdr.folderInfo.total; ++i) {
					sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
					int er = file->Read(&s_scratchEntry, sizeof(s_scratchEntry));
					if (er < 0) {
						corrupted = true;
						err = er;
						break;
					}
					if (er != (int)sizeof(s_scratchEntry)) {
						err = (int)0x801048C2;
						corrupted = true;
						break;
					}
					if (i == index) {
						sce_paf_memcpy(outEntry, &s_scratchEntry,
							       sizeof(s_scratchEntry));
						break;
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

/* 0x81094fc8 in gamedata_plugin */
int plusGetServerStorageUsage(SceUInt64 *outQuota, SceUInt64 *outUsed, bool *outCorrupted)
{
	bool corrupted = false;
	paf::string path;
	int err = plusGetServerListFilePath(path);
	paf::common::SharedPtr<paf::File> file;

	if (err >= 0) {
		file = paf::LocalFile::Open(path.c_str(), 1, 0x200, &err);
		if (err < 0) {
			corrupted = true;
		} else {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			int r = file->Read(&hdr, sizeof(hdr));
			if (r < 0) {
				corrupted = true;
				err = r;
			} else if (r != (int)sizeof(hdr)) {
				err = (int)0x801048C2;
				corrupted = true;
			} else {
				*outQuota = hdr.storageInfo.quotaSize;
				*outUsed = hdr.storageInfo.totalSize;
			}
		}
		if (file.get() != NULL)
			file->Close();
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

/* 0x8109bd78 in gamedata_plugin */
int plusDeleteSaveDataEntry(const char *entryName, bool *outCorrupted)
{
	bool corrupted = false;
	SceUInt32 seq = 0;
	int ret = sceNpUbsCreateRequest(&s_npId, 37, NULL);

	if (ret >= 0) {
		s_ubsReqId = ret;
		sce_paf_memset(&s_scratchEntry, 0, sizeof(s_scratchEntry));
		sce_paf_memset(&s_scratchStorage, 0, sizeof(s_scratchStorage));
		sce_paf_memset(&s_scratchFolder, 0, sizeof(s_scratchFolder));

		paf::string listPath;
		bool hdrCorrupted = false;
		int hdrRet = plusGetServerListFilePath(listPath);
		if (hdrRet >= 0) {
			PlusServerListHeader hdr;
			sce_paf_memset(&hdr, 0, sizeof(hdr));
			hdrRet = readServerHeaderFromPath(listPath, &hdr, &hdrCorrupted);
			if (hdrRet >= 0)
				seq = hdr.folderInfo.seq;
		}
		const SceUInt32 *seqPtr = (hdrRet >= 0) ? &seq : NULL;
		ret = sceNpUbsDeleteSaveData(s_ubsReqId, s_npTicketBuf, s_npTicketSize,
					     NP_UBS_FOLDER_PSP2, seqPtr, entryName,
					     &s_scratchStorage, &s_scratchFolder, 0);
		paf::string nameStr;
		nameStr.assign(entryName, (entryName != NULL) ? sce_paf_strlen(entryName) : 0);
		if (ret == 0) {
			removeServerListEntry(&s_scratchStorage, &s_scratchFolder, nameStr,
					      NULL, false);
		} else if (ret == (int)0x8055085F) {
			removeServerListEntry(&s_scratchStorage, &s_scratchFolder, nameStr,
					      &corrupted, true);
		}
	}
	if (s_ubsReqId > 0)
		sceNpUbsDeleteRequest(s_ubsReqId);
	int translated = 0;
	plusTranslateError(ret, &translated);
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return translated;
}

/* 0x8109d6d6 in gamedata_plugin */
void gamedataPlusResetSession(void)
{
	s_cancelRequested = 1;
}
#endif

int plusGetParentDirFromParamSfo(const char *mountPoint, paf::string *outParentDir, bool verifySpsfo)
{
	PlusSfoLoader loader;
	loader.sfoCtx = NULL;
	char sfoPath[64];
	sce_paf_memset(sfoPath, 0, sizeof(sfoPath));
	sce_paf_snprintf(sfoPath, sizeof(sfoPath), "%s/%s/%s", mountPoint, "sce_sys", "param.sfo");

	if (plusLoadSfoFile(sfoPath, &loader, verifySpsfo) < 0)
		return PLUS_EXEC_ERR_SFO_READ;

	const void *val = NULL;
	int ret = plusGetSfoParam(&loader, "PARENT_DIRECTORY", &val);
	if (ret >= 0) {
		if (outParentDir != NULL) {
			const char *parentStr = (const char *)val;
			*outParentDir = (parentStr != NULL) ? parentStr : "";
			const char *seps[2] = { "\\", "/" };
			for (SceUInt32 i = 0; i < 2; ++i) {
				SceSize pos;
				while ((pos = outParentDir->find(seps[i])) != paf::string::npos)
					outParentDir->erase(pos, 1);
			}
		}
	} else {
		ret = PLUS_EXEC_ERR_SFO_READ;
	}
	plusCloseSfo(&loader);
	return ret;
}

int plusRestoreLocalBackup(const char *titleId, DaProgressCallback extractCb, void *extractUserData,
			   bool *outCorrupted)
{
	bool isOffline = false;
	bool corrupted = false;
	paf::string parentDir;
	char mountPoint[16];
	DaKeySpec keySpec;
	SceUInt8 sha256[32];
	PlusCloudDataHeader cloudHeader;
	sce_paf_memset(sha256, 0, sizeof(sha256));
	sce_paf_memset(&cloudHeader, 0, sizeof(cloudHeader));
	sce_paf_memset(&keySpec, 0, sizeof(keySpec));
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));

	SceUID fd = -1;
	int ret = vshAppMgrCloudDataSetupKey((SceAppMgrCloudDataKey *)&keySpec);
	if (ret < 0) {
		if (ret == PLUS_ERR_CLOUD_NO_KEY) {
			isOffline = true;
			ret = 0;
		}
	}

	if (ret >= 0) {
		paf::string titleStr(titleId != NULL ? titleId : "");
		fd = plusLocalBackupOpenFile(titleStr);
		ret = fd;
		if (fd >= 0) {
			SceSSize rd = sceIoRead(fd, &cloudHeader, sizeof(cloudHeader));
			if (rd < 0) {
				corrupted = true;
				ret = (int)rd;
			} else if (rd != (SceSSize)sizeof(cloudHeader)) {
				corrupted = true;
				ret = PLUS_EXEC_ERR_IO_SHORT;
			} else {
				ret = vshAppMgrCloudDataVerifyHeader(&cloudHeader);
				if (ret < 0 && isOffline && ret == PLUS_ERR_CLOUD_KEY_MISMATCH) {
					ret = vshAppMgrLocalBackupVerifyOfflineHeader(&cloudHeader);
					if (ret >= 0)
						sce_paf_memcpy(keySpec.keyHint, cloudHeader.offlineKey, 16);
				}
				if (ret >= 0) {
					ret = vshAppMgrCloudDataDstCreateMount(titleId, mountPoint);
					if (ret >= 0) {
						ret = daDecryptDirectory(fd, mountPoint, sizeof(PlusCloudDataHeader),
									 &keySpec, extractCb, extractUserData, sha256);
						if (ret >= 0) {
							ret = plusGetParentDirFromParamSfo(mountPoint, &parentDir, false);
							if (ret >= 0) {
								if (parentDir.find(titleId) == paf::string::npos) {
									ret = PLUS_EXEC_ERR_PARENT_MISMATCH;
								} else {
									ret = rewriteRestoredParamSfo(mountPoint, &corrupted);
									if (ret >= 0 && sce_paf_memcmp(sha256, cloudHeader.sha256Hash, 32) != 0)
										ret = PLUS_EXEC_ERR_HASH_MISMATCH;
								}
							}
						}
					}
				}
			}
		}
	}

	if (mountPoint[0] != '\0')
		sceAppMgrUmount(mountPoint);
	if (fd != -1)
		sceIoClose(fd);
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return ret;
}
