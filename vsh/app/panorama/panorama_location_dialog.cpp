/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): retry/cancel confirmation dialog.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <std/string>
#include "panorama_location_dialog.h"

using namespace paf;

#define RCO_COMMON_TEMPLATE_DIALOG_BASE		0x3A918C2Cu
#define RCO_COMMON_DIALOG_PAGE_PART1		0x438C7285u
#define RCO_COMMON_DIALOG_PAGE_PART2		0x72F4CDB2u
#define RCO_MSG_CANCEL_VB			0xADCD9ADFu
#define RCO_MSG_RETRY_VB			0x9354DFA7u
#define RCO_SOUND_BUTTON_CANCEL			0xC17D7980u
#define RCO_SOUND_BUTTON_ENTER			0x20413274u

extern "C" {
extern const CommonGuiDialogLayout SceCommonGuiDialog_92752DE2;
extern const CommonGuiDialogLayout SceCommonGuiDialog_6CD802FC;
}

static const CommonGuiDialogPage s_retryDialogPage = {
	{ RCO_COMMON_TEMPLATE_DIALOG_BASE, RCO_COMMON_DIALOG_PAGE_PART1, RCO_COMMON_DIALOG_PAGE_PART2 }
};

GuiRetryDialog::GuiRetryDialog()
	: GuiDialog(&SceCommonGuiDialog_92752DE2)
{
}

GuiRetryDialog::~GuiRetryDialog()
{
}

int GuiRetryDialog::Open(const GuiDialogParam &param)
{
	if (param.plugin == NULL || IsOpen())
		return -1;

	const wchar_t *text = (param.text.length() != 0) ? param.text.c_str()
							 : param.plugin->GetString(param.textId);
	CommonGuiDialogButton buttons[3];

	sce_paf_memset(buttons, 0, sizeof(buttons));
	buttons[0].index = 12;
	buttons[0].labelId = RCO_MSG_CANCEL_VB;
	buttons[0].button = 3;
	buttons[0].styleId = RCO_SOUND_BUTTON_CANCEL;
	buttons[1].index = 13;
	buttons[1].labelId = RCO_MSG_RETRY_VB;
	buttons[1].button = 10;
	buttons[1].styleId = RCO_SOUND_BUTTON_ENTER;

	CommonGuiDialogLayout layout;

	layout.page = &s_retryDialogPage;
	layout.parts = SceCommonGuiDialog_6CD802FC.parts;
	layout.buttons = buttons;

	int dialogId = SceCommonGuiDialog_6CE14F66(param.plugin, wstring(), wstring(text),
						   &layout, ResultCB, this);

	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

void GuiRetryDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	int32_t event = (button == 10) ? 6 : 2;

	if (IsOpen()) {
		if (GetCloseOnResult())
			Close();
		GuiDialogResult result;

		result.name = m_param.name;
		result.decided = 0;
		Notify(event, &result);
	}
}
