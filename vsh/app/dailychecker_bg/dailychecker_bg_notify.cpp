/*
 * dailychecker_bg_notify.cpp: Pre-order notification posting and 64x64 DXT3 DDS
 * icon conversion helpers (0x8100040c..0x81000b8c, 0x81003a2e..0x81003f8a).
 */
#include "dailychecker_bg.h"

#include <std/string.h>
#include <common/string_util.h>
#include <buffer/buffer.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <image/image.h>
#include <vsh/app/common/src/lsdb_new_event/lsdb_new_event.h>
#include <vsh/app/shell/src/download_plugin/src/download_service.h>

extern int Bgdl_8113DA98(const char *path, ImageMode mode,
			 paf::image::ImageExtent extent,
			 paf::common::SharedPtr<paf::image::Image> *image,
			 paf::image::ImageBuffer *pixels);

#define PODL_ICON_SIZE			64
#define RCO_ID_PREORDER_READY		0x1783055Cu
#define RCO_ID_MSG_ERROR_DOWNLOAD	0xE9FB03BCu

int dcLoadDdsBuffer(const char *path, paf::common::SharedPtr<paf::MallocBuffer> *outBuf)
{
	SceInt64 fileSize = paf::LocalFile::GetFileSize(path);
	if (fileSize < 0)
		return (int)fileSize;

	*outBuf = paf::MallocBuffer::Allocate((size_t)fileSize);
	if (outBuf->get() == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;

	return Bgdl_8113D6F8(path, (*outBuf)->GetAddr(), (*outBuf)->GetSize());
}

int dcSaveImageAsDds(const char *src, const char *dst)
{
	paf::image::ImageExtent extent(PODL_ICON_SIZE, PODL_ICON_SIZE);
	paf::common::SharedPtr<paf::image::Image> image;
	paf::image::ImageBuffer pixels;

	int ret = Bgdl_8113DA98(src, ImageMode_DXT3, extent, &image, &pixels);
	if (ret < 0)
		return ret;

	paf::string dir = paf::common::StripFilename(paf::string(dst), paf::string("P"));
	if (dir.size() != 0 && !paf::Dir::IsExist(dir.c_str())) {
		ret = paf::Dir::CreateRecursive(dir.c_str(), 6);
		if (ret < 0)
			return ret;
	}

	if (paf::image::Image::SaveAsDds(dst, pixels.buff, extent.w, extent,
					 ImageMode_DXT3, 6, NULL) == 0)
		return DAILYCHECKER_ERROR_IMAGE;
	return 0;
}

int dcConvertImageToDdsBuffer(const char *path,
			      paf::common::SharedPtr<paf::MallocBuffer> *outBuf)
{
	paf::image::ImageExtent extent(PODL_ICON_SIZE, PODL_ICON_SIZE);
	paf::common::SharedPtr<paf::image::Image> image;
	paf::image::ImageBuffer pixels;

	int ret = Bgdl_8113DA98(path, ImageMode_DXT3, extent, &image, &pixels);
	if (ret < 0)
		return ret;

	*outBuf = paf::MallocBuffer::Allocate(0x1080);
	if (outBuf->get() == NULL)
		return DAILYCHECKER_ERROR_NO_MEMORY;

	if (paf::image::Image::SaveAsDds((*outBuf)->GetAddr(), (*outBuf)->GetSize(),
					 pixels.buff, extent.w, extent,
					 ImageMode_DXT3, 0) == 0)
		return DAILYCHECKER_ERROR_IMAGE;
	return 0;
}

int dcSendPreorderNotification(const char *titleId, const char *iconPath, const char *title,
			       int status, bool isAuto)
{
	if (titleId == NULL || titleId[0] == '\0')
		return DAILYCHECKER_ERROR_INVALID_ARG;
	if (status >= 0)
		return DAILYCHECKER_ERROR_INVALID_ARG;

	LsdbNewEventData data;
	data.appId = "LOGSTATUS0";
	data.eventKey = paf::string(titleId) + ":PREORDER";
	data.title = title;
	data.priority = 2;
	data.flagA = true;
	data.flagB = true;
	data.dateTime = "";
	data.launchAppId = "NPXS10002";
	data.launchFlags = 0x70000;
	if (isAuto)
		data.launchParam = "psts:downloadlist?type=auto";
	else
		data.launchParam = "psts:downloadlist";

	if (status == DAILYCHECKER_ERROR_NO_POWER) {
		dcResourceGetString(RCO_ID_PREORDER_READY, &data.summary);
		data.eventType = 2561;
	} else {
		dcResourceGetString(RCO_ID_MSG_ERROR_DOWNLOAD, &data.summary);
		data.eventType = 2560;
	}

	if (iconPath != NULL && iconPath[0] != '\0') {
		paf::common::SharedPtr<paf::MallocBuffer> buf;
		size_t len = sce_paf_strlen(iconPath);
		int ret;
		if (sce_paf_strncmp(".dds", iconPath + len - 4, 4) == 0)
			ret = dcLoadDdsBuffer(iconPath, &buf);
		else
			ret = dcConvertImageToDdsBuffer(iconPath, &buf);
		if (ret < 0)
			return ret;
		data.auxData = buf->GetAddr();
		data.auxSize = buf->GetSize();
	}

	int ret = lsdbSendNewEvent(&data, true);
	if (ret >= 0)
		return 0;
	return ret;
}

// Both jobs retain the session lifetime even though these hooks are empty.
DcDownloadSessionGuard::DcDownloadSessionGuard()
{
}

DcDownloadSessionGuard::~DcDownloadSessionGuard()
{
}
