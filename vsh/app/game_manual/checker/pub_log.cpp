#include "pub_log.h"

CLog::CLog() : m_messages(NULL), m_hasError(false), m_hasWarning(false), m_aborted(false)
{
}

CLog::~CLog()
{
	CLogMessage *message;

	while ((message = pop()) != NULL)
		delete message;
}

uint32_t CLog::put(CLogMessage *message)
{
	Node *node = new Node;

	node->m_message = message;
	node->m_next = NULL;

	uint32_t code = message->m_code;
	uint32_t level = PUB_LEVEL(code);
	if (level == PUB_LEVEL_ERROR || level == PUB_LEVEL_FATAL)
		m_hasError = true;
	else if (level == PUB_LEVEL_WARNING || level == PUB_LEVEL_ERROR || level == PUB_LEVEL_FATAL)
		m_hasWarning = true;
	if (code == PUB_WARNING_ABORTED)
		m_aborted = true;

	if (m_messages == NULL) {
		m_messages = node;
	} else {
		Node *last = m_messages;

		while (last->m_next != NULL)
			last = last->m_next;
		last->m_next = node;
	}
	return code;
}

uint32_t CLog::put(uint32_t code, int first, int second)
{
	return put(new CLogMessage(code, first, second));
}

uint32_t CLog::put(uint32_t code, int first, const char *second)
{
	return put(new CLogMessage(code, first, second));
}

uint32_t CLog::put(uint32_t code, const char *first, int second, int third)
{
	return put(new CLogMessage(code, first, second, third));
}

uint32_t CLog::put(uint32_t code, const char *first, const char *second, int third)
{
	return put(new CLogMessage(code, first, second, third));
}

uint32_t CLog::put(uint32_t code, const char *first, const char *second, const char *third)
{
	return put(new CLogMessage(code, first, second, third));
}
