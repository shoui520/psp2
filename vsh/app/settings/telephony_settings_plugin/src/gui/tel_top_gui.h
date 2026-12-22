#ifndef TEL_TOP_GUI_H
#define TEL_TOP_GUI_H

#include "tel_handler_base.h"
#include "tel_gui_interface.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

struct TelTopGuiUpdateParam {
	int itemIndex;
	int state;
};

class TelTopGui : public TelHandlerBase, public TelGuiObservable {
public:
	TelTopGui();
	virtual ~TelTopGui();

	virtual const char *GetPageId();
	virtual void OnPageOpen();
	virtual void OnPageClose();
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *outVisible);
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
	const wchar_t *GetFlightModeDescription();

	TelSetShellServiceClientInterface *m_client;
	bool m_opened;
	bool m_activated;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_TOP_GUI_H */
