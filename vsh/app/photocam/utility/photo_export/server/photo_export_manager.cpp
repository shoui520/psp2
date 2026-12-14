/*
 * ScePhotoExport session list, AppUtil photo mount/umount, conversion job dispatch, and IPMI
 * method routing.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/stdlib.h>
#include <std/string.h>
#include <libkernel/libkernel.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include "photo_export.h"

struct SceAppUtilInitParam {
	SceSize workBufSize;
	uint8_t reserved[60];
};

struct SceAppUtilBootParam {
	uint32_t attr;
	uint32_t appVersion;
	uint8_t reserved[32];
};

extern "C" {
int sceAppUtilInit(const SceAppUtilInitParam *initParam, SceAppUtilBootParam *bootParam);
int sceAppUtilShutdown(void);
int sceAppUtilPhotoMount(void);
int sceAppUtilPhotoUmount(void);
}

using namespace paf;

namespace {

enum {
	PHOTO_EXPORT_MAX_SESSIONS = 10,
	PHOTO_EXPORT_HEAP_SIZE = 0xA00000
};

struct PhotoExportStartHeader {
	int32_t orientation;
	int32_t fileType;
};

list<PhotoExportSession *> g_sessions;
PhotoExportPerfTimer g_perfTimer("PhotoExportMain");
void *g_heapMem;
memory::HeapAllocator *g_heap;

} /* namespace */

int32_t photoExportGetSessionCount()
{
	return (int32_t)g_sessions.size();
}

PhotoExportSession *photoExportFindSession(IPMI::Session *session)
{
	for (list<PhotoExportSession *>::iterator it = g_sessions.begin();
	     it != g_sessions.end(); ++it) {
		if ((*it)->session == session)
			return *it;
	}
	return NULL;
}

int32_t photoExportCreateSession(PhotoExportSession **outSession)
{
	if (g_sessions.size() >= PHOTO_EXPORT_MAX_SESSIONS)
		return PHOTO_EXPORT_ERR_MAX_SESSIONS;

	PhotoExportSession *entry = new PhotoExportSession();
	if (entry == NULL)
		return PHOTO_EXPORT_ERR_INTERNAL;

	entry->session = NULL;
	g_sessions.push_back(entry);
	*outSession = entry;
	return 0;
}

void photoExportDestroySession(PhotoExportSession *session)
{
	for (list<PhotoExportSession *>::iterator it = g_sessions.begin();
	     it != g_sessions.end(); ++it) {
		if (*it == session) {
			if (session->session != NULL)
				sce_paf_free((*it)->session);
			delete session;
			g_sessions.erase(it);
			return;
		}
	}
}

int32_t photoExportInitAppUtil()
{
	SceAppUtilInitParam initParam;
	SceAppUtilBootParam bootParam;
	sceClibMemset(&initParam, 0, sizeof(initParam));
	sceClibMemset(&bootParam, 0, sizeof(bootParam));
	sceAppUtilInit(&initParam, &bootParam);
	sceAppUtilPhotoMount();
	return 0;
}

int32_t photoExportTermAppUtil()
{
	while (g_sessions.size() != 0) {
		PhotoExportSession *entry = g_sessions.front();
		g_sessions.pop_front();
		photoExportDestroySession(entry);
	}
	sceAppUtilPhotoUmount();
	return sceAppUtilShutdown();
}

int32_t photoExportCancelSession(IPMI::Session *session)
{
	PhotoExportSession *entry = photoExportFindSession(session);
	if (entry == NULL)
		return PHOTO_EXPORT_ERR_INTERNAL;

	if (entry->job.get() != NULL)
		entry->job->Cancel();
	return 0;
}

int32_t photoExportStartConvert(IPMI::Session *session, int32_t requestId, const char *srcPath,
				const char *dstPath, int32_t orientation, int32_t fileType)
{
	PhotoExportSession *entry = photoExportFindSession(session);
	if (entry == NULL)
		return PHOTO_EXPORT_ERR_INTERNAL;

	entry->requestId = requestId;
	g_heapMem = sce_paf_malloc(PHOTO_EXPORT_HEAP_SIZE);
	if (g_heapMem != NULL)
		g_heap = new memory::HeapAllocator(g_heapMem, PHOTO_EXPORT_HEAP_SIZE,
						   "ScePhotoExportHeap", NULL);
	else
		g_heap = NULL;

	common::SharedPtr<job::JobItem> jobItem(
		new ConvertDxt1Job(entry, string(srcPath), string(dstPath), orientation, fileType,
				   photoExportOnConvertFinished, g_heap));
	entry->job = jobItem;
	return job::JobQueue::default_queue->Enqueue(jobItem);
}

void photoExportOnConvertFinished(PhotoExportSession *session, int32_t result,
				  PhotoExportConvertResult convertResult)
{
	PhotoExportSession *entry = photoExportFindSession(session->session);
	if (entry != NULL) {
		photoExportRespondResult(session->session, session->requestId, result,
					 &convertResult);
		entry->job.reset();
	}

	if (g_heap != NULL) {
		delete g_heap;
		g_heap = NULL;
	}
	if (g_heapMem != NULL) {
		sce_paf_free(g_heapMem);
		g_heapMem = NULL;
	}
}

int32_t photoExportRespondResult(IPMI::Session *session, int32_t requestId, int32_t result,
				 const PhotoExportConvertResult *convertResult)
{
	IPMI::DataInfo outInfo;
	outInfo.pData = convertResult;
	outInfo.dataSize = sizeof(*convertResult);
	return session->respondToAsyncMethodRequest(PHOTO_EXPORT_METHOD_RESULT, requestId, result,
						    &outInfo, 1);
}

int32_t photoExportDispatchSync(IPMI::Session *session, SceUInt32 methodId,
				const IPMI::DataInfo *pInList, SceUInt32 inCount,
				IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	(void)pInList;
	(void)inCount;

	if (methodId != PHOTO_EXPORT_METHOD_CANCEL)
		return IPMI_ERR_UNSUPPORTED_METHOD;
	int32_t ret = photoExportCancelSession(session);
	return session->respondToSyncMethodRequest(ret, pOutList, outCount);
}

int32_t photoExportDispatchAsync(IPMI::Session *session, SceUInt32 requestId, SceUInt32 methodId,
				 const IPMI::DataInfo *pInList, SceUInt32 inCount)
{
	(void)inCount;

	if (methodId != PHOTO_EXPORT_METHOD_START)
		return IPMI_ERR_UNSUPPORTED_METHOD;

	const PhotoExportStartHeader *hdr =
		static_cast<const PhotoExportStartHeader *>(pInList[0].pData);
	const char *srcPath = static_cast<const char *>(pInList[1].pData);
	const char *dstPath = static_cast<const char *>(pInList[2].pData);
	return photoExportStartConvert(session, (int32_t)requestId, srcPath, dstPath,
				       hdr->orientation, hdr->fileType);
}
