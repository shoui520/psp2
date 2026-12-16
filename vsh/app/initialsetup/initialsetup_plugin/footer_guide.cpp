/*
 * footer_guide: Dolce/PS TV footer button guide bar (0x81024594..0x81025e64).
 */
#include "initialsetup_plugin.h"

#include <graphics/surface/surface.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>

namespace {

const char *kGuideEnterBack = "enter+back";
const char *kGuideEnter = "enter";
const char *kButtonCross = "cross";
const char *kButtonCircle = "circle";

const uint32_t kGuideTemplateId = 0xC91D6886u;
const uint32_t kGuideRootId = 0xBF806606u;
const uint32_t kGuideIconId = 0x4CE6F885u;
const uint32_t kGuideTextId = 0x9EB3BE0Eu;
const uint32_t kTexCrossId = 0x227E56EDu;
const uint32_t kTexCircleId = 0x9FC19CE1u;
const uint32_t kMsgEnterId = 0xB7F752B8u;
const uint32_t kMsgBackId = 0xAA2C6D2Au;

}

FooterGuide::~FooterGuide()
{
}

void FooterGuide::FadeOut(paf::ui::Widget *widget, bool animate)
{
	if (animate) {
		widget->SetMetaAlpha(0.0f, new paf::Timer(200.0f), 0x10003, 2, 0.0f, NULL, NULL);
	} else {
		widget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}
}

void FooterGuide::Init(paf::ui::Widget *root)
{
	m_root = root;
	Build();
	FadeOut(m_root, false);
}

void FooterGuide::FadeIn(paf::ui::Widget *widget, bool animate)
{
	if (animate) {
		widget->SetMetaAlpha(1.0f, new paf::Timer(200.0f), 0x10003, 2, 0.0f, NULL, NULL);
	} else {
		widget->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}
}

void FooterGuide::SetVisible(bool visible)
{
	if (visible) {
		FadeIn(m_root, true);
	} else {
		FadeOut(m_root, true);
	}
}

void FooterGuide::OpenGuideTemplate(const char *name)
{
	m_plugin->TemplateOpen(m_root, paf::IDParam(kGuideTemplateId),
			       paf::Plugin::TemplateOpenParam());
	paf::ui::Widget *guide = m_root->FindChild(paf::IDParam(kGuideRootId), 0);
	guide->m_name = paf::IDParam(name);

	paf::ui::Plane *crossIcon =
		(guide->FindChild(paf::IDParam(kButtonCross), 0)
			 ->FindChild(paf::IDParam(kGuideIconId), 0) != NULL &&
		 guide->FindChild(paf::IDParam(kButtonCross), 0)
			 ->FindChild(paf::IDParam(kGuideIconId), 0)
			 ->IsInherit(paf::ui::Plane::TypeName()))
			? static_cast<paf::ui::Plane *>(
				  guide->FindChild(paf::IDParam(kButtonCross), 0)
					  ->FindChild(paf::IDParam(kGuideIconId), 0))
			: static_cast<paf::ui::Plane *>(NULL);
	if (crossIcon != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(kTexCrossId));
		crossIcon->SetTexture(tex);
	}

	paf::ui::Plane *circleIcon =
		(guide->FindChild(paf::IDParam(kButtonCircle), 0)
			 ->FindChild(paf::IDParam(kGuideIconId), 0) != NULL &&
		 guide->FindChild(paf::IDParam(kButtonCircle), 0)
			 ->FindChild(paf::IDParam(kGuideIconId), 0)
			 ->IsInherit(paf::ui::Plane::TypeName()))
			? static_cast<paf::ui::Plane *>(
				  guide->FindChild(paf::IDParam(kButtonCircle), 0)
					  ->FindChild(paf::IDParam(kGuideIconId), 0))
			: static_cast<paf::ui::Plane *>(NULL);
	if (circleIcon != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex =
			m_plugin->GetTexture(paf::IDParam(kTexCircleId));
		circleIcon->SetTexture(tex);
	}
}

paf::ui::Widget *FooterGuide::FindGuide(const char *name)
{
	return m_root->FindChild(paf::IDParam(name), 0);
}

void FooterGuide::SetGuideText(paf::ui::Widget *guide, const paf::wstring &text)
{
	paf::ui::Text *label =
		(guide->FindChild(paf::IDParam(kGuideTextId), 0) != NULL &&
		 guide->FindChild(paf::IDParam(kGuideTextId), 0)
			 ->IsInherit(paf::ui::Text::TypeName()))
			? static_cast<paf::ui::Text *>(
				  guide->FindChild(paf::IDParam(kGuideTextId), 0))
			: static_cast<paf::ui::Text *>(NULL);
	if (label != NULL)
		label->SetString(text);
}

FooterGuideCircle::FooterGuideCircle()
{
}

FooterGuideCircle::~FooterGuideCircle()
{
}

void FooterGuideCircle::Build()
{
	OpenGuideTemplate(kGuideEnterBack);
	paf::ui::Widget *guide = FindGuide(kGuideEnterBack);
	UpdateLocale();

	paf::ui::Widget *cross = guide->FindChild(paf::IDParam(kButtonCross), 0);
	FadeIn(cross, false);

	paf::ui::Widget *circle = guide->FindChild(paf::IDParam(kButtonCircle), 0);
	FadeOut(circle, false);
}

void FooterGuideCircle::SetBackHidden(bool hidden)
{
	paf::ui::Widget *guide = FindGuide(kGuideEnterBack);
	if (hidden) {
		paf::ui::Widget *circle = guide->FindChild(paf::IDParam(kButtonCircle), 0);
		FadeOut(circle, true);
	} else {
		paf::ui::Widget *circle = guide->FindChild(paf::IDParam(kButtonCircle), 0);
		FadeIn(circle, true);
	}
}

void FooterGuideCircle::UpdateLocale()
{
	paf::ui::Widget *guide = FindGuide(kGuideEnterBack);

	paf::ui::Widget *cross = guide->FindChild(paf::IDParam(kButtonCross), 0);
	SetGuideText(cross, m_plugin->GetString(paf::IDParam(kMsgEnterId)));

	paf::ui::Widget *circle = guide->FindChild(paf::IDParam(kButtonCircle), 0);
	SetGuideText(circle, m_plugin->GetString(paf::IDParam(kMsgBackId)));
}

FooterGuideCross::FooterGuideCross()
{
}

FooterGuideCross::~FooterGuideCross()
{
}

void FooterGuideCross::Build()
{
	OpenGuideTemplate(kGuideEnterBack);
	paf::ui::Widget *enterBack = FindGuide(kGuideEnterBack);

	OpenGuideTemplate(kGuideEnter);
	paf::ui::Widget *enterOnly = FindGuide(kGuideEnter);

	paf::ui::Widget *cross = enterOnly->FindChild(paf::IDParam(kButtonCross), 0);
	cross->DestroyWidget();

	UpdateLocale();
	FadeOut(enterBack, false);
	FadeIn(enterOnly, false);
}

void FooterGuideCross::SetBackHidden(bool hidden)
{
	paf::ui::Widget *enterBack = FindGuide(kGuideEnterBack);
	paf::ui::Widget *enterOnly = FindGuide(kGuideEnter);

	if (hidden) {
		FadeOut(enterBack, true);
		enterOnly->SetMetaAlpha(1.0f, new paf::Timer(200.0f), 0x10003, 2, 200.0f, NULL,
					NULL);
	} else {
		FadeOut(enterOnly, true);
		enterBack->SetMetaAlpha(1.0f, new paf::Timer(200.0f), 0x10003, 2, 200.0f, NULL,
					NULL);
	}
}

void FooterGuideCross::UpdateLocale()
{
	paf::ui::Widget *enterBack = FindGuide(kGuideEnterBack);

	paf::ui::Widget *cross = enterBack->FindChild(paf::IDParam(kButtonCross), 0);
	SetGuideText(cross, m_plugin->GetString(paf::IDParam(kMsgBackId)));

	paf::ui::Widget *circle = enterBack->FindChild(paf::IDParam(kButtonCircle), 0);
	SetGuideText(circle, m_plugin->GetString(paf::IDParam(kMsgEnterId)));

	paf::ui::Widget *enterOnly = FindGuide(kGuideEnter);
	paf::ui::Widget *enterCircle = enterOnly->FindChild(paf::IDParam(kButtonCircle), 0);
	SetGuideText(enterCircle, m_plugin->GetString(paf::IDParam(kMsgEnterId)));
}
