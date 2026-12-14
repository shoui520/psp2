/*
 * The settings UI XML parser (0x81018560..0x81018A10): a setting_list's elements and the root
 * element's attributes, read through SettingsXmlHandler on paf's heap.
 */
#include <stddef.h>
#include <std/new>
#include <std/string.h>
#include <std/stdlib.h>
#include "settings_xml.h"

SettingsXmlParser::SettingsXmlParser()
{
}

SettingsXmlParser::~SettingsXmlParser()
{
}

int SettingsXmlParser::parse(paf::common::SharedPtr<paf::File> file, ElementList *elements)
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL) {
		int ret = handler->setElementList(elements);

		if (ret != SCE_OK)
			return ret;
	}
	return XmlParser::parse(file);
}

int SettingsXmlParser::parse(paf::common::SharedPtr<paf::File> file, const char *listId,
			     ElementList *elements)
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL) {
		int ret = handler->setListId(listId);

		if (ret != SCE_OK)
			return ret;
	}
	return parse(file, elements);
}

int SettingsXmlParser::getSettingsType()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler == NULL)
		return SETTINGS_XML_TYPE_UNKNOWN;

	paf::string rootName = handler->getRootName();
	int type;

	if (rootName.compare(paf::string("system_settings")) == 0)
		type = SETTINGS_XML_TYPE_SYSTEM;
	else if (rootName.compare(paf::string("application_settings")) == 0)
		type = SETTINGS_XML_TYPE_APPLICATION;
	else
		type = SETTINGS_XML_TYPE_UNKNOWN;
	return type;
}

paf::string SettingsXmlParser::getPlugin()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL)
		return handler->getPlugin();
	return paf::string("");
}

paf::string SettingsXmlParser::getBgColor()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL)
		return handler->getBgColor();
	return paf::string("");
}

paf::string SettingsXmlParser::getBgTexture()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL)
		return handler->getBgTexture();
	return paf::string("");
}

paf::string SettingsXmlParser::getHeaderFooterTextColor()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL)
		return handler->getHeaderFooterTextColor();
	return paf::string("");
}

paf::string SettingsXmlParser::getTitleTextColor()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL)
		return handler->getTitleTextColor();
	return paf::string("");
}

paf::string SettingsXmlParser::getValueTextColor()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL)
		return handler->getValueTextColor();
	return paf::string("");
}

#ifdef SYSTEM_SETTINGS_CORE
paf::string SettingsXmlParser::getBackButtonColor()
{
	SettingsXmlHandler *handler = (SettingsXmlHandler *)getHandler();

	if (handler != NULL)
		return handler->getBackButtonColor();
	return paf::string("");
}
#endif

bXCe::Sax::Parser *SettingsXmlParser::createSaxParser()
{
	return new bXCe::Sax::Parser();
}

void SettingsXmlParser::destroySaxParser(bXCe::Sax::Parser *parser)
{
	delete parser;
}

XmlHandler *SettingsXmlParser::createHandler()
{
	return new SettingsXmlHandler();
}

void SettingsXmlParser::destroyHandler(XmlHandler *handler)
{
	delete handler;
}

void *SettingsXmlParser::allocate(SceSize size)
{
	return sce_paf_malloc(size);
}

void SettingsXmlParser::deallocate(void *ptr)
{
	sce_paf_free(ptr);
}
