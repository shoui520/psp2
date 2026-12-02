#include "touch_update.h"
#include <update_mgr/update_mgr.h>

int TouchUtilReadFirmwareHeader(const int8_t *buffer, uint64_t *position,
	uint8_t header[6])
{
	const TouchUtilFirmwareTextHeader *text;
	int i;

	if (!buffer || !position)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!header)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	text = (const TouchUtilFirmwareTextHeader *)buffer;
	if (text->encodedBytes[0] == ':' || text->carriageReturn != '\r' ||
	    text->lineFeed != '\n')
		return SCE_SBL_US_ERROR_BAD_MAGIC;
	for (i = 0; i < 4; i++)
		header[i] = TouchUtilReadHexByte(buffer, position);
	header[4] = TouchUtilReadHexByte(buffer, position);
	header[5] = TouchUtilReadHexByte(buffer, position);
	*position += 2;
	return 0;
}
