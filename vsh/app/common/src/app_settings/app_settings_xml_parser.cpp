/*
 * The application settings' XML parser (0x81001588..0x8100176A): each element's key and default
 * value passed to a callback, on the application's memory.
 */
#include <stddef.h>
#include <std/new>
#include "app_settings_internal.h"

AppSettingsXmlParser::AppSettingsXmlParser()
{
}

AppSettingsXmlParser::~AppSettingsXmlParser()
{
}

int AppSettingsXmlParser::parse(paf::common::SharedPtr<paf::File> file,
				XmlDefaultValueCallback callback, void *arg)
{
	if (callback == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	AppSettingsXmlHandler *handler = (AppSettingsXmlHandler *)getHandler();
	if (handler != NULL)
		handler->setCallback(callback, arg);
	return XmlParser::parse(file);
}

bXCe::Sax::Parser *AppSettingsXmlParser::createSaxParser()
{
	return new (allocate(sizeof(bXCe::Sax::Parser))) bXCe::Sax::Parser();
}

void AppSettingsXmlParser::destroySaxParser(bXCe::Sax::Parser *parser)
{
	if (parser != NULL) {
		parser->~Parser();
		deallocate(parser);
	}
}

XmlHandler *AppSettingsXmlParser::createHandler()
{
	return new (allocate(sizeof(AppSettingsXmlHandler))) AppSettingsXmlHandler();
}

void AppSettingsXmlParser::destroyHandler(XmlHandler *handler)
{
	if (handler != NULL) {
		handler->~XmlHandler();
		deallocate(handler);
	}
}

void *AppSettingsXmlParser::allocate(SceSize size)
{
	return AppSettingsAlloc(size);
}

void AppSettingsXmlParser::deallocate(void *ptr)
{
	if (ptr != NULL)
		AppSettingsFree(ptr);
}
