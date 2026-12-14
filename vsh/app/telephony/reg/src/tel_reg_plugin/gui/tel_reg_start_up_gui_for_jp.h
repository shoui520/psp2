/*
 * tel_reg_start_up_gui_for_jp.h: TelRegStartUpGuiForJp, the page the Japanese registration
 * opens first: the operator's icon on an OK button, and a text box that opens the APN list.
 */
#ifndef TEL_REG_START_UP_GUI_FOR_JP_H
#define TEL_REG_START_UP_GUI_FOR_JP_H

#include <stdint.h>
#include "tel_observable_impl.h"
#include "tel_reg_apn_list_dialog.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegStartUpGuiForJp : public telephony::gui::common::TelObservableImpl<TelRegGuiPage>,
			      public TelRegGuiEventPage<TelRegStartUpGuiForJp>,
			      public TelRegApnListDialogListener {
public:
	TelRegStartUpGuiForJp();
	virtual ~TelRegStartUpGuiForJp();

	virtual void Open(void *param);
	virtual void Close();
	/* the APNs listed again */
	virtual void Update(void *param);
	virtual paf::IDParam GetPageId() const;
	virtual const EventHandler *GetEventTable();
	virtual TelRegStartUpGuiForJp *GetEventTarget();
	/* the APN picked: its contract's name put in the text box, the observers told */
	virtual void OnApnListPushed(const TelObjectList<TelOperatorApnInfo> &apnList);
	virtual int32_t RunJob(uint32_t jobId);
	virtual void OnJobFinished(int32_t result, uint32_t jobId);

private:
	/* the text box: the APN list opened over the page, or the observers told there is
	   none */
	void OnApnTextBoxTapped(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the OK button: the observers told the user accepted */
	void OnOkButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the jobs' work: the APNs the SIM may use listed, the current one's name put in the
	   text box; and the first operator profile's icon put on the OK button */
	int32_t UpdateJpApnList(uint32_t jobId);
	int32_t ShowOperatorIcon(uint32_t jobId);

	/* the APNs the list offers, and the current one */
	TelObjectList<TelOperatorApnInfo> m_apnList;
	TelOperatorApnInfo m_currentApn;
	/* the APN list's handle while it is open, else -1 */
	int32_t m_apnListHandle;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_START_UP_GUI_FOR_JP_H */
