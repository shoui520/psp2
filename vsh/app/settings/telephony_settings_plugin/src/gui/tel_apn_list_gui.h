#ifndef TEL_APN_LIST_GUI_H
#define TEL_APN_LIST_GUI_H

#include <std/vector>
#include "tel_handler_base.h"
#include "tel_gui_interface.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

struct TelApnListUpdateParam {
	TelObjectList<TelOperatorApnInfo> apnList;
	TelephonyOperator currentApn;
	bool isInitialized;
};

class TelApnEvent : public TelEventInfo {
public:
	TelApnEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult), m_apn()
	{
		SetCategory(17);
	}
	TelApnEvent(int eventId, int eventArg, int eventResult, const TelephonyOperator &apn)
		: TelEventInfo(eventId, eventArg, eventResult), m_apn(apn)
	{
		SetCategory(17);
	}
	TelApnEvent(const TelApnEvent &other)
		: TelEventInfo(other), m_apn(other.m_apn)
	{
		SetCategory(17);
	}
	virtual ~TelApnEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelApnEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_apn.IsValid(); }
	virtual void SetData(const TelephonyOperator &data) { m_apn = data; }
	virtual void GetData(TelephonyOperator *outData) const
	{
		*outData = m_apn;
	}
	virtual const TelephonyOperator &GetDataRef() const { return m_apn; }

	const TelephonyOperator &GetApn() const { return m_apn; }

private:
	TelephonyOperator m_apn;
};

class TelApnListGui : public TelHandlerEventMixin<TelApnListGui>, public TelGuiObservable {
public:
	TelApnListGui();
	virtual ~TelApnListGui();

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
	virtual void Close() {}
	virtual void Update(const void *param);
	virtual int Initialize(TelSetShellServiceClientWrapper *client);
	virtual int Terminate();

private:
	bool IsManualApnSelected();

	TelSetShellServiceClientInterface *m_client;
	TelObjectList<TelOperatorApnInfo> m_apnList;
	TelephonyOperator m_currentApn;
	bool m_isInitialized;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_APN_LIST_GUI_H */
