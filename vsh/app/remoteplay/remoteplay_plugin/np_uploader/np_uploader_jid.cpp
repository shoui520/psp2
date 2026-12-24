/* NP IDs as the community server writes them: Jabber IDs without a resource. */
#include "np_uploader_internal.h"

int npJidToNpId(SceNpId *npId, const char *text)
{
	NpJid jid;
	SceSize size;

	int ret = SceNpCommon_D2B9BCA8(&jid, text, NULL, 0, &size);
	if (ret >= 0) {
		if (size == 0) {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		} else {
			char *buf = (char *)npMalloc(size);
			if (buf == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			} else {
				ret = SceNpCommon_D2B9BCA8(&jid, text, buf, size, NULL);
				if (ret >= 0) {
					ret = SceNpCommon_9B7CAA67(npId, &jid);
					if (ret >= 0)
						ret = 0;
				}
			}
			if (buf != NULL)
				npFree(buf);
		}
	}
	return ret;
}

int npNpIdToJid(char **text, const SceNpId *npId)
{
	char *jidText = NULL;
	NpJid jid;
	SceSize size;

	int ret = SceNpCommon_40CC4D15(NULL, npId, NULL, 0, &size);
	if (ret < 0)
		return ret;

	char *buf = (char *)npMalloc(size);
	if (buf == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	} else {
		ret = SceNpCommon_40CC4D15(&jid, npId, buf, size, NULL);
		if (ret >= 0) {
			jid.resource = NULL;
			ret = SceNpCommon_85699AE2(&jid, NULL, 0, &size);
			if (ret >= 0) {
				jidText = (char *)npMalloc(size);
				if (jidText == NULL) {
					ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
				} else {
					ret = SceNpCommon_85699AE2(&jid, jidText, size, NULL);
					if (ret >= 0) {
						npFree(buf);
						*text = jidText;
						return 0;
					}
				}
			}
		}
	}
	if (buf != NULL)
		npFree(buf);
	if (jidText != NULL)
		npFree(jidText);
	return ret;
}
