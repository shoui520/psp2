/*
 * content_manager_shell_ui.cpp: Shell scenes (bg/top/body/footer), notice banner,
 * text layout sizing, and app icon loader for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100f7d6..0x810114a8, 0x81012bc0..0x8101301a).
 */
#include "content_manager_shell_ui.h"
#include "content_manager_ui.h"

#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_layout.h>
#include <widget/core/focus.h>
#include <widget/w_scroll_view_base.h>
#include <timer/timer.h>
#include <std/string.h>

paf::ui::Scene *g_cmBgScene = NULL;
paf::ui::Scene *g_cmBodyScene = NULL;
int g_cmBaseDrawPriority = 0;
bool g_cmIsKorea = false;
const void *g_cmPageEventTable = NULL;
paf::ui::HandlerCB g_cmOnPageCreatedCB = NULL;

static void *s_onShellReady = NULL;

/* 0x81012bc0 */
static void cmFitLineCountAlignCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(w->GetDrawObj(0));
	if (textObj == NULL)
		return;
	uint32_t lineCount = 0;
	int32_t alignY = 0;
	textObj->GetLineCount(lineCount);
	textObj->GetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignY, alignY);
	if (lineCount < 2) {
		if (alignY != 1) {
			textObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignY, 1);
			paf::wstring str;
			if (w->GetString(str, 0) == 0) {
				paf::wstring empty(L"");
				w->SetString(empty);
				w->SetString(str);
			}
			return;
		}
	} else if (alignY != 0) {
		textObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignY, 0);
		paf::wstring str;
		if (w->GetString(str, 0) == 0) {
			paf::wstring empty(L"");
			w->SetString(empty);
			w->SetString(str);
		}
		return;
	}
	paf::Timer *t = new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
	w->Show(0xFF, t, NULL, 0.0f);
	w->DeleteEventCallback(0x100004, NULL, NULL);
}

/* 0x81012d62 */
static void cmPositionFooterNoticeCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::Widget *noticeText = static_cast<paf::ui::Widget *>(self);
	paf::ui::Widget *noticeIcon = g_cmBodyScene->FindChild(paf::IDParam(0x809B8743u), 0);
	paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(noticeText->GetDrawObj(0));
	if (textObj != NULL && noticeIcon != NULL) {
		uint32_t lineCount = 0;
		textObj->GetLineCount(lineCount);
		float iconOffset = 180.0f;
		int32_t alignX = 1;
		if (lineCount > 2) {
			iconOffset = 132.0f;
			alignX = 0;
		}
		float iconY = 240.0f - iconOffset;
		noticeIcon->SetPos(paf::math::v4(0.0f, iconY, 0.0f, 0.0f), NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		noticeText->SetPos(paf::math::v4(0.0f, iconY - 68.0f, 0.0f, 0.0f), NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		noticeText->SetAlign(noticeText->m_align_x, 6, noticeText->m_align_z, NULL);
		textObj->SetLayoutAttribute(paf::graph::TextLayoutAttribute_AlignX, alignX);
		paf::Timer *textTimer = new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
		noticeText->Show(0xFF, textTimer, NULL, 0.0f);
		paf::Timer *iconTimer = new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
		noticeIcon->Show(0xFF, iconTimer, NULL, 0.0f);
	}
	noticeText->DeleteEventCallback(0x100004, NULL, NULL);
}

/* 0x8100f7d6 */
void cmInitUiEventHandlers(paf::Plugin *plugin, const void *eventTable, bool isKorea)
{
	g_cmIsKorea = isKorea;
	g_cmPlugin = plugin;
	g_cmPlugin->SetInitEventHandler(g_cmPageInitEventHandlers);
	g_cmPageEventTable = eventTable;
}

/* 0x8100f806 */
void cmOpenShellScenes(void *onReady)
{
	s_onShellReady = onReady;
	g_cmBaseDrawPriority = g_cmPlugin->m_draw_priority;
	paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);

	{
		paf::Plugin::PageOpenParam param;
		param.overwrite_draw_priority = g_cmBaseDrawPriority + 3;
		paf::ui::Scene *bg = g_cmPlugin->PageOpen(paf::IDParam(0x9573096Eu), param);
		if (bg == NULL)
			return;
		bg->SetColor(white, NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		bg->SetPos(zero, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		bg->SetMetaAlpha(0.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		paf::Timer *t = new paf::Timer(1000.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL);
		bg->SetMetaAlpha(1.0f, t, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		g_cmBgScene = bg;
	}
	{
		paf::Plugin::PageOpenParam param;
		param.overwrite_draw_priority = g_cmBaseDrawPriority + 1;
		paf::ui::Scene *top = g_cmPlugin->PageOpen(paf::IDParam(0x5E9535B3u), param);
		if (top == NULL)
			return;
		top->SetColor(white, NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		top->SetPos(zero, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		g_cmHeaderScene = top;
	}
	{
		paf::Plugin::PageOpenParam param;
		param.overwrite_draw_priority = g_cmBaseDrawPriority;
		paf::ui::Scene *body = g_cmPlugin->PageOpen(paf::IDParam(0x6562D2C6u), param);
		if (body == NULL)
			return;
		body->SetColor(white, NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		body->SetPos(zero, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		g_cmBodyScene = body;
	}

	g_cmSurfNPXS10009.clear();
	g_cmSurfNPXS10004.clear();
	g_cmSurfNPXS10010.clear();
	cmReleaseFooterFocus();
}

/* 0x8100fc34 */
void cmCloseAllPages(void)
{
	g_cmPlugin->PageCloseAll();
}

/* 0x8100fc46 */
paf::ui::Widget *cmOpenFooter(paf::ui::Widget *root, float delay)
{
	g_cmFooterScene = static_cast<paf::ui::Scene *>(root);
	paf::ui::Widget *plane = NULL;
	if (root != NULL) {
		paf::Plugin::TemplateOpenParam opt;
		g_cmPlugin->TemplateOpen(root, paf::IDParam(0x2A38FA29u), opt);
		plane = root->FindChild(paf::IDParam(0x2F0A7E63u), 0);
		paf::ui::Widget *btn1 = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
		if (btn1 != NULL)
			cmHideFooterButton(btn1);
		paf::ui::Widget *btn2 = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
		if (btn2 != NULL) {
			ScePafWidget_21125870(btn2, 32);
			cmHideFooterButton(btn2);
		}
		paf::ui::Widget *btn3 = cmGetFooterButton(CM_FOOTER_BUTTON_THIRD);
		if (btn3 != NULL)
			cmHideFooterButton(btn3);
		if (plane != NULL)
			ScePafCommon_6CF3A3C8(delay, plane, (paf::common::transition::Type)8, true, false);
	}
	return plane;
}

/* 0x8100fdac */
void cmCloseFooter(float delay)
{
	if (g_cmFooterScene == NULL)
		return;
	paf::ui::Widget *btn2 = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	if (btn2 != NULL && btn2->m_bound_keycode)
		ScePafWidget_164BFFA5(btn2, btn2->m_keycode);
	paf::ui::Widget *plane = g_cmFooterScene->FindChild(paf::IDParam(0x2F0A7E63u), 0);
	if (plane != NULL)
		ScePafCommon_B48C9BDC(delay, plane, (paf::common::transition::Type)8, true, false);
	g_cmFooterScene = NULL;
}

/* 0x8100fe92 */
void cmUpdateFooterFocusLinks(bool hasThirdButton)
{
	paf::ui::Widget *btn2 = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	paf::ui::Widget *btn3 = cmGetFooterButton(CM_FOOTER_BUTTON_THIRD);
	paf::ui::Widget *btn1 = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	if (hasThirdButton) {
		btn2->SetFocusDirectionWidget(3, btn3);
		btn3->SetFocusDirectionWidget(2, btn2);
		btn3->SetFocusDirectionWidget(3, btn1);
		btn1->SetFocusDirectionWidget(2, btn3);
	} else {
		btn2->SetFocusDirectionWidget(3, btn1);
		btn1->SetFocusDirectionWidget(2, btn2);
	}
}

/* 0x8100ff0c */
void cmResizeSelectAllButton(void)
{
	paf::ui::Widget *btn3 = cmGetFooterButton(CM_FOOTER_BUTTON_THIRD);
	if (btn3 == NULL)
		return;
	float fontSize = 28.0f;
	int32_t bold = 0;
	paf::graph::DrawObj *drawObj = btn3->GetDrawObj(1);
	if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
		paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(btn3->GetDrawObj(1));
		if (textObj != NULL) {
			textObj->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, fontSize);
			textObj->GetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, bold);
		}
	}
	float clearW = 0.0f;
	float selectW = 0.0f;
	paf::math::v4 size = *btn3->GetSize(0);
	paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
	if (layout != NULL) {
		layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, fontSize);
		layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, 0, bold);
		paf::math::v2 bounds;
		const wchar_t *clearStr = g_cmPlugin->GetString(paf::IDParam(0x47611287u));
		paf::wstring wsClear;
		wsClear.assign(clearStr, clearStr != NULL ? sce_paf_wcslen(clearStr) : 0);
		layout->SetString(wsClear);
		layout->Update(NULL, NULL, NULL);
		layout->GetBounds(bounds);
		clearW = bounds.extract_x();

		const wchar_t *selectStr = g_cmPlugin->GetString(paf::IDParam(0x969EBB29u));
		paf::wstring wsSelect;
		wsSelect.assign(selectStr, selectStr != NULL ? sce_paf_wcslen(selectStr) : 0);
		layout->SetString(wsSelect);
		layout->Update(NULL, NULL, NULL);
		layout->GetBounds(bounds);
		selectW = bounds.extract_x();
		delete layout;
	}
	float maxW = (clearW < selectW) ? selectW : clearW;
	maxW += 40.0f;
	if (maxW > size.extract_x()) {
		size.set_x(maxW);
		btn3->SetSize(size, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8101020c */
void cmResizeOkCancelButtons(void)
{
	paf::ui::Widget *btn1 = cmGetFooterButton(CM_FOOTER_BUTTON_OK);
	paf::ui::Widget *btn2 = cmGetFooterButton(CM_FOOTER_BUTTON_CANCEL);
	if (btn1 == NULL || btn2 == NULL)
		return;
	float fontSize = 28.0f;
	int32_t bold = 0;
	paf::graph::DrawObj *drawObj = btn1->GetDrawObj(1);
	if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
		paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(btn1->GetDrawObj(1));
		if (textObj != NULL) {
			textObj->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, fontSize);
			textObj->GetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, bold);
		}
	}
	float okWidth = 0.0f;
	float cancelWidth = 0.0f;
	paf::math::v4 size = *btn1->GetSize(0);
	paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
	if (layout != NULL) {
		layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, fontSize);
		layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, 0, bold);
		paf::wstring str;
		paf::math::v2 bounds;
		btn1->GetString(str);
		layout->SetString(str);
		layout->Update(NULL, NULL, NULL);
		layout->GetBounds(bounds);
		okWidth = bounds.extract_x();
		btn2->GetString(str);
		layout->SetString(str);
		layout->Update(NULL, NULL, NULL);
		layout->GetBounds(bounds);
		cancelWidth = bounds.extract_x();
		delete layout;
	}
	float maxW = (cancelWidth < okWidth) ? okWidth : cancelWidth;
	maxW += 40.0f;
	if (maxW > 205.0f) {
		size.set_x(maxW);
		btn1->SetSize(size, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		btn2->SetSize(size, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8101042a */
void cmSetTextAndFitHeight(paf::ui::Text *text, const paf::wstring &str)
{
	text->Hide(0xFF, NULL, NULL, 0.0f);
	text->SetString(str);
	text->AddEventListener(0x100004, new paf::ui::EventCBListener(cmFitLineCountAlignCB, NULL), true);
}

/* 0x810104c2 */
void cmShowFooterNotice(const paf::wstring &msg)
{
	paf::ui::Widget *icon = g_cmBodyScene->FindChild(paf::IDParam(0x809B8743u), 0);
	paf::ui::Widget *text = g_cmBodyScene->FindChild(paf::IDParam(0x4374B752u), 0);
	if (text == NULL || icon == NULL)
		return;
	text->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, paf::ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	icon->Hide(0xFF, NULL, NULL, 0.0f);
	text->Hide(0xFF, NULL, NULL, 0.0f);
	text->AddEventListener(0x100004, new paf::ui::EventCBListener(cmPositionFooterNoticeCB, NULL), true);
	text->SetString(msg);
}

/* 0x8101069e */
void cmHideFooterNotice(void)
{
	if (g_cmBodyScene == NULL)
		return;
	paf::ui::Widget *icon = g_cmBodyScene->FindChild(paf::IDParam(0x809B8743u), 0);
	if (icon != NULL)
		icon->Hide(0xFF, NULL, NULL, 0.0f);
	paf::ui::Widget *text = g_cmBodyScene->FindChild(paf::IDParam(0x4374B752u), 0);
	if (text != NULL)
		text->Hide(0xFF, NULL, NULL, 0.0f);
}

/* 0x81010822 */
void cmMeasureWrappedTextHeight(paf::Plugin *plugin, paf::ui::Widget *root,
				uint32_t widgetHash, uint32_t msgHash, float *outHeight)
{
	if (plugin == NULL || root == NULL)
		return;
	paf::ui::Widget *child = root->FindChild(paf::IDParam(widgetHash), 0);
	paf::ui::Text *text = NULL;
	if (child != NULL && child->IsInherit(paf::ui::Text::TypeName()))
		text = static_cast<paf::ui::Text *>(child);
	if (text == NULL)
		return;
	bool bold = false;
	float fontSize = 0.0f;
	float linePitch = 0.0f;
	text->GetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, bold);
	text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, fontSize);
	text->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, linePitch);
	paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, NULL);
	if (layout == NULL)
		return;
	layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, 0, fontSize);
	layout->SetStyleAttribute(paf::graph::TextStyleAttribute_Bold, 0, 0, bold);
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, linePitch);
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Size, paf::math::v2(780.0f, 0.0f));
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_Ellipsis, false);
	layout->SetLayoutAttribute(paf::graph::TextLayoutAttribute_WordWrap, true);
	const wchar_t *str = plugin->GetString(paf::IDParam(msgHash));
	paf::wstring ws;
	ws.assign(str, str != NULL ? sce_paf_wcslen(str) : 0);
	layout->SetString(ws);
	layout->Update(NULL, NULL, NULL);
	paf::math::v2 bounds;
	layout->GetBounds(bounds);
	if (outHeight != NULL)
		*outHeight = bounds.extract_y();
	delete layout;
}

/* 0x81011300 */
void cmLinkBackButtonToButtonBox(void)
{
	paf::ui::Widget *backBtn = g_cmHeaderScene->FindChild(paf::IDParam(0xA97AFCDAu), 0);
	paf::ui::Widget *btnBox = g_cmCurrentPage->FindChild(paf::IDParam(0xAA64FEBFu), 0);
	if (backBtn == NULL || btnBox == NULL)
		return;
	paf::ui::Widget *focused = paf::ui::GetRootFocus(btnBox);
	if (focused != NULL)
		backBtn->SetFocusDirectionWidget(3, focused);
}

/* 0x8101141e */
void cmAdjustSingleLineTextFontSizeCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	if (w == NULL)
		return;
	w->DeleteEventCallback(0x100004, NULL, NULL);
	float fontSize = (w->GetSize(0)->extract_x() > 760.0f) ? 22.0f : 28.0f;
	scePafWidgetSetFontSize(w, fontSize, paf::graph::TextStyleAttribute_Point, 0, 0);
	w->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x810111b0 */
static void cmApplySavedScrollFocusCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::Widget *scroll = static_cast<paf::ui::Widget *>(self);
	if (scroll == NULL)
		return;
	if (g_cmHasSavedScrollY) {
		paf::math::v2 pos(0.0f, g_cmSavedScrollY);
		static_cast<paf::ui::ScrollViewBase *>(scroll)->SetViewFocus(pos, NULL, true, false);
	} else {
		float viewH = static_cast<paf::ui::ScrollViewBase *>(scroll)->m_view_box_size.extract_y();
		float diff = viewH - scroll->GetSize(0)->extract_y();
		if (diff > 0.0f) {
			paf::math::v2 pos(0.0f, diff * 0.5f);
			static_cast<paf::ui::ScrollViewBase *>(scroll)->SetViewFocus(pos, NULL, true, false);
		}
	}
	scroll->Show(0xFF, NULL, NULL, 0.0f);
}

/* 0x810112a2 */
void cmRestoreScrollFocusCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	w->SetTimerListener(0x1000000, 0.0f, new paf::ui::EventCBListener(cmApplySavedScrollFocusCB, NULL));
	w->DeleteEventCallback(0x100008, NULL, NULL);
}
