/*
 * signup_reg.cpp: PowerTickGuard, RegMgr preferences/account tasks,
 * ShellUtil power/button lock (SceSignupPS), common SE, and TaskManager
 * (0x81032ed8..0x810336b0).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <framework.h>
#include <job/job.h>
#include <kernel/regmgr.h>
#include <shell_util.h>
#include <std/string.h>
#include <thread/thread.h>
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_account_models.h"

extern "C" {
int sceKernelPowerTick(int type);
int32_t sceShellUtilInitEvents(int32_t version);
int32_t SceShellUtil_5C5373B9(void);
int32_t SceNpManager_B24FC028(int32_t *outFlag);
int32_t SceNpManager_ED12AF16(const char *signInId, const char *password,
			      const uint64_t *accountId, const char *onlineId);
}

using namespace paf;
using namespace paf::common;
using namespace paf::job;
using namespace paf::thread;

#define REGMGR_DATE_FORMAT_PARAM_ID	558966
#define SHELL_UTIL_EVENT_UNLOCK_RESULT	static_cast<int32_t>(0x80101807)
#define SHELL_UTIL_LOCK_FLAGS		0x11 /* PS_BTN | USB_CONNECTION (reg_cex.txt:549) */

static const int32_t s_commonSeIds[6] = { 1, 2, 3, 4, 12, 13 };
static SignupTaskBase *s_activeTask = NULL;

/* ---- PowerTickGuard ---- */

SignupPowerTickGuard::SignupPowerTickGuard() : m_registered(false)
{
}

SignupPowerTickGuard::~SignupPowerTickGuard()
{
	if (m_registered) {
		MainThreadCallList::Unregister(OnTick, this);
		m_registered = false;
	}
}

void SignupPowerTickGuard::Enable()
{
	if (!m_registered) {
		m_registered = true;
		MainThreadCallList::Register(OnTick, this);
	}
}

void SignupPowerTickGuard::Disable()
{
	if (m_registered) {
		MainThreadCallList::Unregister(OnTick, this);
		m_registered = false;
	}
}

void SignupPowerTickGuard::OnTick(void *userData)
{
	(void)userData;
	sceKernelPowerTick(1);
}

/* ---- TaskBase, JobTask, TaskManager ---- */

SignupTaskBase::SignupTaskBase(Callback1<int32_t> *callback) : m_callback(callback)
{
}

SignupTaskBase::~SignupTaskBase()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
}

void SignupTaskBase::Complete(int32_t result)
{
	SignupTaskBase *prev = s_activeTask;
	s_activeTask = NULL;
	OnComplete(result);
	if (prev != NULL)
		delete prev;
}

void SignupTaskBase::OnComplete(int32_t result)
{
	if (m_callback != NULL) {
		Callback1<int32_t> *cb = m_callback;
		m_callback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

SignupJobTask::SignupJobTask(JobQueue *queue, Callback1<int32_t> *callback, const char *name)
	: SignupTaskBase(callback), JobItem(name, NULL), m_jobQueue(queue)
{
}

SignupJobTask::~SignupJobTask()
{
}

void SignupJobTask::Start()
{
	SharedPtr<JobItem> item(this);
	m_jobQueue->Enqueue(item);
}

void SignupJobTask::Abort()
{
	Cancel();
}

void SignupJobTask::Complete(int32_t result)
{
	s_activeTask = NULL;
	OnComplete(result);
}

void SignupJobTask::Finish(int32_t result)
{
	if (IsCanceled())
		result = -1;
	Complete(result);
}

void SignupShellUtilInitEvents()
{
	sceShellUtilInitEvents(0);
}

void SignupShellUtilTermEvents()
{
	SceShellUtil_5C5373B9();
}

void SignupPlayCommonSE(int32_t index, float volume)
{
	if (index >= 0 && index < 6)
		Framework::Instance()->PlayCommonSE(s_commonSeIds[index], volume, false);
}

bool SignupTaskIsRunning()
{
	return s_activeTask != NULL;
}

void SignupTaskCancel()
{
	if (s_activeTask != NULL)
		s_activeTask->Abort();
}

void SignupTaskStart(SignupTaskBase *task)
{
	if (task == NULL)
		return;

	if (s_activeTask != NULL) {
		task->OnComplete(SIGNUP_ERROR_BUSY);
		delete task;
		return;
	}

	s_activeTask = task;
	task->Start();
}

/* ---- SignupShellUtilLock (SceSignupPS) ---- */

static void SignupPowerEventHandler(int result, int eventFlag,
				    int param, void *userArg)
{
	(void)eventFlag;
	(void)param;
	SignupShellUtilLock *lock = static_cast<SignupShellUtilLock *>(userArg);
	if (result == SHELL_UTIL_EVENT_UNLOCK_RESULT) {
		result = sceShellUtilLock(SHELL_UTIL_LOCK_FLAGS);
		if (result >= 0)
			return;
	}
	lock->m_eventResult = result;
	lock->m_cond.Notify();
}

SignupShellUtilLock::SignupShellUtilLock()
	: m_mutex("SceSignupPS", 0), m_cond(m_mutex, "SceSignupPS", 0), m_eventResult(0)
{
	sceShellUtilRegisterEventHandler(SignupPowerEventHandler, this);
}

SignupShellUtilLock::~SignupShellUtilLock()
{
	sceShellUtilRegisterEventHandler(NULL, NULL);
}

int32_t SignupShellUtilLock::Lock()
{
	int32_t ret = m_mutex.TryLock();
	if (ret > 0)
		return SIGNUP_ERROR_BUSY;
	if (ret < 0)
		return ret;

	m_eventResult = 0;
	ret = sceShellUtilLock(SHELL_UTIL_LOCK_FLAGS);
	if (ret >= 0) {
		ret = m_cond.Wait(0);
		if (ret >= 0)
			ret = m_eventResult;
	}
	m_mutex.Unlock();
	return ret;
}

int32_t SignupShellUtilLock::Unlock()
{
	int32_t ret = m_mutex.TryLock();
	if (ret > 0)
		return SIGNUP_ERROR_BUSY;
	if (ret < 0)
		return ret;

	m_eventResult = 0;
	ret = sceShellUtilUnlock(SHELL_UTIL_LOCK_FLAGS);
	if (ret >= 0) {
		ret = m_cond.Wait(0);
		if (ret >= 0)
			ret = m_eventResult;
	}
	m_mutex.Unlock();
	return ret;
}

/* ---- SignupRegTask & subclasses ---- */

SignupRegTask::SignupRegTask(Callback1<int32_t> *callback)
	: SignupJobTask(SignupGetJobQueue(), callback, "SceSignupReg")
{
}

SignupRegTask::~SignupRegTask()
{
}

int32_t SignupPreferencesTask::Run()
{
	int32_t npFlag = 0;
	int32_t ret = SceNpManager_B24FC028(&npFlag);
	if (ret < 0)
		return ret;

	SignupRegionModel *region = g_signupRegion;
	SignupAccountModel *account = g_signupAccount;

	char country[3];
	char language[6];
	char loginId[65];
	char password[31];

	sce_paf_memset(country, 0, sizeof(country));
	sce_paf_memset(language, 0, sizeof(language));
	sce_paf_memset(loginId, 0, sizeof(loginId));
	sce_paf_memset(password, 0, sizeof(password));

	RegMgrKeyInfo keys[7] = {
		{ sizeof(RegMgrKeyInfo), "country", 1, 3, { 0 } },
		{ sizeof(RegMgrKeyInfo), "lang", 1, 6, { 0 } },
		{ sizeof(RegMgrKeyInfo), "yob", 0, 4, { 0 } },
		{ sizeof(RegMgrKeyInfo), "mob", 0, 4, { 0 } },
		{ sizeof(RegMgrKeyInfo), "dob", 0, 4, { 0 } },
		{ sizeof(RegMgrKeyInfo), "login_id", 1, 65, { 0 } },
		{ sizeof(RegMgrKeyInfo), "password", 1, 31, { 0 } }
	};
	keys[0].data = country;
	keys[1].data = language;
	keys[5].data = loginId;
	keys[6].data = password;

	ret = sceRegMgrGetKeys("/CONFIG/NP", keys, 7);
	if (ret < 0)
		return ret;

	int32_t regFormat = 0;
	ret = sceRegMgrSystemParamGetInt(REGMGR_DATE_FORMAT_PARAM_ID, &regFormat);
	if (ret < 0)
		return ret;

	region->SetCountryByCode(country);
	if (region->m_country.m_selectedIndex < 0)
		region->SetCountryIndex(0);
	region->SetLanguageByCode(language);
	if (region->m_language.m_selectedIndex < 0)
		region->SetLanguageIndex(0);

	SignupBirthDateModel date;
	switch (regFormat) {
	case 1:
		date.m_dateFormat = 2;
		break;
	case 2:
		date.m_dateFormat = 1;
		break;
	default:
		date.m_dateFormat = 0;
		break;
	}

	date.SetYear(keys[2].value);
	date.SetMonth(keys[3].value);
	date.SetDay(keys[4].value);
	region->m_birthDate.CopyFrom(date);

	if (loginId[0] != '\0')
		account->m_login.m_loginId.SetUtf8(loginId);

	if (npFlag == 1) {
		if (password[0] != '\0')
			account->m_login.m_password.SetUtf8(password);
		return SIGNUP_ERR_INTERNAL_PREFS_LOADED;
	}
	return ret;
}

int32_t SignupRegisterAccountTask::Run()
{
	m_lock.Lock();
	sceAppMgrDestroyAppByName("NPXS10026");

	char signInId[65];
	sce_paf_memset(signInId, 0, sizeof(signInId));
	sce_paf_strncpy(signInId, m_signInId.c_str(), 64);

	char password[33];
	sce_paf_memset(password, 0, sizeof(password));
	sce_paf_strncpy(password, m_password.c_str(), 30);

	char onlineId[17];
	sce_paf_memset(onlineId, 0, 16);
	sce_paf_strncpy(onlineId, m_onlineId.c_str(), 16);
	onlineId[16] = '\0';

	uint64_t accountId = m_accountId;
	int32_t ret = SceNpManager_ED12AF16(signInId, password, &accountId, onlineId);
	m_lock.Unlock();
	return ret;
}
