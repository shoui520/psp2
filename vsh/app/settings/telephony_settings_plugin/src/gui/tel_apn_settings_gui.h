#ifndef TEL_APN_SETTINGS_GUI_H
#define TEL_APN_SETTINGS_GUI_H

#include "tel_apn_list_gui.h"

namespace telephony {
namespace settings {

class TelApnSettingsGui : public TelHandlerEventMixin<TelApnSettingsGui>, public TelGuiObservable {
public:
	TelApnSettingsGui();
	virtual ~TelApnSettingsGui();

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
	virtual void Close() {}
	virtual void Update(const void *param) { (void)param; }
	virtual int Initialize(TelSetShellServiceClientWrapper *client);
	virtual int Terminate();

private:
	TelSetShellServiceClientInterface *m_client;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_APN_SETTINGS_GUI_H */
