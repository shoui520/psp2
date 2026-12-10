/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * HistoryMeDBVisualizerFactory (0x81019968..0x81019aa0).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

static const paf::math::v4 kDefaultRowSize(960.0f, 80.0f, 0.0f, 0.0f);

} /* namespace */

/* 0x81019968 */
HistoryMeDBVisualizerFactory::HistoryMeDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin), m_listKind(0)
{
}

HistoryMeDBVisualizerFactory::~HistoryMeDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HistoryMeDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new HistoryMeDBVisualizer(parent, m_plugin, accessor, m_listKind));
}

paf::math::v4 HistoryMeDBVisualizerFactory::GetVisualSize()
{
	return kDefaultRowSize;
}

} /* namespace fl_dlg */
