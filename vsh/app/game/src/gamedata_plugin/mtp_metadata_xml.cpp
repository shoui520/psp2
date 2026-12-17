#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <std/stdlib.h>
#include <bXCe/bxce_internal.h>

typedef void (*MtpXmlEntryCallback)(const void *parsed, void *userData);

struct MtpXmlParser {
	bXCe::Sax::Parser *parser;
	bXCe::Sax::DocumentHandler *handler;
};

struct MtpParsedObjectMetadata {
	uint32_t ohfiParent;
	uint32_t index;
	uint32_t ohfi;
	int64_t size;
	paf::string title;
	paf::string savedataTitle;
	paf::string detail;
	paf::string titleId;
	paf::string dirName;
	paf::string dateCreated;
	paf::string dateUpdated;
	int32_t itemType;
	int32_t attribute;
	int32_t freeSize;
	char sealFileName[4];
};

typedef char MtpParsedObjectMetadataSize[sizeof(MtpParsedObjectMetadata) == 0x80 ? 1 : -1];

struct MtpElemNameEntry {
	const char *name;
	size_t len;
};

class MtpObjectMetadataHandler : public bXCe::Sax::DocumentHandler {
public:
	MtpObjectMetadataHandler(MtpXmlEntryCallback cb, void *userData)
		: m_callback(cb), m_userData(userData)
	{
	}

	virtual ~MtpObjectMetadataHandler();
	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	virtual int skippedText(void *userData, int tokenType, const char *text, int length);
	virtual int entityData(void *userData, int entityType, const char *name, int length);
	virtual void fatalError(void *userData, int errCode);

private:
	bool ParseCommonAttr(const char *name, size_t len, const bXCe::Attr *attr);
	int ParseVmcAttrs(const bXCe::AttributeList *attrList);
	void ResetItem();
	int ParseSaveDataAttrs(const bXCe::AttributeList *attrList);
	int ParseUnfoldedGameAttrs(const bXCe::AttributeList *attrList);
	int ParseGamePackageAttrs(const bXCe::AttributeList *attrList);
	int ParseGameAttrs(const bXCe::AttributeList *attrList);
	int ParseVideoAttrs(const bXCe::AttributeList *attrList);
	int ParseMusicAttrs(const bXCe::AttributeList *attrList);
	int ParsePhotoAttrs(const bXCe::AttributeList *attrList);
	void EmitItem();

	paf::string m_charBuf;
	uint32_t m_ohfiParent;
	uint32_t m_index;
	uint32_t m_ohfi;
	paf::string m_title;
	paf::string m_savedataTitle;
	paf::string m_detail;
	paf::string m_titleId;
	paf::string m_dirName;
	paf::string m_elemName;
	paf::string m_category;
	paf::string m_dateCreated;
	paf::string m_dateUpdated;
	int64_t m_size;
	int32_t m_gameType;
	int32_t m_attribute;
	int32_t m_statusType;
	int32_t m_freeSize;
	char m_sealFileName[8];
	MtpXmlEntryCallback m_callback;
	void *m_userData;
};

typedef char MtpObjectMetadataHandlerSize[sizeof(MtpObjectMetadataHandler) == 0xB0 ? 1 : -1];

MtpObjectMetadataHandler::~MtpObjectMetadataHandler()
{
}

int MtpObjectMetadataHandler::startDocument(void *userData)
{
	(void)userData;
	return 0;
}

bool MtpObjectMetadataHandler::ParseCommonAttr(const char *name, size_t len,
					       const bXCe::Attr *attr)
{
	if (sce_paf_strncmp(name, "ohfiParent", len) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		int v = 0;
		if (valLen != 0 && static_cast<unsigned char>(val[0]) >= '0' &&
		    static_cast<unsigned char>(val[0]) <= '9') {
			v = sce_paf_atoi(val);
		}
		m_ohfiParent = static_cast<uint32_t>(v);
		return true;
	}
	if (sce_paf_strncmp(name, "ohfi", len) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		int v = 0;
		if (valLen != 0 && static_cast<unsigned char>(val[0]) >= '0' &&
		    static_cast<unsigned char>(val[0]) <= '9') {
			v = sce_paf_atoi(val);
		}
		m_ohfi = static_cast<uint32_t>(v);
		return true;
	}
	if (sce_paf_strncmp(name, "containerType", len) == 0)
		return true;
	if (sce_paf_strncmp(name, "title", len) == 0) {
		m_title.append(attr->getValue(), static_cast<size_t>(attr->getValueLength()));
		return true;
	}
	if (sce_paf_strncmp(name, "subtitle", len) == 0)
		return true;
	if (sce_paf_strncmp(name, "size", len) == 0) {
		m_size = sce_paf_atoll(attr->getValue());
		return true;
	}
	if (sce_paf_strncmp(name, "index", len) == 0) {
		m_index = static_cast<uint32_t>(sce_paf_atoi(attr->getValue()));
		return true;
	}
	if (sce_paf_strncmp(name, "origin", len) == 0)
		return true;
	if (sce_paf_strncmp(name, "dateTimeCreated", len) == 0) {
		m_dateCreated.append(attr->getValue(),
				     static_cast<size_t>(attr->getValueLength()));
		return true;
	}
	if (sce_paf_strncmp(name, "dateTimeUpdated", len) == 0) {
		m_dateUpdated.append(attr->getValue(),
				     static_cast<size_t>(attr->getValueLength()));
		return true;
	}
	if (sce_paf_strncmp(name, "name", len) == 0)
		return true;
	return false;
}

int MtpObjectMetadataHandler::ParseVmcAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "dirName", len) == 0) {
			m_dirName.append(attr->getValue(),
					 static_cast<size_t>(attr->getValueLength()));
		} else if (sce_paf_strncmp(name, "freeSize", len) == 0) {
			m_freeSize = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "sealFileName", len) == 0) {
			m_sealFileName[0] = attr->getValue()[0];
			m_sealFileName[1] = attr->getValue()[1];
			m_sealFileName[2] = attr->getValue()[2];
			m_sealFileName[3] = attr->getValue()[3];
		}
	}
	return 0;
}

void MtpObjectMetadataHandler::ResetItem()
{
	m_ohfiParent = 0;
	m_index = 0;
	m_ohfi = 0;
	m_title.assign(NULL, 0);
	m_savedataTitle.assign(NULL, 0);
	m_detail.assign(NULL, 0);
	m_titleId.assign(NULL, 0);
	m_dirName.assign(NULL, 0);
	m_elemName.assign(NULL, 0);
	m_dateCreated.assign(NULL, 0);
	m_dateUpdated.assign(NULL, 0);
	m_gameType = 0;
	m_statusType = 0;
	m_size = 0;
}

int MtpObjectMetadataHandler::ParseSaveDataAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "dirName", len) == 0) {
			m_dirName.append(attr->getValue(),
					 static_cast<size_t>(attr->getValueLength()));
		} else if (sce_paf_strncmp(name, "gameType", len) == 0 ||
			   sce_paf_strncmp(name, "version", len) == 0 ||
			   sce_paf_strncmp(name, "production", len) == 0 ||
			   sce_paf_strncmp(name, "ohfiLicense", len) == 0) {
			continue;
		} else if (sce_paf_strncmp(name, "savedataTitle", len) == 0) {
			m_savedataTitle.append(attr->getValue(),
					       static_cast<size_t>(attr->getValueLength()));
		} else if (sce_paf_strncmp(name, "detail", len) == 0) {
			m_detail.append(attr->getValue(),
					static_cast<size_t>(attr->getValueLength()));
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParseUnfoldedGameAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "statusType", len) == 0) {
			m_statusType = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "gameType", len) == 0) {
			m_gameType = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "category", len) == 0) {
			m_category.append(attr->getValue(),
					  static_cast<size_t>(attr->getValueLength()));
		} else if (sce_paf_strncmp(name, "titleID", len) == 0) {
			m_titleId.append(attr->getValue(),
					 static_cast<size_t>(attr->getValueLength()));
		} else if (sce_paf_strncmp(name, "attribute", len) == 0) {
			m_attribute = sce_paf_atoi(attr->getValue());
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParseGamePackageAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "statusType", len) == 0) {
			m_statusType = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "gameType", len) == 0) {
			m_gameType = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "attribute", len) == 0) {
			m_attribute = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "titleID", len) == 0) {
			m_titleId.append(attr->getValue(),
					 static_cast<size_t>(attr->getValueLength()));
		} else if (sce_paf_strncmp(name, "version", len) == 0 ||
			   sce_paf_strncmp(name, "production", len) == 0) {
			continue;
		} else {
			sce_paf_strncmp(name, "ohfiLicense", len);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParseGameAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "statusType", len) == 0) {
			m_statusType = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "gameType", len) == 0) {
			m_gameType = sce_paf_atoi(attr->getValue());
		} else if (sce_paf_strncmp(name, "version", len) == 0 ||
			   sce_paf_strncmp(name, "production", len) == 0) {
			continue;
		} else {
			sce_paf_strncmp(name, "ohfiLicense", len);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParseVideoAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "videoCodec", len) != 0 &&
		    sce_paf_strncmp(name, "audioCodec", len) != 0 &&
		    sce_paf_strncmp(name, "width", len) != 0 &&
		    sce_paf_strncmp(name, "height", len) != 0 &&
		    sce_paf_strncmp(name, "videoBitrate", len) != 0) {
			sce_paf_strncmp(name, "audioBitrate", len);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParseMusicAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "codec", len) != 0 &&
		    sce_paf_strncmp(name, "bitrate", len) != 0 &&
		    sce_paf_strncmp(name, "album", len) != 0) {
			sce_paf_strncmp(name, "artist", len);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParsePhotoAttrs(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
		if (attr == NULL)
			continue;
		const char *name = attr->getName();
		size_t len = static_cast<size_t>(attr->getNameLength()) + 1;
		if (ParseCommonAttr(name, len, attr))
			continue;
		if (sce_paf_strncmp(name, "codec", len) != 0 &&
		    sce_paf_strncmp(name, "width", len) != 0 &&
		    sce_paf_strncmp(name, "height", len) != 0) {
			sce_paf_strncmp(name, "createdTime", len);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::startElement(void *userData, const char *name, int length,
					   const bXCe::AttributeList *attrList)
{
	(void)userData;
	size_t len = static_cast<size_t>(length);
	if (sce_paf_strncmp("dir", name, len) == 0) {
		ResetItem();
		int count = attrList->getLength();
		for (int i = 0; i < count; ++i) {
			const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
			if (attr == NULL)
				continue;
			const char *attrName = attr->getName();
			size_t attrLen = static_cast<size_t>(attr->getNameLength()) + 1;
			if (!ParseCommonAttr(attrName, attrLen, attr))
				sce_paf_strncmp(attrName, "type", attrLen);
		}
	} else if (sce_paf_strncmp("container", name, len) == 0) {
		ResetItem();
		int count = attrList->getLength();
		for (int i = 0; i < count; ++i) {
			const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
			if (attr == NULL)
				continue;
			const char *attrName = attr->getName();
			size_t attrLen = static_cast<size_t>(attr->getNameLength()) + 1;
			if (!ParseCommonAttr(attrName, attrLen, attr))
				sce_paf_strncmp(attrName, "type", attrLen);
		}
	} else if (sce_paf_strncmp("file", name, len) == 0) {
		ResetItem();
		int count = attrList->getLength();
		for (int i = 0; i < count; ++i) {
			const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
			if (attr == NULL)
				continue;
			const char *attrName = attr->getName();
			size_t attrLen = static_cast<size_t>(attr->getNameLength()) + 1;
			if (!ParseCommonAttr(attrName, attrLen, attr))
				sce_paf_strncmp(attrName, "type", attrLen);
		}
	} else if (sce_paf_strncmp("folder", name, len) == 0) {
		ResetItem();
		int count = attrList->getLength();
		for (int i = 0; i < count; ++i) {
			const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(
			attrList->getAttribute(static_cast<unsigned int>(i)));
			if (attr == NULL)
				continue;
			const char *attrName = attr->getName();
			size_t attrLen = static_cast<size_t>(attr->getNameLength()) + 1;
			if (!ParseCommonAttr(attrName, attrLen, attr))
				sce_paf_strncmp(attrName, "type", attrLen);
		}
	} else if (sce_paf_strncmp("photo", name, len) == 0) {
		ResetItem();
		ParsePhotoAttrs(attrList);
	} else if (sce_paf_strncmp("music", name, len) == 0) {
		ResetItem();
		ParseMusicAttrs(attrList);
	} else if (sce_paf_strncmp("video", name, len) == 0) {
		ResetItem();
		ParseVideoAttrs(attrList);
	} else if (sce_paf_strncmp("game", name, len) == 0) {
		ResetItem();
		ParseGameAttrs(attrList);
	} else if (sce_paf_strncmp("gamePackage", name, len) == 0) {
		ResetItem();
		ParseGamePackageAttrs(attrList);
	} else if (sce_paf_strncmp("unfoldedGame", name, len) == 0) {
		ResetItem();
		ParseUnfoldedGameAttrs(attrList);
	} else if (sce_paf_strncmp("saveData", name, len) == 0) {
		ResetItem();
		ParseSaveDataAttrs(attrList);
	} else if (sce_paf_strncmp("vmc", name, len) == 0) {
		ResetItem();
		ParseVmcAttrs(attrList);
	}
	return 0;
}

int MtpObjectMetadataHandler::characters(void *userData, const char *ch, int length)
{
	(void)userData;
	m_charBuf.append(ch, static_cast<size_t>(length));
	return 0;
}

void MtpObjectMetadataHandler::EmitItem()
{
	if (m_callback == NULL)
		return;

	MtpParsedObjectMetadata item;
	item.ohfiParent = m_ohfiParent;
	item.index = m_index;
	item.ohfi = m_ohfi;
	item.size = m_size;
	item.title = m_title;
	item.savedataTitle = m_savedataTitle;
	item.detail = m_detail;
	item.titleId = m_titleId;
	item.dirName = m_dirName;
	item.dateCreated = m_dateCreated;
	item.dateUpdated = m_dateUpdated;
	item.itemType = m_gameType;
	item.attribute = m_attribute;
	item.freeSize = m_freeSize;
	item.sealFileName[0] = m_sealFileName[0];
	item.sealFileName[1] = m_sealFileName[1];
	item.sealFileName[2] = m_sealFileName[2];
	item.sealFileName[3] = m_sealFileName[3];

	const char *elem = m_elemName.c_str();
	if (sce_paf_strcmp(elem, "dir") == 0 || sce_paf_strcmp(elem, "container") == 0) {
		item.itemType = 1;
		m_callback(&item, m_userData);
	} else if (sce_paf_strcmp(elem, "file") == 0) {
		item.itemType = 2;
		m_callback(&item, m_userData);
	} else if (sce_paf_strcmp(elem, "folder") == 0) {
		item.itemType = 1;
		m_callback(&item, m_userData);
	} else if (sce_paf_strcmp(elem, "game") == 0) {
		item.itemType = 3;
		m_callback(&item, m_userData);
	} else if (sce_paf_strcmp(elem, "saveData") == 0) {
		item.itemType = 3;
		m_callback(&item, m_userData);
	} else {
		m_callback(&item, m_userData);
	}
}

int MtpObjectMetadataHandler::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	size_t len = static_cast<size_t>(length) + 1;
	if (sce_paf_strncmp("dirFilePath", name, len) == 0) {
		m_dirName = m_charBuf;
		return 0;
	}
	if (sce_paf_strncmp("numOfItems", name, len) == 0 ||
	    sce_paf_strncmp("objectMetadata", name, len) == 0) {
		return 0;
	}
	if (sce_paf_strncmp("dirPath", name, len) == 0) {
		m_dirName = m_charBuf;
		return 0;
	}
	if (sce_paf_strncmp("drm", name, len) == 0)
		return 0;

	MtpElemNameEntry table[12] = {
		{ "dir",          4  },
		{ "container",    10 },
		{ "file",         5  },
		{ "folder",       7  },
		{ "video",        6  },
		{ "music",        6  },
		{ "photo",        6  },
		{ "game",         5  },
		{ "gamePackage",  12 },
		{ "saveData",     9  },
		{ "unfoldedGame", 13 },
		{ "vmc",          4  },
	};
	for (int i = 0; i < 12; ++i) {
		if (sce_paf_strncmp(table[i].name, name, table[i].len) == 0) {
			if (table[i].name != NULL) {
				m_elemName.assign(table[i].name, sce_paf_strlen(table[i].name));
				EmitItem();
			}
			break;
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::endDocument(void *userData)
{
	(void)userData;
	return 0;
}

int MtpObjectMetadataHandler::skippedText(void *userData, int tokenType, const char *text,
					  int length)
{
	(void)userData;
	(void)tokenType;
	(void)text;
	(void)length;
	return 0;
}

int MtpObjectMetadataHandler::entityData(void *userData, int entityType, const char *name,
					 int length)
{
	(void)userData;
	(void)entityType;
	(void)name;
	(void)length;
	return 0;
}

void MtpObjectMetadataHandler::fatalError(void *userData, int errCode)
{
	(void)userData;
	(void)errCode;
}

void gamedataXmlParserTerm(MtpXmlParser *parser)
{
	if (parser->handler != NULL)
		delete parser->handler;
	if (parser->parser != NULL) {
		parser->parser->terminate();
		if (parser->parser != NULL)
			delete parser->parser;
	}
}

int32_t gamedataXmlParserInit(MtpXmlParser *parser, MtpXmlEntryCallback cb, void *userData)
{
	bXCe::Sax::Parser *sax = new bXCe::Sax::Parser();
	if (sax == NULL)
		return -1;

	int32_t ret = sax->initialize(NULL);
	if (ret < 0) {
		delete sax;
		return ret;
	}

	sax->setResolveEntity(true);
	sax->setSkipIgnorableWhiteSpace(true);
	sax->setResolveAttributeEntity(true);

	MtpObjectMetadataHandler *handler = new MtpObjectMetadataHandler(cb, userData);
	if (handler == NULL) {
		delete sax;
		return -1;
	}

	sax->setDocumentHandler(handler);
	parser->parser = sax;
	parser->handler = handler;
	return 0;
}

int32_t gamedataXmlParserFinish(MtpXmlParser *parser)
{
	int32_t ret = 0;
	if (parser->handler != NULL) {
		delete parser->handler;
		parser->handler = NULL;
	}
	if (parser->parser != NULL) {
		ret = parser->parser->terminate();
		if (parser->parser != NULL)
			delete parser->parser;
		parser->parser = NULL;
	}
	return ret;
}

int32_t gamedataXmlParserFeed(MtpXmlParser *parser, const void *buf, uint32_t len, bool isFinal)
{
	const char *str = static_cast<const char *>(buf);
	if (isFinal && len != 0 && str[len - 1] == '\0')
		--len;
	return parser->parser->parse(str, static_cast<int>(len), isFinal);
}
