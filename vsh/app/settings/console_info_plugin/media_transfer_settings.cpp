/*
 * SceSettings console_info_plugin Media Transfer Passcode Settings
 * (0x8102b928..0x8102c8ec CEX):
 * PS TV media forwarding allow toggle, 4-digit passcode display,
 * 4-box passcode entry dialog, and passcode deletion confirmation.
 */
#define COMMON_GUI_INPUT_DIALOG_PARAM_CTOR
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <plugin.h>
#include <system/system.h>
#include <widget/core/widget.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <ui_manager/ui_manager.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "console_info_plugin.h"

using namespace paf;

namespace {

static ui::Widget *s_passcodeBoxes[4];
static SceInt32 s_passcodeDialogId;

/* 0x8102c5cc */
static void onDeletePasscodeResult(int dialogId, int result, void *userData)
{
	(void)userData;
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (result == 2) {
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->setString("/CONFIG/NP2/TELEPORT/passcode_server", "");
		UIManager::reloadElement("id_media_transfer_set_passcode", true);
		UIManager::reloadElement("id_media_transfer_delete_passcode", true);
	}
}

/* 0x8102c610 */
static void onClosePasscodeDialog(SceInt32 eventId, ui::Handler *handler,
				  ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	SceCommonGuiDialog_11D35CB5(s_passcodeDialogId);
}

/* 0x8102c624 */
static void onPasscodeTextChanged(SceInt32 eventId, ui::Handler *handler,
				  ui::Event *event, void *userData)
{
	(void)event;
	(void)userData;
	if (eventId != 0x1000000C)
		return;

	handler->SetTimerListener(0x01000000, 15000.0f,
				  new ui::EventCBListener(onClosePasscodeDialog, NULL));

	ui::Widget *textBox = (ui::Widget *)handler;
	wstring text;
	textBox->GetString(text);

	for (unsigned int i = 0; i < 4; ++i) {
		wchar_t chBuf[2];
		if (text.size() > i) {
			chBuf[0] = text[i];
			chBuf[1] = L'\0';
		} else {
			chBuf[0] = L'\0';
		}
		wstring digit(chBuf);
		s_passcodeBoxes[i]->SetString(digit);
	}

	if (text.size() == 4) {
		common::EncodedString enc;
		ScePafMisc_7709D1B2(&enc, text, 2);
		string utf8 = ScePafMisc_F20BB6B1(&enc);
		ScePafMisc_B45A7521(&enc);

		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->setString("/CONFIG/NP2/TELEPORT/passcode_server", utf8.c_str());
		UIManager::reloadElement("id_media_transfer_set_passcode", true);
		UIManager::reloadElement("id_media_transfer_delete_passcode", true);
		SceCommonGuiDialog_11D35CB5(s_passcodeDialogId);
	}
}

/* 0x8102c7c0 */
static void onPasscodePromptTextLayout(SceInt32 eventId, ui::Handler *handler,
				       ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	if (handler == NULL)
		return;

	ui::Widget *w = (ui::Widget *)handler;
	if (!w->IsInherit(ui::Text::TypeName()))
		return;

	ui::Text *text = (ui::Text *)w;
	SceUInt32 lineCount = 0;
	if (text->GetLineCount(lineCount) == 0 && lineCount == 3) {
		float linePitch = 0.0f;
		text->GetLayoutAttribute((graph::TextLayoutAttribute)5, linePitch);
		ui::Widget *boxGroup = w->m_parent->FindChild(IDParam("", 0x2206C9B4u), 0);
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = boxGroup->GetPos(0, NULL, zero);
		math::v4 newPos(pos.extract_x(), pos.extract_y() - linePitch,
				pos.extract_z(), pos.extract_w());
		boxGroup->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

} /* anonymous namespace */

/* 0x8102b928 */
int mediaTransferCheckVisible(const char *elementId, bool *visible)
{
	if (system::Model::GetType() == 0 &&
	    sce_paf_strcmp(elementId, "id_media_transfer") == 0) {
		*visible = false;
		return 1;
	}

	if (sce_paf_strcmp(elementId, "id_media_transfer_delete_passcode") == 0) {
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		int allow = 0;
		accessor->getInt("/CONFIG/NP2/TELEPORT/enable_media_transfer", &allow);
		if (allow == 0) {
			*visible = false;
			return 1;
		}

		char passcode[32];
		accessor->getString("/CONFIG/NP2/TELEPORT/passcode_server", passcode, 32, 1);
		char *endPtr = NULL;
		if (passcode[4] != '\0' || passcode[0] == '\0' ||
		    sce_paf_strtol(passcode, &endPtr, 10) < 0 || *endPtr != '\0') {
			*visible = false;
			return 1;
		}
	}
	return 0;
}

/* 0x8102b9ee */
SceInt32 mediaTransferPostCreate(const char *elementId, ui::Widget *widget)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");
	if (plugin == NULL)
		return (SceInt32)0x801008A1u;

	if (sce_paf_strcmp(elementId, "id_media_transfer_allow") == 0 &&
	    plugin->m_locale == 7) {
		ui::Widget *title = widget->FindChild(IDParam("", 0x2FBCDEAEu), 0);
		math::v4 sz = *title->GetSize(0);
		math::v4 newSz(sz.extract_x() + 70.0f, sz.extract_y(),
			       sz.extract_z(), sz.extract_w());
		title->SetSize(newSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}

	if (sce_paf_strcmp(elementId, "id_media_transfer_set_passcode") == 0) {
		ui::Widget *tri = widget->FindChild(IDParam("", 0xDD31503Bu), 0);
		if (tri != NULL)
			delete tri;

		ui::Widget *valWidget = widget->FindChild(IDParam("", 0x4C5DFE96u), 0);
		valWidget->SetAdjust(2, valWidget->m_adjust_y, valWidget->m_adjust_z);

		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		char passcode[32];
		accessor->getString("/CONFIG/NP2/TELEPORT/passcode_server", passcode, 32, 1);
		char *endPtr = NULL;
		long code = -1;
		if (passcode[4] == '\0' && passcode[0] != '\0')
			code = sce_paf_strtol(passcode, &endPtr, 10);

		if (passcode[4] != '\0' || passcode[0] == '\0' ||
		    (endPtr != NULL && *endPtr != '\0') || code < 0) {
			wstring notSet(plugin->GetString(IDParam("", 0x033882EEu)));
			valWidget->SetString(notSet);
		} else {
			wchar_t buf[5];
			sce_paf_swprintf(buf, 5, L"%04d", (int)code);
			wstring formatted(buf);
			valWidget->SetString(formatted);
		}
	} else if (sce_paf_strcmp(elementId, "id_media_transfer_delete_passcode") == 0) {
		ui::Widget *tri = widget->FindChild(IDParam("", 0xDD31503Bu), 0);
		if (tri != NULL)
			delete tri;
	}

	return 0;
}

/* 0x8102bdbc */
SceInt32 mediaTransferOnPress(const char *elementId)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");
	if (plugin == NULL)
		return (SceInt32)0x801008A1u;

	if (sce_paf_strcmp(elementId, "id_media_transfer_set_passcode") == 0) {
		s_passcodeBoxes[0] = NULL;
		s_passcodeBoxes[1] = NULL;
		s_passcodeBoxes[2] = NULL;
		s_passcodeBoxes[3] = NULL;
		s_passcodeDialogId = 0;

		CommonGuiInputDialogParam param;
		param.text = plugin->GetString(IDParam("", 0xB51D6C4Fu));
		param.maxLength = 4;
		param.imeType = 2;

		s_passcodeDialogId = SceCommonGuiDialog_7C019CF0(&param);
		ui::Widget *promptText = SceCommonGuiDialog_8947FC23(s_passcodeDialogId, 1);
		ui::Plane *holder = new ui::Plane(promptText->m_parent, NULL);
		holder->SetAdjust(promptText->m_adjust_z, 1, promptText->m_adjust_z);
		holder->SetSize(*promptText->GetSize(0), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
		holder->SetColor(zeroColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		holder->SetParent(holder->m_parent, NULL, 5);
		promptText->SetParent(holder, NULL, 0);
		promptText->SetAdjust(promptText->m_adjust_x, 2, promptText->m_adjust_z);
		promptText->SetAnchor(promptText->m_anchor_x, 2, promptText->m_anchor_z, NULL);
		promptText->SetAlign(promptText->m_align_x, 2, promptText->m_align_z, NULL);
		promptText->AddEventListener(0x00100004,
					     new ui::EventCBListener(onPasscodePromptTextLayout, NULL),
					     true);

		if ((ScePafMisc_C51EF81D() & 1) != 0 && plugin->m_locale == 7) {
			((ui::Text *)promptText)->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
			((ui::Text *)promptText)->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
		}

		ui::Widget *textBox = SceCommonGuiDialog_8947FC23(s_passcodeDialogId, 22);
		textBox->AddEventListener(0x10000008,
					  new ui::EventCBListener(onClosePasscodeDialog, NULL),
					  true);
		textBox->AddEventListener(0x1000000C,
					  new ui::EventCBListener(onPasscodeTextChanged, NULL),
					  true);
		textBox->SetTimerListener(0x01000000, 15000.0f,
					  new ui::EventCBListener(onClosePasscodeDialog, NULL));
		textBox->SetColor(zeroColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);

		Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(textBox, IDParam("", 0xD64BB40Au), tplParam);
		ui::Widget *boxGroup = textBox->FindChild(IDParam("", 0x2206C9B4u), 0);
		if ((ScePafMisc_C51EF81D() & 1) != 0) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 pos = boxGroup->GetPos(0, NULL, zero);
			math::v4 shifted(pos.extract_x(), pos.extract_y() - 8.0f,
					 pos.extract_z(), pos.extract_w());
			boxGroup->SetPos(shifted, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}

		for (int i = 0; i < 4; ++i) {
			ui::Widget *box = boxGroup->GetChild(i);
			s_passcodeBoxes[i] = box;
			intrusive_ptr<graph::Surface> tex =
				plugin->GetTexture(IDParam("", 0x35E0295Du));
			box->SetTexture(tex);
			math::v4 boxSz = *box->GetSize(0);
			math::v4 tbSz = *textBox->GetSize(0);
			math::v4 newSz(boxSz.extract_x(), tbSz.extract_y(),
				       boxSz.extract_z(), boxSz.extract_w());
			box->SetSize(newSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			if ((ScePafMisc_C51EF81D() & 1) != 0) {
				math::v4 curSz = *box->GetSize(0);
				math::v4 taller(curSz.extract_x(), curSz.extract_y() + 5.0f,
						curSz.extract_z(), curSz.extract_w());
				box->SetSize(taller, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			}
		}

		ui::Widget *okBtn = SceCommonGuiDialog_8947FC23(s_passcodeDialogId, 13);
		delete okBtn;
		ui::Widget *cancelBtn = SceCommonGuiDialog_8947FC23(s_passcodeDialogId, 12);
		cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
	}

	if (sce_paf_strcmp(elementId, "id_media_transfer_delete_passcode") == 0) {
		wstring msg(plugin->GetString(IDParam("", 0x07E12B81u)));
		wstring title;
		SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
					    onDeletePasscodeResult, NULL);
	}

	return 0;
}

/* 0x8102c556 */
SceInt32 mediaTransferOnPress2(const char *elementId, const char *newValue)
{
	if (Plugin::Find("console_info_plugin") == NULL)
		return (SceInt32)0x801008A1u;

	if (sce_paf_strcmp(elementId, "id_media_transfer_allow") == 0) {
		UIManager::reloadElement("id_media_transfer_set_passcode", true);
		UIManager::reloadElement("id_media_transfer_delete_passcode", true);
		if (newValue[0] == '0')
			UIManager::disableElement("id_media_transfer_set_passcode");
		else
			UIManager::enableElement("id_media_transfer_set_passcode");
	}
	return 0;
}
