/*
 * dailychecker_bg_bgdl.cpp: Singleton wrapper over the SceDownload BGDL IPMI
 * client (0x81000000..0x810003d2).
 */
#include "dailychecker_bg.h"

#include <std/string.h>
#include <vsh/app/settings/common/bgdl_client.h>

#define BGDL_ERROR_NO_JOB		((SceInt32)0x80103A19)

struct DcBgdlClientState {
	bool connected;
};

struct DcBgdlCheckTitleReq {
	SceUInt32 reserved;
	SceUInt32 type;
	SceUInt32 flags;
	char titleId[14];
	char productId[52];
	char titleName[257];
	char iconPath[256];
	char reservedTail;
};
typedef char DcBgdlCheckTitleReqSize[sizeof(DcBgdlCheckTitleReq) == 0x250 ? 1 : -1];

struct DcBgdlDownloadReqLayout {
	SceUInt32 type;
	SceUInt32 flags;
	SceUInt32 attributes[6];
	SceInt64 offset;
	SceInt64 size;
	SceInt64 times[8];
	char url[0x800];
	char iconPath[0x100];
	char titleName[0x101];
	char fileName[0xC1];
	char dir[0x100];
	char contentId[0x10];
	char options[0x68];
	char sigPath[0x80];
	char trailer[0x96];
};
typedef char DcBgdlDownloadReqLayoutSize[sizeof(DcBgdlDownloadReqLayout) == 0xDC0 ? 1 : -1];

static DcBgdlClientState *s_bgdlState;

DcBgdlClientGuard::DcBgdlClientGuard()
{
	DcBgdlClientState *state = new DcBgdlClientState;
	if (state != NULL) {
		state->connected = false;
		BgdlConnectParam param;
		param.reserved[0] = 0;
		param.reserved[1] = 0;
		param.reserved[2] = 0;
		param.reserved[3] = 0;
		param.budgetMode = 2;
		if (bgdlClientInit(&param) >= 0) {
			state->connected = true;
			bgdlClientRollbackBatch();
		}
	}
	s_bgdlState = state;
}

DcBgdlClientGuard::~DcBgdlClientGuard()
{
	DcBgdlClientState *state = s_bgdlState;
	if (state != NULL) {
		if (state->connected) {
			bgdlClientCommitBatch();
			state->connected = false;
			bgdlClientTerm();
		}
		delete state;
		s_bgdlState = NULL;
	}
}

int dcBgdlRequestDownload(const char *url, const char *productId, const char *iconPath,
			  const char *sigPath, const char *titleName, bool flag)
{
	if (s_bgdlState == NULL)
		return DAILYCHECKER_ERROR_NOT_INITIALIZED;
	if (url == NULL || url[0] == '\0')
		return DAILYCHECKER_ERROR_INVALID_ARG;
	if (productId == NULL || productId[0] == '\0')
		return DAILYCHECKER_ERROR_INVALID_ARG;

	BgdlContentInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	SceInt32 taskId = -1;

	DcBgdlDownloadReqLayout req;
	sce_paf_memset(&req, 0, sizeof(req));
	sce_paf_strncpy(req.url, url, 0x7FF);
	sce_paf_strncpy(req.contentId, productId, 0x33);
	sce_paf_strncpy(req.iconPath, iconPath, 0xFF);
	sce_paf_strncpy(req.sigPath, sigPath, 0x7F);
	sce_paf_strncpy(req.titleName, titleName, 0x100);
	req.type = 5;
	req.flags |= 2u;
	if (flag)
		req.flags |= 0x20u;
	else
		req.flags &= ~0x20u;

	int ret = bgdlClientRequestDownload(reinterpret_cast<const BgdlDownloadReq *>(&req),
					    &info, &taskId);
	if (ret >= 0)
		return 0;
	return ret;
}

int dcBgdlCheckFreeSlots(void)
{
	if (s_bgdlState == NULL)
		return DAILYCHECKER_ERROR_NOT_INITIALIZED;
	SceUInt32 outVal = 0;
	int ret = bgdlClientCheckFreeSlots(&outVal);
	if (ret >= 0)
		ret = 0;
	if (ret == BGDL_ERROR_NO_JOB)
		return DAILYCHECKER_ERROR_NO_JOB;
	return ret;
}

int dcBgdlCheckDuplicate(const char *titleId)
{
	if (s_bgdlState == NULL)
		return DAILYCHECKER_ERROR_NOT_INITIALIZED;
	if (titleId == NULL || titleId[0] == '\0')
		return DAILYCHECKER_ERROR_INVALID_ARG;

	SceUInt32 count = 0;
	BgdlTaskListItem items[32];
	int ret = bgdlClientListTasksByState(32, 0, &count, items);
	if (ret < 0)
		return ret;

	for (SceUInt32 i = 0; i < count; ++i) {
		BgdlDownloadReq req;
		sce_paf_memset(&req, 0, sizeof(req));
		ret = bgdlClientGetTaskDetail(1, items[i].taskId, &req);
		if (ret < 0)
			return ret;
		size_t len = sce_paf_strlen(titleId);
		if (sce_paf_strncmp(titleId, req.url, len) == 0)
			return DAILYCHECKER_ERROR_DUPLICATE;
	}
	return 0;
}

int dcBgdlCheckTitle(const char *titleId, const char *productId, const char *iconPath,
		     const char *titleName)
{
	if (s_bgdlState == NULL)
		return DAILYCHECKER_ERROR_NOT_INITIALIZED;
	if (titleId == NULL || titleId[0] == '\0')
		return DAILYCHECKER_ERROR_INVALID_ARG;
	if (productId == NULL || productId[0] == '\0')
		return DAILYCHECKER_ERROR_INVALID_ARG;
	if (titleName == NULL || titleName[0] == '\0')
		return DAILYCHECKER_ERROR_INVALID_ARG;

	DcBgdlCheckTitleReq req;
	sce_paf_memset(&req, 0, sizeof(req));
	req.reserved = 0;
	req.type = 5;
	sce_paf_strncpy(req.titleId, titleId, 0xD);
	sce_paf_strncpy(req.productId, productId, 0x33);
	sce_paf_strncpy(req.titleName, titleName, 0x100);
	if (iconPath != NULL && iconPath[0] != '\0')
		sce_paf_strncpy(req.iconPath, iconPath, 0xFF);

	int ret = bgdlClientCheckTitleEx(&req);
	if (ret >= 0)
		return 0;
	return ret;
}
