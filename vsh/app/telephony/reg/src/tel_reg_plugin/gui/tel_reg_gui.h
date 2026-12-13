/*
 * tel_reg_gui.h: the GUI side of SceTelReg. The plugin picks a GUI action for its
 * network type and exec mode (TelRegGuiUtil), a page factory for the same mode, and a
 * mediator that runs the GUI state machine; the page manager opens, updates and closes
 * the pages by their GUI id.
 */
#ifndef TEL_REG_GUI_H
#define TEL_REG_GUI_H

#include <stddef.h>
#include <stdint.h>
#include <common/shared_ptr.h>
#include <std/map>
#include "tel_common.h"

namespace paf {
class IDParam;
class Plugin;
}


namespace telephony {
namespace reg {
namespace gui {

/* GUI ids: the pages a factory creates */
enum TelRegGuiId {
	TEL_REG_GUI_ID_MESSAGE = 0x2520CE77,
	TEL_REG_GUI_ID_WEB = 0x67F3B56B,
	TEL_REG_GUI_ID_START_UP = 0x7497F0FA,
	/* the initial setup's page when the SIM is missing or cannot start */
	TEL_REG_GUI_ID_NO_SIM_ERROR = 0x8EE89FF7,
	/* the initial setup's first page when the SIM brings no operator profiles */
	TEL_REG_GUI_ID_3G_START = 0x9E8BA63C
};

/* events the GUI action and pages post to the mediator */
enum TelRegGuiEvent {
	TEL_REG_GUI_EVENT_CANCELED = 0x9022,
	TEL_REG_GUI_EVENT_ACCEPTED = 0x9023,
	/* the web page of an operator profile registered */
	TEL_REG_GUI_EVENT_WEB_REGISTRATION_FINISHED = 0x902C,
	/* the message page's button was pressed */
	TEL_REG_GUI_EVENT_MESSAGE_CLOSED = 0x902D,
	/* the message page's second handler (which nothing in SceTelReg adds) was called */
	TEL_REG_GUI_EVENT_MESSAGE_CANCELED = 0x902E,
	TEL_REG_GUI_EVENT_TO_EXIT = 0x9031,
	/* the web page of an operator profile could not register: the next one is tried */
	TEL_REG_GUI_EVENT_WEB_REGISTRATION_FAILED = 0x9032,
	TEL_REG_GUI_EVENT_EMPTY_APN_INFO_LIST_ITEMS = 0x9039,
	TEL_REG_GUI_EVENT_APN_LIST_DID_CHANGE = 0x903C,
	/* the no-SIM page's buttons: go on without the SIM, go back, or power off */
	TEL_REG_GUI_EVENT_NEXT = 0x904B,
	TEL_REG_GUI_EVENT_BACK = 0x904C,
	TEL_REG_GUI_EVENT_POWER_OFF = 0x9056,
	TEL_REG_GUI_EVENT_APN_SELECTED = 0x904F,
	TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED = 0x905A,
	TEL_REG_GUI_EVENT_PRE_CONNECTION_PROC_FINISHED = 0x905B,
	TEL_REG_GUI_EVENT_CHECK_ENV_PROC_FINISHED = 0x905C,
	TEL_REG_GUI_EVENT_SET_APN_PROC_FINISHED = 0x905D,
	TEL_REG_GUI_EVENT_BACK_PROC_FINISHED = 0x905E,
	TEL_REG_GUI_EVENT_POST_CONNECTION_PROC_FINISHED = 0x9060,
	TEL_REG_GUI_EVENT_POST_CONNECTION_FAILED_PROC_FINISHED = 0x9061,
	TEL_REG_GUI_EVENT_CANCEL_PROC_FINISHED = 0x9062,
	TEL_REG_GUI_EVENT_NETWORK_CONNECTION_PROC_FINISHED = 0x9063,
	/* posted to the main thread to end SceTelReg: the argument is the plugin */
	TEL_REG_GUI_EVENT_EXIT = 0x9043,
	TEL_REG_GUI_EVENT_INTERRUPT_UNLOAD = 0x20019
};

/* the GUI's errors; the plugin has a message for most of them */
enum TelRegGuiError {
	/* an operator profile's network setting the GUI does not know */
	TEL_REG_GUI_ERR_UNKNOWN_NETWORK_SETTING = (int)0x80102A01,
	/* the SIM is disabled or not ready */
	TEL_REG_GUI_ERR_SIM_UNAVAILABLE = (int)0x80102A02,
	/* the SIM is blocked or cannot be used */
	TEL_REG_GUI_ERR_SIM_UNUSABLE = (int)0x80102A03,
	TEL_REG_GUI_ERR_FLIGHT_MODE = (int)0x80102A04,
	/* the wireless WAN is switched off */
	TEL_REG_GUI_ERR_WWAN_DISABLED = (int)0x80102A05,
	/* no operator profile is for the SIM's billing plan */
	TEL_REG_GUI_ERR_NO_PROFILE = (int)0x80102A09,
	/* the network registration check timed out */
	TEL_REG_GUI_ERR_NET_REGISTRATION_TIMEOUT = (int)0x80102A0B,
	/* the argument of a Proc step's finished event when the user canceled the step */
	TEL_REG_GUI_ERR_CANCELED = (int)0x80102A0C,
	/* the SIM has no billing plan yet (plan 0 or 3) */
	TEL_REG_GUI_ERR_BILLING_PLAN_NOT_SET = (int)0x80102A0D,
	/* the billing plan check found no service */
	TEL_REG_GUI_ERR_OUT_OF_SERVICE = (int)0x80102A0E,
	/* what the JP action shows when the billing plan check could not reach the network:
	   before and after the plan was registered */
	TEL_REG_GUI_ERR_BILLING_PLAN_CHECK_FAILED = (int)0x80102A0F,
	TEL_REG_GUI_ERR_BILLING_PLAN_CHECK_FAILED_REGISTERED = (int)0x80102A17,
	/* the initial setup's no-SIM or 3G start page went back, or powered the system off */
	TEL_REG_GUI_ERR_BACK = (int)0x80102A10,
	TEL_REG_GUI_ERR_POWER_OFF = (int)0x80102A15,
	/* the last operator profile's web page could not register */
	TEL_REG_GUI_ERR_WEB_REGISTRATION_FAILED = (int)0x80102A13,
	/* the initial setup found no APN to set, or one that is picked on its own */
	TEL_REG_GUI_ERR_NO_APN_INFO = (int)0x80102A11,
	TEL_REG_GUI_ERR_APN_AUTO_SELECTABLE = (int)0x80102A12
};

/* an event that carries an operator APN (category 20) */
class TelOperatorApnInfoEvent : public TelEventInfo {
public:
	TelOperatorApnInfoEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(20);
	}
	TelOperatorApnInfoEvent(const TelOperatorApnInfoEvent &other)
		: TelEventInfo(other), m_data(other.m_data)
	{
		SetCategory(20);
	}
	virtual ~TelOperatorApnInfoEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			new (telGetAllocator()) TelOperatorApnInfoEvent(*this));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_data.IsValid(); }
	virtual void SetData(const TelOperatorApnInfo &data) { m_data = data; }
	virtual void GetData(TelOperatorApnInfo *outData) const { *outData = m_data; }
	virtual const TelOperatorApnInfo &GetData() const { return m_data; }

private:
	TelOperatorApnInfo m_data;
};

/* what the plugin runs: the GUI action and page factory for a product code and exec mode */
class TelRegGuiType {
public:
	enum Type {
		TYPE_3G = 0,
		TYPE_JP = 1,
		TYPE_DEFAULT = 2,
		TYPE_US = 3,
		TYPE_3G_INIT = 4,
		TYPE_JP_INIT = 5,
		TYPE_DEFAULT_INIT = 6,
		TYPE_US_INIT = 7
	};

	~TelRegGuiType();

	Type m_type;
};

/* a page as the manager drives it: observable, then opened, closed and updated */
class TelRegGuiPage : public TelObservableInterface {
public:
	virtual ~TelRegGuiPage() {}
	virtual void Open(void *param) = 0;
	virtual void Close() = 0;
	virtual void Update(void *param) = 0;
	/* the ID of the page's scene */
	virtual paf::IDParam GetPageId() const = 0;
};

/* creates the pages of one GUI type by their GUI id */
class TelRegGuiFactory {
public:
	virtual ~TelRegGuiFactory() = 0;
	virtual TelRegGuiPage *Create(uint32_t guiId) = 0;
};

inline TelRegGuiFactory::~TelRegGuiFactory()
{
}

/* the top-level GUI of a GUI type, which the mediator drives: the state machine calls
   the "Proc" steps, whose results come back to the mediator as events */
class TelRegGuiAction : public TelObservableInterface, public TelObserver {
public:
	virtual TelephonyResult Initialize() = 0;
	virtual TelephonyResult Terminate() = 0;
	virtual TelephonyResult Interrupt() = 0;
	virtual TelephonyResult Abort() = 0;
	virtual void AbortAndNotify() = 0;
	virtual bool IsInitialSetup() = 0;
	virtual void OpenStartUpGui() = 0;
	virtual void CloseStartUpGui() = 0;
	virtual void UpdateStartUpGui() = 0;
	virtual void OpenWebGui() = 0;
	virtual void CloseWebGui() = 0;
	virtual void PrepareProc() = 0;
	virtual void PreConnectionProc() = 0;
	virtual void PostConnectionProc() = 0;
	virtual void PostConnectionFailedProc() = 0;
	virtual void TerminateProc() = 0;
	virtual void CancelProc() = 0;
	virtual void CheckEnvProc() = 0;
	virtual void SetApnProc(const TelOperatorApnInfo &apn) = 0;
	virtual void BackProc() = 0;
	virtual void NetworkConnectionProc() = 0;
	virtual bool IsProcessing() = 0;
};

/* the open pages by GUI id; a page is created through the factory when it is first opened */
class TelRegGuiManager {
public:
	TelRegGuiManager(const paf::common::SharedPtr<TelRegGuiFactory> &factory);
	~TelRegGuiManager();

	void OpenGui(uint32_t guiId, TelObserver *observer, void *param);
	void CloseGui(uint32_t guiId);
	void UpdateGui(uint32_t guiId, void *param);

	void Stop()
	{
		m_stopped = true;
	}

	bool IsStopped() const
	{
		return m_stopped;
	}

private:
	/* a created page and the observer it notifies */
	struct Entry {
		Entry(TelRegGuiPage *page, TelObserver *observer) : m_page(page), m_observer(observer)
		{
			if (m_page != NULL && m_observer != NULL)
				m_page->AddObserver(m_observer);
		}

		~Entry()
		{
			if (m_page != NULL && m_observer != NULL)
				m_page->RemoveObserver(m_observer);
		}

		paf::common::SharedPtr<TelRegGuiPage> m_page;
		TelObserver *m_observer;
	};

	void CreateGui(uint32_t guiId, TelObserver *observer);

	paf::map<uint32_t, paf::common::SharedPtr<Entry> > m_guiMap;
	paf::common::SharedPtr<TelRegGuiFactory> m_factory;
	bool m_stopped;
};

class TelRegGuiUtil {
public:
	static TelRegGuiType GetGuiType(int productCode, int execMode);
	static TelRegGuiAction *CreateGuiAction(const TelRegGuiType &type, paf::Plugin *plugin,
		TelRegGuiManager *manager);
	static paf::common::SharedPtr<TelRegGuiFactory> CreateGuiFactory(const TelRegGuiType &type);
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_GUI_H */
