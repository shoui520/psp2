/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): MTP object metadata
 * XML parser using bXCe::Sax::Parser (MTPOBJ, 0x8100E0CE..0x8100EE18).
 */
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <vsh/app/common/src/bXCe/bxce_internal.h>
#include "fpkg_common.h"

namespace {

struct AttrMapEntry {
	const char *name;
	size_t len;
};

static const AttrMapEntry s_objectTypeTags[7] = {
	{ "dir", 4 },
	{ "container", 10 },
	{ "folder", 7 },
	{ "photo", 6 },
	{ "music", 6 },
	{ "video", 6 },
	{ "game", 5 }
};

static uint32_t ParseDecU32(const char *s, int len)
{
	if (len != 0 && s[0] >= '0' && s[0] <= '9')
		return static_cast<uint32_t>(sce_paf_atoi(s));
	sce_paf_printf_dummy();
	return 0;
}

class MtpObjectMetadataHandler : public bXCe::Sax::DocumentHandler {
public:
	MtpObjectMetadataHandler(FpkgMtpObjectCallback cb, void *userData)
		: m_callback(cb),
		  m_userData(userData)
	{
	}

	virtual ~MtpObjectMetadataHandler() {}

	virtual int startDocument(void *userData) { (void)userData; return 0; }
	virtual int endDocument(void *userData) { (void)userData; return 0; }

	virtual int startElement(void *userData, const char *name, int nameLen,
				 const bXCe::AttributeList *attrs)
	{
		(void)userData;
		if (sce_paf_strncmp("dir", name, nameLen) == 0) {
			ResetCurrent();
		} else if (sce_paf_strncmp("container", name, nameLen) == 0 ||
			   sce_paf_strncmp("folder", name, nameLen) == 0) {
			ResetCurrent();
			ParseContainerAttrs(attrs);
		} else if (sce_paf_strncmp("photo", name, nameLen) == 0) {
			ResetCurrent();
			ParsePhotoAttrs(attrs);
		} else if (sce_paf_strncmp("music", name, nameLen) == 0) {
			ResetCurrent();
			ParseMusicAttrs(attrs);
		} else if (sce_paf_strncmp("video", name, nameLen) == 0) {
			ResetCurrent();
			ParseVideoAttrs(attrs);
		} else if (sce_paf_strncmp("game", name, nameLen) == 0) {
			ResetCurrent();
			ParseGameAttrs(attrs);
		}
		m_chars.assign("", 0);
		return 0;
	}

	virtual int endElement(void *userData, const char *name, int nameLen)
	{
		(void)userData;
		size_t n = static_cast<size_t>(nameLen) + 1;
		if (sce_paf_strncmp("Parent", name, n) == 0 ||
		    sce_paf_strncmp("index", name, n) == 0 ||
		    sce_paf_strncmp("ObjectHandlerForInitiator", name, n) == 0 ||
		    sce_paf_strncmp("title", name, n) == 0 ||
		    sce_paf_strncmp("dir_path", name, n) == 0 ||
		    sce_paf_strncmp("size", name, n) == 0 ||
		    sce_paf_strncmp("numOfItems", name, n) == 0 ||
		    sce_paf_strncmp("objectMetadata", name, n) == 0 ||
		    sce_paf_strncmp("drm", name, n) == 0 ||
		    sce_paf_strncmp("file", name, n) == 0 ||
		    sce_paf_strncmp("thumbnail", name, n) == 0) {
			return 0;
		}
		if (sce_paf_strncmp("dirFilePath", name, n) == 0 ||
		    sce_paf_strncmp("dirPath", name, n) == 0) {
			m_dirPath = m_chars;
			return 0;
		}

		for (int i = 0; i < 7; i++) {
			if (sce_paf_strncmp(s_objectTypeTags[i].name, name,
					    s_objectTypeTags[i].len) == 0) {
				m_typeName = s_objectTypeTags[i].name;
				EmitObject();
				break;
			}
		}
		return 0;
	}

	virtual int characters(void *userData, const char *ch, int len)
	{
		(void)userData;
		m_chars.append(ch, static_cast<size_t>(len));
		return 0;
	}

	virtual int skippedText(void *userData, int tokenType, const char *text, int len)
	{
		(void)userData;
		(void)tokenType;
		(void)text;
		(void)len;
		return 0;
	}

	virtual int entityData(void *userData, int entityType, const char *name, int len)
	{
		(void)userData;
		(void)entityType;
		(void)name;
		(void)len;
		return 0;
	}

	virtual void fatalError(void *userData, int errCode)
	{
		(void)userData;
		(void)errCode;
		sce_paf_printf_dummy();
	}

private:
	void ResetCurrent(void)
	{
		m_parentOhfi = 0;
		m_index = 0;
		m_ohfi = 0;
		m_title.assign("", 0);
		m_dirPath.assign("", 0);
		m_filePath.assign("", 0);
		m_typeName.assign("", 0);
	}

	bool ParseCommonAttr(const char *attrName, size_t attrLen, const bXCe::Attr *attr);
	int ParseGameAttrs(const bXCe::AttributeList *attrs);
	int ParseVideoAttrs(const bXCe::AttributeList *attrs);
	int ParseMusicAttrs(const bXCe::AttributeList *attrs);
	int ParsePhotoAttrs(const bXCe::AttributeList *attrs);
	void EmitObject(void);

	void ParseContainerAttrs(const bXCe::AttributeList *attrs)
	{
		int count = attrs->getLength();
		for (int i = 0; i < count; i++) {
			const bXCe::Attr *a = reinterpret_cast<const bXCe::Attr *>(
				attrs->getAttribute(static_cast<SceSize>(i)));
			if (a == NULL)
				continue;
			const char *aname = a->getName();
			size_t alen = static_cast<size_t>(a->getNameLength()) + 1;
			if (!ParseCommonAttr(aname, alen, a))
				sce_paf_strncmp(aname, "type", alen);
		}
	}

	paf::string m_chars;			/* +0x04 */
	uint32_t m_parentOhfi;			/* +0x10 */
	uint32_t m_index;			/* +0x14 */
	uint32_t m_ohfi;			/* +0x18 */
	paf::string m_title;			/* +0x1C */
	paf::string m_dirPath;			/* +0x28 */
	paf::string m_filePath;			/* +0x34 */
	paf::string m_typeName;			/* +0x40 */
	uint32_t m_reserved;			/* +0x4C (aligns 64-bit size to +0x50) */
	uint64_t m_size;			/* +0x50 */
	FpkgMtpObjectCallback m_callback;	/* +0x58 */
	void *m_userData;			/* +0x5C */
};

bool MtpObjectMetadataHandler::ParseCommonAttr(const char *attrName, size_t attrLen,
					       const bXCe::Attr *attr)
{
	if (sce_paf_strncmp(attrName, "ohfiParent", attrLen) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		m_parentOhfi = ParseDecU32(val, valLen);
		return true;
	}
	if (sce_paf_strncmp(attrName, "objectHandleForInitiatorParent", attrLen) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		m_parentOhfi = ParseDecU32(val, valLen);
		return true;
	}
	if (sce_paf_strncmp(attrName, "ohfi", attrLen) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		m_ohfi = ParseDecU32(val, valLen);
		return true;
	}
	if (sce_paf_strncmp(attrName, "objectHandleForInitiator", attrLen) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		m_ohfi = ParseDecU32(val, valLen);
		return true;
	}
	if (sce_paf_strncmp(attrName, "containerType", attrLen) == 0)
		return true;
	if (sce_paf_strncmp(attrName, "title", attrLen) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		m_title.append(val, static_cast<size_t>(valLen));
		return true;
	}
	if (sce_paf_strncmp(attrName, "name", attrLen) == 0) {
		const char *val = attr->getValue();
		int valLen = attr->getValueLength();
		m_filePath.append(val, static_cast<size_t>(valLen));
		return true;
	}
	if (sce_paf_strncmp(attrName, "subtitle", attrLen) == 0)
		return true;
	if (sce_paf_strncmp(attrName, "size", attrLen) == 0) {
		m_size = static_cast<uint64_t>(sce_paf_atoll(attr->getValue()));
		return true;
	}
	if (sce_paf_strncmp(attrName, "index", attrLen) == 0) {
		m_index = static_cast<uint32_t>(sce_paf_atoi(attr->getValue()));
		return true;
	}
	if (sce_paf_strncmp(attrName, "origin", attrLen) == 0 ||
	    sce_paf_strncmp(attrName, "createdDate", attrLen) == 0)
		return true;
	return false;
}

int MtpObjectMetadataHandler::ParseGameAttrs(const bXCe::AttributeList *attrs)
{
	int count = attrs->getLength();
	for (int i = 0; i < count; i++) {
		const bXCe::Attr *a = reinterpret_cast<const bXCe::Attr *>(
			attrs->getAttribute(static_cast<SceSize>(i)));
		if (a == NULL)
			continue;
		const char *aname = a->getName();
		size_t alen = static_cast<size_t>(a->getNameLength()) + 1;
		if (!ParseCommonAttr(aname, alen, a) &&
		    sce_paf_strncmp(aname, "gameType", alen) != 0 &&
		    sce_paf_strncmp(aname, "version", alen) != 0 &&
		    sce_paf_strncmp(aname, "production", alen) != 0) {
			sce_paf_strncmp(aname, "objectHandleForInitiatorLicense", alen);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParseVideoAttrs(const bXCe::AttributeList *attrs)
{
	int count = attrs->getLength();
	for (int i = 0; i < count; i++) {
		const bXCe::Attr *a = reinterpret_cast<const bXCe::Attr *>(
			attrs->getAttribute(static_cast<SceSize>(i)));
		if (a == NULL)
			continue;
		const char *aname = a->getName();
		size_t alen = static_cast<size_t>(a->getNameLength()) + 1;
		if (!ParseCommonAttr(aname, alen, a) &&
		    sce_paf_strncmp(aname, "videoCodec", alen) != 0 &&
		    sce_paf_strncmp(aname, "audioCodec", alen) != 0 &&
		    sce_paf_strncmp(aname, "width", alen) != 0 &&
		    sce_paf_strncmp(aname, "height", alen) != 0 &&
		    sce_paf_strncmp(aname, "videoBitrate", alen) != 0) {
			sce_paf_strncmp(aname, "audioBitrate", alen);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParseMusicAttrs(const bXCe::AttributeList *attrs)
{
	int count = attrs->getLength();
	for (int i = 0; i < count; i++) {
		const bXCe::Attr *a = reinterpret_cast<const bXCe::Attr *>(
			attrs->getAttribute(static_cast<SceSize>(i)));
		if (a == NULL)
			continue;
		const char *aname = a->getName();
		size_t alen = static_cast<size_t>(a->getNameLength()) + 1;
		if (!ParseCommonAttr(aname, alen, a) &&
		    sce_paf_strncmp(aname, "codec", alen) != 0 &&
		    sce_paf_strncmp(aname, "bitrate", alen) != 0 &&
		    sce_paf_strncmp(aname, "album", alen) != 0) {
			sce_paf_strncmp(aname, "artist", alen);
		}
	}
	return 0;
}

int MtpObjectMetadataHandler::ParsePhotoAttrs(const bXCe::AttributeList *attrs)
{
	int count = attrs->getLength();
	for (int i = 0; i < count; i++) {
		const bXCe::Attr *a = reinterpret_cast<const bXCe::Attr *>(
			attrs->getAttribute(static_cast<SceSize>(i)));
		if (a == NULL)
			continue;
		const char *aname = a->getName();
		size_t alen = static_cast<size_t>(a->getNameLength()) + 1;
		if (!ParseCommonAttr(aname, alen, a) &&
		    sce_paf_strncmp(aname, "codec", alen) != 0 &&
		    sce_paf_strncmp(aname, "width", alen) != 0 &&
		    sce_paf_strncmp(aname, "height", alen) != 0) {
			sce_paf_strncmp(aname, "createdTime", alen);
		}
	}
	return 0;
}

void MtpObjectMetadataHandler::EmitObject(void)
{
	if (m_callback == NULL)
		return;

	MtpObjectInfo info;
	info.type = 0;
	info.parentOhfi = m_parentOhfi;
	info.index = m_index;
	info.ohfi = m_ohfi;
	info.size = m_size;
	info.title = m_title.c_str();
	info.dirPath = m_dirPath.c_str();
	info.filePath = m_filePath.c_str();

	const char *t = m_typeName.c_str();
	if (sce_paf_strcmp(t, "dir") == 0)
		info.type = 1;
	else if (sce_paf_strcmp(t, "container") == 0)
		info.type = 1;
	else if (sce_paf_strcmp(t, "folder") == 0)
		info.type = 1;
	else if (sce_paf_strcmp(t, "photo") == 0)
		info.type = 2;
	else if (sce_paf_strcmp(t, "music") == 0)
		info.type = 3;
	else if (sce_paf_strcmp(t, "video") == 0)
		info.type = 4;
	else if (sce_paf_strcmp(t, "comic") == 0)
		info.type = 5;
	else if (sce_paf_strcmp(t, "game") == 0)
		info.type = 6;
	else
		sce_paf_printf_dummy();
	m_callback(&info, m_userData);
}

} /* namespace */

int FpkgMtpXmlInit(void **ctx, FpkgMtpObjectCallback cb, void *userData)
{
	bXCe::Sax::Parser *parser = new bXCe::Sax::Parser();
	if (parser == NULL) {
		sce_paf_printf_dummy();
		return -1;
	}
	int ret = parser->initialize(NULL);
	if (ret < 0) {
		sce_paf_printf_dummy();
		delete parser;
		return ret;
	}
	parser->setResolveEntity(true);
	parser->setSkipIgnorableWhiteSpace(true);

	MtpObjectMetadataHandler *handler = new MtpObjectMetadataHandler(cb, userData);
	if (handler == NULL) {
		sce_paf_printf_dummy();
		delete parser;
		return -1;
	}
	parser->setDocumentHandler(handler);
	ctx[0] = parser;
	ctx[1] = handler;
	return 0;
}

int FpkgMtpXmlParse(void **ctx, const void *buf, uint32_t size, bool isLast)
{
	bXCe::Sax::Parser *parser = static_cast<bXCe::Sax::Parser *>(ctx[0]);
	const char *data = static_cast<const char *>(buf);
	if (isLast && size != 0 && data[size - 1] == '\0')
		size--;
	return parser->parse(data, static_cast<int>(size), isLast);
}

int FpkgMtpXmlFlush(void **ctx)
{
	int ret = 0;

	if (ctx[1] != NULL) {
		delete static_cast<MtpObjectMetadataHandler *>(ctx[1]);
		ctx[1] = NULL;
	}
	if (ctx[0] != NULL) {
		ret = static_cast<bXCe::Sax::Parser *>(ctx[0])->terminate();
		delete static_cast<bXCe::Sax::Parser *>(ctx[0]);
		ctx[0] = NULL;
	}
	return ret;
}

void FpkgMtpXmlTerm(void **ctx)
{
	if (ctx[1] != NULL)
		delete static_cast<MtpObjectMetadataHandler *>(ctx[1]);
	if (ctx[0] != NULL) {
		static_cast<bXCe::Sax::Parser *>(ctx[0])->terminate();
		delete static_cast<bXCe::Sax::Parser *>(ctx[0]);
	}
}
