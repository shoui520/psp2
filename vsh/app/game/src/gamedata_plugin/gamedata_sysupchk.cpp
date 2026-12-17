/*
 * SceGameDataPlugin: HostAuthConfirmCtrl (sysupchk_plugin host firmware check)
 * (0x81059e98..0x8105a054).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <sysupchk.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

HostAuthConfirmCtrl::HostAuthConfirmCtrl()
	: m_mode(0), m_type(0), m_result(0), m_callback(NULL), m_userData(NULL)
{
}

HostAuthConfirmCtrl::~HostAuthConfirmCtrl()
{
	m_type = 0;
	m_result = 0;
	m_userData = NULL;
	m_callback = NULL;
}

void HostAuthConfirmCtrl::StartSysupchk()
{
	ShellSysupchkParam param;
	param.caller = "__main__";
	param.callback = OnSysupchkFinish;
	param.reserved = (void *)OnUnloadDone;
	param.checkMode = 1;
	param.dialogMode = 4;
	param.launchMode = 1;
	param.acceptedFlag = (m_mode == 1) ? 1 : 0;
	param.npCacheOpt = 1;
	param.arg = this;

	ShellSysupchkInitParam initParam;
	initParam.SetParam(param);
	initParam.Load(NULL, 0);
}

int32_t HostAuthConfirmCtrl::Open(int32_t mode, int32_t type, DoneCallback cb, void *userData)
{
	int32_t ret = (int32_t)0x80104800;
	if (cb != NULL) {
		m_callback = cb;
		m_userData = userData;
		m_mode = mode;
		m_type = type;
		if (type == 1) {
			StartSysupchk();
			ret = 0;
		}
	}
	return ret;
}

void HostAuthConfirmCtrl::OnUnloadDone(void *userData)
{
	HostAuthConfirmCtrl *self = (HostAuthConfirmCtrl *)userData;
	if (self != NULL && self->m_callback != NULL)
		self->m_callback(self->m_result, self->m_userData);
}

void HostAuthConfirmCtrl::OnSysupchkFinish(int32_t status, void *userData)
{
	HostAuthConfirmCtrl *self = (HostAuthConfirmCtrl *)userData;
	if (self->m_mode != 1 && (status & 0xF0) == 0x10)
		self->m_result = 0;
	else
		self->m_result = (int32_t)0x80104806;
	paf::Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
}
