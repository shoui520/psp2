/*
 * nc_signin_ctrl.cpp: SigninController, SigninData, SigninJobQueueMgr,
 * and SigninNpManager (0x8100ADA0..0x8100EBD3).
 */
#include "nc_signin_internal.h"

using namespace paf;
using namespace paf::common;

namespace nc_dlg {

/* =========================================================================
 * SigninController (0x8100ADA0..0x8100DD23)
 * ========================================================================= */

SigninController::SigninController()
	: m_ui(NULL),
	  m_data(NULL),
	  m_privacy(NULL),
	  m_npMgr(NULL),
	  m_subPlugin(NULL),
	  m_doneCb(NULL),
	  m_doneWithPwCb(NULL),
	  m_userArg(NULL),
	  m_state(0),
	  m_result(0),
	  m_setPrivacyMask(0),
	  m_getPrivacyMask(0),
	  m_paramEnabled0(0),
	  m_sysUpChkMode(0),
	  m_paramCleared1(0),
	  m_paramEnabled1(0),
	  m_paramNpEnvSupported(0),
	  m_paramMode(0),
	  m_clockState(0),
	  m_padState(0),
	  m_opDone(false),
	  m_closed(false)
{
}

SigninController::~SigninController()
{
	if (m_ui != NULL) {
		delete m_ui;
		m_ui = NULL;
	}
	if (m_data != NULL) {
		delete m_data;
		m_data = NULL;
	}
	if (m_privacy != NULL) {
		delete m_privacy;
		m_privacy = NULL;
	}
	if (m_npMgr != NULL) {
		delete m_npMgr;
		m_npMgr = NULL;
	}
	if (m_subPlugin != NULL) {
		delete m_subPlugin;
		m_subPlugin = NULL;
	}
}

void SigninController::InitJobQueues()
{
	SigninJobQueueMgr::Create();
	SigninJobQueueMgr::Instance()->Init();
}

void SigninController::OnStart()
{
}

void SigninController::CloseAllUiAndJobs()
{
	if (m_closed)
		return;
	m_closed = true;
	if (m_subPlugin != NULL)
		m_subPlugin->UnloadCurrent();
	if (m_npMgr != NULL)
		m_npMgr->CancelAll();
	if (m_ui != NULL) {
		m_ui->CloseWaitingPage();
		switch (m_state) {
		case 1:
			m_ui->CloseSigninPage();
			break;
		case 3:
			m_ui->CloseWaitDialog();
			break;
		case 4:
			m_ui->ClosePrivacyPage();
			break;
		case 11:
		case 12:
		case 13:
		case 14:
		case 15:
			m_ui->CloseErrorDialog();
			break;
		default:
			break;
		}
	}
}

void SigninController::OnStop()
{
	CloseAllUiAndJobs();
}

int SigninController::Cleanup()
{
	SigninJobQueueMgr::Destroy();
	if (m_npMgr != NULL) {
		delete m_npMgr;
		m_npMgr = NULL;
	}
	if (m_ui != NULL) {
		delete m_ui;
		m_ui = NULL;
	}
	if (m_data != NULL) {
		delete m_data;
		m_data = NULL;
	}
	if (m_privacy != NULL) {
		delete m_privacy;
		m_privacy = NULL;
	}
	m_doneCb = NULL;
	m_doneWithPwCb = NULL;
	m_userArg = NULL;
	return 0;
}

__attribute__((always_inline)) void SigninController::NotifyCompletion()
{
	if (m_data->m_isPasswordOnly != 0) {
		if (m_doneWithPwCb != NULL) {
			int res = m_result;
			paf::wstring pw = m_data->GetPassword();
			EncodedString enc;
			ScePafMisc_7709D1B2(&enc, pw, 2);
			m_doneWithPwCb(res, reinterpret_cast<const char *>(ScePafMisc_53948F03(&enc)),
				       m_userArg);
			ScePafMisc_B45A7521(&enc);
		}
	} else if (m_doneCb != NULL) {
		m_doneCb(m_result, m_userArg);
	}
}

void SigninController::LaunchPreCheckSysUpChk()
{
	paf::wstring emptyId;
	paf::wstring emptyPw;
	int ret = m_subPlugin->StartSubPlugin(m_sysUpChkMode, m_paramCleared1, true,
					      emptyId, emptyPw,
					      OnPreCheckSysUpChkDoneThunk, this);
	if (ret != 0) {
		m_result = ret;
		m_ui->OpenErrorDialog(ret);
		m_state = 13;
	}
}

int SigninController::LoadAccountCredentials()
{
	char loginId[68];
	char password[36];
	int ret = m_npMgr->GetAccountInfo(loginId, password);
	if (ret >= 0) {
		EncodedString encId;
		ScePafMisc_C11CB5E4(&encId, loginId, 1);
		m_data->SetLoginId(paf::wstring(ScePafMisc_53948F03(&encId)));
		ScePafMisc_B45A7521(&encId);

		EncodedString encPw;
		ScePafMisc_C11CB5E4(&encPw, password, 1);
		m_data->SetPassword(paf::wstring(ScePafMisc_53948F03(&encPw)));
		ScePafMisc_B45A7521(&encPw);
	}
	return ret;
}

int SigninController::Start(SigninStartParam param, SigninDoneCb cb, void *arg)
{
	m_paramEnabled0 = static_cast<SceInt16>(param.enabled0);
	m_paramCleared1 = static_cast<SceInt16>(param.cleared1);
	m_paramEnabled1 = static_cast<SceInt16>(param.enabled1);
	m_paramNpEnvSupported = static_cast<SceInt16>(param.npEnvSupported);
	m_paramMode = static_cast<SceInt16>(param.mode);
	m_doneCb = cb;
	m_userArg = arg;

	if (param.bgColor != NULL) {
		m_bgColor = paf::math::v4(
			static_cast<float>(param.bgColor->r) / 255.0f,
			static_cast<float>(param.bgColor->g) / 255.0f,
			static_cast<float>(param.bgColor->b) / 255.0f,
			static_cast<float>(param.bgColor->a) / 255.0f);
	} else {
		m_bgColor = paf::math::v4(74.0f / 255.0f, 73.0f / 255.0f,
					  86.0f / 255.0f, 1.0f);
	}

	if (m_data != NULL)
		delete m_data;
	m_data = new SigninData();

	if (m_privacy != NULL)
		delete m_privacy;
	m_privacy = new SigninPrivacyModel();
	m_privacy->LoadSavedFlags();

	if (m_ui != NULL)
		delete m_ui;
	if (m_npMgr != NULL)
		delete m_npMgr;
	m_npMgr = new SigninNpManager();
	m_npMgr->Init();

	m_ui = new SigninUi(m_data, m_privacy);
	m_ui->SetActionCallback(OnUiActionThunk, this);

	if (m_subPlugin != NULL)
		delete m_subPlugin;
	m_subPlugin = new SigninSubPluginMgr();

	int ret = LoadAccountCredentials();
	if (ret < 0) {
		m_result = ret;
		m_ui->OpenErrorDialog(ret);
		m_state = 15;
		return 0;
	}

	m_ui->OpenWaitingPage();

	if (m_paramEnabled0 == 1 && m_paramMode == 1) {
		m_sysUpChkMode = 5;
		if (m_paramCleared1 == 1) {
			m_ui->NotifyBusy();
			m_state = 2;
			return 0;
		}
		LaunchPreCheckSysUpChk();
		return 0;
	}

	if (m_paramEnabled0 == 1 && m_paramMode == 0 && m_paramCleared1 == 1) {
		m_sysUpChkMode = 4;
		m_ui->NotifyBusy();
		m_state = 2;
		return 0;
	}

	if (m_paramEnabled1 == 1) {
		int signedIn = m_npMgr->IsSignedIn();
		ret = signedIn;
		if (signedIn == 1) {
			m_result = 3;
			if (signinNpIsTicketAvailable() != 1) {
				m_ui->NotifyBusy();
				m_state = 7;
				ret = 2;
			}
		} else if (signedIn < 0) {
			m_result = ret;
			m_ui->OpenErrorDialog(ret);
			m_state = 15;
		}
		if (ret < 0)
			return 0;
		if (ret == 1) {
			if (m_npMgr->IsOnlineReady()) {
				if (m_paramNpEnvSupported != 1 || m_privacy->IsConfigured())
					return 3;
				m_ui->NotifyBusy();
				m_state = 6;
				return 0;
			}
			m_ui->NotifyBusy();
			m_state = 10;
			return 0;
		}
		if (ret == 2)
			return 0;
		if (ret == 0 && m_paramEnabled0 == 1 && m_paramMode == 0) {
			m_sysUpChkMode = 4;
			if (m_paramCleared1 == 1) {
				m_ui->NotifyBusy();
				m_state = 2;
				return 0;
			}
			LaunchPreCheckSysUpChk();
			return 0;
		}
	}

	m_ui->NotifyReady();
	m_ui->OpenSigninPage();
	m_state = 1;
	return ret;
}

int SigninController::StartPasswordOnly(SigninDoneWithPwCb cb, void *arg)
{
	m_doneWithPwCb = cb;
	m_userArg = arg;

	if (m_data != NULL)
		delete m_data;
	m_data = new SigninData();
	m_data->m_isPasswordOnly = 1;

	if (m_ui != NULL)
		delete m_ui;
	if (m_npMgr != NULL)
		delete m_npMgr;
	m_npMgr = new SigninNpManager();
	m_npMgr->Init();

	m_ui = new SigninUi(m_data, NULL);
	m_ui->SetActionCallback(OnUiActionThunk, this);

	if (m_subPlugin != NULL)
		delete m_subPlugin;
	m_subPlugin = new SigninSubPluginMgr();

	char loginId[68];
	int ret = m_npMgr->GetAccountInfo(loginId, NULL);
	if (ret >= 0) {
		EncodedString encId;
		ScePafMisc_C11CB5E4(&encId, loginId, 1);
		m_data->SetLoginId(paf::wstring(ScePafMisc_53948F03(&encId)));
		ScePafMisc_B45A7521(&encId);
		m_ui->OpenSigninPage();
		m_state = 1;
	} else {
		m_result = ret;
	}
	return ret;
}

void SigninController::Abort()
{
	CloseAllUiAndJobs();
	m_result = 4;
	if (m_subPlugin == NULL ||
	    m_subPlugin->GetCurrentState() == 0 ||
	    m_subPlugin->GetCurrentState() == 5 ||
	    m_subPlugin->GetCurrentState() == 6) {
		NotifyCompletion();
	}
}

void SigninController::KillDelayTimer()
{
	ui::Widget *w = m_ui->GetTimerWidget();
	if (w != NULL && w->m_map_t_listener.find(SIGNIN_TIMER_ID) != w->m_map_t_listener.end())
		w->KillTimer(SIGNIN_TIMER_ID);
}

void SigninController::LaunchSysUpChk()
{
	paf::wstring emptyId;
	paf::wstring emptyPw;
	int ret = m_subPlugin->StartSubPlugin(m_sysUpChkMode, m_paramCleared1, false,
					      emptyId, emptyPw,
					      OnSysUpChkDoneThunk, this);
	if (ret != 0) {
		KillDelayTimer();
		m_result = ret;
		m_ui->OpenErrorDialog(ret);
		m_state = 13;
	}
}

int SigninController::StartDelayTimer(int kind, float delayMs)
{
	ui::Widget *w = m_ui->GetTimerWidget();
	if (w == NULL)
		return -1;
	switch (kind) {
	case 0:
		return w->SetTimerListener(SIGNIN_TIMER_ID, delayMs,
					   new ui::EventCBListener(OnSysUpChkTimerThunk, this));
	case 1:
		return w->SetTimerListener(SIGNIN_TIMER_ID, delayMs,
					   new ui::EventCBListener(OnGetTicketTimerThunk, this));
	case 2:
		return w->SetTimerListener(SIGNIN_TIMER_ID, delayMs,
					   new ui::EventCBListener(OnValidateCredTimerThunk, this));
	case 3:
		return w->SetTimerListener(SIGNIN_TIMER_ID, delayMs,
					   new ui::EventCBListener(OnSetActivityTimerThunk, this));
	case 4:
		return w->SetTimerListener(SIGNIN_TIMER_ID, delayMs,
					   new ui::EventCBListener(OnSetFriendTimerThunk, this));
	case 5:
		return w->SetTimerListener(SIGNIN_TIMER_ID, delayMs,
					   new ui::EventCBListener(OnGetActivityTimerThunk, this));
	case 6:
		return w->SetTimerListener(SIGNIN_TIMER_ID, delayMs,
					   new ui::EventCBListener(OnGetFriendTimerThunk, this));
	default:
		return -1;
	}
}

int SigninController::StepGetPrivacy()
{
	int ret = 0;
	if ((m_getPrivacyMask & 1) == 0) {
		m_opDone = false;
		ret = m_npMgr->StartGetActivityPrivacy(OnGetActivityPrivacyDoneThunk, this);
		if (ret == 0) {
			StartDelayTimer(5, 1000.0f);
			m_getPrivacyMask |= 1;
			return 1;
		}
	} else if ((m_getPrivacyMask & 2) == 0) {
		m_opDone = false;
		ret = m_npMgr->StartGetFriendPrivacy(OnGetFriendPrivacyDoneThunk, this);
		if (ret == 0) {
			StartDelayTimer(6, 1000.0f);
			m_getPrivacyMask |= 2;
			return 1;
		}
	}

	m_ui->NotifyReady();
	if (ret != 0) {
		m_result = 0;
		CloseAllUiAndJobs();
		NotifyCompletion();
	} else {
		if (m_privacy->GetActivityPrivacyLevel() <= 0 ||
		    m_privacy->GetFriendPrivacyLevel() <= 0) {
			m_ui->OpenWaitDialog();
			m_state = 3;
		} else {
			m_privacy->MarkConfigured();
			m_result = 0;
			CloseAllUiAndJobs();
			NotifyCompletion();
		}
	}
	return 0;
}

int SigninController::StepSetPrivacy()
{
	int ret = 0;
	if (m_privacy->IsActivityDirty()) {
		if ((m_setPrivacyMask & 1) == 0) {
			m_opDone = false;
			ret = m_npMgr->StartSetActivityPrivacy(
				m_privacy->GetActivityPrivacyLevel(),
				OnSetActivityPrivacyDoneThunk, this);
			if (ret == 0) {
				StartDelayTimer(3, 1000.0f);
				m_setPrivacyMask |= 1;
				return 1;
			}
		}
	} else {
		m_setPrivacyMask |= 1;
	}

	if (ret == 0) {
		if (m_privacy->IsFriendDirty()) {
			if ((m_setPrivacyMask & 2) == 0) {
				m_opDone = false;
				ret = m_npMgr->StartSetFriendPrivacy(
					m_privacy->GetFriendPrivacyLevel(),
					OnSetFriendPrivacyDoneThunk, this);
				if (ret == 0) {
					StartDelayTimer(4, 1000.0f);
					m_setPrivacyMask |= 2;
					return 1;
				}
			}
		} else {
			m_setPrivacyMask |= 2;
		}
	}

	m_ui->NotifyReady();
	if (ret != 0) {
		m_ui->OpenErrorDialog(ret);
		m_state = 12;
	} else {
		int markRet = m_privacy->MarkConfigured();
		if (markRet != 0) {
			m_ui->OpenErrorDialog(markRet);
			m_state = 12;
		} else {
			m_result = 0;
			CloseAllUiAndJobs();
			NotifyCompletion();
		}
	}
	return 0;
}

void SigninController::StartCredentialValidation()
{
	paf::wstring loginIdW = m_data->GetLoginId();
	paf::wstring passwordW = m_data->GetPassword();
	int ret;

	if (loginIdW.size() == 0 || passwordW.size() == 0) {
		ret = -1;
	} else {
		SigninLoginId loginId;
		SigninPassword password;
		EncodedString encId;
		ScePafMisc_DCBA2BD4(&encId, loginIdW.c_str(), 2);
		sce_paf_strncpy(loginId.data, ScePafMisc_A7C6AF5C(&encId), 0x41u);
		ScePafMisc_B45A7521(&encId);

		EncodedString encPw;
		ScePafMisc_DCBA2BD4(&encPw, passwordW.c_str(), 2);
		sce_paf_strncpy(password.data, ScePafMisc_A7C6AF5C(&encPw), 0x21u);
		ScePafMisc_B45A7521(&encPw);

		ret = m_npMgr->StartValidateCredential(OnValidateCredentialDoneThunk,
						       loginId, password, this);
	}

	if (ret < 0) {
		KillDelayTimer();
		m_ui->OpenErrorDialog(ret);
		m_state = 14;
	}
}

void SigninController::ReadInputCredentials()
{
	paf::wstring loginId;
	m_ui->ReadLoginIdBox(&loginId);
	m_data->SetLoginId(loginId);

	paf::wstring password;
	m_ui->ReadPasswordBox(&password);
	m_data->SetPassword(password);
}

void SigninController::HandleUiAction(int action)
{
	switch (action) {
	case 0:
		switch (m_state) {
		case 14:
		case 11:
			CloseAllUiAndJobs();
			NotifyCompletion();
			break;
		case 1:
			m_ui->EndAnyBoxEdit();
			ReadInputCredentials();
			if (m_data->m_isPasswordOnly != 0) {
				CloseAllUiAndJobs();
				NotifyCompletion();
			} else {
				m_ui->NotifyBusy();
				m_state = 8;
			}
			break;
		case 4:
			m_ui->NotifyBusy();
			m_state = 5;
			break;
		default:
			break;
		}
		break;
	case 1:
		if ((m_state == 4 || m_state == 5 || m_state == 6) && m_npMgr->IsSignedIn() == 1)
			signinNpSignOut();
		m_result = 1;
		CloseAllUiAndJobs();
		if (m_subPlugin == NULL ||
		    m_subPlugin->GetCurrentState() == 0 ||
		    m_subPlugin->GetCurrentState() == 5 ||
		    m_subPlugin->GetCurrentState() == 6) {
			NotifyCompletion();
		}
		break;
	case 2:
		switch (m_state) {
		case 14:
		case 11:
			if (m_npMgr->IsSignedIn() != 0) {
				CloseAllUiAndJobs();
				NotifyCompletion();
			} else {
				if (m_result == -2141911800 || m_result == -2141911999) {
					m_data->ClearLoginId();
					m_data->ClearPassword();
					m_ui->SyncLoginIdBox();
					m_ui->SyncPasswordBox();
				} else if (m_result == -2141912031) {
					LoadAccountCredentials();
					m_data->ClearPassword();
					m_ui->SyncLoginIdBox();
					m_ui->SyncPasswordBox();
				}
				m_ui->OpenSigninPage();
				m_ui->UpdateSigninButtonState();
				m_state = 1;
			}
			break;
		case 15:
		case 13:
			CloseAllUiAndJobs();
			NotifyCompletion();
			break;
		case 12:
			m_result = 0;
			CloseAllUiAndJobs();
			NotifyCompletion();
			break;
		case 3:
			m_ui->CloseSigninPage();
			m_ui->OpenPrivacyPage();
			m_state = 4;
			m_ui->CloseWaitDialog();
			break;
		default:
			break;
		}
		break;
	case 3:
		if (m_state == 7 || m_state == 8 || m_state == 10) {
			if (m_state == 10)
				m_npMgr->StopPollSigninState();
			m_result = 1;
			CloseAllUiAndJobs();
			NotifyCompletion();
		} else if (m_state == 2) {
			if (m_subPlugin != NULL && m_subPlugin->AbortSysUpChk() == 0)
				break;
			m_result = 1;
			CloseAllUiAndJobs();
			NotifyCompletion();
		} else {
			if (m_npMgr->IsSignedIn() == 1)
				signinNpSignOut();
			m_setPrivacyMask = 0;
			m_getPrivacyMask = 0;
			m_ui->ClosePrivacyPage();
			m_ui->OpenSigninPage();
			m_ui->UpdateSigninButtonState();
			m_state = 1;
		}
		break;
	case 4: {
		m_ui->CloseSigninPage();
		paf::wstring loginId = m_data->GetLoginId();
		paf::wstring password = m_data->GetPassword();
		int ret = m_subPlugin->StartSubPlugin(1, 0, false, loginId, password,
						      OnForgotPasswordDoneThunk, this);
		if (ret != 0) {
			m_result = ret;
			CloseAllUiAndJobs();
			NotifyCompletion();
		}
		break;
	}
	case 5:
		switch (m_state) {
		case 7: {
			m_opDone = false;
			StartDelayTimer(1, 1000.0f);
			int ret = m_npMgr->StartGetTicket(OnGetTicketDoneThunk, this);
			if (ret < 0) {
				KillDelayTimer();
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			}
			break;
		}
		case 8:
			m_opDone = false;
			StartDelayTimer(2, 1000.0f);
			StartCredentialValidation();
			break;
		case 9: {
			m_opDone = false;
			int ret = m_npMgr->StartUpdateSecureClock(OnUpdateClockDoneThunk, this);
			if (ret < 0) {
				KillDelayTimer();
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			} else {
				m_clockState = 2;
			}
			break;
		}
		case 5:
			StepSetPrivacy();
			break;
		case 10:
			m_npMgr->StartPollSigninState(OnPollSigninStateDoneThunk, this);
			break;
		case 6:
			StepGetPrivacy();
			break;
		case 2:
			m_opDone = false;
			StartDelayTimer(0, 1000.0f);
			LaunchSysUpChk();
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
}

void SigninController::HandleExternalEvent(int eventId)
{
	if (eventId == 3)
		HandleUiAction(1);
	else if (eventId == 1)
		HandleUiAction(5);
}

void SigninController::HandleInitPageRoot(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitPageRoot(eventId, handler, ev);
}

void SigninController::HandleInitLoginIdBox(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitLoginIdBox(eventId, handler, ev);
}

void SigninController::HandleInitLoginIdText(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitLoginIdText(eventId, handler, ev);
}

void SigninController::HandleInitPasswordBox(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitPasswordBox(eventId, handler, ev);
}

void SigninController::HandleInitForgotButton(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitForgotButton(eventId, handler, ev);
}

void SigninController::HandleInitSigninButton(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitSigninButton(eventId, handler, ev);
}

void SigninController::HandleInitCancelButton(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitCancelButton(eventId, handler, ev);
}

void SigninController::HandleInitPrivacyPage(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitPrivacyPage(eventId, handler, ev);
}

void SigninController::HandleInitFriendPrivacyField(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitFriendPrivacyField(eventId, handler, ev);
}

void SigninController::HandleInitActivityPrivacyField(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitActivityPrivacyField(eventId, handler, ev);
}

void SigninController::HandleInitPrivacyOkButton(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitPrivacyOkButton(eventId, handler, ev);
}

void SigninController::HandleInitPrivacyCancelButton(int eventId, ui::Handler *handler, ui::Event *ev)
{
	if (m_ui != NULL)
		m_ui->OnInitPrivacyCancelButton(eventId, handler, ev);
}

void SigninController::OnUiActionThunk(int action, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL)
		self->HandleUiAction(action);
}

void SigninController::HandleForgotPasswordDone(int result)
{
	if (result == 0) {
		m_data->SetLoginId(paf::wstring(m_subPlugin->GetReturnedLoginId()));
		m_data->SetPassword(paf::wstring(m_subPlugin->GetReturnedPassword()));
	}
	m_ui->OpenSigninPage();
	m_state = 1;
}

void SigninController::OnForgotPasswordDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleForgotPasswordDone(result);
}

void SigninController::HandleAccountRecoveryDone(int result)
{
	if (result == 0) {
		m_data->SetLoginId(paf::wstring(m_subPlugin->GetReturnedLoginId()));
		m_data->SetPassword(paf::wstring(m_subPlugin->GetReturnedPassword()));
	}
	m_ui->OpenSigninPage();
	m_state = 1;
}

void SigninController::OnAccountRecoveryDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleAccountRecoveryDone(result);
}

void SigninController::OnAccountActionDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed) {
		int ret = self->LoadAccountCredentials();
		if (ret >= 0) {
			self->m_ui->OpenSigninPage();
			self->m_state = 1;
			if (result == 0) {
				self->m_ui->NotifyBusy();
				self->m_state = 8;
			}
		} else {
			self->m_result = ret;
			self->m_ui->OpenErrorDialog(ret);
			self->m_state = 15;
		}
	}
}

void SigninController::HandleSysUpChkDone(int result)
{
	m_opDone = true;
	if (result < 0) {
		KillDelayTimer();
		m_ui->NotifyReady();
		m_result = result;
		m_ui->OpenErrorDialog(result);
		m_state = 13;
		return;
	}
	if (result == 1) {
		KillDelayTimer();
		m_ui->NotifyReady();
		m_result = 1;
		CloseAllUiAndJobs();
		NotifyCompletion();
		return;
	}

	ui::Widget *w = m_ui->GetTimerWidget();
	if (w == NULL || w->m_map_t_listener.find(SIGNIN_TIMER_ID) != w->m_map_t_listener.end())
		return;

	if ((m_paramMode == 1 || m_paramCleared1 == 1) && m_paramEnabled1 == 1) {
		int signedIn = m_npMgr->IsSignedIn();
		if (signedIn == 1) {
			m_result = 3;
			if (signinNpIsTicketAvailable() != 1) {
				m_ui->NotifyBusy();
				m_state = 7;
				return;
			}
		} else if (signedIn < 0) {
			m_result = signedIn;
			m_ui->OpenErrorDialog(signedIn);
			m_state = 15;
		}
		if (signedIn == 1) {
			if (m_npMgr->IsOnlineReady()) {
				if (m_paramNpEnvSupported != 1 || m_privacy->IsConfigured()) {
					m_ui->NotifyReady();
					m_result = 3;
					CloseAllUiAndJobs();
					NotifyCompletion();
				} else {
					m_ui->NotifyBusy();
					m_state = 6;
				}
			} else {
				m_ui->NotifyBusy();
				m_state = 10;
			}
			return;
		}
		if (signedIn == 2)
			return;
	}

	m_ui->NotifyReady();
	int ret = LoadAccountCredentials();
	if (ret >= 0) {
		m_ui->OpenSigninPage();
		m_state = 1;
	} else {
		m_result = ret;
		m_ui->OpenErrorDialog(ret);
		m_state = 15;
	}
}

void SigninController::OnSysUpChkDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL) {
		if (self->m_closed)
			self->NotifyCompletion();
		else
			self->HandleSysUpChkDone(result);
	}
}

void SigninController::HandlePreCheckSysUpChkDone(int result)
{
	switch (result) {
	case 2:
		m_ui->NotifyBusy();
		m_state = 2;
		break;
	case 0:
		m_paramCleared1 = 1;
		m_sysUpChkMode = 6;
		LaunchSysUpChk();
		break;
	case 1:
		if ((m_paramMode == 1 || m_paramCleared1 == 1) && m_paramEnabled1 == 1) {
			int signedIn = m_npMgr->IsSignedIn();
			if (signedIn == 1) {
				m_result = 3;
				if (signinNpIsTicketAvailable() != 1) {
					m_ui->NotifyBusy();
					m_state = 7;
					break;
				}
			} else if (signedIn < 0) {
				m_result = signedIn;
				m_ui->OpenErrorDialog(signedIn);
				m_state = 15;
			}
			if (signedIn == 1) {
				if (m_npMgr->IsOnlineReady()) {
					if (m_paramNpEnvSupported != 1 || m_privacy->IsConfigured()) {
						m_result = 3;
						CloseAllUiAndJobs();
						NotifyCompletion();
					} else {
						m_ui->NotifyBusy();
						m_state = 6;
					}
				} else {
					m_ui->NotifyBusy();
					m_state = 10;
				}
				break;
			}
			if (signedIn == 2)
				break;
		}
		{
			int ret = LoadAccountCredentials();
			if (ret >= 0) {
				m_ui->NotifyReady();
				m_ui->OpenSigninPage();
				m_state = 1;
			} else {
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 15;
			}
		}
		break;
	default:
		break;
	}
}

void SigninController::OnPreCheckSysUpChkDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandlePreCheckSysUpChkDone(result);
}

void SigninController::OnEulaDoneThunk(int result, void *arg)
{
	(void)result;
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed) {
		int ret = self->LoadAccountCredentials();
		if (ret >= 0) {
			self->m_ui->OpenSigninPage();
			self->m_state = 1;
		} else {
			self->m_result = ret;
			self->m_ui->OpenErrorDialog(ret);
			self->m_state = 15;
		}
	}
}

int SigninController::IsAccountActionRequiredError(int errorCode)
{
	switch (errorCode) {
	case -2141912000: /* 0x80550440 */
	case -2141911998: /* 0x80550442 */
	case -2141911997:
	case -2141911996:
	case -2141911995:
	case -2141911994:
	case -2141911993:
	case -2141911992:
	case -2141911991:
	case -2141911990:
	case -2141911989:
	case -2141911988:
	case -2141911987:
	case -2141911986: /* 0x8055044E */
		return 1;
	default:
		return 0;
	}
}

void SigninController::HandleGetTicketDone(int result)
{
	m_opDone = true;
	if (result != 0) {
		KillDelayTimer();
		if (IsAccountActionRequiredError(result) == 1) {
			m_ui->NotifyReady();
			m_ui->CloseSigninPage();
			paf::wstring loginId = m_data->GetLoginId();
			paf::wstring password = m_data->GetPassword();
			int ret = m_subPlugin->StartSubPlugin(3, 0, false, loginId, password,
							      OnAccountActionDoneThunk, this);
			if (ret != 0) {
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			}
			return;
		}
		switch (result) {
		case -2145054718: /* 0x80251002 */
		case -2141912044: /* 0x80550414 */
			if (m_clockState == 0) {
				m_ui->NotifyBusy();
				m_state = 9;
				return;
			}
			break;
		case -2141912046: /* 0x80550412 */
			m_sysUpChkMode = 6;
			m_ui->NotifyBusy();
			m_state = 2;
			return;
		case -2141912013: /* 0x80550433 */ {
			m_ui->NotifyReady();
			m_ui->CloseSigninPage();
			paf::wstring loginId = m_data->GetLoginId();
			paf::wstring password = m_data->GetPassword();
			int ret = m_subPlugin->StartSubPlugin(7, 0, false, loginId, password,
							      OnEulaDoneThunk, this);
			if (ret != 0) {
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			}
			return;
		}
		case -2141911968: /* 0x80550460 */ {
			m_ui->NotifyReady();
			m_ui->CloseSigninPage();
			paf::wstring loginId = m_data->GetLoginId();
			paf::wstring password = m_data->GetPassword();
			int ret = m_subPlugin->StartSubPlugin(2, 0, false, loginId, password,
							      OnAccountRecoveryDoneThunk, this);
			if (ret != 0) {
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			}
			return;
		}
		default:
			break;
		}
		m_ui->NotifyReady();
		m_result = result;
		m_ui->OpenErrorDialog(result);
		m_state = 14;
	} else {
		ui::Widget *w = m_ui->GetTimerWidget();
		if (w != NULL && w->m_map_t_listener.find(SIGNIN_TIMER_ID) == w->m_map_t_listener.end()) {
			if (m_npMgr->CheckOnlineStatus() == 1) {
				m_ui->NotifyReady();
				m_result = NC_ERR_NP_OFFLINE;
				m_ui->OpenErrorDialog(NC_ERR_NP_OFFLINE);
				m_state = 11;
			} else {
				m_state = 10;
				m_npMgr->StartPollSigninState(OnPollSigninStateDoneThunk, this);
			}
		}
	}
}

void SigninController::OnGetTicketDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleGetTicketDone(result);
}

void SigninController::HandleValidateCredentialDone(int result)
{
	m_opDone = true;
	if (result != 0) {
		KillDelayTimer();
		if (IsAccountActionRequiredError(result) == 1) {
			m_ui->NotifyReady();
			m_ui->CloseSigninPage();
			paf::wstring loginId = m_data->GetLoginId();
			paf::wstring password = m_data->GetPassword();
			int ret = m_subPlugin->StartSubPlugin(3, 0, false, loginId, password,
							      OnAccountActionDoneThunk, this);
			if (ret != 0) {
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			}
			return;
		}
		switch (result) {
		case -2145054718: /* 0x80251002 */
		case -2141912044: /* 0x80550414 */
			if (m_clockState == 0) {
				m_ui->NotifyBusy();
				m_state = 9;
				return;
			}
			break;
		case -2141912046: /* 0x80550412 */
			m_sysUpChkMode = 6;
			m_ui->NotifyBusy();
			m_state = 2;
			return;
		case -2141912013: /* 0x80550433 */ {
			m_ui->NotifyReady();
			m_ui->CloseSigninPage();
			paf::wstring loginId = m_data->GetLoginId();
			paf::wstring password = m_data->GetPassword();
			int ret = m_subPlugin->StartSubPlugin(7, 0, false, loginId, password,
							      OnEulaDoneThunk, this);
			if (ret != 0) {
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			}
			return;
		}
		case -2141911968: /* 0x80550460 */ {
			m_ui->NotifyReady();
			m_ui->CloseSigninPage();
			paf::wstring loginId = m_data->GetLoginId();
			paf::wstring password = m_data->GetPassword();
			int ret = m_subPlugin->StartSubPlugin(2, 0, false, loginId, password,
							      OnAccountRecoveryDoneThunk, this);
			if (ret != 0) {
				m_result = ret;
				m_ui->OpenErrorDialog(ret);
				m_state = 14;
			}
			return;
		}
		default:
			break;
		}
		m_ui->NotifyReady();
		m_result = result;
		m_ui->OpenErrorDialog(result);
		m_state = 14;
	} else {
		ui::Widget *w = m_ui->GetTimerWidget();
		if (w != NULL && w->m_map_t_listener.find(SIGNIN_TIMER_ID) == w->m_map_t_listener.end()) {
			if (m_npMgr->CheckOnlineStatus() == 1) {
				m_ui->NotifyReady();
				m_result = NC_ERR_NP_OFFLINE;
				m_ui->OpenErrorDialog(NC_ERR_NP_OFFLINE);
				m_state = 11;
			} else {
				m_state = 10;
				m_npMgr->StartPollSigninState(OnPollSigninStateDoneThunk, this);
			}
		}
	}
}

void SigninController::OnValidateCredentialDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleValidateCredentialDone(result);
}

void SigninController::OnUpdateClockDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed) {
		self->m_opDone = false;
		if (result >= 0) {
			if (self->m_clockState == 1) {
				self->m_state = 7;
				int ret = self->m_npMgr->StartGetTicket(OnGetTicketDoneThunk, self);
				if (ret < 0) {
					self->KillDelayTimer();
					self->m_result = ret;
					self->m_ui->OpenErrorDialog(ret);
					self->m_state = 14;
				}
			} else {
				self->m_state = 8;
				self->StartCredentialValidation();
			}
		} else {
			self->KillDelayTimer();
			self->m_ui->NotifyReady();
			self->m_result = result;
			self->m_ui->OpenErrorDialog(result);
			self->m_state = 14;
		}
	}
}

void SigninController::HandleSetActivityPrivacyDone(int result)
{
	m_opDone = true;
	if (result == -2141878013 || result == NC_ERR_SIGNIN_EXT_CANCELED)
		return;
	if (result != 0) {
		KillDelayTimer();
		m_ui->NotifyReady();
		m_ui->OpenErrorDialog(result);
		m_state = 12;
	} else {
		ui::Widget *w = m_ui->GetTimerWidget();
		if (w != NULL && w->m_map_t_listener.find(SIGNIN_TIMER_ID) == w->m_map_t_listener.end())
			StepSetPrivacy();
	}
}

void SigninController::OnSetActivityPrivacyDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleSetActivityPrivacyDone(result);
}

void SigninController::HandleSetFriendPrivacyDone(int result)
{
	m_opDone = true;
	if (result == NC_ERR_SIGNIN_USER_CANCEL || result == NC_ERR_SIGNIN_EXT_CANCELED)
		return;
	if (result != 0) {
		KillDelayTimer();
		m_ui->NotifyReady();
		m_ui->OpenErrorDialog(result);
		m_state = 12;
	} else {
		ui::Widget *w = m_ui->GetTimerWidget();
		if (w != NULL && w->m_map_t_listener.find(SIGNIN_TIMER_ID) == w->m_map_t_listener.end()) {
			m_ui->NotifyReady();
			int markRet = m_privacy->MarkConfigured();
			if (markRet != 0) {
				m_ui->OpenErrorDialog(markRet);
				m_state = 12;
			} else {
				m_result = 0;
				CloseAllUiAndJobs();
				NotifyCompletion();
			}
		}
	}
}

void SigninController::OnSetFriendPrivacyDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleSetFriendPrivacyDone(result);
}

void SigninController::HandleGetActivityPrivacyDone(int result)
{
	m_opDone = true;
	if (result == -2141878013 || result == NC_ERR_SIGNIN_EXT_CANCELED)
		return;
	if (result > 0 || result == -2141877649) {
		if (result == -2141877649)
			result = 0;
		m_privacy->SetActivityPrivacyLevel(result);
		ui::Widget *w = m_ui->GetTimerWidget();
		if (w != NULL && w->m_map_t_listener.find(SIGNIN_TIMER_ID) == w->m_map_t_listener.end())
			StepGetPrivacy();
	} else {
		KillDelayTimer();
		m_ui->NotifyReady();
		m_result = 0;
		CloseAllUiAndJobs();
		NotifyCompletion();
	}
}

void SigninController::OnGetActivityPrivacyDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleGetActivityPrivacyDone(result);
}

void SigninController::HandleGetFriendPrivacyDone(int result)
{
	m_opDone = true;
	if (result == NC_ERR_SIGNIN_USER_CANCEL || result == NC_ERR_SIGNIN_EXT_CANCELED)
		return;
	if (result >= 0) {
		m_privacy->SetFriendPrivacyLevel(result);
		ui::Widget *w = m_ui->GetTimerWidget();
		if (w != NULL && w->m_map_t_listener.find(SIGNIN_TIMER_ID) == w->m_map_t_listener.end())
			StepGetPrivacy();
	} else {
		KillDelayTimer();
		m_ui->NotifyReady();
		m_result = 0;
		CloseAllUiAndJobs();
		NotifyCompletion();
	}
}

void SigninController::OnGetFriendPrivacyDoneThunk(int result, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL && !self->m_closed)
		self->HandleGetFriendPrivacyDone(result);
}

void SigninController::HandleSysUpChkTimerElapsed()
{
	if (!m_opDone)
		return;

	if ((m_paramMode == 1 || m_paramCleared1 == 1) && m_paramEnabled1 == 1) {
		int signedIn = m_npMgr->IsSignedIn();
		if (signedIn == 1) {
			m_result = 3;
			if (signinNpIsTicketAvailable() != 1) {
				m_ui->NotifyBusy();
				m_state = 7;
				return;
			}
		} else if (signedIn < 0) {
			m_result = signedIn;
			m_ui->OpenErrorDialog(signedIn);
			m_state = 15;
		}
		if (signedIn == 1) {
			if (m_npMgr->IsOnlineReady()) {
				if (m_paramNpEnvSupported != 1 || m_privacy->IsConfigured()) {
					m_ui->NotifyReady();
					m_result = 3;
					CloseAllUiAndJobs();
					NotifyCompletion();
				} else {
					m_ui->NotifyBusy();
					m_state = 6;
				}
			} else {
				m_ui->NotifyBusy();
				m_state = 10;
			}
			return;
		}
		if (signedIn == 2)
			return;
	}

	m_ui->NotifyReady();
	int ret = LoadAccountCredentials();
	if (ret >= 0) {
		m_ui->OpenSigninPage();
		m_state = 1;
	} else {
		m_result = ret;
		m_ui->OpenErrorDialog(ret);
		m_state = 15;
	}
}

void SigninController::OnSysUpChkTimerThunk(int32_t eventId, ui::Handler *handler,
					    ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninController *self = static_cast<SigninController *>(userData);
	if (self != NULL)
		self->HandleSysUpChkTimerElapsed();
}

void SigninController::OnGetTicketTimerThunk(int32_t eventId, ui::Handler *handler,
					     ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninController *self = static_cast<SigninController *>(userData);
	if (self != NULL && self->m_opDone) {
		if (self->m_npMgr->CheckOnlineStatus() == 1) {
			self->m_ui->NotifyReady();
			self->m_result = NC_ERR_NP_OFFLINE;
			self->m_ui->OpenErrorDialog(NC_ERR_NP_OFFLINE);
			self->m_state = 11;
		} else {
			self->m_state = 10;
			self->m_npMgr->StartPollSigninState(OnPollSigninStateDoneThunk, self);
		}
	}
}

void SigninController::OnValidateCredTimerThunk(int32_t eventId, ui::Handler *handler,
						ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninController *self = static_cast<SigninController *>(userData);
	if (self != NULL && self->m_opDone) {
		if (self->m_npMgr->CheckOnlineStatus() == 1) {
			self->m_ui->NotifyReady();
			self->m_result = NC_ERR_NP_OFFLINE;
			self->m_ui->OpenErrorDialog(NC_ERR_NP_OFFLINE);
			self->m_state = 11;
		} else {
			self->m_state = 10;
			self->m_npMgr->StartPollSigninState(OnPollSigninStateDoneThunk, self);
		}
	}
}

void SigninController::OnSetActivityTimerThunk(int32_t eventId, ui::Handler *handler,
					       ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninController *self = static_cast<SigninController *>(userData);
	if (self != NULL && self->m_opDone)
		self->StepSetPrivacy();
}

void SigninController::OnSetFriendTimerThunk(int32_t eventId, ui::Handler *handler,
					     ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninController *self = static_cast<SigninController *>(userData);
	if (self != NULL && self->m_opDone)
		self->StepSetPrivacy();
}

void SigninController::OnGetActivityTimerThunk(int32_t eventId, ui::Handler *handler,
					       ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninController *self = static_cast<SigninController *>(userData);
	if (self != NULL && self->m_opDone)
		self->StepGetPrivacy();
}

void SigninController::OnGetFriendTimerThunk(int32_t eventId, ui::Handler *handler,
					     ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	SigninController *self = static_cast<SigninController *>(userData);
	if (self != NULL && self->m_opDone)
		self->StepGetPrivacy();
}

void SigninController::HandlePollSigninStateDone(int status)
{
	if (status == 1) {
		m_ui->NotifyReady();
		m_result = NC_ERR_NP_OFFLINE;
		m_ui->OpenErrorDialog(NC_ERR_NP_OFFLINE);
		m_state = 11;
		return;
	}
	if (m_paramNpEnvSupported != 1 || m_privacy->IsConfigured()) {
		m_ui->NotifyReady();
		m_result = 0;
		CloseAllUiAndJobs();
		NotifyCompletion();
	} else {
		m_state = 6;
		StepGetPrivacy();
	}
}

void SigninController::OnPollSigninStateDoneThunk(int status, void *arg)
{
	SigninController *self = static_cast<SigninController *>(arg);
	if (self != NULL)
		self->HandlePollSigninStateDone(status);
}

/* =========================================================================
 * SigninData (0x8100DD24..0x8100DDEB)
 * ========================================================================= */

SigninData::SigninData()
	: m_isPasswordOnly(0)
{
	m_loginId.assign(NULL, 0);
	m_password.assign(NULL, 0);
}

SigninData::~SigninData()
{
}

void SigninData::SetLoginId(const paf::wstring &id)
{
	m_loginId = id;
}

void SigninData::ClearLoginId()
{
	m_loginId.assign(NULL, 0);
}

paf::wstring SigninData::GetLoginId() const
{
	return m_loginId;
}

void SigninData::SetPassword(const paf::wstring &pw)
{
	m_password = pw;
}

void SigninData::ClearPassword()
{
	m_password.assign(NULL, 0);
}

paf::wstring SigninData::GetPassword() const
{
	return m_password;
}

/* =========================================================================
 * SigninJobQueueMgr (0x8100DDEE..0x8100DF8F)
 * ========================================================================= */

SigninJobQueueMgr *SigninJobQueueMgr::s_instance = NULL;

int SigninJobQueueMgr::Create()
{
	if (s_instance == NULL)
		s_instance = new SigninJobQueueMgr();
	return (s_instance != NULL) ? 0 : -1;
}

void SigninJobQueueMgr::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

SigninJobQueueMgr *SigninJobQueueMgr::Instance()
{
	return s_instance;
}

job::JobQueue *SigninJobQueueMgr::GetQueue(int idx)
{
	return m_queues[idx];
}

void SigninJobQueueMgr::Init()
{
	job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_queues[0] = new job::JobQueue("SceSigninRootJobQueue", &opt);
	m_queues[1] = new job::JobQueue("SceSigninDefaultJobQueue", &opt);
	m_queues[2] = new job::JobQueue("SceSigninNpJobQueue", &opt);
}

SigninJobQueueMgr::~SigninJobQueueMgr()
{
	for (int i = 0; i < 3; ++i) {
		if (m_queues[i] != NULL) {
			m_queues[i]->CancelAllItems();
			m_queues[i]->WaitEmpty();
			delete m_queues[i];
			m_queues[i] = NULL;
		}
	}
}

/* =========================================================================
 * SigninNpManager (0x8100DF90..0x8100EBD3)
 * ========================================================================= */

SigninNpManager::SigninNpManager()
	: m_ticketJob(NULL),
	  m_credJob(NULL),
	  m_clockJob(NULL),
	  m_ticketCb(NULL),
	  m_credCb(NULL),
	  m_clockCb(NULL),
	  m_ticketArg(NULL),
	  m_credArg(NULL),
	  m_clockArg(NULL),
	  m_ticketDone(1),
	  m_credDone(1),
	  m_clockDone(1),
	  m_setActivityJob(NULL),
	  m_setFriendJob(NULL),
	  m_setActivityCb(NULL),
	  m_setFriendCb(NULL),
	  m_setActivityArg(NULL),
	  m_setFriendArg(NULL),
	  m_setActivityDone(1),
	  m_setFriendDone(1),
	  m_getActivityJob(NULL),
	  m_getFriendJob(NULL),
	  m_getActivityCb(NULL),
	  m_getFriendCb(NULL),
	  m_pollCb(NULL),
	  m_getActivityArg(NULL),
	  m_getFriendArg(NULL),
	  m_pollArg(NULL),
	  m_getActivityDone(1),
	  m_getFriendDone(1)
{
}

SigninNpManager::~SigninNpManager()
{
	if (m_ticketJob != NULL)
		m_ticketJob = NULL;
	if (m_credJob != NULL)
		m_credJob = NULL;
	if (m_clockJob != NULL)
		m_clockJob = NULL;
	if (m_setActivityJob != NULL)
		m_setActivityJob = NULL;
	if (m_setFriendJob != NULL)
		m_setFriendJob = NULL;
	if (m_ticketCb != NULL)
		m_ticketCb = NULL;
	if (m_credCb != NULL)
		m_credCb = NULL;
	if (m_clockCb != NULL)
		m_clockCb = NULL;
	if (m_setActivityCb != NULL)
		m_setActivityCb = NULL;
	if (m_setFriendCb != NULL)
		m_setFriendCb = NULL;
	if (m_ticketArg != NULL)
		m_ticketArg = NULL;
	if (m_credArg != NULL)
		m_credArg = NULL;
	if (m_clockArg != NULL)
		m_clockArg = NULL;
	if (m_setActivityArg != NULL)
		m_setActivityArg = NULL;
	if (m_setFriendArg != NULL)
		m_setFriendArg = NULL;
	if (m_getActivityJob != NULL)
		m_getActivityJob = NULL;
	if (m_getFriendJob != NULL)
		m_getFriendJob = NULL;
	if (m_getActivityCb != NULL)
		m_getActivityCb = NULL;
	if (m_getFriendCb != NULL)
		m_getFriendCb = NULL;
	if (m_getActivityArg != NULL)
		m_getActivityArg = NULL;
	if (m_getFriendArg != NULL)
		m_getFriendArg = NULL;
}

int SigninNpManager::Init()
{
	return 0;
}

void SigninNpManager::StopPollSigninState()
{
	MainThreadCallList::Unregister(OnPollSigninState, this);
	if (m_pollCb != NULL)
		m_pollCb = NULL;
	if (m_pollArg != NULL)
		m_pollArg = NULL;
}

void SigninNpManager::CancelAll()
{
	StopPollSigninState();
	MainThreadCallList::Unregister(OnPollSigninState, this);
	if (m_ticketJob != NULL && m_ticketDone == 0)
		m_ticketJob->Cancel();
	if (m_credJob != NULL && m_credDone == 0)
		m_credJob->Cancel();
	if (m_clockJob != NULL && m_clockDone == 0)
		m_clockJob->Cancel();
	if (m_setActivityJob != NULL && m_setActivityDone == 0)
		m_setActivityJob->Cancel();
	if (m_setFriendJob != NULL && m_setFriendDone == 0)
		m_setFriendJob->Cancel();
	if (m_getActivityJob != NULL && m_getActivityDone == 0)
		m_getActivityJob->Cancel();
	if (m_getFriendJob != NULL && m_getFriendDone == 0)
		m_getFriendJob->Cancel();
}

int SigninNpManager::GetAccountInfo(void *loginId, void *password)
{
	return signinNpGetAccountInfo(loginId, password);
}

int SigninNpManager::IsSignedIn()
{
	return signinNpIsSignedIn();
}

int SigninNpManager::StartGetTicket(SigninJobCb cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_ticketCb = cb;
	m_ticketArg = arg;
	m_ticketJob = new NpGetTicketJob(reinterpret_cast<SigninJobCb>(OnTicketJobDone), this);
	if (m_ticketJob == NULL)
		return -1;
	int ret = m_ticketJob->Init();
	if (ret >= 0) {
		SharedPtr<job::JobItem> sp(m_ticketJob);
		ret = SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(sp);
		m_ticketDone = 0;
	} else {
		delete m_ticketJob;
		m_ticketJob = NULL;
	}
	return ret;
}

int SigninNpManager::StartValidateCredential(SigninJobCb cb, SigninLoginId loginId,
					     SigninPassword password, void *arg)
{
	if (cb == NULL)
		return -1;
	m_credCb = cb;
	m_credArg = arg;
	m_credJob = new NpValidateCredentialJob(
		reinterpret_cast<SigninJobCb>(OnCredentialJobDone),
		loginId, password, this);
	if (m_credJob == NULL)
		return -1;
	if (m_credJob->Init() >= 0) {
		SharedPtr<job::JobItem> sp(m_credJob);
		SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(sp);
		m_credDone = 0;
	} else {
		delete m_credJob;
		m_credJob = NULL;
	}
	return 0;
}

int SigninNpManager::StartUpdateSecureClock(SigninJobCb cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_clockCb = cb;
	m_clockArg = arg;
	m_clockJob = new NpUpdateSecureClockJob(
		reinterpret_cast<SigninJobCb>(OnClockJobDone), this);
	if (m_clockJob == NULL)
		return -1;
	int ret = m_clockJob->Init();
	if (ret >= 0) {
		SharedPtr<job::JobItem> sp(m_clockJob);
		ret = SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(sp);
		m_clockDone = 0;
	} else {
		delete m_clockJob;
		m_clockJob = NULL;
	}
	return ret;
}

int SigninNpManager::StartSetActivityPrivacy(int level, SigninJobCb cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_setActivityCb = cb;
	m_setActivityArg = arg;
	m_setActivityJob = new SetActivityPrivacyJob(
		level, reinterpret_cast<SigninJobCb>(OnSetActivityJobDone), this);
	if (m_setActivityJob == NULL)
		return -1;
	SharedPtr<job::JobItem> sp(m_setActivityJob);
	int ret = SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(sp);
	m_setActivityDone = 0;
	return ret;
}

int SigninNpManager::StartSetFriendPrivacy(int level, SigninJobCb cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_setFriendCb = cb;
	m_setFriendArg = arg;
	m_setFriendJob = new SetFriendListPrivacyJob(
		level, reinterpret_cast<SigninJobCb>(OnSetFriendJobDone), this);
	if (m_setFriendJob == NULL)
		return -1;
	SharedPtr<job::JobItem> sp(m_setFriendJob);
	int ret = SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(sp);
	m_setFriendDone = 0;
	return ret;
}

int SigninNpManager::StartGetActivityPrivacy(SigninJobCb cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_getActivityCb = cb;
	m_getActivityArg = arg;
	m_getActivityJob = new GetActivityPrivacyJob(
		reinterpret_cast<SigninJobCb>(OnGetActivityJobDone), this);
	if (m_getActivityJob == NULL)
		return -1;
	SharedPtr<job::JobItem> sp(m_getActivityJob);
	int ret = SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(sp);
	m_getActivityDone = 0;
	return ret;
}

int SigninNpManager::StartGetFriendPrivacy(SigninJobCb cb, void *arg)
{
	if (cb == NULL)
		return -1;
	m_getFriendCb = cb;
	m_getFriendArg = arg;
	m_getFriendJob = new GetFriendListPrivacyJob(
		reinterpret_cast<SigninJobCb>(OnGetFriendJobDone), this);
	if (m_getFriendJob == NULL)
		return -1;
	SharedPtr<job::JobItem> sp(m_getFriendJob);
	int ret = SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(sp);
	m_getFriendDone = 0;
	return ret;
}

int SigninNpManager::OnTicketJobDone(int result, void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	if (self != NULL) {
		self->m_ticketCb(result, self->m_ticketArg);
		self->m_ticketDone = 1;
		return 1;
	}
	return result;
}

int SigninNpManager::OnCredentialJobDone(int result, void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	if (self != NULL) {
		self->m_credCb(result, self->m_credArg);
		self->m_credDone = 1;
		return 1;
	}
	return result;
}

int SigninNpManager::OnClockJobDone(int result, void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	if (self != NULL) {
		self->m_clockCb(result, self->m_clockArg);
		self->m_clockDone = 1;
		return 1;
	}
	return result;
}

int SigninNpManager::OnSetActivityJobDone(int result, void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	if (self != NULL) {
		self->m_setActivityCb(result, self->m_setActivityArg);
		self->m_setActivityDone = 1;
		return 1;
	}
	return result;
}

int SigninNpManager::OnSetFriendJobDone(int result, void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	if (self != NULL) {
		self->m_setFriendCb(result, self->m_setFriendArg);
		self->m_setFriendDone = 1;
		return 1;
	}
	return result;
}

int SigninNpManager::OnGetActivityJobDone(int result, void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	if (self != NULL) {
		self->m_getActivityCb(result, self->m_getActivityArg);
		self->m_getActivityDone = 1;
		return 1;
	}
	return result;
}

int SigninNpManager::OnGetFriendJobDone(int result, void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	if (self != NULL) {
		self->m_getFriendCb(result, self->m_getFriendArg);
		self->m_getFriendDone = 1;
		return 1;
	}
	return result;
}

void SigninNpManager::StartPollSigninState(SigninJobCb cb, void *arg)
{
	m_pollCb = cb;
	m_pollArg = arg;
	MainThreadCallList::Register(OnPollSigninState, this);
}

int SigninNpManager::CheckOnlineStatus()
{
	int state = 0;
	if (signinNpGetOnlineState(&state) != 0)
		return -1;
	int signedIn = signinNpIsSignedIn();
	if (signedIn == 1 && (state == 2 || state == 3))
		return 0;
	return (signedIn == 0) ? 1 : 2;
}

bool SigninNpManager::IsOnlineReady()
{
	int state = 0;
	return (signinNpGetOnlineState(&state) == 0 && (state == 2 || state == 3));
}

void SigninNpManager::OnPollSigninState(void *arg)
{
	SigninNpManager *self = static_cast<SigninNpManager *>(arg);
	int state = 0;
	if (self == NULL || signinNpGetOnlineState(&state) != 0)
		return;
	int signedIn = signinNpIsSignedIn();
	int status;
	if (signedIn == 1 && (state == 2 || state == 3)) {
		status = 0;
	} else {
		status = (signedIn == 0) ? 1 : 2;
		if (status != 1)
			return;
	}
	MainThreadCallList::Unregister(OnPollSigninState, self);
	if (self->m_pollCb != NULL)
		self->m_pollCb(status, self->m_pollArg);
}

} /* namespace nc_dlg */
