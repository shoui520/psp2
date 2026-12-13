/*
 * tel_reg_message_gui.h: TelRegMessageGui, the page that shows a message: with a button
 * when it has a label for one, with the busy indicator while the GUI action works.
 */
#ifndef TEL_REG_MESSAGE_GUI_H
#define TEL_REG_MESSAGE_GUI_H

#include <stdint.h>
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_action.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegMessageGui : public TelRegGuiEventPage<TelRegMessageGui>,
			 public telephony::gui::common::TelObservableImpl<TelRegGuiPage> {
public:
	TelRegMessageGui();
	virtual ~TelRegMessageGui();

	virtual paf::IDParam GetPageId() const;
	/* the message, the button and the busy indicator set up as the page was opened with */
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual const EventHandler *GetEventTable();
	virtual TelRegMessageGui *GetEventTarget();
	virtual void Open(void *param);
	virtual void Close();
	virtual void Update(void *param);
	/* the button: the observers told the message was closed */
	virtual void OnButtonDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the observers told the message was canceled */
	virtual void OnCancel(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);

protected:
	/* what the page was opened with */
	TelRegMessageGuiParam m_param;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_MESSAGE_GUI_H */
