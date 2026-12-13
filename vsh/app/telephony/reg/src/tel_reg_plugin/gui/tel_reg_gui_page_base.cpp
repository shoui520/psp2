/*
 * tel_reg_gui_page_base.cpp: TelRegGuiPageBase (3.650.011-CEX: 0x81001C2C..0x81003153).
 */
#include <stddef.h>
#include <framework.h>
#include <plugin.h>
#include <inputdevice/inputlistener.h>
#include <widget/core/environment.h>
#include <widget/core/uiinputlistener.h>
#include "tel_reg_gui_page_base.h"
#include "tel_reg_gui_page_transition.h"

namespace telephony {
namespace reg {
namespace gui {

/* hands the analog sticks' input to the open pages that take it (name ours) */
class TelRegGuiInputListener : public paf::ui::UIInputGestureListener {
public:
	TelRegGuiInputListener(paf::ui::Environment *env) : paf::ui::UIInputGestureListener(env)
	{
		m_type = paf::inputdevice::DEVICE_TYPE_ANALOG;
	}

	virtual ~TelRegGuiInputListener()
	{
	}

	virtual void OnUpdate(const paf::inputdevice::Data *data);
};

/* 0x81001C2C */
void TelRegGuiInputListener::OnUpdate(const paf::inputdevice::Data *data)
{
	paf::vector<TelRegGuiPageBase::PageEntry> &pages = TelRegGuiPageBase::s_pages;

	for (paf::vector<TelRegGuiPageBase::PageEntry>::iterator it = pages.begin();
	     it != pages.end(); ++it) {
		if (it->m_page->m_analogInput)
			it->m_page->OnAnalogInput(data);
	}
}

paf::Plugin *TelRegGuiPageBase::s_plugin = NULL;
paf::vector<TelRegGuiPageBase::PageEntry> TelRegGuiPageBase::s_pages(
	(paf::allocator<TelRegGuiPageBase::PageEntry>()));
TelRegGuiPageTransition TelRegGuiPageBase::s_transition;
bool TelRegGuiPageBase::s_stopped;
paf::common::SharedPtr<paf::inputdevice::InputListener> TelRegGuiPageBase::s_inputListener;

/* 0x81001CE6 */
TelephonyResult TelRegGuiPageBase::Prepare(paf::Plugin *plugin)
{
	s_plugin = plugin;
	s_stopped = false;
	return s_transition.Prepare(plugin);
}

/* 0x81001D0E: only while the buttons move the focus */
void TelRegGuiPageBase::CreateInputListener()
{
	paf::Framework *framework = paf::Framework::Instance();

	if (framework == NULL)
		return;

	paf::ui::Environment *env = framework->GetEnvironmentInstance();

	if (env == NULL || !env->m_focus_enabled || s_inputListener.get() != NULL)
		return;

	TelRegGuiInputListener *listener =
		new TelRegGuiInputListener(framework->GetEnvironmentInstance());

	if (listener != NULL)
		s_inputListener = paf::common::SharedPtr<paf::inputdevice::InputListener>(listener);
}

/* 0x81001FC6 */
TelephonyResult TelRegGuiPageBase::Initialize()
{
	TelephonyResult ret;

	CreateInputListener();
	return s_transition.Initialize();
}

/* 0x8100200A: Sony's build keeps it out of line */
__attribute__((noinline)) void TelRegGuiPageBase::DestroyInputListener()
{
	if (s_inputListener.get() != NULL)
		paf::inputdevice::DelInputListener(s_inputListener);
	s_inputListener.reset();
}

/* 0x8100209E */
TelephonyResult TelRegGuiPageBase::Terminate()
{
	TelephonyResult ret;

	DestroyInputListener();
	s_stopped = true;
	s_transition.Terminate();
	s_pages.clear();
	return ret;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
