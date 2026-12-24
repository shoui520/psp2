/*
 * The features view's list items: an application with its icon and its title, and a function of
 * the system with its image, each with a text and a switch. Names ours.
 */
#ifndef FEATURE_VISUALIZER_H
#define FEATURE_VISUALIZER_H

#include <stdint.h>
#include <plugin.h>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/v4.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "../shell/src/filelist/filelist_internal.h"
#include "allow_switch.h"
#include "kids_app_features.h"
#include "title_icon_loader.h"

class ApplicationVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*DecideFunction)(ApplicationVisualizer *visualizer, void *userdata);

	/* m_jobs's slots */
	enum JobSlot {
		JOB_SLOT_IMAGE = 0,
		JOB_SLOT_INFO = 1
	};

	ApplicationVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      const paf::IDParam &templateId, const paf::IDParam &itemId,
			      const paf::IDParam &id);
	virtual ~ApplicationVisualizer();

	virtual void Start();
	virtual void Stop();
	virtual void CallDecideFunction();
	virtual void SetIcon(const paf::intrusive_ptr<paf::graph::Surface> &surface);
	virtual void LoadIcon(const LsdbIconPtr &icon);

	paf::math::v4 GetItemSize();
	void UpdateItemSize();
	void OpenWebSecurity();

	static void OnIcon(LsdbIconPtr icon, void *userdata);
	static void OnIconImage(paf::intrusive_ptr<paf::graph::Surface> surface, void *userdata);
	static void OnSwitchChanged(int32_t allowed, void *userdata);

	paf::Plugin *m_resourcePlugin;
	DecideFunction m_decide;
	void *m_decideUserdata;
	paf::IDParam m_id;
	paf::ui::AppIconSimple *m_icon;
	paf::ui::Text *m_title;
	paf::ui::Text *m_description;
	AllowSwitch *m_switch;
	KidsAppApplication *m_application;
	TitleIconLoader *m_loader;
	paf::common::JobSlots m_jobs;
};

class ApplicationVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	ApplicationVisualizerFactory(paf::Plugin *plugin,
				     const paf::vector<KidsAppApplication> &applications,
				     TitleIconLoader *loader,
				     ApplicationVisualizer::DecideFunction decide, void *userdata);

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index);
	virtual paf::math::v4 GetItemSize();

	paf::Plugin *m_plugin;
	paf::vector<KidsAppApplication> m_applications;
	TitleIconLoader *m_loader;
	ApplicationVisualizer::DecideFunction m_decide;
	void *m_decideUserdata;
};

class FunctionVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*DecideFunction)(FunctionVisualizer *visualizer, void *userdata);

	FunctionVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			   const paf::IDParam &templateId, const paf::IDParam &itemId,
			   const paf::IDParam &id);
	virtual ~FunctionVisualizer();

	virtual void Start();
	virtual void Stop();
	virtual void CallDecideFunction();
	virtual void SetIcon(const paf::IDParam &textureId);

	paf::math::v4 GetItemSize();
	void UpdateItemSize();

	static void OnSwitchChanged(int32_t allowed, void *userdata);

	paf::Plugin *m_resourcePlugin;
	DecideFunction m_decide;
	void *m_decideUserdata;
	paf::IDParam m_id;
	paf::ui::Plane *m_icon;
	paf::ui::Text *m_title;
	paf::ui::Text *m_description;
	AllowSwitch *m_switch;
	KidsAppFunction *m_function;
};

class FunctionVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	FunctionVisualizerFactory(paf::Plugin *plugin, const paf::vector<KidsAppFunction> &functions,
				  FunctionVisualizer::DecideFunction decide, void *userdata);

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index);
	virtual paf::math::v4 GetItemSize();

	paf::Plugin *m_plugin;
	paf::vector<KidsAppFunction> m_functions;
	FunctionVisualizer::DecideFunction m_decide;
	void *m_decideUserdata;
};

#endif
