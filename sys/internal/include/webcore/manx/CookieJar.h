#ifndef MANX_COOKIE_JAR_H
#define MANX_COOKIE_JAR_H

#include <stddef.h>

struct CookieInfo;

namespace Manx {

class Cookie {
public:
	Cookie();
	~Cookie();

	static void *operator new(size_t size);
	static void operator delete(void *ptr);

	static Cookie *create(const char *cookieStr, const char *host, const char *path);

	const char *name() const;
	const char *value() const;
	const char *path() const;
	const char *domain() const;
	const char *expire() const;
	const char *maxAge() const;
	bool secure() const;
	bool httpOnly() const;
	const char *netscapeCookie() const;

private:
	CookieInfo *m_cookieInfo;
	char *m_netscapeCookie;
};

} // namespace Manx

#endif /* MANX_COOKIE_JAR_H */
