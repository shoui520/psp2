#include "gamedata_plugin.h"
#include "default_category_ctrl.h"

#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_layout.h>
#include <widget/w_button.h>
#include <widget/w_file_list.h>
#include <widget/w_list_view.h>
#include <savedata_dialog/savedata_filelist.h>
#include <livespace_db/lsdb_keys.h>

extern void gamedataPlayCommonSE(int32_t seId);
extern paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr);

struct DefaultMenuItem {
	paf::IDParam labelId;
	int32_t categoryId;
	void (*onSelect)(int32_t categoryId);
};
typedef char DefaultMenuItemSize[sizeof(DefaultMenuItem) == 0x18 ? 1 : -1];

static const uint32_t kHashPageContainer = 0xB590A21Fu;
static const uint32_t kHashMenuTemplate = 0x2C4A0F78u;
static const uint32_t kHashMenuItem = 0x73CFE0D0u;
static const uint32_t kHashMenuButton = 0x7C7AC910u;
static const uint32_t kHashMenuBgTex = 0x29B91F26u;

void gamedataOpenDefaultCategory(int32_t mode);

static DefaultMenuItem s_defaultMenuItems[3] = {
	{ paf::IDParam(0x6E6F6984u), 2, gamedataOpenDefaultCategory },
	{ paf::IDParam(0x10B4CDEEu), 3, gamedataOpenDefaultCategory },
	{ paf::IDParam(0xB963894Fu), 5, gamedataOpenDefaultCategory },
};

void gamedataOpenDefaultCategory(int32_t mode)
{
	DefaultCategoryController *ctrl = new DefaultCategoryController();
	g_controller = ctrl;
	switch (mode) {
	case 1:
		ctrl->OpenCategory(0);
		break;
	case 2:
		ctrl->OpenCategory(1);
		break;
	case 3:
		ctrl->OpenCategory(3);
		break;
	case 5:
		ctrl->OpenCategory(6);
		break;
	default:
		break;
	}
}

namespace {

class DefaultMenuVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData)
	{
		(void)type;
		(void)handler;
		(void)event;
		int32_t idx = reinterpret_cast<int32_t>(userData);
		s_defaultMenuItems[idx].onSelect(s_defaultMenuItems[idx].categoryId);
		gamedataPlayCommonSE(0);
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index)
	{
		GameDataFurlManager *furl = g_furlMgr;
		paf::intrusive_ptr<filelist::BasicVisualizer> vis(new filelist::BasicVisualizer(
			parent, furl->plugin, paf::IDParam(kHashMenuTemplate),
			paf::IDParam(kHashMenuItem)));
		if (vis.get() != NULL) {
			paf::wstring label(furl->plugin->GetString(s_defaultMenuItems[index].labelId));
			vis->SetText(paf::IDParam(kHashMenuButton), label, -1);
			vis->AddChildEventCallback(paf::IDParam(kHashMenuButton), 0x10000008,
						   OnItemButtonDecide,
						   reinterpret_cast<void *>(index));

			paf::ui::ListItem *listItem = vis->GetListItem();
			if (listItem != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> bgTex =
					furl->plugin->GetTexture(paf::IDParam(kHashMenuBgTex));
				listItem->SetTexture(bgTex, 0, 0);

				paf::ui::Widget *btn =
					listItem->FindChild(paf::IDParam(kHashMenuButton), 0);
				if (btn != NULL && btn->IsInherit(paf::ui::Button::TypeName())) {
					btn->SetHitBox(true,
						       paf::math::v4(300.0f, 0.0f, 0.0f, 0.0f),
						       paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));

					paf::math::v2 bounds;
					paf::graph::TextLayout *layout =
						new paf::graph::TextLayout(NULL, NULL);
					if (layout != NULL) {
						paf::wstring text(g_plugin->GetString(
							s_defaultMenuItems[index].labelId));
						layout->SetString(text);
						layout->SetStyleAttribute(
							paf::graph::TextStyleAttribute_Point,
							0, 0, 28.0f);
						layout->SetStyleAttribute(
							paf::graph::TextStyleAttribute_Bold,
							0, 0, true);
						layout->Update(NULL, NULL, NULL);
						layout->GetBounds(bounds);
						delete layout;
					}

					if (bounds.extract_x() > 666.0f &&
					    btn->GetDrawObj(1) != NULL) {
						paf::graph::DrawObj *drawObj = btn->GetDrawObj(1);
						if (drawObj->IsInherit(
							    paf::graph::TextObj::DrawObjType())) {
							paf::graph::TextObj *textObj =
								static_cast<paf::graph::TextObj *>(
									btn->GetDrawObj(1));
							if (textObj != NULL) {
								textObj->SetStyleAttribute(
									paf::graph::TextStyleAttribute_Point,
									0, 0, 24.0f);
							}
						}
					}
				}
			}
		}
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
	}

	virtual paf::math::v4 GetCellSize(void)
	{
		return paf::math::v4(80.0f, 80.0f, 80.0f, 80.0f);
	}

	virtual ~DefaultMenuVisualizerFactory() {}
};

} /* anonymous namespace */

void gamedataStartDefaultMode(void)
{
	GameDataFurlManager *furl = g_furlMgr;
	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(
		new filelist::BasicSegmentSource());

	paf::common::SharedPtr<filelist::NullVisualizerFactory> factory(
		new DefaultMenuVisualizerFactory());
	paf::intrusive_ptr<filelist::NullCellSource> cellSource(
		new filelist::NullCellSource(factory, 3));

	paf::ui::filelist::SegmentListAccessor::OptionParam optParam;
	optParam.m_layout_type = static_cast<paf::ui::ListView::LayoutType>(0);
	optParam.m_header = NULL;
	optParam.m_header_size = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	optParam.m_header_floating = false;
	optParam.m_header_disappearance = true;
	optParam.m_column_num = 0;
	optParam.m_min_size = paf::math::v2(0.0f, 0.0f);
	optParam.m_joined = false;

	paf::intrusive_ptr<paf::ui::filelist::CellSource> baseCellSource(cellSource.get());
	segSource->InsertSegment(0, baseCellSource, optParam);

	paf::ui::Widget *container = furl->page->FindChild(paf::IDParam(kHashPageContainer), 0);
	paf::string listIdStr = gamedataFurlMakeListId(furl);
	paf::IDParam listId(listIdStr);
	paf::IDParam styleId;
	paf::ui::FileList *fileList = static_cast<paf::ui::FileList *>(
		furl->plugin->CreateWidget(container, "file_list", listId, styleId));

	fileList->SetAlign(0, 2, 0, NULL);
	fileList->SetAnchor(0, 2, 0, NULL);
	fileList->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL,
			  NULL);
	fileList->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	fileList->SetGenerateMargin(paf::math::v2(150.0f, 150.0f));
	fileList->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL,
			   NULL);
	fileList->SetScrollType(static_cast<paf::ui::ListView::ScrollType>(0));

	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> baseSegSource(segSource.get());
	fileList->SetSegmentSource(baseSegSource);
	gamedataFurlSetTitleWidget(furl, fileList);
}

void gamedataStartAddcontMode(void)
{
	gamedataOpenDefaultCategory(3);
}
