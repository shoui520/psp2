/*
 * SceStoreCheckoutPlugin: secure-wiping string helpers & UTF-8/UTF-16 conversion
 * (0x8100BDA4..0x8100C0BB).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <std/ctype.h>
#include <common/encoded_string.h>
#include "checkout_string.h"

char g_checkoutCountryCode[3];
char g_checkoutLanguageCode[6];

CheckoutSecureString::CheckoutSecureString(const paf::string &src)
	: m_buf(NULL), m_len(0)
{
	size_t len = src.size();
	const char *data = src.c_str();
	m_buf = new char[len + 1];
	if (m_buf != NULL) {
		sce_paf_memcpy(m_buf, data, len + 1);
		m_len = len;
	}
}

CheckoutSecureString::CheckoutSecureString(const CheckoutSecureString &other)
	: m_buf(NULL), m_len(0)
{
	size_t len = other.m_len;
	const char *data = other.m_buf;
	m_buf = new char[len + 1];
	if (m_buf != NULL) {
		sce_paf_memcpy(m_buf, data, len + 1);
		m_len = len;
	}
}

CheckoutSecureString::~CheckoutSecureString()
{
	if (m_buf != NULL) {
		sce_paf_memset(m_buf, 0, m_len + 1);
		delete[] m_buf;
	}
}

CheckoutSecureString &CheckoutSecureString::operator=(const paf::string &src)
{
	size_t len = src.size();
	const char *data = src.c_str();
	if (m_buf != NULL) {
		sce_paf_memset(m_buf, 0, m_len + 1);
		delete[] m_buf;
		m_buf = NULL;
		m_len = 0;
	}
	m_buf = new char[len + 1];
	if (m_buf != NULL) {
		sce_paf_memcpy(m_buf, data, len + 1);
		m_len = len;
	}
	return *this;
}

CheckoutSecureString &CheckoutSecureString::operator=(const CheckoutSecureString &other)
{
	size_t len = other.m_len;
	const char *data = other.m_buf;
	if (m_buf != NULL) {
		sce_paf_memset(m_buf, 0, m_len + 1);
		delete[] m_buf;
		m_buf = NULL;
		m_len = 0;
	}
	m_buf = new char[len + 1];
	if (m_buf != NULL) {
		sce_paf_memcpy(m_buf, data, len + 1);
		m_len = len;
	}
	return *this;
}

CheckoutSecureWString::CheckoutSecureWString(const paf::wstring &src)
	: m_buf(NULL), m_len(0)
{
	size_t len = src.size();
	const wchar_t *data = src.c_str();
	m_buf = new wchar_t[len + 1];
	if (m_buf != NULL) {
		sce_paf_memcpy(m_buf, data, (len + 1) * sizeof(wchar_t));
		m_len = len;
	}
}

CheckoutSecureWString::CheckoutSecureWString(const CheckoutSecureWString &other)
	: m_buf(NULL), m_len(0)
{
	size_t len = other.m_len;
	const wchar_t *data = other.m_buf;
	m_buf = new wchar_t[len + 1];
	if (m_buf != NULL) {
		sce_paf_memcpy(m_buf, data, (len + 1) * sizeof(wchar_t));
		m_len = len;
	}
}

CheckoutSecureWString::~CheckoutSecureWString()
{
	if (m_buf != NULL) {
		sce_paf_memset(m_buf, 0, (m_len + 1) * sizeof(wchar_t));
		delete[] m_buf;
	}
}

CheckoutSecureWString &CheckoutSecureWString::operator=(const paf::wstring &src)
{
	size_t len = src.size();
	const wchar_t *data = src.c_str();
	if (m_buf != NULL) {
		sce_paf_memset(m_buf, 0, (m_len + 1) * sizeof(wchar_t));
		delete[] m_buf;
		m_buf = NULL;
		m_len = 0;
	}
	m_buf = new wchar_t[len + 1];
	if (m_buf != NULL) {
		sce_paf_memcpy(m_buf, data, (len + 1) * sizeof(wchar_t));
		m_len = len;
	}
	return *this;
}

int CheckoutSetCountryAndLanguage(const char *country, const char *language)
{
	for (size_t i = 0; i < 3; ++i) {
		if (i < 2)
			g_checkoutCountryCode[i] = (char)sce_paf_tolower(country[i]);
		else
			g_checkoutCountryCode[i] = '\0';
	}
	sce_paf_strlcpy(g_checkoutLanguageCode, language, 6);
	return 0;
}

paf::wstring CheckoutUtf8ToWstring(const paf::string &utf8)
{
	paf::common::EncodedString enc;
	ScePafMisc_09BAD2FF(&enc, utf8, 1);
	paf::wstring result(ScePafMisc_53948F03(&enc));
	ScePafMisc_B45A7521(&enc);
	return result;
}
