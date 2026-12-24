/* The NP uploader client's reading of HTTP responses. */
#include "np_uploader_internal.h"

#define NP_HTTP_OK		200
#define NP_DIGEST_SIZE		20
#define NP_COMMENT_SIZE		65		/* "<!--Sce-Np-Signature: <digest>-->" */
#define NP_REQUEST_NO_CONTENT	27		/* a request type whose errors have no body */

static inline __attribute__((always_inline)) int ReadData(NpTransaction *transaction, void *data,
							  SceSize size, SceSize *readSize)
{
	SceSize remaining = size;
	int ret = 0;

	while (remaining != 0) {
		if (transaction->aborted == 1)
			return SCE_NP_COMMUNITY_ERROR_ABORTED;
		ret = sceHttpReadData(transaction->httpRequest, (char *)data + (size - remaining),
				      remaining);
		if (ret < 0)
			return ret;
		if (ret == 0)
			break;
		remaining -= ret;
	}
	*readSize = size - remaining;
	return ret;
}

static inline __attribute__((always_inline)) int ParseDigest(SceUInt8 *digest, const char *text,
							     SceSize length)
{
	char hex[4];

	if (length < NP_DIGEST_SIZE * 2)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	for (int i = 0; i < NP_DIGEST_SIZE; i++) {
		sceClibMemcpy_safe(hex, text, 2);
		hex[2] = '\0';
		int value = SceNpCommon_4C4AA451(hex, NULL, 16);
		if (value < 0 || value > 0xFF)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		digest[i] = value;
		text += 2;
	}
	return 0;
}

int npHttpRead(NpTransaction *transaction, void *data, SceSize size, SceSize *readSize)
{
	return ReadData(transaction, data, size, readSize);
}

int npHttpReadSignature(NpTransaction *transaction, SceUInt8 *digest, SceUInt64 *contentLength)
{
	char line[NP_COMMENT_SIZE + 1];
	SceSize readSize = 0;
	SceSize consumed;

	if (transaction->aborted == 1)
		return SCE_NP_COMMUNITY_ERROR_ABORTED;

	int ret = ReadData(transaction, line, NP_COMMENT_SIZE, &readSize);
	if (ret < 0)
		return ret;
	if (readSize != NP_COMMENT_SIZE)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	consumed = NP_COMMENT_SIZE;

	SceSize prefix = NP_STRLEN("<!--") + NP_STRLEN("Sce-Np-Signature") + NP_STRLEN(": ");
	if (sceClibStrncasecmp(line, "<!--Sce-Np-Signature: ", prefix) != 0)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	ret = ParseDigest(digest, line + prefix, NP_COMMENT_SIZE - prefix);
	if (ret < 0)
		return ret;

	ret = ReadData(transaction, line, 1, &readSize);
	if (ret < 0)
		return ret;
	if (readSize != 1)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	consumed++;

	if (line[0] == '\r') {
		ret = ReadData(transaction, line, 1, &readSize);
		if (ret < 0)
			return ret;
		if (readSize != 1)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		consumed++;
	}
	if (line[0] != '\n')
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;

	*contentLength -= consumed;
	return 0;
}

int npHttpReadHeaders(NpTransaction *transaction, int *statusCode, SceUInt64 *contentLength,
		      SceSize *infoLength, SceUInt8 *digest, int signature)
{
	char *headers = NULL;
	SceSize headersSize = 0;
	const char *value = NULL;
	SceSize valueLength = 0;

	if (signature != NP_SIGNATURE_NONE && digest == NULL)
		return SCE_NP_COMMUNITY_ERROR_INSUFFICIENT_ARGUMENT;

	int ret = sceHttpGetStatusCode(transaction->httpRequest, statusCode);
	if (ret < 0)
		return ret;
	if (*statusCode != NP_HTTP_OK) {
		if (signature == NP_SIGNATURE_COMMENT_3 || signature == NP_SIGNATURE_COMMENT_4)
			return SCE_NP_COMMUNITY_SERVER_ERROR_NO_SUCH_TITLE;
		if (transaction->type == NP_REQUEST_NO_CONTENT) {
			*contentLength = 0;
			return 0;
		}
		return SCE_NP_COMMUNITY_ERROR_HTTP_SERVER;
	}

	ret = sceHttpGetResponseContentLength(transaction->httpRequest, contentLength);
	if (ret < 0)
		return ret;
	ret = sceHttpGetAllResponseHeaders(transaction->httpRequest, &headers, &headersSize);
	if (ret < 0)
		return ret;

	if (sceHttpParseResponseHeader(headers, headersSize, "Sce-Np-Info-Length", &value,
				       &valueLength) >= 0 &&
	    infoLength != NULL)
		*infoLength = SceNpCommon_5B770B80(value, NULL, 10);

	if (signature == NP_SIGNATURE_HEADER &&
	    sceHttpParseResponseHeader(headers, headersSize, "Sce-Np-Signature", &value,
				       &valueLength) >= 0 &&
	    digest != NULL) {
		ret = ParseDigest(digest, value, valueLength);
		if (ret < 0)
			return ret;
	}

	if (signature == NP_SIGNATURE_COMMENT_4 || signature == NP_SIGNATURE_COMMENT_3 ||
	    signature == NP_SIGNATURE_COMMENT_5 || signature == NP_SIGNATURE_COMMENT_6 ||
	    signature == NP_SIGNATURE_COMMENT_7 || signature == NP_SIGNATURE_COMMENT_9 ||
	    signature == NP_SIGNATURE_COMMENT_8) {
		ret = npHttpReadSignature(transaction, digest, contentLength);
		if (ret < 0)
			return ret;
	}
	return 0;
}
