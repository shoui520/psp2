/* Reads an XML file token by token. */
#ifndef CHECKER_PUB_FILE_XML_READER_H
#define CHECKER_PUB_FILE_XML_READER_H

#include "pub_crt.h"
#include "pub_file_input.h"

class CFileXmlReader {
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
		Element *m_parent;
		char *m_name;
		Attribute *m_attributes;
	};

	CFileXmlReader(CFile *file);
	virtual ~CFileXmlReader();

	/* an attribute's value in the element it is in */
	const char *getAttribute(const char *name);
	/* the text, with its references replaced or as it is in the file */
	const char *getText(bool isDecoded);
	/* 0, 1 at the document's end or -1 */
	int read(int *token);
	/* the same without texts of spaces */
	int readNext(int *token);

	const char *getName()
	{
		return m_element != NULL ? m_element->m_name : NULL;
	}

	/* whether the next token but comments is an element's start or end */
	bool readTag(int *token)
	{
		do {
			if (readNext(token) != 0)
				return false;
		} while (*token == TOKEN_COMMENT);
		return *token == TOKEN_START || *token == TOKEN_END;
	}

	CFileInput m_input;
	/* the innermost element that is open */
	Element *m_element;
	char *m_text;
	char *m_decodedText;
	struct Flags {
		Flags() : m_state(0), m_isFinished(0), m_rest(0)
		{
		}

		uint32_t m_state : 4;
		uint32_t m_isFinished : 1;
		uint32_t m_rest : 27;
	} m_flags;

private:
	/* what is being read */
	enum State {
		STATE_NONE = 0,
		STATE_COMMENT = 1,
		STATE_INSTRUCTION = 2,
		STATE_TEXT = 3,
		STATE_EMPTY_ELEMENT = 4,
		STATE_CDATA = 5,
		STATE_DOCUMENT_TYPE = 6
	};

	/* what ends a string */
	enum Scan {
		SCAN_NAME = 0,
		SCAN_QUOTED = 1,
		SCAN_DOUBLE_QUOTED = 2,
		SCAN_COMMENT = 3,
		SCAN_INSTRUCTION = 4,
		SCAN_TEXT = 5,
		SCAN_CDATA = 6,
		SCAN_DOCUMENT_TYPE = 7
	};

	static bool IsAccepted(int kind, uint8_t character, const uint8_t *next);
	int scan(char **text, int kind);
	void addAttribute(char *name, char *value);
	int match(const char *string);
	int skipSpace();
	void pushElement(char *name);
	void popElement();
	bool readAttribute(char *text);
};

#endif
