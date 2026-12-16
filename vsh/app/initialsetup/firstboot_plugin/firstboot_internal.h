/*
 * The first-boot plugin's own classes: the background, the system language page and the
 * first-boot wave setup.
 */
#ifndef VSH_APP_INITIALSETUP_FIRSTBOOT_PLUGIN_FIRSTBOOT_INTERNAL_H
#define VSH_APP_INITIALSETUP_FIRSTBOOT_PLUGIN_FIRSTBOOT_INTERNAL_H

#include "../initialsetup_plugin/initialsetup_plugin.h"

namespace paf {
class Timer;

namespace ui {
class AnimListener;
class Plane;
class Scene;
}
}

/* the first-boot background: the plane it fades, and its event callback */
class FirstBootBackground {
public:
	FirstBootBackground();
	~FirstBootBackground();
	void Create(paf::ui::Scene *scene);
	void SetAlpha(float alpha);
	void Show(int32_t event, float alpha, float delay, float duration, float finishDuration);
	void Restore(int32_t event, float duration);

	FirstBootCallback m_callback;
	void *m_userdata;
	paf::ui::Plane *m_bg;
};

/* the system language selection page of the first-boot plugin */
class FirstBootSystemLanguage : public FirstBootPageBase {
public:
	FirstBootSystemLanguage();
	virtual ~FirstBootSystemLanguage();
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual void SelectLanguage(int32_t index);
	void OpenPage();
	void UpdateUI();
	void Finish();
	void OnEvent(int32_t event);

	FirstBootCallback m_callback;
	void *m_userdata;
	paf::ui::Scene *m_scene;
	SystemLanguageView *m_view;
	SystemLanguageModel *m_model;
	int32_t m_selected;
};

/* the first-boot wave effects' setup */
class FirstBootWave {
public:
	FirstBootWave();
	~FirstBootWave();
	void Init();
	void Term();

	int32_t m_prevWave;
	int32_t m_nextWave;
};

#endif
