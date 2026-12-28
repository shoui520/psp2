/*
 * dailychecker_bg_commerce.cpp: SceNpCommerce2 session and DRM content info
 * wrapper (0x81000b94..0x810011d8).
 */
#include "dailychecker_bg.h"

#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <common/string_util.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <np/np_kdc/np_kdc.h>
#include "app_common_net.h"
#include <vsh/app/shell/src/download_plugin/src/download_service.h>
#include <vsh/app/shell/src/npdrm_package/npdrm_package_internal.h>

extern int Bgdl_8113D8C2(const char *path, const void *buf, SceSize size,
			 SceUInt32 flags, SceUInt32 mode);

extern "C" {
int SceNpKdc_26F8A1B9(SceSize size, void *work);
int SceNpKdc_78E56B9B(const char *contentId, const char *epw, void *buf,
		      SceSize bufSize, SceSize *outSize,
		      SceUInt32 *outMaxCount, SceUInt32 *outCurrentCount);
int SceNpCommerce2_AA090F5E(SceUInt32 version, SceUInt32 *outCtxId);
int SceNpCommerce2_1EC16D19(SceUInt32 ctxId);
int SceNpCommerce2_DA5B6779(SceUInt32 ctxId, SceUInt32 *outReqId);
int SceNpCommerce2_6B743513(SceUInt32 reqId);
int SceNpCommerce2_3CA01B22(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int SceNpCommerce2_07C16199(SceUInt32 ctxId, SceUInt32 *outReqId);
int SceNpCommerce2_D35F548B(SceUInt32 reqId);
int SceNpCommerce2_B7387C96(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int SceNpCommerce2_5953F48D(void *outResult, const void *buf, SceSize size);
int SceNpCommerce2_C737A929(SceUInt32 ctxId, SceUInt32 *outReqId);
int SceNpCommerce2_2DC2A0F9(SceUInt32 reqId);
int SceNpCommerce2_7E3C9196(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int sceNpCommerce2GetDrmContentInfoCreateReq(SceUInt32 ctxId, SceUInt32 *outReqId);
int SceNpCommerce2_0D56D112(SceUInt32 reqId, int skuIds, int skuCount, int serviceId,
			    int rewardIds, const void *startPosition, int maxCount,
			    int drmContentType, int autoDownload);
int SceNpCommerce2_838772EE(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int SceNpCommerce2_D44AAECA(void *outResult, const void *buf, SceSize size);
int sceNpCommerce2DestroyReq(SceUInt32 reqId);
int sceNpCommerce2AbortReq(SceUInt32 reqId);
}

static DcCommerceSession *s_commerce;

const char *dcDrmEntryGetValue(const DcDrmContentEntry *entry)
{
	if (entry->kind == 1)
		return entry->textB;
	return entry->textI;
}

DcCommerceGuard::DcCommerceGuard()
{
	if (s_commerce == NULL) {
		DcCommerceSession *s = new DcCommerceSession;
		if (s != NULL) {
			s->npInitialized = false;
			s->kdcLoaded = false;
			s->sessionCreated = false;
			s->responseSize = 0;
			s->ctxId = 0;
			s->reqId = 0;
		}
		s_commerce = s;
	}
}

DcCommerceGuard::~DcCommerceGuard()
{
	DcCommerceSession *s = s_commerce;
	if (s == NULL)
		return;

	if (s->reqId != 0)
		sceNpCommerce2AbortReq(s->reqId);

	if (s->kdcLoaded) {
		if (sceSysmoduleIsLoadedInternal(SCE_SYSMODULE_INTERNAL_NP_KDC) == 0) {
			SceNpKdc_06CB1007();
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_KDC);
		}
		s->kdcLoaded = false;
	}

	if (s->sessionCreated && SceNpCommerce2_C737A929(s->ctxId, &s->reqId) >= 0) {
		if (SceNpCommerce2_2DC2A0F9(s->reqId) < 0) {
			sceNpCommerce2DestroyReq(s->reqId);
			s->reqId = 0;
		} else {
			int ret = SceNpCommerce2_7E3C9196(s->reqId, s->responseBuf,
							  sizeof(s->responseBuf), &s->responseSize);
			sceNpCommerce2DestroyReq(s->reqId);
			s->reqId = 0;
			if (ret >= 0)
				s->sessionCreated = false;
		}
	}

	if (s->ctxId != 0) {
		SceUInt32 ctx = s->ctxId;
		s->ctxId = 0;
		SceNpCommerce2_1EC16D19(ctx);
	}

	if (s->npInitialized) {
		s->npInitialized = false;
		appCommonNpCommerce2Term();
	}

	delete s;
	s_commerce = NULL;
}

int dcCommerceGetDrmContentInfo(void *outResult, const void *startPosition, int skuIds,
				int skuCount, bool autoDownload, int serviceId, int rewardIds,
				int maxCount, int drmContentType)
{
	DcCommerceSession *s = s_commerce;
	if (s == NULL)
		return DAILYCHECKER_ERROR_NOT_INITIALIZED;

	if (!s->sessionCreated) {
		if (!s->npInitialized) {
			int ret = appCommonNpCommerce2Init();
			if (ret < 0)
				return ret;
			s->npInitialized = true;
		}
		if (s->ctxId == 0) {
			SceUInt32 ctx = 0;
			int ret = SceNpCommerce2_AA090F5E(2, &ctx);
			if (ret < 0)
				return ret;
			s->ctxId = ctx;
		}
		if (!s->sessionCreated) {
			int ret = SceNpCommerce2_DA5B6779(s->ctxId, &s->reqId);
			if (ret < 0)
				return ret;
			ret = SceNpCommerce2_6B743513(s->reqId);
			if (ret < 0) {
				sceNpCommerce2DestroyReq(s->reqId);
				s->reqId = 0;
				return ret;
			}
			ret = SceNpCommerce2_3CA01B22(s->reqId, s->responseBuf,
						      sizeof(s->responseBuf), &s->responseSize);
			sceNpCommerce2DestroyReq(s->reqId);
			s->reqId = 0;
			if (ret < 0)
				return ret;
			s->sessionCreated = true;
		}
	}

	int ret = sceNpCommerce2GetDrmContentInfoCreateReq(s->ctxId, &s->reqId);
	if (ret < 0)
		return ret;

	ret = SceNpCommerce2_0D56D112(s->reqId, skuIds, skuCount, serviceId, rewardIds,
				      startPosition, maxCount, drmContentType,
				      autoDownload ? 1 : 0);
	if (ret < 0) {
		sceNpCommerce2DestroyReq(s->reqId);
		s->reqId = 0;
		return ret;
	}

	ret = SceNpCommerce2_838772EE(s->reqId, s->responseBuf, sizeof(s->responseBuf),
				      &s->responseSize);
	sceNpCommerce2DestroyReq(s->reqId);
	s->reqId = 0;
	if (ret < 0)
		return ret;

	ret = SceNpCommerce2_D44AAECA(outResult, s->responseBuf, s->responseSize);
	if (ret >= 0)
		return 0;
	return ret;
}

static int dcCommerceGetEpw(DcCommerceSession *s, void *outResult,
			    paf::common::SharedPtr<paf::MallocBuffer> *outBuf)
{
	if (!s->sessionCreated) {
		if (!s->npInitialized) {
			int ret = appCommonNpCommerce2Init();
			if (ret < 0)
				return ret;
			s->npInitialized = true;
		}
		if (s->ctxId == 0) {
			SceUInt32 ctx = 0;
			int ret = SceNpCommerce2_AA090F5E(2, &ctx);
			if (ret < 0)
				return ret;
			s->ctxId = ctx;
		}
		if (!s->sessionCreated) {
			int ret = SceNpCommerce2_DA5B6779(s->ctxId, &s->reqId);
			if (ret < 0)
				return ret;
			ret = SceNpCommerce2_6B743513(s->reqId);
			if (ret < 0) {
				sceNpCommerce2DestroyReq(s->reqId);
				s->reqId = 0;
				return ret;
			}
			ret = SceNpCommerce2_3CA01B22(s->reqId, s->responseBuf,
						      sizeof(s->responseBuf), &s->responseSize);
			sceNpCommerce2DestroyReq(s->reqId);
			s->reqId = 0;
			if (ret < 0)
				return ret;
			s->sessionCreated = true;
		}
	}

	int ret = SceNpCommerce2_07C16199(s->ctxId, &s->reqId);
	if (ret < 0)
		return ret;

	ret = SceNpCommerce2_D35F548B(s->reqId);
	if (ret < 0) {
		sceNpCommerce2DestroyReq(s->reqId);
		s->reqId = 0;
		return ret;
	}

	if (outBuf != NULL) {
		*outBuf = paf::MallocBuffer::Allocate(1024);
		if (outBuf->get() == NULL)
			return DAILYCHECKER_ERROR_NO_MEMORY;
		ret = SceNpCommerce2_B7387C96(s->reqId, (*outBuf)->GetAddr(),
					      (*outBuf)->GetSize(), &s->responseSize);
		sceNpCommerce2DestroyReq(s->reqId);
		s->reqId = 0;
		if (ret < 0)
			return ret;
		ret = SceNpCommerce2_5953F48D(outResult, (*outBuf)->GetAddr(), s->responseSize);
		return (ret >= 0) ? 0 : ret;
	}

	sceNpCommerce2DestroyReq(s->reqId);
	s->reqId = 0;
	return 0;
}

static int dcCommerceFetchLicenseBuf(DcCommerceSession *s, const char *contentId,
				     paf::common::SharedPtr<paf::MallocBuffer> *outBuf,
				     SceSize *outSize, bool flag)
{
	(void)flag;
	SceUInt8 epwResult[0x100];
	paf::common::SharedPtr<paf::MallocBuffer> epwBuf;
	int ret = dcCommerceGetEpw(s, epwResult, &epwBuf);
	if (ret < 0)
		return ret;

	if (!s->kdcLoaded) {
		if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NP_KDC) < 0)
			return (SceInt32)0x80107304;
		ret = SceNpKdc_26F8A1B9(0x8000, s->kdcWork);
		if (ret < 0)
			return ret;
		s->kdcLoaded = true;
	}
	*outBuf = paf::MallocBuffer::Allocate(0x200);
	if (outBuf->get() == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;
	SceUInt32 maxCount = 0;
	SceUInt32 curCount = 0;
	ret = SceNpKdc_78E56B9B(contentId, static_cast<const char *>(epwBuf->GetAddr()),
				(*outBuf)->GetAddr(), (*outBuf)->GetSize(),
				outSize, &maxCount, &curCount);
	if (ret < 0)
		return ret;
	ret = sceNpDrmPresetRifProvisionalFlag((*outBuf)->GetAddr());
	return (ret >= 0) ? 0 : ret;
}

int dcCommerceGetDrmContentData(int index, const char *outPath, bool flag)
{
	(void)index;
	DcCommerceSession *s = s_commerce;
	if (s == NULL)
		return DAILYCHECKER_ERROR_NOT_INITIALIZED;

	paf::common::SharedPtr<paf::MallocBuffer> buf;
	SceSize size = 0;
	int ret = dcCommerceFetchLicenseBuf(s, "", &buf, &size, flag);
	if (ret < 0)
		return ret;

	paf::string dir = paf::common::StripFilename(paf::string(outPath), paf::string("P"));
	if (!dir.empty() && !paf::Dir::IsExist(dir.c_str())) {
		ret = paf::Dir::CreateRecursive(dir.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	ret = Bgdl_8113D8C2(outPath, buf->GetAddr(), size, 0x602, 6);
	return (ret >= 0) ? 0 : ret;
}

int dcCommerceGetDrmContentSize(const char *contentId,
				paf::common::SharedPtr<paf::MallocBuffer> *outBuf, bool flag)
{
	DcCommerceSession *s = s_commerce;
	if (s == NULL)
		return DAILYCHECKER_ERROR_NOT_INITIALIZED;

	SceSize size = 0;
	int ret = dcCommerceFetchLicenseBuf(s, contentId, outBuf, &size, flag);
	if (ret >= 0)
		return (int)size;
	return ret;
}

void dcCommerceAbort(void)
{
	DcCommerceSession *s = s_commerce;
	if (s != NULL && s->reqId != 0)
		sceNpCommerce2AbortReq(s->reqId);
}
