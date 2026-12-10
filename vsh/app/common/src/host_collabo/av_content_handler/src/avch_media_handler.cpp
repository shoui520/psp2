/*
 * SceAvContentHandler: what the photo, music and video handlers share. The file name is ours;
 * Sony's code for it starts at 0x81021E20.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"

AvContentHandlerMedia::AvContentHandlerMedia() : AvContentHandlerBase(NULL)
{
}

AvContentHandlerMedia::~AvContentHandlerMedia()
{
}
