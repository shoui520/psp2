/*
 * The application settings' SAX handler (0x810183C4..0x81018526): each element's key and
 * default_value passed to its callback; the system settings' own XML is refused.
 */
#include <stddef.h>
#include <std/string.h>
#include "app_settings_internal.h"

AppSettingsXmlHandler::AppSettingsXmlHandler()
{
	m_callback = NULL;
	m_arg = NULL;
}

AppSettingsXmlHandler::~AppSettingsXmlHandler()
{
}

int AppSettingsXmlHandler::startDocument(void *userData)
{
	clearResult();
	return SCE_OK;
}

int AppSettingsXmlHandler::startElement(void *userData, const char *name, int length,
					const bXCe::AttributeList *attrList)
{
	const char *key = NULL;
	int keyLength = 0;
	const char *defaultValue = NULL;
	int ret = SCE_OK;

	if (sce_paf_strcmp("system_settings", name) == 0) {
		setResult(SCE_APP_SETTINGS_ERROR_XML_SYSTEM_SETTINGS);
		return -1;
	}

	int count = attrList->getLength();
	if (count > 0) {
		for (int i = 0; i < count; i++) {
			const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute(i);

			if (sce_paf_strcmp("key", attr->getName()) == 0) {
				key = attr->getValue();
				keyLength = attr->getValueLength();
			} else if (sce_paf_strcmp("default_value", attr->getName()) == 0) {
				defaultValue = attr->getValue();
			}
		}
		if (key != NULL && keyLength > 0 && defaultValue != NULL && m_callback != NULL) {
			ret = m_callback(key, defaultValue, m_arg);
			if (ret != SCE_OK)
				setResult(ret);
		}
	}
	return ret;
}

int AppSettingsXmlHandler::endElement(void *userData, const char *name, int length)
{
	return SCE_OK;
}

int AppSettingsXmlHandler::endDocument(void *userData)
{
	m_arg = NULL;
	m_callback = NULL;
	return SCE_OK;
}

void AppSettingsXmlHandler::setCallback(XmlDefaultValueCallback callback, void *arg)
{
	m_callback = callback;
	m_arg = arg;
}
