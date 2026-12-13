/*
 * tel_shell_service_client_wrapper.h: the telephony service as SceTelReg and
 * tel_initial_check_plugin call it, through the shell service's telephony client.
 * Calls that complete asynchronously wait on the sync object.
 */
#ifndef TEL_SHELL_SERVICE_CLIENT_WRAPPER_H
#define TEL_SHELL_SERVICE_CLIENT_WRAPPER_H

#include "tel_common.h"
#include "tel_sync_object.h"

namespace telephony {
namespace gui {
namespace common {

class TelShellServiceClientWrapper : public TelObservable {
public:
	explicit TelShellServiceClientWrapper(TelSyncObject *syncObject);
	virtual ~TelShellServiceClientWrapper();

	TelephonyResult GetProductCode(int *productCode);

	/* wakes a caller waiting for the shell service's answer */
	TelephonyResult Abort();

private:
	TelSyncObject *m_syncObject;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_SHELL_SERVICE_CLIENT_WRAPPER_H */
