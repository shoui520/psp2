#ifndef WP_PROG_COMMON_FILE_SYS_H
#define WP_PROG_COMMON_FILE_SYS_H

#include "wp_sdk.h"
#include <stddef.h>
#include <stdint.h>

namespace wp {

struct FileBuffer {
	uint8_t *data;
	size_t size;

	FileBuffer() : data(NULL), size(0U) {}
	~FileBuffer();
	void release();
};

class TarPackage {
public:
	struct Entry {
		char path[128];
		uint32_t dataOffset;
		uint32_t dataSize;
		bool isGzip;
	};

	TarPackage();
	~TarPackage();

	bool mount(const char *tarFilePath);
	void unmount();
	bool extractFile(const char *memberName, FileBuffer &outBuf) const;
	uint32_t entryCount() const { return mEntryCount; }
	const Entry *entryAt(uint32_t index) const;

private:
	uint8_t *mRawTar;
	size_t mRawSize;
	Entry *mEntries;
	uint32_t mEntryCount;
};

class FileSys {
public:
	static const uint32_t kMaxPackages = 32U;

	FileSys();
	~FileSys();

	bool initialize();
	void finalize();

	const char *rootPrefix() const { return mRootPrefix; }
	bool mountPackage(const char *packageName);
	bool loadFile(const char *relPath, FileBuffer &outBuf) const;
	bool loadRawFile(const char *fullPath, FileBuffer &outBuf) const;

private:
	char mRootPrefix[32];
	TarPackage mPackages[kMaxPackages];
	uint32_t mPackageCount;
};

FileSys &getFileSys();

} /* namespace wp */

#endif
