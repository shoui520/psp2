/*
 * SceSettings ViewIconLoadJob (0x81182618..0x81183164 CEX):
 * Asynchronous app icon loader job (mounts vs0:app/ if needed, decodes image
 * to paf::graph::Surface + optional CLUT, applies to AppIconSimple).
 */
#ifndef SETTINGS_COMMON_VIEW_ICON_JOB_H
#define SETTINGS_COMMON_VIEW_ICON_JOB_H

#include <scetypes.h>
#include <std/string>
#include <job/job.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>

class ViewIconLoadJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) ViewIconLoadJob(paf::ui::Widget *parent,
						  const paf::string &iconPath,
						  const char *pluginName);
	virtual ~ViewIconLoadJob();

	virtual int32_t Run();
	virtual void Finish(int32_t result);

protected:
	__attribute__((noinline)) int32_t loadIconSurface();
	__attribute__((noinline)) void applyIconSurface();

	paf::ui::Widget *m_iconParent;
	paf::string m_iconPath;
	paf::string m_pluginName;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

#endif /* SETTINGS_COMMON_VIEW_ICON_JOB_H */
