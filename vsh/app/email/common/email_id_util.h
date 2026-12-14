/*
 * Email account/PSID persistence checks (ux0:email/app/email_id.dat,
 * Email_PSN_Account, and SHA-1(OpenPSID) Email_PSID).
 */
#ifndef VSH_APP_EMAIL_COMMON_EMAIL_ID_UTIL_H
#define VSH_APP_EMAIL_COMMON_EMAIL_ID_UTIL_H

#include <scetypes.h>
#include <std/string>
#include <vsh/app/common/include/ini_file_processor/ini_file_processor.h>

struct EmailIdIniFile {
	char path[256];
	bool isOpen;
	IniFileProcessor *processor;
	IniAllocatorOps *allocator;
};

int emailIdIniInit(EmailIdIniFile *ctx, const char *path);
int emailGetOpenPsIdHash(paf::string *outHex);
bool emailIsMemoryCardMounted(void);
bool emailExistsFile(const char *path);
int emailReadPsnAccountId(SceUInt64 *outAccountId);
int emailCheckPsnAccountId(int *outStatus);
int emailReadPsId(paf::string *outPsId);
int emailCheckPsId(int *outStatus);

#endif /* VSH_APP_EMAIL_COMMON_EMAIL_ID_UTIL_H */
