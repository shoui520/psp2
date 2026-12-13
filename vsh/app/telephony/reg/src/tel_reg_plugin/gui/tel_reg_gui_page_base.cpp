/*
 * tel_reg_gui_page_base.cpp: TelRegGuiPageBase (3.650.011-CEX: 0x81001C2C..0x81003153).
 */
#include <stddef.h>
#include <framework.h>
#include <plugin.h>
#include <inputdevice/inputlistener.h>
#include <widget/core/environment.h>
#include <widget/core/uiinputlistener.h>
#include <widget/w_busyindicator.h>
#include "tel_reg_gui_page_base.h"
#include "tel_reg_gui_page_transition.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the busy indicator over the top page, the template it opens from and where it sits */
const uint32_t kBusyIndicatorId = 0xBE848C5F;
const uint32_t kBusyIndicatorTemplateId = 0xB4E28291;
const float kBusyIndicatorX = 410.0f;
const float kBusyIndicatorY = 200.0f;

} /* namespace */

/* the parent's child with the hash, when it is a T */
#define TEL_REG_FIND_CHILD(T, parent, hash)                                                   \
	((parent)->FindChild(paf::IDParam((hash)), 0) != NULL &&                          \
	 (parent)->FindChild(paf::IDParam((hash)), 0)->IsInherit(T::TypeName())           \
	 ? static_cast<T *>((parent)->FindChild(paf::IDParam((hash)), 0))                  \
	 : NULL)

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

/* 0x8100210A */
void TelRegGuiPageBase::ShowBusyIndicator()
{
	if (s_pages.size() == 0)
		return;

	paf::ui::Widget *scene = s_pages[s_pages.size() - 1].m_page->m_scene;

	if (scene == NULL)
		return;
	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::ui::BusyIndicator *busy = TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, scene,
		kBusyIndicatorId);

	if (busy == NULL) {
		int32_t err = s_plugin->TemplateOpen(scene, paf::IDParam(kBusyIndicatorTemplateId),
			paf::Plugin::TemplateOpenParam());

		if (err == SCE_OK)
			busy = TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, scene, kBusyIndicatorId);
	}
	if (busy != NULL) {
		busy->SetPos(paf::math::v4(kBusyIndicatorX, kBusyIndicatorY, 0.0f, 0.0f));
		busy->Start();
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

/* 0x81002528 */
void TelRegGuiPageBase::HideBusyIndicator()
{
	if (s_pages.size() == 0)
		return;

	paf::ui::Widget *scene = s_pages[s_pages.size() - 1].m_page->m_scene;

	if (scene == NULL)
		return;
	paf::thread::RMutex::main_thread_mutex.Lock();

	paf::ui::BusyIndicator *busy = TEL_REG_FIND_CHILD(paf::ui::BusyIndicator, scene,
		kBusyIndicatorId);

	if (busy != NULL)
		busy->Stop();
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
