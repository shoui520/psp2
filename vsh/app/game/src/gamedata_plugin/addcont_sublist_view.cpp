#include "addcont_sublist.h"
#include "default_category_ctrl.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/string_util.h>
#include <widget/w_button.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <livespace_db/lsdb_keys.h>

extern paf::Plugin *g_plugin;
extern GameDataFurlManager *g_furlMgr;
extern int32_t g_mode;

extern void gamedataSlideHeaderTitle(const paf::wstring &title, bool forward);
extern void gamedataSlideSubTitle(const paf::wstring &title, bool forward);
extern void gamedataSetPageText(const paf::wstring &text, const paf::IDParam &id);
extern void gamedataSetFocusBackButton();
extern void gamedataPlayCommonSE(int32_t seId);
extern paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);
extern void gamedataFurlSetTitleWidget(GameDataFurlManager *mgr, paf::ui::Widget *widget);
extern void gamedataFurlPop(GameDataFurlManager *mgr);

static const uint32_t kHashListParent       = 0xB590A21Fu;
static const uint32_t kHashListOverlay      = 0xA5E6544Eu;
static const uint32_t kHashSubTitleText     = 0xA9A56E3Cu;
static const uint32_t kHashHeaderTitleText  = 0x61B40D61u;
static const uint32_t kHashTitleAddcont     = 0x10B4CDEEu;
static const uint32_t kHashEmptyTemplate    = 0x10E3A7EAu;
static const uint32_t kHashEmptyTextWidget  = 0x4C2F26ADu;
static const uint32_t kHashNoAddcontMsg     = 0x8E675B5Cu;

static bool s_addcontSubListOpen = false;
static paf::ui::FileList *s_addcontFileList = NULL;

static void onAddcontItemDecide(int32_t type, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	paf::ui::ListItem *listItem = paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> baseVis = paf::ui::filelist::GetVisualizer(listItem);
	AddcontItemVisualizer *vis = NULL;
	if (baseVis.get() != NULL && baseVis->IsInherit(AddcontItemVisualizer::TypeName()))
		vis = static_cast<AddcontItemVisualizer *>(baseVis.get());

	const char *contentPath = vis->m_contentPath.c_str();
	AddcontSubItemInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	sce_paf_strncpy(info.title, vis->m_data.title, sizeof(vis->m_data.title));
	info.detailTextPrimary = vis->FormatPurchaseDate();
	info.size = vis->GetTotalSize();
	info.detailTextSecondary = vis->FormatStartDate();
	info.detailTextTertiary = vis->FormatExpireDate();
	info.detailTextQuaternary = vis->FormatRemainingTime();
	gamedataPlayCommonSE(0);
	DefaultCategoryController::OnAddcontItemDetail(
		(int32_t)(intptr_t)userData, contentPath, &info, userData);
}

#ifdef FW_TYPE_TOOL
static void onAddcontItemToolDecide(int32_t, paf::ui::Handler *handler, paf::ui::Event *, void *)
{
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis = paf::ui::filelist::GetVisualizer(item);
	AddcontItemVisualizer *acVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(AddcontItemVisualizer::TypeName()))
		acVis = static_cast<AddcontItemVisualizer *>(vis.get());
	gamedataPlayCommonSE(0);
	if (acVis != NULL)
		acVis->StartReloadJob();
}

static void onAddcontItemToolKeyDown(int32_t, paf::ui::Handler *handler, paf::ui::Event *ev, void *)
{
	if (ev == NULL)
		return;
	paf::ui::ListItem *item = paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(handler));
	if (item == NULL)
		return;
	item->FindChild(paf::IDParam("filelist_psp2addcont_item_button"), 0);
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis = paf::ui::filelist::GetVisualizer(item);
	AddcontItemVisualizer *acVis = NULL;
	if (vis.get() != NULL && vis->IsInherit(AddcontItemVisualizer::TypeName()))
		acVis = static_cast<AddcontItemVisualizer *>(vis.get());
	if (acVis != NULL)
		acVis->StartReloadJob();
}
#endif

static void onAddcontVisualizerCreated(AddcontItemVisualizer *vis, void *userData)
{
	paf::ui::Widget *listItem = vis->GetListItem();
	paf::ui::Widget *btn = listItem->FindChild(paf::IDParam(paf::string("filelist_psp2addcont_item_button")), 0);
	if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName())) {
		btn->AddEventListener(0x10000008, new paf::ui::EventCBListener(onAddcontItemDecide, userData), true);
#ifdef FW_TYPE_TOOL
		btn->AddEventListener(0x10000002, new paf::ui::EventCBListener(onAddcontItemToolDecide, userData), true);
		btn->AddEventListener(0x10000005, new paf::ui::EventCBListener(onAddcontItemToolKeyDown, userData), true);
#endif
		btn->SetHitBox(true, paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
			       paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
}

static void onAddcontListDestroy(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	(void)userData;
	s_addcontSubListOpen = false;
	s_addcontFileList = NULL;
}

static void onAddcontListPop()
{
	if (g_mode == 8) {
		paf::wstring title(L"Add-On Data (PS Vita)");
		gamedataSlideHeaderTitle(title, false);
	} else {
		paf::IDParam id(kHashTitleAddcont);
		paf::wstring title(g_plugin->GetString(id));
		gamedataSlideSubTitle(title, false);
	}
}

static void onAddcontQueryDone(uint32_t count, void *userData)
{
	paf::ui::Widget *listWidget = static_cast<paf::ui::Widget *>(userData);
	if (!s_addcontSubListOpen || count != 0)
		return;

	if (g_plugin != NULL && listWidget != NULL) {
		paf::IDParam tmplId(kHashEmptyTemplate);
		paf::Plugin::TemplateOpenParam openParam;
		if (g_plugin->TemplateOpen(listWidget, tmplId, openParam) >= 0) {
			paf::IDParam textId(kHashEmptyTextWidget);
			paf::ui::Widget *textWidget = listWidget->FindChild(textId, 0);
			if (textWidget != NULL) {
				paf::IDParam msgId(kHashNoAddcontMsg);
				paf::wstring msg(g_plugin->GetString(msgId));
				textWidget->SetString(msg);
			}
		}
	}
	gamedataSetFocusBackButton();
}

void gamedataOpenAddcontSubList(const paf::vector<paf::string> *paths, const char *contentId,
				const char *title, bool allJobsDone,
				DefaultCategoryController *ctrl)
{
	GameDataFurlManager *furl = g_furlMgr;
	paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(new filelist::BasicSegmentSource());
	AddcontItemVisualizerFactoryParam factoryParam(furl->plugin, onAddcontVisualizerCreated, ctrl);
	paf::common::SharedPtr<AddcontVisualizerFactory> factory(new AddcontItemVisualizerFactory(factoryParam));

	if (g_mode == 8) {
		paf::string utf8(title);
		paf::wstring utf16;
		paf::common::Utf8ToUtf16(utf8, &utf16, 0);
		gamedataSlideHeaderTitle(utf16, true);
	} else {
		paf::string utf8(title);
		paf::wstring utf16;
		paf::common::Utf8ToUtf16(utf8, &utf16, 0);
		gamedataSlideSubTitle(utf16, true);
	}

	paf::intrusive_ptr<AddcontCellSource> cellSrc(
		new AddcontCellSource(factory, 4, paf::string(contentId), *paths, paf::string()));

	paf::ui::filelist::SegmentListAccessor::OptionParam opt;
	opt.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
	opt.m_header = NULL;
	opt.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	opt.m_header_floating = false;
	opt.m_header_disappearance = true;
	opt.m_column_num = 0;
	opt.m_min_size = paf::math::v2(0.0f, 0.0f);
	opt.m_joined = false;
	paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCellSrc(cellSrc.get());
	segSrc->InsertSegment(0, baseCellSrc, opt);

	paf::IDParam parentId(kHashListParent);
	paf::ui::Widget *parent = furl->page->FindChild(parentId, 0);

	paf::IDParam listId(gamedataFurlMakeListId(furl));
	paf::IDParam styleId;
	paf::ui::FileList *fileList = static_cast<paf::ui::FileList *>(
		furl->plugin->CreateWidget(parent, "file_list", listId, styleId));
	s_addcontFileList = fileList;

	fileList->SetAlign(0, 2, 0, NULL);
	fileList->SetAnchor(0, 2, 0, NULL);
	fileList->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	fileList->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	paf::math::v2 margin(150.0f, 150.0f);
	fileList->SetGenerateMargin(margin);
	fileList->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	fileList->SetVerticalBarMargin(paf::math::v4(9.0f, 9.0f, 9.0f, 0.0f));
	fileList->AddEventListener(0x00100002, new paf::ui::EventCBListener(onAddcontListDestroy, NULL), false);
	fileList->SetScrollType(static_cast<paf::ui::ListView::ScrollType>(0));
	if (allJobsDone)
		cellSrc->SetQueryDoneCallback(onAddcontQueryDone, fileList);
	fileList->m_user_data[0] = reinterpret_cast<void *>(onAddcontListPop);
	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSegSrc(segSrc.get());
	fileList->SetSegmentSource(baseSegSrc);
	gamedataFurlSetTitleWidget(furl, fileList);

	paf::IDParam overlayId(kHashListOverlay);
	paf::ui::Widget *overlay = furl->page->FindChild(overlayId, 0);
	if (overlay != NULL)
		overlay->SetParent(overlay->m_parent, NULL, 6);

	s_addcontSubListOpen = true;
}

void gamedataCloseAddcontSubList()
{
	if (s_addcontSubListOpen && g_furlMgr != NULL)
		gamedataFurlPop(g_furlMgr);
}

void gamedataRefreshAddcontSubList(const paf::vector<paf::string> *paths,
				   const char *contentId, const char *title,
				   DefaultCategoryController *ctrl)
{
	if (!s_addcontSubListOpen || s_addcontFileList == NULL)
		return;

	GameDataFurlManager *furl = g_furlMgr;
	paf::IDParam textId((g_mode == 8) ? kHashHeaderTitleText : kHashSubTitleText);

	paf::string utf8(title);
	paf::wstring utf16;
	paf::common::Utf8ToUtf16(utf8, &utf16, 0);
	gamedataSetPageText(utf16, textId);

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(new filelist::BasicSegmentSource());
	AddcontItemVisualizerFactoryParam factoryParam(furl->plugin, onAddcontVisualizerCreated, ctrl);
	paf::common::SharedPtr<AddcontVisualizerFactory> factory(new AddcontItemVisualizerFactory(factoryParam));

	paf::intrusive_ptr<AddcontCellSource> cellSrc(
		new AddcontCellSource(factory, 4, paf::string(contentId), *paths, paf::string()));

	paf::ui::filelist::SegmentListAccessor::OptionParam opt;
	opt.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
	opt.m_header = NULL;
	opt.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	opt.m_header_floating = false;
	opt.m_header_disappearance = true;
	opt.m_column_num = 0;
	opt.m_min_size = paf::math::v2(0.0f, 0.0f);
	opt.m_joined = false;
	paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCellSrc(cellSrc.get());
	segSrc->InsertSegment(0, baseCellSrc, opt);
	cellSrc->SetQueryDoneCallback(onAddcontQueryDone, s_addcontFileList);
	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSegSrc(segSrc.get());
	s_addcontFileList->SetSegmentSource(baseSegSrc);
}
