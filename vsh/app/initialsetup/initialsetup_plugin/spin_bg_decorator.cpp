/*
 * SpinBgDecorator (spin_bg_decorator.h).
 */
#include "spin_bg_decorator.h"

const SpinBgConfig kSpinBgNormal = {
	"tex_spin_center",
	"tex_spin_base",
	"tex_spin_line_highlight",
	"tex_spin_line_shadow",
	294.0f
};

const SpinBgConfig kSpinBgLow = {
	"tex_spin_center",
	"tex_spin_base",
	"tex_spin_line_highlight_low",
	"tex_spin_line_shadow_low",
	230.0f
};

SpinBgDecorator::SpinBgDecorator(paf::Plugin *plugin, const SpinBgConfig &config)
	: m_plugin(plugin),
	  m_centerTex(config.centerTex),
	  m_baseTex(config.baseTex),
	  m_highlightTex(config.highlightTex),
	  m_shadowTex(config.shadowTex),
	  m_height(config.height)
{
}

SpinBgDecorator::~SpinBgDecorator()
{
}

void SpinBgDecorator::BuildBackground(paf::ui::Widget *parent, float totalWidth)
{
	paf::intrusive_ptr<paf::graph::Surface> centerSurf =
		m_plugin->GetTexture(paf::IDParam(m_centerTex));
	if (centerSurf.get() != NULL) {
		paf::ui::Plane *center = new paf::ui::Plane(parent, NULL);
		center->SetSize(paf::math::v4(totalWidth, 54.0f, 0.0f, 0.0f));
		center->SetTexture(centerSurf);
		center->m_hit_detect_mode = 3;
		center->m_hit_detect_b_mode = 3;
	}

	paf::intrusive_ptr<paf::graph::Surface> baseSurf =
		m_plugin->GetTexture(paf::IDParam(m_baseTex));
	if (baseSurf.get() != NULL) {
		paf::ui::Plane *base = new paf::ui::Plane(parent, NULL);
		base->SetSize(paf::math::v4(totalWidth, m_height, 0.0f, 0.0f));
		base->SetTexture(baseSurf);
		base->m_hit_detect_mode = 3;
		base->m_hit_detect_b_mode = 3;
	}
}

float SpinBgDecorator::GetSpinHeight() const
{
	return m_height - (float)((int32_t)m_height % 32);
}

void SpinBgDecorator::DecorateSpin(paf::ui::Widget *spin)
{
	float lineHeight = m_height - (float)((int32_t)m_height % 32);
	float spinWidth = spin->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	float leftX = spinWidth * -0.5f + 1.0f;
	float rightX = spinWidth * 0.5f - 1.0f;

	paf::intrusive_ptr<paf::graph::Surface> hiSurf =
		m_plugin->GetTexture(paf::IDParam(m_highlightTex));
	if (hiSurf.get() != NULL) {
		paf::ui::Plane *hi = new paf::ui::Plane(spin, NULL);
		hi->SetSize(paf::math::v4(2.0f, lineHeight, 0.0f, 0.0f));
		hi->SetPos(paf::math::v4(leftX, 0.0f, 0.0f, 0.0f));
		hi->SetTexture(hiSurf);
	}

	paf::intrusive_ptr<paf::graph::Surface> shSurf =
		m_plugin->GetTexture(paf::IDParam(m_shadowTex));
	if (shSurf.get() != NULL) {
		paf::ui::Plane *sh = new paf::ui::Plane(spin, NULL);
		sh->SetSize(paf::math::v4(2.0f, lineHeight, 0.0f, 0.0f));
		sh->SetPos(paf::math::v4(rightX, 0.0f, 0.0f, 0.0f));
		sh->SetTexture(shSurf);
	}
}
