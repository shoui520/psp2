/* SceSettings psn_settings_plugin — TwitterCellSource & LoadListJob */
#include "psn_twitter_internal.h"

namespace {
static const char kTwitterCellSourceType[] = "twitter_config_cell_source";
} /* anonymous namespace */

TwitterVisualizerFactory::TwitterVisualizerFactory(paf::Plugin *plugin)
	: AppConfigVisualizerFactory(plugin)
{
}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> TwitterVisualizerFactory::createVisualizer(
	paf::ui::Widget *parent, paf::string titleId)
{
	paf::ui::filelist::Visualizer *vis = NULL;
	if (sce_paf_strcmp(paf::string(titleId).c_str(), paf::string("@Delete@").c_str()) == 0)
		vis = new TwitterDeleteVisualizer(parent, m_plugin, paf::string(titleId));
	else
		vis = new TwitterAppVisualizer(parent, m_plugin, paf::string(titleId));
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis);
}

paf::math::v4 TwitterVisualizerFactory::getVisualSize()
{
	return paf::math::v4(80.0f, 80.0f, 80.0f, 80.0f);
}

TwitterLoadListJob::TwitterLoadListJob(AppConfigCellSource *source)
	: AppConfigLoadListJob(source)
{
}

SceInt32 TwitterLoadListJob::Run()
{
	TwitterSettingsContext::getInstance()->loadParentalConfig();

	AppInfoSClientG client;
	LsdbQueryCondition cond;
	cond.key = 0x5142196Bu;
	cond.op = 3;
	cond.mask = 0x60;
	{
		LsdbValue value;
		value.integer = 0x60;
		cond.values.push_back(value);
	}

	paf::vector<paf::string> titleIds;
	client.Initialize();
	SceInt32 ret = client.FindTitles(&cond, &titleIds, 0);
	if (ret != 0)
		return ret;

	m_titleIds.clear();
	for (paf::vector<paf::string>::iterator it = titleIds.begin(); it != titleIds.end(); ++it) {
		paf::string titleId(*it);
		m_titleIds.push_back(titleId);
	}
	m_titleIds.push_back("@Delete@");
	paf::thread::Sleep(200);
	return ret;
}

TwitterCellSource::TwitterCellSource(paf::Plugin *plugin)
	: AppConfigCellSource(paf::common::SharedPtr<TwitterVisualizerFactory>(
		new TwitterVisualizerFactory(plugin)))
{
}

TwitterCellSource::~TwitterCellSource()
{
}

bool TwitterCellSource::IsInherit(const char *type) const
{
	if (type == kTwitterCellSourceType)
		return true;
	return AppConfigCellSource::IsInherit(type);
}

const char *TwitterCellSource::GetTypeName() const
{
	return kTwitterCellSourceType;
}

AppConfigLoadListJob *TwitterCellSource::createLoadListJob()
{
	return new TwitterLoadListJob(this);
}
