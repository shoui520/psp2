/*
 * SceCompatDialogPlugin: PSP emulator settings menu, touch screen button
 * assignment, right-stick/color-space popups, hint info dialog, and QA
 * tools (0x8101EB94..0x81026062).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr_driver.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <std/stdio.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <common/property_list.h>
#include <common/string_util.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <math/math.h>
#include <plugin.h>
#include <system/system.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_corner_button.h>
#include <widget/w_image_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "popup_list_view.h"
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "compat_page_stack.h"
#include "compat_offscreen.h"
#include "psp_menu.h"

extern "C" {
SceInt32 vshSblQafMgrIsAllowPSPEmuShowQAInfo(void);
SceInt32 vshSblQafMgrIsAllowPSPEmuDeleteParameter(void);
}

using namespace paf;

/* Static IDParam tables matching TU 3's __sti (0x81025B7E) */
static const IDParam kPspTouchButtonLabelIds[11] = {
	IDParam(0xE605C570u),
	IDParam(0x4B17F812u),
	IDParam(0xAD402B43u),
	IDParam(0x147AEFFBu),
	IDParam(0xF48E0C1Eu),
	IDParam(0x07F40832u),
	IDParam(0xDAE47455u),
	IDParam(0x1D92234Au),
	IDParam(0x1DB888B8u),
	IDParam(0xF67ACA92u),
	IDParam(0x74FB776Du),
};

static const IDParam kPspColorSpaceLabelIds[2] = {
	IDParam(0xD0EF1F82u),
	IDParam(0x70F4DD92u),
};

static const IDParam kPspRightStickLabelIds[8] = {
	IDParam(0xBA388CB1u),
	IDParam(0x46C3B34Cu),
	IDParam(0x94E12371u),
	IDParam(0x13C6DBDAu),
	IDParam(0x035E6E92u),
	IDParam(0xAE839285u),
	IDParam(0x6B46F095u),
	IDParam(0x63E6BB15u),
};

static const SceInt32 kPspMenuItemIds[8] = {
	0, 1, 2, 3, 4, 5, 6, 7
};

struct PspTouchZoneDesc {
	string buttonName;
	string textName;
	SceInt32 zoneId;
};

static const PspTouchZoneDesc kPspTouchZones[4] = {
	{ string("touch_select_left_up_button"),    string("touch_select_left_up_text"),    0 },
	{ string("touch_select_right_up_button"),   string("touch_select_right_up_text"),   1 },
	{ string("touch_select_left_down_button"),  string("touch_select_left_down_text"),  2 },
	{ string("touch_select_right_down_button"), string("touch_select_right_down_text"), 3 },
};

struct PspTouchAssignDesc {
	string buttonName;
	string textureName;
	IDParam labelId;
	SceInt32 assignId;
	float checkX;
	float checkY;
	SceInt32 focusType;
};

static const PspTouchAssignDesc kPspTouchAssigns[11] = {
	{ string("touch_select_menu_not_assign_button"), string(""),                 IDParam(0xA9F8D581u), 0,  -180.0f, -165.0f, 0 },
	{ string("touch_select_menu_select_button"),     string("tex_btn_select"),   IDParam(0x74FB776Du), 10, -203.0f,  -99.0f, 2 },
	{ string("touch_select_menu_start_button"),      string("tex_btn_start"),    IDParam(0xF67ACA92u), 9,    -1.0f, -101.0f, 3 },
	{ string("touch_select_menu_up_button"),         string("tex_btn_up"),       IDParam(0x4B17F812u), 1,  -248.0f,  102.0f, 4 },
	{ string("touch_select_menu_down_button"),       string("tex_btn_down"),     IDParam(0xAD402B43u), 2,  -246.0f,  -32.0f, 5 },
	{ string("touch_select_menu_left_button"),       string("tex_btn_left"),     IDParam(0x147AEFFBu), 3,  -319.0f,   36.0f, 6 },
	{ string("touch_select_menu_right_button"),      string("tex_btn_right"),    IDParam(0xF48E0C1Eu), 4,  -177.0f,   36.0f, 7 },
	{ string("touch_select_menu_triangle_button"),   string("tex_btn_triangle"), IDParam(0x07F40832u), 5,    79.0f,  102.0f, 1 },
	{ string("touch_select_menu_cross_button"),      string("tex_btn_cross"),    IDParam(0x1D92234Au), 7,    79.0f,  -30.0f, 1 },
	{ string("touch_select_menu_square_button"),     string("tex_btn_square"),   IDParam(0x1DB888B8u), 8,     7.0f,   36.0f, 1 },
	{ string("touch_select_menu_circle_button"),     string("tex_btn_circle"),   IDParam(0xDAE47455u), 6,   150.0f,   36.0f, 1 },
};

static const char kPspParamFilePath[] = "ur0:emu_list/title_specific.bin";

static inline float GetRightStickFontSize(SceInt32 index)
{
	switch (index) {
	case 0:  return 66.0f;
	case 1:  return 42.0f;
	case 2:  return 52.0f;
	case 3:  return 22.0f;
	case 4:  return 22.0f;
	case 5:  return 54.0f;
	case 6:  return 26.0f;
	case 7:  return 28.0f;
	default: return 66.0f;
	}
}

static inline float GetTouchAssignFontSize(SceInt32 assignId)
{
	switch (assignId) {
	case 1:
	case 2:
	case 3:
	case 4:
		return 52.0f;
	case 5:
	case 6:
	case 7:
	case 8:
		return 60.0f;
	case 9:
	case 10:
		return 38.0f;
	default:
		return 60.0f;
	}
}

static inline void SetTextFromUtf8(ui::Text *text, const char *utf8)
{
	string src(utf8 != NULL ? utf8 : "");
	wstring dst;
	common::Utf8ToUtf16(src, &dst, 0);
	text->SetString(dst, 0);
}

static inline void SetTextFromId(ui::Text *text, const IDParam &id)
{
	const wchar_t *s = CompatGetPluginString(id);
	wstring dst(s != NULL ? s : L"", s != NULL ? sce_paf_wcslen(s) : 0);
	text->SetString(dst, 0);
}

/* 0x8105BF80 / 0x81049A50 */
class PspDeleteParamDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~PspDeleteParamDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 buttonId)
	{
		if (buttonId == 4)
			sceIoRemove(kPspParamFilePath);
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* 0x8105BECC / 0x81048EB8 */
class PspHintInfoDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~PspHintInfoDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 buttonId)
	{
		(void)buttonId;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

static void PspMenuOnTopItemDecide(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userData);
static void PspMenuOnCameraCheckBox(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userData);
static void PspMenuOnPspOptionCheckBox(int32_t eventId, ui::Handler *handler,
				       ui::Event *event, void *userData);
static void PspMenuOnRightStickSelected(int32_t selectedIndex, void *userData);
static void PspMenuOnColorSpaceSelected(int32_t selectedIndex, void *userData);
static void PspMenuOnColorSpaceBindItem(ui::Widget *item, int32_t index, void *userData);
static void PspMenuOnTouchScreenBack(int32_t eventId, ui::Handler *handler,
				     ui::Event *event, void *userData);
static void PspMenuOnTouchZoneClick(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userData);
static void PspMenuOnAssignButtonClick(int32_t eventId, ui::Handler *handler,
				       ui::Event *event, void *userData);
static void PspMenuOnTouchAssignPopupClosed(int32_t selectedIndex, void *userData);
static void PspMenuOnTouchAssignCloseTimer(int32_t eventId, ui::Handler *handler,
					   ui::Event *event, void *userData);
static void PspMenuOnHintIconClick(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userData);

/* 0x8101EB94 */
SceInt32 PspMenuInitQaInfo(CompatMenuRoot *root)
{
	const CompatDialogParam *param = root->m_param;
	if (param != NULL) {
		g_compatQaInfo = param->qaInfo;
	}
	return 0;
}

/* 0x8101EBCE */
void PspMenuShowHidePrevListView(CompatMenuRoot *root, SceInt32 hide)
{
	if (root->m_pageStack == NULL)
		return;
	PageHistoryEntry *entry = root->m_pageStack->GetFromTop(0);
	if (entry == NULL || entry->prevListView == NULL)
		return;

	Timer *timer = new Timer(400.0f, 0, 0, -1, NULL);
	if (hide != 0)
		entry->prevListView->Hide(2, timer, NULL, 0.0f);
	else
		entry->prevListView->Show(2, timer, NULL, 0.0f);
}

/* 0x8101ED46 */
void PspMenuShowDeleteParamDialog(SceInt32 status)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;

	if (status >= 0) {
		string s("Sure?");
		common::Utf8ToUtf16(s, &param.text, 0);
		param.layout = SceCommonGuiDialog_6CD802FC;
	} else {
		if (status == static_cast<SceInt32>(0x80010002u)) {
			string s("Not found.");
			common::Utf8ToUtf16(s, &param.text, 0);
		} else {
			wchar_t codeBuf[32];
			sce_paf_swprintf(codeBuf, 32, L" (0x%08x)", status);
			string errUtf8("Error.");
			wstring errWide;
			common::Utf8ToUtf16(errUtf8, &errWide, 0);
			wstring codeWide(codeBuf, sce_paf_wcslen(codeBuf));
			string codeUtf8;
			common::Utf16ToUtf8(codeWide, &codeUtf8);
			wstring codeRoundtrip;
			common::Utf8ToUtf16(codeUtf8, &codeRoundtrip, 0);
			param.text = errWide + codeRoundtrip;
		}
		param.layout = SceCommonGuiDialog_AF75CA6D;
	}

	param.handler = new PspDeleteParamDialogHandler();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8101F0CA */
__attribute__((noinline)) SceInt32 PspMenuGetTouchAssign(SceInt32 zone)
{
	switch (zone) {
	case 0: return g_compatSettings.touchTopLeft;
	case 1: return g_compatSettings.touchTopRight;
	case 2: return g_compatSettings.touchBottomLeft;
	case 3: return g_compatSettings.touchBottomRight;
	default: return 0;
	}
}

/* 0x81022ED2 */
SceInt32 PspMenuSetTouchAssign(SceInt32 zone, SceUInt32 assignId)
{
	if (assignId <= 10) {
		switch (zone) {
		case 0: g_compatSettings.touchTopLeft     = static_cast<SceUInt8>(assignId); break;
		case 1: g_compatSettings.touchTopRight    = static_cast<SceUInt8>(assignId); break;
		case 2: g_compatSettings.touchBottomLeft  = static_cast<SceUInt8>(assignId); break;
		case 3: g_compatSettings.touchBottomRight = static_cast<SceUInt8>(assignId); break;
		default: break;
		}
	}
	return 0;
}

/* 0x8101F110 */
void PspMenuOpenTouchScreenPage(CompatMenuRoot *root, const string &pageId)
{
	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.overwrite_draw_priority = 1;
	ui::Scene *scene = g_compatPlugin->PageOpen(IDParam(pageId), openParam);
	if (scene == NULL || root->m_pageStack == NULL)
		return;

	PageHistoryEntry *prevEntry = root->m_pageStack->GetFromTop(0);
	if (prevEntry == NULL)
		return;

	PageHistoryEntry *newEntry = new PageHistoryEntry(scene, pageId.c_str());
	if (newEntry != NULL && root->m_pageStack->m_entries != NULL)
		root->m_pageStack->m_entries->push_back(newEntry);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_header_template"), tplParam);

	ui::Widget *hdr = scene->FindChild(IDParam("plane_top_menu_header"), 0);
	if (newEntry != NULL) {
		if (hdr != NULL && hdr->IsInherit(ui::Plane::TypeName()))
			newEntry->headerPlane = hdr;
		else
			newEntry->headerPlane = NULL;
	}

	ui::Widget *titleW = scene->FindChild(IDParam("text_top_menu_title"), 0);
	if (titleW != NULL && titleW->IsInherit(ui::Text::TypeName()))
		SetTextFromId(static_cast<ui::Text *>(titleW), IDParam(0xD0ADBD4Fu));

	ui::Widget *closeW = scene->FindChild(IDParam("button_close_psp_menu"), 0);
	if (closeW != NULL && closeW->IsInherit(ui::Button::TypeName())) {
		closeW->Hide(0xff, NULL, NULL, 0.0f);
		closeW->m_hit_detect_b_mode = 3;
		closeW->m_hit_detect_mode = 3;
	}

	Plugin::TemplateOpenParam footerTpl;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_footer_template"), footerTpl);

	Plugin::TemplateOpenParam touchTpl;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_touch_screen_menu_template"), touchTpl);

	for (SceInt32 i = 0; i < 4; ++i) {
		ui::Widget *btnW = scene->FindChild(IDParam(kPspTouchZones[i].buttonName), 0);
		if (btnW == NULL || !btnW->IsInherit(ui::Button::TypeName()))
			continue;

		ui::Button *btn = static_cast<ui::Button *>(btnW);
		btn->SetName(kPspTouchZones[i].buttonName.c_str());
		btn->SetGlowObj(68);

		intrusive_ptr<graph::Surface> normTex =
			g_compatPlugin->GetTexture(IDParam(0xDB34BD23u));
		btn->SetTexture(normTex, 0, 0);

		intrusive_ptr<graph::Surface> glowTex =
			g_compatPlugin->GetTexture(IDParam(0x907992DAu));
		btn->SetTexture(glowTex, 68, 0);

		ui::FocusShape shape;
		shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_TouchArea"));
		math::v4 btnSize = *btn->GetSize(0);
		shape.m_size = math::v2(btnSize.extract_x(), btnSize.extract_y());
		ScePafWidget_13B246E0(btn, &shape);

		static const float kPi = 3.141592741f;
		ui::Widget *txtW = scene->FindChild(IDParam(kPspTouchZones[i].textName), 0);
		ui::Text *txt = (txtW != NULL && txtW->IsInherit(ui::Text::TypeName()))
			? static_cast<ui::Text *>(txtW) : NULL;

		switch (i) {
		case 1: {
			math::v4 pos(-btn->GetSize(0)->extract_x(), 0.0f, 0.0f, 0.0f);
			btn->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			math::v4 rot(0.0f, kPi, 0.0f, 0.0f);
			btn->SetRot(rot, 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			if (txt != NULL)
				txt->SetRot(rot, 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			break;
		}
		case 2: {
			math::v4 pos(0.0f, btn->GetSize(0)->extract_y(), 0.0f, 0.0f);
			btn->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			math::v4 rot(kPi, 0.0f, 0.0f, 0.0f);
			btn->SetRot(rot, 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			if (txt != NULL)
				txt->SetRot(rot, 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			break;
		}
		case 3: {
			math::v4 sz = *btn->GetSize(0);
			math::v4 pos(-sz.extract_y(), sz.extract_y(), 0.0f, 0.0f);
			btn->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			math::v4 rot(kPi, kPi, 0.0f, 0.0f);
			btn->SetRot(rot, 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			if (txt != NULL)
				txt->SetRot(rot, 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			break;
		}
		default:
			break;
		}

		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(PspMenuOnTouchZoneClick, newEntry), 1);

		if (txt != NULL) {
			SceInt32 assign = PspMenuGetTouchAssign(kPspTouchZones[i].zoneId);
			scePafWidgetSetFontSize(txt, GetTouchAssignFontSize(assign),
				graph::TextStyleAttribute_Point, 0, 0);
			SetTextFromId(txt, kPspTouchButtonLabelIds[assign]);
		}
	}

	ui::Widget *infoTextW = scene->FindChild(IDParam("touch_select_base_info_text"), 0);
	if (infoTextW != NULL && infoTextW->IsInherit(ui::Text::TypeName()))
		SetTextFromId(static_cast<ui::Text *>(infoTextW), IDParam(0x4E12E3E6u));

	ui::Widget *okBtnW = scene->FindChild(IDParam("touch_select_base_ok_button"), 0);
	if (okBtnW != NULL && okBtnW->IsInherit(ui::Button::TypeName())) {
		ui::Widget *okTxtW = scene->FindChild(IDParam("touch_select_ok_text"), 0);
		if (okTxtW != NULL && okTxtW->IsInherit(ui::Text::TypeName()))
			SetTextFromId(static_cast<ui::Text *>(okTxtW), IDParam(0x805BECA6u));

		okBtnW->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(PspMenuOnTouchScreenBack, newEntry), 1);
	}

	ui::Widget *backBtnW = scene->FindChild(IDParam("corner_button_back"), 0);
	if (backBtnW != NULL && backBtnW->IsInherit(ui::CornerButton::TypeName())) {
		backBtnW->Hide(2, NULL, NULL, 0.0f);
		backBtnW->m_hit_detect_b_mode = 3;
		backBtnW->m_hit_detect_mode = 3;
		if (newEntry != NULL && prevEntry->widget != NULL) {
			ui::Widget *prevLv = prevEntry->widget->FindChild(
				IDParam("list_view_top_menu"), 0);
			if (prevLv != NULL && prevLv->IsInherit(ui::ListView::TypeName()))
				newEntry->prevListView = prevLv;
			else
				newEntry->prevListView = NULL;
		}
	}

	g_compatMenuRoot->PushWidgetToFurl(scene, string("plane_touch_screen_area"));

	ui::Widget *newHdr = scene->FindChild(IDParam("plane_top_menu_header"), 0);
	if (newHdr != NULL && newHdr->IsInherit(ui::Plane::TypeName())) {
		newHdr->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		math::v4 pos = newHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(400.0f);
		newHdr->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

		newHdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		pos = newHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(0.0f);
		newHdr->SetPos(pos, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	if (prevEntry->widget != NULL) {
		ui::Widget *prevHdr = prevEntry->widget->FindChild(
			IDParam("plane_top_menu_header"), 0);
		if (prevHdr != NULL && prevHdr->IsInherit(ui::Plane::TypeName())) {
			prevHdr->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			math::v4 pos = prevHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_x(-400.0f);
			prevHdr->SetPos(pos, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		}
	}

	if (prevEntry->closeButton != NULL)
		prevEntry->closeButton->Hide(400.0f, 0.0f);
	if (prevEntry->backButton != NULL)
		prevEntry->backButton->Hide(400.0f, 0.0f);

	if (prevEntry->widget != NULL) {
		ui::Widget *prevLv = prevEntry->widget->FindChild(
			IDParam("list_view_top_menu"), 0);
		if (prevLv != NULL && prevLv->IsInherit(ui::ListView::TypeName())) {
			prevLv->m_hit_detect_b_mode = 3;
			prevLv->m_hit_detect_mode = 3;
		}
	}
}

/* 0x8102094A */
void PspMenuOpenColorSpacePopup(ui::Widget *listItem)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetCloseCallback(&cfg, PspMenuOnColorSpaceSelected, listItem);
	PopupListViewSetBindCallback(&cfg, PspMenuOnColorSpaceBindItem, listItem);
	cfg.leftPad = 70.0f;
	cfg.rightPad = 70.0f;
	cfg.topPad = 250.0f;
	cfg.style = 1;
	cfg.minSize = math::v4(300.0f, 400.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(800.0f, 400.0f, 0.0f, 0.0f);
	cfg.initialSelectIndex = g_compatSettings.colorSpace != 0 ? 1 : 0;

	vector<wstring> labels;
	for (SceInt32 i = 0; i < 2; ++i) {
		const wchar_t *s = CompatGetPluginString(kPspColorSpaceLabelIds[i]);
		wstring ws(s != NULL ? s : L"", s != NULL ? sce_paf_wcslen(s) : 0);
		labels.push_back(ws);
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = static_cast<int32_t>(cfg.legacyLabels.size());
	PopupListViewOpen(cfg, 0, 0);
}

/* 0x81020BE8 */
void PspMenuOpenRightStickPopup(ui::Widget *listItem)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetCloseCallback(&cfg, PspMenuOnRightStickSelected, listItem);
	cfg.leftPad = 70.0f;
	cfg.rightPad = 70.0f;
	cfg.topPad = 6.0f;
	cfg.bottomPad = 6.0f;
	cfg.minSize = math::v4(300.0f, 0.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(800.0f, 0.0f, 0.0f, 0.0f);
	cfg.style = 1;
	cfg.initialSelectIndex = g_compatSettings.rightStickAssign;
	cfg.customItemFactory = new PspRightStickPopupItemFactory();
	cfg.itemCount = 8;
	PopupListViewOpen(cfg, 0, 0);
}

/* 0x81020DB4 */
SceBool PspMenuIsItemVisible(SceUInt32 index)
{
	SceInt32 modelType = system::Model::GetType();
	if (index >= 8)
		return SCE_FALSE;

	SceInt32 itemId = kPspMenuItemIds[index];
	if (modelType == system::Model::Type_Dolce) {
		if (itemId == 0 || itemId == 3)
			return SCE_FALSE;
	}
	if (!system::Capability::HasFrontTouch() && itemId == 4)
		return SCE_FALSE;
	if (!system::Capability::HasCamera() && itemId == 2)
		return SCE_FALSE;
	if (g_compatSettings.pspCameraAvailable == 0 && itemId == 3)
		return SCE_FALSE;

	if (itemId == 6) {
		if (g_compatQaRevealed == SCE_TRUE)
			return vshSblQafMgrIsAllowPSPEmuShowQAInfo() != 0 ? SCE_TRUE : SCE_FALSE;
		return SCE_FALSE;
	}
	if (itemId == 7) {
		if (g_compatQaRevealed == SCE_TRUE)
			return vshSblQafMgrIsAllowPSPEmuDeleteParameter() != 0 ? SCE_TRUE : SCE_FALSE;
		return SCE_FALSE;
	}
	return SCE_TRUE;
}

/* 0x81020E6E */
SceInt32 PspMenuGetItemIdByRow(SceInt32 row)
{
	SceInt32 visibleIdx = 0;
	for (SceUInt32 i = 0; i < 8; ++i) {
		if (PspMenuIsItemVisible(i) == SCE_TRUE) {
			if (visibleIdx == row)
				return kPspMenuItemIds[i];
			++visibleIdx;
		}
	}
	return -1;
}

/* 0x81020EA6 */
static void PspMenuOnTopItemDecide(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	if (btn == NULL || btn->m_parent == NULL)
		return;

	ui::ListItem *item = static_cast<ui::ListItem *>(btn->m_parent);
	ui::ListView *lv = item->GetListView();
	SceInt32 cellIdx = item->GetCellIndex();
	SceInt32 itemId = PspMenuGetItemIdByRow(cellIdx);

	CompatMenuDimOtherListItems(cellIdx, lv);

	switch (itemId) {
	case 1:
		PspMenuOpenRightStickPopup(item);
		break;
	case 2:
		PspMenuOpenColorSpacePopup(item);
		break;
	case 4:
		PspMenuOpenTouchScreenPage(g_compatMenuRoot,
			string("psp_menu_touch_screen_template"));
		PspMenuShowHidePrevListView(g_compatMenuRoot, 1);
		break;
	case 7:
		if (CompatMenuIsPspQaRevealed()) {
			SceUID fd = sceIoOpen(kPspParamFilePath, SCE_O_RDONLY, 0);
			if (fd >= 0)
				fd = sceIoClose(fd);
			PspMenuShowDeleteParamDialog(fd);
		}
		CompatMenuResetListItemsAlpha(lv);
		break;
	default:
		CompatMenuResetListItemsAlpha(lv);
		break;
	}
}

/* 0x81020FF4 */
static void PspMenuOnCameraCheckBox(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler != NULL) {
		ui::CheckBox *cb = static_cast<ui::CheckBox *>(handler);
		g_compatSettings.camera = cb->IsChecked() ? 1 : 0;
	}
}

/* 0x8102100E */
static void PspMenuOnPspOptionCheckBox(int32_t eventId, ui::Handler *handler,
				       ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler != NULL) {
		ui::CheckBox *cb = static_cast<ui::CheckBox *>(handler);
		g_compatSettings.pspOptionFlag = cb->IsChecked() ? 1 : 0;
	}
}

/* 0x81021026 */
void PspMenuClosePageById(CompatMenuRoot *root, const string &pageId)
{
	(void)root;
	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	g_compatPlugin->PageClose(IDParam(pageId), closeParam);
}

/* 0x810210BC */
static void PspMenuOnRightStickSelected(int32_t selectedIndex, void *userData)
{
	ui::ListItem *item = static_cast<ui::ListItem *>(userData);
	if (item == NULL)
		return;

	ui::Widget *subText = item->FindChild(IDParam("list_item_2nd_text"), 0);
	CompatMenuResetListItemsAlpha(item->GetListView());

	if (selectedIndex >= 0 && subText != NULL) {
		if (selectedIndex == 4) {
			static_cast<ui::Text *>(subText)->SetLayoutAttribute(
				static_cast<graph::TextLayoutAttribute>(4), 2.0f);
		}
		scePafWidgetSetFontSize(subText, GetRightStickFontSize(selectedIndex),
			graph::TextStyleAttribute_Point, 0, 0);
		SetTextFromId(static_cast<ui::Text *>(subText),
			kPspRightStickLabelIds[selectedIndex]);
		if (selectedIndex < 8)
			g_compatSettings.rightStickAssign = static_cast<SceUInt8>(selectedIndex);
	}
}

/* 0x810212CC */
static void PspMenuOnColorSpaceSelected(int32_t selectedIndex, void *userData)
{
	ui::ListItem *item = static_cast<ui::ListItem *>(userData);
	if (item == NULL)
		return;

	ui::Widget *subText = item->FindChild(IDParam("list_item_2nd_text"), 0);
	CompatMenuResetListItemsAlpha(item->GetListView());

	if (selectedIndex >= 0 && subText != NULL) {
		SceInt32 idx = (selectedIndex > 0) ? 1 : 0;
		SetTextFromId(static_cast<ui::Text *>(subText),
			kPspColorSpaceLabelIds[idx]);
		g_compatSettings.colorSpace = (selectedIndex != 0) ? 1 : 0;
	}
}

/* 0x810213F6 */
static void PspMenuOnColorSpaceBindItem(ui::Widget *item, int32_t index, void *userData)
{
	(void)userData;
	if (item != NULL && index == g_compatSettings.colorSpace)
		item->SetFocus(0);
}

/* 0x81021414 */
static void PspMenuOnTouchScreenBack(int32_t eventId, ui::Handler *handler,
				     ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL)
		return;

	if (entry->prevListView != NULL) {
		CompatMenuResetListItemsAlpha(static_cast<ui::ListView *>(entry->prevListView));
		entry->prevListView->m_hit_detect_mode = 0;
		entry->prevListView->m_hit_detect_b_mode = 0;
	}

	string pageId = entry->pageId;
	PspMenuShowHidePrevListView(g_compatMenuRoot, 0);
	g_compatMenuRoot->PopPageWithAnimation(entry);
	PspMenuClosePageById(g_compatMenuRoot, pageId);
}

/* 0x81021522 */
static void PspMenuCreateAssignCheckMark(SceInt32 assignIdx, PageHistoryEntry *entry)
{
	if (entry == NULL || entry->extraWidgetB == NULL)
		return;

	ui::Widget *clipW = entry->extraWidgetB->FindChild(
		IDParam("popup_list_view_clip_area"), 0);
	if (clipW == NULL || !clipW->IsInherit(ui::Plane::TypeName()))
		return;

	ui::Widget *checkW = g_compatPlugin->CreateWidget(
		clipW, ui::Plane::TypeName(),
		IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
	if (checkW == NULL)
		return;

	checkW->m_hit_detect_mode = 2;
	checkW->m_hit_detect_b_mode = 2;
	checkW->SetAlign(1, 0, 0, NULL);

	intrusive_ptr<graph::Surface> checkTex =
		g_compatPlugin->GetTexture(IDParam(0x3E7DDCE9u));
	math::v4 texSize(static_cast<float>(checkTex->GetWidth()),
			 static_cast<float>(checkTex->GetHeight()), 0.0f, 0.0f);
	checkW->SetSize(texSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	static_cast<ui::Plane *>(checkW)->SetTexture(checkTex, 0, 0);

	const PspTouchAssignDesc &desc = kPspTouchAssigns[assignIdx];
	math::v4 checkPos(desc.checkX, desc.checkY, 0.0f, 0.0f);
	checkW->SetPos(checkPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	ui::Widget *btnW = entry->extraWidgetB->FindChild(IDParam(desc.buttonName), 0);
	if (btnW != NULL && btnW->IsInherit(ui::Button::TypeName()))
		btnW->SetParent(btnW->m_parent, NULL, 6);
}

/* 0x81021A5A */
static void PspMenuOpenTouchAssignPopup(PageHistoryEntry *entry)
{
	if (entry == NULL)
		return;

	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetCloseCallback(&cfg, PspMenuOnTouchAssignPopupClosed, entry);
	cfg.anchorWidget = entry->extraWidgetA;
	cfg.style = 3;
	cfg.minSize = math::v4(660.0f, 416.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(660.0f, 416.0f, 0.0f, 0.0f);

	vector<PopupListItemData> items;
	PopupListItemData blankItem;
	blankItem.disabled = true;
	string spaceStr(" ");
	common::Utf8ToUtf16(spaceStr, &blankItem.label, 0);
	items.push_back(blankItem);
	cfg.items = items;

	PopupListViewOpen(cfg, 0, 0);

	ui::ListView *lv = PopupListViewGetListView(0);
	if (lv == NULL)
		return;

	lv->EnableFocusEvent(false);
	ui::ListItem *cell = lv->GetListItem(0, 0);
	cell->Hide(2, NULL, NULL, 0.0f);
	cell->m_hit_detect_mode = 3;
	cell->m_hit_detect_b_mode = 3;

	entry->extraWidgetB = lv->m_parent;

	SceInt32 zoneId = -1;
	if (entry->extraWidgetA != NULL) {
		for (SceInt32 i = 0; i < 4; ++i) {
			if (sceClibStrcmp(entry->extraWidgetA->m_name.m_id.c_str(),
					  kPspTouchZones[i].buttonName.c_str()) == 0) {
				zoneId = kPspTouchZones[i].zoneId;
				break;
			}
		}
	}

	SceInt32 curAssign = PspMenuGetTouchAssign(zoneId);

	for (SceInt32 i = 0; i < 4; ++i) {
		if (entry->widget == NULL)
			continue;
		ui::Widget *zBtn = entry->widget->FindChild(
			IDParam(kPspTouchZones[i].buttonName), 0);
		if (zBtn != NULL && zBtn->IsInherit(ui::Button::TypeName())) {
			float alpha = (zoneId == i) ? 1.0f : 0.3f;
			zBtn->SetMetaAlpha(alpha, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}

	math::v4 popupPos = entry->extraWidgetB->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	float dirX = 1.0f;
	float dirY = 1.0f;
	switch (zoneId) {
	case 0: dirX = -1.0f; dirY =  1.0f; break;
	case 1: dirX =  1.0f; dirY =  1.0f; break;
	case 2: dirX = -1.0f; dirY = -1.0f; break;
	case 3: dirX =  1.0f; dirY = -1.0f; break;
	default: break;
	}
	float halfW = (cfg.minSize.extract_x() + 14.0f) * 0.5f;
	float halfH = (cfg.minSize.extract_y() + 14.0f) * 0.5f;
	popupPos.set_x(halfW * dirX);
	popupPos.set_y(halfH * dirY);
	entry->extraWidgetB->SetPos(popupPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	if (entry->extraWidgetB == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(entry->extraWidgetB,
		IDParam("popup_list_view_touch_screen_menu_template"), tplParam);

	ui::Widget *infoW = entry->extraWidgetB->FindChild(
		IDParam("touch_select_menu_info_text"), 0);
	if (infoW != NULL && infoW->IsInherit(ui::Text::TypeName()))
		SetTextFromId(static_cast<ui::Text *>(infoW), IDParam(0x7ED714ECu));

	static const float kPi = 3.141592741f;
	static const float kHalfPi = 1.570796371f;

	for (SceInt32 i = 0; i < 11; ++i) {
		const PspTouchAssignDesc &desc = kPspTouchAssigns[i];
		ui::Widget *btnW = entry->extraWidgetB->FindChild(IDParam(desc.buttonName), 0);
		if (btnW == NULL || !btnW->IsInherit(ui::Button::TypeName()))
			continue;

		ui::Button *btn = static_cast<ui::Button *>(btnW);
		if (!desc.textureName.empty()) {
			intrusive_ptr<graph::Surface> tex =
				g_compatPlugin->GetTexture(IDParam(desc.textureName));
			btn->SetTexture(tex, 0, 0);
			intrusive_ptr<graph::Surface> glowTex =
				g_compatPlugin->GetTexture(IDParam(desc.textureName));
			btn->SetTexture(glowTex, 68, 0);
		} else {
			ui::Widget *notAssignW = entry->extraWidgetB->FindChild(
				IDParam("touch_select_menu_not_assign_text"), 0);
			if (notAssignW != NULL && notAssignW->IsInherit(ui::Text::TypeName()))
				SetTextFromId(static_cast<ui::Text *>(notAssignW), desc.labelId);
		}

		btn->SetName(desc.buttonName.c_str());
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(PspMenuOnAssignButtonClick, entry), 1);

		switch (desc.focusType) {
		case 1: {
			ui::FocusShape shape;
			math::v4 sz = *btn->GetSize(0);
			shape.m_shape = 4;
			shape.m_size = math::v2(sz.extract_x() + 10.0f, sz.extract_y() + 10.0f);
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 2: {
			ui::FocusShape shape;
			shape.m_size = math::v2(108.0f, 28.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_SelectStart"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 3: {
			ui::FocusShape shape;
			shape.m_size = math::v2(94.0f, 28.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_SelectStart"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 4: {
			ui::FocusShape shape;
			math::v4 sz = *btn->GetSize(0);
			shape.m_size = math::v2(sz.extract_x() - 10.0f, sz.extract_y() - 4.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_UpDownLeftRight"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 5: {
			ui::FocusShape shape;
			math::v4 sz = *btn->GetSize(0);
			shape.m_size = math::v2(sz.extract_x() - 10.0f, sz.extract_y() - 4.0f);
			shape.m_rot = math::v3(kPi, 0.0f, 0.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_UpDownLeftRight"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 6: {
			ui::FocusShape shape;
			math::v4 sz = *btn->GetSize(0);
			shape.m_size = math::v2(sz.extract_x() - 10.0f, sz.extract_y() - 4.0f);
			shape.m_rot = math::v3(0.0f, 0.0f, kHalfPi);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_UpDownLeftRight"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 7: {
			ui::FocusShape shape;
			math::v4 sz = *btn->GetSize(0);
			shape.m_size = math::v2(sz.extract_x() - 10.0f, sz.extract_y() - 4.0f);
			shape.m_rot = math::v3(0.0f, 0.0f, -kHalfPi);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_UpDownLeftRight"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		default:
			break;
		}

		if (curAssign == desc.assignId) {
			PspMenuCreateAssignCheckMark(i, entry);
			btn->SetFocus(0);
		}
	}
}

/* 0x81022EC4 */
static void PspMenuOnTouchZoneClick(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL) {
		entry->extraWidgetA = static_cast<ui::Widget *>(handler);
		PspMenuOpenTouchAssignPopup(entry);
	}
}

/* 0x81022F1C */
static __attribute__((noinline)) void PspMenuMoveAssignCheckMark(SceInt32 assignIdx, PageHistoryEntry *entry)
{
	if (entry == NULL || entry->extraWidgetB == NULL)
		return;

	ui::Widget *checkW =
		(entry->extraWidgetB->FindChild(IDParam("checkmark_image"), 0) != NULL &&
		 entry->extraWidgetB->FindChild(IDParam("checkmark_image"), 0)->IsInherit(ui::Plane::TypeName()))
			? entry->extraWidgetB->FindChild(IDParam("checkmark_image"), 0)
			: NULL;
	if (checkW == NULL)
		return;

	const PspTouchAssignDesc &desc = kPspTouchAssigns[assignIdx];
	math::v4 pos(desc.checkX, desc.checkY, 0.0f, 0.0f);
	checkW->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	ui::Widget *btnW =
		(entry->extraWidgetB->FindChild(IDParam(desc.buttonName), 0) != NULL &&
		 entry->extraWidgetB->FindChild(IDParam(desc.buttonName), 0)->IsInherit(ui::Button::TypeName()))
			? entry->extraWidgetB->FindChild(IDParam(desc.buttonName), 0)
			: NULL;
	if (btnW != NULL)
		btnW->SetParent(btnW->m_parent, NULL, 6);
}

/* 0x81023240 */
static void PspMenuOnAssignButtonClick(int32_t eventId, ui::Handler *handler,
				       ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL)
		return;

	SceInt32 zoneId = -1;
	if (entry->extraWidgetA != NULL) {
		for (SceInt32 i = 0; i < 4; ++i) {
			if (sceClibStrcmp(entry->extraWidgetA->m_name.m_id.c_str(),
					  kPspTouchZones[i].buttonName.c_str()) == 0) {
				zoneId = kPspTouchZones[i].zoneId;
				break;
			}
		}
	}

	SceInt32 assignId = -1;
	if (handler != NULL) {
		ui::Widget *clicked = static_cast<ui::Widget *>(handler);
		for (SceInt32 i = 0; i < 11; ++i) {
			if (sceClibStrcmp(clicked->m_name.m_id.c_str(),
					  kPspTouchAssigns[i].buttonName.c_str()) == 0) {
				assignId = kPspTouchAssigns[i].assignId;
				break;
			}
		}
	}

	for (SceInt32 i = 0; i < 11; ++i) {
		if (kPspTouchAssigns[i].assignId == assignId) {
			PspMenuMoveAssignCheckMark(i, entry);
			break;
		}
	}

	PspMenuSetTouchAssign(zoneId, static_cast<SceUInt32>(assignId));

	if (entry->extraWidgetA != NULL && assignId >= 0) {
		for (SceInt32 i = 0; i < 4; ++i) {
			if (kPspTouchZones[i].zoneId != zoneId)
				continue;
			ui::Widget *txtW = entry->extraWidgetA->FindChild(
				IDParam(kPspTouchZones[i].textName), 0);
			if (txtW != NULL && txtW->IsInherit(ui::Text::TypeName())) {
				scePafWidgetSetFontSize(txtW, GetTouchAssignFontSize(assignId),
					graph::TextStyleAttribute_Point, 0, 0);
				SetTextFromId(static_cast<ui::Text *>(txtW),
					kPspTouchButtonLabelIds[assignId]);
			}
			break;
		}
	}

	if (entry->extraWidgetB != NULL) {
		ScePafWidget_A96A0B4A(entry->extraWidgetB, 1);
		entry->extraWidgetB->SetTimerListener(0x01000002, 150.0f,
			new ui::EventCBListener(PspMenuOnTouchAssignCloseTimer, entry));
	} else {
		PopupListViewPopTo(0);
	}
}

/* 0x81023564 */
static void PspMenuOnTouchAssignPopupClosed(int32_t selectedIndex, void *userData)
{
	(void)selectedIndex;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL && entry->extraWidgetB != NULL) {
		ui::Widget *checkW =
			(entry->extraWidgetB->FindChild(IDParam("checkmark_image"), 0) != NULL &&
			 entry->extraWidgetB->FindChild(IDParam("checkmark_image"), 0)->IsInherit(ui::Plane::TypeName()))
				? entry->extraWidgetB->FindChild(IDParam("checkmark_image"), 0)
				: NULL;
		if (checkW != NULL)
			checkW->DestroyWidget();
		entry->extraWidgetA = NULL;
		entry->extraWidgetB = NULL;
	}

	for (SceInt32 i = 0; i < 4; ++i) {
		if (entry == NULL || entry->widget == NULL)
			continue;
		ui::Widget *zBtn =
			(entry->widget->FindChild(IDParam(kPspTouchZones[i].buttonName), 0) != NULL &&
			 entry->widget->FindChild(IDParam(kPspTouchZones[i].buttonName), 0)->IsInherit(ui::Button::TypeName()))
				? entry->widget->FindChild(IDParam(kPspTouchZones[i].buttonName), 0)
				: NULL;
		if (zBtn != NULL)
			zBtn->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

/* 0x810238A8 */
static void PspMenuOnTouchAssignCloseTimer(int32_t eventId, ui::Handler *handler,
					   ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL && entry->extraWidgetB != NULL) {
		ScePafWidget_A96A0B4A(entry->extraWidgetB, -1);
		PopupListViewPopTo(0);
	}
}

/* 0x810238C0 */
ui::Widget *PspTopMenuItemFactory::AttachHintIcon(ui::Widget *textWidget)
{
	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(textWidget, IDParam(0x720AE5FEu), tplParam);

	ui::Widget *hintW = textWidget->FindChild(IDParam(0xF0D5FAB6u), 0);
	if (hintW == NULL || !hintW->IsInherit(ui::Button::TypeName()))
		return NULL;

	hintW->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
		new ui::EventCBListener(PspMenuOnHintIconClick, textWidget), 0);

	math::v4 hintPos = hintW->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	math::v4 txtSize = *textWidget->GetSize(0);
	txtSize.set_x(txtSize.extract_x() - (hintPos.extract_x() + 23.0f));
	textWidget->SetSize(txtSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	textWidget->SetAdjust(2, textWidget->m_adjust_y, textWidget->m_adjust_z);
	return hintW;
}

/* 0x81023B74 */
ui::ListItem *PspTopMenuItemFactory::Create(CreateParam &param)
{
	ui::ListItem *item = NULL;
	SceInt32 itemId = PspMenuGetItemIdByRow(param.m_cell);
	Plugin::TemplateOpenParam tplParam;

	switch (itemId) {
	case 0:
	case 3:
	case 5:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_01_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("list_item01"), 0));
		break;
	case 1:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_02_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("list_item02"), 0));
		break;
	case 2:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_03_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("list_item03"), 0));
		break;
	case 4:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_05_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("list_item05"), 0));
		break;
	case 6:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_06_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("list_item06"), 0));
		break;
	case 7:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_07_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("list_item07"), 0));
		break;
	default:
		return NULL;
	}

	if (item == NULL || !item->IsInherit(ui::ListItem::TypeName()))
		return NULL;

	item->SetName("");
	math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);

	ui::ButtonBase *rowBtn = NULL;

	switch (itemId) {
	case 0: {
		ui::Widget *primaryText = item->FindChild(IDParam("list_item_1st_text"), 0);
		if (primaryText != NULL && primaryText->IsInherit(ui::Text::TypeName()))
			SetTextFromId(static_cast<ui::Text *>(primaryText), IDParam(0x3130943Eu));

		ui::Widget *cbW = item->FindChild(IDParam("list_item_check_box"), 0);
		if (cbW != NULL && cbW->IsInherit(ui::CheckBox::TypeName())) {
			ui::CheckBox *cb = static_cast<ui::CheckBox *>(cbW);
			cb->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(
					reinterpret_cast<ui::HandlerCB>(
						CompatMenuOnBilinearCheckBox),
					NULL),
				1);
			cb->SetCheck(CompatMenuGetBilinearFilter() != 0, -0.1f, false);
		}
		return item;
	}

	case 1: {
		ui::Widget *b = item->FindChild(IDParam("list_item_button02"), 0);
		if (b != NULL && b->IsInherit(ui::Button::TypeName())) {
			rowBtn = static_cast<ui::ButtonBase *>(b);
			rowBtn->SetFocusDirectionWidget(3, rowBtn);
		}
		ui::Widget *primaryText = item->FindChild(IDParam("list_item_1st_text"), 0);
		if (primaryText != NULL && primaryText->IsInherit(ui::Text::TypeName()))
			SetTextFromId(static_cast<ui::Text *>(primaryText), IDParam(0x22BAFA9Fu));

		ui::Widget *secondaryText = item->FindChild(IDParam("list_item_2nd_text"), 0);
		if (secondaryText != NULL && secondaryText->IsInherit(ui::Text::TypeName())) {
			SceInt32 val = g_compatSettings.rightStickAssign;
			if (val == 4) {
				static_cast<ui::Text *>(secondaryText)->SetLayoutAttribute(
					static_cast<graph::TextLayoutAttribute>(4), 2.0f);
			}
			scePafWidgetSetFontSize(secondaryText, GetRightStickFontSize(val),
				graph::TextStyleAttribute_Point, 0, 0);
			SetTextFromId(static_cast<ui::Text *>(secondaryText), kPspRightStickLabelIds[val]);
		}
		break;
	}

	case 2: {
		ui::Widget *b = item->FindChild(IDParam("list_item_button03"), 0);
		if (b != NULL && b->IsInherit(ui::Button::TypeName())) {
			rowBtn = static_cast<ui::ButtonBase *>(b);
			rowBtn->SetFocusDirectionWidget(3, rowBtn);
		}
		ui::Widget *primaryText = item->FindChild(IDParam("list_item_1st_text"), 0);
		if (primaryText != NULL && primaryText->IsInherit(ui::Text::TypeName()))
			SetTextFromId(static_cast<ui::Text *>(primaryText), IDParam(0x57259912u));

		ui::Widget *secondaryText = item->FindChild(IDParam("list_item_2nd_text"), 0);
		if (secondaryText != NULL && secondaryText->IsInherit(ui::Text::TypeName())) {
			SceInt32 idx = (g_compatSettings.colorSpace != 0) ? 1 : 0;
			SetTextFromId(static_cast<ui::Text *>(secondaryText), kPspColorSpaceLabelIds[idx]);
		}
		break;
	}

	case 3: {
		ui::Widget *primaryText = item->FindChild(IDParam("list_item_1st_text"), 0);
		if (primaryText != NULL && primaryText->IsInherit(ui::Text::TypeName()))
			SetTextFromId(static_cast<ui::Text *>(primaryText), IDParam(0x68CE9945u));

		ui::Widget *cbW = item->FindChild(IDParam("list_item_check_box"), 0);
		if (cbW != NULL && cbW->IsInherit(ui::CheckBox::TypeName())) {
			ui::CheckBox *cb = static_cast<ui::CheckBox *>(cbW);
			cb->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(PspMenuOnCameraCheckBox, NULL), 1);
			cb->SetCheck(g_compatSettings.camera != 0, -0.1f, false);
		}
		return item;
	}

	case 4: {
		ui::Widget *b = item->FindChild(IDParam("list_item_button05"), 0);
		if (b != NULL && b->IsInherit(ui::Button::TypeName())) {
			rowBtn = static_cast<ui::ButtonBase *>(b);
			rowBtn->SetFocusDirectionWidget(3, rowBtn);
		}
		ui::Widget *primaryText = item->FindChild(IDParam("list_item_1st_text"), 0);
		if (primaryText != NULL && primaryText->IsInherit(ui::Text::TypeName()))
			SetTextFromId(static_cast<ui::Text *>(primaryText), IDParam(0xD0ADBD4Fu));
		break;
	}

	case 5: {
		ui::Widget *primaryText = item->FindChild(IDParam("list_item_1st_text"), 0);
		if (primaryText != NULL && primaryText->IsInherit(ui::Text::TypeName()))
			SetTextFromId(static_cast<ui::Text *>(primaryText), IDParam(0x04FF556Du));
		else
			primaryText = NULL;

		ui::CheckBox *cb = NULL;
		ui::Widget *cbW = item->FindChild(IDParam("list_item_check_box"), 0);
		if (cbW != NULL && cbW->IsInherit(ui::CheckBox::TypeName())) {
			cb = static_cast<ui::CheckBox *>(cbW);
			cb->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(PspMenuOnPspOptionCheckBox, NULL), 1);
			cb->SetCheck(g_compatSettings.pspOptionFlag != 0, -0.1f, false);
		}

		if (primaryText != NULL && cb != NULL) {
			common::property_list::PropertyValue pv;
			pv.m_value = 0x2BD67D6Bu;
			item->m_property_list.SetValue(IDParam("text_hint_info"), pv);

			ui::Widget *hintBtn = AttachHintIcon(primaryText);
			if (hintBtn != NULL) {
				hintBtn->m_not_hit_target = true;
				cb->SetFocusDirectionWidget(2, hintBtn);
				hintBtn->SetFocusDirectionWidget(3, cb);
			}
		}
		return item;
	}

	case 6: {
		ui::Widget *b = item->FindChild(IDParam("list_item_button06"), 0);
		if (b != NULL && b->IsInherit(ui::Button::TypeName())) {
			rowBtn = static_cast<ui::ButtonBase *>(b);
			rowBtn->SetFocusDirectionWidget(3, rowBtn);
		}

		static const struct {
			const char *widgetName;
			const char *CompatQaInfo::*field;
		} kQaFields[5] = {
			{ "text_svn_info_c_p",    &CompatQaInfo::svnCorePath },
			{ "text_svn_info_c_r",    &CompatQaInfo::svnCoreRev },
			{ "text_svn_info_v_p",    &CompatQaInfo::svnVshPath },
			{ "text_svn_info_v_r",    &CompatQaInfo::svnVshRev },
			{ "text_pspemu_title_id", &CompatQaInfo::titleId },
		};
		for (SceInt32 i = 0; i < 5; ++i) {
			ui::Widget *tw = item->FindChild(IDParam(kQaFields[i].widgetName), 0);
			if (tw != NULL && tw->IsInherit(ui::Text::TypeName()))
				SetTextFromUtf8(static_cast<ui::Text *>(tw),
					g_compatQaInfo.*(kQaFields[i].field));
		}
		break;
	}

	case 7: {
		ui::Widget *b = item->FindChild(IDParam("list_item_button07"), 0);
		if (b != NULL && b->IsInherit(ui::Button::TypeName())) {
			rowBtn = static_cast<ui::ButtonBase *>(b);
			rowBtn->SetFocusDirectionWidget(3, rowBtn);
		}
		ui::Widget *tw = item->FindChild(IDParam("text_delete_param"), 0);
		if (tw != NULL && tw->IsInherit(ui::Text::TypeName()))
			SetTextFromUtf8(static_cast<ui::Text *>(tw), "Delete parameter file.");
		break;
	}

	default:
		return item;
	}

	if (rowBtn != NULL) {
		rowBtn->SetHitBox(1, math::v4(110.0f, 0.0f, 0.0f, 0.0f),
				     math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		rowBtn->m_enable_long_press = true;
		rowBtn->m_long_press_flag = true;
		rowBtn->m_long_press_msec = 2000;
		rowBtn->SetGestureMask(rowBtn->m_touch_gesture_mask | 4u, false);
		rowBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(PspMenuOnTopItemDecide, NULL), 0);
		rowBtn->Show(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	}

	return item;
}

/* 0x810255CE */
static void PspMenuOnHintIconClick(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	ui::Text *titleText = static_cast<ui::Text *>(userData);
	if (titleText == NULL)
		return;

	wstring titleStr;
	titleText->GetString(titleStr);
	ui::ListItem *item = ui::ListItem::GetListItem(titleText);
	if (titleStr.empty() || item == NULL)
		return;

	common::property_list::PropertyValue pv =
		item->m_property_list.GetValue(IDParam("text_hint_info"));
	IDParam hintId(static_cast<uint32_t>(pv.m_value));

	CommonGuiListDialogParam dlgParam;
	dlgParam.resourcePlugin = g_compatPlugin;
	dlgParam.handler = new PspHintInfoDialogHandler();
	dlgParam.heading = titleStr;

	const wchar_t *hintText = g_compatPlugin->GetString(hintId);
	wstring hintWide(hintText != NULL ? hintText : L"",
			 hintText != NULL ? sce_paf_wcslen(hintText) : 0);
	SceCommonGuiDialog_D44D1EFB(&dlgParam, 0, 1, hintWide);

	int dlgId = SceCommonGuiDialog_BACBA7F2(&dlgParam);
	ui::Widget *listRoot = SceCommonGuiDialog_8947FC23(dlgId, 10);
	if (listRoot != NULL) {
		ui::Widget *hbox = listRoot->FindChild(IDParam("dialog_item_hbox"), 0);
		if (hbox != NULL && hbox->IsInherit(ui::Box::TypeName())) {
			ui::Widget *child = hbox->GetChild(1);
			if (child != NULL && child->IsInherit(ui::Text::TypeName())) {
				ui::Text *bodyText = static_cast<ui::Text *>(child);
				wstring bodyStr;
				if (bodyText->GetString(bodyStr) == 0) {
					math::v4 color(0.42745098f, 0.41960785f,
						       0.45882353f, 0.33f);
					bodyText->SetStyleAttribute(
						static_cast<graph::TextStyleAttribute>(2),
						0, static_cast<uint32_t>(bodyStr.size()), color);
				}
			}
		}
	}
}

/* 0x81025A10 */
SceInt32 PspMenuGetTopItemCount(void)
{
	SceInt32 count = 0;
	for (SceUInt32 i = 0; i < 8; ++i) {
		if (PspMenuIsItemVisible(i) != SCE_FALSE)
			++count;
	}
	return count;
}

/* 0x81048EC4 */
ui::ListItem *PspRightStickPopupItemFactory::Create(CreateParam &param)
{
	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_04_template"), tplParam);

	ui::Widget *itemW = param.m_parent->FindChild(IDParam("list_item04"), 0);
	if (itemW == NULL || !itemW->IsInherit(ui::ListItem::TypeName()))
		return NULL;

	ui::ListItem *item = static_cast<ui::ListItem *>(itemW);
	item->SetName("");
	math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1, item->m_adjust_y, item->m_adjust_z);

	if (param.m_cell >= 0 && param.m_cell < 8) {
		ui::Widget *btnW = item->FindChild(IDParam("list_item_button04"), 0);
		ui::Button *btn = (btnW != NULL && btnW->IsInherit(ui::Button::TypeName()))
			? static_cast<ui::Button *>(btnW) : NULL;

		ui::Widget *txtW = item->FindChild(IDParam("list_item_text04"), 0);
		if (txtW != NULL && txtW->IsInherit(ui::Text::TypeName())) {
			ui::Text *txt = static_cast<ui::Text *>(txtW);
			if (param.m_cell == 4) {
				txt->SetLayoutAttribute(
					static_cast<graph::TextLayoutAttribute>(4), 2.0f);
			}
			scePafWidgetSetFontSize(txt, GetRightStickFontSize(param.m_cell),
				graph::TextStyleAttribute_Point, 0, 0);

			const wchar_t *label = CompatGetPluginString(
				kPspRightStickLabelIds[param.m_cell]);
			wstring ws(label != NULL ? label : L"",
				   label != NULL ? sce_paf_wcslen(label) : 0);
			if (param.m_cell == 3) {
				string padUtf8("              ");
				wstring padWide;
				common::Utf8ToUtf16(padUtf8, &padWide, 0);
				ws = ws + padWide;
			}
			txt->SetString(ws, 0);
		}

		if (btn != NULL) {
			btn->m_enable_long_press = true;
			btn->m_long_press_flag = true;
			btn->m_long_press_msec = 2000;
			btn->SetGestureMask(btn->m_touch_gesture_mask | 4u, false);
			btn->Show(2, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
			btn->SetGlowObj(68);
			intrusive_ptr<graph::Surface> glowTex =
				g_compatPlugin->GetTexture(IDParam(0x7C11E410u));
			btn->SetTexture(glowTex, 68, 0);
			if (param.m_cell == g_compatSettings.rightStickAssign)
				btn->SetFocus(0);
		}
	}

	return item;
}
