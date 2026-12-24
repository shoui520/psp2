/* The NP uploader client's requests: the account's files listed and downloaded. */
#include "np_uploader_internal.h"

#define NP_UPLOADER_HEAP_SIZE	0x2000
#define NP_LIST_XML_SIZE	384		/* the list request without its ticket */
#define NP_DOCUMENT_END		"\r\n\r\n"

static int s_heap[NP_UPLOADER_HEAP_SIZE / sizeof(int)];

/* the files a list response names */
static int ParseDataList(const BxceDocument *doc, NpUploaderDataInfo **list)
{
	int num = 0;
	BxceNodeId node = 0;

	int ret = npXmlCheckResult(doc, "uploader");
	if (ret >= 0) {
		node = ScebXCe_CED6BECF(doc);
		ret = npXmlEnterElement(doc, &node, "uploader");
	}
	if (ret >= 0)
		ret = npXmlEnterElement(doc, &node, "list");
	if (ret >= 0)
		ret = npXmlGetIntAttr(doc, node, "num", &num);
	if (ret >= 0) {
		BxceNodeList *nodes = ScebXCe_1FA24DC0(doc, node, "data-info");

		if (nodes == NULL || nodes->length != num) {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		} else {
			NpUploaderDataInfo *last = NULL;

			*list = NULL;
			for (int i = 0; i < num; i++) {
				node = ScebXCe_6C46D786(nodes, i);

				NpUploaderDataInfo *info =
					(NpUploaderDataInfo *)npMalloc(sizeof(NpUploaderDataInfo));
				if (info == NULL) {
					ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
					break;
				}
				sceClibMemset(info, 0, sizeof(*info));
				ret = npXmlGetReference(doc, node, "reference", info->reference);
				if (ret >= 0)
					ret = npXmlGetApplication(doc, node, "application",
								  &info->application);
				if (ret >= 0)
					ret = npXmlGetInt64(doc, node, "size", &info->size);
				if (ret >= 0)
					ret = npXmlGetDate(doc, node, "date", &info->date);
				if (ret >= 0)
					ret = npXmlGetInt64(doc, node, "size", &info->storedSize);
				if (ret < 0) {
					npFree(info);
					break;
				}
				if (*list == NULL)
					*list = info;
				if (last != NULL)
					last->next = info;
				last = info;
			}
			if (ret >= 0)
				return 0;
		}
	}

	NpUploaderDataInfo *info = *list;
	while (info != NULL) {
		NpUploaderDataInfo *next = info->next;
		npFree(info);
		info = next;
	}
	*list = NULL;
	return ret;
}

static inline __attribute__((always_inline)) int PrintJid(char *xml, SceSize size, const SceNpId *npId)
{
	char *jid = NULL;

	int ret = npNpIdToJid(&jid, npId);
	if (ret >= 0)
		ret = sceClibSnprintf(xml, size, "<%s>%s</%s>", "ticketjid", jid, "ticketjid");
	if (jid != NULL) {
		npFree(jid);
		jid = NULL;
	}
	return ret;
}

static inline __attribute__((always_inline)) int PrintQuota(char *xml, SceSize size, int quota)
{
	const char *name;

	switch (quota) {
	case NP_UPLOADER_QUOTA_SYS:
		name = "sys";
		break;
	case NP_UPLOADER_QUOTA_GAME:
		name = "game";
		break;
	case NP_UPLOADER_QUOTA_PREMO:
		name = "premo";
		break;
	case NP_UPLOADER_QUOTA_PREMO2:
		name = "premo2";
		break;
	default:
		return SCE_NP_COMMUNITY_ERROR_INVALID_PARTITION;
	}
	return sceClibSnprintf(xml, size, "<%s>%s</%s>", "quota", name, "quota");
}

/* a list request's document; its length */
static int CreateListRequest(char **xml, const void *ticket, SceSize ticketSize, const SceNpId *npId,
			     int quota, SceUInt32 start, SceUInt32 count)
{
	char *text = NULL;
	char *encoded = NULL;

	int ret = npBase64Encode(&encoded, ticket, ticketSize);
	if (ret >= 0) {
		SceSize size = NP_STRLEN(encoded) + NP_LIST_XML_SIZE;

		text = (char *)npMalloc(size);
		if (text == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		} else {
			char version[8];
			char *p = text;

			ret = sceClibSnprintf(p, size, "%s", NP_XML_DECLARATION);
			size -= ret;
			p += ret;

			SceNpCommon_0624AE44(version);
			ret = sceClibSnprintf(p, size, "<%s %s=\"%s\" %s=\"%s\">", "uploader",
					      "platform", "psp2", "sv", version);
			size -= ret;
			p += ret;

			ret = sceClibSnprintf(p, size, "<%s>%s</%s>", "ticket", encoded, "ticket");
			size -= ret;
			p += ret;

			ret = PrintJid(p, size, npId);
			if (ret >= 0) {
				size -= ret;
				p += ret;
				ret = PrintQuota(p, size, quota);
			}
			if (ret >= 0) {
				size -= ret;
				p += ret;
				ret = sceClibSnprintf(p, size, "<%s>%u</%s>", "start", start, "start");
				size -= ret;
				p += ret;
				ret = sceClibSnprintf(p, size, "<%s>%u</%s>", "list-max", count,
						      "list-max");
				size -= ret;
				p += ret;
				ret = sceClibSnprintf(p, size, "</%s>", "uploader");
				p += ret;
				*xml = text;
				ret = p - text;
			}
		}
	}
	if (encoded != NULL)
		npFree(encoded);
	if (ret < 0 && text != NULL)
		npFree(text);
	return ret;
}

int npUploaderGetDataList(int request, const void *ticket, SceSize ticketSize, const SceNpId *npId,
			  int quota, NpUploaderDataInfo **list, SceUInt32 start, SceUInt32 count,
			  const void *option)
{
	NpTransaction *transaction = NULL;
	char *xml = NULL;
	BxceDocument *doc = NULL;
	int sent;
	int ret;

	if (ticket == NULL || npId == NULL || list == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	} else {
		ret = npTransactionAcquire(request, &transaction);
		if (ret >= 0) {
			if (transaction->type != NP_REQUEST_UPLOADER)
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_TYPE;
			else
				ret = CreateListRequest(&xml, ticket, ticketSize, npId, quota, start,
							count);
		}
		if (ret >= 0)
			ret = npHttpOpen(transaction, NP_URL_GET_DATA_LIST, NULL, ret);
		if (ret >= 0)
			ret = npHttpSend(transaction, xml, NP_STRLEN(xml), &sent);
		if (ret >= 0)
			ret = npHttpReceiveDocument(transaction, &doc, NP_SIGNATURE_NONE, NULL);
		if (ret >= 0)
			ret = npHttpClose(transaction);
		if (ret >= 0)
			ret = ParseDataList(doc, list);
		if (ret >= 0) {
			for (NpUploaderDataInfo *info = *list; info != NULL; info = info->next) {
				ret = npTransactionKeep(transaction, info);
				if (ret < 0)
					break;
			}
			if (ret >= 0) {
				if (xml != NULL) {
					npFree(xml);
					xml = NULL;
				}
				/* the transaction is released once more below */
				if (transaction != NULL)
					npTransactionRelease(transaction);
			}
		}
	}

	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		if (doc != NULL)
			ScebXCe_EC560647(doc);
	}
	if (xml != NULL) {
		npFree(xml);
		xml = NULL;
	}
	if (transaction != NULL) {
		if (transaction->aborted == 1)
			ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
		npTransactionRelease(transaction);
	}
	return ret;
}

static int CreateDownloadRequest(char **xml, const void *ticket, SceSize ticketSize,
				 const SceNpId *npId, const char *reference);

/* the transaction's NpDownload, made for its first call */
static inline __attribute__((always_inline)) int GetDownload(NpTransaction **transaction,
							     NpDownload **state)
{
	int ret = 0;

	if ((*transaction)->option == NULL) {
		(*transaction)->option = npMalloc(sizeof(NpDownload));
		if ((*transaction)->option == NULL)
			return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		sceClibMemset((*transaction)->option, 0, sizeof(NpDownload));
		*state = (NpDownload *)(*transaction)->option;
		(*state)->state = NP_DOWNLOAD_IDLE;
		ret = npTransactionKeep(*transaction, *state);
		if (ret < 0) {
			npFree((*transaction)->option);
			(*transaction)->option = NULL;
			return ret;
		}
	}
	*state = (NpDownload *)(*transaction)->option;
	return ret;
}

int npUploaderDownload(int request, const void *ticket, SceSize ticketSize, const SceNpId *npId,
		       const char *reference, void *data, SceUInt64 size,
		       NpUploaderDownload *download, const void *option)
{
	BxceDocument *doc = NULL;
	NpTransaction *transaction = NULL;
	char *xml = NULL;
	NpDownload *state = NULL;
	BxceNodeList *nodes = NULL;
	SceUInt64 remaining;
	int ret;

	if (ticket == NULL || npId == NULL || download == NULL || reference == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	} else if (data == NULL && size != 0) {
		ret = SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
	} else if (option != NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	} else {
		ret = npTransactionAcquire(request, &transaction);
		if (ret >= 0) {
			if (transaction->type != NP_REQUEST_UPLOADER)
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_TYPE;
			else
				ret = GetDownload(&transaction, &state);
		}
		if (ret >= 0) {
			if (state->state == NP_DOWNLOAD_FAILED)
				ret = (int)state->result;
			else if (state->state == NP_DOWNLOAD_DONE)
				ret = SCE_NP_COMMUNITY_ERROR_TRANSACTION_ALREADY_END;
		}
		if (ret >= 0 && state->state == NP_DOWNLOAD_IDLE) {
			char country[8];
			int sent;
			int fileSize;
			BxceNodeId node = 0;

			/* a reference starts with the country whose server has the file */
			sceClibMemset(country, 0, sizeof(country));
			sceClibMemcpy_safe(country, reference, 2);

			ret = CreateDownloadRequest(&xml, ticket, ticketSize, npId, reference);
			if (ret >= 0)
				ret = npHttpOpen(transaction, NP_URL_DOWNLOAD_DATA, country,
						 NP_STRLEN(xml));
			if (ret >= 0)
				ret = npHttpSend(transaction, xml, NP_STRLEN(xml), &sent);
			if (ret >= 0) {
				if (xml != NULL) {
					npFree(xml);
					xml = NULL;
				}
				ret = npHttpReceiveDocument(transaction, &doc, NP_SIGNATURE_NONE,
							    &remaining);
			}
			if (ret >= 0)
				ret = npXmlCheckResult(doc, "uploader");
			if (ret >= 0) {
				node = ScebXCe_CED6BECF(doc);
				nodes = ScebXCe_1FA24DC0(doc, node, "uploader");
				if (nodes == NULL)
					ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			}
			if (ret >= 0) {
				node = ScebXCe_6C46D786(nodes, 0);
				ret = npXmlGetNpId(doc, node, "jid", &download->npId);
			}
			if (ret >= 0)
				ret = npXmlGetQuota(doc, node, "quota", &download->quota);
			if (ret >= 0)
				ret = npXmlGetApplication(doc, node, "application",
							  &download->application);
			if (ret >= 0)
				ret = npXmlGetInt(doc, node, "size", &fileSize);
			if (ret >= 0) {
				download->size = (SceUInt32)fileSize;
				npXmlGetDate(doc, node, "date", &download->date);
				ret = npHttpExpect(transaction, NP_DOCUMENT_END,
						   NP_STRLEN(NP_DOCUMENT_END));
			}
			if (ret >= 0) {
				remaining -= NP_STRLEN(NP_DOCUMENT_END);
				state->total = (SceSize)remaining;
				state->remaining = (SceSize)remaining;
				state->state = NP_DOWNLOAD_ACTIVE;
			}
		}
		if (ret >= 0) {
			SceUInt64 left = state->remaining;

			ret = 0;
			if (state->state == NP_DOWNLOAD_ACTIVE && size != 0) {
				SceSize readSize;

				if (left < size)
					size = left;
				ret = npHttpRead(transaction, data, (SceSize)size, &readSize);
				if (ret >= 0) {
					if (readSize != size) {
						ret = SCE_NP_COMMUNITY_ERROR_HTTP_SERVER;
					} else {
						state->remaining -= readSize;
						left = state->remaining;
						ret = readSize;
					}
				}
			}
			if (ret >= 0 && left == 0) {
				npHttpClose(transaction);
				state->state = NP_DOWNLOAD_DONE;
			}
		}
	}

	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		if (doc != NULL)
			ScebXCe_EC560647(doc);
	}
	if (nodes != NULL) {
		ScebXCe_1F59F0C4(nodes);
		ScebXCe_EC560647(nodes);
	}
	if (xml != NULL) {
		npFree(xml);
		xml = NULL;
	}
	if (transaction != NULL) {
		if (transaction->aborted == 1)
			ret = SCE_NP_COMMUNITY_ERROR_ABORTED;
		if (ret < 0 && state != NULL) {
			state->result = ret;
			state->state = NP_DOWNLOAD_FAILED;
		}
		npTransactionRelease(transaction);
	}
	return ret;
}

/* the uploader element with the ticket, whose it is and the file asked for */
static inline __attribute__((always_inline)) int AppendDownload(BxceDocument *doc,
								const BxceAttributeList *attrs,
								const void *ticket,
								SceSize ticketSize,
								const SceNpId *npId,
								const char *reference,
								char **encoded)
{
	BxceNodeId node = ScebXCe_AC0E4F67(doc, ScebXCe_75E1B095(doc), "uploader", attrs, NULL, 0);
	if (node == 0)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;

	int ret = npBase64Encode(encoded, ticket, ticketSize);
	if (ret >= 0) {
		if (ScebXCe_AC0E4F67(doc, node, "ticket", NULL, *encoded, NP_STRLEN(*encoded)) == 0)
			return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		ret = npXmlAppendJid(doc, node, NULL, "ticketjid", npId);
		if (ret >= 0)
			ret = npXmlAppendText(doc, node, "reference", reference);
	}
	return ret;
}

/* the document as text after the XML declaration */
static inline __attribute__((always_inline)) int SerializeDocument(BxceSerializer *serializer,
								   const BxceDocument *doc,
								   char **serialized, char **xml)
{
	if (ScebXCe_D7FE96A2(serializer, doc, serialized, NULL, 0) != 0 || *serialized == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;

	char *text = (char *)npMalloc(NP_STRLEN(NP_XML_DECLARATION) + NP_STRLEN(*serialized) + 1);
	if (text == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	sceClibStrncpy(text, NP_XML_DECLARATION, NP_STRLEN(NP_XML_DECLARATION) + 1);
	sceClibStrncat(text, *serialized, NP_STRLEN(*serialized) + 1);
	*xml = text;
	return 0;
}

static int CreateDownloadRequest(char **xml, const void *ticket, SceSize ticketSize,
				 const SceNpId *npId, const char *reference)
{
	char *encoded = NULL;
	char *serialized = NULL;
	BxceSerializer serializer;
	int ret;

	ScebXCe_8EA5A077(&serializer);
	BxceDocument *doc = (BxceDocument *)npMalloc(sizeof(BxceDocument));
	if (doc == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	} else {
		ret = ScebXCe_FAB50608(doc, 1);
		if (ret == 0) {
			BxceAttributeList *attrs =
				(BxceAttributeList *)npMalloc(sizeof(BxceAttributeList));
			if (attrs == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			} else {
				ret = ScebXCe_E7C8B20D(attrs);
				if (ret == 0) {
					npXmlAddPlatform(attrs);
					ret = AppendDownload(doc, attrs, ticket, ticketSize, npId,
							     reference, &encoded);
					if (ret >= 0)
						ret = SerializeDocument(&serializer, doc,
									&serialized, xml);
				}
			}
			if (attrs != NULL) {
				ScebXCe_9C2F9897(attrs);
				npFree(attrs);
			}
		}
	}

	if (doc != NULL) {
		ScebXCe_B0891B13(doc);
		npFree(doc);
	}
	if (serialized != NULL)
		ScebXCe_EC560647(serialized);
	if (encoded != NULL)
		npFree(encoded);
	ScebXCe_D24E80F2();
	return ret;
}

int npHttpSend(NpTransaction *transaction, const void *body, SceSize size, int *result)
{
	if (transaction->aborted == 1)
		return SCE_NP_COMMUNITY_ERROR_ABORTED;

	int ret = sceHttpSendRequest(transaction->httpRequest, body, size);
	if (ret >= 0 && result != NULL)
		*result = ret;
	return ret;
}

int npUploaderInit(void)
{
	int ret = npHeapInit(sizeof(s_heap), s_heap);
	if (ret >= 0)
		ret = npCoreInit();
	return ret;
}

int npUploaderTerm(void)
{
	npCoreTerm();
	npHeapTerm();
	return 0;
}

int npUploaderCreateContext(const SceNpId *npId)
{
	char country[3];
	char environment[17];

	if (npId == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	if (npCoreIsInitialized() != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	sceClibMemset(country, 0, sizeof(country));
	sceClibMemset(environment, 0, sizeof(environment));
	/* the domain part starts with the region, then the account's country */
	sceClibStrncpy(country, (const char *)&npId->opt[2], 2);
	sceNpCommonGetNpEnviroment(environment);
	return npClientCreate(&npId->handle, environment, country);
}

int npUploaderCreateRequest(const SceNpId *npId, int type, const void *option)
{
	NpClient *client = NULL;
	int ret;

	if (npCoreIsInitialized() != 1) {
		ret = SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
	} else {
		ret = npClientAcquire(npId->handle.data, &client);
		if (ret >= 0) {
			if (type != NP_REQUEST_UPLOADER)
				ret = SCE_NP_COMMUNITY_ERROR_UNKNOWN_TYPE;
			else
				ret = npTransactionCreate(client, NP_REQUEST_UPLOADER,
							  NP_OWNER_UPLOADER, NULL);
			if (ret >= 0)
				return ret;
		}
	}
	if (client != NULL)
		npClientRelease(client);
	return ret;
}

int npUploaderAbortRequest(int request)
{
	NpTransaction *transaction = NULL;

	int ret = npTransactionAcquire(request, &transaction);
	if (ret >= 0) {
		transaction->aborted = 1;
		if (transaction->httpRequest != 0)
			ret = sceHttpAbortRequest(transaction->httpRequest);
	}
	if (transaction != NULL)
		npTransactionRelease(transaction);
	return ret;
}

int npUploaderDeleteContext(const SceNpId *npId)
{
	return npClientDelete((const char *)npId);
}

int npUploaderDeleteRequest(int request)
{
	return npTransactionDelete(request, NP_OWNER_UPLOADER);
}
