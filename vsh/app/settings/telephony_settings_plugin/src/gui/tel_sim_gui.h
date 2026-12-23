#ifndef TEL_SIM_GUI_H
#define TEL_SIM_GUI_H

#include <widget/w_progress_bar.h>
#include "tel_handler_base.h"
#include "tel_gui_interface.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

struct TelProgressDialogParam {
	unsigned int maxCount;
	int reserved;
};

struct TelProgressUpdateParam {
	int reserved;
	unsigned int currentCount;
};

class TelProgressDialog : public TelHandlerBase, public TelGuiObservable, public TelObserver {
public:
	TelProgressDialog();
	virtual ~TelProgressDialog();

	virtual const char *GetPageId();
	virtual void Open(const void *param);
	virtual void Close();
	virtual void Update(const void *param);
	virtual int Initialize(TelSetShellServiceClientWrapper *client) { (void)client; return 0; }
	virtual int Terminate() { return 0; }
	virtual void OnNotify(const TelEventInfo &event);

private:
	unsigned int m_maxCount;
	int m_reserved;
	SceInt32 m_dialogId;
	paf::ui::ProgressBar *m_progressBar;
};

class TelSimGui : public TelHandlerBase, public TelGuiObservable {
public:
	TelSimGui();
	virtual ~TelSimGui();

	virtual const char *GetPageId();
	virtual void OnPageOpen();
	virtual void OnPageClose();
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *outVisible)
	{
		(void)elementId;
		*outVisible = true;
		return 0;
	}
	virtual SceInt32 OnPreCreate(const char *elementId, Element *element);
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 OnPress(const char *elementId, const char *newValue,
				 paf::ui::Widget *widget);

	virtual void Open(const void *param);
	virtual void Close();
	virtual void Update(const void *param);
	virtual int Initialize(TelSetShellServiceClientWrapper *client);
	virtual int Terminate();

private:
	TelSetShellServiceClientInterface *m_client;
	bool m_permitSimCardLock;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_SIM_GUI_H */
