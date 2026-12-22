/*
 * SceSettings sound_settings_plugin (0x810c0152..0x810c1cb8 CEX):
 * Sound & Display settings: brightness slider, AVLS, BGM, speaker mute,
 * HDMI resolution, RGB range, display area (via DisplayAreaSetting), screensaver.
 */
#ifndef SETTINGS_SOUND_SETTINGS_PLUGIN_H
#define SETTINGS_SOUND_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <job/job.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_slidebar.h>
#include <element_types.h>

class BrightnessController {
public:
	__attribute__((noinline)) BrightnessController();
	__attribute__((noinline)) ~BrightnessController();

	__attribute__((noinline)) void reset();
	__attribute__((noinline)) void attach(paf::ui::Widget *widget);
	__attribute__((noinline)) void syncBrightness();
	__attribute__((noinline)) void onSliderDragMove();
	__attribute__((noinline)) void onSliderDragEnd();

	static void onTimerEvent(int32_t eventId, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userdata);
	static void onSliderEvent(int32_t eventId, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userdata);

	int32_t m_appliedBrightness;
	int32_t m_regBrightness;
	int32_t m_sliderBrightness;
	paf::ui::SlideBar *m_slider;
	bool m_dragging;
	bool m_systemUiOverlaid;
	bool m_debugAcEnabled;
	bool m_debugAcOn;
};

class SoundJobTargetBase {
public:
	virtual ~SoundJobTargetBase() {}
	virtual int32_t run() { return 0; }
	virtual void finish(int32_t result) { (void)result; }
};

class SoundSettingsJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) explicit SoundSettingsJob(SoundJobTargetBase *target);
	virtual ~SoundSettingsJob();

	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SoundJobTargetBase *m_target;
};

class HdmiResolutionController : public SoundJobTargetBase {
public:
	typedef void (*DoneCallback)(int32_t result);

	__attribute__((noinline)) HdmiResolutionController();
	virtual ~HdmiResolutionController();

	__attribute__((noinline)) bool isResolutionSupported(int32_t mode) const;
	__attribute__((noinline)) void refreshMonitorInfo();
	__attribute__((noinline)) void startChange(int32_t mode, DoneCallback cb);
	__attribute__((noinline)) int32_t applyResolution();

	virtual int32_t run();
	virtual void finish(int32_t result);

	static void onShellUtilEvent(int result, int mode, int type, void *userdata);

	uint32_t m_supportedMask;
	int32_t m_targetMode;
	DoneCallback m_doneCb;
	paf::thread::Mutex *m_mutex;
	paf::thread::Cond *m_cond;
	int32_t m_lockResult;
};

/* Plugin entry points */
void soundSettingsPluginInit(paf::Plugin *plugin);
void soundSettingsPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_SOUND_SETTINGS_PLUGIN_H */
