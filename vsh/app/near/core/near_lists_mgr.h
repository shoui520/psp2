/*
 * Title ID list, thumbnail cache manager, NP friend/block/players-met list
 * manager, and TMDB XML metadata client shared by SceNearAutoCheckin
 * (NPXS10025) and SceNear (NPXS10000).
 * Verified from NPXS10025 W29-W31 (0x8103a836..0x8103de28) and
 * W35-W36 (0x810476a4..0x81048a1a).
 */
#ifndef VSH_APP_NEAR_LISTS_MGR_H
#define VSH_APP_NEAR_LISTS_MGR_H

#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/list>
#include <std/set>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>
#include "near_core_internal.h"

struct NearTmdbTitleInfo {
	paf::string titleId;
	paf::string name;
	paf::string iconUrl;
	paf::string fallbackName;
	int parentalLevel;
	paf::string contentId;
	paf::string npCommId;

	NearTmdbTitleInfo() : parentalLevel(0) {}
};

struct NearTmdbTitleInfoRaw {
	char titleId[0x21];
	char name[0x81];
	char iconUrl[0x100];
	char reserved[0x82];
	int parentalLevel;
	char contentId[0x41];
	char npCommId[0x20];
};

struct NearThumbnailCacheEntry {
	paf::datetime::DateTime mtime;
	char relPath[0x2A];
};


/* Title thumbnail cache manager (0x8103c354..0x8103ce8a). */
class NearTitleThumbnailCache {
public:
	static NearTitleThumbnailCache *GetInstance();
	virtual ~NearTitleThumbnailCache();
	virtual int Lock();
	virtual int Unlock();

	int Initialize(near_common::NearDbManager *dbMgr);
	int GetCacheRootDir(paf::string *outDir);
	int GetIconPath(const char *titleId, paf::string *outPath);
	int EnsureBucketDir(const paf::string &path);
	int ScanBucketDir(const char *bucketName, const bool *cancel, SceUInt32 *outCount,
			  paf::vector<NearThumbnailCacheEntry> *outEntries);
	int ScanCacheDir(const bool *cancel, SceUInt32 *outCount,
			 paf::vector<NearThumbnailCacheEntry> *outEntries);
	int RemoveIcon(const char *titleId);

	near_common::NearDbManager *m_dbMgr;
	bool m_initialized;
	SceKernelLwMutexWork m_lwMutex;
	SceUInt32 m_fileCount;

private:
	NearTitleThumbnailCache();
};

/* Title ID list and appinfo cache (0x8103a836..0x8103c354). */
class NearTitleIdList {
public:
	static NearTitleIdList *GetInstance();
	~NearTitleIdList();

	int Initialize(near_common::NearDbManager *dbMgr);
	int Finalize();
	int Refresh();
	int LoadRecentFromDb(paf::list<NearTitleMineTickEntry> *outList, int limit);
	int GetLastPlayTime(paf::string *outTime);
	bool HasTitleId(const char *titleId, bool *refreshed);
	int OpenSession(void **outSession);
	int CloseSession(void *session);
	int GetTitleInfo(void *session, const char *titleId, NearTmdbTitleInfoRaw *outInfo,
			 int mode, int *outHttpStatus, int unused);

	near_common::NearDbManager *m_dbMgr;
	NearTitleThumbnailCache *m_thumbnailCache;
	void *m_appInfoClient;
	paf::thread::RMutex *m_mutex;
	bool m_initialized;
	paf::vector<paf::string> m_recentTitles;
	paf::set<paf::string> m_installedTitles;
	SceRtcTick m_lastPlayTick;
	bool m_hasLastPlayTick;

private:
	NearTitleIdList();
};

/* NP friend/block/players-met list manager (0x8103d174..0x8103d71a). */
class NearCoreNpListManager {
public:
	static NearCoreNpListManager *GetInstance();
	~NearCoreNpListManager();

	int Initialize(const void *param);
	int Refresh();
	int GetFriendList(paf::list<paf::string> *outList);
	bool IsBlocked(const char *jid);

	bool m_initialized;
	bool m_hasFriends;
	bool m_hasBlockList;
	bool m_refreshing;
	bool m_cbRegistered;
	void *m_npBasicHandle;
	paf::thread::Mutex *m_friendMutex;
	paf::thread::Mutex *m_blockMutex;
	paf::thread::Mutex *m_playersMetMutex;
	paf::list<paf::string> m_friendList;
	paf::list<paf::string> m_blockList;
	paf::list<paf::string> m_playersMetList;

private:
	NearCoreNpListManager();
};

/* TMDB XML metadata client (vtable 0x8107A5DC, 0x8103d846..0x8103dd46). */
class NearTmdbServerApi {
public:
	virtual int Connect(NearXmlHttpRequest *http);
	virtual int Disconnect(NearXmlHttpRequest *http);
	virtual int GetTitleInfo(NearXmlHttpRequest *http, const char *titleId,
				 NearTmdbTitleInfo *outInfo);
	virtual int GetProgress(NearXmlHttpRequest *http, int *outStatus);
	virtual int Abort(NearXmlHttpRequest *http);
	virtual ~NearTmdbServerApi();
};

NearTmdbServerApi *nearGetTmdbServerApi(bool useDummy);
int nearBuildTitleIconCachePath(const char *titleId, paf::string *outPath);
void nearOnTitleDelete(const paf::string &id);
void nearOnTitleMineDelete(const paf::string &id);

#endif /* VSH_APP_NEAR_LISTS_MGR_H */
