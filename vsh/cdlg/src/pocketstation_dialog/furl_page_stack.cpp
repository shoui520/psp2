/*
 * ScePocsDialogPlugin: FurlPageController, ManualAnalogListener, and
 * PageHistoryStack (0x8101002E..0x81010544).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <math/math.h>
#include <timer/timer.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/pad/pad.h>
#include <widget/core/widget.h>
#include "pocketstation_menu.h"
#include "furl_page_stack.h"

using namespace paf;

static const SceInt32 kStickDeadzone = 37;
FurlPageController *FurlPageController::s_instance = NULL;

/* 0x8101002E */
ui::Widget *FurlPageController::Pop(void)
{
	return m_furlStack.Pop();
}

/* 0x81010038 */
void FurlPageController::PushWithFade(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	widget->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	Timer *timer = new Timer(200.0f, 0, 0, -1, NULL);
	widget->SetMetaAlpha(1.0f, timer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_furlStack.Push(widget);
}

/* 0x810100E2 */
void FurlPageController::Create(Plugin *plugin, ui::Widget *rootWidget)
{
	if (s_instance != NULL)
		return;

	FurlPageController *ctrl = static_cast<FurlPageController *>(
		operator new(sizeof(FurlPageController)));
	if (ctrl != NULL) {
		ctrl->m_plugin = plugin;
		ctrl->m_rootWidget = rootWidget;
		new (&ctrl->m_furlStack) FurlStack(false);
		ctrl->m_furlStack.SetUseOverlay(true);
		if (!PocketStationMenuIsFurlAnimEnabled()) {
			ctrl->m_furlStack.SetLayerParam(1, 0.0f, 0.0f, 0.0f);
			ctrl->m_furlStack.SetAnimDuration(200.0f);
		}
	}
	s_instance = ctrl;
}

/* 0x8101015A */
void FurlPageController::Destroy(void)
{
	if (s_instance != NULL) {
		s_instance->m_furlStack.~FurlStack();
		operator delete(s_instance);
	}
	s_instance = NULL;
}

/* 0x81010188 */
ManualAnalogListener::ManualAnalogListener(ui::Environment *env)
	: ui::UIInputGestureListener(env)
	, m_prevStick(0.0f, 0.0f)
	, m_curStick(0.0f, 0.0f)
	, m_repeatCount(0)
	, m_reserved(0)
{
	m_type = inputdevice::DEVICE_TYPE_PAD;
}

/* 0x810102E4 / 0x810103A6 */
ManualAnalogListener::~ManualAnalogListener()
{
}

/* 0x810103B6 */
void ManualAnalogListener::OnUpdate(const inputdevice::Data *data)
{
	const inputdevice::pad::Data *pad = data->m_pad_data;
	sce_paf_abs((int)pad->lx - inputdevice::pad::Data::STICK_CENTER);
	sce_paf_abs((int)pad->ly - inputdevice::pad::Data::STICK_CENTER);

	float rx = 0.0f;
	if (sce_paf_abs((int)pad->rx - inputdevice::pad::Data::STICK_CENTER) >= kStickDeadzone)
		rx = (float)((int)pad->rx - inputdevice::pad::Data::STICK_CENTER);

	float ry = 0.0f;
	if (sce_paf_abs((int)pad->ry - inputdevice::pad::Data::STICK_CENTER) >= kStickDeadzone)
		ry = (float)((int)pad->ry - inputdevice::pad::Data::STICK_CENTER);

	if (rx == 0.0f && ry == 0.0f) {
		m_repeatCount = 0;
	} else {
		++m_repeatCount;
		if (m_repeatCount >= 4)
			m_repeatCount = 1;
	}

	math::v2 stick(0.0f, ry);
	PocketStationMenuOnRightStick(stick);
}

/* 0x81010474 */
PageHistoryStack::~PageHistoryStack()
{
	if (m_entries != NULL) {
		if (!m_entries->empty()) {
			for (vector<PageHistoryEntry *>::iterator it = m_entries->begin();
			     it != m_entries->end(); ++it) {
				PageHistoryEntry *entry = *it;
				if (entry != NULL) {
					if (entry->widget != NULL)
						entry->widget = NULL;
					if (!entry->pageId.empty())
						entry->pageId.erase(0, (size_t)-1);
					delete entry;
					*it = NULL;
				}
			}
		}
		delete m_entries;
		m_entries = NULL;
	}
}

/* 0x8101050C */
PageHistoryEntry *PageHistoryStack::GetFromTop(SceInt32 depth)
{
	if (m_entries == NULL)
		return NULL;
	SceInt32 count = (SceInt32)m_entries->size();
	if (count <= 0)
		return NULL;
	if (depth <= 0)
		return (*m_entries)[count - 1];
	if (count <= depth)
		return NULL;
	return (*m_entries)[count - depth - 1];
}
