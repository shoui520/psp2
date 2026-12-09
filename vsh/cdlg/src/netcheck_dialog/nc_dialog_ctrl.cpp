/*
 * nc_dialog_ctrl.cpp: SceNetCheckDialogCtrl singleton and subsystem lifecycle
 * (0x810009DC..0x81000E03).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

namespace nc_dlg {

SceNetCheckDialogCtrl *g_ctrl = NULL;

SceNetCheckDialogCtrl::SceNetCheckDialogCtrl()
	: m_modeRunner(NULL),
	  m_finished(false),
	  m_needNetCtlCheck(false),
	  m_needPatchCacheCheck(false),
	  m_needImpsCheck(false),
	  m_aborted(false),
	  m_npEnvSupported1(false),
	  m_npEnvSupported2(false),
	  m_waitingAgeCheck(false),
	  m_result(0),
	  m_bgColor(NULL),
	  m_ageCheckCallback(NULL),
	  m_ageCheckArg(NULL),
	  m_psnResultCode(0),
	  m_mode(0),
	  m_timeoutUs(0),
	  m_defaultAgeRestriction(-1),
	  m_ageRestrictionCount(0),
	  m_ageRestriction(NULL),
	  m_useAgeRestriction(false),
	  m_parentalDialogId(-1),
	  m_hasScheduledCb(false),
	  m_scheduledCb(NULL),
	  m_scheduledArg(NULL)
{
	sce_paf_memset(&m_initArg, 0, sizeof(m_initArg));
	sce_paf_memset(&m_ps3Param, 0, sizeof(m_ps3Param));
	sce_paf_memset(&m_ps3Info, 0, sizeof(m_ps3Info));
	sce_paf_memset(&m_npCommId, 0, sizeof(m_npCommId));
	sce_paf_memset(&m_groupName, 0, sizeof(m_groupName));
}

void CreateSubsystems(paf::Plugin *plugin)
{
	g_ctrl = new SceNetCheckDialogCtrl();
	GuiInit(plugin);
	NetCheckJobQueueMgr::Create();
	NetCheckJobQueueMgr::Instance()->Init();
	JobMgrCreate();
}

void StopSubsystems()
{
	if (g_ctrl != NULL && g_ctrl->m_modeRunner != NULL)
		g_ctrl->m_modeRunner->Stop();
}

void DestroySubsystems()
{
	if (g_ctrl != NULL) {
		delete g_ctrl;
		g_ctrl = NULL;
	}
	JobMgrDestroy();
	NetCheckJobQueueMgr::Destroy();
	GuiTerm();
}

SceNetCheckDialogCtrl::~SceNetCheckDialogCtrl()
{
	if (m_modeRunner != NULL) {
		delete m_modeRunner;
		m_modeRunner = NULL;
	}
	m_ageCheckCallback = NULL;
}

void SceNetCheckDialogCtrl::OnModeFinished(int result)
{
	m_finished = true;
	m_result = result;
	if (m_modeRunner != NULL) {
		delete m_modeRunner;
		m_modeRunner = NULL;
	}
}

int SceNetCheckDialogCtrl::StartMode(int mode)
{
	m_modeRunner = new NetCheckModeRunner();
	if (m_modeRunner == NULL) {
		m_finished = true;
		m_result = NC_ERR_NO_MEMORY;
		return NC_ERR_NO_MEMORY;
	}
	m_modeRunner->SetMode(mode);
	SendModeNotification(mode);

	if (m_useAgeRestriction) {
		int err = ValidateAgeRestrictionParam(m_defaultAgeRestriction,
						      m_ageRestriction,
						      m_ageRestrictionCount);
		if (err != 0) {
			m_result = err;
			m_finished = true;
			delete m_modeRunner;
			m_modeRunner = NULL;
			return 0;
		}
		if (IsParentalControlDebugEnabled()) {
			int dlgId = GuiShowParentalControlInfo(m_defaultAgeRestriction,
							       m_ageRestriction,
							       m_ageRestrictionCount,
							       OnParentalDialogClosed,
							       this);
			if (dlgId < 0) {
				m_result = dlgId;
				m_finished = true;
				delete m_modeRunner;
				m_modeRunner = NULL;
				return dlgId;
			}
			m_parentalDialogId = dlgId;
			return dlgId;
		}
	}

	NetCheckResultCallback *cb =
		new MemberResultCallback<SceNetCheckDialogCtrl>(
			this, &SceNetCheckDialogCtrl::OnModeFinished);
	return m_modeRunner->Start(cb);
}

void SceNetCheckDialogCtrl::RequestAbort()
{
	if (!m_aborted && m_modeRunner != NULL) {
		m_aborted = true;
		m_modeRunner->Abort();
	}
}

int SceNetCheckDialogCtrl::GetResult(int *outResult)
{
	*outResult = m_result;
	return 0;
}

void SceNetCheckDialogCtrl::EmptyHook()
{
}

void SceNetCheckDialogCtrl::DispatchAgeCheckCallback(int status)
{
	if (!m_aborted && m_ageCheckCallback != NULL)
		m_ageCheckCallback(status, m_ageCheckArg);
}

int SceNetCheckDialogCtrl::PollNpStatus()
{
	int state = 0;
	if (GetNpSigninState(&state) != 0)
		return -1;
	int status = CheckNpStatus();
	if (status == 1 && (state == 2 || state == 3))
		return 0;
	return (status == 0) ? 1 : -1;
}

void SceNetCheckDialogCtrl::SetGroupName(const SceNetAdhocctlGroupName *groupName)
{
	if (groupName != NULL)
		sce_paf_memcpy(&m_groupName, groupName, sizeof(m_groupName));
}

void SceNetCheckDialogCtrl::OnParentalDialogClosed(int dialogId, int button, void *arg)
{
	(void)dialogId;
	(void)button;
	SceNetCheckDialogCtrl *self = (SceNetCheckDialogCtrl *)arg;
	if (self == NULL)
		return;
	GuiCloseDialog(self->m_parentalDialogId);
	NetCheckResultCallback *cb =
		new MemberResultCallback<SceNetCheckDialogCtrl>(
			self, &SceNetCheckDialogCtrl::OnModeFinished);
	self->m_modeRunner->Start(cb);
}

void SceNetCheckDialogCtrl::ScheduleCallback(void (*fn)(void *), void *arg)
{
	m_scheduledCb = fn;
	m_scheduledArg = arg;
	m_hasScheduledCb = true;
}

void SceNetCheckDialogCtrl::DispatchScheduledCallback()
{
	m_hasScheduledCb = false;
	if (!m_aborted && m_scheduledCb != NULL)
		m_scheduledCb(m_scheduledArg);
}

} /* namespace nc_dlg */
