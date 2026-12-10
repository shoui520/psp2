/*
 * Sony CalendarCore NSX recommended calendar SAX XML document handler
 * (0x810c908c..0x810ca29a).
 */
#include <std/map>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/string_util.h>

#include "calendar_nsx_types.h"
#include "cal_core_const.h"

NsxCatalogSaxHandler::NsxCatalogSaxHandler(const paf::vector<const char *> &targetPaths)
	: m_curCountry(NULL)
{
	m_targetPaths = targetPaths;
	m_curPath.clear();
	m_curText.clear();
	m_state = 0;
}

int NsxCatalogSaxHandler::startDocument(void *userData)
{
	(void)userData;
	if (m_curCountry == NULL)
		m_curCountry = new NsxCountryRule();
	m_curPath = "/";
	return 0;
}

void NsxCatalogSaxHandler::ParseAnnoAttr(const paf::string &anno, NsxCatalogEntry &entry)
{
	paf::map<paf::string, paf::string> kv;
	paf::common::string_util::mapping(kv, anno, 0, '&', '=');
	if (kv.size() != 0) {
		paf::string minVer = kv[kCalMinSupportedVer];
		if (!minVer.empty()) {
			entry.m_minSupportedVer = minVer;
			paf::string bg = kv[kCalBackgroundKey];
			if (bg.size() == 9)
				entry.m_bgColor = bg.substr(1, (size_t)-1);
		} else {
			int colorIdx = sce_paf_atoi(anno.c_str());
			if (colorIdx > 0 && colorIdx < 18)
				entry.m_colorIndex = colorIdx;
		}
	}
}

int NsxCatalogSaxHandler::startElement(void *userData, const char *name, int length,
				       const bXCe::AttributeList *attrList)
{
	(void)userData;
	paf::string tagName;
	tagName.assign(name, (size_t)length);
	m_curPath.append(tagName);
	m_curPath += "/";
	m_state = 1;

	if (tagName == paf::string("mtrl"))
		m_curEntry.Clear();

	for (paf::vector<const char *>::iterator it = m_targetPaths.begin();
	     it != m_targetPaths.end(); ++it) {
		if ((*it)[0] == m_curPath[0] &&
		    sce_paf_strcmp(*it, m_curPath.c_str()) == 0) {
			if (tagName == paf::string("mtrl")) {
				m_state = 2;
				int count = attrList->getLength();
				for (int i = 0; i < count; ++i) {
					const bXCe::Attr *attr =
						(const bXCe::Attr *)attrList->getAttribute(i);
					const char *attrName = attr->getName();
					const char *attrVal = attr->getValue();
					if (sce_paf_strcmp(attrName, "anno") == 0) {
						paf::string val(attrVal);
						ParseAnnoAttr(val, m_curEntry);
					} else if (sce_paf_strcmp(attrName, "id") == 0) {
						m_curEntry.m_id = sce_paf_atoi(attrVal);
					} else if (sce_paf_strcmp(attrName, "from") == 0) {
						m_curEntry.m_fromDate = paf::string(attrVal);
					} else if (sce_paf_strcmp(attrName, "until") == 0) {
						m_curEntry.m_untilDate = paf::string(attrVal);
					} else if (sce_paf_strcmp(attrName, "lastm") == 0) {
						m_curEntry.m_lastModified = paf::string(attrVal);
					}
				}
			} else if (tagName == paf::string("name")) {
				m_state = 3;
			} else if (tagName == paf::string("owner")) {
				m_state = 4;
			} else if (tagName == paf::string("desc")) {
				m_state = 5;
			} else if (tagName == paf::string("url")) {
				m_state = 6;
			} else if (tagName == paf::string("target")) {
				m_state = 7;
			} else if (tagName == paf::string("cntry")) {
				m_state = 8;
				m_curCountry->Clear();
				int count = attrList->getLength();
				for (int i = 0; i < count; ++i) {
					const bXCe::Attr *attr =
						(const bXCe::Attr *)attrList->getAttribute(i);
					const char *attrName = attr->getName();
					const char *attrVal = attr->getValue();
					if (sce_paf_strcmp(attrName, "uagelmt") == 0) {
						m_curCountry->m_upperAgeLimit =
							sce_paf_atoi(attrVal);
					} else if (sce_paf_strcmp(attrName, "agelmt") == 0) {
						m_curCountry->m_lowerAgeLimit =
							sce_paf_atoi(attrVal);
					}
				}
			} else if (tagName == paf::string("lang")) {
				m_state = 9;
			}
			break;
		}
	}
	return 0;
}

int NsxCatalogSaxHandler::characters(void *userData, const char *ch, int length)
{
	(void)userData;
	if (m_state != 0 && m_state != 1)
		m_curText.append(ch, (size_t)length);
	return 0;
}

int NsxCatalogSaxHandler::charactersWithOffset(void *userData, const char *ch, int length,
					       int offset)
{
	(void)userData;
	(void)ch;
	(void)length;
	(void)offset;
	return 0;
}

bool NsxCatalogSaxHandler::CommitElementText()
{
	if (m_curText.empty())
		return false;

	switch (m_state) {
	case 3:
		m_curEntry.m_name = m_curText;
		return true;
	case 4:
		m_curEntry.m_owner = m_curText;
		return true;
	case 5:
		m_curEntry.m_desc = m_curText;
		return true;
	case 6:
		m_curEntry.m_url = m_curText;
		return true;
	case 7: {
		char ext[5] = ".ics";
		size_t extLen = sce_paf_strlen(ext);
		size_t pos = m_curText.size() - extLen;
		paf::string tail = m_curText.substr(pos, sce_paf_strlen(ext));
		if (sce_paf_strcmp(tail.c_str(), ext) == 0)
			m_curEntry.m_icsTarget = m_curText;
		else
			m_curEntry.m_iconTarget = m_curText;
		return true;
	}
	case 8:
		if (m_curCountry != NULL) {
			m_curCountry->m_country = m_curText;
			m_curEntry.m_countries.push_back(*m_curCountry);
		}
		return true;
	case 9:
		m_curEntry.m_langs.push_back(m_curText);
		return true;
	default:
		return false;
	}
}

int NsxCatalogSaxHandler::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	paf::string tagName;
	tagName.assign(name, (size_t)length);
	if (m_curPath.rfind(tagName.c_str(), (size_t)-1, tagName.size()) == (size_t)-1)
		sce_paf_printf_dummy();

	m_curPath = m_curPath.substr(0, m_curPath.size() - tagName.size() - 1);
	CommitElementText();
	m_curText.clear();

	if (tagName[0] == 'm' && sce_paf_strcmp(tagName.c_str(), "mtrl") == 0) {
		m_entries.push_back(m_curEntry);
		m_curEntry.Clear();
		if (m_curCountry != NULL)
			m_curCountry->Clear();
	}
	m_state = 1;
	return 0;
}

int NsxCatalogSaxHandler::endDocument(void *userData)
{
	(void)userData;
	if (m_curCountry != NULL) {
		delete m_curCountry;
		m_curCountry = NULL;
	}
	return 0;
}

int NsxCatalogSaxHandler::skippedText(void *userData, int tokenType, const char *text, int length)
{
	(void)userData;
	(void)tokenType;
	(void)text;
	(void)length;
	return 0;
}

int NsxCatalogSaxHandler::entityData(void *userData, int entityType, const char *name, int length)
{
	(void)userData;
	(void)entityType;
	(void)name;
	(void)length;
	return 0;
}

void NsxCatalogSaxHandler::fatalError(void *userData, int errCode)
{
	(void)userData;
	(void)errCode;
}
