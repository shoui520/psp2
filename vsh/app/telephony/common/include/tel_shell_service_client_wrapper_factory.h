/*
 * tel_shell_service_client_wrapper_factory.h: the one TelShellServiceClientWrapper of
 * the plugin.
 */
#ifndef TEL_SHELL_SERVICE_CLIENT_WRAPPER_FACTORY_H
#define TEL_SHELL_SERVICE_CLIENT_WRAPPER_FACTORY_H

#include "tel_shell_service_client_wrapper.h"

namespace telephony {
namespace gui {
namespace common {

class TelShellServiceClientWrapperFactory {
public:
	static TelephonyResult CreateInstance(TelSyncObject *syncObject);
	static TelephonyResult DestroyInstance();
	static TelShellServiceClientWrapper *GetInstance();

private:
	static TelShellServiceClientWrapper *s_instance;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_SHELL_SERVICE_CLIENT_WRAPPER_FACTORY_H */
