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
class Plugin;
}


namespace telephony {
namespace reg {
namespace gui {

/* GUI ids: the pages a factory creates */
enum TelRegGuiId {
	TEL_REG_GUI_ID_MESSAGE = 0x2520CE77,
	TEL_REG_GUI_ID_WEB = 0x67F3B56B,
	TEL_REG_GUI_ID_START_UP = 0x7497F0FA
};

/* events the GUI action and pages post to the mediator */
enum TelRegGuiEvent {
	TEL_REG_GUI_EVENT_CANCELED = 0x9022,
	TEL_REG_GUI_EVENT_ACCEPTED = 0x9023,
	TEL_REG_GUI_EVENT_TO_EXIT = 0x9031,
	TEL_REG_GUI_EVENT_EMPTY_APN_INFO_LIST_ITEMS = 0x9039,
	TEL_REG_GUI_EVENT_APN_LIST_DID_CHANGE = 0x903C,
	TEL_REG_GUI_EVENT_BACK = 0x904C,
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
	TEL_REG_GUI_EVENT_INTERRUPT_UNLOAD = 0x20019
};

/* the argument of a Proc step's finished event when the user canceled the step */
#define TEL_REG_GUI_ERR_CANCELED ((int)0x80102A0C)

/* an event that carries an operator APN (category 20) */
class TelOperatorApnInfoEvent : public TelEventInfo {
public:
	virtual ~TelOperatorApnInfoEvent() {}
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
class TelRegGuiPage : public TelObservable {
public:
	virtual ~TelRegGuiPage() {}
	virtual void Open(void *param) = 0;
	virtual void Close() = 0;
	virtual void Update(void *param) = 0;
};

/* creates the pages of one GUI type by their GUI id */
class TelRegGuiFactory {
public:
	virtual ~TelRegGuiFactory() {}
	virtual TelRegGuiPage *Create(uint32_t guiId) = 0;
};

/* the top-level GUI of a GUI type, which the mediator drives: the state machine calls
   the "Proc" steps, whose results come back to the mediator as events */
class TelRegGuiAction : public TelObservableInterface {
public:
	virtual ~TelRegGuiAction() {}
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
