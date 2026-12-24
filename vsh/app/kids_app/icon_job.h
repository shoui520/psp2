/*
 * The jobs that look an application's icon up and load it. "GetIconImageJob" and
 * "GetIconInfoJob" are the jobs' names in Sony's build.
 */
#ifndef ICON_JOB_H
#define ICON_JOB_H

#include <stdint.h>
#include <plugin.h>
#include <std/memory>
#include <std/string>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include "title_icon_loader.h"

/* loads an image file into a surface of the plugin's */
class GetIconImageJob : public paf::common::SlotJobItem {
public:
	typedef void (*FinishFunction)(paf::intrusive_ptr<paf::graph::Surface> surface,
				       void *userdata);

	GetIconImageJob(paf::Plugin *plugin, const paf::string &path, void *userdata,
			FinishFunction function);
	virtual ~GetIconImageJob();

	virtual int Run();
	virtual void Finish(int result);

	int32_t Load();

	paf::Plugin *m_plugin;
	paf::string m_path;
	paf::string m_mountPoint;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	void *m_userdata;
	FinishFunction m_function;
};

/* finds an application's icon in the application database */
class GetIconInfoJob : public paf::common::SlotJobItem {
public:
	typedef void (*FinishFunction)(LsdbIconPtr icon, void *userdata);

	GetIconInfoJob(TitleIconLoader *loader, const paf::string &titleId, void *userdata,
		       FinishFunction function);
	virtual ~GetIconInfoJob();

	virtual int Run();
	virtual void Finish(int result);

	paf::string m_titleId;
	TitleIconLoader *m_loader;
	LsdbIconPtr m_icon;
	paf::string m_title;
	paf::string m_iconPath;
	void *m_userdata;
	FinishFunction m_function;
};

#endif
