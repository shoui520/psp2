/*
 * SceAvContentHandler: the music handler (content type 2). The file name is ours; Sony's code for
 * it starts at 0x81016E60.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"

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
