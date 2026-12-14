/*
 * ScePhotoExport (vs0:app/NPXS10023/eboot.bin): internal server, job, and timing types.
 */
#ifndef VSH_APP_PHOTO_EXPORT_H
#define VSH_APP_PHOTO_EXPORT_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <job/job.h>
#include <image/image.h>
#include <allocator/heap_allocator.h>
#include <std/string>
#include <common/shared_ptr.h>
#include "../../../../../lowlayer/src/ipmi/server.h"

enum {
	PHOTO_EXPORT_METHOD_CANCEL = 0x23460000,
	PHOTO_EXPORT_METHOD_START = 0x23460001,
	PHOTO_EXPORT_METHOD_RESULT = 0x23460002,

	PHOTO_EXPORT_ERR_NOT_FOUND = (int)0x80105901,
	PHOTO_EXPORT_ERR_FORMAT = (int)0x80105902,
	PHOTO_EXPORT_ERR_UNSUPPORTED = (int)0x80105903,
	PHOTO_EXPORT_ERR_NOMEM = (int)0x80105904,
	PHOTO_EXPORT_ERR_REFUSED = (int)0x80105905,
	PHOTO_EXPORT_ERR_INTERNAL = (int)0x80105907,
	PHOTO_EXPORT_ERR_BUSY = (int)0x80105990,
	PHOTO_EXPORT_ERR_NOT_INIT = (int)0x80105991,
	PHOTO_EXPORT_ERR_FAILED = (int)0x80105992,
	PHOTO_EXPORT_ERR_MAX_SESSIONS = (int)0x80105606,

	IPMI_ERR_NO_MEMORY = (int)0x8002050C,
	IPMI_ERR_UNSUPPORTED_METHOD = (int)0x800205C1
};

struct PhotoExportConvertResult {
	int32_t imageWidth;
	int32_t imageHeight;
	int32_t texWidth;
	int32_t texHeight;
};

struct PhotoExportSession {
	IPMI::Session *session;
	int32_t requestId;
	paf::common::SharedPtr<paf::job::JobItem> job;

	__attribute__((always_inline)) ~PhotoExportSession() {}
};

typedef void (*PhotoExportCompleteCallback)(PhotoExportSession *session, int32_t result,
					    PhotoExportConvertResult convertResult);

class PhotoExportPerfTimer {
public:
	explicit PhotoExportPerfTimer(const char *name);
	~PhotoExportPerfTimer();

	void Start();
	void End();
	void Mark(uint32_t slot);
	void Print();

private:
	const char *m_name;
	SceUInt64 m_startTime;
	SceUInt64 m_endTime;
	SceUInt64 m_lastMarkTime;
	SceUInt64 m_laps[10];
};

class ConvertDxt1Job : public paf::job::JobItem {
public:
	ConvertDxt1Job(PhotoExportSession *session, const paf::string &srcPath,
		       const paf::string &dstPath, int32_t orientation, int32_t fileType,
		       PhotoExportCompleteCallback callback, paf::memory::HeapAllocator *heap);
	virtual ~ConvertDxt1Job();

	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

private:
	static bool isCanceledCb(void *userdata);
	paf::image::ImageExtent calcResizeExtent(const paf::image::ImageExtent &origExtent,
						 paf::image::ImageFormat format);
	int32_t getMpoImageOffset(paf::string path, int64_t *outOffset, size_t *outSize);

	PhotoExportSession *m_session;
	PhotoExportCompleteCallback m_callback;
	paf::string m_srcPath;
	paf::string m_dstPath;
	int32_t m_orientation;
	int32_t m_fileType;
	paf::memory::HeapAllocator *m_heap;
	PhotoExportConvertResult m_result;
};

class PhotoExportServer : public IPMI::Server::EventHandler {
public:
	PhotoExportServer() : m_server(NULL) {}
	virtual ~PhotoExportServer() {}

	int32_t Start();
	int32_t Stop();
	int32_t TryDispatch();

	virtual void onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					  const IPMI::DataInfo *pInList, SceUInt32 inCount,
					  IPMI::BufferInfo *pOutList, SceUInt32 outCount);
	virtual void onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
					   SceUInt32 methodId, const IPMI::DataInfo *pInList,
					   SceUInt32 inCount);
	virtual int onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
				const void *pParam, SceSize paramSize);
	virtual void onSessionClosedByClient(IPMI::Session *pSession);
	virtual void onSessionKilled(IPMI::Session *pSession);

private:
	IPMI::Server *m_server;
	void *m_workBuffer;
	SceSize m_workBufferSize;
};

__attribute__((noinline)) int32_t photoExportInitAppUtil();
__attribute__((noinline)) int32_t photoExportTermAppUtil();
__attribute__((noinline)) int32_t photoExportGetSessionCount();
PhotoExportSession *photoExportFindSession(IPMI::Session *session);
__attribute__((noinline)) int32_t photoExportCreateSession(PhotoExportSession **outSession);
__attribute__((noinline)) void photoExportDestroySession(PhotoExportSession *session);
__attribute__((noinline)) int32_t photoExportCancelSession(IPMI::Session *session);
__attribute__((noinline)) int32_t photoExportStartConvert(IPMI::Session *session, int32_t requestId,
							  const char *srcPath, const char *dstPath,
							  int32_t orientation, int32_t fileType);
void photoExportOnConvertFinished(PhotoExportSession *session, int32_t result,
				  PhotoExportConvertResult convertResult);
__attribute__((noinline)) int32_t photoExportRespondResult(IPMI::Session *session, int32_t requestId,
							   int32_t result,
							   const PhotoExportConvertResult *convertResult);
__attribute__((noinline)) int32_t photoExportDispatchSync(IPMI::Session *session, SceUInt32 methodId,
							  const IPMI::DataInfo *pInList, SceUInt32 inCount,
							  IPMI::BufferInfo *pOutList, SceUInt32 outCount);
__attribute__((noinline)) int32_t photoExportDispatchAsync(IPMI::Session *session, SceUInt32 requestId,
							   SceUInt32 methodId,
							   const IPMI::DataInfo *pInList, SceUInt32 inCount);

#endif
