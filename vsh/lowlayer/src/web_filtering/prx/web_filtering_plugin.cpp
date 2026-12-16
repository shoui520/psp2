#define SCE_WEB_PLUGIN_MINIMAL
#include "web_filtering_internal.h"

namespace SceWebCore {

WebFilteringPlugin::~WebFilteringPlugin()
{
}

int32_t WebFilteringPlugin::QueryInterface(uint32_t iid, void **outInterface)
{
	if (iid == CE_IID_JS_EXT_PLUGIN) {
		*outInterface = new WebFilteringJSExtPlugin();
		return 0;
	}
	*outInterface = NULL;
	return -1;
}

} /* namespace SceWebCore */

extern "C" {

int32_t WebPlugin_9F9213AF(SceWebCore::IWebPlugin **outPlugin)
{
	if (outPlugin == NULL)
		return -6;
	SceWebCore::WebFilteringPlugin *plugin = new SceWebCore::WebFilteringPlugin();
	if (plugin == NULL)
		return -7;
	*outPlugin = plugin;
	return 0;
}

void WebPlugin_8F78AB7C(SceWebCore::IWebPlugin *plugin)
{
	delete plugin;
}

} /* extern "C" */
