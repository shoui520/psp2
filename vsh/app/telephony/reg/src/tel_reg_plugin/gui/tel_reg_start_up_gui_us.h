/*
 * tel_reg_start_up_gui_us.h: TelRegStartUpGuiUsUs, the page the US registration opens first:
 * the operator's icon over its own message and OK button.
 */
#ifndef TEL_REG_START_UP_GUI_US_H
#define TEL_REG_START_UP_GUI_US_H

#include <stdint.h>
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegStartUpGuiUs : public telephony::gui::common::TelObservableImpl<TelRegGuiPage>,
			 public TelRegGuiEventPage<TelRegStartUpGuiUs> {
public:
	TelRegStartUpGuiUs();
	virtual ~TelRegStartUpGuiUs();

	virtual void Open(void *param);
	virtual void Close();
	virtual void Update(void *param);
	virtual paf::IDParam GetPageId() const;
	virtual const EventHandler *GetEventTable();
	virtual TelRegStartUpGuiUs *GetEventTarget();
	virtual int32_t RunJob(uint32_t jobId);
	virtual void OnJobFinished(int32_t result, uint32_t jobId);

private:
	/* the job's work: the first operator profile's icon put on the page, the OK button
	   taken, the page shown */
	int32_t ShowOperatorIcon(uint32_t jobId);
	/* the OK button: the observers told the user accepted */
	void OnOkButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_START_UP_GUI_US_H */
