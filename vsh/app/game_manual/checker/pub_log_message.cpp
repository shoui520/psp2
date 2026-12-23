#include "pub_log.h"

/* the message's arguments may be numbers or strings; every pair of types has its own call */
#define FORMAT_THIRD(first, second)							\
	switch (m_arguments[2].type) {							\
	case ARGUMENT_NONE:								\
		return PubSnprintf(text, size, message->format, first, second,		\
				   m_arguments[2].number);				\
	case ARGUMENT_NUMBER:								\
		return PubSnprintf(text, size, message->format, first, second,		\
				   m_arguments[2].number);				\
	case ARGUMENT_STRING:								\
		return PubSnprintf(text, size, message->format, first, second,		\
				   m_arguments[2].string);				\
	}

#define FORMAT_SECOND(first)								\
	switch (m_arguments[1].type) {							\
	case ARGUMENT_NONE:								\
		FORMAT_THIRD(first, m_arguments[1].number)				\
		break;									\
	case ARGUMENT_NUMBER:								\
		FORMAT_THIRD(first, m_arguments[1].number)				\
		break;									\
	case ARGUMENT_STRING:								\
		FORMAT_THIRD(first, m_arguments[1].string)				\
		break;									\
	}

static inline void SetNone(CLogMessage::Argument *argument)
{
	argument->type = CLogMessage::ARGUMENT_NONE;
	argument->number = 0;
}

static inline void SetNumber(CLogMessage::Argument *argument, int number)
{
	argument->type = CLogMessage::ARGUMENT_NUMBER;
	argument->number = number;
}

static inline void SetString(CLogMessage::Argument *argument, const char *string)
{
	argument->type = CLogMessage::ARGUMENT_STRING;
	argument->string = NULL;
	if (string != NULL)
		argument->string = PubDuplicate(string);
}

CLogMessage::CLogMessage(uint32_t code, int first, int second) : m_code(code)
{
	SetNumber(&m_arguments[0], first);
	SetNumber(&m_arguments[1], second);
	SetNone(&m_arguments[2]);
}

CLogMessage::CLogMessage(uint32_t code, int first, const char *second) : m_code(code)
{
	SetNumber(&m_arguments[0], first);
	SetNone(&m_arguments[2]);
	SetString(&m_arguments[1], second);
}

CLogMessage::CLogMessage(uint32_t code, const char *first, int second, int third) : m_code(code)
{
	SetString(&m_arguments[0], first);
	SetNumber(&m_arguments[1], second);
	SetNumber(&m_arguments[2], third);
}

CLogMessage::CLogMessage(uint32_t code, const char *first, const char *second, int third)
	: m_code(code)
{
	SetString(&m_arguments[0], first);
	SetString(&m_arguments[1], second);
	SetNumber(&m_arguments[2], third);
}

CLogMessage::CLogMessage(uint32_t code, const char *first, const char *second, const char *third)
	: m_code(code)
{
	SetString(&m_arguments[0], first);
	SetString(&m_arguments[1], second);
	SetString(&m_arguments[2], third);
}

CLogMessage::~CLogMessage()
{
	for (int i = 0; i < 3; i++) {
		if (m_arguments[i].type == ARGUMENT_STRING) {
			delete[] m_arguments[i].string;
			m_arguments[i].string = NULL;
		}
	}
}

int CLogMessage::format(char *text, int size)
{
	if (size <= 0)
		return -1;
	text[0] = '\0';

	const PubMessage *message = PubFindMessage(m_code);
	if (message == NULL)
		return -1;

	switch (m_arguments[0].type) {
	case ARGUMENT_NONE:
		FORMAT_SECOND(m_arguments[0].number)
		break;
	case ARGUMENT_NUMBER:
		FORMAT_SECOND(m_arguments[0].number)
		break;
	case ARGUMENT_STRING:
		FORMAT_SECOND(m_arguments[0].string)
		break;
	}
	return -1;
}

int CLogMessage::write(int style, char *text, int size)
{
	if (text == NULL)
		return -1;

	switch (style) {
	case STYLE_PLAIN:
		return format(text, size);

	case STYLE_FILE_CRLF:
	case STYLE_CONSOLE_CRLF:
	case STYLE_FILE:
	case STYLE_CONSOLE: {
		const char *newLine = style == STYLE_FILE || style == STYLE_CONSOLE ? "\n" : "\r\n";
		int newLineLength = PubStrlen(newLine);

		/* a title: between two rules or in brackets */
		if (m_code == PUB_MSG_TITLE &&
		    (style == STYLE_FILE_CRLF || style == STYLE_FILE)) {
			if (m_arguments[0].type != ARGUMENT_STRING)
				return -1;

			int ruleLength = PubStrlen(m_arguments[0].string);
			int lineLength = newLineLength + ruleLength;
			if (size < 3 * lineLength + 1)
				return -1;
			PubMemset(text, '-', ruleLength);
			PubStrncpy(&text[ruleLength], newLine, newLineLength + 1);
			text += ruleLength + newLineLength;

			int length = format(text, size - 2 * lineLength - newLineLength);
			if (length < 0)
				return length;
			text += length;
			PubStrncpy(text, newLine, newLineLength + 1);
			text += newLineLength;
			PubMemset(text, '-', ruleLength);
			PubStrncpy(&text[ruleLength], newLine, newLineLength + 1);
			return lineLength + length + newLineLength + ruleLength + newLineLength;
		}
		if (m_code == PUB_MSG_TITLE &&
		    (style == STYLE_CONSOLE_CRLF || style == STYLE_CONSOLE)) {
			if (m_arguments[0].type != ARGUMENT_STRING)
				return -1;
			if (size < (int)(PubStrlen(m_arguments[0].string) + newLineLength + 3))
				return -1;
			PubStrncpy(text, "[", 2);
			text++;

			int length = format(text, size - newLineLength - 2);
			if (length < 0)
				return length;
			text += length;
			PubStrncpy(text, "]", 2);
			PubStrncpy(text + 1, newLine, newLineLength + 1);
			return length + newLineLength + 2;
		}
		if (m_code == PUB_MSG_TEXT) {
			if (m_arguments[0].type != ARGUMENT_STRING)
				return -1;
			if (size < newLineLength + 1)
				return -1;
			PubStrlen(m_arguments[0].string);

			int length = format(text, size - newLineLength);
			if (length < 0)
				return length;
			PubStrncpy(&text[length], newLine, newLineLength + 1);
			return length + newLineLength;
		}

		const char *level = "[Error]\t";
		if (PUB_LEVEL(m_code) == PUB_LEVEL_DEBUG)
			level = "[Debug]\t";
		else if (PUB_LEVEL(m_code) == PUB_LEVEL_INFO)
			level = "[Info]\t";
		else if (PUB_LEVEL(m_code) == PUB_LEVEL_WARNING)
			level = "[Warn]\t";

		int levelLength = PubStrlen(level);
		if (size < levelLength + newLineLength + 1)
			return -1;
		PubStrncpy(text, level, levelLength + 1);
		text += levelLength;

		int length = format(text, size - levelLength - newLineLength);
		if (length < 0)
			return length;
		PubStrncpy(&text[length], newLine, newLineLength + 1);
		return levelLength + length + newLineLength;
	}

	case STYLE_XML: {
		int length = format(text, size);

		if (length <= 0)
			return length;
		/* what the escapes add must fit as well */
		for (;;) {
			int added = 0;

			for (int i = 0; i < length; i++) {
				if (text[i] == '<')
					added += 3;
				if (text[i] == '>')
					added += 3;
				if (text[i] == '&')
					added += 4;
				if (text[i] == '\n')
					added += 5;
			}
			if (added + length + 1 <= size)
				break;
			length = format(text, size - added);
			if (length <= 0)
				return length;
		}
		for (int i = 0; i < length; i++) {
			if (text[i] == '<') {
				PubMemmove(&text[i + 4], &text[i + 1], length - i);
				PubMemcpy(&text[i], "&lt;", 4);
				length += 3;
				i += 3;
			} else if (text[i] == '>') {
				PubMemmove(&text[i + 4], &text[i + 1], length - i);
				PubMemcpy(&text[i], "&gt;", 4);
				length += 3;
				i += 3;
			} else if (text[i] == '&') {
				PubMemmove(&text[i + 5], &text[i + 1], length - i);
				PubMemcpy(&text[i], "&amp;", 5);
				length += 4;
				i += 4;
			} else if (text[i] == '\n') {
				PubMemmove(&text[i + 6], &text[i + 1], length - i);
				PubMemcpy(&text[i], "&#x0a;", 6);
				length += 5;
				i += 5;
			}
		}
		return length;
	}
	}
	return -1;
}
