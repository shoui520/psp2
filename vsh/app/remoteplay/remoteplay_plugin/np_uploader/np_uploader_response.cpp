/* The NP uploader client's reading of the server's documents. */
#include "np_uploader_internal.h"

#define NP_DOCUMENT_SIZE_MAX	0x18000

#define NP_REQUEST_BODY_26	26		/* request types whose body the caller reads */
#define NP_REQUEST_BODY_27	27

static inline __attribute__((always_inline)) void DeleteNodeList(BxceNodeList *nodes)
{
	if (nodes != NULL) {
		ScebXCe_1F59F0C4(nodes);
		if (nodes != NULL)
			ScebXCe_EC560647(nodes);
	}
}

/* a node's attribute, by its name in any case */
static inline __attribute__((always_inline)) const char *GetAttr(const BxceDocument *doc,
								 BxceNodeId node, const char *name)
{
	BxceNodeId attr = ScebXCe_B034C595(doc, node);

	while (attr != 0) {
		const char *attrName = ScebXCe_B4989A58(doc, attr);
		const char *value = ScebXCe_84383D8E(doc, attr);

		if (attrName != NULL && sceClibStrncasecmp(attrName, name, NP_STRLEN(name) + 1) == 0)
			return value;
		attr = ScebXCe_134F491C(doc, attr);
	}
	return NULL;
}

int npXmlCheckResult(const BxceDocument *doc, const char *name)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, ScebXCe_CED6BECF(doc), name);
	if (nodes != NULL) {
		const char *result = GetAttr(doc, ScebXCe_6C46D786(nodes, 0), "result");

		if (result != NULL && NP_STRLEN(result) == 2) {
			int code = SceNpCommon_4C4AA451(result, NULL, 16);
			if (code >= 0 && code <= 0xFF) {
				ret = code;
				if (code != 0)
					ret = code + NP_COMMUNITY_SERVER_ERROR_BASE;
			}
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

/* the document at the start of a response; the rest of it stays to be read */
static int ReceiveDocument(NpTransaction *transaction, BxceDocument **doc, int signature,
			   SceUInt64 *remaining)
{
	int statusCode;
	SceUInt64 contentLength = 0;
	SceSize size = 0;
	SceSize readSize = 0;
	SceUInt8 digest[20];
	SceUInt8 hasMore = 0;
	char *text = NULL;
	BxceDocumentBuilder *builder = NULL;

	int ret = npHttpReadHeaders(transaction, &statusCode, &contentLength, &size, digest, signature);
	if (ret >= 0 && doc == NULL) {
		if (transaction->type == NP_REQUEST_BODY_26 || transaction->type == NP_REQUEST_BODY_27) {
			if (remaining != NULL)
				*remaining = contentLength;
		} else {
			npHttpClose(transaction);
		}
		return 0;
	}
	if (ret >= 0) {
		if (contentLength == 0) {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		} else if (size != 0) {
			hasMore = 1;
			if (size > contentLength)
				ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			else if (remaining != NULL)
				*remaining = contentLength - size;
		} else if (contentLength > NP_DOCUMENT_SIZE_MAX) {
			ret = SCE_NP_COMMUNITY_ERROR_BODY_TOO_LARGE;
		} else {
			size = (SceSize)contentLength;
			if (remaining != NULL)
				*remaining = 0;
		}
	}
	if (ret >= 0 && size > NP_DOCUMENT_SIZE_MAX)
		ret = SCE_NP_COMMUNITY_ERROR_BODY_TOO_LARGE;
	if (ret >= 0) {
		text = (char *)npMalloc(size + 1);
		if (text == NULL)
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		else if (transaction->aborted == 1)
			ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
		else
			ret = npHttpRead(transaction, text, size, &readSize);
	}
	if (ret >= 0) {
		if (readSize != size) {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		} else {
			if (hasMore == 0)
				npHttpClose(transaction);
			text[size] = '\0';

			builder = (BxceDocumentBuilder *)ScebXCe_B8DDE741(sizeof(BxceDocumentBuilder));
			if (builder == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			} else if (ScebXCe_11D1FC0D(builder) != 0) {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			} else {
				ScebXCe_A40944DD(&builder->parser, 0);
				if (ScebXCe_BC0D9A6B(builder, text, size, 1) != 0) {
					ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
				} else {
					BxceDocument *parsed = builder->document;

					if (builder->parser.status !=
					    SCE_BXCE_ERROR_XML_PARSE_IN_PROGRESS)
						builder->document = NULL;
					*doc = parsed;
					if (parsed == NULL) {
						ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
					} else {
						npFree(text);
						ScebXCe_8FA315F1(builder);
						ScebXCe_EC560647(builder);
						return 0;
					}
				}
			}
		}
	}

	npHttpClose(transaction);
	if (text != NULL)
		npFree(text);
	if (builder != NULL) {
		ScebXCe_8FA315F1(builder);
		ScebXCe_EC560647(builder);
	}
	return ret;
}

int npHttpReceiveDocument(NpTransaction *transaction, BxceDocument **doc, int signature,
			  SceUInt64 *remaining)
{
	return ReceiveDocument(transaction, doc, signature, remaining);
}

int npHttpExpect(NpTransaction *transaction, const void *expected, SceSize size)
{
	SceSize readSize;
	int ret;

	void *data = npMalloc(size);
	if (data == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	} else if (transaction->aborted == 1) {
		ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
	} else {
		ret = npHttpRead(transaction, data, size, &readSize);
		if (ret >= 0) {
			if (readSize != size)
				ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			else if (sceClibMemcmp(data, expected, size) != 0)
				ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			else
				ret = 0;
		}
	}
	if (data != NULL)
		npFree(data);
	return ret;
}

int npXmlGetIntAttr(const BxceDocument *doc, BxceNodeId node, const char *name, int *value)
{
	const char *text = GetAttr(doc, node, name);
	if (text == NULL)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	*value = SceNpCommon_CC8E6AC6(text);
	return 0;
}

int npXmlGetInt(const BxceDocument *doc, BxceNodeId node, const char *name, int *value)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, name);
	if (nodes != NULL) {
		BxceNodeId child = ScebXCe_FEA6E4A1(doc, ScebXCe_6C46D786(nodes, 0));
		if (child != 0) {
			const char *text = ScebXCe_33825EFF(doc, child);
			if (text != NULL) {
				*value = SceNpCommon_CC8E6AC6(text);
				ret = 0;
			}
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

int npXmlGetInt64(const BxceDocument *doc, BxceNodeId node, const char *name, SceUInt64 *value)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, name);
	if (nodes != NULL) {
		BxceNodeId child = ScebXCe_FEA6E4A1(doc, ScebXCe_6C46D786(nodes, 0));
		if (child != 0) {
			const char *text = ScebXCe_33825EFF(doc, child);
			if (text != NULL) {
				*value = SceNpCommon_E1FF4E70(text);
				ret = 0;
			}
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

int npXmlGetDate(const BxceDocument *doc, BxceNodeId node, const char *name, SceRtcTick *date)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, name);
	if (nodes != NULL) {
		BxceNodeId child = ScebXCe_FEA6E4A1(doc, ScebXCe_6C46D786(nodes, 0));
		if (child != 0) {
			const char *text = ScebXCe_33825EFF(doc, child);
			if (text != NULL && sceRtcParseDateTime(date, text) >= 0)
				ret = 0;
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

int npXmlGetNpId(const BxceDocument *doc, BxceNodeId node, const char *name, SceNpId *npId)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, name);
	if (nodes != NULL) {
		ScebXCe_6C46D786(nodes, 0);
		BxceNodeId child = ScebXCe_FEA6E4A1(doc, ScebXCe_6C46D786(nodes, 0));
		if (child != 0) {
			const char *text = ScebXCe_33825EFF(doc, child);
			if (text != NULL) {
				ret = npJidToNpId(npId, text);
				if (ret >= 0)
					ret = 0;
			}
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

int npXmlGetReference(const BxceDocument *doc, BxceNodeId node, const char *name, char *reference)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	sceClibMemset(reference, 0, sizeof(((NpUploaderDataInfo *)0)->reference));
	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, name);
	if (nodes != NULL) {
		BxceNodeId child = ScebXCe_FEA6E4A1(doc, ScebXCe_6C46D786(nodes, 0));
		if (child != 0) {
			const char *text = ScebXCe_33825EFF(doc, child);
			if (text != NULL && NP_STRLEN(text) < 64) {
				sceClibStrncpy(reference, text, 63);
				ret = 0;
			}
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

static inline __attribute__((always_inline)) int IsText(const char *text, const char *name)
{
	return sceClibStrncasecmp(text, name, NP_STRLEN(name) + 1) == 0;
}

int npXmlGetQuota(const BxceDocument *doc, BxceNodeId node, const char *name, SceInt32 *quota)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, name);
	if (nodes != NULL) {
		BxceNodeId child = ScebXCe_FEA6E4A1(doc, ScebXCe_6C46D786(nodes, 0));
		if (child != 0) {
			const char *text = ScebXCe_33825EFF(doc, child);
			if (text != NULL) {
				if (IsText(text, "sys"))
					*quota = NP_UPLOADER_QUOTA_SYS;
				else if (IsText(text, "game"))
					*quota = NP_UPLOADER_QUOTA_GAME;
				else if (IsText(text, "premo"))
					*quota = NP_UPLOADER_QUOTA_PREMO;
				else if (IsText(text, "premo2"))
					*quota = NP_UPLOADER_QUOTA_PREMO2;
				else
					*quota = NP_UPLOADER_QUOTA_NONE;
				ret = 0;
			}
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

int npXmlGetApplication(const BxceDocument *doc, BxceNodeId node, const char *name,
			SceNpCommunicationId *application)
{
	int ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, name);
	if (nodes != NULL) {
		BxceNodeId child = ScebXCe_FEA6E4A1(doc, ScebXCe_6C46D786(nodes, 0));
		if (child != 0) {
			const char *text = ScebXCe_33825EFF(doc, child);
			if (text != NULL) {
				ret = SceNpCommon_5BC54899(application, text);
				if (ret >= 0)
					ret = 0;
			}
		}
	}
	DeleteNodeList(nodes);
	return ret;
}

int npXmlEnterElement(const BxceDocument *doc, BxceNodeId *node, const char *name)
{
	BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, *node, name);
	if (nodes == NULL)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	*node = ScebXCe_6C46D786(nodes, 0);
	return 0;
}
