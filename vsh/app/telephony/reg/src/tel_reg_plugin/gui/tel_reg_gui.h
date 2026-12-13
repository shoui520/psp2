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

/* the top-level GUI of a GUI type, which the mediator drives */
class TelRegGuiAction : public TelObservable {
public:
	virtual ~TelRegGuiAction() {}
	virtual TelephonyResult Initialize() = 0;
	virtual TelephonyResult Terminate() = 0;
};

class TelRegGuiManager;

class TelRegGuiMediator : public TelObserver {
public:
	TelRegGuiMediator(paf::Plugin *plugin, TelRegGuiAction *action);
	virtual ~TelRegGuiMediator();
	virtual void OnNotify(const TelEventInfo &event);
	virtual TelephonyResult Stop();

	TelephonyResult Initialize();
	TelephonyResult Start();
	TelephonyResult Terminate();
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
