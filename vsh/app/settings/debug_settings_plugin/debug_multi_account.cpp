/*
 * Debug settings — MultiAccountEntry, MultiAccountManager, AccountMangerWorker
 * (0x8103f9fc..0x8104230c CEX).
 */
#include "debug_multi_account.h"
#include "debug_settings_plugin.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <dir/dir.h>
#include <kernel/regmgr.h>

#define MULTI_ACCOUNT_MAX      64
#define MULTI_ACCOUNT_LEGACY   16

static char s_iniKeyBuf[0x40];
static char s_regKeyBuf[0x40];

static bool s_defaultsLoaded = false;
static SceUInt8 s_defAccountId[8];
static char s_defLoginId[68];
static char s_defPassword[32];
static char s_defEnv[20];
static char s_defCountry[4];
static char s_defLang[8];
static char s_defFbAccount[320];
static char s_defFbSessionKey[152];
static char s_defFbSessionSecret[36];
static char s_defFbUid[24];
static char s_defFbAccessToken[256];
static SceInt32 s_defEnableNp;
static SceInt32 s_defNavOnly;

void MultiAccountEntry::setName(const paf::string &name)
{
	m_name = name;
}
static SceInt32 s_defYob;
static SceInt32 s_defMob;
static SceInt32 s_defDob;
static SceInt32 s_defHasSubaccount;
static SceInt32 s_defPrivacy;
static SceInt32 s_defAutoDownload;
static SceInt32 s_defFakePlus;
static SceInt32 s_defFbShareTrophy;
static SceInt32 s_defFbSharePurchase;
static SceInt32 s_defFbShareRating;
static SceInt32 s_defFbGameInteg;

static void *multiAccountIniAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

static void multiAccountIniFree(void *ptr)
{
	sce_paf_free(ptr);
}

static void initNpRegKeys(RegMgrKeyInfo *keys)
{
	for (int i = 0; i < 11; ++i)
		keys[i].size = sizeof(RegMgrKeyInfo);

	keys[0].name = "enable_np";
	keys[0].type = 0;
	keys[0].valueSize = 4;

	keys[1].name = "account_id";
	keys[1].type = 2;
	keys[1].valueSize = 8;

	keys[2].name = "login_id";
	keys[2].type = 1;
	keys[2].valueSize = 65;

	keys[3].name = "password";
	keys[3].type = 1;
	keys[3].valueSize = 31;

	keys[4].name = "env";
	keys[4].type = 1;
	keys[4].valueSize = 17;

	keys[5].name = "country";
	keys[5].type = 1;
	keys[5].valueSize = 3;

	keys[6].name = "lang";
	keys[6].type = 1;
	keys[6].valueSize = 6;

	keys[7].name = "yob";
	keys[7].type = 0;
	keys[7].valueSize = 4;

	keys[8].name = "mob";
	keys[8].type = 0;
	keys[8].valueSize = 4;

	keys[9].name = "dob";
	keys[9].type = 0;
	keys[9].valueSize = 4;

	keys[10].name = "has_subaccount";
	keys[10].type = 0;
	keys[10].valueSize = 4;
}

static void initFbRegKeys(RegMgrKeyInfo *keys)
{
	for (int i = 0; i < 9; ++i)
		keys[i].size = sizeof(RegMgrKeyInfo);

	keys[0].name = "account";
	keys[0].type = 1;
	keys[0].valueSize = 320;

	keys[1].name = "session_key";
	keys[1].type = 1;
	keys[1].valueSize = 151;

	keys[2].name = "session_secret";
	keys[2].type = 1;
	keys[2].valueSize = 33;

	keys[3].name = "uid";
	keys[3].type = 1;
	keys[3].valueSize = 21;

	keys[4].name = "access_token";
	keys[4].type = 1;
	keys[4].valueSize = 256;

	keys[5].name = "share_trophy";
	keys[5].type = 0;
	keys[5].valueSize = 4;

	keys[6].name = "share_purchase";
	keys[6].type = 0;
	keys[6].valueSize = 4;

	keys[7].name = "share_rating";
	keys[7].type = 0;
	keys[7].valueSize = 4;

	keys[8].name = "game_integrations";
	keys[8].type = 0;
	keys[8].valueSize = 4;
}

MultiAccountEntry::MultiAccountEntry(SceInt32 index)
	: m_ini(NULL), m_index(index), m_valid(false)
{
	m_name.assign(NULL, 0);
}

MultiAccountEntry::~MultiAccountEntry()
{
}

const paf::string &MultiAccountEntry::getLoginId(void) const
{
	return m_loginId;
}

SceInt32 MultiAccountEntry::setValid(bool valid)
{
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Valid");
	SceInt32 ret = m_ini->setBool(NULL, s_iniKeyBuf, valid);
	if (ret == 0) {
		m_ini->flush();
		m_valid = valid;
	}
	return ret;
}

SceInt32 MultiAccountEntry::saveName(void)
{
	if (m_index < MULTI_ACCOUNT_LEGACY) {
		char nameBuf[32];
		sce_paf_strncpy(nameBuf, m_name.c_str(), sizeof(nameBuf));
		sce_paf_memset(s_regKeyBuf, 0, sizeof(s_regKeyBuf));
		sce_paf_snprintf(s_regKeyBuf, sizeof(s_regKeyBuf), "accountname_%02d", m_index);
		sceRegMgrSetKeyStr("/CONFIG/NP_MULTI", s_regKeyBuf, nameBuf, sizeof(nameBuf));
	}
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Name");
	SceInt32 ret = m_ini->setString(NULL, s_iniKeyBuf, m_name.c_str());
	if (ret != 0)
		return ret;
	m_ini->flush();
	return 0;
}

void MultiAccountEntry::loadName(void)
{
	m_name.assign(NULL, 0);
	if (m_valid) {
		char buf[32];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
		sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Name");
		if (m_ini->getString(NULL, s_iniKeyBuf, buf, sizeof(buf)) == 0)
			m_name = buf;

		if (m_index < MULTI_ACCOUNT_LEGACY) {
			char regBuf[32];
			sce_paf_memset(regBuf, 0, sizeof(regBuf));
			sce_paf_memset(s_regKeyBuf, 0, sizeof(s_regKeyBuf));
			sce_paf_snprintf(s_regKeyBuf, sizeof(s_regKeyBuf), "accountname_%02d", m_index);
			if (sceRegMgrGetKeyStr("/CONFIG/NP_MULTI", s_regKeyBuf, regBuf, sizeof(regBuf)) == 0) {
				paf::string regStr(regBuf);
				if (sce_paf_strcmp(m_name.c_str(), regStr.c_str()) != 0) {
					m_name = regBuf;
					saveName();
				}
			}
		}
	}
	if (m_name.size() == 0) {
		char defName[32];
		sce_paf_memset(defName, 0, sizeof(defName));
		sce_paf_snprintf(defName, sizeof(defName), "account%02d", m_index);
		m_name = defName;
		if (m_valid)
			saveName();
	}
}

SceInt32 MultiAccountEntry::loadFromIni(void)
{
	SceInt32 val = 0;
	SceUInt8 accountId[8];
	char loginId[65];
	char password[31];
	char env[17];
	char country[3];
	char lang[6];
	char fbAccount[320];
	char fbSessionKey[151];
	char fbSessionSecret[33];
	char fbUid[21];
	char fbAccessToken[256];

	sce_paf_memset(fbAccount, 0, sizeof(fbAccount));
	sce_paf_memset(fbSessionKey, 0, sizeof(fbSessionKey));
	sce_paf_memset(fbSessionSecret, 0, sizeof(fbSessionSecret));
	sce_paf_memset(fbUid, 0, sizeof(fbUid));
	sce_paf_memset(fbAccessToken, 0, sizeof(fbAccessToken));

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "EnableNp");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_enableNp = val;

	sce_paf_memset(accountId, 0, sizeof(accountId));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "AccountId");
	if (m_ini->getBinary(NULL, s_iniKeyBuf, accountId, sizeof(accountId)) == 0)
		sce_paf_memcpy(m_accountId, accountId, sizeof(accountId));

	sce_paf_memset(loginId, 0, sizeof(loginId));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "LoginId");
	if (m_ini->getString(NULL, s_iniKeyBuf, loginId, sizeof(loginId)) == 0)
		m_loginId = loginId;

	sce_paf_memset(password, 0, sizeof(password));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Password");
	if (m_ini->getString(NULL, s_iniKeyBuf, password, sizeof(password)) == 0)
		m_password = password;

	sce_paf_memset(env, 0, sizeof(env));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Env");
	if (m_ini->getString(NULL, s_iniKeyBuf, env, sizeof(env)) == 0)
		m_env = env;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "NavOnly");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_navOnly = val;

	sce_paf_memset(country, 0, sizeof(country));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Country");
	if (m_ini->getString(NULL, s_iniKeyBuf, country, sizeof(country)) == 0)
		m_country = country;

	sce_paf_memset(lang, 0, sizeof(lang));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Lang");
	if (m_ini->getString(NULL, s_iniKeyBuf, lang, sizeof(lang)) == 0)
		m_lang = lang;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Yob");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_yob = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Mob");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_mob = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Dob");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_dob = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "HasSubAccount");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_hasSubaccount = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Privacy");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_privacyConfirmation = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "AutoDownload");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_autoDownload = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FakePlus");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_fakePlus = val;

	sce_paf_memset(fbAccount, 0, sizeof(fbAccount));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbAccount");
	if (m_ini->getString(NULL, s_iniKeyBuf, fbAccount, sizeof(fbAccount)) == 0)
		m_fbAccount = fbAccount;

	sce_paf_memset(fbSessionKey, 0, sizeof(fbSessionKey));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbSessionKey");
	if (m_ini->getString(NULL, s_iniKeyBuf, fbSessionKey, sizeof(fbSessionKey)) == 0)
		m_fbSessionKey = fbSessionKey;

	sce_paf_memset(fbSessionSecret, 0, sizeof(fbSessionSecret));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbSessionSecret");
	if (m_ini->getString(NULL, s_iniKeyBuf, fbSessionSecret, sizeof(fbSessionSecret)) == 0)
		m_fbSessionSecret = fbSessionSecret;

	sce_paf_memset(fbUid, 0, sizeof(fbUid));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbUid");
	if (m_ini->getString(NULL, s_iniKeyBuf, fbUid, sizeof(fbUid)) == 0)
		m_fbUid = fbUid;

	sce_paf_memset(fbAccessToken, 0, sizeof(fbAccessToken));
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbAccessToken");
	if (m_ini->getString(NULL, s_iniKeyBuf, fbAccessToken, sizeof(fbAccessToken)) == 0)
		m_fbAccessToken = fbAccessToken;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbShareTrophy");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_fbShareTrophy = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbSharePurchase");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_fbSharePurchase = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbShareRating");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_fbShareRating = val;

	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "FbGameInteg");
	if (m_ini->getInt(NULL, s_iniKeyBuf, &val) == 0)
		m_fbGameInteg = val;

	return 0;
}

SceInt32 MultiAccountEntry::loadDefaults(void)
{
	if (!s_defaultsLoaded) {
		RegMgrKeyInfo npKeys[11];
		initNpRegKeys(npKeys);
		npKeys[0].value = 0;
		npKeys[1].data = s_defAccountId;
		npKeys[2].data = s_defLoginId;
		npKeys[3].data = s_defPassword;
		npKeys[4].data = s_defEnv;
		npKeys[5].data = s_defCountry;
		npKeys[6].data = s_defLang;
		npKeys[7].value = 0;
		npKeys[8].value = 0;
		npKeys[9].value = 0;
		npKeys[10].value = 0;

		SceInt32 err = sceRegMgrGetInitVals("/CONFIG/NP", npKeys, 11);
		if (err != 0)
			debugShowError(err);

		s_defEnableNp = npKeys[0].value;
		s_defYob = npKeys[7].value;
		s_defMob = npKeys[8].value;
		s_defDob = npKeys[9].value;
		s_defHasSubaccount = npKeys[10].value;

		err = sceRegMgrGetKeyStr("/CONFIG/NP", "env", s_defEnv, 17);
		if (err != 0)
			debugShowError(err);

		RegMgrKeyInfo singleKey;
		singleKey.size = sizeof(RegMgrKeyInfo);
		singleKey.name = "nav_only";
		singleKey.type = 0;
		singleKey.valueSize = 4;
		singleKey.value = 0;
		if (isDebugMenuAllowed(0)) {
			err = sceRegMgrGetInitVals("/CONFIG/NP", &singleKey, 1);
			if (err != 0)
				debugShowError(err);
		}
		s_defNavOnly = singleKey.value;

		singleKey.name = "privacy_confirmation";
		singleKey.value = 0;
		err = sceRegMgrGetInitVals("/CONFIG/NP2", &singleKey, 1);
		if (err != 0)
			debugShowError(err);
		s_defPrivacy = singleKey.value;

		singleKey.name = "auto_download";
		singleKey.value = 0;
		err = sceRegMgrGetInitVals("/CONFIG/NP2", &singleKey, 1);
		if (err != 0)
			debugShowError(err);
		s_defAutoDownload = singleKey.value;

		s_defFakePlus = 0;

		RegMgrKeyInfo fbKeys[9];
		initFbRegKeys(fbKeys);
		fbKeys[0].data = s_defFbAccount;
		fbKeys[1].data = s_defFbSessionKey;
		fbKeys[2].data = s_defFbSessionSecret;
		fbKeys[3].data = s_defFbUid;
		fbKeys[4].data = s_defFbAccessToken;
		fbKeys[5].value = 0;
		fbKeys[6].value = 0;
		fbKeys[7].value = 0;
		fbKeys[8].value = 0;
		sceRegMgrGetInitVals("/CONFIG/NP2/FACEBOOK", fbKeys, 9);
		s_defFbShareTrophy = fbKeys[5].value;
		s_defFbSharePurchase = fbKeys[6].value;
		s_defFbShareRating = fbKeys[7].value;
		s_defFbGameInteg = fbKeys[8].value;

		s_defaultsLoaded = true;
	}

	m_enableNp = s_defEnableNp;
	sce_paf_memcpy(m_accountId, s_defAccountId, sizeof(m_accountId));
	m_loginId = s_defLoginId;
	m_password = s_defPassword;
	m_env = s_defEnv;
	m_navOnly = s_defNavOnly;
	m_country = s_defCountry;
	m_lang = s_defLang;
	m_yob = s_defYob;
	m_mob = s_defMob;
	m_dob = s_defDob;
	m_hasSubaccount = s_defHasSubaccount;
	m_privacyConfirmation = s_defPrivacy;
	m_autoDownload = s_defAutoDownload;
	m_fakePlus = s_defFakePlus;
	m_fbAccount = s_defFbAccount;
	m_fbSessionKey = s_defFbSessionKey;
	m_fbSessionSecret = s_defFbSessionSecret;
	m_fbUid = s_defFbUid;
	m_fbAccessToken = s_defFbAccessToken;
	m_fbShareTrophy = s_defFbShareTrophy;
	m_fbSharePurchase = s_defFbSharePurchase;
	m_fbShareRating = s_defFbShareRating;
	m_fbGameInteg = s_defFbGameInteg;
	return 0;
}

SceInt32 MultiAccountEntry::init(IniFileAccessor *ini, bool isCurrent)
{
	m_ini = ini;
	bool valid = false;
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Valid");
	if (ini->getBool(NULL, s_iniKeyBuf, &valid) != 0)
		valid = false;
	m_valid = valid;
	loadDefaults();
	if (valid)
		loadFromIni();
	if (isCurrent)
		setValid(true);
	loadName();
	return 0;
}

SceInt32 MultiAccountEntry::backupFromRegistry(void)
{
	SceUInt8 accountId[8];
	char loginId[65];
	char password[31];
	char env[17];
	char country[3];
	char lang[6];
	char fbAccount[320];
	char fbSessionKey[151];
	char fbSessionSecret[33];
	char fbUid[21];
	char fbAccessToken[256];

	sce_paf_memset(accountId, 0, sizeof(accountId));
	sce_paf_memset(loginId, 0, sizeof(loginId));
	sce_paf_memset(password, 0, sizeof(password));
	sce_paf_memset(env, 0, sizeof(env));
	sce_paf_memset(country, 0, sizeof(country));
	sce_paf_memset(lang, 0, sizeof(lang));
	sce_paf_memset(fbAccount, 0, sizeof(fbAccount));
	sce_paf_memset(fbSessionKey, 0, sizeof(fbSessionKey));
	sce_paf_memset(fbSessionSecret, 0, sizeof(fbSessionSecret));
	sce_paf_memset(fbUid, 0, sizeof(fbUid));
	sce_paf_memset(fbAccessToken, 0, sizeof(fbAccessToken));

	RegMgrKeyInfo npKeys[11];
	initNpRegKeys(npKeys);
	npKeys[0].value = 0;
	npKeys[1].data = accountId;
	npKeys[2].data = loginId;
	npKeys[3].data = password;
	npKeys[4].data = env;
	npKeys[5].data = country;
	npKeys[6].data = lang;
	npKeys[7].value = 0;
	npKeys[8].value = 0;
	npKeys[9].value = 0;
	npKeys[10].value = 0;

	SceInt32 err = sceRegMgrGetKeys("/CONFIG/NP", npKeys, 11);
	if (err != 0)
		debugShowError(err);

	SceInt32 navOnly = 0;
	if (isDebugMenuAllowed(0)) {
		err = sceRegMgrGetKeyInt("/CONFIG/NP", "nav_only", &navOnly);
		if (err != 0)
			debugShowError(err);
	}
	SceInt32 privacy = 0;
	err = sceRegMgrGetKeyInt("/CONFIG/NP2", "privacy_confirmation", &privacy);
	if (err != 0)
		debugShowError(err);
	SceInt32 autoDownload = 0;
	err = sceRegMgrGetKeyInt("/CONFIG/NP2", "auto_download", &autoDownload);
	if (err != 0)
		debugShowError(err);

	RegMgrKeyInfo fbKeys[9];
	initFbRegKeys(fbKeys);
	fbKeys[0].data = fbAccount;
	fbKeys[1].data = fbSessionKey;
	fbKeys[2].data = fbSessionSecret;
	fbKeys[3].data = fbUid;
	fbKeys[4].data = fbAccessToken;
	fbKeys[5].value = 0;
	fbKeys[6].value = 0;
	fbKeys[7].value = 0;
	fbKeys[8].value = 0;
	err = sceRegMgrGetKeys("/CONFIG/NP2/FACEBOOK", fbKeys, 9);
	if (err != 0)
		debugShowError(err);

	SceInt32 firstErr = 0;
	SceInt32 r;

#define SET_INI_INT(suffix, value) do { \
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf)); \
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, (suffix)); \
	r = m_ini->setInt(NULL, s_iniKeyBuf, (value)); \
	if (r != 0 && firstErr == 0) firstErr = r; \
} while (0)

#define SET_INI_STR(suffix, value) do { \
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf)); \
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, (suffix)); \
	r = m_ini->setString(NULL, s_iniKeyBuf, (value)); \
	if (r != 0 && firstErr == 0) firstErr = r; \
} while (0)

	SET_INI_INT("EnableNp", npKeys[0].value);
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "AccountId");
	r = m_ini->setBinary(NULL, s_iniKeyBuf, accountId, sizeof(accountId));
	if (r != 0 && firstErr == 0)
		firstErr = r;
	SET_INI_STR("LoginId", loginId);
	SET_INI_STR("Password", password);
	SET_INI_STR("Env", env);
	SET_INI_INT("NavOnly", navOnly);
	SET_INI_STR("Country", country);
	SET_INI_STR("Lang", lang);
	SET_INI_INT("Yob", npKeys[7].value);
	SET_INI_INT("Mob", npKeys[8].value);
	SET_INI_INT("Dob", npKeys[9].value);
	SET_INI_INT("HasSubAccount", npKeys[10].value);
	SET_INI_INT("Privacy", privacy);
	SET_INI_INT("AutoDownload", autoDownload);
	SET_INI_INT("FakePlus", 0);
	SET_INI_STR("FbAccount", fbAccount);
	SET_INI_STR("FbSessionKey", fbSessionKey);
	SET_INI_STR("FbSessionSecret", fbSessionSecret);
	SET_INI_STR("FbUid", fbUid);
	SET_INI_STR("FbAccessToken", fbAccessToken);
	SET_INI_INT("FbShareTrophy", fbKeys[5].value);
	SET_INI_INT("FbSharePurchase", fbKeys[6].value);
	SET_INI_INT("FbShareRating", fbKeys[7].value);
	SET_INI_INT("FbGameInteg", fbKeys[8].value);

#undef SET_INI_INT
#undef SET_INI_STR

	if (firstErr != 0)
		return firstErr;
	m_ini->flush();
	return 0;
}

SceInt32 MultiAccountEntry::applyToRegistry(void)
{
	SceUInt8 accountId[8];
	char loginId[65];
	char password[31];
	char env[17];
	char country[3];
	char lang[6];
	char fbAccount[320];
	char fbSessionKey[151];
	char fbSessionSecret[33];
	char fbUid[21];
	char fbAccessToken[256];

	sce_paf_memset(accountId, 0, sizeof(accountId));
	sce_paf_memset(loginId, 0, sizeof(loginId));
	sce_paf_memset(password, 0, sizeof(password));
	sce_paf_memset(env, 0, sizeof(env));
	sce_paf_memset(country, 0, sizeof(country));
	sce_paf_memset(lang, 0, sizeof(lang));
	sce_paf_memset(fbAccount, 0, sizeof(fbAccount));
	sce_paf_memset(fbSessionKey, 0, sizeof(fbSessionKey));
	sce_paf_memset(fbSessionSecret, 0, sizeof(fbSessionSecret));
	sce_paf_memset(fbUid, 0, sizeof(fbUid));
	sce_paf_memset(fbAccessToken, 0, sizeof(fbAccessToken));

	sce_paf_memcpy(accountId, m_accountId, sizeof(accountId));
	sce_paf_strncpy(loginId, m_loginId.c_str(), sizeof(loginId));
	sce_paf_strncpy(password, m_password.c_str(), sizeof(password));
	sce_paf_strncpy(env, m_env.c_str(), sizeof(env));
	sce_paf_strncpy(country, m_country.c_str(), sizeof(country));
	sce_paf_strncpy(lang, m_lang.c_str(), sizeof(lang));
	sce_paf_strncpy(fbAccount, m_fbAccount.c_str(), sizeof(fbAccount));
	sce_paf_strncpy(fbSessionKey, m_fbSessionKey.c_str(), sizeof(fbSessionKey));
	sce_paf_strncpy(fbSessionSecret, m_fbSessionSecret.c_str(), sizeof(fbSessionSecret));
	sce_paf_strncpy(fbUid, m_fbUid.c_str(), sizeof(fbUid));
	sce_paf_strncpy(fbAccessToken, m_fbAccessToken.c_str(), sizeof(fbAccessToken));

	RegMgrKeyInfo npKeys[11];
	initNpRegKeys(npKeys);
	npKeys[0].value = m_enableNp;
	npKeys[1].data = accountId;
	npKeys[2].data = loginId;
	npKeys[3].data = password;
	npKeys[4].data = env;
	npKeys[5].data = country;
	npKeys[6].data = lang;
	npKeys[7].value = m_yob;
	npKeys[8].value = m_mob;
	npKeys[9].value = m_dob;
	npKeys[10].value = m_hasSubaccount;

	SceInt32 err = sceRegMgrSetKeys("/CONFIG/NP", npKeys, 11);
	if (err != 0) {
		debugShowError(err);
		return err;
	}

	if (isDebugMenuAllowed(0)) {
		err = sceRegMgrSetKeyInt("/CONFIG/NP", "nav_only", m_navOnly);
		if (err != 0) {
			debugShowError(err);
			return err;
		}
	}

	err = sceRegMgrSetKeyInt("/CONFIG/NP2", "privacy_confirmation", m_privacyConfirmation);
	if (err != 0) {
		debugShowError(err);
		return err;
	}

	err = sceRegMgrSetKeyInt("/CONFIG/NP2", "auto_download", m_autoDownload);
	if (err != 0) {
		debugShowError(err);
		return err;
	}

	RegMgrKeyInfo fbKeys[9];
	initFbRegKeys(fbKeys);
	fbKeys[0].data = fbAccount;
	fbKeys[1].data = fbSessionKey;
	fbKeys[2].data = fbSessionSecret;
	fbKeys[3].data = fbUid;
	fbKeys[4].data = fbAccessToken;
	fbKeys[5].value = m_fbShareTrophy;
	fbKeys[6].value = m_fbSharePurchase;
	fbKeys[7].value = m_fbShareRating;
	fbKeys[8].value = m_fbGameInteg;
	err = sceRegMgrSetKeys("/CONFIG/NP2/FACEBOOK", fbKeys, 9);
	if (err != 0)
		debugShowError(err);
	return err;
}

SceInt32 MultiAccountEntry::remove(void)
{
	sce_paf_memset(s_iniKeyBuf, 0, sizeof(s_iniKeyBuf));
	sce_paf_snprintf(s_iniKeyBuf, sizeof(s_iniKeyBuf), "A%02d%s", m_index, "Valid");
	SceInt32 ret = m_ini->setBool(NULL, s_iniKeyBuf, false);
	if (ret == 0) {
		char defName[32];
		sce_paf_memset(defName, 0, sizeof(defName));
		sce_paf_snprintf(defName, sizeof(defName), "account%02d", m_index);
		m_name = defName;
		saveName();
		ret = init(m_ini, false);
	}
	return ret;
}

class AccountMangerWorker : public paf::job::JobItem {
public:
	enum Mode {
		MODE_LOAD = 0,
		MODE_DELETE = 1,
		MODE_SWITCH = 2,
		MODE_RENAME = 3
	};

	AccountMangerWorker(MultiAccountManager *mgr, SceInt32 index, Mode mode,
			    MultiAccountManager::Callback callback)
		: paf::job::JobItem("AccountMangerWorker", NULL),
		  m_mgr(mgr), m_index(index), m_mode(mode), m_callback(callback)
	{
	}

	virtual ~AccountMangerWorker() {}

	virtual SceInt32 Run(void)
	{
		switch (m_mode) {
		case MODE_LOAD:
			return m_mgr->doLoad();
		case MODE_DELETE:
			return m_mgr->doDelete(m_index);
		case MODE_SWITCH:
			return m_mgr->doSwitch(m_index);
		case MODE_RENAME:
			return m_mgr->doRename(m_index);
		default:
			return 0;
		}
	}

	virtual void Finish(SceInt32 result)
	{
		if (m_callback != NULL) {
			MultiAccountManager::Callback cb = m_callback;
			m_callback = NULL;
			cb(result);
		}
	}

private:
	MultiAccountManager *m_mgr;
	SceInt32 m_index;
	Mode m_mode;
	MultiAccountManager::Callback m_callback;
};

MultiAccountManager::MultiAccountManager()
	: m_currentAccount(0), m_selectedAccount(0), m_ini(NULL)
{
	for (SceInt32 i = 0; i < MULTI_ACCOUNT_MAX; ++i)
		m_entries.push_back(new MultiAccountEntry(i));

	SceInt32 cur = 0;
	SceInt32 err = sceRegMgrGetKeyInt("/CONFIG/NP2", "current_account2", &cur);
	if (err != 0)
		debugShowError(err);
	if (cur >= MULTI_ACCOUNT_MAX)
		cur = 0;
	m_currentAccount = cur;
}

MultiAccountManager::~MultiAccountManager()
{
	for (paf::vector<MultiAccountEntry *>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	m_entries.clear();
	if (m_ini != NULL) {
		m_ini->close();
		m_ini->~IniFileAccessor();
		sce_paf_free(m_ini);
		m_ini = NULL;
	}
}

SceInt32 MultiAccountManager::findEmptySlot(void) const
{
	for (SceInt32 i = 0; i < MULTI_ACCOUNT_MAX; ++i) {
		if (!m_entries[i]->isValid())
			return i;
	}
	return -1;
}

MultiAccountEntry *MultiAccountManager::getEntry(SceUInt32 index) const
{
	return m_entries[index];
}

SceInt32 MultiAccountManager::startLoad(Callback callback)
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new AccountMangerWorker(this, 0, AccountMangerWorker::MODE_LOAD, callback));
	paf::job::JobQueue::default_queue->Enqueue(job);
	return 0;
}

SceInt32 MultiAccountManager::startDelete(SceInt32 index, Callback callback)
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new AccountMangerWorker(this, index, AccountMangerWorker::MODE_DELETE, callback));
	paf::job::JobQueue::default_queue->Enqueue(job);
	return 0;
}

SceInt32 MultiAccountManager::startSwitch(SceInt32 index, Callback callback)
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		new AccountMangerWorker(this, index, AccountMangerWorker::MODE_SWITCH, callback));
	paf::job::JobQueue::default_queue->Enqueue(job);
	return 0;
}

SceInt32 MultiAccountManager::startRename(SceUInt32 index, const paf::string &name, Callback callback)
{
	m_entries[index]->setName(name);
	paf::common::SharedPtr<paf::job::JobItem> job(
		new AccountMangerWorker(this, index, AccountMangerWorker::MODE_RENAME, callback));
	paf::job::JobQueue::default_queue->Enqueue(job);
	return 0;
}

SceInt32 MultiAccountManager::doLoad(void)
{
	if (m_ini != NULL)
		return 0;

	void *mem = sce_paf_malloc(sizeof(IniFileAccessor));
	if (mem == NULL)
		return (SceInt32)0x80100800;

	IniFileAccessor *ini = new (mem) IniFileAccessor(
		"ur0:settings/multi_accounts.ini", multiAccountIniAlloc, multiAccountIniFree, 0, 0);

	if (!ini->isExist()) {
		SceInt32 ret = ini->create(0x100000);
		if (ret != 0)
			return ret;
	}

	SceInt32 ret = ini->open(0x100000);
	if (ret != 0) {
		ini->~IniFileAccessor();
		sce_paf_free(ini);
		return ret;
	}

	for (SceInt32 i = 0; i < MULTI_ACCOUNT_MAX; ++i)
		m_entries[i]->init(ini, i == m_currentAccount);

	m_ini = ini;
	return 0;
}

SceInt32 MultiAccountManager::doDelete(SceUInt32 index)
{
	SceInt32 ret = m_entries[index]->remove();
	if (ret == 0) {
		char path[0x40];
		sce_paf_memset(path, 0, sizeof(path));
		sce_paf_snprintf(path, sizeof(path), "ur0:user/%02d", index);
		paf::Dir::RemoveRecursive(path);

		sce_paf_memset(path, 0, sizeof(path));
		sce_paf_snprintf(path, sizeof(path), "ux0:user/%02d", index);
		ret = paf::Dir::RemoveRecursive(path);
	}
	return ret;
}

SceInt32 MultiAccountManager::doSwitch(SceInt32 index)
{
	SceInt32 ret = m_entries[m_currentAccount]->backupFromRegistry();
	if (ret != 0)
		return ret;

	ret = m_entries[index]->setValid(true);
	if (ret != 0)
		return ret;

	ret = m_entries[index]->applyToRegistry();
	if (ret != 0)
		return ret;

	ret = m_entries[index]->saveName();
	if (ret != 0)
		return ret;

	if (index >= MULTI_ACCOUNT_MAX)
		index = 0;
	SceInt32 legacyIdx = (index >= MULTI_ACCOUNT_LEGACY) ? 0 : index;
	ret = sceRegMgrSetKeyInt("/CONFIG/NP2", "current_account2", index);
	if (ret != 0) {
		debugShowError(ret);
	} else {
		sceRegMgrSetKeyInt("/CONFIG/NP", "current_account", legacyIdx);
		m_currentAccount = index;
		ret = 0;
	}

	debugFormatExecute(0);
	paf::thread::Sleep(500);
	return ret;
}

SceInt32 MultiAccountManager::doRename(SceUInt32 index)
{
	return m_entries[index]->saveName();
}

const paf::string &MultiAccountEntry::getName(void) const
{
	return m_name;
}

void MultiAccountEntry::setNavOnly(SceInt32 navOnly)
{
	m_navOnly = navOnly;
}

SceInt32 MultiAccountEntry::getNavOnly(void) const
{
	return m_navOnly;
}

void MultiAccountEntry::setCountry(const paf::string &country)
{
	m_country = country;
}

const paf::string &MultiAccountEntry::getCountry(void) const
{
	return m_country;
}

void MultiAccountEntry::setLanguage(const paf::string &lang)
{
	m_lang = lang;
}

const paf::string &MultiAccountEntry::getLanguage(void) const
{
	return m_lang;
}

void MultiAccountEntry::setYob(SceInt32 yob)
{
	m_yob = yob;
}

SceInt32 MultiAccountEntry::getYob(void) const
{
	return m_yob;
}

void MultiAccountEntry::setMob(SceInt32 mob)
{
	m_mob = mob;
}

SceInt32 MultiAccountEntry::getMob(void) const
{
	return m_mob;
}

void MultiAccountEntry::setDob(SceInt32 dob)
{
	m_dob = dob;
}
