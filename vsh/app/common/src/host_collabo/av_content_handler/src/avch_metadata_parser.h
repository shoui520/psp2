/*
 * SceAvContentHandler: the parser of the object metadata documents the host sends
 * (avch_metadata_parser.cpp). The class, method and field names are ours.
 */
#ifndef _AVCH_METADATA_PARSER_H
#define _AVCH_METADATA_PARSER_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/list>
#include <std/vector>
#include <datetime/datetime.h>
#include <bXCe/bxce_internal.h>
#include "avch_internal.h"

/* one attribute an element may carry; a table of them ends at a NULL name */
struct HostAvchMetadataAttribute {
	const char *name;
	int type;		/* HOST_AVCH_PROPERTY_TYPE_*, how the value is read */
	int id;			/* the property the value is added as, 0 for none */
	void *value;		/* where the value is also stored, or NULL */
	bool *found;		/* set once the value is stored, or NULL */
};

/* an element name of the document and its length */
struct HostAvchMetadataElement {
	const char *name;
	int length;
};

/* an object as a host older than 5.02.30 describes it */
class HostAvchLegacyObject {
public:
	HostAvchLegacyObject() : m_date(0, 0, 0, 0, 0, 0, 0)
	{
		Clear();
	}

	void Clear()
	{
		m_parentHandle = 0;
		m_index = 0;
		m_handle = 0;
		m_title.clear();
		m_path.clear();
		m_typeName.clear();
		m_isDrm = false;
		m_kind = 0;
		m_size = 0;
		m_folderType = 0;
		m_isTitleReplacementRequired = false;
		m_album.clear();
		m_artist.clear();
	}

	int m_parentHandle;
	int m_index;
	int m_handle;
	paf::string m_title;
	paf::string m_path;
	paf::string m_typeName;		/* the element's name, as the object's kind */
	SceUInt64 m_size;
	bool m_isDrm;
	int m_kind;
	int m_folderType;
	bool m_isTitleReplacementRequired;
	paf::datetime::DateTime m_date;	/* what a dated folder's title gives */
	paf::string m_album;
	paf::string m_artist;
};

/* the parser's handler: gives each object the document describes to a callback */
class HostAvchMetadataHandler : public bXCe::Sax::DocumentHandler {
public:
	HostAvchMetadataHandler(void *heap, HostAvchObjectCallback callback, void *userdata,
				int group)
		: m_heap(heap), m_callback(callback), m_userdata(userdata), m_group(group)
	{
	}

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	/* startElement for a host older than 5.02.30 */
	virtual int startLegacyElement(void *userData, const char *name, int length,
				       const bXCe::AttributeList *attrList);

	/* Sony keeps the element parsers out of line */
	static int parseAttribute(const HostAvchMetadataAttribute *table, const bXCe::Attr *attr,
				  paf::vector<HostAvchPropertyValue,
					      dbutil::Allocator<HostAvchPropertyValue> > *values);

	__attribute__((noinline)) int parseCommonAttribute(const bXCe::Attr *attr);
	__attribute__((noinline)) int parseVideo(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) int parseThumbnail(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) int parseTrack(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) int parseParam(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) int parsePhoto(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) int parseMusic(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) void replaceFolderTitle();
	__attribute__((noinline)) void parseFolderDate(const paf::string &title);
	__attribute__((noinline)) void setFolderType(int flags);
	__attribute__((noinline)) int parseFolder(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) int parseDrm(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) int parseCc(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) void submitObject();

	__attribute__((noinline)) int parseLegacyAttribute(const char *name, SceSize length,
							 const bXCe::Attr *attr);
	__attribute__((noinline)) void parseLegacyVideo(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) void parseLegacyMusic(const bXCe::AttributeList *attrList);
	__attribute__((noinline)) void finishLegacyFolder();
	__attribute__((noinline)) void setLegacyFolderType(const char *value);
	__attribute__((noinline)) void parseLegacyContainer(const bXCe::AttributeList *attrList);

	void *m_heap;
	paf::list<paf::string> m_elements;	/* the open elements */
	paf::string m_text;
	HostAvchLegacyObject m_legacy;
	HostAvchMetadataObject m_object;
	HostAvchObjectCallback m_callback;
	void *m_userdata;
	int m_group;			/* the group of the folder the objects are listed from */
};

/* a SAX parser with the handler above */
class HostAvchMetadataParser {
public:
	explicit HostAvchMetadataParser(void *heap);
	~HostAvchMetadataParser();

	int Initialize(HostAvchObjectCallback callback, void *userdata, int group);
	void Terminate();
	int Parse(const char *data, SceSize size, bool isFinal);

	void *m_heap;
	bXCe::Sax::Parser *m_parser;
	HostAvchMetadataHandler *m_handler;
};

#endif /* _AVCH_METADATA_PARSER_H */
