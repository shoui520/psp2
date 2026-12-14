/*
 * The settings XML parser (0x8100176A..0x8100195C): a file read through bXCe's SAX parser into
 * the handler its subclass makes.
 */
#include <stddef.h>
#include <kernel/iofilemgr.h>
#include "app_settings_internal.h"

/* bXCe's parser asks for more input */
#define BXCE_RESULT_NEED_MORE_INPUT	8720385		/* 0x00851001 */
/* a handler event returned an error: the handler holds it */
#define BXCE_RESULT_HANDLER_ERROR	-2138763007	/* 0x80851101 */

/* the file is read in pieces of at most this */
#define XML_PARSER_READ_SIZE		0x4000

XmlParser::XmlParser()
{
	m_saxParser = NULL;
	m_handler = NULL;
	m_state = 0;
}

XmlParser::~XmlParser()
{
}

/* the SAX parser and the handler made and joined */
int XmlParser::initialize()
{
	int ret;

	if (m_state != 0)
		return SCE_APP_SETTINGS_ERROR_XML_ALREADY_INITIALIZED;

	m_saxParser = createSaxParser();
	ret = SCE_APP_SETTINGS_ERROR_NO_MEMORY;
	if (m_saxParser != NULL)
		ret = m_saxParser->initialize(NULL);
	if (ret != SCE_OK)
		return ret;

	m_handler = createHandler();
	ret = SCE_APP_SETTINGS_ERROR_NO_MEMORY;
	if (m_handler != NULL)
		ret = m_handler->initialize();
	if (ret == SCE_OK) {
		m_saxParser->setDocumentHandler(m_handler);
		m_state = 1;
	}
	return ret;
}

int XmlParser::terminate()
{
	if (m_state != 1)
		return SCE_APP_SETTINGS_ERROR_XML_NOT_INITIALIZED;

	m_state = 0;
	if (m_handler != NULL) {
		m_handler->terminate();
		destroyHandler(m_handler);
		m_handler = NULL;
	}
	if (m_saxParser != NULL) {
		m_saxParser->terminate();
		destroySaxParser(m_saxParser);
		m_saxParser = NULL;
	}
	return SCE_OK;
}

XmlHandler *XmlParser::getHandler()
{
	return m_handler;
}

/* the open file read from its start, piece by piece, through the SAX parser */
int XmlParser::parse(paf::common::SharedPtr<paf::File> file)
{
	int ret;

	if (m_state != 1)
		return SCE_APP_SETTINGS_ERROR_XML_NOT_INITIALIZED;
	if (file.get() == NULL)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	if (!file->IsOpened())
		return SCE_APP_SETTINGS_ERROR_XML_NOT_OPEN;

	int fileSize = (int)file->GetFileSize();
	int size = XML_PARSER_READ_SIZE;
	if (fileSize < XML_PARSER_READ_SIZE)
		size = fileSize;
	char *buf = (char *)allocate(size);
	file->Seek(0, SCE_SEEK_SET);
	do {
		ret = file->Read(buf, size);
		if (ret < 0)
			break;
		ret = m_saxParser->parse(buf, ret, file->IsEof());
		if (ret != SCE_OK && ret != BXCE_RESULT_NEED_MORE_INPUT) {
			if (ret == BXCE_RESULT_HANDLER_ERROR)
				ret = m_handler->getResult();
			break;
		}
	} while (file->IsEof() != true);
	deallocate(buf);
	return ret;
}
