/*
 * ApplicationVisualizer (feature_visualizer.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string.h>
#include <common/char_encoding.h>
#include <graphics/drawobj/text_obj.h>
#include <system/system.h>
#include <widget/core/environment.h>
#include <widget/w_scene.h>
#include <widget/w_box.h>
#include <widget/w_list_view.h>
#include "app_view.h"
#include "feature_visualizer.h"
#include "icon_job.h"
#include "kids_app_util.h"

using namespace paf;

#define TEMPLATE_ITEM		"template_kids_app_application_list_item"
#define WIDGET_ITEM		"kids_app_application_list_item"
#define WEB_SECURITY_URL	"https://psvitareg.trendmicro.com/TMWS/psvita"

#define ID_ITEM_GROUP		0xB292D06A
#define ID_SWITCH		0xEBD858CA
#define ID_ICON			0x78FFDFE9	/* application_icon */
#define ID_TITLE		0x92C0D834	/* application_title */
#define ID_DESCRIPTION		0x6F53ADC8	/* application_description */
#define ID_TEXT_BOX		0xC0DC77C7
/* the browser's note about a security service, and the button that opens its page */
#define ID_TEMPLATE_SECURITY	0x74B800E3
#define ID_SECURITY_NOTE	0xD9DE82F7
#define ID_SECURITY_BUTTON	0xD0927783

#define SYSTEM_TEXT_ENLARGED	1

/* the item's margins below its texts, and below the note and its button */
#define ITEM_MARGIN		38.0f
#define ITEM_NOTE_MARGIN	86.0f
#define BUTTON_MARGIN		20.0f
#define BUTTON_FONT_SIZE	27.0f

/* an item's size before its texts are known */
static const math::v4 s_itemSize(120.0f, 120.0f, 120.0f, 120.0f);

ApplicationVisualizer::~ApplicationVisualizer()
{
	m_decide = NULL;
	m_decideUserdata = NULL;
	if (m_switch != NULL) {
		delete m_switch;
		m_switch = NULL;
	}
}

void ApplicationVisualizer::CallDecideFunction()
{
	if (m_decide != NULL)
		m_decide(this, m_decideUserdata);
}

void ApplicationVisualizer::SetIcon(const intrusive_ptr<graph::Surface> &surface)
{
	if (m_icon != NULL) {
		static_cast<ui::Widget *>(m_icon)->SetTexture(surface);
		m_icon->Show(0xff, NULL, NULL, 0.0f);
	}
}

void ApplicationVisualizer::LoadIcon(const LsdbIconPtr &icon)
{
	common::SharedPtr<job::JobItem> item(new GetIconImageJob(m_resourcePlugin, icon->iconPath, this,
								 OnIconImage));

	m_jobs.Enqueue(JOB_SLOT_IMAGE, job::JobQueue::default_queue, item);
}

void ApplicationVisualizer::OnIcon(LsdbIconPtr icon, void *userdata)
{
	ApplicationVisualizer *self = (ApplicationVisualizer *)userdata;

	if (self == NULL)
		return;
	if (self->m_application->title.GetIDHash() != s_noId.GetIDHash()) {
		self->SetText(IDParam((uint32_t)ID_TITLE),
			      self->m_resourcePlugin->GetString(self->m_application->title));
	} else {
		self->SetText(IDParam((uint32_t)ID_TITLE), ToWide(icon->title));
	}
	self->LoadIcon(LsdbIconPtr(icon));
}

void ApplicationVisualizer::OnIconImage(intrusive_ptr<graph::Surface> surface, void *userdata)
{
	if (userdata != NULL)
		((ApplicationVisualizer *)userdata)->SetIcon(intrusive_ptr<graph::Surface>(surface));
}

math::v4 ApplicationVisualizer::GetItemSize()
{
	if (m_listItem == NULL || m_title == NULL || m_description == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	if (m_listItem->GetListView() == NULL)
		return math::v4(0.0f, 0.0f, 0.0f, 0.0f);

	math::v2 title = GetTextBounds(static_cast<graph::TextObj *>(m_title->GetDrawObj(0)),
				       GetPlaneSize(*m_title->GetSize(0)));
	math::v2 description = GetTextBounds(static_cast<graph::TextObj *>(m_description->GetDrawObj(0)),
				       GetPlaneSize(*m_description->GetSize(0)));
	math::v4 itemSize = *m_listItem->GetSize(0);
	math::v4 size = itemSize;

	size.set_y(title.extract_y() + description.extract_y() + ITEM_MARGIN);

	ui::Widget *note = m_listItem->FindChild(IDParam((uint32_t)ID_SECURITY_NOTE), 0);

	if (note != NULL) {
		math::v2 bounds = GetTextBounds(static_cast<graph::TextObj *>(note->GetDrawObj(0)),
				       GetPlaneSize(*note->GetSize(0)));

		itemSize.set_y(size.extract_y() + bounds.extract_y() + ITEM_NOTE_MARGIN);
		size = itemSize;
	}
	return size;
}

void ApplicationVisualizer::UpdateItemSize()
{
	if (m_listItem == NULL)
		return;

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
	if (m_listItem->m_scene->FindChild(m_listItem->m_env->m_focus_cursor.m_target, 0) == NULL)
		listView->SetFocus(0, -1, ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
}

void ApplicationVisualizer::Start()
{
	ui::filelist::Visualizer::Start();
	if (m_application == NULL)
		return;
	SetText(IDParam((uint32_t)ID_DESCRIPTION),
		m_resourcePlugin->GetString(m_application->description));
	m_switch = new AllowSwitch(m_resourcePlugin,
				   m_listItem->FindChild(IDParam((uint32_t)ID_SWITCH), 0));
	if (m_switch != NULL) {
		m_switch->SetChangedFunction(OnSwitchChanged, this);
		m_switch->SetAllowed(m_application->isAllowed());
	}
	m_icon = APP_FIND_CHILD(m_listItem, ui::AppIconSimple, ID_ICON);
	if (m_icon != NULL)
		m_icon->Hide(0xff, NULL, NULL, 0.0f);
	m_title = APP_FIND_CHILD(m_listItem, ui::Text, ID_TITLE);
	m_description = APP_FIND_CHILD(m_listItem, ui::Text, ID_DESCRIPTION);
	if (m_loader != NULL) {
		common::SharedPtr<job::JobItem> item(new GetIconInfoJob(
			m_loader, string(m_application->titleId), this, OnIcon));

		m_jobs.Enqueue(JOB_SLOT_INFO, job::JobQueue::default_queue, item);
	}
	if (m_application->titleId == KIDS_APP_TITLE_ID_BROWSER) {
		ui::Box *box = APP_FIND_CHILD(m_listItem, ui::Box, ID_TEXT_BOX);

		m_resourcePlugin->TemplateOpen(box, IDParam((uint32_t)ID_TEMPLATE_SECURITY),
					       Plugin::TemplateOpenParam());
		box->FindChild(IDParam((uint32_t)ID_SECURITY_NOTE), 0);

		ui::Widget *button = box->FindChild(IDParam((uint32_t)ID_SECURITY_BUTTON), 0);

		if (button != NULL) {
			button->AddEventListener(
				ui::ButtonBase::CB_BTN_DECIDE,
				NewListener(this, &ApplicationVisualizer::OpenWebSecurity));
			button->m_focus_in_group = false;
			if ((ScePafMisc_C51EF81D() & SYSTEM_TEXT_ENLARGED) != 0) {
				graph::TextObj *text =
					button->GetDrawObj(1) != NULL &&
					button->GetDrawObj(1)->IsInherit(
						graph::TextObj::DrawObjType()) ?
					static_cast<graph::TextObj *>(button->GetDrawObj(1)) : NULL;

				if (text != NULL) {
					float width = GetTextBounds(
						text, GetPlaneSize(*button->GetSize(0))).extract_x();

					if (width > button->GetSize(0)->extract_x()) {
						text->SetStyleAttribute(
							graph::TextStyleAttribute_EnlargeFontSize, 0,
							0, false);
						text->SetStyleAttribute(
							graph::TextStyleAttribute_Point, 0, 0,
							BUTTON_FONT_SIZE);
						width = GetTextBounds(
							text, GetPlaneSize(*button->GetSize(0))).extract_x();

						math::v4 size = *button->GetSize(0);

						size.set_x(width + BUTTON_MARGIN);
						button->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0,
								0.0f, NULL, NULL);
					}
				}
			}
		}
	}
	UpdateItemSize();
}

void ApplicationVisualizer::Stop()
{
	m_jobs.CancelAll();
	filelist::BasicVisualizer::Stop();
}

void ApplicationVisualizer::OnSwitchChanged(int32_t allowed, void *userdata)
{
	ApplicationVisualizer *self = (ApplicationVisualizer *)userdata;

	if (self != NULL && self->m_application != NULL)
		self->m_application->setAllowed(allowed == 1);
}

void ApplicationVisualizer::OpenWebSecurity()
{
	LaunchWebBrowser(string(WEB_SECURITY_URL));
}

inline ApplicationVisualizer::ApplicationVisualizer(ui::Widget *parent, Plugin *plugin,
						    const IDParam &templateId,
						    const IDParam &itemId, const IDParam &id)
	: filelist::BasicVisualizer(parent, plugin, templateId, itemId), m_resourcePlugin(plugin),
	  m_decide(NULL), m_decideUserdata(NULL), m_id(id), m_icon(NULL), m_title(NULL),
	  m_description(NULL), m_switch(NULL), m_application(NULL), m_loader(NULL)
{
}

ApplicationVisualizerFactory::ApplicationVisualizerFactory(
	Plugin *plugin, const vector<KidsAppApplication> &applications, TitleIconLoader *loader,
	ApplicationVisualizer::DecideFunction decide, void *userdata)
	: m_plugin(plugin), m_applications(applications), m_loader(loader), m_decide(decide),
	  m_decideUserdata(userdata)
{
}

intrusive_ptr<ui::filelist::Visualizer> ApplicationVisualizerFactory::CreateVisualizer(
	ui::Widget *parent, int index)
{
	ApplicationVisualizer *item = new ApplicationVisualizer(
		parent, m_plugin, IDParam(TEMPLATE_ITEM), IDParam(WIDGET_ITEM), IDParam());

	if (item == NULL)
		return intrusive_ptr<ui::filelist::Visualizer>();

	intrusive_ptr<ui::filelist::Visualizer> visualizer(item);

	if (visualizer->IsInherit(filelist::BasicVisualizer::TypeName())) {
		item->m_application = &m_applications.at(index);
		item->m_loader = m_loader;
		item->m_decide = m_decide;
		item->m_decideUserdata = m_decideUserdata;
	}
	return visualizer;
}

math::v4 ApplicationVisualizerFactory::GetItemSize()
{
	return s_itemSize;
}
