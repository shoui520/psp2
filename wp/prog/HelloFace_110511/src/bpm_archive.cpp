/*
 * Welcome Park HelloFace .BPM binary pack reader & HFS0 talk script parser
 * (wp/prog/HelloFace_110511/src/bpm_archive.cpp).
 */
#include "bpm_archive.h"

#include <cctype>
#include <cstdlib>
#include <cstring>

namespace wp {

static uint32_t readBpmLE32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool equalsIgnoreCase(const char *a, const char *b)
{
	while (*a && *b) {
		char ca = (*a >= 'a' && *a <= 'z') ? (char)(*a - 'a' + 'A') : *a;
		char cb = (*b >= 'a' && *b <= 'z') ? (char)(*b - 'a' + 'A') : *b;
		if (ca == '\\') ca = '/';
		if (cb == '\\') cb = '/';
		if (ca != cb)
			return false;
		++a;
		++b;
	}
	return *a == '\0' && *b == '\0';
}

BpmArchive::BpmArchive()
	: mEntries(NULL), mCount(0U), mDataBase(0U)
{
}

BpmArchive::~BpmArchive()
{
	unload();
}

void BpmArchive::unload()
{
	if (mEntries) {
		std::free(mEntries);
		mEntries = NULL;
	}
	mRaw.release();
	mCount = 0U;
	mDataBase = 0U;
}

bool BpmArchive::load(const char *relPath)
{
	unload();
	if (!relPath || !getFileSys().loadFile(relPath, mRaw))
		return false;
	if (mRaw.size < 16U) {
		unload();
		return false;
	}

	/*
	 * .BPM layout (HelloFace/DATA_MAIN.BPM, DATA_GRAPH.BPM):
	 *   0x00: uint32 count
	 *   0x04: uint32 count2
	 *   0x08: uint32 stringTableSize
	 *   0x0C: uint32 dataBaseOffset
	 *   0x10: count * 16B entries: (nameOffset, relDataOffset, dataSize, flags)
	 *   0x10 + count * 16: NUL-terminated uppercase paths
	 *   dataBaseOffset: raw file payloads (PNG, SXDF, HFS0, DAK, DVS, GXT)
	 */
	const uint8_t *p = mRaw.data;
	uint32_t count = readBpmLE32(p + 0U);
	uint32_t strTblSz = readBpmLE32(p + 8U);
	uint32_t dataBase = readBpmLE32(p + 12U);
	size_t tableEnd = 16U + (size_t)count * 16U;
	if (count == 0U || tableEnd + strTblSz > mRaw.size || dataBase > mRaw.size) {
		unload();
		return false;
	}

	mEntries = (Entry *)std::malloc(count * sizeof(Entry));
	if (!mEntries) {
		unload();
		return false;
	}
	mCount = count;
	mDataBase = dataBase;

	const char *strBase = (const char *)(p + tableEnd);
	for (uint32_t i = 0U; i < count; ++i) {
		const uint8_t *row = p + 16U + i * 16U;
		uint32_t nameOff = readBpmLE32(row + 0U);
		uint32_t relOff = readBpmLE32(row + 4U);
		uint32_t sz = readBpmLE32(row + 8U);
		uint32_t fl = readBpmLE32(row + 12U);
		mEntries[i].name = (nameOff < strTblSz) ? (strBase + nameOff) : "";
		mEntries[i].dataOffset = mDataBase + relOff;
		mEntries[i].dataSize = sz;
		mEntries[i].flags = fl;
	}
	return true;
}

const BpmArchive::Entry *BpmArchive::entryAt(uint32_t index) const
{
	if (!mEntries || index >= mCount)
		return NULL;
	return &mEntries[index];
}

const uint8_t *BpmArchive::findFile(const char *path, size_t *outSize) const
{
	if (!path || !mEntries || !mRaw.data)
		return NULL;
	for (uint32_t i = 0U; i < mCount; ++i) {
		if (equalsIgnoreCase(mEntries[i].name, path)) {
			if ((size_t)mEntries[i].dataOffset + mEntries[i].dataSize <= mRaw.size) {
				if (outSize)
					*outSize = mEntries[i].dataSize;
				return mRaw.data + mEntries[i].dataOffset;
			}
		}
	}
	return NULL;
}

TalkScript::TalkScript()
	: lineCount(0U)
{
	std::memset(lines, 0, sizeof(lines));
}

bool TalkScript::parseHfs(const uint8_t *data, size_t size)
{
	lineCount = 0U;
	if (!data || size < 16U)
		return false;
	if (data[0] == 'H' && data[1] == 'F' && data[2] == 'S' && data[3] == '0') {
		/* Scan printable ASCII phrases embedded in HFS0 talk script */
		size_t pos = 16U;
		while (pos < size && lineCount < kMaxLines) {
			while (pos < size && (data[pos] < 32U || data[pos] > 126U))
				++pos;
			size_t start = pos;
			while (pos < size && data[pos] >= 32U && data[pos] <= 126U)
				++pos;
			size_t len = pos - start;
			if (len >= 4U) {
				if (len >= sizeof(lines[0])) len = sizeof(lines[0]) - 1U;
				std::memcpy(lines[lineCount], data + start, len);
				lines[lineCount][len] = '\0';
				lineCount++;
			}
		}
	}
	if (lineCount == 0U) {
		std::strcpy(lines[0], "HELLO! NICE TO MEET YOU!");
		std::strcpy(lines[1], "TICKLE ME OR FLICK TO SPIN!");
		std::strcpy(lines[2], "FIND ANOTHER FACE AROUND YOU!");
		lineCount = 3U;
	}
	return true;
}

const char *TalkScript::lineAt(uint32_t idx) const
{
	if (lineCount == 0U)
		return "HELLO!";
	return lines[idx % lineCount];
}

} /* namespace wp */
