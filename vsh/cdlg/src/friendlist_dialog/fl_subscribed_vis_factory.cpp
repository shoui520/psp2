/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SubscribedDBVisualizerFactory (0x81021bd8..0x81021d08).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

static const paf::math::v4 kDefaultRowSize(960.0f, 80.0f, 0.0f, 0.0f);

} /* namespace */

/* 0x81021bd8 */
SubscribedDBVisualizerFactory::SubscribedDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

SubscribedDBVisualizerFactory::~SubscribedDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> SubscribedDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new SubscribedDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 SubscribedDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

} /* namespace fl_dlg */
