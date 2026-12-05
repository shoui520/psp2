/*
 * SceSaveDataDialogPlugin (vs0:sys/external/libcdlg_savedata.suprx):
 * Parameter validation routines for Vita and PSP save-data dialogs
 * (0x81000B58..0x81001DFC).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <common_dialog/error.h>
#include "savedata_dialog_plugin.h"
#include "savedata_job.h"

namespace {

static SceInt32 s_paramErrorCode = 0;

/* 0x81000B72 */
static __attribute__((noinline)) SceInt32 ValidateIconPathString(const char *path)
{
	if (path == NULL)
		return 0;

	SceInt32 len = 0;
	const char *p = path;
	do {
		char c = *p;
		if (c == '\0')
			break;
		if ((c < 'a' || c > 'z') &&
		    (c < 'A' || c > 'Z') &&
		    (c < '0' || c > '9') &&
		    c != '-' && c != '_' && c != '.' && c != ':' && c != '/') {
			return -1;
		}
		if (++len < 64 && c == '.' && p[1] == '.')
			return -1;
		++p;
	} while (len < 64);

	if (len == 64)
		return -1;
	return 0;
}

/* 0x81000BE0 */
static __attribute__((noinline)) SceInt32 ValidateEmptySlotParam(
	const SceAppUtilSaveDataSlotEmptyParam *emptyParam)
{
	const SceChar8 *title = emptyParam->title;
	if (title != NULL && *title != '\0') {
		SceUInt32 len = 0;
		SceInt32 newlines = 0;
		char c = (char)*title;
		do {
			if (len >= 64u)
				break;
			if (c == '\n' || c == '\r')
				++newlines;
			c = (char)*++title;
			++len;
		} while (c != '\0');
		if (len == 64u || newlines > 0) {
			s_paramErrorCode = 8;
			return -1;
		}
	}

	const char *iconPath = (const char *)emptyParam->iconPath;
	if (iconPath != NULL && ValidateIconPathString(iconPath) != 0) {
		s_paramErrorCode = 9;
		return -1;
	}

	SceSize iconBufSize = emptyParam->iconBufSize;
	if (emptyParam->iconBuf == NULL && iconBufSize != 0) {
		s_paramErrorCode = 10;
		return -1;
	}
	if (iconBufSize > 0x1FE000u) {
		s_paramErrorCode = 11;
		return -1;
	}
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (emptyParam->reserved[i] != 0) {
			s_paramErrorCode = 12;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81000D02 */
static __attribute__((noinline)) SceInt32 ValidateSubDirPathString(const char *path)
{
	SceInt32 len = 0;
	do {
		char c = *path;
		if (c == '\0')
			break;
		if ((c < 'a' || c > 'z') &&
		    (c < 'A' || c > 'Z') &&
		    (c < '0' || c > '9') &&
		    c != '-' && c != '_' && c != '.' && c != '/') {
			return -1;
		}
		if (++len < 64 && c == '.' && path[1] == '.')
			return -1;
		++path;
	} while (len < 64);

	if (len == 64)
		return -1;
	return 0;
}

/* 0x81000D66 */
static __attribute__((noinline)) SceInt32 ValidatePspDirNameString(
	const char *dirName, bool allowEmpty)
{
	if (dirName == NULL)
		return -1;
	char first = *dirName;
	if (((allowEmpty ? 1 : 0) | (unsigned char)first) == 0)
		return -1;

	SceInt32 len = 0;
	const char *p = dirName;
	do {
		char c = *p;
		if (c == '\0')
			break;
		if ((c < 'a' || c > 'z') &&
		    (c < 'A' || c > 'Z') &&
		    (c < '0' || c > '9') &&
		    c != '-' && c != '_' && c != '.') {
			return -1;
		}
		if (++len < 32 && c == '.' && (p[1] == '.' || p[1] == '\0'))
			return -1;
		++p;
	} while (len < 32);

	if (len > 32)
		return -1;
	if (first == '.' || dirName[31] == '.')
		return -1;
	return 0;
}

/* 0x81000E04 */
static __attribute__((noinline)) SceInt32 ValidateSlotConfigParam(
	const SceSaveDataDialogSlotConfigParam *config)
{
	if (config == NULL)
		return 0;

	if (config->mountPoint != NULL) {
		const char *mp = (const char *)config->mountPoint->data;
		if (sceClibStrncmp("savedata", mp, 8u) != 0 ||
		    (mp[8] != '0' && mp[8] != '1') ||
		    mp[9] != ':' || mp[10] != '\0') {
			s_paramErrorCode = 54;
			return -1;
		}
	}

	const SceSaveDataDialogAppSubDirParam *subDir = config->appSubDir;
	if (subDir != NULL) {
		if (ValidateSubDirPathString((const char *)subDir->srcDir) != 0) {
			s_paramErrorCode = 57;
			return -1;
		}
		if (ValidateSubDirPathString((const char *)subDir->dstDir) != 0) {
			s_paramErrorCode = 58;
			return -1;
		}
		for (SceUInt32 i = 0; i < 32u; ++i) {
			if (subDir->reserved[i] != 0) {
				s_paramErrorCode = 59;
				return -1;
			}
		}
	}

	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (config->reserved[i] != 0) {
			s_paramErrorCode = 56;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81000EDC */
static __attribute__((noinline)) SceInt32 ValidateSystemMessageParam(
	const SceSaveDataDialogSystemMessageParam *sysMsg)
{
	if (sysMsg == NULL) {
		s_paramErrorCode = 30;
		return -1;
	}
	SceSaveDataDialogSystemMessageType type = sysMsg->sysMsgType;
	if (type < SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NODATA ||
	    type > SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NODATA_IMPORT) {
		s_paramErrorCode = 32;
		return -1;
	}
	if (sysMsg->value != 0 &&
	    type != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE &&
	    type != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE) {
		s_paramErrorCode = 33;
		return -1;
	}
	if (ValidateTargetSlot(&sysMsg->targetSlot) != 0)
		return -1;
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (sysMsg->reserved[i] != 0) {
			s_paramErrorCode = 34;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81000F8C */
static __attribute__((noinline)) SceInt32 ValidateProgressBarParam(
	const SceSaveDataDialogProgressBarParam *progBar)
{
	if (progBar == NULL) {
		s_paramErrorCode = 39;
		return -1;
	}
	if (progBar->barType != SCE_SAVEDATA_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE) {
		s_paramErrorCode = 41;
		return -1;
	}
	if (progBar->sysMsgParam.sysMsgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_INVALID) {
		const SceChar8 *msg = progBar->msg;
		if (msg == NULL) {
			s_paramErrorCode = 43;
			return -1;
		}
		if (*msg != '\0') {
			SceUInt32 len = 0;
			SceInt32 newlines = 0;
			char c = (char)*msg;
			do {
				if (len >= 256u)
					break;
				if (c == '\n' || c == '\r')
					++newlines;
				c = (char)*++msg;
				++len;
			} while (c != '\0');
			if (len == 256u || newlines > 3) {
				s_paramErrorCode = 45;
				return -1;
			}
		}
	} else {
		if (progBar->sysMsgParam.sysMsgType != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_PROGRESS) {
			s_paramErrorCode = 42;
			return -1;
		}
		if (progBar->msg != NULL) {
			s_paramErrorCode = 44;
			return -1;
		}
		if (ValidateSystemMessageParam(&progBar->sysMsgParam) != 0)
			return -1;
	}

	if (ValidateTargetSlot(&progBar->targetSlot) != 0)
		return -1;
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (progBar->reserved[i] != 0) {
			s_paramErrorCode = 46;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x8100107A */
static __attribute__((noinline)) SceInt32 ValidateErrorCodeParam(
	const SceSaveDataDialogErrorCodeParam *errParam)
{
	if (errParam == NULL) {
		s_paramErrorCode = 35;
		return -1;
	}
	if (errParam->errorCode == 0) {
		s_paramErrorCode = 37;
		return -1;
	}
	if (ValidateTargetSlot(&errParam->targetSlot) != 0)
		return -1;
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (errParam->reserved[i] != 0) {
			s_paramErrorCode = 38;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x810010E0 */
static __attribute__((noinline)) SceInt32 ValidateUserMessageParam(
	const SceSaveDataDialogUserMessageParam *userMsg)
{
	if (userMsg == NULL) {
		s_paramErrorCode = 24;
		return -1;
	}
	if (userMsg->buttonType != SCE_SAVEDATA_DIALOG_BUTTON_TYPE_OK &&
	    userMsg->buttonType != SCE_SAVEDATA_DIALOG_BUTTON_TYPE_YESNO &&
	    userMsg->buttonType != SCE_SAVEDATA_DIALOG_BUTTON_TYPE_NONE) {
		s_paramErrorCode = 26;
		return -1;
	}
	const SceChar8 *msg = userMsg->msg;
	if (msg == NULL) {
		s_paramErrorCode = 27;
		return -1;
	}
	if (*msg != '\0') {
		SceUInt32 len = 0;
		SceInt32 newlines = 0;
		char c = (char)*msg;
		do {
			if (len >= 256u)
				break;
			if (c == '\n' || c == '\r')
				++newlines;
			c = (char)*++msg;
			++len;
		} while (c != '\0');
		if (len == 256u || newlines > 3) {
			s_paramErrorCode = 28;
			return -1;
		}
	}
	if (ValidateTargetSlot(&userMsg->targetSlot) != 0)
		return -1;
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (userMsg->reserved[i] != 0) {
			s_paramErrorCode = 29;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x810011A2 */
static __attribute__((noinline)) SceInt32 ValidateListParam(
	const SceSaveDataDialogListParam *listParam, SceInt32 isSwitch)
{
	if (listParam == NULL) {
		s_paramErrorCode = 16;
		return -1;
	}
	if (listParam->slotList == NULL && isSwitch == 0) {
		s_paramErrorCode = 18;
		return -1;
	}
	if (listParam->slotListSize > 256u) {
		s_paramErrorCode = 19;
		return -1;
	}
	if ((SceUInt32)listParam->focusPos > 8u) {
		s_paramErrorCode = 20;
		return -1;
	}
	if (listParam->focusId >= 256u) {
		s_paramErrorCode = 21;
		return -1;
	}
	const SceChar8 *listTitle = listParam->listTitle;
	if (listTitle != NULL && *listTitle != '\0') {
		SceUInt32 len = 0;
		SceInt32 newlines = 0;
		char c = (char)*listTitle;
		do {
			if (len >= 128u)
				break;
			if (c == '\n' || c == '\r')
				++newlines;
			c = (char)*++listTitle;
			++len;
		} while (c != '\0');
		if (len == 128u || newlines > 0) {
			s_paramErrorCode = 22;
			return -1;
		}
	}
	if ((SceUInt32)listParam->itemStyle > 2u) {
		s_paramErrorCode = 53;
		return -1;
	}
	for (SceUInt32 i = 0; i < 28u; ++i) {
		if (listParam->reserved[i] != 0) {
			s_paramErrorCode = 23;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81001646 */
static __attribute__((noinline)) SceInt32 ValidatePspSystemMessageParam(
	const ScePspSaveDataDialogSystemMessageParam *sysMsg, bool allowEmptyDir)
{
	if (sysMsg == NULL) {
		s_paramErrorCode = 30;
		return -1;
	}
	SceSaveDataDialogSystemMessageType type = sysMsg->sysMsgType;
	if (type < SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NODATA ||
	    type > SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NODATA_IMPORT) {
		s_paramErrorCode = 32;
		return -1;
	}
	if (sysMsg->value != 0 &&
	    type != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE &&
	    type != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_NOSPACE_CONTINUABLE) {
		s_paramErrorCode = 33;
		return -1;
	}
	if (ValidatePspDirNameString((const char *)sysMsg->targetDirName.data, allowEmptyDir) != 0) {
		s_paramErrorCode = 6;
		return -1;
	}
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (sysMsg->reserved[i] != 0) {
			s_paramErrorCode = 34;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81001706 */
static __attribute__((noinline)) SceInt32 ValidatePspProgressBarParam(
	const ScePspSaveDataDialogProgressBarParam *progBar)
{
	if (progBar == NULL) {
		s_paramErrorCode = 39;
		return -1;
	}
	if (progBar->barType != SCE_SAVEDATA_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE) {
		s_paramErrorCode = 41;
		return -1;
	}
	if (progBar->sysMsgParam.sysMsgType == SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_INVALID) {
		const SceChar8 *msg = progBar->msg;
		if (msg == NULL) {
			s_paramErrorCode = 43;
			return -1;
		}
		if (*msg != '\0') {
			SceUInt32 len = 0;
			SceInt32 newlines = 0;
			char c = (char)*msg;
			do {
				if (len >= 256u)
					break;
				if (c == '\n' || c == '\r')
					++newlines;
				c = (char)*++msg;
				++len;
			} while (c != '\0');
			if (len == 256u || newlines > 3) {
				s_paramErrorCode = 45;
				return -1;
			}
		}
	} else {
		if (progBar->sysMsgParam.sysMsgType != SCE_SAVEDATA_DIALOG_SYSMSG_TYPE_PROGRESS) {
			s_paramErrorCode = 42;
			return -1;
		}
		if (progBar->msg != NULL) {
			s_paramErrorCode = 44;
			return -1;
		}
		if (ValidatePspSystemMessageParam(&progBar->sysMsgParam, true) != 0)
			return -1;
	}

	if (ValidatePspDirNameString((const char *)progBar->targetDirName.data, false) != 0) {
		s_paramErrorCode = 6;
		return -1;
	}
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (progBar->reserved[i] != 0) {
			s_paramErrorCode = 46;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81001808 */
static __attribute__((noinline)) SceInt32 ValidatePspErrorCodeParam(
	const ScePspSaveDataDialogErrorCodeParam *errParam)
{
	if (errParam == NULL) {
		s_paramErrorCode = 35;
		return -1;
	}
	if (errParam->errorCode == 0) {
		s_paramErrorCode = 37;
		return -1;
	}
	if (ValidatePspDirNameString((const char *)errParam->targetDirName.data, false) != 0) {
		s_paramErrorCode = 6;
		return -1;
	}
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (errParam->reserved[i] != 0) {
			s_paramErrorCode = 38;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x8100187E */
static __attribute__((noinline)) SceInt32 ValidatePspUserMessageParam(
	const ScePspSaveDataDialogUserMessageParam *userMsg)
{
	if (userMsg == NULL) {
		s_paramErrorCode = 24;
		return -1;
	}
	if (userMsg->buttonType != SCE_SAVEDATA_DIALOG_BUTTON_TYPE_OK &&
	    userMsg->buttonType != SCE_SAVEDATA_DIALOG_BUTTON_TYPE_YESNO &&
	    userMsg->buttonType != SCE_SAVEDATA_DIALOG_BUTTON_TYPE_NONE) {
		s_paramErrorCode = 26;
		return -1;
	}
	const SceChar8 *msg = userMsg->msg;
	if (msg == NULL) {
		s_paramErrorCode = 27;
		return -1;
	}
	if (*msg != '\0') {
		SceUInt32 len = 0;
		SceInt32 newlines = 0;
		char c = (char)*msg;
		do {
			if (len >= 256u)
				break;
			if (c == '\n' || c == '\r')
				++newlines;
			c = (char)*++msg;
			++len;
		} while (c != '\0');
		if (len == 256u || newlines > 3) {
			s_paramErrorCode = 28;
			return -1;
		}
	}
	if (ValidatePspDirNameString((const char *)userMsg->targetDirName.data, false) != 0) {
		s_paramErrorCode = 6;
		return -1;
	}
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (userMsg->reserved[i] != 0) {
			s_paramErrorCode = 29;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81001952 */
static __attribute__((noinline)) SceInt32 ValidatePspListParam(
	const ScePspSaveDataDialogListParam *listParam, SceInt32 isSwitch)
{
	if (listParam == NULL) {
		s_paramErrorCode = 16;
		return -1;
	}
	if (listParam->targetDirNameList == NULL && isSwitch == 0) {
		s_paramErrorCode = 18;
		return -1;
	}
	if (listParam->dirNameListSize > 256u) {
		s_paramErrorCode = 19;
		return -1;
	}
	if ((SceUInt32)listParam->focusPos > 8u) {
		s_paramErrorCode = 20;
		return -1;
	}
	if (ValidatePspDirNameString((const char *)listParam->focusDirName.data, true) != 0) {
		s_paramErrorCode = 21;
		return -1;
	}
	const SceChar8 *listTitle = listParam->listTitle;
	if (listTitle != NULL && *listTitle != '\0') {
		SceUInt32 len = 0;
		SceInt32 newlines = 0;
		char c = (char)*listTitle;
		do {
			if (len >= 128u)
				break;
			if (c == '\n' || c == '\r')
				++newlines;
			c = (char)*++listTitle;
			++len;
		} while (c != '\0');
		if (len == 128u || newlines > 0) {
			s_paramErrorCode = 22;
			return -1;
		}
	}
	if ((SceUInt32)listParam->itemStyle >= 2u) {
		s_paramErrorCode = 53;
		return -1;
	}
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (listParam->reserved[i] != 0) {
			s_paramErrorCode = 23;
			return -1;
		}
	}
	return (s_paramErrorCode != 0) ? -1 : 0;
}

} /* anonymous namespace */

/* 0x81000B58 */
void PrintSaveDataParamError(void)
{
	sceClibPrintf("\n\n****** SceSaveDataDialog Parameter Error : %d ******\n\n",
		s_paramErrorCode);
}

/* 0x81000CA4 */
SceInt32 ValidateTargetSlot(const SceAppUtilSaveDataSlot *slot)
{
	s_paramErrorCode = 0;
	if (slot->id >= 256u && slot->id != SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID) {
		s_paramErrorCode = 6;
		return -1;
	}
	if (slot->status >= 2u) {
		s_paramErrorCode = 7;
		return -1;
	}
	if (slot->emptyParam != NULL)
		ValidateEmptySlotParam(slot->emptyParam);
	return (s_paramErrorCode != 0) ? -1 : 0;
}

/* 0x81001280 */
SceInt32 ValidateSaveDataParam(const SceSaveDataDialogParam *param, SceInt32 isSwitch)
{
	s_paramErrorCode = 0;
	SceInt32 verRet = CheckSaveDataSdkVersion(param->sdkVersion);
	if (verRet < 0) {
		if (verRet == (SceInt32)0x80100BA2u)
			s_paramErrorCode = 1;
		return (s_paramErrorCode != 0) ? SAVEDATA_DIALOG_ERROR_PARAM : verRet;
	}

	bool modeOk = false;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		if (param->listParam != NULL) {
			s_paramErrorCode = 17;
		} else if (param->userMsgParam != NULL) {
			s_paramErrorCode = 25;
		} else if (param->sysMsgParam != NULL) {
			s_paramErrorCode = 31;
		} else if (param->errorCodeParam != NULL) {
			s_paramErrorCode = 36;
		} else if (param->progBarParam != NULL) {
			s_paramErrorCode = 40;
		} else if (param->fixedParam == NULL) {
			s_paramErrorCode = 13;
		} else if (ValidateTargetSlot(&param->fixedParam->targetSlot) == 0) {
			for (SceUInt32 i = 0; i < 32u; ++i) {
				if (param->fixedParam->reserved[i] != 0) {
					s_paramErrorCode = 15;
					break;
				}
			}
			if (s_paramErrorCode == 0)
				modeOk = true;
		}
		break;

	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidateListParam(param->listParam, isSwitch) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidateUserMessageParam(param->userMsgParam) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidateSystemMessageParam(param->sysMsgParam) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidateErrorCodeParam(param->errorCodeParam) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (ValidateProgressBarParam(param->progBarParam) == 0)
			modeOk = true;
		break;

	default:
		s_paramErrorCode = 2;
		break;
	}

	if (modeOk) {
		SceSaveDataDialogType disp = param->dispType;
		if (disp == SCE_SAVEDATA_DIALOG_TYPE_SAVE ||
		    disp == SCE_SAVEDATA_DIALOG_TYPE_LOAD ||
		    disp == SCE_SAVEDATA_DIALOG_TYPE_DELETE ||
		    (disp == SCE_SAVEDATA_DIALOG_TYPE_INVALID && isSwitch != 0)) {
			if (ValidateSlotConfigParam(param->slotConfParam) == 0) {
				if (param->flag != 0) {
					s_paramErrorCode = 4;
				} else {
					for (SceUInt32 i = 0; i < 32u; ++i) {
						if (param->reserved[i] != 0) {
							s_paramErrorCode = 5;
							break;
						}
					}
				}
			}
		} else {
			s_paramErrorCode = 3;
		}
	}

	if (s_paramErrorCode != 0)
		return SAVEDATA_DIALOG_ERROR_PARAM;
	return verRet;
}

/* 0x8100160C */
SceInt32 ValidateSaveDataFinishParam(const SceSaveDataDialogFinishParam *param)
{
	s_paramErrorCode = 0;
	if (param->flag != 0) {
		s_paramErrorCode = 51;
		return -1;
	}
	for (SceUInt32 i = 0; i < 32u; ++i) {
		if (param->reserved[i] != 0) {
			s_paramErrorCode = 52;
			return -1;
		}
	}
	return 0;
}

/* 0x81001A70 */
SceInt32 ValidatePspSaveDataParam(const ScePspSaveDataDialogParam *param, SceInt32 isSwitch)
{
	s_paramErrorCode = 0;
	SceInt32 verRet = CheckSaveDataSdkVersion(param->sdkVersion);
	if (verRet < 0) {
		if (verRet == (SceInt32)0x80100BA2u)
			s_paramErrorCode = 1;
		return (s_paramErrorCode != 0) ? SAVEDATA_DIALOG_ERROR_PARAM : verRet;
	}

	bool modeOk = false;
	switch (param->mode) {
	case SCE_SAVEDATA_DIALOG_MODE_FIXED:
		if (param->listParam != NULL) {
			s_paramErrorCode = 17;
		} else if (param->userMsgParam != NULL) {
			s_paramErrorCode = 25;
		} else if (param->sysMsgParam != NULL) {
			s_paramErrorCode = 31;
		} else if (param->errorCodeParam != NULL) {
			s_paramErrorCode = 36;
		} else if (param->progBarParam != NULL) {
			s_paramErrorCode = 40;
		} else if (param->fixedParam == NULL) {
			s_paramErrorCode = 13;
		} else if (ValidatePspDirNameString(
			(const char *)param->fixedParam->targetDirName.data, false) != 0) {
			s_paramErrorCode = 6;
		} else {
			for (SceUInt32 i = 0; i < 32u; ++i) {
				if (param->fixedParam->reserved[i] != 0) {
					s_paramErrorCode = 15;
					break;
				}
			}
			if (s_paramErrorCode == 0)
				modeOk = true;
		}
		break;

	case SCE_SAVEDATA_DIALOG_MODE_LIST:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidatePspListParam(param->listParam, isSwitch) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_USER_MSG:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidatePspUserMessageParam(param->userMsgParam) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_SYSTEM_MSG:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidatePspSystemMessageParam(param->sysMsgParam, false) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_ERROR_CODE:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->progBarParam != NULL)
			s_paramErrorCode = 40;
		else if (ValidatePspErrorCodeParam(param->errorCodeParam) == 0)
			modeOk = true;
		break;

	case SCE_SAVEDATA_DIALOG_MODE_PROGRESS_BAR:
		if (param->fixedParam != NULL)
			s_paramErrorCode = 14;
		else if (param->listParam != NULL)
			s_paramErrorCode = 17;
		else if (param->userMsgParam != NULL)
			s_paramErrorCode = 25;
		else if (param->sysMsgParam != NULL)
			s_paramErrorCode = 31;
		else if (param->errorCodeParam != NULL)
			s_paramErrorCode = 36;
		else if (ValidatePspProgressBarParam(param->progBarParam) == 0)
			modeOk = true;
		break;

	default:
		s_paramErrorCode = 2;
		break;
	}

	if (modeOk) {
		ScePspSaveDataDialogType disp = param->dispType;
		if (disp == SCE_PSP_SAVEDATA_DIALOG_TYPE_LOAD ||
		    (disp == SCE_PSP_SAVEDATA_DIALOG_TYPE_INVALID && isSwitch != 0)) {
			if (param->flag != 0) {
				s_paramErrorCode = 4;
			} else {
				for (SceUInt32 i = 0; i < 32u; ++i) {
					if (param->reserved[i] != 0) {
						s_paramErrorCode = 5;
						break;
					}
				}
			}
		} else {
			s_paramErrorCode = 3;
		}
	}

	if (s_paramErrorCode != 0)
		return SAVEDATA_DIALOG_ERROR_PARAM;
	return verRet;
}
