/*
 * SceSettings location_settings_plugin (0x8105b232..0x8105d834 CEX/TOOL):
 * Per-application and global location data permission settings.
 */
#include "location_settings_plugin.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel.h>
#include <common/char_encoding.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <telephony_internal.h>

using namespace paf;

namespace {

const char kLocationCellSourceTypeName[] = "location_config_cell_source";

} /* namespace */

/* =========================================================================
 * LocationVisualizerFactory / LocationCellSource / LocationLoadListJob
 * ========================================================================= */

/* 0x8105bf38 */
intrusive_ptr<ui::filelist::Visualizer> LocationVisualizerFactory::createVisualizer(
	ui::Widget *parent, string titleId)
{
	ui::filelist::Visualizer *vis;
	if (titleId == string("@Main@"))
		vis = new LocationMainSwitchVisualizer(parent, m_plugin, titleId);
	else
		vis = new LocationAppVisualizer(parent, m_plugin, titleId);
	return intrusive_ptr<ui::filelist::Visualizer>(vis);
}

/* 0x8105a114 */
math::v4 LocationVisualizerFactory::getVisualSize()
{
	return math::v4(80.0f, 80.0f, 80.0f, 80.0f);
}

/* 0x8105c0fc */
bool LocationCellSource::IsInherit(const char *type) const
{
	if (type == kLocationCellSourceTypeName)
		return true;
	return AppConfigCellSource::IsInherit(type);
}

/* 0x8105c114 */
const char *LocationCellSource::GetTypeName() const
{
	return kLocationCellSourceTypeName;
}

const char *LocationCellSource::TypeName()
{
	return kLocationCellSourceTypeName;
}

/* 0x8105c120 */
LocationCellSource::LocationCellSource(Plugin *plugin)
	: AppConfigCellSource(common::SharedPtr<AppConfigVisualizerFactory>(
		new LocationVisualizerFactory(plugin)))
{
}

/* 0x8105c26a / 0x8105c286 */
LocationCellSource::~LocationCellSource()
{
}

/* 0x8105c2a6 */
void LocationCellSource::startLoad(AppConfigLoadListCallback cb, void *userdata)
{
	AppConfigCellSource::startLoad(cb, userdata);
}

/* 0x8105c2ae */
AppConfigLoadListJob *LocationCellSource::createLoadListJob()
{
	return new LocationLoadListJob(this);
}

/* 0x8105c2d8 */
int32_t LocationLoadListJob::Run()
{
	LocationSettingsContext::getInstance()->loadParentalConfig();

	uint32_t count = 0;
	int32_t ret = SceLibLocationPermission_35A05111(&count);
	if (ret != 0)
		return ret;

	m_titleIds.clear();
	m_titleIds.push_back(string("@Main@"));

	char buf[16];
	for (uint32_t i = 0; i < count; ++i) {
		sce_paf_snprintf(buf, sizeof(buf), "@Item@%d", i);
		m_titleIds.push_back(string(buf));
	}

	thread::Sleep(200);
	return 0;
}
