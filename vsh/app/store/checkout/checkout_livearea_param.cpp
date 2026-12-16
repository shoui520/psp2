/*
 * SceStoreCheckoutPlugin: LiveArea title-info lookup via NP Community
 * (0x8103C9C0..0x8103CC68, vtable 0x810A8C08).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <std/stdlib.h>
#include <vsh/app/common/src/np/np_community/np_community.h>

namespace {

static void *LiveAreaAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void LiveAreaFree(void *ptr)
{
	sce_paf_free(ptr);
}

class CheckoutLiveAreaParam {
public:
	CheckoutLiveAreaParam(const paf::string &commId, int32_t locale)
		: m_commId(commId),
		  m_locale(locale),
		  m_titleCtxId(-1),
		  m_reqId(-1),
		  m_lastError(0),
		  m_aborted(false)
	{
	}

	virtual ~CheckoutLiveAreaParam() {}

	paf::string m_commId;		/* +0x04 */
	int32_t m_locale;		/* +0x10 */
	int32_t m_titleCtxId;		/* +0x14 */
	int32_t m_reqId;		/* +0x18 */
	int32_t m_lastError;		/* +0x1C */
	bool m_aborted;			/* +0x20 */
};

typedef char CheckoutLiveAreaParamSizeCheck[sizeof(CheckoutLiveAreaParam) == 0x24 ? 1 : -1];

static CheckoutLiveAreaParam *s_liveAreaParam = NULL;

} /* anonymous namespace */

int CheckoutLiveAreaParamInit(const paf::string *onlineId, int langIndex)
{
	if (s_liveAreaParam == NULL)
		s_liveAreaParam = new CheckoutLiveAreaParam(*onlineId, langIndex);
	return (int)(intptr_t)s_liveAreaParam;
}

void CheckoutLiveAreaParamTerm(void)
{
	if (s_liveAreaParam != NULL) {
		if (s_liveAreaParam->m_reqId >= 0)
			npCommunityAbortRequest(s_liveAreaParam->m_reqId);
		s_liveAreaParam->m_aborted = true;
		delete s_liveAreaParam;
	}
	s_liveAreaParam = NULL;
}

int CheckoutLiveAreaParamGet(int handle, const paf::string *titleId, void *outBuf)
{
	CheckoutLiveAreaParam *self = reinterpret_cast<CheckoutLiveAreaParam *>((intptr_t)handle);
	paf::string id(*titleId);

	if (id.length() == 9)
		id += "_00";

	if (id.length() != 12)
		return 0;

	int ret = npCommunityInitWithAllocator(LiveAreaAlloc, LiveAreaFree);
	if (ret < 0) {
		self->m_lastError = ret;
		return 0;
	}

	SceNpId npId;
	sce_paf_memset(&npId, 0, sizeof(npId));
	sce_paf_strncpy(npId.handle.data, self->m_commId.c_str(), 16);

	ret = npCommunityCreateTitleCtx(NULL, &npId);
	if (ret < 0) {
		self->m_lastError = ret;
		return 0;
	}
	self->m_titleCtxId = ret;

	ret = npCommunityCreateRequest(self->m_titleCtxId);
	if (ret < 0) {
		self->m_lastError = ret;
		return 0;
	}
	self->m_reqId = ret;

	self->m_lastError = npCommunityGetTitleInfo(
		self->m_reqId, id.c_str(), self->m_locale,
		static_cast<NpCommunityTitleInfo *>(outBuf));

	if (self->m_reqId >= 0) {
		npCommunityDeleteRequest(self->m_reqId);
		self->m_reqId = -1;
	}
	if (self->m_titleCtxId >= 0) {
		npCommunityDeleteTitleCtx(self->m_titleCtxId);
		self->m_titleCtxId = -1;
	}
	npCommunityTerm();

	return (self->m_lastError == 0) ? 1 : 0;
}
