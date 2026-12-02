/*
 * Welcome Park file & POSIX .tar/.gz package loader (app0:package/*.tar).
 */
#include "file_sys.h"
#include "wp_deflt.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wp {

static FileSys sFileSys;

FileBuffer::~FileBuffer()
{
	release();
}

void FileBuffer::release()
{
	if (data) {
		std::free(data);
		data = NULL;
	}
	size = 0U;
}

static uint64_t parseOctalField(const uint8_t *field, size_t len)
{
	uint64_t val = 0ULL;
	size_t i = 0U;
	while (i < len && (field[i] == ' ' || field[i] == '\0'))
		++i;
	while (i < len && field[i] >= '0' && field[i] <= '7') {
		val = (val << 3) | (uint64_t)(field[i] - '0');
		++i;
	}
	return val;
}

static bool hasSuffix(const char *str, const char *suffix)
{
	size_t slen = std::strlen(str);
	size_t suflen = std::strlen(suffix);
	if (slen < suflen)
		return false;
	return std::strcmp(str + (slen - suflen), suffix) == 0;
}

static bool isZeroBlock(const uint8_t *blk)
{
	for (size_t i = 0U; i < 512U; ++i) {
		if (blk[i] != 0U)
			return false;
	}
	return true;
}

TarPackage::TarPackage()
	: mRawTar(NULL), mRawSize(0U), mEntries(NULL), mEntryCount(0U)
{
}

TarPackage::~TarPackage()
{
	unmount();
}

void TarPackage::unmount()
{
	if (mEntries) {
		std::free(mEntries);
		mEntries = NULL;
	}
	if (mRawTar) {
		std::free(mRawTar);
		mRawTar = NULL;
	}
	mRawSize = 0U;
	mEntryCount = 0U;
}

bool TarPackage::mount(const char *tarFilePath)
{
	unmount();
	SceUID fd = sceIoOpen(tarFilePath, WP_SCE_O_RDONLY, 0);
	if (fd < 0)
		return false;
	SceOff sz = sceIoLseek(fd, 0, WP_SCE_SEEK_END);
	sceIoLseek(fd, 0, WP_SCE_SEEK_SET);
	if (sz < 512 || sz > 64 * 1024 * 1024) {
		sceIoClose(fd);
		return false;
	}
	mRawTar = (uint8_t *)std::malloc((size_t)sz);
	if (!mRawTar) {
		sceIoClose(fd);
		return false;
	}
	int32_t rd = sceIoRead(fd, mRawTar, (SceSize)sz);
	sceIoClose(fd);
	if (rd <= 0) {
		unmount();
		return false;
	}
	mRawSize = (size_t)rd;

	/* First pass: count valid regular-file entries */
	uint32_t count = 0U;
	size_t pos = 0U;
	while (pos + 512U <= mRawSize) {
		const uint8_t *hdr = mRawTar + pos;
		if (isZeroBlock(hdr))
			break;
		uint64_t fsz = parseOctalField(hdr + 124U, 12U);
		uint8_t typeFlag = hdr[156];
		pos += 512U;
		if (pos + fsz > mRawSize)
			break;
		if (typeFlag == '0' || typeFlag == '\0')
			count++;
		pos += (size_t)((fsz + 511ULL) & ~511ULL);
	}
	if (count == 0U)
		return true;

	mEntries = (Entry *)std::malloc(count * sizeof(Entry));
	if (!mEntries) {
		unmount();
		return false;
	}
	std::memset(mEntries, 0, count * sizeof(Entry));

	pos = 0U;
	uint32_t idx = 0U;
	while (pos + 512U <= mRawSize && idx < count) {
		const uint8_t *hdr = mRawTar + pos;
		if (isZeroBlock(hdr))
			break;
		uint64_t fsz = parseOctalField(hdr + 124U, 12U);
		uint8_t typeFlag = hdr[156];
		pos += 512U;
		if (pos + fsz > mRawSize)
			break;
		if (typeFlag == '0' || typeFlag == '\0') {
			Entry &e = mEntries[idx++];
			std::strncpy(e.path, (const char *)hdr, sizeof(e.path) - 1U);
			e.path[sizeof(e.path) - 1U] = '\0';
			e.dataOffset = (uint32_t)pos;
			e.dataSize = (uint32_t)fsz;
			e.isGzip = hasSuffix(e.path, ".gz") ||
				(fsz >= 2U && mRawTar[pos] == 0x1FU && mRawTar[pos + 1U] == 0x8BU);
		}
		pos += (size_t)((fsz + 511ULL) & ~511ULL);
	}
	mEntryCount = idx;
	return true;
}

const TarPackage::Entry *TarPackage::entryAt(uint32_t index) const
{
	if (!mEntries || index >= mEntryCount)
		return NULL;
	return &mEntries[index];
}

bool TarPackage::extractFile(const char *memberName, FileBuffer &outBuf) const
{
	if (!memberName || !mEntries || !mRawTar)
		return false;
	outBuf.release();

	size_t reqLen = std::strlen(memberName);
	for (uint32_t i = 0U; i < mEntryCount; ++i) {
		const Entry &e = mEntries[i];
		bool matched = (std::strcmp(e.path, memberName) == 0);
		if (!matched && e.isGzip && hasSuffix(e.path, ".gz")) {
			size_t baseLen = std::strlen(e.path) - 3U;
			if (baseLen == reqLen && std::strncmp(e.path, memberName, reqLen) == 0)
				matched = true;
		}
		if (!matched) {
			/* Also match when archive has leading "./" */
			if (e.path[0] == '.' && e.path[1] == '/') {
				const char *stripped = e.path + 2;
				if (std::strcmp(stripped, memberName) == 0)
					matched = true;
				else if (e.isGzip && hasSuffix(stripped, ".gz")) {
					size_t baseLen = std::strlen(stripped) - 3U;
					if (baseLen == reqLen && std::strncmp(stripped, memberName, reqLen) == 0)
						matched = true;
				}
			}
		}
		if (!matched)
			continue;

		const uint8_t *src = mRawTar + e.dataOffset;
		if (e.isGzip && e.dataSize >= 18U) {
			/* GZIP ISIZE is the last 4 bytes little-endian */
			const uint8_t *tail = src + e.dataSize - 4U;
			uint32_t isize = (uint32_t)tail[0] | ((uint32_t)tail[1] << 8) |
			                 ((uint32_t)tail[2] << 16) | ((uint32_t)tail[3] << 24);
			if (isize == 0U || isize > 32U * 1024U * 1024U)
				isize = e.dataSize * 8U + 4096U;
			uint8_t *dst = (uint8_t *)std::malloc(isize + 1U);
			if (!dst)
				return false;
			int32_t dec = wpGzipDecompress(dst, isize, src, e.dataSize);
			if (dec < 0) {
				std::free(dst);
				return false;
			}
			dst[dec] = 0U;
			outBuf.data = dst;
			outBuf.size = (size_t)dec;
			return true;
		}

		uint8_t *dst = (uint8_t *)std::malloc(e.dataSize + 1U);
		if (!dst)
			return false;
		std::memcpy(dst, src, e.dataSize);
		dst[e.dataSize] = 0U;
		outBuf.data = dst;
		outBuf.size = e.dataSize;
		return true;
	}
	return false;
}

FileSys::FileSys()
	: mPackageCount(0U)
{
	std::strcpy(mRootPrefix, "app0:");
}

FileSys::~FileSys()
{
	finalize();
}

bool FileSys::initialize()
{
	/* Check sd0:/app/load_from_sd.txt override just like Sony's Welcome Park */
	WpIoStat st;
	if (sceIoGetstat("sd0:/app/load_from_sd.txt", &st) >= 0)
		std::strcpy(mRootPrefix, "sd0:app/");
	else
		std::strcpy(mRootPrefix, "app0:");
	return true;
}

void FileSys::finalize()
{
	for (uint32_t i = 0U; i < mPackageCount; ++i)
		mPackages[i].unmount();
	mPackageCount = 0U;
}

bool FileSys::mountPackage(const char *packageName)
{
	if (!packageName || mPackageCount >= kMaxPackages)
		return false;
	char fullPath[256];
	std::snprintf(fullPath, sizeof(fullPath), "%spackage/%s", mRootPrefix, packageName);
	if (mPackages[mPackageCount].mount(fullPath)) {
		mPackageCount++;
		return true;
	}
	return false;
}

bool FileSys::loadRawFile(const char *fullPath, FileBuffer &outBuf) const
{
	outBuf.release();
	if (!fullPath)
		return false;
	SceUID fd = sceIoOpen(fullPath, WP_SCE_O_RDONLY, 0);
	if (fd < 0)
		return false;
	SceOff sz = sceIoLseek(fd, 0, WP_SCE_SEEK_END);
	sceIoLseek(fd, 0, WP_SCE_SEEK_SET);
	if (sz < 0 || sz > 64 * 1024 * 1024) {
		sceIoClose(fd);
		return false;
	}
	uint8_t *buf = (uint8_t *)std::malloc((size_t)sz + 1U);
	if (!buf) {
		sceIoClose(fd);
		return false;
	}
	int32_t rd = sz > 0 ? sceIoRead(fd, buf, (SceSize)sz) : 0;
	sceIoClose(fd);
	if (rd < 0) {
		std::free(buf);
		return false;
	}
	buf[rd] = 0U;
	outBuf.data = buf;
	outBuf.size = (size_t)rd;
	return true;
}

bool FileSys::loadFile(const char *relPath, FileBuffer &outBuf) const
{
	if (!relPath)
		return false;
	for (uint32_t i = 0U; i < mPackageCount; ++i) {
		if (mPackages[i].extractFile(relPath, outBuf))
			return true;
	}
	char fullPath[256];
	if (relPath[0] == '/')
		std::snprintf(fullPath, sizeof(fullPath), "%s%s", mRootPrefix, relPath + 1);
	else
		std::snprintf(fullPath, sizeof(fullPath), "%s%s", mRootPrefix, relPath);
	return loadRawFile(fullPath, outBuf);
}

FileSys &getFileSys()
{
	return sFileSys;
}

} /* namespace wp */
