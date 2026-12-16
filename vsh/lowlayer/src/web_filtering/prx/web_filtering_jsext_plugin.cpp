#include "web_filtering_internal.h"

namespace SceWebCore {

WebFilteringJSExtPlugin::WebFilteringJSExtPlugin()
	: m_refCount(0)
{
}

WebFilteringJSExtPlugin::~WebFilteringJSExtPlugin()
{
}

void WebFilteringJSExtPlugin::Initialize(void)
{
	++m_refCount;
}

void WebFilteringJSExtPlugin::Finalize(void)
{
	if (m_refCount == 0 || --m_refCount == 0)
		delete this;
}

VitaJSExtObjectFactory *WebFilteringJSExtPlugin::GetFactory(void)
{
	return new WebFilteringJSExtObjectFactory();
}

} /* namespace SceWebCore */
