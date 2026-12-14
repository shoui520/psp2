/*
 * System settings overlay dialog page (0x81000f0c..0x81002730):
 * opens a modal/animated settings overlay page with optional text, progress bar, and buttons.
 */
#include <stddef.h>
#include <scetypes.h>
#include <sce_atomic.h>
#include <math/using_vectormath/quaternion.h>
#include <math/using_vectormath/v3.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <std/string>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include "app_settings_error.h"

#define DIALOG_ID_HEADER_BUTTON		0x8211F03Fu
#define DIALOG_ID_PAGE_TEMPLATE		0x372B602Cu
#define DIALOG_ID_CONTAINER_BOX		0xC8DB4832u
#define DIALOG_ID_TEXT_TEMPLATE		0x5C35FCDDu
#define DIALOG_ID_TEXT_WIDGET		0xB0EB8E22u
#define DIALOG_ID_SPACER_STYLE		0x5F7B332Bu
#define DIALOG_ID_PROGRESS_TEMPLATE	0xF3D6DCE2u
#define DIALOG_ID_PROGRESS_BAR		0x34357958u
#define DIALOG_ID_BUTTON_PLANE		0x3904B5BBu

#define DIALOG_ANIM_SLIDE_IN		0x01u
#define DIALOG_ANIM_SLIDE_OUT		0x04u
#define DIALOG_ANIM_FLIP_OUT		0x08u
#define DIALOG_ANIM_FLIP_IN		0x10u
#define DIALOG_ANIM_FADE_IN		0x20u
#define DIALOG_ANIM_FADE_OUT		0x40u

#define DIALOG_PI_OVER_4		0.78539819f

#define DIALOG_FIND_CHILD_OF_TYPE(parent, hash, type)                                              \
	(((parent)->FindChild(paf::IDParam("", (hash)), 0) != NULL &&                              \
	  (parent)->FindChild(paf::IDParam("", (hash)), 0)->IsInherit(type::TypeName())) ?         \
		 static_cast<type *>((parent)->FindChild(paf::IDParam("", (hash)), 0)) :           \
		 NULL)

struct SettingsDialogOpenParam {
	const char *pageName;
	SceUInt32 reserved[3];
	paf::Plugin *targetPlugin;
	SceUInt32 animFlags;
};

struct SettingsDialogButtonParam {
	paf::wstring label;
	paf::ui::HandlerCB callback;
};

class SettingsDialogPage {
public:
	SceInt32 open(const SettingsDialogOpenParam *param);
	void close(SceInt32 animFlags);
	paf::ui::Box *getContainerBox();
	paf::ui::Text *addText(const char *id, const paf::wstring &text, paf::ui::Widget *parent);
	paf::ui::ProgressBar *addProgressBar(const char *id, paf::ui::Widget *parent);
	SceInt32 setupButton(const SettingsDialogButtonParam &param, const char *buttonId,
			     paf::ui::Widget *parent, void *userData);

	paf::string m_pageName;
	paf::ui::Scene *m_scene;
	paf::Plugin *m_targetPlugin;
	paf::Plugin *m_mainPlugin;
	SceUInt32 m_animFlags;
	volatile SceInt32 m_closing;
};

static void onDialogPageTerm(SceInt32 type, paf::ui::Handler *handler, paf::ui::Event *event,
			     void *userData)
{
	SettingsDialogPage *page = (SettingsDialogPage *)userData;
	if (page != NULL)
		delete page;
}

static void onDialogCloseAnimFinish(paf::Timer *timer, paf::ui::AnimListener *listener,
				    void *tickContext, void *userData, void *extraContext)
{
	SettingsDialogPage *page = (SettingsDialogPage *)userData;
	page->m_targetPlugin->PageClose(paf::IDParam(page->m_pageName),
					paf::Plugin::PageCloseParam());
}

SceInt32 SettingsDialogPage::open(const SettingsDialogOpenParam *param)
{
	m_mainPlugin = paf::Plugin::Find("system_settings_main");
	if (m_mainPlugin == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_NO_PLUGIN;

	m_targetPlugin = param->targetPlugin;
	m_pageName = param->pageName;
	m_animFlags = param->animFlags;

	paf::Plugin::PageOpenParam openParam;
	openParam.option = 1;
	m_scene = m_targetPlugin->PageOpen(paf::IDParam(m_pageName), openParam);
	if (m_scene == NULL)
		return SCE_APP_SETTINGS_ERROR_UI_PAGE_OPEN;

	m_scene->AddEventListener(paf::ui::Handler::CB_STATE_TERM,
				  new paf::ui::EventCBListener(onDialogPageTerm, this), false);

	paf::ui::Button *headerButton =
		DIALOG_FIND_CHILD_OF_TYPE(m_scene, DIALOG_ID_HEADER_BUTTON, paf::ui::Button);
	if (headerButton != NULL)
		headerButton->DestroyWidget();

	SceInt32 ret = m_mainPlugin->TemplateOpen(m_scene,
						  paf::IDParam("", DIALOG_ID_PAGE_TEMPLATE),
						  paf::Plugin::TemplateOpenParam());
	if (ret != SCE_OK)
		return ret;

	if ((m_animFlags & DIALOG_ANIM_SLIDE_IN) != 0) {
		paf::math::v4 startPos(440.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 endPos(0.0f, 0.0f, 0.0f, 0.0f);
		m_scene->SetPos(startPos, NULL, 0x10000);
		m_scene->SetPos(endPos, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT), 0x10000);
	}

	if ((m_animFlags & DIALOG_ANIM_FLIP_IN) != 0) {
		m_scene->SetMetaAlpha(0.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA);
		m_scene->SetMetaAlpha(1.0f, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT),
				      paf::ui::Widget::ANIM_META_ALPHA);

		paf::math::v4 center =
			m_scene->GetPosCenter(1, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		m_scene->SetAlign(1, m_scene->m_align_y, m_scene->m_align_z, NULL);
		m_scene->SetPosCenter(center);

		paf::math::v4 pos =
			m_scene->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 startPos = pos + paf::math::v4(-60.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 endPos(-480.0f, 0.0f, 0.0f, 0.0f);
		paf::math::quaternion startQuat =
			paf::math::quaternion::FromEulerAnglesXYZ(
				paf::math::v3(0.0f, DIALOG_PI_OVER_4, 0.0f));
		paf::math::quaternion endQuat(0.0f, 0.0f, 0.0f, 1.0f);

		m_scene->SetPos(startPos, NULL, 0x10000);
		m_scene->SetQuat(startQuat, NULL, paf::ui::Widget::ANIM_QUAT);
		m_scene->SetPos(endPos, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT), 0x10000);
		m_scene->SetQuat(endQuat, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT),
				 paf::ui::Widget::ANIM_QUAT);
	}

	if ((m_animFlags & DIALOG_ANIM_FADE_IN) != 0) {
		m_scene->SetMetaAlpha(0.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA);
		m_scene->SetMetaAlpha(1.0f, new paf::Timer(400.0f, paf::Timer::FUNC_LINEAR),
				      paf::ui::Widget::ANIM_META_ALPHA);
	}

	return SCE_OK;
}

void SettingsDialogPage::close(SceInt32 animFlags)
{
	if (m_scene == NULL)
		return;
	if (sceAtomicCompareAndSwap32AcqRel(&m_closing, 0, 1) == 1)
		return;

	if (animFlags != -1)
		m_animFlags = animFlags;

	if ((m_animFlags & DIALOG_ANIM_FLIP_OUT) != 0) {
		m_scene->SetMetaAlpha(0.0f, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT),
				      paf::ui::Widget::ANIM_META_ALPHA);

		paf::math::v4 center =
			m_scene->GetPosCenter(1, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		m_scene->SetAlign(1, m_scene->m_align_y, m_scene->m_align_z, NULL);
		m_scene->SetPosCenter(center);

		paf::math::v4 pos =
			m_scene->GetPos(1, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 endPos = pos + paf::math::v4(-60.0f, 0.0f, 0.0f, 0.0f);
		m_scene->SetPos(endPos, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT), 0x10000);

		paf::math::quaternion endQuat =
			paf::math::quaternion::FromEulerAnglesXYZ(
				paf::math::v3(0.0f, DIALOG_PI_OVER_4, 0.0f));
		m_scene->SetQuat(endQuat, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT),
				 paf::ui::Widget::ANIM_QUAT, 0, 0.0f, onDialogCloseAnimFinish,
				 this);
	} else if ((m_animFlags & DIALOG_ANIM_SLIDE_OUT) != 0) {
		m_scene->SetMetaAlpha(0.0f, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT),
				      paf::ui::Widget::ANIM_META_ALPHA);
		paf::math::v4 startPos(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 endPos(440.0f, 0.0f, 0.0f, 0.0f);
		m_scene->SetPos(startPos, NULL, 0x10000);
		m_scene->SetPos(endPos, new paf::Timer(400.0f, paf::Timer::FUNC_QUAD_OUT), 0x10000,
				0, 0.0f, onDialogCloseAnimFinish, this);
	} else if ((m_animFlags & DIALOG_ANIM_FADE_OUT) != 0) {
		m_scene->SetMetaAlpha(1.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA);
		m_scene->SetMetaAlpha(0.0f, new paf::Timer(200.0f, paf::Timer::FUNC_LINEAR),
				      paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				      onDialogCloseAnimFinish, this);
	} else if (m_targetPlugin != NULL) {
		m_targetPlugin->PageClose(paf::IDParam(m_pageName), paf::Plugin::PageCloseParam());
	}
}

paf::ui::Box *SettingsDialogPage::getContainerBox()
{
	if (m_scene == NULL)
		return NULL;
	return DIALOG_FIND_CHILD_OF_TYPE(m_scene, DIALOG_ID_CONTAINER_BOX, paf::ui::Box);
}

paf::ui::Text *SettingsDialogPage::addText(const char *id, const paf::wstring &text,
					   paf::ui::Widget *parent)
{
	if (m_scene == NULL)
		return NULL;
	if (parent == NULL)
		parent = getContainerBox();

	if (m_mainPlugin->TemplateOpen(parent, paf::IDParam("", DIALOG_ID_TEXT_TEMPLATE),
				       paf::Plugin::TemplateOpenParam()) != SCE_OK)
		return NULL;

	paf::ui::Text *textWidget =
		DIALOG_FIND_CHILD_OF_TYPE(parent, DIALOG_ID_TEXT_WIDGET, paf::ui::Text);
	if (textWidget == NULL)
		return NULL;

	textWidget->m_name.SetID(id);
	textWidget->SetString(text);
	return textWidget;
}

paf::ui::ProgressBar *SettingsDialogPage::addProgressBar(const char *id, paf::ui::Widget *parent)
{
	if (m_scene == NULL || m_mainPlugin == NULL)
		return NULL;
	if (parent == NULL)
		parent = getContainerBox();

	paf::ui::Widget *spacer = m_mainPlugin->CreateWidget(
		parent, paf::ui::Plane::TypeName(), paf::IDParam(""),
		paf::IDParam("", DIALOG_ID_SPACER_STYLE));
	spacer->SetSize(paf::math::v4(0.0f, 7.0f, 0.0f, 0.0f), NULL, paf::ui::Widget::ANIM_SIZE);
	spacer->SetAdjust(0);

	if (m_mainPlugin->TemplateOpen(parent, paf::IDParam("", DIALOG_ID_PROGRESS_TEMPLATE),
				       paf::Plugin::TemplateOpenParam()) != SCE_OK)
		return NULL;

	paf::ui::Box *box = getContainerBox();
	paf::ui::ProgressBar *bar =
		DIALOG_FIND_CHILD_OF_TYPE(box, DIALOG_ID_PROGRESS_BAR, paf::ui::ProgressBar);
	if (bar == NULL)
		return NULL;

	bar->m_name.SetID(id);
	return bar;
}

SceInt32 SettingsDialogPage::setupButton(const SettingsDialogButtonParam &param,
					 const char *buttonId, paf::ui::Widget *parent,
					 void *userData)
{
	if (userData == NULL)
		userData = this;

	paf::ui::Plane *plane =
		DIALOG_FIND_CHILD_OF_TYPE(parent, DIALOG_ID_BUTTON_PLANE, paf::ui::Plane);
	if (plane != NULL) {
		paf::ui::Widget *child = plane->FindChild(paf::IDParam(buttonId), 0);
		if (child != NULL &&
		    plane->FindChild(paf::IDParam(buttonId), 0)->IsInherit(
			    paf::ui::Button::TypeName())) {
			paf::ui::Button *button = static_cast<paf::ui::Button *>(
				plane->FindChild(paf::IDParam(buttonId), 0));
			if (button != NULL) {
				button->SetString(param.label);
				button->AddEventListener(
					paf::ui::ButtonBase::CB_BTN_DECIDE,
					new paf::ui::EventCBListener(param.callback, userData),
					true);
				button->Enable(false);
			}
		}
	}
	return SCE_OK;
}
