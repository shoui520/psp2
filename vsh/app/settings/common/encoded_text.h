/*
 * A paf::common::EncodedString that sets itself up and cleans up after itself:
 * text in one encoding, read back in the other.
 */
#ifndef VSH_APP_SETTINGS_ENCODED_TEXT_H
#define VSH_APP_SETTINGS_ENCODED_TEXT_H

#include <common/encoded_string.h>

class EncodedText {
public:
	EncodedText()
	{
		ScePafMisc_D1E648EF(&m_text);
	}

	EncodedText(const char *utf8)
	{
		ScePafMisc_C11CB5E4(&m_text, utf8, paf::common::EncodedString::Encoding_Utf8);
	}

	EncodedText(const wchar_t *utf16)
	{
		ScePafMisc_DCBA2BD4(&m_text, utf16, paf::common::EncodedString::Encoding_Utf16);
	}

	EncodedText(const paf::string &utf8)
	{
		ScePafMisc_09BAD2FF(&m_text, utf8, paf::common::EncodedString::Encoding_Utf8);
	}

	EncodedText(const paf::wstring &utf16)
	{
		ScePafMisc_7709D1B2(&m_text, utf16, paf::common::EncodedString::Encoding_Utf16);
	}

	~EncodedText()
	{
		ScePafMisc_B45A7521(&m_text);
	}

	void set(const char *utf8)
	{
		ScePafMisc_86181366(&m_text, utf8, paf::common::EncodedString::Encoding_Utf8);
	}

	void set(const wchar_t *utf16)
	{
		ScePafMisc_6DBCED34(&m_text, utf16, paf::common::EncodedString::Encoding_Utf16);
	}

	void set(const paf::string &utf8)
	{
		ScePafMisc_E75B0F78(&m_text, utf8, paf::common::EncodedString::Encoding_Utf8);
	}

	void set(const paf::wstring &utf16)
	{
		ScePafMisc_EA362AC1(&m_text, utf16, paf::common::EncodedString::Encoding_Utf16);
	}

	/* the bytes of the UTF-8 text */
	SceSize utf8Size()
	{
		return ScePafMisc_40753A45(&m_text);
	}

	const char *utf8()
	{
		return ScePafMisc_A7C6AF5C(&m_text);
	}

	const wchar_t *utf16()
	{
		return ScePafMisc_53948F03(&m_text);
	}

	paf::wstring wstr() const
	{
		return ScePafMisc_1BE491D4(&m_text);
	}

private:
	EncodedText(const EncodedText &);
	EncodedText &operator=(const EncodedText &);

	paf::common::EncodedString m_text;
};

#endif /* VSH_APP_SETTINGS_ENCODED_TEXT_H */
