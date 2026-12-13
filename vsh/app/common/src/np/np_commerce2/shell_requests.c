/*
 * SceNpCommerce2: the requests that go to the shell's store service. The request of an operation
 * gets the structure its slot's type sends, filled from the arguments, and hands it to the slot.
 */

#include "np_commerce2_internal.h"

#define NP_COMMERCE2_SHELL_REQUEST_BEGIN							\
	NpCommerce2Context *ctx = NULL;								\
	NpCommerce2Request *req = NULL;								\
	int ret;										\
												\
	ret = npCommerce2GetContext(&g_tableLock, reqId >> 16, &ctx, 1);			\
	if (ret >= 0)										\
		ret = npCommerce2GetRequest(&g_tableLock, reqId, &req);				\
	if (ret >= 0) {

#define NP_COMMERCE2_SHELL_REQUEST_END								\
	}											\
	if (req != NULL) {									\
		if ((req->flags & NP_COMMERCE2_REQUEST_FLAG_ABORTED) != 0)			\
			ret = SCE_NP_COMMERCE2_ERROR_ABORTED;					\
		npCommerce2ReleaseRequest(&g_tableLock, req);					\
	}											\
	if (ctx != NULL)									\
		npCommerce2ReleaseContext(&g_tableLock, ctx);					\
	return ret;

/* two names of 256 characters */
int npCommerce2StartBindAccount(SceUInt32 reqId, const char *username, const char *password)
{
	NpCommerce2ShellRequestNames request;

	NP_COMMERCE2_SHELL_REQUEST_BEGIN
	sceClibMemset(&request, 0, sizeof(request));
	request.size = sizeof(request);
	if (username != NULL) {
		sceClibStrncpy(request.first, username, 0x100);
		request.first[255] = '\0';
	}
	if (password != NULL) {
		sceClibStrncpy(request.second, password, 0x100);
		request.second[255] = '\0';
	}
	ret = npCommerce2StartShellSlot_810184BC(req->shellSlot, &request);
	NP_COMMERCE2_SHELL_REQUEST_END
}

/* two codes of three characters and four numbers */
int npCommerce2StartStartReg(SceUInt32 reqId, const char *country, const char *language, int birthYear, int birthMonth, int birthDay, int usePsnEntity)
{
	NpCommerce2ShellRequestCodes request;

	NP_COMMERCE2_SHELL_REQUEST_BEGIN
	sceClibMemset(&request, 0, 0x1c);
	request.size = 0x1c;
	sceClibStrncpy(request.first, country, 4);
	request.first[3] = '\0';
	sceClibStrncpy(request.second, language, 4);
	request.second[3] = '\0';
	request.values[0] = birthYear;
	request.values[1] = birthMonth;
	request.values[2] = birthDay;
	request.values[3] = usePsnEntity;
	ret = npCommerce2StartShellSlot_810184B4(req->shellSlot, &request);
	NP_COMMERCE2_SHELL_REQUEST_END
}

/* a number and two names, to the slot type of the context's mode */
int npCommerce2StartAuthenticate(SceUInt32 reqId, int useExplicitCreds, const char *username, const char *password, int usePsnEntity)
{
	NpCommerce2ShellRequestPair request;
	int mode;

	NP_COMMERCE2_SHELL_REQUEST_BEGIN
	sceClibMemset(&request, 0, sizeof(request));
	request.size = sizeof(request);
	request.value = useExplicitCreds;
	if (username != NULL) {
		sceClibStrncpy(request.first, username, 0x100);
		request.first[255] = '\0';
	}
	if (password != NULL) {
		sceClibStrncpy(request.second, password, 0x100);
		request.second[255] = '\0';
	}
	request.last = usePsnEntity;
	mode = ctx->mode;
	if (mode == 8)
		ret = npCommerce2StartShellSlot_810184A4(req->shellSlot, &request);
	else if (mode == 7)
		ret = npCommerce2StartShellSlot_810184AC(req->shellSlot, &request);
	else
		ret = npCommerce2StartShellSlot_8101849C(req->shellSlot, &request);
	NP_COMMERCE2_SHELL_REQUEST_END
}

/* a text of 256 characters and three numbers */
int npCommerce2StartVerifyDob(SceUInt32 reqId, const char *loginName, int birthYear, int birthMonth, int birthDay)
{
	NpCommerce2ShellRequestText request;

	NP_COMMERCE2_SHELL_REQUEST_BEGIN
	sceClibMemset(&request, 0, sizeof(request));
	request.size = sizeof(request);
	if (loginName != NULL) {
		sceClibStrncpy(request.text, loginName, 0x100);
		request.text[255] = '\0';
	}
	request.values[0] = birthYear;
	request.values[1] = birthMonth;
	request.values[2] = birthDay;
	ret = npCommerce2StartShellSlot_810184C4(req->shellSlot, &request);
	NP_COMMERCE2_SHELL_REQUEST_END
}

/* two codes of three characters and three numbers */
int npCommerce2StartCrGuestSess(SceUInt32 reqId, const char *country, const char *language, int birthYear, int birthMonth, int birthDay)
{
	NpCommerce2ShellRequestCodes request;

	NP_COMMERCE2_SHELL_REQUEST_BEGIN
	sceClibMemset(&request, 0, 0x18);
	request.size = 0x18;
	sceClibStrncpy(request.first, country, 4);
	request.first[3] = '\0';
	sceClibStrncpy(request.second, language, 4);
	request.second[3] = '\0';
	request.values[0] = birthYear;
	request.values[1] = birthMonth;
	request.values[2] = birthDay;
	ret = npCommerce2StartShellSlot_81018494(req->shellSlot, &request);
	NP_COMMERCE2_SHELL_REQUEST_END
}

/* a text of 256 characters */
int npCommerce2StartSendEmailVer(SceUInt32 reqId, const char *username)
{
	NpCommerce2ShellRequestOne request;

	NP_COMMERCE2_SHELL_REQUEST_BEGIN
	sceClibMemset(&request, 0, sizeof(request));
	request.size = sizeof(request);
	sceClibStrncpy(request.text, username, 0x100);
	request.text[255] = '\0';
	ret = npCommerce2StartShellSlot_810184CC(req->shellSlot, &request);
	NP_COMMERCE2_SHELL_REQUEST_END
}
