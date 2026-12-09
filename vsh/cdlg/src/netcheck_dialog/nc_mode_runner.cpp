/*
 * nc_mode_runner.cpp: NetCheckModeRunner state machine (0x810033AC..0x810036FB).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "src/livespace_db/lsdb_keys.h"
#include "nc_common.h"

namespace nc_dlg {

NetCheckModeRunner::NetCheckModeRunner()
	: m_finishCb(NULL),
	  m_currentMode(NULL),
	  m_stateFn(NULL),
	  m_mode(0)
{
}

NetCheckModeRunner::~NetCheckModeRunner()
{
	if (m_finishCb != NULL) {
		delete m_finishCb;
		m_finishCb = NULL;
	}
	m_stateFn = NULL;
}

int NetCheckModeRunner::AdvanceState(int prevResult)
{
	if (m_currentMode != NULL) {
		delete m_currentMode;
		m_currentMode = NULL;
	}

	int res = (this->*m_stateFn)(prevResult);
	if (res == 0 && m_currentMode != NULL) {
		NetCheckResultCallback *cb =
			new MemberResultCallback<NetCheckModeRunner>(
				this, (void (NetCheckModeRunner::*)(int))&NetCheckModeRunner::AdvanceState);
		m_currentMode->Start(cb);
		return 0;
	}

	NetCheckNetCtlMgr::Destroy();
	NetCheckNpMgr::Destroy();
	if (m_currentMode != NULL) {
		delete m_currentMode;
		m_currentMode = NULL;
	}
	if (m_finishCb != NULL) {
		NetCheckResultCallback *cb = m_finishCb;
		m_finishCb = NULL;
		cb->OnResult(res);
		delete cb;
	}
	return 0;
}

int NetCheckModeRunner::Start(NetCheckResultCallback *cb)
{
	m_finishCb = cb;
	if (m_mode == 0) {
		m_mode = NC_ERR_ADHOC_FAILED;
		g_ctrl->m_result = NC_ERR_ADHOC_FAILED;
	} else if (m_mode == 1 || m_mode == 4 || m_mode == 5 || m_mode == 6 || m_mode == 7) {
		if (NetCheckNetCtlMgr::Create() != 0) {
			m_mode = NC_ERR_NO_MEMORY;
			g_ctrl->m_result = NC_ERR_NO_MEMORY;
		}
	} else if (m_mode == 2 || m_mode == 3) {
		if (NetCheckNpMgr::Create() != 0) {
			m_mode = NC_ERR_NO_MEMORY;
			g_ctrl->m_result = NC_ERR_NO_MEMORY;
		}
	}
	m_stateFn = &NetCheckModeRunner::StateCreateMode;
	return AdvanceState(0);
}

void NetCheckModeRunner::Abort()
{
	if (m_currentMode != NULL)
		m_currentMode->Cancel();
}

void NetCheckModeRunner::Stop()
{
	if (m_currentMode != NULL)
		m_currentMode->Cancel();
}

void NetCheckModeRunner::SetMode(int mode)
{
	m_mode = mode;
}

int NetCheckModeRunner::StateCreateMode(int prevResult)
{
	switch (m_mode) {
	case 1:
	case 5:
	case 6:
	case 7:
		m_currentMode = new NetCheckAdhocMode();
		m_stateFn = &NetCheckModeRunner::OnAdhocModeDone;
		break;
	case 2:
		m_currentMode = new NetCheckPSNMode();
		m_stateFn = &NetCheckModeRunner::OnPsnModeDone;
		break;
	case 3:
		m_currentMode = new NetCheckPSNOnlineMode();
		m_stateFn = &NetCheckModeRunner::OnPsnOnlineModeDone;
		break;
	case 4:
		m_currentMode = new NetCheckPS3ConnectMode();
		m_stateFn = &NetCheckModeRunner::OnPs3ModeDone;
		break;
	default:
		m_currentMode = new NetCheckErrorMode();
		m_stateFn = &NetCheckModeRunner::OnErrorModeDone;
		break;
	}
	return prevResult;
}

int NetCheckModeRunner::OnErrorModeDone(int result)
{
	return result;
}

int NetCheckModeRunner::OnAdhocModeDone(int result)
{
	return result;
}

int NetCheckModeRunner::OnPsnModeDone(int result)
{
	return result;
}

int NetCheckModeRunner::OnPsnOnlineModeDone(int result)
{
	return result;
}

int NetCheckModeRunner::OnPs3ModeDone(int result)
{
	return result;
}

} /* namespace nc_dlg */
