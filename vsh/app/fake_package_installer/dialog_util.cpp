/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): dialog helpers
 * wrapping SceCommonGuiDialog.
 */
#include <libkernel/libkernel.h>
#include <plugin.h>
#include <std/string>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "fpkg_common.h"

#define FPKG_ERROR_TITLE_ID_NOT_FOUND		((int)0x80101005)
#define FPKG_ERROR_NPDRM_INVALID_FILE		((int)0x80871003)
#define FPKG_ERROR_CMA_START			((int)0x8054001E)
#define FPKG_ERROR_CMA_INVALID_STATE		((int)0x80540021)
#define FPKG_ERROR_CMA_UPDATE_PC		((int)0x80540026)
#define FPKG_ERROR_CMA_UPDATE_VITA		((int)0x80540027)
#define FPKG_ERROR_CMA_END			((int)0x80540028)

/* RCO string IDs in sample_plugin.rco / common resource */
#define RCO_STR_COULD_NOT_FIND_APP		0x351AC947U
#define RCO_STR_FAILED_INVALID_FILE		0x078DE111U
#define RCO_STR_UPDATE_CMA_PC			0x546D7C0EU
#define RCO_STR_UPDATE_SYSTEM_SOFTWARE		0x54B013F8U
#define RCO_STR_FAILED_ELLIPSIS			0xC76783C3U

static int s_activeDialogId = -1;

static int OnDialogOpened(SceInt32 dialogId, void *arg)
{
	(void)arg;
	s_activeDialogId = dialogId;
	return dialogId;
}

static int ShowLayoutDialog(const paf::wstring &message, const CommonGuiDialogLayout *layout)
{
	if (s_activeDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_activeDialogId);
		s_activeDialogId = -1;
	}

	paf::wstring text(message.c_str());
	paf::wstring heading;
	int result = SceCommonGuiDialog_EB559AFE(
		g_fpkgPlugin, heading, text, layout, OnDialogOpened, NULL);
	s_activeDialogId = -1;
	return result;
}

int FpkgShowOkDialog(const paf::wstring &message)
{
	return ShowLayoutDialog(message, &SceCommonGuiDialog_AF75CA6D);
}

int FpkgShowYesNoDialog(const paf::wstring &message)
{
	return ShowLayoutDialog(message, &SceCommonGuiDialog_6CD802FC);
}

int FpkgShowCancelOkDialog(const paf::wstring &message)
{
	return ShowLayoutDialog(message, &SceCommonGuiDialog_92752DE2);
}

static int MapErrorCodeToStringId(int errorCode, CommonGuiMessageDialogParam *param, int mode)
{
	param->type = errorCode;

	if (errorCode <= FPKG_ERROR_CMA_START - 1) {
		if (errorCode == FPKG_ERROR_TITLE_ID_NOT_FOUND) {
			param->messageId = RCO_STR_COULD_NOT_FIND_APP;
			return 0;
		}
	} else if (errorCode > FPKG_ERROR_NPDRM_INVALID_FILE - 1) {
		if (errorCode <= FPKG_ERROR_NPDRM_INVALID_FILE) {
			param->messageId = RCO_STR_FAILED_INVALID_FILE;
			return 0;
		}
	} else if (errorCode <= FPKG_ERROR_CMA_END) {
		switch (errorCode) {
		case FPKG_ERROR_CMA_START:
			param->messageId = (mode == 1)
				? RCO_STR_UPDATE_SYSTEM_SOFTWARE
				: RCO_STR_UPDATE_CMA_PC;
			return 0;
		case FPKG_ERROR_CMA_INVALID_STATE:
		case FPKG_ERROR_CMA_END:
			return 0;
		case FPKG_ERROR_CMA_UPDATE_PC:
			param->messageId = RCO_STR_UPDATE_CMA_PC;
			return 0;
		case FPKG_ERROR_CMA_UPDATE_VITA:
			param->messageId = RCO_STR_UPDATE_SYSTEM_SOFTWARE;
			return 0;
		default:
			break;
		}
	}

	param->buttonCount = 1;
	return 1;
}

int FpkgResolveErrorMessage(int errorCode, paf::wstring *outText, paf::wstring *outCode)
{
	CommonGuiMessageDialogParam param;

	param.type = errorCode;
	param.buttonType = -2;
	param.buttonCount = 2;
	param.defaultButton = 2;
	param.cancelButton = 2;
	param.messageId = 0;
	param.modal = true;

	const wchar_t *fallback = g_fpkgPlugin->GetString(paf::IDParam(RCO_STR_FAILED_ELLIPSIS));
	if (fallback != NULL)
		param.message = fallback;

	SceCommonGuiDialog_6FF8219B(&param, outText, outCode);

	int res = MapErrorCodeToStringId(errorCode, &param, 2);
	if (res == 0 && param.messageId != 0) {
		const wchar_t *msg = g_fpkgPlugin->GetString(paf::IDParam(param.messageId));
		if (msg != NULL)
			*outText = msg;
	}
	return res;
}

int FpkgShowErrorDialog(const paf::wstring &message)
{
	CommonGuiMessageDialogParam param;

	param.resourcePlugin = g_fpkgPlugin;
	param.message = message;
	param.buttonCount = 0;
	param.defaultButton = 0;

	if (s_activeDialogId >= 0)
		SceCommonGuiDialog_BC311DC0(s_activeDialogId);

	s_activeDialogId = SceCommonGuiDialog_20B141F1(&param);
	return SceCommonGuiDialog_D2381B88(s_activeDialogId);
}

void FpkgCloseActiveDialog(void)
{
	if (s_activeDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_activeDialogId);
		s_activeDialogId = -1;
	}
}
