/*
 * Shared PopupListView engine interface ("page_popup_list_view",
 * "popup_list_view_list_item", "popup_list_view_sub_menu_mark"), linked by
 * SceWebUIPlugin and SceGriefReportDialog.
 */
#ifndef _VSH_COMMON_POPUP_LIST_VIEW_H
#define _VSH_COMMON_POPUP_LIST_VIEW_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <graphics/surface/surface.h>
#include <math/using_vectormath/v4.h>
#include <widget/core/widget.h>

namespace paf {
namespace ui {
namespace listview {
class ItemFactory;
}
}
}

#ifndef WEB_UI_ERR_INVALID_ARG
#define WEB_UI_ERR_INVALID_ARG		((SceInt32)0x80AF008F)
#endif

struct PopupListPlacementRule {
	uint32_t dirMask;
	float minAngle;
	float maxAngle;
	uint32_t alignX;
	uint32_t alignY;
	float offsetX;
	float offsetY;
	uint32_t textureHash;
	bool rotatePi;
};

#ifdef POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
PAF_VECTOR_INLINE_DTOR(PopupListPlacementRule)
#endif

struct PopupListItemData {
#if defined(POPUP_LIST_VIEW_INLINE_CONFIG_DTORS) || defined(POPUP_LIST_VIEW_INLINE_ITEM_DTOR)
	inline __attribute__((always_inline))
#elif defined(POPUP_LIST_VIEW_NOINLINE_ITEM_VECTOR)
	__attribute__((noinline))
#endif
	PopupListItemData()
		: label(), icon(), disabled(false), hasSubMenu(false), userValue(0)
	{
	}
#if defined(POPUP_LIST_VIEW_INLINE_CONFIG_DTORS) || defined(POPUP_LIST_VIEW_INLINE_ITEM_DTOR)
	inline __attribute__((always_inline)) ~PopupListItemData()
	{
	}
#elif defined(POPUP_LIST_VIEW_NOINLINE_ITEM_DTOR)
	/* the popup's instance destroys its resize template through an out-of-line copy */
	__attribute__((noinline)) ~PopupListItemData()
	{
	}
#endif

	paf::wstring label;
	paf::intrusive_ptr<paf::graph::Surface> icon;
	bool disabled;
	bool hasSubMenu;
	int32_t userValue;
};

#ifdef POPUP_LIST_VIEW_INLINE_CONFIG_DTORS
PAF_VECTOR_INLINE_DTOR(PopupListItemData)
#endif
#ifdef POPUP_LIST_VIEW_NOINLINE_ITEM_VECTOR
namespace paf {
template<>
inline __attribute__((noinline))
vector<PopupListItemData, allocator<PopupListItemData> >::vector()
{
	ptr = NULL;
	count = 0;
	limit = 0;
}
}
PAF_VECTOR_NOINLINE_ASSIGN(PopupListItemData)
PAF_VECTOR_NOINLINE_PUSH_BACK(PopupListItemData, paf::allocator<PopupListItemData>)
#endif

class PopupCallback0 {
public:
	virtual ~PopupCallback0() {}
	virtual void Invoke() = 0;
};

template <typename TFirst, typename TSecond>
class PopupCallback2 {
public:
	virtual ~PopupCallback2() {}
	virtual void Invoke(TFirst first, TSecond second) = 0;
};

class PopupListBindCallback {
public:
	virtual ~PopupListBindCallback() {}
	virtual void Invoke(paf::ui::Widget *item, int32_t index) = 0;
};

class PopupListCloseCallback {
public:
	virtual ~PopupListCloseCallback() {}
	virtual void Invoke(int32_t selectedIndex) = 0;
};

#ifdef POPUP_LIST_VIEW_THEME_POINTER
struct PopupThemeInfo;
#endif

struct PopupListViewConfig {
#ifdef POPUP_LIST_VIEW_NOINLINE_CTOR
	__attribute__((noinline)) PopupListViewConfig()
#elif defined(POPUP_LIST_VIEW_NOINLINE_ITEM_VECTOR)
	PopupListViewConfig()
#else
	inline __attribute__((always_inline)) PopupListViewConfig()
#endif
		: style(0), plugin(NULL), pagePriority(16), titleText(), itemCount(0),
		  initialSelectIndex(-1), legacyLabels(), items(), customItemFactory(NULL),
		  customBindCb(NULL), selectCb(NULL), closeCb(NULL), checkMarkSide(1),
		  position(0.0f, 0.0f, 0.0f, 0.0f), alignX(0), alignY(0), anchorX(4), anchorY(4),
		  minSize(0.0f, 0.0f, 0.0f, 0.0f), maxSize(0.0f, 0.0f, 0.0f, 0.0f),
		  topPad(0.0f), bottomPad(0.0f), leftPad(0.0f), rightPad(0.0f),
		  anchorWidget(NULL), anchorRadius(0.0f), dirMask(0),
#ifdef POPUP_LIST_VIEW_THEME_RULES
		  topLimit(240.0f), bottomLimit(-240.0f), leftLimit(-480.0f), rightLimit(480.0f),
#else
		  topLimit(272.0f), bottomLimit(-272.0f), leftLimit(-480.0f), rightLimit(480.0f),
#endif
		  autoClose(true), transparentBg(true), playSe(true), wrapText(true),
		  titleMinFontSize(0.0f), itemMinFontSize(0.0f),
#ifdef POPUP_LIST_VIEW_THEME_RULES
		  customRules(),
#endif
#ifdef POPUP_LIST_VIEW_THEME_POINTER
		  theme(NULL)
#else
		  customRules()
#endif
	{
	}
#ifndef POPUP_LIST_VIEW_INLINE_DTOR
	~PopupListViewConfig();
#elif defined(POPUP_LIST_VIEW_NOINLINE_DTOR)
	__attribute__((noinline)) ~PopupListViewConfig() {}
#elif defined(POPUP_LIST_VIEW_NOINLINE_ITEM_VECTOR)
	~PopupListViewConfig() {}
#endif

	int32_t style;
	paf::Plugin *plugin;
	int32_t pagePriority;
	paf::wstring titleText;
	int32_t itemCount;
	int32_t initialSelectIndex;
	paf::vector<paf::wstring> legacyLabels;
	paf::vector<PopupListItemData> items;
	/* makes the items in place of the template; owned by the popup */
	paf::ui::listview::ItemFactory *customItemFactory;
	PopupListBindCallback *customBindCb;
	PopupCallback2<int32_t, const PopupListItemData *> *selectCb;
	PopupListCloseCallback *closeCb;
	int32_t checkMarkSide;
	paf::math::v4 position;
	uint32_t alignX;
	uint32_t alignY;
	uint32_t anchorX;
	uint32_t anchorY;
	paf::math::v4 minSize;
	paf::math::v4 maxSize;
	float topPad;
	float bottomPad;
	float leftPad;
	float rightPad;
	paf::ui::Widget *anchorWidget;
	float anchorRadius;
	uint32_t dirMask;
	float topLimit;
	float bottomLimit;
	float leftLimit;
	float rightLimit;
	bool autoClose;
	bool transparentBg;
	bool playSe;
	bool wrapText;
	float titleMinFontSize;
	float itemMinFontSize;
#ifdef POPUP_LIST_VIEW_THEME_RULES
	/* the rules given apart from the look: this version's config has both */
	paf::vector<PopupListPlacementRule> customRules;
#endif
#ifdef POPUP_LIST_VIEW_THEME_POINTER
	/* the older popup takes its whole look (colours, item textures, placement rules) from here */
	const PopupThemeInfo *theme;
#else
	paf::vector<PopupListPlacementRule> customRules;
#endif
};

namespace paf {
namespace ui {
class ListView;
}
}

void PopupListViewSetBindCallback(PopupListViewConfig *cfg,
				  void (*fn)(paf::ui::Widget *, int32_t, void *),
				  void *userdata);
void PopupListViewSetSelectCallback(PopupListViewConfig *cfg,
				    void (*fn)(int32_t, const PopupListItemData *, void *),
				    void *userdata);
void PopupListViewSetCloseCallback(PopupListViewConfig *cfg,
				   void (*fn)(int32_t, void *),
				   void *userdata);
int32_t PopupListViewPush(const PopupListViewConfig &cfg, uint32_t depth, int32_t parentItemIdx);
int32_t PopupListViewOpen(const PopupListViewConfig &cfg, uint32_t depth, int32_t parentItemIdx);
void PopupListViewPopTo(int32_t depth);
int32_t PopupListViewInsertItem(int32_t index, int32_t count);
int32_t PopupListViewDeleteItem(int32_t index, int32_t count);
paf::ui::ListView *PopupListViewGetListView(int32_t depth);

#endif /* _VSH_COMMON_POPUP_LIST_VIEW_H */
