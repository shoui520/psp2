/*
 * tel_net_ctrl_adapter.h: the plugin's link to SceNetCtl's IPC callbacks
 * ("SceTelNetCtrlAdapter").
 */
#ifndef TEL_NET_CTRL_ADAPTER_H
#define TEL_NET_CTRL_ADAPTER_H

#include "tel_common.h"

namespace telephony {
namespace gui {
namespace common {

class TelNetCtrlAdapter {
public:
	static TelephonyResult Initialize();
	static TelephonyResult Terminate();
	static TelNetCtrlAdapter *GetInstance();

	/* wakes a caller waiting for SceNetCtl's answer, with "canceled" */
	TelephonyResult Abort();

private:
	static TelNetCtrlAdapter *s_instance;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_NET_CTRL_ADAPTER_H */
