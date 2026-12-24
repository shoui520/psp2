/*
 * FunctionVisualizer (feature_visualizer.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_list_view.h>
#include "app_view.h"
#include "feature_visualizer.h"
#include "kids_app_util.h"

using namespace paf;

#define TEMPLATE_ITEM		"template_kids_app_func_list_item"
#define WIDGET_ITEM		"kids_app_func_list_item"

#define ID_ITEM_GROUP		0x04CF29E0
#define ID_SWITCH		0xEBD858CA
#define ID_ICON			0x77224B37	/* func_icon */
#define ID_TITLE		0x37284DD5	/* func_title */
#define ID_DESCRIPTION		0xAA0187BF	/* func_description */

#define ITEM_MARGIN		38.0f

static const math::v4 s_itemSize(210.0f, 210.0f, 210.0f, 210.0f);

FunctionVisualizer::~FunctionVisualizer()
{
	m_decide = NULL;
	m_decideUserdata = NULL;
	if (m_switch != NULL) {
		delete m_switch;
		m_switch = NULL;
	}
}

void FunctionVisualizer::CallDecideFunction()
{
	if (m_decide != NULL)
		m_decide(this, m_decideUserdata);
}

void FunctionVisualizer::SetIcon(const IDParam &textureId)
{
	m_icon = APP_FIND_CHILD(m_listItem, ui::Plane, ID_ICON);
	if (m_icon != NULL)
		m_icon->SetTexture(m_resourcePlugin->GetTexture(textureId));
}

math::v4 FunctionVisualizer::GetItemSize()
{
	if (m_listItem == NULL || m_title == NULL || m_description == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	if (m_listItem->GetListView() == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);

	math::v2 title = GetTextBounds(static_cast<graph::TextObj *>(m_title->GetDrawObj(0)),
				       GetPlaneSize(*m_title->GetSize(0)));
	math::v2 description = GetTextBounds(static_cast<graph::TextObj *>(m_description->GetDrawObj(0)),
				       GetPlaneSize(*m_description->GetSize(0)));
	math::v4 size = *m_listItem->GetSize(0);

	size.set_y(title.extract_y() + description.extract_y() + ITEM_MARGIN);
	return size;
}

void FunctionVisualizer::UpdateItemSize()
{
	ui::ListView *listView = m_listItem->GetListView();

	if (listView == NULL)
		return;

	math::v4 size = GetItemSize();

	listView->SetSegmentLayoutType(m_listItem->GetSegmentIndex(),
				       ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);

	math::v4 cellSize = size;

	cellSize.set_x(0.0f);
	listView->SetCellSize(m_listItem->GetSegmentIndex(), m_listItem->GetCellIndex(), cellSize);

	ui::Widget *group = m_listItem->FindChild(IDParam((uint32_t)ID_ITEM_GROUP), 0);

	if (group != NULL)
		group->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
}

void FunctionVisualizer::Start()
{
	ui::filelist::Visualizer::Start();
	if (m_function == NULL)
		return;
	SetIcon(IDParam(m_function->icon));
	SetText(IDParam((uint32_t)ID_TITLE), m_resourcePlugin->GetString(m_function->title));
	SetText(IDParam((uint32_t)ID_DESCRIPTION),
		m_resourcePlugin->GetString(m_function->description));
	m_switch = new AllowSwitch(m_resourcePlugin,
				   m_listItem->FindChild(IDParam((uint32_t)ID_SWITCH), 0));
	if (m_switch != NULL) {
		m_switch->SetChangedFunction(OnSwitchChanged, this);
		m_switch->SetAllowed(m_function->isAllowed());
	}
	m_title = APP_FIND_CHILD(m_listItem, ui::Text, ID_TITLE);
	m_description = APP_FIND_CHILD(m_listItem, ui::Text, ID_DESCRIPTION);
	UpdateItemSize();
}

void FunctionVisualizer::Stop()
{
	filelist::BasicVisualizer::Stop();
}

void FunctionVisualizer::OnSwitchChanged(int32_t allowed, void *userdata)
{
	FunctionVisualizer *self = (FunctionVisualizer *)userdata;

	if (self != NULL && self->m_function != NULL)
		self->m_function->setAllowed(allowed == 1);
}

inline FunctionVisualizer::FunctionVisualizer(ui::Widget *parent, Plugin *plugin,
					      const IDParam &templateId, const IDParam &itemId,
					      const IDParam &id)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId), m_resourcePlugin(plugin),
	  m_decide(NULL), m_decideUserdata(NULL), m_id(id), m_icon(NULL), m_title(NULL),
	  m_description(NULL), m_switch(NULL), m_function(NULL)
{
}

FunctionVisualizerFactory::FunctionVisualizerFactory(Plugin *plugin,
						     const vector<KidsAppFunction> &functions,
						     FunctionVisualizer::DecideFunction decide,
						     void *userdata)
	: m_plugin(plugin), m_functions(functions), m_decide(decide), m_decideUserdata(userdata)
{
}

intrusive_ptr<ui::filelist::Visualizer> FunctionVisualizerFactory::CreateVisualizer(
	ui::Widget *parent, int index)
{
	FunctionVisualizer *item = new FunctionVisualizer(parent, m_plugin, IDParam(TEMPLATE_ITEM),
							  IDParam(WIDGET_ITEM), IDParam());

	if (item == NULL)
		return intrusive_ptr<ui::filelist::Visualizer>();

	intrusive_ptr<ui::filelist::Visualizer> visualizer(item);

	if (visualizer->IsInherit(filelist::BasicVisualizer::TypeName())) {
		item->m_function = &m_functions.at(index);
		item->m_decide = m_decide;
		item->m_decideUserdata = m_decideUserdata;
	}
	return visualizer;
}

math::v4 FunctionVisualizerFactory::GetItemSize()
{
	return s_itemSize;
}
