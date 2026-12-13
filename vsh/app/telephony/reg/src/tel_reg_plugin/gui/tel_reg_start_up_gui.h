/*
 * tel_reg_start_up_gui.h: TelRegStartUpGui, the page the 3G registration opens first: the
 * operator's icon over a message and an OK button that accepts.
 */
#ifndef TEL_REG_START_UP_GUI_H
#define TEL_REG_START_UP_GUI_H

#include <stdint.h>
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegStartUpGui : public telephony::gui::common::TelObservableImpl<TelRegGuiPage>,
			 public TelRegGuiEventPage<TelRegStartUpGui> {
public:
	TelRegStartUpGui();
	virtual ~TelRegStartUpGui();

	virtual void Open(void *param);
	virtual void Close();
	virtual void Update(void *param);
	virtual paf::IDParam GetPageId() const;
	virtual const EventHandler *GetEventTable();
	virtual TelRegStartUpGui *GetEventTarget();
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

#endif /* TEL_REG_START_UP_GUI_H */
