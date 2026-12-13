/*
 * tel_reg_pin_input_gui.cpp: TelRegPinInputGui (SceTelReg 0x81026F70..0x81027407).
 */

#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include <thread/thread.h>
#include "tel_reg_pin_input_gui.h"
#include "tel_reg_gui_action.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the message pages of a wrong PIN and of a blocked PIN, and the error they show */
const uint32_t kPinIncorrectMessage = 0x8CC4D534;
const uint32_t kPukRequiredMessage = 0x445A88BC;
const int kPinMessageError = (int)0x805BECA6;
/* the message page while the SIM sets up */
const uint32_t kBusyMessage = 0x632B6733;
/* how the message pages come in and go out */
const int kMessagePageIn = 2;
const int kMessagePageOut = 2;
const int kLastMessagePageOut = 1;

/* what the visualizer answers for an entry it does not offer */
const int kNotSupported = -1;

} /* namespace */

/* 0x81026F70 */
TelRegPinInputGuiForInit::TelRegPinInputGuiForInit(paf::Plugin *plugin,
	TelRegGuiManager *guiManager)
	: TelPinPukAuthVis(plugin), m_guiManager(guiManager)
{
}

/* 0x81026F98 */
TelRegPinInputGuiForInit::~TelRegPinInputGuiForInit()
{
}

/* 0x81026FF4 */
int TelRegPinInputGuiForInit::InputPuk(int remain, paf::string *puk)
{
	return kNotSupported;
}

/* 0x81026FFA */
int TelRegPinInputGuiForInit::InputNewPin(paf::string *pin)
{
	return kNotSupported;
}

/* 0x81027000 */
int TelRegPinInputGuiForInit::InputNewPinAgain(paf::string *pin)
{
	return kNotSupported;
}

/* shows the message on the setup's message page until the user closes it */
inline void TelRegPinInputGuiForInit::ShowMessage(uint32_t messageId, int outTransition)
{
	TelEventList events;
	TelRegMessageGuiForInitParam param = { messageId, kPinMessageError, false,
		kMessagePageIn, outTransition };

	events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
		TelEventInfo(TEL_REG_GUI_EVENT_MESSAGE_CLOSED, -1, -1)));

	TelephonyResult ret;

	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	m_mutex.Lock();
	ret = m_eventCond.WaitForEvents(0, &events);
	m_mutex.Unlock();
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	if (ret.GetCode() != TEL_OK)
		TEL_TRACE("ShowMessage 0x%x\n", ret.GetCode());
}

/* 0x81027006 */
int TelRegPinInputGuiForInit::ShowPinIncorrect()
{
	ShowMessage(kPinIncorrectMessage, kMessagePageOut);
	return 0;
}

/* 0x81027174 */
int TelRegPinInputGuiForInit::ShowPinLockedNeedPuk()
{
	/* the PUK is not taken in the setup, the authentication ends here */
	ShowMessage(kPukRequiredMessage, kLastMessagePageOut);
	return kNotSupported;
}

/* 0x810272E6 */
int TelRegPinInputGuiForInit::ShowPukIncorrect()
{
	return kNotSupported;
}

/* 0x810272EC */
int TelRegPinInputGuiForInit::ShowPinMismatch()
{
	return kNotSupported;
}

/* 0x810272F2 */
int TelRegPinInputGuiForInit::ShowCannotUnlockPin()
{
	return kNotSupported;
}

/* 0x810272F8 */
int TelRegPinInputGuiForInit::ShowWait()
{
	TelRegMessageGuiForInitParam param = { kBusyMessage, 0, true, kMessagePageIn,
		kLastMessagePageOut };

	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	return 0;
}

/* 0x8102734C */
int TelRegPinInputGuiForInit::CloseWait()
{
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	return 0;
}

/* 0x81027362 */
int TelRegPinInputGuiForInit::ShowError(int error)
{
	return kNotSupported;
}

/* 0x81027384 */
TelRegPinInputGui::TelRegPinInputGui(paf::Plugin *plugin)
	: TelPinPukAuthVis(plugin)
{
}

/* 0x8102739C */
TelRegPinInputGui::~TelRegPinInputGui()
{
}

/* 0x810273D8: a PUK is not taken here, the user only learns that one is needed */
int TelRegPinInputGui::InputPuk(int remain, paf::string *puk)
{
	TelPinPukAuthVis::ShowPinLockedNeedPuk();
	return kNotSupported;
}

/* 0x810273E4 */
int TelRegPinInputGui::ShowPinLockedNeedPuk()
{
	TelPinPukAuthVis::ShowPinLockedNeedPuk();
	return kNotSupported;
}

/* 0x810273F0 */
int TelRegPinInputGui::InputNewPin(paf::string *pin)
{
	return kNotSupported;
}

/* 0x810273F6 */
int TelRegPinInputGui::InputNewPinAgain(paf::string *pin)
{
	return kNotSupported;
}

/* 0x810273FC */
int TelRegPinInputGui::ShowPukIncorrect()
{
	return kNotSupported;
}

/* 0x81027402 */
int TelRegPinInputGui::ShowPinMismatch()
{
	return kNotSupported;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
