#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <file/localfile.h>
#include <livespace_db/lsdb_keys.h>
#include <livespace_db/appinfo_sclient_g.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
}

int32_t gamedataCalcAllUsersSavedataSize(const char *titleId, uint64_t *outSize,
					 int (*cancelCb)(void *), void *userData);
int32_t gamedataCalcAddcontSize(const char *titleId, uint64_t *outSize,
				int (*cancelCb)(void *), void *userData);
int32_t gamedataGetPromoterUpdateInfo(const char *titleId, uint32_t *outStatus,
				      uint64_t *outSize);
int32_t gamedataCalcDirSize(const char *path, uint64_t *outSize,
			    int (*cancelCb)(void *), void *userData,
			    int32_t flags, uint64_t blockSize);
int32_t gamedataCalcAppSize(const char *titleId, uint64_t *outSize,
			    bool includePatch, bool includeSave,
			    int (*cancelCb)(void *), void *userData);
int32_t gamedataCalcSaveDataDirSize(const char *path, uint64_t *outSize,
				    int (*cancelCb)(void *), void *userData);
bool gamedataIsSpecialSystemApp(const paf::string &titleId);
bool gamedataIsSpecialUpdateApp(const paf::string &titleId);

static const int32_t kErrCanceled = (int32_t)0x80104806;

struct SharedDirKeyEntry {
	int32_t type;
	uint32_t keyHash;
};

static SharedDirKeyEntry s_sharedDirKeys[9] = {
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT") },
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_1") },
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_2") },
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_3") },
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_4") },
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_5") },
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_6") },
	{ 0, LsdbKeyHash("INSTALL_DIR_ADDCONT_ADD_7") },
	{ 1, LsdbKeyHash("INSTALL_DIR_SAVEDATA") },
};

static int isJobCanceledCb(void *userData)
{
	if (userData != NULL)
		return static_cast<paf::job::JobItem *>(userData)->IsCanceled();
	return 0;
}

void HostConfirmSizeJob::ResolveBaseDir(int32_t category, paf::string *outBaseDir)
{
	const char *dir = NULL;
	switch (category) {
	case 3:
	case 8:
	case 11:
	case 12:
		break;
	case 4:
	case 10:
		dir = "ux0:addcont";
		break;
	case 5:
	case 7:
		dir = "ux0:pspemu/PSP/GAME";
		break;
	case 6:
	case 9:
		dir = "ux0:pspemu/PSP/SAVEDATA";
		break;
	default:
		break;
	}
	if (outBaseDir != NULL)
		*outBaseDir = dir;
}

void HostConfirmSizeJob::MapCategory(int32_t category, int32_t *outMapped)
{
	int32_t mapped = 0;
	switch (category) {
	case 3:
		mapped = 12;
		break;
	case 4:
		mapped = 5;
		break;
	case 5:
		mapped = 6;
		break;
	case 6:
		mapped = 1;
		break;
	case 7:
		mapped = 8;
		break;
	case 9:
		mapped = 2;
		break;
	case 10:
		mapped = 9;
		break;
	case 11:
		mapped = 11;
		break;
	case 12:
		mapped = 13;
		break;
	default:
		break;
	}
	if (outMapped != NULL)
		*outMapped = mapped;
}

HostConfirmSizeJob::HostConfirmSizeJob(DoneCallback cb, int32_t category,
				       const paf::vector<paf::string> *ids,
				       void *userData)
	: paf::job::JobItem("Job_CalcSelectedAllSize", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_baseDir(),
	  m_ids(*ids),
	  m_totalSize(0)
{
	MapCategory(category, &m_mappedCategory);
	ResolveBaseDir(category, &m_baseDir);
}

HostConfirmSizeJob::~HostConfirmSizeJob()
{
}

int32_t HostConfirmSizeJob::CalcUnreferencedSharedSize(
	paf::map<paf::string, SharedDirRefCount> *sharedDirs,
	SpecialAppRef *specialSysRef, SpecialAppRef *specialUpdateRef,
	uint64_t *outSize)
{
	for (paf::map<paf::string, SharedDirRefCount>::iterator it = sharedDirs->begin();
	     it != sharedDirs->end(); ++it) {
		if (IsCanceled())
			return kErrCanceled;

		if (it->second.savedataCount == 0 || it->second.addcontCount == 0) {
			uint64_t sz = 0;
			if (it->second.savedataCount == 0) {
				int32_t ret = gamedataCalcAllUsersSavedataSize(
					it->first.c_str(), &sz, NULL, NULL);
				if (ret < 0)
					return ret;
				if (outSize != NULL)
					*outSize += sz;
			}
			if (IsCanceled())
				return kErrCanceled;

			if (it->second.addcontCount == 0) {
				paf::string addcontDir = paf::string("ux0:addcont") + "/" + it->first;
				paf::string pfsDir = addcontDir + "/sce_pfs";
				if (!paf::LocalFile::Exists(addcontDir.c_str()) ||
				    paf::LocalFile::Exists(pfsDir.c_str())) {
					gamedataCalcAddcontSize(it->first.c_str(), &sz, NULL, NULL);
					if (outSize != NULL)
						*outSize += sz;
				}
			}
		}
	}

	if (!specialSysRef->titleId.empty() && specialSysRef->count == 0) {
		if (IsCanceled())
			return kErrCanceled;
		uint32_t status = 0;
		uint64_t sz = 0;
		if (gamedataGetPromoterUpdateInfo(specialSysRef->titleId.c_str(),
						  &status, &sz) >= 0) {
			if (outSize != NULL)
				*outSize += sz;
		}
	}

	if (!specialUpdateRef->titleId.empty() && specialUpdateRef->count == 0) {
		if (IsCanceled())
			return kErrCanceled;
		uint32_t status = 0;
		uint64_t sz = 0;
		if (gamedataGetPromoterUpdateInfo(specialUpdateRef->titleId.c_str(),
						  &status, &sz) >= 0) {
			if (outSize != NULL)
				*outSize += sz;
		}
	}

	return 0;
}

int32_t HostConfirmSizeJob::SubtractRemainingAppRefs(
	paf::map<paf::string, SharedDirRefCount> *sharedDirs,
	SpecialAppRef *specialSysRef, SpecialAppRef *specialUpdateRef)
{
	LsdbAppInfoPtr infoMap(new LsdbAppInfo());
	paf::vector<paf::string> allApps;
	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret < 0)
		return ret;

	{
		LsdbQueryCondition query;
		query.key = 0x9A9B3542u;
		query.op = LSDB_QUERY_OP_LIKE;
		query.mask = 0;
		query.next = NULL;
		query.values.push_back(LsdbValue(paf::string("gro0:app")));
		query.values.push_back(LsdbValue(paf::string("ux0:app")));
		ret = client.FindTitles(&query, &allApps, 0);
		if (ret < 0)
			return ret;
	}

	for (paf::vector<paf::string>::iterator it = allApps.begin(); it != allApps.end(); ++it) {
		if (IsCanceled())
			return kErrCanceled;

		if (client.GetAppInfo(&(*it), &infoMap) < 0)
			continue;

		LsdbValue &pathVal = (*infoMap)[0x9A9B3542u];
		const char *appPath = (pathVal.type == LSDB_VALUE_TEXT && pathVal.text != NULL)
			? pathVal.text->c_str() : "";
		if (sce_paf_strncmp(appPath, "gro0:", sce_paf_strlen("gro0:")) == 0) {
			LsdbValue &attrVal = (*infoMap)[0x19FAFFCFu];
			int64_t attr = (attrVal.type == LSDB_VALUE_INTEGER) ? attrVal.integer : 0;
			if ((attr & 1) == 0)
				continue;
		}

		if (IsCanceled())
			return kErrCanceled;

		if (gamedataIsSpecialSystemApp(*it) && !specialSysRef->titleId.empty())
			specialSysRef->count--;
		if (gamedataIsSpecialUpdateApp(*it) && !specialUpdateRef->titleId.empty())
			specialUpdateRef->count--;

		for (uint32_t i = 0; i < 9; ++i) {
			if (IsCanceled())
				return kErrCanceled;

			LsdbValue &dirVal = (*infoMap)[s_sharedDirKeys[i].keyHash];
			const char *dirName = (dirVal.type == LSDB_VALUE_TEXT && dirVal.text != NULL)
				? dirVal.text->c_str() : "";
			if (dirName != NULL && *dirName != '\0') {
				paf::map<paf::string, SharedDirRefCount>::iterator found =
					sharedDirs->find(paf::string(dirName));
				if (found != sharedDirs->end()) {
					if (s_sharedDirKeys[i].type == 0)
						found->second.addcontCount--;
					else if (s_sharedDirKeys[i].type == 1)
						found->second.savedataCount--;
				}
			}
		}
	}

	return 0;
}

int32_t HostConfirmSizeJob::CollectSharedDirs(
	paf::map<paf::string, SharedDirRefCount> *sharedDirs,
	SpecialAppRef *specialSysRef, SpecialAppRef *specialUpdateRef)
{
	LsdbAppInfoPtr infoMap(new LsdbAppInfo());
	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret < 0)
		return ret;

	for (paf::vector<paf::string>::iterator it = m_ids.begin(); it != m_ids.end(); ++it) {
		if (IsCanceled())
			return kErrCanceled;

		if (client.GetAppInfo(&(*it), &infoMap) < 0)
			continue;

		if (IsCanceled())
			return kErrCanceled;

		if (gamedataIsSpecialSystemApp(*it)) {
			specialSysRef->count++;
			if (specialSysRef->titleId.empty())
				specialSysRef->titleId = *it;
		}
		if (gamedataIsSpecialUpdateApp(*it)) {
			specialUpdateRef->count++;
			if (specialUpdateRef->titleId.empty())
				specialUpdateRef->titleId = *it;
		}

		for (uint32_t i = 0; i < 9; ++i) {
			if (IsCanceled())
				return kErrCanceled;

			LsdbValue &dirVal = (*infoMap)[s_sharedDirKeys[i].keyHash];
			const char *dirName = (dirVal.type == LSDB_VALUE_TEXT && dirVal.text != NULL)
				? dirVal.text->c_str() : "";
			if (dirName != NULL && *dirName != '\0') {
				paf::map<paf::string, SharedDirRefCount>::iterator found =
					sharedDirs->find(paf::string(dirName));
				if (found == sharedDirs->end()) {
					SharedDirRefCount ref;
					sceClibMemset(&ref, 0, sizeof(ref));
					if (s_sharedDirKeys[i].type == 0)
						ref.addcontCount++;
					else if (s_sharedDirKeys[i].type == 1)
						ref.savedataCount++;
					sharedDirs->insert(
						paf::pair<paf::string, SharedDirRefCount>(
							paf::string(dirName), ref));
				} else {
					if (s_sharedDirKeys[i].type == 0)
						found->second.addcontCount++;
					else if (s_sharedDirKeys[i].type == 1)
						found->second.savedataCount++;
				}
			}
		}
	}

	return 0;
}

int32_t HostConfirmSizeJob::CalcSingleItemSize(const paf::string &path, const paf::string &id,
					       uint64_t *outSize)
{
	int32_t ret = 0;
	switch (m_mappedCategory) {
	case 1:
		ret = gamedataCalcSaveDataDirSize(path.c_str(), outSize, isJobCanceledCb, this);
		break;
	case 5:
	case 9:
		ret = gamedataCalcAppSize(id.c_str(), outSize, false, false, isJobCanceledCb, this);
		break;
	case 6:
	case 8:
		ret = gamedataCalcDirSize(path.c_str(), outSize, isJobCanceledCb, this, 0, 1024);
		break;
	default:
		break;
	}
	return ret;
}

int32_t HostConfirmSizeJob::Run()
{
	uint64_t itemSize = 0;
	int32_t ret = 0;

	for (paf::vector<paf::string>::iterator it = m_ids.begin(); it != m_ids.end(); ++it) {
		if (IsCanceled()) {
			ret = kErrCanceled;
			break;
		}
		itemSize = 0;
		paf::string fullPath = m_baseDir + "/" + *it;
		ret = CalcSingleItemSize(fullPath, *it, &itemSize);
		if (ret >= 0)
			m_totalSize += itemSize;
	}

	if (m_mappedCategory == 5) {
		paf::map<paf::string, SharedDirRefCount> sharedDirs;
		sharedDirs.clear();
		SpecialAppRef specialSysRef;
		specialSysRef.count = 0;
		specialSysRef.titleId.assign(NULL, 0);
		SpecialAppRef specialUpdateRef;
		specialUpdateRef.count = 0;
		specialUpdateRef.titleId.assign(NULL, 0);

		int32_t err = CollectSharedDirs(&sharedDirs, &specialSysRef, &specialUpdateRef);
		if (err < 0)
			return err;
		err = SubtractRemainingAppRefs(&sharedDirs, &specialSysRef, &specialUpdateRef);
		if (err < 0)
			return err;

		itemSize = 0;
		ret = CalcUnreferencedSharedSize(&sharedDirs, &specialSysRef, &specialUpdateRef,
						 &itemSize);
		if (ret >= 0)
			m_totalSize += itemSize;
	}

	return ret;
}

void HostConfirmSizeJob::Finish(int result)
{
	(void)result;
	int32_t status = 0;
	if (IsCanceled())
		status = kErrCanceled;
	if (m_callback != NULL)
		m_callback(status, 0, m_totalSize, m_userData);
}
