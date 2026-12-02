#ifndef WP_PROG_HELLOFACE_BPM_ARCHIVE_H
#define WP_PROG_HELLOFACE_BPM_ARCHIVE_H

#include "file_sys.h"
#include <stddef.h>
#include <stdint.h>

namespace wp {

class BpmArchive {
public:
	struct Entry {
		const char *name;
		uint32_t dataOffset;
		uint32_t dataSize;
		uint32_t flags;
	};

	BpmArchive();
	~BpmArchive();

	bool load(const char *relPath);
	void unload();

	uint32_t count() const { return mCount; }
	const Entry *entryAt(uint32_t index) const;
	const uint8_t *findFile(const char *path, size_t *outSize) const;

private:
	FileBuffer mRaw;
	Entry *mEntries;
	uint32_t mCount;
	uint32_t mDataBase;
};

struct TalkScript {
	static const uint32_t kMaxLines = 32U;
	char lines[kMaxLines][96];
	uint32_t lineCount;

	TalkScript();
	bool parseHfs(const uint8_t *data, size_t size);
	const char *lineAt(uint32_t idx) const;
};

} /* namespace wp */

#endif
