/*
 * tel_reg_gui_factory.cpp: the page factories (3.650.011-CEX: 0x8100456C..0x81004B9F).
 */
#include <stddef.h>
#include "tel_reg_gui_factory.h"
#include "tel_reg_3g_start_gui.h"
#include "tel_reg_message_gui.h"
#include "tel_reg_message_gui_initial_setup.h"
#include "tel_reg_no_sim_error_gui.h"
#include "tel_reg_start_up_gui.h"
#include "tel_reg_start_up_gui_for_default.h"
#include "tel_reg_start_up_gui_for_jp.h"
#include "tel_reg_start_up_gui_for_open_sim.h"
#include "tel_reg_start_up_gui_init_att.h"
#include "tel_reg_start_up_gui_init_dcm.h"
#include "tel_reg_start_up_gui_us.h"
#include "tel_reg_web_gui.h"
#include "tel_reg_web_gui_3g.h"
#include "tel_reg_web_gui_for_init.h"
#include "tel_reg_web_gui_for_init_3g.h"
#include "tel_reg_web_gui_us.h"

namespace telephony {
namespace reg {
namespace gui {

/* 0x8100456C */
TelRegGuiFactory3g::TelRegGuiFactory3g()
{
}

/* 0x8100457C */
TelRegGuiFactory3g::~TelRegGuiFactory3g()
{
}

/* 0x810045A0 */
TelRegGuiPage *TelRegGuiFactory3g::Create(uint32_t guiId)
{
	switch (guiId) {
	case TEL_REG_GUI_ID_START_UP:
		return new (telGetAllocator()) TelRegStartUpGui();
	case TEL_REG_GUI_ID_WEB:
		return new (telGetAllocator()) TelRegWebGui3g();
	case TEL_REG_GUI_ID_MESSAGE:
		return new (telGetAllocator()) TelRegMessageGui();
	default:
		return NULL;
	}
}

/* 0x81004630 */
TelRegGuiFactoryJp::TelRegGuiFactoryJp()
{
}

/* 0x81004640 */
TelRegGuiFactoryJp::~TelRegGuiFactoryJp()
{
}

/* 0x81004664 */
TelRegGuiPage *TelRegGuiFactoryJp::Create(uint32_t guiId)
{
	switch (guiId) {
	case TEL_REG_GUI_ID_START_UP:
		return new (telGetAllocator()) TelRegStartUpGuiForJp();
	case TEL_REG_GUI_ID_WEB:
		return new (telGetAllocator()) TelRegWebGui();
	case TEL_REG_GUI_ID_MESSAGE:
		return new (telGetAllocator()) TelRegMessageGui();
	default:
		return NULL;
	}
}

/* 0x810046F4 */
TelRegGuiFactoryInit3g::TelRegGuiFactoryInit3g()
{
}

/* 0x81004704 */
TelRegGuiFactoryInit3g::~TelRegGuiFactoryInit3g()
{
}

/* 0x81004728 */
TelRegGuiPage *TelRegGuiFactoryInit3g::Create(uint32_t guiId)
{
	switch (guiId) {
	case TEL_REG_GUI_ID_MESSAGE:
		return new (telGetAllocator()) TelRegMessageGuiInitialSetup();
	case TEL_REG_GUI_ID_WEB:
		return new (telGetAllocator()) TelRegWebGuiForInit3g();
	case TEL_REG_GUI_ID_START_UP:
		return new (telGetAllocator()) TelRegStartUpGuiInitAtt();
	case TEL_REG_GUI_ID_NO_SIM_ERROR:
		return new (telGetAllocator()) TelRegNoSimErrorGui();
	default:
		return NULL;
	}
}

/* 0x810047F0 */
TelRegGuiFactoryInitJp::TelRegGuiFactoryInitJp()
{
}

/* 0x81004800 */
TelRegGuiFactoryInitJp::~TelRegGuiFactoryInitJp()
{
}

/* 0x81004824 */
TelRegGuiPage *TelRegGuiFactoryInitJp::Create(uint32_t guiId)
{
	switch (guiId) {
	case TEL_REG_GUI_ID_MESSAGE:
		return new (telGetAllocator()) TelRegMessageGuiInitialSetup();
	case TEL_REG_GUI_ID_WEB:
		return new (telGetAllocator()) TelRegWebGuiForInit();
	case TEL_REG_GUI_ID_START_UP:
		return new (telGetAllocator()) TelRegStartUpGuiInitDcm();
	case TEL_REG_GUI_ID_NO_SIM_ERROR:
		return new (telGetAllocator()) TelRegNoSimErrorGui();
	default:
		return NULL;
	}
}

/* 0x810048EC */
TelRegGuiFactoryInitDefault::TelRegGuiFactoryInitDefault()
{
}

/* 0x810048FC */
TelRegGuiFactoryInitDefault::~TelRegGuiFactoryInitDefault()
{
}

/* 0x81004920 */
TelRegGuiPage *TelRegGuiFactoryInitDefault::Create(uint32_t guiId)
{
	switch (guiId) {
	case TEL_REG_GUI_ID_MESSAGE:
		return new (telGetAllocator()) TelRegMessageGuiInitialSetup();
	case TEL_REG_GUI_ID_WEB:
		return new (telGetAllocator()) TelRegWebGuiForInit();
	case TEL_REG_GUI_ID_START_UP:
		return new (telGetAllocator()) TelRegStartUpGuiForOpenSim();
	case TEL_REG_GUI_ID_NO_SIM_ERROR:
		return new (telGetAllocator()) TelRegNoSimErrorGui();
	case TEL_REG_GUI_ID_3G_START:
		return new (telGetAllocator()) TelReg3gStartGui();
	default:
		return NULL;
	}
}

/* 0x81004A18 */
TelRegGuiFactoryDefault::TelRegGuiFactoryDefault()
{
}

/* 0x81004A28 */
TelRegGuiFactoryDefault::~TelRegGuiFactoryDefault()
{
}

/* 0x81004A4C */
TelRegGuiPage *TelRegGuiFactoryDefault::Create(uint32_t guiId)
{
	switch (guiId) {
	case TEL_REG_GUI_ID_START_UP:
		return new (telGetAllocator()) TelRegStartUpGuiForDefault();
	case TEL_REG_GUI_ID_WEB:
		return new (telGetAllocator()) TelRegWebGui();
	case TEL_REG_GUI_ID_MESSAGE:
		return new (telGetAllocator()) TelRegMessageGui();
	default:
		return NULL;
	}
}

/* 0x81004ADC */
TelRegGuiFactoryUs::TelRegGuiFactoryUs()
{
}

/* 0x81004AEC */
TelRegGuiFactoryUs::~TelRegGuiFactoryUs()
{
}

/* 0x81004B10 */
TelRegGuiPage *TelRegGuiFactoryUs::Create(uint32_t guiId)
{
	switch (guiId) {
	case TEL_REG_GUI_ID_START_UP:
		return new (telGetAllocator()) TelRegStartUpGuiUs();
	case TEL_REG_GUI_ID_WEB:
		return new (telGetAllocator()) TelRegWebGuiUs();
	case TEL_REG_GUI_ID_MESSAGE:
		return new (telGetAllocator()) TelRegMessageGui();
	default:
		return NULL;
	}
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
