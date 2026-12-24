/* The NP uploader client's request documents: base64 text and the elements they share. */
#include "np_uploader_internal.h"

int npBase64Encode(char **text, const void *data, SceSize size)
{
	SceSize length = (size + 2) / 3 * 4 + 1;

	char *encoded = (char *)npMalloc(length);
	if (encoded == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	sceClibMemset(encoded, 0, length);

	int ret = sceNpCommonBase64Encode((const SceUInt8 *)data, encoded, size);
	if (ret >= 0)
		*text = encoded;
	else
		npFree(encoded);
	return ret;
}

void npXmlAddPlatform(BxceAttributeList *attrs)
{
	char version[8];

	SceNpCommon_0624AE44(version);
	ScebXCe_3DD761CF(attrs, "platform", "psp2");
	ScebXCe_3DD761CF(attrs, "sv", version);
}

int npXmlAppendJid(BxceDocument *doc, BxceNodeId parent, const BxceAttributeList *attrs,
		   const char *name, const SceNpId *npId)
{
	char *jid = NULL;

	int ret = npNpIdToJid(&jid, npId);
	if (ret >= 0) {
		if (ScebXCe_AC0E4F67(doc, parent, name, attrs, jid, NP_STRLEN(jid)) == 0)
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		else
			ret = 0;
	}
	if (jid != NULL)
		npFree(jid);
	return ret;
}

int npXmlAppendText(BxceDocument *doc, BxceNodeId parent, const char *name, const char *text)
{
	if (ScebXCe_AC0E4F67(doc, parent, name, NULL, text, NP_STRLEN(text)) == 0)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	return 0;
}
