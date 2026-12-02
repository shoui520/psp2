/*
 * grief_xml_util.c: Shared XML DOM helper functions for SceNpGriefReport.
 */
#include "np_grief_report_internal.h"

int griefBase64Encode(char **out, const void *data, SceSize size)
{
	SceSize encLen = ((size + 2u) / 3u) * 4u + 1u;
	char *buf = (char *)griefAlloc(encLen);
	if (buf == NULL)
		return NP_GRIEF_ERR_OUT_OF_MEMORY;

	sceClibMemset(buf, 0, encLen);
	int ret = (int)sceNpCommonBase64Encode((const SceUInt8 *)data, buf, size);
	if (ret >= 0)
		*out = buf;
	else
		griefFree(buf);
	return ret;
}

void griefAddRootPlatformAttrs(GriefBxceAttributeList *attrs)
{
	char sv[8];
	SceNpCommon_0624AE44(sv);
	ScebXCe_3DD761CF(attrs, "platform", "psp2");
	ScebXCe_3DD761CF(attrs, "sv", sv);
}

int griefAddIntAttr(GriefBxceAttributeList *attrs, const char *name, int value)
{
	char buf[16];
	sceClibMemset(buf, 0, 13u);
	griefFormatInt(buf, value);
	return ScebXCe_3DD761CF(attrs, name, buf);
}

int griefAppendIntElement(GriefBxceDocument *doc, GriefBxceNodeId parent, const char *name,
			  int value)
{
	char buf[12];
	sceClibMemset(buf, 0, 12u);
	griefFormatInt(buf, value);
	if (ScebXCe_AC0E4F67(doc, parent, name, NULL, buf, sceClibStrnlen(buf, 0x7FFFFFFFu)) == 0)
		return NP_GRIEF_ERR_OUT_OF_MEMORY;
	return 0;
}

int griefAppendJidElement(GriefBxceDocument *doc, GriefBxceNodeId parent,
			  const GriefBxceAttributeList *attrs, const char *name,
			  const SceNpId *npId)
{
	char *jidStr = NULL;
	int ret = griefFormatNpIdToJid(&jidStr, npId);
	if (ret >= 0) {
		if (ScebXCe_AC0E4F67(doc, parent, name, attrs, jidStr,
				     sceClibStrnlen(jidStr, 0x7FFFFFFFu)) != 0)
			ret = 0;
		else
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
	}
	if (jidStr != NULL)
		griefFree(jidStr);
	return ret;
}

int griefAppendOpenPsIdElement(GriefBxceDocument *doc, GriefBxceNodeId parent,
			       const GriefBxceAttributeList *attrs, const char *name)
{
	char psidStr[36];
	int ret = griefFormatOpenPsId(psidStr);
	if (ret >= 0) {
		if (ScebXCe_AC0E4F67(doc, parent, name, attrs, psidStr,
				     sceClibStrnlen(psidStr, 0x7FFFFFFFu)) != 0)
			ret = 0;
		else
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
	}
	return ret;
}

int griefAppendEscapedElement(GriefBxceDocument *doc, GriefBxceNodeId parent,
			      const char *name, const GriefBxceAttributeList *attrs,
			      const char *text, SceSize maxLen)
{
	char *escaped = NULL;
	int ret;

	if (sceClibStrnlen(text, 0x7FFFFFFFu) > maxLen) {
		ret = NP_GRIEF_ERR_INVALID_ARGUMENT;
	} else {
		ret = griefEscapeXmlString(&escaped, text);
		if (ret >= 0) {
			if (escaped != NULL) {
				if (ScebXCe_AC0E4F67(doc, parent, name, attrs, escaped,
						     sceClibStrnlen(escaped, 0x7FFFFFFFu)) != 0)
					ret = 0;
				else
					ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			} else {
				ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			}
		}
	}

	if (escaped != NULL)
		griefFree(escaped);
	return ret;
}
