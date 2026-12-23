#ifndef TEL_OPERATOR_SETTINGS_TOP_GUI_H
#define TEL_OPERATOR_SETTINGS_TOP_GUI_H

#include "tel_handler_base.h"
#include "tel_gui_interface.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

class TelOperatorSettingsTopGui : public TelHandlerBase, public TelGuiObservable {
public:
	TelOperatorSettingsTopGui();
	virtual ~TelOperatorSettingsTopGui();

	virtual const char *GetPageId();
	virtual void OnPageOpen();
	virtual void OnPageClose();
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *outVisible)
	{
		(void)elementId;
		*outVisible = true;
		return 0;
	}
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 OnPress(const char *elementId, const char *newValue,
				 paf::ui::Widget *widget);

	virtual void Open(const void *param);
	virtual void Close();
	virtual void Update(const void *param);
	virtual int Initialize(TelSetShellServiceClientWrapper *client);
	virtual int Terminate();

private:
	bool m_isManual;
	TelSetShellServiceClientInterface *m_client;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_OPERATOR_SETTINGS_TOP_GUI_H */
