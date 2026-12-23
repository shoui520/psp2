#include <common/char_encoding.h>
#include "signin_ext_internal.h"
#include <std/string.h>

TextInputField::TextInputField(int32_t maxLen, int32_t fieldType)
	: m_maxLen(maxLen), m_length(0), m_fieldType(fieldType)
{
	SceSize bytes = (SceSize)(2 * (maxLen + 1));
	m_buf = new wchar_t[maxLen + 1];
	sce_paf_memset(m_buf, 0, bytes);
}

TextInputField::~TextInputField()
{
	if (m_buf != NULL) {
		if (m_fieldType == 7)
			sce_paf_memset(m_buf, 0, (SceSize)(2 * m_maxLen + 2));
		delete[] m_buf;
	}
}

void TextInputField::SetWide(const wchar_t *src)
{
	if (src != NULL) {
		sce_paf_wcsncpy(m_buf, src, m_maxLen);
		m_length = (int32_t)sce_paf_wcslen(m_buf);
	} else {
		m_buf[0] = L'\0';
		m_length = 0;
	}
}

void TextInputField::ToUtf8(paf::string *out) const
{
	paf::common::Utf16ToUtf8(m_buf, out);
}

void TextInputField::SetUtf8(const char *src)
{
	paf::wstring wide;
	paf::common::Utf8ToUtf16(src, &wide);
	SetWide(wide.c_str());
}
