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
static void DefaultJsonEmit(paf::string *out, void *ctx)
{
	(void)out;
	(void)ctx;
}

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
void FlblJsonValue::SetObject(const Map &obj)
{
	SetType(TYPE_MAP);
	Map copy(obj);
	m_value.mapVal->swap(copy);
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
		Map copy(*src);
		m_value.mapVal->swap(copy);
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

/* 0x8102201e */
FlblJsonValue &FlblJsonValue::operator=(const FlblJsonValue &other)
{
	CopyFrom(other);
	return *this;
}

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

} /* namespace npp2 */
