/*
 * Debug settings — MultiAccountEntry & MultiAccountManager
 * (0x8103f9fc..0x8104230c CEX).
 */
#ifndef VSH_APP_SETTINGS_DEBUG_MULTI_ACCOUNT_H
#define VSH_APP_SETTINGS_DEBUG_MULTI_ACCOUNT_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <inifile_accessor.h>

class MultiAccountEntry {
public:
	MultiAccountEntry(SceInt32 index);
	~MultiAccountEntry();

	const paf::string &getName(void) const { return m_name; }
	void setName(const paf::string &name) { m_name = name; }
	const paf::string &getNpEnv(void) const { return m_env; }
	void setNpEnv(const paf::string &env) { m_env = env; }
	SceInt32 getNavOnly(void) const { return m_navOnly; }
	void setNavOnly(SceInt32 navOnly) { m_navOnly = navOnly; }
	const paf::string &getCountry(void) const { return m_country; }
	void setCountry(const paf::string &country) { m_country = country; }
	const paf::string &getLanguage(void) const { return m_lang; }
	void setLanguage(const paf::string &lang) { m_lang = lang; }
	SceInt32 getYob(void) const { return m_yob; }
	void setYob(SceInt32 yob) { m_yob = yob; }
	SceInt32 getMob(void) const { return m_mob; }
	void setMob(SceInt32 mob) { m_mob = mob; }
	SceInt32 getDob(void) const { return m_dob; }
	void setDob(SceInt32 dob) { m_dob = dob; }
	const paf::string &getLoginId(void) const { return m_loginId; }
	bool isValid(void) const { return m_valid; }

	SceInt32 init(IniFileAccessor *ini, bool isCurrent);
	SceInt32 saveName(void);
	void loadName(void);
	SceInt32 loadFromIni(void);
	SceInt32 loadDefaults(void);
	SceInt32 backupFromRegistry(void);
	SceInt32 applyToRegistry(void);
	SceInt32 remove(void);
	SceInt32 setValid(bool valid);

private:
	IniFileAccessor *m_ini;
	SceInt32 m_index;
	bool m_valid;
	paf::string m_name;
	SceInt32 m_enableNp;
	SceUInt8 m_accountId[8];
	paf::string m_loginId;
	paf::string m_password;
	paf::string m_env;
	SceInt32 m_navOnly;
	paf::string m_country;
	paf::string m_lang;
	SceInt32 m_yob;
	SceInt32 m_mob;
	SceInt32 m_dob;
	SceInt32 m_hasSubaccount;
	SceInt32 m_privacyConfirmation;
	SceInt32 m_autoDownload;
	SceInt32 m_fakePlus;
	paf::string m_fbAccount;
	paf::string m_fbSessionKey;
	paf::string m_fbSessionSecret;
	paf::string m_fbUid;
	paf::string m_fbAccessToken;
	SceInt32 m_fbShareTrophy;
	SceInt32 m_fbSharePurchase;
	SceInt32 m_fbShareRating;
	SceInt32 m_fbGameInteg;
};

class MultiAccountManager {
public:
	typedef void (*Callback)(SceInt32 result);

	MultiAccountManager();
	~MultiAccountManager();

	SceInt32 getCurrentAccount(void) const { return m_currentAccount; }
	SceInt32 getSelectedAccount(void) const { return m_selectedAccount; }
	void setSelectedAccount(SceInt32 index) { m_selectedAccount = index; }
	bool isLoaded(void) const { return m_ini != NULL; }
	SceInt32 findEmptySlot(void) const;
	MultiAccountEntry *getEntry(SceUInt32 index) const;

	SceInt32 startLoad(Callback callback);
	SceInt32 startDelete(SceInt32 index, Callback callback);
	SceInt32 startSwitch(SceInt32 index, Callback callback);
	SceInt32 startRename(SceUInt32 index, const paf::string &name, Callback callback);

	SceInt32 doLoad(void);
	SceInt32 doDelete(SceUInt32 index);
	SceInt32 doSwitch(SceInt32 index);
	SceInt32 doRename(SceUInt32 index);

private:
	SceInt32 m_currentAccount;
	SceInt32 m_selectedAccount;
	IniFileAccessor *m_ini;
	paf::vector<MultiAccountEntry *> m_entries;
};

#endif /* VSH_APP_SETTINGS_DEBUG_MULTI_ACCOUNT_H */
