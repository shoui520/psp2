/*
 * FirstBootDisplayArea: configures HDMI display area scaling during PS TV first-boot setup.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/regmgr.h>
#include <std/new>
#include <std/stdio.h>
#include <plugin.h>
#include "../initialsetup_plugin/initialsetup_plugin.h"

using namespace paf;

namespace {

void onDisplayAreaFinished(int32_t scalingRatio, void *userdata)
{
	FirstBootDisplayArea *displayArea = static_cast<FirstBootDisplayArea *>(userdata);
	if (scalingRatio > 0) {
		int32_t ret = sceRegMgrSetKeyInt("/CONFIG/DISPLAY", "hdmi_out_scaling_ratio",
						 scalingRatio);
		if (ret != 0) {
			sce_paf_printf_dummy();
			logRegMgrError(ret);
		}
	}
	if (scalingRatio > 0) {
		if (displayArea->m_callback != NULL)
			displayArea->m_callback(87, displayArea->m_userdata);
	} else {
		if (displayArea->m_callback != NULL)
			displayArea->m_callback(86, displayArea->m_userdata);
	}
}

} /* namespace */

FirstBootDisplayArea::FirstBootDisplayArea()
	: m_callback(NULL), m_userdata(NULL), m_view(NULL)
{
}

FirstBootDisplayArea::~FirstBootDisplayArea()
{
	if (m_view != NULL)
		delete m_view;
}

void FirstBootDisplayArea::Create()
{
	m_view = new DisplayAreaSetting(Plugin::Find("firstboot_plugin"));
}

void FirstBootDisplayArea::Show()
{
	int32_t scalingRatio = 0;
	int32_t ret = sceRegMgrGetKeyInt("/CONFIG/DISPLAY", "hdmi_out_scaling_ratio",
					 &scalingRatio);
	if (ret != 0) {
		sce_paf_printf_dummy();
		logRegMgrError(ret);
	}
	m_view->SetGuideMessage(IDParam("msg_display_area_settings_guide_systemtv_ae"));
	m_view->SetBackEnabled(true);
	m_view->Open(scalingRatio, true, onDisplayAreaFinished, this);
}
