#include <manx/CookieJar.h>

#include <stdlib.h>
#include <string.h>

struct Cookie {
	struct Cookie *next;
	char *name;
	char *value;
	char *path;
	char *domain;
	long long expires;
	char *expirestr;
	bool tailmatch;
	char *version;
	char *maxage;
	bool secure;
	bool livecookie;
	bool httponly;
};

struct CookieInfo {
	struct Cookie *cookies;
	char *filename;
	bool running;
	long numcookies;
	bool newsession;
};

namespace Manx {

extern ::Cookie *Curl_cookie_add(struct CookieInfo *c, bool httpheader,
	char *lineptr, const char *domain, const char *path);
extern void Curl_cookie_clearall(struct CookieInfo *cookies);
extern char *get_netscape_format(const ::Cookie *co);

Cookie::Cookie()
	: m_cookieInfo(0)
	, m_netscapeCookie(0)
{
}

void *Cookie::operator new(size_t size)
{
	return malloc(size);
}

Cookie *Cookie::create(const char *cookieStr, const char *host, const char *path)
{
	if (!cookieStr)
		return 0;
	if (strlen(cookieStr) > 5000)
		return 0;

	char *line = strdup(cookieStr);
	if (!line)
		return 0;

	CookieInfo *info = (CookieInfo *)calloc(1, sizeof(CookieInfo));
	if (info)
		Curl_cookie_add(info, true, line, host, path);

	free(line);

	if (!info)
		return 0;

	if (info->numcookies != 1 || !info->cookies) {
		free(info);
		return 0;
	}

	char *netscape = get_netscape_format(info->cookies);
	if (!netscape) {
		free(info);
		return 0;
	}

	Cookie *cookie = new Cookie;
	if (cookie) {
		cookie->m_cookieInfo = info;
		cookie->m_netscapeCookie = netscape;
	} else {
		free(info);
		free(netscape);
	}
	return cookie;
}

const char *Cookie::name() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->name : 0;
}

const char *Cookie::value() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->value : 0;
}

const char *Cookie::path() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->path : 0;
}

const char *Cookie::domain() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->domain : 0;
}

const char *Cookie::expire() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->expirestr : 0;
}

const char *Cookie::maxAge() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->maxage : 0;
}

bool Cookie::secure() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->secure : false;
}

bool Cookie::httpOnly() const
{
	return (m_cookieInfo && m_cookieInfo->cookies) ? m_cookieInfo->cookies->httponly : false;
}

const char *Cookie::netscapeCookie() const
{
	return m_netscapeCookie;
}

Cookie::~Cookie()
{
	Curl_cookie_clearall(m_cookieInfo);
	free(m_cookieInfo);
	free(m_netscapeCookie);
}

void Cookie::operator delete(void *ptr)
{
	free(ptr);
}

} // namespace Manx
