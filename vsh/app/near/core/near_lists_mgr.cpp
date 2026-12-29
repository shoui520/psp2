/*
 * Title ID list, thumbnail cache manager, NP friend/block/players-met list
 * manager, and TMDB XML metadata client.
 * Reimplemented from NPXS10025 W29-W31 (0x8103a836..0x8103de28) and
 * W35-W36 (0x810476a4..0x81048a1a).
 */
#include "near_lists_mgr.h"

#include <common/path.h>
#include <datetime/datetime.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <libhmac.h>
#include <libhttp.h>
#include <np.h>
#include <kernel/regmgr.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#define SHELL_SKIP_LSDB_KEYS_INIT
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"
#include "../near_common/near_debug_flags.h"

extern "C" {
int sceNpCommonGetNpEnviroment(char *outEnv);
int sceNpBasicCheckCallback(void);
}

using namespace near_common;

/* Obfuscated 64-byte TMDB HMAC-SHA1 key XOR 0x7F (0x8107ba40). */
static const SceUInt8 kTmdbKeyXor7F[64] = {
	0x8a, 0xa1, 0x19, 0xad, 0x17, 0x71, 0x5a, 0x24, 0x52, 0x88, 0xe1, 0x0b, 0x87, 0xef, 0x94, 0x8c,
	0x36, 0x59, 0x50, 0x1e, 0xf4, 0xb5, 0x9d, 0xd6, 0xd3, 0xb2, 0x91, 0x2e, 0x29, 0xb1, 0xf2, 0x8d,
	0xb2, 0x8d, 0xab, 0xf3, 0x0e, 0x68, 0x43, 0xa3, 0x5a, 0xeb, 0x39, 0x24, 0xf8, 0x3f, 0x22, 0x66,
	0x03, 0x8e, 0xd1, 0xac, 0xc8, 0x96, 0x18, 0x61, 0x94, 0x29, 0xb5, 0x18, 0x2c, 0xbd, 0x99, 0xcf
};

static int computeTitleBucket(const char *titleId)
{
	int sum = 0;
	for (const char *ptr = titleId; *ptr != '\0'; ++ptr)
		sum += (unsigned char)*ptr;
	return sum % 20;
}

/* 0x810476a4 */
int nearBuildTitleIconCachePath(const char *titleId, paf::string *outPath)
{
	if (titleId == NULL || outPath == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string rootDir;
	int ret = NearTitleThumbnailCache::GetInstance()->GetCacheRootDir(&rootDir);
	if (ret != 0)
		return ret;

	char bucket[4];
	sce_paf_memset(bucket, 0, sizeof(bucket));
	sce_paf_snprintf(bucket, sizeof(bucket), "%02d", computeTitleBucket(titleId));

	*outPath = rootDir;
	*outPath += "/";
	*outPath += bucket;
	*outPath += "/";
	*outPath += titleId;
	*outPath += ".png";
	return 0;
}

/* --- NearTitleThumbnailCache (0x8103c354..0x8103ce8a) --- */

NearTitleThumbnailCache::NearTitleThumbnailCache()
	: m_dbMgr(NULL)
	, m_initialized(false)
	, m_fileCount(0)
{
	sce_paf_memset(&m_lwMutex, 0, sizeof(m_lwMutex));
}

NearTitleThumbnailCache::~NearTitleThumbnailCache()
{
	if (m_initialized)
		sceKernelDeleteLwMutex(&m_lwMutex);
}

/* 0x8103ce48 */
int NearTitleThumbnailCache::Lock()
{
	unsigned int timeout = 10000000u;
	return sceKernelLockLwMutex(&m_lwMutex, 1, &timeout);
}

/* 0x8103ce7e */
int NearTitleThumbnailCache::Unlock()
{
	return sceKernelUnlockLwMutex(&m_lwMutex, 1);
}

/* 0x8103c354 */
NearTitleThumbnailCache *NearTitleThumbnailCache::GetInstance()
{
	static NearTitleThumbnailCache s_instance;
	return &s_instance;
}

/* 0x8103c3bc */
int NearTitleThumbnailCache::GetCacheRootDir(paf::string *outDir)
{
	if (outDir == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string mountPoint;
	int ret = AppDataMount::GetInstance()->GetMountPoint(&mountPoint);
	if (ret != 0)
		return ret;

	*outDir = mountPoint;
	*outDir += "thumbnail/title";
	return 0;
}

/* 0x8103c92a */
int NearTitleThumbnailCache::EnsureBucketDir(const paf::string &path)
{
	if (path.c_str() == NULL || path.size() == 0)
		return NEAR_CORE_ERR_INVALID_ARG;

	char *buf = static_cast<char *>(sce_paf_malloc(path.size() + 1));
	if (buf == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	paf::string rootDir;
	int ret = GetCacheRootDir(&rootDir);
	if (ret == 0) {
		if (!paf::LocalFile::Exists(rootDir.c_str())) {
			const char *base = path.c_str();
			const char *slash = sce_paf_strchr(base, '/');
			while (slash != NULL) {
				SceSize len = static_cast<SceSize>(slash - base);
				sce_paf_memcpy(buf, base, len);
				buf[len] = '\0';
				if (!paf::LocalFile::Exists(buf)) {
					ret = createDirWithPowerLock(buf);
					if (ret != 0)
						break;
				}
				slash = sce_paf_strchr(slash + 1, '/');
			}
			if (slash == NULL)
				ret = createDirWithPowerLock(base);
		} else {
			ret = createDirWithPowerLock(path.c_str());
		}
	}

	sce_paf_free(buf);
	return ret;
}

/* 0x8103c4fe */
int NearTitleThumbnailCache::ScanBucketDir(const char *bucketName, const bool *cancel,
					   SceUInt32 *outCount,
					   paf::vector<NearThumbnailCacheEntry> *outEntries)
{
	if (bucketName == NULL || cancel == NULL || outCount == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string fullPath;
	paf::string bucketPath;
	paf::Dir dir;
	paf::DirEnt entry;
	paf::LocalFileStat stat;
	paf::datetime::DateTime mtime(0, 0, 0, 0, 0, 0, 0);
	paf::string rootDir;

	int ret = GetCacheRootDir(&rootDir);
	if (ret != 0)
		return ret;

	bucketPath = paf::common::path::Join(rootDir, paf::string(bucketName));
	ret = dir.Open(bucketPath.c_str());
	if (ret != 0)
		return ret;

	int err = 0;
	while (true) {
		if (*cancel) {
			err = NEAR_CORE_ERR_CANCELED;
			break;
		}
		if (dir.Read(&entry) != 0)
			break;
		if (entry.name.c_str()[0] == '.' && sce_paf_strcmp(entry.name.c_str(), ".") == 0)
			continue;
		if (entry.name.c_str()[0] == '.' && sce_paf_strcmp(entry.name.c_str(), "..") == 0)
			continue;
		if (entry.type == paf::DirEnt::Type_Dir)
			continue;

		if (outEntries != NULL) {
			fullPath = paf::common::path::Join(bucketPath, entry.name);
			if (paf::LocalFile::Getstat(fullPath.c_str(), &stat) != 0)
				continue;

			NearThumbnailCacheEntry item;
			item.mtime = stat.st_mtime;
			sce_paf_memset(item.relPath, 0, sizeof(item.relPath));
			sce_paf_snprintf(item.relPath, sizeof(item.relPath), "%s/%s",
					 bucketName, entry.name.c_str());
			outEntries->push_back(item);
		}
		++(*outCount);
	}

	dir.Close();
	return err;
}

/* 0x8103ca0c */
int NearTitleThumbnailCache::ScanCacheDir(const bool *cancel, SceUInt32 *outCount,
					  paf::vector<NearThumbnailCacheEntry> *outEntries)
{
	if (outCount == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::Dir dir;
	paf::DirEnt entry;
	paf::string rootDir;

	int ret = GetCacheRootDir(&rootDir);
	if (ret != 0)
		return ret;

	if (!paf::LocalFile::Exists(rootDir.c_str())) {
		ret = EnsureBucketDir(rootDir);
		if (ret == 0)
			*outCount = 0;
		return ret;
	}

	ret = Lock();
	if (ret != 0)
		return ret;

	int err = dir.Open(rootDir.c_str());
	if (err == 0) {
		while (true) {
			if (*cancel) {
				err = NEAR_CORE_ERR_CANCELED;
				break;
			}
			if (dir.Read(&entry) != 0)
				break;
			if (entry.name.c_str()[0] == '.' && sce_paf_strcmp(entry.name.c_str(), ".") == 0)
				continue;
			if (entry.name.c_str()[0] == '.' && sce_paf_strcmp(entry.name.c_str(), "..") == 0)
				continue;
			if (entry.type == paf::DirEnt::Type_Dir) {
				err = ScanBucketDir(entry.name.c_str(), cancel, outCount, outEntries);
				if (err != 0)
					break;
			}
		}
	}

	int unlockRet = Unlock();
	dir.Close();
	if (unlockRet != 0)
		return NEAR_CORE_ERR_FAILED;
	return err;
}

/* 0x8103cc98 */
int NearTitleThumbnailCache::Initialize(NearDbManager *dbMgr)
{
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	m_dbMgr = dbMgr;
	int ret = sceKernelCreateLwMutex(&m_lwMutex, "SceNearCoreTitleThumbnailCacheManagerMutex",
					 2, 0, NULL);
	if (ret != 0)
		return NEAR_CORE_ERR_FAILED;

	bool cancel = false;
	ret = ScanCacheDir(&cancel, &m_fileCount, NULL);
	if (ret == 0)
		m_initialized = true;
	return ret;
}

int NearTitleThumbnailCache::GetIconPath(const char *titleId, paf::string *outPath)
{
	return nearBuildTitleIconCachePath(titleId, outPath);
}

/* 0x8103cd16 */
int NearTitleThumbnailCache::RemoveIcon(const char *titleId)
{
	if (titleId == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string path;
	int ret = nearBuildTitleIconCachePath(titleId, &path);
	if (ret != 0 || !paf::LocalFile::Exists(path.c_str()))
		return 0;

	if (!m_initialized)
		return 0;
	if (sceKernelLockLwMutex(&m_lwMutex, 1, NULL) != 0)
		return NEAR_CORE_ERR_FAILED;

	if (removeFileWithPowerLock(path.c_str()) == 0 && m_fileCount > 0)
		--m_fileCount;

	sceKernelUnlockLwMutex(&m_lwMutex, 1);
	return 0;
}

/* --- NearTitleIdList (0x8103a836..0x8103c354) --- */

NearTitleIdList::NearTitleIdList()
	: m_dbMgr(NULL)
	, m_thumbnailCache(NULL)
	, m_appInfoClient(NULL)
	, m_mutex(NULL)
	, m_initialized(false)
	, m_hasLastPlayTick(false)
{
	sce_paf_memset(&m_lastPlayTick, 0, sizeof(m_lastPlayTick));
}

/* 0x8103a90e */
NearTitleIdList::~NearTitleIdList()
{
	Finalize();
}

/* 0x8103a882 */
NearTitleIdList *NearTitleIdList::GetInstance()
{
	static NearTitleIdList s_instance;
	return &s_instance;
}

/* 0x8103a8de */
int NearTitleIdList::Finalize()
{
	if (m_mutex != NULL) {
		delete m_mutex;
		m_mutex = NULL;
	}
	if (m_appInfoClient != NULL) {
		AppInfoSClientG *client = static_cast<AppInfoSClientG *>(m_appInfoClient);
		client->Terminate();
		delete client;
		m_appInfoClient = NULL;
	}
	m_initialized = false;
	return 0;
}

/* 0x8103b440 */
int NearTitleIdList::LoadRecentFromDb(paf::list<NearTitleMineTickEntry> *outList, int limit)
{
	if (outList == NULL || m_dbMgr == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = m_dbMgr->GetConnection(13);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::vector<dbutil::Value> params;
	appendUIntParam(params, limit);
	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_title_mine ORDER BY last_play_time DESC LIMIT ?;");

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
	if (ret == 0) {
		for (int i = 0; i < res.m_rowCount; ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			ret = res.OpenRecord(i, paf::string("*"), &rec);
			if (ret != 0)
				break;
			NearTitleMineTickEntry entry;
			paf::string lastPlayTime;
			ret = getRecordString(rec, "id", &entry.titleId);
			if (ret == 0)
				ret = getRecordString(rec, "last_play_time", &lastPlayTime);
			if (ret != 0)
				break;
			if (entry.titleId.empty() || entry.titleId.size() > 32 || lastPlayTime.empty())
				continue;
			ret = sceRtcParseRFC3339(&entry.lastPlayTick, lastPlayTime.c_str());
			if (ret != 0)
				break;
			outList->push_back(entry);
		}
	}
	return endDbTransaction(conn, ret);
}

/* 0x8103b6ec */
int NearTitleIdList::Initialize(NearDbManager *dbMgr)
{
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	m_dbMgr = dbMgr;
	m_thumbnailCache = NearTitleThumbnailCache::GetInstance();
	int ret = m_thumbnailCache->Initialize(dbMgr);
	if (ret != 0)
		return ret;

	m_mutex = new paf::thread::RMutex("SceNearCoreTitleIdListMutex", 0);
	if (m_mutex == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	paf::list<NearTitleMineTickEntry> recent;
	m_mutex->Lock();
	ret = LoadRecentFromDb(&recent, 100);
	if (ret == 0) {
		for (paf::list<NearTitleMineTickEntry>::iterator it = recent.begin();
		     it != recent.end(); ++it) {
			m_installedTitles.insert(it->titleId);
		}
	}
	m_mutex->Unlock();
	if (ret != 0)
		return ret;

	AppInfoSClientG *client = new AppInfoSClientG();
	if (client != NULL) {
		if (client->Initialize() == 0) {
			m_appInfoClient = client;
		} else {
			delete client;
		}
	}
	m_initialized = true;
	return 0;
}

/* 0x8103a9c0 */
static int loadCandidateTitles(AppInfoSClientG *client,
			       paf::vector<paf::string> *outTitles,
			       SceUInt32 recentMax,
			       SceUInt32 maxTotal)
{
	if (recentMax > maxTotal)
		return NEAR_CORE_ERR_INVALID_ARG;

	static const char *kCategories[] = { "gdb", NULL };
	PlaylogTitleId recentIds[5];
	SceUInt32 recentCount = 5;
	int ret = getRecentApps(&recentCount, 90, recentIds);
	if (ret != 0)
		return ret;

	for (SceUInt32 i = 0; i < recentCount; ++i)
		outTitles->push_back(paf::string(recentIds[i].id));

	paf::vector<paf::string> allIds;
	ret = client->GetTitlesByCategory(kCategories, 0, 500, &allIds);
	if (ret != 0)
		return ret;

	LsdbQueryCondition cond;
	cond.key = LSDB_KEY_CATEGORY;
	cond.op = LSDB_QUERY_OP_EQUAL;
	cond.mask = 0;
	cond.next = NULL;
	cond.values.push_back(LsdbValue("gdb"));

	paf::vector<paf::string> gdbIds;
	ret = client->FindTitles(&cond, &gdbIds, 0);
	if (ret != 0)
		return ret;

	for (SceSize i = 0; i < gdbIds.size() && allIds.size() < 500; ++i)
		allIds.push_back(gdbIds[i]);

	for (SceSize i = 0; i < allIds.size(); ++i) {
		if (outTitles->size() >= recentMax) {
			outTitles->push_back(allIds[i]);
			continue;
		}
		LsdbAppInfoPtr info(new LsdbAppInfo());
		if (info.get() == NULL)
			continue;
		if (client->GetAppInfo(&allIds[i], &info) != 0 || info.get() == NULL)
			continue;

		LsdbAppInfo::iterator catIt = info->find(LSDB_KEY_CATEGORY);
		if (catIt == info->end())
			continue;
		paf::string cat = (catIt->second.type == LSDB_VALUE_TEXT && catIt->second.text != NULL)
			? *catIt->second.text : paf::string("");

		LsdbAppInfo::iterator attrIt = info->find(LSDB_KEY_ATTRIBUTE);
		if (attrIt == info->end())
			continue;
		SceInt64 attr = (attrIt->second.type == LSDB_VALUE_INTEGER)
			? attrIt->second.integer : 0;

		bool keep = false;
		if ((attr & 0x400000) != 0) {
			keep = (cat == "gd" || cat == "gp" || cat == "gda" ||
				cat == "gdb" || cat == "gdc" || cat == "gpc" ||
				cat == "mb" || cat == "mba");
		} else if ((attr & 0x1000) == 0) {
			keep = (cat == "gdb" || cat == "gd" || cat == "gp" ||
				cat == "gdc" || cat == "gpc");
		}
		if (keep)
			outTitles->push_back(allIds[i]);
	}
	return 0;
}

/* 0x8103bbce */
int NearTitleIdList::Refresh()
{
	if (m_appInfoClient == NULL)
		return 0;
	AppInfoSClientG *client = static_cast<AppInfoSClientG *>(m_appInfoClient);
	if (!client->CheckUpdate(true))
		return 0;

	paf::vector<paf::string> candidates;
	int ret = loadCandidateTitles(client, &candidates, 100, 500);
	if (ret != 0)
		return ret;

	m_mutex->Lock();
	m_installedTitles.clear();
	paf::list<NearTitleMineTickEntry> toSync;
	for (SceSize i = 0; i < candidates.size(); ++i) {
		m_installedTitles.insert(candidates[i]);
		if (toSync.size() >= 100)
			continue;
		bool exists = false;
		for (SceSize j = 0; j < m_recentTitles.size(); ++j) {
			if (m_recentTitles[j] == candidates[i]) {
				exists = true;
				break;
			}
		}
		if (!exists) {
			NearTitleMineTickEntry entry;
			entry.titleId = candidates[i];
			entry.lastPlayTick.tick = 0;
			toSync.push_back(entry);
		}
	}

	NearTitleSyncSession session(this);
	ret = session.SyncTitleMineBatch(&toSync);
	if (ret == 0) {
		for (paf::list<NearTitleMineTickEntry>::iterator it = toSync.begin();
		     it != toSync.end(); ++it) {
			m_recentTitles.push_back(it->titleId);
		}
	}
	m_mutex->Unlock();
	return 0;
}

/* 0x8103bf74 */
int NearTitleIdList::GetLastPlayTime(paf::string *outTime)
{
	if (outTime == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	int ret = Refresh();
	if (ret != 0)
		return ret;

	if (m_hasLastPlayTick) {
		char buf[0x81];
		sce_paf_memset(buf, 0, sizeof(buf));
		sceRtcFormatRFC3339(buf, &m_lastPlayTick, 0);
		*outTime = buf;
	} else {
		outTime->clear();
	}
	return 0;
}

/* 0x8103c1a8 */
void nearOnTitleDelete(const paf::string &id)
{
	NearTitleThumbnailCache::GetInstance()->RemoveIcon(id.c_str());
}

/* 0x8103c1b8 */
void nearOnTitleMineDelete(const paf::string &id)
{
	NearTitleIdList *list = NearTitleIdList::GetInstance();
	if (list == NULL || list->m_mutex == NULL)
		return;

	list->m_mutex->Lock();
	list->m_installedTitles.erase(id);
	paf::vector<paf::string> &recent = list->m_recentTitles;
	for (SceSize i = 0; i < recent.size(); ++i) {
		if (recent[i] == id) {
			for (SceSize j = i + 1; j < recent.size(); ++j)
				recent[j - 1] = recent[j];
			recent.pop_back();
			break;
		}
	}
	list->m_mutex->Unlock();
}

/* 0x8103c170 */
bool NearTitleIdList::HasTitleId(const char *titleId, bool *refreshed)
{
	if (titleId == NULL)
		return false;
	if (refreshed != NULL && !*refreshed) {
		if (Refresh() != 0)
			return false;
		*refreshed = true;
	}

	m_mutex->Lock();
	bool found = (m_installedTitles.find(paf::string(titleId)) != m_installedTitles.end());
	m_mutex->Unlock();
	return found;
}

/* TMDB title info fetcher operation (vtable 0x8107A63C, 0x810468b4..0x810475e8). */
class NearTitleInfoFetcher : public NearOpBase {
public:
	NearTitleInfoFetcher(NearDbManager *dbMgr, NearTitleIdList *titleIdList,
			     AppInfoSClientG *appInfoClient)
		: m_initialized(false)
		, m_dbMgr(dbMgr)
		, m_titleIdList(titleIdList)
		, m_appInfoClient(appInfoClient)
	{
		m_initialized = (m_dbMgr != NULL && m_titleIdList != NULL && m_appInfoClient != NULL);
	}

	virtual ~NearTitleInfoFetcher()
	{
		m_dbMgr = NULL;
		m_titleIdList = NULL;
		m_appInfoClient = NULL;
	}

	virtual int Cancel()
	{
		NearTmdbServerApi *api = nearGetTmdbServerApi(debugFlagsGetDummyGift());
		if (api == NULL)
			return NEAR_CORE_ERR_FAILED;

		int ret = api->Abort(&m_http);
		if (ret == 0)
			ret = NearOpBase::Cancel();
		return ret;
	}

	static void stripNewlines(paf::string *str)
	{
		paf::string::size_type pos = str->find("\n");
		while (pos != paf::string::npos) {
			str->replace(pos, 1, "");
			pos = str->find("\n");
		}
	}

	int FetchFromServer(const char *titleId, NearTmdbTitleInfoRaw *outInfo, int *outHttpStatus);
	int FetchTitleInfo(const char *titleId, NearTmdbTitleInfoRaw *outInfo,
			   int mode, int *outHttpStatus, int unused);

	bool m_initialized;
	NearDbManager *m_dbMgr;
	NearTitleIdList *m_titleIdList;
	AppInfoSClientG *m_appInfoClient;
	NearXmlHttpRequest m_http;
};

/* 0x81046a3e */
int NearTitleInfoFetcher::FetchFromServer(const char *titleId, NearTmdbTitleInfoRaw *outInfo,
					  int *outHttpStatus)
{
	if (titleId == NULL || outInfo == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearTmdbTitleInfo info;
	NearTmdbServerApi *api = nearGetTmdbServerApi(debugFlagsGetDummyGift());
	if (api == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = api->Connect(&m_http);
	if (ret == 0) {
		ret = api->GetTitleInfo(&m_http, titleId, &info);
		if (ret != 0) {
			if (ret == NEAR_CORE_ERR_HTTP_STATUS && outHttpStatus != NULL)
				api->GetProgress(&m_http, outHttpStatus);
		} else {
			sce_paf_memset(outInfo, 0, sizeof(*outInfo));
			SceSize idLen = sce_paf_strlen(titleId);
			if (idLen >= sizeof(outInfo->titleId)) {
				ret = NEAR_CORE_ERR_INVALID_ARG;
			} else {
				sce_paf_memcpy(outInfo->titleId, titleId, idLen);
				if (info.name.size() != 0)
					stripNewlines(&info.name);
				if (info.name.c_str() != NULL && info.name.size() < sizeof(outInfo->name))
					sce_paf_memcpy(outInfo->name, info.name.c_str(), info.name.size());
				if (info.iconUrl.c_str() != NULL && info.iconUrl.size() < sizeof(outInfo->iconUrl))
					sce_paf_memcpy(outInfo->iconUrl, info.iconUrl.c_str(), info.iconUrl.size());
				outInfo->parentalLevel = info.parentalLevel;
				if (info.contentId.c_str() != NULL && info.contentId.size() < sizeof(outInfo->contentId))
					sce_paf_memcpy(outInfo->contentId, info.contentId.c_str(), info.contentId.size());
				if (info.npCommId.c_str() != NULL && info.npCommId.size() < sizeof(outInfo->npCommId))
					sce_paf_memcpy(outInfo->npCommId, info.npCommId.c_str(), info.npCommId.size());
			}
		}
		api->Disconnect(&m_http);
	}
	return ret;
}

/* 0x81047546 */
int NearTitleInfoFetcher::FetchTitleInfo(const char *titleId, NearTmdbTitleInfoRaw *outInfo,
					 int mode, int *outHttpStatus, int unused)
{
	(void)unused;
	if (titleId == NULL || outInfo == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (!m_initialized)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = NEAR_CORE_ERR_INVALID_ARG;
	if (mode != 2 && m_titleIdList->HasTitleId(titleId, NULL))
		ret = NEAR_CORE_ERR_FAILED;
	if (mode != 1 && ret != 0)
		ret = FetchFromServer(titleId, outInfo, outHttpStatus);
	return ret;
}

/* 0x8103bb3e */
int NearTitleIdList::OpenSession(void **outSession)
{
	if (outSession == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	NearTitleInfoFetcher *fetcher = new NearTitleInfoFetcher(
		m_dbMgr, this, static_cast<AppInfoSClientG *>(m_appInfoClient));
	*outSession = fetcher;
	return (fetcher != NULL) ? 0 : NEAR_CORE_ERR_OUT_OF_MEMORY;
}

/* 0x8103bb80 */
int NearTitleIdList::CloseSession(void *session)
{
	if (session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	delete static_cast<NearTitleInfoFetcher *>(session);
	return 0;
}

/* 0x8103bb9a */
int NearTitleIdList::GetTitleInfo(void *session, const char *titleId,
				  NearTmdbTitleInfoRaw *outInfo, int mode,
				  int *outHttpStatus, int unused)
{
	if (session == NULL || titleId == NULL || outInfo == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearTitleInfoFetcher *>(session)->FetchTitleInfo(
		titleId, outInfo, mode, outHttpStatus, unused);
}

/* --- NearCoreNpListManager (0x8103d174..0x8103d71a) --- */

NearCoreNpListManager::NearCoreNpListManager()
	: m_initialized(false)
	, m_hasFriends(false)
	, m_hasBlockList(false)
	, m_refreshing(false)
	, m_cbRegistered(false)
	, m_npBasicHandle(NULL)
	, m_friendMutex(NULL)
	, m_blockMutex(NULL)
	, m_playersMetMutex(NULL)
{
}

/* 0x8103d2b4 */
NearCoreNpListManager::~NearCoreNpListManager()
{
	if (m_friendMutex != NULL) {
		delete m_friendMutex;
		m_friendMutex = NULL;
	}
	if (m_blockMutex != NULL) {
		delete m_blockMutex;
		m_blockMutex = NULL;
	}
	if (m_playersMetMutex != NULL) {
		delete m_playersMetMutex;
		m_playersMetMutex = NULL;
	}
}

/* 0x8103d258 */
NearCoreNpListManager *NearCoreNpListManager::GetInstance()
{
	static NearCoreNpListManager s_instance;
	return &s_instance;
}

/* 0x8103d406 */
int NearCoreNpListManager::Initialize(const void *param)
{
	if (m_initialized)
		return 0;
	if (param == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	m_friendMutex = new paf::thread::Mutex("SceNearCoreFriendListMutex", 0);
	if (m_friendMutex == NULL)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	m_blockMutex = new paf::thread::Mutex("SceNearCoreBlockListMutex", 0);
	if (m_blockMutex == NULL) {
		delete m_friendMutex;
		m_friendMutex = NULL;
		return NEAR_CORE_ERR_OUT_OF_MEMORY;
	}

	m_playersMetMutex = new paf::thread::Mutex("SceNearCorePlayersMetListMutex", 0);
	if (m_playersMetMutex == NULL) {
		delete m_friendMutex;
		delete m_blockMutex;
		m_friendMutex = NULL;
		m_blockMutex = NULL;
		return NEAR_CORE_ERR_OUT_OF_MEMORY;
	}

	Refresh();
	m_cbRegistered = false;
	m_initialized = true;
	m_hasBlockList = true;
	return 0;
}

/* 0x8103d3a4 */
int NearCoreNpListManager::Refresh()
{
	int ret = sceNpBasicCheckCallback();
	if (ret != 0)
		return ret;
	if (m_friendList.size() != 0 || m_blockList.size() != 0) {
		m_hasBlockList = true;
		m_hasFriends = true;
		m_cbRegistered = true;
	}
	return 0;
}

/* 0x8103d4e6 */
int NearCoreNpListManager::GetFriendList(paf::list<paf::string> *outList)
{
	if (outList == NULL)
		return 0;
	outList->clear();
	if (!m_hasFriends)
		Refresh();

	m_friendMutex->Lock();
	for (paf::list<paf::string>::iterator it = m_friendList.begin();
	     it != m_friendList.end(); ++it) {
		outList->push_back(*it);
	}
	m_friendMutex->Unlock();
	return 0;
}

/* 0x8103d5c8 */
bool NearCoreNpListManager::IsBlocked(const char *jid)
{
	if (jid == NULL)
		return false;
	if (!m_hasBlockList && Refresh() != 0)
		return false;

	bool found = false;
	m_blockMutex->Lock();
	for (paf::list<paf::string>::iterator it = m_blockList.begin();
	     it != m_blockList.end(); ++it) {
		if (sce_paf_strcmp(it->c_str(), jid) == 0) {
			found = true;
			break;
		}
	}
	m_blockMutex->Unlock();
	return found;
}

/* --- TMDB XML SAX handler (0x81047a58..0x81048146) --- */
class NearTmdbSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearTmdbSaxHandler() : m_systemLang(0), m_state(0)
	{
		sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &m_systemLang);
	}

	virtual ~NearTmdbSaxHandler() {}

	virtual int startDocument(void *userData)
	{
		(void)userData;
		m_state = 1;
		return 0;
	}

	virtual int endDocument(void *userData)
	{
		(void)userData;
		if (m_state != 1)
			return -1;
		m_state = 0;
		return 0;
	}

	virtual int startElement(void *userData, const char *name, int nameLen,
				 const bXCe::AttributeList *attrs)
	{
		(void)userData;
		paf::string elem(name, nameLen);
		if (m_state == 1) {
			if (sce_paf_strcmp(elem.c_str(), "title-info") != 0)
				return -1;
			m_state = 2;
			return 0;
		}
		if (m_state == 2) {
			m_currentTag = elem;
			m_currentLang = -1;
			m_currentText.clear();
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr =
					reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k(attr->getName(), attr->getNameLength());
				paf::string v(attr->getValue(), attr->getValueLength());
				if (sce_paf_strcmp(k.c_str(), "lang") == 0)
					m_currentLang = sce_paf_atoi(v.c_str());
			}
			m_state = 3;
			return 0;
		}
		return -1;
	}

	virtual int characters(void *userData, const char *chars, int len)
	{
		(void)userData;
		if (m_state != 3)
			return -1;
		m_currentText.append(chars, len);
		return 0;
	}

	virtual int endElement(void *userData, const char *name, int nameLen)
	{
		NearTmdbTitleInfo *info = static_cast<NearTmdbTitleInfo *>(userData);
		paf::string elem(name, nameLen);
		if (m_state == 2 && sce_paf_strcmp(elem.c_str(), "title-info") == 0) {
			m_state = 1;
			return 0;
		}
		if (m_state == 3 && sce_paf_strcmp(m_currentTag.c_str(), elem.c_str()) == 0 && info != NULL) {
			if (sce_paf_strcmp(elem.c_str(), "name") == 0) {
				if (m_currentLang == m_systemLang || info->name.empty())
					info->name = m_currentText;
			} else if (sce_paf_strcmp(elem.c_str(), "icon") == 0) {
				info->iconUrl = m_currentText;
			} else if (sce_paf_strcmp(elem.c_str(), "publisher") == 0) {
				/* Ignored in Sony's TMDB SAX handler (0x81047xxx). */
			} else if (sce_paf_strcmp(elem.c_str(), "parental-level") == 0) {
				info->parentalLevel = sce_paf_atoi(m_currentText.c_str());
			} else if (sce_paf_strcmp(elem.c_str(), "content-id") == 0) {
				info->contentId = m_currentText;
			} else if (sce_paf_strcmp(elem.c_str(), "np-communication-id") == 0) {
				info->npCommId = m_currentText;
			}
			m_currentText.clear();
			m_currentTag.clear();
			m_state = 2;
			return 0;
		}
		return -1;
	}

	int m_systemLang;
	int m_state;
	paf::string m_currentTag;
	int m_currentLang;
	paf::string m_currentText;
};

/* --- NearTmdbServerApi (0x8103d846..0x8103dd46) --- */

/* 0x8103d906 */
int NearTmdbServerApi::Connect(NearXmlHttpRequest *http)
{
	if (http == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	int ret = http->Initialize();
	if (ret < 0)
		return ret;

	char env[32];
	sce_paf_memset(env, 0, sizeof(env));
	ret = sceNpCommonGetNpEnviroment(env);
	if (ret < 0)
		return ret;

	paf::string url("http://tmdb.");
	url += env;
	url += ".dl.playstation.net";
	ret = http->CreateConnection(url.c_str());
	if (ret != 0)
		http->Finalize();
	return ret;
}

/* 0x8103db30 */
int NearTmdbServerApi::Disconnect(NearXmlHttpRequest *http)
{
	int disconnRet = http->DeleteConnection();
	int finalRet = http->Finalize();
	return (disconnRet != 0) ? disconnRet : finalRet;
}

/* 0x8103db46 */
int NearTmdbServerApi::GetTitleInfo(NearXmlHttpRequest *http, const char *titleId,
				    NearTmdbTitleInfo *outInfo)
{
	if (titleId == NULL || outInfo == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceUInt8 key[64];
	sce_paf_memcpy(key, kTmdbKeyXor7F, sizeof(key));
	for (SceSize i = 0; i < sizeof(key); ++i)
		key[i] ^= 0x7Fu;

	char tmdbId[16];
	sce_paf_memset(tmdbId, 0, sizeof(tmdbId));
	sce_paf_snprintf(tmdbId, 13, "%9s_00", titleId);

	SceUInt8 digest[20];
	int ret = sceHmacSha1Digest(key, sizeof(key), tmdbId, sce_paf_strlen(tmdbId), digest);
	if (ret != 0)
		return ret;

	static const char kHex[] = "0123456789ABCDEF";
	char digestHex[41];
	for (int i = 0; i < 20; ++i) {
		digestHex[i * 2] = kHex[digest[i] >> 4];
		digestHex[i * 2 + 1] = kHex[digest[i] & 0xFu];
	}
	digestHex[40] = '\0';

	paf::string path = formatString("/psp2-tmdb/%s_%s/%s.xml", tmdbId, digestHex, tmdbId);
	NearTmdbSaxHandler handler;
	http->SetSaxHandler(&handler, outInfo);
	return http->SendRequest(SCE_HTTP_METHOD_GET, path.c_str(), NULL, 0, NULL, NULL, true);
}

/* 0x8103dcf2 */
int NearTmdbServerApi::GetProgress(NearXmlHttpRequest *http, int *outStatus)
{
	return http->GetStatusCode(outStatus);
}

/* 0x8103dcfe */
int NearTmdbServerApi::Abort(NearXmlHttpRequest *http)
{
	return http->Abort();
}

NearTmdbServerApi::~NearTmdbServerApi()
{
}

class NearDummyTmdbServerApi : public NearTmdbServerApi {
public:
	virtual int Connect(NearXmlHttpRequest *http)
	{
		return (http != NULL) ? 0 : NEAR_CORE_ERR_INVALID_ARG;
	}

	virtual int Disconnect(NearXmlHttpRequest *http)
	{
		(void)http;
		return 0;
	}

	static unsigned int getSystemLangTitleKeyHash()
	{
		int lang = -1;
		if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang) != 0)
			return LSDB_KEY_TITLE;
		switch (lang) {
		case 0: return 0xCF222A72u;
		case 1: return 0xD0222C05u;
		case 2: return 0xCD22274Cu;
		case 3: return 0xCE2228DFu;
		case 4: return 0xCB222426u;
		case 5: return 0xCC2225B9u;
		case 6: return 0xC9222100u;
		case 7: return 0xCA222293u;
		case 8: return 0xD722370Au;
		case 9: return 0xD822389Du;
		case 10: return 0x55253BFBu;
		case 11: return 0x54253A68u;
		case 12: return 0x57253F21u;
		case 13: return 0x56253D8Eu;
		case 14: return 0x59254247u;
		case 15: return 0x582540B4u;
		case 16: return 0x5B25456Du;
		case 17: return 0x5A2543DAu;
		case 18: return 0x4D252F63u;
		case 19: return 0x4C252DD0u;
		default: return LSDB_KEY_TITLE;
		}
	}

	/* 0x810483d2 */
	virtual int GetTitleInfo(NearXmlHttpRequest *http, const char *titleId,
				 NearTmdbTitleInfo *outInfo)
	{
		(void)http;
		if (titleId == NULL || outInfo == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;

		AppInfoSClientG *client = new AppInfoSClientG();
		if (client == NULL)
			return NEAR_CORE_ERR_OUT_OF_MEMORY;

		int ret = client->Initialize();
		if (ret != 0) {
			delete client;
			return ret;
		}

		paf::string idStr(titleId);
		LsdbAppInfoPtr appInfo(new LsdbAppInfo());
		LsdbIconPtr iconInfo(new LsdbIcon());
		if (client->GetAppInfo(&idStr, &appInfo) == 0 && appInfo.get() != NULL) {
			unsigned int key = getSystemLangTitleKeyHash();
			LsdbAppInfo::iterator it = appInfo->find(key);
			if (it == appInfo->end() && key != LSDB_KEY_TITLE)
				it = appInfo->find(LSDB_KEY_TITLE);

			paf::string titleName;
			if (it != appInfo->end() && it->second.type == LSDB_VALUE_TEXT &&
			    it->second.text != NULL) {
				titleName = *it->second.text;
			}
			NearTitleInfoFetcher::stripNewlines(&titleName);
			outInfo->titleId = titleId;
			outInfo->name = titleName;

			if (client->FindTitleIcon(&idStr, &iconInfo, false) == 0 &&
			    iconInfo.get() != NULL) {
				outInfo->iconUrl = iconInfo->iconPath;
			}
			ret = 0;
		} else {
			ret = NEAR_CORE_ERR_HTTP_STATUS;
		}

		client->Terminate();
		delete client;
		return ret;
	}

	virtual int GetProgress(NearXmlHttpRequest *http, int *outStatus)
	{
		(void)http;
		if (outStatus == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		*outStatus = 200;
		return 0;
	}

	virtual int Abort(NearXmlHttpRequest *http)
	{
		(void)http;
		return 0;
	}
};

/* 0x8103d846 */
NearTmdbServerApi *nearGetTmdbServerApi(bool useDummy)
{
	if (useDummy) {
		static NearDummyTmdbServerApi s_dummyTmdb;
		return &s_dummyTmdb;
	}
	static NearTmdbServerApi s_realTmdb;
	return &s_realTmdb;
}

/* --- C/internal factory wrappers for NearCore --- */

void *nearGetTitleIdListInstance()
{
	return NearTitleIdList::GetInstance();
}

void nearReleaseTitleIdList(void *list)
{
	if (list != NULL)
		static_cast<NearTitleIdList *>(list)->Finalize();
}

/* 0x8104de80 */
int nearInitAuxSubsystems()
{
	return 0;
}

/* 0x8104de84 */
void nearTermAuxSubsystems()
{
}
