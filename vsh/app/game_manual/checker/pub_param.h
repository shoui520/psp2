/* A content's system file, param.sfo, in its binary form or as XML. */
#ifndef CHECKER_PUB_PARAM_H
#define CHECKER_PUB_PARAM_H

#include <stdint.h>
#include "pub_stream.h"

#define PARAM_FORMAT_BYTES	0x004
#define PARAM_FORMAT_TEXT	0x204
#define PARAM_FORMAT_NUMBER	0x404

#define PARAM_TOOL_INFO_SIZE	512
#define PARAM_REGION_TEXT_SIZE	64

/* the binary file's header and its entries, little endian */
struct ParamHeader {
	uint8_t magic[4];
	uint8_t version[4];
	uint8_t keyOffset[4];
	uint8_t valueOffset[4];
	uint8_t entryNum[4];
};

struct ParamEntry {
	uint8_t key[2];
	uint8_t format[2];
	uint8_t size[4];
	uint8_t area[4];
	uint8_t offset[4];
};

class CParamSfo {
public:
	CParamSfo(CStream *stream, bool binary);
	virtual ~CParamSfo();

	uint32_t getOffset(int index);
	int read(int index, void *data, int size, uint32_t offset);
	const char *getKey(int index);
	int find(const char *key);
	int readNumber(int index, uint32_t *value);
	uint16_t getFormat(int index);
	int getSize(int index);
	int getArea(int index);
	const char *getValue(int index);
	/* an item of the publishing tools' information */
	int getToolInfo(const char *key, char *value);
	int getToolTime(uint64_t *time);

	/* "xx.yy", or "xx.yyzz" when it may be long */
	static uint32_t ParseVersion(const char *text, bool isShort, bool *failed);
	/* "xx.yyy" or "xx.yyy.zzz" */
	static uint32_t ParseSdkVersion(const char *text, bool isShort, bool *failed);

	struct Node {
		char *m_key;
		uint16_t m_format;
		int m_size;
		int m_area;
		char *m_value;
		Node *m_next;
	};

	bool m_binary;
	bool m_valid;
	char m_category[4];
	uint32_t m_attribute;
	uint32_t m_systemVersion;
	uint32_t m_appVersion;
	CStream *m_stream;
	int m_num;
	int m_valueOffset;
	ParamEntry *m_entries;
	char *m_keys;
	Node *m_nodes;

private:
	/* false when it could be opened but is not right */
	bool load();
	int parseXml();
	void clear();
	Node *getNode(int index)
	{
		if (index < 0 || index >= m_num)
			return NULL;

		Node *node = m_nodes;
		for (; index > 0; index--)
			node = node->m_next;
		return node;
	}
	bool hasEntry(int index)
	{
		return m_entries != NULL && index >= 0 && index < m_num;
	}
};

/* a PlayStation 3 category that starts from the hard disk */
bool ParamIsHddGame(const char *category, uint32_t attribute, int *formatNum);
bool ParamIsHddApplication(const char *category);
bool ParamIsHddTitle(const char *category, int *formatNum);
/* versions that stand for others */
uint32_t ParamGetVersionSource(uint32_t version);
uint32_t ParamGetVersionTarget(uint32_t version);
/* the regions that are not denied, as ranges */
void ParamFormatRegions(uint32_t denied, char *text);

/* a file's param.sfo opened for the checks; freed with it */
class CParamLoader {
public:
	CParamLoader(CFile *file, bool relative);
	virtual ~CParamLoader();

	CStream *m_param;
};

/* a file as a stream; the names of the ones that are not relative are counted */
CStream *PubOpenStream(CFile *file, bool relative);

static inline void PubPutU32(uint8_t *data, uint32_t value)
{
	data[0] = value;
	data[1] = value >> 8;
	data[2] = value >> 16;
	data[3] = value >> 24;
}

static inline uint16_t PubGetU16(const uint8_t *data)
{
	return data[0] | (data[1] << 8);
}

static inline uint32_t PubGetU32(const uint8_t *data)
{
	return (((data[3] << 8) | data[2]) << 16) | ((data[1] << 8) | data[0]);
}

static inline uint32_t PubGetBigU32(const uint8_t *data)
{
	return (((data[0] << 8) | data[1]) << 16) | ((data[2] << 8) | data[3]);
}

static inline uint64_t PubGetBigU64(const uint8_t *data)
{
	return ((uint64_t)PubGetBigU32(data) << 32) | PubGetBigU32(data + 4);
}

#endif
