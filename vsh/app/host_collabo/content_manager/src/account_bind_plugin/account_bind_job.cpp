/*
 * account_bind_job.cpp: Password-verification and account-binding jobs for
 * SceContentManager account_bind_plugin.
 * Sony path: vsh/app/common/src/host_collabo/account_link_checker/bind_job.cpp
 * 3.650.011-TOOL: 0x81015C36..0x8101681A
 */
#include <stddef.h>
#include <scetypes.h>
#include <appmgr.h>
#include <kernel/regmgr.h>
#include <libkernel/libkernel.h>
#include <job/job.h>
#include <thread/thread.h>
#include <std/string.h>

#include "account_bind_plugin.h"

void bindJobEnqueue(paf::job::JobItem *jobItem);
extern "C" {
int SceNpManager_6CDB2AEC(const char *signInId, const char *password, SceUInt64 *accountId);
int sceShellUtilRegisterEventHandler(void (*handler)(int, int, int, void *), void *userData);
int sceShellUtilLock(int type);
int sceShellUtilUnlock(int type);
int MTPR3CheckPassword(const void *cred, bool *matched);
int MTPR3RequestSignIn(const void *cred, int *outError, void *outInfo);
int MTPR3SetAccountId(const void *accountIdBytes);
}

#define SHELL_UTIL_LOCK_TYPE_PS_BTN	1

#define AB_BIND_MODE_SIGN_UP		1
#define AB_BIND_MODE_SIGN_IN		2

#define AB_REGION_CHINA			13

#define AB_MTP_ERROR_HOST_NET_MIN	((int)0x80540016)
#define AB_MTP_ERROR_HOST_NET_MAX	((int)0x80540019)
#define AB_MTP_ERROR_AUTH_FAILED	((int)0x80540033)

#define AB_JOB_RESULT_OK		0
#define AB_JOB_RESULT_WRONG_PASSWORD	(-1)
#define AB_JOB_RESULT_CONNECTION_ERROR	(-2)
#define AB_JOB_RESULT_BIND_ERROR	(-3)
#define AB_JOB_RESULT_PSN_ERROR		(-4)
#define AB_JOB_RESULT_INVALID_COUNTRY	(-5)

struct BindCredential {
	char signInId[65];
	char password[31];
};

struct BindRemoteAccountInfo {
	SceUInt64 accountId;
	char countryCode[16];
	char langCode[16];
	SceInt16 birthYear;
	SceInt8 birthMonth;
	SceInt8 birthDay;
};

static const char *kBindJobSourcePath =
	"W:\\Build\\" CM_BUILD_ID
	"\\vsh\\app\\common\\src\\host_collabo\\account_link_checker\\bind_job.cpp";

static inline __attribute__((always_inline)) const char *bindBasename(const char *path)
{
	return CM_BASENAME(path);
}

static AccountBindJobParam s_bindJobParam;
static AccountBindJobCallback s_bindJobCallback = NULL;
static void *s_bindJobUserData = NULL;

static int copyAccountInfo(void)
{
	RegMgrKeyInfo keys[5];

	keys[0].size = sizeof(RegMgrKeyInfo);
	keys[0].name = "country";
	keys[0].type = 1;
	keys[0].valueSize = 3;
	keys[0].data = s_bindJobParam.countryCode;

	keys[1].size = sizeof(RegMgrKeyInfo);
	keys[1].name = "lang";
	keys[1].type = 1;
	keys[1].valueSize = 6;
	keys[1].data = s_bindJobParam.langCode;

	keys[2].size = sizeof(RegMgrKeyInfo);
	keys[2].name = "yob";
	keys[2].type = 0;
	keys[2].valueSize = 4;
	keys[2].value = s_bindJobParam.birthYear;

	keys[3].size = sizeof(RegMgrKeyInfo);
	keys[3].name = "mob";
	keys[3].type = 0;
	keys[3].valueSize = 4;
	keys[3].value = s_bindJobParam.birthMonth;

	keys[4].size = sizeof(RegMgrKeyInfo);
	keys[4].name = "dob";
	keys[4].type = 0;
	keys[4].valueSize = 4;
	keys[4].value = s_bindJobParam.birthDay;

	int ret = sceRegMgrSetKeys("/CONFIG/NP", keys, 5);
	if (ret != 0) {
		sceClibPrintf("%s %s():%d ", bindBasename(kBindJobSourcePath),
			      "copyAccountInfo", 556);
		sceClibPrintf("sceRegMgrSetKeys() failed %X.\n", ret);
		return ret;
	}

	char signInId[65];
	sce_paf_memset(signInId, 0, sizeof(signInId));
	sce_paf_strncpy(signInId, s_bindJobParam.signInId, sizeof(signInId));
	SceUInt64 accountId = s_bindJobParam.accountId;
	ret = SceNpManager_6CDB2AEC(signInId, NULL, &accountId);
	if (ret < 0) {
		sceClibPrintf("%s %s():%d ", bindBasename(kBindJobSourcePath),
			      "copyAccountInfo", 569);
		sceClibPrintf("sceNpManagerSetCredentialIntoRegistry() failed %X.\n", ret);
		return ret;
	}
	return 0;
}

static inline __attribute__((always_inline)) void enqueueBindStep(int step);
static void onShellUtilLockEvent(int result, int event, int param, void *userData);
static void onShellUtilLockReady(void *userData);

class BindJobBase : public paf::job::JobItem {
public:
	explicit BindJobBase(int step)
		: paf::job::JobItem("BindJob", NULL), m_step(step), m_errorCode(0)
	{
	}

	virtual ~BindJobBase() {}
	virtual int Run() { return 0; }
	virtual void Finish(int result);

protected:
	int m_step;
	int m_errorCode;
};

void BindJobBase::Finish(int result)
{
	if (IsCanceled())
		return;

	switch (m_step) {
	case 0:
		if (result == 0) {
			sceShellUtilRegisterEventHandler(onShellUtilLockEvent, NULL);
			int ret = sceShellUtilLock(SHELL_UTIL_LOCK_TYPE_PS_BTN);
			if (ret != 0) {
				sceClibPrintf("%s %s():%d ", bindBasename(kBindJobSourcePath),
					      "Finish", 463);
				sceClibPrintf(
					"sceShellUtilLock(SCE_SHELL_UTIL_LOCK_TYPE_PS_BTN) failed %X.\n",
					ret);
				sceShellUtilRegisterEventHandler(NULL, NULL);
				paf::thread::CallQueue::main_thread_callqueue.Enqueue(
					"ShellUtilEventHandler", onShellUtilLockReady, NULL);
			}
			return;
		}
		if (s_bindJobCallback != NULL) {
			AccountBindJobResult res;
			res.status = result;
			res.errorCode = m_errorCode;
			s_bindJobCallback(&res, s_bindJobUserData);
		}
		break;
	case 1:
		if (s_bindJobCallback != NULL) {
			AccountBindJobResult res;
			res.status = result;
			res.errorCode = m_errorCode;
			s_bindJobCallback(&res, s_bindJobUserData);
		}
		break;
	default:
		break;
	}
}

class Ps3BindJob : public BindJobBase {
public:
	explicit Ps3BindJob(int step) : BindJobBase(step) {}
	virtual ~Ps3BindJob() {}
	virtual int Run();
};

int Ps3BindJob::Run()
{
	int status = AB_JOB_RESULT_OK;

	switch (m_step) {
	case 0:
		if (IsCanceled())
			return AB_JOB_RESULT_OK;

		{
			BindCredential cred;
			sce_paf_memset(&cred, 0, sizeof(cred));
			sce_paf_strncpy(cred.signInId, s_bindJobParam.signInId, 64);
			cred.signInId[64] = '\0';
			sce_paf_strncpy(cred.password, s_bindJobParam.password, 30);
			cred.password[30] = '\0';

			bool matched = false;
			int ret = MTPR3CheckPassword(&cred, &matched);
			if (ret != 0) {
				sceClibPrintf("%s %s():%d ", bindBasename(kBindJobSourcePath),
					      "Run", 610);
				sceClibPrintf("MTPR3CheckPassword() failed %X.\n", ret);
				m_errorCode = ret;
				status = AB_JOB_RESULT_CONNECTION_ERROR;
			} else if (!matched) {
				status = AB_JOB_RESULT_WRONG_PASSWORD;
			}
		}
		break;

	case 1:
		if (!IsCanceled()) {
			if (sceRegMgrSrvGetRegion() == AB_REGION_CHINA &&
			    sce_paf_strncmp(s_bindJobParam.countryCode, "cn", 3) != 0) {
				sceShellUtilUnlock(SHELL_UTIL_LOCK_TYPE_PS_BTN);
				return AB_JOB_RESULT_INVALID_COUNTRY;
			}
			int destroyRet = sceAppMgrDestroyAppByName("NPXS10018");
			if (destroyRet != 0) {
				sceClibPrintf("%s %s():%d ", bindBasename(kBindJobSourcePath),
					      "Run", 639);
				sceClibPrintf(
					"sceAppMgrDestroyAppByName(SYSTEM_APP_TITLEID_SIGNUP) failed %X.\n",
					destroyRet);
			}
			int copyRet = copyAccountInfo();
			if (copyRet != 0) {
				status = AB_JOB_RESULT_BIND_ERROR;
				m_errorCode = copyRet;
			}
		}
		sceShellUtilUnlock(SHELL_UTIL_LOCK_TYPE_PS_BTN);
		break;

	default:
		break;
	}

	return status;
}

class PcBindJob : public BindJobBase {
public:
	explicit PcBindJob(int step) : BindJobBase(step) {}
	virtual ~PcBindJob() {}
	virtual int Run();
};

int PcBindJob::Run()
{
	int status = AB_JOB_RESULT_OK;

	switch (m_step) {
	case 0:
		if (IsCanceled())
			return AB_JOB_RESULT_OK;

		{
			int npError = 0;
			BindCredential cred;
			BindRemoteAccountInfo info;
			sce_paf_memset(&cred, 0, sizeof(cred));
			sce_paf_strncpy(cred.signInId, s_bindJobParam.signInId, 64);
			cred.signInId[64] = '\0';
			sce_paf_strncpy(cred.password, s_bindJobParam.password, 30);
			cred.password[30] = '\0';

			int ret = MTPR3RequestSignIn(&cred, &npError, &info);
			if (ret == 0) {
				sce_paf_strncpy(s_bindJobParam.countryCode, info.countryCode, 3);
				s_bindJobParam.countryCode[2] = '\0';
				sce_paf_strncpy(s_bindJobParam.langCode, info.langCode, 6);
				s_bindJobParam.langCode[5] = '\0';
				s_bindJobParam.accountId = info.accountId;
				s_bindJobParam.birthYear = info.birthYear;
				s_bindJobParam.birthMonth = info.birthMonth;
				s_bindJobParam.birthDay = info.birthDay;
			} else if (ret == AB_MTP_ERROR_AUTH_FAILED) {
				m_errorCode = npError;
				status = AB_JOB_RESULT_WRONG_PASSWORD;
			} else {
				switch (ret) {
				case AB_MTP_ERROR_HOST_NET_MIN:
				case AB_MTP_ERROR_HOST_NET_MIN + 1:
				case AB_MTP_ERROR_HOST_NET_MIN + 2:
				case AB_MTP_ERROR_HOST_NET_MAX:
					sceClibPrintf("%s %s():%d ",
						      bindBasename(kBindJobSourcePath), "Run", 710);
					sceClibPrintf("MTPR3RequestSignIn() HOST NETWORK ERROR %X.\n",
						      ret);
					status = AB_JOB_RESULT_PSN_ERROR;
					break;
				default:
					sceClibPrintf("%s %s():%d ",
						      bindBasename(kBindJobSourcePath), "Run", 717);
					sceClibPrintf("MTPR3RequestSignIn() failed %X.\n", ret);
					status = AB_JOB_RESULT_CONNECTION_ERROR;
					break;
				}
				m_errorCode = ret;
			}
		}
		break;

	case 1:
		if (!IsCanceled()) {
			if (sceRegMgrSrvGetRegion() == AB_REGION_CHINA &&
			    sce_paf_strncmp(s_bindJobParam.countryCode, "cn", 3) != 0) {
				sceShellUtilUnlock(SHELL_UTIL_LOCK_TYPE_PS_BTN);
				return AB_JOB_RESULT_INVALID_COUNTRY;
			}
			int destroyRet = sceAppMgrDestroyAppByName("NPXS10018");
			if (destroyRet != 0) {
				sceClibPrintf("%s %s():%d ", bindBasename(kBindJobSourcePath),
					      "Run", 740);
				sceClibPrintf(
					"sceAppMgrDestroyAppByName(SYSTEM_APP_TITLEID_SIGNUP) failed %X.\n",
					destroyRet);
			}
			int copyRet = copyAccountInfo();
			if (copyRet != 0) {
				status = AB_JOB_RESULT_BIND_ERROR;
				m_errorCode = copyRet;
			} else {
				SceUInt8 accountIdBytes[8];
				sce_paf_memcpy(accountIdBytes, &s_bindJobParam.accountId, 8);
				int setRet = MTPR3SetAccountId(accountIdBytes);
				if (setRet != 0) {
					sceClibPrintf("%s %s():%d ",
						      bindBasename(kBindJobSourcePath), "Run", 757);
					sceClibPrintf("MTPR3SetAccountId() failed %X.\n", 0);
					m_errorCode = setRet;
					status = AB_JOB_RESULT_CONNECTION_ERROR;
				}
			}
		}
		sceShellUtilUnlock(SHELL_UTIL_LOCK_TYPE_PS_BTN);
		break;

	default:
		break;
	}

	return status;
}

static inline __attribute__((always_inline)) void enqueueBindStep(int step)
{
	paf::job::JobItem *job = NULL;
	switch (s_bindJobParam.mode) {
	case AB_BIND_MODE_SIGN_UP:
		job = new Ps3BindJob(step);
		break;
	case AB_BIND_MODE_SIGN_IN:
		job = new PcBindJob(step);
		break;
	default:
		return;
	}

	if (job != NULL)
		bindJobEnqueue(job);
}

static void onShellUtilLockReady(void *userData)
{
	(void)userData;
	enqueueBindStep(1);
}

static void onShellUtilLockEvent(int result, int event, int param, void *userData)
{
	(void)result;
	(void)param;
	if (event == 1) {
		sceShellUtilRegisterEventHandler(NULL, NULL);
		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			"ShellUtilEventHandler", onShellUtilLockReady, userData);
	}
}

AccountBindJobResult::AccountBindJobResult() : status(0), errorCode(0)
{
}

void AccountBindStartBindJob(const AccountBindJobParam *param, AccountBindJobCallback callback,
			     void *userData)
{
	s_bindJobParam = *param;
	s_bindJobCallback = callback;
	s_bindJobUserData = userData;
	enqueueBindStep(0);
}

void AccountBindJobParamReset(AccountBindJobParam *param, int mode)
{
	param->mode = mode;
	param->accountId = 0;
	sce_paf_memset(param->signInId, 0, sizeof(param->signInId));
	sce_paf_memset(param->password, 0, sizeof(param->password));
	sce_paf_memset(param->countryCode, 0, sizeof(param->countryCode));
	sce_paf_memset(param->langCode, 0, sizeof(param->langCode));
	param->birthYear = 0;
	param->birthMonth = 0;
	param->birthDay = 0;
}

void AccountBindJobParamSetHostAccount(AccountBindJobParam *param,
				       const AccountBindHostAccount *hostAccount,
				       const char *password)
{
	param->accountId = hostAccount->accountId;
	sce_paf_strncpy(param->signInId, hostAccount->signInId, 65);
	param->signInId[64] = '\0';
	sce_paf_strncpy(param->password, password, 31);
	param->password[30] = '\0';
	sce_paf_strncpy(param->countryCode, hostAccount->countryCode, 3);
	param->countryCode[2] = '\0';
	sce_paf_strncpy(param->langCode, hostAccount->langCode, 6);
	param->langCode[5] = '\0';
	param->birthYear = hostAccount->birthYear;
	param->birthMonth = hostAccount->birthMonth;
	param->birthDay = hostAccount->birthDay;
}

void AccountBindJobParamSetCredentials(AccountBindJobParam *param, const char *signInId,
				       const char *password)
{
	sce_paf_strncpy(param->signInId, signInId, 65);
	param->signInId[64] = '\0';
	sce_paf_strncpy(param->password, password, 31);
	param->password[30] = '\0';
}
