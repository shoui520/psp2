/* The NP uploader client's connections. */
#include "np_uploader_internal.h"

#define NP_SCHEME		"https://"
#define NP_HOST			"uploader."
#define NP_DOMAIN		".community.playstation.net"

#define NP_CONNECT_TIMEOUT	30000000	/* 30 seconds */
#define NP_TRANSFER_TIMEOUT	120000000	/* 2 minutes */

int npHttpClose(NpTransaction *transaction)
{
	if (transaction->httpRequest > 0) {
		sceHttpDeleteRequest(transaction->httpRequest);
		transaction->httpRequest = 0;
	}
	if (transaction->connection > 0) {
		sceHttpDeleteConnection(transaction->connection);
		transaction->connection = 0;
	}
	return 0;
}

/* "https://uploader.<country>.<environment>.community.playstation.net<path>" */
static inline __attribute__((always_inline)) char *CreateUrl(const NpClient *client,
							     const char *country, const char *path)
{
	SceSize size = NP_STRLEN(NP_SCHEME) + NP_STRLEN(NP_HOST) + NP_STRLEN(country) + 1 +
		       NP_STRLEN(client->environment) + NP_STRLEN(NP_DOMAIN) + NP_STRLEN(path) + 1;

	char *url = (char *)npMalloc(size);
	if (url != NULL) {
		sceClibMemset(url, 0, size);
		sceClibStrncpy(url, NP_SCHEME, sizeof(NP_SCHEME) - 1);
		npStrlcat(url, NP_HOST, size);
		npStrlcat(url, country, size);
		npStrlcat(url, ".", size);
		npStrlcat(url, client->environment, size);
		npStrlcat(url, NP_DOMAIN, size);
		npStrlcat(url, path, size);
	}
	return url;
}

static inline __attribute__((always_inline)) int OpenUrl(NpTransaction *transaction, const char *url,
							 int method, SceSize contentLength)
{
	if (transaction->connection > 0)
		npHttpClose(transaction);

	int ret = sceHttpCreateConnectionWithURL(transaction->client->httpTemplate, url, SCE_TRUE);
	if (ret >= 0) {
		transaction->connection = ret;
		ret = sceHttpCreateRequestWithURL(ret, method, url, 0);
	}
	if (ret < 0) {
		npHttpClose(transaction);
		return ret;
	}

	transaction->httpRequest = ret;
	sceHttpSetConnectTimeOut(ret, NP_CONNECT_TIMEOUT);
	sceHttpSetSendTimeOut(transaction->httpRequest, NP_TRANSFER_TIMEOUT);
	sceHttpSetRecvTimeOut(transaction->httpRequest, NP_TRANSFER_TIMEOUT);
	sceHttpSetAcceptEncodingGZIPEnabled(transaction->httpRequest, SCE_FALSE);
	sceHttpRemoveRequestHeader(transaction->httpRequest, "Accept");
	sceHttpRemoveRequestHeader(transaction->httpRequest, "Accept-Encoding");
	sceHttpRemoveRequestHeader(transaction->httpRequest, "Accept-Charset");
	if (contentLength != 0)
		sceHttpSetRequestContentLength(transaction->httpRequest, contentLength);
	return 0;
}

int npHttpOpen(NpTransaction *transaction, int url, const char *country, SceSize contentLength)
{
	char *text = NULL;
	int method = SCE_HTTP_METHOD_GET;
	int ret = 0;

	switch (url) {
	case NP_URL_UPLOAD_DATA:
		method = SCE_HTTP_METHOD_POST;
		text = CreateUrl(transaction->client, transaction->client->country,
				 "/uploader/sec/upload_data");
		if (text == NULL)
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		break;
	case NP_URL_DOWNLOAD_DATA:
		method = SCE_HTTP_METHOD_POST;
		if (country == NULL)
			return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;
		text = CreateUrl(transaction->client, country, "/uploader/sec/download_data");
		if (text == NULL)
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		break;
	case NP_URL_GET_DATA_LIST:
		method = SCE_HTTP_METHOD_POST;
		text = CreateUrl(transaction->client, transaction->client->country,
				 "/uploader/sec/get_data_list");
		if (text == NULL)
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		break;
	case NP_URL_GET_QUOTA:
		method = SCE_HTTP_METHOD_POST;
		text = CreateUrl(transaction->client, transaction->client->country,
				 "/uploader/sec/get_quota");
		if (text == NULL)
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		break;
	case NP_URL_DELETE_DATA:
		method = SCE_HTTP_METHOD_POST;
		text = CreateUrl(transaction->client, transaction->client->country,
				 "/uploader/sec/delete_data");
		if (text == NULL)
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		break;
	}

	if (ret >= 0)
		ret = OpenUrl(transaction, text, method, contentLength);
	if (text != NULL)
		npFree(text);
	return ret;
}
