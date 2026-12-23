#ifndef TEL_OPERATOR_SEARCH_RESULT_GUI_H
#define TEL_OPERATOR_SEARCH_RESULT_GUI_H

#include "tel_handler_base.h"
#include "tel_gui_interface.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

struct TelOperatorSearchResultParam {
	TelObjectList<TelNetScanInfo> scanList;
	TelNetworkInfo currentNetInfo;
};

class TelNetScanInfoListEvent : public TelEventInfo {
public:
	TelNetScanInfoListEvent(int eventId, int eventArg, int eventResult,
				const TelObjectList<TelNetScanInfo> &list)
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
	virtual void SetData(const TelObjectList<TelNetScanInfo> &data) { m_list = data; }
	virtual void GetData(TelObjectList<TelNetScanInfo> *outData) const
	{
		*outData = m_list;
	}
	virtual const TelObjectList<TelNetScanInfo> &GetDataRef() const { return m_list; }

	const TelObjectList<TelNetScanInfo> &GetList() const { return m_list; }

private:
	TelObjectList<TelNetScanInfo> m_list;
};

class TelOperatorSearchResultGui : public TelHandlerBase, public TelGuiObservable {
public:
	TelOperatorSearchResultGui();
	virtual ~TelOperatorSearchResultGui();

	virtual const char *GetPageId();
	virtual void OnPageOpen();
	virtual void OnPageClose();
	virtual void OnPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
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
	TelObjectList<TelNetScanInfo> m_scanList;
	TelNetworkInfo m_currentNetInfo;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_OPERATOR_SEARCH_RESULT_GUI_H */
