#include "H264Util.h"

bool H264Util::isStartCode3(const uint8_t *ptr)
{
	return ptr[0] == 0 && ptr[1] == 0 && ptr[2] == 1;
}

bool H264Util::isStartCode4(const uint8_t *ptr)
{
	return ptr[0] == 0 && ptr[1] == 0 && ptr[2] == 0 && ptr[3] == 1;
}

bool H264Util::isStartCode(const uint8_t *ptr, const uint8_t *end)
{
	int remaining = static_cast<int>(end - ptr);
	if (remaining >= 4) {
		if (ptr[0] == 0 && ptr[1] == 0 && ptr[2] == 0 && ptr[3] == 1)
			return true;
		if (ptr[0] == 0 && ptr[1] == 0 && ptr[2] == 1)
			return true;
		return false;
	}
	if (remaining >= 3)
		return ptr[0] == 0 && ptr[1] == 0 && ptr[2] == 1;
	return false;
}

int H264Util::findNextNalUnit(const uint8_t *start, const uint8_t *end)
{
	if (start >= end)
		return 0;
	if (!isStartCode(start, end))
		return -1;
	const uint8_t *cur = start + 3;
	while (cur < end) {
		if (isStartCode(cur, end))
			return static_cast<int>(cur - start);
		++cur;
	}
	return static_cast<int>(cur - start);
}

int H264Util::getStartCodeLength(const uint8_t *nal)
{
	if (nal[0] == 0 && nal[1] == 0 && nal[2] == 1)
		return 3;
	return 4;
}

bool H264Util::isFirstSliceOfPicture(const uint8_t *nal, const uint8_t *end)
{
	if (nal >= end)
		return false;
	int scLen = getStartCodeLength(nal);
	const uint8_t *hdr = nal + scLen;
	if (hdr >= end)
		return false;
	int nalType = hdr[0] & 0x1F;
	if (nalType != 5 && nalType != 1)
		return false;
	if (hdr + 1 < end)
		return (hdr[1] & 0x80) != 0;
	return false;
}

int H264Util::findNextAccessUnit(const uint8_t *start, const uint8_t *end)
{
	int nalLen = findNextNalUnit(start, end);
	if (nalLen < 0)
		return -1;
	int totalLen = 0;
	const uint8_t *cur = start;
	while (nalLen > 0) {
		cur += nalLen;
		totalLen += nalLen;
		nalLen = findNextNalUnit(cur, end);
		if (nalLen > 0 && cur < end) {
			int scLen = (cur[0] == 0 && cur[1] == 0 && cur[2] == 1) ? 3 : 4;
			const uint8_t *hdr = cur + scLen;
			if (hdr < end) {
				int nalType = hdr[0] & 0x1F;
				if ((nalType == 5 || nalType == 1) && hdr + 1 < end && (hdr[1] & 0x80) != 0)
					break;
			}
		}
		if (nalLen < 0)
			return -1;
	}
	return totalLen;
}
