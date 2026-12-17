#include <vsh/app/online_storage/src/np_ubs.h>
#include "host_export_view.h"

#include <string.h>
#include <kernel/iofilemgr.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <datetime/datetime.h>
#include <livespace_db/appinfo_sclient_g.h>

extern "C" {
int32_t sceAppMgrGetUserDirPath(int32_t userId, char *outPath, uint32_t bufSize);
}

extern int32_t gamedataIsAppRunning(const char *titleId);
extern int32_t gamedataValidatePspFileName(const char *titleId);
extern paf::string gamedataGetLocalizedTitle(const char *titleId);
extern int32_t gamedataGetPromoterAppList(paf::vector<paf::string> &outList);
extern int32_t gamedataCalcSavedataSize(const char *titleId, uint64_t *outSize,
					paf::datetime::DateTime *outDate,
					int32_t (*cancelCb)(void *), void *cancelArg);

/* Plus / Online Storage helpers (plus_savedata_exec.cpp, plus_auto_upload_sd.cpp) */
extern void plusCancelActiveTransfer(void);
extern "C" {
SceInt32 plusCreateAutoUploadSavedataList(SceUInt8 *outCorrupted);
SceInt32 plusSetAutoUploadAppSetting(const char *titleId, SceInt32 enabled, SceUInt8 *outCorrupted);
SceInt32 plusGetAutoUploadAppSetting(const char *titleId, SceUInt8 *outEnabled, SceUInt8 *outCorrupted);
SceInt32 plusResetAutoUploadAppList(SceUInt8 *outCorrupted);
SceInt32 plusRemoveAutoUploadSavedataByDirName(const char *dirName, SceUInt8 *outCorrupted);
}
extern int plusGetServerListEntryByIndex(SceUInt32 index, SceNpUbsSaveDataEntry *outEntry,
					 bool *outCorrupted);
extern int checkServerMcMatchByTitle(const char *titleId, int *outState, bool *outCorrupted);

static const char s_appDataCellSourceTypeName[] = "appdata_dirname_cell_source";

struct PlusCloudSlotInfo {
	char slotName[0x538];
	uint64_t updateTick;
	uint8_t extra[0x630 - 0x540];
};

typedef char PlusCloudSlotInfoSize[sizeof(PlusCloudSlotInfo) == 0x630 ? 1 : -1];

extern bool gamedataIsParentAppRunning(const char *titleId);
extern bool gamedataIsValidTitleId(const char *titleId);

namespace {

template <size_t N>
static inline __attribute__((always_inline)) uint32_t AppDataLsdbHash(const char (&str)[N])
{
	uint32_t hash = 0x811C9DC5U;
	for (size_t i = 0; i + 1 < N; ++i) {
		hash = (hash ^ static_cast<uint8_t>(str[i])) * 0x01000193U;
	}
	return hash;
}

static const char *GetLsdbString(paf::map<uint32_t, LsdbValue> *infoMap, uint32_t key)
{
	return LsdbValueText((*infoMap)[key]);
}

static int64_t GetLsdbInt(paf::map<uint32_t, LsdbValue> *infoMap, uint32_t key)
{
	LsdbValue &val = (*infoMap)[key];
	if (val.type == LSDB_VALUE_INTEGER) {
		return val.integer;
	}
	return 0;
}

class AppdataDirnameDataQuery : public paf::common::SlotJobItem {
public:
	AppdataDirnameDataQuery(const paf::string &dir, const paf::string &subDir,
				int32_t category)
		: paf::common::SlotJobItem("AppdataDirnameDataQuery", NULL),
		  m_entries(),
		  m_plusEntries(),
		  m_itemMap(),
		  m_excludedEntries(),
		  m_dir(dir),
		  m_subDir(subDir),
		  m_category(category),
		  m_result(0),
		  m_flag(false)
	{
	}

	virtual ~AppdataDirnameDataQuery() {}

	bool CheckSavedataStat(paf::string titleId,
			       paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *appInfo,
			       paf::LocalFileStat *outStat, int32_t *outLocationType)
	{
		paf::string path;
		const char *orgPath = GetLsdbString(appInfo->get(), AppDataLsdbHash("_org_path"));
		if (sce_paf_strncmp(orgPath, "gro0:", sce_paf_strlen("gro0:")) == 0) {
			int64_t attr = GetLsdbInt(appInfo->get(), AppDataLsdbHash("ATTRIBUTE"));
			if ((attr & 1) == 0) {
				*outLocationType = 0;
				path = paf::string("grw0:") + paf::string("savedata/") + titleId;
				if (paf::LocalFile::Getstat(path.c_str(), outStat) == 0) {
					return true;
				}
				return false;
			}
			*outLocationType = 1;
		} else {
			*outLocationType = 2;
		}

		path = paf::string("ux0:appmeta") + "/" + titleId;
		if (paf::LocalFile::Getstat(path.c_str(), outStat) != 0) {
			return false;
		}

		const char *saveDir = GetLsdbString(
			appInfo->get(), AppDataLsdbHash("INSTALL_DIR_SAVEDATA"));
		char userDir[32];
		if (saveDir != NULL && sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir)) == 0) {
			path = paf::string(userDir) + paf::string("/savedata/") + saveDir;
			int32_t ret = paf::LocalFile::Getstat(path.c_str(), outStat);
			if (ret == 0 || ret == static_cast<int32_t>(0x80010001U)) {
				return true;
			}
		}
		return false;
	}

	__attribute__((noinline)) bool HasLocalGameData(
		paf::string titleId,
		paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *appInfo)
	{
		paf::string path;
		paf::LocalFileStat statBuf;

		path = paf::string("ux0:appmeta") + "/" + titleId;
		if (paf::LocalFile::Getstat(path.c_str(), &statBuf) != 0) {
			return false;
		}

		const char *saveDir = GetLsdbString(
			appInfo->get(), AppDataLsdbHash("INSTALL_DIR_SAVEDATA"));
		char userDir[32];
		if (saveDir != NULL && sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir)) == 0) {
			path = paf::string(userDir) + paf::string("/savedata/") + saveDir;
			if (paf::LocalFile::Getstat(path.c_str(), &statBuf) == 0) {
				return true;
			}
		}

		uint32_t addcontHashes[8];
		addcontHashes[0] = AppDataLsdbHash("INSTALL_DIR_ADDCONT");
		addcontHashes[1] = AppDataLsdbHash("INSTALL_DIR_ADDCONT_ADD_1");
		addcontHashes[2] = AppDataLsdbHash("INSTALL_DIR_ADDCONT_ADD_2");
		addcontHashes[3] = AppDataLsdbHash("INSTALL_DIR_ADDCONT_ADD_3");
		addcontHashes[4] = AppDataLsdbHash("INSTALL_DIR_ADDCONT_ADD_4");
		addcontHashes[5] = AppDataLsdbHash("INSTALL_DIR_ADDCONT_ADD_5");
		addcontHashes[6] = AppDataLsdbHash("INSTALL_DIR_ADDCONT_ADD_6");
		addcontHashes[7] = AppDataLsdbHash("INSTALL_DIR_ADDCONT_ADD_7");
		for (int32_t i = 0; i < 8; ++i) {
			const char *acDir = GetLsdbString(appInfo->get(), addcontHashes[i]);
			if (acDir != NULL && acDir[0] != '\0') {
				path = paf::string("ux0:addcont") + "/" + paf::string(acDir);
				if (paf::LocalFile::Getstat(path.c_str(), &statBuf) == 0) {
					return true;
				}
			}
		}

		path = paf::string("ux0:patch") + "/" + titleId;
		if (paf::LocalFile::Getstat(path.c_str(), &statBuf) == 0) {
			return true;
		}
		return false;
	}

	__attribute__((noinline)) int32_t QueryAppList()
	{
		paf::vector<paf::string> titleIds;
		AppInfoSClientG client;
		if (client.Initialize() == 0) {
			LsdbQueryCondition queryParam;
			queryParam.key = AppDataLsdbHash("_org_path");
			queryParam.op = LSDB_QUERY_OP_LIKE;
			queryParam.next = NULL;
			queryParam.values.push_back(LsdbValue("gro0:app"));
			queryParam.values.push_back(LsdbValue("ux0:app"));
			client.FindTitles(&queryParam, &titleIds, 0);
		}
		if (IsCanceled()) {
			return 0;
		}

		paf::vector<paf::string> excludedTitles;
		if (g_mode == GAMEDATA_MODE_BACKUP_RESTORE && m_category == 5) {
			if (gamedataGetPromoterAppList(excludedTitles) < 0) {
				excludedTitles.clear();
			}
		}

		for (paf::vector<paf::string>::iterator it = titleIds.begin();
		     it != titleIds.end(); ++it) {
			if (IsCanceled()) {
				return 0;
			}
			if (m_category != 5) {
				m_entries.push_back(*it);
				continue;
			}

			paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
				new paf::map<uint32_t, LsdbValue>());
			if (client.GetAppInfo(&(*it), &appInfo) == 0) {
				const char *orgPath = GetLsdbString(
					appInfo.get(), AppDataLsdbHash("_org_path"));
				if (sce_paf_strncmp(orgPath, "gro0:", sce_paf_strlen("gro0:")) == 0) {
					int64_t attr = GetLsdbInt(
						appInfo.get(), AppDataLsdbHash("ATTRIBUTE"));
					if ((attr & 1) == 0) {
						for (paf::vector<paf::string>::iterator exIt =
							     excludedTitles.begin();
						     exIt != excludedTitles.end(); ++exIt) {
							if (IsCanceled()) {
								return 0;
							}
							if (sce_paf_strcmp(exIt->c_str(),
									   it->c_str()) == 0) {
								m_entries.insert(m_entries.begin(),
										 *it);
								m_excludedEntries.push_back(*it);
								break;
							}
						}
						continue;
					}
					if (IsCanceled()) {
						return 0;
					}
					if (g_mode != GAMEDATA_MODE_BACKUP_RESTORE &&
					    !HasLocalGameData(*it, &appInfo)) {
						continue;
					}
				}
			}
			m_entries.push_back(*it);
		}
		return 0;
	}

	__attribute__((noinline)) int32_t QueryDirSortedByDate()
	{
		paf::map<paf::datetime::DateTime, paf::string> sortedMap;
		paf::string fullPath;
		paf::LocalFileStat fileStat;
		paf::vector<paf::string> appTitles;
		paf::vector<paf::string> gamedataIds;

		if (m_category == 6 || m_category == 7) {
			AppInfoSClientG client;
			if (client.Initialize() == 0) {
				LsdbQueryCondition queryParam;
				queryParam.key = 0;
				queryParam.op = LSDB_QUERY_OP_EQUAL;
				queryParam.next = NULL;
				client.FindTitles(&queryParam, &appTitles, 0);

				for (size_t i = 0; i < appTitles.size(); ++i) {
					if (IsCanceled()) {
						return 0;
					}
					paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
						new paf::map<uint32_t, LsdbValue>());
					if (client.GetAppInfo(&appTitles[i], &appInfo) == 0) {
						const char *gdId = GetLsdbString(
							appInfo.get(),
							AppDataLsdbHash("GAMEDATA_ID"));
						if (gdId != NULL) {
							if (paf::string(gdId) != appTitles[i]) {
								gamedataIds.push_back(
									paf::string(gdId));
							}
						}
					}
				}
			}
		}

		paf::Dir dir;
		if (dir.Open(m_dir.c_str()) != 0) {
			dir.Close();
			return 0;
		}

		while (!IsCanceled()) {
			paf::DirEnt entry;
			if (dir.Read(&entry) != 0) {
				break;
			}
			if (entry.name == "." || entry.name == "..") {
				continue;
			}
			if (entry.type != paf::DirEnt::Type_Dir) {
				continue;
			}
			if (entry.name == "sce_sys" || entry.name == "sce_pfs") {
				continue;
			}

			if (m_category == 2 || m_category == 8) {
				if (gamedataValidatePspFileName(entry.name.c_str()) == 0) {
					continue;
				}
			} else if (m_category == 5) {
				if (!gamedataIsValidTitleId(entry.name.c_str())) {
					continue;
				}
			} else {
				if (g_mode != GAMEDATA_MODE_DEFAULT &&
				    (m_category == 1 || m_category == 7) &&
				    gamedataValidatePspFileName(entry.name.c_str()) == 1) {
					continue;
				}
			}

			fullPath = m_dir + '/' + entry.name;

			if (m_category == 6) {
				bool foundInApps = false;
				for (paf::vector<paf::string>::iterator it = appTitles.begin();
				     it != appTitles.end(); ++it) {
					if (*it == entry.name) {
						foundInApps = true;
						break;
					}
				}
				if (foundInApps) {
					continue;
				}
			}

			if (m_category == 6 || m_category == 7) {
				bool foundInGd = false;
				for (paf::vector<paf::string>::iterator it = gamedataIds.begin();
				     it != gamedataIds.end(); ++it) {
					if (*it == entry.name) {
						foundInGd = true;
						break;
					}
				}
				if (foundInGd) {
					continue;
				}
			}

			paf::LocalFile::Getstat(fullPath.c_str(), &fileStat);
			while (sortedMap.find(fileStat.st_ctime) != sortedMap.end()) {
				++fileStat.st_ctime.m_second;
			}
			sortedMap[fileStat.st_ctime] = entry.name;
		}

		dir.Close();
		if (IsCanceled() || sortedMap.begin() == sortedMap.end()) {
			return 0;
		}

		paf::map<paf::datetime::DateTime, paf::string>::iterator it = sortedMap.end();
		--it;
		for (;;) {
			m_entries.push_back(it->second);
			if (it == sortedMap.begin()) {
				break;
			}
			--it;
		}
		return 0;
	}

	__attribute__((noinline)) int32_t QueryPlusLocalSavedata()
	{
		paf::vector<paf::string> titleIds;
		AppInfoSClientG client;
		if (client.Initialize() == 0) {
			LsdbQueryCondition queryParam;
			queryParam.key = AppDataLsdbHash("_org_path");
			queryParam.op = LSDB_QUERY_OP_LIKE;
			queryParam.next = NULL;
			queryParam.values.push_back(LsdbValue("gro0:app"));
			queryParam.values.push_back(LsdbValue("ux0:app"));
			client.FindTitles(&queryParam, &titleIds, 0);
		}

		int32_t locationType = 0;
		paf::map<uint64_t, paf::string> sortedMap;

		for (paf::vector<paf::string>::iterator it = titleIds.begin();
		     it != titleIds.end(); ++it) {
			if (IsCanceled()) {
				return 0;
			}
			paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
				new paf::map<uint32_t, LsdbValue>());
			if (client.GetAppInfo(&(*it), &appInfo) == 0) {
				paf::LocalFileStat statBuf;
				(void)(*appInfo)[AppDataLsdbHash("_org_path")];
				bool hasSave = CheckSavedataStat(*it, &appInfo, &statBuf,
								 &locationType);
				uint64_t tick = 0;
				if (hasSave) {
					tick = paf::datetime::DateTime::ConvertDateTimeToRtcTick(statBuf.st_mtime);
				}
				while (sortedMap.find(tick) != sortedMap.end()) {
					++tick;
				}
				sortedMap[tick] = *it;

				AppDataMapEntry mapEntry;
				mapEntry.saveDir = GetLsdbString(
					appInfo.get(), AppDataLsdbHash("INSTALL_DIR_SAVEDATA"));
				uint64_t saveBytes = 0;
				gamedataCalcSavedataSize(it->c_str(), &saveBytes,
							 &mapEntry.saveDate, NULL, NULL);
				mapEntry.saveSize = static_cast<uint32_t>(saveBytes);
				mapEntry.locationType = static_cast<uint32_t>(locationType);
				mapEntry.title = gamedataGetLocalizedTitle(it->c_str());
				m_itemMap[*it] = mapEntry;
			}
		}

		if (IsCanceled() || sortedMap.begin() == sortedMap.end()) {
			return 0;
		}

		paf::map<uint64_t, paf::string>::iterator mapIt = sortedMap.end();
		--mapIt;
		for (;;) {
			m_entries.push_back(mapIt->second);
			if (mapIt == sortedMap.begin()) {
				break;
			}
			--mapIt;
		}

		char userDir[32];
		sce_paf_memset(userDir, 0, sizeof(userDir));
		if (sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir)) >= 0) {
			SceIoStat ioStat;
			paf::string checkFile = paf::string(userDir) +
						paf::string("/savedata_plus") +
						paf::string("/auto_upload") +
						paf::string("/up_app_list.dat");
			if (sceIoGetstat(checkFile.c_str(), &ioStat) == 0 && ioStat.st_size == 0) {
				paf::LocalFile::RemoveFile(checkFile.c_str());
			}
			checkFile = paf::string(userDir) + paf::string("/savedata_plus") +
				    paf::string("/auto_upload") +
				    paf::string("/up_savedata_list.dat");
			if (sceIoGetstat(checkFile.c_str(), &ioStat) == 0 && ioStat.st_size == 0) {
				paf::LocalFile::RemoveFile(checkFile.c_str());
			}
		}
		return 0;
	}

	__attribute__((noinline)) int32_t QueryPlusCloudSavedata()
	{
		paf::string slotStr;
		paf::map<uint64_t, paf::string> sortedMap;
		SceNpUbsSaveDataEntry cloudInfo;

		for (int32_t i = 0; i < 1000; ++i) {
			if (IsCanceled()) {
				return 0;
			}
			sce_paf_memset(&cloudInfo, 0, sizeof(cloudInfo));
			if (plusGetServerListEntryByIndex(static_cast<SceUInt32>(i), &cloudInfo, NULL) ==
			    static_cast<int32_t>(0x801048C1U)) {
				break;
			}
			slotStr = cloudInfo.info.name;
			size_t pos = slotStr.find("_");
			if (pos != paf::string::npos) {
				paf::string prefix = slotStr.substr(0, pos);
				paf::string titleId = slotStr.substr(pos + 1, paf::string::npos);
				uint64_t tick = cloudInfo.info.updated.tick;
				while (sortedMap.find(tick) != sortedMap.end()) {
					++tick;
				}
				sortedMap[tick] = titleId;
			}
		}

		if (IsCanceled() || sortedMap.begin() == sortedMap.end()) {
			return 0;
		}

		paf::map<uint64_t, paf::string>::iterator mapIt = sortedMap.end();
		--mapIt;
		for (;;) {
			m_entries.push_back(mapIt->second);
			if (mapIt == sortedMap.begin()) {
				break;
			}
			--mapIt;
		}

		if (IsCanceled()) {
			return 0;
		}

		paf::vector<paf::string> titleIds;
		AppInfoSClientG client;
		if (client.Initialize() == 0) {
			LsdbQueryCondition queryParam;
			queryParam.key = AppDataLsdbHash("_org_path");
			queryParam.op = LSDB_QUERY_OP_LIKE;
			queryParam.next = NULL;
			queryParam.values.push_back(LsdbValue("gro0:app"));
			queryParam.values.push_back(LsdbValue("ux0:app"));
			client.FindTitles(&queryParam, &titleIds, 0);
		}

		paf::LocalFileStat statBuf;
		int32_t locationType = 0;
		for (paf::vector<paf::string>::iterator it = titleIds.begin();
		     it != titleIds.end(); ++it) {
			if (IsCanceled()) {
				return 0;
			}
			paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
				new paf::map<uint32_t, LsdbValue>());
			if (client.GetAppInfo(&(*it), &appInfo) == 0) {
				AppDataMapEntry mapEntry;
				uint64_t saveBytes = 0;
				(void)(*appInfo)[AppDataLsdbHash("_org_path")];
				if (CheckSavedataStat(*it, &appInfo, &statBuf, &locationType)) {
					mapEntry.saveDir = GetLsdbString(
						appInfo.get(),
						AppDataLsdbHash("INSTALL_DIR_SAVEDATA"));
					gamedataCalcSavedataSize(it->c_str(), &saveBytes,
								 &mapEntry.saveDate, NULL, NULL);
				}
				mapEntry.saveSize = static_cast<uint32_t>(saveBytes);
				mapEntry.locationType = static_cast<uint32_t>(locationType);
				mapEntry.title = gamedataGetLocalizedTitle(it->c_str());
				m_itemMap[*it] = mapEntry;
			}
		}
		return 0;
	}

	virtual int32_t Run()
	{
		if (m_category == 3 || m_category == 5) {
			QueryAppList();
		} else if (m_category == 9) {
			paf::vector<paf::string> titleIds;
			AppInfoSClientG client;
			if (client.Initialize() == 0) {
				LsdbQueryCondition queryParam;
				queryParam.key = AppDataLsdbHash("_org_path");
				queryParam.op = LSDB_QUERY_OP_LIKE;
				queryParam.next = NULL;
				queryParam.values.push_back(LsdbValue("ux0:psm"));
				client.FindTitles(&queryParam, &titleIds, 0);
			}
			for (paf::vector<paf::string>::iterator it = titleIds.begin();
			     it != titleIds.end(); ++it) {
				if (IsCanceled()) {
					break;
				}
				m_entries.push_back(*it);
			}
		} else if (m_category == 0 || m_category == 11) {
			QueryPlusLocalSavedata();
		} else if (m_category == 13) {
			QueryPlusLocalSavedata();
			SceUInt8 created = 0;
			plusCreateAutoUploadSavedataList(&created);
			for (paf::vector<paf::string>::iterator it = m_entries.begin();
			     it != m_entries.end(); ++it) {
				if (IsCanceled()) {
					break;
				}
				int state = 2;
				checkServerMcMatchByTitle(it->c_str(), &state, NULL);
				if (state == 1) {
					SceUInt8 corrupted = 0;
					if (plusSetAutoUploadAppSetting(it->c_str(), 0, &corrupted) < 0 &&
					    corrupted != 0) {
						plusResetAutoUploadAppList(NULL);
					}
					plusRemoveAutoUploadSavedataByDirName(it->c_str(), &corrupted);
				} else {
					SceUInt8 eligible = 0;
					SceUInt8 flag = 0;
					plusGetAutoUploadAppSetting(it->c_str(), &eligible, &flag);
					if (eligible != 0) {
						m_plusEntries.push_back(*it);
					}
				}
			}
		} else if (m_category == 12) {
			m_result = QueryPlusCloudSavedata();
		} else {
			QueryDirSortedByDate();
		}
		return 0;
	}

	paf::vector<paf::string> m_entries;
	paf::vector<paf::string> m_plusEntries;
	paf::map<paf::string, AppDataMapEntry> m_itemMap;
	paf::vector<paf::string> m_excludedEntries;
	paf::string m_dir;
	paf::string m_subDir;
	int32_t m_category;
	int32_t m_result;
	bool m_flag;
};

typedef char AppdataDirnameDataQuerySize[sizeof(AppdataDirnameDataQuery) == 0x80 ? 1 : -1];

} /* anonymous namespace */

bool AppDataCellSource::IsInherit(const char *type) const
{
	if (type == s_appDataCellSourceTypeName) {
		return true;
	}
	return paf::ui::filelist::CellSource::IsInherit(type);
}

const char *AppDataCellSource::GetTypeName() const
{
	return s_appDataCellSourceTypeName;
}

const char *AppDataCellSource::TypeName()
{
	return s_appDataCellSourceTypeName;
}

void AppDataCellSource::Query(bool force)
{
	(void)force;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new AppdataDirnameDataQuery(m_dir, m_subDir, m_category));
	m_slots.Enqueue(0, paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_FAST), job);
}

AppDataCellSource::AppDataCellSource(
	paf::common::SharedPtr<AppDataVisualizerFactory> factory,
	int32_t category, const paf::string &dir, const paf::string &subDir,
	bool startQuery)
	: m_factory(factory),
	  m_dir(dir),
	  m_subDir(subDir),
	  m_dirty(false),
	  m_entries(),
	  m_pending(),
	  m_plusEntries(),
	  m_itemMap(),
	  m_excludedEntries(),
	  m_slots(),
	  m_category(category),
	  m_callback(NULL),
	  m_callbackArg(NULL)
{
	m_itemMap.clear();
	m_excludedEntries.clear();
	m_slots.SetRemovedFunction(QueryJobRemovedCallback, this);
	if (startQuery) {
		Query(false);
	}
}

paf::common::SharedPtr<AppDataVisualizerFactory> AppDataCellSource::GetFactory()
{
	return m_factory;
}

void AppDataCellSource::SetQueryCallback(QueryCallback callback, void *userData)
{
	m_callback = callback;
	m_callbackArg = userData;
}

AppDataCellSource::~AppDataCellSource()
{
	m_slots.CancelAll();
}

bool AppDataCellSource::IsDirty()
{
	return m_dirty;
}

bool AppDataCellSource::IsItemLocked(const char *titleId)
{
	bool locked = false;
	paf::map<paf::string, AppDataMapEntry>::iterator it =
		m_itemMap.find(paf::string(titleId));
	if (it != m_itemMap.end()) {
		if (gamedataIsAppRunning(it->second.saveDir.c_str()) != 0 ||
		    gamedataIsParentAppRunning(it->second.saveDir.c_str())) {
			locked = true;
		}
	}
	return locked;
}

void AppDataCellSource::Cancel()
{
	plusCancelActiveTransfer();
	m_slots.CancelAll();
}

void AppDataCellSource::Update(paf::ui::filelist::CellListAccessor &accessor)
{
	m_dirty = false;
	m_entries.clear();
	m_entries.swap(m_pending);
	uint32_t oldNum = accessor.GetNum();
	accessor.Delete(0, oldNum);
	accessor.Insert(0, m_entries.size());
}

int64_t AppDataCellSource::GetID(int32_t index)
{
	return static_cast<int64_t>(index);
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> AppDataCellSource::GetVisualizer(
	paf::ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL && param.m_index >= 0 &&
	    param.m_index < static_cast<int32_t>(m_entries.size())) {
		return m_factory->Create(param.m_parent, m_dir, m_entries[param.m_index]);
	}
	return paf::ui::filelist::CellSource::GetVisualizer(param);
}

paf::math::v4 AppDataCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL) {
		return m_factory->GetVisualSize();
	}
	return paf::ui::filelist::CellSource::GetVisualSize();
}

void AppDataCellSource::OnQueryJobRemoved(uint32_t slotIndex,
					  paf::common::SharedPtr<paf::job::JobItem> job)
{
	if (slotIndex == 0) {
		AppdataDirnameDataQuery *query =
			static_cast<AppdataDirnameDataQuery *>(job.get());
		m_pending.swap(query->m_entries);
		m_itemMap.clear();
		m_itemMap.swap(query->m_itemMap);
		m_excludedEntries.clear();
		m_excludedEntries.swap(query->m_excludedEntries);
		m_dirty = true;
		if (m_category == 13) {
			m_plusEntries.clear();
			m_plusEntries.swap(query->m_plusEntries);
		}
		if (m_callback != NULL) {
			m_callback(query->m_result, m_pending.size(), m_callbackArg);
		}
	}
}

void AppDataCellSource::QueryJobRemovedCallback(uint32_t slotIndex,
						paf::common::SharedPtr<paf::job::JobItem> job,
						void *userData)
{
	AppDataCellSource *self = static_cast<AppDataCellSource *>(userData);
	self->OnQueryJobRemoved(slotIndex, job);
}
