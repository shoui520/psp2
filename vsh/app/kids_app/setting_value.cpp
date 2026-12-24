/*
 * SettingValue (setting_value.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <common/char_encoding.h>
#include "kids_app_util.h"
#include "setting_value.h"

using namespace paf;

SettingValue::SettingValue() : m_type(TYPE_INT), m_int(0)
{
}

int32_t SettingValue::ToInt() const
{
	switch (m_type) {
	case TYPE_BOOL:
		return m_int != 0 ? 1 : 0;
	case TYPE_INT:
	case TYPE_INT64:
		return (int32_t)m_int;
	case TYPE_FLOAT:
		return (int32_t)m_float;
	case TYPE_STRING:
		return sce_paf_atoi(m_string.c_str());
	case TYPE_WSTRING: {
		string text;

		common::Utf16ToUtf8(m_wstring, &text);
		return sce_paf_atoi(text.c_str());
	}
	default:
		return 0;
	}
}

int64_t SettingValue::ToInt64() const
{
	switch (m_type) {
	case TYPE_BOOL:
		return m_int != 0 ? 1 : 0;
	case TYPE_INT:
	case TYPE_INT64:
		return m_int;
	case TYPE_FLOAT:
		return (int64_t)m_float;
	case TYPE_STRING:
		return sce_paf_atoll(m_string.c_str());
	case TYPE_WSTRING: {
		string text;

		common::Utf16ToUtf8(m_wstring, &text);
		return sce_paf_atoll(text.c_str());
	}
	default:
		return 0;
	}
}

/* the text in UTF-8 */
static inline string ToNarrow(const wstring &text)
{
	string narrow;

	common::Utf16ToUtf8(text, &narrow);
	return narrow;
}

string SettingValue::ToString() const
{
	switch (m_type) {
	case TYPE_BOOL:
		return string(m_int != 0 ? "true" : "false");
	case TYPE_INT: {
		char text[64];

		sce_paf_snprintf(text, sizeof(text), "%lld", (int64_t)(int32_t)m_int);
		return string(text);
	}
	case TYPE_INT64: {
		char text[64];

		sce_paf_snprintf(text, sizeof(text), "%lld", m_int);
		return string(text);
	}
	case TYPE_FLOAT:
		return string("");
	case TYPE_STRING:
		return m_string;
	case TYPE_WSTRING:
		return ToNarrow(m_wstring);
	default:
		return string("");
	}
}

wstring SettingValue::ToWString() const
{
	switch (m_type) {
	case TYPE_BOOL:
		return wstring(m_int != 0 ? L"true" : L"false");
	case TYPE_INT: {
		char text[64];

		sce_paf_snprintf(text, sizeof(text), "%lld", (int64_t)(int32_t)m_int);
		return ToWide(string(text));
	}
	case TYPE_INT64: {
		char text[64];

		sce_paf_snprintf(text, sizeof(text), "%lld", m_int);
		return ToWide(string(text));
	}
	case TYPE_FLOAT:
		return wstring(L"");
	case TYPE_STRING:
		return ToWide(m_string);
	case TYPE_WSTRING:
		return m_wstring;
	default:
		return wstring(L"");
	}
}

void SettingValue::Set(int32_t value)
{
	m_type = TYPE_INT;
	m_int = value;
}

SettingValue &SettingValue::operator=(const string &value)
{
	m_type = TYPE_STRING;
	m_string = value;
	return *this;
}
