/*
 * SceAvContentHandler: the video handler (content type 3). The file name is ours; Sony's code for
 * it starts at 0x8101D22C.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

AvContentHandlerVideo::AvContentHandlerVideo()
{
}

AvContentHandlerVideo::~AvContentHandlerVideo()
{
}

paf::string AvContentHandlerVideo::getContentRootPath() const
{
	return "ux0:/video/";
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
