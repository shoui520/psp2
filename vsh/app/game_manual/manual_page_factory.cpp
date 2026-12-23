#include <livespace_db/lsdb_keys.h>
#include "manual_ids.h"
#include "manual_page_factory.h"
#include "manual_page_visualizer.h"

using namespace paf;

ManualPageFactory::ManualPageFactory(const Param &param) : m_param(param)
{
}

ManualPageFactory::~ManualPageFactory()
{
}

intrusive_ptr<ui::filelist::Visualizer> ManualPageFactory::CreateVisualizer(ui::Widget *parent,
									    int index)
{
	return intrusive_ptr<ui::filelist::Visualizer>(
		new ManualPageVisualizer(parent, m_param.m_plugin, IDParam(MANUAL_ID_CELL_TEMPLATE),
					 IDParam(MANUAL_ID_CELL_ITEM), index, m_param.m_app));
}

math::v4 ManualPageFactory::GetItemSize()
{
	return m_param.m_size;
}

ManualPageFactory::Param::Param(Plugin *plugin, const math::v4 &size, ManualApp *app)
	: m_plugin(plugin), m_size(size), m_app(app)
{
}
