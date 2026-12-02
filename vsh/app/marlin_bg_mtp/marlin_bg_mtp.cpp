/*
 * SceMarlinBgMtp (vs0:app/NPXS10029/eboot.bin): background application bridging SceShell's
 * SceMtpMlnSvc IPMI service and libmarlin.suprx. Synchronizes on "SceMarlinBgAppMsgProcEvent",
 * transfers request/response buffers in 1024-byte chunks over IPMI, processes Marlin messages,
 * and tears down on AppMgr quit or stop event flag bit.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "mtp_marlin_client.h"

struct SceAppMgrAppEvent {
	SceInt32 event;
	SceUID appId;
	SceUInt8 param[56];
};

struct MlnBuffer {
	uint32_t size;
	uint8_t *data;
};

struct MlnApiKind {
	int32_t type;
	void *remote;
	MlnBuffer *address;
};

struct MlnApiObject;
struct MlnApiNode;

extern "C" {
void *sce_paf_malloc(size_t size);
void sce_paf_free(void *ptr);

int sceAppMgrReceiveEventNum(int *eventNum);
int sceAppMgrReceiveEvent(SceAppMgrAppEvent *event);
int sceAppMgrDestroyAppByName(const char *name);

int SceMarlin_83B44D33(void *memory, uint32_t memorySize, void *secureMemory,
		       uint32_t secureMemorySize);
int SceMarlin_9CD4CE1E(MlnApiKind *kind, MlnApiObject **out, void **status);
int SceMarlin_0166ACC1(MlnApiObject *object, MlnBuffer *message, MlnApiNode **results,
		       MlnBuffer **response);
int SceMarlin_9609E2DF(MlnBuffer *buffer);
int SceMarlin_45B29121(MlnApiNode *list);
int SceMarlin_8FEB4F94(MlnApiObject *object);
int SceMarlin_C76DA6C0(void);

/* Static PAF global heap configuration and main thread priority */
SceUInt32 global_heap_size = 0x300000;
SceInt32 sce_paf_is_common_dialog_mode = 0;
SceInt32 global_heap_alignment = 0;
SceInt32 global_heap_disable_assert_on_alloc_failure = 0;

extern const int sceUserMainThreadPriority = 0x10000114;
}

namespace {

enum {
	INIT_FLAG_IPMI = 1 << 0,
	INIT_FLAG_MODULE = 1 << 1,
	INIT_FLAG_MARLIN = 1 << 2,

	MARLIN_FLAG_INITIALIZED = 1 << 0,
	MARLIN_FLAG_HANDLE_CREATED = 1 << 1,

	MARLIN_MEM_SIZE = 0x100000,
	MARLIN_ERROR_BASE = (int)0x80104200,
	MARLIN_BG_ERR_NO_MEMORY = 0x101,
	MARLIN_BG_ERR_INVALID_PARAM = 0x102,

	EVF_ATTR_MULTI_OPENABLE = 0x1080,
	EVF_BIT_REQUEST = 0x01,
	EVF_BIT_DONE = 0x02,
	EVF_BIT_READY = 0x04,
	EVF_BIT_ERROR = 0x08,
	EVF_BIT_STOP = 0x10,
	EVF_WAIT_OR_CLEAR_ALL = 0x03,

	INFO_TYPE_RESP_SIZE = 1,
	INFO_TYPE_REQ_SIZE = 2,
	INFO_TYPE_RESP_DATA = 3,
	INFO_TYPE_REQ_DATA = 4,

	IPMI_CHUNK_SIZE = 0x400,
	LOOP_DELAY_US = 200000,
	APPMGR_EVENT_ON_QUIT = 0x20000001
};

SceUID g_marlinModId = -1;
uint32_t g_initFlags = 0;
void *g_marlinMem = NULL;
void *g_marlinSecMem = NULL;
MlnApiKind g_marlinKind = { 1, NULL, NULL };
MlnApiObject *g_marlinHandle = NULL;
uint32_t g_marlinInitFlags = 0;
MtpMarlinClient g_mtpClient;

int ipmiInit()
{
	return g_mtpClient.Initialize();
}

int ipmiTerm()
{
	return g_mtpClient.Finalize();
}

int ipmiGetInfo(uint32_t type, uint32_t size, uint32_t offset, void *buf, uint32_t *outSize)
{
	return g_mtpClient.GetInfo(type, size, offset, buf, outSize);
}

int ipmiSetInfo(uint32_t type, uint32_t offset, const void *buf, uint32_t size)
{
	return g_mtpClient.SetInfo(type, offset, buf, size);
}

inline int convertMarlinError(int err)
{
	if (err != 0)
		err |= MARLIN_ERROR_BASE;
	return err;
}

int marlinInit()
{
	g_marlinMem = sce_paf_malloc(MARLIN_MEM_SIZE);
	if (g_marlinMem == NULL)
		return MARLIN_BG_ERR_NO_MEMORY;

	g_marlinSecMem = sce_paf_malloc(MARLIN_MEM_SIZE);
	if (g_marlinSecMem == NULL)
		return MARLIN_BG_ERR_NO_MEMORY;

	int ret = convertMarlinError(
		SceMarlin_83B44D33(g_marlinMem, MARLIN_MEM_SIZE, g_marlinSecMem, MARLIN_MEM_SIZE));
	if (ret != 0)
		return ret;
	g_marlinInitFlags |= MARLIN_FLAG_INITIALIZED;

	ret = convertMarlinError(SceMarlin_9CD4CE1E(&g_marlinKind, &g_marlinHandle, NULL));
	if (ret != 0)
		return ret;
	g_marlinInitFlags |= MARLIN_FLAG_HANDLE_CREATED;

	return 0;
}

int marlinProcess(MlnBuffer *request, MlnApiNode **results, MlnBuffer **response)
{
	if (request == NULL || results == NULL || response == NULL)
		return MARLIN_BG_ERR_INVALID_PARAM;

	MlnApiNode *node = NULL;
	MlnBuffer *resp = NULL;
	int ret = convertMarlinError(SceMarlin_0166ACC1(g_marlinHandle, request, &node, &resp));
	if (ret == 0) {
		*results = node;
		*response = resp;
	} else {
		if (node != NULL)
			SceMarlin_45B29121(node);
		if (resp != NULL)
			SceMarlin_9609E2DF(resp);
	}
	return ret;
}

int marlinTerm()
{
	if ((g_marlinInitFlags & MARLIN_FLAG_HANDLE_CREATED) != 0)
		SceMarlin_8FEB4F94(g_marlinHandle);
	if ((g_marlinInitFlags & MARLIN_FLAG_INITIALIZED) != 0)
		SceMarlin_C76DA6C0();
	if (g_marlinMem != NULL)
		sce_paf_free(g_marlinMem);
	if (g_marlinSecMem != NULL)
		sce_paf_free(g_marlinSecMem);
	return 0;
}

int initServices()
{
	int status;
	int ret = 0;

	if ((g_initFlags & INIT_FLAG_IPMI) == 0) {
		ret = ipmiInit();
		if (ret != 0)
			return ret;
		g_initFlags |= INIT_FLAG_IPMI;
	}

	if ((g_initFlags & INIT_FLAG_MODULE) == 0) {
		SceUID modid = sceKernelLoadStartModule("vs0:vsh/common/libmarlin.suprx",
							0, NULL, 0, NULL, &status);
		g_marlinModId = modid;
		if (modid < 0)
			return modid;
		g_initFlags |= INIT_FLAG_MODULE;
	}

	if ((g_initFlags & INIT_FLAG_MARLIN) == 0) {
		ret = marlinInit();
		if (ret == 0)
			g_initFlags |= INIT_FLAG_MARLIN;
	}

	return ret;
}

} /* namespace */

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	int errCode = 0;
	SceUID evf = sceKernelOpenEventFlag("SceMarlinBgAppMsgProcEvent");
	if (evf < 0) {
		evf = sceKernelCreateEventFlag("SceMarlinBgAppMsgProcEvent",
					       EVF_ATTR_MULTI_OPENABLE, 0, NULL);
		if (evf < 0) {
			errCode = evf;
			goto cleanup;
		}
	}

	errCode = sceKernelClearEventFlag(evf, 0);
	if (errCode != 0)
		goto cleanup;

	errCode = initServices();
	if (errCode != 0)
		goto cleanup;

	errCode = sceKernelSetEventFlag(evf, EVF_BIT_READY);
	if (errCode != 0)
		goto cleanup;

	for (;;) {
		int eventNum;
		sceAppMgrReceiveEventNum(&eventNum);
		if (eventNum > 0) {
			bool quit = false;
			for (int i = 0; i < eventNum; i++) {
				SceAppMgrAppEvent event;
				sceAppMgrReceiveEvent(&event);
				if (event.event == APPMGR_EVENT_ON_QUIT) {
					quit = true;
					break;
				}
			}
			if (quit)
				break;
		}

		SceUInt32 outBits;
		errCode = sceKernelWaitEventFlag(evf, EVF_BIT_REQUEST | EVF_BIT_STOP,
						 EVF_WAIT_OR_CLEAR_ALL, &outBits, NULL);
		if (errCode != 0 || (outBits & EVF_BIT_STOP) != 0)
			break;

		MlnBuffer *resp = NULL;
		uint32_t dataSize = 0;
		uint32_t readOutSize = 0;
		MlnApiNode *results = NULL;

		initServices();

		int ret = ipmiGetInfo(INFO_TYPE_REQ_SIZE, sizeof(dataSize), 0,
				      &dataSize, &readOutSize);
		if (ret == 0) {
			uint8_t *reqBuf = static_cast<uint8_t *>(sce_paf_malloc(dataSize));
			if (reqBuf != NULL) {
				uint32_t offset = 0;
				while (offset < dataSize) {
					uint32_t chunk = dataSize - offset;
					if (chunk > IPMI_CHUNK_SIZE)
						chunk = IPMI_CHUNK_SIZE;
					ret = ipmiGetInfo(INFO_TYPE_REQ_DATA, chunk, offset,
							  reqBuf + offset, &readOutSize);
					if (ret != 0)
						break;
					offset += chunk;
				}

				if (ret == 0) {
					MlnBuffer req;
					req.size = dataSize;
					req.data = reqBuf;
					ret = marlinProcess(&req, &results, &resp);
					if (ret == 0) {
						ret = ipmiSetInfo(INFO_TYPE_RESP_SIZE, 0,
								  resp, sizeof(resp->size));
						if (ret == 0) {
							dataSize = resp->size;
							uint32_t outOff = 0;
							while (outOff < dataSize) {
								uint32_t chunk = dataSize - outOff;
								if (chunk > IPMI_CHUNK_SIZE)
									chunk = IPMI_CHUNK_SIZE;
								ret = ipmiSetInfo(
									INFO_TYPE_RESP_DATA, outOff,
									resp->data + outOff, chunk);
								if (ret != 0)
									break;
								outOff += chunk;
							}
						}
					}
				}
				sce_paf_free(reqBuf);
			} else {
				ret = MARLIN_BG_ERR_NO_MEMORY;
			}
		}

		if (resp != NULL)
			SceMarlin_9609E2DF(resp);
		if (results != NULL)
			SceMarlin_45B29121(results);

		errCode = ret;
		if (ret != 0)
			break;

		errCode = sceKernelSetEventFlag(evf, EVF_BIT_DONE);
		if (errCode != 0)
			break;

		sceKernelDelayThread(LOOP_DELAY_US);
	}

cleanup:
	if (errCode != 0) {
		ipmiSetInfo(INFO_TYPE_RESP_DATA, 0, &errCode, sizeof(errCode));
		sceKernelSetEventFlag(evf, EVF_BIT_ERROR);
	}

	if ((g_initFlags & INIT_FLAG_MARLIN) != 0) {
		marlinTerm();
		g_initFlags &= ~INIT_FLAG_MARLIN;
	}
	if ((g_initFlags & INIT_FLAG_MODULE) != 0) {
		int status;
		sceKernelStopUnloadModule(g_marlinModId, 0, NULL, 0, NULL, &status);
		g_initFlags &= ~INIT_FLAG_MODULE;
	}
	if ((g_initFlags & INIT_FLAG_IPMI) != 0) {
		ipmiTerm();
		g_initFlags &= ~INIT_FLAG_IPMI;
	}

	sceAppMgrDestroyAppByName(NULL);
	return 0;
}
