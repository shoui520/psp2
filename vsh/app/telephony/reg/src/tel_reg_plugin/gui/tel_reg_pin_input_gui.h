/*
 * tel_reg_pin_input_gui.h: TelRegPinInputGui, SceTelReg's visualizer of the PIN and PUK
 * entry.
 */
#ifndef TEL_REG_PIN_INPUT_GUI_H
#define TEL_REG_PIN_INPUT_GUI_H

#include "tel_pin_puk_auth.h"
#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

/* the visualizer of the settings' registration: the PIN only, a PUK sends the user to
   the operator */
class TelRegPinInputGui : public telephony::gui::common::TelPinPukAuthVis {
public:
	explicit TelRegPinInputGui(paf::Plugin *plugin);
	virtual ~TelRegPinInputGui();

	virtual int InputPuk(int remain, paf::string *puk);
	virtual int ShowPinLockedNeedPuk();
	virtual int InputNewPin(paf::string *pin);
	virtual int InputNewPinAgain(paf::string *pin);
	virtual int ShowPukIncorrect();
	virtual int ShowPinMismatch();
};

/* the initial setup's visualizer, which shows the results and the wait on its own
   message page */
class TelRegPinInputGuiForInit : public telephony::gui::common::TelPinPukAuthVis,
				 public TelObserver {
public:
	TelRegPinInputGuiForInit(paf::Plugin *plugin, TelRegGuiManager *guiManager);
	virtual ~TelRegPinInputGuiForInit();

	virtual int InputPuk(int remain, paf::string *puk);
	virtual int InputNewPin(paf::string *pin);
	virtual int InputNewPinAgain(paf::string *pin);
	virtual int ShowPinIncorrect();
	virtual int ShowPinLockedNeedPuk();
	virtual int ShowPukIncorrect();
	virtual int ShowPinMismatch();
	virtual int ShowCannotUnlockPin();
	virtual int ShowWait();
	virtual int CloseWait();
	virtual int ShowError(int error);

	virtual void OnNotify(const TelEventInfo &event) { m_eventCond.OnEvent(event); }

private:
	void ShowMessage(uint32_t messageId, int outTransition);

	TelRegGuiManager *m_guiManager;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_PIN_INPUT_GUI_H */
