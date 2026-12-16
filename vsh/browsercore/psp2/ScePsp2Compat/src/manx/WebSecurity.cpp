#include <manx/WebSecurity.h>
#include <string.h>

extern "C" {
const char *SceWebFiltering_1CF343FB(void);
int SceWebFiltering_4A917646(unsigned int featureFlags);
int SceWebFiltering_8843F0EA(void);
int SceWebFiltering_4E75F547(int isMainResource, const char *url, char *outUrl, int outUrlSize, int *outUrlLen, int *outAllow);
int SceWebFiltering_DB3F1F97(const char *headers, size_t headersLen, const char *body, size_t bodyLen, const char *url, char *outUrl, int outUrlSize, int *outUrlLen);
}

namespace Manx {

namespace WebSecurity {

void init()
{
}

const char *userAgent()
{
	return SceWebFiltering_1CF343FB();
}

int setWebSecurityEnabled(bool enable)
{
	if (enable)
		return SceWebFiltering_4A917646(1);
	return SceWebFiltering_4A917646(0x80000001u);
}

int activatedStatus()
{
	return SceWebFiltering_8843F0EA();
}

bool convertURL(bool isMainResource, const char *url, char *outUrl, int outUrlSize, int *outUrlLen, bool &skipEval)
{
	int allow = 0;
	int ret = SceWebFiltering_4E75F547(isMainResource, url, outUrl, outUrlSize, outUrlLen, &allow);
	if (allow > 0 || ret != 0) {
		skipEval = true;
		return true;
	}
	skipEval = false;
	return false;
}

bool filterReturnURL(const char *headers, const char *body, const char *url, char *outUrl, int outUrlSize, int *outUrlLen, bool &showPage)
{
	size_t headersLen = 0;
	if (headers)
		headersLen = strlen(headers);
	size_t bodyLen = 0;
	if (body)
		bodyLen = strlen(body);
	showPage = (SceWebFiltering_DB3F1F97(headers, headersLen, body, bodyLen, url, outUrl, outUrlSize, outUrlLen) == 2);
	return true;
}

const char *getBlockedPageOnFilterProxyURL()
{
	return 0;
}

bool isBlockedPageOnFilterProxy(long, long, long)
{
	return false;
}

bool isBlockPageResourceURL(const char *)
{
	return false;
}

bool isUnblockedDomain(const char *)
{
	return false;
}

} // namespace WebSecurity

} // namespace Manx
