#include <std/string.h>
#include "pub_endian.h"
#include "pub_file_info.h"
#include "pub_param.h"

/* PNG's colour types */
#define PNG_COLOR_RGB		2
#define PNG_COLOR_INDEXED	3
#define PNG_COLOR_RGBA		6

#define PACKAGE_ITEM_SIZE_MAX	0x2800
#define PACKAGE_FILE_ITEM_HEAD	1

struct PngHeader {
	uint8_t magic[8];
	uint8_t size[4];
	char type[4];
	uint8_t width[4];
	uint8_t height[4];
	uint8_t depth;
	uint8_t colorType;
	uint8_t compression;
	uint8_t filter;
	uint8_t interlace;
	uint8_t rest[19];
};

struct NpdHeader {
	char magic[4];
	uint32_t version;
	uint32_t license;
	uint32_t type;
	char contentId[NPD_CONTENT_ID_SIZE];
	uint8_t digest[64];
	uint32_t infoType;
	uint8_t rest[124];
};

union PackageHead {
	/* a package, big endian */
	struct {
		uint8_t magic[4];
		uint8_t revision[4];
		uint8_t itemOffset[4];
		uint8_t itemNum[4];
		uint8_t itemSize[4];
		uint8_t fileNum[4];
		uint8_t size[8];
		uint8_t dataOffset[8];
		uint8_t dataSize[8];
		char contentId[NPD_CONTENT_ID_SIZE];
		uint8_t rest[32];
	} package;
	/* package.bin, little endian */
	struct {
		uint8_t magic[4];
		uint8_t version[4];
		uint8_t itemNum[4];
		uint8_t padding[4];
	} file;
	struct {
		uint8_t type[4];
		uint8_t padding[4];
		uint8_t offset[4];
		uint8_t size[4];
	} item;
};

NpdInfo::NpdInfo(CStream *stream) : m_isValid(false)
{
	NpdHeader header;

	if (stream->open() != 0)
		return;
	if (stream->read(&header, sizeof(header)) == sizeof(header) &&
	    sce_paf_memcmp(header.magic, "NPD", 4) == 0) {
		m_version = PubSwap32(header.version);
		m_license = PubSwap32(header.license);
		m_type = PubSwap32(header.infoType);
		sce_paf_memcpy(m_contentId, header.contentId, sizeof(m_contentId));
		m_isValid = true;
	}
	stream->close();
}

CPackageInfo::CPackageInfo(CStream *stream, bool isPartial, bool isPackageFile)
	: m_isValid(false), m_revision(0), m_itemNum(0), m_items(NULL)
{
	uint8_t *data = NULL;

	m_contentId[0] = 0;
	if (stream->open() != 0)
		return;
	do {
		PackageHead head;
		uint32_t base = 0;

		if (stream->read(&head, sizeof(head)) != sizeof(head))
			break;
		if (isPackageFile) {
			bool isBroken = false;

			if (sce_paf_memcmp(head.file.magic, "\x7fpkg", 4) != 0)
				break;
			if (stream->seek(sizeof(head.file)) != 0)
				break;
			int num = PubGetU32(head.file.itemNum);
			for (int i = 0; i < num; i++) {
				if (stream->read(&head.item, sizeof(head.item)) !=
				    sizeof(head.item)) {
					isBroken = true;
					break;
				}
				if (PubGetU32(head.item.type) == PACKAGE_FILE_ITEM_HEAD) {
					base = PubGetU32(head.item.offset);
					break;
				}
			}
			if (isBroken)
				break;
			if (stream->seek(base) != 0)
				break;
			if (stream->read(&head, sizeof(head)) != sizeof(head))
				break;
		}

		if (sce_paf_memcmp(head.package.magic, "\x7fPKG", 4) != 0)
			break;
		m_revision = PubGetBigU32(head.package.revision);
		uint32_t offset = PubGetBigU32(head.package.itemOffset);
		int num = PubGetBigU32(head.package.itemNum);
		int size = PubGetBigU32(head.package.itemSize);
		if (num == 0 || size == 0 || size % 16 != 0 || size > PACKAGE_ITEM_SIZE_MAX)
			break;
		if (base + (uint64_t)stream->m_state.m_size < offset + size)
			break;
		uint64_t packageSize = PubGetBigU64(head.package.size);
		if (!isPartial && (uint64_t)stream->m_state.m_size != packageSize)
			break;
		if (packageSize < PubGetBigU64(head.package.dataOffset) +
					  PubGetBigU64(head.package.dataSize))
			break;
		sce_paf_memcpy(m_contentId, head.package.contentId, sizeof(m_contentId));
		m_contentId[sizeof(m_contentId) - 1] = 0;

		data = new uint8_t[size];
		if (stream->seek(base + offset) != 0)
			break;
		if (stream->read(data, size) != size)
			break;
		m_itemNum = num;
		m_items = new Item[num];

		const uint8_t *next = data;
		const uint8_t *end = data + size;
		bool isBroken = false;
		for (int i = 0; i < m_itemNum; i++) {
			if (next + 12 > end) {
				isBroken = true;
				break;
			}
			m_items[i].m_id = PubGetBigU32(next);
			m_items[i].m_size = PubGetBigU32(next + 4);
			if (m_items[i].m_size < 4 || (m_items[i].m_size & 3) != 0 ||
			    next + 8 + m_items[i].m_size > end) {
				isBroken = true;
				break;
			}
			if ((m_items[i].m_id == ID_DRM_TYPE && m_items[i].m_size != 4) ||
			    (m_items[i].m_id == ID_CONTENT_TYPE && m_items[i].m_size != 4) ||
			    (m_items[i].m_id == ID_SDK_VERSION && m_items[i].m_size != 8)) {
				isBroken = true;
				break;
			}
			m_items[i].m_data = new uint8_t[m_items[i].m_size];
			sce_paf_memcpy(m_items[i].m_data, next + 8, m_items[i].m_size);
			next += m_items[i].m_size + 8;
		}
		if (isBroken)
			break;
		for (int i = 0; i < m_itemNum - 1; i++) {
			for (int j = i + 1; j < m_itemNum; j++) {
				if (m_items[i].m_id == m_items[j].m_id) {
					isBroken = true;
					break;
				}
			}
			if (isBroken)
				break;
		}
		if (isBroken)
			break;
		m_isValid = true;
	} while (false);
	delete[] data;
	stream->close();
}

CPackageInfo::~CPackageInfo()
{
	for (int i = 0; i < m_itemNum; i++) {
		delete[] m_items[i].m_data;
		m_items[i].m_data = NULL;
	}
	delete[] m_items;
	m_items = NULL;
}

uint32_t CPackageInfo::getSdkVersion()
{
	if (!m_isValid)
		return 0;
	for (int i = 0; i < m_itemNum; i++) {
		if (m_items[i].m_id == ID_SDK_VERSION)
			return (PubGetBigU64(m_items[i].m_data) >> 28) & 0xffffff0;
	}
	return 0;
}

int CPackageInfo::getDrmType()
{
	if (!m_isValid)
		return 0;
	for (int i = 0; i < m_itemNum; i++) {
		if (m_items[i].m_id == ID_DRM_TYPE)
			return PubGetBigU32(m_items[i].m_data);
	}
	return 0;
}

int CPackageInfo::getFlags()
{
	if (!m_isValid)
		return 0;
	for (int i = 0; i < m_itemNum; i++) {
		if (m_items[i].m_id == ID_FLAGS)
			return PubGetBigU32(m_items[i].m_data);
	}
	return 0;
}

int CPackageInfo::getContentType()
{
	if (!m_isValid)
		return 0;
	for (int i = 0; i < m_itemNum; i++) {
		if (m_items[i].m_id == ID_CONTENT_TYPE)
			return PubGetBigU32(m_items[i].m_data);
	}
	return 0;
}

PngInfo::PngInfo(CStream *stream) : m_isValid(false), m_isInterlaced(false), m_isIndexed(false)
{
	PngHeader header;

	if (stream->open() != 0)
		return;
	if (stream->read(&header, sizeof(header)) == sizeof(header) &&
	    sce_paf_memcmp(header.magic, "\x89PNG\r\n\x1a\n", 8) == 0 &&
	    sce_paf_memcmp(header.type, "IHDR", 4) == 0) {
		m_width = PubGetBigU32(header.width);
		m_height = PubGetBigU32(header.height);
		switch (header.colorType) {
		case PNG_COLOR_RGB:
			m_depth = header.depth * 3;
			break;
		case PNG_COLOR_INDEXED:
			m_depth = header.depth * 3;
			m_isIndexed = true;
			break;
		case PNG_COLOR_RGBA:
			m_depth = header.depth * 4;
			break;
		default:
			m_depth = 0;
			break;
		}
		m_isInterlaced = header.interlace != 0;
		m_isValid = true;
	}
	stream->close();
}
