/*
 * tel_reg_dialog_callback_object.h: TelRegDialogCallbackObject, the handler SceTelReg gives
 * the common dialogs. The button the user pressed reaches its observers as an event.
 */
#ifndef TEL_REG_DIALOG_CALLBACK_OBJECT_H
#define TEL_REG_DIALOG_CALLBACK_OBJECT_H

#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_common.h"
#include "tel_observable_impl.h"

namespace telephony {
namespace reg {
namespace gui {

/* the handlers the dialogs of SceTelReg take */
class TelRegDialogHandler : public CommonGuiDialogHandler {
};

class TelRegDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
};

class TelRegDialogCallbackObject : public TelRegDialogHandler, public TelRegDialogOpenHandler,
				   public telephony::gui::common::TelObservableImpl<TelObservableInterface> {
public:
	TelRegDialogCallbackObject();
	virtual ~TelRegDialogCallbackObject();

	/* the dialog's buttons: cancel (3, 5) and accept (2, 4) */
	virtual void operator()(SceInt32 value, SceInt32 button);
	virtual void operator()(SceInt32 id);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_DIALOG_CALLBACK_OBJECT_H */
