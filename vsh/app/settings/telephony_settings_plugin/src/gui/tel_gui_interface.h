#ifndef TEL_GUI_INTERFACE_H
#define TEL_GUI_INTERFACE_H

#include <std/map>
#include <std/string>
#include "tel_common.h"
#include "tel_observable_impl.h"

namespace telephony {
namespace settings {

class TelSetShellServiceClientWrapper;

class TelStringObject : public TelObject {
public:
	TelStringObject() {}
	explicit TelStringObject(const char *str) : m_str(str) {}
	explicit TelStringObject(const paf::string &str) : m_str(str) {}
	virtual ~TelStringObject() {}
	virtual bool IsValid() const { return !m_str.empty(); }

	const paf::string &GetString() const { return m_str; }
	void SetString(const char *str) { m_str = str; }
	void SetString(const paf::string &str) { m_str = str; }

private:
	paf::string m_str;
};

class TelPageEvent : public TelEventInfo {
public:
	TelPageEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(15);
	}
	TelPageEvent(int eventId, int eventArg, int eventResult, const paf::string &pageId)
		: TelEventInfo(eventId, eventArg, eventResult), m_pageId(pageId)
	{
		SetCategory(15);
	}
	TelPageEvent(const TelPageEvent &other)
		: TelEventInfo(other), m_pageId(other.m_pageId)
	{
		SetCategory(15);
	}
	virtual ~TelPageEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelPageEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && !m_pageId.GetString().empty(); }
	virtual void SetData(const TelStringObject &data) { m_pageId = data; }
	virtual void GetData(TelStringObject *outData) const
	{
		*outData = m_pageId;
	}
	virtual const TelStringObject &GetDataRef() const { return m_pageId; }

	const paf::string &GetPageId() const { return GetDataRef().GetString(); }

private:
	TelStringObject m_pageId;
};

class TelPinEvent : public TelEventInfo {
public:
	TelPinEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(6);
	}
	TelPinEvent(int eventId, int eventArg, int eventResult, const TelPinCode &pin)
		: TelEventInfo(eventId, eventArg, eventResult), m_pin(pin)
	{
		SetCategory(6);
	}
	TelPinEvent(const TelPinEvent &other)
		: TelEventInfo(other), m_pin(other.m_pin)
	{
		SetCategory(6);
	}
	virtual ~TelPinEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelPinEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_pin.IsValid(); }
	virtual void SetData(const TelPinCode &data) { m_pin = data; }
	virtual void GetData(TelPinCode *outData) const
	{
		*outData = m_pin;
	}
	virtual const TelPinCode &GetDataRef() const { return m_pin; }

	const TelPinCode &GetPin() const { return GetDataRef(); }

private:
	TelPinCode m_pin;
};

class TelPukEvent : public TelEventInfo {
public:
	TelPukEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(7);
	}
	TelPukEvent(int eventId, int eventArg, int eventResult, const TelPukCode &puk)
		: TelEventInfo(eventId, eventArg, eventResult), m_puk(puk)
	{
		SetCategory(7);
	}
	TelPukEvent(const TelPukEvent &other)
		: TelEventInfo(other), m_puk(other.m_puk), m_newPin(other.m_newPin)
	{
		SetCategory(7);
	}
	virtual ~TelPukEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelPukEvent(*this)));
	}
	virtual bool IsValid() const
	{
		return TelEventInfo::IsValid() && m_puk.IsValid() && m_newPin.IsValid();
	}
	virtual const TelPukCode &GetPukRef() const { return m_puk; }

	void SetPuk(const TelPukCode &puk) { m_puk = puk; }
	const TelPukCode &GetPuk() const { return GetPukRef(); }

private:
	TelPukCode m_puk;
	TelPinCode m_newPin;
};

template <typename T, int Category>
class TelEventWithPayload : public TelEventInfo {
public:
	TelEventWithPayload(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult), m_payload()
	{
		SetCategory(Category);
	}
	TelEventWithPayload(int eventId, const T &payload)
		: TelEventInfo(eventId, -1, -1), m_payload(payload)
	{
		SetCategory(Category);
	}
	TelEventWithPayload(int eventId, int eventArg, int eventResult, const T &payload)
		: TelEventInfo(eventId, eventArg, eventResult), m_payload(payload)
	{
		SetCategory(Category);
	}
	TelEventWithPayload(const TelEventWithPayload<T, Category> &other)
		: TelEventInfo(other), m_payload(other.m_payload)
	{
		SetCategory(Category);
	}
	virtual ~TelEventWithPayload() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelEventWithPayload<T, Category>(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_payload.IsValid(); }
	virtual void SetData(const T &data) { m_payload = data; }
	virtual void GetData(T *outData) const
	{
		*outData = m_payload;
	}
	virtual const T &GetDataRef() const { return m_payload; }

	const T &GetPayload() const { return GetDataRef(); }

private:
	T m_payload;
};

class TelGuiBaseInterface : public TelObservableInterface {
public:
	virtual ~TelGuiBaseInterface() {}
	virtual void Open(const void *param) = 0;
	virtual void Close() = 0;
	virtual void Update(const void *param) = 0;
	virtual int Initialize(TelSetShellServiceClientWrapper *client) = 0;
	virtual int Terminate() = 0;
	virtual const char *GetPageId() = 0;
};

typedef telephony::gui::common::TelObservableImpl<TelGuiBaseInterface> TelGuiObservable;

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_GUI_INTERFACE_H */
