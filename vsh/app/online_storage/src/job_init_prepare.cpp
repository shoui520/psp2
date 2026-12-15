/*
 * job_init_prepare.cpp: Job_InitPrepare (0x8100AEC0..0x8100CEB0).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <file/openurl.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <appmgr.h>
#include <kernel/libkernel.h>

#include "plus_jobs.h"
#include "plus_savedata_exec.h"
#include "plus_auto_upload.h"
#include "plus_file_copy.h"

#include <src/livespace_db/livespace_db.h>
#include <src/livespace_db/livespace_db_internal.h>
#include <src/livespace_db/lsdb_keys.h>

PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbValue, paf::allocator<LsdbValue>)

#define ONLINE_STORAGE_ERR_NO_MEM	((int)0x80108101)
#define ONLINE_STORAGE_ERR_INVALID_ARG	((int)0x80108102)
#define ONLINE_STORAGE_ERR_NO_APP	((int)0x80108103)
#define ONLINE_STORAGE_ERR_CANCELED	((int)0x80108104)
#define POSIX_ERR_ENOENT		((int)0x80010002)
#define POSIX_ERR_ENODEV		((int)0x80010013)

extern "C" {
int vshAppMgrCloudDataSrcMount(int mode, const char *titleId, char *outMountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrGetUserDirPath(int driveId, char *outPath, SceSize bufSize);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *outVal);
int sceRegMgrSetKeyInt(const char *category, const char *name, int val);
int SceNetInternal_93F2FF08(int s, int flags);
int sceNetSocket(const char *name, int domain, int type, int protocol);
int sceNetSocketClose(int s);
}

static inline const char *lsdbValueStr(const LsdbValue &val)
{
	return (val.type == LSDB_VALUE_TEXT && val.text != NULL) ? val.text->c_str() : "";
}

static inline SceInt64 lsdbValueInt(const LsdbValue &val)
{
	return (val.type == LSDB_VALUE_INTEGER) ? val.integer : 0;
}

struct SaveDataInfoBuf {
	SceUInt32 mediaType;
	SceUInt32 quotaSize;
	SceUInt32 freeSize;
	SceUInt32 usedSize;
	SceUInt32 flags;
	SceUInt32 attr;
	SceUInt32 reserved;
};

typedef paf::common::SharedPtr<LsdbAppInfo> LsdbAppInfoPtr;

/* 0x8100AEC0 */
Job_InitPrepare::Job_InitPrepare(paf::Plugin *plugin, const char *titleId, FinishCallback cb,
				 void *userData, int mode, bool checkNet)
	: paf::job::JobItem("Job_InitPrepare", NULL),
	  m_plugin(plugin),
	  m_titleId((titleId != NULL) ? titleId : ""),
	  m_userData(userData),
	  m_callback(cb),
	  m_localItem(),
	  m_serverItem(),
	  m_relatedApps(),
	  m_needRefresh(false),
	  m_checkNet(checkNet),
	  m_mode(mode)
{
	m_localItem.fileSize = 0;
	m_localItem.storageType = 0;
	m_localItem.autoUpload = false;
	m_localItem.hasLocalData = false;
	m_localItem.hasServerData = false;
	m_localItem.isGameCard = false;
	m_localItem.isDownloadable = false;
	m_localItem.isUploadable = false;
	m_serverItem.storageType = 0;
	m_serverItem.fileSize = 0;
	m_serverItem.exists = false;
}

/* 0x8100AFBA / 0x8100B146 */
Job_InitPrepare::~Job_InitPrepare()
{
}

/* 0x8100B156 */
void Job_InitPrepare::Cancel(void)
{
	plusCancelActiveTransfer();
	paf::job::JobItem::Cancel();
}

/* 0x8100B162 */
int Job_InitPrepare::CollectRelatedApps(void)
{
	paf::vector<paf::string> titleIds;
	AppInfoQClient lsdbClient;
	SceLsdb_A6D8772C(&lsdbClient);
	int ret = SceLsdb_E90B81CD(&lsdbClient);
	if (ret != 0) {
		SceLsdb_E2101B03(&lsdbClient);
		return ret;
	}

	LsdbQueryCondition filter;
	filter.key = 0x9A9B3542u;
	filter.op = 1;
	{
		LsdbValue gro0Val;
		gro0Val.type = LSDB_VALUE_TEXT;
		gro0Val.text = new paf::string("gro0:app");
		filter.values.push_back(gro0Val);
	}
	{
		LsdbValue ux0Val;
		ux0Val.type = LSDB_VALUE_TEXT;
		ux0Val.text = new paf::string("ux0:app");
		filter.values.push_back(ux0Val);
	}

	SceLsdb_76B75713(&lsdbClient, &filter, &titleIds, 0);
	if (IsCanceled()) {
		SceLsdb_E2101B03(&lsdbClient);
		return ONLINE_STORAGE_ERR_CANCELED;
	}

	LsdbAppInfoPtr info(new LsdbAppInfo());
	for (size_t i = 0; i < titleIds.size(); ++i) {
		if (SceLsdb_D239031A(&lsdbClient, &titleIds[i], &info) == 0) {
			LsdbValue &saveDirVal = (*info)[0x10954174u];
			paf::string saveDir(lsdbValueStr(saveDirVal));
			if (saveDir == m_localItem.saveDataDirName) {
				RelatedAppEntry entry;
				entry.titleId = titleIds[i];
				entry.parentId = saveDir;
				entry.titleName = plusGetAppTitleFromLsdb(titleIds[i].c_str());
				entry.mtime = 0;
				m_relatedApps.push_back(entry);
			}
		}
		if (IsCanceled()) {
			SceLsdb_E2101B03(&lsdbClient);
			return ONLINE_STORAGE_ERR_CANCELED;
		}
	}

	SceLsdb_E2101B03(&lsdbClient);
	return 0;
}

/* 0x8100B654 */
int Job_InitPrepare::CheckLocalSaveCorrupted(const char *saveDirName, int storageType,
					     bool *outCorrupted, bool *outNoDevice)
{
	*outCorrupted = false;
	*outNoDevice = false;

	int mountMode = 1;
	if (storageType != 0)
		mountMode = (storageType == 1) ? 2 : 3;

	char mountPoint[16];
	char dirBuf[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	sce_paf_memset(dirBuf, 0, sizeof(dirBuf));
	sce_paf_strncpy(dirBuf, saveDirName, 9);

	int ret = vshAppMgrCloudDataSrcMount(mountMode, dirBuf, mountPoint);
	if (ret == POSIX_ERR_ENODEV) {
		*outNoDevice = true;
		return 0;
	}
	if (ret >= 0) {
		char *buf = (char *)sce_paf_malloc(0x8000);
		if (buf != NULL) {
			ret = plusCheckSavedataSlotBroken(mountPoint, buf);
			if (ret < 0) {
				ret = 0;
				*outCorrupted = true;
			}
		} else {
			ret = ONLINE_STORAGE_ERR_NO_MEM;
		}
		sceAppMgrUmount(mountPoint);
		if (buf != NULL)
			sce_paf_free(buf);
	}
	return ret;
}

/* 0x8100B720 */
int Job_InitPrepare::FormatDateTime(const SceRtcTick *utcTick, paf::string &outStr)
{
	paf::rtc::Tick localTick = 0;
	paf::rtc::Tick utcVal = utcTick->tick;
	int ret = paf::rtc::ConvertUtcToLocalTime(&utcVal, &localTick);
	if (ret < 0)
		return ret;

	paf::rtc::DateTime dt;
	ret = paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);
	if (ret < 0)
		return ret;

	wchar_t wbuf[64];
	sce_paf_memset(wbuf, 0, sizeof(wbuf));
	paf::datetime::DateTime fmtDt(dt.year, dt.month, dt.day,
				      dt.hour, dt.minute, dt.second, dt.microsecond);
	fmtDt.Format(wbuf, 128, L"%c", false);

	paf::wstring wstr(wbuf);
	paf::string utf8;
	paf::common::Utf16ToUtf8(wstr, &utf8);
	outStr = utf8;
	return 0;
}

/* 0x8100B832 */
int Job_InitPrepare::CheckSaveDataIsFree(const char *titleId, void *lsdbRecPtr, bool *outIsFree)
{
	*outIsFree = true;
	LsdbAppInfoPtr *infoPtr = (LsdbAppInfoPtr *)lsdbRecPtr;
	LsdbValue &pathVal = (**infoPtr)[0x9A9B3542u];
	const char *appPath = lsdbValueStr(pathVal);
	if (appPath == NULL)
		return ONLINE_STORAGE_ERR_NO_APP;

	LsdbValue &attrVal = (**infoPtr)[0x19FAFFCFu];
	SceInt64 attr = lsdbValueInt(attrVal);

	char shortId[16];
	sce_paf_strncpy(shortId, titleId, 9);
	shortId[9] = '\0';

	SaveDataInfoBuf info;
	sce_paf_memset(&info, 0, sizeof(info));
	int ret = sceAppMgrGetSaveDataInfo(appPath, shortId, (int)attr, &info);
	if (ret >= 0) {
		if ((info.flags & 1) != 0)
			*outIsFree = false;
	} else if (ret == POSIX_ERR_ENODEV || ret == POSIX_ERR_ENOENT) {
		ret = 0;
	}
	return ret;
}

/* 0x8100B910 */
int Job_InitPrepare::GetLocalSaveMtime(const paf::string &path, paf::string &outDate,
				       bool *outExists)
{
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat(path.c_str(), &st) != 0) {
		*outExists = false;
		outDate = "-";
	} else {
		*outExists = true;
		SceRtcTick tick;
		tick.tick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(st.st_mtime);
		FormatDateTime(&tick, outDate);
	}
	return 0;
}

/* 0x8100B9D8 */
int Job_InitPrepare::LoadIconTexture(const paf::string &iconPath,
				     paf::intrusive_ptr<paf::graph::Surface> &outSurface)
{
	int err = 0;
	paf::OpenUrl openUrl;
	openUrl.RegisterOpenFunc(paf::LocalFile::OpenUrl);
	paf::common::SharedPtr<paf::File> file = openUrl.Open(iconPath.c_str(), 1, 0, &err);
	if (err == 0) {
		paf::graph::Surface::LoadOption loadOpt;
		paf::graph::SurfacePool *pool = (m_plugin != NULL) ? m_plugin->m_surface_pool : NULL;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			paf::graph::Surface::Load(pool, file, &loadOpt);
		outSurface = surf;
	}
	return err;
}

/* 0x8100BB70 */
int Job_InitPrepare::LoadLocalIcon(const char *titleId)
{
	paf::string iconPath;
	AppInfoQClient lsdbClient;
	SceLsdb_A6D8772C(&lsdbClient);
	if (SceLsdb_E90B81CD(&lsdbClient) == 0) {
		paf::common::SharedPtr<LsdbIcon> rec(new LsdbIcon());
		paf::string tid(titleId);
		if (SceLsdb_7AF9008C(&lsdbClient, &tid, &rec, 0) == 0)
			iconPath = rec->iconPath;
	}
	int ret = LoadIconTexture(iconPath, m_localItem.iconSurface);
	SceLsdb_E2101B03(&lsdbClient);
	return ret;
}

/* 0x8100BCEE */
int Job_InitPrepare::BuildLocalSavePath(const paf::string &saveDirName, int storageType,
					paf::string &outPath)
{
	outPath.clear();
	if (storageType != 0) {
		char userDir[32];
		sce_paf_memset(userDir, 0, sizeof(userDir));
		int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (ret < 0)
			return ret;
		paf::string base(userDir);
		paf::string mid("/savedata/");
		paf::string full = base + mid + saveDirName;
		outPath = full;
	} else {
		paf::string dev("grw0:");
		paf::string mid("savedata/");
		paf::string full = dev + mid + saveDirName;
		outPath = full;
	}
	return 0;
}

/* 0x8100C0F2 */
int Job_InitPrepare::GetStorageType(void *lsdbRecPtr, int *outStorageType)
{
	LsdbAppInfoPtr *infoPtr = (LsdbAppInfoPtr *)lsdbRecPtr;
	LsdbValue &pathVal = (**infoPtr)[0x9A9B3542u];
	const char *appPath = lsdbValueStr(pathVal);
	if (sce_paf_strncmp(appPath, "gro0:", sce_paf_strlen("gro0:")) != 0) {
		*outStorageType = 2;
	} else {
		LsdbValue &attrVal = (**infoPtr)[0x19FAFFCFu];
		SceInt64 attr = lsdbValueInt(attrVal);
		*outStorageType = ((attr & 1) != 0) ? 1 : 0;
	}
	return 0;
}

/* 0x8100C19C */
int Job_InitPrepare::QueryLsdbAppRecord(const char *titleId, void *lsdbRecPtr)
{
	AppInfoQClient *lsdbClient = new AppInfoQClient();
	if (lsdbClient == NULL)
		return ONLINE_STORAGE_ERR_NO_MEM;
	SceLsdb_A6D8772C(lsdbClient);
	int ret = SceLsdb_E90B81CD(lsdbClient);
	if (ret < 0) {
		SceLsdb_E2101B03(lsdbClient);
		delete lsdbClient;
		return ret;
	}
	paf::string tid(titleId);
	ret = SceLsdb_D239031A(lsdbClient, &tid, (LsdbAppInfoPtr *)lsdbRecPtr);
	SceLsdb_E2101B03(lsdbClient);
	delete lsdbClient;
	return ret;
}

/* 0x8100C26C */
int Job_InitPrepare::LoadLocalSaveInfo(const void *serverEntryPtr, bool hasServerData)
{
	if (serverEntryPtr == NULL)
		return ONLINE_STORAGE_ERR_INVALID_ARG;

	const SceNpUbsSaveDataEntry *serverEntry = (const SceNpUbsSaveDataEntry *)serverEntryPtr;
	LsdbAppInfoPtr info(new LsdbAppInfo());
	int ret = QueryLsdbAppRecord(m_titleId.c_str(), &info);
	if (ret < 0)
		return ret;

	int storageType = 0;
	ret = GetStorageType(&info, &storageType);
	if (ret < 0)
		return ret;

	LsdbValue &saveDirVal = (*info)[0x10954174u];
	paf::string saveDirName(lsdbValueStr(saveDirVal));
	paf::string localSavePath;
	ret = BuildLocalSavePath(saveDirName, storageType, localSavePath);
	if (ret < 0)
		return ret;

	LoadLocalIcon(m_titleId.c_str());

	bool hasLocal = false;
	paf::string localDateStr;
	ret = GetLocalSaveMtime(localSavePath, localDateStr, &hasLocal);
	if (ret < 0)
		return ret;

	SceUInt64 localSize = 0;
	if (hasLocal) {
		ret = plusCalcDirSize(localSavePath.c_str(), localSavePath.c_str(), &localSize, 0x8000);
		if (ret < 0)
			return ret;
	}

	paf::string storageLabel;
	bool isFree = false;
	if (CheckSaveDataIsFree(m_titleId.c_str(), &info, &isFree) >= 0) {
		paf::IDParam resId(isFree ? 0x18C0105Au : 0xEABB577Au);
		const wchar_t *wtxt = (m_plugin != NULL) ? m_plugin->GetString(resId) : L"";
		paf::wstring ws((wtxt != NULL) ? wtxt : L"");
		paf::common::Utf16ToUtf8(ws, &storageLabel);
	} else {
		storageLabel = "-";
	}

	paf::string serverDateStr;
	if (!hasServerData || FormatDateTime(&serverEntry->info.updated, serverDateStr) < 0)
		serverDateStr = "-";

	SceUInt8 autoUploadEnabled = 0;
	int mcState = 2;
	checkServerMcMatchByTitle(m_titleId.c_str(), &mcState, NULL);
	if (mcState == 1) {
		SceUInt8 corrupted = 0;
		if (plusSetAutoUploadAppSetting(m_titleId.c_str(), 0, &corrupted) < 0 && corrupted != 0)
			plusResetAutoUploadAppList(NULL);
		plusRemoveAutoUploadSavedataByDirName(m_titleId.c_str(), NULL);
	} else {
		SceUInt8 corrupted = 0;
		plusGetAutoUploadAppSetting(m_titleId.c_str(), &autoUploadEnabled, &corrupted);
	}

	bool localCorrupted = false;
	bool noDevice = false;
	CheckLocalSaveCorrupted(saveDirName.c_str(), storageType, &localCorrupted, &noDevice);

	m_localItem.titleId = m_titleId;
	m_localItem.saveDataDirName = saveDirName;
	m_localItem.titleName = plusGetAppTitleFromLsdb(m_titleId.c_str());
	m_localItem.shortTitle = localDateStr;
	m_localItem.subTitle = serverDateStr;
	m_localItem.detail = storageLabel;
	m_localItem.fileSize = (SceInt64)localSize;
	m_localItem.storageType = storageType;
	m_localItem.autoUpload = (autoUploadEnabled != 0);
	m_localItem.hasLocalData = hasLocal;
	m_localItem.hasServerData = localCorrupted;
	m_localItem.isGameCard = noDevice;

	int regVal = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/NP2/AUTOUPDATE", "enable", &regVal) == 0)
		m_localItem.isDownloadable = (regVal == 1);
	if (sceRegMgrGetKeyInt("/CONFIG/NP2/AUTOUPDATE", "save_data", &regVal) == 0)
		m_localItem.isUploadable = (regVal == 1);

	return 0;
}

/* 0x8100CACC */
int Job_InitPrepare::LoadServerSaveInfo(const void *serverEntryPtr)
{
	if (serverEntryPtr == NULL)
		return ONLINE_STORAGE_ERR_INVALID_ARG;

	const SceNpUbsSaveDataEntry *entry = (const SceNpUbsSaveDataEntry *)serverEntryPtr;
	int ret = FormatDateTime(&entry->info.updated, m_serverItem.detail);
	if (ret < 0)
		return ret;

	SceUInt64 parsedTick = 0;
	if (plusParseServerEntryMtime(entry, &parsedTick) == 0 && parsedTick != 0) {
		SceRtcTick tick;
		tick.tick = parsedTick;
		ret = FormatDateTime(&tick, m_serverItem.subTitle);
		if (ret < 0)
			return ret;
	}

	m_serverItem.titleName = entry->info.title;
	m_serverItem.fileSize = (SceInt64)entry->info.size;
	m_serverItem.titleId = m_titleId;

	paf::string entryName(entry->info.name);
	size_t pos = entryName.find("_");
	if (pos != paf::string::npos)
		m_serverItem.saveDataDirName = entryName.substr(0, pos);

	paf::string cachedIconPath;
	if (plusDownloadIconToCache(m_titleId.c_str(), cachedIconPath, this, NULL) == 0)
		LoadIconTexture(cachedIconPath, m_serverItem.iconSurface);

	return 0;
}

/* 0x8100CC8A */
int Job_InitPrepare::Run(void)
{
	if (m_mode >= 8 || m_mode <= 0)
		return ONLINE_STORAGE_ERR_INVALID_ARG;

	int ret = 0;
	if ((m_mode & 1) == 0) {
		plusCreateAutoUploadSavedataList(NULL);
		ret = plusInitializeServices(390, 0, 0);
		if (ret < 0) {
			m_needRefresh = true;
			plusTerminateServices(390);
			return ret;
		}
		int refRet = plusRefreshServerListCache(NULL);
		plusTerminateServices(390);
		if (IsCanceled())
			return ONLINE_STORAGE_ERR_CANCELED;
		if (refRet < 0) {
			m_needRefresh = true;
			return refRet;
		}
	}

	if (IsCanceled())
		return ONLINE_STORAGE_ERR_CANCELED;

	SceNpUbsSaveDataEntry entry;
	sceClibMemset(&entry, 0, sizeof(entry));
	bool hasEntry = false;
	ret = plusCheckServerListHasTitle(m_titleId.c_str(), &hasEntry, NULL);
	if (ret < 0)
		return ret;
	if (IsCanceled())
		return ONLINE_STORAGE_ERR_CANCELED;

	PlusServerListHeader header;
	ret = plusReadServerListHeader(&header, NULL);
	if (ret < 0)
		return ret;

	m_serverItem.storageType = (SceInt32)header.folderInfo.total;
	m_serverItem.exists = hasEntry;
	if (hasEntry) {
		ret = plusFindServerListEntry(m_titleId.c_str(), &entry, NULL);
		if (ret < 0)
			return ret;
		if ((m_mode & 2) != 0) {
			ret = LoadServerSaveInfo(&entry);
			if (ret < 0)
				return ret;
		}
	}

	if (IsCanceled())
		return ONLINE_STORAGE_ERR_CANCELED;

	if ((m_mode & 4) != 0) {
		plusInitSystemLanguage();
		ret = LoadLocalSaveInfo(&entry, hasEntry);
		if (ret < 0)
			return ret;
		if (IsCanceled())
			return ONLINE_STORAGE_ERR_CANCELED;
		ret = CollectRelatedApps();
	}

	if (IsCanceled())
		return ONLINE_STORAGE_ERR_CANCELED;

	if ((m_mode & 1) == 0) {
		int sock = sceNetSocket("SceNetCtlIcmConnect", 2, 2, 0);
		if (sock >= 0) {
			SceNetInternal_93F2FF08(sock, 0);
			sceNetSocketClose(sock);
		}
		if (ret == 0 && m_checkNet)
			ret = sceRegMgrSetKeyInt("/CONFIG/SHELL", "livearea_plus_help", 1);
	}

	return ret;
}

/* 0x8100CE7A */
void Job_InitPrepare::Finish(int result)
{
	if (m_callback != NULL) {
		m_callback(result, m_localItem, m_serverItem, m_relatedApps,
			   m_needRefresh, m_mode, m_userData);
	}
}
