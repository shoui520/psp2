#include <stddef.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "pub_param.h"
#include "pub_tool_info.h"
#include "pub_xml_reader.h"

#define PARAM_TABLE_MAX		4096
#define PARAM_NUMBER_SIZE	4
#define PARAM_VERSION_SIZE	8
#define PARAM_CONTENT_ID_SIZE	48
/* the last version that may be written without a patch number */
#define PARAM_VERSION_SHORT_END	0x00101000

static inline bool IsDigit(uint8_t character)
{
	return character >= '0' && character <= '9';
}

uint32_t CParamSfo::ParseVersion(const char *text, bool isShort, bool *failed)
{
	const uint8_t *data = (const uint8_t *)text;
	uint32_t version = 0;

	*failed = true;
	if (isShort && data[5] != 0)
		return version;
	if (data[7] != 0 && data[5] != 0)
		return version;
	if (!IsDigit(data[0]) || !IsDigit(data[1]) || data[2] != '.' || !IsDigit(data[3]) ||
	    !IsDigit(data[4]))
		return version;
	if (data[5] == 0) {
		version = ((data[3] - '0') << 16) | ((data[4] - '0') << 12) |
			  ((data[0] - '0') << 24) | ((data[1] - '0') << 20);
		if (!isShort && version >= PARAM_VERSION_SHORT_END)
			return version;
		*failed = false;
		return version;
	}
	if (!IsDigit(data[5]) || !IsDigit(data[6]) || data[7] != 0)
		return version;
	*failed = false;
	return ((data[3] - '0') << 16) | ((data[4] - '0') << 12) | ((data[6] - '0') << 4) |
	       ((data[0] - '0') << 24) | ((data[1] - '0') << 20) | ((data[5] - '0') << 8);
}

uint32_t CParamSfo::getOffset(int index)
{
	if (!m_binary)
		return 0;
	if (!hasEntry(index))
		return 0;
	return m_valueOffset + PubGetU32(m_entries[index].offset);
}

int CParamSfo::read(int index, void *data, int size, uint32_t offset)
{
	if (m_binary) {
		if (!hasEntry(index))
			return -1;
		if (!m_stream->isOpen())
			return -2;
		if (m_stream->seek(getOffset(index) + offset) != 0) {
			m_stream->close();
			return -3;
		}
		if (size != m_stream->read(data, size)) {
			m_stream->close();
			return -4;
		}
		return 0;
	}

	Node *node = getNode(index);
	if (node == NULL)
		return -1;
	if ((int)(size + offset) > node->m_area)
		return -3;
	sce_paf_memcpy(data, &node->m_value[offset], size);
	return 0;
}

const char *CParamSfo::getKey(int index)
{
	if (m_binary) {
		if (m_entries == NULL || m_keys == NULL || index < 0 || index >= m_num)
			return NULL;
		return &m_keys[PubGetU16(m_entries[index].key)];
	}

	Node *node = getNode(index);
	if (node == NULL)
		return NULL;
	return node->m_key;
}

int CParamSfo::find(const char *key)
{
	if (m_binary) {
		if (m_entries == NULL || m_keys == NULL || key == NULL)
			return -1;
		for (int i = 0; i < m_num; i++) {
			const char *name = getKey(i);

			if (name != NULL && sce_paf_strcmp(key, name) == 0)
				return i;
		}
	} else {
		int index = 0;

		if (key == NULL)
			return -1;
		for (Node *node = m_nodes; node != NULL; node = node->m_next) {
			if (sce_paf_strcmp(key, node->m_key) == 0)
				return index;
			index++;
		}
	}
	return -1;
}

int CParamSfo::readNumber(int index, uint32_t *value)
{
	uint8_t data[PARAM_NUMBER_SIZE];

	int ret = read(index, data, sizeof(data), 0);
	*value = PubGetU32(data);
	return ret;
}

int CParamSfo::parseXml()
{
	CXmlReader reader(m_stream, false);
	int token;

	if (m_nodes != NULL)
		return -1;
	m_num = 0;

	if (reader.read(&token) != 0)
		return -1;
	if (token != CXmlReader::TOKEN_INSTRUCTION)
		return -1;
	do {
		if (reader.readNext(&token) != 0)
			return -1;
		if (token == CXmlReader::TOKEN_START)
			break;
		if (token != CXmlReader::TOKEN_COMMENT)
			return -1;
	} while (true);
	if (sce_paf_strcmp(reader.getName(), "paramsfo") != 0)
		return -1;
	if (reader.getAttributeNum() != 1)
		return -1;
	if (reader.getAttribute("add_hidden") == NULL)
		return -1;
	if (sce_paf_strcmp(reader.getAttribute("add_hidden"), "false") != 0)
		return -1;
	if (reader.readNext(&token) != 0 ||
	    (token != CXmlReader::TOKEN_START && token != CXmlReader::TOKEN_END))
		return -1;

	while (token == CXmlReader::TOKEN_START &&
	       sce_paf_strcmp(reader.getName(), "param") == 0) {
		if (reader.getAttributeNum() != 3)
			return -1;

		const char *key = reader.getAttribute("key");
		if (key == NULL || sce_paf_strlen(key) == 0)
			return -1;
		const char *format = reader.getAttribute("fmt");
		if (format == NULL || (sce_paf_strcmp(format, "int32") != 0 &&
				       sce_paf_strcmp(format, "utf8") != 0))
			return -1;
		const char *area = reader.getAttribute("max_len");
		if (area == NULL || sce_paf_strtoul(area, NULL, 10) == 0)
			return -1;

		Node *node = new Node;
		key = reader.getAttribute("key");
		int keySize = sce_paf_strlen(key) + 1;
		node->m_key = new char[keySize];
		sce_paf_strncpy(node->m_key, key, keySize);
		node->m_format = sce_paf_strcmp(reader.getAttribute("fmt"), "int32") == 0 ?
					 PARAM_FORMAT_NUMBER :
					 PARAM_FORMAT_TEXT;
		node->m_area = sce_paf_strtoul(reader.getAttribute("max_len"), NULL, 10);
		node->m_value = new char[node->m_area];
		sce_paf_memset(node->m_value, 0, node->m_area);
		node->m_size = node->m_format == PARAM_FORMAT_NUMBER ? PARAM_NUMBER_SIZE : 1;
		node->m_next = NULL;
		m_num++;
		if (m_nodes == NULL) {
			m_nodes = node;
		} else {
			Node *last = m_nodes;
			while (last->m_next != NULL)
				last = last->m_next;
			last->m_next = node;
		}

		if (reader.read(&token) != 0)
			return -1;
		if (token == CXmlReader::TOKEN_TEXT) {
			if (node->m_format == PARAM_FORMAT_NUMBER) {
				uint8_t *value = (uint8_t *)node->m_value;

				PubPutU32(value, sce_paf_strtoul(reader.m_text, NULL, 10));
			} else {
				const char *text = reader.m_text;

				for (int i = 0; i < node->m_area - 1; i++) {
					if (*text == 0)
						break;
					if (*text != '&') {
						node->m_value[i] = *text++;
					} else if (sce_paf_strncmp(text, "&amp;", 5) == 0) {
						text += 5;
						node->m_value[i] = '&';
					} else if (sce_paf_strncmp(text, "&lt;", 4) == 0) {
						text += 4;
						node->m_value[i] = '<';
					} else if (sce_paf_strncmp(text, "&gt;", 4) == 0) {
						text += 4;
						node->m_value[i] = '>';
					} else if (sce_paf_strncmp(text, "&#x0a;", 6) == 0) {
						text += 6;
						node->m_value[i] = '\n';
					} else {
						return -1;
					}
				}
				node->m_size = sce_paf_strlen(node->m_value) + 1;
			}
			if (reader.read(&token) != 0)
				return -1;
		}
		if (token != CXmlReader::TOKEN_END)
			return -1;
		if (reader.readNext(&token) != 0 ||
		    (token != CXmlReader::TOKEN_START && token != CXmlReader::TOKEN_END))
			return -1;
	}
	if (token != CXmlReader::TOKEN_END)
		return -1;
	return 0;
}

inline __attribute__((always_inline)) bool CParamSfo::load()
{
	if (m_stream->open() != 0)
		return true;
	if (m_binary) {
		ParamHeader header;

		if (m_stream->read(&header, sizeof(header)) != sizeof(header))
			return false;
		if (sce_paf_memcmp(header.magic, "\0PSF", sizeof(header.magic)) != 0)
			return false;

		int keyOffset = PubGetU32(header.keyOffset);
		m_num = PubGetU32(header.entryNum);
		int entrySize = m_num * sizeof(ParamEntry);
		m_valueOffset = PubGetU32(header.valueOffset);
		int keySize = m_valueOffset - keyOffset;
		if (entrySize <= 0 || keySize <= 0 || entrySize + keySize > PARAM_TABLE_MAX)
			return false;

		m_entries = (ParamEntry *)new uint8_t[entrySize];
		m_keys = new char[keySize];
		if (entrySize != m_stream->read(m_entries, entrySize))
			return false;
		if (m_stream->seek(keyOffset) != 0)
			return false;
		if (keySize != m_stream->read(m_keys, keySize))
			return false;
		for (int i = 0; i < m_num; i++) {
			int key = PubGetU16(m_entries[i].key);

			if (i == 0) {
				if (key != 0)
					return false;
			} else if (m_keys[key - 1] != 0) {
				return false;
			}
		}
		if (m_keys[keySize - 1] != 0)
			return false;
	} else {
		if (parseXml() != 0)
			return false;
	}

	int index = find("CATEGORY");
	if (index < 0 || read(index, m_category, sizeof(m_category), 0) != 0 || m_category[3] != 0)
		return false;

	index = find("ATTRIBUTE");
	if (index >= 0 && readNumber(index, &m_attribute) != 0)
		return false;

	index = find("PS3_SYSTEM_VER");
	if (index >= 0) {
		char text[PARAM_VERSION_SIZE];
		bool failed;

		if (read(index, text, sizeof(text), 0) != 0)
			return false;
		m_systemVersion = ParseVersion(text, false, &failed);
	}

	index = find("APP_VER");
	if (index >= 0) {
		char text[PARAM_VERSION_SIZE];
		bool failed;

		if (read(index, text, sizeof(text), 0) != 0)
			return false;
		m_appVersion = ParseVersion(text, true, &failed);
		if (failed)
			m_appVersion = 0;
	}
	m_valid = true;
	return true;
}

inline void CParamSfo::clear()
{
	Node *node = m_nodes;

	while (node != NULL) {
		Node *next = node->m_next;

		delete[] node->m_key;
		delete[] m_nodes->m_value;
		delete m_nodes;
		m_nodes = next;
		node = next;
	}
	delete[] (uint8_t *)m_entries;
	m_entries = NULL;
	delete[] m_keys;
	m_keys = NULL;
}

CParamSfo::CParamSfo(CStream *stream, bool binary)
	: m_binary(binary), m_valid(false), m_attribute(0), m_systemVersion(0), m_appVersion(0),
	  m_stream(stream), m_num(-1), m_valueOffset(0), m_entries(NULL), m_keys(NULL),
	  m_nodes(NULL)
{
	m_category[0] = 0;
	if (load())
		return;
	clear();
	if (m_stream->isOpen())
		m_stream->close();
}

CParamSfo::~CParamSfo()
{
	clear();
	if (m_stream->isOpen())
		m_stream->close();
}

/* the PlayStation 3 categories of applications that start from the hard disk */
static const char *const s_hddApplications[] = {
	"HM", "CB", "AT", "AV", "BV", "AM", "AP", "SF", NULL,
};

static const char *const s_hddTitles[] = {
	"X0", "X4", NULL,
};

bool ParamIsHddGame(const char *category, uint32_t attribute, int *formatNum)
{
	if (sce_paf_strcmp(category, "HG") == 0 && (attribute & 0x200000)) {
		*formatNum = (attribute >> 24) & 7;
		return true;
	}
	return false;
}

bool ParamIsHddApplication(const char *category)
{
	for (int i = 0; s_hddApplications[i] != NULL; i++) {
		if (sce_paf_strcmp(category, s_hddApplications[i]) == 0)
			return true;
	}
	return false;
}

bool ParamIsHddTitle(const char *category, int *formatNum)
{
	for (int i = 0; s_hddTitles[i] != NULL; i++) {
		if (sce_paf_strcmp(category, s_hddTitles[i]) == 0) {
			*formatNum = s_hddTitles[i][1] - '0';
			return true;
		}
	}
	return false;
}

uint32_t CParamSfo::ParseSdkVersion(const char *text, bool isShort, bool *failed)
{
	const uint8_t *data = (const uint8_t *)text;

	*failed = true;
	if (isShort) {
		if (data[6] != 0)
			return 0;
	} else if (data[6] != 0 && data[10] != 0) {
		return 0;
	}
	if (!IsDigit(data[0]) || !IsDigit(data[1]) || data[2] != '.' || !IsDigit(data[3]) ||
	    !IsDigit(data[4]) || !IsDigit(data[5]))
		return 0;
	if (data[6] == 0) {
		*failed = false;
		return ((data[3] - '0') << 20) | ((data[4] - '0') << 16) |
		       ((data[0] - '0') << 28) | ((data[1] - '0') << 24) |
		       ((data[5] - '0') << 12);
	}
	if (data[6] != '.' || !IsDigit(data[7]) || !IsDigit(data[8]) || !IsDigit(data[9]) ||
	    data[10] != 0)
		return 0;
	*failed = false;
	return (data[9] - '0') | ((data[7] - '0') << 8) | ((data[3] - '0') << 20) |
	       ((data[4] - '0') << 16) | ((data[0] - '0') << 28) | ((data[1] - '0') << 24) |
	       ((data[5] - '0') << 12) | ((data[8] - '0') << 4);
}

struct VersionPair {
	uint32_t source;
	uint32_t target;
};

/* no version stands for another in this release */
static const VersionPair s_versions[] = {
	{ 0, 0 },
};

uint32_t ParamGetVersionSource(uint32_t version)
{
	for (const VersionPair *i = s_versions; i->source != 0; i++) {
		if (i->target == version)
			return i->source;
	}
	return version;
}

uint32_t ParamGetVersionTarget(uint32_t version)
{
	for (int i = 0; s_versions[i].source != 0; i++) {
		if (s_versions[i].source == version)
			return s_versions[i].target;
	}
	return version;
}

void ParamFormatRegions(uint32_t denied, char *text)
{
	if (denied == 0xffffffff) {
		sce_paf_strncpy(text, "(none)", PARAM_REGION_TEXT_SIZE);
		return;
	}

	int first = -1;
	uint32_t allowed = ~denied;
	char *end = text;
	for (int i = 0; i < 32; i++) {
		if (allowed & (1 << i)) {
			if (first < 0) {
				first = i;
				sce_paf_snprintf(end, PARAM_REGION_TEXT_SIZE - (end - text), "%d",
						 i);
				end += i >= 10 ? 2 : 1;
			}
		} else if (first >= 0) {
			if (first + 1 == i) {
				sce_paf_snprintf(end, PARAM_REGION_TEXT_SIZE - (end - text), ",");
				end++;
			} else {
				sce_paf_snprintf(end, PARAM_REGION_TEXT_SIZE - (end - text), "-%d,",
						 i - 1);
				end += i - 1 >= 10 ? 4 : 3;
			}
			first = -1;
		}
	}
	if (first >= 0) {
		if (first + 1 == 32)
			sce_paf_snprintf(end, PARAM_REGION_TEXT_SIZE - (end - text), ",");
		else
			sce_paf_snprintf(end, PARAM_REGION_TEXT_SIZE - (end - text), "-%d,", 31);
	}

	int length = sce_paf_strlen(text);
	if (text[length - 1] == ',')
		text[length - 1] = 0;
}

uint16_t CParamSfo::getFormat(int index)
{
	if (m_binary) {
		if (!hasEntry(index))
			return 0xffff;
		return PubGetU16(m_entries[index].format);
	}

	Node *node = getNode(index);
	if (node == NULL)
		return 0xffff;
	return node->m_format;
}

int CParamSfo::getSize(int index)
{
	if (m_binary) {
		if (!hasEntry(index))
			return -1;
		return PubGetU32(m_entries[index].size);
	}

	Node *node = getNode(index);
	if (node == NULL)
		return -1;
	return node->m_size;
}

int CParamSfo::getArea(int index)
{
	if (m_binary) {
		if (!hasEntry(index))
			return -1;
		return PubGetU32(m_entries[index].area);
	}

	Node *node = getNode(index);
	if (node == NULL)
		return -1;
	return node->m_area;
}

const char *CParamSfo::getValue(int index)
{
	if (m_binary)
		return NULL;

	Node *node = getNode(index);
	if (node == NULL)
		return NULL;
	return node->m_value;
}

int CParamSfo::getToolInfo(const char *key, char *value)
{
	int ret = -4;

	if (key == NULL || value == NULL)
		return -1;
	*value = 0;

	int index = find("PUBTOOLINFO");
	if (index < 0)
		return -2;

	char *info = new char[PARAM_TOOL_INFO_SIZE];
	if (read(index, info, PARAM_TOOL_INFO_SIZE, 0) == 0 && info[PARAM_TOOL_INFO_SIZE - 1] == 0)
		ret = GetToolInfo(info, key, value);
	delete[] info;
	return ret;
}

int CParamSfo::getToolTime(uint64_t *time)
{
	char contentId[PARAM_CONTENT_ID_SIZE];
	int ret = -4;

	int index = find("CONTENT_ID");
	if (index < 0)
		return -1;
	if (read(index, contentId, sizeof(contentId), 0) != 0)
		return -1;

	index = find("PUBTOOLINFO");
	if (index < 0) {
		*time = 0;
		return 0;
	}

	char *info = new char[PARAM_TOOL_INFO_SIZE];
	if (read(index, info, PARAM_TOOL_INFO_SIZE, 0) == 0 && info[PARAM_TOOL_INFO_SIZE - 1] == 0)
		ret = GetToolTime(info, contentId, time);
	delete[] info;
	return ret;
}
