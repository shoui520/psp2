/*
 * SceTwitterDialogPlugin: HTTP binary downloader and Twitter REST API client.
 */
#include <stddef.h>
#include <stdint.h>
#include <float.h>
#include <scetypes.h>
#include <regmgr/regmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include "tw_lx_api.h"
#include <std/list>
#include <std/map>

#define LX_ERROR_NO_MEM			((SceInt32)0xA0000701)
#define LX_ERROR_SHORT_BODY		((SceInt32)0xA0000702)
#define LX_ERROR_ABORTED		((SceInt32)0xA0000704)
#define LX_ERROR_TOO_LARGE		((SceInt32)0xA000070B)
#define LX_ERROR_HTTP_BAD_STATUS	((SceInt32)0xA000070D)
#define LX_ERROR_TWITTER_ABORTED	((SceInt32)0xA0000304)
#define LX_ERROR_TWITTER_AUTH		((SceInt32)0xA0000305)
#define LX_ERROR_TWITTER_NOT_AUTH	((SceInt32)0xA0000306)

using namespace paf;

struct TwRegTokenEntry {
	int keyId;
	int regParamId;
};

static const TwRegTokenEntry s_twitterRegTokens[] = {
	{ 1, 0x005F6737 },
	{ 2, 0x0091F34F },
	{ 0, 0 },
};

LxString LxReadTwitterRegToken(int keyId)
{
	LxString out;

	for (int i = 0; s_twitterRegTokens[i].regParamId != 0; ++i) {
		if (s_twitterRegTokens[i].keyId == keyId) {
			char buf[64];

			sce_paf_memset(buf, 0, sizeof(buf));
			if (sceRegMgrSystemParamGetStr(s_twitterRegTokens[i].regParamId, buf,
						       sizeof(buf)) >= 0) {
				out.Assign(buf, sce_paf_strlen(buf));
			}
			break;
		}
	}
	return out;
}

LxTweetOptions::LxTweetOptions()
	: inReplyToStatusId((SceUInt64)-1), latitude((double)FLT_MAX), longitude((double)FLT_MAX),
	  mediaPath()
{
}

static const char *FindAsciiSubstr(const char *haystack, const char *needle)
{
	if (haystack == NULL || needle == NULL)
		return NULL;
	SceSize needleLen = sce_paf_strlen(needle);

	if (needleLen == 0)
		return haystack;
	for (const char *p = haystack; (p = sce_paf_strchr(p, needle[0])) != NULL; ++p) {
		if (sce_paf_strncmp(p, needle, needleLen) == 0)
			return p;
	}
	return NULL;
}

struct DownloadChunk {
	common::SharedPtr<Buffer> buffer;
	SceSize validBytes;
};

SceInt32 LxHttpDownloadChunked(LxHttpRequest &req, memory::HeapAllocator *allocator,
			       common::SharedPtr<Buffer> &outBuf,
			       SceUInt64 maxBytes)
{
	static const SceSize CHUNK_SIZE = 0x8000;
	list<DownloadChunk> chunks;
	SceUInt64 totalBytes = 0;

	for (;;) {
		if (totalBytes + CHUNK_SIZE > maxBytes)
			return LX_ERROR_TOO_LARGE;

		common::SharedPtr<Buffer> chunkBuf(
			HeapAllocBuffer::Allocate(CHUNK_SIZE, allocator));

		if (chunkBuf.get() == NULL)
			return LX_ERROR_NO_MEM;

		uint8_t *dst = (uint8_t *)chunkBuf->GetAddr();
		SceSize filled = 0;
		SceSize lastRead = 0;

		do {
			SceInt32 ret = req.Read(dst + filled, CHUNK_SIZE - filled, &lastRead);

			if (ret < 0)
				return ret;
			if (lastRead == 0)
				break;
			filled += lastRead;
		} while (filled < CHUNK_SIZE);

		DownloadChunk entry;

		entry.buffer = chunkBuf;
		entry.validBytes = filled;
		chunks.push_back(entry);
		totalBytes += filled;

		if (lastRead == 0)
			break;
	}

	common::SharedPtr<Buffer> combined(
		HeapAllocBuffer::Allocate((SceSize)totalBytes, allocator));

	if (combined.get() == NULL)
		return LX_ERROR_NO_MEM;

	uint8_t *writePtr = (uint8_t *)combined->GetAddr();

	for (list<DownloadChunk>::iterator it = chunks.begin(); it != chunks.end(); ++it) {
		if (it->validBytes > 0) {
			sce_paf_memcpy(writePtr, it->buffer->GetAddr(), it->validBytes);
			writePtr += it->validBytes;
		}
	}
	outBuf = combined;
	return 0;
}

SceInt32 LxHttpDownloadBody(LxHttpRequest &req, memory::HeapAllocator *allocator,
			    common::SharedPtr<Buffer> &outBuf,
			    SceUInt64 maxBytes)
{
	SceUInt64 contentLength = 0;
	SceInt32 ret = req.GetResponseContentLength(&contentLength);

	if (ret < 0)
		return LxHttpDownloadChunked(req, allocator, outBuf, maxBytes);
	if (contentLength > maxBytes)
		return LX_ERROR_TOO_LARGE;

	common::SharedPtr<Buffer> bodyBuf(
		HeapAllocBuffer::Allocate((SceSize)contentLength, allocator));

	if (bodyBuf.get() == NULL)
		return LX_ERROR_NO_MEM;

	uint8_t *dst = (uint8_t *)bodyBuf->GetAddr();
	SceUInt64 received = 0;

	while (received < contentLength) {
		SceSize chunk = 0;

		ret = req.Read(dst + received, (SceSize)(contentLength - received), &chunk);
		if (ret < 0)
			return ret;
		if (chunk == 0)
			break;
		received += chunk;
	}
	if (received != contentLength)
		return LX_ERROR_SHORT_BODY;

	outBuf = bodyBuf;
	return 0;
}

SceInt32 LxHttpDownloadUrl(const char *url, memory::HeapAllocator *allocator,
			   common::SharedPtr<Buffer> &outBuf,
			   LxAbortCondition *abortCond, SceUInt64 maxBytes)
{
	LxRefPtr<LxHttpTemplate> tmpl = LxHttpGetDefaultTemplate();
	LxHttpRequest req(tmpl);
	SceInt32 ret = req.Open(url, "GET", 0, abortCond);

	if (ret < 0)
		return ret;
	ret = req.Send(NULL, 0);
	if (ret < 0)
		return ret;

	SceInt32 statusCode = 0;

	ret = req.GetStatusCode(&statusCode);
	if (ret < 0)
		return ret;
	if (statusCode < 200 || statusCode >= 300)
		return LX_ERROR_HTTP_BAD_STATUS;

	ret = LxHttpDownloadBody(req, allocator, outBuf, maxBytes);
	return (ret < 0) ? ret : 0;
}

/* LxTwitterApiClient */
LxTwitterApiClient::LxTwitterApiClient(const LxOAuthConfig &config)
	: m_reserved(0), m_signer(), m_request(config.tmpl), m_abortCond(config.abortCond),
	  m_arrayCallback(NULL)
{
	LxString token = LxReadTwitterRegToken(1);
	LxString tokenSecret = LxReadTwitterRegToken(2);

	m_signer.Init(config.consumerKey.CStr(), config.consumerSecret.CStr(),
		      token.CStr(), tokenSecret.CStr());
}

SceInt32 LxTwitterApiClient::CallEndpoint(LxVariant &outJson, const char *endpoint,
					  map<LxString, LxString> &params,
					  const char *method, const char *baseUrl,
					  LxMultipartForm &multipart)
{
	outJson.SetType(LxVariant::TYPE_NULL);

	SceInt32 sendRet = 0;

	for (int retries = 1; retries >= 0; --retries) {
		if (m_abortCond != NULL && m_abortCond->IsReady() != 0)
			return LX_ERROR_TWITTER_ABORTED;

		LxString url((baseUrl != NULL) ? baseUrl : "https://api.twitter.com/1.1/");

		url.Append(endpoint, sce_paf_strlen(endpoint));
		url.Append(".json", 5);

		if (multipart.m_parts.size() != 0) {
			sendRet = m_signer.SendSignedMultipartRequest(m_request, url.CStr(),
								      multipart, m_abortCond);
		} else {
			sendRet = m_signer.SendSignedRequest(m_request, method, url.CStr(), params,
							     m_abortCond);
		}
		if (sendRet >= 0 || ((SceUInt32)sendRet & 0xF0000000U) == 0xA0000000U)
			break;
	}

	if (sendRet != (SceInt32)0x80431069 && sendRet < 0)
		return sendRet;

	SceInt32 statusCode = 0;
	SceInt32 ret = m_request.GetStatusCode(&statusCode);

	if (ret < 0)
		return ret;

	LxString contentType;

	ret = m_request.GetResponseContentType(contentType);
	if (ret < 0)
		return ret;

	SceInt32 parseRet = 0;

	if (sce_paf_strcmp(contentType.CStr(), "application/json") == 0) {
		parseRet = LxJsonParseHttp(outJson, m_request, m_arrayCallback);
	} else {
		SceUInt64 contentLen = (SceUInt64)-1;

		if (sce_paf_strcmp(contentType.CStr(), "text/html") == 0 &&
		    m_request.GetResponseContentLength(&contentLen) >= 0 && contentLen <= 0x800) {
			LxBuffer htmlBuf;

			htmlBuf.Resize((SceSize)contentLen);
			parseRet = m_request.ReadAll(htmlBuf.begin, htmlBuf.Capacity(), NULL);
			if (parseRet < 0)
				return parseRet;
			outJson.SetType(LxVariant::TYPE_MAP);
			LxString errStr((const char *)htmlBuf.begin, htmlBuf.Capacity());

			(*outJson.m_value.mapVal)[LxString("error")].SetString(errStr);
		} else {
			parseRet = m_request.DrainResponse();
			if (parseRet < 0)
				return parseRet;
		}
	}

	if (statusCode < 200 || statusCode >= 300) {
		if (outJson.m_type == LxVariant::TYPE_NULL)
			outJson.SetType(LxVariant::TYPE_MAP);
		if (outJson.m_type == LxVariant::TYPE_MAP && outJson.m_value.mapVal != NULL) {
			(*outJson.m_value.mapVal)[LxString("__http_status_code")].SetInt(
				statusCode);
		}

		const LxVariant &errVar = LxVariantGetMember(outJson, LxString("error"));
		const LxString &errStr = (errVar.m_type == LxVariant::TYPE_STRING &&
					  errVar.m_value.strVal != NULL)
						 ? *errVar.m_value.strVal
						 : g_lxEmptyStringObj;

		if (!errStr.Empty()) {
			if (sce_paf_strcmp(errStr.CStr(), "Could not authenticate with OAuth.") == 0)
				return LX_ERROR_TWITTER_AUTH;
			if (sce_paf_strcmp(errStr.CStr(), "Not authorized") == 0)
				return LX_ERROR_TWITTER_NOT_AUTH;
		} else {
			SceInt32 code = 0;
			LxString detail;

			if (ExtractErrorDetail(outJson, &code, detail)) {
				if (code == 89)
					return LX_ERROR_TWITTER_AUTH;
				if (code == 32)
					return LX_ERROR_TWITTER_NOT_AUTH;
			}
		}
		return ((SceInt32)0xA0000101);
	}

	return (parseRet >= 0) ? 0 : parseRet;
}

SceInt32 LxTwitterApiClient::GetConfiguration(LxVariant &outJson)
{
	map<LxString, LxString> params;
	LxMultipartForm emptyForm;

	return CallEndpoint(outJson, "help/configuration", params, "GET", NULL, emptyForm);
}

SceInt32 LxTwitterApiClient::VerifyCredentials(LxVariant &outJson)
{
	map<LxString, LxString> params;
	LxMultipartForm emptyForm;

	return CallEndpoint(outJson, "account/verify_credentials", params, "GET", NULL, emptyForm);
}

SceInt32 LxTwitterApiClient::PostTweet(LxVariant &outJson, const char *statusText,
				       const LxTweetOptions &options)
{
	map<LxString, LxString> params;
	LxMultipartForm multipart;
	bool hasLoc = (options.latitude != (double)FLT_MAX && options.longitude != (double)FLT_MAX);

	if (!options.mediaPath.Empty()) {
		multipart.AddTextField(LxString("status"), LxString(statusText));
		if (options.inReplyToStatusId != (SceUInt64)-1) {
			multipart.AddTextField(LxString("in_reply_to_status_id"),
					       LxUInt64ToString(options.inReplyToStatusId));
		}
		if (hasLoc) {
			multipart.AddTextField(LxString("lat"),
					       LxFloatToString((float)options.latitude));
			multipart.AddTextField(LxString("long"),
					       LxFloatToString((float)options.longitude));
		}
		const char *dot = sce_paf_strrchr(options.mediaPath.CStr(), '.');
		const char *mime = (dot != NULL) ? LxGetMimeTypeForExtension(dot + 1) : NULL;

		multipart.AddFileField(LxString("media[]"), options.mediaPath,
				       LxString(mime != NULL ? mime : ""));
		return CallEndpoint(outJson, "statuses/update_with_media", params, "POST", NULL,
				    multipart);
	}

	params[LxString("status")] = LxString(statusText);
	if (options.inReplyToStatusId != (SceUInt64)-1)
		params[LxString("in_reply_to_status_id")] =
			LxUInt64ToString(options.inReplyToStatusId);
	if (hasLoc) {
		params[LxString("lat")] = LxFloatToString((float)options.latitude);
		params[LxString("long")] = LxFloatToString((float)options.longitude);
	}
	return CallEndpoint(outJson, "statuses/update", params, "POST", NULL, multipart);
}

bool LxTwitterApiClient::ExtractErrorDetail(const LxVariant &json, SceInt32 *outCode,
					    LxString &outMessage)
{
	const LxVariant &errors = LxVariantGetMember(json, LxString("errors"));

	if (errors.m_type == LxVariant::TYPE_LIST && errors.m_value.listVal != NULL &&
	    errors.m_value.listVal->size() != 0) {
		const LxVariant &first = errors.m_value.listVal->front();
		const LxVariant &msg = LxVariantGetMember(first, LxString("message"));
		const LxVariant &code = LxVariantGetMember(first, LxString("code"));

		if (msg.m_type == LxVariant::TYPE_STRING && msg.m_value.strVal != NULL) {
			outMessage = *msg.m_value.strVal;
			if (outCode != NULL) {
				*outCode = (code.m_type == LxVariant::TYPE_INT64)
						   ? (SceInt32)code.m_value.intVal
						   : 0;
			}
			return true;
		}
	}
	const LxVariant &err = LxVariantGetMember(json, LxString("error"));

	if (err.m_type == LxVariant::TYPE_STRING && err.m_value.strVal != NULL) {
		outMessage = *err.m_value.strVal;
		if (outCode != NULL)
			*outCode = 0;
		return true;
	}
	return false;
}

void LxTwitterApiClient::ExtractHttpError(const LxVariant &json, SceInt32 *outHttpStatus,
					  LxString &outMessage)
{
	const LxVariant &status = LxVariantGetMember(json, LxString("__http_status_code"));

	if (outHttpStatus != NULL)
		*outHttpStatus = (status.m_type == LxVariant::TYPE_INT64)
					 ? (SceInt32)status.m_value.intVal
					 : 0;

	SceInt32 errCode = 0;
	LxString detail;

	if (ExtractErrorDetail(json, &errCode, detail))
		outMessage = detail;

	const char *str = outMessage.CStr();

	if (str != NULL &&
	    (FindAsciiSubstr(str, "<html>") != NULL || FindAsciiSubstr(str, "<HTML>") != NULL)) {
		outMessage.Assign(NULL, 0);
	}
}
