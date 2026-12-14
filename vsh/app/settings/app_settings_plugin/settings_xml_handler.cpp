/*
 * The settings UI XML's SAX handler (0x81023B68..0x81024730): the elements of one setting_list
 * made and nested, the root element's attributes kept.
 */
#include <stddef.h>
#include <std/string.h>
#include "settings_xml.h"

SettingsXmlHandler::SettingsXmlHandler()
	: m_factory(NULL), m_elements(NULL), m_state(SETTINGS_XML_STATE_SEARCH), m_depth(0),
	  m_listDepth(0), m_nestedListDepth(0)
{
}

SettingsXmlHandler::~SettingsXmlHandler()
{
	delete m_factory;
}

int SettingsXmlHandler::startDocument(void *userData)
{
	clearResult();
	m_rootName.clear();
	m_plugin.clear();
	m_bgColor.clear();
	m_bgTexture.clear();
	m_headerFooterTextColor.clear();
	m_titleTextColor.clear();
	m_valueTextColor.clear();
	m_backButtonColor.clear();
	m_state = SETTINGS_XML_STATE_SEARCH;
	m_depth = 0;
	m_listDepth = 0;
	m_nestedListDepth = 0;
	return SCE_OK;
}

int SettingsXmlHandler::startItem(void *userData, const char *name, int length,
				  const bXCe::AttributeList *attrList)
{
	int count, i, ret;

	if (m_state != SETTINGS_XML_STATE_LIST) {
		/* outside the list only the ids are taken, so that they stay unique */
		count = attrList->getLength();
		for (i = 0; i < count; i++) {
			const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute(i);

			if (sce_paf_strcmp("id", attr->getName()) == 0) {
				if (ElementSchema::registerId(attr->getValue()) != SCE_OK) {
					setResult(SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS);
					return -1;
				}
				break;
			}
		}
		return SCE_OK;
	}

	if (m_factory == NULL) {
		setResult(SCE_APP_SETTINGS_ERROR_XML_BAD_STATE);
		return -1;
	}
	Element *element = m_factory->create(name);

	if (element == NULL) {
		setResult(SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS);
		return -1;
	}
	count = attrList->getLength();
	for (i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute(i);

		ret = SceAppSettings_5FD4997E(element, attr->getName(), attr->getValue());
		if (ret != SCE_OK) {
			delete element;
			setResult(ret);
			return -1;
		}
	}
	m_openElements.push_back(element);
	return SCE_OK;
}

int SettingsXmlHandler::endItem()
{
	if (m_state != SETTINGS_XML_STATE_LIST)
		return SCE_OK;
	if (m_openElements.size() == 0) {
		setResult(SCE_APP_SETTINGS_ERROR_XML_BAD_STATE);
		return -1;
	}
	if (m_openElements.back()->validate() != SCE_OK) {
		setResult(SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS);
		return -1;
	}

	if (m_depth == m_listDepth) {
		m_elements->push_back(m_openElements.back());
		m_openElements.pop_back();
	} else {
		Element *element = m_openElements.back();

		m_openElements.pop_back();
		if (m_openElements.size() == 0) {
			setResult(SCE_APP_SETTINGS_ERROR_XML_BAD_STATE);
			return -1;
		}
		m_openElements.back()->addChild(element);
	}
	return SCE_OK;
}

int SettingsXmlHandler::startSettingList(void *userData, const char *name, int length,
					 const bXCe::AttributeList *attrList)
{
	int ret;

	if (m_depth == 1) {
		setResult(SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS);
		return -1;
	}

	if (m_state != SETTINGS_XML_STATE_SEARCH) {
		if (m_state == SETTINGS_XML_STATE_LIST) {
			ret = startItem(userData, name, length, attrList);
			if (ret != SCE_OK)
				return ret;
			m_state = SETTINGS_XML_STATE_NESTED_LIST;
			m_nestedListDepth = m_depth;
		} else {
			ret = startItem(userData, name, length, attrList);
			if (ret != SCE_OK)
				return ret;
		}
		return SCE_OK;
	}

	if (m_listId.length() != 0) {
		paf::string id;
		int count = attrList->getLength();

		for (int i = 0; i < count; i++) {
			const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute(i);

			if (sce_paf_strcmp("id", attr->getName()) == 0) {
				id.assign(attr->getValue());
				break;
			}
		}
		if (sce_paf_strcmp(m_listId.c_str(), id.c_str()) != 0)
			return SCE_OK;
	}

	/* the setting_list itself is the first element of the list */
	m_state = SETTINGS_XML_STATE_LIST;
	startItem(userData, name, length, attrList);
	m_listDepth = m_depth;
	ret = endItem();
	if (ret != SCE_OK)
		return ret;
	m_listDepth = m_depth + 1;
	return SCE_OK;
}

int SettingsXmlHandler::startApplicationSettings(void *userData, const char *name, int length,
						 const bXCe::AttributeList *attrList)
{
	m_rootName.assign(name);

	int count = attrList->getLength();

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute(i);

		if (sce_paf_strcmp("bg_color", attr->getName()) == 0)
			m_bgColor.assign(attr->getValue());
		else if (sce_paf_strcmp("bg_texture", attr->getName()) == 0)
			m_bgTexture.assign(attr->getValue());
		else if (sce_paf_strcmp("header_footer_text_color", attr->getName()) == 0)
			m_headerFooterTextColor.assign(attr->getValue());
		else if (sce_paf_strcmp("title_text_color", attr->getName()) == 0)
			m_titleTextColor.assign(attr->getValue());
		else if (sce_paf_strcmp("value_text_color", attr->getName()) == 0)
			m_valueTextColor.assign(attr->getValue());
		else if (sce_paf_strcmp("back_button_color", attr->getName()) == 0)
			m_backButtonColor.assign(attr->getValue());
	}
	return SCE_OK;
}

int SettingsXmlHandler::startSystemSettings(void *userData, const char *name, int length,
					    const bXCe::AttributeList *attrList)
{
	m_rootName.assign(name);

	int count = attrList->getLength();

	for (int i = 0; i < count; i++) {
		const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute(i);

		if (sce_paf_strcmp("plugin", attr->getName()) == 0)
			m_plugin.assign(attr->getValue());
		else if (sce_paf_strcmp("back_button_color", attr->getName()) == 0)
			m_backButtonColor.assign(attr->getValue());
	}
	if (m_plugin.length() != 0)
		return SCE_OK;
	setResult(SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS);
	return -1;
}

int SettingsXmlHandler::startElement(void *userData, const char *name, int length,
				     const bXCe::AttributeList *attrList)
{
	m_depth++;
	if (sce_paf_strcmp("system_settings", name) == 0)
		return startSystemSettings(userData, name, length, attrList);
	if (sce_paf_strcmp("application_settings", name) == 0)
		return startApplicationSettings(userData, name, length, attrList);
	if (sce_paf_strcmp("setting_list", name) == 0)
		return startSettingList(userData, name, length, attrList);
	return startItem(userData, name, length, attrList);
}

int SettingsXmlHandler::endElement(void *userData, const char *name, int length)
{
	int ret = SCE_OK;

	if (sce_paf_strcmp("system_settings", name) != 0) {
		if (sce_paf_strcmp("setting_list", name) != 0) {
			ret = endItem();
		} else if (m_state == SETTINGS_XML_STATE_LIST) {
			/* the list holds the setting_list and at least one element */
			m_state = SETTINGS_XML_STATE_DONE;
			if (m_elements->size() < 2) {
				setResult(SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS);
				ret = -1;
			}
		} else if (m_state == SETTINGS_XML_STATE_NESTED_LIST && m_depth == m_nestedListDepth) {
			m_state = SETTINGS_XML_STATE_LIST;
			ret = endItem();
		}
	}
	m_depth--;
	return ret;
}

int SettingsXmlHandler::endDocument(void *userData)
{
	m_elements = NULL;
	m_listId.clear();
	if (m_openElements.size() == 0)
		return SCE_OK;
	setResult(SCE_APP_SETTINGS_ERROR_XML_BAD_STATE);
	return -1;
}

void SettingsXmlHandler::fatalError(void *userData, int errCode)
{
	ElementList::iterator it;

	for (it = m_openElements.begin(); it != m_openElements.end(); ++it)
		delete *it;
	m_openElements.clear();
	for (it = m_elements->begin(); it != m_elements->end(); ++it)
		delete *it;
	m_elements->clear();
	m_elements = NULL;
	m_listId.clear();
}

int SettingsXmlHandler::initialize()
{
	if (m_factory != NULL)
		return SCE_OK;
	m_factory = new ElementFactory();
	if (m_factory == NULL)
		return SCE_APP_SETTINGS_ERROR_NO_MEMORY;
	return SCE_OK;
}

int SettingsXmlHandler::terminate()
{
	if (m_factory != NULL) {
		delete m_factory;
		m_factory = NULL;
	}
	return SCE_OK;
}

int SettingsXmlHandler::setListId(const char *id)
{
	if (id != NULL)
		m_listId.assign(id, sce_paf_strlen(id));
	else
		m_listId.clear();
	return SCE_OK;
}

int SettingsXmlHandler::setElementList(ElementList *elements)
{
	if (elements == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	m_elements = elements;
	ElementSchema::clearIds();
	return SCE_OK;
}

paf::string SettingsXmlHandler::getRootName()
{
	return m_rootName;
}

paf::string SettingsXmlHandler::getPlugin()
{
	return m_plugin;
}

paf::string SettingsXmlHandler::getBgColor()
{
	return m_bgColor;
}

paf::string SettingsXmlHandler::getBgTexture()
{
	return m_bgTexture;
}

paf::string SettingsXmlHandler::getHeaderFooterTextColor()
{
	return m_headerFooterTextColor;
}

paf::string SettingsXmlHandler::getTitleTextColor()
{
	return m_titleTextColor;
}

paf::string SettingsXmlHandler::getValueTextColor()
{
	return m_valueTextColor;
}

#ifdef SYSTEM_SETTINGS_CORE
paf::string SettingsXmlHandler::getBackButtonColor()
{
	return m_backButtonColor;
}
#endif
