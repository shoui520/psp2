/*
 * nc_signin_jobs.cpp: thin SceNpManager wrappers, NP/privacy async jobs,
 * SigninSubPluginMgr, and SigninPrivacyModel
 * (0x8101665A..0x81017887).
 */
#include "nc_signin_internal.h"

using namespace paf;
using namespace paf::common;

namespace nc_dlg {

/* =========================================================================
 * 18 SceNpManager wrappers (0x8101665A..0x810166ED)
 * ========================================================================= */

int signinNpGetAccountInfo(void *loginId, void *password)
{
	return SceNpManager_DDF30B0E(loginId, password, 0);
}

int signinNpCreateRequest()
{
	return SceNpManager_8D7981D4();
}

int signinNpDeleteRequest(int reqHandle)
{
	return SceNpManager_80036A44(reqHandle);
}

int signinNpAbortRequest(int reqHandle, int flags)
{
	return SceNpManager_29C9B8A5(reqHandle, flags);
}

int signinNpGetTicket(int reqHandle, int flags, int *outRes)
{
	return SceNpManager_7CE94530(reqHandle, flags, outRes);
}

int signinNpIsTicketAvailable()
{
	return SceNpManager_D4180D28();
}

int signinNpValidateCredential(int reqHandle, const char *loginId, const char *password)
{
	return SceNpManager_63EF4853(reqHandle, loginId, password);
}

int signinNpIsSignedIn()
{
	return SceNpManager_A775A452();
}

int signinNpSignOut()
{
	return SceNpManager_1796CD2E();
}

int signinNpGetPrivacyFlags(int *outFlags)
{
	return SceNpManager_4C5D2A19(outFlags);
}

int signinNpSetPrivacyFlags(int flags)
{
	return SceNpManager_0E26EA86(flags);
}

int signinNpGetOnlineState(int *outState)
{
	return SceNpManager_44DF26F5(outState);
}

int signinNpClockInit()
{
	return SceNpManager_27112D01();
}

int signinNpClockTerm()
{
	return SceNpManager_FAEA7A73();
}

int signinNpClockCreateRequest(int *outHandle, int flags)
{
	return SceNpManager_F35CC917(outHandle, flags);
}

int signinNpClockPollStatus(int reqHandle)
{
	return SceNpManager_D1D191FB(reqHandle);
}

int signinNpClockAbortRequest(int reqHandle)
{
	return SceNpManager_EB16514C(reqHandle);
}

int signinNpClockGetResult(int reqHandle, int *outStatus)
{
	return SceNpManager_96534006(reqHandle, outStatus);
}

/* =========================================================================
 * NpGetTicketJob (0x810166F2..0x8101680F)
 * ========================================================================= */

NpGetTicketJob::NpGetTicketJob(SigninJobCb cb, void *arg)
	: job::JobItem("NpGetTicketJob", NULL),
	  m_reqHandle(0),
	  m_cb(cb),
	  m_canceled(false),
	  m_arg(arg)
{
}

NpGetTicketJob::~NpGetTicketJob()
{
	if (m_cb != NULL)
		m_cb = NULL;
	if (m_arg != NULL)
		m_arg = NULL;
	m_reqHandle = 0;
}

void NpGetTicketJob::Cancel()
{
	if (m_reqHandle >= 0) {
		signinNpAbortRequest(m_reqHandle, 0);
		job::JobItem::Cancel();
		m_canceled = true;
	}
}

int NpGetTicketJob::Init()
{
	int handle = signinNpCreateRequest();
	if (handle >= 0)
		m_reqHandle = handle;
	return handle;
}

int32_t NpGetTicketJob::Run()
{
	int outRes = 0;
	return signinNpGetTicket(m_reqHandle, 0, &outRes);
}

void NpGetTicketJob::Finish(int32_t result)
{
	if (m_reqHandle >= 0)
		signinNpDeleteRequest(m_reqHandle);
	if (m_cb != NULL)
		m_cb(result, m_arg);
	m_reqHandle = -1;
	m_canceled = false;
}

/* =========================================================================
 * NpValidateCredentialJob (0x81016810..0x81016A6F)
 * ========================================================================= */

NpValidateCredentialJob::NpValidateCredentialJob(SigninJobCb cb,
						 SigninLoginId loginId,
						 SigninPassword password,
						 void *arg)
	: job::JobItem("NpValidateCredentialJob", NULL),
	  m_reqHandle(0),
	  m_loginId(loginId),
	  m_password(password),
	  m_cb(cb),
	  m_canceled(false),
	  m_arg(arg)
{
}

NpValidateCredentialJob::~NpValidateCredentialJob()
{
	if (m_cb != NULL)
		m_cb = NULL;
	if (m_arg != NULL)
		m_arg = NULL;
	sce_paf_memset(&m_loginId, 0, sizeof(m_loginId));
	sce_paf_memset(&m_password, 0, sizeof(m_password));
	m_reqHandle = 0;
}

void NpValidateCredentialJob::Cancel()
{
	if (m_reqHandle >= 0) {
		signinNpAbortRequest(m_reqHandle, 0);
		job::JobItem::Cancel();
		m_canceled = true;
	}
}

int NpValidateCredentialJob::Init()
{
	int handle = signinNpCreateRequest();
	if (handle >= 0)
		m_reqHandle = handle;
	return handle;
}

int32_t NpValidateCredentialJob::Run()
{
	return signinNpValidateCredential(m_reqHandle, m_loginId.data, m_password.data);
}

void NpValidateCredentialJob::Finish(int32_t result)
{
	if (m_reqHandle >= 0)
		signinNpDeleteRequest(m_reqHandle);
	if (m_cb != NULL)
		m_cb(result, m_arg);
	m_reqHandle = -1;
	m_canceled = false;
}

/* =========================================================================
 * NpUpdateSecureClockJob (0x81016A70..0x81016BEB)
 * ========================================================================= */

NpUpdateSecureClockJob::NpUpdateSecureClockJob(SigninJobCb cb, void *arg)
	: job::JobItem("NpUpdateSecureClockJob", NULL),
	  m_cb(cb),
	  m_reqHandle(0),
	  m_arg(arg)
{
}

NpUpdateSecureClockJob::~NpUpdateSecureClockJob()
{
	if (m_cb != NULL)
		m_cb = NULL;
	if (m_arg != NULL)
		m_arg = NULL;
	m_reqHandle = 0;
}

void NpUpdateSecureClockJob::Cancel()
{
	if (m_reqHandle >= 0) {
		signinNpClockAbortRequest(m_reqHandle);
		job::JobItem::Cancel();
	}
}

int NpUpdateSecureClockJob::Init()
{
	int ret = signinNpClockInit();
	if (ret == 0) {
		ret = signinNpClockCreateRequest(&m_reqHandle, 96);
		if (ret != 0)
			signinNpClockTerm();
	}
	return ret;
}

int32_t NpUpdateSecureClockJob::Run()
{
	unsigned int status = 0;
	while (!IsCanceled()) {
		status = static_cast<unsigned int>(signinNpClockPollStatus(m_reqHandle));
		if (status > 1u)
			break;
		paf::thread::Sleep(100);
	}
	return static_cast<int32_t>(status);
}

void NpUpdateSecureClockJob::Finish(int32_t result)
{
	int outStatus = 0;
	if (result >= 0) {
		signinNpClockGetResult(m_reqHandle, &outStatus);
		if (outStatus >= 0) {
			outStatus = signinNpClockTerm();
		} else {
			signinNpClockTerm();
			if (IsCanceled())
				outStatus = 0;
		}
		if (m_cb != NULL)
			m_cb(outStatus, m_arg);
	} else {
		outStatus = signinNpClockTerm();
		if (m_cb != NULL)
			m_cb(result, m_arg);
	}
	m_reqHandle = -1;
}

/* =========================================================================
 * FriendListPrivacyJobBase / Get / Set (0x81016BEC..0x81016E23)
 * ========================================================================= */

void FriendListPrivacyJobBase::Cancel()
{
	job::JobItem::Cancel();
	if (m_ctxId >= 0) {
		SceNpFriendPrivacyLevel_75AD3F62(m_ctxId);
		m_canceled = true;
	}
}

int32_t FriendListPrivacyJobBase::Run()
{
	int ret = SceNpFriendPrivacyLevel_553802EA(&m_ctxId);
	if (ret >= 0) {
		ret = NC_ERR_SIGNIN_EXT_CANCELED;
		if (!IsCanceled())
			ret = Execute();
	}
	if (m_ctxId >= 0)
		SceNpFriendPrivacyLevel_0DBE63D7(m_ctxId);
	return ret;
}

void FriendListPrivacyJobBase::Finish(int32_t result)
{
	if (m_cb != NULL)
		m_cb(result, m_arg);
	m_canceled = false;
}

GetFriendListPrivacyJob::GetFriendListPrivacyJob(SigninJobCb cb, void *arg)
	: FriendListPrivacyJobBase("FriendListPrivacyJobItem", cb, arg)
{
}

GetFriendListPrivacyJob::~GetFriendListPrivacyJob()
{
}

void GetFriendListPrivacyJob::Finish(int32_t result)
{
	int outVal = result;
	if (result == 0)
		outVal = m_level;
	if (m_cb != NULL)
		m_cb(outVal, m_arg);
	m_canceled = false;
}

int32_t GetFriendListPrivacyJob::Execute()
{
	return SceNpFriendPrivacyLevel_0FCF5624(m_ctxId, &m_level);
}

SetFriendListPrivacyJob::SetFriendListPrivacyJob(int level, SigninJobCb cb, void *arg)
	: FriendListPrivacyJobBase("FriendListPrivacyJobItem", cb, arg),
	  m_level(level)
{
}

SetFriendListPrivacyJob::~SetFriendListPrivacyJob()
{
}

int32_t SetFriendListPrivacyJob::Execute()
{
	return SceNpFriendPrivacyLevel_FC331519(m_ctxId, m_level);
}

/* =========================================================================
 * ActivityPrivacyJobBase / Get / Set (0x81016E24..0x810170CF)
 * ========================================================================= */

void ActivityPrivacyJobBase::Cancel()
{
	job::JobItem::Cancel();
	if (m_ctxId != 0 && m_started) {
		SceNpActivityNet_35B49CA4(m_ctxId);
		m_canceled = true;
	}
}

int32_t ActivityPrivacyJobBase::Run()
{
	int ret = SceNpActivityNet_F8049E41(&m_ctxId);
	if (ret >= 0) {
		ret = SceNpActivityNet_BE4CC2D1(m_ctxId, 1);
		if (ret >= 0) {
			m_started = true;
			ret = NC_ERR_SIGNIN_EXT_CANCELED;
			if (!IsCanceled())
				ret = Execute();
		}
	}
	if (m_started) {
		m_started = false;
		SceNpActivityNet_F3586055(m_ctxId);
	}
	if (m_ctxId != 0) {
		SceNpActivityNet_72346DA7(m_ctxId);
		m_ctxId = 0;
	}
	return ret;
}

void ActivityPrivacyJobBase::Finish(int32_t result)
{
	if (m_cb != NULL)
		m_cb(result, m_arg);
	m_canceled = false;
}

GetActivityPrivacyJob::GetActivityPrivacyJob(SigninJobCb cb, void *arg)
	: ActivityPrivacyJobBase("ActivityPrivacyJobItem", cb, arg)
{
}

GetActivityPrivacyJob::~GetActivityPrivacyJob()
{
}

void GetActivityPrivacyJob::Finish(int32_t result)
{
	int outVal = result;
	if (result == 0)
		outVal = m_level;
	if (m_cb != NULL)
		m_cb(outVal, m_arg);
	m_canceled = false;
}

int32_t GetActivityPrivacyJob::Execute()
{
	int level = 0;
	int ret = SceNpActivityNet_48B5F8B3(m_ctxId, 0, &level);
	if (ret == 0)
		m_level = level;
	return ret;
}

SetActivityPrivacyJob::SetActivityPrivacyJob(int level, SigninJobCb cb, void *arg)
	: ActivityPrivacyJobBase("ActivityPrivacyJobItem", cb, arg),
	  m_level(level)
{
}

SetActivityPrivacyJob::~SetActivityPrivacyJob()
{
}

int32_t SetActivityPrivacyJob::Execute()
{
	int levels[2];
	levels[0] = m_level;
	levels[1] = m_level;
	return SceNpActivityNet_42CFC0DE(m_ctxId, 0, levels);
}

/* =========================================================================
 * SigninSubPluginMgr (0x810170D0..0x81017803)
 * ========================================================================= */

SigninSubPluginMgr::SigninSubPluginMgr()
	: m_reqMode(0),
	  m_result(0),
	  m_signinExtState(0),
	  m_sysUpChkState(0),
	  m_cleared1(0),
	  m_isPreCheck(false),
	  m_cb(NULL),
	  m_arg(NULL)
{
}

SigninSubPluginMgr::~SigninSubPluginMgr()
{
	m_reqMode = 0;
	m_result = 0;
	m_cb = NULL;
	m_arg = NULL;
}

void SigninSubPluginMgr::LaunchSigninExt(int extMode)
{
	Plugin::InitParam initParam;
	initParam.name = "signin_ext_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/signin_ext_plugin.rco";
	initParam.caller_name = "__main__";
	initParam.set_param_func = SigninExtSetParam;
	initParam.init_func = SigninExtInit;
	initParam.start_func = SigninExtStart;
	initParam.stop_func = SigninExtStop;
	initParam.exit_func = SigninExtExit;
	initParam.notify_callback = OnSigninExtNotify;
	initParam.unload_callback = OnSubPluginUnloaded;
	initParam.param = this;
	initParam.draw_priority = 80;

	initParam.arguments[paf::string("mode")] = Plugin::Argument(extMode);
	initParam.arguments[paf::string("id")] =
		Plugin::Argument(static_cast<int>(reinterpret_cast<uintptr_t>(m_loginIdBuf)));
	initParam.arguments[paf::string("pw")] =
		Plugin::Argument(static_cast<int>(reinterpret_cast<uintptr_t>(m_passwordBuf)));

	Plugin::LoadAsync(initParam, OnSigninExtLoaded, 0);
	m_signinExtState = 1;
}

void SigninSubPluginMgr::LaunchSysUpChk(int reqMode, bool isPreCheck)
{
	ShellSysupchkParam param;
	param.caller = "__main__";
	param.callback = isPreCheck ? OnSysUpChkPreCheckNotify : OnSysUpChkNotify;
	param.reserved = reinterpret_cast<void *>(OnSubPluginUnloaded);
	param.arg = this;
	param.checkMode = (reqMode == 6) ? 1 : 2;
	param.dialogMode = isPreCheck ? 1 : 3;
	param.launchMode = 1;
	param.acceptedFlag = 1;
	if (m_cleared1 == 1)
		param.npDownloadOpt = 1;
	if (isPreCheck)
		param.npDownloadOpt = 2;
	if (reqMode == 4)
		param.npCacheOpt = 1;
	else
		param.npCacheOpt = (reqMode == 5) ? 2 : 1;

	ShellSysupchkInitParam initParam;
	initParam.SetParam(param);
	initParam.Load(OnSysUpChkLoaded, 0);
	m_sysUpChkState = 1;
}

int SigninSubPluginMgr::StartSubPlugin(int reqMode, SceInt16 cleared1, bool isPreCheck,
				       const paf::wstring &loginId,
				       const paf::wstring &password,
				       SigninJobCb cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_cb = cb;
	m_arg = arg;
	m_reqMode = reqMode;
	m_cleared1 = cleared1;
	m_isPreCheck = isPreCheck;

	if (reqMode == 4 || reqMode == 5 || reqMode == 6) {
		m_sysUpChkState = 0;
		LaunchSysUpChk(reqMode, isPreCheck);
		return 0;
	}

	m_signinExtState = 0;
	sce_paf_memset(m_loginIdBuf, 0, sizeof(m_loginIdBuf));
	sce_paf_memset(m_passwordBuf, 0, 0x3Eu);

	if (loginId.size() != 0) {
		EncodedString enc;
		ScePafMisc_7709D1B2(&enc, loginId, 2);
		sce_paf_wcsncpy(m_loginIdBuf, ScePafMisc_53948F03(&enc), 63);
		ScePafMisc_B45A7521(&enc);
	}
	if (password.size() != 0) {
		EncodedString enc;
		ScePafMisc_7709D1B2(&enc, password, 2);
		sce_paf_wcsncpy(m_passwordBuf, ScePafMisc_53948F03(&enc), 30);
		ScePafMisc_B45A7521(&enc);
	}

	if (m_reqMode == 1) {
		LaunchSigninExt(1);
		return 0;
	}
	switch (m_reqMode) {
	case 3:
		LaunchSigninExt(0);
		return 0;
	case 2:
		LaunchSigninExt(2);
		return 0;
	case 7:
		LaunchSigninExt(3);
		return 0;
	default:
		return -1;
	}
}

void SigninSubPluginMgr::UnloadCurrent()
{
	if (m_reqMode == 4 || m_reqMode == 5 || m_reqMode == 6) {
		if (Plugin::Find("sysupchk_plugin") != NULL) {
			Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
			m_sysUpChkState = 4;
		} else if (m_sysUpChkState == 1) {
			m_sysUpChkState = 3;
		}
	} else if (m_reqMode == 1 || m_reqMode == 2 || m_reqMode == 3 || m_reqMode == 7) {
		if (Plugin::Find("signin_ext_plugin") != NULL) {
			Plugin::UnloadAsync("signin_ext_plugin", NULL, 0);
			m_signinExtState = 4;
		} else if (m_signinExtState == 1) {
			m_signinExtState = 3;
		}
	}
}

int SigninSubPluginMgr::AbortSysUpChk()
{
	if (m_reqMode == 4 || m_reqMode == 5 || m_reqMode == 6) {
		if (Plugin::Find("sysupchk_plugin") != NULL) {
			Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
			m_sysUpChkState = 4;
		} else if (m_sysUpChkState == 1) {
			m_sysUpChkState = 3;
		}
		m_result = 1;
		return 0;
	}
	return -1;
}

int SigninSubPluginMgr::GetCurrentState()
{
	if (m_reqMode == 4 || m_reqMode == 5 || m_reqMode == 6)
		return m_sysUpChkState;
	if (m_reqMode == 1 || m_reqMode == 2 || m_reqMode == 3 || m_reqMode == 7)
		return m_signinExtState;
	return 0;
}

void SigninSubPluginMgr::OnSigninExtNotify(int result, void *arg)
{
	SigninSubPluginMgr *self = static_cast<SigninSubPluginMgr *>(arg);
	if (self != NULL)
		self->m_result = result;
	Plugin::UnloadAsync("signin_ext_plugin", NULL, 0);
	self->m_signinExtState = 4;
}

void SigninSubPluginMgr::OnSysUpChkLoaded(Plugin *plugin)
{
	SigninSubPluginMgr *self = static_cast<SigninSubPluginMgr *>(plugin->m_param);
	int state = 2;
	if (self->m_sysUpChkState == 3) {
		Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
		state = 4;
	}
	self->m_sysUpChkState = state;
}

void SigninSubPluginMgr::OnSigninExtLoaded(Plugin *plugin)
{
	SigninSubPluginMgr *self = static_cast<SigninSubPluginMgr *>(plugin->m_param);
	int state = 2;
	if (self->m_signinExtState == 3) {
		Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
		state = 4;
	}
	self->m_signinExtState = state;
}

void SigninSubPluginMgr::OnSubPluginUnloaded(void *arg)
{
	SigninSubPluginMgr *self = static_cast<SigninSubPluginMgr *>(arg);
	if (self != NULL) {
		SigninJobCb cb = self->m_cb;
		if (self->m_reqMode == 4 || self->m_reqMode == 5 || self->m_reqMode == 6)
			self->m_sysUpChkState = 5;
		else
			self->m_signinExtState = 5;
		self->m_reqMode = 0;
		if (cb != NULL)
			cb(self->m_result, self->m_arg);
	}
}

void SigninSubPluginMgr::OnSysUpChkNotify(int result, void *arg)
{
	SigninSubPluginMgr *self = static_cast<SigninSubPluginMgr *>(arg);
	int state = self->m_sysUpChkState;
	if (result >= 0)
		self->m_result = ((result & 0xF) != 2) ? 1 : 0;
	else
		self->m_result = result;
	if (state != 4) {
		Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
		self->m_sysUpChkState = 4;
	}
}

void SigninSubPluginMgr::OnSysUpChkPreCheckNotify(int result, void *arg)
{
	SigninSubPluginMgr *self = static_cast<SigninSubPluginMgr *>(arg);
	int state = self->m_sysUpChkState;
	if (result >= 0) {
		int code = result & 0xF;
		if (code == 1)
			self->m_result = 0;
		else if (code == 2)
			self->m_result = 1;
		else
			self->m_result = 2;
	} else {
		self->m_result = 2;
	}
	if (state != 4) {
		Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
		self->m_sysUpChkState = 4;
	}
}

/* =========================================================================
 * SigninPrivacyModel (0x81017804..0x81017887)
 * ========================================================================= */

SigninPrivacyModel::SigninPrivacyModel()
	: m_friendLevel(0),
	  m_activityLevel(0),
	  m_friendDirty(false),
	  m_activityDirty(false)
{
}

SigninPrivacyModel::~SigninPrivacyModel()
{
}

int SigninPrivacyModel::LoadSavedFlags()
{
	sce_paf_memset(&m_savedFlags, 0, sizeof(m_savedFlags));
	return signinNpGetPrivacyFlags(&m_savedFlags);
}

void SigninPrivacyModel::SetFriendPrivacyLevel(int lvl)
{
	m_friendLevel = lvl;
}

int SigninPrivacyModel::GetFriendPrivacyLevel() const
{
	return m_friendLevel;
}

void SigninPrivacyModel::UpdateFriendPrivacyLevel(int lvl)
{
	if (m_friendLevel != lvl) {
		m_friendLevel = lvl;
		m_friendDirty = true;
	}
}

void SigninPrivacyModel::SetActivityPrivacyLevel(int lvl)
{
	m_activityLevel = lvl;
}

int SigninPrivacyModel::GetActivityPrivacyLevel() const
{
	return m_activityLevel;
}

void SigninPrivacyModel::UpdateActivityPrivacyLevel(int lvl)
{
	if (m_activityLevel != lvl) {
		m_activityLevel = lvl;
		m_activityDirty = true;
	}
}

bool SigninPrivacyModel::IsConfigured() const
{
	if ((m_savedFlags & 1) != 0)
		return (m_savedFlags & 2) != 0;
	return false;
}

int SigninPrivacyModel::MarkConfigured()
{
	int nextFlags = m_savedFlags | 3;
	int ret = signinNpSetPrivacyFlags(nextFlags);
	if (ret == 0)
		m_savedFlags = nextFlags;
	return ret;
}

} /* namespace nc_dlg */
