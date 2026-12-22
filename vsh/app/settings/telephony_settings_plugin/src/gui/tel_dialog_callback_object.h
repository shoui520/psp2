#ifndef TEL_DIALOG_CALLBACK_OBJECT_H
#define TEL_DIALOG_CALLBACK_OBJECT_H

#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_common.h"
#include "tel_observable_impl.h"

namespace telephony {
namespace settings {

class TelSetDialogHandler : public CommonGuiDialogHandler {
};

class TelSetDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
};

class TelDialogCallbackObject
	: public TelSetDialogHandler,
	  public TelSetDialogOpenHandler,
	  public telephony::gui::common::TelObservableImpl<TelObservableInterface> {
public:
	TelDialogCallbackObject();
	virtual ~TelDialogCallbackObject();

	virtual void operator()(SceInt32 value, SceInt32 button);
	virtual void operator()(SceInt32 id);
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_DIALOG_CALLBACK_OBJECT_H */
