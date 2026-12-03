/*
 * Single-user profile lookup, online-ID-to-NP-ID lookup, and request abort helpers
 * of the NP community static library (np_community.h). Kept in their own TU so modules
 * that only link np_community.c do not pull in extra SceNpUtility imports.
 */
#include <stddef.h>
#include <scetypes.h>
#include <np/np_error.h>
#include "../np_utility/np_utility_internal.h"
#include "np_community.h"

int npCommunityAbortRequest(SceInt32 reqId)
{
	if (SceNpUtility_16954FFF() != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	return SceNpUtility_944FE83C(reqId);
}

int npCommunityLookupNpId(SceInt32 reqId, const SceNpOnlineId *onlineId, SceNpId *npId,
			  void *option)
{
	if (SceNpUtility_16954FFF() != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	return SceNpUtility_23B387A5(reqId, onlineId, npId, option);
}

int npCommunityGetUserProfile(SceInt32 reqId, SceInt32 avatarSizeType, SceInt32 panelSizeType,
			      const SceNpId *npId, NpLookupProfile *profile,
			      void *avatarData, SceSize avatarMaxSize, SceSize *avatarSize,
			      void *panelData, SceSize panelMaxSize, SceSize *panelSize,
			      void *option)
{
	NpLookupTrans *trans = NULL;
	int ret;

	if (SceNpUtility_16954FFF() != 1) {
		ret = SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	} else if (npId == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	} else if (option != NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	} else if (profile == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	} else {
		if (avatarData != NULL) {
			if (avatarSize == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
				goto done;
			}
			switch ((SceUInt32)avatarSizeType) {
			case 0:
				if (avatarMaxSize < 0x32000) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			case 1:
				if (avatarMaxSize < 0x19000) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			case 2:
				if (avatarMaxSize < 0x2800) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			case 3:
				if (avatarMaxSize < 0x2800) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			default:
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_TYPE;
				goto done;
			}
		}

		if (panelData != NULL) {
			if (panelSize == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
				goto done;
			}
			switch ((SceUInt32)panelSizeType) {
			case 0:
			case 1:
			case 2:
				break;
			default:
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_TYPE;
				goto done;
			}
		}

		ret = SceNpUtility_25D26B6F(reqId, &trans);
		if (ret >= 0) {
			if (trans->operation != 0) {
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_TYPE;
			} else {
				trans->operation = NP_LOOKUP_OPERATION_PROFILE;
				ret = SceNpUtility_7BC7E7F7(reqId, npId, avatarSizeType,
							    panelSizeType, profile);
				if (ret >= 0) {
					if (avatarData != NULL && trans->aborted != 1) {
						trans->data = NULL;
						ret = SceNpUtility_08893FA1(
							reqId, &profile->icon, avatarSize,
							avatarMaxSize, avatarData, option);
					}
					if (ret >= 0 && panelData != NULL &&
					    profile->panel.color.panel.type == 2 &&
					    trans->aborted != 1) {
						trans->operation = NP_LOOKUP_OPERATION_PROFILE;
						trans->data = NULL;
						ret = SceNpUtility_E64B4101(
							reqId, profile->panel.panelUrl, panelSize,
							panelMaxSize, panelData, option);
					}
				}
			}
		}
	}

done:
	if (trans != NULL) {
		if (trans->aborted == 1)
			ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
		SceNpUtility_31D3542E(trans);
	}
	return ret;
}

int npCommunityGetUserProfileAvatar(SceInt32 reqId, SceInt32 avatarSizeType,
				    const SceNpId *npId, NpLookupProfile *profile,
				    void *avatarData, SceSize avatarMaxSize, SceSize *avatarSize,
				    void *option)
{
	NpLookupTrans *trans = NULL;
	int ret;

	if (SceNpUtility_16954FFF() != 1) {
		ret = SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	} else if (npId == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	} else if (option != NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	} else if (profile == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	} else {
		if (avatarData != NULL) {
			if (avatarSize == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
				goto done;
			}
			switch ((SceUInt32)avatarSizeType) {
			case 0:
				if (avatarMaxSize < 0x32000) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			case 1:
				if (avatarMaxSize < 0x19000) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			case 2:
				if (avatarMaxSize < 0x2800) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			case 3:
				if (avatarMaxSize < 0x2800) {
					ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
					goto done;
				}
				break;
			default:
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_TYPE;
				goto done;
			}
		}

		ret = SceNpUtility_25D26B6F(reqId, &trans);
		if (ret >= 0) {
			if (trans->operation != 0) {
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_TYPE;
			} else {
				trans->operation = NP_LOOKUP_OPERATION_PROFILE;
				ret = SceNpUtility_7BC7E7F7(reqId, npId, avatarSizeType,
							    3, profile);
				if (ret >= 0 && avatarData != NULL && trans->aborted != 1) {
					trans->data = NULL;
					ret = SceNpUtility_08893FA1(
						reqId, &profile->icon, avatarSize,
						avatarMaxSize, avatarData, option);
				}
			}
		}
	}

done:
	if (trans != NULL) {
		if (trans->aborted == 1)
			ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
		SceNpUtility_31D3542E(trans);
	}
	return ret;
}
