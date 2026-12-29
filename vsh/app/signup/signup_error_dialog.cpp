/*
 * signup_error_dialog.cpp: page_error, page_error_with_title, error message
 * lookup, checklist notices, and CommonGuiMessageDialog fallback
 * (0x8101e870..0x8102016e).
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/w_button_base.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "signup_env.h"
#include "signup_internal.h"
#include "signup_plugin.h"
#include "signup_ui_base.h"

extern "C" {
int32_t sceRegMgrIsBlueScreen(uint32_t errorCode);
int32_t SceShellUtil_BB54D049(int32_t mode, uint32_t errorCode, int32_t opt);
}

using namespace paf;
using namespace paf::ui;

#define RCO_PAGE_ERROR				0x70161365U
#define RCO_PAGE_ERROR_WITH_TITLE		0xD691F89CU
#define RCO_BASE				0x1405DF66U
#define RCO_SCROLL_VIEW				0xC8E58A1FU
#define RCO_SCROLLBAR				0xD2C8F0C2U
#define RCO_SCROLL_BASE				0x514BC8E5U
#define RCO_TITLE				0x3C6DE1B7U
#define RCO_OK_BUTTON				0xCB4F8CA9U
#define RCO_TEMPLATE_ERROR			0xDC7D0936U
#define RCO_TEMPLATE_ERROR_DIALOG		0x06A73A4EU
#define RCO_TEMPLATE_ERROR_ITEMIZE		0x539C700AU
#define RCO_TEMPLATE_ERROR_ITEMIZE_DIALOG	0xB02BB2F2U
#define RCO_ERROR_MSG				0x8A59ACDDU
#define RCO_ERROR_ITEMIZE_MSG			0xB4EF5C28U
#define RCO_ERROR_ITEMIZE_MARK			0x1AA7D054U
#define RCO_STYLE_ERROR_EDGE			0x029DCE97U
#define RCO_STYLE_ERROR_TITLE_EDGE		0x2F02B8C7U

/* RCO message IDs mapped by error code (0x8101e93c). */
#define RCO_MSG_ERROR_CANNOT_USE_INFO		0x305E6DDFU
#define RCO_MSG_ERROR_NOT_ELIGIBLE		0xC359A210U
#define RCO_MSG_ERROR_WRONG_EMAIL		0x462FD403U
#define RCO_MSG_REENTER_PW_CONDITIONS		0x970B278BU
#define RCO_MSG_PW_NOTICE4			0x33750881U
#define RCO_MSG_PW_NOTICE6			0xA7DA53EDU
#define RCO_MSG_ERROR_INVALID_CHAR		0xD25537E8U
#define RCO_MSG_REENTER_ONLINE_ID_CONDITIONS	0x61E9A49CU
#define RCO_MSG_ERROR_SERVER_DISCONNECT		0x5EB9A66FU
#define RCO_MSG_ERROR_KR_DEVICE_LIMIT		0xEDDAFC59U
#define RCO_MSG_ERROR_SERVICE_UNAVAIL_COUNTRY	0x546E63C5U
#define RCO_MSG_ERROR_WRONG_ID_OR_PW_LOCAL	0x0DDF4EC9U
#define RCO_MSG_ERROR_SERVER_TIMEOUT		0xADAF0EBAU
#define RCO_MSG_ERROR_WRONG_SIGNIN_ID_PW	0xD7D2840BU
#define RCO_MSG_ERROR_ACCOUNT_SUSPENDED		0x6FF4BFE4U
#define RCO_MSG_ERROR_DEVICE_SUSPENDED		0x391BA5FAU
#define RCO_MSG_ERROR_CC_CANNOT_USE		0x72A0AEA5U
#define RCO_MSG_ERROR_ADDRESS_INVALID		0x84A8F1B0U
#define RCO_MSG_ERROR_CC_INVALID		0xDDB985B6U
#define RCO_MSG_ERROR_CC_EXPIRED		0xD284CD71U
#define RCO_MSG_ERROR_CANNOT_USE_PSN		0x079BB341U
#define RCO_MSG_SIGNIN_ID_UNAVAILABLE		0xDBE504BCU
#define RCO_MSG_ONLINE_ID_ALREADY_USED		0x3031F7B0U
#define RCO_MSG_ONLINE_ID_UNAVAILABLE		0x19FB97E6U
#define RCO_MSG_ERROR_MAX_ASSOCIATED		0x57C1B47DU
#define RCO_MSG_ERROR_MAX_LINKED		0xCF31F8FDU
#define RCO_MSG_ERROR_RRN_KR			0xDBBD3AB1U
#define RCO_MSG_ERROR_SIGNIN_ID_NOT_FOUND	0xE214C7EAU
#define RCO_MSG_ERROR_COUNTRY_MISMATCH		0x1DDCA272U
#define RCO_MSG_ERROR_CC_REJECTED		0x3498373EU
#define RCO_MSG_ERROR_MASTER_ACTION_REQ		0x5FF1D56CU
#define RCO_MSG_ERROR_MASTER_PW_CHANGED		0xE28E2506U
#define RCO_MSG_ERROR_SERVICE_MAINTENANCE	0xD679B275U

#define RCO_MSG_ONLINE_ID_NOTICE12		0xE38ABDC6U
#define RCO_MSG_ONLINE_ID_NOTICE2		0xF95C5E43U
#define RCO_MSG_ONLINE_ID_NOTICE3		0x780F5C22U
#define RCO_MSG_ONLINE_ID_NOTICE7		0x27C40C12U
#define RCO_MSG_PW_NOTICE1			0xFE9BC4DBU
#define RCO_MSG_PW_NOTICE2			0xBDC9EA3DU
#define RCO_MSG_PW_NOTICE3			0x60695FB3U
#define RCO_MSG_PW_NOTICE5			0x6C6D342DU

#define SIGNUP_ERR_OUT_OF_MEM			static_cast<int32_t>(0x80AF0022U)

/* Telemetry event IDs logged by SignupEventSend (0x8101fcf4). */
#define SIGNUP_EV_ERR_NOT_ELIGIBLE		30700
#define SIGNUP_EV_ERR_RRN_KR			30701
#define SIGNUP_EV_ERR_ONLINE_ID_RULE		30702
#define SIGNUP_EV_ERR_ONLINE_ID_UNAVAIL		30703
#define SIGNUP_EV_ERR_WRONG_EMAIL		30704
#define SIGNUP_EV_ERR_PW_RULE			30705
#define SIGNUP_EV_ERR_PW_MISMATCH		30707

static const math::v4 s_errorDialogBgColor(0.15f, 0.13f, 0.26f, 1.0f);

static void SignupErrorLookupMessage(int32_t errorCode, wstring *outMessage)
{
	IDParam msgId;
	msgId.SetIDHash(0);

	if (errorCode > static_cast<int32_t>(0x80551004U)) {
		if (errorCode > static_cast<int32_t>(0x81000000U)) {
			if (errorCode <= static_cast<int32_t>(0x8100000DU)) {
				switch (errorCode) {
				case static_cast<int32_t>(0x81000001U):
					msgId.SetIDHash(RCO_MSG_ERROR_CANNOT_USE_INFO);
					break;
				case static_cast<int32_t>(0x81000002U):
					msgId.SetIDHash(RCO_MSG_ERROR_NOT_ELIGIBLE);
					break;
				case static_cast<int32_t>(0x81000003U):
					msgId.SetIDHash(RCO_MSG_ERROR_WRONG_EMAIL);
					break;
				case static_cast<int32_t>(0x81000004U):
					msgId.SetIDHash(RCO_MSG_REENTER_PW_CONDITIONS);
					break;
				case static_cast<int32_t>(0x81000005U):
					msgId.SetIDHash(RCO_MSG_PW_NOTICE4);
					break;
				case static_cast<int32_t>(0x81000006U):
					msgId.SetIDHash(RCO_MSG_PW_NOTICE6);
					break;
				case static_cast<int32_t>(0x81000007U):
					msgId.SetIDHash(RCO_MSG_ERROR_INVALID_CHAR);
					break;
				case static_cast<int32_t>(0x81000008U):
					msgId.SetIDHash(RCO_MSG_REENTER_ONLINE_ID_CONDITIONS);
					break;
				case static_cast<int32_t>(0x81000009U):
					msgId.SetIDHash(RCO_MSG_ERROR_SERVER_DISCONNECT);
					break;
				case static_cast<int32_t>(0x8100000AU):
					msgId.SetIDHash(RCO_MSG_ERROR_KR_DEVICE_LIMIT);
					break;
				case static_cast<int32_t>(0x8100000BU):
					break;
				case static_cast<int32_t>(0x8100000CU):
					msgId.SetIDHash(RCO_MSG_ERROR_SERVICE_UNAVAIL_COUNTRY);
					break;
				case static_cast<int32_t>(0x8100000DU):
					msgId.SetIDHash(RCO_MSG_ERROR_WRONG_ID_OR_PW_LOCAL);
					break;
				}
			}
		} else if (errorCode <= static_cast<int32_t>(0x8055107DU)) {
			switch (errorCode) {
			case static_cast<int32_t>(0x80551005U):
				msgId.SetIDHash(RCO_MSG_ERROR_SERVER_TIMEOUT);
				break;
			case static_cast<int32_t>(0x80551006U):
			case static_cast<int32_t>(0x80551007U):
			case static_cast<int32_t>(0x80551008U):
			case static_cast<int32_t>(0x80551009U):
			case static_cast<int32_t>(0x8055100AU):
			case static_cast<int32_t>(0x8055100BU):
			case static_cast<int32_t>(0x8055100CU):
			case static_cast<int32_t>(0x8055100DU):
			case static_cast<int32_t>(0x8055100EU):
			case static_cast<int32_t>(0x8055100FU):
			case static_cast<int32_t>(0x80551010U):
			case static_cast<int32_t>(0x80551011U):
			case static_cast<int32_t>(0x80551012U):
			case static_cast<int32_t>(0x80551013U):
			case static_cast<int32_t>(0x80551015U):
			case static_cast<int32_t>(0x80551016U):
			case static_cast<int32_t>(0x80551017U):
			case static_cast<int32_t>(0x80551018U):
			case static_cast<int32_t>(0x80551019U):
			case static_cast<int32_t>(0x8055101AU):
			case static_cast<int32_t>(0x8055101EU):
			case static_cast<int32_t>(0x8055101FU):
			case static_cast<int32_t>(0x80551020U):
			case static_cast<int32_t>(0x80551021U):
			case static_cast<int32_t>(0x80551022U):
			case static_cast<int32_t>(0x80551023U):
			case static_cast<int32_t>(0x80551024U):
			case static_cast<int32_t>(0x80551025U):
			case static_cast<int32_t>(0x80551026U):
			case static_cast<int32_t>(0x80551028U):
			case static_cast<int32_t>(0x80551029U):
			case static_cast<int32_t>(0x8055102EU):
			case static_cast<int32_t>(0x8055102FU):
			case static_cast<int32_t>(0x80551030U):
			case static_cast<int32_t>(0x80551031U):
			case static_cast<int32_t>(0x80551033U):
			case static_cast<int32_t>(0x80551034U):
			case static_cast<int32_t>(0x80551035U):
			case static_cast<int32_t>(0x80551036U):
			case static_cast<int32_t>(0x80551037U):
			case static_cast<int32_t>(0x80551038U):
			case static_cast<int32_t>(0x80551039U):
			case static_cast<int32_t>(0x8055103AU):
			case static_cast<int32_t>(0x8055103BU):
			case static_cast<int32_t>(0x8055103CU):
			case static_cast<int32_t>(0x8055103DU):
			case static_cast<int32_t>(0x8055103EU):
			case static_cast<int32_t>(0x8055103FU):
			case static_cast<int32_t>(0x80551040U):
			case static_cast<int32_t>(0x80551043U):
			case static_cast<int32_t>(0x80551045U):
			case static_cast<int32_t>(0x8055104AU):
			case static_cast<int32_t>(0x8055104DU):
			case static_cast<int32_t>(0x8055104FU):
			case static_cast<int32_t>(0x80551053U):
			case static_cast<int32_t>(0x80551054U):
			case static_cast<int32_t>(0x80551055U):
			case static_cast<int32_t>(0x80551057U):
			case static_cast<int32_t>(0x80551059U):
			case static_cast<int32_t>(0x8055105BU):
			case static_cast<int32_t>(0x8055105CU):
			case static_cast<int32_t>(0x8055105DU):
			case static_cast<int32_t>(0x8055105FU):
			case static_cast<int32_t>(0x80551060U):
			case static_cast<int32_t>(0x80551061U):
			case static_cast<int32_t>(0x80551062U):
			case static_cast<int32_t>(0x80551063U):
			case static_cast<int32_t>(0x80551065U):
			case static_cast<int32_t>(0x80551066U):
			case static_cast<int32_t>(0x80551067U):
			case static_cast<int32_t>(0x80551068U):
			case static_cast<int32_t>(0x80551069U):
			case static_cast<int32_t>(0x8055106AU):
			case static_cast<int32_t>(0x8055106BU):
			case static_cast<int32_t>(0x8055106CU):
			case static_cast<int32_t>(0x8055106DU):
			case static_cast<int32_t>(0x8055106EU):
			case static_cast<int32_t>(0x8055106FU):
			case static_cast<int32_t>(0x80551070U):
			case static_cast<int32_t>(0x80551071U):
			case static_cast<int32_t>(0x80551072U):
			case static_cast<int32_t>(0x80551073U):
			case static_cast<int32_t>(0x80551074U):
			case static_cast<int32_t>(0x80551075U):
			case static_cast<int32_t>(0x80551076U):
			case static_cast<int32_t>(0x80551077U):
			case static_cast<int32_t>(0x80551078U):
			case static_cast<int32_t>(0x80551079U):
			case static_cast<int32_t>(0x8055107AU):
			case static_cast<int32_t>(0x8055107BU):
			case static_cast<int32_t>(0x8055107CU):
				break;
			case static_cast<int32_t>(0x80551014U):
				msgId.SetIDHash(RCO_MSG_ERROR_WRONG_SIGNIN_ID_PW);
				break;
			case static_cast<int32_t>(0x8055101BU):
			case static_cast<int32_t>(0x8055101CU):
				msgId.SetIDHash(RCO_MSG_ERROR_ACCOUNT_SUSPENDED);
				break;
			case static_cast<int32_t>(0x8055101DU):
				msgId.SetIDHash(RCO_MSG_ERROR_DEVICE_SUSPENDED);
				break;
			case static_cast<int32_t>(0x80551027U):
			case static_cast<int32_t>(0x8055102DU):
			case static_cast<int32_t>(0x80551056U):
				msgId.SetIDHash(RCO_MSG_ERROR_CC_CANNOT_USE);
				break;
			case static_cast<int32_t>(0x8055102AU):
			case static_cast<int32_t>(0x80551041U):
				msgId.SetIDHash(RCO_MSG_ERROR_ADDRESS_INVALID);
				break;
			case static_cast<int32_t>(0x8055102BU):
				msgId.SetIDHash(RCO_MSG_ERROR_CC_INVALID);
				break;
			case static_cast<int32_t>(0x8055102CU):
				msgId.SetIDHash(RCO_MSG_ERROR_CC_EXPIRED);
				break;
			case static_cast<int32_t>(0x80551032U):
			case static_cast<int32_t>(0x80551058U):
				msgId.SetIDHash(RCO_MSG_ERROR_CANNOT_USE_PSN);
				break;
			case static_cast<int32_t>(0x80551042U):
			case static_cast<int32_t>(0x80551046U):
			case static_cast<int32_t>(0x80551047U):
			case static_cast<int32_t>(0x80551050U):
				msgId.SetIDHash(RCO_MSG_ERROR_CANNOT_USE_INFO);
				break;
			case static_cast<int32_t>(0x80551044U):
				msgId.SetIDHash(RCO_MSG_SIGNIN_ID_UNAVAILABLE);
				break;
			case static_cast<int32_t>(0x80551048U):
				msgId.SetIDHash(RCO_MSG_ONLINE_ID_ALREADY_USED);
				break;
			case static_cast<int32_t>(0x80551049U):
				msgId.SetIDHash(RCO_MSG_ONLINE_ID_UNAVAILABLE);
				break;
			case static_cast<int32_t>(0x8055104BU):
				msgId.SetIDHash(RCO_MSG_ERROR_MAX_ASSOCIATED);
				break;
			case static_cast<int32_t>(0x8055104CU):
				msgId.SetIDHash(RCO_MSG_ERROR_MAX_LINKED);
				break;
			case static_cast<int32_t>(0x8055104EU):
				msgId.SetIDHash(RCO_MSG_ERROR_RRN_KR);
				break;
			case static_cast<int32_t>(0x80551051U):
				msgId.SetIDHash(RCO_MSG_ERROR_SIGNIN_ID_NOT_FOUND);
				break;
			case static_cast<int32_t>(0x80551052U):
				msgId.SetIDHash(RCO_MSG_ERROR_COUNTRY_MISMATCH);
				break;
			case static_cast<int32_t>(0x8055105AU):
				msgId.SetIDHash(RCO_MSG_ERROR_CC_REJECTED);
				break;
			case static_cast<int32_t>(0x8055105EU):
				msgId.SetIDHash(RCO_MSG_ERROR_MASTER_ACTION_REQ);
				break;
			case static_cast<int32_t>(0x80551064U):
				msgId.SetIDHash(RCO_MSG_ERROR_MASTER_PW_CHANGED);
				break;
			case static_cast<int32_t>(0x8055107DU):
				msgId.SetIDHash(RCO_MSG_ERROR_SERVICE_UNAVAIL_COUNTRY);
				break;
			default:
				abort();
			}
		}
	} else if (errorCode > static_cast<int32_t>(0x80550F16U)) {
		if (errorCode == static_cast<int32_t>(0x80550F93U))
			msgId.SetIDHash(RCO_MSG_ERROR_INVALID_CHAR);
	} else if (errorCode > static_cast<int32_t>(0x80550F15U)) {
		msgId.SetIDHash(RCO_MSG_ERROR_SERVICE_MAINTENANCE);
	}

	const wchar_t *text = SignupGetString(msgId);
	outMessage->assign(text);
}

static void SignupErrorAddNoticeItem(Widget *parent, const IDParam &msgId,
				     bool addRightMargin, int32_t highlight, bool inDialog)
{
	IDParam tplId(inDialog ? RCO_TEMPLATE_ERROR_ITEMIZE_DIALOG : RCO_TEMPLATE_ERROR_ITEMIZE);
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(parent, tplId, tplParam) < 0)
		return;

	Text *msg = static_cast<Text *>(parent->FindChild(IDParam(RCO_ERROR_ITEMIZE_MSG), 0));
	Widget *mark = parent->FindChild(IDParam(RCO_ERROR_ITEMIZE_MARK), 0);
	msg->m_name.SetIDHash(0);
	mark->m_name.SetIDHash(0);

	const wchar_t *text = SignupGetString(msgId);
	msg->SetString(wstring(text));

	if (addRightMargin) {
		AdjustParam *adj = new AdjustParam();
		if (msg->m_adjust_param != NULL)
			*adj = *msg->m_adjust_param;
		else
			*adj = ScePafWidget_BE1CEA2E;
		adj->m_ref_count = 0;
		adj->m_right_margin = 10.0f;
		ScePafWidget_55D83675(msg, adj);
	}

	if (highlight != 0) {
		math::v4 color(229.0f / 255.0f, 229.0f / 255.0f, 79.0f / 255.0f, 1.0f);
		msg->SetColor(color, NULL, Widget::ANIM_COLOR | 1, 0, 0.0f, NULL, NULL);
		mark->SetColor(color, NULL, Widget::ANIM_COLOR | 1, 0, 0.0f, NULL, NULL);
	}
}

void SignupErrorAddOnlineIdNotices(Widget *parent, uint32_t flags, bool inDialog)
{
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_ONLINE_ID_NOTICE12), true, flags & 1, inDialog);
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_ONLINE_ID_NOTICE2), true, flags & 2, inDialog);
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_ONLINE_ID_NOTICE3), true, flags & 4, inDialog);
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_ONLINE_ID_NOTICE7), false, flags & 8, inDialog);
}

void SignupErrorAddPasswordNotices(Widget *parent, uint32_t flags, bool inDialog)
{
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_PW_NOTICE1), true, flags & 1, inDialog);
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_PW_NOTICE2), true, flags & 2, inDialog);
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_PW_NOTICE3), true, flags & 4, inDialog);
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_PW_NOTICE5), true, 0, inDialog);
	SignupErrorAddNoticeItem(parent, IDParam(RCO_MSG_PW_NOTICE6), false, flags & 0x60, inDialog);
}

void SignupErrorBuildContent(Widget *parent, SignupErrorInfo *info, bool inDialog)
{
	IDParam tplId(inDialog ? RCO_TEMPLATE_ERROR_DIALOG : RCO_TEMPLATE_ERROR);
	Plugin::TemplateOpenParam tplParam;
	if (SignupTemplateOpen(parent, tplId, tplParam) < 0)
		return;

	if (info->message.empty())
		SignupErrorLookupMessage(info->errorCode, &info->message);

	Text *msg = static_cast<Text *>(parent->FindChild(IDParam(RCO_ERROR_MSG), 0));
	msg->m_name.SetIDHash(0);
	msg->SetString(info->message);

	int32_t code = info->errorCode;
	if (code == static_cast<int32_t>(0x81000004U) || code == static_cast<int32_t>(0x81000008U)) {
		AdjustParam *adj = new AdjustParam();
		if (msg->m_adjust_param != NULL)
			*adj = *msg->m_adjust_param;
		else
			*adj = ScePafWidget_BE1CEA2E;
		adj->m_ref_count = 0;
		adj->m_right_margin = 13.0f;
		ScePafWidget_55D83675(msg, adj);

		if (code == static_cast<int32_t>(0x81000004U))
			SignupErrorAddPasswordNotices(parent, info->detailFlags, inDialog);
		else
			SignupErrorAddOnlineIdNotices(parent, info->detailFlags, inDialog);
	}
}

class SignupErrorDialog : public SignupDialogBase {
public:
	SignupErrorDialog();
	virtual ~SignupErrorDialog();

	void Open(SignupErrorInfo *info, Widget *parentScene);
	void OpenCustom(SignupErrorInfo *info);
	void OpenSystem(SignupErrorInfo *info);
	void OnOkPressed(EventListener *listener, int32_t type, Handler *self,
			 Event *e, void *userData);
	void OnSystemClosed(void *userData);

	ScrollListEdgeHelper m_edgeHelper;
};

class SignupErrorGuiHandler : public CommonGuiDialogHandler {
public:
	typedef void (SignupErrorDialog::*Method)(void *);

	SignupErrorGuiHandler(SignupErrorDialog *obj, Method method, void *userData)
		: m_obj(obj), m_method(method), m_userData(userData)
	{
	}

	virtual ~SignupErrorGuiHandler() {}

	virtual void operator()(SceInt32, SceInt32)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(m_userData);
	}

	SignupErrorDialog *m_obj;
	Method m_method;
	void *m_userData;
};

static SignupErrorDialog *s_errorDialog = NULL;
static Callback0 *s_errorCallback = NULL;

SignupErrorDialog::SignupErrorDialog()
{
}

SignupErrorDialog::~SignupErrorDialog()
{
}

static void CloseErrorDialog(bool invokeCallback)
{
	if (s_errorDialog == NULL)
		return;

	s_errorDialog->Close(invokeCallback);
	delete s_errorDialog;
	s_errorDialog = NULL;

	if (s_errorCallback != NULL) {
		Callback0 *cb = s_errorCallback;
		s_errorCallback = NULL;
		if (invokeCallback)
			cb->Invoke();
		delete cb;
	}
}

void SignupErrorDialog::OnOkPressed(EventListener *listener, int32_t type, Handler *self,
				    Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	SignupPlayCommonSE(0, 1.0f);
	CloseErrorDialog(true);
}

void SignupErrorDialog::OnSystemClosed(void *userData)
{
	(void)userData;
	m_commonDialogId = -1;
	CloseErrorDialog(true);
}

void SignupErrorDialog::OpenCustom(SignupErrorInfo *info)
{
	IDParam edgeStyle;
	math::v4 scrollPos;
	if (info->titleId.GetIDHash() != 0) {
		m_pageId.SetIDHash(RCO_PAGE_ERROR_WITH_TITLE);
		edgeStyle.SetIDHash(RCO_STYLE_ERROR_TITLE_EDGE);
		scrollPos = math::v4(-12.0f, -12.0f, 0.0f, 0.0f);
	} else {
		m_pageId.SetIDHash(RCO_PAGE_ERROR);
		edgeStyle.SetIDHash(RCO_STYLE_ERROR_EDGE);
		scrollPos = math::v4(-12.0f, 32.0f, 0.0f, 0.0f);
	}

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 3;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	if (m_scene == NULL)
		return;

	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);
	ScrollView *scrollView = static_cast<ScrollView *>(
		m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0));
	Widget *scrollBar = m_scene->FindChild(IDParam(RCO_SCROLLBAR), 0);
	scrollBar->SetParent(m_panel, NULL, 0);
	scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
	scrollBar->SetAlign(2, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
	scrollBar->SetPos(scrollPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	scrollView->SetScrollBarController(new NoopScrollBarController());
	m_edgeHelper.Attach(m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0), m_panel,
			    edgeStyle, math::v4(0.0f, 0.0f, 0.0f, 0.0f),
			    math::v4(0.0f, 0.0f, 0.0f, 0.0f));

	if (info->titleId.GetIDHash() != 0) {
		Widget *title = m_scene->FindChild(IDParam(RCO_TITLE), 0);
		SignupSetAutoShrinkText(title, SignupGetString(info->titleId), 0.0f);
	}

	Widget *scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
	SignupErrorBuildContent(scrollBase, info, true);

	Widget *okBtn = m_scene->FindChild(IDParam(RCO_OK_BUTTON), 0);
	okBtn->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupErrorDialog>(
			this, &SignupErrorDialog::OnOkPressed, NULL),
		false);

	SignupPlayCommonSE(5, 1.0f);
}

void SignupErrorDialog::OpenSystem(SignupErrorInfo *info)
{
	CommonGuiMessageDialogParam param(info->errorCode);
	param.resourcePlugin = (SignupPlugin::s_instance != NULL)
				       ? SignupPlugin::s_instance->m_plugin
				       : NULL;
	param.handler = new SignupErrorGuiHandler(this, &SignupErrorDialog::OnSystemClosed, NULL);
	*(math::v4 *)param.bgColor = s_errorDialogBgColor;
	*(math::v4 *)param.dimmerColor = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	int32_t id = SceCommonGuiDialog_20B141F1(&param);
	if (id >= 0)
		m_commonDialogId = id;
}

void SignupErrorDialog::Open(SignupErrorInfo *info, Widget *parentScene)
{
	m_parentScene = parentScene;

	int32_t code = info->errorCode;
	if (code > static_cast<int32_t>(0x81000000U)) {
		if (code <= static_cast<int32_t>(0x81000008U)) {
			switch (code) {
			case static_cast<int32_t>(0x81000002U):
				SignupEventSend(SIGNUP_EV_ERR_NOT_ELIGIBLE, string(""));
				break;
			case static_cast<int32_t>(0x81000003U):
				SignupEventSend(SIGNUP_EV_ERR_WRONG_EMAIL, string(""));
				break;
			case static_cast<int32_t>(0x81000004U):
				SignupEventSend(SIGNUP_EV_ERR_PW_RULE, string(""));
				break;
			case static_cast<int32_t>(0x81000005U):
				SignupEventSend(SIGNUP_EV_ERR_PW_MISMATCH, string(""));
				break;
			case static_cast<int32_t>(0x81000006U):
			case static_cast<int32_t>(0x81000007U):
				break;
			case static_cast<int32_t>(0x81000008U):
				SignupEventSend(SIGNUP_EV_ERR_ONLINE_ID_RULE, string(""));
				break;
			default:
				abort();
			}
		}
	} else if (code > static_cast<int32_t>(0x80551049U)) {
		if (code == static_cast<int32_t>(0x8055104EU))
			SignupEventSend(SIGNUP_EV_ERR_RRN_KR, string(""));
	} else if (code > static_cast<int32_t>(0x80551047U)) {
		SignupEventSend(SIGNUP_EV_ERR_ONLINE_ID_UNAVAIL, string(""));
	}

	if (info->message.empty())
		SignupErrorLookupMessage(info->errorCode, &info->message);

	if (!info->message.empty()) {
		OpenCustom(info);
	} else if (((static_cast<uint32_t>(info->errorCode) >> 16) & 0xfffU) == 0xDU) {
		int32_t mode = (sceRegMgrIsBlueScreen(static_cast<uint32_t>(info->errorCode)) == 1)
				       ? 4
				       : 5;
		SceShellUtil_BB54D049(mode, static_cast<uint32_t>(info->errorCode), 0);
	} else {
		OpenSystem(info);
	}

	PrepareAndShow(true);
}

void SignupErrorDialogInit()
{
	s_errorDialog = NULL;
	s_errorCallback = NULL;
}

void SignupErrorDialogTerm()
{
	CloseErrorDialog(false);
}

void SignupErrorDialogClose()
{
	CloseErrorDialog(false);
}

int32_t SignupErrorDialogShow(SignupErrorInfo *info, Widget *parentScene, Callback0 *callback)
{
	CloseErrorDialog(true);
	SignupCommonDialogDismiss(-2);

	SignupErrorDialog *dlg = new SignupErrorDialog();
	s_errorDialog = dlg;
	if (dlg == NULL) {
		delete callback;
		return SIGNUP_ERR_OUT_OF_MEM;
	}

	dlg->Open(info, parentScene);
	s_errorCallback = callback;
	return 0;
}
