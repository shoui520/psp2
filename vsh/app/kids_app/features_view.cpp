/*
 * FeaturesView (features_view.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <common/shared_ptr.h>
#include <widget/w_plane.h>
#include <appmgr.h>
#include "../shell/src/filelist/filelist_internal.h"
#include "feature_visualizer.h"
#include "features_view.h"
#include "kids_app_util.h"
#include "parental_control.h"

using namespace paf;

extern "C" int sceAppMgrDestroyOtherApp(void);

#define FILE_LIST_TYPE		"file_list"
#define FILE_LIST_NAME		"KidsAppApplicationFilelist"

#define ID_TEMPLATE		0xCBF0D7F8
#define ID_BASE			0x5B51885D
#define ID_MSG_TITLE		0x8406D364	/* msg_features */
#define ID_TEMPLATE_HEADER	0xAA2E8484
#define ID_LIST_HEADER		0xDDD710DA
#define ID_LIST_DESCRIPTION	0x4543FD2D	/* application_description_text */

#define LIST_MARGIN		540.0f
#define LIST_HEADER_MARGIN	38.0f

FeaturesView::FeaturesView(Plugin *plugin) : AppView(plugin)
{
}

FeaturesView::~FeaturesView()
{
}

#define CREATE_FILE_LIST(parent, name)								\
	m_plugin->CreateWidget(parent, FILE_LIST_TYPE, IDParam(name), IDParam())

ui::FileList *FeaturesView::CreateFileList(ui::Widget *parent, const string &name)
{
	ui::FileList *list = CREATE_FILE_LIST(parent, name) != NULL &&
		CREATE_FILE_LIST(parent, name)->IsInherit(ui::FileList::TypeName()) ?
		static_cast<ui::FileList *>(CREATE_FILE_LIST(parent, name)) : NULL;

	if (list != NULL) {
		list->SetAlign(0, 2, 0, NULL);
		list->SetAnchor(0, 2, 4, NULL);
		list->SetAdjust(1, 1, 0);
		list->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		list->m_clip_children = true;
		list->SetGenerateMargin(math::v2(LIST_MARGIN, LIST_MARGIN));
		list->ScePafWidget_9D82904C(false);
		list->ScePafWidget_E1824581(false, math::v2(0.0f, 0.0f));
		list->EnableOverScroll(true);
	}
	return list;
}

void FeaturesView::CreateList()
{
	if (m_base == NULL)
		return;

	ui::Plane *panel = APP_FIND_CHILD(m_base, ui::Plane, APP_ID_PANEL);

	if (panel != NULL) {
		ui::FileList *list = CreateFileList(panel, string(FILE_LIST_NAME));

		intrusive_ptr<ui::filelist::SegmentSource> source = CreateSegmentSource(panel);

		list->SetSegmentSource(source);
	}
}

void FeaturesView::CollectFeatures()
{
	for (int32_t i = 0; i < KIDS_APP_APPLICATION_COUNT; ++i)
		m_applications.push_back(s_applications[i]);
	for (int32_t i = 0; i < KIDS_APP_FUNCTION_COUNT; ++i) {
		if (s_functions[i].description.GetIDHash() == KIDS_APP_ID_MSG_LOCATION_WIFI) {
			if (KidsAppHasTelephony())
				continue;
			if (!ParentalControlHasLocation())
				continue;
		}
		if (s_functions[i].description.GetIDHash() == KIDS_APP_ID_MSG_LOCATION_GPS) {
			if (!KidsAppHasTelephony())
				continue;
			if (!ParentalControlHasLocation())
				continue;
		}
		m_functions.push_back(s_functions[i]);
	}
}

void FeaturesView::Create(ui::Widget *root)
{
	if (root == NULL)
		return;
	AppView::Create(root);
	m_loader = new TitleIconLoader(m_plugin);
	if (m_base == NULL) {
		m_plugin->TemplateOpen(root, IDParam((uint32_t)ID_TEMPLATE),
				       Plugin::TemplateOpenParam());
		m_base = APP_FIND_CHILD(root, ui::Plane, ID_BASE);
		if (m_base != NULL)
			m_base->FindChild(IDParam((uint32_t)APP_ID_CLIPPER), 0)->m_clip_children = true;
		m_panel = root->FindChild(IDParam((uint32_t)APP_ID_PANEL), 0);
	} else {
		m_base->Show(0xff, NULL, NULL, 0.0f);
	}
	CreateHeader(m_base, IDParam((uint32_t)ID_MSG_TITLE));
	CreateFooter(m_base);
	CollectFeatures();
	CreateList();
}

void FeaturesView::Destroy()
{
	m_applications.clear();
	m_functions.clear();
	if (m_loader != NULL) {
		delete m_loader;
		m_loader = NULL;
	}
	AppView::Destroy();
}

void FeaturesView::OnCancel()
{
	Notify(APP_VIEW_EVENT_CANCEL, NULL);
}

void FeaturesView::OnOk()
{
	/* an application newly blocked has to be closed */
	if ((!ParentalControlIsBrowserAllowed() && ParentalControlReadBrowserAllowed()) ||
	    (!ParentalControlIsStoreAllowed() && ParentalControlReadStoreAllowed()) ||
	    (!ParentalControlIsEmailAllowed() && ParentalControlReadEmailAllowed()))
		OpenConfirmDialog();
	else
		Notify(APP_VIEW_EVENT_OK, NULL);
}

intrusive_ptr<ui::filelist::SegmentSource> FeaturesView::CreateSegmentSource(ui::Widget *parent)
{
	intrusive_ptr<ui::filelist::SegmentSource> source(new filelist::BasicSegmentSource());
	intrusive_ptr<filelist::BasicSegmentSource> segments(
		static_cast<filelist::BasicSegmentSource *>(source.get()));
	common::SharedPtr<filelist::NullVisualizerFactory> applicationFactory(
		new ApplicationVisualizerFactory(m_plugin, vector<KidsAppApplication>(m_applications),
						 m_loader, NULL, this));

	m_plugin->TemplateOpen(parent, IDParam((uint32_t)ID_TEMPLATE_HEADER),
			       Plugin::TemplateOpenParam());

	ui::Widget *header = parent->FindChild(IDParam((uint32_t)ID_LIST_HEADER), 0);
	ui::Widget *description = parent->FindChild(IDParam((uint32_t)ID_LIST_DESCRIPTION), 0);
	math::v2 bounds = GetTextBounds(static_cast<graph::TextObj *>(description->GetDrawObj(0)),
					GetPlaneSize(*description->GetSize(0)));
	float height = bounds.extract_y() + LIST_HEADER_MARGIN;
	math::v4 headerSize = *header->GetSize(0);

	headerSize.set_y(height);
	header->SetSize(headerSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	ui::filelist::SegmentListAccessor::OptionParam applicationOption(
		ui::ListView::LAYOUT_TYPE_LIST_VARIABLE, header, false, false);
	intrusive_ptr<ui::filelist::CellSource> applicationCells(
		new filelist::NullCellSource(applicationFactory, m_applications.size()));

	segments->InsertSegment(0, applicationCells, applicationOption);

	common::SharedPtr<filelist::NullVisualizerFactory> functionFactory(
		new FunctionVisualizerFactory(m_plugin, vector<KidsAppFunction>(m_functions), NULL,
					      this));


	ui::filelist::SegmentListAccessor::OptionParam functionOption(
		ui::ListView::LAYOUT_TYPE_LIST_VARIABLE, NULL, false, false);
	intrusive_ptr<ui::filelist::CellSource> functionCells(
		new filelist::NullCellSource(functionFactory, m_functions.size()));

	segments->InsertSegment(1, functionCells, functionOption);
	return source;
}

void FeaturesView::OnConfirmYes()
{
	sceAppMgrDestroyOtherApp();
	Notify(APP_VIEW_EVENT_OK, NULL);
}

void FeaturesView::OnConfirmNo()
{
}
