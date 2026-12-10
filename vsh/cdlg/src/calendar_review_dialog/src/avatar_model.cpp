/*
 * AvatarModel: NP user avatar URL lookup and 16-entry LRU cache over
 * SceNpUtility / np_community (0x81004b78..0x81004fe8).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <sysmodule/sysmodule.h>
#include <np/np_common.h>
#include <np/np_lookup.h>
#include <np/np_manager.h>
#include <np/np_utility/np_utility_internal.h>
#include <std/string.h>
#include <std/string>
#include <std/map>
#include <thread/thread.h>
#include "../../../app/common/src/np/np_community/np_community.h"
#include "calendar_review_dialog_plugin.h"

extern "C" {
int sceNpInit(const void *param, void *opt);
int sceNpTerm(void);
}

using namespace paf;

/* 22-byte helper matching 0x810e2ddc (npCommunityInit with caller memblock) */
static __attribute__((noinline)) int npCommunityInitWithMemblock(SceSize size, void *memblock)
{
	return npCommunityInit(NP_COMMUNITY_INIT_PARAM, NULL, NULL, size, memblock);
}

static __attribute__((noinline)) int fetchProfileAvatarUrl(SceInt32 *reqIdOut, const SceNpId *selfNpId,
				 const SceNpId *targetNpId, string &outUrl)
{
	int titleCtx = npCommunityCreateTitleCtx(NULL, selfNpId);
	int ret = titleCtx;
	if (titleCtx >= 0) {
		int reqId = npCommunityCreateRequest(titleCtx);
		ret = reqId;
		if (reqId >= 0) {
			*reqIdOut = reqId;
			NpLookupProfile profile;
			memset(&profile, 0, sizeof(profile));
			SceSize avatarSize = 0;
			ret = npCommunityGetUserProfile(reqId, 3, 2, targetNpId, &profile,
							NULL, 10240, &avatarSize,
							NULL, 0, NULL, NULL);
			if (ret >= 0)
				outUrl.assign(profile.icon.data,
					      sce_paf_strlen(profile.icon.data));
			npCommunityDeleteRequest(reqId);
		}
		npCommunityDeleteTitleCtx(titleCtx);
	}
	*reqIdOut = -1;
	return ret;
}

AvatarModel::AvatarModel()
	: m_mutex("SceAvatarModel", 0),
	  m_npLoaded(false),
	  m_npUtilLoaded(false),
	  m_reqId(-1)
{
}

AvatarModel::~AvatarModel()
{
}

int AvatarModel::Initialize()
{
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NP) != 0) {
		int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
		if (ret < 0)
			return ret;
		ret = sceNpInit(NULL, NULL);
		if (ret < 0)
			return ret;
		m_npLoaded = false;
	} else {
		m_npLoaded = true;
	}

	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NP_UTILITY) == 0) {
		m_npUtilLoaded = true;
		return sceNpLookupInit(0, 0, 0, 0);
	}

	int ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY);
	if (ret >= 0) {
		sce_paf_memset(m_npMem, 0, sizeof(m_npMem));
		ret = npCommunityInitWithMemblock(sizeof(m_npMem), m_npMem);
		if (ret >= 0) {
			m_npUtilLoaded = false;
			return sceNpLookupInit(0, 0, 0, 0);
		}
	}
	return ret;
}

int AvatarModel::Terminate()
{
	if (!m_npUtilLoaded) {
		sceNpLookupTerm();
		npCommunityTerm();
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_UTILITY);
	}
	if (!m_npLoaded) {
		sceNpTerm();
		return sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
	}
	return m_npLoaded ? 1 : 0;
}

int AvatarModel::GetAvatarUrl(const string &onlineId, string &outUrl)
{
	m_mutex.Lock();
	map<string, string>::iterator it = m_cache.find(onlineId);
	if (it != m_cache.end()) {
		outUrl = it->second;
		m_mutex.Unlock();
		return 0;
	}
	m_mutex.Unlock();

	SceNpManagerCacheParam cachedParam;
	int ret = sceNpManagerGetCachedParam(&cachedParam);
	if (ret < 0)
		return ret;

	SceNpOnlineId npOnlineId;
	memset(&npOnlineId, 0, sizeof(npOnlineId));
	sce_paf_strncpy(npOnlineId.data, onlineId.c_str(), 16);

	SceNpId targetNpId;
	int titleCtx = npCommunityCreateTitleCtx(NULL, &cachedParam.npId);
	ret = titleCtx;
	if (titleCtx >= 0) {
		int reqId = npCommunityCreateRequest(titleCtx);
		ret = reqId;
		if (reqId >= 0) {
			m_reqId = reqId;
			ret = npCommunityLookupNpId(reqId, &npOnlineId, &targetNpId, NULL);
			npCommunityDeleteRequest(reqId);
		}
		npCommunityDeleteTitleCtx(titleCtx);
	}
	m_reqId = -1;
	if (ret < 0)
		return ret;

	ret = fetchProfileAvatarUrl(&m_reqId, &cachedParam.npId, &targetNpId, outUrl);
	if (ret < 0)
		return ret;

	m_mutex.Lock();
	if (m_cache.size() >= 16u)
		m_cache.erase(m_cache.begin());
	m_cache.insert(pair<string, string>(onlineId, outUrl));
	m_mutex.Unlock();
	return 0;
}

void AvatarModel::Abort()
{
	if (m_reqId != -1)
		sceNpLookupAbortRequest(m_reqId);
}
