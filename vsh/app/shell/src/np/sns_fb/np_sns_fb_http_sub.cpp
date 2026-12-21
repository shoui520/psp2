/*
 * np_sns_fb_http_sub.cpp
 * HTTP/JSON client sub-module init/term/abort helpers for SceNpSnsFb
 * (3.650.011-CEX: 0x8133AF1E, 0x8133C6FC..0x8133C811, 0x8133C964,
 *  0x813F92F2, 0x813FA10C..0x813FA1C1, 0x813FA2B4).
 */
#include "np_sns_fb_internal.h"
#include <kernel/threadmgr.h>

extern "C" int sceHttpAbortRequest(int reqId);
extern int npSnsFbMapSysError(int err);

namespace {

struct SnsFbHttpSubConfig {
	int tmplId;			/* +0x00 */
	sce::Np::SnsFb::AllocFn alloc;	/* +0x04 */
	sce::Np::SnsFb::FreeFn free;	/* +0x08 */
	int reserved;			/* +0x0C */
};

struct SnsFbJsonClientConfig {
	int tmplId;			/* +0x00 */
	const char *appKey;		/* +0x04 */
	const char *appSecret;		/* +0x08 */
	sce::Np::SnsFb::AllocFn alloc;	/* +0x0C */
	sce::Np::SnsFb::FreeFn free;	/* +0x10 */
	SceUInt32 flags;		/* +0x14 */
};

struct SnsFbJsonRequestParams {
	const char *appKey;		/* +0x00 */
	const char *appSecret;		/* +0x04 */
	SceUInt32 flags;		/* +0x08 */
	int tmplId;			/* +0x0C */
};

struct SnsFbJsonClientHandle {
	SceKernelLwMutexWork mutex;	/* +0x00 */
	unsigned char aborted;		/* +0x20 */
	unsigned char active;		/* +0x21 */
	unsigned char pad[2];		/* +0x22 */
	int reserved;			/* +0x24 */
	int httpReqId;			/* +0x28 */
};

struct SnsFbHttpReqHandle {
	SnsFbJsonClientHandle *json;	/* +0x00 */
	int reserved;			/* +0x04 */
	SceKernelLwMutexWork mutex;	/* +0x08 */
	unsigned char aborted;		/* +0x28 */
};

static struct {
	unsigned char initialized;
	unsigned char pad[3];
	int tmplId;
	sce::Np::SnsFb::AllocFn alloc;
	sce::Np::SnsFb::FreeFn free;
} s_httpSubState;

struct SnsFbFeedClientHandle {
	SnsFbJsonClientHandle *json;	/* +0x00 */
	int reserved;			/* +0x04 */
	SceKernelLwMutexWork mutex;	/* +0x08 */
	unsigned char aborted;		/* +0x28 */
};

} /* namespace */

int g_snsFbHttpSubTmplId = 0;		/* 0x815468B0 */
int g_snsFbJsonSubTmplId = 0;		/* 0x815468AC */
int g_snsFbHttpReqSubInit = 0;		/* 0x8154684C */

static __attribute__((noinline)) int httpSubCheckInit(void)
{
	if (s_httpSubState.initialized != 0) {
		return 0;
	}
	return NP_SNS_FB_ERROR_NOT_INITIALIZED;
}

static __attribute__((noinline)) void httpSubBuildJsonCfg(SnsFbJsonClientConfig *out, const SnsFbJsonRequestParams *params)
{
	sceClibMemset(out, 0, sizeof(*out));
	out->tmplId = s_httpSubState.tmplId;
	out->alloc = s_httpSubState.alloc;
	out->free = s_httpSubState.free;
	if (params != NULL) {
		out->appKey = params->appKey;
		out->appSecret = params->appSecret;
		out->flags = params->flags;
		if (params->tmplId != 0) {
			out->tmplId = params->tmplId;
		}
	}
}

extern "C" __attribute__((noinline)) int npSnsFbJsonClientDestroy(const void *cfg, void *handle);

extern "C" int npSnsFbFeedClientCreate(void **outClient)
{
	int ret = httpSubCheckInit();
	if (ret < 0) {
		return ret;
	}
	SnsFbFeedClientHandle *client = static_cast<SnsFbFeedClientHandle *>(
		sce::Np::SnsFb::snsFbMalloc(sizeof(SnsFbFeedClientHandle)));
	if (client == NULL) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(client, 0, sizeof(*client));
	ret = sceKernelCreateLwMutex(&client->mutex, "fblib", 2, 0, NULL);
	if (ret >= 0) {
		client->aborted = 0;
		*outClient = client;
		return 0;
	}
	sce::Np::SnsFb::snsFbFree(client);
	return ret;
}

extern "C" int npSnsFbFeedClientDestroy(void *handle)
{
	SnsFbFeedClientHandle *client = static_cast<SnsFbFeedClientHandle *>(handle);
	int ret = httpSubCheckInit();
	if (ret < 0) {
		return ret;
	}
	if (client->json != NULL) {
		SnsFbJsonClientConfig cfg;
		httpSubBuildJsonCfg(&cfg, NULL);
		npSnsFbJsonClientDestroy(&cfg, client->json);
	}
	sceKernelDeleteLwMutex(&client->mutex);
	sce::Np::SnsFb::snsFbFree(client);
	return 0;
}

extern "C" int npSnsFbJsonClientCreate(const void *cfg, void **outClient)
{
	const SnsFbJsonClientConfig *jcfg = static_cast<const SnsFbJsonClientConfig *>(cfg);
	if (jcfg == NULL || jcfg->alloc == NULL || jcfg->free == NULL || outClient == NULL) {
		return 22;
	}
	SnsFbJsonClientHandle *client =
		static_cast<SnsFbJsonClientHandle *>(jcfg->alloc(sizeof(SnsFbJsonClientHandle)));
	if (client == NULL) {
		*outClient = NULL;
		return 12;
	}
	int ret = sceKernelCreateLwMutex(&client->mutex, "fblib", 2, 0, NULL);
	if (ret != 0) {
		jcfg->free(client);
		client = NULL;
	} else {
		client->active = 0;
		client->aborted = 0;
		client->reserved = 0;
		client->httpReqId = 0;
	}
	*outClient = client;
	return ret;
}

extern "C" __attribute__((noinline)) int npSnsFbJsonClientDestroy(const void *cfg, void *handle)
{
	const SnsFbJsonClientConfig *jcfg = static_cast<const SnsFbJsonClientConfig *>(cfg);
	SnsFbJsonClientHandle *client = static_cast<SnsFbJsonClientHandle *>(handle);
	if (jcfg == NULL || jcfg->free == NULL || client == NULL) {
		return 22;
	}
	int ret = sceKernelDeleteLwMutex(&client->mutex);
	if (ret != 0) {
		return ret;
	}
	jcfg->free(client);
	return ret;
}

extern "C" __attribute__((noinline)) int npSnsFbJsonClientAbort(const void *cfg, void *handle)
{
	SnsFbJsonClientHandle *client = static_cast<SnsFbJsonClientHandle *>(handle);
	if (cfg == NULL || client == NULL) {
		return 22;
	}
	int ret = sceKernelLockLwMutex(&client->mutex, 1, NULL);
	if (ret != 0) {
		return ret;
	}
	unsigned char wasActive = client->active;
	client->aborted = 1;
	if (wasActive != 0) {
		ret = sceHttpAbortRequest(client->httpReqId);
	}
	sceKernelUnlockLwMutex(&client->mutex, 1);
	return ret;
}

extern "C" int npSnsFbHttpSubInit(const void *cfg)
{
	const SnsFbHttpSubConfig *subCfg = static_cast<const SnsFbHttpSubConfig *>(cfg);
	if (s_httpSubState.initialized != 0) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	s_httpSubState.tmplId = subCfg->tmplId;
	s_httpSubState.alloc = subCfg->alloc;
	s_httpSubState.free = subCfg->free;
	s_httpSubState.initialized = 1;
	return 0;
}

extern "C" int npSnsFbHttpSubTerm(void)
{
	if (s_httpSubState.initialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	sceClibMemset(&s_httpSubState, 0, sizeof(s_httpSubState));
	s_httpSubState.initialized = 0;
	return 0;
}

static __attribute__((noinline)) int httpReqAbortInternal(SnsFbHttpReqHandle *req)
{
	int ret = httpSubCheckInit();
	if (ret < 0) {
		return ret;
	}
	ret = sceKernelLockLwMutex(&req->mutex, 1, NULL);
	if (ret < 0) {
		return ret;
	}
	if (req->aborted == 0) {
		SnsFbJsonClientConfig cfg;
		httpSubBuildJsonCfg(&cfg, NULL);
		if (req->json != NULL) {
			npSnsFbJsonClientAbort(&cfg, req->json);
		}
		req->aborted = 1;
	}
	sceKernelUnlockLwMutex(&req->mutex, 1);
	return 0;
}

int npSnsFbAbortSubA(int handle)
{
	if (g_snsFbHttpSubTmplId == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (handle == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbMapSysError(httpReqAbortInternal(reinterpret_cast<SnsFbHttpReqHandle *>(handle)));
}

int npSnsFbAbortSubD(int handle)
{
	if (g_snsFbHttpReqSubInit == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (handle == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return sceHttpAbortRequest(handle);
}
