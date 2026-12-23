/* Reads an XML document token by token. */
#ifndef CHECKER_PUB_XML_READER_H
#define CHECKER_PUB_XML_READER_H

#include <stdint.h>
#include "pub_input.h"

class CXmlReader {
public:
	enum Token {
		TOKEN_NONE = 0,
		TOKEN_COMMENT = 1,
		TOKEN_INSTRUCTION = 2,
		TOKEN_TEXT = 3,
		TOKEN_START = 4,
		TOKEN_END = 5,
		TOKEN_CDATA = 6
	};

	struct Attribute {
		Attribute *m_next;
		char *m_name;
		char *m_value;
	};

	struct Element {
		int getAttributeNum() const
		{
			int num = 0;

			for (Attribute *i = m_attributes; i != NULL; i = i->m_next)
				num++;
			return num;
		}

		Element *m_parent;
		char *m_name;
		Attribute *m_attributes;
	};

	CXmlReader(CStream *stream, bool skipsComments);
	virtual ~CXmlReader();

	/* an attribute's value in the element it is in */
	const char *getAttribute(const char *name);
	/* 0, 1 at the document's end or -1 */
	int read(int *token);
	/* the same without texts of spaces, and comments when they are skipped */
	int readNext(int *token);
	/* whether the next token is an element's start or end */
	bool readTag(int *token);
	bool readStart(const char *name);
	bool readEnd();

	const char *getName() const
	{
		return m_element != NULL ? m_element->m_name : NULL;
	}
	const char *getAttributeName(int index) const
	{
		if (m_element == NULL)
			return NULL;

		Attribute *attribute = m_element->m_attributes;
		for (; attribute != NULL && index > 0; index--)
			attribute = attribute->m_next;
		return attribute != NULL ? attribute->m_name : NULL;
	}
	static bool IsSpace(char character);
	int getAttributeNum() const
	{
		return m_element != NULL ? m_element->getAttributeNum() : 0;
	}

	CInput m_input;
	/* the innermost element that is open */
	Element *m_element;
	char *m_text;
	struct Flags {
		Flags() : m_state(0), m_isFinished(0), m_rest(0)
		{
		}

		uint32_t m_state : 4;
		uint32_t m_isFinished : 1;
		uint32_t m_rest : 27;
	} m_flags;
	bool m_skipsComments;

private:
	/* what is being read */
	enum State {
		STATE_NONE = 0,
		STATE_COMMENT = 1,
		STATE_INSTRUCTION = 2,
		STATE_TEXT = 3,
		STATE_EMPTY_ELEMENT = 4,
		STATE_CDATA = 5
	};

	/* what ends a string */
	enum Scan {
		SCAN_NAME = 0,
		SCAN_QUOTED = 1,
		SCAN_DOUBLE_QUOTED = 2,
		SCAN_COMMENT = 3,
		SCAN_INSTRUCTION = 4,
		SCAN_TEXT = 5,
		SCAN_CDATA = 6
	};

	int scan(char **text, int kind);
	int match(const char *string);
	int skipSpace();
	void pushElement(char *name);
	void popElement();
	void addAttribute(char *name, char *value);
	bool readAttribute(char *text);
	bool skipToken(int token);
};

#endif
