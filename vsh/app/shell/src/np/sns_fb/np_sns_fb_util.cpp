/*
 * np_sns_fb_util.cpp
 * Error mappers and sub-module init/term/abort wrappers for SceNpSnsFb
 * (3.650.011-CEX: 0x8133C2FC..0x8133C46F, 0x8133C6FC..0x8133C811).
 */
#include "np_sns_fb_internal.h"

extern "C" {
extern int npSnsFbJsonClientAbort(const void *cfg, void *handle);
extern int npSnsFbHttpSubInit(const void *cfg);
extern int npSnsFbHttpSubTerm(void);
}
extern int npAccountAbortRequest(int reqId);

static int s_subCTmplId = 0;
static int s_subATmplId = 0;

struct SnsFbSubAConfig {
	int tmplId;			/* +0x00 */
	sce::Np::SnsFb::AllocFn alloc;	/* +0x04 */
	sce::Np::SnsFb::FreeFn free;	/* +0x08 */
};

struct SnsFbSubCConfig {
	int tmplId;			/* +0x00 */
	const char *appKey;		/* +0x04 */
	const char *appSecret;		/* +0x08 */
	sce::Np::SnsFb::AllocFn alloc;	/* +0x0C */
	sce::Np::SnsFb::FreeFn free;	/* +0x10 */
	SceUInt32 flags;		/* +0x14 */
};

int npSnsFbAbortSubB(int reqId)
{
	if (reqId == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npAccountAbortRequest(reqId);
}

int npSnsFbMapHttpError(int statusCode)
{
	if (statusCode == 0) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	switch (statusCode) {
	case 2:
	case 455:
		return -2141875189;	/* 0x8055940B */
	case 102:
		return -2141875191;	/* 0x80559409 */
	case 400:
	case 401:
		return -2141875190;	/* 0x8055940A */
	case 402:
	case 403:
		return -2141875176;	/* 0x80559418 */
	case 404:
		return -2141875180;	/* 0x80559414 */
	case 405:
		return -2141875179;	/* 0x80559415 */
	case 406:
		return -2141875178;	/* 0x80559416 */
	case 407:
		return -2141875177;	/* 0x80559417 */
	default:
		if (statusCode >= 400 && statusCode <= 449) {
			return -2141875176;	/* 0x80559418 */
		}
		return -2141875189;	/* 0x8055940B */
	}
}

__attribute__((noinline)) int npSnsFbMapSysError(int err)
{
	if (err == 0) {
		return 0;
	}
	if (err >= 0) {
		switch (err) {
		case 12:
			return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
		case 22:
			return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
		case 140:
			return NP_SNS_FB_ERROR_ABORTED;
		default:
			return NP_SNS_FB_ERROR_INTERNAL;
		}
	}
	if (((static_cast<unsigned int>(err) >> 16) & 0xFFFu) == 0x85u) {
		return -2141875181;	/* 0x80559413 */
	}
	return err;
}

int npSnsFbSubInitC(int tmplId)
{
	if (s_subCTmplId != 0) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	s_subCTmplId = tmplId;
	return 0;
}

int npSnsFbSubTermC(void)
{
	if (s_subCTmplId == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	s_subCTmplId = 0;
	return 0;
}

int npSnsFbAbortSubC(void *handle)
{
	if (s_subCTmplId == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (handle == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	SnsFbSubCConfig cfg;
	sceClibMemset(&cfg, 0, sizeof(cfg));
	cfg.tmplId = s_subCTmplId;
	cfg.alloc = sce::Np::SnsFb::snsFbMalloc;
	cfg.free = sce::Np::SnsFb::snsFbFree;
	return npSnsFbMapSysError(npSnsFbJsonClientAbort(&cfg, handle));
}

int npSnsFbSubInitA(int tmplId)
{
	if (s_subATmplId != 0) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	SnsFbSubAConfig cfg;
	cfg.tmplId = tmplId;
	cfg.alloc = sce::Np::SnsFb::snsFbMalloc;
	cfg.free = sce::Np::SnsFb::snsFbFree;
	int ret = npSnsFbMapSysError(npSnsFbHttpSubInit(&cfg));
	if (ret >= 0) {
		s_subATmplId = tmplId;
		return 0;
	}
	return ret;
}

int npSnsFbSubTermA(void)
{
	if (s_subATmplId == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	npSnsFbMapSysError(npSnsFbHttpSubTerm());
	s_subATmplId = 0;
	return 0;
}
