#include <stddef.h>
#include <std/string.h>
#include "pub_xml_reader.h"

#define XML_SCAN_SIZE	32

CXmlReader::CXmlReader(CStream *stream, bool skipsComments)
	: m_input(stream), m_element(NULL), m_text(NULL), m_skipsComments(skipsComments)
{
}

inline void CXmlReader::popElement()
{
	delete[] m_element->m_name;
	m_element->m_name = NULL;

	Attribute *attribute = m_element->m_attributes;
	while (attribute != NULL) {
		delete[] attribute->m_name;
		attribute->m_name = NULL;
		delete[] attribute->m_value;
		attribute->m_value = NULL;

		Attribute *next = attribute->m_next;
		delete attribute;
		attribute = next;
	}

	Element *parent = m_element->m_parent;
	delete m_element;
	m_element = parent;
	if (m_element == NULL)
		m_flags.m_isFinished = 1;
}

CXmlReader::~CXmlReader()
{
	delete[] m_text;
	m_text = NULL;
	while (m_element != NULL)
		popElement();
}

const char *CXmlReader::getAttribute(const char *name)
{
	if (m_element == NULL)
		return NULL;
	for (Attribute *i = m_element->m_attributes; i != NULL; i = i->m_next) {
		if (i->m_name != NULL && sce_paf_strcmp(name, i->m_name) == 0)
			return i->m_value;
	}
	return NULL;
}

int CXmlReader::scan(char **text, int kind)
{
	if (*text != NULL)
		return -1;

	int capacity = 0;
	int length = 0;
	for (;;) {
		uint8_t character;
		uint8_t next[2];

		int ret = m_input.read((char *)&character, 1);
		if (ret < 0) {
			delete[] *text;
			return -1;
		}
		if (ret == 0)
			return length;
		if (kind == SCAN_COMMENT || kind == SCAN_INSTRUCTION) {
			if (m_input.peek((char *)next, 1) < 0) {
				delete[] *text;
				return -1;
			}
		}
		if (kind == SCAN_CDATA) {
			if (m_input.peek((char *)next, 2) < 0) {
				delete[] *text;
				return -1;
			}
		}

		bool accepted = false;
		switch (kind) {
		case SCAN_NAME:
			if ((character >= '0' && character <= '9') ||
			    (character >= 'A' && character <= 'Z') ||
			    (character >= 'a' && character <= 'z') || character == ':' ||
			    character == '_' || character == '-' || character == '.')
				accepted = true;
			break;
		case SCAN_QUOTED:
			if (character != '\'' && character != '<')
				accepted = true;
			break;
		case SCAN_DOUBLE_QUOTED:
			if (character != '"' && character != '<')
				accepted = true;
			break;
		case SCAN_TEXT:
			if (character != '<')
				accepted = true;
			break;
		case SCAN_COMMENT:
			if (character != '-' || next[0] != '-')
				accepted = true;
			break;
		case SCAN_INSTRUCTION:
			if (character != '?' || next[0] != '>')
				accepted = true;
			break;
		case SCAN_CDATA:
			if (character != ']' || next[0] != ']' || next[1] != '>')
				accepted = true;
			break;
		}
		if (!accepted) {
			m_input.putBack((const char *)&character, 1);
			character = 0;
		}

		if (capacity <= length) {
			int size = capacity != 0 ? capacity * 2 : XML_SCAN_SIZE;
			char *longer = new char[size];

			if (capacity > 0)
				sce_paf_memcpy(longer, *text, capacity);
			delete[] *text;
			capacity = size;
			*text = longer;
		}
		(*text)[length++] = character;
		if (character == 0)
			return length;
	}
}

bool CXmlReader::IsSpace(char character)
{
	return character == '\n' || character == '\r' || character == ' ' || character == '\t';
}

/* the length of the part that matched, or -1 */
inline int CXmlReader::match(const char *string)
{
	int length = 0;

	for (; *string != 0; string++) {
		char character;

		int ret = m_input.read(&character, 1);
		if (ret < 0)
			return ret;
		if (ret == 0)
			return length;
		if (character != *string)
			return -1;
		length++;
	}
	return length;
}

/* the number of the spaces, or -1 */
inline int CXmlReader::skipSpace()
{
	int length = 0;

	for (;;) {
		char character;

		int ret = m_input.read(&character, 1);
		if (ret < 0)
			return ret;
		if (ret == 0)
			return length;
		if (!IsSpace(character)) {
			if (m_input.putBack(&character, 1) != 0)
				return -1;
			return length;
		}
		length++;
	}
}

inline void CXmlReader::pushElement(char *name)
{
	Element *parent = m_element;

	m_element = new Element;
	m_element->m_parent = parent;
	m_element->m_name = name;
	m_element->m_attributes = NULL;
}

inline void CXmlReader::addAttribute(char *name, char *value)
{
	if (m_element == NULL)
		return;

	Attribute *attribute = new Attribute;
	attribute->m_next = NULL;
	attribute->m_name = name;
	if (value == NULL) {
		value = new char[1];
		value[0] = 0;
	}
	attribute->m_value = value;

	Attribute *last = m_element->m_attributes;
	if (last == NULL) {
		m_element->m_attributes = attribute;
	} else {
		while (last->m_next != NULL)
			last = last->m_next;
		last->m_next = attribute;
	}
}

inline bool CXmlReader::readAttribute(char *text)
{
	char *name = NULL;
	char *value = NULL;

	if (scan(&name, SCAN_NAME) > 1 && skipSpace() >= 0 && match("=") == 1 &&
	    skipSpace() >= 0 && m_input.read(text, 1) == 1 &&
	    (text[0] == '\'' || text[0] == '"') &&
	    scan(&value, text[0] == '\'' ? SCAN_QUOTED : SCAN_DOUBLE_QUOTED) > 0) {
		text[1] = 0;
		if (match(text) == 1) {
			addAttribute(name, value);
			return true;
		}
	}
	delete[] name;
	delete[] value;
	return false;
}

int CXmlReader::read(int *token)
{
	char text[12];

	*token = TOKEN_NONE;
	delete[] m_text;
	m_text = NULL;

	if (m_flags.m_state == STATE_EMPTY_ELEMENT) {
		if (m_element == NULL)
			return -1;
		popElement();
		*token = TOKEN_END;
		m_flags.m_state = STATE_NONE;
		return 0;
	}

	if (m_flags.m_state == STATE_NONE) {
		int length = m_input.peek(text, sizeof(text));
		if (length < 0)
			return -1;
		if (length == 0)
			return 1;

		if (text[0] != '<') {
			m_flags.m_state = STATE_TEXT;
		} else if (length >= 4 && sce_paf_strncmp(text, "<!--", 4) == 0) {
			m_flags.m_state = STATE_COMMENT;
			if (match("<!--") != 4)
				return -1;
		} else if (length >= 9 && sce_paf_strncmp(text, "<![CDATA[", 9) == 0) {
			m_flags.m_state = STATE_CDATA;
			if (match("<![CDATA[") != 9)
				return -1;
		} else if (length >= 2 && sce_paf_strncmp(text, "<?", 2) == 0) {
			m_flags.m_state = STATE_INSTRUCTION;
			if (match("<?") != 2)
				return -1;
		} else if (length >= 2 && sce_paf_strncmp(text, "</", 2) == 0) {
			if (m_element == NULL)
				return -1;
			if (match("</") != 2)
				return -1;
			if ((int)sce_paf_strlen(m_element->m_name) != match(m_element->m_name))
				return -1;
			if (skipSpace() < 0)
				return -1;
			if (match(">") != 1)
				return -1;
			*token = TOKEN_END;
			if (m_element != NULL)
				popElement();
			m_flags.m_state = STATE_NONE;
			return 0;
		} else {
			char *name = NULL;

			if (m_flags.m_isFinished)
				return -1;
			if (match("<") != 1)
				return -1;
			if (skipSpace() != 0)
				return -1;
			if (scan(&name, SCAN_NAME) <= 1)
				return -1;
			pushElement(name);
			if (skipSpace() < 0)
				return -1;
			if (m_input.peek(text, 1) <= 0)
				return -1;
			while (text[0] != '/' && text[0] != '>') {
				if (!readAttribute(text))
					return -1;
				if (skipSpace() < 0)
					return -1;
				if (m_input.peek(text, 1) <= 0)
					return -1;
			}
			if (text[0] == '/') {
				if (match("/>") != 2)
					return -1;
				*token = TOKEN_START;
				m_flags.m_state = STATE_EMPTY_ELEMENT;
				return 0;
			}
			if (text[0] == '>') {
				if (match(">") != 1)
					return -1;
				*token = TOKEN_START;
				m_flags.m_state = STATE_NONE;
				return 0;
			}
		}
	}

	switch (m_flags.m_state) {
	case STATE_TEXT: {
		char next[4];

		if (scan(&m_text, SCAN_TEXT) <= 0)
			return -1;
		*token = TOKEN_TEXT;
		if (m_input.peek(next, 1) == 0)
			return 1;
		if (m_input.peek(next, 1) != 1)
			return -1;
		if (next[0] != '<')
			return -1;
		m_flags.m_state = STATE_NONE;
		return 0;
	}
	case STATE_COMMENT:
		if (scan(&m_text, SCAN_COMMENT) <= 0)
			return -1;
		*token = TOKEN_COMMENT;
		if (match("-->") != 3)
			return -1;
		m_flags.m_state = STATE_NONE;
		return 0;
	case STATE_CDATA:
		if (scan(&m_text, SCAN_CDATA) <= 0)
			return -1;
		*token = TOKEN_CDATA;
		if (match("]]>") != 3)
			return -1;
		m_flags.m_state = STATE_NONE;
		return 0;
	case STATE_INSTRUCTION:
		if (scan(&m_text, SCAN_INSTRUCTION) <= 0)
			return -1;
		*token = TOKEN_INSTRUCTION;
		if (match("?>") != 2)
			return -1;
		m_flags.m_state = STATE_NONE;
		return 0;
	}
	return -1;
}

inline bool CXmlReader::skipToken(int token)
{
	if (m_skipsComments && token == TOKEN_COMMENT)
		return true;
	if (token != TOKEN_TEXT)
		return false;
	for (const char *i = m_text; *i != 0; i++) {
		if (!IsSpace(*i))
			return false;
	}
	return true;
}

int CXmlReader::readNext(int *token)
{
	int ret;

	do {
		ret = read(token);
		if (ret != 0)
			return ret;
	} while (skipToken(*token));
	return ret;
}

bool CXmlReader::readTag(int *token)
{
	do {
		if (readNext(token) != 0)
			return false;
	} while (m_skipsComments && *token == TOKEN_COMMENT);
	return *token == TOKEN_START || *token == TOKEN_END;
}

bool CXmlReader::readStart(const char *name)
{
	int token;

	do {
		if (readNext(&token) != 0)
			return false;
	} while (m_skipsComments && token == TOKEN_COMMENT);
	if (token != TOKEN_START)
		return false;
	return sce_paf_strcmp(getName(), name) == 0;
}

bool CXmlReader::readEnd()
{
	int token;

	do {
		if (readNext(&token) != 0)
			return false;
	} while (m_skipsComments && token == TOKEN_COMMENT);
	return token == TOKEN_END;
}
