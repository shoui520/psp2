/* A JSON parser that takes the text in pieces and reports what it finds. */
#ifndef MAIL_MIDDLEWARE_JSON_SAX_PARSER_H
#define MAIL_MIDDLEWARE_JSON_SAX_PARSER_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>

namespace msgmw {

class JsonSaxParser {
public:
	enum EventType {
		EVENT_OBJECT_BEGIN	= 0,
		EVENT_OBJECT_END	= 1,
		EVENT_ARRAY_BEGIN	= 2,
		EVENT_ARRAY_END		= 3,
		EVENT_KEY		= 4,
		EVENT_VALUE		= 5
	};

	enum ValueType {
		VALUE_NONE		= 0,
		VALUE_NULL		= 1,
		VALUE_BOOL		= 2,
		VALUE_NUMBER		= 3,
		VALUE_STRING		= 4
	};

	struct Event {
		int type;
		int valueType;
		const char *text;	/* +0x08: a key's or a value's */
		SceSize length;
	};

	JsonSaxParser();
	virtual ~JsonSaxParser();
	virtual void OnEvent(const Event &event) = 0;

	void Parse(const char *data, int size);

private:
	bool ReadString(const char **current, const char **start, const char *end);

	bool m_quoted;			/* +0x04 */
	int m_valueType;		/* +0x08 */
	paf::string m_text;		/* +0x0C: the token so far */
	char m_prev;			/* +0x18 */
};

}

#endif
