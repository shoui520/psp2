/*
 * np_sns_fb_reg.cpp
 * Registry helpers for SceNpSnsFb (/CONFIG/NP2/FACEBOOK)
 * (3.650.011-CEX: 0x8133AF4C..0x8133B51B).
 */
#include "np_sns_fb_internal.h"

extern "C" {
extern int sceRegMgrGetKeyStr(const char *category, const char *name, char *buf, SceSize size);
extern int sceRegMgrSetKeyStr(const char *category, const char *name, const char *buf, SceSize size);
extern int sceRegMgrGetKeyInt(const char *category, const char *name, int *val);
extern int sceRegMgrSetKeyInt(const char *category, const char *name, int val);
extern int sceRegMgrResetRegistryLv(const char *path, int level);
}

#define NP_SNS_FB_REG_DIR	"/CONFIG/NP2/FACEBOOK"

static int resetRegKey(const char *name)
{
	char path[256];
	sceClibMemset(path, 0, sizeof(path));
	sceClibSnprintf(path, sizeof(path), "%s/%s", NP_SNS_FB_REG_DIR, name);
	int ret = sceRegMgrResetRegistryLv(path, 32);
	return (ret >= 0) ? 0 : ret;
}

int npSnsFbRegGetAccount(char *account)
{
	if (account == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int ret = sceRegMgrGetKeyStr(NP_SNS_FB_REG_DIR, "account", account, 320);
	return (ret >= 0) ? 0 : ret;
}

int npSnsFbRegSetAccount(const char *account)
{
	if (account == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int ret = sceRegMgrSetKeyStr(NP_SNS_FB_REG_DIR, "account", account, 320);
	return (ret >= 0) ? 0 : ret;
}

int npSnsFbRegGetSession(char *sessionKey, char *sessionSecret, char *uid)
{
	if (sessionKey == NULL || sessionSecret == NULL || uid == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int ret = sceRegMgrGetKeyStr(NP_SNS_FB_REG_DIR, "session_key", sessionKey, 151);
	if (ret >= 0) {
		ret = sceRegMgrGetKeyStr(NP_SNS_FB_REG_DIR, "session_secret", sessionSecret, 33);
		if (ret >= 0) {
			ret = sceRegMgrGetKeyStr(NP_SNS_FB_REG_DIR, "uid", uid, 21);
			if (ret >= 0) {
				return 0;
			}
		}
	}
	return ret;
}

int npSnsFbRegSetSession(const char *sessionKey, const char *sessionSecret, const char *uid)
{
	if (sessionKey == NULL || sessionSecret == NULL || uid == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int ret = sceRegMgrSetKeyStr(NP_SNS_FB_REG_DIR, "session_key", sessionKey, 151);
	if (ret >= 0) {
		ret = sceRegMgrSetKeyStr(NP_SNS_FB_REG_DIR, "session_secret", sessionSecret, 33);
		if (ret >= 0) {
			ret = sceRegMgrSetKeyStr(NP_SNS_FB_REG_DIR, "uid", uid, 21);
			if (ret >= 0) {
				return 0;
			}
		}
	}
	return ret;
}

int npSnsFbRegGetShareSettings(int *shareTrophy, int *sharePurchase,
			       int *shareRating, int *gameIntegrations)
{
	int val = 0;
	if (shareTrophy == NULL && sharePurchase == NULL &&
	    shareRating == NULL && gameIntegrations == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int ret;
	if (shareTrophy != NULL) {
		ret = sceRegMgrGetKeyInt(NP_SNS_FB_REG_DIR, "share_trophy", &val);
		if (ret < 0) {
			return ret;
		}
		*shareTrophy = (val != 0);
	}
	if (sharePurchase != NULL) {
		ret = sceRegMgrGetKeyInt(NP_SNS_FB_REG_DIR, "share_purchase", &val);
		if (ret < 0) {
			return ret;
		}
		*sharePurchase = (val != 0);
	}
	if (shareRating != NULL) {
		ret = sceRegMgrGetKeyInt(NP_SNS_FB_REG_DIR, "share_rating", &val);
		if (ret < 0) {
			return ret;
		}
		*shareRating = (val != 0);
	}
	if (gameIntegrations != NULL) {
		ret = sceRegMgrGetKeyInt(NP_SNS_FB_REG_DIR, "game_integrations", &val);
		if (ret < 0) {
			return ret;
		}
		*gameIntegrations = (val != 0);
	}
	return 0;
}

int npSnsFbRegSetShareSettings(const int *shareTrophy, const int *sharePurchase,
			       const int *shareRating, const int *gameIntegrations)
{
	int ret = 0;
	if ((shareTrophy == NULL || (ret = sceRegMgrSetKeyInt(NP_SNS_FB_REG_DIR, "share_trophy", *shareTrophy)) >= 0) &&
	    (sharePurchase == NULL || (ret = sceRegMgrSetKeyInt(NP_SNS_FB_REG_DIR, "share_purchase", *sharePurchase)) >= 0) &&
	    (shareRating == NULL || (ret = sceRegMgrSetKeyInt(NP_SNS_FB_REG_DIR, "share_rating", *shareRating)) >= 0)) {
		if (gameIntegrations == NULL) {
			return 0;
		}
		ret = sceRegMgrSetKeyInt(NP_SNS_FB_REG_DIR, "game_integrations", *gameIntegrations);
		if (ret >= 0) {
			return 0;
		}
	}
	return ret;
}

int npSnsFbRegResetSession(void)
{
	int ret = resetRegKey("session_key");
	if (ret >= 0) {
		ret = resetRegKey("session_secret");
		if (ret >= 0) {
			ret = resetRegKey("uid");
			if (ret >= 0) {
				ret = resetRegKey("access_token");
				if (ret >= 0) {
					return 0;
				}
			}
		}
	}
	return ret;
}

int npSnsFbRegResetShareSettings(void)
{
	int ret = resetRegKey("share_trophy");
	if (ret >= 0) {
		ret = resetRegKey("share_purchase");
		if (ret >= 0) {
			ret = resetRegKey("share_rating");
			if (ret >= 0) {
				ret = resetRegKey("game_integrations");
				if (ret >= 0) {
					return 0;
				}
			}
		}
	}
	return ret;
}

int npSnsFbRegResetAll(void)
{
	int ret = resetRegKey("account");
	if (ret >= 0) {
		ret = npSnsFbRegResetSession();
		if (ret >= 0) {
			ret = npSnsFbRegResetShareSettings();
			if (ret >= 0) {
				return 0;
			}
		}
	}
	return ret;
}
