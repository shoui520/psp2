/*
 * tel_reg_start_up_gui_for_open_sim.h: TelRegStartUpGuiForOpenSim, the initial setup's first
 * page on an open-SIM model: the SIM's APNs listed for the user to pick one, with next and
 * back buttons; and the factory that makes the list's items.
 */
#ifndef TEL_REG_START_UP_GUI_FOR_OPEN_SIM_H
#define TEL_REG_START_UP_GUI_FOR_OPEN_SIM_H

#include <stdint.h>
#include <std/map>
#include <thread/thread.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include "tel_event_cond.h"
#include "tel_observable_impl.h"
#include "tel_reg_gui.h"
#include "tel_reg_gui_page_base.h"

namespace telephony {
namespace reg {
namespace gui {

/* what the APN list tells its page: the APNs the user picked (none for the list's last item) */
class TelRegApnListListener {
public:
	virtual ~TelRegApnListListener() {}
	virtual void OnApnListPushed(const TelObjectList<TelOperatorApnInfo> &apnList) = 0;
};

/* makes the APN list's items: one for each APN, its contract's name on a button, and a last
   one for none; the current APN's item is checked */
class TelRegApnListItemFactory : public paf::ui::listview::ItemFactory {
public:
	TelRegApnListItemFactory(paf::Plugin *plugin, paf::ui::ListView *listView,
		TelRegApnListListener *listener, const TelObjectList<TelOperatorApnInfo> &apnList,
		const TelOperatorApnInfo &currentApn);
	virtual ~TelRegApnListItemFactory();

	virtual paf::ui::ListItem *Create(CreateParam &param);

	/* an item's button: its item checked, the item checked before unchecked, the listener
	   told */
	static void OnButtonDecideCallback(int32_t type, paf::ui::Handler *self,
		paf::ui::Event *event, void *userdata)
	{
		TelRegApnListItemFactory *factory =
			static_cast<TelRegApnListItemFactory *>(userdata);

		if (factory != NULL)
			factory->OnButtonDecide(type, self);
	}

	/* an item's text is laid out: the texts made as wide as the widest */
	static void OnTextReadyCallback(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata)
	{
		TelRegApnListItemFactory *factory =
			static_cast<TelRegApnListItemFactory *>(userdata);

		if (factory != NULL)
			factory->OnTextReady(type, self);
	}

private:
	void OnButtonDecide(int32_t type, paf::ui::Handler *self);
	void OnTextReady(int32_t type, paf::ui::Handler *self);

	paf::Plugin *m_plugin;
	TelRegApnListListener *m_listener;
	/* the APNs the items are made for */
	TelObjectList<TelOperatorApnInfo> m_apnList;
	TelOperatorApnInfo m_currentApn;
	paf::ui::ListView *m_listView;
	/* the item checked */
	paf::ui::ListItem *m_checkedItem;
	/* the APN the user picked, none for the last item */
	TelObjectList<TelOperatorApnInfo> m_pickedApn;
	/* the widest text laid out, at most the list's width */
	float m_textWidth;
	/* the items' texts, and whether each was made the width */
	paf::map<paf::ui::Text *, bool> m_textWidthSet;
};

class TelRegStartUpGuiForOpenSim : public TelRegGuiEventPage<TelRegStartUpGuiForOpenSim>,
				   public telephony::gui::common::TelObservableImpl<TelRegGuiPage>,
				   public TelRegApnListListener {
public:
	TelRegStartUpGuiForOpenSim();
	virtual ~TelRegStartUpGuiForOpenSim();

	virtual paf::IDParam GetPageId() const;
	/* the next button kept until an APN is picked */
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual int32_t RunJob(uint32_t jobId);
	virtual void OnJobFinished(int32_t result, uint32_t jobId);
	virtual const EventHandler *GetEventTable();
	virtual TelRegStartUpGuiForOpenSim *GetEventTarget();
	virtual void Open(void *param);
	virtual void Close();
	virtual void Update(void *param);

	/* the next button: the APN picked given to the observers, else the setup canceled */
	virtual void OnNext(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	/* the back button: the page leaves the way back */
	virtual void OnBack(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
		void *userdata);
	virtual void OnApnListPushed(const TelObjectList<TelOperatorApnInfo> &apnList);

	/* the page is in: the open goes on */
	static void OnPageInFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegStartUpGuiForOpenSim *gui =
			static_cast<TelRegStartUpGuiForOpenSim *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

	/* the page slid out: the close goes on */
	static void OnSlideOutFinished(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *tickContext, void *userContext, void *extraContext)
	{
		TelRegStartUpGuiForOpenSim *gui =
			static_cast<TelRegStartUpGuiForOpenSim *>(userContext);

		if (gui != NULL)
			gui->m_cond.Cancel();
	}

private:
	/* the job's work: the SIM's APNs read and listed, the current one picked */
	int32_t UpdateOpenSimApnList(uint32_t jobId);

	/* the APN picked, none until the user picks one or the current one is listed */
	TelObjectList<TelOperatorApnInfo> m_pickedApn;
	/* what the open and the close wait on for the page's slide */
	paf::thread::Mutex m_mutex;
	telephony::gui::common::TelEventCond m_cond;
	/* the way the page slides out: forward, or back */
	int32_t m_way;
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_START_UP_GUI_FOR_OPEN_SIM_H */
