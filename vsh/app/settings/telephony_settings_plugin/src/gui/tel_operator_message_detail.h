#ifndef TEL_OPERATOR_MESSAGE_DETAIL_H
#define TEL_OPERATOR_MESSAGE_DETAIL_H

#include <widget/w_text.h>
#include "tel_apn_list_gui.h"
#include "tel_footer_bar.h"

namespace telephony {
namespace settings {

class TelOperatorMessageDetail : public TelHandlerEventMixin<TelOperatorMessageDetail>,
				 public TelGuiObservable,
				 public TelFooterBarCallback {
public:
	TelOperatorMessageDetail();
	virtual ~TelOperatorMessageDetail();

	virtual const char *GetPageId();
	virtual void OnPageOpen();
	virtual void OnPageClose();
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual void OnPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 OnCheckVisible(const char *elementId, bool *outVisible)
	{
		(void)elementId;
		*outVisible = true;
		return 0;
	}
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);

	virtual void Open(const void *param);
	virtual void Close() {}
	virtual void Update(const void *param) { (void)param; }
	virtual int Initialize(TelSetShellServiceClientWrapper *client);
	virtual int Terminate();

	virtual void OnLinkPressed(int type, paf::ui::Handler *handler, paf::ui::Event *event, void *userData);
	virtual void OnFooterButtonPressed(int index);

private:
	void ParseLinks(const paf::wstring &body, paf::ui::Text *text);
	bool HasUrlPrefix(const paf::wstring &text);

	TelSmsMessage m_message;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_OPERATOR_MESSAGE_DETAIL_H */
