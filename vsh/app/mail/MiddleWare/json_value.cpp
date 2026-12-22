/* A JSON text parsed on demand. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "json_value.h"
#include "mw_util.h"
#include "mw_buffer.h"

namespace msgmw {

JsonNull::JsonNull()
{
}

JsonNumber::JsonNumber(const char *text)
{
	m_value = sce_paf_atof(text);
	m_integer = sce_paf_strtoull(text, NULL, 10);
}

JsonBool::JsonBool(bool value) : m_value(value)
{
}

JsonObject::JsonObject(paf::vector<IntrusivePtr<JsonValue> > &members)
{
	for (paf::vector<IntrusivePtr<JsonValue> >::iterator it = members.begin();
	     it != members.end(); ++it) {
		IntrusivePtr<JsonValue> member(*it);

		m_members[member->m_name] = member;
	}
}

JsonArray::JsonArray(const paf::vector<Range> &elements) : m_elements(elements)
{
}

JsonString::JsonString(const char *begin, const char *end)
{
	Buffer buffer(end - begin + 1);
	char *text = (char *)buffer.m_data;
	char *out = text;

	for (; begin < end; ++begin) {
		char ch = *begin;

		if (ch == '\\') {
			++begin;
			switch (*begin) {
			case 'n':
				*out++ = '\n';
				break;
			case 'r':
				*out++ = '\r';
				break;
			case 'b':
				*out++ = '\b';
				break;
			case 'f':
				*out++ = '\f';
				break;
			case 't':
				*out++ = '\t';
				break;
			case '\\':
				*out++ = '\\';
				break;
			case '"':
				*out++ = '"';
				break;
			case '/':
				*out++ = '/';
				break;
			}
		} else {
			*out++ = ch;
		}
	}
	m_value = text;
}

static inline bool isSpace(char ch)
{
	switch (ch) {
	case '\t':
	case '\n':
	case '\r':
	case ' ':
		return true;
	}
	return false;
}

static inline void skipSpaces(const char *&pos, const char *end)
{
	while (pos != end && isSpace(*pos))
		++pos;
}

/* whether the quote after prev, length characters into the text, is escaped */
static inline bool isEscaped(const char *prev, int length)
{
	int count = 0;

	for (int i = length - 1; i >= 0 && *prev == '\\'; --i, --prev)
		++count;
	return (count & 1) != 0;
}

/* the end of a string's text; pos goes past the closing quote */
static inline const char *findStringEnd(const char *&pos, const char *end)
{
	const char *result = NULL;
	const char *prev = pos++;
	SceSize size = end - pos;

	for (SceSize i = 0; i < size; ++i) {
		if (*pos == '"' && (*prev != '\\' || !isEscaped(pos - 1, i))) {
			result = pos++;
			break;
		}
		++pos;
		++prev;
	}
	return result;
}

/* the ranges of an array's elements */
static inline void splitArray(const char *&pos, const char *end,
			      paf::vector<JsonArray::Range> &elements)
{
	const char *prev = pos++;
	const char *begin = pos;
	SceSize size = end - pos;
	int quoted = 0;
	int depth = 0;

	for (SceSize i = 0; i < size; ++i, ++pos, ++prev) {
		char ch = *pos;

		switch (ch) {
		case ',':
		case ']':
			if ((quoted | depth) == 0) {
				elements.push_back(JsonArray::Range(begin, pos));
				begin = pos + 1;
				skipSpaces(pos, end);
				if (*pos != ',')
					return;
				break;
			}
			/* fall through */
		case '}':
			if (ch != ',' && !quoted)
				--depth;
			break;
		case '[':
		case '{':
			if (!quoted)
				++depth;
			break;
		case '"':
			if (*prev != '\\' || !isEscaped(pos - 1, i))
				quoted = !quoted;
			break;
		}
	}
}

static inline JsonValue *parseArray(const char *&pos, const char *end)
{
	paf::vector<JsonArray::Range> elements;

	splitArray(pos, end, elements);
	return new JsonArray(elements);
}

/* the members of an object */
static inline void splitObject(const char *&pos, const char *end,
			       paf::vector<IntrusivePtr<JsonValue> > &members)
{
	const char *prev = pos++;
	const char *begin = pos;
	SceSize size = end - pos;
	bool quoted = false;
	int depth = 0;

	for (SceSize i = 0; i < size; ++i, ++pos, ++prev) {
		char ch = *pos;

		switch (ch) {
		case ',':
		case '}':
			if ((quoted | depth) == 0) {
				members.push_back(JsonValue::Parse(begin, pos - begin));
				begin = pos + 1;
				skipSpaces(pos, end);
				if (*pos != ',')
					return;
				break;
			}
			/* fall through */
		case ']':
			if (ch != ',' && !quoted)
				--depth;
			break;
		case '[':
		case '{':
			if (!quoted)
				++depth;
			break;
		case '"':
			if (*prev != '\\' || !isEscaped(pos - 1, i))
				quoted = !quoted;
			break;
		}
	}
}

static inline JsonValue *parseObject(const char *&pos, const char *end)
{
	paf::vector<IntrusivePtr<JsonValue> > members;

	splitObject(pos, end, members);
	return new JsonObject(members);
}

JsonValue *JsonValue::Parse(const char *text, SceSize size)
{
	const char *end = text + size;
	JsonValue *value = NULL;
	paf::string name;

	for (;;) {
		const char *pos = text;

		skipSpaces(pos, end);
		if (pos == end)
			break;

		switch (*pos) {
		case '"': {
			const char *begin = pos + 1;
			const char *last = findStringEnd(pos, end);

			skipSpaces(pos, end);
			if (name.length() == 0 && *pos == ':') {
				/* the name of a member: its value follows */
				name.assign(begin, last - begin);
				text = pos + 1;
				continue;
			}
			value = new JsonString(begin, last);
			break;
		}
		case '[':
			value = parseArray(pos, end);
			break;
		case '{':
			value = parseObject(pos, end);
			break;
		case 't':
			if (sce_paf_strncmp(pos, "true", sce_paf_strlen("true")) == 0)
				value = new JsonBool(true);
			break;
		case 'f':
			if (sce_paf_strncmp(pos, "false", sce_paf_strlen("false")) == 0)
				value = new JsonBool(false);
			break;
		case 'n':
			if (sce_paf_strncmp(pos, "null", sce_paf_strlen("null")) == 0)
				value = new JsonNull();
			break;
		case '0':
		case '1':
		case '2':
		case '3':
		case '4':
		case '5':
		case '6':
		case '7':
		case '8':
		case '9':
			value = new JsonNumber(pos);
			break;
		}
		break;
	}
	if (value == NULL)
		value = new JsonNull();
	if (name.length() != 0)
		value->m_name = name.c_str();
	return value;
}

JsonString::~JsonString()
{
}

JsonBool::~JsonBool()
{
}

JsonNumber::~JsonNumber()
{
}

JsonNull::~JsonNull()
{
}

JsonArray::~JsonArray()
{
}

JsonObject::~JsonObject()
{
}

IntrusivePtr<JsonValue> JsonObject::GetMember(const char *name)
{
	MemberMap::iterator it = m_members.find(name);

	if (it != m_members.end())
		return it->second;

	JsonNull *value = new JsonNull();

	value->m_name = name;
	return IntrusivePtr<JsonValue>(value);
}

}
