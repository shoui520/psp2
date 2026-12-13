/*
 * tel_reg_gui_factory.h: the page factories of the GUI types: each creates the pages its
 * GUI action opens.
 */
#ifndef TEL_REG_GUI_FACTORY_H
#define TEL_REG_GUI_FACTORY_H

#include "tel_reg_gui.h"

namespace telephony {
namespace reg {
namespace gui {

/* the pages of each GUI type */
class TelRegGuiFactory3g : public TelRegGuiFactory {
public:
	TelRegGuiFactory3g();
	virtual ~TelRegGuiFactory3g();
	virtual TelRegGuiPage *Create(uint32_t guiId);
};

class TelRegGuiFactoryJp : public TelRegGuiFactory {
public:
	TelRegGuiFactoryJp();
	virtual ~TelRegGuiFactoryJp();
	virtual TelRegGuiPage *Create(uint32_t guiId);
};

class TelRegGuiFactoryInit3g : public TelRegGuiFactory {
public:
	TelRegGuiFactoryInit3g();
	virtual ~TelRegGuiFactoryInit3g();
	virtual TelRegGuiPage *Create(uint32_t guiId);
};

class TelRegGuiFactoryInitJp : public TelRegGuiFactory {
public:
	TelRegGuiFactoryInitJp();
	virtual ~TelRegGuiFactoryInitJp();
	virtual TelRegGuiPage *Create(uint32_t guiId);
};

class TelRegGuiFactoryInitDefault : public TelRegGuiFactory {
public:
	TelRegGuiFactoryInitDefault();
	virtual ~TelRegGuiFactoryInitDefault();
	virtual TelRegGuiPage *Create(uint32_t guiId);
};

class TelRegGuiFactoryDefault : public TelRegGuiFactory {
public:
	TelRegGuiFactoryDefault();
	virtual ~TelRegGuiFactoryDefault();
	virtual TelRegGuiPage *Create(uint32_t guiId);
};

class TelRegGuiFactoryUs : public TelRegGuiFactory {
public:
	TelRegGuiFactoryUs();
	virtual ~TelRegGuiFactoryUs();
	virtual TelRegGuiPage *Create(uint32_t guiId);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_FACTORY_H */
