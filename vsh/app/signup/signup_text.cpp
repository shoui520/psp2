/*
 * signup_text.cpp: Title header view (template_title, progress, PSN logo)
 * (0x810284f6..0x81028b7a).
 */
#include <stddef.h>
#include <stdint.h>
#include <versatileparam/idparam.h>
#include <math/math.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <graphics/text/text_style.h>
#include "signup_env.h"

using namespace paf;
using namespace paf::ui;

#define RCO_TEMPLATE_TITLE	0x9879D3D9U
#define RCO_TITLE_NAME		0x5990D060U
#define RCO_TEMPLATE_PSN_LOGO	0x9ECF2C08U
#define RCO_TITLE_BASE		0x8EF6898FU
#define RCO_TEMPLATE_PROGRESS	0xA09CB7E8U
#define RCO_PROGRESS_BASE	0x916226C4U

static const uint32_t s_titleStyleIds[6] = {
	0x39343E71U, 0x7BD1C964U, 0x40010FBFU,
	0x59D72900U, 0xE11ED089U, 0x61816B53U
};

extern void SignupSetAutoShrinkText(Widget *widget, const wchar_t *text, float maxWidth);

SignupTitleView::SignupTitleView()
	: m_titleWidget(NULL),
	  m_progressWidget(NULL),
	  m_titleName(""),
	  m_titleHash(0),
	  m_styleIndex(6)
{
}

SignupTitleView::~SignupTitleView()
{
}

void SignupTitleView::OpenBase(Widget *parent)
{
	Plugin::TemplateOpenParam param;
	if (SignupTemplateOpen(parent, IDParam("", RCO_TEMPLATE_TITLE), param) >= 0)
		m_titleWidget = parent->FindChild(IDParam("", RCO_TITLE_NAME), 0);
}

void SignupTitleView::UpdateTitle()
{
	if (m_titleWidget == NULL)
		return;

	scePafWidgetSetFontSize(m_titleWidget, 32.0f, graph::TextStyleAttribute_Point, 0, 0);
	const wchar_t *text = NULL;
	if (m_titleHash != 0) {
		IDParam param(m_titleName.c_str(), m_titleHash);
		text = SignupGetString(param);
	} else if (m_styleIndex != 6) {
		text = SignupGetString(IDParam("", s_titleStyleIds[m_styleIndex]));
	}

	float maxWidth = 0.0f;
	if (m_styleIndex != 6) {
		if (m_progressWidget != NULL) {
			Widget *child = m_progressWidget->GetChild(0);
			if (child != NULL) {
				math::v4 size(20.0f, 24.0f, 0.0f, 0.0f);
				child->SetSize(size, NULL, 0x10004, 0.0f, 0, NULL);
			}
		}
		maxWidth = 91.0f;
	}
	SignupSetAutoShrinkText(m_titleWidget, text, maxWidth);
}

void SignupTitleView::Init(Widget *parent, const IDParam &titleId, bool showLogo)
{
	m_titleName = titleId.m_id;
	m_titleHash = titleId.m_idhash;
	OpenBase(parent);
	UpdateTitle();
	if (showLogo) {
		Plugin::TemplateOpenParam param;
		SignupTemplateOpen(m_titleWidget, IDParam("", RCO_TEMPLATE_PSN_LOGO), param);
	}
}

void SignupTitleView::InitWithStyle(Widget *parent, int32_t styleIndex)
{
	if (styleIndex == 6)
		return;
	m_styleIndex = styleIndex;
	OpenBase(parent);
	Widget *base = parent->FindChild(IDParam("", RCO_TITLE_BASE), 0);
	Plugin::TemplateOpenParam param;
	if (SignupTemplateOpen(base, IDParam("", RCO_TEMPLATE_PROGRESS), param) >= 0) {
		m_progressWidget = parent->FindChild(IDParam("", RCO_PROGRESS_BASE), 0);
		UpdateTitle();
	}
}

void SignupTitleView::InitWithTitleAndStyle(Widget *parent, const IDParam &titleId,
					    int32_t styleIndex)
{
	if (styleIndex == 6)
		return;
	m_titleName = titleId.m_id;
	m_titleHash = titleId.m_idhash;
	m_styleIndex = styleIndex;
	OpenBase(parent);
	Widget *base = parent->FindChild(IDParam("", RCO_TITLE_BASE), 0);
	Plugin::TemplateOpenParam param;
	if (SignupTemplateOpen(base, IDParam("", RCO_TEMPLATE_PROGRESS), param) >= 0) {
		m_progressWidget = parent->FindChild(IDParam("", RCO_PROGRESS_BASE), 0);
		UpdateTitle();
	}
}
