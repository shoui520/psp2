/*
 * ScreenLockPasscodeModel: screen lock passcode with attempt counter and
 * 60-minute lockout persisted under /CONFIG/SECURITY/SCREEN_LOCK
 * (0x8100155A..0x81001964).
 */
#include <stddef.h>
#include <stdint.h>
#include <rtc/rtc.h>
#include <regmgr/regmgr.h>
#include "auth_plugin.h"

using namespace paf;

ScreenLockPasscodeModel *ScreenLockPasscodeModel::s_instance = NULL;

int32_t ScreenLockPasscodeModel::Load()
{
	int32_t err = PasscodeModel::Load();

	if (err != 0)
		return err;

	if (sceRegMgrGetKeyInt("/CONFIG/SECURITY/SCREEN_LOCK", "times_left", &m_timesLeft) != 0)
		return -4;

	int32_t lockTime = 0;

	if (sceRegMgrGetKeyInt("/CONFIG/SECURITY/SCREEN_LOCK", "input_lock_time", &lockTime) != 0)
		return -4;

	m_lockTime = (uint32_t)lockTime;
	return 0;
}

int32_t ScreenLockPasscodeModel::ResetAttempts()
{
	m_timesLeft = 5;
	if (sceRegMgrSetKeyInt("/CONFIG/SECURITY/SCREEN_LOCK", "times_left", 5) != 0)
		return -4;

	m_lockTime = 0;
	if (sceRegMgrSetKeyInt("/CONFIG/SECURITY/SCREEN_LOCK", "input_lock_time", 0) != 0)
		return -4;

	return 0;
}

int32_t ScreenLockPasscodeModel::GetTimesLeft()
{
	return m_timesLeft;
}

int32_t ScreenLockPasscodeModel::DecrementTimesLeft()
{
	--m_timesLeft;
	if (sceRegMgrSetKeyInt("/CONFIG/SECURITY/SCREEN_LOCK", "times_left", m_timesLeft) != 0)
		return -4;
	return 0;
}

bool ScreenLockPasscodeModel::IsLockedOut()
{
	if (m_timesLeft > 0)
		return false;

	rtc::Tick tick = 0;

	rtc::GetCurrentTick(&tick);
	rtc::TickAddMinutes(&tick, &tick, 0);
	rtc::TickAddYears(&tick, &tick, -2000);
	uint32_t now = (uint32_t)((tick / 1000ULL) / 1000ULL);

	if (m_lockTime <= now) {
		ResetAttempts();
		return false;
	}
	return true;
}

int32_t ScreenLockPasscodeModel::SetLockout()
{
	rtc::Tick tick = 0;

	rtc::GetCurrentTick(&tick);
	rtc::TickAddMinutes(&tick, &tick, 60);
	rtc::TickAddYears(&tick, &tick, -2000);
	m_lockTime = (uint32_t)((tick / 1000ULL) / 1000ULL);

	if (sceRegMgrSetKeyInt("/CONFIG/SECURITY/SCREEN_LOCK", "input_lock_time",
			       (int32_t)m_lockTime) != 0)
		return -4;
	return 0;
}

const wchar_t *ScreenLockPasscodeModel::GetVerifyPrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0xBAAA38F8));
}

const wchar_t *ScreenLockPasscodeModel::GetSetPrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0x8BD6AFE9));
}

ScreenLockPasscodeModel *ScreenLockPasscodeModel::Instance()
{
	if (s_instance == NULL) {
		ScreenLockPasscodeModel *inst = new ScreenLockPasscodeModel();
		if (inst != NULL) {
			inst->m_lockTime = 0;
			inst->m_timesLeft = -1;
		}
		s_instance = inst;
	}
	return s_instance;
}

void ScreenLockPasscodeModel::Destroy()
{
	if (s_instance != NULL)
		delete s_instance;
	s_instance = NULL;
}

SceSize ScreenLockPasscodeModel::GetBufSize()
{
	return 32;
}

string ScreenLockPasscodeModel::GetRegPath()
{
	return string("/CONFIG/SECURITY/SCREEN_LOCK/passcode");
}

ScreenLockPasscodeModel::~ScreenLockPasscodeModel()
{
}
