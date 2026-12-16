#include "vita_jsextobj_internal.h"

namespace SceWebCore {

static CEJSPrivilegeExtObjectWrapper *g_privilegeExtInstance = NULL;

int32_t CEJSPrivilegeExtObjectGetEntryPoint(int32_t reserved,
                                            ICEJSPrivilegeExtObject **outObj)
{
	(void)reserved;
	if (outObj == NULL)
		return CE_E_INVALIDARG;

	if (g_privilegeExtInstance == NULL)
		g_privilegeExtInstance = new CEJSPrivilegeExtObjectWrapper();

	if (g_privilegeExtInstance == NULL)
		return CE_E_OUTOFMEMORY;

	ICEJSPrivilegeExtObject *iface = g_privilegeExtInstance->GetInterface();
	*outObj = iface;
	iface->AddRef();
	return CE_S_OK;
}

} /* namespace SceWebCore */
