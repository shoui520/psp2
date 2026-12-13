/*
 * tel_reg_gui_util.cpp: which GUI action and page factory the plugin runs
 * (3.650.011-CEX: 0x81004490..0x8100456B).
 */
#include <stddef.h>
#include <skeleton.h>
#include "tel_reg_gui.h"
#include "tel_reg_gui_factory.h"
#include "tel_reg_gui_action_3g.h"
#include "tel_reg_gui_action_jp.h"
#include "tel_reg_gui_action_default.h"
#include "tel_reg_gui_action_us.h"
#include "tel_reg_gui_action_init_3g.h"
#include "tel_reg_gui_action_init_jp.h"
#include "tel_reg_gui_action_init_default.h"

namespace telephony {
namespace reg {
namespace gui {

/* creates the GUI action and page factory of a GUI type */
template <class Action, class Factory>
class TelRegGuiCreator {
public:
	static TelRegGuiAction *CreateAction(paf::Plugin *plugin, TelRegGuiManager *manager)
	{
		return new (telGetAllocator()) Action(plugin, manager);
	}
	static paf::common::SharedPtr<TelRegGuiFactory> CreateFactory()
	{
		return paf::common::SharedPtr<TelRegGuiFactory>(new (telGetAllocator()) Factory());
	}
};

namespace {

struct TelRegGuiCreatorEntry {
	TelRegGuiType::Type type;
	TelRegGuiAction *(*createAction)(paf::Plugin *plugin, TelRegGuiManager *manager);
	paf::common::SharedPtr<TelRegGuiFactory> (*createFactory)();
};

#define TEL_REG_GUI_CREATOR(type, action, factory)                                      \
	{ type, &TelRegGuiCreator<action, factory>::CreateAction,                           \
	  &TelRegGuiCreator<action, factory>::CreateFactory }

/* 0x8106A034 */
TelRegGuiCreatorEntry s_creators[] = {
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_3G, TelRegGuiAction3g, TelRegGuiFactory3g),
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_JP, TelRegGuiActionJp, TelRegGuiFactoryJp),
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_DEFAULT, TelRegGuiActionDefault,
		TelRegGuiFactoryDefault),
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_US, TelRegGuiActionUs, TelRegGuiFactoryUs),
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_3G_INIT, TelRegGuiActionInit3g,
		TelRegGuiFactoryInit3g),
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_JP_INIT, TelRegGuiActionInitJp,
		TelRegGuiFactoryInitJp),
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_DEFAULT_INIT, TelRegGuiActionInitDefault,
		TelRegGuiFactoryInitDefault),
	TEL_REG_GUI_CREATOR(TelRegGuiType::TYPE_US_INIT, TelRegGuiActionInitDefault,
		TelRegGuiFactoryInitDefault)
};

} /* namespace */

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
TelRegGuiAction *TelRegGuiUtil::CreateGuiAction(const TelRegGuiType &type, paf::Plugin *plugin,
	TelRegGuiManager *manager)
{
	for (unsigned int i = 0; i < sizeof(s_creators) / sizeof(s_creators[0]); i++) {
		if (s_creators[i].type == type.m_type)
			return s_creators[i].createAction(plugin, manager);
	}
	return NULL;
}

/* 0x81004528 */
paf::common::SharedPtr<TelRegGuiFactory> TelRegGuiUtil::CreateGuiFactory(const TelRegGuiType &type)
{
	for (unsigned int i = 0; i < sizeof(s_creators) / sizeof(s_creators[0]); i++) {
		if (s_creators[i].type == type.m_type)
			return s_creators[i].createFactory();
	}
	return paf::common::SharedPtr<TelRegGuiFactory>();
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
