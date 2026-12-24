/*
 * The background of the date and time spinners: the drum's base and centre behind them, and the
 * lines at each spinner's edges.
 */
#ifndef INITIALSETUP_SPIN_BG_DECORATOR_H
#define INITIALSETUP_SPIN_BG_DECORATOR_H

#include <plugin.h>
#include <std/string>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>

struct SpinBgConfig {
	paf::string centerTex;
	paf::string baseTex;
	paf::string highlightTex;
	paf::string shadowTex;
	float height;
};

extern const SpinBgConfig kSpinBgNormal;
extern const SpinBgConfig kSpinBgLow;

class SpinBgDecorator {
public:
	SpinBgDecorator(paf::Plugin *plugin, const SpinBgConfig &config);
	~SpinBgDecorator();

	void BuildBackground(paf::ui::Widget *parent, float totalWidth);
	float GetSpinHeight() const;
	void DecorateSpin(paf::ui::Widget *spin);

private:
	paf::Plugin *m_plugin;
	paf::string m_centerTex;
	paf::string m_baseTex;
	paf::string m_highlightTex;
	paf::string m_shadowTex;
	float m_height;
};

#endif /* INITIALSETUP_SPIN_BG_DECORATOR_H */
