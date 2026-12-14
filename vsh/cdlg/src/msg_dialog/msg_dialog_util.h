/*
 * The common functions of msg_dialog_util.cpp, which Sony linked into SceMsgDialogPlugin,
 * SceCommonGuiDialog, safemode and most of the system software's applications: the check of the
 * caller's SDK version, the size and %1..%11 formatters, and the countries' number formats. No
 * Sony record names the file or its functions (the names are ours).
 */
#ifndef MSG_DIALOG_MSG_DIALOG_UTIL_H
#define MSG_DIALOG_MSG_DIALOG_UTIL_H

#include <scetypes.h>
#include <std/string>

/* the errors of the SDK version check (names ours): the caller's process has no SDK version, the
   system allows none, and the caller's is newer than the system allows */
#define MSG_DIALOG_PLUGIN_ERROR_NO_SDK_VERSION		-2146432352	/* 0x80100AA0 */
#define MSG_DIALOG_PLUGIN_ERROR_NO_ALLOWED_SDK_VERSION	-2146432351	/* 0x80100AA1 */
#define MSG_DIALOG_PLUGIN_ERROR_SDK_VERSION_TOO_NEW	-2146432350	/* 0x80100AA2 */

int MsgDialogCheckSdkVersion(SceUInt32 sdkVersion);
int MsgDialogGetSdkLevel(void);
void MsgDialogFormatSize(paf::wstring *out, SceUInt32 sizeKiB);
#ifdef MSG_DIALOG_UTIL_2014
paf::wstring MsgDialogFormat(const wchar_t *format, const wchar_t *firstArg = L"",
			     const wchar_t *secondArg = L"", const wchar_t *thirdArg = L"",
			     const wchar_t *fourthArg = L"", const wchar_t *fifthArg = L"",
			     const wchar_t *sixthArg = L"", const wchar_t *seventhArg = L"",
			     const wchar_t *eighthArg = L"", const wchar_t *ninthArg = L"");
#else
paf::wstring MsgDialogFormat(const wchar_t *format, const wchar_t *firstArg = L"",
			     const wchar_t *secondArg = L"", const wchar_t *thirdArg = L"",
			     const wchar_t *fourthArg = L"", const wchar_t *fifthArg = L"",
			     const wchar_t *sixthArg = L"", const wchar_t *seventhArg = L"",
			     const wchar_t *eighthArg = L"", const wchar_t *ninthArg = L"",
			     const wchar_t *tenthArg = L"", const wchar_t *eleventhArg = L"");
#endif

/* what MsgDialogFormat puts for %A..%Z and %a..%z: nothing while it is not set */
extern const wchar_t *(*g_msgDialogFormatLetter)(wchar_t letter);

#endif
