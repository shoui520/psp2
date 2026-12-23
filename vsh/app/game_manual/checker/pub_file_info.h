/* What the headers of some files tell: PNG images, packages, protected data and changeinfo.xml. */
#ifndef CHECKER_PUB_FILE_INFO_H
#define CHECKER_PUB_FILE_INFO_H

#include <stdint.h>
#include "pub_stream.h"

struct PngInfo {
	PngInfo(CStream *stream);

	bool m_isValid;
	int m_width;
	int m_height;
	/* the bits of a pixel */
	int m_depth;
	bool m_isInterlaced;
	bool m_isIndexed;
};

#define NPD_CONTENT_ID_SIZE	48

/* a PlayStation 3 EDATA or SDATA file */
struct NpdInfo {
	NpdInfo(CStream *stream);

	bool m_isValid;
	uint32_t m_version;
	uint32_t m_license;
	uint32_t m_type;
	char m_contentId[NPD_CONTENT_ID_SIZE];
};

class CPackageInfo {
public:
	enum Id {
		ID_DRM_TYPE = 1,
		ID_CONTENT_TYPE = 2,
		ID_FLAGS = 3,
		ID_SDK_VERSION = 8
	};

	struct Item {
		Item() : m_data(NULL)
		{
		}

		int m_id;
		uint32_t m_size;
		uint8_t *m_data;
	};

	/* a part of a package, or package.bin with the package's head in it, may be allowed */
	CPackageInfo(CStream *stream, bool isPartial, bool isPackageFile);
	virtual ~CPackageInfo();

	/* 0 when the package does not tell */
	uint32_t getSdkVersion();
	int getDrmType();
	int getFlags();
	int getContentType();

	bool m_isValid;
	/* negative for a finalized one */
	int m_revision;
	char m_contentId[NPD_CONTENT_ID_SIZE];
	int m_itemNum;
	Item *m_items;
};

class CChangeInfo {
public:
	CChangeInfo(CStream *stream);
	virtual ~CChangeInfo()
	{
	}

	bool m_isValid;
};

#endif
