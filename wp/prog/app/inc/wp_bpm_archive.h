#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <utility>

#include "wp_bpm_memory.h"

struct BpmArchiveHeader {
	int m_fileCount;
	uint32_t m_reserved;
	uint32_t m_dataSize;
	uint32_t m_dataOffset;
};

struct BpmArchiveEntry {
	uint32_t m_nameOffset;
	uint32_t m_dataOffset;
	uint32_t m_size;
	int m_next;
};

struct BpmAliasNode {
	std::pair<const std::string, std::string> m_value;
	BpmAliasNode *m_next;
};

struct BpmAliasMap {
	inline BpmAliasMap();
	inline ~BpmAliasMap();

	uint32_t m_hashState;
	size_t m_size;
	float m_maxLoadFactor;
	size_t m_maxLoad;
	uint32_t m_reserved;
	BpmAliasNode **m_buckets;
	size_t m_bucketCount;
	BpmAliasNode **m_beginBucket;
	uint32_t m_tail;
};

class BpmLocale {
public:
	BpmLocale();
	virtual ~BpmLocale();
	int applySuffix(char *out, const char *path) const;

	std::string m_str0;
	std::string m_str1;
	std::string m_suffix;
	BpmAliasMap *m_aliasMap;
	bool m_initialized;
};

class BpmArchiveBase : public virtual BpmMemory, public virtual BpmLocale {
public:
	__attribute__((noinline)) BpmArchiveBase()
		: m_buffer(0)
		, m_header(0)
		, m_entries(0)
		, m_strings(0)
	{
	}
	virtual ~BpmArchiveBase();
	virtual int getFileSize(const char *path);
	virtual int loadFile(const char *path, void **outBuf, int *outSize);
	virtual void *getOffsetPtr(int offset, int size) = 0;

	int loadHeader();
	int findEntry(const char *path, int *outSize, int *outOffset) const;

	void *m_buffer;
	BpmArchiveHeader *m_header;
	BpmArchiveEntry *m_entries;
	const char *m_strings;
};
