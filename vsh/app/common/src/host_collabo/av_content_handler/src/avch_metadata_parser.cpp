/*
 * SceAvContentHandler: the parser of the object metadata documents the host sends
 * (0x81012F4C..0x81015B58). Each folder, photo, music or video element is one object; its
 * attributes and child elements give the object's properties, and the object goes to the
 * caller's callback when the element ends. A host older than 5.02.30 uses the old element and
 * attribute names (startLegacyElement). The file, class and method names are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/list>
#include <std/vector>
#include <std/stdlib.h>
#include <std/string.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <common/string_util.h>
#include <bXCe/bxce_internal.h>
#include "avch_internal.h"
#include "avch_metadata_parser.h"

/* the folder types whose title is a date: a year, or a year and a month */
#define AVCH_FOLDER_DATE_MASK		0xFF00
#define AVCH_FOLDER_DATE_YEAR		0x0200
#define AVCH_FOLDER_DATE_MONTH		0x0300

/* the folder type that keeps its title as the host gives it */
#define AVCH_FOLDER_TYPE_PLAIN		1

/* a year a date property may carry */
#define AVCH_YEAR_MAX			9999

/* the object kinds, as HostAvchObjectInfo::m_kind */
#define AVCH_KIND_FOLDER		1
#define AVCH_KIND_PHOTO			2
#define AVCH_KIND_MUSIC			3
#define AVCH_KIND_VIDEO			4

/* the status types: 0 is a new object, anything else one the console has */
#define AVCH_STATUS_EXISTING		1
#define AVCH_STATUS_NEW			2

HostAvchMetadataParser::HostAvchMetadataParser(void *heap)
	: m_heap(heap), m_parser(new bXCe::Sax::Parser()), m_handler(NULL)
{
}

void HostAvchMetadataParser::Terminate()
{
	delete m_handler;
	m_handler = NULL;
}

HostAvchMetadataParser::~HostAvchMetadataParser()
{
	delete m_handler;
	m_handler = NULL;
	delete m_parser;
	m_parser = NULL;
}

int HostAvchMetadataParser::Initialize(HostAvchObjectCallback callback, void *userdata, int group)
{
	int ret;

	if (m_parser == NULL)
		return SCE_AVCH_ERROR_NO_MEMORY;
	ret = m_parser->initialize(NULL);
	if (ret < 0)
		return ret;
	m_parser->setResolveEntity(true);
	m_parser->setSkipIgnorableWhiteSpace(true);
	m_parser->setResolveAttributeEntity(true);
	m_handler = new HostAvchMetadataHandler(m_heap, callback, userdata, group);
	if (m_handler == NULL)
		return SCE_AVCH_ERROR_NO_MEMORY;
	m_parser->setDocumentHandler(m_handler);
	return ret;
}

int HostAvchMetadataParser::Parse(const char *data, SceSize size, bool isFinal)
{
	/* the document's terminating NUL is not part of it */
	if (data != NULL && size > 1 && data[size - 1] == '\0')
		size--;
	return m_parser->parse(data, size, isFinal);
}

int HostAvchMetadataHandler::startDocument(void *userData)
{
	m_object.Clear();
	m_elements.clear();
	return 0;
}

int HostAvchMetadataHandler::endDocument(void *userData)
{
	m_elements.clear();
	return 0;
}

static inline const HostAvchMetadataAttribute *avchFindAttribute(
	const HostAvchMetadataAttribute *table, const char *name)
{
	for (; table->name != NULL; table++) {
		if (*table->name == *name && sce_paf_strcmp(table->name, name) == 0)
			return table;
	}
	return NULL;
}

int HostAvchMetadataHandler::parseAttribute(
	const HostAvchMetadataAttribute *table, const bXCe::Attr *attr,
	paf::vector<HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue> > *values)
{
	const HostAvchMetadataAttribute *spec = NULL;
	const char *name = attr->getName();
	const char *value;
	int ret = 0;
	int type;
	int id;

	if (name != NULL)
		spec = avchFindAttribute(table, name);
	if (spec == NULL)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;

	type = spec->type;
	id = spec->id;
	value = attr->getValue();
	attr->getValueLength();
	if (spec->found != NULL)
		*spec->found = false;

	HostAvchPropertyVar var;
	bool added = false;

	switch (type) {
	case HOST_AVCH_PROPERTY_TYPE_INT: {
		SceInt32 number = sce_paf_atoi(value);

		if (id != 0) {
			var.SetInt(id, number);
			added = true;
		}
		if (spec->value != NULL) {
			*(SceInt32 *)spec->value = number;
			if (spec->found != NULL)
				*spec->found = true;
			added = true;
		}
		break;
	}
	case HOST_AVCH_PROPERTY_TYPE_INT64: {
		SceInt64 number = sce_paf_atoll(value);

		if (id != 0) {
			var.SetInt64(id, number);
			added = true;
		}
		if (spec->value != NULL) {
			/* a 64-bit attribute is kept in an int */
			*(SceInt32 *)spec->value = (SceInt32)number;
			if (spec->found != NULL)
				*spec->found = true;
			added = true;
		}
		break;
	}
	case HOST_AVCH_PROPERTY_TYPE_BOOL: {
		paf::string text(value);
		bool flag = false;

		if ("1" == text || "true" == text)
			flag = true;
		if (id != 0) {
			var.SetBool(id, flag);
			added = true;
		}
		if (spec->value != NULL) {
			*(bool *)spec->value = flag;
			added = true;
			if (spec->found != NULL)
				*spec->found = true;
		}
		break;
	}
	case HOST_AVCH_PROPERTY_TYPE_STRING: {
		paf::string text(value);

		if (id != 0) {
			var.SetString(id, text);
			added = true;
		}
		if (spec->value != NULL) {
			*(paf::string *)spec->value = text;
			added = true;
			if (spec->found != NULL)
				*spec->found = true;
		}
		break;
	}
	case HOST_AVCH_PROPERTY_TYPE_OHFI: {
		SceUInt64 ohfi = sce_paf_atoll(value);

		if (id != 0) {
			var.SetOhfi(id, ohfi);
			added = true;
		}
		if (spec->value != NULL) {
			*(SceUInt64 *)spec->value = ohfi;
			if (spec->found != NULL)
				*spec->found = true;
			added = true;
		}
		break;
	}
	case HOST_AVCH_PROPERTY_TYPE_UINT64: {
		SceUInt64 number = sce_paf_atoll(value);

		if (id != 0) {
			var.SetUInt64(id, number);
			added = true;
		}
		if (spec->value != NULL) {
			*(SceUInt64 *)spec->value = number;
			if (spec->found != NULL)
				*spec->found = true;
			added = true;
		}
		break;
	}
	case HOST_AVCH_PROPERTY_TYPE_DATETIME: {
		paf::datetime::DateTime date(0, 0, 0, 0, 0, 0, 0);
		paf::rtc::Tick tick;
		paf::rtc::DateTime parsed;

		date.m_parse_failed = true;
		date = paf::datetime::DateTime::ParseRFC3339(value);
		int result = paf::rtc::ParseRFC3339(&tick, value);

		if (result == 0) {
			result = paf::rtc::ConvertTickToDateTime(&tick, &parsed, NULL);
			if (result == 0)
				date = paf::datetime::DateTime(parsed.year, parsed.month, parsed.day,
							       parsed.hour, parsed.minute,
							       parsed.second, parsed.microsecond);
		}
		if (!date.m_parse_failed && date.m_year != 0 && date.m_year <= AVCH_YEAR_MAX &&
		    result == 0 && id != 0) {
			var.SetDateTime(id, date);
			added = true;
		}
		if (spec->value != NULL) {
			*(paf::datetime::DateTime *)spec->value = date;
			added = true;
			if (spec->found != NULL) {
				added = true;
				*spec->found = true;
			}
		}
		break;
	}
	default:
		ret = SCE_AVCH_ERROR_INVALID_CONTENT;
		break;
	}
	if (added) {
		ret = 1;
		values->push_back(var.m_value);
	}
	return ret;
}

int HostAvchMetadataHandler::parseCommonAttribute(const bXCe::Attr *attr)
{
	int ret;

	attr->getName();
	attr->getNameLength();
	attr->getValue();

	bool indexFound = false;
	bool statusFound = false;
	bool overwriteFound = false;
	bool formatFound = false;
	int status;
	int overwrite;
	int format;
	HostAvchMetadataAttribute table[] = {
		{"title", HOST_AVCH_PROPERTY_TYPE_STRING, 0, &m_object.m_title, NULL},
		{"ohfi", HOST_AVCH_PROPERTY_TYPE_OHFI, 0, &m_object.m_ohfi, NULL},
		{"ohfiParent", HOST_AVCH_PROPERTY_TYPE_OHFI, 0, &m_object.m_ohfiParent, NULL},
		{"dateTimeCreated", HOST_AVCH_PROPERTY_TYPE_DATETIME, HOST_AVCH_PROPERTY_TIME_CREATED,
		 NULL, NULL},
		{"dateTimeUpdated", HOST_AVCH_PROPERTY_TYPE_DATETIME,
		 HOST_AVCH_PROPERTY_TIME_MODIFIED, NULL, NULL},
		{"dateTimeReleased", HOST_AVCH_PROPERTY_TYPE_DATETIME,
		 HOST_AVCH_PROPERTY_TIME_RELEASED, NULL, NULL},
		{"size", HOST_AVCH_PROPERTY_TYPE_INT64, HOST_AVCH_PROPERTY_CONTENT_SIZE, NULL, NULL},
		{"index", HOST_AVCH_PROPERTY_TYPE_INT, 0, &m_legacy.m_index, &indexFound},
		{"statusType", HOST_AVCH_PROPERTY_TYPE_INT, 0, &status, &statusFound},
		{"overwrite", HOST_AVCH_PROPERTY_TYPE_INT, 0, &overwrite, &overwriteFound},
		{"fileFormatType", HOST_AVCH_PROPERTY_TYPE_INT, 0, &format, &formatFound},
		{"explanation", HOST_AVCH_PROPERTY_TYPE_STRING, HOST_AVCH_PROPERTY_DESCRIPTION, NULL,
		 NULL},
		{"fileName", HOST_AVCH_PROPERTY_TYPE_STRING, HOST_AVCH_PROPERTY_HOST_FILE_NAME, NULL,
		 NULL},
		{NULL, 0, 0, NULL, NULL}
	};

	ret = parseAttribute(table, attr, &m_object.m_properties.m_values);
	if (ret > 0) {
		if (statusFound) {
			int type = AVCH_STATUS_EXISTING;

			ret = 1;
			if (status == 0)
				type = AVCH_STATUS_NEW;
			m_object.m_status = type;
		}
		if (formatFound) {
			int fileFormat = avchConvertHostFileFormatType(format);
			HostAvchPropertyVar var;

			var.SetInt(HOST_AVCH_PROPERTY_FORMAT, fileFormat);
			m_object.m_properties.m_values.push_back(var.m_value);
			ret = 1;
		}
	}
	return ret;
}

int HostAvchMetadataHandler::parseVideo(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	const HostAvchMetadataAttribute table[4] = {
		{"parentalLevel", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_PARENTAL_LEVEL, NULL,
		 NULL},
		{"copyright", HOST_AVCH_PROPERTY_TYPE_STRING, HOST_AVCH_PROPERTY_COPYRIGHT, NULL,
		 NULL},
		{"vitaMovieProfile", HOST_AVCH_PROPERTY_TYPE_STRING,
		 HOST_AVCH_PROPERTY_VITA_MOVIE_PROFILE, NULL, NULL},
	};

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && parseCommonAttribute(attr) <= 0)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}

	/* a video the host gives no update time to was last updated when it was made */
	HostAvchPropertyValue created;

	m_object.m_properties.Get(HOST_AVCH_PROPERTY_TIME_CREATED, &created);
	if (created.m_type != HOST_AVCH_PROPERTY_TYPE_NONE) {
		HostAvchPropertyValue modified;

		m_object.m_properties.Get(HOST_AVCH_PROPERTY_TIME_MODIFIED, &modified);
		if (modified.m_type == HOST_AVCH_PROPERTY_TYPE_NONE) {
			HostAvchPropertyVar var;

			var.SetDateTime(HOST_AVCH_PROPERTY_TIME_MODIFIED, created.m_dateTime);
			m_object.m_properties.m_values.push_back(var.m_value);
		}
	}
	return 0;
}

int HostAvchMetadataHandler::parseThumbnail(const bXCe::AttributeList *attrList)
{
	paf::string aspectRatio;
	bool fromTypeFound = false;
	bool aspectRatioFound = false;
	bool indexFound = false;
	bool codecFound = false;
	bool typeFound = false;
	int type;
	int codec;
	int index;
	int fromType;
	HostAvchMetadataAttribute table[] = {
		{"type", HOST_AVCH_PROPERTY_TYPE_INT, 0, &type, &typeFound},
		{"width", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_THUMBNAIL_WIDTH, NULL, NULL},
		{"height", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_THUMBNAIL_HEIGHT, NULL,
		 NULL},
		{"orientationType", HOST_AVCH_PROPERTY_TYPE_INT,
		 HOST_AVCH_PROPERTY_THUMBNAIL_ORIENTATION, NULL, NULL},
		{"duration", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_DURATION, NULL, NULL},
		{"codecType", HOST_AVCH_PROPERTY_TYPE_INT, 0, &codec, &codecFound},
		{"index", HOST_AVCH_PROPERTY_TYPE_INT, 0, &index, &indexFound},
		{"aspectRatio", HOST_AVCH_PROPERTY_TYPE_STRING,
		 HOST_AVCH_PROPERTY_THUMBNAIL_ASPECT_RATIO, &aspectRatio, &aspectRatioFound},
		{"fromType", HOST_AVCH_PROPERTY_TYPE_INT, 0, &fromType, &fromTypeFound},
		{NULL, 0, 0, NULL, NULL}
	};
	int count = attrList->getLength();

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && attr->getName() != NULL)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	if (codecFound) {
		int thumbnailCodec = avchConvertHostCodecType(codec);
		HostAvchPropertyVar var;

		var.SetInt(HOST_AVCH_PROPERTY_THUMBNAIL_CODEC, thumbnailCodec);
		m_object.m_properties.m_values.push_back(var.m_value);
	}
	if (fromTypeFound) {
		HostAvchPropertyVar var;

		var.SetInt(HOST_AVCH_PROPERTY_THUMBNAIL_SOURCE_TYPE, fromType);
		m_object.m_properties.m_values.push_back(var.m_value);
	}
	return 0;
}

int HostAvchMetadataHandler::parseTrack(const bXCe::AttributeList *attrList)
{
	bool codecFound = false;
	int count = attrList->getLength();
	bool typeFound = false;
	int type;
	int codec;
	HostAvchMetadataAttribute table[] = {
		{"type", HOST_AVCH_PROPERTY_TYPE_INT, 0, &type, &typeFound},
		{"width", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_WIDTH, NULL, NULL},
		{"height", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_HEIGHT, NULL, NULL},
		{"duration", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_DURATION, NULL, NULL},
		{"codecType", HOST_AVCH_PROPERTY_TYPE_INT, 0, &codec, &codecFound},
		{"orientationType", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_ORIENTATION, NULL,
		 NULL},
		{NULL, 0, 0, NULL, NULL}
	};

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && attr->getName() != NULL && parseCommonAttribute(attr) <= 0)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	if (codecFound) {
		int trackCodec = avchConvertHostCodecType(codec);
		HostAvchPropertyVar var;

		var.SetInt(HOST_AVCH_PROPERTY_CODEC, trackCodec);
		m_object.m_properties.m_values.push_back(var.m_value);
	}
	return 0;
}

int HostAvchMetadataHandler::parseParam(const bXCe::AttributeList *attrList)
{
	bool typeFound = false;
	bool valueFound = false;
	bool indexFound = false;
	bool idFound = false;
	int type = 0;
	int value = 0;
	int index = 0;
	int id = 0;
	HostAvchMetadataAttribute table[] = {
		{"value", HOST_AVCH_PROPERTY_TYPE_INT, 0, &value, &valueFound},
		{"index", HOST_AVCH_PROPERTY_TYPE_INT, 0, &index, &indexFound},
		{"origin", HOST_AVCH_PROPERTY_TYPE_INT, 0, &id, &idFound},
		{"type", HOST_AVCH_PROPERTY_TYPE_INT, 0, &type, &typeFound},
		{NULL, 0, 0, NULL, NULL}
	};
	int count = attrList->getLength();

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && attr->getName() != NULL)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	if (typeFound) {
		HostAvchHostParam param(type, id, index, value);

		avchSetHostParam(param);
	}
	return 0;
}

int HostAvchMetadataHandler::parsePhoto(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	HostAvchMetadataAttribute table[] = {
		{"orientationType", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_ORIENTATION, NULL,
		 NULL},
	};

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && parseCommonAttribute(attr) <= 0)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	return 0;
}

int HostAvchMetadataHandler::parseMusic(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	const HostAvchMetadataAttribute table[4] = {
		{"album", HOST_AVCH_PROPERTY_TYPE_STRING, HOST_AVCH_PROPERTY_ALBUM, NULL, NULL},
		{"artist", HOST_AVCH_PROPERTY_TYPE_STRING, HOST_AVCH_PROPERTY_ARTIST, NULL, NULL},
		{"subtitle", HOST_AVCH_PROPERTY_TYPE_STRING, HOST_AVCH_PROPERTY_SUBTITLE, NULL, NULL},
	};

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && parseCommonAttribute(attr) <= 0)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	return 0;
}

/* a folder the console names gets its title in brackets, which the console replaces */
void HostAvchMetadataHandler::replaceFolderTitle()
{
	if (m_legacy.m_isTitleReplacementRequired &&
	    (SceUInt8)m_object.m_type != AVCH_FOLDER_TYPE_PLAIN) {
		paf::string title(m_object.m_title);

		m_object.m_title = "[";
		m_object.m_title.append(title);
		m_object.m_title += "]";
	}
}

void HostAvchMetadataHandler::parseFolderDate(const paf::string &title)
{
	int dateType = m_legacy.m_folderType & AVCH_FOLDER_DATE_MASK;

	if (dateType == AVCH_FOLDER_DATE_YEAR) {
		int year = sce_paf_atoi(title.c_str());

		if (year != 0)
			m_legacy.m_date.m_year = year;
	}
	if (dateType == AVCH_FOLDER_DATE_MONTH) {
		paf::list<paf::string> tokens;

		paf::common::string_util::tokenize(tokens, title, 0, '-');
		if (tokens.size() <= 1) {
			tokens.clear();
			paf::common::string_util::tokenize(tokens, title, 0, '/');
		}
		if (tokens.size() > 1) {
			paf::list<paf::string>::iterator it = tokens.begin();

			m_legacy.m_date.m_year = sce_paf_atoi(it->c_str());
			++it;
			m_legacy.m_date.m_month = sce_paf_atoi(it->c_str());
			m_legacy.m_date.m_day = 1;
		}
	}
}

void HostAvchMetadataHandler::setFolderType(int flags)
{
	bool titleReplacementRequired = false;
	int folderType = avchConvertHostFolderType(flags, &titleReplacementRequired);

	m_legacy.m_folderType = folderType;
	{
		HostAvchPropertyVar var;

		var.SetBool(HOST_AVCH_PROPERTY_IS_TITLE_REPLACEMENT_REQUIRED,
			    titleReplacementRequired);
		m_object.m_properties.m_values.push_back(var.m_value);
	}
	{
		HostAvchPropertyVar var;

		var.SetInt(HOST_AVCH_PROPERTY_FOLDER_TYPE, folderType);
		m_object.m_properties.m_values.push_back(var.m_value);
	}
	m_legacy.m_isTitleReplacementRequired = titleReplacementRequired;
}

int HostAvchMetadataHandler::parseFolder(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	bool typeFound = false;
	int type;
	HostAvchMetadataAttribute table[] = {
		{"numOfAlbums", HOST_AVCH_PROPERTY_TYPE_INT,
		 HOST_AVCH_PROPERTY_FOLDER_NUM_OF_CHILD_FOLDERS, NULL, NULL},
		{"numOfItems", HOST_AVCH_PROPERTY_TYPE_INT,
		 HOST_AVCH_PROPERTY_FOLDER_TOTAL_NUM_OF_CONTENTS, NULL, NULL},
		{"type", HOST_AVCH_PROPERTY_TYPE_INT, 0, &type, &typeFound},
		{NULL, 0, 0, NULL, NULL}
	};

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && parseCommonAttribute(attr) <= 0)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	m_object.m_type = type;
	if (typeFound)
		setFolderType(type);

	/* a dated folder the host gives no creation time to was made when its title says */
	HostAvchPropertyValue created;

	if (m_object.m_properties.Get(HOST_AVCH_PROPERTY_TIME_CREATED, &created) != 0) {
		parseFolderDate(m_object.m_title);
		if (!m_legacy.m_date.m_parse_failed && m_legacy.m_date.m_year != 0 &&
		    m_legacy.m_date.m_year <= AVCH_YEAR_MAX) {
			HostAvchPropertyVar var;

			var.SetDateTime(HOST_AVCH_PROPERTY_TIME_CREATED, m_legacy.m_date);
			m_object.m_properties.m_values.push_back(var.m_value);
		}
	}
	replaceFolderTitle();
	return 0;
}

int HostAvchMetadataHandler::parseDrm(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	paf::datetime::DateTime timeLimit(0, 0, 0, 0, 0, 0, 0);
	bool timeLimitFound = false;
	bool licenseFound = false;
	bool typeFound = false;
	SceUInt64 license;
	int type;
	HostAvchMetadataAttribute table[] = {
		{"dateTimeStart", HOST_AVCH_PROPERTY_TYPE_DATETIME, HOST_AVCH_PROPERTY_TIME_START,
		 NULL, NULL},
		{"dateTimeEnd", HOST_AVCH_PROPERTY_TYPE_DATETIME, HOST_AVCH_PROPERTY_TIME_LIMIT,
		 &timeLimit, &timeLimitFound},
		{"ohfiLicense", HOST_AVCH_PROPERTY_TYPE_OHFI, HOST_AVCH_PROPERTY_LICENSE_ID, &license,
		 &licenseFound},
		{"type", HOST_AVCH_PROPERTY_TYPE_OHFI, 0, &type, &typeFound},
		{"licenseType", HOST_AVCH_PROPERTY_TYPE_INT, HOST_AVCH_PROPERTY_LICENSE_TYPE, NULL,
		 NULL},
		{"marlinID", HOST_AVCH_PROPERTY_TYPE_STRING, HOST_AVCH_PROPERTY_MARLIN_ID, NULL, NULL},
		{"durationAvailable", HOST_AVCH_PROPERTY_TYPE_INT,
		 HOST_AVCH_PROPERTY_DURATION_AVAILABLE, NULL, NULL},
		{"hasLicense", HOST_AVCH_PROPERTY_TYPE_BOOL, HOST_AVCH_PROPERTY_HAS_LICENSE, NULL,
		 NULL},
		{"hasPlayed", HOST_AVCH_PROPERTY_TYPE_BOOL, HOST_AVCH_PROPERTY_HAS_PLAYED, NULL, NULL},
		{NULL, 0, 0, NULL, NULL}
	};

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && attr->getName() != NULL && parseCommonAttribute(attr) <= 0)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	return 0;
}

int HostAvchMetadataHandler::parseCc(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();
	bool found = false;
	SceUInt64 ohfi;
	HostAvchMetadataAttribute table[] = {
		{"ohfi", HOST_AVCH_PROPERTY_TYPE_OHFI, HOST_AVCH_PROPERTY_CC_FILE_ID, &ohfi, &found},
		{NULL, 0, 0, NULL, NULL}
	};

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL && attr->getName() != NULL)
			parseAttribute(table, attr, &m_object.m_properties.m_values);
	}
	return 0;
}

int HostAvchMetadataHandler::startElement(void *userData, const char *name, int length,
					  const bXCe::AttributeList *attrList)
{
	m_text.clear();
	if (name == NULL)
		return 0;
	if (HostAvchHostInfo::GetInstance()->IsLegacyHost())
		return startLegacyElement(userData, name, length, attrList);

	m_elements.push_back(paf::string(name));
	switch (*name) {
	case 'c':
		if (sce_paf_strncmp("cc", name, length + 1) == 0) {
			parseCc(attrList);
			m_object.m_ohfi |= HOST_AVCH_OHFI_CC;
		}
		break;
	case 'd':
		if (sce_paf_strncmp("drm", name, length + 1) == 0) {
			{
				HostAvchPropertyVar var;

				var.SetBool(HOST_AVCH_PROPERTY_IS_DRM, true);
				m_object.m_properties.m_values.push_back(var.m_value);
			}
			parseDrm(attrList);
			m_object.m_ohfi |= HOST_AVCH_OHFI_DRM;
		}
		break;
	case 'f':
		if (sce_paf_strncmp("folder", name, length + 1) == 0) {
			m_object.m_kind = AVCH_KIND_FOLDER;
			parseFolder(attrList);
			m_object.m_ohfi |= HOST_AVCH_OHFI_FOLDER;
			switch ((SceUInt8)m_object.m_type) {
			case 1:
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_1;
				if (m_object.m_ohfiParent != 0)
					m_object.m_ohfiParent |= HOST_AVCH_OHFI_GROUP_1;
				break;
			case 2:
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_2;
				if (m_object.m_ohfiParent != 0)
					m_object.m_ohfiParent |= HOST_AVCH_OHFI_GROUP_2;
				break;
			case 7:
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_3;
				break;
			}
		}
		break;
	case 'm':
		if (sce_paf_strncmp("music", name, length + 1) == 0) {
			m_object.m_kind = AVCH_KIND_MUSIC;
			parseMusic(attrList);
			m_object.m_ohfi |= HOST_AVCH_OHFI_MUSIC;
			if (m_group == 3)
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_3;
		}
		break;
	case 'p':
		if (sce_paf_strncmp("photo", name, length + 1) == 0) {
			m_object.m_kind = AVCH_KIND_PHOTO;
			parsePhoto(attrList);
			m_object.m_ohfi |= HOST_AVCH_OHFI_PHOTO;
			if (m_group == 1) {
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_1;
				if (m_object.m_ohfiParent != 0)
					m_object.m_ohfiParent |= HOST_AVCH_OHFI_GROUP_1;
			} else if (m_group == 2) {
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_2;
				if (m_object.m_ohfiParent != 0)
					m_object.m_ohfiParent |= HOST_AVCH_OHFI_GROUP_2;
			}
		} else if (sce_paf_strncmp("param", name, length + 1) == 0) {
			parseParam(attrList);
		}
		break;
	case 't':
		if (sce_paf_strncmp("track", name, length + 1) == 0)
			parseTrack(attrList);
		else if (sce_paf_strncmp("thumbnail", name, length + 1) == 0)
			parseThumbnail(attrList);
		break;
	case 'v':
		if (sce_paf_strncmp("video", name, length + 1) == 0) {
			m_object.m_kind = AVCH_KIND_VIDEO;
			parseVideo(attrList);
			m_object.m_ohfi |= HOST_AVCH_OHFI_VIDEO;
			if (m_group == 1) {
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_1;
				if (m_object.m_ohfiParent != 0)
					m_object.m_ohfiParent |= HOST_AVCH_OHFI_GROUP_1;
			} else if (m_group == 2) {
				m_object.m_ohfi |= HOST_AVCH_OHFI_GROUP_2;
				if (m_object.m_ohfiParent != 0)
					m_object.m_ohfiParent |= HOST_AVCH_OHFI_GROUP_2;
			}
		}
		break;
	}
	return 0;
}

void HostAvchMetadataHandler::submitObject()
{
	if (m_callback == NULL)
		return;

	HostAvchObjectInfo info;

	if (HostAvchHostInfo::GetInstance()->IsLegacyHost()) {
		if (m_legacy.m_typeName == "dir") {
			m_legacy.m_kind = AVCH_KIND_FOLDER;
			info.m_kind = AVCH_KIND_FOLDER;
		} else if (m_legacy.m_typeName == "container") {
			m_legacy.m_kind = AVCH_KIND_FOLDER;
			info.m_kind = AVCH_KIND_FOLDER;
		} else if (m_legacy.m_typeName == "photo") {
			m_legacy.m_kind = AVCH_KIND_PHOTO;
			info.m_kind = AVCH_KIND_PHOTO;
		} else if (m_legacy.m_typeName == "music") {
			m_legacy.m_kind = AVCH_KIND_MUSIC;
			info.m_kind = AVCH_KIND_MUSIC;
		} else if (m_legacy.m_typeName == "video") {
			m_legacy.m_kind = AVCH_KIND_VIDEO;
			info.m_kind = AVCH_KIND_VIDEO;
		}
		info.m_ohfi = (SceUInt32)m_legacy.m_handle;
		info.m_ohfiParent = (SceUInt32)m_legacy.m_parentHandle;
		info.m_title = m_legacy.m_title;
		info.m_path = m_legacy.m_path;
		if (m_legacy.m_kind == AVCH_KIND_PHOTO || m_legacy.m_kind == AVCH_KIND_MUSIC ||
		    m_legacy.m_kind == AVCH_KIND_VIDEO) {
			HostAvchPropertyVar var;

			var.SetInt64(HOST_AVCH_PROPERTY_CONTENT_SIZE, m_legacy.m_size);
			info.m_properties.m_values.push_back(var.m_value);
		}
		if (m_legacy.m_kind == AVCH_KIND_MUSIC) {
			{
				HostAvchPropertyValue artist;

				artist.m_string = m_legacy.m_artist;
				artist.m_id = HOST_AVCH_PROPERTY_ARTIST;
				artist.m_type = HOST_AVCH_PROPERTY_TYPE_STRING;
				info.m_properties.m_values.push_back(artist);
			}
			{
				HostAvchPropertyValue album;

				album.m_string = m_legacy.m_album;
				album.m_id = HOST_AVCH_PROPERTY_ALBUM;
				album.m_type = HOST_AVCH_PROPERTY_TYPE_STRING;
				info.m_properties.m_values.push_back(album);
			}
		}
		if (m_legacy.m_kind == AVCH_KIND_VIDEO) {
			HostAvchPropertyValue isDrm;

			isDrm.m_bool = m_legacy.m_isDrm;
			isDrm.m_id = HOST_AVCH_PROPERTY_IS_DRM;
			isDrm.m_type = HOST_AVCH_PROPERTY_TYPE_BOOL;
			info.m_properties.m_values.push_back(isDrm);
		}
		if (m_legacy.m_kind == AVCH_KIND_FOLDER) {
			int dateType = m_legacy.m_folderType & AVCH_FOLDER_DATE_MASK;

			if (dateType == AVCH_FOLDER_DATE_YEAR || dateType == AVCH_FOLDER_DATE_MONTH) {
				HostAvchPropertyValue created;

				created.m_dateTime = m_legacy.m_date;
				created.m_id = HOST_AVCH_PROPERTY_TIME_CREATED;
				created.m_type = HOST_AVCH_PROPERTY_TYPE_DATETIME;
				info.m_properties.m_values.push_back(created);
			}
			{
				HostAvchPropertyValue titleReplacement;

				titleReplacement.m_bool = m_legacy.m_isTitleReplacementRequired;
				titleReplacement.m_id = HOST_AVCH_PROPERTY_IS_TITLE_REPLACEMENT_REQUIRED;
				titleReplacement.m_type = HOST_AVCH_PROPERTY_TYPE_BOOL;
				info.m_properties.m_values.push_back(titleReplacement);
			}
			{
				HostAvchPropertyValue folderType;

				folderType.m_int = m_legacy.m_folderType;
				folderType.m_id = HOST_AVCH_PROPERTY_FOLDER_TYPE;
				folderType.m_type = HOST_AVCH_PROPERTY_TYPE_INT;
				info.m_properties.m_values.push_back(folderType);
			}
		}
		m_callback(info, m_userdata);
		return;
	}

	/* a video says whether it is protected even when it is not */
	if (m_object.m_kind == AVCH_KIND_VIDEO) {
		HostAvchPropertyValue isDrm;

		if (m_object.m_properties.Get(HOST_AVCH_PROPERTY_IS_DRM, &isDrm) < 0) {
			isDrm.m_bool = false;
			isDrm.m_id = HOST_AVCH_PROPERTY_IS_DRM;
			isDrm.m_type = HOST_AVCH_PROPERTY_TYPE_BOOL;
			m_object.m_properties.m_values.push_back(isDrm);
		}
	}
	m_callback(m_object, m_userdata);
}

int HostAvchMetadataHandler::endElement(void *userData, const char *name, int length)
{
	if (m_elements.size() != 0)
		m_elements.pop_back();
	if (sce_paf_strncmp("numOfItems", name, length + 1) == 0 ||
	    sce_paf_strncmp("objectMetadata", name, length + 1) == 0)
		return 0;

	/* the elements that are objects, by the names of the host's protocol */
	HostAvchMetadataElement elements[] = {
		{"folder", sizeof("folder")},
		{"video", sizeof("video")},
		{"music", sizeof("music")},
		{"photo", sizeof("photo")},
		{"game", sizeof("game")},
		{"thumbnail", sizeof("thumbnail")},
		{NULL, 0}
	};
	HostAvchMetadataElement legacyElements[] = {
		{"dir", sizeof("dir")},
		{"container", sizeof("container")},
		{"video", sizeof("video")},
		{"music", sizeof("music")},
		{"photo", sizeof("photo")},
		{"game", sizeof("game")},
		{NULL, 0}
	};
	const HostAvchMetadataElement *element = elements;

	if (HostAvchHostInfo::GetInstance()->IsLegacyHost())
		element = legacyElements;
	for (; element->name != NULL; element++) {
		if (sce_paf_strncmp(element->name, name, element->length + 1) == 0)
			break;
	}
	if (element->name != NULL) {
		m_legacy.m_typeName = element->name;
		submitObject();
		m_object.Clear();
	}
	return 0;
}

int HostAvchMetadataHandler::characters(void *userData, const char *ch, int length)
{
	m_text.append(ch, length);
	return 0;
}

int HostAvchMetadataHandler::parseLegacyAttribute(const char *name, SceSize length,
						  const bXCe::Attr *attr)
{
	if (sce_paf_strncmp(name, "objectHandleForInitiatorParent", length) == 0) {
		const char *value = attr->getValue();
		int handle = 0;

		if (attr->getValueLength() != 0 && *value >= '0' && *value <= '9')
			handle = sce_paf_atoi(value);
		m_legacy.m_parentHandle = handle;
	} else if (sce_paf_strncmp(name, "objectHandleForInitiator", length) == 0) {
		const char *value = attr->getValue();
		int handle = 0;

		if (attr->getValueLength() != 0 && *value >= '0' && *value <= '9')
			handle = sce_paf_atoi(value);
		m_legacy.m_handle = handle;
	} else if (sce_paf_strncmp(name, "containerType", length) == 0) {
	} else if (sce_paf_strncmp(name, "title", length) == 0) {
		const char *value = attr->getValue();

		m_legacy.m_title.append(value, attr->getValueLength());
	} else if (sce_paf_strncmp(name, "subtitle", length) == 0) {
	} else if (sce_paf_strncmp(name, "size", length) == 0) {
		m_legacy.m_size = sce_paf_atoll(attr->getValue());
	} else if (sce_paf_strncmp(name, "index", length) == 0) {
		m_legacy.m_index = sce_paf_atoi(attr->getValue());
	} else if (sce_paf_strncmp(name, "origin", length) != 0 &&
		   sce_paf_strncmp(name, "dateTimeCreated", length) != 0) {
		return 0;
	}
	return 1;
}

void HostAvchMetadataHandler::parseLegacyVideo(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL) {
			const char *name = attr->getName();
			SceSize length = attr->getNameLength() + 1;

			/* the codecs, size and bit rates are not kept */
			if (parseLegacyAttribute(name, length, attr) == 0 &&
			    sce_paf_strncmp(name, "videoCodec", length) != 0 &&
			    sce_paf_strncmp(name, "audioCodec", length) != 0 &&
			    sce_paf_strncmp(name, "width", length) != 0 &&
			    sce_paf_strncmp(name, "height", length) != 0 &&
			    sce_paf_strncmp(name, "videoBitrate", length) != 0)
				sce_paf_strncmp(name, "audioBitrate", length);
		}
	}
}

void HostAvchMetadataHandler::parseLegacyMusic(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL) {
			const char *name = attr->getName();
			int nameLength = attr->getNameLength();
			SceSize length = nameLength + 1;

			/* the codec and bit rate are not kept */
			if (parseLegacyAttribute(name, length, attr) != 0 ||
			    sce_paf_strncmp(name, "codec", length) == 0 ||
			    sce_paf_strncmp(name, "bitrate", length) == 0)
				continue;
			if (sce_paf_strncmp(name, "album", length) == 0)
				m_legacy.m_album = attr->getValue();
			else if (sce_paf_strncmp(name, "artist", length + 1) == 0)
				m_legacy.m_artist = attr->getValue();
		}
	}
}

void HostAvchMetadataHandler::finishLegacyFolder()
{
	parseFolderDate(m_legacy.m_title);
	if (m_legacy.m_isTitleReplacementRequired) {
		paf::string title(m_legacy.m_title);

		m_legacy.m_title = "[";
		m_legacy.m_title.append(title);
		m_legacy.m_title += "]";
	}
}

void HostAvchMetadataHandler::setLegacyFolderType(const char *value)
{
	int folderType = 0;

	if (value != NULL) {
		int type = sce_paf_atoi(value);

		if (type >= 3 && type <= 11) {
			folderType = 3;
			if (type >= 3 && type <= 7) {
				m_legacy.m_isTitleReplacementRequired = true;
				folderType = 0x10003;
			}
		} else if (type >= 12 && type <= 18) {
			folderType = 2;
			if (type >= 12 && type <= 15) {
				m_legacy.m_isTitleReplacementRequired = true;
				folderType = 0x10002;
			}
		} else if (type >= 19 && type <= 20) {
			folderType = 4;
			if (type >= 19 && type <= 20) {
				m_legacy.m_isTitleReplacementRequired = true;
				folderType = 0x10004;
			}
		}
		switch (type) {
		case 3:
		case 8:
			folderType |= 0x500;
			break;
		case 4:
		case 9:
			folderType |= 0x600;
			break;
		case 5:
			folderType |= 0x800;
			break;
		case 6:
		case 10:
			folderType |= 0x700;
			break;
		case 7:
		case 11:
		case 15:
		case 18:
			folderType |= 0x400;
			break;
		case 12:
		case 16:
			m_legacy.m_isTitleReplacementRequired = true;
			folderType |= 0x300;
			break;
		case 13:
		case 17:
			m_legacy.m_isTitleReplacementRequired = true;
			folderType |= 0x200;
			break;
		case 14:
		case 19:
			m_legacy.m_isTitleReplacementRequired = true;
			folderType |= 0x40000;
			break;
		case 20:
			m_legacy.m_isTitleReplacementRequired = true;
			folderType |= 0x900;
			break;
		case 30:
			m_legacy.m_isTitleReplacementRequired = true;
			folderType |= 0x8;
			break;
		case 31:
			m_legacy.m_isTitleReplacementRequired = true;
			folderType |= 0x10;
			break;
		}
	}
	m_legacy.m_folderType = folderType;
}

void HostAvchMetadataHandler::parseLegacyContainer(const bXCe::AttributeList *attrList)
{
	int count = attrList->getLength();

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute((SceSize)i);

		if (attr != NULL) {
			const char *name = attr->getName();
			int nameLength = attr->getNameLength();

			if (parseLegacyAttribute(name, nameLength + 1, attr) == 0 &&
			    sce_paf_strncmp(name, "type", nameLength + 2) == 0) {
				const char *value = attr->getValue();

				if (HostAvchHostInfo::GetInstance()->IsLegacyHost())
					setLegacyFolderType(value);
				else if (value != NULL)
					setFolderType(sce_paf_atoi(value));
			}
		}
	}
	finishLegacyFolder();
}

int HostAvchMetadataHandler::startLegacyElement(void *userData, const char *name, int length,
						const bXCe::AttributeList *attrList)
{
	if (sce_paf_strncmp("container", name, length) == 0) {
		m_legacy.Clear();
		m_legacy.m_kind = AVCH_KIND_FOLDER;
		parseLegacyContainer(attrList);
	} else if (sce_paf_strncmp("photo", name, length) == 0) {
		int count;

		m_legacy.Clear();
		m_legacy.m_kind = AVCH_KIND_PHOTO;
		count = attrList->getLength();
		for (int i = 0; i < count; i++) {
			const bXCe::Attr *attr =
				(const bXCe::Attr *)attrList->getAttribute((SceSize)i);

			if (attr != NULL) {
				const char *attrName = attr->getName();
				SceSize attrLength = attr->getNameLength() + 1;

				/* the codec and size are not kept */
				if (parseLegacyAttribute(attrName, attrLength, attr) == 0 &&
				    sce_paf_strncmp(attrName, "codec", attrLength) != 0 &&
				    sce_paf_strncmp(attrName, "width", attrLength) != 0)
					sce_paf_strncmp(attrName, "height", attrLength);
			}
		}
	} else if (sce_paf_strncmp("music", name, length) == 0) {
		m_legacy.Clear();
		m_legacy.m_kind = AVCH_KIND_MUSIC;
		parseLegacyMusic(attrList);
	} else if (sce_paf_strncmp("video", name, length) == 0) {
		m_legacy.Clear();
		m_legacy.m_kind = AVCH_KIND_VIDEO;
		parseLegacyVideo(attrList);
	} else if (sce_paf_strncmp("drm", name, length) == 0) {
		m_legacy.m_isDrm = true;
	}
	m_text.clear();
	return 0;
}
