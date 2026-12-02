/*
 * PasscodeModel base class: registry-backed passcode storage and shared prompt
 * string lookup (0x81003F38..0x81004550).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <regmgr/regmgr.h>
#include "auth_plugin.h"

using namespace paf;

PasscodeModel::PasscodeModel()
{
}

PasscodeModel::~PasscodeModel()
{
}

int32_t PasscodeModel::Load()
{
	string path = GetRegPath();

	if (path.size() == 0)
		return -1;

	int32_t err = ReadFromRegMgr(path, &m_passcode);

	if (err != 0)
		shellRegMgrLogError(err, 1);
	return err;
}

int32_t PasscodeModel::Save(const string &passcode)
{
	m_passcode = passcode;
	int32_t err = WriteToRegMgr(GetRegPath(), passcode);

	if (err != 0)
		shellRegMgrLogError(err, 1);
	return err;
}

int32_t PasscodeModel::Verify(const string &passcode)
{
	return sce_paf_strcmp(m_passcode.c_str(), passcode.c_str()) != 0;
}

bool PasscodeModel::IsSet()
{
	return m_passcode.size() != 0;
}

const wchar_t *PasscodeModel::GetVerifyPrompt()
{
	return L"";
}

const wchar_t *PasscodeModel::GetSetPrompt()
{
	return L"";
}

const wchar_t *PasscodeModel::GetConfirmSetPrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0x431E5B32));
}

const wchar_t *PasscodeModel::GetCurrentPasscodePrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0xC83C86A8));
}

const wchar_t *PasscodeModel::GetNewPasscodePrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0x2CD8FFB3));
}

const wchar_t *PasscodeModel::GetConfirmNewPrompt()
{
	return Plugin::Find("auth_plugin")->GetString(IDParam((uint32_t)0x03A07570));
}

static inline string SplitCategory(const string &path)
{
	char slash = '/';
	string::size_type pos = path.rfind(&slash, path.size(), 1);

	if (pos == string::npos)
		return string("");
	return path.substr(0, pos);
}

static inline string SplitKey(const string &path)
{
	char slash = '/';
	string::size_type pos = path.rfind(&slash, path.size(), 1);

	if (pos == string::npos)
		return string("");
	return path.substr(pos + 1, path.size());
}

int32_t PasscodeModel::ReadFromRegMgr(const string &path, string *out)
{
	SceSize bufSize = GetBufSize();
	char *buf = new char[bufSize];

	sce_paf_memset(buf, '0', bufSize);

	string category = SplitCategory(path);
	string key = SplitKey(path);
	int32_t err = sceRegMgrGetKeyStr(category.c_str(), key.c_str(), buf, bufSize);

	if (err != 0) {
		*out = "";
		delete[] buf;
		return -4;
	}
	*out = buf;
	delete[] buf;
	return 0;
}

int32_t PasscodeModel::WriteToRegMgr(const string &path, const string &value)
{
	SceSize bufSize = GetBufSize();
	string category = SplitCategory(path);
	string key = SplitKey(path);

	return sceRegMgrSetKeyStr(category.c_str(), key.c_str(), value.c_str(), bufSize);
}
