/*
 * The settings XML's SAX handler base (0x81018526..0x81018560): the result of the event that
 * failed.
 */
#include <stddef.h>
#include "app_settings_internal.h"

XmlHandler::XmlHandler()
{
	m_result = SCE_OK;
}

XmlHandler::~XmlHandler()
{
}

int XmlHandler::initialize()
{
	return SCE_OK;
}

int XmlHandler::terminate()
{
	return SCE_OK;
}

void XmlHandler::setResult(int result)
{
	m_result = result;
}

void XmlHandler::clearResult()
{
	m_result = SCE_OK;
}

int XmlHandler::getResult()
{
	return m_result;
}
