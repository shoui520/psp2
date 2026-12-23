#ifndef TEL_OPERATOR_SEARCH_RESULT_GUI_H
#define TEL_OPERATOR_SEARCH_RESULT_GUI_H

#include "tel_handler_base.h"
#include "tel_gui_interface.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

struct TelOperatorSearchResultParam {
	TelNetScanInfoList scanList;
	TelNetworkInfo currentNetInfo;
};

class TelNetScanInfoListEvent : public TelEventInfo {
public:
	TelNetScanInfoListEvent(int eventId, int eventArg, int eventResult,
				const TelNetScanInfoList &list)
		: TelEventInfo(eventId, eventArg, eventResult), m_list(list)
	{
		SetCategory(21);
	}
	TelNetScanInfoListEvent(const TelNetScanInfoListEvent &other)
		: TelEventInfo(other), m_list(other.m_list)
	{
		SetCategory(21);
	}
	virtual ~TelNetScanInfoListEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(
				new (telGetAllocator()) TelNetScanInfoListEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_list.IsValid(); }
	virtual void SetData(const TelNetScanInfoList &data) { m_list = data; }
	virtual void GetData(TelNetScanInfoList *outData) const
	{
		*outData = m_list;
	}
	virtual const TelNetScanInfoList &GetDataRef() const { return m_list; }

	const TelNetScanInfoList &GetList() const { return m_list; }

private:
	TelNetScanInfoList m_list;
};

class TelOperatorSearchResultGui : public TelHandlerBase, public TelGuiObservable {
public:
	TelOperatorSearchResultGui();
	virtual ~TelOperatorSearchResultGui();

	virtual const char *GetPageId();
	virtual void OnPageOpen();
	virtual void OnPageClose();
	virtual SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 OnPress(const char *elementId, const char *newValue,
				 paf::ui::Widget *widget);

	virtual void Open(const void *param);
	virtual void Close() {}
	virtual void Update(const void *param) { (void)param; }
	virtual int Initialize(TelSetShellServiceClientWrapper *client);
	virtual int Terminate();

private:
	void AddScanResultElements();

	TelSetShellServiceClientInterface *m_client;
	TelNetScanInfoList m_scanList;
	TelNetworkInfo m_currentNetInfo;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_OPERATOR_SEARCH_RESULT_GUI_H */
