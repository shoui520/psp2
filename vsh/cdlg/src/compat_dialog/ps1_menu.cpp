/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * PS1 emulator menu, controller/touch/custom button settings, disc switch,
 * reset game, screenshot capture, and custom screen mode editor
 * (0x810037DC..0x8101EB94).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <std/memory>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <graphics/gutil.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <graphics/text/text_layout.h>
#include <graphics/text/text_style.h>
#include <image/image.h>
#include <inputdevice/inputdevice.h>
#include <inputdevice/touchscreen.h>
#include <math/math.h>
#include <plugin.h>
#include <system/system.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/core/uiinputlistener.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_corner_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_text.h>
#define COMMON_GUI_DIALOG_DIRECT_BASE_INIT
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "popup_list_view.h"
#include "../msg_dialog/msg_dialog_util.h"
#include "compat_dialog_plugin.h"
#include "compat_menu_root.h"
#include "compat_offscreen.h"
#include "compat_pocketstation.h"
#include "ps1_menu.h"
#include "psp_menu.h"
#include "ps1mc_data_manager.h"
#include "ps1mc_menu.h"

extern "C" {
int vshSblQafMgrIsAllowPSPEmuShowQAInfo(void);
}

using namespace paf;

namespace {

static const float kPi = 3.1415927f;
static const float kHalfPi = 1.5707964f;

/* Message & resource ID hashes used in PS1 menu */
static const SceUInt32 kStrTakeScreenshot = 0x7189B694u;
static const SceUInt32 kStrSwitchDiscs = 0x90CA9620u;
static const SceUInt32 kStrControllerSettings = 0xE7C17E0Bu;
static const SceUInt32 kStrMemoryCardUtility = 0xADE270BFu;
static const SceUInt32 kStrOtherSettings = 0xA26E369Du;
static const SceUInt32 kStrResetGame = 0x6DD415C7u;
static const SceUInt32 kStrDiscNumberFmt = 0x2D5D9886u;
static const SceUInt32 kStrDiscSwitchGuide = 0x2BB38947u;
static const SceUInt32 kStrResetGameConfirm = 0x39539A5Bu;
static const SceUInt32 kStrDiscBlockMsg0 = 0xC9FBAEA6u;
static const SceUInt32 kStrDiscBlockMsg1 = 0xDC48BDF1u;
static const SceUInt32 kStrScreenshotConfirm = 0xA797D183u;
static const SceUInt32 kStrScreenshotSaving = 0x626B14CAu;
static const SceUInt32 kStrErrGeneric = 0xC1DD3600u;
static const SceUInt32 kStrButtonAssign = 0xB5269F1Au;
static const SceUInt32 kStrTouchScreen = 0xD0ADBD4Fu;
static const SceUInt32 kStrBackTouchPad = 0x813CA46Cu;
static const SceUInt32 kStrControllerPort = 0xDDF1D410u;
static const SceUInt32 kStrControllerPortFmt = 0xC8DE6122u;
static const SceUInt32 kStrAssignLeftStick = 0xF3004FC0u;
static const SceUInt32 kStrSwitchMode = 0xBA0FB414u;
static const SceUInt32 kStrScreenMode = 0x74FCF758u;
static const SceUInt32 kStrDispPocketStation = 0x3BEB9104u;
static const SceUInt32 kStrVolume = 0x20DBDBC4u;
static const SceUInt32 kStrDiscLoadSpeed = 0x8CD2BCEDu;
static const SceUInt32 kStrBilinearFilter = 0x3130943Eu;
static const SceUInt32 kStrBackTouchGuide = 0x4C8E569Bu;
static const SceUInt32 kStrFrontTouchGuide = 0x01C0F9D7u;
static const SceUInt32 kStrTouchPopupGuide = 0x7ED714ECu;
static const SceUInt32 kStrOkLabel = 0x805BECA6u;
static const SceUInt32 kStrAnalogNotice = 0xF35D0E8Du;
static const SceUInt32 kStrModeAnalogNotice = 0x56B19917u;
static const SceUInt32 kStrFastLoadNotice = 0xFC100BE4u;
static const SceUInt32 kStrCustomStickNotice = 0xDD63221Bu;
static const SceUInt32 kStrSwitchDiscConfirm = 0x745920F7u;
static const SceUInt32 kStrResetDiscConfirm = 0xE09DA907u;
static const SceUInt32 kTexCheckMark = 0x3E7E52E9u;
static const SceUInt32 kTexBackTouchRight = 0x8F759B30u;
static const SceUInt32 kTexTouchAreaNormal = 0xDB34BD23u;
static const SceUInt32 kTexTouchAreaGlow = 0x907992DAu;

struct Ps1DiscIconEntry {
	string buttonName;
	string activeTex;
	string negativeTex;
};

struct Ps1TouchZoneEntry {
	string targetName;
	string textName;
	SceInt32 zoneIndex;
};

struct Ps1TouchAssignOption {
	string buttonName;
	string texName;
	IDParam labelId;
	SceInt32 assignValue;
	float checkX;
	float checkY;
	SceInt32 focusShapeKind;
};

struct Ps1LabeledValue {
	IDParam labelId;
	SceInt32 value;
};

struct Ps1CustomButtonRow {
	SceInt32 isAnalogStick;
	SceInt32 settingIndex;
	IDParam labelId;
	string iconTexName;
};

static const SceInt32 kTopMenuIds[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
static const SceInt32 kControllerMenuIds[6] = { 0, 1, 2, 3, 4, 5 };
static const SceInt32 kOtherMenuIds[5] = { 0, 1, 2, 3, 4 };

static SceUInt32 s_ps1DiscCount = 1;
static SceInt32 s_saveScreenShotDialogId = -1;
static SceUInt8 s_customAnalogNoticeShown = 0;
static string s_ps1EmptyStr("");
static intrusive_ptr<graph::Surface> s_screenshotPreviewSurface;

static Ps1DiscIconEntry s_discIcons[5] = {
	{ string("DiscIcon1"), string("tex_disc_active_1"), string("tex_disc_negative_1") },
	{ string("DiscIcon2"), string("tex_disc_active_2"), string("tex_disc_negative_2") },
	{ string("DiscIcon3"), string("tex_disc_active_3"), string("tex_disc_negative_3") },
	{ string("DiscIcon4"), string("tex_disc_active_4"), string("tex_disc_negative_4") },
	{ string("DiscIcon5"), string("tex_disc_active_5"), string("tex_disc_negative_5") },
};

static IDParam s_touchAssignLabels[17] = {
	IDParam(0xE605C570u), /* 0: Not assigned */
	IDParam(0x4B17F812u), /* 1: Up */
	IDParam(0xAD402B43u), /* 2: Down */
	IDParam(0x147AEFFBu), /* 3: Left */
	IDParam(0xF48E0C1Eu), /* 4: Right */
	IDParam(0x07F40832u), /* 5: Triangle */
	IDParam(0xDAE47455u), /* 6: Circle */
	IDParam(0x1D92234Au), /* 7: Cross */
	IDParam(0x1DB888B8u), /* 8: Square */
	IDParam(0xF67ACA92u), /* 9: Start */
	IDParam(0x74FB776Du), /* 10: Select */
	IDParam(0xEB5AD064u), /* 11: L1 */
	IDParam(0xB2161CF7u), /* 12: R1 */
	IDParam(0x45BFF85Bu), /* 13: L2 */
	IDParam(0x0A3AD465u), /* 14: R2 */
	IDParam(0xC6147729u), /* 15: L3 */
	IDParam(0xDE77A9ACu), /* 16: R3 */
};

static Ps1TouchZoneEntry s_frontTouchZones[4] = {
	{ string("touch_select_left_up_button"),    string("touch_select_left_up_text"),    0 },
	{ string("touch_select_right_up_button"),   string("touch_select_right_up_text"),   1 },
	{ string("touch_select_left_down_button"),  string("touch_select_left_down_text"),  2 },
	{ string("touch_select_right_down_button"), string("touch_select_right_down_text"), 3 },
};

static Ps1TouchZoneEntry s_backTouchZones[4] = {
	{ string("plane_select_left_up"),    string("touch_select_left_up_text"),    0 },
	{ string("plane_select_right_up"),   string("touch_select_right_up_text"),   1 },
	{ string("plane_select_left_down"),  string("touch_select_left_down_text"),  2 },
	{ string("plane_select_right_down"), string("touch_select_right_down_text"), 3 },
};

static Ps1TouchAssignOption s_frontTouchOptions[17] = {
	{ string("touch_select_menu_not_assign_button"), string(""),               IDParam(0xA9F8D581u),  0, -180.0f, -165.0f, 0 },
	{ string("touch_select_menu_select_button"),     string("tex_btn_select"), IDParam(0x74FB776Du), 10, -250.0f, -101.0f, 2 },
	{ string("touch_select_menu_start_button"),      string("tex_btn_start"),  IDParam(0xF67ACA92u),  9,   19.0f, -101.0f, 3 },
	{ string("touch_select_menu_up_button"),         string("tex_btn_up"),     IDParam(0x4B17F812u),  1, -213.0f,  102.0f, 4 },
	{ string("touch_select_menu_down_button"),       string("tex_btn_down"),   IDParam(0xAD402B43u),  2, -213.0f,  -32.0f, 5 },
	{ string("touch_select_menu_left_button"),       string("tex_btn_left"),   IDParam(0x147AEFFBu),  3, -284.0f,   36.0f, 6 },
	{ string("touch_select_menu_right_button"),      string("tex_btn_right"),  IDParam(0xF48E0C1Eu),  4, -142.0f,   36.0f, 7 },
	{ string("touch_select_menu_triangle_button"),   string("tex_btn_triangle"), IDParam(0x07F40832u), 5,  56.0f,  102.0f, 1 },
	{ string("touch_select_menu_cross_button"),      string("tex_btn_cross"),  IDParam(0x1D92234Au),  7,   56.0f,  -30.0f, 1 },
	{ string("touch_select_menu_square_button"),     string("tex_btn_square"), IDParam(0x1DB888B8u),  8,  -16.0f,   36.0f, 1 },
	{ string("touch_select_menu_circle_button"),     string("tex_btn_circle"), IDParam(0xDAE47455u),  6,  127.0f,   36.0f, 1 },
	{ string("touch_select_menu_l1_button"),         string("tex_btn_l1"),     IDParam(0xEB5AD064u), 11, -267.0f,  102.0f, 8 },
	{ string("touch_select_menu_r1_button"),         string("tex_btn_r1"),     IDParam(0xB2161CF7u), 12,  200.0f,  102.0f, 8 },
	{ string("touch_select_menu_l2_button"),         string("tex_btn_l2"),     IDParam(0x45BFF85Bu), 13, -267.0f,  -26.0f, 8 },
	{ string("touch_select_menu_r2_button"),         string("tex_btn_r2"),     IDParam(0x0A3AD465u), 14,  200.0f,  -26.0f, 8 },
	{ string("touch_select_menu_l3_button"),         string("tex_btn_l3"),     IDParam(0xC6147729u), 15, -267.0f, -154.0f, 8 },
	{ string("touch_select_menu_r3_button"),         string("tex_btn_r3"),     IDParam(0xDE77A9ACu), 16,  200.0f, -154.0f, 8 },
};

static Ps1TouchAssignOption s_backTouchOptions[7] = {
	{ string("touch_select_menu_not_assign_button"), string(""),           IDParam(0xA9F8D581u),  0, -180.0f, -165.0f, 0 },
	{ string("touch_select_menu_l1_button"),         string("tex_btn_l1"), IDParam(0xEB5AD064u), 11, -179.0f,  102.0f, 8 },
	{ string("touch_select_menu_r1_button"),         string("tex_btn_r1"), IDParam(0xB2161CF7u), 12,  105.0f,  102.0f, 8 },
	{ string("touch_select_menu_l2_button"),         string("tex_btn_l2"), IDParam(0x45BFF85Bu), 13, -179.0f,   36.0f, 8 },
	{ string("touch_select_menu_r2_button"),         string("tex_btn_r2"), IDParam(0x0A3AD465u), 14,  105.0f,   36.0f, 8 },
	{ string("touch_select_menu_l3_button"),         string("tex_btn_l3"), IDParam(0xC6147729u), 15, -179.0f,  -32.0f, 8 },
	{ string("touch_select_menu_r3_button"),         string("tex_btn_r3"), IDParam(0xDE77A9ACu), 16,  105.0f,  -32.0f, 8 },
};

static Ps1LabeledValue s_screenModeOptions[5] = {
	{ IDParam(0xF473727Au), 0 }, /* Original */
	{ IDParam(0xCE595929u), 1 }, /* Normal */
	{ IDParam(0x79499DC9u), 2 }, /* Zoom */
	{ IDParam(0x138BCF83u), 3 }, /* Full */
	{ IDParam(0x1C6965D1u), 4 }, /* Custom */
};

static Ps1LabeledValue s_volumeOptions[3] = {
	{ IDParam(0x3A05596Cu), 2 }, /* High */
	{ IDParam(0x9456F3DBu), 1 }, /* Normal */
	{ IDParam(0x7B96D4BAu), 0 }, /* Low */
};

static Ps1LabeledValue s_discLoadSpeedOptions[2] = {
	{ IDParam(0x578C16B2u), 1 }, /* Fast */
	{ IDParam(0x7B96D4BAu), 0 }, /* Normal */
};

static IDParam s_buttonAssignModeLabels[2] = {
	IDParam(0x9918811Eu), /* Standard */
	IDParam(0x1C6965D1u), /* Custom */
};

static Ps1LabeledValue s_leftStickOptions[2] = {
	{ IDParam(0xBE7DD6E3u), 0 }, /* Directional Buttons */
	{ IDParam(0xB7BCDBE6u), 1 }, /* Left Stick */
};

static Ps1LabeledValue s_controllerModeOptions[2] = {
	{ IDParam(0xAB8AB88Du), 0 }, /* Digital */
	{ IDParam(0x807AFFA5u), 1 }, /* Analog */
};

static Ps1CustomButtonRow s_customButtonRows[18] = {
	{ 0,  0, IDParam(0x4B17F812u), string("") },
	{ 0,  1, IDParam(0xAD402B43u), string("") },
	{ 0,  2, IDParam(0x147AEFFBu), string("") },
	{ 0,  3, IDParam(0xF48E0C1Eu), string("") },
	{ 0,  4, IDParam(0x07F40832u), string("") },
	{ 0,  5, IDParam(0xDAE47455u), string("") },
	{ 0,  6, IDParam(0x1D92234Au), string("") },
	{ 0,  7, IDParam(0x1DB888B8u), string("") },
	{ 0,  8, IDParam(0xAD86EA1Cu), string("") },
	{ 0,  9, IDParam(0xA394A863u), string("") },
	{ 1, 10, IDParam(0x805BECA6u), string("tex_analog_l_up") },
	{ 1, 11, IDParam(0x805BECA6u), string("tex_analog_l_down") },
	{ 1, 12, IDParam(0x805BECA6u), string("tex_analog_l_left") },
	{ 1, 13, IDParam(0x805BECA6u), string("tex_analog_l_right") },
	{ 1, 14, IDParam(0x805BECA6u), string("tex_analog_r_up") },
	{ 1, 15, IDParam(0x805BECA6u), string("tex_analog_r_down") },
	{ 1, 16, IDParam(0x805BECA6u), string("tex_analog_r_left") },
	{ 1, 17, IDParam(0x805BECA6u), string("tex_analog_r_right") },
};

static Ps1LabeledValue s_customButtonChoices[19] = {
	{ IDParam(0xB8025C4Fu),  0 },
	{ IDParam(0x67EBEDB8u),  1 },
	{ IDParam(0xDC2628F1u),  2 },
	{ IDParam(0xBB46FF46u),  3 },
	{ IDParam(0xD67F4B27u),  4 },
	{ IDParam(0x2C0A39D3u),  5 },
	{ IDParam(0xC7FAD127u),  6 },
	{ IDParam(0x209E586Fu),  7 },
	{ IDParam(0xEB5AD064u),  8 },
	{ IDParam(0xB2161CF7u),  9 },
	{ IDParam(0x45BFF85Bu), 10 },
	{ IDParam(0x0A3AD465u), 11 },
	{ IDParam(0xC6147729u), 12 },
	{ IDParam(0xDE77A9ACu), 13 },
	{ IDParam(0x6293972Cu), 17 }, /* L1+R1 */
	{ IDParam(0x6293972Cu), 18 }, /* L2+R2 */
	{ IDParam(0xC82DCC1Au), 14 },
	{ IDParam(0xF0D12EE2u), 15 },
	{ IDParam(0xA9F8D581u), 16 }, /* Not assigned */
};

#define FindTypedChild(parent, name, typeName) \
	(((parent) != NULL && (parent)->FindChild((name), 0) != NULL && \
	  (parent)->FindChild((name), 0)->IsInherit((typeName))) \
		 ? (parent)->FindChild((name), 0) \
		 : NULL)

#define FindTypedChildById(parent, id, typeName) \
	(((parent) != NULL && (parent)->FindChild((id), 0) != NULL && \
	  (parent)->FindChild((id), 0)->IsInherit((typeName))) \
		 ? (parent)->FindChild((id), 0) \
		 : NULL)

static inline __attribute__((always_inline)) void SetTextFromWstr(ui::Widget *w, const wchar_t *ws)
{
	if (w == NULL)
		return;
	wstring s(ws);
	static_cast<ui::Text *>(w)->SetString(s, 0);
}

static inline __attribute__((always_inline)) void SetTextFromId(ui::Widget *w, const IDParam &id)
{
	SetTextFromWstr(w, CompatGetPluginString(id));
}

static inline __attribute__((always_inline)) void SetTextFromHash(ui::Widget *w, SceUInt32 hash)
{
	SetTextFromId(w, IDParam(hash));
}

static __attribute__((noinline)) wstring Utf8ToWstring(const string &str)
{
	wstring out;
	common::Utf8ToUtf16(str, &out, 0);
	return out;
}

static inline float GetFrontTouchFontSize(SceInt32 assignValue)
{
	switch (assignValue) {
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

/* Forward declarations for internal callbacks/pages */
static void Ps1OpenControllerSubPage(CompatMenuRoot *root, const string &pageId, SceInt32 menuId);
static void Ps1OpenDiscSwitchPage(CompatMenuRoot *root, ui::Widget *listItem, SceInt32 menuId);
static void Ps1OpenFrontTouchPage(CompatMenuRoot *root, const string &pageId);
static void Ps1OpenBackTouchPage(CompatMenuRoot *root, const string &pageId);
static void Ps1OpenCustomButtonPage(CompatMenuRoot *root);
static void Ps1OpenBackTouchAssignPopup(PageHistoryEntry *entry);
static void Ps1OpenFrontTouchAssignPopup(PageHistoryEntry *entry);
static void Ps1OpenCustomScreenEditor(CompatMenuRoot *root);
static void Ps1CloseCustomScreenEditor(CompatMenuRoot *root);
static void Ps1SaveScreenShotStart(ui::Widget *listItem);
static void Ps1OnSubPageBackButton(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userData);
static void Ps1OnCustomButtonBackButton(int32_t eventId, ui::Handler *handler,
					ui::Event *event, void *userData);
static void Ps1OnOtherMenuItemClick(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userData);
static void Ps1OnControllerMenuItemClick(int32_t eventId, ui::Handler *handler,
					 ui::Event *event, void *userData);
static void Ps1OnCustomButtonModeToggle(int32_t eventId, ui::Handler *handler,
					ui::Event *event, void *userData);
static void Ps1OnCustomButtonRowClick(int32_t eventId, ui::Handler *handler,
				      ui::Event *event, void *userData);
static void Ps1OnScreenModePopupClose(SceInt32 selectedIndex, void *userData);

/* 0x810037DC */
static __attribute__((noinline)) void Ps1DimBackgroundPlane(CompatMenuRoot *root)
{
	for (SceInt32 i = 0; i < 5; ++i) {
		PageHistoryEntry *entry = root->m_pageStack->GetFromTop(i);
		if (entry == NULL)
			continue;
		ui::Widget *bg = FindTypedChild(entry->widget, "plane_back_ground", ui::Plane::TypeName());
		if (bg != NULL) {
			bg->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			break;
		}
	}
}

/* 0x810039E4 */
static __attribute__((noinline)) void Ps1RestoreBackgroundPlane(CompatMenuRoot *root)
{
	for (SceInt32 i = 0; i < 5; ++i) {
		PageHistoryEntry *entry = root->m_pageStack->GetFromTop(i);
		if (entry == NULL)
			continue;
		ui::Widget *bg = FindTypedChild(entry->widget, "plane_back_ground", ui::Plane::TypeName());
		if (bg != NULL) {
			bg->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			break;
		}
	}
}

/* 0x81003BEC */
static __attribute__((noinline)) void Ps1OnBilinearCheckBox(int32_t eventId, ui::Handler *handler,
							    ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::CheckBox *cb = static_cast<ui::CheckBox *>(handler);
	if (cb != NULL) {
		CompatMenuSetBilinearFilter(cb->IsChecked() ? 1 : 0);
		g_compatConfig.cbSetScreenMode(g_compatSettings.screenMode,
			g_compatSettings.bilinearFilter, NULL, NULL);
	}
}

/* 0x81003C44 */
static __attribute__((noinline)) void Ps1OnDispPocketStationCheckBox(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::CheckBox *cb = static_cast<ui::CheckBox *>(handler);
	if (cb != NULL)
		CompatPocketStationSetDispMode(cb->IsChecked() ? SCE_TRUE : SCE_FALSE);
}

/* 0x81003CD4 */
static __attribute__((noinline)) SceInt32 Ps1OtherMenuGetItemIdByRow(SceInt32 row)
{
	SceInt32 vis = 0;
	for (SceUInt32 i = 0; i < 5; ++i) {
		SceInt32 id = kOtherMenuIds[i];
		if (system::Model::GetType() == 1 && (id == 0 || id == 2 || id == 4))
			continue;
		if (!CompatPocketStationIsInstalled() && id == 1)
			continue;
		if (vis == row)
			return id;
		++vis;
	}
	return -1;
}

/* 0x81003D32 */
static __attribute__((noinline)) SceInt32 Ps1OtherMenuGetItemCount(void)
{
	SceInt32 count = 0;
	for (SceUInt32 i = 0; i < 5; ++i) {
		SceInt32 id = kOtherMenuIds[i];
		if (system::Model::GetType() == 1 && (id == 0 || id == 2 || id == 4))
			continue;
		if (!CompatPocketStationIsInstalled() && id == 1)
			continue;
		++count;
	}
	return count;
}

/* 0x81004E34 */
static __attribute__((noinline)) SceBool Ps1ControllerMenuIsItemVisible(SceInt32 itemId)
{
	if (itemId == 1)
		return system::Capability::HasFrontTouch() ? SCE_TRUE : SCE_FALSE;
	if (itemId == 2)
		return system::Capability::HasBackTouch() ? SCE_TRUE : SCE_FALSE;
	if (itemId == 3)
		return system::Capability::HasWirelessController() ? SCE_FALSE : SCE_TRUE;
	return SCE_TRUE;
}

/* 0x81004EB8 */
static __attribute__((noinline)) SceInt32 Ps1ControllerMenuGetItemIdByRow(SceInt32 row)
{
	SceInt32 vis = 0;
	for (SceInt32 i = 0; i < 6; ++i) {
		if (!Ps1ControllerMenuIsItemVisible(kControllerMenuIds[i]))
			continue;
		if (vis == row)
			return kControllerMenuIds[i];
		++vis;
	}
	return -1;
}

static SceInt32 Ps1ControllerMenuGetItemCount(void)
{
	SceInt32 count = 0;
	for (SceInt32 i = 0; i < 6; ++i) {
		if (Ps1ControllerMenuIsItemVisible(kControllerMenuIds[i]))
			++count;
	}
	return count;
}

/* Helper to restore top list view items alpha respecting disabled items */
static inline __attribute__((always_inline)) void Ps1RestoreTopListItemsAlpha(ui::ListView *listView)
{
	if (listView == NULL)
		return;
	SceInt32 n = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < n; ++i) {
		SceInt32 id = Ps1MenuGetTopItemIdByRow(i);
		if ((g_compatSettings.mcDisabled != 1 || id != 3) &&
		    (g_compatSettings.screenshotState != 1 || id != 0)) {
			ui::ListItem *item = listView->GetListItem(0, i);
			if (item != NULL)
				item->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
}

static void Ps1RestoreControllerListItemsAlpha(ui::ListView *listView)
{
	if (listView == NULL)
		return;
	SceInt32 n = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < n; ++i) {
		if ((g_compatSettings.controllerMode & 0x80u) == 0 ||
		    Ps1ControllerMenuGetItemIdByRow(i) != 5) {
			ui::ListItem *item = listView->GetListItem(0, i);
			if (item != NULL)
				item->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
}

static void Ps1RestoreOtherListItemsAlpha(ui::ListView *listView)
{
	if (listView == NULL)
		return;
	SceInt32 n = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < n; ++i) {
		if (Ps1OtherMenuGetItemIdByRow(i) != 1 || CompatPocketStationIsEnabled()) {
			ui::ListItem *item = listView->GetListItem(0, i);
			if (item != NULL)
				item->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
}

static void Ps1DimOtherRows(ui::ListView *listView, SceInt32 activeRow)
{
	if (listView == NULL)
		return;
	SceInt32 n = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < n; ++i) {
		if (i == activeRow)
			continue;
		ui::ListItem *item = listView->GetListItem(0, i);
		if (item != NULL)
			item->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

/* =========================================================================
 * CommonGuiDialog handlers for PS1 Menu
 * ========================================================================= */

/* 0x8105BBF4 / 0x81046380 */
class Ps1McErrorDialogHandler : public CommonGuiDialogHandler {
public:
	explicit Ps1McErrorDialogHandler(PageHistoryEntry *entry)
		: m_unused(0), m_entry(entry)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		Ps1McMenuDestroy();
		Ps1McDataManager::Destroy();
		Ps1OnSubPageBackButton(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL, m_entry);
	}

	SceUInt32 m_unused;
	PageHistoryEntry *m_entry;
};

/* 0x8105BC34 / 0x81046558 */
class Ps1DiscSwitchConfirmHandler : public CommonGuiDialogHandler {
public:
	Ps1DiscSwitchConfirmHandler(SceInt32 discIndex, ui::Widget *listItem)
		: m_discIndex(discIndex), m_listItem(listItem)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 4) {
			g_compatSettings.discNumber = static_cast<SceUInt8>(m_discIndex + 1);
			g_compatSettings.discAction = 1;
			CompatMenuCloseAllPages();
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	SceInt32 m_discIndex;
	ui::Widget *m_listItem;
};

/* 0x8105BC48 / 0x810465AC */
class Ps1DiscBlockedNoticeHandler : public CommonGuiDialogHandler {
public:
	explicit Ps1DiscBlockedNoticeHandler(ui::Widget *listItem)
		: m_listItem(listItem)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		ui::ListView *lv = static_cast<ui::ListItem *>(m_listItem)->GetListView();
		if (lv != NULL) {
			Ps1RestoreTopListItemsAlpha(lv);
			lv->m_hit_detect_mode = 0;
			lv->m_hit_detect_b_mode = 0;
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	ui::Widget *m_listItem;
};

/* 0x8105BC5C / 0x81046670 */
class Ps1DiscResetConfirmHandler : public CommonGuiDialogHandler {
public:
	Ps1DiscResetConfirmHandler(SceInt32 discIndex, ui::Widget *listItem)
		: m_discIndex(discIndex), m_listItem(listItem)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 2) {
			g_compatSettings.discNumber = static_cast<SceUInt8>(m_discIndex + 1);
			g_compatSettings.discAction = 2;
			CompatMenuCloseAllPages();
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	SceInt32 m_discIndex;
	ui::Widget *m_listItem;
};

/* 0x8105BC70 / 0x810466C4 */
class Ps1ResetGameConfirmHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 2) {
			g_compatSettings.discNumber = 1;
			g_compatSettings.discAction = 2;
			CompatMenuCloseAllPages();
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* 0x8105BC84 / 0x8104672C */
class Ps1ScreenshotConfirmOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual void operator()(SceInt32 dialogId)
	{
		if (g_compatMenuRoot == NULL)
			return;
		ui::Widget *btn12 = SceCommonGuiDialog_8947FC23(dialogId, 12);
		if (btn12 != NULL)
			SetTextFromHash(btn12, 0xA060AED9u);
		ui::Widget *btn13 = SceCommonGuiDialog_8947FC23(dialogId, 13);
		if (btn13 != NULL)
			SetTextFromHash(btn13, 0x18A9DA04u);
		ui::Widget *img = SceCommonGuiDialog_8947FC23(dialogId, 5);
		if (img != NULL)
			img->SetSize(math::v4(160.0f, 120.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
};

/* 0x8105BC98 / 0x8104693C */
class Ps1ScreenshotConfirmHandler : public CommonGuiDialogHandler {
public:
	explicit Ps1ScreenshotConfirmHandler(ui::Widget *listItem)
		: m_listItem(listItem)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 2 || button == 4)
			Ps1SaveScreenShotStart(m_listItem);

		ui::ListView *lv = static_cast<ui::ListItem *>(m_listItem)->GetListView();
		if (lv != NULL) {
			Ps1RestoreTopListItemsAlpha(lv);
			lv->m_hit_detect_mode = 0;
			lv->m_hit_detect_b_mode = 0;
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	ui::Widget *m_listItem;
};

/* 0x8105BCAC / 0x81046A10 */
class Ps1ScreenshotSavingOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual void operator()(SceInt32 dialogId)
	{
		if (g_compatMenuRoot == NULL)
			return;
		ui::Widget *okBtn = SceCommonGuiDialog_8947FC23(dialogId, 12);
		if (okBtn != NULL)
			okBtn->Hide(0xff, NULL, NULL, 0.0f);

		ui::Widget *img = SceCommonGuiDialog_8947FC23(dialogId, 5);
		if (img != NULL)
			img->SetSize(math::v4(160.0f, 120.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

		ui::Widget *txt = SceCommonGuiDialog_8947FC23(dialogId, 1);
		if (txt != NULL) {
			math::v2 textSize(0.0f, 0.0f);
			static_cast<ui::Text *>(txt)->GetBounds(textSize);
			ui::Widget *busy = g_compatPlugin->CreateWidget(
				txt, ui::BusyIndicator::TypeName(),
				IDParam("screenshot_busy_indicator"),
				IDParam("style_busyindicator"));
			if (busy != NULL) {
				busy->SetSize(math::v4(32.0f, 32.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
				busy->SetPos(math::v4(textSize.extract_x() * -0.5f - 24.0f, 0.0f, 0.0f, 0.0f),
					NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
				static_cast<ui::BusyIndicator *>(busy)->Start();
			}
		}
	}
};

/* 0x8105BCF0 / 0x81046CC4 */
class Ps1ScreenshotSavingCloseHandler : public CommonGuiDialogHandler {
public:
	explicit Ps1ScreenshotSavingCloseHandler(ui::Widget *listItem)
		: m_listItem(listItem)
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		ui::ListView *lv = static_cast<ui::ListItem *>(m_listItem)->GetListView();
		if (lv != NULL) {
			Ps1RestoreTopListItemsAlpha(lv);
			lv->m_hit_detect_mode = 0;
			lv->m_hit_detect_b_mode = 0;
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	ui::Widget *m_listItem;
};

/* 0x8105BD04 / 0x81046D88 */
class Ps1ScreenshotErrorHandler : public CommonGuiDialogHandler {
public:
	Ps1ScreenshotErrorHandler() : m_reserved(0) {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	SceUInt32 m_reserved;
};

/* 0x8105BE00 / 0x81048268 */
class Ps1CustomStickNoticeHandler : public CommonGuiDialogHandler {
public:
	explicit Ps1CustomStickNoticeHandler(ui::Widget *listItem) : m_listItem(listItem) {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	ui::Widget *m_listItem;
};

/* 0x8105BE90 / 0x81048D38 */
class Ps1LeftStickNoticeHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* 0x8105BEA4 / 0x81048D68 */
class Ps1ControllerModeNoticeHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* 0x8105BEB8 / 0x81048D98 */
class Ps1DiscSpeedNoticeHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* =========================================================================
 * Rear Touch Pad Input Listener (0x8105BC08 / 0x8101D280)
 * ========================================================================= */
class Ps1BackTouchInputListener : public ui::UIPadListener {
public:
	inline __attribute__((always_inline))
	Ps1BackTouchInputListener(ui::Environment *env, PageHistoryEntry *entry)
		: ui::UIPadListener(env)
		, m_entry(entry)
		, m_popupActive(0)
	{
		m_type = inputdevice::DEVICE_TYPE_TOUCHSCREEN_BACK;
	}

	virtual ~Ps1BackTouchInputListener()
	{
	}

	/* 0x8101D280 */
	virtual void OnUpdate(const inputdevice::Data *data)
	{
		const inputdevice::touchscreen::Data *rear = data->m_touch_rear_data;
		if (rear == NULL || rear->center_orig_x == 0 || rear->center_orig_y == 0 || m_popupActive != 0)
			return;

		inputdevice::touchscreen::DeviceInfo info;
		inputdevice::touchscreen::GetDeviceInfo(1, &info);

		SceInt32 x = rear->x;
		SceInt32 y = rear->y;
		float minX = info.active_min.extract_x();
		float minY = info.active_min.extract_y();
		float maxX = info.active_max.extract_x();
		float maxY = info.active_max.extract_y();
		SceInt32 midX = static_cast<SceInt32>((maxX - minX) * 0.5f);
		SceInt32 sideHalf = static_cast<SceInt32>(((maxX - minX) * 0.72407705f) * 0.5f);
		SceInt32 leftBound = midX - sideHalf;
		SceInt32 rightBound = midX + sideHalf;
		SceInt32 topLimit = static_cast<SceInt32>((minY * 2.0f + maxY) / 3.0f);
		SceInt32 botLimit = static_cast<SceInt32>((minY + maxY * 2.0f) / 3.0f);

		SceInt32 zone = -1;
		if (x > midX && x < rightBound && y < topLimit)
			zone = 1;
		if (x > midX && x < rightBound && y > botLimit)
			zone = 3;
		if (x > leftBound && x < midX && y < topLimit)
			zone = 0;
		if (x > leftBound && x < midX && y > botLimit)
			zone = 2;
		if (zone < 0)
			return;

		g_compatMenuRoot->m_backTouchZone = zone;
		m_popupActive = 1;
		Ps1OpenBackTouchAssignPopup(m_entry);
	}

	PageHistoryEntry *m_entry;	/* +0xF0 */
	SceUInt8 m_popupActive;		/* +0xF4 */
};

typedef char Ps1BackTouchInputListenerSizeCheck[sizeof(Ps1BackTouchInputListener) == 248 ? 1 : -1];

static Ps1BackTouchInputListener *s_ps1BackTouchListenerRaw = NULL;

/* =========================================================================
 * Text layout centering helpers (0x8101D41A, 0x8101D676)
 * ========================================================================= */

/* 0x8101D41A */
static __attribute__((noinline)) void Ps1OnCustomRowFirstTextLayout(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	ui::Widget *item = static_cast<ui::Widget *>(userData);
	if (item == NULL)
		return;
	ui::Widget *txt = FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName());
	if (txt != NULL) {
		math::v2 textSize(0.0f, 0.0f);
		static_cast<ui::Text *>(txt)->GetBounds(textSize);
		math::v4 pos = txt->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(pos.extract_x() + textSize.extract_x() * -0.5f);
		txt->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8101D676 */
static __attribute__((noinline)) void Ps1OnCustomRowSecondTextLayout(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	ui::Widget *item = static_cast<ui::Widget *>(userData);
	if (item == NULL)
		return;
	ui::Widget *txt = FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName());
	if (txt != NULL) {
		math::v2 textSize(0.0f, 0.0f);
		static_cast<ui::Text *>(txt)->GetBounds(textSize);
		math::v4 pos = txt->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(pos.extract_x() - textSize.extract_x() * 0.5f);
		txt->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		txt->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		txt->DeleteEventCallback(0x100004, Ps1OnCustomRowSecondTextLayout, NULL);
	}
}

/* =========================================================================
 * Custom Screen Mode Editor (0x81017566..0x810186C8, 0x8101B2AA..0x8101B5FE)
 * ========================================================================= */

/* 0x81017566 */
static __attribute__((noinline)) void Ps1CustomScreenCommitRect(float w, float h, float x, float y)
{
	SceInt32 iw = static_cast<SceInt32>(w);
	SceInt32 ih = static_cast<SceInt32>(h);
	if (iw < 640)
		iw = 640;
	else if (iw > 960)
		iw = 960;
	if (ih < 480)
		ih = 480;
	else if (ih > 960)
		ih = 960;

	if (g_compatMenuRoot->m_customScreenKeepAspect != 0)
		ih = static_cast<SceInt32>(static_cast<float>(iw) * 0.8333333f);

	SceInt32 ix = static_cast<SceInt32>(x);
	SceInt32 iy = static_cast<SceInt32>(y);
	if (ix < -480)
		ix = -480;
	else if (ix > 480)
		ix = 480;
	if (iy < -272)
		iy = -272;
	else if (iy > 272)
		iy = 272;

	g_compatSettings.customScreenSize =
		((static_cast<SceInt16>(iw - 640) & 0xFFFF) << 16) |
		(static_cast<SceUInt16>(static_cast<SceInt16>(ih - 480)));
	g_compatSettings.customScreenPos =
		((static_cast<SceInt16>(ix) & 0xFFFF) << 16) |
		(static_cast<SceUInt16>(static_cast<SceInt16>(iy)));

	g_compatConfig.cbSetScreenMode(g_compatSettings.screenMode, g_compatSettings.bilinearFilter,
		&g_compatSettings.customScreenSize, &g_compatSettings.customScreenPos);
}

/* 0x810177F8 */
static __attribute__((noinline)) void Ps1CustomScreenApplyPackedRect(SceInt32 packedSize, SceInt32 packedPos)
{
	ui::Widget *plane = g_compatMenuRoot->m_customScreenPlane;
	if (plane == NULL)
		return;

	float dw = static_cast<float>(static_cast<SceInt16>(packedSize >> 16));
	float dh = static_cast<float>(static_cast<SceInt16>(packedSize & 0xFFFF));
	if (dw < 0.0f || dw > 320.0f)
		dw = 0.0f;
	if (dh < 0.0f || dh > 480.0f)
		dh = 0.0f;
	plane->SetSize(math::v4(dw + 640.0f, dh + 480.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	float px = static_cast<float>(static_cast<SceInt16>(packedPos >> 16));
	float py = static_cast<float>(static_cast<SceInt16>(packedPos & 0xFFFF));
	if (px < -480.0f || px > 480.0f)
		px = 0.0f;
	if (py < -272.0f || py > 272.0f)
		py = 0.0f;
	plane->SetPos(math::v4(px, py, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
}

/* 0x8101765A */
static __attribute__((noinline)) void Ps1CustomScreenSyncFromPlane(void)
{
	ui::Widget *plane = g_compatMenuRoot->m_customScreenPlane;
	if (plane == NULL)
		return;
	math::v4 sz = *plane->GetSize(0);
	if (sz.extract_x() < 640.0f)
		sz.set_x(640.0f);
	else if (sz.extract_x() > 960.0f)
		sz.set_x(960.0f);
	if (sz.extract_y() < 480.0f)
		sz.set_y(480.0f);
	else if (sz.extract_y() > 960.0f)
		sz.set_y(960.0f);
	if (plane->m_pinch_mode == 512)
		sz.set_y(sz.extract_x() * 0.8333333f);
	plane->SetSize(sz, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 pos = plane->GetPos(0, NULL, zero);
	Ps1CustomScreenCommitRect(sz.extract_x(), sz.extract_y(), pos.extract_x(), pos.extract_y());
}

/* 0x8101B4AC */
static __attribute__((noinline)) void Ps1CustomScreenSyncToPlane(void)
{
	ui::Widget *plane = g_compatMenuRoot->m_customScreenPlane;
	if (plane == NULL)
		return;
	SceInt32 szPacked = g_compatSettings.customScreenSize;
	SceInt32 posPacked = g_compatSettings.customScreenPos;
	math::v4 curPos = plane->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	math::v4 curSize = *plane->GetSize(0);

	curPos.set_x(static_cast<float>(static_cast<SceInt16>(posPacked >> 16)));
	curPos.set_y(static_cast<float>(static_cast<SceInt16>(posPacked & 0xFFFF)));
	plane->SetPos(curPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	curSize.set_x(static_cast<float>(static_cast<SceInt16>(static_cast<SceInt32>(
		static_cast<float>(static_cast<SceInt16>(szPacked >> 16)) + 640.0f))));
	curSize.set_y(static_cast<float>(static_cast<SceInt16>(static_cast<SceInt32>(
		static_cast<float>(static_cast<SceInt16>(szPacked & 0xFFFF)) + 480.0f))));
	plane->SetSize(curSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
}

/* 0x8101B452 */
static __attribute__((noinline)) void Ps1OnCustomScreenFadeOutDone(Timer *timer,
	ui::AnimListener *listener, void *widget, void *userData, void *opt)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)opt;
	Ps1OnScreenModePopupClose(reinterpret_cast<SceInt32>(userData),
		g_compatMenuRoot->m_screenModeListItem);
	if (g_compatMenuRoot->m_customScreenGroup != NULL)
		g_compatMenuRoot->m_customScreenGroup->DestroyWidget();
}

/* 0x8101B2AA */
static __attribute__((noinline)) void Ps1CloseCustomScreenEditor(CompatMenuRoot *root)
{
	if (root->m_customScreenGroup != NULL) {
		Ps1CustomScreenSyncFromPlane();
		root->m_customScreenGroup->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			Ps1OnCustomScreenFadeOutDone, NULL);
	}
}

/* 0x8101B37C */
static __attribute__((noinline)) void Ps1OnCustomScreenResetButton(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	ui::Widget *plane = g_compatMenuRoot->m_customScreenPlane;
	if (plane != NULL) {
		plane->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		plane->SetSize(math::v4(720.0f, 600.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		Ps1CustomScreenCommitRect(720.0f, 600.0f, 0.0f, 0.0f);
	}
}

/* 0x8101B42C */
static __attribute__((noinline)) void Ps1OnCustomScreenOkButton(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	Ps1CloseCustomScreenEditor(g_compatMenuRoot);
}

/* 0x8101B43E */
static __attribute__((noinline)) void Ps1OnCustomScreenGroupDestroy(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	g_compatMenuRoot->m_customScreenGroup = NULL;
	g_compatMenuRoot->m_customScreenPlane = NULL;
}

/* 0x8101B472 */
static __attribute__((noinline)) void Ps1OnCustomScreenAspectCheckBox(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::CheckBox *cb = static_cast<ui::CheckBox *>(handler);
	if (cb != NULL) {
		g_compatMenuRoot->m_customScreenKeepAspect = cb->IsChecked() ? 1 : 0;
		ui::Widget *plane = g_compatMenuRoot->m_customScreenPlane;
		if (plane != NULL) {
			plane->SetGestureMask(cb->IsChecked() ? 512u : 256u, false);
			Ps1CustomScreenSyncFromPlane();
		}
	}
}

/* 0x8101B4A4 */
static __attribute__((noinline)) void Ps1OnCustomScreenDrag(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	Ps1CustomScreenSyncFromPlane();
}

/* 0x8101B5EE */
static __attribute__((noinline)) void Ps1OnCustomScreenPinch(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	Ps1CustomScreenSyncFromPlane();
}

/* 0x8101B5E6 */
static __attribute__((noinline)) void Ps1OnCustomScreenDragBegin(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	Ps1CustomScreenSyncToPlane();
}

/* 0x8101B5F6 */
static __attribute__((noinline)) void Ps1OnCustomScreenPinchBegin(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	Ps1CustomScreenSyncToPlane();
}

/* 0x810179A2 */
static __attribute__((noinline)) void Ps1OpenCustomScreenEditor(CompatMenuRoot *root)
{
	if (root == NULL || root->m_pageStack == NULL)
		return;
	if (root->m_screenModePopupId >= 0) {
		PopupListViewPopTo(root->m_screenModePopupId);
		root->m_screenModePopupId = -1;
	}

	PageHistoryEntry *entry = root->m_pageStack->GetFromTop(0);
	if (entry == NULL || entry->widget == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(entry->widget, IDParam("group_screen_mode_custom_template"), tplParam);

	ui::Widget *group = entry->widget->FindChild(IDParam("group_screen_mode_custom"), 0);
	root->m_customScreenGroup = group;
	if (group == NULL)
		return;

	group->AddEventListener(ui::Handler::CB_STATE_TERM,
		new ui::EventCBListener(Ps1OnCustomScreenGroupDestroy, NULL), 1);

	ui::Widget *okBtn = FindTypedChild(group, "button_screen_mode_custom_ok", ui::Button::TypeName());
	if (okBtn != NULL) {
		okBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnCustomScreenOkButton, NULL), 1);
	}

	ui::Widget *clearBtn = FindTypedChild(group, "button_screen_mode_custom_clear", ui::Button::TypeName());
	if (clearBtn != NULL) {
		clearBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnCustomScreenResetButton, NULL), 1);
	}

	ui::Widget *aspectCb = FindTypedChild(group, "check_box_screen_mode_custom", ui::CheckBox::TypeName());
	if (aspectCb != NULL) {
		static_cast<ui::CheckBox *>(aspectCb)->SetCheck(root->m_customScreenKeepAspect != 0, 0.0f, false);
		aspectCb->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnCustomScreenAspectCheckBox, NULL), 1);
	}

	ui::Widget *plane = FindTypedChild(group, "plane_screen_mode_custom", ui::Plane::TypeName());
	root->m_customScreenPlane = plane;
	if (plane != NULL) {
		Ps1CustomScreenApplyPackedRect(g_compatSettings.customScreenSize, g_compatSettings.customScreenPos);
		plane->SetGestureMask(root->m_customScreenKeepAspect ? 512u : 256u, false);
		plane->AddEventListener(0x2000E, new ui::EventCBListener(Ps1OnCustomScreenDragBegin, NULL), 1);
		plane->AddEventListener(0x2000F, new ui::EventCBListener(Ps1OnCustomScreenDrag, NULL), 1);
		plane->AddEventListener(0x20014, new ui::EventCBListener(Ps1OnCustomScreenPinchBegin, NULL), 1);
		plane->AddEventListener(0x20015, new ui::EventCBListener(Ps1OnCustomScreenPinch, NULL), 1);
	}

	group->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	group->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

/* =========================================================================
 * Screenshot capture / preview / saving (0x81009338, 0x8100FB90..0x810102B4, 0x8101934A)
 * ========================================================================= */

/* 0x8101934A */
static __attribute__((noinline)) void Ps1OnSaveScreenShotResult(SceInt32 status)
{
	if (s_saveScreenShotDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_saveScreenShotDialogId);
		s_saveScreenShotDialogId = -1;
	}
	if (status < 0) {
		CommonGuiMessageDialogParam errParam(status);
		errParam.buttonCount = 0;
		errParam.defaultButton = 0;
		errParam.cancelButton = 0;
		errParam.messageId = kStrErrGeneric;
		errParam.handler = new Ps1ScreenshotErrorHandler();
		SceCommonGuiDialog_A6422883(g_compatPlugin, &errParam, NULL, NULL);
	}
}

/* 0x8100FB90 */
static __attribute__((noinline)) void Ps1SaveScreenShotCallback(SceInt32 status)
{
	thread::CallQueue::main_thread_callqueue.Enqueue("SceCompatPs1SaveScreenShot",
		reinterpret_cast<void (*)(void *)>(Ps1OnSaveScreenShotResult),
		reinterpret_cast<void *>(status));
}

/* 0x8100FBB2 */
static __attribute__((noinline)) void Ps1SaveScreenShotStart(ui::Widget *listItem)
{
	SceInt32 rc = g_compatConfig.cbSaveScreenShot(
		reinterpret_cast<SceInt32>(Ps1SaveScreenShotCallback), NULL);
	if (rc < 0) {
		thread::CallQueue::main_thread_callqueue.Enqueue("SceCompatPs1SaveScreenShot",
			reinterpret_cast<void (*)(void *)>(Ps1OnSaveScreenShotResult),
			reinterpret_cast<void *>(rc));
		return;
	}

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	const wchar_t *msg = g_compatPlugin->GetString(IDParam(kStrScreenshotSaving));
	if (msg != NULL)
		param.text.assign(msg, sce_paf_wcslen(msg));
	param.layout = SceCommonGuiDialog_7D8FE85E;
	param.image = s_screenshotPreviewSurface;
	param.secondImage = s_screenshotPreviewSurface;
	param.openHandler = new Ps1ScreenshotSavingOpenHandler();
	param.handler = new Ps1ScreenshotSavingCloseHandler(listItem);
	s_saveScreenShotDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81009338 */
static __attribute__((noinline)) void Ps1ShowScreenshotConfirmDialog(ui::Widget *listItem)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	const wchar_t *msg = g_compatPlugin->GetString(IDParam(kStrScreenshotConfirm));
	if (msg != NULL)
		param.text.assign(msg, sce_paf_wcslen(msg));
	param.layout = SceCommonGuiDialog_C4A714DE;
	param.image = s_screenshotPreviewSurface;
	param.secondImage = s_screenshotPreviewSurface;
	param.openHandler = new Ps1ScreenshotConfirmOpenHandler();
	param.handler = new Ps1ScreenshotConfirmHandler(listItem);
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8101209A */
static __attribute__((noinline)) void Ps1OffscreenCopyLatestFrame(void)
{
	SceInt32 height = 0;
	SceUInt8 *fb = static_cast<SceUInt8 *>(g_compatConfig.cbGetFrameBuffer(&height));
	CompatOffscreenCopyPixels(fb + 2560 * height - 153600);
}

} /* namespace */

/* 0x8100FDD2 */
SceInt32 Ps1CreateScreenThreadEntry(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	SceInt32 height = 0;
	SceUInt8 *fb = static_cast<SceUInt8 *>(g_compatConfig.cbGetFrameBuffer(&height));
	CompatOffscreenCopyPixels(fb + 2560 * height - 153600);

	SceUInt32 totalPixels = 640u * static_cast<SceUInt32>(height);
	SceUInt32 *px = reinterpret_cast<SceUInt32 *>(fb);
	for (SceUInt32 i = 0; i < totalPixels; ++i)
		px[i] |= 0xFF000000u;

	image::ImageExtent dstExt(160, static_cast<uint32_t>(height) >> 2);
	size_t dstSize = ((static_cast<uint32_t>(height) & ~3u) + (static_cast<uint32_t>(height) >> 2)) << 7;
	common::SharedPtr<image::Image> dstImg = image::Image::CreateFromBuffer(
		fb, dstSize, NULL, 0, 640, dstExt, ImageMode_RGBA8888, NULL);

	int32_t pitchAlign = static_cast<int32_t>(dstImg->GetPitchAlign());
	uint32_t numBands = static_cast<uint32_t>(height) >> 5;
	for (uint32_t b = 0; b < numBands; ++b) {
		image::ImageExtent bandExt(640, 32);
		common::SharedPtr<image::Image> bandImg = image::Image::CreateFromBuffer(
			fb + b * 81920u, 81920u, NULL, 0, 640, bandExt, ImageMode_RGBA8888, NULL);
		bandImg->ToBuffer(true);

		image::ImageExtent scaledExt(160, 8);
		common::SharedPtr<image::Image> scaledImg = bandImg->Resize(
			scaledExt, static_cast<image::ImageResizeType>(2));
		image::ImageBuffer scaledBuf = scaledImg->ToBuffer(true);
		image::ImageBuffer dstBuf = dstImg->ToBuffer(true);
		sce_paf_memcpy(
			static_cast<SceUInt8 *>(dstBuf.buff) + 4u * 160u * 8u * b,
			scaledBuf.buff, scaledBuf.size);
		scaledImg->UnLoad();
		bandImg->UnLoad();
	}

	image::ImageBuffer finalBuf = dstImg->ToBuffer(true);
	graph::SurfacePool *pool = gutil::GetDefaultSurfacePool();
	if (pool != NULL) {
		intrusive_ptr<graph::Surface> surf(new graph::Surface(
			pool, dstExt.w, dstExt.h,
			dstImg->GetMode(), dstImg->GetOrder(), 1, 1, 0));
		s_screenshotPreviewSurface = surf;
		if (s_screenshotPreviewSurface.get() != NULL) {
			int32_t rowBytes = s_screenshotPreviewSurface->PixelsToBytes(dstExt.w);
			int32_t alignedPitch = ((rowBytes + pitchAlign - 1) / pitchAlign) * pitchAlign;
			s_screenshotPreviewSurface->Copy(0, finalBuf.buff, dstImg->GetOrder(), alignedPitch, -1);
		}
	}

	if (dstImg.get() != NULL)
		dstImg->UnLoad();

	sceKernelExitDeleteThread(0);
	return 0;
}

namespace {

/* =========================================================================
 * Disc Switch / Reset Game dialogs (0x81008FB8, 0x81009130, 0x81018FB2..0x8101958A)
 * ========================================================================= */

/* 0x81008FB8 */
static __attribute__((noinline)) void Ps1ShowResetGameConfirmDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	const wchar_t *msg = g_compatPlugin->GetString(IDParam(kStrResetGameConfirm));
	if (msg != NULL)
		param.text.assign(msg, sce_paf_wcslen(msg));
	param.layout = SceCommonGuiDialog_92752DE2;
	param.handler = new Ps1ResetGameConfirmHandler();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81009130 */
static __attribute__((noinline)) void Ps1ShowDiscBlockedNoticeDialog(ui::Widget *listItem)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	SceUInt32 msgHash = (g_compatSettings.discBlockMsgType != 0) ? kStrDiscBlockMsg1 : kStrDiscBlockMsg0;
	const wchar_t *msg = g_compatPlugin->GetString(IDParam(msgHash));
	if (msg != NULL)
		param.text.assign(msg, sce_paf_wcslen(msg));
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new Ps1DiscBlockedNoticeHandler(listItem);
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81018FB2 */
static __attribute__((noinline)) void Ps1ShowDiscSwitchConfirmDialog(SceInt32 discIndex,
								     ui::Widget *listItem)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	wchar_t numBuf[32];
	sce_paf_swprintf(numBuf, 32, L"%d", discIndex + 1);
	const wchar_t *fmt = g_compatPlugin->GetString(IDParam(kStrSwitchDiscConfirm));
	param.text = MsgDialogFormat(fmt, numBuf);
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new Ps1DiscSwitchConfirmHandler(discIndex, listItem);
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8101917E */
static __attribute__((noinline)) void Ps1ShowDiscResetConfirmDialog(SceInt32 discIndex,
								    ui::Widget *listItem)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	wchar_t numBuf[32];
	sce_paf_swprintf(numBuf, 32, L"%d", discIndex + 1);
	const wchar_t *fmt = g_compatPlugin->GetString(IDParam(kStrResetDiscConfirm));
	param.text = MsgDialogFormat(fmt, numBuf);
	param.layout = SceCommonGuiDialog_92752DE2;
	param.handler = new Ps1DiscResetConfirmHandler(discIndex, listItem);
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81019494 */
static __attribute__((noinline)) void Ps1OnDiscSwitchIconClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	ui::Widget *topItem = static_cast<ui::Widget *>(userData);
	if (btn == NULL || topItem == NULL)
		return;
	for (SceInt32 i = 0; i < 5; ++i) {
		if (sceClibStrcmp(btn->m_name.m_id.c_str(), s_discIcons[i].buttonName.c_str()) == 0) {
			ui::ListView *lv = static_cast<ui::ListItem *>(topItem)->GetListView();
			if (lv != NULL) {
				Ps1RestoreTopListItemsAlpha(lv);
				lv->m_hit_detect_mode = 0;
				lv->m_hit_detect_b_mode = 0;
			}
			SceInt32 curDisc = (g_compatSettings.discNumber != 0) ? (g_compatSettings.discNumber - 1) : 0;
			if (i != curDisc)
				Ps1ShowDiscSwitchConfirmDialog(i, topItem);
		}
	}
}

/* 0x8101958A */
static __attribute__((noinline)) void Ps1OnDiscResetIconClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	ui::Widget *topItem = static_cast<ui::Widget *>(userData);
	if (btn == NULL || topItem == NULL)
		return;
	for (SceInt32 i = 0; i < 5; ++i) {
		if (sceClibStrcmp(btn->m_name.m_id.c_str(), s_discIcons[i].buttonName.c_str()) == 0) {
			ui::ListView *lv = static_cast<ui::ListItem *>(topItem)->GetListView();
			if (lv != NULL) {
				Ps1RestoreTopListItemsAlpha(lv);
				lv->m_hit_detect_mode = 0;
				lv->m_hit_detect_b_mode = 0;
			}
			Ps1ShowDiscResetConfirmDialog(i, topItem);
		}
	}
}

/* =========================================================================
 * Other Settings & Controller Settings Popups (0x810098FC..0x8100A0AA, 0x8100EED8..0x8100F8E4)
 * ========================================================================= */

/* 0x810134A0 */
static __attribute__((noinline)) void Ps1ControllerModePopupBind(ui::Widget *item,
	SceInt32 index, void *userData)
{
	(void)userData;
	if (item != NULL && s_controllerModeOptions[index].value == (g_compatSettings.controllerMode & 0x7Fu))
		item->SetFocus(0);
}

/* 0x810134D4 */
static __attribute__((noinline)) void Ps1ShowControllerModeAnalogNotice(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	const wchar_t *msg = g_compatPlugin->GetString(IDParam(kStrModeAnalogNotice));
	if (msg != NULL)
		param.text.assign(msg, sce_paf_wcslen(msg));
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new Ps1ControllerModeNoticeHandler();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8101364E */
static __attribute__((noinline)) void Ps1ControllerModePopupClose(SceInt32 selectedIndex,
								  void *userData)
{
	ui::Widget *listItem = static_cast<ui::Widget *>(userData);
	if (listItem == NULL)
		return;
	ui::Widget *valTxt = listItem->FindChild(IDParam("list_item_2nd_text"), 0);
	ui::ListView *lv = static_cast<ui::ListItem *>(listItem)->GetListView();
	if (lv != NULL)
		CompatMenuResetListItemsAlpha(lv);

	if (selectedIndex >= 0 && valTxt != NULL) {
		SetTextFromId(valTxt, s_controllerModeOptions[selectedIndex].labelId);
		SceInt32 val = s_controllerModeOptions[selectedIndex].value;
		g_compatSettings.controllerMode =
			static_cast<SceUInt8>((g_compatSettings.controllerMode & 0x80u) | (val & 0x7Fu));
		if (val == 1)
			Ps1ShowControllerModeAnalogNotice();
	}
}

/* 0x810098FC */
static __attribute__((noinline)) void Ps1OpenControllerModePopup(ui::Widget *listItem)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetBindCallback(&cfg, Ps1ControllerModePopupBind, listItem);
	PopupListViewSetCloseCallback(&cfg, Ps1ControllerModePopupClose, listItem);
	cfg.leftPad = 75.0f;
	cfg.topPad = 250.0f;
	cfg.style = 1;
	cfg.minSize = math::v4(320.0f, 400.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(400.0f, 400.0f, 0.0f, 0.0f);

	vector<wstring> labels;
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_controllerModeOptions[i].value == (g_compatSettings.controllerMode & 0x7Fu))
			cfg.initialSelectIndex = i;
		const wchar_t *ws = CompatGetPluginString(s_controllerModeOptions[i].labelId);
		labels.push_back(wstring(ws != NULL ? ws : L"", ws != NULL ? sce_paf_wcslen(ws) : 0));
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = static_cast<SceInt32>(cfg.legacyLabels.size());
	PopupListViewOpen(cfg, 0, 0);
}

/* 0x8101311C */
static __attribute__((noinline)) void Ps1LeftStickPopupBind(ui::Widget *item,
	SceInt32 index, void *userData)
{
	(void)userData;
	if (item != NULL && s_leftStickOptions[index].value == g_compatSettings.leftStickAssign)
		item->SetFocus(0);
}

/* 0x8101314C */
static __attribute__((noinline)) void Ps1ShowLeftStickNotice(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	const wchar_t *msg = g_compatPlugin->GetString(IDParam(kStrAnalogNotice));
	if (msg != NULL)
		param.text.assign(msg, sce_paf_wcslen(msg));
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new Ps1LeftStickNoticeHandler();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x810132C6 */
static __attribute__((noinline)) void Ps1LeftStickPopupClose(SceInt32 selectedIndex, void *userData)
{
	ui::Widget *listItem = static_cast<ui::Widget *>(userData);
	if (listItem == NULL)
		return;
	ui::Widget *valTxt = listItem->FindChild(IDParam("list_item_2nd_text"), 0);
	ui::ListView *lv = static_cast<ui::ListItem *>(listItem)->GetListView();
	if (lv != NULL)
		Ps1RestoreControllerListItemsAlpha(lv);

	if (selectedIndex >= 0 && valTxt != NULL) {
		SetTextFromId(valTxt, s_leftStickOptions[selectedIndex].labelId);
		scePafWidgetSetFontSize(valTxt, 52.0f, graph::TextStyleAttribute_Point, 0, 0);
		SceInt32 val = s_leftStickOptions[selectedIndex].value;
		g_compatSettings.leftStickAssign = static_cast<SceUInt8>(val);
		if (val == 1)
			Ps1ShowLeftStickNotice();
	}
}

/* 0x81009BB2 */
static __attribute__((noinline)) void Ps1OpenLeftStickPopup(ui::Widget *listItem)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetBindCallback(&cfg, Ps1LeftStickPopupBind, listItem);
	PopupListViewSetCloseCallback(&cfg, Ps1LeftStickPopupClose, listItem);
	cfg.leftPad = 75.0f;
	cfg.topPad = 250.0f;
	cfg.style = 1;
	cfg.minSize = math::v4(320.0f, 400.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(400.0f, 400.0f, 0.0f, 0.0f);
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_leftStickOptions[i].value == g_compatSettings.leftStickAssign) {
			cfg.initialSelectIndex = i;
			break;
		}
	}
	cfg.customItemFactory = new Ps1LeftStickPopupItemFactory();
	cfg.itemCount = 2;
	PopupListViewOpen(cfg, 0, 0);
}

/* 0x81012EE2 */
static __attribute__((noinline)) void Ps1ControllerPortPopupBind(ui::Widget *item,
	SceInt32 index, void *userData)
{
	(void)userData;
	if (item != NULL && index == g_compatSettings.controllerPort)
		item->SetFocus(0);
}

/* 0x81012F00 */
static __attribute__((noinline)) void Ps1ControllerPortPopupClose(SceInt32 selectedIndex,
								  void *userData)
{
	ui::Widget *listItem = static_cast<ui::Widget *>(userData);
	if (listItem == NULL)
		return;
	ui::Widget *valTxt = listItem->FindChild(IDParam("list_item_2nd_text"), 0);
	ui::ListView *lv = static_cast<ui::ListItem *>(listItem)->GetListView();
	if (lv != NULL)
		Ps1RestoreControllerListItemsAlpha(lv);

	if (selectedIndex >= 0 && valTxt != NULL) {
		wchar_t numBuf[32];
		sce_paf_swprintf(numBuf, 32, L"%d", selectedIndex + 1);
		const wchar_t *fmt = CompatGetPluginString(IDParam(kStrControllerPortFmt));
		wstring formatted = MsgDialogFormat(fmt, numBuf);
		static_cast<ui::Text *>(valTxt)->SetString(formatted, 0);
		g_compatSettings.controllerPort = (selectedIndex != 0) ? 1 : 0;
	}
}

/* 0x81009DAA */
static __attribute__((noinline)) void Ps1OpenControllerPortPopup(ui::Widget *listItem)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetBindCallback(&cfg, Ps1ControllerPortPopupBind, listItem);
	PopupListViewSetCloseCallback(&cfg, Ps1ControllerPortPopupClose, listItem);
	cfg.leftPad = 75.0f;
	cfg.topPad = 250.0f;
	cfg.style = 1;
	cfg.minSize = math::v4(320.0f, 400.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(400.0f, 400.0f, 0.0f, 0.0f);
	cfg.initialSelectIndex = (g_compatSettings.controllerPort != 0) ? 1 : 0;

	vector<wstring> labels;
	const wchar_t *fmt = CompatGetPluginString(IDParam(kStrControllerPortFmt));
	for (SceInt32 i = 0; i < 2; ++i) {
		wchar_t numBuf[32];
		sce_paf_swprintf(numBuf, 32, L"%d", i + 1);
		labels.push_back(MsgDialogFormat(fmt, numBuf));
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = static_cast<SceInt32>(cfg.legacyLabels.size());
	PopupListViewOpen(cfg, 0, 0);
}

/* 0x81018C76 */
static __attribute__((noinline)) void Ps1DiscLoadSpeedPopupBind(ui::Widget *item,
	SceInt32 index, void *userData)
{
	(void)userData;
	if (item != NULL && s_discLoadSpeedOptions[index].value == g_compatSettings.discLoadSpeed)
		item->SetFocus(0);
}

/* 0x81018CA6 */
static __attribute__((noinline)) void Ps1ShowFastLoadNotice(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_compatPlugin;
	const wchar_t *msg = g_compatPlugin->GetString(IDParam(kStrFastLoadNotice));
	if (msg != NULL)
		param.text.assign(msg, sce_paf_wcslen(msg));
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new Ps1DiscSpeedNoticeHandler();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81018E20 */
static __attribute__((noinline)) void Ps1DiscLoadSpeedPopupClose(SceInt32 selectedIndex,
								 void *userData)
{
	ui::Widget *listItem = static_cast<ui::Widget *>(userData);
	if (listItem == NULL)
		return;
	ui::Widget *valTxt = listItem->FindChild(IDParam("list_item_2nd_text"), 0);
	ui::ListView *lv = static_cast<ui::ListItem *>(listItem)->GetListView();
	if (lv != NULL)
		Ps1RestoreOtherListItemsAlpha(lv);

	if (selectedIndex >= 0 && valTxt != NULL) {
		SetTextFromId(valTxt, s_discLoadSpeedOptions[selectedIndex].labelId);
		SceInt32 val = s_discLoadSpeedOptions[selectedIndex].value;
		g_compatSettings.discLoadSpeed = static_cast<SceUInt8>(val);
		if (val == 1)
			Ps1ShowFastLoadNotice();
	}
}

/* 0x8100EED8 */
static __attribute__((noinline)) void Ps1OpenDiscLoadSpeedPopup(ui::Widget *listItem)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetBindCallback(&cfg, Ps1DiscLoadSpeedPopupBind, listItem);
	PopupListViewSetCloseCallback(&cfg, Ps1DiscLoadSpeedPopupClose, listItem);
	cfg.topPad = 250.0f;
	cfg.style = 1;
	cfg.minSize = math::v4(250.0f, 400.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(400.0f, 400.0f, 0.0f, 0.0f);

	vector<wstring> labels;
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_discLoadSpeedOptions[i].value == g_compatSettings.discLoadSpeed)
			cfg.initialSelectIndex = i;
		const wchar_t *ws = CompatGetPluginString(s_discLoadSpeedOptions[i].labelId);
		labels.push_back(wstring(ws != NULL ? ws : L"", ws != NULL ? sce_paf_wcslen(ws) : 0));
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = static_cast<SceInt32>(cfg.legacyLabels.size());
	PopupListViewOpen(cfg, 0, 0);
}

/* 0x81018ABA */
static __attribute__((noinline)) void Ps1VolumePopupBind(ui::Widget *item,
	SceInt32 index, void *userData)
{
	(void)userData;
	if (item != NULL && s_volumeOptions[index].value == g_compatSettings.volume)
		item->SetFocus(0);
}

/* 0x81018AEC */
static __attribute__((noinline)) void Ps1VolumePopupClose(SceInt32 selectedIndex, void *userData)
{
	ui::Widget *listItem = static_cast<ui::Widget *>(userData);
	if (listItem == NULL)
		return;
	ui::Widget *valTxt = listItem->FindChild(IDParam("list_item_2nd_text"), 0);
	ui::ListView *lv = static_cast<ui::ListItem *>(listItem)->GetListView();
	if (lv != NULL)
		Ps1RestoreOtherListItemsAlpha(lv);

	if (selectedIndex >= 0 && valTxt != NULL) {
		SetTextFromId(valTxt, s_volumeOptions[selectedIndex].labelId);
		g_compatSettings.volume = static_cast<SceUInt8>(s_volumeOptions[selectedIndex].value);
	}
}

/* 0x8100F184 */
static __attribute__((noinline)) void Ps1OpenVolumePopup(ui::Widget *listItem)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetBindCallback(&cfg, Ps1VolumePopupBind, listItem);
	PopupListViewSetCloseCallback(&cfg, Ps1VolumePopupClose, listItem);
	cfg.topPad = 180.0f;
	cfg.style = 1;
	cfg.minSize = math::v4(250.0f, 400.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(400.0f, 400.0f, 0.0f, 0.0f);

	vector<wstring> labels;
	for (SceInt32 i = 0; i < 3; ++i) {
		if (s_volumeOptions[i].value == g_compatSettings.volume)
			cfg.initialSelectIndex = i;
		const wchar_t *ws = CompatGetPluginString(s_volumeOptions[i].labelId);
		labels.push_back(wstring(ws != NULL ? ws : L"", ws != NULL ? sce_paf_wcslen(ws) : 0));
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = static_cast<SceInt32>(cfg.legacyLabels.size());
	PopupListViewOpen(cfg, 0, 0);
}

/* 0x81017298 */
static __attribute__((noinline)) void Ps1ScreenModePopupBind(ui::Widget *item,
	SceInt32 index, void *userData)
{
	(void)userData;
	if (item == NULL)
		return;
	ui::Widget *check = g_compatPlugin->CreateWidget(
		item->m_parent, ui::Plane::TypeName(),
		IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
	if (check == NULL)
		return;
	check->SetAlign(1, 0, 0, NULL);
	intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(kTexCheckMark));
	if (tex.get() != NULL) {
		check->SetSize(math::v4(static_cast<float>(tex->GetWidth()),
			static_cast<float>(tex->GetHeight()), 0.0f, 0.0f),
			NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		static_cast<ui::Plane *>(check)->SetTexture(tex, 0, 0);
	}
	check->SetPos(math::v4(-180.0f, 0.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	SceBool isCurrent = (s_screenModeOptions[index].value == g_compatSettings.screenMode);
	if (isCurrent)
		item->SetFocus(0);
	check->SetMetaAlpha(isCurrent ? 1.0f : 0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
}

/* 0x810186C8 */
static __attribute__((noinline)) void Ps1ScreenModePopupSelect(SceInt32 selectedIndex,
	const PopupListItemData *itemData, void *userData)
{
	(void)itemData;
	(void)userData;
	SceInt32 newMode = s_screenModeOptions[selectedIndex].value;
	ui::ListView *lv = PopupListViewGetListView(0);
	if (newMode != g_compatSettings.screenMode && lv != NULL) {
		for (SceInt32 i = 0; i < 5; ++i) {
			if (s_screenModeOptions[i].value == g_compatSettings.screenMode) {
				ui::ListItem *oldItem = lv->GetListItem(0, i);
				if (oldItem != NULL) {
					ui::Widget *chk = oldItem->FindChild(IDParam("checkmark_image"), 0);
					if (chk != NULL)
						chk->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
				}
				break;
			}
		}
		ui::ListItem *newItem = lv->GetListItem(0, selectedIndex);
		if (newItem != NULL) {
			ui::Widget *chk = newItem->FindChild(IDParam("checkmark_image"), 0);
			if (chk != NULL)
				chk->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
		}
		if (newMode != 4) {
			g_compatSettings.screenMode = static_cast<SceUInt8>(newMode);
			g_compatConfig.cbSetScreenMode(newMode, g_compatSettings.bilinearFilter, NULL, NULL);
		}
	}
	if (newMode == 4) {
		g_compatSettings.screenMode = 4;
		g_compatConfig.cbSetScreenMode(4, g_compatSettings.bilinearFilter, NULL, NULL);
		Ps1OpenCustomScreenEditor(g_compatMenuRoot);
	}
}

/* 0x810188FA */
static __attribute__((noinline)) void Ps1OnScreenModePopupClose(SceInt32 selectedIndex, void *userData)
{
	(void)selectedIndex;
	g_compatMenuRoot->FadeTopPageWidgets(false);
	Ps1RestoreBackgroundPlane(g_compatMenuRoot);

	ui::Widget *listItem = static_cast<ui::Widget *>(userData);
	if (listItem == NULL)
		return;
	ui::ListView *lv = static_cast<ui::ListItem *>(listItem)->GetListView();
	if (lv != NULL)
		Ps1RestoreOtherListItemsAlpha(lv);

	ui::Widget *valTxt = listItem->FindChild(IDParam("list_item_2nd_text"), 0);
	if (valTxt != NULL) {
		for (SceInt32 i = 0; i < 5; ++i) {
			if (s_screenModeOptions[i].value == g_compatSettings.screenMode) {
				SetTextFromId(valTxt, s_screenModeOptions[i].labelId);
				break;
			}
		}
	}
}

/* 0x81018AA4 */
static __attribute__((noinline)) void Ps1ScreenModePopupCloseGuard(SceInt32 selectedIndex,
								   void *userData)
{
	if (g_compatMenuRoot->m_customScreenGroup == NULL)
		Ps1OnScreenModePopupClose(selectedIndex, userData);
}

/* 0x8100F430 */
static __attribute__((noinline)) void Ps1OpenScreenModePopup(ui::Widget *listItem)
{
	g_compatMenuRoot->m_screenModeListItem = listItem;
	g_compatMenuRoot->FadeTopPageWidgets(true);
	Ps1DimBackgroundPlane(g_compatMenuRoot);

	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetBindCallback(&cfg, Ps1ScreenModePopupBind, listItem);
	PopupListViewSetCloseCallback(&cfg, Ps1ScreenModePopupCloseGuard, listItem);
	PopupListViewSetSelectCallback(&cfg, Ps1ScreenModePopupSelect, listItem);
	cfg.leftPad = 100.0f;
	cfg.minSize = math::v4(400.0f, 300.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(400.0f, 540.0f, 0.0f, 0.0f);
	const wchar_t *title = CompatGetPluginString(IDParam(kStrScreenMode));
	if (title != NULL)
		cfg.titleText.assign(title, sce_paf_wcslen(title));
	cfg.alignX = 2;
	cfg.position = math::v4(280.0f, 250.0f, 0.0f, 0.0f);

	vector<wstring> labels;
	for (SceInt32 i = 0; i < 5; ++i) {
		const wchar_t *ws = CompatGetPluginString(s_screenModeOptions[i].labelId);
		labels.push_back(wstring(ws != NULL ? ws : L"", ws != NULL ? sce_paf_wcslen(ws) : 0));
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = static_cast<SceInt32>(cfg.legacyLabels.size());
	g_compatMenuRoot->m_screenModePopupId = PopupListViewOpen(cfg, 0, 0);

	ui::ListView *lv = PopupListViewGetListView(0);
	if (lv != NULL && lv->m_parent != NULL && lv->m_parent->m_parent != NULL)
		lv->m_parent->m_parent->SetMetaAlpha(0.9f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

/* =========================================================================
 * Custom Button Assign Popup (0x8100F8E6, 0x8101240A, 0x810127A2)
 * ========================================================================= */

/* 0x8101240A */
static __attribute__((noinline)) void Ps1CustomButtonChoicePopupBind(ui::Widget *item,
	SceInt32 index, void *userData)
{
	if (item == NULL)
		return;
	SceInt32 settingIdx = reinterpret_cast<SceInt32>(userData);
	SceInt32 choiceVal = s_customButtonChoices[index].value;
	if (choiceVal == g_compatSettings.customButtons[settingIdx])
		item->SetFocus(0);

	if (choiceVal == 17 || choiceVal == 18) {
		ui::Widget *host = item->m_parent;
		ui::Widget *icon = g_compatPlugin->CreateWidget(
			host, ui::Plane::TypeName(),
			IDParam("Custom_L1R1_L2R2"), IDParam("style_plane_check_mark"));
		if (icon == NULL)
			return;
		icon->SetAlign(1, 0, 0, NULL);
		intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(
			IDParam(choiceVal == 17 ? "tex_l1_Plus_r1" : "tex_l2_Plus_r2"));
		icon->SetSize(math::v4(100.0f, 22.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		static_cast<ui::Plane *>(icon)->SetTexture(tex, 0, 0);
		icon->m_hit_detect_mode = 2;
		icon->m_hit_detect_b_mode = 2;
		icon->SetPos(math::v4(-115.0f, 0.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		icon->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
	}
}

/* 0x810127A2 */
static __attribute__((noinline)) void Ps1CustomButtonChoicePopupClose(SceInt32 selectedIndex,
								      void *userData)
{
	ui::ListItem *listItem = static_cast<ui::ListItem *>(userData);
	if (listItem == NULL || selectedIndex < 0)
		return;

	SceInt32 rowIdx = listItem->GetCellIndex();
	ui::Widget *valTxt = listItem->FindChild(IDParam("list_item_2nd_text"), 0);
	ui::Widget *valPlane = listItem->FindChild(IDParam("list_item_2nd_plane"), 0);
	if (valTxt == NULL || valPlane == NULL)
		return;

	math::v2 textSize(0.0f, 0.0f);
	static_cast<ui::Text *>(valTxt)->GetBounds(textSize);
	valTxt->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	math::v4 pos = valTxt->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	pos.set_x(pos.extract_x() + textSize.extract_x() * 0.5f);
	valTxt->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	SceInt32 choiceVal = s_customButtonChoices[selectedIndex].value;
	if (choiceVal == 16) {
		static_cast<ui::Text *>(valTxt)->SetLayoutAttribute(static_cast<graph::TextLayoutAttribute>(1), 1);
		scePafWidgetSetFontSize(valTxt, 22.0f, graph::TextStyleAttribute_Point, 0, 0);
	} else {
		scePafWidgetSetFontSize(valTxt, 64.0f, graph::TextStyleAttribute_Point, 0, 0);
	}

	if (choiceVal == 17 || choiceVal == 18) {
		intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(
			IDParam(choiceVal == 17 ? "tex_l1_Plus_r1" : "tex_l2_Plus_r2"));
		if (tex.get() != NULL) {
			valPlane->SetSize(math::v4(static_cast<float>(tex->GetWidth()),
				static_cast<float>(tex->GetHeight()), 0.0f, 0.0f),
				NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			static_cast<ui::Plane *>(valPlane)->SetTexture(tex, 0, 0);
		}
		valPlane->Show(0xff, NULL, NULL, 0.0f);
	} else {
		valPlane->Hide(0xff, NULL, NULL, 0.0f);
	}

	SetTextFromId(valTxt, s_customButtonChoices[selectedIndex].labelId);
	valTxt->AddEventListener(0x100004,
		new ui::EventCBListener(Ps1OnCustomRowSecondTextLayout, listItem), 1);

	SceInt32 settingIdx = s_customButtonRows[rowIdx].settingIndex;
	if (settingIdx >= 10 && settingIdx <= 17 &&
	    g_compatSettings.customButtons[settingIdx] == 16 &&
	    s_customAnalogNoticeShown == 0) {
		s_customAnalogNoticeShown = 1;
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = g_compatPlugin;
		const wchar_t *msg = g_compatPlugin->GetString(IDParam(kStrCustomStickNotice));
		if (msg != NULL)
			param.text.assign(msg, sce_paf_wcslen(msg));
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new Ps1CustomStickNoticeHandler(listItem);
		SceCommonGuiDialog_CCFCD9A6(&param);
	}

	g_compatSettings.customButtons[settingIdx] = static_cast<SceUInt8>(choiceVal);
}

/* 0x8100F8E6 */
static __attribute__((noinline)) void Ps1OnCustomButtonRowClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	ui::Widget *listItem = (btn != NULL) ? btn->m_parent : NULL;
	if (listItem == NULL)
		return;
	SceInt32 rowIdx = static_cast<ui::ListItem *>(listItem)->GetCellIndex();
	SceInt32 settingIdx = s_customButtonRows[rowIdx].settingIndex;

	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetBindCallback(&cfg, Ps1CustomButtonChoicePopupBind,
		reinterpret_cast<void *>(settingIdx));
	PopupListViewSetCloseCallback(&cfg, Ps1CustomButtonChoicePopupClose, listItem);
	cfg.topPad = 350.0f;
	cfg.style = 1;
	cfg.minSize = math::v4(350.0f, 300.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(350.0f, 300.0f, 0.0f, 0.0f);

	vector<wstring> labels;
	for (SceInt32 i = 0; i < 19; ++i) {
		if (s_customButtonChoices[i].value == g_compatSettings.customButtons[settingIdx])
			cfg.initialSelectIndex = i;
		const wchar_t *ws = CompatGetPluginString(s_customButtonChoices[i].labelId);
		labels.push_back(wstring(ws != NULL ? ws : L"", ws != NULL ? sce_paf_wcslen(ws) : 0));
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = static_cast<SceInt32>(cfg.legacyLabels.size());
	PopupListViewOpen(cfg, 0, 0);
}

/* =========================================================================
 * Touch Screen & Rear Touch Pad Getters/Setters & Popups
 * ========================================================================= */

/* 0x8100A0AA */
static __attribute__((noinline)) SceInt32 Ps1GetBackTouchAssign(SceInt32 zone)
{
	switch (zone) {
	case 0: return g_compatSettings.backTouchTopLeft;
	case 1: return g_compatSettings.backTouchTopRight;
	case 2: return g_compatSettings.backTouchBottomLeft;
	case 3: return g_compatSettings.backTouchBottomRight;
	default: return 0;
	}
}

/* 0x81016500 */
static __attribute__((noinline)) SceInt32 Ps1SetBackTouchAssign(SceInt32 zone, SceUInt32 val)
{
	if (val <= 16u) {
		switch (zone) {
		case 0: g_compatSettings.backTouchTopLeft = static_cast<SceUInt8>(val); break;
		case 1: g_compatSettings.backTouchTopRight = static_cast<SceUInt8>(val); break;
		case 2: g_compatSettings.backTouchBottomLeft = static_cast<SceUInt8>(val); break;
		case 3: g_compatSettings.backTouchBottomRight = static_cast<SceUInt8>(val); break;
		default: break;
		}
	}
	return 0;
}

/* 0x8100B8EA */
static __attribute__((noinline)) SceInt32 Ps1GetFrontTouchAssign(SceInt32 zone)
{
	switch (zone) {
	case 0: return g_compatSettings.touchTopLeft;
	case 1: return g_compatSettings.touchTopRight;
	case 2: return g_compatSettings.touchBottomLeft;
	case 3: return g_compatSettings.touchBottomRight;
	default: return 0;
	}
}

/* 0x810159A8 */
static __attribute__((noinline)) SceInt32 Ps1SetFrontTouchAssign(SceInt32 zone, SceUInt32 val)
{
	if (val <= 16u) {
		switch (zone) {
		case 0: g_compatSettings.touchTopLeft = static_cast<SceUInt8>(val); break;
		case 1: g_compatSettings.touchTopRight = static_cast<SceUInt8>(val); break;
		case 2: g_compatSettings.touchBottomLeft = static_cast<SceUInt8>(val); break;
		case 3: g_compatSettings.touchBottomRight = static_cast<SceUInt8>(val); break;
		default: break;
		}
	}
	return 0;
}

/* 0x81013E06 */
static __attribute__((noinline)) SceInt32 Ps1FindFrontTouchZoneFromEntry(PageHistoryEntry *entry)
{
	if (entry == NULL || entry->extraWidgetA == NULL)
		return -1;
	for (SceInt32 i = 0; i < 4; ++i) {
		if (sceClibStrcmp(entry->extraWidgetA->m_name.m_id.c_str(),
				  s_frontTouchZones[i].targetName.c_str()) == 0)
			return s_frontTouchZones[i].zoneIndex;
	}
	return -1;
}

/* 0x81010660 */
static __attribute__((noinline)) void Ps1CreateBackTouchCheckmark(SceInt32 optIndex,
								  PageHistoryEntry *entry)
{
	if (entry == NULL || entry->extraWidgetB == NULL)
		return;
	ui::Widget *clip = FindTypedChild(entry->extraWidgetB, "popup_list_view_clip_area", ui::Plane::TypeName());
	if (clip == NULL)
		return;

	ui::Widget *chk = g_compatPlugin->CreateWidget(
		clip, ui::Plane::TypeName(),
		IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
	if (chk == NULL)
		return;

	chk->m_hit_detect_mode = 2;
	chk->m_hit_detect_b_mode = 2;
	chk->SetAlign(1, 0, 0, NULL);
	intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(kTexCheckMark));
	if (tex.get() != NULL) {
		chk->SetSize(math::v4(static_cast<float>(tex->GetWidth()),
			static_cast<float>(tex->GetHeight()), 0.0f, 0.0f),
			NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		static_cast<ui::Plane *>(chk)->SetTexture(tex, 0, 0);
	}
	const Ps1TouchAssignOption &opt = s_backTouchOptions[optIndex];
	chk->SetPos(math::v4(opt.checkX, opt.checkY, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	ui::Widget *btn = FindTypedChild(entry->extraWidgetB, opt.buttonName.c_str(), ui::Button::TypeName());
	if (btn != NULL)
		btn->SetParent(btn->m_parent, NULL, 6);
}

/* 0x8101654A */
static __attribute__((noinline)) void Ps1MoveBackTouchCheckmark(SceInt32 optIndex,
								PageHistoryEntry *entry)
{
	if (entry == NULL || entry->extraWidgetB == NULL)
		return;
	ui::Widget *chk = FindTypedChild(entry->extraWidgetB, "checkmark_image", ui::Plane::TypeName());
	if (chk == NULL)
		return;
	const Ps1TouchAssignOption &opt = s_backTouchOptions[optIndex];
	chk->SetPos(math::v4(opt.checkX, opt.checkY, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	ui::Widget *btn = FindTypedChild(entry->extraWidgetB, opt.buttonName.c_str(), ui::Button::TypeName());
	if (btn != NULL)
		btn->SetParent(btn->m_parent, NULL, 6);
}

/* 0x81017280 */
static __attribute__((noinline)) void Ps1OnBackTouchPopupTimerClose(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL && entry->extraWidgetB != NULL)
		entry->extraWidgetB->SetTimerListener(0x01000002, -1.0f, NULL);
	PopupListViewPopTo(0);
}

/* 0x8101686E */
static __attribute__((noinline)) void Ps1OnBackTouchOptionClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL || btn == NULL)
		return;

	SceInt32 zone = g_compatMenuRoot->m_backTouchZone;
	SceInt32 chosenVal = -1;
	SceInt32 optIdx = -1;
	for (SceInt32 i = 0; i < 7; ++i) {
		if (sceClibStrcmp(btn->m_name.m_id.c_str(), s_backTouchOptions[i].buttonName.c_str()) == 0) {
			chosenVal = s_backTouchOptions[i].assignValue;
			optIdx = i;
			break;
		}
	}
	if (optIdx >= 0)
		Ps1MoveBackTouchCheckmark(optIdx, entry);

	SceInt32 prevVal = Ps1GetBackTouchAssign(zone);
	Ps1SetBackTouchAssign(zone, static_cast<SceUInt32>(chosenVal));

	if (entry->widget != NULL && chosenVal >= 0) {
		for (SceInt32 z = 0; z < 4; ++z) {
			if (s_backTouchZones[z].zoneIndex == zone) {
				ui::Widget *txt = FindTypedChild(entry->widget,
					s_backTouchZones[z].textName.c_str(), ui::Text::TypeName());
				if (txt != NULL) {
					if (chosenVal == 0) {
						if (prevVal != 0) {
							math::v4 pos = txt->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
							pos.set_y(pos.extract_y() + 8.0f);
							txt->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
						}
					} else if (chosenVal >= 11 && chosenVal <= 16) {
						if (prevVal == 0) {
							math::v4 pos = txt->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
							pos.set_y(pos.extract_y() - 8.0f);
							txt->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
						}
					}
					scePafWidgetSetFontSize(txt, 52.0f, graph::TextStyleAttribute_Point, 0, 0);
					SetTextFromId(txt, s_touchAssignLabels[chosenVal]);
				}
				break;
			}
		}
	}

	if (entry->extraWidgetB != NULL) {
		entry->extraWidgetB->SetTimerListener(0x01000002, 150.0f,
			new ui::EventCBListener(Ps1OnBackTouchPopupTimerClose, entry));
	} else {
		PopupListViewPopTo(0);
	}
}

/* 0x81016CAC */
static __attribute__((noinline)) void Ps1OnBackTouchPopupClose(SceInt32 selectedIndex, void *userData)
{
	(void)selectedIndex;
	if (s_ps1BackTouchListenerRaw != NULL)
		s_ps1BackTouchListenerRaw->m_popupActive = 0;

	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL)
		return;
	if (entry->extraWidgetB != NULL) {
		ui::Widget *chk = FindTypedChild(entry->extraWidgetB, "checkmark_image", ui::Plane::TypeName());
		if (chk != NULL)
			chk->DestroyWidget();
	}

	if (entry->widget != NULL) {
		for (SceInt32 i = 0; i < 4; ++i) {
			ui::Widget *txt = FindTypedChild(entry->widget,
				s_backTouchZones[i].textName.c_str(), ui::Text::TypeName());
			if (txt != NULL)
				txt->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			ui::Widget *plane = FindTypedChild(entry->widget,
				s_backTouchZones[i].targetName.c_str(), ui::Plane::TypeName());
			if (plane != NULL)
				plane->Hide(0xff, NULL, NULL, 0.0f);
		}
		ui::Widget *info = FindTypedChild(entry->widget, "touch_select_base_info_text", ui::Text::TypeName());
		if (info != NULL)
			info->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

/* 0x81017260 */
static __attribute__((noinline)) void Ps1OnBackTouchEnterAnimDone(Timer *timer,
	ui::AnimListener *listener, void *widget, void *userData, void *opt)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)userData;
	(void)opt;
	g_compatMenuRoot->m_backTouchPopupId = -1;
	inputdevice::AddInputListener(g_ps1CustomInputListener);
}

/* 0x81016396 */
static __attribute__((noinline)) void Ps1OnBackTouchOkButton(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	inputdevice::DelInputListener(g_ps1CustomInputListener);
	if (g_compatMenuRoot->m_backTouchPopupId >= 0) {
		PopupListViewPopTo(g_compatMenuRoot->m_backTouchPopupId);
		g_compatMenuRoot->m_backTouchPopupId = -1;
	}
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL && entry->prevListView != NULL)
		Ps1RestoreControllerListItemsAlpha(static_cast<ui::ListView *>(entry->prevListView));

	PspMenuShowHidePrevListView(g_compatMenuRoot, 0);
	g_compatMenuRoot->PopPageWithAnimation(entry);
	PspMenuClosePageById(g_compatMenuRoot, entry->pageId);
}

/* 0x81010B9A */
static __attribute__((noinline)) void Ps1OpenBackTouchAssignPopup(PageHistoryEntry *entry)
{
	if (entry == NULL)
		return;

	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetCloseCallback(&cfg, Ps1OnBackTouchPopupClose, entry);
	cfg.style = 3;
	cfg.minSize = math::v4(450.0f, 416.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(450.0f, 416.0f, 0.0f, 0.0f);

	SceInt32 zone = g_compatMenuRoot->m_backTouchZone;
	for (SceInt32 i = 0; i < 4; ++i) {
		if (entry->widget != NULL && i == zone) {
			ui::Widget *anchor = FindTypedChild(entry->widget,
				s_backTouchZones[i].textName.c_str(), ui::Text::TypeName());
			if (anchor != NULL)
				cfg.anchorWidget = anchor;
			break;
		}
	}

	vector<PopupListItemData> items;
	PopupListItemData dummyItem;
	dummyItem.disabled = true;
	string spaceStr(" ");
	dummyItem.label = Utf8ToWstring(spaceStr);
	items.push_back(dummyItem);
	cfg.items = items;

	g_compatMenuRoot->m_backTouchPopupId = PopupListViewOpen(cfg, 0, 0);
	ui::ListView *lv = PopupListViewGetListView(0);
	if (lv == NULL)
		return;

	lv->EnableFocusEvent(false);
	ui::ListItem *cell = lv->GetListItem(0, 0);
	if (cell != NULL) {
		cell->Hide(0xff, NULL, NULL, 0.0f);
		cell->m_hit_detect_mode = 3;
		cell->m_hit_detect_b_mode = 3;
	}
	entry->extraWidgetB = lv->m_parent;
	SceInt32 curAssign = Ps1GetBackTouchAssign(zone);

	if (entry->widget != NULL) {
		for (SceInt32 i = 0; i < 4; ++i) {
			ui::Widget *txt = FindTypedChild(entry->widget,
				s_backTouchZones[i].textName.c_str(), ui::Text::TypeName());
			ui::Widget *plane = FindTypedChild(entry->widget,
				s_backTouchZones[i].targetName.c_str(), ui::Plane::TypeName());
			if (i == zone) {
				if (txt != NULL)
					txt->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
				if (plane != NULL)
					plane->Show(0xff, NULL, NULL, 0.0f);
			} else {
				if (txt != NULL)
					txt->SetMetaAlpha(0.3f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
				if (plane != NULL)
					plane->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
		ui::Widget *info = FindTypedChild(entry->widget, "touch_select_base_info_text", ui::Text::TypeName());
		if (info != NULL)
			info->SetMetaAlpha(0.3f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}

	if (entry->extraWidgetB == NULL)
		return;

	/* Position popup box toward the opposite quadrant */
	math::v4 popupPos = entry->extraWidgetB->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	float sx = (zone == 0 || zone == 2) ? -1.0f : 1.0f;
	float sy = (zone <= 1) ? 1.0f : -1.0f;
	popupPos.set_x(((450.0f + 14.0f) * 0.5f) * sx);
	popupPos.set_y(((416.0f + 14.0f) * 0.5f) * sy);
	entry->extraWidgetB->SetPos(popupPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(entry->extraWidgetB,
		IDParam("popup_list_view_ps1_back_touch_pad_menu_template"), tplParam);

	ui::Widget *guideTxt = FindTypedChild(entry->extraWidgetB,
		"touch_select_menu_info_text", ui::Text::TypeName());
	if (guideTxt != NULL)
		SetTextFromHash(guideTxt, kStrTouchPopupGuide);

	for (SceInt32 i = 0; i < 7; ++i) {
		const Ps1TouchAssignOption &opt = s_backTouchOptions[i];
		ui::Widget *btn = FindTypedChild(entry->extraWidgetB,
			opt.buttonName.c_str(), ui::Button::TypeName());
		if (btn == NULL)
			continue;

		if (!opt.texName.empty()) {
			intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(opt.texName));
			static_cast<ui::Button *>(btn)->SetTexture(tex, 0, 0);
			static_cast<ui::Button *>(btn)->SetTexture(tex, 68, 0);
		} else {
			ui::Widget *notAssignTxt = FindTypedChild(entry->extraWidgetB,
				"touch_select_menu_not_assign_text", ui::Text::TypeName());
			if (notAssignTxt != NULL)
				SetTextFromId(notAssignTxt, opt.labelId);
		}

		btn->SetName(opt.buttonName.c_str());

		bool enabled = true;
		SceInt32 rel = opt.assignValue - 11;
		if (rel == 0 || rel == 2 || rel == 4)
			enabled = (zone == 0 || zone == 2);
		else if (rel == 1 || rel == 3 || rel == 5)
			enabled = (zone == 1 || zone == 3);

		if (enabled) {
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(Ps1OnBackTouchOptionClick, entry), 1);
		} else {
			btn->SetMetaAlpha(0.3f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}

		if (opt.focusShapeKind == 8) {
			ui::FocusShape shape;
			math::v4 btnSz = *btn->GetSize(0);
			shape.m_size = math::v2(btnSz.extract_x() + 10.0f, btnSz.extract_y() - 10.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_LR"));
			ScePafWidget_13B246E0(btn, &shape);
		}

		if (curAssign == opt.assignValue) {
			Ps1CreateBackTouchCheckmark(i, entry);
			btn->SetFocus(0);
		}
	}
}

/* 0x8100A0F0 */
static __attribute__((noinline)) void Ps1OpenBackTouchPage(CompatMenuRoot *root,
							   const string &pageId)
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

	PageHistoryEntry *entry = new PageHistoryEntry(scene, pageId.c_str());
	if (entry != NULL)
		root->m_pageStack->Push(entry);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_header_template"), tplParam);
	if (entry != NULL)
		entry->headerPlane = FindTypedChild(scene, "plane_top_menu_header", ui::Plane::TypeName());

	ui::Widget *closeBtn = FindTypedChild(scene, "button_close_psp_menu", ui::Button::TypeName());
	if (closeBtn != NULL) {
		closeBtn->Hide(0xff, NULL, NULL, 0.0f);
		closeBtn->m_hit_detect_mode = 3;
		closeBtn->m_hit_detect_b_mode = 3;
	}

	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_footer_template"), tplParam);
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_ps1_back_touch_screen_menu_template"), tplParam);

	ui::Widget *rightImg = FindTypedChild(scene, "plane_back_touch_r", ui::Plane::TypeName());
	if (rightImg != NULL) {
		intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(kTexBackTouchRight));
		static_cast<ui::Plane *>(rightImg)->SetTexture(tex, 0, 0);
		rightImg->SetRot(math::v4(0.0f, kPi, 0.0f, 0.0f), 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
		rightImg->SetParent(rightImg->m_parent, NULL, 5);
	}

	for (SceInt32 i = 0; i < 4; ++i) {
		ui::Widget *txt = FindTypedChild(scene, s_backTouchZones[i].textName.c_str(), ui::Text::TypeName());
		if (txt != NULL) {
			SceInt32 assignVal = Ps1GetBackTouchAssign(s_backTouchZones[i].zoneIndex);
			if (assignVal == 0) {
				math::v4 pos = txt->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				pos.set_y(pos.extract_y() + 8.0f);
				txt->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			}
			scePafWidgetSetFontSize(txt, 60.0f, graph::TextStyleAttribute_Point, 0, 0);
			SetTextFromId(txt, s_touchAssignLabels[assignVal]);
		}
		ui::Widget *hl = FindTypedChild(scene, s_backTouchZones[i].targetName.c_str(), ui::Plane::TypeName());
		if (hl != NULL)
			hl->Hide(0xff, NULL, NULL, 0.0f);
	}

	ui::Widget *titleTxt = FindTypedChild(scene, "text_back_touch_menu_title", ui::Text::TypeName());
	if (titleTxt != NULL)
		SetTextFromHash(titleTxt, kStrBackTouchPad);

	ui::Widget *infoTxt = FindTypedChild(scene, "touch_select_base_info_text", ui::Text::TypeName());
	if (infoTxt != NULL)
		SetTextFromHash(infoTxt, kStrBackTouchGuide);

	ui::Widget *okBtn = FindTypedChild(scene, "touch_select_base_ok_button", ui::Button::TypeName());
	if (okBtn != NULL) {
		ui::Widget *okTxt = FindTypedChild(okBtn, "touch_select_ok_text", ui::Text::TypeName());
		if (okTxt != NULL)
			SetTextFromHash(okTxt, kStrOkLabel);
		okBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnBackTouchOkButton, entry), 1);
	}

	ui::Widget *backBtn = FindTypedChild(scene, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL)
		backBtn->Hide(0xff, NULL, NULL, 0.0f);

	if (entry != NULL && prevEntry->widget != NULL)
		entry->prevListView = FindTypedChild(prevEntry->widget, "list_view_top_menu", ui::ListView::TypeName());

	root->PushWidgetToFurl(scene, string("plane_touch_screen_area"));

	Ps1BackTouchInputListener *rawListener = new Ps1BackTouchInputListener(
		scene->m_env, entry);
	s_ps1BackTouchListenerRaw = rawListener;
	g_ps1CustomInputListener = common::SharedPtr<inputdevice::InputListener>(rawListener);

	ui::Widget *newHdr = FindTypedChild(scene, "plane_top_menu_header", ui::Plane::TypeName());
	if (newHdr != NULL) {
		newHdr->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		math::v4 hdrPos = newHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		hdrPos.set_x(60.0f);
		newHdr->SetPos(hdrPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		newHdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		hdrPos.set_x(0.0f);
		newHdr->SetPos(hdrPos, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_MOVE, 0, 0.0f, Ps1OnBackTouchEnterAnimDone, NULL);
	}

	ui::Widget *oldHdr = FindTypedChild(prevEntry->widget, "plane_top_menu_header", ui::Plane::TypeName());
	if (oldHdr != NULL) {
		oldHdr->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		math::v4 oldPos = oldHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		oldPos.set_x(-60.0f);
		oldHdr->SetPos(oldPos, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	if (prevEntry->closeButton != NULL)
		prevEntry->closeButton->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	if (prevEntry->backButton != NULL)
		prevEntry->backButton->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	if (entry != NULL && entry->prevListView != NULL)
		entry->prevListView->Hide(0xff, NULL, NULL, 0.0f);
}

/* 0x810138CE */
static __attribute__((noinline)) void Ps1CreateFrontTouchCheckmark(SceInt32 optIndex,
								   PageHistoryEntry *entry)
{
	if (entry == NULL || entry->extraWidgetB == NULL)
		return;
	ui::Widget *clip = FindTypedChild(entry->extraWidgetB, "popup_list_view_clip_area", ui::Plane::TypeName());
	if (clip == NULL)
		return;

	ui::Widget *chk = g_compatPlugin->CreateWidget(
		clip, ui::Plane::TypeName(),
		IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
	if (chk == NULL)
		return;

	chk->m_hit_detect_mode = 2;
	chk->m_hit_detect_b_mode = 2;
	chk->SetAlign(1, 0, 0, NULL);
	intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(kTexCheckMark));
	if (tex.get() != NULL) {
		chk->SetSize(math::v4(static_cast<float>(tex->GetWidth()),
			static_cast<float>(tex->GetHeight()), 0.0f, 0.0f),
			NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		static_cast<ui::Plane *>(chk)->SetTexture(tex, 0, 0);
	}
	const Ps1TouchAssignOption &opt = s_frontTouchOptions[optIndex];
	chk->SetPos(math::v4(opt.checkX, opt.checkY, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	ui::Widget *btn = FindTypedChild(entry->extraWidgetB, opt.buttonName.c_str(), ui::Button::TypeName());
	if (btn != NULL)
		btn->SetParent(btn->m_parent, NULL, 6);
}

/* 0x810159F2 */
static __attribute__((noinline)) void Ps1MoveFrontTouchCheckmark(SceInt32 optIndex,
								 PageHistoryEntry *entry)
{
	if (entry == NULL || entry->extraWidgetB == NULL)
		return;
	ui::Widget *chk = FindTypedChild(entry->extraWidgetB, "checkmark_image", ui::Plane::TypeName());
	if (chk == NULL)
		return;
	const Ps1TouchAssignOption &opt = s_frontTouchOptions[optIndex];
	chk->SetPos(math::v4(opt.checkX, opt.checkY, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	ui::Widget *btn = FindTypedChild(entry->extraWidgetB, opt.buttonName.c_str(), ui::Button::TypeName());
	if (btn != NULL)
		btn->SetParent(btn->m_parent, NULL, 6);
}

/* 0x8101637E */
static __attribute__((noinline)) void Ps1OnFrontTouchPopupTimerClose(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL && entry->extraWidgetB != NULL)
		entry->extraWidgetB->SetTimerListener(0x01000002, -1.0f, NULL);
	PopupListViewPopTo(0);
}

/* 0x81015D16 */
static __attribute__((noinline)) void Ps1OnFrontTouchOptionClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL || btn == NULL)
		return;

	SceInt32 zone = Ps1FindFrontTouchZoneFromEntry(entry);
	SceInt32 chosenVal = -1;
	SceInt32 optIdx = -1;
	for (SceInt32 i = 0; i < 17; ++i) {
		if (sceClibStrcmp(btn->m_name.m_id.c_str(), s_frontTouchOptions[i].buttonName.c_str()) == 0) {
			chosenVal = s_frontTouchOptions[i].assignValue;
			optIdx = i;
			break;
		}
	}
	if (optIdx >= 0)
		Ps1MoveFrontTouchCheckmark(optIdx, entry);

	Ps1SetFrontTouchAssign(zone, static_cast<SceUInt32>(chosenVal));

	if (entry->extraWidgetA != NULL && chosenVal >= 0) {
		for (SceInt32 z = 0; z < 4; ++z) {
			if (s_frontTouchZones[z].zoneIndex == zone) {
				ui::Widget *txt = FindTypedChild(entry->extraWidgetA,
					s_frontTouchZones[z].textName.c_str(), ui::Text::TypeName());
				if (txt != NULL) {
					scePafWidgetSetFontSize(txt,
						GetFrontTouchFontSize(chosenVal), graph::TextStyleAttribute_Point, 0, 0);
					SetTextFromId(txt, s_touchAssignLabels[chosenVal]);
				}
				break;
			}
		}
	}

	if (entry->extraWidgetB != NULL) {
		entry->extraWidgetB->SetTimerListener(0x01000002, 150.0f,
			new ui::EventCBListener(Ps1OnFrontTouchPopupTimerClose, entry));
	} else {
		PopupListViewPopTo(0);
	}
}

/* 0x8101603A */
static __attribute__((noinline)) void Ps1OnFrontTouchPopupClose(SceInt32 selectedIndex, void *userData)
{
	(void)selectedIndex;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL)
		return;
	if (entry->extraWidgetB != NULL) {
		ui::Widget *chk = FindTypedChild(entry->extraWidgetB, "checkmark_image", ui::Plane::TypeName());
		if (chk != NULL)
			chk->DestroyWidget();
	}
	if (entry->widget != NULL) {
		for (SceInt32 i = 0; i < 4; ++i) {
			ui::Widget *btn = FindTypedChild(entry->widget,
				s_frontTouchZones[i].targetName.c_str(), ui::Button::TypeName());
			if (btn != NULL)
				btn->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
}

/* 0x8101599A */
static __attribute__((noinline)) void Ps1OnFrontTouchZoneClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL) {
		entry->extraWidgetA = static_cast<ui::Widget *>(handler);
		Ps1OpenFrontTouchAssignPopup(entry);
	}
}

/* 0x81013796 */
static __attribute__((noinline)) void Ps1OnFrontTouchOkButton(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry != NULL && entry->prevListView != NULL)
		Ps1RestoreControllerListItemsAlpha(static_cast<ui::ListView *>(entry->prevListView));

	PspMenuShowHidePrevListView(g_compatMenuRoot, 0);
	g_compatMenuRoot->PopPageWithAnimation(entry);
	PspMenuClosePageById(g_compatMenuRoot, entry->pageId);
}

/* 0x81013E52 */
static __attribute__((noinline)) void Ps1OpenFrontTouchAssignPopup(PageHistoryEntry *entry)
{
	if (entry == NULL)
		return;

	PopupListViewConfig cfg;
	cfg.plugin = g_compatPlugin;
	PopupListViewSetCloseCallback(&cfg, Ps1OnFrontTouchPopupClose, entry);
	cfg.anchorWidget = entry->extraWidgetA;
	cfg.style = 3;
	cfg.minSize = math::v4(700.0f, 416.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(700.0f, 416.0f, 0.0f, 0.0f);

	vector<PopupListItemData> items;
	PopupListItemData dummyItem;
	dummyItem.disabled = true;
	string spaceStr(" ");
	dummyItem.label = Utf8ToWstring(spaceStr);
	items.push_back(dummyItem);
	cfg.items = items;

	PopupListViewOpen(cfg, 0, 0);
	ui::ListView *lv = PopupListViewGetListView(0);
	if (lv == NULL)
		return;

	lv->EnableFocusEvent(false);
	ui::ListItem *cell = lv->GetListItem(0, 0);
	if (cell != NULL) {
		cell->Hide(0xff, NULL, NULL, 0.0f);
		cell->m_hit_detect_mode = 3;
		cell->m_hit_detect_b_mode = 3;
	}
	entry->extraWidgetB = lv->m_parent;

	SceInt32 zone = Ps1FindFrontTouchZoneFromEntry(entry);
	SceInt32 curAssign = Ps1GetFrontTouchAssign(zone);

	if (entry->widget != NULL) {
		for (SceInt32 i = 0; i < 4; ++i) {
			ui::Widget *btn = FindTypedChild(entry->widget,
				s_frontTouchZones[i].targetName.c_str(), ui::Button::TypeName());
			if (btn != NULL) {
				btn->SetMetaAlpha((i == zone) ? 1.0f : 0.3f, NULL,
					ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			}
		}
	}

	if (entry->extraWidgetB == NULL)
		return;

	math::v4 popupPos = entry->extraWidgetB->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	float sx = (zone == 0 || zone == 2) ? -1.0f : 1.0f;
	float sy = (zone <= 1) ? 1.0f : -1.0f;
	popupPos.set_x(((700.0f + 14.0f) * 0.5f) * sx);
	popupPos.set_y(((416.0f + 14.0f) * 0.5f) * sy);
	entry->extraWidgetB->SetPos(popupPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(entry->extraWidgetB,
		IDParam("popup_list_view_ps1_touch_screen_menu_template"), tplParam);

	ui::Widget *guideTxt = FindTypedChild(entry->extraWidgetB,
		"touch_select_menu_info_text", ui::Text::TypeName());
	if (guideTxt != NULL)
		SetTextFromHash(guideTxt, kStrTouchPopupGuide);

	for (SceInt32 i = 0; i < 17; ++i) {
		const Ps1TouchAssignOption &opt = s_frontTouchOptions[i];
		ui::Widget *btn = FindTypedChild(entry->extraWidgetB,
			opt.buttonName.c_str(), ui::Button::TypeName());
		if (btn == NULL)
			continue;

		if (!opt.texName.empty()) {
			intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(opt.texName));
			static_cast<ui::Button *>(btn)->SetTexture(tex, 0, 0);
			static_cast<ui::Button *>(btn)->SetTexture(tex, 68, 0);
		} else {
			ui::Widget *notAssignTxt = FindTypedChild(entry->extraWidgetB,
				"touch_select_menu_not_assign_text", ui::Text::TypeName());
			if (notAssignTxt != NULL)
				SetTextFromId(notAssignTxt, opt.labelId);
		}

		btn->SetName(opt.buttonName.c_str());
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnFrontTouchOptionClick, entry), 1);

		math::v4 btnSz = *btn->GetSize(0);
		switch (opt.focusShapeKind) {
		case 1: {
			ui::FocusShape shape;
			shape.m_size = math::v2(btnSz.extract_x() + 10.0f, btnSz.extract_y() + 10.0f);
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 2:
		case 3: {
			ui::FocusShape shape;
			shape.m_size = math::v2(117.0f, 38.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_SelectStart"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 4:
		case 5:
		case 6:
		case 7: {
			ui::FocusShape shape;
			shape.m_size = math::v2(btnSz.extract_x() + 6.0f, btnSz.extract_y() + 6.0f);
			if (opt.focusShapeKind == 5)
				shape.m_rot = math::v3(kPi, 0.0f, 0.0f);
			else if (opt.focusShapeKind == 6)
				shape.m_rot = math::v3(kHalfPi, 0.0f, 0.0f);
			else if (opt.focusShapeKind == 7)
				shape.m_rot = math::v3(-kHalfPi, 0.0f, 0.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_UpDownLeftRight"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		case 8: {
			ui::FocusShape shape;
			shape.m_size = math::v2(btnSz.extract_x() + 10.0f, btnSz.extract_y() - 10.0f);
			shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_LR"));
			ScePafWidget_13B246E0(btn, &shape);
			break;
		}
		default:
			break;
		}

		if (curAssign == opt.assignValue) {
			Ps1CreateFrontTouchCheckmark(i, entry);
			btn->SetFocus(0);
		}
	}

	/* Explicit directional focus graph between PS1 button groups */
	static const struct {
		SceUInt32 srcHash;
		SceInt32 dir;
		SceUInt32 dstHash;
	} kFocusLinks[13] = {
		{ 0xFC6DC143u, 3, 0x86682E54u },
		{ 0x4D38E79Au, 3, 0x86682E54u },
		{ 0xCC219829u, 2, 0xE912B595u },
		{ 0x81FAF155u, 2, 0xE912B595u },
		{ 0x569C0855u, 2, 0x86682E54u },
		{ 0x5B97FA3Bu, 3, 0xE912B595u },
		{ 0x86682E54u, 1, 0xECE4B374u },
		{ 0xD6CE4BF5u, 1, 0xECE4B374u },
		{ 0xE912B595u, 1, 0x59D1ECBEu },
		{ 0xD73429B7u, 1, 0x59D1ECBEu },
		{ 0xECE4B374u, 2, 0x86682E54u },
		{ 0x59D1ECBEu, 3, 0xE912B595u },
		{ 0x1FF0F88Bu, 0, 0x2348B0CFu },
	};

	for (SceUInt32 i = 0; i < 13; ++i) {
		ui::Widget *src = FindTypedChildById(entry->extraWidgetB,
			IDParam(kFocusLinks[i].srcHash), ui::Button::TypeName());
		ui::Widget *dst = FindTypedChildById(entry->extraWidgetB,
			IDParam(kFocusLinks[i].dstHash), ui::Button::TypeName());
		if (src != NULL && dst != NULL)
			src->SetFocusDirection(kFocusLinks[i].dir, dst->m_name);
	}
}

/* 0x8100B930 */
static __attribute__((noinline)) void Ps1OpenFrontTouchPage(CompatMenuRoot *root,
							    const string &pageId)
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

	PageHistoryEntry *entry = new PageHistoryEntry(scene, pageId.c_str());
	if (entry != NULL)
		root->m_pageStack->Push(entry);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_header_template"), tplParam);
	if (entry != NULL)
		entry->headerPlane = FindTypedChild(scene, "plane_top_menu_header", ui::Plane::TypeName());

	ui::Widget *titleTxt = FindTypedChild(scene, "text_top_menu_title", ui::Text::TypeName());
	if (titleTxt != NULL)
		SetTextFromHash(titleTxt, kStrTouchScreen);

	ui::Widget *closeBtn = FindTypedChild(scene, "button_close_psp_menu", ui::Button::TypeName());
	if (closeBtn != NULL) {
		closeBtn->Hide(0.0f, 0.0f);
		closeBtn->m_hit_detect_mode = 3;
		closeBtn->m_hit_detect_b_mode = 3;
	}

	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_footer_template"), tplParam);
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_touch_screen_menu_template"), tplParam);

	for (SceInt32 i = 0; i < 4; ++i) {
		ui::Widget *btn = FindTypedChild(scene, s_frontTouchZones[i].targetName.c_str(), ui::Button::TypeName());
		if (btn == NULL)
			continue;

		btn->SetName(IDParam(s_frontTouchZones[i].targetName));
		static_cast<ui::ButtonBase *>(btn)->SetGlowObj(68);
		intrusive_ptr<graph::Surface> normTex = g_compatPlugin->GetTexture(IDParam(kTexTouchAreaNormal));
		static_cast<ui::Button *>(btn)->SetTexture(normTex, 0, 0);
		intrusive_ptr<graph::Surface> glowTex = g_compatPlugin->GetTexture(IDParam(kTexTouchAreaGlow));
		static_cast<ui::Button *>(btn)->SetTexture(glowTex, 68, 0);

		ui::FocusShape shape;
		shape.m_texture = g_compatPlugin->GetTexture(IDParam("tex_focus_TouchArea"));
		math::v4 btnSz = *btn->GetSize(0);
		shape.m_size = math::v2(btnSz.extract_x(), btnSz.extract_y());
		ScePafWidget_13B246E0(btn, &shape);

		ui::Widget *txt = FindTypedChild(btn, s_frontTouchZones[i].textName.c_str(), ui::Text::TypeName());
		switch (i) {
		case 1:
			btn->SetRot(math::v4(0.0f, kPi, 0.0f, 0.0f), 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			if (txt != NULL)
				txt->SetRot(math::v4(0.0f, kPi, 0.0f, 0.0f), 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			break;
		case 2:
			btn->SetRot(math::v4(kPi, 0.0f, 0.0f, 0.0f), 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			if (txt != NULL)
				txt->SetRot(math::v4(kPi, 0.0f, 0.0f, 0.0f), 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			break;
		case 3:
			btn->SetRot(math::v4(kPi, kPi, 0.0f, 0.0f), 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			if (txt != NULL)
				txt->SetRot(math::v4(kPi, kPi, 0.0f, 0.0f), 0, NULL, ui::Widget::ANIM_ROT, 0, 0.0f, NULL, NULL);
			break;
		default:
			break;
		}

		btn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, Ps1OnFrontTouchZoneClick, entry, true);

		if (txt != NULL) {
			SceInt32 assignVal = Ps1GetFrontTouchAssign(s_frontTouchZones[i].zoneIndex);
			scePafWidgetSetFontSize(txt, GetFrontTouchFontSize(assignVal),
				graph::TextStyleAttribute_Point, 0, 0);
			SetTextFromId(txt, s_touchAssignLabels[assignVal]);
		}
	}

	ui::Widget *infoTxt = FindTypedChild(scene, "touch_select_base_info_text", ui::Text::TypeName());
	if (infoTxt != NULL)
		SetTextFromHash(infoTxt, kStrFrontTouchGuide);

	ui::Widget *okBtn = FindTypedChild(scene, "touch_select_base_ok_button", ui::Button::TypeName());
	if (okBtn != NULL) {
		ui::Widget *okTxt = FindTypedChild(okBtn, "touch_select_ok_text", ui::Text::TypeName());
		if (okTxt != NULL)
			SetTextFromHash(okTxt, kStrOkLabel);
		okBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnFrontTouchOkButton, entry), 1);
	}

	ui::Widget *backBtn = FindTypedChild(scene, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL)
		backBtn->Hide(0xff, NULL, NULL, 0.0f);

	if (entry != NULL && prevEntry->widget != NULL)
		entry->prevListView = FindTypedChild(prevEntry->widget, "list_view_top_menu", ui::ListView::TypeName());

	root->PushWidgetToFurl(scene, string("plane_touch_screen_area"));

	ui::Widget *newHdr = FindTypedChild(scene, "plane_top_menu_header", ui::Plane::TypeName());
	if (newHdr != NULL) {
		newHdr->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		math::v4 hdrPos = newHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		hdrPos.set_x(60.0f);
		newHdr->SetPos(hdrPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		newHdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		hdrPos.set_x(0.0f);
		newHdr->SetPos(hdrPos, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	ui::Widget *oldHdr = FindTypedChild(prevEntry->widget, "plane_top_menu_header", ui::Plane::TypeName());
	if (oldHdr != NULL) {
		oldHdr->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		math::v4 oldPos = oldHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		oldPos.set_x(-60.0f);
		oldHdr->SetPos(oldPos, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	if (prevEntry->closeButton != NULL)
		prevEntry->closeButton->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	if (prevEntry->backButton != NULL)
		prevEntry->backButton->Hide(0xff, new Timer(400.0f, 0, 0, -1, NULL), NULL, 0.0f);
	if (entry != NULL && entry->prevListView != NULL)
		entry->prevListView->Hide(0xff, NULL, NULL, 0.0f);
}

/* =========================================================================
 * Custom Button Assign Page (0x8100D16A, 0x810120DE, 0x81019670)
 * ========================================================================= */

/* 0x810120DE */
static __attribute__((noinline)) void Ps1OnCustomButtonBackButton(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL)
		return;

	ui::Widget *backBtn = FindTypedChild(entry->widget, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL)
		static_cast<ui::ButtonBase *>(backBtn)->Disable(false);

	if (entry->prevListView != NULL)
		Ps1RestoreControllerListItemsAlpha(static_cast<ui::ListView *>(entry->prevListView));

	g_compatMenuRoot->PopPageWithAnimation(entry);

	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	g_compatPlugin->PageClose(IDParam(entry->pageId), closeParam);
}

/* 0x81019670 */
static __attribute__((noinline)) void Ps1OnCustomButtonModeToggle(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	ui::Widget *clicked = static_cast<ui::Widget *>(handler);
	PageHistoryStack *stack = static_cast<PageHistoryStack *>(userData);
	if (stack == NULL || clicked == NULL)
		return;
	PageHistoryEntry *entry = stack->GetFromTop(0);
	if (entry == NULL || entry->widget == NULL)
		return;

	bool isStandard = (sceClibStrcmp(clicked->m_name.m_id.c_str(), "button_assign_standard") == 0);
	if (isStandard) {
		if (g_compatSettings.buttonAssignCustom == 0)
			return;
		g_compatSettings.buttonAssignCustom = 0;
	} else {
		if (g_compatSettings.buttonAssignCustom != 0)
			return;
		g_compatSettings.buttonAssignCustom = 1;
	}

	ui::Widget *closeBtn = FindTypedChild(entry->widget, "button_close_psp_menu", ui::PlaneButton::TypeName());
	if (closeBtn != NULL)
		closeBtn->Show(0xff, NULL, NULL, 0.0f);
	ui::Widget *backBtn = FindTypedChild(entry->widget, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL)
		backBtn->Show(0xff, NULL, NULL, 0.0f);

	ui::Widget *chk = FindTypedChild(entry->widget, "checkmark_image", ui::Plane::TypeName());
	if (chk != NULL) {
		math::v4 btnPos = clicked->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		math::v4 chkPos = chk->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		chkPos.set_y(btnPos.extract_y());
		chk->SetPos(chkPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	ui::Widget *descTxt = FindTypedChild(entry->widget, "button_assign_desc_text", ui::Text::TypeName());
	if (descTxt != NULL)
		SetTextFromHash(descTxt, isStandard ? kStrButtonAssign : 0xE64A01ABu);

	ui::Widget *dsPlane = FindTypedChild(entry->widget, "plane_dualshock_hw", ui::Plane::TypeName());
	ui::Widget *vitaPlane = FindTypedChild(entry->widget, "plane_vita_hw", ui::Plane::TypeName());
	if (isStandard) {
		if (entry->listView != NULL)
			entry->listView->Hide(0xff, NULL, NULL, 0.0f);
		if (dsPlane != NULL)
			dsPlane->Show(0xff, NULL, NULL, 0.0f);
		if (vitaPlane != NULL)
			vitaPlane->Show(0xff, NULL, NULL, 0.0f);
	} else {
		if (dsPlane != NULL)
			dsPlane->Hide(0xff, NULL, NULL, 0.0f);
		if (vitaPlane != NULL)
			vitaPlane->Hide(0xff, NULL, NULL, 0.0f);
		if (entry->listView != NULL)
			entry->listView->Show(0xff, NULL, NULL, 0.0f);
	}

	/* Update the Controller Settings 2nd text for Button Assign */
	if (entry->prevListView != NULL) {
		ui::ListView *prevLv = static_cast<ui::ListView *>(entry->prevListView);
		ui::ListItem *row0 = prevLv->GetListItem(0, 0);
		if (row0 != NULL) {
			ui::Widget *valTxt = row0->FindChild(IDParam("list_item_2nd_text"), 0);
			if (valTxt != NULL)
				SetTextFromId(valTxt, s_buttonAssignModeLabels[g_compatSettings.buttonAssignCustom]);
		}
	}
}

/* 0x8100D16A */
static __attribute__((noinline)) void Ps1OpenCustomButtonPage(CompatMenuRoot *root)
{
	const string pageId("ps1_menu_button_assign_template");
	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.overwrite_draw_priority = 1;
	ui::Scene *scene = g_compatPlugin->PageOpen(IDParam(pageId), openParam);
	if (scene == NULL || root->m_pageStack == NULL)
		return;

	PageHistoryEntry *prevEntry = root->m_pageStack->GetFromTop(0);
	if (prevEntry == NULL)
		return;

	PageHistoryEntry *entry = new PageHistoryEntry(scene, pageId.c_str());
	if (entry != NULL)
		root->m_pageStack->Push(entry);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_header_template"), tplParam);
	if (entry != NULL)
		entry->headerPlane = FindTypedChild(scene, "plane_top_menu_header", ui::Plane::TypeName());

	ui::Widget *titleTxt = FindTypedChild(scene, "text_top_menu_title", ui::Text::TypeName());
	if (titleTxt != NULL)
		SetTextFromHash(titleTxt, kStrButtonAssign);

	ui::Widget *closeBtn = FindTypedChild(scene, "button_close_psp_menu", ui::Button::TypeName());
	if (closeBtn != NULL) {
		closeBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(CompatMenuOnCloseButton, NULL), 1);
		if (entry != NULL)
			entry->closeButton = closeBtn;
	}

	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_footer_template"), tplParam);
	ui::Widget *backBtn = FindTypedChild(scene, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL) {
		backBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnCustomButtonBackButton, entry), 1);
		if (entry != NULL)
			entry->backButton = backBtn;
	}

	g_compatPlugin->TemplateOpen(scene, IDParam("button_assign_menu_template"), tplParam);

	ui::Widget *descTxt = FindTypedChild(scene, "button_assign_desc_text", ui::Text::TypeName());
	if (descTxt != NULL)
		SetTextFromHash(descTxt, g_compatSettings.buttonAssignCustom == 0 ? kStrButtonAssign : 0xE64A01ABu);

	ui::Widget *dsPlane = FindTypedChild(scene, "plane_dualshock_hw", ui::Plane::TypeName());
	ui::Widget *vitaPlane = FindTypedChild(scene, "plane_vita_hw", ui::Plane::TypeName());
	ui::Widget *clipArea = FindTypedChild(scene, "button_assign_menu_clip_area", ui::Plane::TypeName());
	if (g_compatSettings.buttonAssignCustom != 0) {
		if (dsPlane != NULL)
			dsPlane->Hide(0xff, NULL, NULL, 0.0f);
		if (vitaPlane != NULL)
			vitaPlane->Hide(0xff, NULL, NULL, 0.0f);
	}

	ui::Widget *stdBtn = FindTypedChild(scene, "button_assign_standard", ui::Button::TypeName());
	if (stdBtn != NULL) {
		stdBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnCustomButtonModeToggle, root->m_pageStack), 1);
	}

	ui::Widget *cusBtn = FindTypedChild(scene, "button_assign_custom", ui::Button::TypeName());
	if (cusBtn != NULL) {
		cusBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnCustomButtonModeToggle, root->m_pageStack), 1);
	}

	ui::Widget *chkParent = (clipArea != NULL) ? clipArea : static_cast<ui::Widget *>(scene);
	ui::Widget *chk = g_compatPlugin->CreateWidget(chkParent, ui::Plane::TypeName(),
		IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
	if (chk != NULL) {
		intrusive_ptr<graph::Surface> chkTex = g_compatPlugin->GetTexture(IDParam(kTexCheckMark));
		static_cast<ui::Plane *>(chk)->SetTexture(chkTex, 0, 0);
		ui::Widget *activeBtn = (g_compatSettings.buttonAssignCustom == 0) ? stdBtn : cusBtn;
		if (activeBtn != NULL) {
			math::v4 btnPos = activeBtn->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			chk->SetPos(math::v4(-230.0f, btnPos.extract_y(), 0.0f, 0.0f),
				NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		}
	}

	ui::ListView *lv = static_cast<ui::ListView *>(
		FindTypedChild(scene, "list_view_top_menu", ui::ListView::TypeName()));
	if (lv != NULL) {
		if (entry != NULL)
			entry->listView = lv;
		lv->Clear();
		lv->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
		lv->SetGenerateMargin(math::v2(100.0f, 100.0f));
		lv->SetItemFactory(new Ps1CustomButtonListItemFactory());
		lv->InsertSegment(0, 1);
		lv->SetSegmentLayoutType(0, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		math::v4 cellSz(0.0f, 80.0f, 0.0f, 0.0f);
		lv->SetCellSizeDefault(0, cellSz);
		lv->BlockSync();
		lv->InsertCell(0, 0, 18);
		lv->UnblockSync();
		if (g_compatSettings.buttonAssignCustom == 0)
			lv->Hide(0xff, NULL, NULL, 0.0f);
	}

	if (entry != NULL && prevEntry->widget != NULL)
		entry->prevListView = FindTypedChild(prevEntry->widget, "list_view_top_menu", ui::ListView::TypeName());

	root->PushWidgetToFurl(scene, string("ps1_menu_button_assign_template"));
}

/* =========================================================================
 * Sub-page builders: Other Settings, Controller Settings, Memory Card, Disc Switch
 * ========================================================================= */

/* 0x81003D74 */
static __attribute__((noinline)) void Ps1PopulateOtherSettingsList(CompatMenuRoot *root,
								   PageHistoryEntry *entry)
{
	(void)root;
	if (entry == NULL || entry->listView == NULL)
		return;
	ui::ListView *lv = static_cast<ui::ListView *>(entry->listView);
	SceInt32 count = Ps1OtherMenuGetItemCount();
	lv->Clear();
	lv->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
	math::v2 margin(250.0f, 250.0f);
	lv->SetGenerateMargin(margin);

	Ps1OtherSettingsItemFactory *factory = new Ps1OtherSettingsItemFactory();
	if (factory != NULL) {
		lv->SetItemFactory(factory);
		lv->InsertSegment(0, 1);
		lv->SetSegmentLayoutType(0, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		math::v4 cellSz(0.0f, 80.0f, 0.0f, 0.0f);
		lv->SetCellSizeDefault(0, cellSz);
		lv->BlockSync();
		lv->InsertCell(0, 0, static_cast<uint32_t>(count));
		lv->UnblockSync();
	}

	ui::Widget *screenW = FindTypedChild(lv, "base_ps1_menu_item_screen", ui::Button::TypeName());
	ui::Widget *pocsW = FindTypedChild(lv, "base_ps1_menu_item_disp_pocketstation", ui::CheckBox::TypeName());
	ui::Widget *volW = FindTypedChild(lv, "base_ps1_menu_item_volume", ui::Button::TypeName());
	ui::Widget *discW = FindTypedChild(lv, "base_ps1_menu_item_disc", ui::Button::TypeName());
	ui::Widget *filterW = FindTypedChild(lv, "base_ps1_menu_item_filter", ui::CheckBox::TypeName());
	ui::Widget *rows[5] = { screenW, pocsW, volW, discW, filterW };

	ui::Widget *prevWidget = NULL;
	for (SceInt32 i = 0; i < count; ++i) {
		SceInt32 id = Ps1OtherMenuGetItemIdByRow(i);
		ui::Widget *w = rows[id];
		if (w == NULL)
			continue;
		w->SetFocusDirection(3, w->m_name);
		if (entry->backButton != NULL)
			w->SetFocusDirection(2, entry->backButton->m_name);
		else if (entry->closeButton != NULL)
			w->SetFocusDirection(2, entry->closeButton->m_name);
		else
			w->SetFocusDirection(2, w->m_name);

		if (prevWidget != NULL) {
			w->SetFocusDirection(0, prevWidget->m_name);
			prevWidget->SetFocusDirection(1, w->m_name);
		} else {
			w->SetFocusDirection(0, w->m_name);
			w->SetFocusDirection(1, w->m_name);
		}
		prevWidget = w;
	}

	if (entry->closeButton != NULL && entry->backButton != NULL) {
		entry->backButton->SetFocusDirection(0, entry->closeButton->m_name);
		entry->backButton->SetFocusDirection(2, entry->closeButton->m_name);
		entry->backButton->SetFocusDirection(1, entry->backButton->m_name);
		entry->closeButton->SetFocusDirection(0, entry->closeButton->m_name);
		entry->closeButton->SetFocusDirection(2, entry->closeButton->m_name);
		entry->closeButton->SetFocusDirection(1, entry->backButton->m_name);
	}
}

/* 0x81004EF0 */
static __attribute__((noinline)) void Ps1PopulateControllerSettingsList(CompatMenuRoot *root,
									PageHistoryEntry *entry)
{
	(void)root;
	if (entry == NULL || entry->listView == NULL)
		return;
	ui::ListView *lv = static_cast<ui::ListView *>(entry->listView);
	SceInt32 count = Ps1ControllerMenuGetItemCount();
	lv->Clear();
	lv->SetScrollType(ui::ListView::SCROLL_TYPE_VERTICAL);
	math::v2 margin(250.0f, 250.0f);
	lv->SetGenerateMargin(margin);

	Ps1ControllerSettingsItemFactory *factory = new Ps1ControllerSettingsItemFactory();
	if (factory != NULL) {
		lv->SetItemFactory(factory);
		lv->InsertSegment(0, 1);
		lv->SetSegmentLayoutType(0, ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
		math::v4 cellSz(0.0f, 80.0f, 0.0f, 0.0f);
		lv->SetCellSizeDefault(0, cellSz);
		lv->BlockSync();
		lv->InsertCell(0, 0, static_cast<uint32_t>(count));
		lv->UnblockSync();
	}

	ui::Widget *prevWidget = NULL;
	for (SceInt32 i = 0; i < Ps1ControllerMenuGetItemCount(); ++i) {
		SceInt32 id = Ps1ControllerMenuGetItemIdByRow(i);
		ui::Widget *w = NULL;
		switch (id) {
		case 0:
		case 6:
			w = FindTypedChild(lv, "base_ps1_menu_controller_select_button",
				ui::Button::TypeName());
			break;
		case 1:
		case 7:
			w = FindTypedChild(lv, "base_ps1_menu_controller_touch_screen",
				ui::Button::TypeName());
			break;
		case 2:
		case 8:
			w = FindTypedChild(lv, "base_ps1_menu_controller_back_touch_pad",
				ui::Button::TypeName());
			break;
		case 3:
			w = FindTypedChild(lv, "base_ps1_menu_controller_select_controller",
				ui::Button::TypeName());
			break;
		case 4:
			w = FindTypedChild(lv, "base_ps1_menu_controller_assign_left_stick",
				ui::Button::TypeName());
			break;
		case 5:
			w = FindTypedChild(lv, "base_ps1_menu_controller_switch_mode",
				ui::Button::TypeName());
			break;
		default:
			break;
		}
		if (w == NULL)
			continue;
		w->SetFocusDirection(3, w->m_name);
		if (entry->backButton != NULL)
			w->SetFocusDirection(2, entry->backButton->m_name);
		else if (entry->closeButton != NULL)
			w->SetFocusDirection(2, entry->closeButton->m_name);
		else
			w->SetFocusDirection(2, w->m_name);

		if (prevWidget != NULL) {
			w->SetFocusDirection(0, prevWidget->m_name);
			prevWidget->SetFocusDirection(1, w->m_name);
		} else {
			w->SetFocusDirection(0, w->m_name);
			w->SetFocusDirection(1, w->m_name);
		}
		prevWidget = w;
	}

	if (entry->closeButton != NULL && entry->backButton != NULL) {
		entry->backButton->SetFocusDirection(0, entry->closeButton->m_name);
		entry->backButton->SetFocusDirection(2, entry->closeButton->m_name);
		entry->backButton->SetFocusDirection(1, entry->backButton->m_name);
		entry->closeButton->SetFocusDirection(0, entry->closeButton->m_name);
		entry->closeButton->SetFocusDirection(2, entry->closeButton->m_name);
		entry->closeButton->SetFocusDirection(1, entry->backButton->m_name);
	}
}

static __attribute__((noinline)) void Ps1OnSubPageBackButton(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData);

/* 0x8101B29E */
static __attribute__((noinline)) void Ps1OnMcMenuExit(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	Ps1McMenu::Destroy();
	Ps1McDataManager::Destroy();
}

/* 0x81004C3A */
static __attribute__((noinline)) void Ps1SetupMemoryCardPage(CompatMenuRoot *root,
							     PageHistoryEntry *entry)
{
	(void)root;
	if (entry == NULL || entry->listView == NULL)
		return;

	if (Ps1McDataManager::Create() != 0) {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = g_compatPlugin;
		const wchar_t *errMsg = CompatGetPluginString(IDParam(0xC1DD3600u));
		if (errMsg != NULL)
			param.text.assign(errMsg, sce_paf_wcslen(errMsg));
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new Ps1McErrorDialogHandler(entry);
		SceCommonGuiDialog_CCFCD9A6(&param);
		return;
	}

	Ps1McMenu::Create();
	entry->listView->AddEventListener(0x100002,
		new ui::EventCBListener(Ps1OnMcMenuExit, NULL), false);
	Ps1McMenu::Instance()->Start(entry, Ps1OnSubPageBackButton);
}

/* 0x81010348 */
static __attribute__((noinline)) void Ps1OnSubPageBackButton(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	PageHistoryEntry *entry = static_cast<PageHistoryEntry *>(userData);
	if (entry == NULL)
		return;

	ui::Widget *backBtn = FindTypedChild(entry->widget, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL)
		static_cast<ui::ButtonBase *>(backBtn)->Disable(false);

	if (entry->prevListView != NULL) {
		ui::ListView *prevLv = static_cast<ui::ListView *>(entry->prevListView);
		Ps1RestoreTopListItemsAlpha(prevLv);
		prevLv->m_hit_detect_mode = 0;
		prevLv->m_hit_detect_b_mode = 0;
	}

	g_compatMenuRoot->PopPageWithAnimation(entry);

	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	g_compatPlugin->PageClose(IDParam(entry->pageId), closeParam);
}

/* 0x81005C56 */
static __attribute__((noinline)) void Ps1OpenControllerSubPage(CompatMenuRoot *root,
	const string &pageId, SceInt32 menuId)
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

	PageHistoryEntry *entry = new PageHistoryEntry(scene, pageId.c_str());
	if (entry != NULL)
		root->m_pageStack->Push(entry);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_header_template"), tplParam);
	if (entry != NULL)
		entry->headerPlane = FindTypedChild(scene, "plane_top_menu_header", ui::Plane::TypeName());

	ui::Widget *titleTxt = FindTypedChild(scene, "text_top_menu_title", ui::Text::TypeName());
	if (titleTxt != NULL) {
		SceUInt32 titleHash = 0;
		if (menuId == 2)
			titleHash = kStrControllerSettings;
		else if (menuId == 3)
			titleHash = kStrMemoryCardUtility;
		else if (menuId == 4)
			titleHash = kStrOtherSettings;
		if (titleHash != 0)
			SetTextFromHash(titleTxt, titleHash);
	}

	ui::Widget *closeBtn = FindTypedChild(scene, "button_close_psp_menu", ui::Button::TypeName());
	if (closeBtn != NULL) {
		static_cast<ui::ButtonBase *>(closeBtn)->EnableLongPress(2000, true);
		closeBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, CompatMenuOnCloseButton, NULL, true);
		if (entry != NULL)
			entry->closeButton = closeBtn;
	}

	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_footer_template"), tplParam);
	ui::Widget *backBtn = FindTypedChild(scene, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL) {
		backBtn->Show(0.0f, 0.0f);
		backBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, Ps1OnSubPageBackButton, entry, true);
		if (entry != NULL)
			entry->backButton = backBtn;
	}

	if (menuId != 3) {
		g_compatPlugin->TemplateOpen(scene, IDParam("plane_top_menu_list_template"), tplParam);
		if (entry != NULL)
			entry->listView = FindTypedChild(scene, "list_view_top_menu", ui::ListView::TypeName());
	}

	if (entry != NULL && prevEntry->widget != NULL)
		entry->prevListView = FindTypedChild(prevEntry->widget, "list_view_top_menu", ui::ListView::TypeName());

	if (menuId == 2)
		Ps1PopulateControllerSettingsList(root, entry);
	else if (menuId == 3)
		Ps1SetupMemoryCardPage(root, entry);
	else if (menuId == 4)
		Ps1PopulateOtherSettingsList(root, entry);

	root->PushWidgetToFurl(scene, string(menuId == 3 ? "plane_ps1mc_menu" : "list_view_top_menu"));
}

/* 0x8100769E */
static __attribute__((noinline)) void Ps1OpenDiscSwitchPage(CompatMenuRoot *root,
	ui::Widget *topItem, SceInt32 menuId)
{
	const string pageId("ps1_menu_disc_switch_template");
	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.overwrite_draw_priority = 1;
	ui::Scene *scene = g_compatPlugin->PageOpen(IDParam(pageId), openParam);
	if (scene == NULL || root->m_pageStack == NULL)
		return;

	PageHistoryEntry *prevEntry = root->m_pageStack->GetFromTop(0);
	if (prevEntry == NULL)
		return;

	PageHistoryEntry *entry = new PageHistoryEntry(scene, pageId.c_str());
	if (entry != NULL)
		root->m_pageStack->Push(entry);

	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_header_template"), tplParam);
	if (entry != NULL)
		entry->headerPlane = FindTypedChild(scene, "plane_top_menu_header", ui::Plane::TypeName());

	ui::Widget *titleTxt = FindTypedChild(scene, "text_top_menu_title", ui::Text::TypeName());
	if (titleTxt != NULL)
		SetTextFromHash(titleTxt, (menuId == 5) ? kStrResetGame : kStrSwitchDiscs);

	ui::Widget *closeBtn = FindTypedChild(scene, "button_close_psp_menu", ui::Button::TypeName());
	if (closeBtn != NULL) {
		static_cast<ui::ButtonBase *>(closeBtn)->EnableLongPress(2000, true);
		closeBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, CompatMenuOnCloseButton, NULL, true);
		if (entry != NULL)
			entry->closeButton = closeBtn;
	}

	g_compatPlugin->TemplateOpen(scene, IDParam("plane_page_footer_template"), tplParam);
	ui::Widget *backBtn = FindTypedChild(scene, "corner_button_back", ui::CornerButton::TypeName());
	if (backBtn != NULL) {
		backBtn->Show(0.0f, 0.0f);
		backBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, Ps1OnSubPageBackButton, entry, true);
		if (entry != NULL)
			entry->backButton = backBtn;
	}

	g_compatPlugin->TemplateOpen(scene, IDParam("disc_select_menu_template"), tplParam);

	ui::Widget *discBox = FindTypedChild(scene, "list_view_top_menu", ui::ListView::TypeName());
	ui::Widget *descTxt = FindTypedChild(scene, "disc_select_desc_text", ui::Text::TypeName());
	if (descTxt != NULL) {
		wchar_t numBuf[32];
		sce_paf_swprintf(numBuf, 32, L"%d", g_compatSettings.discNumber);
		const wchar_t *fmt = CompatGetPluginString(IDParam(kStrDiscNumberFmt));
		wstring formatted = MsgDialogFormat(fmt, numBuf);
		static_cast<ui::Text *>(descTxt)->SetString(formatted, 0);
	}

	if (discBox != NULL) {
		SceUInt32 discCount = s_ps1DiscCount;
		if (discCount > 5u)
			discCount = 5u;
		for (SceUInt32 i = 0; i < discCount; ++i) {
			ui::Widget *btn = g_compatPlugin->CreateWidget(
				discBox, ui::PlaneButton::TypeName(),
				IDParam(s_discIcons[i].buttonName), IDParam("style_button_disc_active"));
			if (btn == NULL)
				continue;
			btn->SetSize(math::v4(70.0f, 70.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			bool isCurrent = (static_cast<SceUInt32>(g_compatSettings.discNumber) == i + 1u);
			const string &texId = (menuId == 5 || !isCurrent) ? s_discIcons[i].activeTex : s_discIcons[i].negativeTex;
			intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(texId));
			static_cast<ui::PlaneButton *>(btn)->SetTexture(tex, 0, 0);

			if (isCurrent) {
				ui::Widget *chk = g_compatPlugin->CreateWidget(
					btn, ui::Plane::TypeName(),
					IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
				if (chk != NULL) {
					intrusive_ptr<graph::Surface> chkTex = g_compatPlugin->GetTexture(IDParam(kTexCheckMark));
					static_cast<ui::Plane *>(chk)->SetTexture(chkTex, 0, 0);
					chk->SetPos(math::v4(-35.0f, 50.0f, 0.0f, 0.0f), NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
				}
			}

			if (menuId == 5) {
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(Ps1OnDiscResetIconClick, topItem), 1);
			} else if (!isCurrent) {
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(Ps1OnDiscSwitchIconClick, topItem), 1);
			}
		}
	}

	if (entry != NULL && prevEntry->widget != NULL)
		entry->prevListView = FindTypedChild(prevEntry->widget, "list_view_top_menu", ui::ListView::TypeName());

	root->PushWidgetToFurl(scene, string("plane_ps1_disc_switch"));
}

/* =========================================================================
 * Click Dispatchers (0x81009516, 0x8100EC94, 0x8100F7A6)
 * ========================================================================= */

/* 0x81009516 */
static __attribute__((noinline)) void Ps1OnTopMenuItemClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	if (btn == NULL || btn->m_parent == NULL)
		return;
	ui::ListItem *item = static_cast<ui::ListItem *>(btn->m_parent);
	ui::ListView *lv = item->GetListView();
	SceInt32 row = item->GetCellIndex();
	SceInt32 id = Ps1MenuGetTopItemIdByRow(row);
	if (lv == NULL)
		return;
	if ((g_compatSettings.mcDisabled == 1 && id == 3) ||
	    (g_compatSettings.screenshotState == 1 && id == 0))
		return;

	lv->m_hit_detect_mode = 3;
	lv->m_hit_detect_b_mode = 3;
	CompatMenuDimOtherListItems(row, lv);

	switch (id) {
	case 0: {
		wstring titleStr(g_compatConfig.ps1Title != NULL ? g_compatConfig.ps1Title : L"",
			g_compatConfig.ps1Title != NULL ? sce_paf_wcslen(g_compatConfig.ps1Title) : 0);
		SceInt32 fbHeight = 0;
		SceUInt8 *fb = static_cast<SceUInt8 *>(g_compatConfig.cbGetFrameBuffer(&fbHeight));
		if (btn->m_parent != NULL) {
			CompatOffscreenCreate(g_compatPlugin, btn->m_parent, fb + 2560 * fbHeight - 153600);
			CompatOffscreenDrawText(titleStr, Ps1OffscreenCopyLatestFrame);
		}
		Ps1ShowScreenshotConfirmDialog(item);
		break;
	}
	case 1:
		if (g_compatConfig.subMode == 1) {
			Ps1RestoreTopListItemsAlpha(lv);
		} else if (g_compatConfig.mode == 1 && g_compatSettings.discChangeDisabled == 1) {
			Ps1ShowDiscBlockedNoticeDialog(item);
		} else {
			Ps1OpenDiscSwitchPage(g_compatMenuRoot, item, id);
		}
		lv->m_hit_detect_mode = 0;
		lv->m_hit_detect_b_mode = 0;
		break;
	case 2:
		Ps1OpenControllerSubPage(g_compatMenuRoot, string("ps1_menu_controller_template"), id);
		break;
	case 3:
		Ps1OpenControllerSubPage(g_compatMenuRoot, string("ps1_menu_memorycard_template"), id);
		break;
	case 4:
		Ps1OpenControllerSubPage(g_compatMenuRoot, string("ps1_menu_other_template"), id);
		break;
	case 5:
		if (g_compatConfig.subMode == 1) {
			Ps1ShowResetGameConfirmDialog();
			Ps1RestoreTopListItemsAlpha(lv);
		} else {
			Ps1OpenDiscSwitchPage(g_compatMenuRoot, item, id);
		}
		lv->m_hit_detect_mode = 0;
		lv->m_hit_detect_b_mode = 0;
		break;
	default:
		lv->m_hit_detect_mode = 0;
		lv->m_hit_detect_b_mode = 0;
		Ps1RestoreTopListItemsAlpha(lv);
		break;
	}
}

/* 0x8100EC94 */
static __attribute__((noinline)) void Ps1OnControllerMenuItemClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	if (btn == NULL || btn->m_parent == NULL)
		return;
	ui::ListItem *item = static_cast<ui::ListItem *>(btn->m_parent);
	ui::ListView *lv = item->GetListView();
	if (lv == NULL)
		return;
	SceInt32 row = item->GetCellIndex();
	SceInt32 id = Ps1ControllerMenuGetItemIdByRow(row);

	switch (id) {
	case 0:
		Ps1OpenCustomButtonPage(g_compatMenuRoot);
		break;
	case 1:
		Ps1OpenFrontTouchPage(g_compatMenuRoot, string("ps1_menu_controller_touch_screen"));
		break;
	case 2:
		Ps1OpenBackTouchPage(g_compatMenuRoot, string("ps1_menu_controller_back_touch_screen"));
		break;
	case 3:
		Ps1DimOtherRows(lv, row);
		Ps1OpenControllerPortPopup(item);
		break;
	case 4:
		Ps1DimOtherRows(lv, row);
		Ps1OpenLeftStickPopup(item);
		break;
	case 5:
		if ((g_compatSettings.controllerMode & 0x80u) == 0) {
			Ps1DimOtherRows(lv, row);
			Ps1OpenControllerModePopup(item);
		}
		break;
	default:
		break;
	}
}

/* 0x8100F7A6 */
static __attribute__((noinline)) void Ps1OnOtherMenuItemClick(int32_t eventId,
	ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *btn = static_cast<ui::Widget *>(handler);
	if (btn == NULL || btn->m_parent == NULL)
		return;
	ui::ListItem *item = static_cast<ui::ListItem *>(btn->m_parent);
	ui::ListView *lv = item->GetListView();
	if (lv == NULL)
		return;
	SceInt32 row = item->GetCellIndex();
	SceInt32 id = Ps1OtherMenuGetItemIdByRow(row);

	switch (id) {
	case 0:
		Ps1DimOtherRows(lv, row);
		Ps1OpenScreenModePopup(item);
		break;
	case 2:
		Ps1DimOtherRows(lv, row);
		Ps1OpenVolumePopup(item);
		break;
	case 3:
		Ps1DimOtherRows(lv, row);
		Ps1OpenDiscLoadSpeedPopup(item);
		break;
	default:
		break;
	}
}

} /* namespace */

/* Global shared pointer for PS1 Rear Touch InputListener (0x8105ECA4) */
common::SharedPtr<inputdevice::InputListener> g_ps1CustomInputListener;

/* =========================================================================
 * Public PS1 Menu API & ItemFactories
 * ========================================================================= */

/* 0x8101D3A6 */
void Ps1MenuSetDiscCount(SceUInt32 discCount)
{
	s_ps1DiscCount = discCount;
}

/* 0x81003C54 */
__attribute__((noinline)) SceInt32 Ps1MenuGetTopItemIdByRow(SceInt32 row)
{
	SceInt32 vis = 0;
	for (SceUInt32 i = 0; i < 8; ++i) {
		SceInt32 id = kTopMenuIds[i];
		if (g_compatSettings.screenshotState == 2 && id == 0)
			continue;
		if (g_compatConfig.subMode == 1 && id == 1)
			continue;
		if ((id == 6 || id == 7) &&
		    !(g_compatQaRevealed == SCE_TRUE && vshSblQafMgrIsAllowPSPEmuShowQAInfo() != 0))
			continue;
		if (vis == row)
			return id;
		++vis;
	}
	return -1;
}

/* 0x8101D3B6 */
SceInt32 Ps1MenuGetTopItemCount(void)
{
	SceInt32 count = 0;
	for (SceUInt32 i = 0; i < 8; ++i) {
		SceInt32 id = kTopMenuIds[i];
		if (g_compatSettings.screenshotState == 2 && id == 0)
			continue;
		if (g_compatConfig.subMode == 1 && id == 1)
			continue;
		if ((id == 6 || id == 7) &&
		    !(g_compatQaRevealed == SCE_TRUE && vshSblQafMgrIsAllowPSPEmuShowQAInfo() != 0))
			continue;
		++count;
	}
	return count;
}

/* 0x810102B4 */
void Ps1MenuClosePageById(CompatMenuRoot *root, const string &pageId)
{
	(void)root;
	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	g_compatPlugin->PageClose(IDParam(pageId), closeParam);
}

/* 0x8101B5FE */
ui::ListItem *Ps1TopMenuItemFactory::Create(CreateParam &param)
{
	SceInt32 id = Ps1MenuGetTopItemIdByRow(param.m_cell);
	ui::ListItem *item = NULL;
	Plugin::TemplateOpenParam tplParam;

	switch (id) {
	case 0:
	case 5:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_03_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item03", ui::ListItem::TypeName()));
		break;
	case 1:
	case 2:
	case 3:
	case 4:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_05_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item05", ui::ListItem::TypeName()));
		break;
	case 6:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_06_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item06", ui::ListItem::TypeName()));
		break;
	case 7:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_ps1_04_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item04", ui::ListItem::TypeName()));
		break;
	default:
		return NULL;
	}

	if (item == NULL)
		return NULL;

	item->SetName("");
	math::v4 cellSz = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSz, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1);

	ui::Widget *btn = NULL;
	switch (id) {
	case 0:
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_screenshot");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrTakeScreenshot);
		if (g_compatSettings.screenshotState == 1) {
			item->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			if (btn != NULL) {
				btn->EnableFocusEvent(false);
				btn->DisableSound(4);
			}
		}
		break;
	case 1:
		btn = FindTypedChild(item, "list_item_button05", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_disc_switch");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrSwitchDiscs);
		break;
	case 2:
		btn = FindTypedChild(item, "list_item_button05", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_controller");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrControllerSettings);
		break;
	case 3:
		btn = FindTypedChild(item, "list_item_button05", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_memorycard");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrMemoryCardUtility);
		if (g_compatSettings.mcDisabled == 1) {
			item->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			if (btn != NULL)
				btn->EnableFocusEvent(false);
		}
		break;
	case 4:
		btn = FindTypedChild(item, "list_item_button05", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_other");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrOtherSettings);
		break;
	case 5:
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_reset");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrResetGame);
		break;
	case 6: {
		ui::Widget *t = FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName());
		if (t != NULL && g_compatQaInfo.titleId != NULL) {
			wstring ws;
			string titleUtf8(g_compatQaInfo.titleId);
			common::Utf8ToUtf16(titleUtf8, &ws, 0);
			static_cast<ui::Text *>(t)->SetString(ws, 0);
		}
		break;
	}
	case 7: {
		ui::Widget *t = FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName());
		if (t != NULL) {
			char buf[256];
			sce_paf_snprintf(buf, sizeof(buf), "%s\n%s\n%s\n%s",
				g_compatQaInfo.svnCorePath ? g_compatQaInfo.svnCorePath : "",
				g_compatQaInfo.svnCoreRev ? g_compatQaInfo.svnCoreRev : "",
				g_compatQaInfo.svnVshPath ? g_compatQaInfo.svnVshPath : "",
				g_compatQaInfo.svnVshRev ? g_compatQaInfo.svnVshRev : "");
			wstring ws;
			string bufStr(buf);
			common::Utf8ToUtf16(bufStr, &ws, 0);
			static_cast<ui::Text *>(t)->SetString(ws, 0);
		}
		break;
	}
	default:
		break;
	}

	if (btn != NULL) {
		btn->SetHitBox(1, math::v4(110.0f, 0.0f, 0.0f, 0.0f), math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnTopMenuItemClick, NULL), 0);
		btn->Show(0xff, NULL, NULL, 0.0f);
	}
	return item;
}

/* 0x81043040 */
ui::ListItem *Ps1ControllerSettingsItemFactory::Create(CreateParam &param)
{
	SceInt32 id = Ps1ControllerMenuGetItemIdByRow(param.m_cell);
	ui::ListItem *item = NULL;
	Plugin::TemplateOpenParam tplParam;

	switch (id) {
	case 0:
	case 3:
	case 5:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_ps1_01_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item01", ui::ListItem::TypeName()));
		break;
	case 1:
	case 2:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_05_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item05", ui::ListItem::TypeName()));
		break;
	case 4:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_ps1_03_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item03", ui::ListItem::TypeName()));
		break;
	default:
		return NULL;
	}

	if (item == NULL)
		return NULL;

	item->SetName("");
	math::v4 cellSz = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSz, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1);

	ui::Widget *btn = NULL;
	switch (id) {
	case 0:
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_controller_select_button");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrButtonAssign);
		SetTextFromId(FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName()),
			s_buttonAssignModeLabels[g_compatSettings.buttonAssignCustom]);
		break;
	case 1:
		btn = FindTypedChild(item, "list_item_button05", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_controller_touch_screen");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrTouchScreen);
		break;
	case 2:
		btn = FindTypedChild(item, "list_item_button05", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_controller_back_touch_pad");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrBackTouchPad);
		break;
	case 3: {
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_controller_select_controller");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrControllerPort);
		ui::Widget *secondText = FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName());
		if (secondText != NULL) {
			wchar_t numBuf[32];
			sce_paf_swprintf(numBuf, 32, L"%d", g_compatSettings.controllerPort + 1);
			const wchar_t *fmt = CompatGetPluginString(IDParam(kStrControllerPortFmt));
			wstring formatted = MsgDialogFormat(fmt, numBuf);
			static_cast<ui::Text *>(secondText)->SetString(formatted, 0);
		}
		break;
	}
	case 4: {
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_controller_assign_left_stick");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrAssignLeftStick);
		ui::Widget *secondText = FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName());
		if (secondText != NULL) {
			for (SceInt32 i = 0; i < 2; ++i) {
				if (s_leftStickOptions[i].value == g_compatSettings.leftStickAssign) {
					SetTextFromId(secondText, s_leftStickOptions[i].labelId);
					break;
				}
			}
			scePafWidgetSetFontSize(secondText, 52.0f, graph::TextStyleAttribute_Point, 0, 0);
		}
		break;
	}
	case 5: {
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_controller_switch_mode");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrSwitchMode);
		ui::Widget *secondText = FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName());
		if (secondText != NULL) {
			for (SceInt32 i = 0; i < 2; ++i) {
				if (s_controllerModeOptions[i].value == (g_compatSettings.controllerMode & 0x7Fu)) {
					SetTextFromId(secondText, s_controllerModeOptions[i].labelId);
					break;
				}
			}
		}
		if ((g_compatSettings.controllerMode & 0x80u) != 0)
			item->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		break;
	}
	default:
		break;
	}

	if (btn != NULL) {
		btn->SetHitBox(1, math::v4(110.0f, 0.0f, 0.0f, 0.0f), math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnControllerMenuItemClick, NULL), 0);
		btn->Show(0xff, NULL, NULL, 0.0f);
	}
	return item;
}

/* 0x81044A40 */
ui::ListItem *Ps1OtherSettingsItemFactory::Create(CreateParam &param)
{
	SceInt32 id = Ps1OtherMenuGetItemIdByRow(param.m_cell);
	ui::ListItem *item = NULL;
	Plugin::TemplateOpenParam tplParam;

	switch (id) {
	case 0:
	case 2:
	case 3:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_ps1_01_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item01", ui::ListItem::TypeName()));
		break;
	case 1:
	case 4:
		g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_ps1_02_template"), tplParam);
		item = static_cast<ui::ListItem *>(
			FindTypedChild(param.m_parent, "list_item01", ui::ListItem::TypeName()));
		break;
	default:
		return NULL;
	}

	if (item == NULL)
		return NULL;

	item->SetName("");
	math::v4 cellSz = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSz, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1);

	ui::Widget *btn = NULL;
	switch (id) {
	case 0:
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_screen");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrScreenMode);
		for (SceInt32 i = 0; i < 5; ++i) {
			if (s_screenModeOptions[i].value == g_compatSettings.screenMode) {
				SetTextFromId(FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName()),
					s_screenModeOptions[i].labelId);
				break;
			}
		}
		break;
	case 1: {
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrDispPocketStation);
		ui::Widget *cb = FindTypedChild(item, "list_item_check_box", ui::CheckBox::TypeName());
		if (cb != NULL) {
			cb->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(Ps1OnDispPocketStationCheckBox, NULL), 1);
			static_cast<ui::CheckBox *>(cb)->SetCheck(CompatPocketStationHasData() != SCE_FALSE, 0.0f, false);
			cb->SetName("base_ps1_menu_item_disp_pocketstation");
		}
		if (!CompatPocketStationIsEnabled()) {
			item->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			if (cb != NULL)
				cb->EnableFocusEvent(false);
		}
		return item;
	}
	case 2:
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_volume");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrVolume);
		for (SceInt32 i = 0; i < 3; ++i) {
			if (s_volumeOptions[i].value == g_compatSettings.volume) {
				SetTextFromId(FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName()),
					s_volumeOptions[i].labelId);
				break;
			}
		}
		break;
	case 3:
		btn = FindTypedChild(item, "list_item_button03", ui::Button::TypeName());
		if (btn != NULL)
			btn->SetName("base_ps1_menu_item_disc");
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrDiscLoadSpeed);
		for (SceInt32 i = 0; i < 2; ++i) {
			if (s_discLoadSpeedOptions[i].value == g_compatSettings.discLoadSpeed) {
				SetTextFromId(FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName()),
					s_discLoadSpeedOptions[i].labelId);
				break;
			}
		}
		break;
	case 4: {
		SetTextFromHash(FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName()),
			kStrBilinearFilter);
		ui::Widget *cb = FindTypedChild(item, "list_item_check_box", ui::CheckBox::TypeName());
		if (cb != NULL) {
			cb->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(Ps1OnBilinearCheckBox, NULL), 1);
			static_cast<ui::CheckBox *>(cb)->SetCheck(CompatMenuGetBilinearFilter() != 0, 0.0f, false);
			cb->SetName("base_ps1_menu_item_filter");
		}
		return item;
	}
	default:
		break;
	}

	if (btn != NULL) {
		btn->SetHitBox(1, math::v4(110.0f, 0.0f, 0.0f, 0.0f), math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnOtherMenuItemClick, NULL), 0);
		btn->Show(0xff, NULL, NULL, 0.0f);
	}
	return item;
}

/* 0x81046D94 */
ui::ListItem *Ps1CustomButtonListItemFactory::Create(CreateParam &param)
{
	SceInt32 rowIdx = param.m_cell;
	if (rowIdx < 0 || rowIdx >= 18)
		return NULL;

	const Ps1CustomButtonRow &row = s_customButtonRows[rowIdx];
	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_assign_menu_template"), tplParam);

	ui::ListItem *item = static_cast<ui::ListItem *>(
		FindTypedChild(param.m_parent, "list_item_assign_menu", ui::ListItem::TypeName()));
	if (item == NULL)
		return NULL;

	item->SetName("");
	math::v4 cellSz = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSz, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	item->SetAdjust(1);

	if (row.isAnalogStick) {
		ui::Widget *icon = FindTypedChild(item, "list_item_1st_plane", ui::Plane::TypeName());
		if (icon != NULL) {
			intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(row.iconTexName));
			if (tex.get() != NULL) {
				icon->SetSize(math::v4(static_cast<float>(tex->GetWidth()),
					static_cast<float>(tex->GetHeight()), 0.0f, 0.0f),
					NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
				static_cast<ui::Plane *>(icon)->SetTexture(tex, 0, 0);
			}
		}
	} else {
		ui::Widget *firstText = FindTypedChild(item, "list_item_1st_text", ui::Text::TypeName());
		if (firstText != NULL) {
			SetTextFromId(firstText, row.labelId);
			firstText->AddEventListener(0x100004,
				new ui::EventCBListener(Ps1OnCustomRowFirstTextLayout, item), 1);
		}
	}

	ui::Widget *secondText = FindTypedChild(item, "list_item_2nd_text", ui::Text::TypeName());
	ui::Widget *secondPlane = FindTypedChild(item, "list_item_2nd_plane", ui::Plane::TypeName());
	SceUInt8 curChoice = g_compatSettings.customButtons[row.settingIndex];
	for (SceInt32 i = 0; i < 19; ++i) {
		if (s_customButtonChoices[i].value == curChoice) {
			if (secondText != NULL) {
				SetTextFromId(secondText, s_customButtonChoices[i].labelId);
				if (curChoice == 16) {
					static_cast<ui::Text *>(secondText)->SetLayoutAttribute(static_cast<graph::TextLayoutAttribute>(1), 1);
					scePafWidgetSetFontSize(secondText, 22.0f, graph::TextStyleAttribute_Point, 0, 0);
				}
				secondText->AddEventListener(0x100004,
					new ui::EventCBListener(Ps1OnCustomRowSecondTextLayout, item), 1);
			}
			if (secondPlane != NULL) {
				if (curChoice == 17 || curChoice == 18) {
					intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(
						IDParam(curChoice == 17 ? "tex_l1_Plus_r1" : "tex_l2_Plus_r2"));
					if (tex.get() != NULL) {
						secondPlane->SetSize(math::v4(static_cast<float>(tex->GetWidth()),
							static_cast<float>(tex->GetHeight()), 0.0f, 0.0f),
							NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
						static_cast<ui::Plane *>(secondPlane)->SetTexture(tex, 0, 0);
					}
					secondPlane->Show(0xff, NULL, NULL, 0.0f);
				} else {
					secondPlane->Hide(0xff, NULL, NULL, 0.0f);
				}
			}
			break;
		}
	}

	ui::Widget *btn = FindTypedChild(item, "list_item_assign_button", ui::Button::TypeName());
	if (btn != NULL) {
		btn->SetHitBox(1, math::v4(110.0f, 0.0f, 0.0f, 0.0f), math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(Ps1OnCustomButtonRowClick, NULL), 0);
		btn->Show(0xff, NULL, NULL, 0.0f);
	}
	return item;
}

/* 0x81048274 */
ui::ListItem *Ps1LeftStickPopupItemFactory::Create(CreateParam &param)
{
	Plugin::TemplateOpenParam tplParam;
	g_compatPlugin->TemplateOpen(param.m_parent, IDParam("list_item_04_template"), tplParam);

	ui::ListItem *item = static_cast<ui::ListItem *>(
		FindTypedChild(param.m_parent, "list_item04", ui::ListItem::TypeName()));
	if (item == NULL)
		return NULL;

	item->SetName("");
	math::v4 cellSz = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
	item->SetSize(cellSz, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	ui::Widget *btn = FindTypedChild(item, "list_item_button04", ui::Button::TypeName());
	if (btn != NULL) {
		intrusive_ptr<graph::Surface> tex = g_compatPlugin->GetTexture(IDParam(0x7C11E410u));
		if (tex.get() != NULL)
			static_cast<ui::Button *>(btn)->SetTexture(tex, 0, 0);
	}

	ui::Widget *t = FindTypedChild(item, "list_item_text04", ui::Text::TypeName());
	if (t != NULL && param.m_cell >= 0 && param.m_cell < 2) {
		SetTextFromId(t, s_leftStickOptions[param.m_cell].labelId);
		scePafWidgetSetFontSize(t, 52.0f, graph::TextStyleAttribute_Point, 0, 0);
	}
	return item;
}
