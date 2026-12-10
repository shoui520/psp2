/*
 * SceAvContentHandler: the video handler (content type 3). The file name is ours; Sony's code for
 * it starts at 0x8101D22C.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"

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
