#include "web_filtering_internal.h"

namespace SceWebCore {

static const char *g_allowedHosts[2] = {
	"psvitareg.trendmicro.com",
	"psvita.trendsecure.com",
};

WebFilteringJSExtObjectFactory::WebFilteringJSExtObjectFactory()
	: VitaJSExtObjectFactory("WebFiltering", &CreateObjectInstance, 0)
{
}

int32_t WebFilteringJSExtObjectFactory::GetAllowedHostCount(void)
{
	return 2;
}

const char *WebFilteringJSExtObjectFactory::GetAllowedHost(int32_t index)
{
	return g_allowedHosts[index];
}

int32_t WebFilteringJSExtObjectFactory::IsUrlAllowed(ICEUrl *url)
{
	if (url == NULL)
		return 0;

	int32_t schemeOk = 0;
	{
		CERefPtr<ICEUrl> urlRef(url);
		int32_t scheme = 0;

		if (urlRef->GetScheme(&scheme) != 0)
			return 0;
		if (scheme == 2 || scheme == 3)
			schemeOk = 1;
	}

	if (!schemeOk)
		return 0;

	VitaCertInfo *cert = FindCertByUrl(url);
	if (cert == NULL || cert->flags != 0)
		return 0;
	if (!CheckUrlHost(url, NULL))
		return 0;
	if (!CheckCertAttribute(url, "organizationName", "Trend Micro Inc."))
		return 0;
	if (!CheckCertAttribute(url, "organizationalUnitName", "US BU"))
		return 0;
	if (!CheckCertAttribute(url, "localityName", "Cupertino"))
		return 0;

	return 1;
}

VitaJSExtObject *WebFilteringJSExtObjectFactory::CreateObjectInstance(void)
{
	return new WebFilteringJSExtObject();
}

} /* namespace SceWebCore */
