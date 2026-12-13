/*
 * tel_reg_gui_util.cpp: which GUI action and page factory the plugin runs
 * (3.650.011-CEX: 0x81004490..0x81004B9F).
 */
#include <stddef.h>
#include <skeleton.h>
#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

/* 0x81004490: product codes 1 (3G), 2 (JP), 5 (US), the rest the default; the
   initial-setup variant when the plugin runs in an exec mode */
TelRegGuiType TelRegGuiUtil::GetGuiType(int productCode, int execMode)
{
	TelRegGuiType type;

	switch (productCode) {
	case 1:
		if (execMode != 0)
			type.m_type = TelRegGuiType::TYPE_3G_INIT;
		else
			type.m_type = TelRegGuiType::TYPE_3G;
		break;
	case 2:
		if (execMode != 0)
			type.m_type = TelRegGuiType::TYPE_JP_INIT;
		else
			type.m_type = TelRegGuiType::TYPE_JP;
		break;
	case 3:
	case 4:
	case 6:
		if (execMode != 0)
			type.m_type = TelRegGuiType::TYPE_DEFAULT_INIT;
		else
			type.m_type = TelRegGuiType::TYPE_DEFAULT;
		break;
	case 5:
		if (execMode != 0)
			type.m_type = TelRegGuiType::TYPE_US_INIT;
		else
			type.m_type = TelRegGuiType::TYPE_US;
		break;
	default:
		if (execMode != 0)
			type.m_type = TelRegGuiType::TYPE_DEFAULT_INIT;
		else
			type.m_type = TelRegGuiType::TYPE_DEFAULT;
		break;
	}
	return type;
}

/* 0x810044E6 */
TelRegGuiType::~TelRegGuiType()
{
}

/* 0x810044EA */
STUB_FUNC(TelRegGuiAction *, TelRegGuiUtil::CreateGuiAction,
	(const TelRegGuiType &type, paf::Plugin *plugin, TelRegGuiManager *manager))

/* 0x81004528 */
STUB_DEFAULT(paf::common::SharedPtr<TelRegGuiFactory>, TelRegGuiUtil::CreateGuiFactory,
	(const TelRegGuiType &type))

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
