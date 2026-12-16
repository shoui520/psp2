#define SCE_WEB_PLUGIN_MINIMAL
#include "web_filtering_internal.h"

namespace SceWebCore {

WebPluginBase::WebPluginBase()
{
}

WebPluginBase::~WebPluginBase()
{
}

void WebPluginBase::GetModuleHandle(SceUID *outModId, void **outFuncTable)
{
	if (outModId != NULL)
		*outModId = m_modId;
	if (outFuncTable != NULL)
		*outFuncTable = m_funcTable;
}

void WebPluginBase::SetModuleHandle(SceUID modId, void *funcTable)
{
	m_modId = modId;
	m_funcTable = funcTable;
}

} /* namespace SceWebCore */
