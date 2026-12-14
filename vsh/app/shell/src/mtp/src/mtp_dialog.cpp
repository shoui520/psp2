/*
 * SceShell mtp: USB error and busy dialogs
 * (0x811CA094 - 0x811CA5A2)
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <framework.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
extern int sceClibPrintf(const char *fmt, ...);
}

extern int shellStateWatcherOpenDialog(CommonGuiLayoutDialogParam *param, bool playSound, int level); /* 0x8124D61C */
extern int shellStateWatcherOpenListDialog(CommonGuiListDialogParam *param, bool playSound, int level); /* 0x8124D654 */
extern int shellStateWatcherCloseDialog(int dialogId);		/* 0x8124D69A */
extern int mtpSwitchUsbMode(int usbMode);
extern void mtpResetStorage(void);

static int s_usbError1DlgId = -1;				/* 0x81544E20 */
static int s_usbError2DlgId = -1;				/* 0x81544E24 */
static int s_usbError3DlgId = -1;				/* 0x81544E28 */
static int s_mtpBusyDlgId = -1;					/* 0x81544E2C */

/* 0x81416A64 (TOOL): CMA installer CD-ROM mode dialog listener */
class MtpUsbError3DialogListener : public CommonGuiDialogHandler {
public:
	explicit MtpUsbError3DialogListener(bool cdromActive) : m_cdromActive(cdromActive) {}
	virtual ~MtpUsbError3DialogListener() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 0) {
			if (m_cdromActive) {
				mtpSwitchUsbMode(0);
				m_cdromActive = false;
			}
			return;
		}
		if (button == 2) {
			mtpSwitchUsbMode(0);
			m_cdromActive = false;
		} else {
			sceClibPrintf("[MTP %s] Error %s(%u): Res: %d\n",
				"DIALOG", "operator()", 60, button);
		}
		shellStateWatcherCloseDialog(dialogId);
		if (s_usbError3DlgId == dialogId)
			s_usbError3DlgId = -1;
	}

private:
	bool m_cdromActive;
};

/* 0x81416AE4 (TOOL): USB connection troubleshooting steps listener */
class MtpUsbError2DialogListener : public CommonGuiDialogHandler {
public:
	virtual ~MtpUsbError2DialogListener() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 0)
			return;

		if (button == 2) {
			mtpResetStorage();
		} else if (button == 12) {
			paf::Framework *fw = paf::Framework::Instance();
			if (fw != NULL) {
				CommonGuiListDialogParam param(true);
				param.type = 1;
				param.items.resize(3);

				const wchar_t *msg0 = fw->GetCommonString(paf::IDParam("", 0xBB8E69D5u));
				if (msg0 != NULL)
					param.items[0].text = msg0;
				param.items[0].mark = false;

				const wchar_t *msg1 = fw->GetCommonString(paf::IDParam("", 0x7D946C1Fu));
				if (msg1 != NULL)
					param.items[1].text = msg1;
				param.items[1].mark = false;

				const wchar_t *msg2 = fw->GetCommonString(paf::IDParam("", 0x306C5B4Au));
				if (msg2 != NULL)
					param.items[2].text = msg2;
				param.items[2].text.append(L"\nhttp://cma.dl.playstation.net/cma/");
				param.items[2].mark = false;

				param.notifyClose = true;
				param.handler = new MtpUsbError3DialogListener(true);
				s_usbError3DlgId = shellStateWatcherOpenListDialog(&param, true, 1);
				if (s_usbError3DlgId >= 0) {
					paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(s_usbError3DlgId, 12);
					if (btn != NULL) {
						const wchar_t *btnLabel = fw->GetCommonString(paf::IDParam("", 0x9DCC19EBu));
						btn->SetString(paf::wstring(btnLabel != NULL ? btnLabel : L""));
					}
				}
				mtpSwitchUsbMode(1);
			}
		} else {
			sceClibPrintf("[MTP %s] Error %s(%u): Res: %d\n",
				"DIALOG", "operator()", 128, button);
		}

		shellStateWatcherCloseDialog(dialogId);
		if (s_usbError2DlgId == dialogId)
			s_usbError2DlgId = -1;
	}
};

/* 0x81416EF8 (TOOL): USB error 1 dialog listener */
class MtpUsbErrorDialogListener : public CommonGuiDialogHandler {
public:
	virtual ~MtpUsbErrorDialogListener() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		paf::Framework *fw = paf::Framework::Instance();
		if (fw == NULL) {
			sceClibPrintf("[MTP %s] Error %s(%u): framework not found\n",
				"DIALOG", "operator()", 139);
			return;
		}

		switch (button) {
		case 0:
			return;
		case 2:
			mtpResetStorage();
			break;
		case 10: {
			CommonGuiListDialogParam param(true);
			param.type = 1;
			param.items.resize(4);

			const wchar_t *msg = fw->GetCommonString(paf::IDParam("", 0x2F0C3670u));
			if (msg != NULL)
				param.items[0].text = msg;
			param.items[0].mark = false;

			msg = fw->GetCommonString(paf::IDParam("", 0x54B013F8u));
			if (msg != NULL)
				param.items[1].text = msg;

			msg = fw->GetCommonString(paf::IDParam("", 0xE027C6B3u));
			if (msg != NULL)
				param.items[2].text = msg;

			msg = fw->GetCommonString(paf::IDParam("", 0x70B7CB99u));
			if (msg != NULL)
				param.items[3].text = msg;

			param.notifyClose = true;
			param.handler = new MtpUsbError2DialogListener();
			s_usbError2DlgId = shellStateWatcherOpenListDialog(&param, true, 1);
			break;
		}
		case 11: {
			CommonGuiListDialogParam param(true);
			param.type = 1;
			param.items.resize(4);

			const wchar_t *msg = fw->GetCommonString(paf::IDParam("", 0x2F0C3670u));
			if (msg != NULL)
				param.items[0].text = msg;
			param.items[0].mark = false;

			msg = fw->GetCommonString(paf::IDParam("", 0xEEE47B91u));
			if (msg != NULL)
				param.items[1].text = msg;
			msg = fw->GetCommonString(paf::IDParam("", 0xE07E110Au));
			if (msg != NULL)
				param.items[1].buttonLabel = msg;
			param.items[1].buttonValue = 12;

			msg = fw->GetCommonString(paf::IDParam("", 0x970B3DDEu));
			if (msg != NULL)
				param.items[2].text = msg;

			msg = fw->GetCommonString(paf::IDParam("", 0x70B7CB99u));
			if (msg != NULL)
				param.items[3].text = msg;

			param.notifyClose = true;
			param.handler = new MtpUsbError2DialogListener();
			s_usbError2DlgId = shellStateWatcherOpenListDialog(&param, true, 1);
			break;
		}
		default:
			sceClibPrintf("[MTP %s] Error %s(%u): Res %x\n",
				"DIALOG", "operator()", 182, button);
			break;
		}

		shellStateWatcherCloseDialog(dialogId);
		if (s_usbError1DlgId == dialogId)
			s_usbError1DlgId = -1;
	}
};

/* 0x811CA094 */
void mtpCloseUsbErrorDialogs(void)
{
	if (s_usbError1DlgId != -1) {
		shellStateWatcherCloseDialog(s_usbError1DlgId);
		s_usbError1DlgId = -1;
	}
	if (s_usbError2DlgId != -1) {
		shellStateWatcherCloseDialog(s_usbError2DlgId);
		s_usbError2DlgId = -1;
	}
	if (s_usbError3DlgId != -1) {
		shellStateWatcherCloseDialog(s_usbError3DlgId);
		s_usbError3DlgId = -1;
	}
}

/* 0x811CA0FE */
int openUsbError1Dialog(void)
{
	paf::Framework *fw = paf::Framework::Instance();
	if (fw == NULL) {
		sceClibPrintf("[MTP %s] Error %s(%u): framework not found\n",
			"DIALOG", "openUsbError1Dialog", 195);
		return -1;
	}

	CommonGuiLayoutDialogParam param;
	paf::IDParam msgId(0x76C70719u);
	const wchar_t *msg = fw->GetCommonString(msgId);
	if (msg != NULL)
		param.text = msg;
	param.notifyClose = true;
	param.handler = new MtpUsbErrorDialogListener();

	int dlgId = shellStateWatcherOpenDialog(&param, true, 1);
	s_usbError1DlgId = dlgId;
	if (dlgId < 0) {
		sceClibPrintf(
			"[MTP %s] Error %s(%u): StrongDialogOpenMessageDialog failed: 0x%x",
			"DIALOG", "openUsbError1Dialog", 216, dlgId);
		return -1;
	}
	return 0;
}

/* 0x811CA30E */
int mtpShowUsbError1Dialog(void)
{
	mtpCloseUsbErrorDialogs();
	return openUsbError1Dialog();
}

/* 0x811CA37C */
void mtpCloseBusyDialog(void)
{
	if (s_mtpBusyDlgId != -1) {
		shellStateWatcherCloseDialog(s_mtpBusyDlgId);
		s_mtpBusyDlgId = -1;
	}
}

/* 0x811CA3A2 */
void mtpOpenBusyDialog(void)
{
	mtpCloseBusyDialog();
	paf::Framework *fw = paf::Framework::Instance();
	if (fw == NULL) {
		sceClibPrintf("[MTP %s] Error %s(%u): framework not found\n",
			"DIALOG", "OpenMtpBusyDialog", 259);
		return;
	}

	CommonGuiLayoutDialogParam param;
	paf::IDParam msgId(0xB9650C36u);
	const wchar_t *msg = fw->GetCommonString(msgId);
	if (msg != NULL)
		param.text = msg;

	int dlgId = shellStateWatcherOpenDialog(&param, true, 1);
	s_mtpBusyDlgId = dlgId;
	if (dlgId < 0) {
		sceClibPrintf(
			"[MTP %s] Error %s(%u): StrongDialogOpenMessageDialog failed: 0x%x\n",
			"DIALOG", "OpenMtpBusyDialog", 267, dlgId);
	}
}

/* 0x811CA570 */
int mtpIsUsbError2Open(void)
{
	return (s_usbError2DlgId != -1);
}

/* 0x811CA588 */
int mtpIsUsbError1Open(void)
{
	return (s_usbError1DlgId != -1);
}

/* 0x811CA5A0 */
void mtpDialogNoop(void)
{
}
