/*
 * SceSettings ClosedCaptionHandler (0x8100545c..0x8100bbd8 CEX):
 * Closed captioning settings page, live preview panel, color chips, and reset.
 */
#include <std/list>
#include <std/string>
#include <std/stdio.h>
#include <std/string.h>
#include <math.h>
#include <common/char_encoding.h>
#include <common/string_util.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <element_types.h>
#include <locale_format/locale_format.h>
#include "accessibility_plugin.h"

using namespace paf;

#define RCO_ID_CC_PREVIEW_TEMPLATE	0x25344D12u
#define RCO_ID_CC_PREVIEW_WINDOW	0xFC077DFFu
#define RCO_ID_CC_PREVIEW_TEXT		0xFF78B8F1u
#define RCO_ID_CC_PREVIEW_EDGE_TEXT	0x3FA11F9Du
#define RCO_ID_MSG_CC_FONT_FMT		0x9DEBE345u
#define RCO_ID_MSG_VARIABLE_PERCENT	0xFA3A46EEu

namespace {

struct CcColorEntry {
	int value;
	const char *suffix;
	math::v4 color;
};

struct CcScaleEntry {
	int value;
	float scale;
};

static math::v2 s_baseCharSize(36.0f, 36.0f);

static CcColorEntry s_ccColors[8] = {
	{ 0, "white",   math::v4(1.0f, 1.0f, 1.0f, 1.0f) },
	{ 1, "black",   math::v4(0.0f, 0.0f, 0.0f, 1.0f) },
	{ 2, "red",     math::v4(1.0f, 0.0f, 0.0f, 1.0f) },
	{ 3, "green",   math::v4(0.0f, 1.0f, 0.0f, 1.0f) },
	{ 4, "blue",    math::v4(0.0f, 0.0f, 1.0f, 1.0f) },
	{ 5, "yellow",  math::v4(1.0f, 0.83f, 0.0f, 1.0f) },
	{ 6, "magenta", math::v4(1.0f, 0.0f, 1.0f, 1.0f) },
	{ 7, "cyan",    math::v4(0.0f, 1.0f, 1.0f, 1.0f) },
};

static const CcScaleEntry s_ccCharSizes[3] = {
	{ 0, 2.0f },
	{ 1, 1.0f },
	{ 2, 0.5f },
};

static const CcScaleEntry s_ccOpacities[5] = {
	{ 0, 1.00f },
	{ 1, 0.75f },
	{ 2, 0.50f },
	{ 3, 0.25f },
	{ 4, 0.00f },
};

static bool s_ccTitleResized = false;

#define FIND_CHILD_HASH(T, parent, idHash) \
	(((parent)->FindChild(IDParam((idHash)), 0) != NULL && \
	  (parent)->FindChild(IDParam((idHash)), 0)->IsInherit(T::TypeName())) \
		? (T *)(parent)->FindChild(IDParam((idHash)), 0) \
		: (T *)NULL)

template <typename T>
static inline T *findChildAs(ui::Widget *parent, SceUInt32 idHash)
{
	return (parent->FindChild(IDParam("", idHash), 0) != NULL &&
		parent->FindChild(IDParam("", idHash), 0)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam("", idHash), 0)
		: NULL;
}

template <typename T>
static inline T *findChildAs(ui::Widget *parent, const char *idName)
{
	return (parent->FindChild(IDParam(idName), 0) != NULL &&
		parent->FindChild(IDParam(idName), 0)->IsInherit(T::TypeName()))
		? (T *)parent->FindChild(IDParam(idName), 0)
		: NULL;
}

static inline float lookupOpacity(int idx)
{
	if (idx >= 0 && idx < 5)
		return s_ccOpacities[idx].scale;
	return -1.0f;
}

static inline void resetCcRegKey(const char *key, int val)
{
	DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
	accessor->setInt(key, val);
}

} /* namespace */

ClosedCaptionHandler::ClosedCaptionHandler(Plugin *plugin)
	: AccessibilityPageHandler(plugin),
	  m_labelBaseX(0.0f)
{
	m_listConfig.selectedValue = 0;
	m_listConfig.minWidth = -1;
}

ClosedCaptionHandler::~ClosedCaptionHandler()
{
}

void ClosedCaptionHandler::updateWindowOpacity(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Plane *win = findChildAs<ui::Plane>(scene, RCO_ID_CC_PREVIEW_WINDOW);
	if (win != NULL) {
		float alpha = lookupOpacity(m_windowOpacity);
		if (alpha < 0.0f)
			alpha = 1.0f;
		win->SetMetaAlpha(alpha, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}
}

void ClosedCaptionHandler::updateWindowColor(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Plane *win = FIND_CHILD_HASH(ui::Plane, scene, RCO_ID_CC_PREVIEW_WINDOW);
	if (win != NULL) {
		float prevAlpha = win->m_meta_alpha;
		if (m_windowColor == -1) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			win->SetColor(zero, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		} else {
			win->SetColor(s_ccColors[m_windowColor].color, NULL, 0x10001, 0, 0.0f, NULL, NULL);
			win->SetMetaAlpha(prevAlpha, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		}
	}
}

void ClosedCaptionHandler::updateCharBgOpacity(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *mainText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_TEXT);
	if (mainText == NULL)
		return;
	ui::Text *edgeText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_EDGE_TEXT);
	if (edgeText == NULL)
		return;

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	mainText->SetStyleAttribute(graph::TextStyleAttribute_BackColor, 0, 0, zero);

	math::v4 bgColor;
	edgeText->GetStyleAttribute(graph::TextStyleAttribute_BackColor, 0, bgColor);
	float alpha = lookupOpacity(m_charBgOpacity);
	if (alpha < 0.0f)
		alpha = 1.0f;
	bgColor.set_w(alpha);
	edgeText->SetStyleAttribute(graph::TextStyleAttribute_BackColor, 0, 0, bgColor);
}

void ClosedCaptionHandler::updateCharBgColor(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *mainText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_TEXT);
	if (mainText == NULL)
		return;
	ui::Text *edgeText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_EDGE_TEXT);
	if (edgeText == NULL)
		return;

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	mainText->SetStyleAttribute(graph::TextStyleAttribute_BackColor, 0, 0, zero);

	math::v4 bgColor;
	edgeText->GetStyleAttribute(graph::TextStyleAttribute_BackColor, 0, bgColor);
	float alpha = bgColor.extract_w();
	bgColor = s_ccColors[m_charBgColor].color;
	bgColor.set_w(alpha);
	edgeText->SetStyleAttribute(graph::TextStyleAttribute_BackColor, 0, 0, bgColor);
}

void ClosedCaptionHandler::updateCharOpacity(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *mainText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_TEXT);
	if (mainText == NULL)
		return;
	ui::Text *edgeText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_EDGE_TEXT);
	if (edgeText == NULL)
		return;

	math::v4 color;
	mainText->GetStyleAttribute(graph::TextStyleAttribute_Color, 0, color);
	float alpha = lookupOpacity(m_charOpacity);
	if (alpha < 0.0f)
		alpha = 1.0f;
	color.set_w(alpha);
	mainText->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0, color);

	edgeText->GetStyleAttribute(graph::TextStyleAttribute_Color, 0, color);
	color.set_w((m_charEdge == 0) ? 0.0f : alpha);
	edgeText->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0, color);
}

void ClosedCaptionHandler::updateCharEdgeColor(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *edgeText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_EDGE_TEXT);
	if (edgeText == NULL)
		return;

	math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
	edgeText->GetStyleAttribute(graph::TextStyleAttribute_Color, 0, color);
	float alpha = color.extract_w();
	if (m_charOpacity == 4) {
		edgeText->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0,
					    math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	} else {
		color = s_ccColors[m_charEdgeColor].color;
		color.set_w(alpha);
		edgeText->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0, color);
	}
}

void ClosedCaptionHandler::updateCharEdge(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *mainText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_TEXT);
	if (mainText == NULL)
		return;
	ui::Text *edgeText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_EDGE_TEXT);
	if (edgeText == NULL)
		return;

	math::v4 pos = mainText->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	math::v4 mainColor(0.0f, 0.0f, 0.0f, 0.0f);
	mainText->GetStyleAttribute(graph::TextStyleAttribute_Color, 0, mainColor);
	edgeText->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, false);
	float edgeAlpha = 0.0f;

	switch (m_charEdge) {
	case 1: /* raised */
		pos.set_x(pos.extract(0) - 2.0f);
		pos.set_y(pos.extract(1) - 2.0f);
		edgeAlpha = mainColor.extract(3);
		break;
	case 2: /* depressed */
		pos.set_x(pos.extract(0) + 2.0f);
		pos.set_y(pos.extract(1) + 2.0f);
		edgeAlpha = mainColor.extract(3);
		break;
	case 3: /* uniform */
		pos.set_x(pos.extract(0) - 1.0f);
		pos.set_y(pos.extract(1) - 1.0f);
		edgeText->SetStyleAttribute(graph::TextStyleAttribute_Bold, 0, 0, true);
		edgeAlpha = mainColor.extract(3);
		break;
	case 4: /* drop shadow */
		pos.set_x(pos.extract(0) + 2.0f);
		pos.set_y(pos.extract(1) - 2.0f);
		edgeAlpha = mainColor.extract(3);
		break;
	default:
		edgeAlpha = 0.0f;
		break;
	}

	edgeText->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	math::v4 edgeColor;
	edgeText->GetStyleAttribute(graph::TextStyleAttribute_Color, 0, edgeColor);
	edgeColor.set_w(edgeAlpha);
	edgeText->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0, edgeColor);
}

void ClosedCaptionHandler::updateCharColor(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *mainText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_TEXT);
	if (mainText == NULL)
		return;

	math::v4 color;
	mainText->GetStyleAttribute(graph::TextStyleAttribute_Color, 0, color);
	float alpha = color.extract_w();
	if (m_charOpacity == 4) {
		mainText->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0,
					    math::v4(1.0f, 1.0f, 1.0f, alpha));
	} else {
		color = s_ccColors[m_charColor].color;
		color.set_w(alpha);
		mainText->SetStyleAttribute(graph::TextStyleAttribute_Color, 0, 0, color);
	}
}

void ClosedCaptionHandler::updateCharSize(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *mainText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_TEXT);
	if (mainText == NULL)
		return;
	ui::Text *edgeText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_EDGE_TEXT);
	if (edgeText == NULL)
		return;

	float scale = (m_charSize >= 0 && m_charSize < 3) ? s_ccCharSizes[m_charSize].scale : -1.0f;
	if (scale == -1.0f)
		scale = s_ccCharSizes[1].scale;
	math::v2 sz = s_baseCharSize * __builtin_sqrtf(scale);
	mainText->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, sz);
	edgeText->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0, sz);
}

void ClosedCaptionHandler::updateCharFont(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Widget *scene = widget->m_scene;
	if (scene == NULL)
		return;
	ui::Text *mainText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_TEXT);
	if (mainText == NULL)
		return;
	ui::Text *edgeText = FIND_CHILD_HASH(ui::Text, scene, RCO_ID_CC_PREVIEW_EDGE_TEXT);
	if (edgeText == NULL)
		return;

	int fontFamily = 5;
	switch (m_fontType) {
	case 0: fontFamily = 5; break;
	case 1: fontFamily = 6; break;
	case 2: fontFamily = 3; break;
	case 3: fontFamily = 4; break;
	case 4: fontFamily = 7; break;
	case 5: fontFamily = 8; break;
	case 6: fontFamily = 9; break;
	default: break;
	}
	mainText->SetStyleAttribute(graph::TextStyleAttribute_Family, 0, 0, fontFamily);
	edgeText->SetStyleAttribute(graph::TextStyleAttribute_Family, 0, 0, fontFamily);
}

void ClosedCaptionHandler::setupPreviewPanel(ui::Scene *page, bool show)
{
	if (page == NULL)
		return;
	ui::Plane *clipArea = findChildAs<ui::Plane>(page, "list_view_clip_area");
	if (clipArea == NULL)
		return;
	ui::ListView *listView = findChildAs<ui::ListView>(clipArea, "list_view");
	if (listView == NULL)
		return;

	ui::Plane *previewWin = findChildAs<ui::Plane>(page, RCO_ID_CC_PREVIEW_WINDOW);
	if (previewWin == NULL) {
		Plugin::TemplateOpenParam tplParam;
		m_plugin->TemplateOpen(page, IDParam("", RCO_ID_CC_PREVIEW_TEMPLATE), tplParam);
		previewWin = findChildAs<ui::Plane>(page, RCO_ID_CC_PREVIEW_WINDOW);
	}
	ui::Text *mainText = findChildAs<ui::Text>(page, RCO_ID_CC_PREVIEW_TEXT);
	ui::Text *edgeText = findChildAs<ui::Text>(page, RCO_ID_CC_PREVIEW_EDGE_TEXT);

	if (previewWin != NULL && mainText != NULL && edgeText != NULL) {
		clipArea->SetPos(math::v4(0.0f, -272.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		listView->SetAdjust(1, 1, 0);
		if (show) {
			clipArea->SetPos(math::v4(0.0f, -272.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			clipArea->SetSize(math::v4(960.0f, 352.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			listView->SetSize(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			previewWin->SetPos(math::v4(0.0f, 128.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			previewWin->SetSize(math::v4(920.0f, 80.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			mainText->SetPos(math::v4(0.0f, 128.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			mainText->SetSize(math::v4(900.0f, 70.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			mainText->SetForward(edgeText);
			mainText->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0,
						    s_baseCharSize);
			edgeText->SetPos(math::v4(0.0f, 128.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			edgeText->SetSize(math::v4(900.0f, 70.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			edgeText->SetStyleAttribute(graph::TextStyleAttribute_Point, 0, 0,
						    s_baseCharSize);
			updateCharFont(page);
			updateCharSize(page);
			updateCharColor(page);
			updateCharEdge(page);
			updateCharEdgeColor(page);
			updateCharOpacity(page);
			updateCharBgColor(page);
			updateCharBgOpacity(page);
			updateWindowColor(page);
			updateWindowOpacity(page);
		} else {
			clipArea->SetSize(math::v4(960.0f, 480.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			listView->SetAdjust(1, 1, 0);
			listView->SetSize(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			previewWin->SetPos(math::v4(0.0f, 128.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			previewWin->SetSize(math::v4(920.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			mainText->SetPos(math::v4(0.0f, 128.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			mainText->SetSize(math::v4(900.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			edgeText->SetPos(math::v4(0.0f, 128.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			edgeText->SetSize(math::v4(900.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
		listView->SetViewFocus(math::v2(0.0f, 0.0f), NULL, true, true);
	}
}

void ClosedCaptionHandler::onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	if (sce_paf_strcmp(pageId, "closed_caption") == 0 && type == 1) {
		UIManager::reloadElement("cc_enable", true);
		UIManager::reloadElement("cc_content_specified", true);
		UIManager::reloadElement("advanced_settings", true);
	}
	if (sce_paf_strcmp(pageId, "cc_advanced_settings") == 0) {
		m_labelBaseX = 0.0f;
		setupPreviewPanel(page, true);
	}
}

SceInt32 ClosedCaptionHandler::onCheckVisible(const char *elementId, bool *visible)
{
	if (sce_paf_strcmp(elementId, "advanced_settings") == 0) {
		int val = 0;
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->getInt("/CONFIG/ACCESSIBILITY/CC/enable_cc", &val);
		if (val == 0) {
			*visible = false;
			return 0;
		}
		accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->getInt("/CONFIG/ACCESSIBILITY/CC/content_specific", &val);
		if (val == 1) {
			*visible = false;
			return 0;
		}
	}
	*visible = true;
	return 0;
}

int ClosedCaptionHandler::populateListElement(const char *elementId, Element *element,
					      ListConfig &config)
{
	ListElement *listElem = (ListElement *)element;
	listElem->m_items.clear();

	list<OptionItem>::iterator it = config.items.begin();
	for (unsigned int i = 0; i < config.items.size(); ++i, ++it) {
		ListItemElement *item = new ListItemElement(true);
		char numBuf[64];
		sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)i);
		string id = string(elementId) + string(numBuf);
		SceAppSettings_5FD4997E(item, "id", id.c_str());

		if (!it->label.empty()) {
			string utf8;
			common::Utf16ToUtf8(it->label, &utf8);
			SceAppSettings_5FD4997E(item, "title", utf8.c_str());
		} else if (it->id.GetIDHash() != 0) {
			wstring label(m_plugin->GetString(it->id));
			string utf8;
			common::Utf16ToUtf8(label, &utf8);
			SceAppSettings_5FD4997E(item, "title", utf8.c_str());
		}

		char valBuf[64];
		sce_paf_snprintf(valBuf, sizeof(valBuf), "%lld", (long long)i);
		string valStr(valBuf);
		SceAppSettings_5FD4997E(item, "value", valStr.c_str());
		element->addChild(item);
	}

	char selBuf[64];
	sce_paf_snprintf(selBuf, sizeof(selBuf), "%lld", (long long)config.selectedValue);
	string selStr(selBuf);
	SceAppSettings_736A13B1(element, selStr.c_str());

	if (config.minWidth >= 0) {
		char minBuf[64];
		sce_paf_snprintf(minBuf, sizeof(minBuf), "%lld", (long long)config.minWidth);
		string minStr(minBuf);
		SceAppSettings_5FD4997E(element, "min_width", minStr.c_str());
	}
	return 0;
}

SceInt32 ClosedCaptionHandler::onPreCreate(const char *elementId, Element *element)
{
	const string &valStr = *SceAppSettings_DDFAF536(element);
	int curVal = common::FromString<int>(valStr.c_str(), valStr.size());

	if (sce_paf_strcmp(elementId, "character_font") == 0) {
		m_fontType = (unsigned char)curVal;
		m_listConfig.items.clear();
		m_listConfig.selectedValue = curVal;
		m_listConfig.minWidth = -1;
		for (int i = 0; i < 7; i++) {
			wchar_t numBuf[4];
			sce_paf_swprintf(numBuf, 4, L"%d", i + 1);
			const wchar_t *fmt = m_plugin->GetString(IDParam("", RCO_ID_MSG_CC_FONT_FMT));
			OptionItem opt;
			opt.label = vshFormatMessage(fmt, numBuf);
			m_listConfig.items.push_back(opt);
		}
		populateListElement(elementId, element, m_listConfig);
	} else if (sce_paf_strcmp(elementId, "character_size") == 0) {
		m_charSize = (unsigned char)curVal;
		m_listConfig.items.clear();
		m_listConfig.selectedValue = curVal;
		m_listConfig.minWidth = -1;
		for (int i = 0; i < 3; i++) {
			wchar_t numBuf[4];
			sce_paf_swprintf(numBuf, 4, L"%d", (int)(s_ccCharSizes[i].scale * 100.0f));
			const wchar_t *fmt = m_plugin->GetString(IDParam("", RCO_ID_MSG_VARIABLE_PERCENT));
			OptionItem opt;
			opt.label = vshFormatMessage(fmt, numBuf);
			m_listConfig.items.push_back(opt);
		}
		populateListElement(elementId, element, m_listConfig);
	} else if (sce_paf_strcmp(elementId, "character_color") == 0) {
		m_charColor = (signed char)curVal;
	} else if (sce_paf_strcmp(elementId, "character_edge") == 0) {
		m_charEdge = (unsigned char)curVal;
	} else if (sce_paf_strcmp(elementId, "character_edge_color") == 0) {
		m_charEdgeColor = (signed char)curVal;
	} else if (sce_paf_strcmp(elementId, "character_opacity") == 0) {
		m_charOpacity = (signed char)curVal;
		m_listConfig.items.clear();
		m_listConfig.selectedValue = curVal;
		m_listConfig.minWidth = -1;
		for (int i = 0; i < 5; i++) {
			wchar_t numBuf[4];
			sce_paf_swprintf(numBuf, 4, L"%d", (int)(s_ccOpacities[i].scale * 100.0f));
			const wchar_t *fmt = m_plugin->GetString(IDParam("", RCO_ID_MSG_VARIABLE_PERCENT));
			OptionItem opt;
			opt.label = vshFormatMessage(fmt, numBuf);
			m_listConfig.items.push_back(opt);
		}
		populateListElement(elementId, element, m_listConfig);
	} else if (sce_paf_strcmp(elementId, "character_bg_color") == 0) {
		m_charBgColor = (signed char)curVal;
	} else if (sce_paf_strcmp(elementId, "character_bg_opacity") == 0) {
		m_charBgOpacity = (signed char)curVal;
		m_listConfig.items.clear();
		m_listConfig.selectedValue = curVal;
		m_listConfig.minWidth = -1;
		for (int i = 0; i < 5; i++) {
			wchar_t numBuf[4];
			sce_paf_swprintf(numBuf, 4, L"%d", (int)(s_ccOpacities[i].scale * 100.0f));
			const wchar_t *fmt = m_plugin->GetString(IDParam("", RCO_ID_MSG_VARIABLE_PERCENT));
			OptionItem opt;
			opt.label = vshFormatMessage(fmt, numBuf);
			m_listConfig.items.push_back(opt);
		}
		populateListElement(elementId, element, m_listConfig);
	} else if (sce_paf_strcmp(elementId, "window_color") == 0) {
		m_windowColor = (signed char)curVal;
	} else if (sce_paf_strcmp(elementId, "window_opacity") == 0) {
		m_windowOpacity = (signed char)curVal;
		m_listConfig.items.clear();
		m_listConfig.selectedValue = curVal;
		m_listConfig.minWidth = -1;
		for (int i = 0; i < 5; i++) {
			wchar_t numBuf[4];
			sce_paf_swprintf(numBuf, 4, L"%d", (int)(s_ccOpacities[i].scale * 100.0f));
			const wchar_t *fmt = m_plugin->GetString(IDParam("", RCO_ID_MSG_VARIABLE_PERCENT));
			OptionItem opt;
			opt.label = vshFormatMessage(fmt, numBuf);
			m_listConfig.items.push_back(opt);
		}
		populateListElement(elementId, element, m_listConfig);
	}
	return 0;
}

void ClosedCaptionHandler::updateColorChip(const char *elementId, ui::Widget *widget)
{
	int colorIdx;
	if (sce_paf_strcmp(elementId, "character_color") == 0)
		colorIdx = m_charColor;
	else if (sce_paf_strcmp(elementId, "character_edge_color") == 0)
		colorIdx = m_charEdgeColor;
	else if (sce_paf_strcmp(elementId, "character_bg_color") == 0)
		colorIdx = m_charBgColor;
	else if (sce_paf_strcmp(elementId, "window_color") == 0)
		colorIdx = m_windowColor;
	else
		return;

	if ((unsigned int)colorIdx > 8)
		return;

	ui::Widget *btn = widget;
	while (btn != NULL && !btn->IsInherit(ui::Button::TypeName()))
		btn = btn->m_parent;
	if (btn == NULL || !btn->IsInherit(ui::Button::TypeName()))
		return;

	ui::Text *valText = findChildAs<ui::Text>(btn, "menuitem_value");
	if (valText == NULL)
		return;

	ui::Plane *fill = findChildAs<ui::Plane>(btn, "color_fill");
	if (fill == NULL)
		fill = new ui::Plane(btn, NULL);
	fill->SetName(IDParam("color_fill"));
	fill->SetAnchor(2, fill->m_anchor_y, fill->m_anchor_z, NULL);
	fill->SetAlign(2, fill->m_align_y, fill->m_align_z, NULL);
	fill->SetPos(math::v4(-80.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	fill->SetSize(math::v4(56.0f, 56.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	{
		intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("color_fill"));
		fill->SetTexture(tex);
	}
	const CcColorEntry &c = s_ccColors[colorIdx];
	fill->SetColor(c.color, NULL, 0x10001, 0, 0.0f, NULL, NULL);

	ui::Plane *border = findChildAs<ui::Plane>(btn, "color_border");
	if (border == NULL)
		border = new ui::Plane(fill, NULL);
	border->SetName(IDParam("color_border"));
	border->SetSize(math::v4(56.0f, 56.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	{
		intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("color_border"));
		border->SetTexture(tex);
	}

	valText->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	fill->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	border->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
}

void ClosedCaptionHandler::setupEdgePreview(const char *elementId, ui::Widget *widget)
{
	char *edgePos = sce_paf_private_strtok(elementId, "_edge_");
	if (edgePos == NULL || sce_paf_private_strtok(elementId, "_edge_color") != NULL ||
	    widget == NULL || !widget->IsInherit(ui::Button::TypeName()))
		return;

	if (sce_paf_private_strtok(elementId, "_edge_default") != NULL) {
		ui::ListItem *li = ui::ListItem::GetListItem(widget);
		if (li != NULL) {
			li->GetListView();
			li->Hide(0xff, NULL, NULL, 0.0f);
			ScePafWidget_4588699E(li, NULL, 2, 0.0f, NULL);
		}
	} else {
		ui::Plane *fill = NULL;
		if (widget->FindChild(IDParam(string("edge_fill")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("edge_fill")), 0);
			if (w->IsInherit(ui::Plane::TypeName()))
				fill = (ui::Plane *)widget->FindChild(IDParam(string("edge_fill")), 0);
		}
		if (fill == NULL)
			fill = new ui::Plane(widget, NULL);
		fill->SetName(IDParam(string("edge_fill")));
		fill->SetAlign(1, fill->m_align_y, fill->m_align_z, NULL);
		fill->SetPos(math::v4(100.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		fill->SetSize(math::v4(56.0f, 56.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		{
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(string("color_fill")));
			fill->SetTexture(tex);
		}
		fill->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);

		ui::Plane *base = NULL;
		if (widget->FindChild(IDParam(string("edge_base")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("edge_base")), 0);
			if (w->IsInherit(ui::Plane::TypeName()))
				base = (ui::Plane *)widget->FindChild(IDParam(string("edge_base")), 0);
		}
		if (base == NULL)
			base = new ui::Plane(fill, NULL);
		base->SetName(IDParam(string("edge_base")));
		base->SetSize(math::v4(56.0f, 56.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		{
			char texName[32];
			sce_paf_snprintf(texName, sizeof(texName), "edge_%s", edgePos + sce_paf_strlen("_edge_"));
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(string(texName)));
			base->SetTexture(tex);
		}

		ui::Plane *border = NULL;
		if (widget->FindChild(IDParam(string("edge_border")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("edge_border")), 0);
			if (w->IsInherit(ui::Plane::TypeName()))
				border = (ui::Plane *)widget->FindChild(IDParam(string("edge_border")), 0);
		}
		if (border == NULL)
			border = new ui::Plane(base, NULL);
		border->SetName(IDParam(string("edge_border")));
		border->SetSize(math::v4(56.0f, 56.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		{
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(string("color_border")));
			border->SetTexture(tex);
		}
	}

	wstring curStr;
	widget->GetString(curStr);
	wstring padded(L"        ");
	padded.append(curStr.c_str(), curStr.size());
	widget->SetString(padded);
}

void ClosedCaptionHandler::setupColorPreview(const char *elementId, ui::Widget *widget)
{
	char *colorPos = sce_paf_private_strtok(elementId, "_color_");
	if (colorPos == NULL || widget == NULL || !widget->IsInherit(ui::Button::TypeName()))
		return;

	if (sce_paf_private_strtok(elementId, "_color_default") != NULL) {
		ui::ListItem *li = ui::ListItem::GetListItem(widget);
		if (li != NULL) {
			li->GetListView();
			li->Hide(0xff, NULL, NULL, 0.0f);
			ScePafWidget_4588699E(li, NULL, 2, 0.0f, NULL);
		}
	} else {
		ui::Plane *fill = NULL;
		if (widget->FindChild(IDParam(string("color_fill")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("color_fill")), 0);
			if (w->IsInherit(ui::Plane::TypeName()))
				fill = (ui::Plane *)widget->FindChild(IDParam(string("color_fill")), 0);
		}
		if (fill == NULL)
			fill = new ui::Plane(widget, NULL);
		fill->SetName(IDParam(string("color_fill")));
		fill->SetAlign(1, fill->m_align_y, fill->m_align_z, NULL);
		fill->SetPos(math::v4(100.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		fill->SetSize(math::v4(56.0f, 56.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		{
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(string("color_fill")));
			fill->SetTexture(tex);
		}

		ui::Plane *border = NULL;
		if (widget->FindChild(IDParam(string("color_border")), 0) != NULL) {
			ui::Widget *w = widget->FindChild(IDParam(string("color_border")), 0);
			if (w->IsInherit(ui::Plane::TypeName()))
				border = (ui::Plane *)widget->FindChild(IDParam(string("color_border")), 0);
		}
		if (border == NULL)
			border = new ui::Plane(fill, NULL);
		border->SetName(IDParam(string("color_border")));
		border->SetSize(math::v4(56.0f, 56.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		{
			intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam(string("color_border")));
			border->SetTexture(tex);
		}

		const char *name = colorPos + sce_paf_strlen("_color_");
		math::v4 col(-1.0f, -1.0f, -1.0f, -1.0f);
		for (int i = 0; i < 8; ++i) {
			if (sce_paf_strcmp(s_ccColors[i].suffix, name) == 0) {
				col = s_ccColors[i].color;
				break;
			}
		}
		if (col.extract(0) != -1.0f)
			fill->SetColor(col, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		fill->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		border->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	}

	wstring curStr;
	widget->GetString(curStr);
	wstring padded(L"        ");
	padded.append(curStr.c_str(), curStr.size());
	widget->SetString(padded);
}

void ClosedCaptionHandler::updateResetButtonState(const char *elementId, ui::Widget *widget)
{
	(void)elementId;
	ui::Widget *cur = widget;
	while (cur != NULL && !cur->IsInherit(ui::ListView::TypeName()))
		cur = cur->m_parent;
	if (cur == NULL)
		return;

	ui::Widget *resetItem = cur->FindChild(IDParam("reset_settings"), 0);
	if (resetItem == NULL)
		return;
	ui::Widget *btnWidget = resetItem->FindChild(IDParam("menuitem_button"), 0);
	if (btnWidget == NULL || !btnWidget->IsInherit(ui::Button::TypeName()))
		return;

	ui::Button *btn = (ui::Button *)btnWidget;
	bool isModified = (m_fontType != 0 || m_charSize != 1 || m_charColor != 0 ||
			   m_charEdge != 0 || m_charEdgeColor != 1 || m_charOpacity != 0 ||
			   m_charBgColor != 1 || m_charBgOpacity != 0 || m_windowColor != 0 ||
			   m_windowOpacity != 4);
	if (isModified) {
		btn->Enable(false);
		btn->SetMetaAlpha(1.0f, new Timer(0.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
		btn->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			      new Timer(0.0f, 0, 0, -1, NULL), 0x10001, 0, 0.0f, NULL, NULL);
	} else {
		btn->Disable(false);
		btn->SetMetaAlpha(0.5f, new Timer(0.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
		btn->SetColor(math::v4(0.5f, 0.5f, 0.5f, 1.0f),
			      new Timer(0.0f, 0, 0, -1, NULL), 0x10001, 0, 0.0f, NULL, NULL);
	}
}

void ClosedCaptionHandler::updateListItemLayout(const char *elementId, ui::Widget *widget)
{
	if (widget == NULL)
		return;
	ui::Text *title = findChildAs<ui::Text>(widget, "menuitem_title");
	if (title != NULL) {
		if (m_labelBaseX == 0.0f) {
			math::v4 pos = title->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			m_labelBaseX = pos.extract(0) + 32.0f;
		}
		math::v4 pos = title->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(m_labelBaseX);
		title->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}

	if (sce_paf_strcmp(elementId, "reset_settings") == 0) {
		ui::Plane *tri = findChildAs<ui::Plane>(widget, "menuitem_triangle");
		if (tri != NULL)
			tri->Hide(0xff, NULL, NULL, 0.0f);
	}
}

SceInt32 ClosedCaptionHandler::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "cc_content_specified") == 0) {
		int enabled = 0;
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->getInt("/CONFIG/ACCESSIBILITY/CC/enable_cc", &enabled);
		if (enabled != 0)
			UIManager::enableElement(elementId);
		else
			UIManager::disableElement(elementId);
	}

	if ((sce_paf_strcmp(elementId, "cc_enable") == 0 ||
	     sce_paf_strcmp(elementId, "cc_content_specified") == 0) &&
	    !s_ccTitleResized) {
		if (widget->FindChild(IDParam(string("menuitem_title")), 0) != NULL) {
			if (widget->FindChild(IDParam(string("menuitem_title")), 0)->IsInherit(ui::Text::TypeName())) {
				ui::Text *title = (ui::Text *)widget->FindChild(IDParam(string("menuitem_title")), 0);
				if (title != NULL) {
					math::v4 sz = *title->GetSize(0);
					sz.set_x(sz.extract(0) + 60.0f);
					title->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
					s_ccTitleResized = true;
				}
			}
		}
	}

	updateListItemLayout(elementId, widget);
	updateResetButtonState(elementId, widget);
	updateColorChip(elementId, widget);
	setupColorPreview(elementId, widget);
	setupEdgePreview(elementId, widget);
	return 0;
}

SceInt32 ClosedCaptionHandler::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "character_font") == 0) {
		m_fontType = (unsigned char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharFont(widget);
	} else if (sce_paf_strcmp(elementId, "character_size") == 0) {
		m_charSize = (unsigned char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharSize(widget);
	} else if (sce_paf_strcmp(elementId, "character_color") == 0) {
		m_charColor = (signed char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharColor(widget);
	} else if (sce_paf_strcmp(elementId, "character_edge") == 0) {
		m_charEdge = (unsigned char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharEdge(widget);
	} else if (sce_paf_strcmp(elementId, "character_edge_color") == 0) {
		m_charEdgeColor = (signed char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharEdgeColor(widget);
	} else if (sce_paf_strcmp(elementId, "character_opacity") == 0) {
		m_charOpacity = (unsigned char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharOpacity(widget);
	} else if (sce_paf_strcmp(elementId, "character_bg_color") == 0) {
		m_charBgColor = (signed char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharBgColor(widget);
	} else if (sce_paf_strcmp(elementId, "character_bg_opacity") == 0) {
		m_charBgOpacity = (unsigned char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateCharBgOpacity(widget);
	} else if (sce_paf_strcmp(elementId, "window_color") == 0) {
		m_windowColor = (signed char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateWindowColor(widget);
	} else if (sce_paf_strcmp(elementId, "window_opacity") == 0) {
		m_windowOpacity = (unsigned char)common::FromString<int>(newValue, sce_paf_strlen(newValue));
		updateWindowOpacity(widget);
	} else if (sce_paf_strcmp(elementId, "reset_settings") == 0) {
		m_fontType = 0;
		m_charSize = 1;
		m_charColor = 0;
		m_charEdge = 0;
		m_charEdgeColor = 1;
		m_charOpacity = 0;
		m_charBgColor = 1;
		m_charBgOpacity = 0;
		m_windowColor = 0;
		m_windowOpacity = 4;
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/font_type", 0);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/char_size", 1);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/char_color", 0);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/char_edge", 0);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/char_edge_color", 1);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/char_opacity", 0);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/char_bg_color", 1);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/char_bg_opacity", 0);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/window_color", 0);
		resetCcRegKey("/CONFIG/ACCESSIBILITY/CC/window_opacity", 4);
		updateCharFont(widget);
		updateCharSize(widget);
		updateCharColor(widget);
		updateCharEdge(widget);
		updateCharEdgeColor(widget);
		updateCharOpacity(widget);
		updateCharBgColor(widget);
		updateCharBgOpacity(widget);
		updateWindowColor(widget);
		updateWindowOpacity(widget);
		UIManager::reloadPage(false, NULL);
	}

	updateResetButtonState(elementId, widget);
	updateColorChip(elementId, widget);
	return 0;
}

SceInt32 ClosedCaptionHandler::onPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (sce_paf_strcmp(elementId, "cc_enable") == 0) {
		UIManager::reloadElement("cc_content_specified", false);
		UIManager::reloadElement("advanced_settings", false);
	}
	if (sce_paf_strcmp(elementId, "cc_content_specified") == 0)
		UIManager::reloadElement("advanced_settings", false);
	return 0;
}

void ClosedCaptionHandler::onCustomEvent(SceInt32 event)
{
	(void)event;
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	if (sce_paf_strcmp(pageId, "closed_caption") == 0) {
		UIManager::reloadElement("cc_enable", false);
		UIManager::reloadElement("cc_content_specified", false);
		UIManager::reloadElement("advanced_settings", false);
	} else if (sce_paf_strcmp(pageId, "cc_advanced_settings") == 0) {
		int val = 0;
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->getInt("/CONFIG/ACCESSIBILITY/CC/enable_cc", &val);
		if (val == 0) {
			UIManager::backToPage(NULL, false);
			return;
		}
		accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->getInt("/CONFIG/ACCESSIBILITY/CC/content_specific", &val);
		if (val == 1)
			UIManager::backToPage(NULL, false);
		else
			UIManager::reloadPage(false, NULL);
	}
}
