/*
 * SceAvContentHandler: the music handler (content type 2). The file name is ours; Sony's code for
 * it starts at 0x81016E60.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

AvContentHandlerMusic::AvContentHandlerMusic()
{
}

AvContentHandlerMusic::~AvContentHandlerMusic()
{
}

paf::string AvContentHandlerMusic::getContentRootPath() const
{
	return "ux0:/music/";
}

int AvContentHandlerMusic::exportFillObjectInfo(MtpClientObjectData *info, HostAvchExportItem *item)
{
	info->format = AVCH_MTP_FORMAT_UNDEFINED_AUDIO;
	return AvContentHandlerBase::exportFillObjectInfo(info, item);
}

int AvContentHandlerMusic::getObjectFormat(const paf::string &fileName)
{
	int format = AVCH_MTP_FORMAT_UNDEFINED;
	paf::string::size_type pos = fileName.rfind('.');

	if (pos != paf::string::npos) {
		paf::string ext = fileName.substr(pos + 1, paf::string::npos);

		if (ext == "mp3")
			format = AVCH_MTP_FORMAT_MP3;
		else if (ext == "m4a" || ext == "mp4")
			format = AVCH_MTP_FORMAT_AAC;
	}
	return format;
}

paf::string AvContentHandlerMusic::getPreviewPath() const
{
	paf::string dir("ux0:/music/temp/avch/preview");
	paf::string base = dir + "/";

	return base + makeUniqueName();
}
