/*
 * Sony CalendarCore CalDavMultiStatusSaxHandler (0x810706a4..0x81072228).
 */
#include <std/list>
#include <std/stdio.h>
#include <std/string.h>
#include <common/string_util.h>

#include "calendar_collection_google_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_ical_limits.h"

/* 0x810706a4 */
int CalDavMultiStatusSaxHandler::startDocument(void * /*userData*/)
{
	m_curPath = "/";
	m_overflowFlag = 0;
	return 0;
}

/* 0x810706cc */
int32_t CalDavMultiStatusSaxHandler::IdentifyTagField(const paf::string &tagName)
{
	if (tagName[0] == 'g' && sce_paf_strcmp(tagName.c_str(), "getetag") == 0)
		return 4;
	if (tagName[0] == 'h' && sce_paf_strcmp(tagName.c_str(), "href") == 0)
		return 2;
	if (tagName[0] == 'g' && sce_paf_strcmp(tagName.c_str(), "getctag") == 0)
		return 3;
	if (tagName[0] == 'c' && sce_paf_strcmp(tagName.c_str(), "calendar-data") == 0)
		return 5;
	if (tagName[0] == 'd' && sce_paf_strcmp(tagName.c_str(), "displayname") == 0)
		return 6;
	if (tagName[0] == 'c' && sce_paf_strcmp(tagName.c_str(), "calendar-color") == 0)
		return 7;
	if (tagName[0] == 'c' && sce_paf_strcmp(tagName.c_str(), "calendar-description") == 0)
		return 8;
	return 1;
}

/* 0x810707be */
paf::string CalDavMultiStatusSaxHandler::StripXmlNamespace(const paf::string &rawName)
{
	paf::list<paf::string> parts;

	paf::common::string_util::tokenize(parts, rawName, 0, ':');
	paf::list<paf::string>::iterator it = parts.begin();
	paf::string localName("");

	if (parts.size() > 1) {
		++it;
		localName = *it;
	}
	return localName;
}

/* 0x8107088a */
int CalDavMultiStatusSaxHandler::startElement(void * /*userData*/, const char *name, int length,
					      const bXCe::AttributeList * /*attrList*/)
{
	if (m_curPath.size() + (size_t)length > 0x100u)
		return 0;

	paf::string localTag = StripXmlNamespace(paf::string(name, (size_t)length));

	m_curPath.append(localTag);
	m_curPath += "/";
	m_curField = 1;

	if (localTag[0] == 'r' && sce_paf_strcmp(localTag.c_str(), "response") == 0) {
		m_curResource.etag.clear();
		m_curResource.href.clear();
		m_curCalendarData.clear();
	}

	for (paf::vector<const char *>::iterator it = m_targetPaths.begin();
	     it != m_targetPaths.end(); ++it) {
		if ((*it)[0] == m_curPath[0] &&
		    sce_paf_strcmp(*it, m_curPath.c_str()) == 0) {
			m_curField = IdentifyTagField(localTag);
			m_curText.clear();
			break;
		}
	}
	return 0;
}

/* 0x81070a8a */
int CalDavMultiStatusSaxHandler::characters(void * /*userData*/, const char *ch, int length)
{
	if (m_curField == 0 || m_curField == 1)
		return 0;
	if (m_curText.size() + (size_t)length > 0x100000u) {
		m_overflowFlag = 1;
		return 0;
	}
	m_curText.append(ch, (size_t)length);
	return 0;
}

/* 0x81070b16 */
int CalDavMultiStatusSaxHandler::charactersWithOffset(void * /*userData*/, const char * /*ch*/,
						      int /*length*/, int /*offset*/)
{
	return 0;
}

/* 0x81070b1a */
bool CalDavMultiStatusSaxHandler::ParseCurrentIcsData()
{
	if (m_curField != 5 || m_mode != 0)
		return false;

	paf::list<paf::string> parts;

	paf::common::string_util::tokenize(parts, m_curResource.href, 0, '/');
	paf::string fileName;

	if (parts.size() <= 1) {
		sce_paf_printf_dummy();
		return false;
	}

	fileName = parts.back();
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > parsedEvents;

	m_icsParser->ParseString(m_curCalendarData.c_str(), parsedEvents);
	for (size_t i = 0; i < parsedEvents.size(); ++i) {
		IcsParsedEvent ev(parsedEvents[i]);

		ev.resourceName = m_curResource.etag;
		ev.etag = fileName;
		m_events.push_back(ev);
	}
	return true;
}

/* 0x81070d20 */
bool CalDavMultiStatusSaxHandler::CommitFieldText()
{
	if (m_curText.empty())
		return false;

	switch (m_curField) {
	case 2:
		m_curResource.href = m_curText;
		m_curCollection.href = m_curText;
		return true;
	case 3:
		m_ctag = m_curText;
		m_curCollection.ctag = m_curText;
		return true;
	case 4:
		if (m_curText.size() > 2)
			m_curResource.etag = m_curText.substr(1, m_curText.size() - 2);
		return true;
	case 5:
		m_curCalendarData = m_curText;
		return ParseCurrentIcsData();
	case 6:
		m_curCollection.displayName = m_curText;
		return true;
	case 7:
		if (m_curText.size() > 1)
			m_curCollection.color = m_curText.substr(1, (size_t)-1);
		return true;
	case 8:
		m_curCollection.description = m_curText;
		return true;
	default:
		return false;
	}
}

/* 0x81070e3a */
int CalDavMultiStatusSaxHandler::endElement(void * /*userData*/, const char *name, int length)
{
	paf::string localTag = StripXmlNamespace(paf::string(name, (size_t)length));

	if (m_curPath.rfind(localTag.c_str(), (size_t)-1, localTag.size()) == (size_t)-1)
		sce_paf_printf_dummy();

	if (m_curPath.size() >= localTag.size() + 1)
		m_curPath = m_curPath.substr(0, m_curPath.size() - localTag.size() - 1);

	CommitFieldText();
	m_curText.clear();

	if (localTag[0] == 'r' && sce_paf_strcmp(localTag.c_str(), "response") == 0) {
		if (!m_curCollection.displayName.empty() &&
		    !m_curCollection.href.empty() &&
		    !m_curCollection.ctag.empty()) {
			m_collections.push_back(m_curCollection);
		}
		m_curCollection.displayName = "";
		m_curCollection.color = "";
		m_curCollection.href = "";
		m_curCollection.description = "";
		m_curCollection.ctag = "";

		if (!m_curResource.etag.empty() && !m_curResource.href.empty())
			m_resources.push_back(m_curResource);
		m_curResource.etag.clear();
		m_curResource.href.clear();
	}

	m_curField = 1;
	return 0;
}

/* 0x81071050 */
int CalDavMultiStatusSaxHandler::endDocument(void * /*userData*/)
{
	return 0;
}

/* 0x81071054 */
int CalDavMultiStatusSaxHandler::skippedText(void * /*userData*/, int /*tokenType*/,
					     const char * /*text*/, int /*length*/)
{
	return 0;
}

/* 0x81071058 */
int CalDavMultiStatusSaxHandler::entityData(void * /*userData*/, int /*entityType*/,
					    const char * /*name*/, int /*length*/)
{
	return 0;
}

/* 0x8107105c */
void CalDavMultiStatusSaxHandler::fatalError(void * /*userData*/, int /*errCode*/)
{
}

/* 0x81071060 */
CalDavMultiStatusSaxHandler::CalDavMultiStatusSaxHandler(
	const paf::vector<const char *> &targetPaths,
	void * /*paramA*/, void * /*paramB*/, void * /*paramC*/,
	int32_t /*paramD*/, int32_t parseMode)
	: m_mode(parseMode)
	, m_events()
	, m_resources()
	, m_collections()
	, m_ctag()
	, m_curResource()
	, m_curCollection()
	, m_curCalendarData()
	, m_curText()
	, m_icsParser(NULL)
	, m_targetPaths(targetPaths)
	, m_curPath()
	, m_curField(0)
	, m_overflowFlag(0)
{
	m_curResource.etag.clear();
	m_curResource.href.clear();
	m_curPath.clear();
	m_curText.clear();
	m_curField = 0;
	m_icsParser = new CalendarIcsParser(NULL);
	m_overflowFlag = 0;
}

/* 0x8107129a / 0x8107148a */
CalDavMultiStatusSaxHandler::~CalDavMultiStatusSaxHandler()
{
	if (m_icsParser != NULL) {
		delete m_icsParser;
		m_icsParser = NULL;
	}
}
