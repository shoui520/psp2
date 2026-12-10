/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * BlockedDBVisualizerFactory (0x81027d88..0x81027e48).
 */
#include "fl_vis_common.h"

namespace fl_dlg {

namespace {

static const paf::math::v4 kDefaultRowSize(960.0f, 80.0f, 0.0f, 0.0f);

} /* namespace */

/* 0x81027d88 */
BlockedDBVisualizerFactory::BlockedDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

BlockedDBVisualizerFactory::~BlockedDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> BlockedDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new BlockedDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 BlockedDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

} /* namespace fl_dlg */
