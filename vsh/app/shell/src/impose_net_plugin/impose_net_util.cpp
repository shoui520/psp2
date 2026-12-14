/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * Utility helpers: plugin singleton, input/key validation, CommonGuiDialog
 * wrappers, password input page, and input ownership lock.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <net.h>
#include <std/string.h>
#include <std/string.h>
#include <std/string>
#include <common/encoded_string.h>
#include <graphics/surface/surface.h>
#include <inputdevice/inputdevice.h>
#include <math/using_vectormath/v4.h>
#include <math/rect.h>
#include <plugin.h>
#include <system/system.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_check_box.h>
#include <widget/w_dialog.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "impose_net_plugin.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::math;
using namespace paf::ui;

static Plugin *s_plugin = NULL;
static bool s_inputLocked = false;
static SceKernelSysClock s_inputLockTime;

template <typename T>
static inline T *FindTypedChild(Widget *parent, uint32_t hash)
{
	if (parent->FindChild(IDParam(hash), 0) != NULL &&
	    parent->FindChild(IDParam(hash), 0)->IsInherit(T::TypeName()))
		return static_cast<T *>(parent->FindChild(IDParam(hash), 0));
	return NULL;
}

void ImposeNetUtilSetPlugin(Plugin *plugin)
{
	s_plugin = plugin;
}

void ImposeNetUtilClearPlugin(void)
{
	s_plugin = NULL;
}

Plugin *ImposeNetUtilGetPlugin(void)
{
	return s_plugin;
}

const wchar_t *ImposeNetUtilGetString(const IDParam &id)
{
	return s_plugin->GetString(id);
}

bool ImposeNetUtilValidateString(const wstring &str, int32_t mode)
{
	size_t len = str.size();

	if (len == 0)
		return false;

	switch (mode) {
	case 1:
		for (size_t i = 0; i < len; ++i) {
			if ((sceClibLookCtypeTable((uint16_t)str[i]) & 0x17U) == 0)
				return false;
		}
		return true;

	case 2: {
		char buf[len + 1];

		sce_paf_memset(buf, 0, len + 1);
		EncodedString enc;

		ScePafMisc_7709D1B2(&enc, str, EncodedString::Encoding_Utf16);
		sce_paf_strncpy(buf, ScePafMisc_A7C6AF5C(&enc), len);
		ScePafMisc_B45A7521(&enc);

		SceNetInAddr addr;

		return sceNetInetPton(SCE_NET_AF_INET, buf, &addr) > 0;
	}

	case 3:
		for (size_t i = 0; i < len; ++i) {
			if ((sceClibLookCtypeTable((uint16_t)str[i]) & 0x04U) == 0)
				return false;
		}
		return true;

	case 4:
		for (size_t i = 0; i < len; ++i) {
			if ((sceClibLookCtypeTable((uint16_t)str[i]) & 0x44U) == 0)
				return false;
		}
		return true;

	case 5:
		for (size_t i = 0; i < len; ++i) {
			uint16_t ch = (uint16_t)str[i];

			if (ch >= 0xD800U && ch <= 0xDFFFU)
				return false;
		}
		return true;

	default:
		return false;
	}
}

int32_t ImposeNetUtilValidateWepKey(const wstring &key)
{
	wstring copy1 = key;

	if (ImposeNetUtilValidateString(copy1, 1)) {
		size_t len = key.size();

		if (len == 5 || len == 13)
			return 1;
	}

	wstring copy2 = key;

	if (ImposeNetUtilValidateString(copy2, 4)) {
		size_t len = key.size();

		if (len == 10 || len == 26)
			return 1;
	}
	return 0;
}

int32_t ImposeNetUtilValidateWpaKey(const wstring &key)
{
	wstring copy1 = key;

	if (ImposeNetUtilValidateString(copy1, 1)) {
		size_t len = key.size();

		if (len >= 8 && len <= 64)
			return 1;
	}

	wstring copy2 = key;

	if (ImposeNetUtilValidateString(copy2, 4)) {
		if (key.size() == 64)
			return 1;
	}
	return 0;
}

int32_t ImposeNetUtilOpenTemplate(Widget *parent, const IDParam &tmplId)
{
	Plugin::TemplateOpenParam opt;

	return s_plugin->TemplateOpen(parent, tmplId, opt);
}

int32_t ImposeNetUtilShowLayoutDialog(const wstring &text,
				      const CommonGuiDialogLayout *layout,
				      CommonGuiDialogHandler *handler)
{
	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = s_plugin;
	param.text = text;
	param.layout = *layout;
	param.priority = 35;
	param.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&param);
}

void ImposeNetUtilReleaseDialog(int32_t dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

int32_t ImposeNetUtilShowErrorParamDialog(const CommonGuiMessageDialogParam *param,
					  CommonGuiDialogHandler *handler,
					  CommonGuiMessageDialogOpenHandler *openHandler)
{
	return SceCommonGuiDialog_A6422883(s_plugin, param, handler, openHandler);
}

int32_t ImposeNetUtilShowConfirmDialog(const IDParam &msgId,
				       CommonGuiDialogHandler *handler)
{
	const wchar_t *str = s_plugin->GetString(msgId);
	wstring text(str);

	return ImposeNetUtilShowLayoutDialog(text, &SceCommonGuiDialog_6CD802FC, handler);
}

IDParam ImposeNetUtilResolveNetErrorId(int32_t errorCode, bool *outFound)
{
	IDParam id;

	*outFound = true;
	switch (errorCode) {
	case IMPOSE_NET_ERR_NET_80411412:
		id.m_idhash = IMPOSE_NET_MSG_ERR_80411412;
		break;
	case IMPOSE_NET_ERR_WLAN_80411601:
		id.m_idhash = IMPOSE_NET_MSG_ERR_80411601;
		break;
	case IMPOSE_NET_ERR_WLAN_80411602:
	case IMPOSE_NET_ERR_WLAN_80411603:
		id.m_idhash = IMPOSE_NET_MSG_ERR_80411602_03;
		break;
	case IMPOSE_NET_ERR_WLAN_80411604:
	case IMPOSE_NET_ERR_WLAN_80411605:
		id.m_idhash = IMPOSE_NET_MSG_ERR_80411604_05;
		break;
	case IMPOSE_NET_ERR_WLAN_80411607:
		id.m_idhash = IMPOSE_NET_MSG_ERR_80411607;
		break;
	default:
		*outFound = false;
		break;
	}

	/* Matches Sony's pointer-vs-deref check in 3.650.011 */
	if (outFound == NULL) {
		uint32_t group = (uint32_t)errorCode >> 8;

		if (group == 0x804114U) {
			*outFound = true;
			id.m_idhash = IMPOSE_NET_MSG_ERR_804114XX;
		}
		if (group == 0x804115U) {
			*outFound = true;
			id.m_idhash = IMPOSE_NET_MSG_ERR_804115XX;
		}
	}
	return id;
}

int32_t ImposeNetUtilShowErrorDialog(const IDParam &msgId, int32_t errorCode,
				     CommonGuiDialogHandler *handler,
				     CommonGuiMessageDialogOpenHandler *openHandler)
{
	CommonGuiMessageDialogParam param;

	param.type = errorCode;
	param.priority = 35;
	if (msgId.m_idhash == IMPOSE_NET_MSG_ERR_AUTO_RESOLVE) {
		IDParam resolved;
		bool found = false;

		resolved = ImposeNetUtilResolveNetErrorId(errorCode, &found);
		if (found)
			param.messageId = resolved.m_idhash;
	} else {
		param.messageId = msgId.m_idhash;
	}
	if (errorCode == 0)
		param.defaultButton = 0;

	return SceCommonGuiDialog_A6422883(s_plugin, &param, handler, openHandler);
}

int32_t ImposeNetUtilSetDialogOpenCallback(int32_t dialogId,
					   CommonGuiDialogOpenFunction func, void *arg)
{
	return SceCommonGuiDialog_B1BA8D9E(dialogId, func, arg);
}

Scene *ImposeNetUtilOpenKeyInputPage(
	const IDParam &titleId, const IDParam &secId,
	const char *ssid, const wstring *initialKey,
	int32_t imeType, uint32_t maxLen, bool passwordMode,
	HandlerCB onEditBegin, HandlerCB onEditEnd,
	HandlerCB onEnter, HandlerCB onTextChanged,
	HandlerCB onOk, HandlerCB onCancel,
	HandlerCB onShowKeyToggle, void *userdata)
{
	Plugin::PageOpenParam pageParam;

	pageParam.overwrite_draw_priority = 35;
	pageParam.option = Plugin::PageOption_Create;
	Scene *scene = s_plugin->PageOpen(IDParam(string("dialog_base")), pageParam);

	if (scene == NULL)
		return NULL;

	Plane *dimPlane = new Plane(scene, NULL);

	if (dimPlane == NULL)
		return NULL;

	rect vp(scene->m_screen->vp);
	v4 dimSize(vp.width() * 1.5f, vp.height() * 1.5f, 0.0f, 0.0f);

	dimPlane->SetSize(dimSize, NULL, 65540, 0, 0.0f, NULL, NULL);
	v4 dimColor(0.0f, 0.0f, 0.0f, 0.85f);

	dimPlane->SetColor(dimColor, NULL, 65537, 0, 0.0f, NULL, NULL);

	Plugin::TemplateOpenParam baseTemplateParam;

	if (s_plugin->TemplateOpen(dimPlane, IDParam(IMPOSE_NET_ID_KEY_DLG_BASE_TMPL),
				   baseTemplateParam) != 0)
		return NULL;

	Widget *dlgWidget = scene->FindChild(IDParam(IMPOSE_NET_ID_KEY_DLG_WIDGET), 0);

	if (dlgWidget == NULL)
		return NULL;

	Plugin::TemplateOpenParam contentTemplateParam;

	if (s_plugin->TemplateOpen(dlgWidget, IDParam(IMPOSE_NET_ID_KEY_DLG_CONTENT_TMPL),
				   contentTemplateParam) != 0)
		return NULL;

	if (!dlgWidget->IsInherit(Dialog::TypeName()))
		return NULL;

	ScePafWidget_42C5A4D4(dlgWidget, 0, 0);

	TextBox *titleText = FindTypedChild<TextBox>(scene, IMPOSE_NET_ID_KEY_TITLE_TEXT);

	if (titleText == NULL)
		return NULL;

	titleText->SetString(wstring(s_plugin->GetString(titleId)));

	TextBox *ssidText = FindTypedChild<TextBox>(scene, IMPOSE_NET_ID_KEY_SSID_TEXT);

	if (ssidText == NULL)
		return NULL;

	if (ssid != NULL) {
		wstring label(s_plugin->GetString(IDParam(IMPOSE_NET_MSG_KEY_SSID_PREFIX)));
		EncodedString ssidEnc;

		ScePafMisc_C11CB5E4(&ssidEnc, ssid, EncodedString::Encoding_Utf8);
		label.append(ScePafMisc_53948F03(&ssidEnc));
		ScePafMisc_B45A7521(&ssidEnc);
		ssidText->SetString(label);
	}

	TextBox *secText = FindTypedChild<TextBox>(scene, IMPOSE_NET_ID_KEY_SECURITY_TEXT);

	if (secText == NULL)
		return NULL;

	wstring secLabel(s_plugin->GetString(IDParam(IMPOSE_NET_MSG_KEY_SEC_PREFIX)));
	wstring secVal(s_plugin->GetString(secId));
	EncodedString secEnc;

	ScePafMisc_DCBA2BD4(&secEnc, secVal.c_str(), EncodedString::Encoding_Utf16);
	secLabel.append(ScePafMisc_53948F03(&secEnc));
	ScePafMisc_B45A7521(&secEnc);
	secText->SetString(secLabel);

	TextBox *keyBox = FindTypedChild<TextBox>(scene, IMPOSE_NET_ID_KEY_TEXT_BOX);

	if (keyBox == NULL)
		return NULL;

	keyBox->SetTexture(s_plugin->GetTexture(IDParam(IMPOSE_NET_ID_KEY_TEXT_BOX_TEX)));

	TextBox::ImeParam imeParam;

	imeParam.type = imeType;
	if (initialKey != NULL) {
		EncodedString initEnc;

		ScePafMisc_DCBA2BD4(&initEnc, initialKey->c_str(), EncodedString::Encoding_Utf16);
		keyBox->SetString(wstring(ScePafMisc_53948F03(&initEnc)));
		ScePafMisc_B45A7521(&initEnc);
	}
	keyBox->SetMaxLength(maxLen);
	keyBox->SetPasswordMode(passwordMode);
	keyBox->SetImeParam(imeParam);
	keyBox->SetEditMode(true);
	keyBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_BEGIN,
				 new EventCBListener(onEditBegin, userdata), false);
	keyBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
				 new EventCBListener(onEditEnd, userdata), false);
	keyBox->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
				 new EventCBListener(onEnter, userdata), false);
	keyBox->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
				 new EventCBListener(onTextChanged, userdata), false);
	keyBox->BeginEdit();

	CheckBox *showCheck = FindTypedChild<CheckBox>(scene, IMPOSE_NET_ID_KEY_SHOW_CHECKBOX);

	if (showCheck == NULL)
		return NULL;

	showCheck->SetCheck(false, 0.0f, false);
	showCheck->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				    new EventCBListener(onShowKeyToggle, userdata), false);

	Button *cancelBtn = FindTypedChild<Button>(scene, IMPOSE_NET_ID_KEY_CANCEL_BTN);

	if (cancelBtn == NULL)
		return NULL;

	cancelBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				    new EventCBListener(onCancel, userdata), false);

	Button *okBtn = FindTypedChild<Button>(scene, IMPOSE_NET_ID_KEY_OK_BTN);

	if (okBtn == NULL)
		return NULL;

	okBtn->AddEventListener(ButtonBase::CB_BTN_DECIDE,
				new EventCBListener(onOk, userdata), false);
	okBtn->Disable(false);
	return scene;
}

void ImposeNetUtilCloseKeyInputPage(void)
{
	Plugin::PageCloseParam param;

	s_plugin->PageClose(IDParam(string("dialog_base")), param);
}

int32_t ImposeNetUtilShowEthWaitDialog(const IDParam &msgId, CommonGuiDialogHandler *handler)
{
	wstring text(s_plugin->GetString(msgId));
	wstring emptyHeading;
	int32_t dlgId = SceCommonGuiDialog_FA31832E(s_plugin, emptyHeading, text,
						    &SceCommonGuiDialog_EF7F04DD, handler);

	if (dlgId >= 0) {
		Widget *contents = SceCommonGuiDialog_8947FC23(dlgId, 10);

		if (contents != NULL) {
			Plugin::TemplateOpenParam opt;

			s_plugin->TemplateOpen(contents, IDParam(IMPOSE_NET_ID_ETH_WAIT_TMPL), opt);
		}
	}
	return dlgId;
}

uint32_t ImposeNetUtilGetProcessTimeSec(void)
{
	return (uint32_t)(sceKernelGetProcessTimeWide() / 1000000ULL);
}

bool ImposeNetUtilIsUsingMobileData(void)
{
	bool result = false;
	int32_t state = 0;
	int32_t wifiEnabled = 0;

	if (ImposeNetSysGetWifiEnabled(&wifiEnabled) == 0 && wifiEnabled == 0 &&
	    ImposeNetTelGetGeneralLogicState(&state) == 0 && state == 3) {
		int32_t wwanEnabled = 0;

		if (ImposeNetTelGetEnableWwan(&wwanEnabled) == 0)
			result = (wwanEnabled != 0);
	}
	return result;
}

int32_t ImposeNetUtilCheckKeyValid(const wstring &key, int32_t security)
{
	if (key.size() == 0)
		return -1;

	if (security == 2) {
		wstring copy = key;

		return ImposeNetUtilValidateWpaKey(copy) != 0 ? 1 : 0;
	}

	wstring copy = key;

	return ImposeNetUtilValidateWepKey(copy) != 0 ? 1 : 0;
}

int32_t ImposeNetUtilReadAndCheckKey(wstring *outKey, int32_t security)
{
	Scene *scene = s_plugin->PageRoot(IDParam(string("dialog_base")));

	if (scene == NULL)
		return 0;

	TextBox *keyBox = FindTypedChild<TextBox>(scene, IMPOSE_NET_ID_KEY_TEXT_BOX);

	if (keyBox == NULL)
		return 0;

	keyBox->GetString(*outKey);
	wstring copy = *outKey;

	return ImposeNetUtilCheckKeyValid(copy, security);
}

int32_t ImposeNetUtilSetKeyOkEnabled(bool enabled)
{
	Scene *scene = s_plugin->PageRoot(IDParam(string("dialog_base")));

	if (scene == NULL)
		return -1;

	Button *okBtn = FindTypedChild<Button>(scene, IMPOSE_NET_ID_KEY_OK_BTN);

	if (okBtn == NULL)
		return -1;

	if (enabled)
		okBtn->Enable(false);
	else
		okBtn->Disable(false);
	return 0;
}

int32_t ImposeNetUtilShiftDialogForIme(Widget *textBox, bool imeOpen)
{
	Scene *scene = textBox->m_scene;

	if (scene == NULL)
		return IMPOSE_NET_ERR_PAF_NOT_FOUND;

	Widget *dlgWidget = scene->FindChild(IDParam(IMPOSE_NET_ID_KEY_DLG_WIDGET), 0);

	if (dlgWidget == NULL || !dlgWidget->IsInherit(Dialog::TypeName()))
		return IMPOSE_NET_ERR_PAF_NOT_FOUND;

	v4 pos(0.0f, imeOpen ? 80.0f : 0.0f, 0.0f, 0.0f);
	Timer *timer = new Timer(0.0f, 0, -1, 0);

	dlgWidget->SetPos(pos, timer, 0x10000, 0, 0.0f, NULL, NULL);
	return 0;
}

void ImposeNetUtilAcquireInputOwnership(void)
{
	if (!s_inputLocked) {
		sceKernelGetProcessTime(&s_inputLockTime);
		inputdevice::GetOwnership(111);
		s_inputLocked = true;
	}
}

void ImposeNetUtilReleaseInputOwnership(void)
{
	if (s_inputLocked) {
		inputdevice::ReleaseOwnership(111);
		s_inputLocked = false;
	}
}

bool ImposeNetUtilSupportsWired(void)
{
	return ScePafMisc_B7CFFF5C() != 0;
}
