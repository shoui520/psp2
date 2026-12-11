/*
 * SceAvContentHandler: the video handler (content type 3). The file name is ours; Sony's code for
 * it starts at 0x8101D22C.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <dir/dir.h>
#include <file/localfile.h>
#include <common/string_util.h>
#include <kernel/iofilemgr.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

/* the states an item's thumbnail reports while it is sent (names ours) */
#define AVCH_STATE_EXPORT_SENDING	23
#define AVCH_STATE_EXPORT_SENT		24
#define AVCH_STATE_THUMBNAIL_SENDING	54
#define AVCH_STATE_THUMBNAIL_SENT	55

/* the largest thumbnail file an export sends */
#define AVCH_THUMBNAIL_MAX_SIZE		0x100000

AvContentHandlerVideo::AvContentHandlerVideo()
{
}

AvContentHandlerVideo::~AvContentHandlerVideo()
{
}

/* reads the metadata of each object of a copy before it starts; a cancel stops it */
int AvContentHandlerVideo::receiveListMetadata(const HostAvchOhfiList &list,
					       HostAvchStatusMgr *status)
{
	int ret = SCE_OK;
	HostAvchOhfiList::iterator end(list.ptr + list.count);

	for (HostAvchOhfiList::iterator it(list.ptr); it != end; ++it) {
		if (isCanceled(status)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}

		HostAvchCopyItem item(status, *it);

		ret = AvContentHandlerBase::receiveItemMetadata(&item);
		if (ret != SCE_OK)
			break;
	}
	return ret;
}

paf::string AvContentHandlerVideo::getContentRootPath() const
{
	return "ux0:/video/";
}

int AvContentHandlerVideo::setupImportRequest(HostAvchMetadataRequest *request, int kind)
{
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_IS_DRM);
	return AvContentHandlerVideoBase::setupImportRequest(request, kind);
}

int AvContentHandlerVideo::setupExportRequest(HostAvchMetadataRequest *request, int kind)
{
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_IS_DRM);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_ICON_PATH);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_ICON_OFFSET);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_ICON_SIZE);
	return AvContentHandlerVideoBase::setupExportRequest(request, kind);
}

/* a DRM video is checked as the video base does it, any other as every handler does */
int AvContentHandlerVideo::exportCheckItem(HostAvchExportItem *item)
{
	HostAvchPropertyValue value;
	int ret;

	if (item->m_properties.Get(HOST_AVCH_PROPERTY_IS_DRM, &value) != 0 || !value.m_bool)
		ret = AvContentHandlerBase::exportCheckItem(item);
	else
		ret = AvContentHandlerVideoBase::exportCheckItem(item);
	return ret;
}

int AvContentHandlerVideo::isCompanionFile(const paf::string &path)
{
	int ret = 0;
	paf::string::size_type pos = path.rfind('.');

	if (pos != paf::string::npos) {
		paf::string ext = path.substr(pos + 1, paf::string::npos);

		ext = avchToLower(ext);
		if (ext == "m4t" || ext == "jpg" || ext == "thm")
			ret = 1;
	}
	return ret;
}

int AvContentHandlerVideo::removeCompanionFiles(const paf::string &path)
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
	paf::string jpeg = file.substr(0, pos) + ".jpg";
	if (paf::Dir::IsExist(jpeg.c_str())) {
		ret = paf::Dir::Remove(jpeg.c_str());
		if (ret != SCE_OK)
			ret = SCE_OK;
	}
	paf::string preview = file.substr(0, pos) + ".m4t";
	if (paf::Dir::IsExist(preview.c_str())) {
		ret = paf::Dir::Remove(preview.c_str());
		if (ret != SCE_OK)
			ret = SCE_OK;
	}
	return ret;
}

void AvContentHandlerVideo::removeBackupCompanions(HostAvchCopyItem *item)
{
	paf::string::size_type pos = item->m_backupPath.rfind('.');

	if (pos != paf::string::npos) {
		paf::string base = item->m_backupPath.substr(0, pos);
		paf::string thumbnail = base + ".thm";
		paf::string jpeg = base + ".jpg";

		if (paf::LocalFile::IsFile(thumbnail.c_str()))
			avchRemoveFileAndDir(thumbnail.c_str(), NULL);
		if (paf::LocalFile::IsFile(jpeg.c_str()))
			avchRemoveFileAndDir(jpeg.c_str(), NULL);
	}
}

int AvContentHandlerVideo::saveThumbnail(HostAvchCopyItem *item)
{
	int ret = SCE_OK;
	paf::string::size_type pos = item->m_path.rfind('.');

	if (pos == paf::string::npos)
		return ret;

	HostAvchPropertyValue thumbnail(m_initParam.m_heap);

	ret = getThumbnail(item->m_srcHandle, 2, &thumbnail, NULL);
	if (ret != SCE_OK)
		return ret;

	paf::string path = item->m_path.substr(0, pos);
	int error;

	path.append(".thm");

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(
		path.c_str(), SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 0606, &error);

	if (file.get() == NULL)
		return ret;
	file->Write(thumbnail.m_binary.ptr, thumbnail.m_binary.size());
	file->Close();
	return ret;
}

int AvContentHandlerVideo::importReceiveItem(HostAvchCopyItem *item)
{
	bool isDrm = false;
	HostAvchPropertyValue value;
	int ret;

	if (item->m_properties.Get(HOST_AVCH_PROPERTY_IS_DRM, &value) != 0 || !value.m_bool) {
		MetagenSession::setReceivingItem(false);
		ret = AvContentHandlerBase::importReceiveItem(item);
	} else {
		MetagenSession::setReceivingItem(true);
		ret = AvContentHandlerVideoBase::importReceiveItem(item);
		isDrm = true;
	}
	if (ret == SCE_OK && item->m_conflictOption == 0 && !isDrm)
		saveThumbnail(item);
	return ret;
}

int AvContentHandlerVideo::copyItem(HostAvchCopyItem *item)
{
	int ret = AvContentHandlerMedia::copyItem(item);

	if (ret == SCE_OK && item->m_conflictResult == AVCH_CONFLICT_OVERWRITE && item->m_backupPath.length() != 0)
		removeBackupCompanions(item);
	return ret;
}

int AvContentHandlerVideo::getItemPath(HostAvchContentDb *db, HostAvchExportItem *item)
{
	int ret = AvContentHandlerBase::getItemPath(db, item);

	db->getMarlinId(item->m_ohfi, &item->m_record);
	return ret;
}

int AvContentHandlerVideo::exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item)
{
	info->format = AVCH_MTP_FORMAT_UNDEFINED_VIDEO;
	return AvContentHandlerBase::exportFillObjectInfo(info, item);
}

int AvContentHandlerVideo::exportThumbnail(HostAvchExportItem *item)
{
	HostAvchExportItem thumbnail(item->m_statusMgr, (SceUInt64)-1, -4);
	HostAvchPropertyValue value;
	int ret = item->m_properties.Get(HOST_AVCH_PROPERTY_ICON_PATH, &value);

	if (ret != SCE_OK)
		return ret;
	thumbnail.m_record.m_contentPath = value.m_string;
	ret = item->m_properties.Get(HOST_AVCH_PROPERTY_ICON_OFFSET, &value);
	/* an icon inside the file itself is not sent */
	if (ret == SCE_OK && value.m_int64 != 0)
		return ret;
	ret = item->m_properties.Get(HOST_AVCH_PROPERTY_ICON_SIZE, &value);
	if (ret == SCE_OK && value.m_int64 > AVCH_THUMBNAIL_MAX_SIZE)
		return SCE_OK;

	MtpClientObjectData info;

	avchClearObjectData(&info);
	info.format = AVCH_MTP_FORMAT_UNDEFINED_IMAGE;
	ret = AvContentHandlerBase::exportFillObjectInfo(&info, &thumbnail);
	if (ret != SCE_OK)
		return ret;
	item->m_statusMgr->SetState(AVCH_STATE_THUMBNAIL_SENDING, NULL);
	ret = exportSendObjectInfo(&info, &thumbnail);
	if (ret != SCE_OK)
		return ret;
	thumbnail.m_conflictResult = AVCH_CONFLICT_OVERWRITE;
	thumbnail.m_rootHandle = item->m_rootHandle;
	ret = AvContentHandlerBase::exportSendItem(&thumbnail);
	item->m_statusMgr->SetState(AVCH_STATE_THUMBNAIL_SENT, NULL);
	if (ret != SCE_OK)
		return ret;
	return SCE_OK;
}

int AvContentHandlerVideo::exportSendItem(HostAvchExportItem *item)
{
	HostAvchPropertyValue value;
	int ret;

	if (item->m_properties.Get(HOST_AVCH_PROPERTY_IS_DRM, &value) != 0 || !value.m_bool) {
		item->m_statusMgr->SetState(AVCH_STATE_EXPORT_SENDING, item);
		ret = AvContentHandlerBase::exportSendItem(item);
		if (ret == SCE_OK) {
			item->m_statusMgr->SetState(AVCH_STATE_EXPORT_SENT, item);
			if (item->m_conflictResult != AVCH_CONFLICT_SKIP)
				exportThumbnail(item);
		}
	} else {
		ret = AvContentHandlerVideoBase::exportSendItem(item);
	}
	return ret;
}

/* a DRM video is checked as the video base does it, any other as every handler does */
int AvContentHandlerVideo::importCheckContent(HostAvchCopyItem *item)
{
	HostAvchPropertyValue value;
	int ret;

	if (item->m_properties.Get(HOST_AVCH_PROPERTY_IS_DRM, &value) != 0 || !value.m_bool)
		ret = AvContentHandlerBase::importCheckContent(item);
	else
		ret = AvContentHandlerVideoBase::importCheckContent(item);
	return ret;
}

int AvContentHandlerVideo::notifyProgress(int event, const HostAvchPropertyList *list,
					  HostAvchStatusMgr *status)
{
	HostAvchPropertyValue value;
	int ret;

	if (list->Get(HOST_AVCH_PROPERTY_IS_DRM, &value) != 0 || !value.m_bool)
		ret = AvContentHandlerBase::notifyProgress(event, list, status);
	else
		ret = AvContentHandlerVideoBase::notifyProgress(event, list, status);
	return ret;
}

int AvContentHandlerVideo::getObjectFormat(const paf::string &fileName)
{
	int format = AVCH_MTP_FORMAT_UNDEFINED;
	paf::string ext = avchToLower(paf::common::StripFilename(fileName, "E"));

	if (ext == "mp4")
		format = AVCH_MTP_FORMAT_MP4_CONTAINER;
	else if (ext == "m4t")
		format = AVCH_MTP_FORMAT_M4T;
	return format;
}

paf::string AvContentHandlerVideo::getPreviewPath() const
{
	paf::string dir("ux0:/video/temp/avch/preview");
	paf::string base = dir + "/";

	return base + makeUniqueName();
}
