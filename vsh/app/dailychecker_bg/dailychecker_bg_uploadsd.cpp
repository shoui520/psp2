/*
 * dailychecker_bg_uploadsd.cpp: SceUploadSavedataVitaJob
 * (0x81022788..0x810232A4). Uploads auto-upload-enabled Vita savedata to
 * PlayStation Plus online storage.
 */
#include "dailychecker_bg.h"

#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <kernel/appmgr.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <vsh/app/common/src/console_info/console_info.h>
#include <vsh/app/common/src/lsdb_new_event/lsdb_new_event.h>
#include <vsh/app/online_storage/src/plus_auto_upload.h>
PAF_VECTOR_INLINE_DTOR(PlusSdusEntry)
#include <vsh/app/online_storage/src/plus_local_backup.h>
#include <vsh/app/online_storage/src/plus_savedata_exec.h>
#include <vsh/app/online_storage/src/directory_archive.h>

int32_t plusGetSavedataPlusDir(paf::string *outPath);
int32_t plusRebuildAllErrorLog(uint8_t *outIoError);
int buildLocalSaveDirPath(const PlusSaveAppTarget *target, paf::string &outPath);

extern "C" {
int sceKernelCheckDipsw(int bit);
int sceAppMgrGetUserDirPath(int type, char *buf, SceSize size);
int sceAppMgrUpdateSaveDataParam(const char *path);
int sceAppMgrUmount(const char *mountPoint);
int vshAppMgrIsExclusiveProcessRunning(const char *titleId);
int vshAppMgrCloudDataSrcMount(int mode, const char *titleId, char *mountPoint);
int vshAppMgrCloudDataCreateHeader(const void *keySpec, SceUInt64 size,
				   const void *hash, void *outHeader);
int vshAppMgrLocalBackupGetOfflineId(void *offlineId, SceUInt32 *checkWord);
int vshAppMgrSaveDataLocalBackupTargetGetList(void *outList);
int vshAppMgrSaveDataLocalBackupTargetRemoveItem(const char *titleId);
int vshAppMgrSaveDataNotifyBackupFinished(const char *titleId, int result);
int sceNetSocket(const char *name, int domain, int type, int protocol);
int sceNetSocketClose(int s);
int SceNetInternal_93F2FF08(int s, int flag);
int SceNetCtl_C33D7374(int code, void *info);
int SceTelephonyUtil_68D0E38D(int type, SceUInt64 *outBytes);
int SceNpManager_BF8921C8(SceInt32 *outIsMember);
}

#define RCO_ID_SAVEDATA_UPLOADED	0xA3417EFAu

#define UPLOADSD_ERROR_CANCELED		((SceInt32)0x80107340)
#define UPLOADSD_ERROR_NOT_PLUS		((SceInt32)0x80107341)
#define UPLOADSD_ERROR_DISABLED		((SceInt32)0x80107342)
#define UPLOADSD_ERROR_EMPTY_LIST	((SceInt32)0x80107343)

#define PLUS_ERROR_END_OF_LIST		((SceInt32)0x801048C1)
#define PLUS_ERROR_IO_SHORT		((SceInt32)0x801048C2)
#define PLUS_ERROR_BAD_MAGIC		((SceInt32)0x801048C5)
#define PLUS_ERROR_NO_MEMORY		((SceInt32)0x801048C9)
#define PLUS_ERROR_EXCLUSIVE		((SceInt32)0x801048CC)
#define PLUS_ERROR_NO_LOCAL_SPACE	((SceInt32)0x801048CF)
#define PLUS_ERROR_SESSION_EXPIRED	((SceInt32)0x801048D4)
#define PLUS_ERROR_QUOTA_EXCEEDED	((SceInt32)0x801048DD)
#define PLUS_ERROR_DATA_LIMIT		((SceInt32)0x801048DE)
#define PLUS_ERROR_BAD_TITLE_ID		((SceInt32)0x801048E1)

typedef char PlusSdusEntrySize[sizeof(PlusSdusEntry) == 0xA4 ? 1 : -1];

struct PlusLocalBackupTargetRaw {
	char titleId[0x3C];
	int storageType;
};

struct UploadSdBackupTarget {
	paf::string titleId;
	int storageType;
};
typedef char UploadSdBackupTargetSize[sizeof(UploadSdBackupTarget) == 0x10 ? 1 : -1];
PAF_VECTOR_NOINLINE_PUSH_BACK(UploadSdBackupTarget, paf::allocator<UploadSdBackupTarget>)

struct PlusCloudBackupHeader {
	SceUInt8 data[0x170];
};

static bool g_uploadSdSessionExpired = false;

static bool uploadSdIsValidTitleId(const paf::string &titleId)
{
	if (titleId.size() != 9U)
		return false;
	const char *s = titleId.c_str();
	for (int i = 0; i < 4; ++i) {
		if (s[i] < 'A' || s[i] > 'Z')
			return false;
	}
	for (int i = 4; i < 9; ++i) {
		if (s[i] < '0' || s[i] > '9')
			return false;
	}
	return true;
}

#define PLUS_BACKUP_MAX_SRC_BYTES	(100ULL * 1024ULL * 1024ULL)
#define PLUS_BACKUP_FREE_HEADROOM	(40ULL * 1024ULL * 1024ULL)

static inline __attribute__((always_inline)) int uploadSdRemoveBackupTargetItem(const paf::string &titleId)
{
	char buf[16];
	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_strncpy(buf, titleId.c_str(), 9);
	return vshAppMgrSaveDataLocalBackupTargetRemoveItem(buf);
}

static int uploadSdNotifyBackupFinished(const paf::string &titleId)
{
	char buf[16];
	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_strncpy(buf, titleId.c_str(), 9);
	int ret = vshAppMgrSaveDataNotifyBackupFinished(buf, 0);
	return (ret >= 0) ? 0 : ret;
}

static int uploadSdLoadTelephonyUtil(void)
{
	return sceSysmoduleLoadModule(SCE_SYSMODULE_TELEPHONY_UTIL);
}

static int uploadSdUnloadTelephonyUtil(void)
{
	return sceSysmoduleUnloadModule(SCE_SYSMODULE_TELEPHONY_UTIL);
}

static void uploadSdSetSessionExpired(void)
{
	g_uploadSdSessionExpired = true;
}

static int uploadSdUploadWithMtime(const PlusSaveAppTarget *target, SceUInt8 *outCreatedBackup,
				   paf::string *outArchivePath, SceUInt64 *outTransferSize)
{
	bool uploaded = false;
	int ret = plusUploadSaveDataEx(target, 0, 0, 0, false, &uploaded,
				       outArchivePath, outTransferSize,
				       NULL, NULL, NULL, NULL, NULL);
	if (outCreatedBackup != NULL)
		*outCreatedBackup = uploaded ? 1 : 0;
	if (ret == 0) {
		paf::string localDir;
		if (buildLocalSaveDirPath(target, localDir) == 0) {
			SceIoStat st;
			sce_paf_memset(&st, 0, sizeof(st));
			if (sceIoGetstat(localDir.c_str(), &st) == 0)
				sceIoChstat(outArchivePath->c_str(), &st, 32);
		}
	}
	return ret;
}

static int uploadSdCreateLocalBackup(const paf::string &titleId, int storageType,
				     paf::string *outTmpPath)
{
	outTmpPath->clear();
	if (!uploadSdIsValidTitleId(titleId))
		return PLUS_ERROR_BAD_TITLE_ID;

	paf::string backupDir;
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;
	backupDir = paf::string(userDir) + "/savedata_backup";
	if (!paf::LocalFile::Exists(backupDir.c_str())) {
		int r = paf::Dir::CreateRecursive(backupDir.c_str(), 6);
		if (r < 0 && r != (int)0x80010011)
			return r;
	}

	paf::string tmpName = paf::common::FormatString("%s%s%s", "_BU_", titleId.c_str(), ".TMP");
	*outTmpPath = backupDir + "/" + tmpName;

	if (storageType == 0)
		sceAppMgrUpdateSaveDataParam("grw0:/savedata");

	char titleBuf[16];
	sce_paf_memset(titleBuf, 0, sizeof(titleBuf));
	sce_paf_strncpy(titleBuf, titleId.c_str(), 9);
	if (vshAppMgrIsExclusiveProcessRunning(titleBuf) != 0)
		return PLUS_ERROR_EXCLUSIVE;

	int mountMode = (storageType == 0) ? 1 : (storageType == 1) ? 2 : (storageType == 2) ? 3 : 0;
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	ret = vshAppMgrCloudDataSrcMount(mountMode, titleBuf, mountPoint);
	if (ret < 0)
		return ret;

	SceUID fd = -1;
	void *workBuf = NULL;
	paf::string savePath;
	if (vshAppMgrIsExclusiveProcessRunning(titleBuf) != 0) {
		ret = PLUS_ERROR_EXCLUSIVE;
	} else {
		ret = plusLocalBackupGetSaveDataPath(storageType, titleId, savePath);
		if (ret >= 0) {
			SceUInt64 dirSize = 0;
			ret = plusCalcDirSize(savePath.c_str(), mountPoint, &dirSize, 0);
			if (ret >= 0) {
				workBuf = operator new(0x8000);
				if (workBuf == NULL) {
					ret = PLUS_ERROR_NO_MEMORY;
				} else {
					ret = plusCheckSavedataSlotBroken(mountPoint,
									  static_cast<char *>(workBuf));
					operator delete(workBuf);
					workBuf = NULL;
					if (ret >= 0) {
						fd = sceIoOpen(outTmpPath->c_str(),
							       SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC,
							       0606);
						if (fd < 0) {
							ret = fd;
						} else {
							SceIoStat st;
							sce_paf_memset(&st, 0, sizeof(st));
							st.st_size = (SceOff)(dirSize + sizeof(PlusCloudBackupHeader));
							ret = sceIoChstatByFd(fd, &st, 4);
							if (ret < 0) {
								if (ret == (int)0x8001001C)
									ret = PLUS_ERROR_NO_LOCAL_SPACE;
							} else {
								DaKeySpec keySpec;
								sce_paf_memset(&keySpec, 0, sizeof(keySpec));
								int keyRet = vshAppMgrCloudDataSetupKey((SceAppMgrCloudDataKey *)&keySpec);
								if (keyRet == (int)0x80800080) {
									SceUInt64 offlineId = 0;
									SceUInt32 checkWord = 0;
									if (vshAppMgrLocalBackupGetOfflineId(&offlineId, &checkWord) >= 0) {
										char idHex[17];
										sce_paf_memset(&keySpec, 0, 16);
										sce_paf_memset(idHex, 0, sizeof(idHex));
										sce_paf_snprintf(idHex, sizeof(idHex), "%016llx",
												 (unsigned long long)offlineId);
										sce_paf_memcpy(&keySpec, idHex, 16);
									}
								}
								SceUInt8 sha256[32];
								SceUInt64 bodySize = 0;
								ret = daEncryptDirectory(mountPoint, fd,
											 sizeof(PlusCloudBackupHeader),
											 &keySpec, NULL, NULL,
											 sha256, &bodySize);
								if (ret >= 0) {
									ret = sceAppMgrUmount(mountPoint);
									mountPoint[0] = '\0';
									if (ret >= 0) {
										sce_paf_memset(&st, 0, sizeof(st));
										st.st_size = (SceOff)(bodySize + sizeof(PlusCloudBackupHeader));
										ret = sceIoChstatByFd(fd, &st, 4);
										if (ret >= 0) {
											PlusCloudBackupHeader hdr;
											sce_paf_memset(&hdr, 0, sizeof(hdr));
											ret = vshAppMgrCloudDataCreateHeader(&keySpec, bodySize,
															     sha256, &hdr);
											if (ret >= 0) {
												ret = (int)sceIoLseek(fd, 0, SCE_SEEK_SET);
												if (ret >= 0) {
													SceSSize nw = sceIoWrite(fd, &hdr, sizeof(hdr));
													if (nw != (SceSSize)sizeof(hdr))
														ret = (nw < 0) ? (int)nw : PLUS_ERROR_IO_SHORT;
												}
											}
										}
									}
								}
							}
							sceIoClose(fd);
							fd = -1;
							if (ret >= 0) {
								SceIoStat srcStat;
								sce_paf_memset(&srcStat, 0, sizeof(srcStat));
								if (sceIoGetstat(savePath.c_str(), &srcStat) == 0)
									sceIoChstat(outTmpPath->c_str(), &srcStat, 32);
							}
						}
					}
				}
			}
		}
	}
	if (fd >= 0)
		sceIoClose(fd);
	if (mountPoint[0] != '\0')
		sceAppMgrUmount(mountPoint);
	if (ret < 0)
		sceIoRemove(outTmpPath->c_str());
	return ret;
}

class UploadSdBackupList {
public:
	UploadSdBackupList();
	~UploadSdBackupList() {}

	int Load();
	int MarkFinished(const paf::string &titleId);
	bool Contains(const paf::string &titleId) const;
	int GetStorageType(const paf::string &titleId) const;
	int FinalizeBackup(const paf::string &tmpPath, const paf::string &titleId, SceUInt64 size);
	int DeleteBackup(const paf::string &titleId);
	int RunPending();

private:
	paf::vector<UploadSdBackupTarget> m_targets;
};

UploadSdBackupList::UploadSdBackupList() {}

int UploadSdBackupList::Load()
{
	PlusLocalBackupTargetRaw raw[3];
	sce_paf_memset(raw, 0, sizeof(raw));
	int ret = vshAppMgrSaveDataLocalBackupTargetGetList(raw);
	if (ret < 0)
		return ret;
	for (int i = 0; i < 3; ++i) {
		paf::string titleId(raw[i].titleId);
		if (titleId.empty())
			continue;
		if (raw[i].storageType < 0 || raw[i].storageType > 2)
			continue;
		UploadSdBackupTarget item;
		item.titleId = titleId;
		item.storageType = raw[i].storageType;
		m_targets.push_back(item);
	}
	return 0;
}

int UploadSdBackupList::MarkFinished(const paf::string &titleId)
{
	for (paf::vector<UploadSdBackupTarget>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		if (it->titleId == titleId) {
			m_targets.erase(it);
			break;
		}
	}
	int ret = uploadSdRemoveBackupTargetItem(titleId);
	if (ret < 0)
		return ret;
	return uploadSdNotifyBackupFinished(titleId);
}

bool UploadSdBackupList::Contains(const paf::string &titleId) const
{
	for (size_t i = 0; i < m_targets.size(); ++i) {
		if (m_targets[i].titleId == titleId)
			return true;
	}
	return false;
}

int UploadSdBackupList::GetStorageType(const paf::string &titleId) const
{
	for (size_t i = 0; i < m_targets.size(); ++i) {
		if (m_targets[i].titleId == titleId)
			return m_targets[i].storageType;
	}
	return -1;
}

int UploadSdBackupList::FinalizeBackup(const paf::string &tmpPath, const paf::string &titleId,
				       SceUInt64 size)
{
	int storageType = GetStorageType(titleId);
	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;
	int ret = plusGetDeviceSpace("ux0:", &maxSize, &freeSize);
	if (ret < 0)
		return ret;
	bool matches = false;
	ret = plusLocalBackupCheckStatus(storageType, titleId, &matches);
	if (ret < 0)
		return ret;
	const SceUInt64 maxBackupSize = 100ULL * 1024 * 1024;
	const SceUInt64 minFreeSpace = 40ULL * 1024 * 1024;
	if (size < maxBackupSize && freeSize > minFreeSpace && !matches) {
		SceUInt32 accountId = 0;
		ret = plusLocalBackupGetAccountId(&accountId);
		if (ret < 0)
			return ret;
		SceUInt32 sizeKiB = static_cast<SceUInt32>(size >> 10);
		if ((size & 1023) != 0)
			++sizeKiB;
		ret = plusLocalBackupCommit(tmpPath, titleId, sizeKiB, accountId);
		if (ret < 0)
			return ret;
	}
	ret = MarkFinished(titleId);
	return ret < 0 ? ret : 0;
}

int UploadSdBackupList::DeleteBackup(const paf::string &titleId)
{
	return plusLocalBackupDelete(titleId);
}

int UploadSdBackupList::RunPending()
{
	int ret = Load();
	if (ret < 0)
		return ret;
	for (size_t i = 0; i < m_targets.size(); ++i) {
		paf::string titleId = m_targets[i].titleId;
		int storageType = m_targets[i].storageType;
		bool matches = false;
		if (plusLocalBackupCheckStatus(storageType, titleId, &matches) < 0)
			continue;
		if (matches) {
			uploadSdRemoveBackupTargetItem(titleId);
			continue;
		}
		SceUInt64 srcSize = 0;
		if (plusLocalBackupGetSourceSize(titleId, storageType, &srcSize) < 0)
			continue;
		if (srcSize > PLUS_BACKUP_MAX_SRC_BYTES) {
			uploadSdRemoveBackupTargetItem(titleId);
			continue;
		}
		SceUInt64 maxSize = 0;
		SceUInt64 freeSize = 0;
		if (plusGetDeviceSpace("ux0:", &maxSize, &freeSize) < 0 ||
		    (freeSize - srcSize) < PLUS_BACKUP_FREE_HEADROOM)
			continue;
		paf::string tmpPath;
		int createRet = uploadSdCreateLocalBackup(titleId, storageType, &tmpPath);
		if (createRet < 0) {
			if (createRet != PLUS_ERROR_EXCLUSIVE &&
			    createRet != PLUS_ERROR_NO_LOCAL_SPACE)
				uploadSdRemoveBackupTargetItem(titleId);
			continue;
		}
		SceUInt32 accountId = 0;
		if (plusLocalBackupGetAccountId(&accountId) >= 0) {
			SceUInt32 sizeKb = (SceUInt32)(srcSize >> 10);
			if ((srcSize & 0x3FFULL) != 0)
				++sizeKb;
			if (plusLocalBackupCommit(tmpPath, titleId, sizeKb, accountId) >= 0) {
				if (uploadSdRemoveBackupTargetItem(titleId) >= 0)
					uploadSdNotifyBackupFinished(titleId);
			}
		}
	}
	return 0;
}

struct UploadSdErrorRecord {
	char dirName[16];
	char subTitle[64];
	SceInt32 errorCode;
	paf::datetime::DateTime timestamp;
	SceUInt8 transferSize[8];
	SceUInt8 extra[0x16C - 0x54 - sizeof(paf::datetime::DateTime) - 8];
};
typedef char UploadSdErrorRecordSize[sizeof(UploadSdErrorRecord) == 0x16C ? 1 : -1];

struct UploadSdErrorLogHeader {
	char magic[4];
	SceUInt32 version;
	SceUInt32 count;
	paf::datetime::DateTime dateTime;
	SceUInt8 extra[32];
};

struct UploadSdJournalEntry {
	paf::string titleId;
	SceInt32 state;
	SceInt32 flag;
};

static int uploadSdRemoveStaleTrashDir(void)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;
	paf::string trash = paf::string(userDir) + '/' + paf::string("_") + paf::string("savedata_plus");
	if (!paf::LocalFile::Exists(trash.c_str()))
		return 0;
	ret = paf::Dir::RemoveRecursive(trash.c_str());
	return ret < 0 ? ret : 0;
}

static int uploadSdResetSavedataPlusDir(void)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;
	paf::string root = paf::string(userDir) + '/' + paf::string("savedata_plus");
	paf::string trash = paf::string(userDir) + '/' + paf::string("_") + paf::string("savedata_plus");
	if (!paf::LocalFile::Exists(root.c_str()))
		return 0;
	ret = paf::LocalFile::RenameFile(root.c_str(), trash.c_str());
	if (ret < 0)
		return ret;
	ret = paf::Dir::RemoveRecursive(trash.c_str());
	return ret < 0 ? ret : 0;
}

static int uploadSdCountEnabledApps(SceUInt8 *outCorrupted)
{
	bool corrupted = false;
	int result = 0;
	char root[256];
	char userDir[32];
	sce_paf_memset(root, 0, sizeof(root));
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int err = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (err >= 0) {
		sce_paf_strncat(root, userDir, sce_paf_strlen(userDir));
		root[sce_paf_strlen(root)] = '/';
		sce_paf_strncat(root, "savedata_plus", sce_paf_strlen("savedata_plus"));
	}
	if (err == 0) {
		paf::string path(root);
		path.append(paf::string("/auto_upload"));
		path.append(paf::string("/up_app_list.dat"));
		paf::LocalFileStat st;
		err = paf::LocalFile::Getstat(path.c_str(), &st);
		if (err >= 0) {
			paf::common::SharedPtr<paf::File> file =
				paf::LocalFile::Open(path.c_str(), 515, 6, &err);
			if (err >= 0 && file.get() != NULL) {
				PlusSdutHeader hdr;
				sce_paf_memset(&hdr, 0, sizeof(hdr));
				int n = file->Read(&hdr, sizeof(hdr));
				if (n < 0) {
					err = n;
					corrupted = true;
				} else if (n != (int)sizeof(hdr)) {
					err = PLUS_ERROR_IO_SHORT;
					corrupted = true;
				} else if (sce_paf_strncmp(hdr.magic, "SDUT", 4) != 0) {
					err = PLUS_ERROR_BAD_MAGIC;
				} else {
					int enabled = 0;
					for (SceUInt32 i = 0; i < hdr.entryCount; ++i) {
						PlusSdutEntry entry;
						sce_paf_memset(&entry, 0, sizeof(entry));
						n = file->Read(&entry, sizeof(entry));
						if (n < 0) {
							err = n;
							corrupted = true;
							break;
						}
						if (n != (int)sizeof(entry)) {
							err = PLUS_ERROR_IO_SHORT;
							corrupted = true;
							break;
						}
						if (entry.enabled != 0)
							++enabled;
					}
					if (!corrupted)
						err = enabled;
				}
				file->Close();
			} else {
				corrupted = true;
			}
		}
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted ? 1 : 0;
	result = err;
	return result;
}

static int uploadSdCollectEntries(paf::vector<PlusSdusEntry> *entries)
{
	int ret = plusCompactAutoUploadSavedataList();
	if (ret < 0)
		return ret;

	for (SceUInt32 i = 0; i < 100; ++i) {
		char dirName[16];
		sce_paf_memset(dirName, 0, sizeof(dirName));
		ret = plusListAutoUploadSavedata(i, dirName, sizeof(dirName));
		if (ret == PLUS_ERROR_END_OF_LIST)
			return 0;
		if (ret < 0)
			return ret;

		PlusSdusEntry entry;
		sce_paf_memset(&entry, 0, sizeof(entry));
		ret = plusGetAutoUploadSavedata(dirName, &entry);
		if (ret < 0)
			return ret;

		entries->push_back(entry);
	}
	return 0;
}

static int uploadSdRecordResult(const PlusSdusEntry *entry, int err, SceUInt64 size)
{
	UploadSdErrorRecord rec;
	sce_paf_memset(&rec, 0, sizeof(rec));
	sce_paf_strncpy(rec.dirName, entry->dirName, 15);
	sce_paf_strncpy(rec.subTitle, entry->subTitle, 63);
	rec.errorCode = err;
	rec.timestamp = paf::datetime::DateTime::UTC();
	sce_paf_memcpy(rec.transferSize, &size, sizeof(rec.transferSize));
	int ret = plusUpdateUpErrorLog(&rec, NULL);
	return (ret >= 0) ? 0 : ret;
}

static int uploadSdSendNotification(const paf::string &titleId)
{
	LsdbNewEventData data;
	data.appId = titleId;
	data.eventKey = "0";
	data.priority = 2;
	data.flagA = true;
	data.flagB = true;
	data.launchAppId = titleId;
	data.launchFlags = 0;
	data.launchParam = "";
	data.eventType = 256;
	dcResourceGetString(RCO_ID_SAVEDATA_UPLOADED, &data.summary);
	lsdbSendNewEvent(&data, true);
	return 0;
}

static bool uploadSdShouldDisableTitle(int err)
{
	switch (err) {
	case PLUS_ERROR_END_OF_LIST:
	case (SceInt32)0x801048CA:
	case (SceInt32)0x801048CB:
	case (SceInt32)0x801048CD:
	case (SceInt32)0x801048D0:
	case (SceInt32)0x801048D9:
	case PLUS_ERROR_QUOTA_EXCEEDED:
		return true;
	default:
		return false;
	}
}

static int uploadSdCheckTelephonyLimit(const PlusSdusEntry *entry, SceUInt64 *outSize)
{
	if (entry == NULL)
		return (SceInt32)0x801048C0;

	int ret = 0;
	int sock = sceNetSocket("SceNetCtlIcmConnect", 2, 2, 0);
	if (sock >= 0)
		SceNetInternal_93F2FF08(sock, 0);
	SceUInt32 netInfo[0x40];
	sce_paf_memset(netInfo, 0, sizeof(netInfo));
	int ctlRet = SceNetCtl_C33D7374(2, netInfo);
	if (sock >= 0)
		sceNetSocketClose(sock);

	if (ctlRet == 0 && netInfo[0] == 2) {
		char mountPoint[16];
		char titleId[16];
		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
		sce_paf_memset(titleId, 0, sizeof(titleId));
		sce_paf_strncpy(titleId, entry->titleId, 9);
		int mode = (entry->param == 0) ? 1 : (entry->param == 1) ? 2 : 3;
		ret = sceAppMgrAppDataMountById(mode, titleId,
						reinterpret_cast<ScePfsRndDriveId *>(mountPoint));
		if (ret >= 0) {
			SceUInt64 dirSize = 0;
			ret = plusCalcDirSize(mountPoint, mountPoint, &dirSize, 0);
			sceAppMgrUmount(mountPoint);
			if (ret >= 0) {
				SceUInt64 avail = 0;
				*outSize = 0;
				if (outSize != NULL) {
					SceTelephonyUtil_68D0E38D(5, outSize);
					avail = *outSize;
				}
				if (avail < dirSize)
					ret = PLUS_ERROR_DATA_LIMIT;
			}
		}
	}
	return ret;
}

static int uploadSdSeedPendingLog(const paf::vector<PlusSdusEntry> &entries)
{
	plusRebuildAllErrorLog(NULL);
	int ret = plusInitUpErrorLog(NULL);
	if (ret < 0)
		return ret;
	for (size_t i = 0; i < entries.size(); ++i) {
		UploadSdErrorRecord rec;
		sce_paf_memset(&rec, 0, sizeof(rec));
		sce_paf_strncpy(rec.dirName, entries[i].dirName, 15);
		sce_paf_strncpy(rec.subTitle, entries[i].subTitle, 63);
		rec.errorCode = 0;
		rec.timestamp = paf::datetime::DateTime(0, 0, 0, 0, 0, 0, 0);
		ret = plusAppendWorkErrorLog(&rec, NULL);
		if (ret < 0)
			return ret;
	}
	ret = plusCommitUpErrorLog(NULL);
	return (ret < 0) ? ret : 0;
}

static int uploadSdPrepareList(paf::vector<PlusSdusEntry> *entries)
{
	if (!dcIsPsPlusMember()) {
		SceInt32 flag = 0;
		if (SceNpManager_BF8921C8(&flag) == 0 && flag == 0) {
			uploadSdRemoveStaleTrashDir();
			uploadSdResetSavedataPlusDir();
		}
		return UPLOADSD_ERROR_NOT_PLUS;
	}
	if (!dcIsAutoUpdateEnabled() ||
	    !dcRegCheckIntOne("/CONFIG/NP2/AUTOUPDATE", "save_data"))
		return UPLOADSD_ERROR_DISABLED;

	entries->reserve(100);
	int ret = uploadSdCollectEntries(entries);
	if (ret < 0)
		return ret;
	if (entries->empty())
		return UPLOADSD_ERROR_EMPTY_LIST;
	return uploadSdSeedPendingLog(*entries);
}

static int uploadSdExecuteList(UploadSavedataVitaJob *job,
			       const paf::vector<PlusSdusEntry> &entries)
{
	UploadSdBackupList backupList;
	backupList.Load();

	for (size_t i = 0; i < entries.size(); ++i) {
		if (job->IsCanceled()) {
			for (size_t j = i; j < entries.size(); ++j)
				uploadSdRecordResult(&entries[j], UPLOADSD_ERROR_CANCELED, 0);
			break;
		}

		SceUInt64 size = 0;
		int err = uploadSdCheckTelephonyLimit(&entries[i], &size);
		if (err == 0) {
			SceUInt8 createdBackup = 0;
			paf::string archivePath;
			SceUInt64 transferSize = 0;
			PlusSaveAppTarget target;
			sce_paf_memset(&target, 0, sizeof(target));
			sce_paf_memcpy(target.saveDataDirName, entries[i].titleId, 16);
			sce_paf_memcpy(target.titleId, entries[i].dirName, 16);
			sce_paf_memcpy(target.extra, entries[i].subTitle, 64);
			target.storageType = (SceInt32)entries[i].param;
			err = uploadSdUploadWithMtime(&target, &createdBackup,
						      &archivePath, &transferSize);
			if (err == PLUS_ERROR_SESSION_EXPIRED) {
				uploadSdSetSessionExpired();
				plusRefreshServerListCache(NULL);
				err = uploadSdUploadWithMtime(&target, &createdBackup,
							      &archivePath, &transferSize);
			}
			if (err == PLUS_ERROR_DATA_LIMIT)
				plusGetTelephonyDataUsage(&size);
			paf::string titleIdStr(entries[i].titleId);
			if (err != 0) {
				if (backupList.Contains(titleIdStr) && createdBackup != 0)
					backupList.FinalizeBackup(archivePath, titleIdStr,
								  transferSize);
			} else {
				backupList.MarkFinished(titleIdStr);
				backupList.DeleteBackup(titleIdStr);
			}
			plusClearWorkDirectory();
		}

		uploadSdRecordResult(&entries[i], err, size);
		if (err >= 0) {
			if (sceKernelCheckDipsw(186) != 0) {
				uploadSdSendNotification(paf::string(entries[i].dirName));
			} else if (plusRemoveAutoUploadSavedataByDirName(entries[i].dirName,
									 NULL) >= 0) {
				if (uploadSdNotifyBackupFinished(paf::string(entries[i].titleId)) >= 0)
					uploadSdSendNotification(paf::string(entries[i].dirName));
			}
		} else {
			if (uploadSdShouldDisableTitle(err)) {
				if (err == PLUS_ERROR_QUOTA_EXCEEDED)
					consoleInfoAddInt(246, 1, 0);
				plusRemoveAutoUploadSavedataByDirName(entries[i].dirName, NULL);
			}
			if (err == PLUS_ERROR_QUOTA_EXCEEDED ||
			    (err == PLUS_ERROR_END_OF_LIST &&
			     (entries[i].param == 1 || entries[i].param == 2))) {
				SceUInt8 corrupted = 0;
				plusSetAutoUploadAppSetting(entries[i].dirName, 0, &corrupted);
			}
		}
	}
	return 0;
}

UploadSavedataVitaJob::UploadSavedataVitaJob()
	: DailyCheckerJobBase("SceUploadSavedataVitaJob", NULL),
	  m_mutex("SceUploadSavedataVitaMutex", 0),
	  m_servicesStarted(false),
	  m_runStarted(false)
{
}

UploadSavedataVitaJob::~UploadSavedataVitaJob()
{
}

bool UploadSavedataVitaJob::ShouldRun(void)
{
	return true;
}

bool UploadSavedataVitaJob::IsCritical(void)
{
	return false;
}

void UploadSavedataVitaJob::Cancel(void)
{
	m_mutex.Lock();
	plusCancelActiveTransfer();
	DailyCheckerJobBase::Cancel();
	m_mutex.Unlock();
}

int UploadSavedataVitaJob::Run(void)
{
	m_runStarted = true;
	paf::vector<PlusSdusEntry> entries;
	int ret = uploadSdPrepareList(&entries);
	if (ret >= 0) {
		SceUInt8 corrupted = 0;
		int count = uploadSdCountEnabledApps(&corrupted);
		if (count >= 0)
			consoleInfoWriteInt(177, count, 0);
		int loadRet = uploadSdLoadTelephonyUtil();
		if (loadRet >= 0) {
			int svcRet = plusInitializeServices(398, 0, 1);
			if (svcRet >= 0) {
				m_servicesStarted = true;
				int refRet = plusRefreshServerListCache(NULL);
				ret = (refRet >= 0) ? 0 : refRet;
			} else {
				ret = svcRet;
			}
		} else {
			ret = loadRet;
		}

		if (ret >= 0) {
			ret = uploadSdExecuteList(this, entries);
		} else {
			for (size_t i = 0; i < entries.size(); ++i)
				uploadSdRecordResult(&entries[i], ret, 0);
		}
	}
	UploadSdBackupList backupList;
	backupList.RunPending();
	return ret;
}

void UploadSavedataVitaJob::Finish(int result)
{
	(void)result;
	if (m_servicesStarted) {
		uploadSdUnloadTelephonyUtil();
		plusTerminateServices(398);
		m_servicesStarted = false;
	}
	if (!m_runStarted) {
		paf::vector<PlusSdusEntry> entries;
		if (uploadSdPrepareList(&entries) >= 0) {
			for (size_t i = 0; i < entries.size(); ++i)
				uploadSdRecordResult(&entries[i], UPLOADSD_ERROR_CANCELED, 0);
		}
	}
}
