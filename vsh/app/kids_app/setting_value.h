/*
 * A setting's value: a number, a truth value or a string, read as whichever is asked for.
 * Names ours.
 */
#ifndef SETTING_VALUE_H
#define SETTING_VALUE_H

#include <stdint.h>
#include <std/string>

class SettingValue {
public:
	enum Type {
		TYPE_INT = 0,
		TYPE_INT64 = 1,
		TYPE_FLOAT = 2,
		TYPE_BOOL = 3,
		TYPE_STRING = 4,
		TYPE_WSTRING = 5
	};

	SettingValue();

	int32_t ToInt() const;
	int64_t ToInt64() const;
	paf::string ToString() const;
	paf::wstring ToWString() const;

	void Set(int32_t value);
	SettingValue &operator=(const paf::string &value);

	Type m_type;
	union {
		int64_t m_int;
		float m_float;
	};
	paf::string m_string;
	paf::wstring m_wstring;
};

#endif
