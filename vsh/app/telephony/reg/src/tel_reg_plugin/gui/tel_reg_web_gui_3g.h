/*
 * tel_reg_web_gui_3g.h: TelRegWebGui3g, the 3G registration site's page: once the operator's
 * confirmation SMS arrives and the site lets go of the connection, it tells the user the
 * activation went through and closes.
 */
#ifndef TEL_REG_WEB_GUI_3G_H
#define TEL_REG_WEB_GUI_3G_H

#include <stdint.h>
#include "tel_common.h"
#include "tel_reg_web_gui.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegWebGui3g : public TelRegWebGui, public telephony::TelObserver {
public:
	TelRegWebGui3g();
	virtual ~TelRegWebGui3g();

	virtual int32_t RunJob(uint32_t jobId);
	virtual void OnJobFinished(int32_t result, uint32_t jobId);
	virtual void Close();
	virtual void OnLoadFinished(paf::ui::WebView *view, int state);
	/* the shell service's events, and the congratulations dialog's buttons */
	virtual void OnNotify(const TelEventInfo &event);

private:
	/* the congratulations dialog opened, on the job's thread */
	TelephonyResult ShowCongratulationsDialog(uint32_t jobId);

	/* the congratulations dialog */
	int32_t m_dialogId;
	/* the operator's confirmation SMS arrived */
	bool m_smsReceived;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_WEB_GUI_3G_H */
