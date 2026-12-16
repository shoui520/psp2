/*
 * SceStoreCheckoutPlugin: secure-wiping string helpers & UTF-8/UTF-16 conversion
 * (0x8100BDA4..0x8100C0BB).
 */
#ifndef STORE_CHECKOUT_STRING_H
#define STORE_CHECKOUT_STRING_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>

class CheckoutSecureString {
public:
	explicit CheckoutSecureString(const paf::string &src);
	CheckoutSecureString(const CheckoutSecureString &other);
	virtual ~CheckoutSecureString();

	CheckoutSecureString &operator=(const paf::string &src);
	CheckoutSecureString &operator=(const CheckoutSecureString &other);

	const char *c_str() const { return m_buf; }
	size_t length() const { return m_len; }

private:
	char *m_buf;
	size_t m_len;
};

class CheckoutSecureWString {
public:
	explicit CheckoutSecureWString(const paf::wstring &src);
	CheckoutSecureWString(const CheckoutSecureWString &other);
	virtual ~CheckoutSecureWString();

	CheckoutSecureWString &operator=(const paf::wstring &src);

	const wchar_t *c_str() const { return m_buf; }
	size_t length() const { return m_len; }

private:
	wchar_t *m_buf;
	size_t m_len;
};

extern char g_checkoutCountryCode[3];
extern char g_checkoutLanguageCode[6];

int CheckoutSetCountryAndLanguage(const char *country, const char *language);
paf::wstring CheckoutUtf8ToWstring(const paf::string &utf8);

#endif
