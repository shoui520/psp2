#ifndef MANX_WEB_SECURITY_H
#define MANX_WEB_SECURITY_H

namespace Manx {

namespace WebSecurity {

void init();
const char *userAgent();
int setWebSecurityEnabled(bool enable);
int activatedStatus();
bool convertURL(bool isMainResource, const char *url, char *outUrl, int outUrlSize, int *outUrlLen, bool &skipEval);
bool filterReturnURL(const char *headers, const char *body, const char *url, char *outUrl, int outUrlSize, int *outUrlLen, bool &showPage);
const char *getBlockedPageOnFilterProxyURL();
bool isBlockedPageOnFilterProxy(long httpCode, long connectCode, long curlResult);
bool isBlockPageResourceURL(const char *url);
bool isUnblockedDomain(const char *url);

} // namespace WebSecurity

} // namespace Manx

#endif /* MANX_WEB_SECURITY_H */
