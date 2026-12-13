/*
 * tel_reg_gui_factory.cpp: the page factories (3.650.011-CEX: 0x8100456C..0x81004B9F).
 */
#include <stddef.h>
#include <skeleton.h>
#include "tel_reg_gui_factory.h"
#include "tel_reg_message_gui.h"
#include "tel_reg_start_up_gui.h"
#include "tel_reg_start_up_gui_us.h"
#include "tel_reg_web_gui_3g.h"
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
STUB_FUNC(TelRegGuiPage *, TelRegGuiFactoryJp::Create, (uint32_t guiId))

/* 0x810046F4 */
TelRegGuiFactoryInit3g::TelRegGuiFactoryInit3g()
{
}

/* 0x81004704 */
TelRegGuiFactoryInit3g::~TelRegGuiFactoryInit3g()
{
}

/* 0x81004728 */
STUB_FUNC(TelRegGuiPage *, TelRegGuiFactoryInit3g::Create, (uint32_t guiId))

/* 0x810047F0 */
TelRegGuiFactoryInitJp::TelRegGuiFactoryInitJp()
{
}

/* 0x81004800 */
TelRegGuiFactoryInitJp::~TelRegGuiFactoryInitJp()
{
}

/* 0x81004824 */
STUB_FUNC(TelRegGuiPage *, TelRegGuiFactoryInitJp::Create, (uint32_t guiId))

/* 0x810048EC */
TelRegGuiFactoryInitDefault::TelRegGuiFactoryInitDefault()
{
}

/* 0x810048FC */
TelRegGuiFactoryInitDefault::~TelRegGuiFactoryInitDefault()
{
}

/* 0x81004920 */
STUB_FUNC(TelRegGuiPage *, TelRegGuiFactoryInitDefault::Create, (uint32_t guiId))

/* 0x81004A18 */
TelRegGuiFactoryDefault::TelRegGuiFactoryDefault()
{
}

/* 0x81004A28 */
TelRegGuiFactoryDefault::~TelRegGuiFactoryDefault()
{
}

/* 0x81004A4C */
STUB_FUNC(TelRegGuiPage *, TelRegGuiFactoryDefault::Create, (uint32_t guiId))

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
