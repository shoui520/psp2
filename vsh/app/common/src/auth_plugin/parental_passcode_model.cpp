/*
 * ParentalPasscodeModel: parental control passcode backed by SceRegMgrForGame
 * system parameter 0x186122 and /CONFIG/SECURITY/PARENTAL/passcode
 * (0x810012E4..0x8100155A).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <regmgr/regmgr.h>
#include "auth_plugin.h"

using namespace paf;

ParentalPasscodeModel *ParentalPasscodeModel::s_instance = NULL;

int32_t ParentalPasscodeModel::ResetAttempts()
{
	return 0;
}

int32_t ParentalPasscodeModel::GetTimesLeft()
{
	return -1;
}

int32_t ParentalPasscodeModel::DecrementTimesLeft()
{
	return 0;
}

bool ParentalPasscodeModel::IsLockedOut()
{
	return false;
}

int32_t ParentalPasscodeModel::SetLockout()
{
	return 0;
}

const wchar_t *ParentalPasscodeModel::GetVerifyPrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0x9259FDD8));
}

const wchar_t *ParentalPasscodeModel::GetSetPrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0x1DFC949B));
}

ParentalPasscodeModel *ParentalPasscodeModel::Instance()
{
	if (s_instance == NULL)
		s_instance = new ParentalPasscodeModel();
	return s_instance;
}

void ParentalPasscodeModel::Destroy()
{
	if (s_instance != NULL)
		delete s_instance;
	s_instance = NULL;
}

int32_t ParentalPasscodeModel::ReadFromRegMgr(const string &path, string *out)
{
	SceSize bufSize = GetBufSize() + 1;
	char *buf = new char[bufSize];

	sce_paf_memset(buf, '0', bufSize);
	if (sceRegMgrSystemParamGetStr(0x186122, buf, bufSize) != 0) {
		*out = "";
		delete[] buf;
		return -4;
	}
	*out = buf;
	delete[] buf;
	return 0;
}

SceSize ParentalPasscodeModel::GetBufSize()
{
	return 5;
}

string ParentalPasscodeModel::GetRegPath()
{
	return string("/CONFIG/SECURITY/PARENTAL/passcode");
}

ParentalPasscodeModel::~ParentalPasscodeModel()
{
}
