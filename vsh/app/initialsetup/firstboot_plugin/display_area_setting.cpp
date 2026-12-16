/*
 * firstboot_plugin/display_area_setting.cpp: HDMI display area scaling adjustment page
 * (0x810442b8..0x8104584c).
 */
#include "initialsetup_plugin/initialsetup_plugin.h"

#include <inputdevice/pad.h>
#include <std/string.h>
#include <widget/core/event.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

struct AvConfigScalingRatio {
	uint32_t size;
	int32_t ratio;
};

extern "C" int32_t sceAVConfigHdmiSetOutScalingRatio(const AvConfigScalingRatio *ratio);

static const int32_t kMinScalingRatio = 900000000;
static const int32_t kMaxScalingRatio = 1000000000;
static const int32_t kScalingStep = 1838236;
static const float kCornerPi = 3.1415927f;

static paf::ui::Plane *findPlane(paf::ui::Widget *parent, const char *name)
{
	if (parent->FindChild(paf::IDParam(name), 0) != NULL &&
	    parent->FindChild(paf::IDParam(name), 0)->IsInherit(paf::ui::Plane::TypeName()))
		return static_cast<paf::ui::Plane *>(parent->FindChild(paf::IDParam(name), 0));
	return NULL;
}

static inline paf::ui::Text *findText(paf::ui::Widget *parent, const char *name)
{
	if (parent->FindChild(paf::IDParam(name), 0) != NULL &&
	    parent->FindChild(paf::IDParam(name), 0)->IsInherit(paf::ui::Text::TypeName()))
		return static_cast<paf::ui::Text *>(parent->FindChild(paf::IDParam(name), 0));
	return NULL;
}

static void applyScalingRatio(int32_t ratio)
{
	AvConfigScalingRatio param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.size = sizeof(param);
	param.ratio = ratio;
	sceAVConfigHdmiSetOutScalingRatio(&param);
}

DisplayAreaSetting::DisplayAreaSetting(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_basePlane(NULL),
	  m_callback(NULL),
	  m_userdata(NULL),
	  m_showBack(false),
	  m_canceled(false),
	  m_backLabelMode(0),
	  m_guideMessage("")
{
	m_guideMessage.SetID("msg_display_area_settings_guide");
}

DisplayAreaSetting::~DisplayAreaSetting()
{
}

void DisplayAreaSetting::BuildPage()
{
	paf::Plugin::PageOpenParam openParam;
	openParam.option = 1;
	openParam.fade = true;
	openParam.fade_time_ms = 200.0f;
	openParam.transition_type = (paf::Plugin::TransitionType)0;

	paf::ui::Scene *scene = m_plugin->PageOpen(paf::IDParam("DisplayAreaSetting"), openParam);
	ScePafWidget_42C5A4D4(scene, 0, 0);
	scene->EnableEvent(0xFFF0);
	scene->AddEventCallback(0x10001, OnKeyEvent, this);
	scene->AddEventCallback(0x10003, OnKeyEvent, this);
	scene->SetFocus(NULL);

	paf::Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(scene, paf::IDParam("_da_template_main"), tplParam);

	m_basePlane = findPlane(scene, "base_plane");

	paf::ui::Widget *tl = m_basePlane->FindChild(paf::IDParam("corner_top_left"), 0);
	tl->SetRot(paf::math::v4(0.0f, kCornerPi, 0.0f, 0.0f), 0, NULL,
		   paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);

	paf::ui::Widget *tr = m_basePlane->FindChild(paf::IDParam("corner_top_right"), 0);
	tr->SetRot(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), 0, NULL,
		   paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);

	paf::ui::Widget *bl = m_basePlane->FindChild(paf::IDParam("corner_bottom_left"), 0);
	bl->SetRot(paf::math::v4(0.0f, 0.0f, kCornerPi, 0.0f), 0, NULL,
		   paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);

	paf::ui::Widget *br = m_basePlane->FindChild(paf::IDParam("corner_bottom_right"), 0);
	br->SetRot(paf::math::v4(kCornerPi, 0.0f, 0.0f, 0.0f), 0, NULL,
		   paf::ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);

	paf::ui::Widget *baseBox = m_basePlane->FindChild(paf::IDParam("base_box"), 0);
	paf::ui::Text *guide = findText(baseBox, "guide");
	const wchar_t *guideStr = m_plugin->GetString(m_guideMessage);
	guide->SetString(paf::wstring(guideStr != NULL ? guideStr : L""));

	paf::ui::Widget *cross = m_basePlane->FindChild(paf::IDParam("cross"), 0);
	paf::ui::Text *crossGuide = findText(cross, "cross_guide");
	paf::ui::Widget *circle = m_basePlane->FindChild(paf::IDParam("circle"), 0);
	paf::ui::Text *circleGuide = findText(circle, "circle_guide");

	if (ScePafMisc_9CB5D72E() != 0) {
		const wchar_t *enterStr = m_plugin->GetString(paf::IDParam("msg_enter"));
		crossGuide->SetString(paf::wstring(enterStr != NULL ? enterStr : L""));
		if (m_showBack) {
			const char *backId = (m_backLabelMode == 1) ? "msg_back" : "msg_cancel_vb";
			const wchar_t *backStr = m_plugin->GetString(paf::IDParam(backId));
			circleGuide->SetString(paf::wstring(backStr != NULL ? backStr : L""));
		} else {
			circle->DestroyWidget();
		}
	} else {
		const wchar_t *enterStr = m_plugin->GetString(paf::IDParam("msg_enter"));
		circleGuide->SetString(paf::wstring(enterStr != NULL ? enterStr : L""));
		if (m_showBack) {
			const char *backId = (m_backLabelMode == 1) ? "msg_back" : "msg_cancel_vb";
			const wchar_t *backStr = m_plugin->GetString(paf::IDParam(backId));
			crossGuide->SetString(paf::wstring(backStr != NULL ? backStr : L""));
		} else {
			cross->DestroyWidget();
		}
	}

	scene->AddEventCallback(0x00100002, OnPageClose, this);
}

void DisplayAreaSetting::Open(int32_t scalingRatio, bool showBack, Callback callback,
			      void *userdata)
{
	m_ratio = scalingRatio;
	m_initialRatio = scalingRatio;
	m_showBack = showBack;
	m_canceled = false;
	m_callback = callback;
	m_userdata = userdata;
	BuildPage();
}

void DisplayAreaSetting::SetBackEnabled(int32_t enabled)
{
	m_backLabelMode = enabled;
}

void DisplayAreaSetting::SetGuideMessage(const paf::IDParam &messageId)
{
	m_guideMessage = messageId;
}

__attribute__((noinline)) void DisplayAreaSetting::Cancel()
{
	if (!m_showBack)
		return;
	m_ratio = m_initialRatio;
	m_canceled = true;
	applyScalingRatio(m_ratio);

	paf::Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	closeParam.fade_time_ms = 200.0f;
	closeParam.transition_type = (paf::Plugin::TransitionType)0;
	m_plugin->PageClose(m_basePlane->m_scene->m_name, closeParam);
}

void DisplayAreaSetting::OnKeyEvent(int32_t eventId, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userdata)
{
	(void)handler;
	DisplayAreaSetting *self = static_cast<DisplayAreaSetting *>(userdata);
	if (eventId != 0x10001 && eventId != 0x10003)
		return;

	uint8_t key = (uint8_t)event->m_detail;
	switch (key) {
	case 0x1C:
		self->Cancel();
		break;
	case 0x1B: {
		self->m_canceled = false;
		paf::Plugin::PageCloseParam closeParam;
		closeParam.fade = true;
		closeParam.fade_time_ms = 200.0f;
		closeParam.transition_type = (paf::Plugin::TransitionType)0;
		self->m_plugin->PageClose(self->m_basePlane->m_scene->m_name, closeParam);
		break;
	}
	case 2:
		if (self->m_ratio > kMinScalingRatio) {
			int32_t next = self->m_ratio - kScalingStep;
			if (next < kMinScalingRatio)
				next = kMinScalingRatio;
			else if (next > kMaxScalingRatio)
				next = kMaxScalingRatio;
			self->m_ratio = next;
			applyScalingRatio(self->m_ratio);
		}
		break;
	case 1:
		if (self->m_ratio < kMaxScalingRatio) {
			int32_t next = self->m_ratio + kScalingStep;
			if (next < kMinScalingRatio)
				next = kMinScalingRatio;
			else if (next > kMaxScalingRatio)
				next = kMaxScalingRatio;
			self->m_ratio = next;
			applyScalingRatio(self->m_ratio);
		}
		break;
	default:
		break;
	}
}

void DisplayAreaSetting::OnPageClose(int32_t eventId, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	DisplayAreaSetting *self = static_cast<DisplayAreaSetting *>(userdata);
	int32_t ratio = self->m_canceled ? -1 : self->m_ratio;
	if (self->m_callback != NULL)
		self->m_callback(ratio, self->m_userdata);
}
