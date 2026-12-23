/* The jobs that load a page's image for its visualizer. */
#ifndef GAME_MANUAL_MANUAL_IMAGE_JOB_H
#define GAME_MANUAL_MANUAL_IMAGE_JOB_H

#include <stdint.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <std/string>
#include "manual_page_visualizer.h"

/* a game's page, an image file */
class NgpImageJob : public paf::common::SlotJobItem {
public:
	NgpImageJob(ManualPageVisualizer *visualizer, paf::ui::Widget *widget, const paf::string &path,
		    paf::graph::SurfacePool *pool, const paf::graph::Surface::LoadOption *option,
		    int32_t status);
	virtual ~NgpImageJob();

	virtual int Run();
	virtual void Finish(int result);

	static bool OnCheckCancel(void *userdata);

	ManualPageVisualizer *m_visualizer;
	paf::ui::Widget *m_widget;
	paf::string m_path;
	paf::graph::SurfacePool *m_pool;
	paf::graph::Surface::LoadOption m_option;
	int32_t m_status;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

/* a page of a PSP or PlayStation title's document, opened by the source */
class PspImageJob : public paf::common::SlotJobItem {
public:
	PspImageJob(ManualPageVisualizer *visualizer, paf::ui::Widget *widget, const paf::string &path,
		    ManualPageVisualizer::OpenFunc openFunc, void *openUserdata,
		    paf::graph::SurfacePool *pool, const paf::graph::Surface::LoadOption *option,
		    int32_t status);
	virtual ~PspImageJob();

	virtual int Run();
	virtual void Finish(int result);

	static bool OnCheckCancel(void *userdata);

	ManualPageVisualizer *m_visualizer;
	paf::ui::Widget *m_widget;
	paf::string m_path;
	ManualPageVisualizer::OpenFunc m_openFunc;
	void *m_openUserdata;
	paf::graph::SurfacePool *m_pool;
	paf::graph::Surface::LoadOption m_option;
	int32_t m_status;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

#endif
