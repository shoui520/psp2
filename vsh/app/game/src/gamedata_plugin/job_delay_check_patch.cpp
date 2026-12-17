#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
char *sceClibStrncpy(char *dst, const char *src, SceSize len);
}

int32_t gamedataGetSystemSwVersion(uint32_t *outSwVer);
int32_t gamedataGetPspSwVersion(int32_t *outSwVer);
int32_t gamedataIsAppInDb(const char *titleId, bool *outExists);

/* Wave 15-16 patch-check helpers */
int32_t gamedataPatchHttpInit(void);
int32_t gamedataPatchBuildQueryParam(const PatchCheckTarget *target, int32_t flag,
				     uint32_t swVerHi, uint32_t swVerLo,
				     int32_t pspSwVer, int32_t reservedParam,
				     SceGameUpdateInitParam *outParam);
struct NpDrmPkgInfo;
int32_t gamedataReadHostPkgInfo(uint32_t objectHandle, NpDrmPkgInfo *outPkgInfo);

struct DelayPatchContentMeta {
	uint8_t header[0x58];
	char titleId[32];
};
typedef char DelayPatchContentMetaSize[sizeof(DelayPatchContentMeta) == 0x78 ? 1 : -1];

HostPostInstallJob::HostPostInstallJob(DoneCallback cb,
				       paf::vector<HostTransferResultItem> *resultList,
				       paf::vector<HostTransferRetryItem> retryList,
				       void *userData)
	: paf::job::JobItem("Job_DelayCheckPatch", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_retryItems(retryList),
	  m_patchEntries(),
	  m_results(*resultList),
	  m_requiredSize(0),
	  m_totalPatchSize(0)
{
	m_patchEntries.clear();
}

HostPostInstallJob::~HostPostInstallJob()
{
}

int32_t HostPostInstallJob::QueryDelayPatch(const PatchCheckTarget *target, uint32_t swVerHi,
					    uint32_t swVerLo, int32_t pspSwVer,
					    paf::vector<PatchCheckEntry> *outEntries)
{
	if (outEntries == NULL)
		return (int32_t)0x80104801;

	SceGameUpdateContext ctx;
	SceGameUpdateInitParam initParam;
	sceClibMemset(&ctx, 0, sizeof(ctx));
	sceClibMemset(&initParam, 0, sizeof(initParam));

	int32_t ret = gamedataPatchBuildQueryParam(target, 0, swVerHi, swVerLo, pspSwVer, 0,
						   &initParam);
	if (ret < 0)
		return ret;

	ret = sceGameUpdateInitEx(&ctx, 0, &initParam);
	if (ret < 0)
		return ret;

	SceGameUpdateResult guResult;
	SceGameUpdateInfo guInfo;
	PatchCheckEntry entry;
	sceClibMemset(&guResult, 0, sizeof(guResult));
	guResult.size = sizeof(guResult);
	sceClibMemset(&guInfo, 0, sizeof(guInfo));
	sceClibMemset(&entry, 0, sizeof(entry));

	int32_t runRet = sceGameUpdateRunEx(&ctx, &guResult, &guInfo);
	if (runRet >= 0) {
		if (guResult.status == SCE_GAMEUPDATE_STATUS_SYSUPDATE_NEEDED) {
			runRet = (int32_t)0x8010481D;
		} else if (guResult.status == SCE_GAMEUPDATE_STATUS_AVAILABLE &&
			   (guInfo.flags & SCE_GAMEUPDATE_INFO_FLAG_DEBUG_MOCK) == 0) {
			entry.itemId = target->itemId;
			entry.status = 0;
			sceClibStrncpy(entry.titleId, target->titleId.c_str(), 13);
			if (guInfo.packageCount != 0) {
				for (uint32_t i = 0; i < guInfo.packageCount; ++i) {
					sceClibMemset(&entry.packageInfo, 0,
						      sizeof(entry.packageInfo));
					runRet = sceGameUpdateGetPackageInfo(
						&ctx, i, &entry.packageInfo);
					if (runRet < 0)
						break;
					entry.packageIndex = i;
					outEntries->push_back(entry);
				}
			}
		}
	}

	extern int sceGameUpdateTermEx(SceGameUpdateContext *context);
	int32_t termRet = sceGameUpdateTermEx(&ctx);
	if (runRet < 0)
		return runRet;
	if (termRet < 0)
		return termRet;
	return 0;
}

int32_t HostPostInstallJob::Run()
{
	uint32_t swVer[2] = { 0, 0 };
	int32_t pspSwVer = 0;

	int32_t ret = gamedataGetSystemSwVersion(swVer);
	if (ret < 0)
		return ret;

	ret = gamedataGetPspSwVersion(&pspSwVer);
	if (ret < 0)
		return ret;

	if (IsCanceled())
		return 1;

	int32_t httpCtx = gamedataPatchHttpInit();
	if (httpCtx < 0)
		return httpCtx;

	bool appExists = false;
	PatchCheckTarget target;

	for (paf::vector<HostTransferRetryItem>::iterator it = m_retryItems.begin();
	     it != m_retryItems.end(); ++it) {
		if (IsCanceled())
			break;

		target.contentType = 0;
		target.category = 0;
		target.itemId = 0;
		target.titleId.assign(NULL, 0);

		target.contentType = (uint32_t)it->fieldA;
		target.category = (uint32_t)it->fieldB;
		target.itemId = (uint32_t)it->fieldC;
		target.titleId = it->contentId;

		DelayPatchContentMeta meta;
		sceClibMemset(&meta, 0, sizeof(meta));
		int32_t err = gamedataReadHostPkgInfo(target.itemId, reinterpret_cast<NpDrmPkgInfo *>(&meta));
		if (err >= 0) {
			err = gamedataIsAppInDb(meta.titleId, &appExists);
			if (err >= 0)
				target.titleId.assign(meta.titleId, sce_paf_strlen(meta.titleId));
		}

		if (err >= 0 && appExists) {
			bool alreadyChecked = false;
			for (uint32_t i = 0; i < m_patchEntries.size(); ++i) {
				paf::string existing(m_patchEntries[i].titleId);
				if (existing == target.titleId) {
					alreadyChecked = true;
					break;
				}
			}
			if (!alreadyChecked)
				QueryDelayPatch(&target, swVer[0], swVer[1], pspSwVer,
						&m_patchEntries);
		}
	}

	gamedataPatchHttpTerm(httpCtx);

	if (IsCanceled())
		return 1;

	if (m_patchEntries.empty() && !m_results.empty())
		return 2;

	for (uint32_t i = 0; i < m_patchEntries.size(); ++i)
		m_totalPatchSize += m_patchEntries[i].packageInfo.packageSize;

	return 0;
}

void HostPostInstallJob::Finish(int result)
{
	if (IsCanceled())
		result = 1;

	if (m_callback != NULL) {
		paf::vector<PatchCheckEntry> entriesCopy(m_patchEntries);
		paf::vector<HostTransferResultItem> resultsCopy(m_results);
		m_callback(result, 0, m_requiredSize, m_totalPatchSize,
			   &entriesCopy, &resultsCopy, m_userData);
	}
}
