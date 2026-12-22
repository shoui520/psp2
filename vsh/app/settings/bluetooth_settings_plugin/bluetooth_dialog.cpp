/*
 * Bluetooth settings dialog manager (bluetooth_settings_plugin)
 */
#define COMMON_GUI_INPUT_DIALOG_PARAM_CTOR
#include "bluetooth_settings_plugin.h"
#include <common/encoded_string.h>
#include <common/transition.h>
#include <system/system.h>
#include <widget/w_box.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <locale_format/locale_format.h>

#define RCO_TMPL_BT_DIALOG            0x3D16CD4Eu
#define RCO_BT_DIALOG                 0x3101ACC3u
#define RCO_BT_DIALOG_TITLE           0xBCDF7B19u
#define RCO_BT_DIALOG_BOX1            0xF3C09DB9u
#define RCO_TMPL_PASSKEY_TEXT_BOX     0xA421AC7Du
#define RCO_BT_DIALOG_TEXT_BOX        0xCCC294CEu
#define RCO_TMPL_PASSKEY_TEXT_LABEL   0xA3D41F80u
#define RCO_BT_DIALOG_TEXT_LABEL      0x73955E32u
#define RCO_MSG_PASSKEY_VARIABLE      0x39FABA98u
#define RCO_MSG_BT_DEVICE_NAME_VAR    0x17C963B8u
#define RCO_BT_DIALOG_BUTTON_CANCEL   0xE966CFE2u
#define RCO_BT_DIALOG_BUTTON_OK       0xEEA3CBE2u
#define RCO_SOUND_BUTTON_CANCEL       0xC17D7980u
#define RCO_SOUND_BUTTON_ENTER        0x20413274u

#define RCO_MSG_ERR_NO_PROFILE        0x6D350B5Eu
#define RCO_MSG_ERR_CONNECT_TIMEOUT   0x2643FD75u
#define RCO_MSG_ERR_WRONG_PASSKEY     0xEC65CF7Eu
#define RCO_MSG_ERR_CONNECT           0x165439C8u
#define RCO_MSG_ERR_DEVICE_OVER       0x240A5F0Au
#define RCO_MSG_ERR_MAX_CONNECT       0x2435EF48u
#define RCO_MSG_ERR_OCCURRED          0xC51AA4A4u

static BtLocalDialogCallbackData *s_local_dialog_cb = NULL;

class BtErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
	}
};

class BtMaxDeviceDialogHandler : public CommonGuiDialogHandler {
public:
	BtMaxDeviceDialogHandler(int32_t *id_ptr)
		: m_id_ptr(id_ptr)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		*m_id_ptr = -1;
	}

	int32_t *m_id_ptr;
};

class BtCallbackDialogHandler : public CommonGuiDialogHandler {
public:
	BtCallbackDialogHandler(BtCommonDialogCallback cb)
		: m_cb(cb)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		m_cb(button);
	}

	BtCommonDialogCallback m_cb;
};

BluetoothDialog::BluetoothDialog(paf::Plugin *plugin)
	: m_plugin(plugin), m_bg_plane(NULL), m_dialog_widget(NULL),
	  m_dialog_id(0), m_max_device_dialog_id(-1)
{
}

BluetoothDialog::~BluetoothDialog()
{
	if (m_plugin != NULL)
		m_plugin = NULL;
	if (m_dialog_widget != NULL)
		m_dialog_widget = NULL;
	if (m_bg_plane != NULL)
		m_bg_plane = NULL;
	m_dialog_id = 0;
	m_max_device_dialog_id = -1;
	if (s_local_dialog_cb != NULL) {
		delete s_local_dialog_cb;
		s_local_dialog_cb = NULL;
	}
}

int32_t BluetoothDialog::openLocalDialog(const paf::IDParam &title_id, const char *text,
					 int32_t button_mode, int32_t content_type,
					 BtDialogButtonCallback button_cb,
					 BtWidgetEventCallback text_cb,
					 BtWidgetEventCallback cancel_cb,
					 void *userdata)
{
	m_dialog_id = -1;

	paf::Plugin::PageOpenParam page_param;
	page_param.overwrite_draw_priority = 8;
	page_param.option = paf::Plugin::PageOption_Create;

	paf::ui::Scene *page = m_plugin->PageOpen(paf::IDParam("BtSettings_local_dialog"), page_param);
	if (page == NULL)
		return -1;

	ScePafWidget_A1193AAB(page, true, false);
	if (m_dialog_widget != NULL)
		m_dialog_widget = NULL;
	if (m_bg_plane != NULL)
		m_bg_plane = NULL;

	m_bg_plane = new paf::ui::Plane(page, NULL);
	paf::math::rect r(page->m_screen->vp);
	m_bg_plane->SetSize(paf::math::v4(r.width(), r.height(), 0.0f, 0.0f));
	m_bg_plane->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.3f));
	ScePafWidget_42C5A4D4(m_bg_plane, 0, 0);
	ScePafCommon_6CF3A3C8(0.0f, m_bg_plane, paf::common::transition::Type_FadeinSlow, false, false);

	paf::Plugin::TemplateOpenParam tmpl_param;
	int32_t ret = m_plugin->TemplateOpen(m_bg_plane, paf::IDParam(RCO_TMPL_BT_DIALOG), tmpl_param);
	if (ret != 0)
		return ret;

	paf::ui::Widget *dialog = page->FindChild(paf::IDParam(RCO_BT_DIALOG), 0);
	if (dialog == NULL)
		return -1;

	paf::ui::Text *title = BT_FIND_CHILD(dialog, paf::ui::Text, paf::IDParam(RCO_BT_DIALOG_TITLE));
	if (title == NULL)
		return -1;

	title->SetString(paf::wstring(m_plugin->GetString(title_id)));

	paf::ui::Box *box = BT_FIND_CHILD(dialog, paf::ui::Box, paf::IDParam(RCO_BT_DIALOG_BOX1));
	if (box == NULL)
		return -1;

	if (content_type == 1) {
		paf::Plugin::TemplateOpenParam box_tmpl;
		ret = m_plugin->TemplateOpen(box, paf::IDParam(RCO_TMPL_PASSKEY_TEXT_BOX), box_tmpl);
		if (ret != 0)
			return ret;

		paf::ui::TextBox *tb = BT_FIND_CHILD(box, paf::ui::TextBox, paf::IDParam(RCO_BT_DIALOG_TEXT_BOX));
		if (tb == NULL)
			return -1;

		paf::ui::TextBox::ImeParam ime_param;
		ime_param.type = 2;
		tb->SetMaxLength(16);
		tb->SetImeParam(ime_param);
		tb->SetEditAutoTransitionMode(true);
		tb->SetEditMode(true);
		tb->AddEventCallback(0x10000008, text_cb, userdata);
		tb->AddEventCallback(0x10000006, cancel_cb, NULL);
		tb->AddEventCallback(0x1000000B, text_cb, userdata);
	} else {
		paf::Plugin::TemplateOpenParam lbl_tmpl;
		ret = m_plugin->TemplateOpen(box, paf::IDParam(RCO_TMPL_PASSKEY_TEXT_LABEL), lbl_tmpl);
		if (ret != 0)
			return ret;

		paf::ui::Text *lbl = BT_FIND_CHILD(box, paf::ui::Text, paf::IDParam(RCO_BT_DIALOG_TEXT_LABEL));
		if (lbl == NULL)
			return -1;

		paf::wstring fmt(m_plugin->GetString(
			content_type == 2 ? paf::IDParam(RCO_MSG_PASSKEY_VARIABLE)
					  : paf::IDParam(RCO_MSG_BT_DEVICE_NAME_VAR)));

		paf::common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, text, paf::common::EncodedString::Encoding_Utf8);
		paf::wstring formatted = vshFormatMessage(fmt.c_str(), ScePafMisc_53948F03(&enc));
		ScePafMisc_B45A7521(&enc);

		lbl->SetString(formatted);
	}

	s_local_dialog_cb = new BtLocalDialogCallbackData();
	if (s_local_dialog_cb != NULL) {
		s_local_dialog_cb->callback = button_cb;
		s_local_dialog_cb->userdata = userdata;
	}

	paf::ui::Button *cancel_btn = BT_FIND_CHILD(dialog, paf::ui::Button,
		paf::IDParam(RCO_BT_DIALOG_BUTTON_CANCEL));
	if (cancel_btn == NULL)
		return -1;

	cancel_btn->AddEventCallback(0x10000008, onLocalDialogButton, (void *)1);
	{
		paf::ui::WidgetSoundParam::Sound *sounds = NULL;
		uint32_t sound_num = 0;
		if (ScePafToplevel_DA3D4AF0(m_plugin, paf::IDParam(RCO_SOUND_BUTTON_CANCEL), &sounds, &sound_num) == 0) {
			cancel_btn->m_sounds = sounds;
			cancel_btn->m_sound_num = sound_num;
		}
	}

	paf::ui::Button *ok_btn = BT_FIND_CHILD(dialog, paf::ui::Button,
		paf::IDParam(RCO_BT_DIALOG_BUTTON_OK));
	if (ok_btn == NULL)
		return -1;

	if (button_mode == 0) {
		ok_btn->AddEventCallback(0x10000008, onLocalDialogButton, (void *)0);
		paf::ui::WidgetSoundParam::Sound *sounds = NULL;
		uint32_t sound_num = 0;
		if (ScePafToplevel_DA3D4AF0(m_plugin, paf::IDParam(RCO_SOUND_BUTTON_ENTER), &sounds, &sound_num) == 0) {
			ok_btn->m_sounds = sounds;
			ok_btn->m_sound_num = sound_num;
		}
	}

	if (button_mode == 2) {
		ok_btn->DestroyWidget();
	}
	if (button_mode == 3) {
		ok_btn->DestroyWidget();
		cancel_btn->DestroyWidget();
	}

	ScePafWidget_42C5A4D4(dialog, 0, 0);
	m_dialog_widget = dialog;
	ScePafCommon_6CF3A3C8(0.0f, dialog, paf::common::transition::Type_Popup1, false, false);
	return m_dialog_id;
}

int32_t BluetoothDialog::openMessageDialog(const paf::IDParam &msg_id, int32_t layout_type,
					   BtCommonDialogCallback cb, void *userdata)
{
	(void)userdata;
	m_dialog_id = 0;

	CommonGuiLayoutDialogParam param;
	paf::wstring msg(L"", 0);
	msg = m_plugin->GetString(msg_id);

	CommonGuiDialogLayout layout;
	switch (layout_type) {
	case 0:
		layout = SceCommonGuiDialog_92752DE2;
		break;
	case 1:
		layout = SceCommonGuiDialog_AF75CA6D;
		break;
	case 2:
		layout = SceCommonGuiDialog_F8B2D7E1;
		break;
	case 3:
		layout = SceCommonGuiDialog_2A68B4A4;
		break;
	default:
		break;
	}

	param.wait = false;
	param.layout = layout;
	param.handler = new BtCallbackDialogHandler(cb);
	param.text = msg;
	param.priority = 10;

	m_dialog_id = SceCommonGuiDialog_CCFCD9A6(&param);
	return m_dialog_id;
}

int32_t BluetoothDialog::openInputDialog(const paf::IDParam &msg_id,
					 BtCommonDialogCallback cb, void *userdata)
{
	(void)userdata;
	m_dialog_id = 0;

	CommonGuiInputDialogParam param;
	paf::wstring msg(L"", 0);
	msg = m_plugin->GetString(msg_id);

	param.wait = false;
	param.text = msg;
	param.outId = &m_dialog_id;
	param.handler = new BtCallbackDialogHandler(cb);
	param.maxLength = 16;
	param.imeType = 1;

	int32_t id = SceCommonGuiDialog_7C019CF0(&param);
	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(id, 22);
	if (w != NULL && w->IsInherit(paf::ui::TextBox::TypeName())) {
		static_cast<paf::ui::TextBox *>(w)->SetPasswordMode(false);
	}
	return id;
}

int32_t BluetoothDialog::closeInputDialog()
{
	SceCommonGuiDialog_11D35CB5(m_dialog_id);
	m_dialog_id = 0;
	return 0;
}

int32_t BluetoothDialog::openErrorDialog(int32_t error_kind, int32_t error_code)
{
	CommonGuiMessageDialogParam param;

	switch (error_kind) {
	case 0:
		param.messageId = RCO_MSG_ERR_NO_PROFILE;
		break;
	case 1:
		param.messageId = RCO_MSG_ERR_CONNECT_TIMEOUT;
		break;
	case 2:
		param.messageId = RCO_MSG_ERR_WRONG_PASSKEY;
		break;
	case 3:
		param.messageId = RCO_MSG_ERR_CONNECT;
		break;
	case 4:
		param.title.format = m_plugin->GetString(paf::IDParam(RCO_MSG_ERR_DEVICE_OVER));
		param.title.args.push_back(paf::wstring(L"32"));
		break;
	case 5:
		param.title.format = m_plugin->GetString(paf::IDParam(RCO_MSG_ERR_MAX_CONNECT));
		if (paf::system::Model::GetType() == 0)
			param.title.args.push_back(paf::wstring(L"7"));
		else
			param.title.args.push_back(paf::wstring(L"4"));
		break;
	default:
		if (error_code == 0) {
			paf::wstring text(m_plugin->GetString(paf::IDParam(RCO_MSG_ERR_OCCURRED)));
			paf::wstring heading;
			m_dialog_id = SceCommonGuiDialog_FA31832E(
				m_plugin, heading, text, &SceCommonGuiDialog_AF75CA6D,
				new BtErrorDialogHandler());
			return m_dialog_id;
		}
		param.type = error_code;
		param.buttonCount = 1;
		param.defaultButton = 1;
		break;
	}

	m_dialog_id = SceCommonGuiDialog_A6422883(m_plugin, &param, new BtErrorDialogHandler(), NULL);
	return m_dialog_id;
}

int32_t BluetoothDialog::openMaxDeviceDialog(int32_t unused)
{
	(void)unused;
	CommonGuiMessageDialogParam param;
	param.title.format = m_plugin->GetString(paf::IDParam(RCO_MSG_ERR_MAX_CONNECT));
	param.title.args.push_back(paf::wstring(L"4"));

	if (m_max_device_dialog_id < 0) {
		m_max_device_dialog_id = SceCommonGuiDialog_A6422883(
			m_plugin, &param,
			new BtMaxDeviceDialogHandler(&m_max_device_dialog_id), NULL);
	}
	return m_max_device_dialog_id;
}

void BluetoothDialog::closeDialog()
{
	if (m_dialog_id >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialog_id);
	} else {
		paf::ui::Widget *parent = m_dialog_widget->m_parent;
		float dur = ScePafCommon_B48C9BDC(0.0f, m_dialog_widget,
						  paf::common::transition::Type_Popup1, false, false);
		ScePafCommon_B48C9BDC(dur - 100.0f, m_bg_plane,
				      paf::common::transition::Type_FadeinSlow, false, false);
		ScePafWidget_5A9793B0(parent, dur + 50.0f);

		paf::Plugin::PageCloseParam close_param;
		m_plugin->PageClose(paf::IDParam("BtSettings_local_dialog"), close_param);

		if (s_local_dialog_cb != NULL) {
			delete s_local_dialog_cb;
			s_local_dialog_cb = NULL;
		}
	}
	m_dialog_id = 0;
}

void BluetoothDialog::onLocalDialogButton(int32_t event_id, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userdata)
{
	(void)event_id;
	(void)handler;
	(void)event;
	if (s_local_dialog_cb != NULL) {
		s_local_dialog_cb->callback((int32_t)(intptr_t)userdata, s_local_dialog_cb->userdata);
	}
}
