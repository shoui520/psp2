/*
 * grief_xml.c: XML request builders for all six grief report categories.
 */
#include "np_grief_report_internal.h"

static int griefAppendReportElement(GriefBxceDocument *doc, GriefBxceNodeId parent,
				    const char *tagName, SceInt32 category,
				    GriefBxceNodeId *elemOut, GriefBxceAttributeList **attrsOut)
{
	const char *catStr = NULL;
	GriefBxceAttributeList *attrs =
		(GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	int ret;

	if (attrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	ret = ScebXCe_E7C8B20D(attrs);
	if (ret != 0)
		goto fail;

	switch (category) {
	case 0:
		catStr = "FRM";
		break;
	case 1:
		catStr = "GM";
		break;
	case 2:
		break;
	case 3:
		catStr = "AC";
		break;
	case 4:
		catStr = "INV";
		break;
	case 5:
		catStr = "GA";
		break;
	default:
		ret = NP_GRIEF_ERR_INVALID_TYPE;
		goto fail;
	}

	if (ret < 0)
		goto fail;

	ScebXCe_3DD761CF(attrs, "category", catStr);
	GriefBxceNodeId elem = ScebXCe_AC0E4F67(doc, parent, tagName, attrs, NULL, 0);
	if (elem == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto fail;
	}

	*elemOut = elem;
	*attrsOut = attrs;
	return 0;

fail:
	if (attrs != NULL) {
		ScebXCe_9C2F9897(attrs);
		griefFree(attrs);
	}
	return ret;
}

int griefBuildLegacyReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefLegacyReportParam *param)
{
	char *ticketB64 = NULL;
	char *serialized = NULL;
	GriefBxceNodeId reportNode = 0;
	GriefBxceAttributeList *reportAttrs = NULL;
	GriefBxceSerializer serializer;
	char dateBuf[32];
	GriefBxceDocument *doc = NULL;
	GriefBxceAttributeList *rootAttrs = NULL;
	GriefBxceAttributeList *psidAttrs = NULL;
	GriefBxceAttributeList *attachAttrs = NULL;
	int ret;

	ScebXCe_8EA5A077(&serializer);

	doc = (GriefBxceDocument *)griefAlloc(sizeof(GriefBxceDocument));
	if (doc == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup;
	}

	ret = ScebXCe_FAB50608(doc, 1);
	if (ret != 0)
		goto cleanup;

	rootAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (rootAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(rootAttrs);
	if (ret != 0)
		goto cleanup_inner;

	griefAddRootPlatformAttrs(rootAttrs);
	GriefBxceNodeId docRoot = ScebXCe_75E1B095(doc);
	GriefBxceNodeId npgrief = ScebXCe_AC0E4F67(doc, docRoot, "npgrief", rootAttrs, NULL, 0);
	if (npgrief == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefBase64Encode(&ticketB64, ticket, ticketSize);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, npgrief, "ticket", NULL, ticketB64,
			     sceClibStrnlen(ticketB64, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, npgrief, NULL, "ticketjid", ticketNpId);
	if (ret < 0)
		goto cleanup_inner;

	psidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (psidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(psidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(psidAttrs, "type", "open");
	ret = griefAppendOpenPsIdElement(doc, npgrief, psidAttrs, "psid");
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendReportElement(doc, npgrief, "report", param->category, &reportNode,
				       &reportAttrs);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "reason", param->reason);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendJidElement(doc, reportNode, NULL, "source", param->source);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendJidElement(doc, reportNode, NULL, "dest", param->dest);
	if (ret < 0)
		goto cleanup_inner;

	ret = sceRtcFormatRFC3339(dateBuf, &param->messageDate, 0);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "messagedate", NULL, dateBuf, 32u);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "messageid", NULL, param->messageId,
					sceClibStrnlen(param->messageId, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "title", NULL, param->title,
					sceClibStrnlen(param->title, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "body", NULL, param->body,
					sceClibStrnlen(param->body, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (param->attachmentSize != 0) {
		attachAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
		if (attachAttrs == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto cleanup_inner;
		}
		ret = ScebXCe_E7C8B20D(attachAttrs);
		if (ret != 0)
			goto cleanup_inner;

		ret = griefAddIntAttr(attachAttrs, "size", (int)param->attachmentSize);
		if (ret < 0)
			goto cleanup_inner;

		ret = griefAppendEscapedElement(doc, reportNode, "attachment", attachAttrs,
						param->attachmentName,
						sceClibStrnlen(param->attachmentName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0) != 0 || serialized == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	SceSize totalLen = sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) +
			   sceClibStrnlen(serialized, 0x7FFFFFFFu) +
			   sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu) + 1;
	char *outBuf = (char *)griefAlloc(totalLen);
	if (outBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	sceClibStrncpy(outBuf, "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
		       sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) + 1);
	sceClibStrncat(outBuf, serialized, sceClibStrnlen(serialized, 0x7FFFFFFFu) + 1);
	*xmlOut = outBuf;
	ret = 0;

cleanup_inner:
	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		griefFree(rootAttrs);
	}
	if (attachAttrs != NULL) {
		ScebXCe_9C2F9897(attachAttrs);
		griefFree(attachAttrs);
	}

cleanup:
	if (reportAttrs != NULL) {
		ScebXCe_9C2F9897(reportAttrs);
		griefFree(reportAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		griefFree(psidAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		griefFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	if (ticketB64 != NULL)
		griefFree(ticketB64);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

int griefBuildMsgReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
			   const SceNpId *ticketNpId, const NpGriefMsgReportParam *param)
{
	char *ticketB64 = NULL;
	char *serialized = NULL;
	GriefBxceNodeId reportNode = 0;
	GriefBxceAttributeList *reportAttrs = NULL;
	GriefBxceSerializer serializer;
	char dateBuf[32];
	char psidBuf[36];
	GriefBxceDocument *doc = NULL;
	GriefBxceAttributeList *rootAttrs = NULL;
	GriefBxceAttributeList *psidAttrs = NULL;
	GriefBxceAttributeList *senderPsidAttrs = NULL;
	GriefBxceAttributeList *attachAttrs = NULL;
	int ret;

	ScebXCe_8EA5A077(&serializer);

	doc = (GriefBxceDocument *)griefAlloc(sizeof(GriefBxceDocument));
	if (doc == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup;
	}

	ret = ScebXCe_FAB50608(doc, 1);
	if (ret != 0)
		goto cleanup;

	rootAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (rootAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(rootAttrs);
	if (ret != 0)
		goto cleanup_inner;

	griefAddRootPlatformAttrs(rootAttrs);
	GriefBxceNodeId docRoot = ScebXCe_75E1B095(doc);
	GriefBxceNodeId npgrief = ScebXCe_AC0E4F67(doc, docRoot, "npgrief", rootAttrs, NULL, 0);
	if (npgrief == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefBase64Encode(&ticketB64, ticket, ticketSize);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, npgrief, "ticket", NULL, ticketB64,
			     sceClibStrnlen(ticketB64, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, npgrief, NULL, "ticketjid", ticketNpId);
	if (ret < 0)
		goto cleanup_inner;

	psidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (psidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(psidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(psidAttrs, "type", "open");
	ret = griefAppendOpenPsIdElement(doc, npgrief, psidAttrs, "psid");
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendReportElement(doc, npgrief, "report", param->category, &reportNode,
				       &reportAttrs);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "reason", param->reason);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, reportNode, "senderplatform", NULL, "psp2",
			     sceClibStrnlen("psp2", 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	senderPsidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (senderPsidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(senderPsidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(senderPsidAttrs, "type", "open");
	sce_paf_strncpy(psidBuf, param->senderPsId, 33u);
	if (ScebXCe_AC0E4F67(doc, reportNode, "senderpsid", senderPsidAttrs, psidBuf,
			     sceClibStrnlen(psidBuf, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	if (sceClibStrnlen(param->messageGroupId, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "messagegroupid", NULL,
						param->messageGroupId,
						sceClibStrnlen(param->messageGroupId, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, reportNode, NULL, "from", &param->from);
	if (ret < 0)
		goto cleanup_inner;

	for (int i = 0; i < param->toCount; ++i) {
		ret = griefAppendJidElement(doc, reportNode, NULL, "to", &param->to[i]);
		if (ret < 0)
			goto cleanup_inner;
	}

	ret = sceRtcFormatRFC3339(dateBuf, &param->date, 0);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "date", NULL, dateBuf, 32u);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "messageid", NULL, param->messageId,
					sceClibStrnlen(param->messageId, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "subject", NULL, param->subject,
					sceClibStrnlen(param->subject, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "body", NULL, param->body,
					sceClibStrnlen(param->body, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (param->attachmentSize != 0) {
		attachAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
		if (attachAttrs == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto cleanup_inner;
		}
		ret = ScebXCe_E7C8B20D(attachAttrs);
		if (ret != 0)
			goto cleanup_inner;

		ret = griefAddIntAttr(attachAttrs, "size", (int)param->attachmentSize);
		if (ret < 0)
			goto cleanup_inner;

		ret = griefAppendEscapedElement(doc, reportNode, "attachment", attachAttrs,
						param->attachmentName,
						sceClibStrnlen(param->attachmentName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0) != 0 || serialized == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	SceSize totalLen = sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) +
			   sceClibStrnlen(serialized, 0x7FFFFFFFu) +
			   sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu) + 1;
	char *outBuf = (char *)griefAlloc(totalLen);
	if (outBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	sceClibStrncpy(outBuf, "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
		       sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) + 1);
	sceClibStrncat(outBuf, serialized, sceClibStrnlen(serialized, 0x7FFFFFFFu) + 1);
	*xmlOut = outBuf;
	ret = 0;

cleanup_inner:
	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		griefFree(rootAttrs);
	}
	if (attachAttrs != NULL) {
		ScebXCe_9C2F9897(attachAttrs);
		griefFree(attachAttrs);
	}

cleanup:
	if (reportAttrs != NULL) {
		ScebXCe_9C2F9897(reportAttrs);
		griefFree(reportAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		griefFree(psidAttrs);
	}
	if (senderPsidAttrs != NULL) {
		ScebXCe_9C2F9897(senderPsidAttrs);
		griefFree(senderPsidAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		griefFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	if (ticketB64 != NULL)
		griefFree(ticketB64);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

int griefBuildInvitationReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
				  const SceNpId *ticketNpId,
				  const NpGriefInvitationReportParam *param)
{
	char *ticketB64 = NULL;
	char *serialized = NULL;
	GriefBxceNodeId reportNode = 0;
	GriefBxceAttributeList *reportAttrs = NULL;
	GriefBxceSerializer serializer;
	char dateBuf[32];
	GriefBxceDocument *doc = NULL;
	GriefBxceAttributeList *rootAttrs = NULL;
	GriefBxceAttributeList *psidAttrs = NULL;
	GriefBxceAttributeList *attachAttrs = NULL;
	int ret;

	ScebXCe_8EA5A077(&serializer);

	doc = (GriefBxceDocument *)griefAlloc(sizeof(GriefBxceDocument));
	if (doc == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup;
	}

	ret = ScebXCe_FAB50608(doc, 1);
	if (ret != 0)
		goto cleanup;

	rootAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (rootAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(rootAttrs);
	if (ret != 0)
		goto cleanup_inner;

	griefAddRootPlatformAttrs(rootAttrs);
	GriefBxceNodeId docRoot = ScebXCe_75E1B095(doc);
	GriefBxceNodeId npgrief = ScebXCe_AC0E4F67(doc, docRoot, "npgrief", rootAttrs, NULL, 0);
	if (npgrief == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefBase64Encode(&ticketB64, ticket, ticketSize);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, npgrief, "ticket", NULL, ticketB64,
			     sceClibStrnlen(ticketB64, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, npgrief, NULL, "ticketjid", ticketNpId);
	if (ret < 0)
		goto cleanup_inner;

	psidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (psidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(psidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(psidAttrs, "type", "open");
	ret = griefAppendOpenPsIdElement(doc, npgrief, psidAttrs, "psid");
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendReportElement(doc, npgrief, "report", param->category, &reportNode,
				       &reportAttrs);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "reason", param->reason);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendJidElement(doc, reportNode, NULL, "from", &param->from);
	if (ret < 0)
		goto cleanup_inner;

	for (int i = 0; i < param->toCount; ++i) {
		ret = griefAppendJidElement(doc, reportNode, NULL, "to", &param->to[i]);
		if (ret < 0)
			goto cleanup_inner;
	}

	ret = sceRtcFormatRFC3339(dateBuf, &param->date, 0);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "date", NULL, dateBuf, 32u);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "invitationid", NULL, param->invitationId,
					sceClibStrnlen(param->invitationId, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (sceClibStrnlen(param->npTitleId, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "nptitleid", NULL,
						param->npTitleId,
						sceClibStrnlen(param->npTitleId, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (sceClibStrnlen(param->npTitleName, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "nptitlename", NULL,
						param->npTitleName,
						sceClibStrnlen(param->npTitleName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	ret = griefAppendEscapedElement(doc, reportNode, "message", NULL, param->message,
					sceClibStrnlen(param->message, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (sceClibStrnlen(param->sessionId, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "sessionid", NULL,
						param->sessionId,
						sceClibStrnlen(param->sessionId, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (sceClibStrnlen(param->sessionName, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "sessionname", NULL,
						param->sessionName,
						sceClibStrnlen(param->sessionName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (sceClibStrnlen(param->sessionStatus, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "sessionstatus", NULL,
						param->sessionStatus,
						sceClibStrnlen(param->sessionStatus, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (param->attachmentSize != 0) {
		attachAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
		if (attachAttrs == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto cleanup_inner;
		}
		ret = ScebXCe_E7C8B20D(attachAttrs);
		if (ret != 0)
			goto cleanup_inner;

		ret = griefAddIntAttr(attachAttrs, "size", (int)param->attachmentSize);
		if (ret < 0)
			goto cleanup_inner;

		ret = griefAppendEscapedElement(doc, reportNode, "attachment", attachAttrs,
						param->attachmentName,
						sceClibStrnlen(param->attachmentName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0) != 0 || serialized == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	SceSize totalLen = sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) +
			   sceClibStrnlen(serialized, 0x7FFFFFFFu) +
			   sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu) + 1;
	char *outBuf = (char *)griefAlloc(totalLen);
	if (outBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	sceClibStrncpy(outBuf, "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
		       sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) + 1);
	sceClibStrncat(outBuf, serialized, sceClibStrnlen(serialized, 0x7FFFFFFFu) + 1);
	*xmlOut = outBuf;
	ret = 0;

cleanup_inner:
	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		griefFree(rootAttrs);
	}
	if (attachAttrs != NULL) {
		ScebXCe_9C2F9897(attachAttrs);
		griefFree(attachAttrs);
	}

cleanup:
	if (reportAttrs != NULL) {
		ScebXCe_9C2F9897(reportAttrs);
		griefFree(reportAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		griefFree(psidAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		griefFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	if (ticketB64 != NULL)
		griefFree(ticketB64);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

int griefBuildGameAlertReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
				 const SceNpId *ticketNpId,
				 const NpGriefGameAlertReportParam *param)
{
	char *ticketB64 = NULL;
	char *serialized = NULL;
	GriefBxceNodeId reportNode = 0;
	GriefBxceAttributeList *reportAttrs = NULL;
	GriefBxceSerializer serializer;
	char dateBuf[32];
	char psidBuf[36];
	GriefBxceDocument *doc = NULL;
	GriefBxceAttributeList *rootAttrs = NULL;
	GriefBxceAttributeList *psidAttrs = NULL;
	GriefBxceAttributeList *senderPsidAttrs = NULL;
	GriefBxceAttributeList *attachAttrs = NULL;
	int ret;

	ScebXCe_8EA5A077(&serializer);

	doc = (GriefBxceDocument *)griefAlloc(sizeof(GriefBxceDocument));
	if (doc == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup;
	}

	ret = ScebXCe_FAB50608(doc, 1);
	if (ret != 0)
		goto cleanup;

	rootAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (rootAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(rootAttrs);
	if (ret != 0)
		goto cleanup_inner;

	griefAddRootPlatformAttrs(rootAttrs);
	GriefBxceNodeId docRoot = ScebXCe_75E1B095(doc);
	GriefBxceNodeId npgrief = ScebXCe_AC0E4F67(doc, docRoot, "npgrief", rootAttrs, NULL, 0);
	if (npgrief == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefBase64Encode(&ticketB64, ticket, ticketSize);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, npgrief, "ticket", NULL, ticketB64,
			     sceClibStrnlen(ticketB64, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, npgrief, NULL, "ticketjid", ticketNpId);
	if (ret < 0)
		goto cleanup_inner;

	psidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (psidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(psidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(psidAttrs, "type", "open");
	ret = griefAppendOpenPsIdElement(doc, npgrief, psidAttrs, "psid");
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendReportElement(doc, npgrief, "report", param->category, &reportNode,
				       &reportAttrs);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "reason", param->reason);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, reportNode, "senderplatform", NULL, "psp2",
			     sceClibStrnlen("psp2", 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	senderPsidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (senderPsidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(senderPsidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(senderPsidAttrs, "type", "open");
	sce_paf_strncpy(psidBuf, param->senderPsId, 33u);
	if (ScebXCe_AC0E4F67(doc, reportNode, "senderpsid", senderPsidAttrs, psidBuf,
			     sceClibStrnlen(psidBuf, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, reportNode, NULL, "from", &param->from);
	if (ret < 0)
		goto cleanup_inner;

	for (int i = 0; i < param->toCount; ++i) {
		ret = griefAppendJidElement(doc, reportNode, NULL, "to", &param->to[i]);
		if (ret < 0)
			goto cleanup_inner;
	}

	ret = sceRtcFormatRFC3339(dateBuf, &param->date, 0);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "date", NULL, dateBuf, 32u);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "messageid", NULL, param->messageId,
					sceClibStrnlen(param->messageId, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (sceClibStrnlen(param->npTitleId, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "nptitleid", NULL,
						param->npTitleId,
						sceClibStrnlen(param->npTitleId, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (sceClibStrnlen(param->npTitleName, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "nptitlename", NULL,
						param->npTitleName,
						sceClibStrnlen(param->npTitleName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (sceClibStrnlen(param->subject, 0x7FFFFFFFu) != 0) {
		ret = griefAppendEscapedElement(doc, reportNode, "subject", NULL, param->subject,
						sceClibStrnlen(param->subject, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	ret = griefAppendEscapedElement(doc, reportNode, "message", NULL, param->message,
					sceClibStrnlen(param->message, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (param->attachmentSize != 0) {
		attachAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
		if (attachAttrs == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto cleanup_inner;
		}
		ret = ScebXCe_E7C8B20D(attachAttrs);
		if (ret != 0)
			goto cleanup_inner;

		ret = griefAddIntAttr(attachAttrs, "size", (int)param->attachmentSize);
		if (ret < 0)
			goto cleanup_inner;

		ret = griefAppendEscapedElement(doc, reportNode, "attachment", attachAttrs,
						param->attachmentName,
						sceClibStrnlen(param->attachmentName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0) != 0 || serialized == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	SceSize totalLen = sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) +
			   sceClibStrnlen(serialized, 0x7FFFFFFFu) +
			   sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu) + 1;
	char *outBuf = (char *)griefAlloc(totalLen);
	if (outBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	sceClibStrncpy(outBuf, "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
		       sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) + 1);
	sceClibStrncat(outBuf, serialized, sceClibStrnlen(serialized, 0x7FFFFFFFu) + 1);
	*xmlOut = outBuf;
	ret = 0;

cleanup_inner:
	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		griefFree(rootAttrs);
	}
	if (attachAttrs != NULL) {
		ScebXCe_9C2F9897(attachAttrs);
		griefFree(attachAttrs);
	}

cleanup:
	if (reportAttrs != NULL) {
		ScebXCe_9C2F9897(reportAttrs);
		griefFree(reportAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		griefFree(psidAttrs);
	}
	if (senderPsidAttrs != NULL) {
		ScebXCe_9C2F9897(senderPsidAttrs);
		griefFree(senderPsidAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		griefFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	if (ticketB64 != NULL)
		griefFree(ticketB64);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

int griefBuildActivityReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
				const SceNpId *ticketNpId,
				const NpGriefActivityReportParam *param)
{
	char *ticketB64 = NULL;
	char *serialized = NULL;
	GriefBxceNodeId reportNode = 0;
	GriefBxceAttributeList *reportAttrs = NULL;
	GriefBxceSerializer serializer;
	char dateBuf[32];
	GriefBxceDocument *doc = NULL;
	GriefBxceAttributeList *rootAttrs = NULL;
	GriefBxceAttributeList *psidAttrs = NULL;
	GriefBxceAttributeList *attachAttrs = NULL;
	int ret;

	ScebXCe_8EA5A077(&serializer);

	doc = (GriefBxceDocument *)griefAlloc(sizeof(GriefBxceDocument));
	if (doc == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup;
	}

	ret = ScebXCe_FAB50608(doc, 1);
	if (ret != 0)
		goto cleanup;

	rootAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (rootAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(rootAttrs);
	if (ret != 0)
		goto cleanup_inner;

	griefAddRootPlatformAttrs(rootAttrs);
	GriefBxceNodeId docRoot = ScebXCe_75E1B095(doc);
	GriefBxceNodeId npgrief = ScebXCe_AC0E4F67(doc, docRoot, "npgrief", rootAttrs, NULL, 0);
	if (npgrief == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefBase64Encode(&ticketB64, ticket, ticketSize);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, npgrief, "ticket", NULL, ticketB64,
			     sceClibStrnlen(ticketB64, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, npgrief, NULL, "ticketjid", ticketNpId);
	if (ret < 0)
		goto cleanup_inner;

	psidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (psidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(psidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(psidAttrs, "type", "open");
	ret = griefAppendOpenPsIdElement(doc, npgrief, psidAttrs, "psid");
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendReportElement(doc, npgrief, "report", param->category, &reportNode,
				       &reportAttrs);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "reason", param->reason);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "offender", NULL, param->offender,
					sceClibStrnlen(param->offender, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = sceRtcFormatRFC3339(dateBuf, &param->date, 0);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "date", NULL, dateBuf, 32u);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "owner", NULL, param->owner,
					sceClibStrnlen(param->owner, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "statusid", param->statusId);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "commentid", param->commentId);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "comment", NULL, param->comment,
					sceClibStrnlen(param->comment, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "thread", NULL, param->thread,
					sceClibStrnlen(param->thread, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (param->attachmentSize != 0) {
		attachAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
		if (attachAttrs == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto cleanup_inner;
		}
		ret = ScebXCe_E7C8B20D(attachAttrs);
		if (ret != 0)
			goto cleanup_inner;

		ret = griefAddIntAttr(attachAttrs, "size", (int)param->attachmentSize);
		if (ret < 0)
			goto cleanup_inner;

		ret = griefAppendEscapedElement(doc, reportNode, "attachment", attachAttrs,
						param->attachmentName,
						sceClibStrnlen(param->attachmentName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0) != 0 || serialized == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	SceSize totalLen = sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) +
			   sceClibStrnlen(serialized, 0x7FFFFFFFu) +
			   sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu) + 1;
	char *outBuf = (char *)griefAlloc(totalLen);
	if (outBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	sceClibStrncpy(outBuf, "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
		       sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) + 1);
	sceClibStrncat(outBuf, serialized, sceClibStrnlen(serialized, 0x7FFFFFFFu) + 1);
	*xmlOut = outBuf;
	ret = 0;

cleanup_inner:
	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		griefFree(rootAttrs);
	}
	if (attachAttrs != NULL) {
		ScebXCe_9C2F9897(attachAttrs);
		griefFree(attachAttrs);
	}

cleanup:
	if (reportAttrs != NULL) {
		ScebXCe_9C2F9897(reportAttrs);
		griefFree(reportAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		griefFree(psidAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		griefFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	if (ticketB64 != NULL)
		griefFree(ticketB64);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}

int griefBuildSimpleReportXml(char **xmlOut, const void *ticket, SceSize ticketSize,
			      const SceNpId *ticketNpId, const NpGriefSimpleReportParam *param)
{
	char *ticketB64 = NULL;
	char *serialized = NULL;
	GriefBxceNodeId reportNode = 0;
	GriefBxceAttributeList *reportAttrs = NULL;
	GriefBxceSerializer serializer;
	GriefBxceDocument *doc = NULL;
	GriefBxceAttributeList *rootAttrs = NULL;
	GriefBxceAttributeList *psidAttrs = NULL;
	GriefBxceAttributeList *attachAttrs = NULL;
	int ret;

	ScebXCe_8EA5A077(&serializer);

	doc = (GriefBxceDocument *)griefAlloc(sizeof(GriefBxceDocument));
	if (doc == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup;
	}

	ret = ScebXCe_FAB50608(doc, 1);
	if (ret != 0)
		goto cleanup;

	rootAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (rootAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(rootAttrs);
	if (ret != 0)
		goto cleanup_inner;

	griefAddRootPlatformAttrs(rootAttrs);
	GriefBxceNodeId docRoot = ScebXCe_75E1B095(doc);
	GriefBxceNodeId npgrief = ScebXCe_AC0E4F67(doc, docRoot, "npgrief", rootAttrs, NULL, 0);
	if (npgrief == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefBase64Encode(&ticketB64, ticket, ticketSize);
	if (ret < 0)
		goto cleanup_inner;

	if (ScebXCe_AC0E4F67(doc, npgrief, "ticket", NULL, ticketB64,
			     sceClibStrnlen(ticketB64, 0x7FFFFFFFu)) == 0) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	ret = griefAppendJidElement(doc, npgrief, NULL, "ticketjid", ticketNpId);
	if (ret < 0)
		goto cleanup_inner;

	psidAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
	if (psidAttrs == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}
	ret = ScebXCe_E7C8B20D(psidAttrs);
	if (ret != 0)
		goto cleanup_inner;

	ScebXCe_3DD761CF(psidAttrs, "type", "open");
	ret = griefAppendOpenPsIdElement(doc, npgrief, psidAttrs, "psid");
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendReportElement(doc, npgrief, "report", param->category, &reportNode,
				       &reportAttrs);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendIntElement(doc, reportNode, "reason", param->reason);
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "offender", NULL, param->offender,
					sceClibStrnlen(param->offender, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	ret = griefAppendEscapedElement(doc, reportNode, "message", NULL, param->message,
					sceClibStrnlen(param->message, 0x7FFFFFFFu));
	if (ret < 0)
		goto cleanup_inner;

	if (param->attachmentSize != 0) {
		attachAttrs = (GriefBxceAttributeList *)griefAlloc(sizeof(GriefBxceAttributeList));
		if (attachAttrs == NULL) {
			ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
			goto cleanup_inner;
		}
		ret = ScebXCe_E7C8B20D(attachAttrs);
		if (ret != 0)
			goto cleanup_inner;

		ret = griefAddIntAttr(attachAttrs, "size", (int)param->attachmentSize);
		if (ret < 0)
			goto cleanup_inner;

		ret = griefAppendEscapedElement(doc, reportNode, "attachment", attachAttrs,
						param->attachmentName,
						sceClibStrnlen(param->attachmentName, 0x7FFFFFFFu));
		if (ret < 0)
			goto cleanup_inner;
	}

	if (ScebXCe_D7FE96A2(&serializer, doc, &serialized, NULL, 0) != 0 || serialized == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	SceSize totalLen = sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) +
			   sceClibStrnlen(serialized, 0x7FFFFFFFu) +
			   sceClibStrnlen("\r\n\r\n", 0x7FFFFFFFu) + 1;
	char *outBuf = (char *)griefAlloc(totalLen);
	if (outBuf == NULL) {
		ret = NP_GRIEF_ERR_OUT_OF_MEMORY;
		goto cleanup_inner;
	}

	sceClibStrncpy(outBuf, "<?xml version=\"1.0\" encoding=\"utf-8\"?>",
		       sceClibStrnlen("<?xml version=\"1.0\" encoding=\"utf-8\"?>", 0x7FFFFFFFu) + 1);
	sceClibStrncat(outBuf, serialized, sceClibStrnlen(serialized, 0x7FFFFFFFu) + 1);
	*xmlOut = outBuf;
	ret = 0;

cleanup_inner:
	if (rootAttrs != NULL) {
		ScebXCe_9C2F9897(rootAttrs);
		griefFree(rootAttrs);
	}
	if (attachAttrs != NULL) {
		ScebXCe_9C2F9897(attachAttrs);
		griefFree(attachAttrs);
	}

cleanup:
	if (reportAttrs != NULL) {
		ScebXCe_9C2F9897(reportAttrs);
		griefFree(reportAttrs);
	}
	if (psidAttrs != NULL) {
		ScebXCe_9C2F9897(psidAttrs);
		griefFree(psidAttrs);
	}
	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		griefFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	if (ticketB64 != NULL)
		griefFree(ticketB64);
	ScebXCe_D24E80F2(&serializer);
	return ret;
}
