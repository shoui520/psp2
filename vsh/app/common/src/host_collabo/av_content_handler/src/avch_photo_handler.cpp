/*
 * SceAvContentHandler: the photo handler (content type 1). The file name is ours; Sony's code for
 * it starts at 0x81017188.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <dir/dir.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <vsh/app/common/include/libScePhotoExport/photo_export.h>
#include <common/path.h>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

/* the states a photo reports when its data is not kept (names ours) */
#define AVCH_STATE_PHOTO_FAILED		60
#define AVCH_STATE_PHOTO_SKIPPED	61

/* the most photos ScePhotoExport registers at once */
#define AVCH_PHOTO_BATCH_MAX		10

/* what ScePhotoExport answers when the cancel check stops it (name ours) */
#define AVCH_PHOTO_EXPORT_ERROR_CANCELED	((int)0x80103F20)

/*
 * A batch item as the import keeps it (name ours): made blank, and copied as its path, its
 * ScePhotoExportParam part and its thumbnail; the rest is filled after the copies
 */
class HostAvchPhotoBatchItem : public PhotoExportBatchItem {
public:
	HostAvchPhotoBatchItem()
	{
	}

	HostAvchPhotoBatchItem(const HostAvchPhotoBatchItem &other)
	{
		sce_paf_memcpy(path, other.path, sizeof(path));
		sce_paf_memcpy(&version, &other.version, sizeof(ScePhotoExportParam));
		sce_paf_memcpy(&pThumbnail, &other.pThumbnail,
			       sizeof(pThumbnail) + sizeof(thumbnailSize) + sizeof(pThumbnailPath));
	}
};

typedef paf::vector<HostAvchPhotoBatchItem, dbutil::Allocator<HostAvchPhotoBatchItem> >
	HostAvchPhotoBatch;

/*
 * The photo import: the items go to ScePhotoExport's batch export, and each one that the service
 * stored gets its content id as the registered object. The class and its names are ours except
 * CancelCallback (its assert names it).
 */
class HostAvchPhotoImporter {
public:
	/* what the export hands the callbacks */
	class CallbackParam {
	public:
		CallbackParam(HostAvchPhotoImporter *importer, const HostAvchCancelCheck &cancel)
			: m_importer(importer), m_cancel(cancel)
		{
		}

		HostAvchPhotoImporter *m_importer;
		HostAvchCancelCheck m_cancel;
	};

	HostAvchPhotoImporter(HostAvchCopyItem **items, int count, void *heap,
			      const HostAvchCancelCheck &cancel, bool ignoreStatusCancel)
		: m_firstItem(items[0]), m_items(items), m_count(count),
		  m_heap(static_cast<paf::memory::HeapAllocator *>(heap)),
		  m_callbackParam(this, cancel), m_ignoreStatusCancel(ignoreStatusCancel)
	{
	}

	int Import()
	{
		void *workMemory = NULL;
		int ret;

		do {
			HostAvchPhotoBatch batch((dbutil::Allocator<HostAvchPhotoBatchItem>(m_heap)));

			if (m_count != 0)
				batch.reserve(m_count);
			batch.resize(m_count);

			paf::vector<paf::string> titles;

			if (m_count != 0)
				titles.reserve(m_count);

			HostAvchCopyItem **item = m_items;

			for (HostAvchPhotoBatch::iterator it = batch.begin(), end = batch.end(); it != end;
			     ++it, ++item) {
				HostAvchPhotoBatchItem &entry = *it;

				sce_paf_memset(&entry, 0, sizeof(entry));
				entry.gameComment = "Imported from a host";

				HostAvchPropertyValue value;

				if ((*item)->m_properties.Get(2, &value) == 0 && value.m_string.size() != 0) {
					paf::string title;

					if (avchGetUtf8CharCount(value.m_string, 0, NULL) >= 64)
						avchTruncateUtf8(value.m_string, &title, 64);
					else
						title = value.m_string;
					titles.push_back(title);
					entry.photoTitle = titles.back().c_str();
				}
				entry.attribute = 0;
				sce_paf_strncpy(entry.path, (*item)->m_path.c_str(), sizeof(entry.path) - 1);
				entry.pThumbnailPath = (*item)->m_tempPath.c_str();
				if ((*item)->m_conflictResult == 3) {
					SceUInt64 dstOhfi = (*item)->m_dstOhfi;

					entry.duration[0] = (SceInt32)dstOhfi;
					entry.duration[1] = (SceInt32)(dstOhfi >> 32);
				}
			}

			PhotoExportResult *results = static_cast<PhotoExportResult *>(
				m_heap->sce_paf_malloc(sizeof(PhotoExportResult) * m_count));

			if (results == NULL) {
				ret = SCE_AVCH_ERROR_NO_MEMORY;
				break;
			}
			ret = ScePhotoExport_2EFB7250(batch.ptr, m_count, workMemory, CancelCallback,
						      ProgressCallback, &m_callbackParam, 0, results);

			item = m_items;
			for (int i = 0; i < m_count; ++i, ++item) {
				PhotoExportResult *result = results;

				for (int j = 0; j < m_count; ++j, ++result) {
					paf::string path(result->path);
					bool found = sce_paf_strcmp((*item)->m_path.c_str(), path.c_str()) == 0;

					if (found) {
						(*item)->m_registeredOhfi =
							((SceUInt64)(SceUInt32)result->contentId[1] << 32) |
							(SceUInt32)result->contentId[0];
						break;
					}
				}
			}
			m_heap->sce_paf_free(results);
		} while (0);
		avchFree(m_heap, workMemory);
		if (ret == AVCH_PHOTO_EXPORT_ERROR_CANCELED)
			ret = SCE_AVCH_ERROR_ABORTED;
		return ret;
	}

	/* the item in progress, the progress callback moves it on */
	static SceUInt32 s_index;

private:
	/* the export asks whether to stop: the call's cancel check, then the one given */
	static SceBool CancelCallback(void *userdata)
	{
		if (userdata == NULL)
			sceClibPrintf("AVCH: !!assert %d:%s(): userdata \n", 312, "CancelCallback");

		CallbackParam *param = static_cast<CallbackParam *>(userdata);
		HostAvchPhotoImporter *importer = param->m_importer;
		HostAvchStatusMgr *status = importer->m_items[s_index]->m_statusMgr;
		HostAvchCancelCallback statusCancel = status->m_callback.m_cancelCb;
		void *statusArg = status->m_callback.m_cancelArg;

		if (statusCancel != NULL && !importer->m_ignoreStatusCancel && statusCancel(statusArg))
			return 1;
		HostAvchCancelCallback cancelCb = param->m_cancel.m_func;

		if (cancelCb == NULL)
			sceClibPrintf("AVCH: !!assert %d:%s(): cancelCb \n", 330, "CancelCallback");
		return cancelCb(param->m_cancel.m_userdata);
	}

	/* the export finished an item: the next one is in progress */
	static void ProgressCallback(void *userdata, SceInt32 progress)
	{
		HostAvchPhotoImporter *importer =
			static_cast<CallbackParam *>(userdata)->m_importer;
		HostAvchCopyItem *item;

		importer->m_items[s_index]->m_statusMgr->SetState(26, NULL);
		item = importer->m_items[s_index];
		item->m_statusMgr->SetState(36, item);
		if (s_index % 10 != 0) {
			item = importer->m_items[s_index];
			item->m_statusMgr->SetState(25, item);
		}
		if (s_index < (SceUInt32)(importer->m_count - 1))
			++s_index;
		item = importer->m_items[s_index];
		item->m_statusMgr->setCurrentItemName(item);
	}

	HostAvchCopyItem *m_firstItem;		/* nothing reads it */
	HostAvchCopyItem **m_items;
	int m_count;
	paf::memory::HeapAllocator *m_heap;	/* NULL for the default heap */
	CallbackParam m_callbackParam;
	bool m_ignoreStatusCancel;		/* only the given cancel check counts */
};

SceUInt32 HostAvchPhotoImporter::s_index;

AvContentHandlerPhoto::AvContentHandlerPhoto()
	: m_lastSrcHandle((SceUInt64)-1), m_lastConflictResult(0), m_lastDstOhfi((SceUInt64)-1),
	  m_photoExportLoaded(false)
{
}

AvContentHandlerPhoto::~AvContentHandlerPhoto()
{
}

paf::string AvContentHandlerPhoto::getContentRootPath() const
{
	return "ux0:/picture/ALL/";
}

int AvContentHandlerPhoto::beginMetagenSession(HostAvchStatusMgr *status)
{
	m_lastSrcHandle = (SceUInt64)-1;
	return 0;
}

int AvContentHandlerPhoto::endMetagenSession(HostAvchStatusMgr *status)
{
	return 0;
}

/*
 * The host sends a photo's objects one after another with the same handle; the check made for
 * the first is kept for the rest. With no answer for every conflict given yet, a photo the size
 * of one waiting to be registered starts a group under its own properties.
 */
int AvContentHandlerPhoto::importCheckContent(HostAvchCopyItem *item)
{
	int ret = SCE_OK;
	SceUInt8 answer = 0;

	if (m_lastSrcHandle == item->m_srcHandle) {
		item->m_conflictResult = m_lastConflictResult;
		item->m_dstOhfi = m_lastDstOhfi;
		item->m_dstName = m_lastDstName;
		readItemSize(item);
		answer = item->m_statusMgr->m_conflictAnswer;
		switch (answer) {
		case 1:
		case 5:
			item->m_conflictResult = AVCH_CONFLICT_SKIP;
			break;
		case 2:
			item->m_conflictResult = AVCH_CONFLICT_RENAME;
			break;
		case 3:
			item->m_conflictResult = AVCH_CONFLICT_OVERWRITE;
			break;
		case 4:
			item->m_conflictResult = 4;
			break;
		default:
			break;
		}
	} else {
		ret = AvContentHandlerBase::importCheckContent(item);
		if (ret != SCE_OK)
			return ret;
		if (item->m_conflictResult != 0) {
			m_lastSrcHandle = item->m_srcHandle;
			m_lastConflictResult = item->m_conflictResult;
			m_lastDstOhfi = item->m_dstOhfi;
			m_lastDstName = item->m_dstName;
		}
	}
	item->m_statusMgr->m_groupProperties->m_values.clear();
	if (answer == 0) {
		for (paf::vector<HostAvchCopyItem *>::iterator it = m_registerItems.begin();
		     it != m_registerItems.end(); ++it) {
			if ((*it)->m_size == item->m_size) {
				*item->m_statusMgr->m_groupProperties = item->m_properties;
				item->m_conflictResult = AVCH_CONFLICT_SKIP;
				break;
			}
		}
	}
	return ret;
}

/*
 * A photo whose data arrived waits with the rest of its group for the batch registration: its
 * thumbnail goes to a file of its own, and the batch is registered once ten are waiting, the
 * group's folder is known or the copy pauses. A failed copy registers what is waiting.
 */
int AvContentHandlerPhoto::onObjectInfoReceived(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (item->m_conflictResult != AVCH_CONFLICT_SKIP) {
		importFinishItem(item);
		ret = importReceiveItem(item);
		if (ret != SCE_OK && !m_paused) {
			item->m_statusMgr->SetState(AVCH_STATE_PHOTO_FAILED, item);
			item->m_conflictResult = AVCH_CONFLICT_SKIP;
			item->m_error = SCE_AVCH_ERROR_ABORTED;
			if (m_registerItems.size() != 0) {
				sceClibPrintf("%s %d: Calling importRegisterContent_multi: %d\n",
					      "importContent_TransferAndRegister", 773, m_registerItems.size());
				importRegisterContents(m_registerItems.ptr, m_registerItems.size());
				m_registerItems.clear();
			}
			return ret;
		}

		HostAvchPropertyValue thumbnail(m_initParam.m_heap);

		if (item->m_properties.Get(HOST_AVCH_PROPERTY_THUMBNAIL, &thumbnail) == SCE_OK) {
			const void *data = thumbnail.m_binary.ptr;
			int size = thumbnail.m_binary.size();
			char name[16];

			sce_paf_snprintf(name, sizeof(name), "thumb%02d.thm", m_registerItems.size());

			paf::string path("ux0:/picture/temp/avch/thumb/");

			paf::Dir::CreateRecursive(path.c_str());
			path.append(name);

			int error;
			paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(
				path.c_str(), SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 0606, &error);

			if (file.get() != NULL) {
				int written = file->Write(data, size);

				file->Close();
				if (written == size)
					item->m_tempPath = path;
				else
					sceIoRemove(path.c_str());
			}
			HostAvchPropertyValueList::iterator end = item->m_properties.m_values.end();

			for (HostAvchPropertyValueList::iterator it = item->m_properties.m_values.begin();
			     it != end; ++it) {
				if (it->m_id == HOST_AVCH_PROPERTY_THUMBNAIL) {
					item->m_properties.m_values.erase(it);
					break;
				}
			}
		}
		ScePhotoExport_16B1028E(NULL);
		m_registerItems.push_back(item);
		if (m_registerItems.size() != AVCH_PHOTO_BATCH_MAX) {
			HostAvchStatusMgr *status = item->m_statusMgr;

			if ((!status->m_atLastObject || status->m_groupOhfi != (SceUInt64)-1) && !m_paused)
				return ret;
		}
	} else {
		item->m_statusMgr->SetState(AVCH_STATE_PHOTO_SKIPPED, item);

		HostAvchStatusMgr *status = item->m_statusMgr;

		if ((!status->m_atLastObject || status->m_groupOhfi != (SceUInt64)-1) &&
		    status->m_groupProperties->m_values.size() == 0)
			return ret;
	}
	if (m_registerItems.size() != 0) {
		ret = importRegisterContents(m_registerItems.ptr, m_registerItems.size());
		if (ret != SCE_OK) {
			m_registerItems.clear();
		} else {
			HostAvchFolderState *state = item->m_folderState.get();

			if (state != NULL)
				state->m_registered = m_registerItems[0]->m_folderState->m_registered;
			m_registerItems.clear();

			HostAvchStatusMgr *status = item->m_statusMgr;

			if (status->m_groupOhfi != (SceUInt64)-1 ||
			    status->m_groupProperties->m_values.size() == 0)
				return ret;

			/* the group's folder is the one its first photo went to */
			HostAvchPropertyValue value;

			if (item->m_statusMgr->m_groupProperties->Get(HOST_AVCH_PROPERTY_AVCH_ID,
								      &value) != SCE_OK)
				return ret;
			item->m_statusMgr->m_groupOhfi = value.m_int64;
		}
	}
	return ret;
}

/* registers one imported photo through ScePhotoExport */
int AvContentHandlerPhoto::importRegisterContent(HostAvchCopyItem *item)
{
	HostAvchCopyItem *items[1] = { item };
	int ret;

	item->m_statusMgr->SetState(25, item);

	HostAvchPhotoImporter importer(items, 1, m_initParam.m_heap,
				       HostAvchCancelCheck(isCanceledCallback, this), false);

	HostAvchPhotoImporter::s_index = 0;
	ret = importer.Import();
	if (ret != 0)
		exportFinishItem(item);
	item->m_statusMgr->SetState(26, item);
	return ret;
}

/*
 * Registers a batch of imported photos through ScePhotoExport. While paused an item the batch
 * left out is tried again on its own, with no cancel check.
 */
int AvContentHandlerPhoto::importRegisterContents(HostAvchCopyItem **items, int count)
{
	int ret;

	if (items[0]->m_statusMgr->m_countAll) {
		ret = registerItemFolder(items[0], 1);
		if (ret != 0)
			return ret;
	}
	items[0]->m_statusMgr->setRegisterCount(count);
	items[0]->m_statusMgr->SetState(25, NULL);

	void *heap = m_initParam.m_heap;

	if (g_avchMode == 1 && heap == NULL)
		heap = GetGlobalHeapAllocator();

	HostAvchPhotoImporter importer(items, count, heap,
				       HostAvchCancelCheck(isCanceledCallback, this), false);

	HostAvchPhotoImporter::s_index = 0;
	ret = importer.Import();
	for (int i = 0; i < count; ++i) {
		if (items[i]->m_registeredOhfi == (SceUInt64)-1 && m_paused) {
			HostAvchPhotoImporter retry(&items[i], 1, m_initParam.m_heap,
						    HostAvchCancelCheck(notCanceledCallback, this),
						    m_paused);

			HostAvchPhotoImporter::s_index = 0;
			ret = retry.Import();
		}
		if (items[i]->m_registeredOhfi == (SceUInt64)-1) {
			if (items[i]->m_conflictResult != 3 && !items[i]->m_hasBackup)
				exportFinishItem(items[i]);
		} else {
			if (items[i]->m_statusMgr->m_countAll)
				notifyContentRegistered(items[i], 1);
			onExportEnd(items[i]);
		}
		if (items[i]->m_conflictResult == 3 && items[i]->m_hasBackup &&
		    items[i]->m_registeredOhfi != (SceUInt64)-1) {
			avchRemoveFileAndDir(items[i]->m_backupPath.c_str(), NULL);
			items[i]->m_hasBackup = false;
		}
	}
	items[0]->m_statusMgr->SetState(26, NULL);
	return ret;
}

/* only an overwrite (3) runs the base's finish step */
void AvContentHandlerPhoto::importFinishItem(HostAvchCopyItem *item)
{
	if (item->m_conflictResult == 3)
		AvContentHandlerBase::importFinishItem(item);
}

int AvContentHandlerPhoto::onImportItemEnd(HostAvchCopyItem *item)
{
	return 0;
}

int AvContentHandlerPhoto::onInitialize()
{
	int ret = 0;

	if (!m_photoExportLoaded) {
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_PHOTO_EXPORT);
		if (ret >= 0)
			m_photoExportLoaded = true;
	}
	return ret;
}

int AvContentHandlerPhoto::onFinalize()
{
	int ret = 0;

	if (m_photoExportLoaded) {
		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_PHOTO_EXPORT);
		if (ret >= 0)
			m_photoExportLoaded = false;
	}
	return ret;
}

int AvContentHandlerPhoto::getThumbnailType(int callType)
{
	if (callType == 4 || callType == 8)
		return 3;
	return 1;
}

int AvContentHandlerPhoto::exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item)
{
	info->format = AVCH_MTP_FORMAT_UNDEFINED_IMAGE;
	return AvContentHandlerBase::exportFillObjectInfo(info, item);
}

int AvContentHandlerPhoto::isCompanionFile(const paf::string &path)
{
	int ret = 0;
	paf::string::size_type pos = path.rfind('.');

	if (pos != paf::string::npos) {
		paf::string ext = path.substr(pos + 1, paf::string::npos);

		ext = avchToLower(ext);
		if (ext == "thm")
			ret = 1;
	}
	return ret;
}

int AvContentHandlerPhoto::removeCompanionFiles(const paf::string &path)
{
	int ret = SCE_OK;
	paf::string file = path;
	paf::string::size_type pos = file.rfind(".", paf::string::npos, sce_paf_strlen("."));

	paf::string thumbnail = file.substr(0, pos) + ".thm";
	if (paf::Dir::IsExist(thumbnail.c_str())) {
		ret = paf::Dir::Remove(thumbnail.c_str());
		if (ret != SCE_OK)
			ret = SCE_OK;
	}
	return ret;
}

void AvContentHandlerPhoto::onExportEnd(HostAvchCopyItem *item)
{
	if (item->m_tempPath.length() != 0) {
		avchRemoveFileAndDir(item->m_tempPath.c_str(), NULL);
		item->m_tempPath.clear();
	}
}

int AvContentHandlerPhoto::getHostStorageSize(int storageId, MtpClientStorageSize *size)
{
	paf::thread::RMutexLock lock(m_lock);
	int ret = AvContentHandlerBase::getHostStorageSize(storageId, size);

	if (ret == SCE_OK && avchGetHostLinkKind() == 2) {
		MtpClientStorageSize other;

		ret = AvContentHandlerBase::getHostStorageSize(3, &other);
		if (ret == SCE_OK)
			size->objectCount = size->objectCount < other.objectCount ? other.objectCount
										  : size->objectCount;
	}
	return ret;
}

/* the format a photo is not exported in: avchConvertHostFileFormatType's for the host's 28 */
#define AVCH_PHOTO_FORMAT_NO_EXPORT	0x20001

int AvContentHandlerPhoto::isExportSupported(HostAvchCopyItem *item)
{
	HostAvchPropertyValue value;

	if (item->m_properties.Get(HOST_AVCH_PROPERTY_FORMAT, &value) != 0 ||
	    value.m_int != AVCH_PHOTO_FORMAT_NO_EXPORT)
		return AvContentHandlerBase::isExportSupported(item);
	return 0;
}

/* an overwrite writes to the overwritten file's folder */
int AvContentHandlerPhoto::removePartialFile(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (item->m_conflictResult == AVCH_CONFLICT_OVERWRITE) {
		ret = AvContentHandlerBase::removePartialFile(item);
		if (ret == SCE_OK) {
			paf::string dir;
			paf::string file;

			paf::common::path::Split(item->m_dstName, dir, file);
			if (dir.length() != 0)
				item->m_dir = dir;
		}
	}
	return ret;
}

int AvContentHandlerPhoto::getObjectFormat(const paf::string &fileName)
{
	int format = AVCH_MTP_FORMAT_UNDEFINED;
	paf::string::size_type pos = fileName.rfind('.');

	if (pos != paf::string::npos) {
		paf::string ext = fileName.substr(pos + 1, paf::string::npos);

		if (ext == "png")
			format = AVCH_MTP_FORMAT_PNG;
		else if (ext == "jpg")
			format = AVCH_MTP_FORMAT_EXIF_JPEG;
	}
	return format;
}

/* the thumbnail is not asked for over connection type 2 */
int AvContentHandlerPhoto::setupImportRequest(HostAvchMetadataRequest *request, int kind)
{
	if (avchGetConnectionType() != 2)
		request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_THUMBNAIL);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_FORMAT);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_CODEC);
	return AvContentHandlerBase::setupImportRequest(request, kind);
}

paf::string AvContentHandlerPhoto::getPreviewPath() const
{
	paf::string dir("ux0:/picture/temp/avch/preview");
	paf::string base = dir + "/";

	return base + makeUniqueName();
}

/* the picture folder as the host knows it */
#define AVCH_PHOTO_LOCAL_ROOT	"ux0:/picture/"
#define AVCH_PHOTO_HOST_ROOT	"photo0:/"

/* whether str starts with prefix (name ours) */
static inline bool avchHasPrefix(const paf::string &str, const char *prefix)
{
	bool ret = false;
	paf::string::size_type length = sce_paf_strlen(prefix);
	paf::string head(prefix);

	if (sce_paf_strcmp(str.substr(0, length).c_str(), head.c_str()) == 0)
		ret = true;
	return ret;
}

/* a path under the picture folder is given under photo0:/ */
void AvContentHandlerPhoto::normalizePath(paf::string *path)
{
	if (avchHasPrefix(*path, AVCH_PHOTO_LOCAL_ROOT)) {
		paf::string rest =
			path->substr(sce_paf_strlen(AVCH_PHOTO_LOCAL_ROOT), paf::string::npos);

		if (rest.length() != 0 && rest[0] == '/')
			rest.erase(0, 1);
		*path = paf::string(AVCH_PHOTO_HOST_ROOT) + rest;
	}
}

void AvContentHandlerPhoto::denormalizePath(paf::string *path)
{
	paf::string hostPath(*path);
	paf::string::size_type pos = hostPath.find(AVCH_PHOTO_HOST_ROOT);

	if (pos != paf::string::npos) {
		*path = AVCH_PHOTO_LOCAL_ROOT;
		pos = hostPath.find('/');
		path->append(hostPath.substr(pos + 1, paf::string::npos));
	}
}
