#include "pub_file_xml_reader.h"

#define XML_SCAN_SIZE	32

static inline bool IsSpace(char character)
{
	return character == '\n' || character == '\r' || character == ' ' || character == '\t';
}

CFileXmlReader::CFileXmlReader(CFile *file)
	: m_input(file), m_element(NULL), m_text(NULL), m_decodedText(NULL)
{
}

inline void CFileXmlReader::popElement()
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

CFileXmlReader::~CFileXmlReader()
{
	delete[] m_text;
	m_text = NULL;
	delete[] m_decodedText;
	m_decodedText = NULL;
	while (m_element != NULL)
		popElement();
}

const char *CFileXmlReader::getAttribute(const char *name)
{
	if (m_element == NULL)
		return NULL;
	for (Attribute *i = m_element->m_attributes; i != NULL; i = i->m_next) {
		if (i->m_name != NULL && PubStrcmp(name, i->m_name) == 0)
			return i->m_value;
	}
	return NULL;
}

const char *CFileXmlReader::getText(bool isDecoded)
{
	if (!isDecoded)
		return m_text;
	if (m_decodedText == NULL) {
		int length = PubStrlen(m_text);
		char *text = new char[length + 1];

		PubStrncpy(text, m_text, length + 1);
		for (int i = 0; text[i] != 0; i++) {
			if (text[i] != '&')
				continue;

			char *reference = &text[i];
			int rest = length - i;
			if (PubStrncmp(reference, "&amp;", 5) == 0) {
				*reference = '&';
				PubMemmove(reference + 1, reference + 5, rest - 4);
				length -= 4;
			} else if (PubStrncmp(reference, "&lt;", 4) == 0) {
				*reference = '<';
				PubMemmove(reference + 1, reference + 4, rest - 3);
				length -= 3;
			} else if (PubStrncmp(reference, "&gt;", 4) == 0) {
				*reference = '>';
				PubMemmove(reference + 1, reference + 4, rest - 3);
				length -= 3;
			} else if (PubStrncmp(reference, "&#x0a;", 6) == 0) {
				*reference = '\n';
				PubMemmove(reference + 1, reference + 6, rest - 5);
				length -= 5;
			}
		}
		m_decodedText = text;
	}
	return m_decodedText;
}

/* whether a character is a part of a string; next are those that follow it */
inline bool CFileXmlReader::IsAccepted(int kind, uint8_t character, const uint8_t *next)
{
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
	case SCAN_DOCUMENT_TYPE:
		if (character != '>')
			accepted = true;
		break;
	case SCAN_CDATA:
		if (character != ']' || next[0] != ']' || next[1] != '>')
			accepted = true;
		break;
	}
	return accepted;
}

int CFileXmlReader::scan(char **text, int kind)
{
	if (*text != NULL)
		return -1;

	int capacity = 0;
	int length = 0;
	char character;
	uint8_t next[2];
	do {
		int ret = m_input.read(&character, 1);
		if (ret < 0) {
			delete[] *text;
			return -1;
		}
		if (ret == 0) {
			character = 0;
		} else {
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
			if (!IsAccepted(kind, character, next)) {
				m_input.putBack(&character, 1);
				character = 0;
			}
		}

		if (capacity <= length) {
			int size = capacity != 0 ? capacity * 2 : XML_SCAN_SIZE;
			char *longer = new char[size];

			if (capacity > 0)
				PubMemcpy(longer, *text, capacity);
			delete[] *text;
			capacity = size;
			*text = longer;
		}
		(*text)[length++] = character;
	} while (character != 0);
	return length;
}

/* the length of the part that matched, or -1 */
inline int CFileXmlReader::match(const char *string)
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
inline int CFileXmlReader::skipSpace()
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

inline void CFileXmlReader::pushElement(char *name)
{
	Element *parent = m_element;

	m_element = new Element;
	m_element->m_parent = parent;
	m_element->m_name = name;
	m_element->m_attributes = NULL;
}

void CFileXmlReader::addAttribute(char *name, char *value)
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

	int length = PubStrlen(value);
	for (int i = 0; value[i] != 0; i++) {
		if (value[i] != '&')
			continue;

		char *reference = &value[i];
		int rest = length - i;
		if (PubStrncmp(reference, "&amp;", 5) == 0) {
			*reference = '&';
			PubMemmove(reference + 1, reference + 5, rest - 4);
			length -= 4;
		} else if (PubStrncmp(reference, "&lt;", 4) == 0) {
			*reference = '<';
			PubMemmove(reference + 1, reference + 4, rest - 3);
			length -= 3;
		} else if (PubStrncmp(reference, "&gt;", 4) == 0) {
			*reference = '>';
			PubMemmove(reference + 1, reference + 4, rest - 3);
			length -= 3;
		} else if (PubStrncmp(reference, "&#x0a;", 6) == 0) {
			*reference = '\n';
			PubMemmove(reference + 1, reference + 6, rest - 5);
			length -= 5;
		} else if (PubStrncmp(reference, "&quot;", 6) == 0) {
			*reference = '"';
			PubMemmove(reference + 1, reference + 6, rest - 5);
			length -= 5;
		} else if (PubStrncmp(reference, "&apos;", 6) == 0) {
			*reference = '\'';
			PubMemmove(reference + 1, reference + 6, rest - 5);
			length -= 5;
		}
	}

	Attribute *last = m_element->m_attributes;
	if (last == NULL) {
		m_element->m_attributes = attribute;
	} else {
		while (last->m_next != NULL)
			last = last->m_next;
		last->m_next = attribute;
	}
}

inline bool CFileXmlReader::readAttribute(char *text)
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

int CFileXmlReader::read(int *token)
{
	char text[12];

	*token = TOKEN_NONE;
	delete[] m_text;
	m_text = NULL;
	delete[] m_decodedText;
	m_decodedText = NULL;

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
		} else if (length >= 4 && PubStrncmp(text, "<!--", 4) == 0) {
			m_flags.m_state = STATE_COMMENT;
			if (match("<!--") != 4)
				return -1;
		} else if (length >= 9 && PubStrncmp(text, "<![CDATA[", 9) == 0) {
			m_flags.m_state = STATE_CDATA;
			if (match("<![CDATA[") != 9)
				return -1;
		} else if (length >= 2 && PubStrncmp(text, "<?", 2) == 0) {
			m_flags.m_state = STATE_INSTRUCTION;
			if (match("<?") != 2)
				return -1;
		} else if (length >= 9 && PubStrncmp(text, "<!DOCTYPE", 9) == 0) {
			m_flags.m_state = STATE_DOCUMENT_TYPE;
			if (match("<!DOCTYPE") != 9)
				return -1;
		} else if (length >= 2 && PubStrncmp(text, "</", 2) == 0) {
			if (m_element == NULL)
				return -1;
			if (match("</") != 2)
				return -1;
			if ((int)PubStrlen(m_element->m_name) != match(m_element->m_name))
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
		if (m_input.peek(next, 1) == 0) {
			m_flags.m_state = STATE_NONE;
			return 0;
		}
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
	case STATE_DOCUMENT_TYPE:
		if (scan(&m_text, SCAN_DOCUMENT_TYPE) <= 0)
			return -1;
		*token = TOKEN_INSTRUCTION;
		if (match(">") != 1)
			return -1;
		m_flags.m_state = STATE_NONE;
		return 0;
	}
	return -1;
}

int CFileXmlReader::readNext(int *token)
{
	for (;;) {
		int ret = read(token);
		if (ret != 0 || *token != TOKEN_TEXT)
			return ret;

		for (const char *i = m_text; *i != 0; i++) {
			if (!IsSpace(*i))
				return ret;
		}
	}
}
