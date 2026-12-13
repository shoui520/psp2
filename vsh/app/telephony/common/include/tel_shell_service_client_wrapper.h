/*
 * tel_shell_service_client_wrapper.h: the telephony service as SceTelReg and
 * tel_initial_check_plugin call it, through the shell service's telephony client.
 * Calls that complete asynchronously wait on the sync object; the service's logic
 * events reach the observers and the sync object as telephony events.
 */
#ifndef TEL_SHELL_SERVICE_CLIENT_WRAPPER_H
#define TEL_SHELL_SERVICE_CLIENT_WRAPPER_H

#include "tel_common.h"
#include "tel_observable_impl.h"
#include "tel_sync_object.h"
#include "telephony_internal.h"

namespace telephony {
namespace gui {
namespace common {

class TelShellServiceClientWrapper : public TelObservableImpl<TelObservableInterface> {
public:
	/* the wrapper owns the sync object */
	explicit TelShellServiceClientWrapper(TelSyncObjectInterface *syncObject);
	virtual ~TelShellServiceClientWrapper();

	TelephonyResult GetProductCode(int *productCode);

	/* wakes a caller waiting for the shell service's answer */
	TelephonyResult Abort();

	/* the sceTelephonyInternal callbacks; arg is the wrapper */
	static void OnGeneralLogicEvent(const SceTelephonyInternalGeneralLogicEvent *logicEvent,
					void *arg);
	static void OnSmsLogicEvent(const SceTelephonyInternalSmsLogicEvent *logicEvent, void *arg);

private:
	void NotifyLogicEvent(const TelEventInfo &logicEvent, const SceUInt64 *messageId);

	TelSyncObjectInterface *m_syncObject;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_SHELL_SERVICE_CLIENT_WRAPPER_H */
