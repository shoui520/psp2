/*
 * npp2_flbl_json.cpp: SceNpFLBLWebApiWrapper JSON variant value and serializer
 * (0x81021cf0..0x81022b6c, 0x81060334..0x81060a0c).
 */
#define PAF_LIST_USE_ALLOC_CONSTRUCT
#include "npp2_flbl_json.h"

#include <std/stdio.h>
#include <std/string.h>

namespace paf {

template <>
inline __attribute__((always_inline)) void
list<npp2::FlblJsonValue, allocator<npp2::FlblJsonValue> >::destroy(npp2::FlblJsonValue *ptr)
{
	ptr->~FlblJsonValue();
}

template <>
__attribute__((noinline)) void
allocator<npp2::FlblJsonValue>::construct(npp2::FlblJsonValue *ptr, const npp2::FlblJsonValue &val)
{
	new (ptr) npp2::FlblJsonValue(val);
}

} /* namespace paf */

namespace npp2 {

namespace {

static paf::string s_emptyJsonString;
static FlblJsonValue::List s_emptyJsonList;
static FlblJsonValue::Map s_emptyJsonMap;
static FlblJsonValue s_emptyJsonValue;

/* 0x81060a0c: Default no-op chunk emitter for FlblJsonValue::ToString */
#if defined(NPP2_FLBL_JSON_EMIT_STATUS)
static int DefaultJsonEmit(paf::string *, void *)
{
	return 0;
}
#else
static void DefaultJsonEmit(paf::string *out, void *ctx)
{
	(void)out;
	(void)ctx;
}
#endif

/* 0x810223ee: Escape JSON string contents into output string */
__attribute__((noinline))
static void AppendJsonEscapedString(paf::string *out, const paf::string *src)
{
	char esc[8];
	paf::string::size_type len = src->size();

	for (paf::string::size_type i = 0; i < len; ++i) {
		unsigned char ch = static_cast<unsigned char>((*src)[i]);
		if (ch == '"') {
			out->append("\\\"");
		} else if (ch == '\\') {
			out->append("\\\\");
		} else if (ch == '/') {
			out->append("\\/");
		} else if (ch == '\b') {
			out->append("\\b");
		} else if (ch == '\f') {
			out->append("\\f");
		} else if (ch == '\n') {
			out->append("\\n");
		} else if (ch == '\r') {
			out->append("\\r");
		} else if (ch == '\t') {
			out->append("\\t");
		} else if (ch >= 0x20u && ch != 0x7Fu) {
			out->append(1u, static_cast<char>(ch));
		} else {
			sce_paf_snprintf(esc, 7u, "\\u%04x", static_cast<unsigned int>(ch));
			out->append(esc);
		}
	}
}

/* 0x8102202a: Format JSON scalar value into output string */
__attribute__((noinline))
static void FormatJsonScalar(const FlblJsonValue *val, paf::string *out)
{
	char intBuf[256];
	char uintBuf[256];
	char dblBuf[256];

	switch (val->m_type) {
	case FlblJsonValue::TYPE_NULL:
		out->append("null");
		break;
	case FlblJsonValue::TYPE_BOOL:
		out->append(val->m_value.boolVal ? "true" : "false");
		break;
	case FlblJsonValue::TYPE_INT64:
		sce_paf_snprintf(intBuf, sizeof(intBuf), "%lld", val->m_value.intVal);
		out->append(intBuf);
		break;
	case FlblJsonValue::TYPE_UINT64:
		sce_paf_snprintf(uintBuf, sizeof(uintBuf), "%llu", val->m_value.uintVal);
		out->append(uintBuf);
		break;
	case FlblJsonValue::TYPE_DOUBLE:
		sce_paf_snprintf(dblBuf, sizeof(dblBuf), "%f", val->m_value.doubleVal);
		out->append(dblBuf);
		break;
	case FlblJsonValue::TYPE_STRING:
		out->append(*val->m_value.strVal);
		break;
	case FlblJsonValue::TYPE_LIST:
		out->append("array");
		break;
	case FlblJsonValue::TYPE_MAP:
		out->append("object");
		break;
	default:
		break;
	}
}

} /* anonymous namespace */

/* 0x81021cf0 */
void FlblJsonValue::SetType(int type)
{
	switch (m_type) {
	case TYPE_STRING:
		delete m_value.strVal;
		m_value.strVal = NULL;
		break;
	case TYPE_LIST:
		delete m_value.listVal;
		m_value.listVal = NULL;
		break;
	case TYPE_MAP:
		delete m_value.mapVal;
		m_value.mapVal = NULL;
		break;
	default:
		break;
	}

	m_type = type;
	switch (type) {
	case TYPE_BOOL:
		m_value.boolVal = false;
		break;
	case TYPE_INT64:
		m_value.intVal = 0;
		break;
	case TYPE_UINT64:
		m_value.uintVal = 0;
		break;
	case TYPE_DOUBLE:
		m_value.doubleVal = 0.0;
		break;
	case TYPE_STRING:
		m_value.strVal = new paf::string();
		break;
	case TYPE_LIST:
		m_value.listVal = new List();
		break;
	case TYPE_MAP:
		m_value.mapVal = new Map();
		break;
	default:
		break;
	}
}

/* 0x81021e42 */
FlblJsonValue::~FlblJsonValue()
{
	SetType(TYPE_NULL);
}

/* 0x81021e50 */
#ifdef NPP2_FLBL_JSON_ENABLE_ARRAY_UINT64
/* 0x81011bf6 */
void FlblJsonValue::SetArray(const List &arr)
{
	SetType(TYPE_LIST);
	List copy(arr);
	m_value.listVal->swap(copy);
}

/* 0x81011dc2 */
FlblJsonValue::FlblJsonValue(uint64_t value)
	: m_type(TYPE_NULL)
{
	SetType(TYPE_UINT64);
	m_value.uintVal = value;
}
#endif

void FlblJsonValue::SetObject(const Map &obj)
{
#ifdef NPP2_FLBL_JSON_ENABLE_PARSE
	m_type = TYPE_NULL;
	SetType(TYPE_MAP);
	Map *dst = m_value.mapVal;
	Map copy(obj);
	dst->swap(copy);
#else
	SetType(TYPE_MAP);
	Map copy(obj);
	m_value.mapVal->swap(copy);
#endif
}

/* 0x81021ea8 */
void FlblJsonValue::CopyFrom(const FlblJsonValue &other)
{
	switch (other.m_type) {
	case TYPE_NULL:
		SetType(TYPE_NULL);
		break;
	case TYPE_BOOL: {
		bool v = other.m_value.boolVal;
		SetType(TYPE_BOOL);
		m_value.boolVal = v;
		break;
	}
	case TYPE_INT64: {
		int64_t v = other.m_value.intVal;
		SetType(TYPE_INT64);
		m_value.intVal = v;
		break;
	}
	case TYPE_UINT64: {
		uint64_t v = other.m_value.uintVal;
		SetType(TYPE_UINT64);
		m_value.uintVal = v;
		break;
	}
	case TYPE_DOUBLE: {
		double v = other.m_value.doubleVal;
		SetType(TYPE_DOUBLE);
		m_value.doubleVal = v;
		break;
	}
	case TYPE_STRING: {
		const paf::string *src = other.m_value.strVal;
		SetType(TYPE_STRING);
		*m_value.strVal = *src;
		break;
	}
	case TYPE_LIST: {
		const List *src = other.m_value.listVal;
		SetType(TYPE_LIST);
		List copy(*src);
		m_value.listVal->swap(copy);
		break;
	}
	case TYPE_MAP: {
		const Map *src = other.m_value.mapVal;
		SetType(TYPE_MAP);
#ifdef NPP2_FLBL_JSON_ENABLE_PARSE
		Map *dst = m_value.mapVal;
		Map copy(*src);
		dst->swap(copy);
#else
		Map copy(*src);
		m_value.mapVal->swap(copy);
#endif
		break;
	}
	default:
		break;
	}
}

/* 0x81021fec */
FlblJsonValue::FlblJsonValue(const FlblJsonValue &other)
	: m_type(TYPE_NULL)
{
	CopyFrom(other);
}

/* 0x81021ffc */
FlblJsonValue::FlblJsonValue()
	: m_type(TYPE_NULL)
{
}

/* 0x81022002 */
FlblJsonValue::FlblJsonValue(const paf::string &str)
	: m_type(TYPE_NULL)
{
	SetType(TYPE_STRING);
	*m_value.strVal = str;
}

#ifndef NPP2_FLBL_JSON_INLINE_ASSIGN
/* 0x8102201e */
FlblJsonValue &FlblJsonValue::operator=(const FlblJsonValue &other)
{
	CopyFrom(other);
	return *this;
}
#endif

/* 0x810228d8 */
void FlblJsonValue::Serialize(paf::string *out, EmitCallback emitCb, void *ctx) const
{
	switch (m_type) {
	case TYPE_NULL:
	case TYPE_BOOL:
	case TYPE_INT64:
	case TYPE_UINT64:
	case TYPE_DOUBLE:
		FormatJsonScalar(this, out);
		emitCb(out, ctx);
		break;
	case TYPE_STRING:
		out->append(1u, '"');
		AppendJsonEscapedString(out, m_value.strVal);
		out->append(1u, '"');
		emitCb(out, ctx);
		break;
	case TYPE_LIST: {
		out->append(1u, '[');
		emitCb(out, ctx);
		for (List::iterator it = m_value.listVal->begin();
		     it != m_value.listVal->end(); ++it) {
			if (it != m_value.listVal->begin())
				out->append(1u, ',');
			it->Serialize(out, emitCb, ctx);
		}
		out->append(1u, ']');
		emitCb(out, ctx);
		break;
	}
	case TYPE_MAP: {
		out->append(1u, '{');
		emitCb(out, ctx);
		for (Map::iterator it = m_value.mapVal->begin();
		     it != m_value.mapVal->end(); ++it) {
			if (it != m_value.mapVal->begin())
				out->append(1u, ',');
			out->append(1u, '"');
			AppendJsonEscapedString(out, &it->first);
			out->append(1u, '"');
			out->append(1u, ':');
			it->second.Serialize(out, emitCb, ctx);
		}
		out->append(1u, '}');
		emitCb(out, ctx);
		break;
	}
	default:
		break;
	}
}

/* 0x81022aaa */
void FlblJsonValue::ToString(paf::string *out) const
{
	Serialize(out, DefaultJsonEmit, NULL);
}

#ifdef NPP2_FLBL_JSON_ENABLE_PARSE
namespace {

struct JsonStream {
	int (*readByte)(int *outCh, void *ctx);
	void *ctx;
	int cur;
	int err;
	bool unget;

	int Next()
	{
		if (unget) {
			unget = false;
			return cur;
		}
		cur = -1;
		err = readByte(&cur, ctx);
		return cur;
	}

	__attribute__((always_inline)) int SkipWs()
	{
		int ch;
		do {
			ch = Next();
		} while (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r');
		return ch;
	}

	void Unget()
	{
		unget = true;
	}
};

struct JsonMemCursor {
	const char *cur;
	const char *end;
};

static int ReadJsonMemoryByte(int *outCh, void *ctx)
{
	JsonMemCursor *cursor = static_cast<JsonMemCursor *>(ctx);
	if (cursor->cur != cursor->end) {
		int ch = *cursor->cur;
		++cursor->cur;
		*outCh = static_cast<unsigned char>(ch);
	}
	return 0;
}

__attribute__((noinline))
static int ParseJsonHex4(JsonStream *st)
{
	int val = 0;
	for (int i = 0; i < 4; ++i) {
		int ch = st->Next();
		if (ch == -1)
			return -1;
		int digit;
		if (ch >= '0' && ch <= '9') {
			digit = ch - '0';
		} else if (ch >= 'A' && ch <= 'F') {
			digit = ch - ('A' - 10);
		} else if (ch >= 'a' && ch <= 'f') {
			digit = ch - ('a' - 10);
		} else {
			st->Unget();
			return -1;
		}
		val = val * 16 + digit;
	}
	return val;
}

__attribute__((noinline))
static bool ParseJsonString(paf::string *out, JsonStream *st)
{
	for (;;) {
		int ch = st->Next();
		if (ch < 0x20) {
			st->Unget();
			return false;
		}
		if (ch == '"')
			return true;
		if (ch != '\\') {
			out->append(1u, static_cast<char>(ch));
			continue;
		}
		ch = st->Next();
		switch (ch) {
		case '"':  out->append(1u, '"'); break;
		case '\\': out->append(1u, '\\'); break;
		case '/':  out->append(1u, '/'); break;
		case 'b':  out->append(1u, '\b'); break;
		case 'f':  out->append(1u, '\f'); break;
		case 'n':  out->append(1u, '\n'); break;
		case 'r':  out->append(1u, '\r'); break;
		case 't':  out->append(1u, '\t'); break;
		case 'u': {
			int code = ParseJsonHex4(st);
			if (code == -1)
				return false;
			if (code >= 0xD800 && code <= 0xDFFF) {
				if (code >= 0xDC00)
					return false;
				if (st->Next() != '\\' || st->Next() != 'u') {
					st->Unget();
					return false;
				}
				int low = ParseJsonHex4(st);
				if (low < 0xDC00 || low > 0xDFFF)
					return false;
				code = (((code & 0x3FF) << 10) | (low & 0x3FF)) + 0x10000;
			}
			if (code < 0x80) {
				out->append(1u, static_cast<char>(code));
			} else if (code < 0x800) {
				out->append(1u, static_cast<char>((code >> 6) & 0x1F | 0xC0));
				out->append(1u, static_cast<char>(code & 0x3F | 0x80));
			} else if (code < 0x10000) {
				out->append(1u, static_cast<char>((code >> 12) & 0x0F | 0xE0));
				out->append(1u, static_cast<char>((code >> 6) & 0x3F | 0x80));
				out->append(1u, static_cast<char>(code & 0x3F | 0x80));
			} else {
				out->append(1u, static_cast<char>((code >> 18) & 0x07 | 0xF0));
				out->append(1u, static_cast<char>((code >> 12) & 0x3F | 0x80));
				out->append(1u, static_cast<char>((code >> 6) & 0x3F | 0x80));
				out->append(1u, static_cast<char>(code & 0x3F | 0x80));
			}
			break;
		}
		default:
			return false;
		}
	}
}

__attribute__((noinline))
static bool ParseJsonNumber(FlblJsonValue *out, JsonStream *st)
{
	paf::string buf;
	bool isFloat = false;
	for (;;) {
		int ch = st->Next();
		if (ch >= '0' && ch <= '9') {
			buf.append(1u, static_cast<char>(ch));
		} else if (ch == '-' || ch == '+' || ch == '.' || ch == 'e' || ch == 'E') {
			if (!buf.empty())
				isFloat = true;
			buf.append(1u, static_cast<char>(ch));
		} else {
			break;
		}
	}
	st->Unget();
	if (!isFloat) {
		const char *p = buf.c_str();
		if (*p == '-')
			++p;
		uint64_t val = 0;
		bool overflow = false;
		while (*p != '\0') {
			uint64_t next = val * 10 + static_cast<uint64_t>(*p - '0');
			if (val > next) {
				overflow = true;
				break;
			}
			val = next;
			++p;
		}
		if (!overflow) {
			if (buf.c_str()[0] == '-') {
				if ((val & 0x8000000000000000ULL) == 0) {
					out->SetType(FlblJsonValue::TYPE_INT64);
					out->m_value.intVal = -static_cast<int64_t>(val);
					return true;
				}
			} else {
				out->SetType(FlblJsonValue::TYPE_UINT64);
				out->m_value.uintVal = val;
				return true;
			}
		}
	}
	double d = sce_paf_atof(buf.c_str());
	out->SetType(FlblJsonValue::TYPE_DOUBLE);
	out->m_value.doubleVal = d;
	return true;
}

__attribute__((noinline))
static bool ParseJsonValue(FlblJsonValue *out, JsonStream *st);

__attribute__((noinline))
static bool ParseJsonArray(FlblJsonValue *out, JsonStream *st)
{
	out->SetType(FlblJsonValue::TYPE_LIST);
	int ch = st->SkipWs();
	if (ch == ']')
		return true;
	st->Unget();
	do {
		FlblJsonValue elem;
		out->m_value.listVal->push_back(elem);
		if (!ParseJsonValue(&out->m_value.listVal->back(), st))
			return false;
		ch = st->SkipWs();
	} while (ch == ',');
	if (ch != ']') {
		st->Unget();
		return false;
	}
	return true;
}

__attribute__((noinline))
static bool ParseJsonObject(FlblJsonValue *out, JsonStream *st)
{
	out->SetType(FlblJsonValue::TYPE_MAP);
	int ch = st->SkipWs();
	if (ch == '}')
		return true;
	st->Unget();
	paf::string key;
	do {
		ch = st->SkipWs();
		if (ch != '"') {
			st->Unget();
			return false;
		}
		if (!ParseJsonString(&key, st))
			return false;
		ch = st->SkipWs();
		if (ch != ':') {
			st->Unget();
			return false;
		}
		FlblJsonValue &slot = (*out->m_value.mapVal)[key];
		if (!ParseJsonValue(&slot, st))
			return false;
		key.clear();
		ch = st->SkipWs();
	} while (ch == ',');
	if (ch != '}') {
		st->Unget();
		return false;
	}
	return true;
}

static inline bool MatchJsonLiteral(JsonStream *st, const char *lit)
{
	while (*lit != '\0') {
		if (st->Next() != *lit) {
			st->Unget();
			return false;
		}
		++lit;
	}
	return true;
}

__attribute__((noinline))
static bool ParseJsonValue(FlblJsonValue *out, JsonStream *st)
{
	int ch = st->SkipWs();
	switch (ch) {
	case '{':
		return ParseJsonObject(out, st);
	case '[':
		return ParseJsonArray(out, st);
	case '"':
		out->SetType(FlblJsonValue::TYPE_STRING);
		return ParseJsonString(out->m_value.strVal, st);
	case 't':
		if (!MatchJsonLiteral(st, "rue"))
			return false;
		out->SetType(FlblJsonValue::TYPE_BOOL);
		out->m_value.boolVal = true;
		return true;
	case 'f':
		if (!MatchJsonLiteral(st, "alse"))
			return false;
		out->SetType(FlblJsonValue::TYPE_BOOL);
		out->m_value.boolVal = false;
		return true;
	case 'n':
		if (!MatchJsonLiteral(st, "ull"))
			return false;
		out->SetType(FlblJsonValue::TYPE_NULL);
		return true;
	default:
		if ((ch >= '0' && ch <= '9') || ch == '-') {
			st->Unget();
			return ParseJsonNumber(out, st);
		}
		st->Unget();
		return false;
	}
}

} /* namespace */

const FlblJsonValue &FlblJsonValue::operator[](size_t index) const
{
	if (m_type == TYPE_LIST && index < m_value.listVal->size()) {
		List::iterator it = m_value.listVal->begin();
		for (size_t i = 0; i < index; ++i)
			++it;
		return *it;
	}
	if (m_type == TYPE_MAP && index < m_value.mapVal->size()) {
		Map::iterator it = m_value.mapVal->begin();
		for (size_t i = 0; i < index; ++i)
			++it;
		return it->second;
	}
	return s_emptyJsonValue;
}

const FlblJsonValue &FlblJsonValue::operator[](const char *key) const
{
	paf::string keyStr(key);
	if (m_type != TYPE_MAP)
		return s_emptyJsonValue;
	Map::iterator it = m_value.mapVal->find(keyStr);
	if (it == m_value.mapVal->end())
		return s_emptyJsonValue;
	return it->second;
}

int FlblJsonValue::Parse(const char *data, size_t len)
{
	JsonMemCursor cursor;
	cursor.cur = data;
	cursor.end = data + len;

	JsonStream st;
	st.readByte = ReadJsonMemoryByte;
	st.ctx = &cursor;
	st.cur = -1;
	st.err = 0;
	st.unget = false;

	if (ParseJsonValue(this, &st))
		return 0;
	return (st.err < 0) ? st.err : (int)0xA0000101;
}
#endif /* NPP2_FLBL_JSON_ENABLE_PARSE */

} /* namespace npp2 */
