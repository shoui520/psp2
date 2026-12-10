/*
 * SceAvContentHandler: the handler base (Sony's av_content_handler_base.cpp, 0x81003EB8..
 * 0x8100E640). Written so far: construction and destruction, the small virtual methods, the
 * cancel state and the setters the exported API calls. The other virtual methods are
 * placeholders in avch_stubs.c.
 */
#include <stddef.h>
#include <scetypes.h>
#include <thread/thread.h>
#include <std/algorithm>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"
#include <content_operation/content_operation.h>

/* the handle the host knows its storage root by */
#define AVCH_ROOT_OHFI		170

/* GetNumOfObject's flag that makes the host count again */
#define AVCH_OBJECT_FLAG_REFRESH	0x100

/* SceMtpClient: the host has no thumbnail for the object ("MTP NO_THUMBNAIL") */
#define AVCH_MTP_ERROR_NO_THUMBNAIL	((int)0x8054003F)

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
	: m_objectFlags(0), m_mtpClientManager(mtpClientManager), m_metagenUpdate(NULL),
	  m_lock(new paf::thread::RMutex("SceHostAvchLock", 0)),
	  m_cancelLock(new paf::thread::RMutex("SceHostAvchCancelLock", 0)),
	  m_pauseLock(new paf::thread::RMutex("SceHostAvchPauseLock", 0)),
	  m_folderHandler(NULL), m_itemCb(NULL), m_rawItemCb(NULL), m_itemArg(NULL),
	  m_jobCallback(isCanceledCallback, this), m_copyMode(1), m_sharedConnection(false),
	  m_cancelCount(0), m_storageId(-1), m_listId(0), m_numOfObjects(0),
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

int AvContentHandlerBase::prepareCopy(const void *request, HostAvchStatusMgr *status)
{
	return 0;
}

int AvContentHandlerBase::getCopyRange(const SceUInt64 **begin, const SceUInt64 **end,
				       const HostAvchOhfiList &list)
{
	const SceUInt64 *first = list.m_ohfis;
	const SceUInt64 *last = list.m_ohfis + list.m_count;

	*begin = first;
	*end = last;
	return 0;
}

int AvContentHandlerBase::copy(HostAvchStatusMgr *status, const HostAvchOhfiList &list,
			       int option)
{
	return copyList(status, list, option);
}

int AvContentHandlerBase::copyList(HostAvchStatusMgr *status, const HostAvchOhfiList &list,
				   int option)
{
	const SceUInt64 *last;
	const SceUInt64 *begin = NULL;
	const SceUInt64 *end = NULL;
	int ret;

	ret = getCopyRange(&begin, &end, list);
	if (ret != HOST_AVCH_STATUS_OK) {
		if (ret == HOST_AVCH_STATUS_ERROR) {
			ret = SCE_AVCH_ERROR_ABORTED;
		} else if (ret == HOST_AVCH_STATUS_SKIP) {
			ret = 0;
		} else if (ret == 0) {
			last = end;
			ret = copyObjects(list, &begin, &last, option, status);
		}
	}
	return ret;
}

int AvContentHandlerBase::onCopyFinished(int result, HostAvchStatusMgr *status)
{
	return 0;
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
		avchConvertError(&ret, NULL);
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

int AvContentHandlerBase::getHostStorageSize(int storageId, void *info)
{
	paf::thread::RMutexLock lock(m_lock);

	return m_mtpClientManager->GetHostStorageSize(storageId, info);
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

int AvContentHandlerBase::onImportStart()
{
	return 0;
}

int AvContentHandlerBase::onImportStop()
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
	avchConvertError(&ret, NULL);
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
int AvContentHandlerBase::exportRegisterContent(HostAvchCopyItem *item, SceUInt64 ohfi)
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
					       HostAvchStatusMgr *status, int option)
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

	if (list->m_values.capacity() < request.m_propertyIds.size())
		list->m_values.reserve(request.m_propertyIds.size());
	avchGetMetadataTable();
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
		if (!avchIsMetadataPropertyId(id))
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
				int converted = avchConvertError(&error, NULL);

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

/* name becomes the name of the file the data is received into */
void AvContentHandlerBase::addPartialExtension(paf::string &name)
{
	paf::string partialName = name + ".part";
	name = partialName;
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

void avchSetMode(int mode)
{
	g_avchMode = mode;
}

int AvContentHandlerBase::isExportSupported()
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

int AvContentHandlerBase::onObjectInfoReceived()
{
	return 0;
}

int AvContentHandlerBase::getObjectFormat(const paf::string &fileName)
{
	return 0x3000;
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

void AvContentHandlerBase::onCopyEnd()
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

int AvContentHandlerBase::beginCopy(const void *request, HostAvchStatusMgr *status)
{
	return 0;
}
