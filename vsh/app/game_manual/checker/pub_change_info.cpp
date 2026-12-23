#include <std/string.h>
#include "pub_file_info.h"
#include "pub_param.h"
#include "pub_xml_reader.h"

static inline bool IsBlank(const char *text)
{
	for (; *text != 0; text++) {
		if (!CXmlReader::IsSpace(*text))
			return false;
	}
	return true;
}

/* 0 or -1 */
static int ParseChangeInfo(CStream *stream)
{
	CXmlReader reader(stream, true);
	int token;

	/* a byte order mark and the declaration */
	if (reader.read(&token) != 0)
		return -1;
	if (token == CXmlReader::TOKEN_TEXT &&
	    sce_paf_strncmp(reader.m_text, "\xef\xbb\xbf", 10) == 0 && reader.read(&token) != 0)
		return -1;
	if (token == CXmlReader::TOKEN_INSTRUCTION &&
	    sce_paf_strncmp(reader.m_text, "xml", 3) == 0 && reader.read(&token) != 0)
		return -1;
	while (token != CXmlReader::TOKEN_START) {
		if (token == CXmlReader::TOKEN_INSTRUCTION &&
		    sce_paf_strncmp(reader.m_text, "xml", 3) != 0) {
		} else if (token == CXmlReader::TOKEN_COMMENT) {
		} else if (token == CXmlReader::TOKEN_TEXT) {
			if (!IsBlank(reader.m_text))
				return -1;
		} else {
			return -1;
		}
		if (reader.readNext(&token) != 0)
			return -1;
	}
	if (sce_paf_strcmp(reader.getName(), "changeinfo") != 0)
		return -1;
	if (!reader.readStart("changes"))
		return -1;
	do {
		bool failed;

		if (reader.getAttribute("app_ver") == NULL)
			return -1;
		if (reader.getAttributeNum() != 1)
			return -1;
		CParamSfo::ParseVersion(reader.getAttribute("app_ver"), true, &failed);
		if (failed)
			return -1;
		if (reader.readNext(&token) != 0 || token != CXmlReader::TOKEN_CDATA)
			return -1;
		if (!reader.readEnd())
			return -1;
		if (!reader.readTag(&token))
			return -1;
	} while (token == CXmlReader::TOKEN_START &&
		 sce_paf_strcmp(reader.getName(), "changes") == 0);
	if (token != CXmlReader::TOKEN_END)
		return -1;
	if (reader.readNext(&token) <= 0)
		return -1;
	return 0;
}

CChangeInfo::CChangeInfo(CStream *stream) : m_isValid(false)
{
	if (stream->open() != 0)
		return;
	m_isValid = ParseChangeInfo(stream) == 0;
	stream->close();
}
