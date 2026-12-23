#ifndef TEL_PIN_INPUT_GUI_H
#define TEL_PIN_INPUT_GUI_H

#include "tel_handler_base.h"
#include "tel_gui_interface.h"
#include "../common/tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

enum TelPinInputType {
	TEL_PIN_INPUT_TYPE_PIN = 1,
	TEL_PIN_INPUT_TYPE_PUK = 2,
	TEL_PIN_INPUT_TYPE_UNLOCK_CODE = 3,
	TEL_PIN_INPUT_TYPE_UNBLOCK_CODE = 4
};

struct TelPinInputParam {
	TelPinInputParam() : messageId(0), remainCount(0), inputType(0) {}
	virtual ~TelPinInputParam() {}

	SceUInt32 messageId;
	int remainCount;
	int inputType;
};

class TelControlKeyEvent : public TelEventInfo {
public:
	TelControlKeyEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(24);
	}
	TelControlKeyEvent(int eventId, int eventArg, int eventResult,
			   const TelControlKey &key)
		: TelEventInfo(eventId, eventArg, eventResult), m_key(key)
	{
		SetCategory(24);
	}
	TelControlKeyEvent(const TelControlKeyEvent &other)
		: TelEventInfo(other), m_key(other.m_key)
	{
		SetCategory(24);
	}
	virtual ~TelControlKeyEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelControlKeyEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_key.IsValid(); }
	virtual void SetData(const TelControlKey &data) { m_key = data; }
	virtual void GetData(TelControlKey *outData) const
	{
		*outData = m_key;
	}
	virtual const TelControlKey &GetDataRef() const { return m_key; }

	const TelControlKey &GetKey() const { return m_key; }

private:
	TelControlKey m_key;
};

class TelCarrierLockKeyEvent : public TelEventInfo {
public:
	TelCarrierLockKeyEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(25);
	}
	TelCarrierLockKeyEvent(int eventId, int eventArg, int eventResult,
			       const TelCarrierLockKey &key)
		: TelEventInfo(eventId, eventArg, eventResult), m_key(key)
	{
		SetCategory(25);
	}
	TelCarrierLockKeyEvent(const TelCarrierLockKeyEvent &other)
		: TelEventInfo(other), m_key(other.m_key)
	{
		SetCategory(25);
	}
	virtual ~TelCarrierLockKeyEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(
				new (telGetAllocator()) TelCarrierLockKeyEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_key.IsValid(); }
	virtual void SetData(const TelCarrierLockKey &data) { m_key = data; }
	virtual void GetData(TelCarrierLockKey *outData) const
	{
		*outData = m_key;
	}
	virtual const TelCarrierLockKey &GetDataRef() const { return m_key; }

	const TelCarrierLockKey &GetKey() const { return m_key; }

private:
	TelCarrierLockKey m_key;
};

class TelPinInputGui : public TelHandlerBase, public TelGuiObservable, public TelObserver {
public:
	TelPinInputGui();
	virtual ~TelPinInputGui();

	virtual const char *GetPageId();
	virtual void Open(const void *param);
	virtual void Close();
	virtual void Update(const void *param) { (void)param; }
	virtual int Initialize(TelSetShellServiceClientWrapper *client) { (void)client; return 0; }
	virtual int Terminate() { return 0; }
	virtual void OnNotify(const TelEventInfo &event);

private:
	void OnAccepted();

	TelPinInputParam m_param;
	SceInt32 m_dialogId;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_PIN_INPUT_GUI_H */
