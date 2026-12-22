/* A JSON parser that takes the text in pieces and reports what it finds. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "json_sax_parser.h"

namespace msgmw {

JsonSaxParser::~JsonSaxParser()
{
}

/* the value of four hexadecimal digits, or -1 */
static int parseHex4(const char *text)
{
	int value = 0;

	for (int i = 0; i < 4; ++i, ++text) {
		int ch = *text;

		if (ch >= 'A' && ch <= 'F')
			ch -= 'A' - 10;
		else if (ch >= 'a' && ch <= 'f')
			ch -= 'a' - 10;
		else if (ch >= '0' && ch <= '9')
			ch -= '0';
		else
			return -1;
		value = (value << 4) + ch;
	}
	return value;
}

static inline char *putUtf8(char *out, int code)
{
	if (code < 0x80) {
		*out++ = (char)code;
	} else if (code < 0x800) {
		out[0] = (char)(((code >> 6) & 0x1F) | 0xC0);
		out[1] = (char)((code & 0x3F) | 0x80);
		out += 2;
	} else if (code < 0x10000) {
		out[0] = (char)(((code >> 12) & 0x0F) | 0xE0);
		out[1] = (char)(((code >> 6) & 0x3F) | 0x80);
		out[2] = (char)((code & 0x3F) | 0x80);
		out += 3;
	} else {
		out[0] = (char)(((code >> 18) & 0x07) | 0xF0);
		out[1] = (char)(((code >> 12) & 0x3F) | 0x80);
		out[2] = (char)(((code >> 6) & 0x3F) | 0x80);
		out[3] = (char)((code & 0x3F) | 0x80);
		out += 4;
	}
	return out;
}

/* the character of the digits after a backslash and a 'u', a pair of surrogates as one */
static inline bool parseUnicodeEscape(const char *digits, const char *end, int *result,
				      const char **next)
{
	if (end - digits < 4)
		return false;

	int code = parseHex4(digits);

	if (code < 0)
		return false;
	digits += 4;
	if (code >= 0xD800 && code <= 0xDFFF) {
		if (code >= 0xDC00 || end - digits < 6 || digits[0] != '\\' || digits[1] != 'u')
			return false;

		int low = parseHex4(digits + 2);

		if (low < 0)
			return false;
		digits += 6;
		if (low < 0xDC00 || low > 0xDFFF)
			return false;
		code = ((low & 0x3FF) | ((code & 0x3FF) << 10)) + 0x10000;
	}
	*result = code;
	*next = digits;
	return true;
}

static void unescape(const char *begin, const char *end, paf::string *result)
{
	SceSize size = end - begin + 1;
	char *buffer = (char *)sce_paf_malloc(size);

	if (buffer == NULL)
		return;
	sce_paf_memset(buffer, 0, size);

	char *out = buffer;

	for (const char *pos = begin; pos < end; ++pos) {
		if (*pos == '\\') {
			++pos;
			switch (*pos) {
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
			case 'u': {
				const char *next;
				int code;

				if (parseUnicodeEscape(pos + 1, end, &code, &next)) {
					out = putUtf8(out, code);
					pos = next - 1;
				}
				break;
			}
			}
		} else {
			*out++ = *pos;
		}
	}
	*result = buffer;
	sce_paf_free(buffer);
}

/* the rest of a string; false when it goes on in the next piece */
inline bool JsonSaxParser::ReadString(const char **current, const char **start, const char *end)
{
	const char *pos = *current;
	const char *begin = *start;

	while (pos != end && pos != NULL) {
		switch (*pos) {
		case '"':
			m_text.append(begin, pos - begin);
			m_quoted = false;
			*start = pos + 1;
			*current = pos;
			return true;
		case '\\':
			++pos;
			break;
		}
		m_prev = *pos++;
	}
	m_text.append(begin, pos - begin);
	m_prev = end[-1];
	return false;
}

void JsonSaxParser::Parse(const char *data, int size)
{
	const char *end = data + size;
	const char *begin = data;
	const char *pos = data;

	while (pos != end && pos != NULL) {
		switch (*pos) {
		case '\t':
		case '\n':
		case '\r':
		case ' ':
			if (!m_quoted) {
				if (pos - begin > 0)
					m_text.append(begin, pos - begin);
				begin = pos + 1;
			}
			break;
		case ':':
			if (!m_quoted) {
				Event event;

				event.type = EVENT_KEY;
				event.valueType = VALUE_STRING;
				event.text = m_text.c_str();
				event.length = m_text.length();
				OnEvent(event);
				m_text.clear();
				m_valueType = VALUE_NUMBER;
				begin = pos + 1;
			}
			break;
		case '"':
			if (m_prev == '\\')
				break;
			if (!m_quoted) {
				m_valueType = VALUE_STRING;
				m_text.clear();
				m_quoted = true;
				begin = ++pos;
				if (!ReadString(&pos, &begin, end))
					return;
			} else {
				m_text.append(begin, pos - begin);
				m_quoted = false;
				begin = pos + 1;
			}
			break;
		case 't':
		case 'f':
			if (!m_quoted && m_valueType == VALUE_NONE) {
				m_valueType = VALUE_BOOL;
				begin = pos;
			}
			break;
		case 'n':
			if (!m_quoted && m_valueType == VALUE_NONE) {
				m_valueType = VALUE_NULL;
				begin = pos;
			}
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
			if (!m_quoted && m_valueType == VALUE_NONE) {
				m_valueType = VALUE_NUMBER;
				begin = pos;
			}
			break;
		case ',':
		case ']':
		case '}':
			if (!m_quoted) {
				Event event;

				if (pos - begin > 0)
					m_text.append(begin, pos - begin);
				if (m_valueType != VALUE_NONE) {
					sce_paf_memset(&event, 0, sizeof(event));
					event.type = EVENT_VALUE;
					event.valueType = m_valueType;
					if (m_valueType == VALUE_STRING)
						unescape(m_text.c_str(),
							 m_text.c_str() + m_text.length(), &m_text);
					event.text = m_text.c_str();
					event.length = m_text.length();
					OnEvent(event);
				}
				m_text.clear();
				m_valueType = VALUE_NONE;
				switch (*pos) {
				case ']':
					sce_paf_memset(&event, 0, sizeof(event));
					event.type = EVENT_ARRAY_END;
					OnEvent(event);
					break;
				case '}':
					sce_paf_memset(&event, 0, sizeof(event));
					event.type = EVENT_OBJECT_END;
					OnEvent(event);
					break;
				}
				begin = pos + 1;
			}
			break;
		case '[':
			if (!m_quoted) {
				Event event;

				sce_paf_memset(&event, 0, sizeof(event));
				event.type = EVENT_ARRAY_BEGIN;
				OnEvent(event);
				begin = pos + 1;
			}
			break;
		case '{':
			if (!m_quoted) {
				Event event;

				sce_paf_memset(&event, 0, sizeof(event));
				event.type = EVENT_OBJECT_BEGIN;
				OnEvent(event);
				begin = pos + 1;
			}
			break;
		}
		m_prev = *pos++;
	}
	if (pos - begin > 0)
		m_text.append(begin, pos - begin);
}

JsonSaxParser::JsonSaxParser() : m_quoted(false), m_valueType(VALUE_NONE), m_prev(0)
{
}

}
