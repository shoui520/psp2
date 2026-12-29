/*
 * host_select_ui.cpp: Background, header/footer toolbar, busy/loading dialog,
 * error dialog, popup, and IME helpers for SceContentManager host_select_plugin.
 * Sony path:
 *   vsh/app/host_collabo/content_manager/src/host_select_plugin/
 * 3.650.011-TOOL: 0x81027d3c..0x8102bbd2, 0x8102db3c..0x8102dbcc
 */
#include "host_select_plugin.h"
#include "popup_list_view.h"

#include <framework.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <common/transition.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <graphics/text/text_style.h>
#include <timer/timer.h>
#include <timer/timerlistener.h>
#include <timer/timerlistenerlist.h>
#include <widget/w_dialog.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_plane.h>
#include <widget/w_button.h>
#include <widget/wutil.h>
#include <widget/core/environment.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <std/string.h>

/* Resource IDs from host_select_plugin.xml */
#define HS_SCENE_HEADER_FOOTER		0x8E7551ECu
#define HS_PAGE_BG			0x9573096Eu /* "page_bg" */
#define HS_PAGE_BG_ALT			0xF4677226u
#define HS_PAGE_DIALOG_BG		0xFE6D2458u /* "page_dialog_bg" */

#define HS_ID_BG			0x80F87C88u /* "bg" */
#define HS_ID_HEADER			0x594FD161u /* "header" */
#define HS_ID_HEADER_TITLE_BASE		0x41F9F0F9u /* "header_title_base" */
#define HS_ID_HEADER_TITLE		0xC379062Eu /* "header_title" */
#define HS_ID_HEADER_CLOSE		0x2D1E0809u /* "header_close" */
#define HS_ID_BACK			0x61BB8D29u /* "back" */
#define HS_ID_OPTION			0x14EB14ECu /* "option" */
#define HS_ID_FOOTER			0xD7EB6B34u /* "footer" */
#define HS_ID_FOOTER_BASE		0x441426ADu /* "footer_base" */
#define HS_ID_FOOTER_BACK		0xCC0FC0D2u /* "footer_back" */
#define HS_ID_FOOTER_BTN1		0xE20F3A60u
#define HS_ID_FOOTER_BTN2		0x1384D684u
#define HS_ID_LEFT_IMAGE		0x1CCD5C8Fu /* "left_image" */
#define HS_ID_RIGHT_IMAGE		0x86449C30u /* "right_image" */

#define HS_MSG_DELETE_DEVICES		0x0CF747CAu /* "msg_delete_devices" */
#define HS_SND_CLOSE_DIALOG		0xE0D9F918u /* "_common_snd12" */

#define HS_ERR_NET_IP_CHANGED_OUT	((int)0x804101A3u) /* SCE_NET_ERROR_EIPADDRCHANGED */
#define HS_ERR_AUTO_CONNECT_FAILED_OUT	((int)0x8041210Bu) /* SCE_NET_CTL_ERROR_AUTO_CONNECT_FAILED */

/* ---- Background page (0x81028180..0x8102848c) ---- */

class HsBgPage {
public:
	HsBgPage()
	{
		hsPageOpen(paf::IDParam(HS_PAGE_BG), 0);
		m_altBg = hsPageOpen(paf::IDParam(HS_PAGE_BG_ALT), 1);
		if (m_altBg != NULL)
			m_altBg->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	}

	virtual ~HsBgPage()
	{
		hsPageClose(paf::IDParam(HS_PAGE_BG_ALT));
		hsPageClose(paf::IDParam(HS_PAGE_BG));
		m_altBg = NULL;
	}

	paf::ui::Scene *m_altBg;
};

static HsBgPage *s_hsBg = NULL;

/* ---- Header / Footer toolbar (0x810295c4..0x8102b230) ---- */

static HsHeaderListener *s_hsActiveHeaderListener = NULL;
static paf::ui::Scene *s_hsScene = NULL;
static paf::ui::Widget *s_hsHeader = NULL;
static paf::ui::Widget *s_hsHeaderTitleBase = NULL;
static paf::ui::Widget *s_hsFooter = NULL;
static paf::ui::Widget *s_hsFooterBase = NULL;
static paf::ui::Widget *s_hsHeaderTitle = NULL;
static paf::ui::Widget *s_hsHeaderClose = NULL;
static paf::ui::Widget *s_hsBackBtn = NULL;
static paf::ui::Widget *s_hsOptionBtn = NULL;
static paf::ui::Widget *s_hsFooterBack = NULL;
static paf::ui::Widget *s_hsFooterBtn1 = NULL;
static paf::ui::Widget *s_hsFooterBtn2 = NULL;
static bool s_hsFooterVisible = false;
static bool s_hsBackEnabled = false;
static bool s_hsOptionEnabled = false;

static void hsOnHeaderButtonEvent(int eventId, paf::ui::Handler *widget,
				  paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)widget;
	(void)event;
	int buttonId = static_cast<int>(reinterpret_cast<uintptr_t>(userData));
	if (s_hsActiveHeaderListener != NULL && s_hsActiveHeaderListener->m_callback != NULL)
		s_hsActiveHeaderListener->m_callback->Invoke(buttonId);
}

/* 0x8102b096 */
class HsTitleResizeListener : public paf::ui::EventListener {
public:
	HsTitleResizeListener(float maxWidth, float yOffset)
		: m_maxWidth(maxWidth), m_yOffset(yOffset)
	{
	}

	virtual int Do(int eventId, paf::ui::Handler *widget, paf::ui::Event *event)
	{
		(void)eventId;
		(void)event;
		paf::ui::Text *text = static_cast<paf::ui::Text *>(widget);
		float fontSize = 0.0f;
		text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, fontSize);
		unsigned int lineCount = 0;
		text->GetLineCount(lineCount);
		if (fontSize != 24.0f && lineCount > 1) {
			scePafWidgetSetFontSize(text, 24.0f, paf::graph::TextStyleAttribute_Point,
						0, 0);
			paf::math::v4 size = *text->GetSize(0);
			size.set_x(m_maxWidth);
			text->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL);
			if (m_yOffset > 0.0f) {
				paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
				paf::math::v4 pos = text->GetPos(0, NULL, zero);
				pos.set_x(pos.extract_x() + m_yOffset);
				text->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL);
			}
		} else {
			text->DeleteEventListener(0x00100004, this);
			text->Show(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
		return 0;
	}

	float m_maxWidth;
	float m_yOffset;
};

/* ---- Busy / Loading dialog (0x810286ac..0x81028e28) ---- */

class HsBusyDialog;
static HsBusyDialog *s_hsBusyDialog = NULL;
static HostSelectCallback *s_hsBusyCallback = NULL;

class HsBusyTimerListener : public paf::TimerListener {
public:
	HsBusyTimerListener(HsBusyDialog *owner, unsigned int mode, const paf::wstring &msg)
		: paf::TimerListener(new paf::Timer(500.0f, 0, 0, -1, NULL), owner),
		  m_mode(mode),
		  m_message(msg)
	{
	}

	virtual void OnFinish(void *tickContext, void *userContext);

	unsigned int m_mode;
	paf::wstring m_message;
};

class HsBusyDialog {
public:
	HsBusyDialog();
	virtual ~HsBusyDialog();

	void OnDialogButton(SceInt32 button, SceInt32 param);
	void OpenLayout(const paf::wstring &msg, const CommonGuiDialogLayout *layout);
	void OpenDelayed(unsigned int mode, const paf::wstring &msg);
	void Setup(unsigned int mode, const paf::wstring &msg);

	SceInt32 m_dialogId;
	HsPowerTickGuard m_powerTick;
	HsBusyTimerListener *m_timerListener;
};

HsBusyDialog::HsBusyDialog()
	: m_dialogId(-1), m_timerListener(NULL)
{
	paf::ui::Scene *bg = hsPageOpen(paf::IDParam(HS_PAGE_DIALOG_BG), 5);
	paf::ui::Widget *plane = bg->FindChild(paf::IDParam(HS_ID_BG), 0);
	ScePafWidget_42C5A4D4(plane, 0, 0);
}

HsBusyDialog::~HsBusyDialog()
{
	hsPageClose(paf::IDParam(HS_PAGE_DIALOG_BG));
	if (m_timerListener != NULL)
		delete m_timerListener;
}

void HsBusyDialog::OnDialogButton(SceInt32 button, SceInt32)
{
	SceInt32 result = -3;
	switch (button) {
	case 2:
	case 4:
		result = 0;
		break;
	case 3:
	case 5:
		result = -1;
		break;
	default:
		break;
	}
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
	hsBusyDialogClose(result);
}

void HsBusyTimerListener::OnFinish(void *, void *)
{
	HsBusyDialog *owner = static_cast<HsBusyDialog *>(m_data);
	owner->OpenLayout(m_message, m_mode == 2 ? &SceCommonGuiDialog_2A68B4A4 : &SceCommonGuiDialog_F8B2D7E1);
	paf::TimerListenerList::s_default_list->Unregister(owner->m_timerListener);
	delete owner->m_timerListener;
	owner->m_timerListener = NULL;
}

class HsBusyDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (HsBusyDialog::*Method)(SceInt32, SceInt32);

	HsBusyDialogHandler(HsBusyDialog *target, Method method, SceInt32 param)
		: m_target(target), m_method(method), m_param(param)
	{
	}
	virtual ~HsBusyDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(button, m_param);
	}

	HsBusyDialog *m_target;
	Method m_method;
	SceInt32 m_param;
};

void HsBusyDialog::OpenLayout(const paf::wstring &msg, const CommonGuiDialogLayout *layout)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	param.handler = new HsBusyDialogHandler(this, &HsBusyDialog::OnDialogButton, 0);
	param.text.assign(msg);
	if (layout != NULL)
		param.layout = *layout;
	param.soundId = HS_SND_CLOSE_DIALOG;
	SceInt32 id = SceCommonGuiDialog_CCFCD9A6(&param);
	if (id >= 0)
		m_dialogId = id;
}

void HsBusyDialog::OpenDelayed(unsigned int mode, const paf::wstring &msg)
{
	m_timerListener = new HsBusyTimerListener(this, mode, msg);
	paf::TimerListenerList::ListenerParam lparam(m_timerListener, true, NULL, NULL);
	paf::TimerListenerList::s_default_list->Register(lparam);
}

void HsBusyDialog::Setup(unsigned int mode, const paf::wstring &msg)
{
	switch (mode) {
	case 0:
		OpenLayout(msg, &SceCommonGuiDialog_2A68B4A4);
		break;
	case 1:
		OpenLayout(msg, &SceCommonGuiDialog_F8B2D7E1);
		break;
	case 2:
	case 3:
		OpenDelayed(mode, msg);
		break;
	case 4:
		OpenLayout(msg, &SceCommonGuiDialog_6CD802FC);
		break;
	case 5: {
		OpenLayout(msg, &SceCommonGuiDialog_92752DE2);
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, 13);
		if (btn != NULL) {
			const wchar_t *label = hsGetString(paf::IDParam(HS_MSG_DELETE_DEVICES));
			paf::wstring text;
			if (label != NULL)
				text.assign(label, sce_paf_wcslen(label));
			btn->SetString(text);
		}
		break;
	}
	default:
		break;
	}

	if (mode <= 2) {
		m_powerTick.Enable();
	} else if (mode == 4 || mode == 5) {
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, 13);
		if (btn != NULL) {
			/* Clear RGB bits of button color matching 0x81028b30 */
			SceUInt32 *colorField = reinterpret_cast<SceUInt32 *>(
				reinterpret_cast<SceUInt8 *>(btn) + 0x274);
			*colorField &= 0xFF000000u;
		}
	}
}

/* ---- Error dialog (0x81028f3a..0x81029546) ---- */

class HsErrorDialog;
static HsErrorDialog *s_hsErrorDialog = NULL;
static HostSelectErrorCallback *s_hsErrorCallback = NULL;

class HsErrorDialog {
public:
	HsErrorDialog() : m_dialogId(-1) {}
	virtual ~HsErrorDialog() {}

	void OnDialogButton(SceInt32 param);
	void Open(int errorCode);

	SceInt32 m_dialogId;
};

void HsErrorDialog::OnDialogButton(SceInt32)
{
	m_dialogId = -1;
	hsErrorDialogClose(0);
}

class HsErrorDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (HsErrorDialog::*Method)(SceInt32);

	HsErrorDialogHandler(HsErrorDialog *target, Method method, SceInt32 param)
		: m_target(target), m_method(method), m_param(param)
	{
	}
	virtual ~HsErrorDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(m_param);
	}

	HsErrorDialog *m_target;
	Method m_method;
	SceInt32 m_param;
};

static int hsFormatErrorMessage(int errorCode, paf::wstring *outMsg,
				SceInt32 *outDefaultBtn, SceInt32 *outCancelBtn)
{
	HostSelectContext *ctx = g_hsContext;
	paf::IDParam param(0u);

	*outDefaultBtn = 0;
	*outCancelBtn = 0;

	if (errorCode > (int)0x805400CFu) {
		if (errorCode > (int)0x81000000u) {
#if FW_TYPE_TOOL
			if (errorCode > HS_ERROR_DEVKIT) {
#else
			if (errorCode > HS_ERROR_APP_RUNNING) {
#endif
				*outDefaultBtn = 2;
				*outCancelBtn = 1;
			} else {
				switch (errorCode) {
				case HS_ERROR_WRONG_PIN:
					param.SetIDHash(0x2C8AC020u);
					break;
				case HS_ERROR_CONNECT_USB:
					if (ctx->m_hostType == HS_HOST_PS3)
						param.SetIDHash(0x8D1AFF06u);
					else if (ctx->m_hostType == HS_HOST_NASNE)
						param.SetIDHash(0xA10A32B5u);
					else
						param.SetIDHash(0xF596DFBCu);
					break;
				case HS_ERROR_NOT_CONNECTED:
					if (ctx->m_hostType == HS_HOST_PS3) {
						param.SetIDHash((ctx->m_connectionType == 2) ?
								0x6EC6EF58u : 0xA1EB3F2Fu);
					} else if (ctx->m_hostType == HS_HOST_NASNE) {
						param.SetIDHash(0xA10A32B5u);
					} else {
						param.SetIDHash((ctx->m_connectionType == 2) ?
								0xB28EEB5Du : 0x23F0DAB8u);
					}
					break;
				case HS_ERROR_FAILED:
					*outDefaultBtn = 2;
					*outCancelBtn = 1;
					break;
				case HS_ERROR_APP_RUNNING:
					param.SetIDHash((ctx->m_connectionType == 2) ?
							0x6EC6EF58u : 0xE027C6B3u);
					break;
#if FW_TYPE_TOOL
				case HS_ERROR_DEVKIT:
					outMsg->assign(L"Not available on Development Kit and Testing Kit.");
					return errorCode;
#endif
				default:
					break;
				}
			}
		} else if (errorCode <= HS_ERROR_UPDATE_REQUIRED_NASNE) {
			switch (errorCode) {
			case HS_ERROR_NET_IP_CHANGED:
				errorCode = HS_ERR_NET_IP_CHANGED_OUT;
				break;
			case HS_ERROR_AUTO_CONNECT_FAILED:
				errorCode = HS_ERR_AUTO_CONNECT_FAILED_OUT;
				break;
			case HS_ERROR_CONNECT_FAILED:
				if (ctx->m_hostType == HS_HOST_PS3)
					param.SetIDHash(0xA1EB3F2Fu);
				else if (ctx->m_hostType == HS_HOST_NASNE)
					param.SetIDHash(0xA10A32B5u);
				else
					param.SetIDHash(0x23F0DAB8u);
				break;
			case HS_ERROR_DEVICE_CONNECTED_OTHER:
				param.SetIDHash(0x3C60BCA6u);
				break;
			case HS_ERROR_MAX_DEVICES:
				param.SetIDHash(0x362E6447u);
				break;
			case HS_ERROR_MAX_PS3_SYSTEMS:
				param.SetIDHash(0x3547FD1Eu);
				break;
			case HS_ERROR_REGISTER_FAILED:
				param.SetIDHash(0xE21D116Cu);
				break;
			case HS_ERROR_REGISTER_WRONG_PIN:
				param.SetIDHash(0xFF33D064u);
				break;
			case HS_ERROR_REGISTER_TIMEOUT:
				param.SetIDHash(0x271A8E12u);
				break;
			case HS_ERROR_UPDATE_REQUIRED_VITA:
				param.SetIDHash(0x6578516Fu);
				break;
			case HS_ERROR_UPDATE_REQUIRED_CMA:
				param.SetIDHash(0x546D7C0Eu);
				break;
			case HS_ERROR_UPDATE_REQUIRED_PS3:
				param.SetIDHash(0x54B013F8u);
				break;
			case HS_ERROR_UPDATE_REQUIRED_NASNE:
				param.SetIDHash(0x590737FFu);
				break;
			default:
				*outDefaultBtn = 2;
				*outCancelBtn = 1;
				break;
			}
		} else {
			*outDefaultBtn = 2;
			*outCancelBtn = 1;
		}
	} else if (errorCode == HS_ERROR_NET_UNAVAILABLE) {
		param.SetIDHash((ctx->m_hostType == HS_HOST_NASNE) ? 0x8ACFBFAAu : 0xEF8264A0u);
	} else {
		*outDefaultBtn = 2;
		*outCancelBtn = 1;
	}

	const wchar_t *msg = hsGetString(param);
	if (msg != NULL)
		outMsg->assign(msg, sce_paf_wcslen(msg));
	return errorCode;
}

void HsErrorDialog::Open(int errorCode)
{
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	param.handler = new HsErrorDialogHandler(this, &HsErrorDialog::OnDialogButton, 0);
	param.type = hsFormatErrorMessage(errorCode, &param.message,
					  &param.defaultButton, &param.cancelButton);
	SceInt32 id = SceCommonGuiDialog_20B141F1(&param);
	if (id >= 0)
		m_dialogId = id;
}

/* ---- Popup / IME globals (0x81027d3c..0x81028180, 0x8102b740..0x8102b798) ---- */

class HsPopup;
static HsPopup *s_hsPopup = NULL;
static HostSelectCallback *s_hsPopupCallback = NULL;
static void *s_hsActiveIme = NULL;

/* ---- Public UI API ---- */

void hsBgInit()
{
	s_hsBg = new HsBgPage();
}

void hsBgTerm()
{
	if (s_hsBg != NULL) {
		delete s_hsBg;
		s_hsBg = NULL;
	}
}

void hsBgShow()
{
	if (s_hsBg != NULL && s_hsBg->m_altBg != NULL)
		s_hsBg->m_altBg->Show(paf::common::transition::Type_SlideFromBottom1, NULL, NULL, 0.0f);
}

void hsBgHide()
{
	if (s_hsBg != NULL && s_hsBg->m_altBg != NULL) {
		paf::ui::Widget *bg = s_hsBg->m_altBg;
		float t = ScePafCommon_B48C9BDC(0.0f, bg,
						(paf::common::transition::Type)3, false, false);
		if (t > 0.0f) {
			paf::Timer *timer = new paf::Timer(350.0f, paf::Timer::FUNC_LINEAR,
							   0, -1, NULL);
			bg->Hide(0xFF, timer, NULL, t);
		} else {
			bg->Hide(0xFF, NULL, NULL, 0.0f);
		}
	}
}

void hsSetConnectImages(paf::ui::Widget *root, const paf::IDParam &leftId,
			const paf::IDParam &rightId)
{
	paf::ui::Widget *left = root->FindChild(paf::IDParam(HS_ID_LEFT_IMAGE), 0);
	if (left != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex = hsGetTexture(leftId);
		left->SetTexture(tex);
	}
	paf::ui::Widget *right = root->FindChild(paf::IDParam(HS_ID_RIGHT_IMAGE), 0);
	if (right != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> tex = hsGetTexture(rightId);
		right->SetTexture(tex);
	}
}

void hsHeaderFooterInit()
{
	s_hsScene = hsPageOpen(paf::IDParam(HS_SCENE_HEADER_FOOTER), 3);
	s_hsHeader = s_hsScene->FindChild(paf::IDParam(HS_ID_HEADER), 0);
	s_hsHeaderTitleBase = s_hsHeader->FindChild(paf::IDParam(HS_ID_HEADER_TITLE_BASE), 0);
	s_hsHeaderTitle = s_hsHeaderTitleBase->FindChild(paf::IDParam(HS_ID_HEADER_TITLE), 0);

	s_hsHeaderClose = s_hsScene->FindChild(paf::IDParam(HS_ID_HEADER_CLOSE), 0);
	s_hsHeaderClose->AddEventListener(0x10000008,
		new paf::ui::EventCBListener(hsOnHeaderButtonEvent, reinterpret_cast<void *>(0)),
		false);

	s_hsBackBtn = s_hsScene->FindChild(paf::IDParam(HS_ID_BACK), 0);
	s_hsBackBtn->AddEventListener(0x10000008,
		new paf::ui::EventCBListener(hsOnHeaderButtonEvent, reinterpret_cast<void *>(1)),
		false);

	s_hsOptionBtn = s_hsScene->FindChild(paf::IDParam(HS_ID_OPTION), 0);
	s_hsOptionBtn->AddEventListener(0x10000008,
		new paf::ui::EventCBListener(hsOnHeaderButtonEvent, reinterpret_cast<void *>(2)),
		false);

	s_hsFooter = s_hsScene->FindChild(paf::IDParam(HS_ID_FOOTER), 0);
	s_hsFooterBase = s_hsFooter->FindChild(paf::IDParam(HS_ID_FOOTER_BASE), 0);

	s_hsFooterBack = s_hsFooterBase->FindChild(paf::IDParam(HS_ID_FOOTER_BACK), 0);
	s_hsFooterBack->AddEventListener(0x10000008,
		new paf::ui::EventCBListener(hsOnHeaderButtonEvent, reinterpret_cast<void *>(3)),
		false);

	s_hsFooterBtn1 = s_hsFooterBase->FindChild(paf::IDParam(HS_ID_FOOTER_BTN1), 0);
	s_hsFooterBtn1->AddEventListener(0x10000008,
		new paf::ui::EventCBListener(hsOnHeaderButtonEvent, reinterpret_cast<void *>(4)),
		false);

	s_hsFooterBtn2 = s_hsFooterBase->FindChild(paf::IDParam(HS_ID_FOOTER_BTN2), 0);
	s_hsFooterBtn2->AddEventListener(0x10000008,
		new paf::ui::EventCBListener(hsOnHeaderButtonEvent, reinterpret_cast<void *>(5)),
		false);

	s_hsHeader->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	s_hsFooter->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	s_hsFooterVisible = false;
	s_hsBackEnabled = false;
	s_hsOptionEnabled = false;
}

void hsHeaderFooterTerm()
{
	hsPageClose(paf::IDParam(HS_SCENE_HEADER_FOOTER));
	s_hsActiveHeaderListener = NULL;
	s_hsScene = NULL;
	s_hsHeader = NULL;
	s_hsFooter = NULL;
	s_hsFooterBase = NULL;
	s_hsHeaderTitle = NULL;
	s_hsHeaderClose = NULL;
	s_hsBackBtn = NULL;
	s_hsOptionBtn = NULL;
	s_hsFooterBack = NULL;
	s_hsFooterBtn1 = NULL;
	s_hsFooterBtn2 = NULL;
}

void hsHeaderShow(int mode)
{
	if (s_hsScene == NULL)
		return;
	if (mode == 1) {
		s_hsHeader->Show(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
		ScePafCommon_6CF3A3C8(0.0f, s_hsScene, paf::common::transition::Type_SlideFromBottom1,
				      false, false);
	} else if (mode == 2) {
		ScePafCommon_6CF3A3C8(0.0f, s_hsHeaderTitleBase,
				      paf::common::transition::Type_SlideFromRight2, false, false);
		ScePafCommon_6CF3A3C8(0.0f, s_hsFooterBase,
				      paf::common::transition::Type_SlideFromRight2, false, false);
		s_hsHeaderTitleBase->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
		s_hsHeaderTitleBase->Show(paf::common::transition::Type_Reset,
					  new paf::Timer(33.4f, 0, 0, -1, NULL), NULL, 200.0f);
	} else if (mode == 3) {
		ScePafCommon_6CF3A3C8(0.0f, s_hsHeaderTitleBase,
				      paf::common::transition::Type_SlideFromLeft1, false, false);
		ScePafCommon_6CF3A3C8(0.0f, s_hsFooterBase,
				      paf::common::transition::Type_SlideFromLeft1, false, false);
		s_hsHeaderTitleBase->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
		s_hsHeaderTitleBase->Show(paf::common::transition::Type_Reset,
					  new paf::Timer(33.4f, 0, 0, -1, NULL), NULL, 200.0f);
	}
}

void hsHeaderHide(int mode)
{
	if (s_hsScene == NULL)
		return;
	if (mode == 2) {
		ScePafCommon_B48C9BDC(0.0f, s_hsHeaderTitleBase,
				      paf::common::transition::Type_SlideFromLeft1, false, false);
		ScePafCommon_B48C9BDC(0.0f, s_hsFooterBase,
				      paf::common::transition::Type_SlideFromLeft1, false, false);
		s_hsHeaderTitleBase->Hide(paf::common::transition::Type_Reset,
					  new paf::Timer(33.4f, 0, 0, -1, NULL), NULL, 0.0f);
	} else if (mode == 3) {
		ScePafCommon_B48C9BDC(0.0f, s_hsHeaderTitleBase,
				      paf::common::transition::Type_SlideFromRight2, false, false);
		ScePafCommon_B48C9BDC(0.0f, s_hsFooterBase,
				      paf::common::transition::Type_SlideFromRight2, false, false);
		s_hsHeaderTitleBase->Hide(paf::common::transition::Type_Reset,
					  new paf::Timer(33.4f, 0, 0, -1, NULL), NULL, 0.0f);
	} else if (mode == 4) {
		ScePafCommon_B48C9BDC(0.0f, s_hsScene,
				      paf::common::transition::Type_SlideFromBottom1, false, false);
		s_hsHeader->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

void hsHeaderSetVisible(bool visible)
{
	if (s_hsScene == NULL)
		return;
	if (visible)
		s_hsHeader->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	else
		s_hsHeader->Show(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);

	if (s_hsFooterVisible) {
		if (visible)
			s_hsFooter->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			s_hsFooter->Show(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

paf::ui::Widget *hsHeaderGetButton(int buttonId)
{
	switch (buttonId) {
	case 0: return s_hsHeaderClose;
	case 1: return s_hsBackBtn;
	case 2: return s_hsOptionBtn;
	case 3: return s_hsFooterBack;
	case 4: return s_hsFooterBtn1;
	case 5: return s_hsFooterBtn2;
	default: return NULL;
	}
}

void hsHeaderSetTitle(paf::ui::Widget *widget, const wchar_t *title, float extraWidth)
{
	paf::wstring current;
	widget->GetString(current, 0);
	bool same;
	{
		paf::wstring next;
		size_t len = 0;
		if (title != NULL)
			len = sce_paf_wcslen(title);
		next.assign(title, len);
		same = (sce_paf_wcscmp(current.c_str(), next.c_str()) == 0);
	}
	if (same)
		return;

	widget->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	paf::math::v4 size = *widget->GetSize(0);
	float maxWidth = size.extract_x();
	float yOffset = 0.0f;
	if (extraWidth > 0.0f) {
		maxWidth += extraWidth;
		yOffset = extraWidth * 0.5f;
	}
	widget->AddEventListener(0x00100004, new HsTitleResizeListener(maxWidth, yOffset), false);
	{
		paf::wstring next;
		size_t len = 0;
		if (title != NULL)
			len = sce_paf_wcslen(title);
		next.assign(title, len);
		widget->SetString(next);
	}
}

HsHeaderListener::HsHeaderListener() : m_callback(NULL)
{
	s_hsActiveHeaderListener = this;
}

HsHeaderListener::~HsHeaderListener()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
	if (s_hsActiveHeaderListener == this)
		s_hsActiveHeaderListener = NULL;
}

void HsHeaderListener::SetButtonText(int buttonId, const wchar_t *text)
{
	if (s_hsActiveHeaderListener != this)
		return;
	paf::ui::Widget *btn = NULL;
	switch (buttonId) {
	case 3:
		btn = s_hsFooterBack;
		break;
	case 4:
		btn = s_hsFooterBtn1;
		break;
	case 5:
		btn = s_hsFooterBtn2;
		break;
	default:
		break;
	}
	if (btn == NULL)
		return;

	{
		paf::wstring label;
		size_t len = 0;
		if (text != NULL)
			len = sce_paf_wcslen(text);
		label.assign(text, len);
		btn->SetString(label);
	}
	if (text != NULL)
		btn->Show(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	else
		btn->Hide(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
}

void HsHeaderListener::Apply(const HsHeaderConfig *cfg)
{
	if (m_callback != NULL)
		delete m_callback;
	m_callback = cfg->callback;
	if (s_hsActiveHeaderListener != this)
		return;

	s_hsHeaderTitleBase->Show(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
	s_hsHeaderTitleBase->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
				    paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL);
	s_hsFooterBase->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
			       paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL);
	static_cast<paf::ui::ButtonBase *>(s_hsFooterBack)->Enable(true);
	static_cast<paf::ui::ButtonBase *>(s_hsFooterBtn1)->Enable(true);
	static_cast<paf::ui::ButtonBase *>(s_hsFooterBtn2)->Enable(true);

	paf::wstring current;
	s_hsHeaderTitle->GetString(current, 0);
	int cmp;
	{
		paf::wstring next;
		const wchar_t *title = cfg->title;
		size_t len = 0;
		if (title != NULL)
			len = sce_paf_wcslen(title);
		next.assign(title, len);
		cmp = sce_paf_wcscmp(current.c_str(), next.c_str());
	}
	if (cmp != 0) {
		paf::math::v4 vec(0.0f, 0.0f, 0.0f, 0.0f);
		s_hsHeaderTitle->SetPos(vec, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL);
		{
			paf::ui::Widget *title = s_hsHeaderTitle;
			vec = *title->GetSize(0);
			vec.set_x(820.0f);
			title->SetSize(vec, NULL, paf::ui::Widget::ANIM_SIZE, 0, 0.0f, NULL);
		}
		scePafWidgetSetFontSize(s_hsHeaderTitle, 32.0f,
					paf::graph::TextStyleAttribute_Point, 0, 0);
		hsHeaderSetTitle(s_hsHeaderTitle, cfg->title, 58.0f);
	}

	SetButtonText(3, cfg->footerBack);
	SetButtonText(4, cfg->footerBtn1);
	SetButtonText(5, cfg->footerBtn2);

	if (!cfg->footerBack && !cfg->footerBtn1 && !cfg->footerBtn2) {
		if (s_hsFooterVisible) {
			s_hsFooterVisible = false;
			float t = ScePafCommon_B48C9BDC(
				0.0f, s_hsFooter,
				paf::common::transition::Type_SlideFromBottom2, false, false);
			if (t > 0.0f)
				s_hsFooter->Hide(
					paf::common::transition::Type_Reset,
					new paf::Timer(0.0f, 0, 0, -1, NULL), NULL, t);
			else
				s_hsFooter->Hide(paf::common::transition::Type_Reset,
						 NULL, NULL, 0.0f);
		}
	} else if (!s_hsFooterVisible) {
		s_hsFooterVisible = true;
		s_hsFooter->Show(paf::common::transition::Type_Reset, NULL, NULL, 0.0f);
		ScePafCommon_6CF3A3C8(0.0f, s_hsFooter,
				      paf::common::transition::Type_SlideFromBottom2,
				      false, false);
	}

	if (cfg->showBack) {
		if (!s_hsBackEnabled) {
			s_hsBackEnabled = true;
			ScePafWidget_44B22ACA(s_hsBackBtn, paf::common::transition::Type_Reset,
					      0.0f, 0, NULL);
		}
	} else if (s_hsBackEnabled) {
		s_hsBackEnabled = false;
		ScePafWidget_F1176ACC(s_hsBackBtn, paf::common::transition::Type_Reset,
				      0.0f, 0, NULL);
	}

	if (cfg->showOption) {
		if (!s_hsOptionEnabled) {
			s_hsOptionEnabled = true;
			ScePafWidget_44B22ACA(s_hsOptionBtn, paf::common::transition::Type_Reset,
					      0.0f, 0, NULL);
		}
	} else if (s_hsOptionEnabled) {
		s_hsOptionEnabled = false;
		ScePafWidget_F1176ACC(s_hsOptionBtn, paf::common::transition::Type_Reset,
				      0.0f, 0, NULL);
	}
}

void HsHeaderListener::SetButtonEnabled(int buttonId, bool enable, bool immediate)
{
	if (s_hsActiveHeaderListener != this)
		return;
	paf::ui::Widget *btn = NULL;
	switch (buttonId) {
	case 3:
		btn = s_hsFooterBack;
		break;
	case 4:
		btn = s_hsFooterBtn1;
		break;
	case 5:
		btn = s_hsFooterBtn2;
		break;
	default:
		break;
	}
	if (btn == NULL)
		return;
	bool instant = !immediate;
	if (enable)
		static_cast<paf::ui::ButtonBase *>(btn)->Enable(instant);
	else
		static_cast<paf::ui::ButtonBase *>(btn)->Disable(instant);
}

paf::ui::Widget *HsHeaderListener::GetButton(int buttonId)
{
	if (s_hsActiveHeaderListener != this)
		return NULL;
	switch (buttonId) {
	case 0: return s_hsHeaderClose;
	case 1: return s_hsBackBtn;
	case 2: return s_hsOptionBtn;
	case 3: return s_hsFooterBack;
	case 4: return s_hsFooterBtn1;
	case 5: return s_hsFooterBtn2;
	default: return NULL;
	}
}

/* 0x8102afea */
void HsHeaderListener::SetButtonKeycode(int buttonId, SceUInt32 keycode)
{
	if (s_hsActiveHeaderListener != this || buttonId != 0 || s_hsHeaderClose == NULL)
		return;
	if (keycode != 0)
		ScePafWidget_21125870(s_hsHeaderClose, keycode);
	else if (s_hsHeaderClose->m_bound_keycode)
		ScePafWidget_164BFFA5(s_hsHeaderClose, s_hsHeaderClose->m_keycode);
}

void hsBusyDialogInit()
{
	s_hsBusyDialog = NULL;
	s_hsBusyCallback = NULL;
}

void hsBusyDialogDismiss()
{
	if (s_hsBusyDialog == NULL)
		return;
	if (s_hsBusyDialog->m_timerListener != NULL) {
		paf::TimerListenerList::s_default_list->Unregister(
			s_hsBusyDialog->m_timerListener);
		delete s_hsBusyDialog->m_timerListener;
		s_hsBusyDialog->m_timerListener = NULL;
	}
	if (s_hsBusyDialog->m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(s_hsBusyDialog->m_dialogId);
	delete s_hsBusyDialog;
	s_hsBusyDialog = NULL;
	if (s_hsBusyCallback != NULL) {
		delete s_hsBusyCallback;
		s_hsBusyCallback = NULL;
	}
}

void hsBusyDialogTerm()
{
	hsBusyDialogDismiss();
}

void hsBusyDialogClose(int result)
{
	if (s_hsBusyDialog == NULL)
		return;
	if (s_hsBusyDialog->m_timerListener != NULL) {
		paf::TimerListenerList::s_default_list->Unregister(
			s_hsBusyDialog->m_timerListener);
		delete s_hsBusyDialog->m_timerListener;
		s_hsBusyDialog->m_timerListener = NULL;
	}
	if (s_hsBusyDialog->m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(s_hsBusyDialog->m_dialogId);
	delete s_hsBusyDialog;
	s_hsBusyDialog = NULL;

	HostSelectCallback *cb = s_hsBusyCallback;
	s_hsBusyCallback = NULL;
	if (cb != NULL) {
		if (result != -2)
			cb->Invoke(result);
		delete cb;
	}
}

int hsBusyDialogOpen(unsigned int mode, const paf::wstring &message, HostSelectCallback *cb)
{
	if (s_hsBusyDialog != NULL)
		hsBusyDialogClose(-2);
	hsImeEndEdit();
	hsPopupClose();

	s_hsBusyDialog = new HsBusyDialog();
	if (s_hsBusyDialog == NULL) {
		if (cb != NULL)
			delete cb;
		return HS_ERROR_OUT_OF_MEMORY;
	}
	s_hsBusyDialog->Setup(mode, message);
	s_hsBusyCallback = cb;
	return 0;
}

void hsErrorDialogInit()
{
	s_hsErrorDialog = NULL;
	s_hsErrorCallback = NULL;
}

void hsErrorDialogTerm()
{
	if (s_hsErrorDialog != NULL) {
		if (s_hsErrorDialog->m_dialogId >= 0)
			SceCommonGuiDialog_BC311DC0(s_hsErrorDialog->m_dialogId);
		delete s_hsErrorDialog;
		s_hsErrorDialog = NULL;
		if (s_hsErrorCallback != NULL) {
			delete s_hsErrorCallback;
			s_hsErrorCallback = NULL;
		}
	}
}

void hsErrorDialogClose(int result)
{
	if (s_hsErrorDialog == NULL)
		return;
	if (s_hsErrorDialog->m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(s_hsErrorDialog->m_dialogId);
	delete s_hsErrorDialog;
	s_hsErrorDialog = NULL;

	HostSelectErrorCallback *cb = s_hsErrorCallback;
	s_hsErrorCallback = NULL;
	if (cb != NULL) {
		if (result != -2)
			cb->Invoke();
		delete cb;
	}
}

int hsErrorDialogOpen(int errorCode, HostSelectErrorCallback *cb)
{
	if (s_hsErrorDialog != NULL) {
		if (s_hsErrorDialog->m_dialogId >= 0)
			SceCommonGuiDialog_BC311DC0(s_hsErrorDialog->m_dialogId);
		delete s_hsErrorDialog;
		s_hsErrorDialog = NULL;
		if (s_hsErrorCallback != NULL) {
			delete s_hsErrorCallback;
			s_hsErrorCallback = NULL;
		}
	}
	hsImeEndEdit();
	hsPopupClose();
	hsBusyDialogClose(-2);

	s_hsErrorDialog = new HsErrorDialog();
	if (s_hsErrorDialog == NULL) {
		if (cb != NULL)
			delete cb;
		return HS_ERROR_OUT_OF_MEMORY;
	}
	s_hsErrorDialog->Open(errorCode);
	s_hsErrorCallback = cb;
	return 0;
}

/* ---- IME text box wrapper (0x8102bd7e..0x8102c138) ---- */

HsImeTextBox::HsImeTextBox()
	: m_textBox(NULL), m_input(NULL), m_callback(NULL), m_state(1), m_flag(false)
{
}

HsImeTextBox::~HsImeTextBox()
{
	if (m_callback != NULL)
		delete m_callback;
}

void HsImeTextBox::Init(paf::ui::TextBox *textBox, HostPinInput *input,
			HostSelectTextCallback *callback)
{
	m_textBox = textBox;
	m_input = input;
	m_callback = callback;
	textBox->SetMaxLength(input->m_maxLen);
	{
		paf::wstring text;
		const wchar_t *str = input->m_buf;
		size_t len = 0;
		if (str != NULL)
			len = sce_paf_wcslen(str);
		text.assign(str, len);
		textBox->SetString(text);
	}
	paf::ui::TextBox::ImeParam param;
	if (input->m_fieldType == 0) {
		param.type = 2;
		param.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *,
							    const wchar_t *, uint32_t)>(
			ScePafWidget_48D5B0D2);
	}
	textBox->SetImeParam(param);
	textBox->AddEventListener(0x10000007,
		new HsPageEventListener<HsImeTextBox>(
			this, &HsImeTextBox::OnEditBegin, 0), false);
	textBox->AddEventListener(0x1000000B,
		new HsPageEventListener<HsImeTextBox>(
			this, &HsImeTextBox::OnEnterPressed, 0), false);
	textBox->AddEventListener(0x10000008,
		new HsPageEventListener<HsImeTextBox>(
			this, &HsImeTextBox::OnEditEnd, 0), false);
}

void HsImeTextBox::SyncFromField()
{
	if (m_textBox != NULL) {
		if (m_input != NULL) {
			paf::wstring text;
			const wchar_t *str = m_input->m_buf;
			size_t len = 0;
			if (str != NULL)
				len = sce_paf_wcslen(str);
			text.assign(str, len);
			m_textBox->SetString(text);
		}
	}
}

void HsImeTextBox::OnEditBegin(paf::ui::EventListener *, int,
			       paf::ui::Handler *, paf::ui::Event *, int)
{
	if (s_hsErrorDialog != NULL || s_hsBusyDialog != NULL) {
		m_state = 2;
		m_textBox->EndEdit();
		return;
	}
	m_state = 1;
	if (!m_flag)
		hsPlayCommonSE(0, 1.0f);
	m_flag = false;
	hsHeaderSetVisible(true);
}

void HsImeTextBox::OnEnterPressed(paf::ui::EventListener *, int,
				  paf::ui::Handler *, paf::ui::Event *, int)
{
	m_state = 0;
	paf::wstring text;
	m_textBox->GetString(text);
	if (m_callback != NULL)
		m_callback->Invoke(text.c_str());
	m_textBox->EndEdit();
}

void HsImeTextBox::OnEditEnd(paf::ui::EventListener *, int,
			     paf::ui::Handler *, paf::ui::Event *, int)
{
	hsHeaderSetVisible(false);
	if (s_hsActiveIme != NULL) {
		m_flag = true;
	} else if (m_state == 1) {
		paf::wstring text;
		m_textBox->GetString(text);
		if (m_callback != NULL)
			m_callback->Invoke(text.c_str());
	}
}

void hsImeInit()
{
	s_hsActiveIme = NULL;
}

void hsImeEndEdit()
{
	s_hsActiveIme = NULL;
	paf::ui::TextBoxEditListener *listener = paf::ui::wutil::GetEditListener();
	if (listener != NULL) {
		paf::ui::TextBox *tb = listener->GetTextBox();
		if (tb != NULL)
			tb->EndEdit();
	}
}

void hsImeTerm()
{
	s_hsActiveIme = NULL;
	paf::ui::TextBoxEditListener *listener = paf::ui::wutil::GetEditListener();
	if (listener != NULL) {
		paf::ui::TextBox *tb = listener->GetTextBox();
		if (tb != NULL)
			tb->EndEdit();
	}
}

/* ---- Popup option menu (0x81027d3c..0x81028180) ---- */

class HsPopup {
public:
	HsPopup() : m_openState(-1) {}
	virtual ~HsPopup() {}

	void Open(const paf::vector<PopupListItemData> &items);
	void OnClosed(int index, int param);

	int m_openState;
};

class HsPopupCloseCallback : public PopupListCloseCallback {
public:
	typedef void (HsPopup::*Method)(int, int);

	HsPopupCloseCallback(HsPopup *owner, Method method)
		: m_owner(owner), m_method(method), m_param(0) {}
	virtual ~HsPopupCloseCallback() {}

	virtual void Invoke(int32_t selectedIndex)
	{
		if (m_owner != NULL && m_method != NULL)
			(m_owner->*m_method)(selectedIndex, m_param);
	}

	HsPopup *m_owner;
	Method m_method;
	int m_param;
};

/* 0x81027e10 */
void HsPopup::Open(const paf::vector<PopupListItemData> &items)
{
	PopupListViewConfig cfg;
	cfg.style = 3;
	paf::Plugin *plugin = (g_hsController != NULL) ? g_hsController->m_plugin : NULL;
	cfg.plugin = plugin;
	cfg.pagePriority = plugin->m_draw_priority - 4;
	cfg.anchorWidget = hsHeaderGetButton(2);
	cfg.anchorRadius = 42.0f;
	cfg.minSize = paf::math::v4(200.0f, 0.0f, 0.0f, 0.0f);
	cfg.maxSize = paf::math::v4(760.0f, 0.0f, 0.0f, 0.0f);
	cfg.leftPad = 20.0f;
	cfg.rightPad = 20.0f;
	cfg.playSe = false;
	cfg.closeCb = new HsPopupCloseCallback(this, &HsPopup::OnClosed);
	cfg.items = items;
	cfg.itemCount = static_cast<int32_t>(items.size());
	PopupListViewOpen(cfg, 0, 0);
	m_openState = 0;
}

/* 0x81028102 */
void HsPopup::OnClosed(int index, int)
{
	m_openState = -1;
	if (index < 0)
		hsPlayCommonSE(1, 1.0f);
	if (s_hsPopup != NULL) {
		if (s_hsPopup->m_openState >= 0)
			PopupListViewPopTo(0);
		delete s_hsPopup;
		s_hsPopup = NULL;
		HostSelectCallback *cb = s_hsPopupCallback;
		if (cb != NULL) {
			s_hsPopupCallback = NULL;
			cb->Invoke(index);
			delete cb;
		}
	}
}

/* 0x81027d3c */
void hsPopupInit()
{
	s_hsPopup = NULL;
	s_hsPopupCallback = NULL;
}

/* 0x81027d54 */
void hsPopupClose()
{
	if (s_hsPopup != NULL) {
		if (s_hsPopup->m_openState >= 0)
			PopupListViewPopTo(0);
		delete s_hsPopup;
		s_hsPopup = NULL;
		if (s_hsPopupCallback != NULL) {
			delete s_hsPopupCallback;
			s_hsPopupCallback = NULL;
		}
	}
}

/* 0x81028016 */
int hsPopupOpen(const paf::vector<PopupListItemData> &items, HostSelectCallback *cb)
{
	if (s_hsPopup != NULL) {
		if (s_hsPopup->m_openState >= 0)
			PopupListViewPopTo(0);
		delete s_hsPopup;
		s_hsPopup = NULL;
		HostSelectCallback *prevCb = s_hsPopupCallback;
		if (prevCb != NULL) {
			s_hsPopupCallback = NULL;
			prevCb->Invoke(-1);
			delete prevCb;
		}
	}
	s_hsPopup = new HsPopup();
	if (s_hsPopup == NULL) {
		if (cb != NULL)
			delete cb;
		return HS_ERROR_OUT_OF_MEMORY;
	}
	s_hsPopup->Open(items);
	s_hsPopupCallback = cb;
	return 0;
}

/* 0x81027db2 */
void hsPopupTerm()
{
	if (s_hsPopup != NULL) {
		if (s_hsPopup->m_openState >= 0)
			PopupListViewPopTo(0);
		delete s_hsPopup;
		s_hsPopup = NULL;
		if (s_hsPopupCallback != NULL) {
			delete s_hsPopupCallback;
			s_hsPopupCallback = NULL;
		}
	}
}

/* 0x8102bb54 */
void hsUiInit()
{
	hsBgInit();
	hsHeaderFooterInit();
	hsErrorDialogInit();
	hsBusyDialogInit();
	hsImeInit();
	hsPopupInit();

	int priority = 0;
	if (g_hsController != NULL && g_hsController->m_plugin != NULL)
		priority = g_hsController->m_plugin->m_draw_priority;
	paf::ui::EntryRange range;
	range.m_first = static_cast<unsigned int>(priority - 3);
	range.m_last = static_cast<unsigned int>(priority);
	ScePafWidget_094DF388(paf::Framework::Instance()->GetEnvironmentInstance(), &range);
}

void hsErrorDialogDismiss()
{
	if (s_hsErrorDialog != NULL) {
		if (s_hsErrorDialog->m_dialogId >= 0)
			SceCommonGuiDialog_BC311DC0(s_hsErrorDialog->m_dialogId);
		delete s_hsErrorDialog;
		s_hsErrorDialog = NULL;
		if (s_hsErrorCallback != NULL) {
			delete s_hsErrorCallback;
			s_hsErrorCallback = NULL;
		}
	}
}

void hsCloseStepUi()
{
	hsImeEndEdit();
	hsPopupClose();
	hsBusyDialogDismiss();
	hsErrorDialogDismiss();
}

/* 0x8102bbb6 */
void hsUiTerm()
{
	hsPopupTerm();
	hsImeTerm();
	hsBusyDialogTerm();
	hsErrorDialogTerm();
	hsHeaderFooterTerm();
	hsBgTerm();
}
