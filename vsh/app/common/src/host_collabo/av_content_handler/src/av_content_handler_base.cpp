/*
 * SceAvContentHandler: the handler base (Sony's av_content_handler_base.cpp, 0x81003EB8..
 * 0x8100D7E4). Written so far: construction and destruction, the small virtual methods, the
 * cancel state and the setters the exported API calls. The other virtual methods are
 * placeholders in avch_stubs.c.
 */
#include <stddef.h>
#include <scetypes.h>
#include <thread/thread.h>
#include <module/module.h>
#include <dir/dir.h>
#include <common/string_util.h>
#include <common/path.h>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
#include <job/job.h>
#include <std/algorithm>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"
#include "avch_metadata_parser.h"
#include <content_operation/content_operation.h>
#include <rtc.h>
#include <driver/power.h>

/* importObjects() calls the copy of a property request out of line */
PAF_VECTOR_NOINLINE_COPY(int)

/* the database's open flags, as the metagen session's */
#define AVCH_DB_OPEN_FLAGS		0x10000006

/* sceIoDevctl: the id of the device ux0: is on (name ours) */
#define AVCH_DEVCTL_GET_MAX_FILE_SIZE	0x80000001

/* the most of the host's metadata read at once */
#define AVCH_RECV_BUFFER_SIZE		0x4000

/* what the host is told of a data phase that failed (MTP response; name ours) */
#define AVCH_MTP_RESPONSE_DATA_FAILED	0xA004
/* a host warning, not an error: avchConvertError makes it info 0x00103404 */
#define AVCH_MTP_WARNING		((int)0x80540081)

/* getThumbnail(): the most a thumbnail may be, what is read at once, the room left over and
   the reads that may leave data to come */
#define AVCH_THUMBNAIL_MAX_SIZE		0x100000
#define AVCH_RECV_UNIT_SIZE		0xFE00
#define AVCH_RECV_BUFFER_MARGIN		128
#define AVCH_RECV_RETRY_COUNT		100

/* queryObjects(): the mode that is not to be canceled */
#define AVCH_QUERY_MODE_DIRECT		1

/* GetNumOfObject's flag that makes the host count again */
#define AVCH_OBJECT_FLAG_REFRESH	0x100

/* SceMtpClient: the host has no thumbnail for the object ("MTP NO_THUMBNAIL") */
#define AVCH_MTP_ERROR_NO_THUMBNAIL	((int)0x8054003F)
/* what the background copy service is told when a copy stops (SceMtp BGCOPY REFUSED) */
#define AVCH_MTP_ERROR_BGCOPY_REFUSED	((int)0x80546620)

/* what loadHelper() and unloadHelper() load */
#define AVCH_HELPER_METAGEN		1
#define AVCH_HELPER_CONTENT_OPERATION	2

#define AVCH_CONTENT_OPERATION_PATH	"vs0:vsh/common/content_operation.suprx"

/* the call states around the metagen session's steps (HostAvchStatusMgr::SetState) */
#define AVCH_STATE_METAGEN_OPENING	3
#define AVCH_STATE_METAGEN_OPENED	4
#define AVCH_STATE_METAGEN_COMMITTING	15
#define AVCH_STATE_METAGEN_COMMITTED	16
#define AVCH_STATE_METAGEN_CLOSING	33
#define AVCH_STATE_METAGEN_CLOSED	34

#define AVCH_STATE_REGISTERING		25
#define AVCH_STATE_REGISTERED		26

/* MetagenSession::endTransaction's commit */

/* content_operation.suprx, loaded once for every handler */
static paf::Module *s_contentOperationModule;

HostContentCacheMgr *AvContentHandlerBase::s_contentCacheMgr;
HostAvchInstanceMarker *AvContentHandlerBase::s_instanceMarker;
paf::job::JobQueue *AvContentHandlerBase::s_jobQueues[4];

/* SceContentOperation's subtype for each value of property 24 */
void AvContentHandlerBase::initSubtypeMap()
{
	m_subtypeMap.clear();
	m_subtypeMap.insert(paf::map<int, int>::value_type(0, 0));
	m_subtypeMap.insert(paf::map<int, int>::value_type(1, 17));
	m_subtypeMap.insert(paf::map<int, int>::value_type(2, 18));
	m_subtypeMap.insert(paf::map<int, int>::value_type(3, 19));
	m_subtypeMap.insert(paf::map<int, int>::value_type(4, 20));
	m_subtypeMap.insert(paf::map<int, int>::value_type(5, 21));
	m_subtypeMap.insert(paf::map<int, int>::value_type(6, 27));
	m_subtypeMap.insert(paf::map<int, int>::value_type(7, 22));
	m_subtypeMap.insert(paf::map<int, int>::value_type(8, 23));
	m_subtypeMap.insert(paf::map<int, int>::value_type(9, 24));
}

AvContentHandlerBase::AvContentHandlerBase(MtpClientManager *mtpClientManager)
	: m_objectFlags(0), m_mtpClientManager(mtpClientManager), m_avDb(NULL),
	  m_lock(new paf::thread::RMutex("SceHostAvchLock", 0)),
	  m_cancelLock(new paf::thread::RMutex("SceHostAvchCancelLock", 0)),
	  m_pauseLock(new paf::thread::RMutex("SceHostAvchPauseLock", 0)),
	  m_folderHandler(NULL), m_rawItemCb(NULL), m_itemCb(NULL), m_itemArg(NULL),
	  m_currentParam(isCanceledCallback, this), m_nextImportId(1), m_sharedConnection(false),
	  m_cancelCount(0), m_queriedParent(-1), m_maxFileSize(0), m_numOfObjects(0),
	  m_numOfObjectsParent(-1), m_sema(-1), m_accessCount(0), m_paused(false),
	  m_contentOperation(NULL), m_metagen(NULL), m_hostConnection(NULL)
{
	if (s_instanceMarker == NULL)
		s_instanceMarker = new HostAvchInstanceMarker;
	initSubtypeMap();
}

AvContentHandlerBase::~AvContentHandlerBase()
{
	delete m_lock;
	m_lock = NULL;
	delete m_cancelLock;
	m_cancelLock = NULL;
	delete m_pauseLock;
	m_pauseLock = NULL;
	delete s_instanceMarker;
	s_instanceMarker = NULL;
	delete s_contentCacheMgr;
	s_contentCacheMgr = NULL;
}

/* the triggers older firmware left on the content table; init drops them */
static const char *s_dropTriggerSql[2] = {
	"DROP TRIGGER IF EXISTS increment_order_of_item_avcontentitem",
	"DROP TRIGGER IF EXISTS decrement_order_of_item_avcontentitem"
};

/* undoes initialize(); every step may be undone without the others */
int AvContentHandlerBase::finalize()
{
	onFinalize();
	if (!m_sharedConnection && m_initParam.m_connection != NULL) {
		m_initParam.m_connection->Close();
		delete m_initParam.m_connection;
		m_initParam.m_connection = NULL;
	}
	for (int i = 0; i < 4; ++i) {
		if (s_jobQueues[i] != NULL) {
			delete s_jobQueues[i];
			s_jobQueues[i] = NULL;
		}
	}
	HostAvchHostInfo::GetInstance()->Release();
	if (m_hostConnection != NULL) {
		delete m_hostConnection;
		m_hostConnection = NULL;
	}
	if (m_sema != -1)
		sceKernelDeleteSema(m_sema);
	return 0;
}

/* "<content root>temp/avch/": what the handler receives into first (name ours) */
void AvContentHandlerBase::getTempDir(paf::string *path)
{
	*path = getContentRootPath();
	*path += "temp/avch";
	*path += "/";
}

/* the content database, unless the init call handed one in (name ours) */
int AvContentHandlerBase::openConnection()
{
	int ret = 0;

	if (m_initParam.m_connection != NULL) {
		m_sharedConnection = true;
	} else {
		dbutil::Connection *connection = new dbutil::Connection();

		if (connection == NULL) {
			ret = SCE_AVCH_ERROR_NO_MEMORY;
		} else {
			ret = connection->Open(getDatabasePath(), AVCH_DB_OPEN_FLAGS);
			if (ret != 0)
				delete connection;
			else
				m_initParam.m_connection = connection;
		}
	}
	return ret;
}

/* the four job queues: the caller's where it gives them, else "SceAvchJobQueue%u" (name ours) */
int AvContentHandlerBase::createJobQueues(const HostAvchJobQueueParam &param)
{
	int ret = 0;
	paf::job::JobQueue::Option option;

	for (SceUInt32 i = 0; i < 4; ++i) {
		char name[32];

		sce_paf_snprintf(name, sizeof(name), "SceAvchJobQueue%u", i);
		option.priority = param.m_priority[i];
		option.stackSize = param.m_stackSize[i];
		if (!param.m_createQueues && param.m_queues[i] != NULL) {
			s_jobQueues[i] = param.m_queues[i];
		} else {
			s_jobQueues[i] = new paf::job::JobQueue(name, &option);
			if (s_jobQueues[i] == NULL) {
				ret = SCE_AVCH_ERROR_NO_MEMORY;
				break;
			}
		}
	}
	return ret;
}

/*
 * The init export's step: keeps param, opens the database, creates the job queues and the
 * content cache and empties the temporary folder. A failure undoes it all.
 */
int AvContentHandlerBase::initialize(const HostAvchInitParam *param)
{
	int ret;

	m_initParam = *param;
	static_cast<HostAvchInitParam &>(m_currentParam) = *param;
	m_copiedFiles.clear();
	if (s_instanceMarker == NULL) {
		ret = SCE_AVCH_ERROR_NO_MEMORY;
	} else {
		if (sceIoDevctl("ux0:", AVCH_DEVCTL_GET_MAX_FILE_SIZE, NULL, 0, &m_maxFileSize,
				sizeof(m_maxFileSize)) != 0)
			m_maxFileSize = -1;
		ret = createJobQueues(param->m_jobQueue);
		if (ret == 0)
			ret = openConnection();
		if (ret == 0) {
			for (int i = 0; i < 2; ++i) {
				int sqlRet = m_initParam.m_connection->Execute(s_dropTriggerSql[i], 0, NULL,
									       NULL, NULL, NULL);

				if (sqlRet != 0)
					sceClibPrintf("AVCH: error.ret= %d, SQL Failed: %s\n", sqlRet,
						      s_dropTriggerSql[i]);
			}
			ret = onInitialize();
		}
		if (ret == 0) {
			HostAvchCacheParam cacheParam = param->m_cacheParam;

			/* the photo handler's cache holds bigger blocks, fewer of them, unless told
			   otherwise */
			if (cacheParam.m_blockSize == 100 && cacheParam.m_numBlocks == 5 &&
			    param->m_contentType == 1) {
				cacheParam.m_blockSize = 120;
				cacheParam.m_numBlocks = 4;
			}
			s_contentCacheMgr = new HostContentCacheMgr(cacheParam);
			if (s_contentCacheMgr == NULL) {
				ret = SCE_AVCH_ERROR_NO_MEMORY;
			} else {
				{
					paf::string tempDir;

					if (param->m_removeTempDir) {
						getTempDir(&tempDir);
						paf::Dir::RemoveRecursive(tempDir.c_str());
					}
				}
				ret = sceKernelCreateSema("SceHostcollaboAvchPauseSema", 0, 0, 1, NULL);
				if (ret >= 0) {
					m_sema = ret;
					return 0;
				}
			}
		}
	}
	finalize();
	return ret;
}

int AvContentHandlerBase::getNumOfObjects(SceUInt64 parent, int offset,
					  bool withRefresh)
{
	paf::thread::RMutexLock lock(m_lock);
	MtpClientManager *manager = m_mtpClientManager;
	int flags;
	int ret;

	if (manager == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	flags = m_objectFlags;
	if (withRefresh)
		flags |= AVCH_OBJECT_FLAG_REFRESH;
	ret = manager->GetNumOfObject(toMtpHandle(parent), flags);
	if (ret >= 0) {
		m_numOfObjects = ret;
		m_numOfObjectsParent = parent;
	}
	return ret;
}

/* whether the current call was canceled, by cancel() or through its status */
bool AvContentHandlerBase::isCanceled(HostAvchStatusMgr *status)
{
	HostAvchTryLock lock(m_lock);
	bool canceled = false;

	if (lock.getResult() == 0) {
		if (m_cancelCount != 0)
			canceled = true;
		else if (status != NULL && status->isCanceled())
			canceled = true;
	}
	return canceled;
}

/*
 * Receives the metadata the host sends for the call begun before, in pieces of at most 16 KiB,
 * and parses it as it comes. A piece that leaves as much to come as the one before ends it. A
 * failure tells the host the data phase failed.
 */
int AvContentHandlerBase::parseRecvMetadata(HostAvchObjectCallback callback, void *userdata,
					    HostAvchStatusMgr *status, SceUInt64 ohfi)
{
	HostAvchMetadataParser parser(m_initParam.m_heap);
	SceSize received = 0;
	char *buffer = NULL;
	SceUInt64 leftSize = 0;
	int ret;

	if (m_mtpClientManager == NULL) {
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	} else {
		ret = m_mtpClientManager->RecvData(NULL, 0, &received, &leftSize);
#line 3268
		AVCH_ASSERT(leftSize != (uint64_t)-1);
		if (ret >= 0) {
			if (leftSize == 0) {
				ret = SCE_AVCH_ERROR_INVALID_CONTENT;
			} else {
				SceSize bufferSize = AVCH_RECV_BUFFER_SIZE;

				if (leftSize <= AVCH_RECV_BUFFER_SIZE)
					bufferSize = (SceSize)leftSize;
				ret = parser.Initialize(callback, userdata, avchGetOhfiGroup(ohfi));
				if (ret >= 0) {
					buffer = static_cast<char *>(avchAlloc(m_initParam.m_heap,
									       bufferSize));
					if (buffer == NULL) {
						ret = SCE_AVCH_ERROR_NO_MEMORY;
					} else {
						SceUInt64 lastLeftSize = 0;

						for (;;) {
							received = 0;
							leftSize = 0;
							ret = m_mtpClientManager->RecvData(buffer, bufferSize,
											   &received,
											   &leftSize);
#line 3307
							AVCH_ASSERT(leftSize != (uint64_t)-1);
							if (isCanceled(status)) {
								m_mtpClientManager->RequestCancel();
								ret = SCE_AVCH_ERROR_ABORTED;
								break;
							}
							if (ret < 0)
								break;
							ret = parser.Parse(buffer, received, leftSize == 0);
							if (ret < 0 || leftSize == 0)
								break;
							if (leftSize == lastLeftSize) {
								ret = SCE_AVCH_ERROR_INVALID_CONTENT;
								break;
							}
							lastLeftSize = leftSize;
						}
					}
				}
			}
		}
	}
	if (ret != 0)
		m_mtpClientManager->SetDataPhaseResult(AVCH_MTP_RESPONSE_DATA_FAILED);
	avchFree(m_initParam.m_heap, buffer);
	parser.Terminate();
	return ret;
}

/* the connection the handler reaches the host through, and the host info's */
int AvContentHandlerBase::setMtpClientManager(MtpClientManager *mtpClientManager)
{
	m_mtpClientManager = mtpClientManager;
	HostAvchHostInfo::GetInstance()->SetMtpClientManager(mtpClientManager);
	m_hostConnection = new HostAvchHostConnection(mtpClientManager);
	if (m_hostConnection == NULL)
		return SCE_AVCH_ERROR_NO_MEMORY;
	return 0;
}

bool AvContentHandlerBase::isQueryCanceled(const HostAvchQueryParam &query, int mode)
{
	HostAvchTryLock lock(m_lock);
	int ret = lock.getResult();
	bool canceled = false;

	if (ret == 0 && mode != AVCH_QUERY_MODE_DIRECT) {
		if (m_cancelCount != 0)
			canceled = true;
		else if (query.m_cancelCb != NULL && query.m_cancelCb(query.m_cancelArg))
			canceled = true;
	}
	return canceled;
}

/* what the query's objects are handed on with (name ours) */
struct HostAvchQueryContext {
	const HostAvchQueryParam *query;
	AvContentHandlerBase *handler;
};

int AvContentHandlerBase::queryObjects(const HostAvchQueryParam &query, int mode,
				       HostAvchStatusMgr *status, int option)
{
	HostAvchTryLock lock(m_lock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;

	int flags = m_objectFlags;
	HostAvchQueryParam param(query);
	int handle = toMtpHandle(param.m_ohfi);

	if (isQueryCanceled(param, mode)) {
		m_mtpClientManager->RequestCancel();
		ret = SCE_AVCH_ERROR_ABORTED;
	} else {
		int count;

		if (!param.m_refresh && m_numOfObjectsParent == param.m_ohfi) {
			count = m_numOfObjects;
		} else {
			ret = getNumOfObjects(param.m_ohfi, mode, param.m_refresh);
			if (ret < 0)
				goto out;
			count = ret;
			ret = 0;
		}
		if (param.m_refresh)
			flags |= AVCH_OBJECT_FLAG_REFRESH;
		if (param.m_rawItemCb == NULL && param.m_itemCb == NULL) {
			ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
		} else {
			m_rawItemCb = param.m_rawItemCb;
			m_itemCb = param.m_itemCb;
			m_itemArg = param.m_itemArg;
			if (param.m_count == AVCH_QUERY_COUNT_ALL ||
			    (SceUInt32)count < (SceUInt32)param.m_count)
				param.m_count = count;
		}
	}
out:
	if (ret != 0)
		return ret;

	if (isQueryCanceled(param, mode)) {
		m_mtpClientManager->RequestCancel();
		ret = SCE_AVCH_ERROR_ABORTED;
	} else {
		ret = m_mtpClientManager->BeginGetObjectMetadata(handle, param.m_offset, param.m_count,
								 flags);
		if (ret >= 0) {
			if (isQueryCanceled(param, mode)) {
				m_mtpClientManager->RequestCancel();
				ret = SCE_AVCH_ERROR_ABORTED;
			} else {
				HostAvchQueryContext context;

				context.query = &param;
				context.handler = this;
				ret = parseRecvMetadata(mtpNotifyRecvHostObjectInfoAdapter, &context, status,
							param.m_ohfi);
				if (ret == 0)
					m_queriedParent = param.m_ohfi;
			}
		}
	}

	int endRet = m_mtpClientManager->EndGetObjectMetadata();

	if (endRet != 0) {
		int error = endRet;
		int converted = avchConvertError(&error, 0);

		if (converted == SCE_AVCH_ERROR_HOST_NOT_FOUND ||
		    converted == SCE_AVCH_ERROR_WIFI_UNAVAILABLE ||
		    converted == SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED ||
		    converted == SCE_AVCH_INFO_EMPTY_DATA || converted == SCE_AVCH_ERROR_BUSY)
			ret = endRet;
	}
	return ret;
}

/* what the specified properties are collected with (name ours) */
struct HostAvchSpecifiedContext {
	const paf::vector<int> *propertyIds;
	HostAvchPropertyList *list;
	AvContentHandlerBase *handler;
};

/*
 * Reads the properties request names from the host into list. The ids are the old hosts' ones;
 * an id they do not know is left out.
 */
int AvContentHandlerBase::receiveSpecifiedMetadata(const HostAvchMetadataRequest &request,
						   HostAvchPropertyList *list,
						   HostAvchStatusMgr *status)
{
	HostAvchTryLock lock(m_lock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;

	int handle = toMtpHandle(request.m_ohfi);
	SceSize count = request.m_propertyIds.size();
	int *legacyIds = NULL;

	if (count != 0) {
		if (isCanceled(status)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
		} else {
			legacyIds = static_cast<int *>(avchAlloc(m_initParam.m_heap,
								 count * sizeof(int)));
			if (legacyIds == NULL) {
				ret = SCE_AVCH_ERROR_NO_MEMORY;
			} else {
				HostAvchSpecifiedContext context;
				int *out = legacyIds;
				paf::vector<int>::iterator it = request.m_propertyIds.ptr;
				SceSize legacyCount = request.m_propertyIds.size();
				paf::vector<int>::iterator end = request.m_propertyIds.ptr + legacyCount;

				context.propertyIds = &request.m_propertyIds;
				context.list = list;
				context.handler = this;
				if (legacyCount != 0) {
					HostAvchHostInfo::GetInstance();
					for (; it != end; ++it) {
						int legacyId = HostAvchHostInfo::GetLegacyPropertyId(*it);

						if (legacyId != 0)
							*out++ = legacyId;
						else
							legacyCount--;
					}
					if (legacyCount != 0) {
						ret = m_mtpClientManager->BeginGetSpecifiedMetadata(
							handle, legacyIds, legacyCount);
						if (ret >= 0)
							ret = parseRecvMetadata(mtpNotifyGetSpecifiedMeta,
										&context, status,
										request.m_ohfi);
					}
				}
			}
		}
	}

	int endRet = m_mtpClientManager->EndGetSpecifiedMetadata();

	if (endRet != 0) {
		int error = endRet;
		int converted = avchConvertError(&error, 0);

		if (converted == SCE_AVCH_ERROR_HOST_NOT_FOUND ||
		    converted == SCE_AVCH_ERROR_WIFI_UNAVAILABLE ||
		    converted == SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED ||
		    converted == SCE_AVCH_INFO_EMPTY_DATA || converted == SCE_AVCH_ERROR_BUSY)
			ret = endRet;
	}
	avchFree(m_initParam.m_heap, legacyIds);
	return ret;
}

/*
 * The size of the data the host is about to send, read without taking any of it. Data of
 * none is no error; more than maxSize is one, and tells the host the data phase failed.
 */
int AvContentHandlerBase::getRecvDataSize(SceUInt64 *size, SceUInt32 maxSize)
{
#line 1020
	AVCH_ASSERT(m_mtpClientManager);

	SceSize received = 0;
	char buffer[64];
	int ret = m_mtpClientManager->RecvData(buffer, 0, &received, size);

	if (ret >= 0) {
		if (*size == 0)
			return SCE_AVCH_INFO_EMPTY_DATA;
		if (*size == (SceUInt32)-1 || *size > maxSize)
			ret = SCE_AVCH_ERROR_TOO_LARGE_SIZE;
	}
	if (ret < 0)
		m_mtpClientManager->SetDataPhaseResult(AVCH_MTP_RESPONSE_DATA_FAILED);
	return ret;
}

/*
 * Reads the thumbnail of type into value. The host sends the thumbnail's properties first:
 * into list when there is one, else they are read and dropped.
 */
int AvContentHandlerBase::getThumbnail(SceUInt64 ohfi, int type, HostAvchPropertyValue *value,
				       HostAvchPropertyList *list)
{
	char *buffer = NULL;
	HostAvchTryLock lock(m_lock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;

	if (m_mtpClientManager == NULL)
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	else
		ret = m_mtpClientManager->BeginGetObjectThumbnail(toMtpHandle(ohfi), type);

	bool readData = false;

	if (ret >= 0 && list != NULL) {
		paf::vector<int> propertyIds;
		HostAvchSpecifiedContext context;

		context.propertyIds = &propertyIds;
		context.list = list;
		context.handler = NULL;
		ret = parseRecvMetadata(mtpNotifyGetThumbnailMeta, &context, NULL, (SceUInt64)-1);
		readData = ret == 0;
	} else if (ret >= 0) {
		SceSize recvSize = 0;
		SceUInt64 leftSize = 0;
		SceUInt64 dataSize = 0;
		int retry = AVCH_RECV_RETRY_COUNT;

		ret = getRecvDataSize(&dataSize, AVCH_THUMBNAIL_MAX_SIZE);
		if (ret == 0) {
			SceSize readUnitSize = AVCH_RECV_UNIT_SIZE;

			if (dataSize <= AVCH_RECV_UNIT_SIZE)
				readUnitSize = (SceSize)dataSize;

			SceSize bufferSize = (SceSize)dataSize + AVCH_RECV_BUFFER_MARGIN;

			buffer = static_cast<char *>(avchAlloc(m_initParam.m_heap, bufferSize));
			if (buffer == NULL) {
				ret = SCE_AVCH_ERROR_NO_MEMORY;
			} else {
				SceSize offset = 0;

				for (;;) {
					if (offset + readUnitSize > bufferSize)
						readUnitSize = bufferSize - offset;
					ret = m_mtpClientManager->RecvData(buffer + offset, readUnitSize,
									   &recvSize, &leftSize);
#line 1178
					AVCH_ASSERT(leftSize != (uint64_t)-1);
					if (ret < 0)
						break;
#line 1184
					AVCH_ASSERT(recvSize <= readUnitSize);
					offset += recvSize;
					if (offset >= bufferSize) {
						leftSize = 0;
						ret = SCE_AVCH_ERROR_TOO_LARGE_SIZE;
						break;
					}
					if (leftSize == 0)
						break;
					if (--retry <= 0) {
						ret = SCE_AVCH_ERROR_INVALID_CONTENT;
						break;
					}
				}
				avchFree(m_initParam.m_heap, buffer);
				buffer = NULL;
				readData = ret >= 0;
			}
		}
	}
	if (readData) {
		SceSize recvSize = 0;
		SceUInt64 leftSize = 0;
		SceUInt64 dataSize = 0;
		int retry = AVCH_RECV_RETRY_COUNT;

		ret = getRecvDataSize(&dataSize, AVCH_THUMBNAIL_MAX_SIZE);
		if (ret == 0) {
			SceSize readUnitSize = AVCH_RECV_UNIT_SIZE;

			if (dataSize <= AVCH_RECV_UNIT_SIZE)
				readUnitSize = (SceSize)dataSize;

			SceSize bufferSize = (SceSize)dataSize + AVCH_RECV_BUFFER_MARGIN;

			buffer = static_cast<char *>(avchAlloc(m_initParam.m_heap, bufferSize));
			if (buffer == NULL) {
				ret = SCE_AVCH_ERROR_NO_MEMORY;
			} else {
				SceSize offset = 0;

				for (;;) {
					if (offset + readUnitSize > bufferSize)
						readUnitSize = bufferSize - offset;
					ret = m_mtpClientManager->RecvData(buffer + offset, readUnitSize,
									   &recvSize, &leftSize);
	#line 1277
					AVCH_ASSERT(leftSize != (uint64_t)-1);
					if (ret < 0)
						break;
	#line 1282
					AVCH_ASSERT(recvSize <= readUnitSize);
					offset += recvSize;
					if (offset >= bufferSize) {
						leftSize = 0;
						ret = SCE_AVCH_ERROR_TOO_LARGE_SIZE;
						break;
					}
					if (leftSize == 0) {
						if (offset == 0) {
							ret = SCE_AVCH_INFO_EMPTY_DATA;
							break;
						}
						if (value->m_binary.capacity() < offset)
							value->m_binary.reserve(offset);
						value->m_binary.resize(offset);
						sce_paf_memcpy(value->m_binary.ptr, buffer, offset);
						value->m_id = HOST_AVCH_PROPERTY_THUMBNAIL;
						value->m_type = HOST_AVCH_PROPERTY_TYPE_BINARY;
						break;
					}
					if (--retry <= 0) {
						ret = SCE_AVCH_ERROR_INVALID_CONTENT;
						break;
					}
				}
			}
		}
	}
	if (ret < 0)
		m_mtpClientManager->SetDataPhaseResult(AVCH_MTP_RESPONSE_DATA_FAILED);

	int endRet = m_mtpClientManager->EndGetObjectThumbnail();

	if (endRet != 0) {
		int error = endRet;
		int converted = avchConvertError(&error, 0);

		if (converted == SCE_AVCH_ERROR_HOST_NOT_FOUND ||
		    converted == SCE_AVCH_ERROR_WIFI_UNAVAILABLE ||
		    converted == SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED ||
		    converted == SCE_AVCH_INFO_EMPTY_DATA || converted == SCE_AVCH_ERROR_BUSY)
			ret = endRet;
	}
	avchFree(m_initParam.m_heap, buffer);
	return ret;
}

int AvContentHandlerBase::unloadHelper(int kind)
{
	switch (kind) {
	case AVCH_HELPER_METAGEN:
		delete m_metagen;
		m_metagen = NULL;
		break;
	case AVCH_HELPER_CONTENT_OPERATION:
		if (m_initParam.m_loadContentOperation) {
			delete s_contentOperationModule;
			s_contentOperationModule = NULL;
		}
		break;
	}
	return SCE_OK;
}

int AvContentHandlerBase::loadHelper(int kind)
{
	int ret = SCE_OK;

	switch (kind) {
	case AVCH_HELPER_METAGEN:
		if (m_metagen == NULL) {
			m_metagen = new MetagenSession(m_currentParam);
			if (m_metagen == NULL)
				ret = SCE_AVCH_ERROR_NO_MEMORY;
		}
		break;
	case AVCH_HELPER_CONTENT_OPERATION:
		if (m_initParam.m_loadContentOperation && s_contentOperationModule == NULL) {
			paf::Module::ExtraOption option;

			s_contentOperationModule = new paf::Module(AVCH_CONTENT_OPERATION_PATH, NULL, 0,
								   &option);
			if (s_contentOperationModule == NULL)
				ret = SCE_AVCH_ERROR_NO_MEMORY;
		}
		break;
	}
	return ret;
}

int AvContentHandlerBase::prepareCopy(const void *request, HostAvchStatusMgr *status)
{
	return 0;
}

int AvContentHandlerBase::flushRegister(HostAvchStatusMgr *status)
{
	return 0;
}

int AvContentHandlerBase::commitItemTransaction(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (item->m_statusMgr->isCommitTransaction() && item->m_statusMgr->isInTransaction()) {
		item->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTING, item);
		ret = m_metagen->endTransaction(METAGEN_SESSION_COMMIT);
		item->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTED, item);
		if (ret == SCE_OK) {
			item->m_statusMgr->setCommitTransaction(false);
			item->m_statusMgr->setInTransaction(false);
		}
	}
	return ret;
}


/*
 * Copies the objects from *begin to *end of list, one item each, through receiveObjectInfo().
 * The items take turns in a ring of ten, so the ones a later object's info hands over to are
 * still there. A paused background copy saves the item it stopped at; one resumed starts from
 * it. On an abort the items are rolled back: an overwrite's old file is put back and a file
 * left half written is removed.
 */
int AvContentHandlerBase::copyObjects(const HostAvchOhfiList &list,
				      HostAvchOhfiList::iterator *begin,
				      HostAvchOhfiList::iterator *end, HostAvchStatusMgr *status,
				      const void *request)
{
	int ret = SCE_OK;
	bool resumed = false;
	paf::vector<paf::common::SharedPtr<HostAvchItem> > items;

	items.reserve(AVCH_COPY_ITEM_RING);
	items.resize(AVCH_COPY_ITEM_RING);
	m_registerItems.clear();

	paf::vector<paf::common::SharedPtr<HostAvchItem> >::iterator slot = items.begin();

	status->m_groupOhfi = (SceUInt64)-1;
	status->m_groupProperties->m_values.clear();
	if (g_avchMode == 1) {
		slot->reset(new HostAvchCopyItem(status, (SceUInt64)-1));
		m_hostConnection->readItem(*slot);
	}
	/* a resumed copy goes on from the item it was paused at */
	if (g_avchMode == 1) {
		for (; slot != items.end(); ++slot) {
			int error = (*slot)->m_error;

			avchConvertError(&error, NULL);
			if (error == SCE_AVCH_ERROR_PAUSED) {
				resumed = true;
				break;
			}
		}
		if (slot == items.end())
			ret = SCE_AVCH_ERROR_INTERNAL_ERROR;
		for (; *begin != HostAvchOhfiList::iterator(list.ptr + list.count); ++*begin) {
			if (**begin == copyItemOf(*slot)->m_srcHandle)
				break;
		}
	}
	status->m_atLastObject = false;

	SceUInt64 last = (SceUInt64)-1;

	if (list.size() != 0)
		last = list[list.size() - 1];

	SceUInt32 count = 0;

	if (*begin != *end) {
		do {
			if (!resumed)
				status->SetState(AVCH_STATE_COPY_OBJECT, NULL);
			resumed = false;

			SceUInt64 ohfi = **begin;

			if (ohfi == last)
				status->m_atLastObject = true;
			if (status->m_groupOhfi != (SceUInt64)-1) {
				ohfi = status->m_groupOhfi;
				status->m_groupOhfi = (SceUInt64)-1;
			}

			int error;

			if (slot->get() != NULL && (error = (*slot)->m_error,
						    avchConvertError(&error, NULL),
						    error == SCE_AVCH_ERROR_PAUSED))
				(*slot)->m_error = SCE_OK;
			else
				slot->reset(new HostAvchCopyItem(status, ohfi));

			/* metagen commits every m_metagenManualTx objects */
			if (m_initParam.m_metagenManualTx != 0 &&
			    count % m_initParam.m_metagenManualTx == 0) {
				if ((*slot)->m_statusMgr->isInTransaction() && m_metagen != NULL)
					(*slot)->m_statusMgr->setCommitTransaction(true);
				if (m_metagen != NULL)
					(*slot)->m_statusMgr->setBeginTransaction(true);
			}
			if (!m_paused)
				ret = receiveObjectInfo(copyItemOf(*slot)), count++;
			if (m_paused) {
				(*slot)->m_error = SCE_AVCH_ERROR_PAUSED;

				HostAvchBgCopyResume resume = { HOST_AVCH_BGCOPY_RESUME_COPY };

				resume.m_contentType = (*slot)->m_statusMgr->m_contentType;
				resume.m_copyOhfis = (HostAvchOhfiList *)request;
				m_hostConnection->writeResume(&resume);
				m_hostConnection->writeItem(*slot);
				ret = SCE_AVCH_ERROR_PAUSED;
				break;
			}
			if (ret != SCE_OK) {
				if ((SceUInt8)status->reportError(0, ohfi, (SceUInt64)-1, ret, NULL,
								  HostAvchObjectRef(ohfi)) ==
				    HOST_AVCH_STATUS_ERROR) {
					(*slot)->m_error = SCE_AVCH_ERROR_ABORTED;
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
				if ((*slot)->m_path.find(".part") != paf::string::npos)
					avchRemoveFileAndDir((*slot)->m_path.c_str(), NULL);
				ret = SCE_OK;
			}
			if ((*slot)->m_conflictOption == 4)
				break;
			if ((*slot)->m_conflictResult != AVCH_CONFLICT_SKIP) {
				++slot;
			} else {
				if (copyItemOf(*slot)->m_hasBackup) {
					paf::string path = copyItemOf(*slot)->m_dir + '/' +
						paf::common::StripFilename(copyItemOf(*slot)->m_backupPath, "FE");

					avchRemoveFileAndDir(path.c_str(), NULL);
					copyItemOf(*slot)->m_backupPath.assign(NULL, 0);
					copyItemOf(*slot)->m_hasBackup = false;
				}
				if (paf::LocalFile::Exists((*slot)->m_path.c_str()))
					exportFinishItem(copyItemOf(*slot));
				if ((*slot)->m_statusMgr->isInTransaction() && m_metagen != NULL) {
					(*slot)->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTING, NULL);
					m_metagen->endTransaction(METAGEN_SESSION_ROLLBACK);
					(*slot)->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTED, NULL);
					(*slot)->m_statusMgr->setInTransaction(false);
				}
			}
			/* the group's object is copied before the list's next */
			if (status->m_groupOhfi != (SceUInt64)-1)
				--*begin;
			if (slot == items.end())
				slot = items.begin();
			++*begin;
		} while (*begin != *end);
	}

	int error = ret;

	avchConvertError(&error, NULL);
	if (error == SCE_AVCH_ERROR_ABORTED) {
		paf::vector<paf::common::SharedPtr<HostAvchItem> >::iterator it = items.begin();

		commitItemTransaction(copyItemOf(*it));
		for (; it != items.end(); ++it) {
			HostAvchCopyItem *item = copyItemOf(*it);

			if (item == NULL)
				break;
			if (item->m_conflictResult == AVCH_CONFLICT_OVERWRITE && item->m_hasBackup) {
				paf::string path;

				if (item->m_path.find(".part") != paf::string::npos) {
					path = (*it)->m_path;
				} else {
					path = copyItemOf(*it)->m_dir + '/' +
					       paf::common::StripFilename(copyItemOf(*it)->m_backupPath,
									  "FE");
				}
				avchRemoveFileAndDir(path.c_str(), NULL);
				copyItemOf(*it)->m_backupPath.assign(NULL, 0);
				copyItemOf(*it)->m_hasBackup = false;
			}

			int itemError = (*it)->m_error;

			avchConvertError(&itemError, NULL);
			if (itemError == SCE_AVCH_ERROR_ABORTED) {
				if (copyItemOf(*it)->m_conflictResult !=
				    AVCH_CONFLICT_OVERWRITE)
					exportFinishItem(copyItemOf(*it));
				if ((*it)->m_statusMgr->isInTransaction() && m_metagen != NULL) {
					(*it)->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTING, NULL);
					m_metagen->endTransaction(METAGEN_SESSION_ROLLBACK);
					(*it)->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTED, NULL);
					(*it)->m_statusMgr->setInTransaction(false);
				}
			}
		}
	}
	return ret;
}

int AvContentHandlerBase::getCopyRange(HostAvchOhfiList::iterator *begin,
				       HostAvchOhfiList::iterator *end, const HostAvchOhfiList &list)
{
	SceUInt64 *first = list.ptr;
	SceUInt64 *last = list.ptr + list.count;

	*begin = first;
	*end = last;
	return 0;
}

int AvContentHandlerBase::copy(const void *request, const HostAvchOhfiList &list,
			       HostAvchStatusMgr *status)
{
	return copyList(request, list, status);
}

int AvContentHandlerBase::copyList(const void *request, const HostAvchOhfiList &list,
				   HostAvchStatusMgr *status)
{
	HostAvchOhfiList::iterator last;
	HostAvchOhfiList::iterator begin;
	HostAvchOhfiList::iterator end;
	int ret;

	ret = getCopyRange(&begin, &end, list);
	if (ret != HOST_AVCH_STATUS_OK) {
		if (ret == HOST_AVCH_STATUS_ERROR) {
			ret = SCE_AVCH_ERROR_ABORTED;
		} else if (ret == HOST_AVCH_STATUS_SKIP) {
			ret = 0;
		} else if (ret == 0) {
			last = end;
			ret = copyObjects(list, &begin, &last, status, request);
		}
	}
	return ret;
}

int AvContentHandlerBase::receiveListMetadata(const HostAvchOhfiList &list,
					      HostAvchStatusMgr *status)
{
	return 0;
}

int AvContentHandlerBase::getPartialContent(HostAvchPartialContent *content)
{
	HostAvchTryLock lock(m_lock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (m_mtpClientManager == NULL) {
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	} else if (content->m_buffer == NULL) {
		ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
	} else {
		ret = m_mtpClientManager->BeginReadObject(toMtpHandle(content->m_ohfi),
							  content->m_offset, content->m_size);
		if (ret >= 0) {
			SceSize recvSize = 0;
			SceUInt64 leftSize = 0;
			SceSize size = content->m_size;
			SceSize readUnitSize = size > 0x10000 ? 0x10000 : size;
			SceUInt64 retries = 819200;
			SceSize done = 0;
			char *data = static_cast<char *>(content->m_buffer);
			char *buffer = data;

			for (;;) {
				if (done + readUnitSize > (SceUInt64)size)
					readUnitSize = size - done;
				ret = m_mtpClientManager->RecvData(buffer, readUnitSize, &recvSize,
								   &leftSize);
				if (ret < 0)
					break;
#line 4544
				AVCH_ASSERT(recvSize <= readUnitSize);
				done += recvSize;
				if ((SceUInt64)size < done) {
					leftSize = 0;
					ret = SCE_AVCH_ERROR_TOO_LARGE_SIZE;
					break;
				}
				if (leftSize == 0) {
					content->m_received = done;
					break;
				}
				if (--retries == 0) {
					ret = SCE_AVCH_ERROR_INVALID_CONTENT;
					break;
				}
				buffer = data + done;
			}
		}
	}
	if (ret < 0)
		m_mtpClientManager->SetDataPhaseResult(AVCH_MTP_RESPONSE_DATA_FAILED);

	int err = m_mtpClientManager->EndReadObject();

	if (err != 0) {
		int error = err;
		int converted = avchConvertError(&error, 0);

		if (converted == SCE_AVCH_ERROR_HOST_NOT_FOUND ||
		    converted == SCE_AVCH_ERROR_WIFI_UNAVAILABLE ||
		    converted == SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED ||
		    converted == SCE_AVCH_INFO_EMPTY_DATA || converted == SCE_AVCH_ERROR_BUSY)
			ret = err;
	}
	return ret;
}

int AvContentHandlerBase::pause()
{
	return 0;
}

int AvContentHandlerBase::cancel()
{
	HostAvchTryLock lock(m_cancelLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	m_cancelCount++;
	if (m_mtpClientManager != NULL) {
		ret = m_mtpClientManager->CancelExecution();
		avchConvertError(&ret, 0);
	} else {
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	}
	return ret;
}

int AvContentHandlerBase::setFilter(int stage, const HostAvchCallback &filter)
{
	if (stage != 0 || stage < 5)
		m_filters[stage].m_callback = filter;
	return 0;
}

int AvContentHandlerBase::setFolderHandler(HostAvchFolderHandler *handler)
{
	if (handler == NULL) {
		m_folderHandler = NULL;
		return -1;
	}
	m_folderHandler = handler;
	return 0;
}

int AvContentHandlerBase::toMtpHandle(SceUInt64 ohfi)
{
	if (ohfi == AVCH_ROOT_OHFI)
		return getRootHandle();
	return (int)ohfi;
}

void AvContentHandlerBase::clearCancel()
{
	if (m_lock->TryLock() == 0) {
		m_cancelCount = 0;
		m_lock->Unlock();
	}
}

int AvContentHandlerBase::resumeExport()
{
	int ret = SCE_AVCH_ERROR_NOT_INITIALIZED;

	if (m_mtpClientManager != NULL) {
		int error = m_mtpClientManager->ResumeExportObject();

		avchConvertError(&error, 0);
		ret = error;
	}
	return ret;
}

int AvContentHandlerBase::getTransferProgress(SceUInt64 *done, SceUInt64 *total)
{
	MtpClientContextProgress progress;
	int ret = m_mtpClientManager->GetContextProgress(&progress);

	if (ret != 0) {
		*total = 0;
		*done = 0;
	} else {
		*done = progress.done;
		*total = progress.total;
	}
	return ret;
}

int AvContentHandlerBase::findFolder(const HostAvchBrowseParam &param, SceUInt64 *ohfi)
{
	HostAvchFolderFinder finder(m_mtpClientManager, this);
	int ret = finder.find(param);

	if (ret == 0)
		*ohfi = finder.getFound(0);
	return ret;
}

int AvContentHandlerBase::trimBgCopyContents(HostAvchStatusMgr *status)
{
	MtpBgCopyTaskInfo info;
	paf::LocalFileStat partStat;

	paf::LocalFile::Getstat(paf::string(status->m_partPath).c_str(), &partStat);

	SceInt64 left = status->m_totalSize - status->m_received;

	if ((SceUInt64)partStat.st_size < status->m_partSize)
		left -= partStat.st_size;

	int ret = m_mtpClientManager->BgCopyGetTaskInfo(&info);

	if (ret != 0)
		return ret;

	paf::string path = info.path + "/" + "mtp_contents.bin";
	paf::LocalFileStat stat;

	ret = paf::LocalFile::Getstat(path.c_str(), &stat);
	if (ret != 0)
		return ret;
	if (left == stat.st_size)
		return 0;
	if (left > 0) {
		stat.st_size = left;
		return paf::LocalFile::Chstat(path.c_str(), &stat, SCE_CST_SIZE);
	}
	return 0;
}

int AvContentHandlerBase::stopBgCopy(HostAvchStatusMgr *status, int notification)
{
	int type = 0;

	if (status == NULL)
		return SCE_AVCH_ERROR_INVALID_PROCEDURE;

	int statusType = status->m_type;

	if (statusType != 4 && statusType != 5)
		return SCE_AVCH_ERROR_INVALID_PROCEDURE;
	if (status->m_receiving != 1)
		return SCE_AVCH_ERROR_INVALID_PROCEDURE;
	status->m_quiet = true;
	m_paused = true;
	int contentType = status->m_contentType;

	if (contentType != 0) {
		if (contentType == 1)
			type = 1;
		else if (contentType == 2)
			type = 2;
		else if (contentType == 3)
			type = 3;
	}

	MtpBgCopyTaskReq req;
	paf::string path;

	req.type = type;
	if (statusType == 4) {
		paf::LocalFileStat stat;

		paf::LocalFile::Getstat(paf::string(status->m_partPath).c_str(), &stat);

		SceUInt64 left = status->m_totalSize - status->m_received + stat.st_size;

		if ((SceUInt64)stat.st_size < status->m_partSize)
			left -= stat.st_size;
		req.size = left;
	} else {
		req.size = 0;
	}
	req.name = paf::string(status->m_currentItemName);
	req.doneCount = status->m_doneCount;
	req.totalCount = status->m_itemCount;
	req.progress = status->getProgress() / 10;
	req.remainingTime = status->m_timeLeft;
	if (g_avchMode != 0) {
		req.status = AVCH_MTP_ERROR_BGCOPY_REFUSED;
		m_mtpClientManager->BgCopyNotifyTask(notification, &req);
	} else {
		m_mtpClientManager->BgCopyRequestTask(&req, &path);
	}

	int ret;

	switch (statusType) {
	case 4:
		if (m_mtpClientManager == NULL) {
			ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
		} else {
			int error = m_mtpClientManager->CancelExecution();

			avchConvertError(&error, 0);
			ret = error;
		}
		break;
	case 5:
		if (m_mtpClientManager == NULL) {
			ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
		} else {
			int error = m_mtpClientManager->PauseExportObject();

			avchConvertError(&error, 0);
			ret = error;
		}
		break;
	default:
		return SCE_AVCH_ERROR_INVALID_PROCEDURE;
	}
	if (ret != 0)
		return ret;

	SceUInt32 timeout = 10000000;

	sceKernelWaitSema(m_sema, 1, &timeout);
	if (statusType == 4)
		trimBgCopyContents(status);
	m_mtpClientManager->BgCopyEndTask();
	return ret;
}

int AvContentHandlerBase::getContentType() const
{
	return m_initParam.m_contentType;
}

int AvContentHandlerBase::readBgCopyResume(HostAvchBgCopyResume *resume)
{
	return m_hostConnection->readResume(resume);
}

int AvContentHandlerBase::getHostStorageSize(int storageId, MtpClientStorageSize *size)
{
	paf::thread::RMutexLock lock(m_lock);

	return m_mtpClientManager->GetHostStorageSize(storageId, size);
}

bool AvContentHandlerBase::isCanceled() const
{
	return m_cancelCount != 0;
}

/* a call that reads or writes the host's content starts (true) or ends (false) */
void AvContentHandlerBase::setAccessing(bool accessing)
{
	if (accessing)
		m_accessCount++;
	else if (m_accessCount != 0)
		m_accessCount--;
}

bool AvContentHandlerBase::isAccessing()
{
	return m_accessCount != 0;
}

bool AvContentHandlerBase::isRegisteredPath(const paf::string &path)
{
	HostAvchContentDb db(m_initParam.m_connection, getTableName());
	SceUInt64 mrid = (SceUInt64)-1;
	paf::string normalized;

	normalized = path;
	normalizePath(&normalized);

	bool registered = false;

	if (db.findMrid(normalized, &mrid) == 0)
		registered = mrid != (SceUInt64)-1;
	return registered;
}

int AvContentHandlerBase::isCompanionFile(const paf::string &path)
{
	return 0;
}

int AvContentHandlerBase::removeCompanionFiles(const paf::string &path)
{
	return 0;
}

int AvContentHandlerBase::onInitialize()
{
	return 0;
}

int AvContentHandlerBase::onFinalize()
{
	return 0;
}

int AvContentHandlerBase::beginMetagenSession(HostAvchStatusMgr *status)
{
	int ret;

	status->SetState(AVCH_STATE_METAGEN_OPENING, NULL);
	MetagenSession *session = m_metagen;
	if (session == NULL) {
		ret = loadHelper(AVCH_HELPER_METAGEN);
		if (ret != SCE_OK)
			return ret;
		session = m_metagen;
	}
	ret = session->open(getDatabasePath(), getStorageType());
	status->SetState(AVCH_STATE_METAGEN_OPENED, NULL);
	return ret;
}

int AvContentHandlerBase::endMetagenSession(HostAvchStatusMgr *status)
{
	if (m_metagen != NULL) {
		status->SetState(AVCH_STATE_METAGEN_CLOSING, NULL);
		m_metagen->close();
		unloadHelper(AVCH_HELPER_METAGEN);
		status->SetState(AVCH_STATE_METAGEN_CLOSED, NULL);
	}
	return SCE_OK;
}

int AvContentHandlerBase::importRegisterContents(HostAvchCopyItem **items, int count)
{
	return 0;
}

int AvContentHandlerBase::onImportItemEnd(HostAvchCopyItem *item)
{
	return 0;
}

void AvContentHandlerBase::normalizePath(paf::string *path)
{
}

int AvContentHandlerBase::cancelTransfer()
{
	HostAvchTryLock lock(m_cancelLock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	ret = m_mtpClientManager->CancelExecution();
	avchConvertError(&ret, 0);
	return ret;
}

void AvContentHandlerBase::onExportEnd(HostAvchCopyItem *item)
{
}

int AvContentHandlerBase::notifyProgress(int event, const HostAvchPropertyList *list,
					 HostAvchStatusMgr *status)
{
	return 0;
}

/* removes an exported object's content from the database */
int AvContentHandlerBase::deleteContent(SceUInt64 ohfi)
{
	int ret;

	if (ohfi == (SceUInt64)-1) {
		ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
	} else if (m_contentOperation == NULL) {
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	} else {
		paf::vector<SceInt64> ids;
		ids.push_back(ohfi);
		ContentOperationOption option;
		option.transaction = false;
		option.modulesLoaded = true;
		ContentOperation *operation = m_contentOperation;
		ret = SceContentOperation_70B406BD(operation, &ids, getSchemaName(),
						   avchGetCollaboContentType(getStorageType()),
						   &option);
	}
	return ret;
}

/* removes what an export left behind: a partial file, or the file it wrote to the host's folder */
void AvContentHandlerBase::exportFinishItem(HostAvchCopyItem *item)
{
	paf::string path;

	if (item->m_type == 1) {
		if (!item->m_hasBackup) {
			if (item->m_path.find(".part") != paf::string::npos) {
				path = item->m_path;
			} else {
				if (item->m_dir.size() == 0)
					return;
				path = item->m_dir;
				path.append(1, '/');
				HostAvchPropertyValue value;
				item->m_properties.Get(HOST_AVCH_PROPERTY_HOST_FILE_NAME, &value);
				paf::string name;
				if (value.m_string.size() <= 192)
					name = value.m_string;
				else
					avchTruncateFileName(value.m_string, &name, 192, 192);
				path.append(name);
			}
			avchRemoveFileAndDir(path.c_str(), NULL);
			onExportEnd(item);
		}
	} else if (item->m_path.size() != 0) {
		avchRemoveFileAndDir(item->m_path.c_str(), NULL);
	}
}

/* adds the object's thumbnail to list, unless the host has none */
int AvContentHandlerBase::addThumbnail(const HostAvchMetadataRequest &request, int type,
				       HostAvchPropertyList *list)
{
	HostAvchPropertyValue value(m_initParam.m_heap);
	int ret = getThumbnail(request.m_ohfi, type, &value, list);

	if (ret != 0)
		return ret;
	if (value.m_binary.size() != 0)
		list->m_values.push_back(value);
	return 0;
}

/*
 * Reads the properties request names into list, one value per id (an empty value for one the
 * host does not give). The thumbnail's properties come through getThumbnail, the others
 * through receiveSpecifiedMetadata; the thumbnail is fetched again while the host is busy.
 */
int AvContentHandlerBase::getSpecifiedMetadata(const HostAvchMetadataRequest &request,
					       HostAvchPropertyList *list,
					       HostAvchStatusMgr *status)
{
	if (request.m_ohfi == (SceUInt64)-1)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;

	HostAvchTryLock lock(m_lock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;

	paf::vector<int>::iterator it = request.m_propertyIds.ptr;
	paf::vector<int>::iterator end = request.m_propertyIds.ptr + request.m_propertyIds.count;
	HostAvchMetadataRequest thumbnailRequest(request.m_ohfi);
	HostAvchMetadataRequest metadataRequest(request.m_ohfi);
	bool metadataOnly = true;
	bool hasThumbnail = false;
	HostAvchHostInfo *hostInfo;

	if (list->m_values.capacity() < request.m_propertyIds.size())
		list->m_values.reserve(request.m_propertyIds.size());
	hostInfo = HostAvchHostInfo::GetInstance();
	for (; it != end; ++it) {
		int id = *it;

		if (!avchIsValidPropertyId(id))
			return SCE_AVCH_ERROR_INVALID_ARGUMENT;
		if (avchIsThumbnailPropertyId(id)) {
			hasThumbnail = true;
			thumbnailRequest.m_propertyIds.push_back(id);
		} else {
			metadataRequest.m_propertyIds.push_back(id);
		}
		if (!hostInfo->IsMetadataPropertyId(id))
			metadataOnly = false;
	}

	HostAvchPropertyList thumbnailList;

	do {
		if (metadataOnly) {
			ret = receiveSpecifiedMetadata(request, list, status);
			continue;
		}
		if (hasThumbnail) {
			if (isCanceled(status)) {
				m_mtpClientManager->RequestCancel();
				ret = SCE_AVCH_ERROR_ABORTED;
				continue;
			}

			int thumbnailRet = addThumbnail(thumbnailRequest,
							getThumbnailType(status->m_type),
							&thumbnailList);

			if (thumbnailRet != AVCH_MTP_ERROR_NO_THUMBNAIL) {
				int error = thumbnailRet;
				int converted = avchConvertError(&error, 0);

				if (converted == SCE_AVCH_ERROR_HOST_NOT_FOUND ||
				    converted == SCE_AVCH_ERROR_WIFI_UNAVAILABLE ||
				    converted == SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED ||
				    converted == SCE_AVCH_INFO_EMPTY_DATA ||
				    converted == SCE_AVCH_ERROR_BUSY) {
					ret = thumbnailRet;
					continue;
				}
			}
		}
		if (isCanceled(status)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
			continue;
		}
		end = thumbnailRequest.m_propertyIds.end();
		for (it = thumbnailRequest.m_propertyIds.begin(); it != end; ++it) {
			int id = *it;

			if (!avchIsThumbnailPropertyId(id))
				continue;

			HostAvchPropertyValue value(m_initParam.m_heap);

			if (thumbnailList.Get(id, &value) == 0) {
				/* moves the thumbnail's data over instead of copying it */
				list->m_values.push_back(HostAvchPropertyValue());
				paf::swap(*--list->m_values.end(), value);
			} else {
				list->m_values.push_back(HostAvchPropertyValue());
			}
		}
		if (isCanceled(status)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
			continue;
		}

		HostAvchPropertyList metadataList;

		ret = receiveSpecifiedMetadata(metadataRequest, &metadataList, status);
		if (ret == 0) {
			end = metadataRequest.m_propertyIds.end();
			for (it = metadataRequest.m_propertyIds.begin(); it != end; ++it) {
				HostAvchPropertyValue value;

				if (metadataList.Get(*it, &value) == 0)
					list->m_values.push_back(value);
				else
					list->m_values.push_back(HostAvchPropertyValue());
			}
		}
	} while (ret == SCE_AVCH_ERROR_BUSY && hasThumbnail);
	return ret;
}

/* reads one property other than the thumbnail from the host (name ours) */
static int readMetadataProperty(AvContentHandlerBase *handler, const int *propertyId,
				SceUInt64 ohfi, HostAvchPropertyValue *value)
{
	HostAvchMetadataRequest request(ohfi);
	request.m_propertyIds.push_back(*propertyId);
	HostAvchPropertyList list;
	int ret = handler->receiveSpecifiedMetadata(request, &list, NULL);

	if (ret != 0)
		return ret;
	if (list.m_values.size() != 0) {
		*value = list.m_values[0];
		return ret;
	}
	value->Clear();
	return ret;
}

/* reads one property of an object; property 1 is its thumbnail */
int AvContentHandlerBase::getPropertyValue(const int *propertyId, SceUInt64 ohfi,
					   HostAvchPropertyValue *value)
{
	if (!avchIsValidPropertyId(*propertyId))
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;

	HostAvchTryLock lock(m_lock);
	int ret = lock.getResult();

	if (ret != 0)
		return ret;
	if (*propertyId == 1)
		ret = getThumbnail(ohfi, 1, value, NULL);
	else
		ret = readMetadataProperty(this, propertyId, ohfi, value);
	return ret;
}

/* SceMtpClient's answer to an import the host had sent already: the object is there (name ours) */
#define AVCH_MTP_ERROR_ALREADY_IMPORTED	((int)0x80540011)

/*
 * Receives an item's data into its import folder: a part file left by a paused copy is resumed
 * from its size. A file whose name is all extension is renamed to "<folder>-<extension>".
 */
int AvContentHandlerBase::receiveItemData(HostAvchCopyItem *item)
{
	if (m_mtpClientManager == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	SceUInt64 importedOhfi = (SceUInt64)-3;
	paf::string path = item->m_dir + "/" + item->m_fileName;
	int ret;

	item->m_statusMgr->m_partPath = path;

	bool partFound = paf::LocalFile::IsFile(path.c_str());

	if (item->m_fileNameSet && partFound) {
		paf::LocalFileStat stat;

		item->m_resumeOffset = (SceUInt64)-1;
		if (paf::LocalFile::Getstat(path.c_str(), &stat) == 0)
			item->m_resumeOffset = stat.st_size;

		SceUInt64 size = item->m_size - item->m_resumeOffset;

		if (!(size > 0))
			return SCE_OK;
		ret = m_mtpClientManager->ResumeImportObject(toMtpHandle(item->m_srcHandle),
							     item->m_resumeOffset, size, path.c_str(),
							     &importedOhfi);
	} else {
		ret = m_mtpClientManager->ImportObject(toMtpHandle(item->m_srcHandle),
						       item->m_dir.c_str(), item->m_dir.length() + 1,
						       &importedOhfi, item->m_fileName.c_str());
	}
	if (ret != SCE_OK && ret != AVCH_MTP_ERROR_ALREADY_IMPORTED) {
		item->m_path = item->m_dir + "/" + item->m_fileName;
		return ret;
	}

	MtpClientObjectData data;

	ret = m_mtpClientManager->GetObjectData(importedOhfi, &data);
	if (ret != SCE_OK)
		return ret;
	item->m_path = data.path;

	paf::string dir;
	paf::string name;
	paf::string ext;
	paf::string oldPath;

	paf::common::path::Split(item->m_path, dir, name);
	paf::common::path::SplitExt(item->m_path, dir, ext);
	if (name == ext) {
		oldPath = item->m_path;
		item->m_path = dir + "-" + ext;
		ret = sceIoRename(oldPath.c_str(), item->m_path.c_str());
		if (ret != SCE_OK)
			return ret;
	}
	return ret;
}

/* the high word of an imported file's id; the low word counts the imports (name ours) */
#define AVCH_IMPORT_ID_TAG	0x1234
/* the longest name an imported file is given */
#define AVCH_IMPORT_NAME_MAX	192

/*
 * Copies one object from the host into the preview folder, outside the database: the file is
 * remembered under a new id that deleteImportedObject() and registerImportedObject() take.
 */
int AvContentHandlerBase::importObjects(const void *request, void *result, HostAvchStatusMgr *status,
					int option)
{
	const HostAvchObjectRequest *object = static_cast<const HostAvchObjectRequest *>(request);
	HostAvchImportResult *imported = static_cast<HostAvchImportResult *>(result);
	int ret;

	status->start(NULL);
	status->startNotifier(this);

	paf::string dir = getPreviewPath();

	paf::Dir::CreateRecursive(dir.c_str());
	m_mtpClientManager->BeginLargeBuffer();
	status->SetState(7, NULL);
	do {
		HostAvchMetadataRequest metadata(object->m_ohfi);
		paf::vector<int> ids;

		ids.push_back(HOST_AVCH_PROPERTY_CONTENT_SIZE);
		ids.push_back(HOST_AVCH_PROPERTY_HOST_FILE_NAME);
		metadata.m_propertyIds = ids;

		HostAvchPropertyList list;

		ret = getSpecifiedMetadata(metadata, &list, status);
		if (ret != SCE_OK)
			break;

		HostAvchPropertyValue sizeValue;
		HostAvchPropertyValue nameValue;

		ret = list.Get(HOST_AVCH_PROPERTY_CONTENT_SIZE, &sizeValue);
		if (ret != SCE_OK)
			break;
		if (m_maxFileSize > 0 && sizeValue.m_int64 > m_maxFileSize) {
			ret = SCE_AVCH_ERROR_TOO_LARGE_SIZE;
			break;
		}
		ret = list.Get(HOST_AVCH_PROPERTY_HOST_FILE_NAME, &nameValue);
		if (ret != SCE_OK)
			break;
		status->SetState(8, NULL);

		SceUInt32 size = sizeValue.m_int64;

		status->setItemCount(1, size);
		if (isCanceled(status)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}

		HostAvchCopyItem item(status, object->m_ohfi);

		item.m_dir = dir;
		item.m_size = size;

		paf::string fileName;

		if (nameValue.m_string.size() > AVCH_IMPORT_NAME_MAX)
			avchTruncateFileName(nameValue.m_string, &fileName, AVCH_IMPORT_NAME_MAX,
					     AVCH_IMPORT_NAME_MAX);
		else
			fileName = nameValue.m_string;
		item.m_fileName = fileName;
		status->SetState(23, &item);
		ret = receiveItemData(&item);
		status->SetState(24, &item);
		if (ret != SCE_OK) {
			avchRemoveFileAndDir(item.m_path.c_str(), NULL);
			break;
		}
		imported->m_path = item.m_path;

		HostAvchFileRecord record;

		record.m_ohfi = object->m_ohfi;
		record.m_path = item.m_path;
		record.m_size = 0;

		SceUInt64 id = ((SceUInt64)AVCH_IMPORT_ID_TAG << 32) | m_nextImportId;

		paf::pair<SceUInt64, HostAvchFileRecord> entry(id, record);

		m_importedFiles.insert(entry);
		if (m_nextImportId == 0xFFFFFFFF)
			m_nextImportId = 1;
		else
			m_nextImportId++;
		imported->m_id = id;
	} while (0);
	if (ret == SCE_OK)
		status->SetState(39, NULL);
	status->stopNotifier();
	m_mtpClientManager->EndLargeBuffer();
	return ret;
}

/* receives one object from the host into its import folder (the status numbers are the copy's steps) */
int AvContentHandlerBase::importReceiveItem(HostAvchCopyItem *item)
{
	int ret = 0;
	HostAvchStatusMgr *status = item->m_statusMgr;
	int state = status->m_state;

	if (state == 12 || state == 9 || state == 53 || state == 19) {
		status->SetState(17, NULL);
		if (item->m_dir.size() == 0)
			item->m_dir = getImportDir(0);
		HostAvchPropertyValue value;
		item->m_properties.Get(HOST_AVCH_PROPERTY_HOST_FILE_NAME, &value);
		paf::string name(value.m_string);
		paf::string fileName;
		if (!item->m_fileNameSet)
			makeUniqueImportDir(item, name);
		addPartialExtension(name);
		if (name.size() <= 192)
			fileName = name;
		else
			avchTruncateFileNameKeepTwoExtensions(name, &fileName, 192, 192);
		item->m_fileName = fileName;
		item->m_statusMgr->SetState(18, NULL);
	}
	state = item->m_statusMgr->m_state;
	if (state == 14 || state == 19) {
		item->m_statusMgr->m_itemReceived = false;
		item->m_statusMgr->SetState(23, item);
		ret = receiveItemData(item);
		if (ret == 0) {
			commitPartialFile(item);
			item->m_statusMgr->SetState(24, item);
			item->m_statusMgr->m_itemReceived = true;
		}
	}
	return ret;
}

/* the received file put into the database; an overwrite keeps the replaced object's id */
int AvContentHandlerBase::importRegisterContent(HostAvchCopyItem *item)
{
	int ret;

#line 1974
	AVCH_ASSERT(m_metagen);
	item->m_statusMgr->SetState(AVCH_STATE_REGISTERING, item);
	int conflict = item->m_conflictResult;
	HostAvchStatusMgr *status = item->m_statusMgr;
	SceUInt64 mrid = 0;
	if (conflict == AVCH_CONFLICT_OVERWRITE)
		mrid = item->m_dstOhfi;
	if (item->m_record.get() == NULL && isCanceled(status)) {
		m_mtpClientManager->RequestCancel();
		return SCE_AVCH_ERROR_ABORTED;
	}
	ret = m_metagen->generateFile(item->m_path, &mrid);
	if (ret != SCE_OK) {
		if (mrid != 0)
			item->m_registeredOhfi = mrid;
	} else {
		if (item->m_conflictResult == AVCH_CONFLICT_OVERWRITE && item->m_hasBackup) {
			avchRemoveFileAndDir(item->m_backupPath.c_str(), NULL);
			item->m_hasBackup = false;
		}
		if (item->m_conflictResult == AVCH_CONFLICT_OVERWRITE)
			item->m_registeredOhfi = item->m_dstOhfi;
		else if (mrid != 0)
			item->m_registeredOhfi = mrid;
		item->m_statusMgr->SetState(AVCH_STATE_REGISTERED, item);
	}
	return ret;
}

/* name becomes the name of the file the data is received into */
void AvContentHandlerBase::addPartialExtension(paf::string &name)
{
	paf::string partialName = name + ".part";
	name = partialName;
}

/* the suffixed folders makeUniqueImportDir() tries */
#define AVCH_IMPORT_DIR_MAX	500

/*
 * A new or renamed item goes to a folder no file of its name is in yet: m_dir, else m_dir with
 * the first free three-digit suffix. An overwrite without a backup writes to the overwritten
 * file's folder.
 */
void AvContentHandlerBase::makeUniqueImportDir(HostAvchCopyItem *item, paf::string name)
{
	int result = item->m_conflictResult;

	if (result == AVCH_CONFLICT_RENAME || result == 0 ||
	    (result == AVCH_CONFLICT_OVERWRITE && item->m_hasBackup)) {
		paf::string dir = item->m_dir + '/';

		for (int index = 0; index < AVCH_IMPORT_DIR_MAX; index++) {
			paf::string path = item->m_dir + '/';

			path.append(name);
			if (!paf::LocalFile::IsFile(path.c_str())) {
				if (!paf::Dir::IsExist(item->m_dir.c_str()))
					paf::Dir::CreateRecursive(item->m_dir.c_str());
				break;
			}

			char suffix[16];

			sce_paf_snprintf(suffix, sizeof(suffix), "%03x", index);
			item->m_dir = dir;
			item->m_dir += suffix;
		}
	} else if (result == AVCH_CONFLICT_OVERWRITE && !item->m_hasBackup &&
		   item->m_dir.length() != 0) {
		item->m_dir = paf::common::StripFilename(item->m_dstName, "P");
	}
}

void AvContentHandlerBase::exportRemoveItem(HostAvchCopyItem *item)
{
	avchRemoveFileAndDir(item->m_path.c_str(), item->m_dir.c_str());
}

HostContentCacheMgr *AvContentHandlerBase::getContentCacheMgr()
{
	return s_contentCacheMgr;
}

paf::job::JobQueue *AvContentHandlerBase::getJobQueue(int index)
{
	if (index < 4)
		return s_jobQueues[index];
	return NULL;
}

int g_avchMode;

/* the host's settings, as its param elements leave them */
static HostAvchHostConfig s_hostConfig;

void avchSetMode(int mode)
{
	g_avchMode = mode;
}

HostAvchHostConfig *avchGetHostConfig()
{
	return &s_hostConfig;
}

int avchSetHostParam(const HostAvchHostParam &param)
{
	HostAvchHostConfig *config = &s_hostConfig;
	int ret = 0;

	switch (param.m_id) {
	case AVCH_HOST_PARAM_POWER:
		config->m_powerMode = param.m_value & 0xF;
		config->m_powerSubMode = (param.m_value & 0xF0) >> 8;
		config->m_minBatteryLevel = (param.m_value & 0xFF00) >> 16;
		break;
	case 1:
		config->m_timeoutMode = param.m_value & 0xF;
		config->m_timeout = (param.m_value >> 8) & 0xFF;
		break;
	case 2:
		config->m_notifyMode = param.m_value & 0xFF;
		config->m_notifyLevel = (param.m_value & 0xFF00) >> 16;
		break;
	case 4:
		config->m_retryMode = param.m_value & 0xFF;
		config->m_retryTimeout = (param.m_value & 0xFF00) >> 16;
		break;
	case 5:
		config->m_reservedSize = param.m_value;
		break;
	case 7:
		config->m_option = param.m_value;
		break;
	case 8:
		config->m_flags = param.m_value;
		break;
	case 9:
		config->m_settingOverride = param.m_value;
		break;
	default:
		ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
		break;
	}
	return ret;
}

int AvContentHandlerBase::isExportSupported(HostAvchCopyItem *item)
{
	return 1;
}

SceUInt64 AvContentHandlerBase::toObjectHandle(SceUInt32 handle)
{
	switch (handle) {
	case 1:
	case 2:
	case 3:
		return AVCH_ROOT_OHFI;
	default:
		return handle;
	}
}

/* each object the query lists, to the query's item callbacks */
void AvContentHandlerBase::mtpNotifyRecvHostObjectInfoAdapter(HostAvchObjectInfo &object,
							      void *userdata)
{
#line 457
	AVCH_ASSERT(userdata);

	HostAvchQueryContext *context = static_cast<HostAvchQueryContext *>(userdata);
	AvContentHandlerBase *handler = context->handler;

	if (handler->m_itemCb != NULL)
		handler->m_itemCb(object, handler->m_itemArg);
	if (handler->m_rawItemCb != NULL) {
		HostAvchItemInfo item(object.m_kind, object.m_ohfi, object.m_ohfiParent, object.m_title);

		handler->m_rawItemCb(&item, handler->m_itemArg);
	}
}

/*
 * The properties asked for, from the object the host sent, into the list. The handles, title,
 * status and copy flag come from the object's own fields, the others from its properties.
 */
void AvContentHandlerBase::mtpNotifyGetSpecifiedMeta(HostAvchObjectInfo &object, void *userdata)
{
#line 827
	AVCH_ASSERT(userdata);

	HostAvchSpecifiedContext *context = static_cast<HostAvchSpecifiedContext *>(userdata);
	const paf::vector<int> &propertyIds = *context->propertyIds;

	if (propertyIds.size() == 0)
		return;

	paf::vector<int>::iterator end = propertyIds.ptr + propertyIds.size();

	for (paf::vector<int>::iterator it = propertyIds.ptr; it != end; ++it) {
		int id = *it;

		switch (id) {
		case HOST_AVCH_PROPERTY_TITLE:
			if (object.m_title.length() != 0) {
				HostAvchPropertyVar var;

				var.SetString(HOST_AVCH_PROPERTY_TITLE, object.m_title);
				context->list->m_values.push_back(var.m_value);
			}
			break;
		case HOST_AVCH_PROPERTY_CONTENT_STATUS:
			if (object.m_status != 0) {
				HostAvchPropertyVar var;

				var.SetInt(HOST_AVCH_PROPERTY_CONTENT_STATUS, object.m_status);
				context->list->m_values.push_back(var.m_value);
			}
			break;
		case HOST_AVCH_PROPERTY_OHFI_PARENT:
			if (object.m_ohfiParent == (SceUInt64)-1) {
				/* over USB the parent is the folder last listed */
				if (context->handler == NULL)
					break;

				MtpClientStatus hostStatus;

				context->handler->m_mtpClientManager->GetHostStatus(&hostStatus);
				if (hostStatus.transport != 1 && hostStatus.transport != 10)
					break;
				object.m_ohfiParent = context->handler->m_queriedParent;
			}
			{
				HostAvchPropertyVar var;

				var.SetOhfi(HOST_AVCH_PROPERTY_OHFI_PARENT, object.m_ohfiParent);
				context->list->m_values.push_back(var.m_value);
			}
			break;
		case HOST_AVCH_PROPERTY_IS_COPY_PROHIBITED: {
			HostAvchPropertyVar var;

			/* Sony's: the answer goes out as the content status */
			var.SetBool(HOST_AVCH_PROPERTY_CONTENT_STATUS, !object.m_isNew);
			context->list->m_values.push_back(var.m_value);
			break;
		}
		case HOST_AVCH_PROPERTY_AVCH_ID:
			if (object.m_ohfi != (SceUInt64)-1) {
				HostAvchPropertyVar var;

				var.SetOhfi(HOST_AVCH_PROPERTY_AVCH_ID, object.m_ohfi);
				context->list->m_values.push_back(var.m_value);
			}
			break;
		case HOST_AVCH_PROPERTY_IS_DRM: {
			HostAvchPropertyVar var;

			if (object.m_properties.Get(HOST_AVCH_PROPERTY_IS_DRM, &var.m_value) != 0 ||
			    !var.m_value.m_bool)
				var.SetBool(HOST_AVCH_PROPERTY_IS_DRM, false);
			else
				var.SetBool(HOST_AVCH_PROPERTY_IS_DRM, true);
			context->list->m_values.push_back(var.m_value);
			break;
		}
		default: {
			HostAvchPropertyValue value;

			if (object.m_properties.Get(id, &value) == 0)
				context->list->m_values.push_back(value);
			break;
		}
		}
	}
}

/* the properties of the thumbnail, from the object the host sent before it */
void AvContentHandlerBase::mtpNotifyGetThumbnailMeta(HostAvchObjectInfo &object, void *userdata)
{
#line 1059
	AVCH_ASSERT(userdata);

	HostAvchSpecifiedContext *context = static_cast<HostAvchSpecifiedContext *>(userdata);

	if (object.m_properties.m_values.size() == 0)
		return;

	HostAvchPropertyValueList::iterator end = object.m_properties.m_values.ptr +
					     object.m_properties.m_values.size();

	for (HostAvchPropertyValueList::iterator it = object.m_properties.m_values.ptr; it != end; ++it) {
		if (avchIsThumbnailPropertyId(it->m_id))
			context->list->m_values.push_back(*it);
	}
}

/* the states of an item's object info (names ours) */
#define AVCH_STATE_COPYING			8
#define AVCH_STATE_OBJECT_INFO_RECEIVED		12
#define AVCH_STATE_ITEM_METADATA_READING	19
#define AVCH_STATE_ITEM_METADATA_READ		20
#define AVCH_STATE_ITEM_FAILED			60

/* what setupImportRequest() is told a copy's request is for (name ours) */
#define AVCH_REQUEST_COPY_METADATA		8

/*
 * An item's object info arrived: during a copy its metadata is read (or taken from the group it
 * belongs to) and checked against what is there, then the handler is told. A failed item has
 * what is waiting to be registered registered.
 */
int AvContentHandlerBase::receiveObjectInfo(HostAvchCopyItem *item)
{
	int ret = SCE_OK;
	int infoRet = SCE_OK;
	HostAvchMetadataRequest request(item->m_srcHandle);
	HostAvchStatusMgr *status = item->m_statusMgr;

	do {
		if (status->m_state == AVCH_STATE_COPYING) {
			if (isCanceled(item->m_statusMgr)) {
				m_mtpClientManager->RequestCancel();
				ret = SCE_AVCH_ERROR_ABORTED;
				break;
			}

			bool readMetadata = true;

			if (item->m_statusMgr->m_groupProperties.get() != NULL) {
				HostAvchPropertyValue value;

				infoRet = item->m_statusMgr->m_groupProperties->Get(HOST_AVCH_PROPERTY_AVCH_ID,
										    &value);
				if (infoRet == SCE_OK)
					readMetadata = value.m_int64 != item->m_srcHandle;
			}
			if (readMetadata) {
				ret = setupImportRequest(&request, AVCH_REQUEST_COPY_METADATA);
				if (ret != SCE_OK)
					break;
				if (isCanceled(item->m_statusMgr)) {
					m_mtpClientManager->RequestCancel();
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
				for (int stage = 1; stage <= 4; stage++) {
					if (m_filters[stage].m_callback.m_func != NULL)
						item->m_statusMgr->addPropertyIds(stage, &request.m_propertyIds);
				}
				if (item->m_statusMgr->m_countAll)
					item->m_statusMgr->addItemIndices(&request.m_propertyIds);
				if (isCanceled(item->m_statusMgr)) {
					m_mtpClientManager->RequestCancel();
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
				item->m_statusMgr->SetState(AVCH_STATE_ITEM_METADATA_READING, NULL);
				ret = importReceiveMetadata(&request, item);
				item->m_statusMgr->SetState(AVCH_STATE_ITEM_METADATA_READ, NULL);
				if (ret != SCE_OK)
					break;

				HostAvchPropertyValue size;

				ret = item->m_properties.Get(HOST_AVCH_PROPERTY_CONTENT_SIZE, &size);
				if (ret != SCE_OK)
					break;
				if (m_maxFileSize > 0 && size.m_int64 > m_maxFileSize) {
					ret = SCE_AVCH_ERROR_TOO_LARGE_SIZE;
					break;
				}
				if (m_registerItems.size() == 0)
					item->m_statusMgr->setCurrentItemName(item);
				if (isCanceled(item->m_statusMgr)) {
					m_mtpClientManager->RequestCancel();
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
			} else {
				/* the group's first item: its properties were kept */
				item->m_properties = *item->m_statusMgr->m_groupProperties;
			}
			ret = importCheckContent(item);
			if (ret != SCE_OK)
				break;
			status = item->m_statusMgr;
		}
		status->SetState(AVCH_STATE_OBJECT_INFO_RECEIVED, NULL);
		if (isCanceled(item->m_statusMgr)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}
		infoRet = onObjectInfoReceived(item);
	} while (0);
	if (ret != SCE_OK) {
		item->m_statusMgr->SetState(AVCH_STATE_ITEM_FAILED, item);
		if (m_registerItems.size() != 0) {
			importRegisterContents(m_registerItems.ptr, m_registerItems.size());
			m_registerItems.clear();
		}
	} else if (infoRet != SCE_OK) {
		ret = infoRet;
	}
	return ret;
}

int AvContentHandlerBase::onObjectInfoReceived(HostAvchCopyItem *item)
{
	return 0;
}

int AvContentHandlerBase::beginItemTransaction(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (item->m_statusMgr->isBeginTransaction() && !item->m_statusMgr->isInTransaction()) {
		ret = m_metagen->beginTransaction();
		if (ret == SCE_OK) {
			item->m_statusMgr->setBeginTransaction(false);
			item->m_statusMgr->setInTransaction(true);
		}
	}
	return ret;
}

int AvContentHandlerBase::checkCopyResult(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (item->m_conflictResult == 1) {
		commitItemTransaction(item);
	} else {
		importFinishItem(item);
		commitItemTransaction(item);
		ret = importReceiveItem(item);
		if (ret == SCE_OK) {
			if (item->m_conflictOption != 0)
				return ret;
			ret = beginItemTransaction(item);
			if (ret == SCE_OK)
				return ret;
		}
		item->m_error = ret;
	}
	return ret;
}

/* a path for a preview the call makes: under the preview folder, named from the clock */
paf::string AvContentHandlerBase::getPreviewPath() const
{
	paf::string dir("ux0:/temp/auto_delete/AVCH/preview");
	paf::string base = dir + "/";

	return base + makeUniqueName();
}

/*
 * whether the item is copied: with content operations, the caller may skip an item its stage
 * has a filter for; an item with a same-named object takes the caller's answer
 */
int AvContentHandlerBase::importCheckContent(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (m_contentOperation != NULL) {
		HostAvchPropertyValue value;

		if (item->m_properties.Get(HOST_AVCH_PROPERTY_AVCH_ID, &value) == 0 &&
		    m_filters[item->m_storageIndex = avchGetOhfiStorage(value.m_int64)].m_callback.m_func !=
			    NULL &&
		    (SceUInt8)item->m_statusMgr->requestCopyDetermination(item) == HOST_AVCH_STATUS_SKIP) {
			item->m_conflictResult = AVCH_CONFLICT_SKIP;
		} else {
			ret = importPrepareItem(item);
			if (ret == SCE_OK && item->m_dstOhfi != (SceUInt64)-1) {
				SceUInt8 answer =
					item->m_statusMgr->reportConflict(0, (SceUInt64)-1, ret, item);

				switch (answer) {
				case HOST_AVCH_STATUS_OK:
				case HOST_AVCH_STATUS_SKIP:
					item->m_conflictResult = AVCH_CONFLICT_SKIP;
					break;
				case AVCH_CONFLICT_RENAME:
					item->m_conflictResult = AVCH_CONFLICT_RENAME;
					break;
				case HOST_AVCH_STATUS_OVERWRITE:
					item->m_conflictResult = AVCH_CONFLICT_OVERWRITE;
					break;
				case HOST_AVCH_STATUS_ERROR:
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				default:
					break;
				}
			}
		}
	}
	return ret;
}

/* the states around a register (names ours) */
#define AVCH_STATE_REGISTER_ENDING	31
#define AVCH_STATE_REGISTER_DONE	39

int AvContentHandlerBase::endRegister(HostAvchStatusMgr *status)
{
	m_contentOperation = NULL;
	m_avDb = NULL;
	if (g_avchMode == 0)
		m_mtpClientManager->EndLargeBuffer();
	status->stopNotifier();
	status->recordUsage(getStorageType());
	return 0;
}

/* the steps of an item's export (names ours) */
#define AVCH_EXPORT_STEP_PATH		6
#define AVCH_EXPORT_STEP_REQUEST	7
#define AVCH_EXPORT_STEP_METADATA	8
#define AVCH_EXPORT_STEP_PREPARE	9
#define AVCH_EXPORT_STEP_CHECK		10
#define AVCH_EXPORT_STEP_SEND		11
#define AVCH_EXPORT_STEP_END		12

/* the call states around the export steps (names ours) */
#define AVCH_STATE_PATH_READING		5
#define AVCH_STATE_PATH_READ		6
#define AVCH_STATE_HOST_CHECKING	11
#define AVCH_STATE_HOST_CHECKED		12
#define AVCH_STATE_EXPORT_PREPARING	25
#define AVCH_STATE_EXPORT_PREPARED	26
#define AVCH_STATE_EXPORTING		8
#define AVCH_STATE_EXPORT_ENDING	31
#define AVCH_STATE_EXPORT_DONE		39
#define AVCH_STATE_EXPORT_ITEM_DONE	35

/* what the setup*Request calls are told the request is for (names ours) */
#define AVCH_REQUEST_EXPORT_SIZE	5
#define AVCH_REQUEST_EXPORT_ITEM	8

/* notifyProgress's event once an object to export was sized (name ours) */
#define AVCH_PROGRESS_EXPORT_SIZE	5

int AvContentHandlerBase::exportItem(HostAvchExportItem *item, HostAvchContentDb *db)
{
	HostAvchStep steps[] = {
		{ AVCH_EXPORT_STEP_PATH, AVCH_STATE_PATH_READING, AVCH_STATE_PATH_READ },
		{ AVCH_EXPORT_STEP_REQUEST, 0, 0 },
		{ AVCH_EXPORT_STEP_METADATA, 0, 0 },
		{ AVCH_EXPORT_STEP_PREPARE, AVCH_STATE_EXPORT_PREPARING, AVCH_STATE_EXPORT_PREPARED },
		{ AVCH_EXPORT_STEP_CHECK, AVCH_STATE_HOST_CHECKING, AVCH_STATE_HOST_CHECKED },
		{ AVCH_EXPORT_STEP_SEND, 0, 0 },
		{ AVCH_EXPORT_STEP_END, 0, 0 },
	};
	HostAvchStep *step = steps;
	int ret = SCE_OK;

	/* an export the background copy service goes on with starts at the sending */
	if (g_avchMode == 1 && item->m_statusMgr->m_state == 19) {
		while (step->step != AVCH_EXPORT_STEP_END && step->step != AVCH_EXPORT_STEP_SEND)
			step++;
	}

	HostAvchMetadataRequest request((SceUInt64)-1);
	HostAvchPropertyList properties;

	for (; step->step != AVCH_EXPORT_STEP_END; step++) {
		if (isCanceled(item->m_statusMgr)) {
			m_mtpClientManager->RequestCancel();
			return SCE_AVCH_ERROR_ABORTED;
		}
		if (step->beginState != 0)
			item->m_statusMgr->SetState(step->beginState, item);
		switch (step->step) {
		case AVCH_EXPORT_STEP_PATH:
			ret = getItemPath(db, item);
			break;
		case AVCH_EXPORT_STEP_REQUEST:
			ret = setupExportRequest(&request, AVCH_REQUEST_EXPORT_ITEM);
			break;
		case AVCH_EXPORT_STEP_METADATA: {
			ret = db->getMetadata(item->m_ohfi, &request, &properties);
			{
				HostAvchPropertyList saved(item->m_properties);

				item->m_properties = properties;
				properties = saved;
			}
			item->m_statusMgr->setCurrentItemName(item);
			break;
		}
		case AVCH_EXPORT_STEP_PREPARE:
			ret = exportPrepareItem(item);
			break;
		case AVCH_EXPORT_STEP_CHECK:
			ret = exportCheckItem(item);
			break;
		case AVCH_EXPORT_STEP_SEND:
			if (item->m_conflictResult != 1)
				ret = exportSendItem(item);
			break;
		default:
			break;
		}
		if (step->endState != 0)
			item->m_statusMgr->SetState(step->endState, item);
		if (ret != SCE_OK) {
			item->m_error = ret;
			break;
		}
	}
	return ret;
}

int AvContentHandlerBase::checkHostFreeSpace(HostAvchStatusMgr *status, int storageId)
{
	paf::thread::RMutexLock lock(m_lock);
	int ret;

	do {
		if (m_mtpClientManager == NULL) {
			ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
			break;
		}

		MtpClientStorageSize size;

		ret = getHostStorageSize(storageId, &size);
		if (ret != SCE_OK)
			break;

		SceUInt64 freeSpace = s_hostConfig.m_reservedSize;

		if (freeSpace == 0)
			freeSpace = size.freeSpace;
		if (status->m_totalSize >= freeSpace) {
			SceUInt64 shortage = status->m_totalSize - freeSpace;

			if ((SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1,
							  SCE_AVCH_ERROR_NO_FREE_SPACE, &shortage) ==
			    HOST_AVCH_STATUS_ERROR) {
				ret = SCE_AVCH_ERROR_ABORTED;
				break;
			}
			ret = SCE_OK;
		}
		if (size.maxObjects <= size.objectCount + status->m_itemCount) {
			if ((SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1,
							  SCE_AVCH_ERROR_ITEMCOUNT_LIMIT_EXCEEDED,
							  NULL) == HOST_AVCH_STATUS_ERROR) {
				ret = SCE_AVCH_ERROR_ABORTED;
				break;
			}
			ret = SCE_OK;
		}
	} while (0);
	return ret;
}

int AvContentHandlerBase::exportObjects(HostAvchOhfiList &list, HostAvchStatusMgr *status)
{
	HostAvchContentDb db(m_initParam.m_connection, getTableName());
	int rootHandle = -4;
	ContentOperation operation;
	int ret;

	SceContentOperation_668CB1E5(&operation);
	do {
		if (m_mtpClientManager == NULL) {
			ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
			break;
		}
		if (list.count == 0) {
			ret = SCE_AVCH_INFO_EMPTY_DATA;
			break;
		}
		ret = SceContentOperation_1A67467D(&operation, m_initParam.m_connection, NULL);
		if (ret != SCE_OK)
			break;
		m_contentOperation = &operation;
		ret = status->start(NULL);
		if (ret != SCE_OK)
			break;
		status->startNotifier(this);
		ret = checkBattery(status);
		if (ret != SCE_OK)
			break;

		HostAvchContentRecord record;
		SceUInt64 totalSize = 0;

		/* the objects' properties and sizes first; an object the caller drops leaves the list */
		for (HostAvchOhfiList::iterator it(list.ptr); it < list.end();) {
			SceUInt64 ohfi = *it;
			HostAvchMetadataRequest request(ohfi);
			HostAvchPropertyList properties;
			bool erased = false;

			for (int step = 0; step < 3; step++) {
				switch (step) {
				case 0:
					ret = setupExportRequest(&request, AVCH_REQUEST_EXPORT_SIZE);
					break;
				case 1:
					ret = db.getMetadata(ohfi, &request, &properties);
					break;
				case 2: {
					HostAvchPropertyValue path;

					ret = properties.Get(HOST_AVCH_PROPERTY_CONTENT_PATH, &path);
					if (ret != SCE_OK)
						break;

					SceIoStat stat;

					ret = sceIoGetstat(path.m_string.c_str(), &stat);
					if (ret != SCE_OK)
						break;
					notifyProgress(AVCH_PROGRESS_EXPORT_SIZE, &properties, status);
					totalSize += stat.st_size;
					break;
				}
				}
				if (isCanceled(status)) {
					m_mtpClientManager->RequestCancel();
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
				if (ret != SCE_OK) {
					SceUInt8 answer = status->reportError(0, ohfi, (SceUInt64)-1, ret,
									      NULL, HostAvchObjectRef(ohfi));

					if (answer == HOST_AVCH_STATUS_ERROR) {
						ret = SCE_AVCH_ERROR_ABORTED;
						break;
					}
					if (answer == HOST_AVCH_STATUS_OK) {
						it = list.erase(it);
						erased = true;
						ret = SCE_OK;
						if (list.count == 0)
							ret = SCE_AVCH_INFO_EMPTY_DATA;
						break;
					}
					ret = SCE_OK;
				}
			}
			if (ret != SCE_OK)
				break;
			if (!erased)
				++it;
		}
		if (ret != SCE_OK)
			break;
		status->setItemCount(list.count, totalSize);
		ret = getRootHandle(&rootHandle);
		if (ret < 0)
			break;
		ret = checkHostFreeSpace(status, rootHandle);
		if (ret != SCE_OK) {
			if ((SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1, ret, NULL) ==
			    HOST_AVCH_STATUS_ERROR) {
				ret = SCE_AVCH_ERROR_ABORTED;
				break;
			}
			ret = SCE_OK;
		}
		status->SetState(AVCH_STATE_EXPORTING, NULL);

		/* a paused export goes on from the object it stopped at */
		HostAvchOhfiList::iterator it(list.ptr);
		HostAvchExportItem *restored = NULL;

		if (g_avchMode == 1) {
			restored = new HostAvchExportItem(status, (SceUInt64)-1, -4);
			if (restored == NULL) {
				ret = SCE_AVCH_ERROR_NO_MEMORY;
				break;
			}
			m_hostConnection->readObject(restored);
			for (; it < list.end(); ++it) {
				if (*it == restored->m_ohfi)
					break;
			}
		}
		for (; it < list.end(); ++it) {
			SceUInt64 ohfi = *it;
			HostAvchExportItem *item = NULL;

			if (g_avchMode == 1 && restored != NULL) {
				item = new HostAvchExportItem(*restored);
				delete restored;
				restored = NULL;
			}
			if (item == NULL) {
				item = new HostAvchExportItem(status, ohfi, rootHandle);
				if (item == NULL) {
					ret = SCE_AVCH_ERROR_NO_MEMORY;
					break;
				}
			}
			if (!m_paused)
				ret = exportItem(item, &db);
			if (m_paused) {
				item->m_error = SCE_AVCH_ERROR_PAUSED;
				ret = SCE_AVCH_ERROR_PAUSED;
				status->reportError(0, ohfi, (SceUInt64)-1, SCE_AVCH_ERROR_PAUSED, NULL,
						    HostAvchObjectRef(ohfi));

				HostAvchBgCopyResume resume = { HOST_AVCH_BGCOPY_RESUME_EXPORT };

				resume.m_contentType = item->m_statusMgr->m_contentType;
				resume.m_exportOhfis = &list;
				m_hostConnection->writeResume(&resume);
				m_hostConnection->writeObject(item);
				delete item;
				break;
			}
			if (ret != SCE_OK) {
				int error = ret;

				avchConvertError(&error, 0);
				if (error == SCE_AVCH_ERROR_PAUSED) {
					delete item;
					ret = SCE_AVCH_ERROR_PAUSED;
					break;
				}

				SceUInt8 answer = status->reportError((int)ohfi, ohfi, (SceUInt64)-1, ret,
								      NULL, HostAvchObjectRef(ohfi));

				if (answer == HOST_AVCH_STATUS_ERROR) {
					delete item;
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
				if (answer == HOST_AVCH_STATUS_OK)
					item->m_conflictOption = 1;
				delete item;
				item = NULL;
				ret = SCE_OK;
			}
			status->SetState(AVCH_STATE_EXPORT_ITEM_DONE, item);
		}
		delete restored;
	} while (0);
	m_contentOperation = NULL;
	status->SetState(AVCH_STATE_EXPORT_ENDING, NULL);
	if (ret == SCE_OK)
		status->SetState(AVCH_STATE_EXPORT_DONE, NULL);
	else
		ret = (SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1, ret, NULL) ==
		      HOST_AVCH_STATUS_ERROR ? SCE_AVCH_ERROR_ABORTED : SCE_OK;
	endRegister(status);
	if (m_paused) {
		sceKernelSignalSema(m_sema, 1);
		m_paused = false;
	}
	SceContentOperation_AF89DF37(&operation);
	return ret;
}

int AvContentHandlerBase::registerContents(const void *request, HostAvchStatusMgr *status)
{
	const HostAvchOhfiList *ohfis = static_cast<const HostAvchOhfiList *>(request);
	HostAvchContentDb db(m_initParam.m_connection, getTableName());
	int ret;

	m_avDb = &db;
	if (ohfis->size() == 0 && g_avchMode == 0)
		return SCE_AVCH_INFO_EMPTY_DATA;
	status->start(m_initParam.m_heap);
	status->startNotifier(this);
	do {
		paf::string table;
		int count;

		switch (status->m_contentType) {
		case 1:
			table = "tbl_VPContent";
			break;
		case 2:
			table = "tbl_Music";
			break;
		case 3:
			table = "tbl_Video";
			break;
		}
		m_avDb->getCount(table, &count);
		status->m_baseCount = count;
		status->m_countAll = false;
		if (avchHasOhfiGroup(ohfis->at(0))) {
			if (m_folderHandler == NULL) {
				ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
				break;
			}
			status->m_countAll = true;
			ret = prepareCopy(request, status);
		} else {
			ret = registerContentOperation(request, status);
		}
	} while (0);
	status->SetState(AVCH_STATE_REGISTER_ENDING, NULL);
	endContentOperation(status);
	if (ret == 0)
		status->SetState(AVCH_STATE_REGISTER_DONE, NULL);
	endRegister(status);
	if (m_paused) {
		sceKernelSignalSema(m_sema, 1);
		m_paused = false;
	}
	return ret;
}

int AvContentHandlerBase::endContentOperation(HostAvchStatusMgr *status)
{
	endMetagenSession(status);
	unloadHelper(AVCH_HELPER_CONTENT_OPERATION);
	return 0;
}

int AvContentHandlerBase::checkBattery(HostAvchStatusMgr *status)
{
	int ret = SCE_OK;
	int level;

	if (g_avchMode == 0)
		m_mtpClientManager->BeginLargeBuffer();
	if (s_hostConfig.m_powerMode != 1 &&
	    (s_hostConfig.m_powerMode == 2 ||
	     (scePowerIsPowerOnline() <= 0 && (level = scePowerGetBatteryLifePercent()) >= 0 &&
	      level < s_hostConfig.m_minBatteryLevel)) &&
	    (SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1,
					  SCE_AVCH_INFO_LOW_BATTERY, NULL) == HOST_AVCH_STATUS_ERROR)
		ret = SCE_AVCH_ERROR_ABORTED;
	return ret;
}

int AvContentHandlerBase::beginContentOperation(HostAvchStatusMgr *status)
{
	int ret = loadHelper(AVCH_HELPER_CONTENT_OPERATION);

	if (ret == SCE_OK)
		ret = beginMetagenSession(status);
	return ret;
}

int AvContentHandlerBase::prepareRegister(const HostAvchOhfiList *request,
					  HostAvchStatusMgr *status, HostAvchOhfiList *ids)
{
	int ret;

	if (request->size() == 0)
		return SCE_AVCH_INFO_EMPTY_DATA;
	ret = beginContentOperation(status);
	if (ret != SCE_OK)
		return ret;
	if (isCanceled(status)) {
		m_mtpClientManager->RequestCancel();
		return SCE_AVCH_ERROR_ABORTED;
	}
	ret = checkBattery(status);
	if (ret != SCE_OK)
		return ret;
	for (SceUInt32 stage = 1; stage <= 4; stage++) {
		if (m_filters[stage].m_callback.m_func != NULL) {
			paf::vector<int> propertyIds;
			HostAvchFilterParam param(m_filters[stage].m_callback.m_userdata, stage,
						  &propertyIds);

			((HostAvchFilterFunc)m_filters[stage].m_callback.m_func)(&param);
			if (param.m_propertyIds->size() != 0)
				status->setPropertyIds(stage, *param.m_propertyIds);
		}
	}
	ret = importExpandIds(request, ids, status);
	if (ret != SCE_OK)
		return ret;
	ret = receiveListMetadata(*ids, status);
	if (ret != SCE_OK)
		return ret;
	if (isCanceled(status)) {
		m_mtpClientManager->RequestCancel();
		return SCE_AVCH_ERROR_ABORTED;
	}
	return checkLocalFreeSpace(status);
}

int AvContentHandlerBase::registerContentOperation(const void *request, HostAvchStatusMgr *status)
{
	HostAvchOhfiList ids;
	int ret;

	prepareRegister(static_cast<const HostAvchOhfiList *>(request), status, &ids);
	if (isCanceled(status)) {
		m_mtpClientManager->RequestCancel();
		ret = SCE_AVCH_ERROR_ABORTED;
	} else {
		ContentOperation operation;

		SceContentOperation_668CB1E5(&operation);
		m_contentOperation = &operation;
		ret = SceContentOperation_1A67467D(&operation, m_initParam.m_connection, NULL);
		if (ret != SCE_OK) {
			SceContentOperation_AF89DF37(&operation);
		} else {
			status->SetState(AVCH_STATE_COPYING, NULL);
			ret = copy(request, ids, status);
			SceContentOperation_AF89DF37(&operation);
		}
	}
	if (ret != SCE_OK) {
		if ((SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1, ret, NULL) ==
		    HOST_AVCH_STATUS_ERROR) {
			ret = SCE_AVCH_ERROR_ABORTED;
		} else {
			int error = ret;

			avchConvertError(&error, 0);
			if (error != SCE_AVCH_ERROR_PAUSED)
				ret = SCE_OK;
		}
	}
	if (status->isInTransaction() && m_metagen != NULL) {
		int err;

		status->SetState(AVCH_STATE_METAGEN_COMMITTING, NULL);
		err = m_metagen->endTransaction(METAGEN_SESSION_COMMIT);
		status->SetState(AVCH_STATE_METAGEN_COMMITTED, NULL);
		status->setInTransaction(false);
		if (err != SCE_OK &&
		    (SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1, err, NULL) ==
		    HOST_AVCH_STATUS_ERROR)
			ret = SCE_AVCH_ERROR_ABORTED;
	}
	return ret;
}

void AvContentHandlerBase::addHostHandles(const SceUInt32 *handles, SceUInt32 count,
					  HostAvchOhfiList *ids, bool grouped)
{
	for (SceUInt32 i = 0; i < count; i++, handles++) {
		SceUInt64 ohfi = toObjectHandle(*handles) | (1ULL << (getStorageType() + 32));

		if (grouped) {
			int kind = avchGetHostLinkKind();

			if (kind == 1)
				ohfi |= (SceUInt64)(getStorageType() == 3 ? 0x80 : 0x20) << 32;
			else if (kind == 2)
				ohfi |= (SceUInt64)(getStorageType() == 3 ? 0x80 : 0x40) << 32;
		}
		ids->push_back(ohfi);
	}
}

int AvContentHandlerBase::importExpandIds(const HostAvchOhfiList *request, HostAvchOhfiList *ids,
					  HostAvchStatusMgr *status)
{
	int count = 0;
	void *buffer = NULL;
	SceUInt64 totalSize = 0;
	int ret;

	if (m_mtpClientManager == NULL) {
		ret = SCE_AVCH_ERROR_NOT_INITIALIZED;
	} else do {
		paf::vector<SceUInt32> handles;

		if (handles.capacity() < request->size())
			handles.reserve(request->size());

		HostAvchOhfiList::iterator src(request->ptr);
		HostAvchOhfiList::iterator last(request->ptr + request->count);
		paf::vector<SceUInt32>::iterator dst = handles.begin();

		while (src != last)
			*dst++ = (SceUInt32)*src++;
		ret = m_mtpClientManager->BeginGetTotalObjectSize(handles.ptr, request->size());
		if (ret < 0)
			break;
		{
			SceSize received = 0;
			SceUInt64 leftSize = 0;
			SceUInt64 toRecvSize = 0;
			int retries = 100;

			ret = m_mtpClientManager->RecvData(&buffer, 0, &received, &toRecvSize);
#line 4169
			AVCH_ASSERT(leftSize != (uint64_t)-1);
			if (ret < 0)
				break;
			{
#line 4172
				AVCH_ASSERT(toRecvSize % 4 == 0);
				count = (int)(toRecvSize / 4);
				if (ids->capacity() < (SceUInt32)count)
					ids->reserve(count);

				SceUInt32 maxCount = count;
				SceSize maxSize = maxCount * 4;
				SceSize recvSize = toRecvSize > 0x2000 ? 0x2000 : (SceSize)toRecvSize;

				buffer = avchAlloc(m_initParam.m_heap, recvSize);
				if (buffer == NULL) {
					ret = SCE_AVCH_ERROR_NO_MEMORY;
					break;
				}
				{
					SceUInt32 done = 0;
					SceSize offset = 0;
					int result;

					for (;;) {
						if (offset + recvSize > maxSize)
							recvSize = maxCount * 4 - offset;
						result = m_mtpClientManager->RecvData(buffer, recvSize, &received,
										      &leftSize);
						if (result < 0)
							break;
						if (recvSize < received || (received & 3) != 0) {
							result = SCE_AVCH_ERROR_INVALID_CONTENT;
							break;
						}
						if (maxSize < received + offset) {
							leftSize = 0;
							result = SCE_AVCH_ERROR_INVALID_CONTENT;
							break;
						}
						addHostHandles(static_cast<SceUInt32 *>(buffer), received >> 2, ids,
							       status->m_countAll);
						done += received >> 2;
						offset += received;
						ids->resize(done, 0);
						if (leftSize == 0)
							break;
						if (--retries <= 0) {
							result = SCE_AVCH_ERROR_INVALID_CONTENT;
							break;
						}
					}
					ret = result;
					avchFree(m_initParam.m_heap, buffer);
					buffer = NULL;
					if (ret != SCE_OK)
						m_mtpClientManager->SetDataPhaseResult(AVCH_MTP_RESPONSE_DATA_FAILED);
				}
			}
		}
	} while (0);

	int err = m_mtpClientManager->EndGetTotalObjectSize(&count, &totalSize);

	if (err == SCE_OK || err == AVCH_MTP_WARNING) {
		if (!status->m_countAll || status->m_totalCount == 0) {
			status->setItemCount(count, totalSize);

			SceUInt8 answer = status->reportEnd(count);

			if (err != SCE_OK)
				return (SceUInt8)status->reportError(0, 0, (SceUInt64)-1, err, NULL,
								     HostAvchObjectRef(0)) ==
				       HOST_AVCH_STATUS_ERROR ? SCE_AVCH_ERROR_ABORTED : SCE_OK;
			if (count == 0)
				return SCE_OK;
			if (answer == HOST_AVCH_STATUS_ERROR)
				ret = SCE_AVCH_ERROR_ABORTED;
		}
	} else {
		int error = err;

		int converted = avchConvertError(&error, 0);

		if (converted == SCE_AVCH_ERROR_HOST_NOT_FOUND ||
		    converted == SCE_AVCH_ERROR_WIFI_UNAVAILABLE ||
		    converted == SCE_AVCH_ERROR_HOST_STORAGE_DISCONNECTED ||
		    converted == SCE_AVCH_INFO_EMPTY_DATA || converted == SCE_AVCH_ERROR_BUSY)
			ret = err;
	}
	if (ret == SCE_OK && ids->size() == 0)
		ret = count != 0 ? SCE_AVCH_ERROR_INTERNAL_ERROR : SCE_AVCH_INFO_EMPTY_DATA;
	return ret;
}

int AvContentHandlerBase::searchObject(const HostAvchSearchQuery *query,
				       HostAvchSearchResult *result, HostAvchStatusMgr *status)
{
	int count = 0;
	int handle = -1;
	int flags = 0;
	paf::thread::RMutexLock lock(m_lock);

	if (m_mtpClientManager == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	if (query->m_name.length() == 0 || (query->m_flags & 0x7f) == 0)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;
	if (query->m_flags & 0x01)
		flags = 0x01;
	if (query->m_flags & 0x02)
		flags |= 0x02;
	if (query->m_flags & 0x04)
		flags |= 0x04;
	if (query->m_flags & 0x08)
		flags |= 0x08;
	if (query->m_flags & 0x10)
		flags |= 0x10;
	if (query->m_flags & 0x20)
		flags |= 0x20;
	if (query->m_flags & 0x40)
		flags |= 0x40;

	int ret = m_mtpClientManager->SearchObject(toMtpHandle(query->m_ohfi), query->m_name.c_str(),
						   flags, &count, &handle);

	if (ret < 0)
		return ret;
	result->m_ohfi = avchHandleToOhfi(handle);
	result->m_count = count;
	return 0;
}

/* the imported files' erase by iterator stays out of line */
typedef paf::_Tmap_traits<SceUInt64, HostAvchFileRecord, paf::less<SceUInt64> > HostAvchFileTraits;

namespace paf {
template<>
__attribute__((noinline)) void _Tree<HostAvchFileTraits>::erase(iterator where)
{
	if (where.node != NULL) {
		_Node *node = _Find(HostAvchFileTraits::_Kfn(where.node->value));

		if (node != NULL && !node->isnil)
			_Erase(node);
	}
}
}

/* an imported file is removed (mode 0), never by the host (mode 1) */
int AvContentHandlerBase::deleteImportedObject(SceUInt64 ohfi, int mode)
{
	switch (mode) {
	case 0: {
		paf::map<SceUInt64, HostAvchFileRecord>::iterator it = m_importedFiles.find(ohfi);

		if (it == m_importedFiles.end())
			return SCE_AVCH_ERROR_INVALID_ARGUMENT;

		paf::string file(it->second.m_path);
		paf::string dir = paf::common::StripFilename(file, "P");

		avchRemoveFileAndDir(file.c_str(), dir.c_str());
		if (!paf::LocalFile::Exists(file.c_str()))
			m_importedFiles.erase(it);
		break;
	}
	case 1:
		return SCE_AVCH_ERROR_NOT_SUPPORTED;
	default:
		break;
	}
	return 0;
}

/* the call states around the finishing of an imported item */
#define AVCH_STATE_ITEM_FINISHING	13
#define AVCH_STATE_ITEM_FINISHED	14

int AvContentHandlerBase::checkLocalFreeSpace(HostAvchStatusMgr *status)
{
	SceUInt64 total = 0;
	SceUInt64 free = 0;
	int ret = avchGetDeviceSize("ux0:", &total, &free);

	if (ret != SCE_OK) {
		ret = SCE_OK;
	} else if (status->m_totalSize >= free) {
		SceUInt64 needed = status->m_totalSize - free;

		if ((SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1,
						  SCE_AVCH_ERROR_NO_FREE_SPACE, &needed) == HOST_AVCH_STATUS_ERROR)
			ret = SCE_AVCH_ERROR_ABORTED;
	}
	return ret;
}

int AvContentHandlerBase::setupImportRequest(HostAvchMetadataRequest *request, int kind)
{
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_TITLE);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_CONTENT_SIZE);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_HOST_FILE_NAME);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_AVCH_ID);
	return 0;
}

int AvContentHandlerBase::importReceiveMetadata(const HostAvchMetadataRequest *request,
						HostAvchCopyItem *item)
{
	int ret = SCE_OK;
	HostAvchPropertyList list;

	if (request->m_propertyIds.size() != 0) {
		ret = getSpecifiedMetadata(*request, &list, item->m_statusMgr);
		if (ret == SCE_OK)
			paf::swap(item->m_properties.m_values, list.m_values);
	}
	return ret;
}

/* an item without a host file name is overwritten in place */
void AvContentHandlerBase::importFinishItem(HostAvchCopyItem *item)
{
	item->m_statusMgr->SetState(AVCH_STATE_ITEM_FINISHING, NULL);

	HostAvchPropertyValue value;

	prepareOverwrite(item, item->m_properties.Get(HOST_AVCH_PROPERTY_HOST_FILE_NAME, &value) != 0);
	item->m_statusMgr->SetState(AVCH_STATE_ITEM_FINISHED, NULL);
}

/* drops the .part extension from the item's file once all its data is in */
int AvContentHandlerBase::commitPartialFile(HostAvchCopyItem *item)
{
	paf::string path = item->m_path;
	paf::string::size_type pos = path.find(".part");
	int ret = SCE_OK;

	if (pos != paf::string::npos) do {
		paf::string complete = path.substr(0, pos);

		ret = paf::LocalFile::RenameFile(item->m_path.c_str(), complete.c_str());
		if (ret != SCE_OK)
			break;
		item->m_path = complete;

		paf::string name = item->m_fileName;

		pos = name.find(".part");
		if (pos == paf::string::npos)
			break;
		name = name.substr(0, pos);
		item->m_fileName = name;
	} while (0);
	return ret;
}

/* a new folder under the content root for what is imported */
paf::string AvContentHandlerBase::getImportDir(SceUInt64 parentOhfi) const
{
	paf::string dir;

	dir = getContentRootPath();
	dir.append(makeUniqueName());
	paf::Dir::CreateRecursive(dir.c_str());
	return dir;
}

/* the call states around an export's sending of an item */
#define AVCH_STATE_EXPORT_SENDING	23
#define AVCH_STATE_EXPORT_SENT		24

/* the call states around the reading of an item's properties */
#define AVCH_STATE_METADATA_READING	21
#define AVCH_STATE_METADATA_READ	22

/* what the setup*Request calls are told the request is for (names ours) */
#define AVCH_REQUEST_ITEM_METADATA	5

/* notifyProgress's event once an item's properties were read (name ours) */
#define AVCH_PROGRESS_ITEM_METADATA	4

/* CheckSameObjectExist: the host has no such object */
#define AVCH_MTP_ERROR_NO_OBJECT	((int)0x80540025)

int AvContentHandlerBase::setupExportRequest(HostAvchMetadataRequest *request, int kind)
{
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_TITLE);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_CONTENT_PATH);
	return 0;
}

int AvContentHandlerBase::exportWaitItem(HostAvchExportItem *item, HostAvchContentDb *db)
{
	int ret = SCE_OK;

	for (int step = 0; step < 2; step++) {
		if (isCanceled(item->m_statusMgr)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}
		switch (step) {
		case 0:
			ret = db->getContentPath(item->m_ohfi, &item->m_record);
			break;
		case 1: {
			SceIoStat stat;

			ret = sceIoGetstat(item->m_record.m_contentPath.c_str(), &stat);
			break;
		}
		default:
			break;
		}
		if (ret != SCE_OK)
			break;
	}
	return ret;
}

int AvContentHandlerBase::exportPrepareItem(HostAvchExportItem *item)
{
	MtpClientObjectData info;

	avchClearObjectData(&info);

	int ret = exportFillObjectInfo(&info, item);

	if (ret == SCE_OK) {
		if (m_mtpClientManager->FindObjectByPath(item->m_record.m_contentPath.c_str(),
							 &item->m_hostOhfi) != SCE_OK) {
			ret = m_mtpClientManager->AddObjectData(&info, &item->m_hostOhfi);
		} else {
			MtpClientObjectUpdate update;

			sce_paf_memset(&update, 0, sizeof(update));
			update.size = info.size;
			update.format = info.format;
			update.created = info.created;
			update.modified = info.modified;
			ret = m_mtpClientManager->UpdateObjectData(item->m_hostOhfi, &update);
		}
	}
	return ret;
}

int AvContentHandlerBase::exportSendObjectInfo(const MtpClientObjectData *info,
					       HostAvchExportItem *item)
{
	int ret;

	if (m_mtpClientManager->FindObjectByPath(item->m_record.m_contentPath.c_str(),
						 &item->m_hostOhfi) != SCE_OK) {
		ret = m_mtpClientManager->AddObjectData(info, &item->m_hostOhfi);
	} else {
		MtpClientObjectUpdate update;

		sce_paf_memset(&update, 0, sizeof(update));
		update.size = info->size;
		update.format = info->format;
		update.created = info->created;
		update.modified = info->modified;
		ret = m_mtpClientManager->UpdateObjectData(item->m_hostOhfi, &update);
	}
	return ret;
}

int AvContentHandlerBase::exportCheckItem(HostAvchExportItem *item)
{
	int ret = SCE_OK;
	int handle = 0;
	int err = m_mtpClientManager->CheckSameObjectExist(item->m_hostOhfi, &handle);

	if (err == SCE_OK) {
		item->m_dstOhfi = toObjectHandle(handle);

		HostAvchStatusMgr *status = item->m_statusMgr;
		SceUInt8 answer = status->reportConflict(0, toObjectHandle(handle), 0, item);

		if (answer == HOST_AVCH_STATUS_ERROR)
			ret = SCE_AVCH_ERROR_ABORTED;
		else if (answer == HOST_AVCH_STATUS_SKIP)
			item->m_conflictResult = AVCH_CONFLICT_SKIP;
		else if (answer == HOST_AVCH_STATUS_OVERWRITE)
			item->m_conflictResult = AVCH_CONFLICT_OVERWRITE;
		else if (answer == AVCH_CONFLICT_RENAME)
			item->m_conflictResult = AVCH_CONFLICT_RENAME;
		else if (answer == HOST_AVCH_STATUS_OK)
			item->m_conflictResult = AVCH_CONFLICT_SKIP;
	} else if (err != AVCH_MTP_ERROR_NO_OBJECT) {
		ret = err;
	}
	return ret;
}

int AvContentHandlerBase::exportSendItem(HostAvchExportItem *item)
{
	int ret = m_lock->TryLock();

	if (ret != SCE_OK)
		return ret > 0 ? SCE_AVCH_ERROR_BUSY : ret;
	item->m_statusMgr->SetState(AVCH_STATE_EXPORT_SENDING, item);
	if (item->m_conflictResult != AVCH_CONFLICT_SKIP) {
		bool overwrite = item->m_conflictResult == AVCH_CONFLICT_OVERWRITE;

		if (item->m_restored)
			ret = m_mtpClientManager->ResumeExportObject();
		else
			ret = m_mtpClientManager->ExportObject(item->m_hostOhfi, item->m_rootHandle,
							      overwrite);
	}
	m_lock->Unlock();
	if (ret == SCE_OK)
		item->m_statusMgr->SetState(AVCH_STATE_EXPORT_SENT, item);
	return ret;
}

int AvContentHandlerBase::exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item)
{
	SceIoStat stat;

	sce_paf_strncpy(info->path, item->m_record.m_contentPath.c_str(),
			item->m_record.m_contentPath.length() + 1);

	int ret = sceIoGetstat(item->m_record.m_contentPath.c_str(), &stat);

	if (ret == 0) {
		info->size = stat.st_size;
		item->m_size = stat.st_size;
		info->created = stat.st_ctime;
		info->modified = stat.st_mtime;
	}
	return ret;
}

int AvContentHandlerBase::receiveItemMetadata(HostAvchCopyItem *item)
{
	HostAvchMetadataRequest request(item->m_srcHandle);
	int ret = SCE_OK;
	bool canceled = isCanceled(item->m_statusMgr);

	if (!canceled) {
		ret = setupImportRequest(&request, AVCH_REQUEST_ITEM_METADATA);
		if (ret == SCE_OK) {
			canceled = isCanceled(item->m_statusMgr);
			if (!canceled) {
				item->m_statusMgr->SetState(AVCH_STATE_METADATA_READING, NULL);
				ret = importReceiveMetadata(&request, item);
				item->m_statusMgr->SetState(AVCH_STATE_METADATA_READ, NULL);
				if (ret == SCE_OK) {
					canceled = isCanceled(item->m_statusMgr);
					if (!canceled)
						notifyProgress(AVCH_PROGRESS_ITEM_METADATA,
							       &item->m_properties, item->m_statusMgr);
				}
			}
		}
	}
	if (canceled) {
		m_mtpClientManager->RequestCancel();
		ret = SCE_AVCH_ERROR_ABORTED;
	}
	return ret;
}

/* two hexadecimal digits from the clock, "ff" without one */
paf::string AvContentHandlerBase::makeUniqueName() const
{
	paf::string name;
	SceRtcTick tick;

	if (sceRtcGetCurrentTick(&tick) != SCE_OK) {
		name = "ff";
	} else {
		char text[32];

		sce_paf_snprintf(text, sizeof(text), "%02llx", tick.tick % 100);
		name = text;
	}
	return name;
}

int AvContentHandlerBase::readItemSize(HostAvchCopyItem *item)
{
	HostAvchPropertyValue value;
	int ret = item->m_properties.Get(HOST_AVCH_PROPERTY_CONTENT_SIZE, &value);

	if (ret == 0) {
		item->m_size = value.m_int64;
		item->m_statusMgr->m_partSize = value.m_int64;
	}
	return ret;
}

/* reads size bytes of the item's data from offset on: nonzero for an error */
static int readCopyData(const ContentOperationReadParam *param, paf::vector<unsigned char> *data)
{
	int ret;
	SceUInt32 size = param->size;
	HostAvchCopyQuery *copy = static_cast<HostAvchCopyQuery *>(param->arg);

	if (size != 0 && copy != NULL) {
		if (data->capacity() < size)
			data->reserve(size);

		HostAvchPartialContent content(copy->item->m_srcHandle, data->ptr, param->size);

		content.m_offset = param->offset;
		ret = copy->handler->getPartialContent(&content) != SCE_OK;
	} else {
		ret = 2;
	}
	return ret;
}

/*
 * Sizes the item and looks for a copy of it among the contents already registered; one found is
 * the object the item conflicts with. A rename answered for every conflict needs no look.
 */
int AvContentHandlerBase::importPrepareItem(HostAvchCopyItem *item)
{
	int ret = readItemSize(item);
	HostAvchStatusMgr *status = item->m_statusMgr;

	if (ret != SCE_OK || item->m_size == 0) {
		HostAvchObjectRef object(item->m_srcHandle);

		item->m_size = status->getObjectSize(&object);
		status = item->m_statusMgr;
	}
	if ((SceUInt8)status->m_conflictAnswer == 2) {
		item->m_conflictResult = AVCH_CONFLICT_RENAME;
		return ret;
	}

	int type = avchGetCollaboContentType(getStorageType());

	if (type == 0)
		return SCE_AVCH_ERROR_INVALID_CONTENT;
	if (item->m_size == 0)
		return ret;

	HostAvchCopyQuery copy;
	ContentOperationQuery query;

	copy.item = item;
	copy.handler = this;
	query.type = type;
	query.size = item->m_size;
	query.read = NULL;
	query.readArg = &copy;
	query.listId = 0;
	query.maxCount = 100;
	query.codecType = 0;
	if (isExportSupported(item))
		query.read = readCopyData;
	else
		query.maxCount = 1;
	if (type == CONTENT_OPERATION_TYPE_PHOTO) {
		HostAvchPropertyValue value;

		if (item->m_properties.Get(HOST_AVCH_PROPERTY_CODEC, &value) == SCE_OK) {
			paf::map<int, int>::iterator it = m_subtypeMap.find(value.m_int);

			if (it != m_subtypeMap.end())
				query.codecType = it->second;
			else
				query.codecType = 0;
		}
	}

	ContentOperationEntry entry;

	ret = SceContentOperation_52DCED70(m_contentOperation, &query, &entry);
	if (ret != SCE_OK)
		return SCE_OK;
	if (entry.id == 0) {
		item->m_dstOhfi = (SceUInt64)-1;
		item->m_dstName.assign(NULL, 0);
		return ret;
	}
	item->m_dstOhfi = entry.id;
	item->m_dstName = entry.path;
	return ret;
}

/* the room an overwrite leaves free on ux0: beside the new file */
#define AVCH_BACKUP_MARGIN	2048

bool AvContentHandlerBase::backupDestination(HostAvchCopyItem *item)
{
	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;

	if (avchGetDeviceSize("ux0:", &maxSize, &freeSize) == 0 &&
	    freeSize > item->m_size + AVCH_BACKUP_MARGIN) {
		item->m_backupPath = item->m_dstName;
		item->m_hasBackup = true;
	}
	return item->m_hasBackup;
}

void AvContentHandlerBase::prepareOverwrite(HostAvchCopyItem *item, bool deleteNow)
{
	if (item->m_conflictResult != AVCH_CONFLICT_OVERWRITE)
		return;
	if (deleteNow) {
		deleteContent(item->m_dstOhfi);
	} else if (!backupDestination(item)) {
		item->m_backupPath.clear();
		item->m_hasBackup = false;
		avchRemoveFileAndDir(item->m_dstName.c_str(), NULL);
	}
}

/*
 * Registers an imported item. A failure while the handler is paused that comes down to an abort
 * leaves the item paused; any other failure undoes the item.
 */
int AvContentHandlerBase::copyItem(HostAvchCopyItem *item)
{
	int ret = importRegisterContent(item);

	if (ret == SCE_OK)
		ret = onImportItemEnd(item);
	if (ret != SCE_OK) {
		if (m_paused) {
			int error = ret;

			avchConvertError(&error, 0);
			if (error == SCE_AVCH_ERROR_ABORTED) {
				ret = SCE_AVCH_ERROR_PAUSED;
				item->m_error = ret;
				return ret;
			}
		}
		item->m_error = ret;
		exportFinishItem(item);
	}
	return ret;
}

int AvContentHandlerBase::deleteHostObject(const HostAvchCopyItem *item)
{
	return m_mtpClientManager->DeleteObject(toMtpHandle(item->m_srcHandle));
}

int AvContentHandlerBase::getItemPath(HostAvchContentDb *db, HostAvchExportItem *item)
{
	return db->getContentPath(item->m_ohfi, &item->m_record);
}

int AvContentHandlerBase::getObjectFormat(const paf::string &fileName)
{
	return AVCH_MTP_FORMAT_UNDEFINED;
}

bool AvContentHandlerBase::notCanceledCallback(void *userdata)
{
	return false;
}

int AvContentHandlerBase::getRootHandle(int *handle)
{
	*handle = getRootHandle();
	return 0;
}

void AvContentHandlerBase::denormalizePath(paf::string *path)
{
}

bool AvContentHandlerBase::isCanceledCallback(void *userdata)
{
	AvContentHandlerBase *handler = static_cast<AvContentHandlerBase *>(userdata);

	return handler != NULL && handler->isCanceled();
}

int AvContentHandlerBase::getThumbnailType(int callType)
{
	return 1;
}
