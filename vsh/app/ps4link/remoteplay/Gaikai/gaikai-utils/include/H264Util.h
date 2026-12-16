#ifndef GAIKAI_UTILS_H264_UTIL_H
#define GAIKAI_UTILS_H264_UTIL_H

#include <stdint.h>

class H264Util {
public:
	static bool isStartCode3(const uint8_t *ptr);
	static bool isStartCode4(const uint8_t *ptr);
	static bool isStartCode(const uint8_t *ptr, const uint8_t *end);
	static int findNextNalUnit(const uint8_t *start, const uint8_t *end);
	static int getStartCodeLength(const uint8_t *nal);
	static bool isFirstSliceOfPicture(const uint8_t *nal, const uint8_t *end);
	static int findNextAccessUnit(const uint8_t *start, const uint8_t *end);
};

#endif
