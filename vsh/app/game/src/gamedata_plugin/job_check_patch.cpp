#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <livespace_db/lsdb_keys.h>
#include <livespace_db/appinfo_sclient_g.h>

#include "gamedata_plugin.h"
#include "host_import_view.h"
#include "gamedata_jobs.h"

PAF_VECTOR_NOINLINE_COPY(PatchCheckEntry)

#define SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL 0x80000024u

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
char *sceClibStrncpy(char *dst, const char *src, SceSize len);
int sceSysmoduleLoadModuleInternal(uint32_t id);
int sceSysmoduleUnloadModuleInternal(uint32_t id);
int scePromoterUtilityInit(void);
int scePromoterUtilityExit(void);
int scePromoterUtilityCheckExist(const char *titleId, int *res);
}

int32_t gamedataGetPromoterAppList(paf::vector<paf::string> &outList);
int32_t gamedataDeleteIfExists(const char *path);
void gamedataMtpRunHttpWrapper(void);
void gamedataMtpCancelHttpWrapper(void);
int32_t plusGetDeviceSpace(const char *device, uint64_t *outMaxSize, uint64_t *outFreeSize);
int32_t gamedataGetSystemSwVersion(uint32_t *outSwVer);

/* Wave 15-16 patch-check helpers (to be implemented in Waves 15-16) */
int32_t gamedataPatchHttpInit(void);
int32_t gamedataPatchHttpTerm(SceUID modId);
int32_t gamedataPatchBuildQueryParam(const PatchCheckTarget *target, int32_t flag,
				     uint32_t swVerHi, uint32_t swVerLo,
				     int32_t pspSwVer, int32_t reservedParam,
				     SceGameUpdateInitParam *outParam);
bool gamedataPatchIsCheckDisabled(void);
void gamedataPatchNetInit(void);
void gamedataPatchNetTerm(void);
void gamedataPatchLicenseCacheInit(void);
int32_t gamedataPreFetchHostPkgLicense(uint32_t itemId);

static const char *s_tempCleanupPaths[3] = {
	"ux0:temp/patch",
	"ux0:temp/license",
	NULL,
};

CheckPatchJob::CheckPatchJob(DoneCallback cb, const paf::vector<HostImportSelectedItem> *items,
			     void *userData)
	: paf::job::JobItem("Job_CheckPatch", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_items(*items),
	  m_overwriteList(),
	  m_patchEntries(),
	  m_shortageSize(0),
	  m_httpCtx(-1),
	  m_totalPatchSize(0)
{
}

CheckPatchJob::~CheckPatchJob()
{
}

int32_t CheckPatchJob::CheckPromoterAppList(const paf::string &titleId)
{
	paf::vector<paf::string> appList;
	int32_t ret = gamedataGetPromoterAppList(appList);
	if (ret < 0)
		return ret;
	if (appList.empty())
		return 1;

	for (uint32_t i = 0; i < appList.size(); ++i) {
		if (appList[i] == titleId)
			return 0;
	}
	return 2;
}

int32_t CheckPatchJob::CheckTitleExist(const paf::string &titleId, uint32_t itemId,
				       uint32_t category)
{
	(void)itemId;
	int existRes = 0;
	int32_t ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret >= 0) {
		int32_t err = scePromoterUtilityInit();
		if (err >= 0)
			err = scePromoterUtilityCheckExist(titleId.c_str(), &existRes);
		scePromoterUtilityExit();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
		ret = err;
	}

	if (ret != 0) {
		if (ret == (int32_t)0x80101005) {
			if (category == 21)
				return 0;
			if (category == 22)
				return 3;
		}
		return ret;
	}

	if (existRes == 1) {
		if (category == 21)
			return 2;
		if (category == 22) {
			ret = CheckPromoterAppList(titleId);
			if (ret < 0)
				return ret;
			if (ret != 0)
				return 2;
		}
	} else if (existRes == 2 && category == 22) {
		ret = CheckPromoterAppList(titleId);
		if (ret < 0)
			return ret;
		if (ret != 0)
			return 2;
	}
	return 0;
}

int32_t CheckPatchJob::QueryPatchForTarget(const PatchCheckTarget &target, uint32_t swVerHi,
					   uint32_t swVerLo, int32_t licenseStatus,
					   bool doNetworkCheck)
{
	if (IsCanceled())
		return 1;

	int32_t status = licenseStatus;
	if (status == 0) {
		int32_t ret = CheckTitleExist(target.titleId, target.itemId, target.category);
		if (ret < 0)
			return ret;
		status = ret;
	}

	if (!doNetworkCheck) {
		if (status != 0) {
			PatchCheckEntry entry;
			sceClibMemset(&entry, 0, sizeof(entry));
			sceClibStrncpy(entry.titleId, target.titleId.c_str(), 12);
			entry.itemId = target.itemId;
			entry.packageIndex = 0;
			entry.status = status;
			m_patchEntries.push_back(entry);
		}
		return 0;
	}

	SceGameUpdateContext ctx;
	SceGameUpdateInitParam initParam;
	sceClibMemset(&ctx, 0, sizeof(ctx));
	sceClibMemset(&initParam, 0, sizeof(initParam));

	int32_t ret = gamedataPatchBuildQueryParam(&target, 0, swVerHi, swVerLo, 0, 0, &initParam);
	if (ret != 0)
		return ret;

	ret = sceGameUpdateInitEx(&ctx, 0, &initParam);
	if (ret != 0)
		return ret;

	SceGameUpdateResult guResult;
	SceGameUpdateInfo guInfo;
	sceClibMemset(&guResult, 0, sizeof(guResult));
	sceClibMemset(&guInfo, 0, sizeof(guInfo));
	guResult.size = sizeof(guResult);

	ret = 1;
	if (!IsCanceled())
		ret = sceGameUpdateRunEx(&ctx, &guResult, &guInfo);

	if (ret == 0) {
		if (guResult.status == SCE_GAMEUPDATE_STATUS_SYSUPDATE_NEEDED) {
			ret = (int32_t)0x8010481D;
		} else if (guResult.status == SCE_GAMEUPDATE_STATUS_AVAILABLE &&
			   (guInfo.flags & SCE_GAMEUPDATE_INFO_FLAG_DEBUG_MOCK) == 0) {
			PatchCheckEntry entry;
			sceClibMemset(&entry, 0, sizeof(entry));
			sceClibStrncpy(entry.titleId, target.titleId.c_str(), 12);
			entry.itemId = target.itemId;
			entry.status = status;

			if (guInfo.packageCount != 0) {
				if (status != 0) {
					m_patchEntries.push_back(entry);
				} else {
					for (uint32_t i = 0; i < guInfo.packageCount; ++i) {
						if (IsCanceled()) {
							ret = sceGameUpdateAbort(&ctx);
							if (ret >= 0)
								ret = 1;
							break;
						}
						sceClibMemset(&entry.packageInfo, 0,
							      sizeof(entry.packageInfo));
						ret = sceGameUpdateGetPackageInfo(
							&ctx, i, &entry.packageInfo);
						if (ret != 0)
							break;
						entry.packageIndex = i;
						m_patchEntries.push_back(entry);
						if (entry.status == 0)
							m_totalPatchSize +=
								entry.packageInfo.packageSize;
					}
				}
			}
		}
	}

	extern int sceGameUpdateTermEx(SceGameUpdateContext *context);
	int32_t termRet = sceGameUpdateTermEx(&ctx);
	if (ret == 0 && termRet != 0)
		ret = termRet;
	return ret;
}

int32_t CheckPatchJob::CollectPatchTargets(const paf::string &contentId, uint32_t itemId,
					   uint32_t contentType, uint32_t category,
					   paf::vector<PatchCheckTarget> *outTargets)
{
	if (IsCanceled())
		return 1;

	PatchCheckTarget target;
	target.contentType = 0;
	target.category = 0;
	target.itemId = 0;
	target.titleId.assign(NULL, 0);

	if (category == 21) {
		target.contentType = contentType;
		target.category = category;
		target.itemId = itemId;
		target.titleId = contentId;
		bool exists = false;
		for (paf::vector<PatchCheckTarget>::iterator it = outTargets->begin();
		     it != outTargets->end(); ++it) {
			if (it->titleId == target.titleId) {
				exists = true;
				break;
			}
		}
		if (!exists)
			outTargets->push_back(target);
		return 0;
	}

	if (category != 22)
		return 0;

	AppInfoSClientG client;
	int32_t ret = client.Initialize();
	if (ret != 0)
		return ret;

	static const uint32_t s_addcontDirKeyHashes[9] = {
		0xF11F5930u,
		0xF960D54Fu,
		0x043E0A78u,
		0x073E0F31u,
		0x063E0D9Eu,
		0x093E1257u,
		0x083E10C4u,
		0x0B3E157Du,
		0x0A3E13EAu,
	};

	paf::vector<paf::string> matchedApps;
	for (uint32_t i = 0; i < 9; ++i) {
		if (IsCanceled())
			return 1;

		uint32_t keyHash = s_addcontDirKeyHashes[i];
		if (keyHash == 0xF960D54Fu && !matchedApps.empty())
			continue;

		matchedApps.clear();

		LsdbQueryCondition query;
		query.key = keyHash;
		query.op = LSDB_QUERY_OP_EQUAL;
		query.mask = 0;
		query.next = NULL;
		query.values.push_back(LsdbValue(paf::string(contentId.c_str())));
		ret = client.FindTitles(&query, &matchedApps, 0);
		if (ret == 0 && !matchedApps.empty()) {
			for (uint32_t j = 0; j < matchedApps.size(); ++j) {
				if (IsCanceled())
					return 1;
				target.contentType = 0;
				target.category = 0;
				target.itemId = 0;
				target.titleId.assign(NULL, 0);

				target.contentType = contentType;
				target.category = category;
				target.itemId = itemId;
				target.titleId = matchedApps[j];

				bool exists = false;
				for (paf::vector<PatchCheckTarget>::iterator it =
					     outTargets->begin();
				     it != outTargets->end(); ++it) {
					if (it->titleId == target.titleId) {
						exists = true;
						break;
					}
				}
				if (!exists)
					outTargets->push_back(target);
			}
		}
	}

	return ret;
}

void CheckPatchJob::ReorderAddcontItems()
{
	paf::vector<HostImportSelectedItem> addcontItems;
	for (paf::vector<HostImportSelectedItem>::iterator it = m_items.begin();
	     it != m_items.end();) {
		if (it->objectHandle == 22) {
			addcontItems.push_back(*it);
			it = m_items.erase(it);
		} else {
			++it;
		}
	}

	if (!addcontItems.empty()) {
		for (paf::vector<HostImportSelectedItem>::iterator it = addcontItems.begin();
		     it != addcontItems.end(); ++it) {
			m_items.push_back(*it);
		}
	}
}

int32_t CheckPatchJob::Run()
{
	for (uint32_t i = 0; i < 3; ++i) {
		if (s_tempCleanupPaths[i] != NULL) {
			int32_t ret = gamedataDeleteIfExists(s_tempCleanupPaths[i]);
			if (ret < 0)
				return ret;
		}
	}

	if (IsCanceled())
		return 1;

	gamedataMtpRunHttpWrapper();
	if (IsCanceled())
		return 1;

	gamedataPatchLicenseCacheInit();
	if (IsCanceled())
		return 1;

	int32_t ret = gamedataPatchHttpInit();
	if (ret < 0)
		return ret;
	m_httpCtx = ret;

	if (IsCanceled())
		return 1;

	gamedataPatchNetInit();

	if (IsCanceled())
		return 1;

	ReorderAddcontItems();

	uint64_t maxSpace = 0;
	uint64_t freeSpace = 0;
	ret = plusGetDeviceSpace("ux0:", &maxSpace, &freeSpace);
	if (ret < 0)
		return ret;

	uint64_t maxItemSize = 0;
	for (paf::vector<HostImportSelectedItem>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		if (maxItemSize < it->size)
			maxItemSize = it->size;
	}

	if (IsCanceled())
		return 1;

	uint32_t swVer[2] = { 0, 0 };
	ret = gamedataGetSystemSwVersion(swVer);
	if (ret < 0)
		return ret;

	if (IsCanceled())
		return 1;

	if (!gamedataPatchIsCheckDisabled()) {
		paf::vector<paf::common::SharedPtr<HostImportItemEntry> > currentItems =
			HostImportView::GetCurrentItems();
		paf::vector<PatchCheckTarget> targets;
		paf::string contentId;

		for (uint32_t i = 0; i < m_items.size(); ++i) {
			if (IsCanceled())
				return 1;

			targets.clear();
			contentId.assign(NULL, 0);

			bool foundItem = false;
			for (paf::vector<paf::common::SharedPtr<HostImportItemEntry> >::iterator
				     it = currentItems.begin();
			     it != currentItems.end(); ++it) {
				if ((*it)->itemId == m_items[i].itemId) {
					contentId = (*it)->contentType;
					foundItem = true;
					break;
				}
			}
			if (!foundItem)
				continue;

			if (IsCanceled())
				return 1;

			int32_t licRet = gamedataPreFetchHostPkgLicense(m_items[i].itemId);
			int32_t licStatus = 0;
			if (licRet < 0) {
				if (licRet == (int32_t)0x80558322) {
					licStatus = 4;
				} else if (licRet == (int32_t)0x80558355) {
					licStatus = 5;
				} else {
					licStatus = licRet;
				}
				if (licStatus < 0)
					continue;
			}

			if (IsCanceled())
				return 1;

			if (CollectPatchTargets(contentId, m_items[i].itemId,
						(uint32_t)m_items[i].itemType,
						m_items[i].objectHandle, &targets) >= 0) {
				for (uint32_t j = 0; j < targets.size(); ++j) {
					if (IsCanceled())
						return 1;

					bool doNetCheck = true;
					for (uint32_t k = 0; k < m_patchEntries.size(); ++k) {
						if (targets[j].titleId ==
							    m_patchEntries[k].titleId &&
						    m_patchEntries[k].status == 0) {
							doNetCheck = false;
							break;
						}
					}
					QueryPatchForTarget(targets[j], swVer[0], swVer[1],
							    licStatus, doNetCheck);
				}
			}
		}
	}

	if (IsCanceled())
		return 1;

	uint64_t requiredSpace = maxItemSize + m_totalPatchSize + 0x2000000ULL;
	if (freeSpace < requiredSpace) {
		m_shortageSize = requiredSpace - freeSpace;
		return (int32_t)0x8010480A;
	}
	return 0;
}

void CheckPatchJob::Finish(int result)
{
	gamedataPatchNetTerm();
	gamedataPatchHttpTerm(m_httpCtx);

	if (result != 1 && IsCanceled())
		result = 1;

	if (m_callback != NULL) {
		paf::vector<PatchCheckEntry> patchEntriesCopy(m_patchEntries);
		paf::vector<TransferCopyItem> overwriteCopy(m_overwriteList);
		m_callback(result, 0, m_shortageSize, m_totalPatchSize,
			   &patchEntriesCopy, &overwriteCopy, m_userData);
	}
}

void CheckPatchJob::Cancel()
{
	gamedataMtpCancelHttpWrapper();
	paf::job::JobItem::Cancel();
}
