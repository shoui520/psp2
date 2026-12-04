/*
 * SceTwitterDialogPlugin: HTTP binary downloader and Twitter REST API client.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/list>
#include <std/map>
#include "tw_lx_api.h"

#define LX_ERROR_NO_MEM			((SceInt32)0xA0000701)
#define LX_ERROR_SHORT_BODY		((SceInt32)0xA0000702)
#define LX_ERROR_ABORTED		((SceInt32)0xA0000704)
#define LX_ERROR_TOO_LARGE		((SceInt32)0xA000070B)
#define LX_ERROR_HTTP_BAD_STATUS	((SceInt32)0xA000070D)
#define LX_ERROR_TWITTER_AUTH		((SceInt32)0xA0000305)

extern "C" {
void _ZN3paf15HeapAllocBuffer8AllocateEjPNS_6memory13HeapAllocatorE(
	paf::common::SharedPtr<LxPafBuffer> *outBuf, SceSize size,
	paf::memory::HeapAllocator *allocator);
SceInt32 sceHttpGetResponseContentLength(SceInt32 reqId, SceUInt64 *contentLength);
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
	paf::common::SharedPtr<LxPafBuffer> buffer;
	SceSize validBytes;
};

SceInt32 LxHttpDownloadChunked(LxHttpRequest &req, paf::memory::HeapAllocator *allocator,
			       paf::common::SharedPtr<LxPafBuffer> &outBuf,
			       SceUInt64 maxBytes)
{
	static const SceSize CHUNK_SIZE = 0x8000;
	paf::list<DownloadChunk> chunks;
	SceUInt64 totalBytes = 0;

	for (;;) {
		if (totalBytes + CHUNK_SIZE > maxBytes)
			return LX_ERROR_TOO_LARGE;

		paf::common::SharedPtr<LxPafBuffer> chunkBuf;

		_ZN3paf15HeapAllocBuffer8AllocateEjPNS_6memory13HeapAllocatorE(&chunkBuf, CHUNK_SIZE, allocator);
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

	paf::common::SharedPtr<LxPafBuffer> combined;

	_ZN3paf15HeapAllocBuffer8AllocateEjPNS_6memory13HeapAllocatorE(&combined, (SceSize)totalBytes, allocator);
	if (combined.get() == NULL)
		return LX_ERROR_NO_MEM;

	uint8_t *writePtr = (uint8_t *)combined->GetAddr();

	for (paf::list<DownloadChunk>::iterator it = chunks.begin(); it != chunks.end(); ++it) {
		if (it->validBytes > 0) {
			sce_paf_memcpy(writePtr, it->buffer->GetAddr(), it->validBytes);
			writePtr += it->validBytes;
		}
	}
	outBuf = combined;
	return 0;
}

SceInt32 LxHttpDownloadBody(LxHttpRequest &req, paf::memory::HeapAllocator *allocator,
			    paf::common::SharedPtr<LxPafBuffer> &outBuf,
			    SceUInt64 maxBytes)
{
	SceUInt64 contentLength = 0;
	SceInt32 ret = sceHttpGetResponseContentLength(req.m_reqId, &contentLength);

	if (ret < 0)
		return LxHttpDownloadChunked(req, allocator, outBuf, maxBytes);
	if (contentLength > maxBytes)
		return LX_ERROR_TOO_LARGE;

	paf::common::SharedPtr<LxPafBuffer> bodyBuf;

	_ZN3paf15HeapAllocBuffer8AllocateEjPNS_6memory13HeapAllocatorE(&bodyBuf, (SceSize)contentLength, allocator);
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

SceInt32 LxHttpDownloadUrl(const char *url, paf::memory::HeapAllocator *allocator,
			   paf::common::SharedPtr<LxPafBuffer> &outBuf,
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
	: m_signer(), m_request(config.tmpl), m_abortCond(config.abortCond)
{
	LxString token;
	LxString tokenSecret;
	LxRegistry reg;

	reg.Init();
	reg.Term();
	m_signer.Init(config.consumerKey.CStr(), config.consumerSecret.CStr(),
		      token.CStr(), tokenSecret.CStr());
}

SceInt32 LxTwitterApiClient::CallEndpoint(LxVariant &outJson, const char *endpoint,
					  paf::map<LxString, LxString> &params,
					  const char *method,
					  LxJsonArrayCallback *arrayCb,
					  LxMultipartForm &multipart)
{
	(void)arrayCb;
	outJson.SetType(LxVariant::TYPE_NULL);

	SceInt32 ret = -1;

	for (int attempt = 1; attempt >= 0; --attempt) {
		if (m_abortCond != NULL && m_abortCond->IsAborted())
			return (SceInt32)0xA0000304;

		LxString baseUrl("https://api.twitter.com/1.1/");
		LxString url = baseUrl + endpoint + ".json";

		if (multipart.m_parts.size() != 0) {
			SceUInt64 contentLen = 0;

			ret = multipart.ComputeContentLength(&contentLen);
			if (ret >= 0) {
				paf::map<LxString, LxString> oauthOnly;
				LxString authHeader =
					m_signer.BuildAuthHeader(method, url.CStr(), oauthOnly);

				ret = m_request.Open(url.CStr(), method, contentLen, m_abortCond);
				if (ret >= 0)
					ret = m_request.AddHeader("Authorization",
								  authHeader.CStr());
				if (ret >= 0)
					ret = multipart.SetContentTypeHeader(m_request);
				if (ret >= 0)
					ret = multipart.SendAll(m_request);
			}
		} else {
			ret = m_signer.SendSignedRequest(m_request, method, url.CStr(), params,
							 m_abortCond);
		}
		if (ret >= 0 || ((SceUInt32)ret & 0xF0000000U) == 0xA0000000U)
			break;
	}

	SceInt32 statusCode = 0;

	if (ret < 0 && ret != (SceInt32)0x80431069)
		return ret;
	ret = m_request.GetStatusCode(&statusCode);
	if (ret < 0)
		return ret;

	LxString contentType;

	ret = m_request.GetResponseContentType(contentType);
	if (ret < 0)
		return ret;

	SceInt32 bodyRet = 0;

	if (contentType.CStr()[0] == 'a' &&
	    sce_paf_strcmp(contentType.CStr(), "application/json") == 0) {
		LxString body;

		bodyRet = m_signer.ReadResponseBody(m_request, body);
		if (bodyRet >= 0 && !body.Empty())
			LxJsonParseString(body.CStr(), body.Length(), outJson);
	} else {
		SceUInt64 contentLen = (SceUInt64)-1;

		if (contentType.CStr()[0] == 't' &&
		    sce_paf_strcmp(contentType.CStr(), "text/html") == 0 &&
		    sceHttpGetResponseContentLength(m_request.m_reqId, &contentLen) >= 0 &&
		    contentLen <= 0x800ULL) {
			LxString htmlBody;

			bodyRet = m_signer.ReadResponseBody(m_request, htmlBody);
			if (bodyRet < 0)
				return bodyRet;
			outJson.SetType(LxVariant::TYPE_MAP);
			LxVariant &errMember = LxVariantEnsureMember(outJson, LxString("error"));

			errMember.SetString(htmlBody);
		} else {
			LxString discarded;

			bodyRet = m_signer.ReadResponseBody(m_request, discarded);
			if (bodyRet < 0)
				return bodyRet;
		}
	}

	if (statusCode < 200 || statusCode >= 300) {
		if (outJson.m_type == LxVariant::TYPE_NULL)
			outJson.SetType(LxVariant::TYPE_MAP);
		if (outJson.m_type == LxVariant::TYPE_MAP) {
			LxVariant &statusMember =
				LxVariantEnsureMember(outJson, LxString("__http_status_code"));

			statusMember.SetType(LxVariant::TYPE_INT64);
			statusMember.m_value.intVal = statusCode;
		}

		const LxVariant &errMember = LxVariantGetMember(outJson, LxString("error"));

		if (errMember.m_type == LxVariant::TYPE_STRING &&
		    errMember.m_value.strVal != NULL && !errMember.m_value.strVal->Empty()) {
			const char *errStr = errMember.m_value.strVal->CStr();

			if (errStr[0] == 'C' &&
			    sce_paf_strcmp(errStr, "Could not authenticate with OAuth.") == 0)
				return LX_ERROR_TWITTER_AUTH;
			if (errStr[0] == 'N' && sce_paf_strcmp(errStr, "Not authorized") == 0)
				return (SceInt32)0xA0000306;
		} else {
			SceInt32 twCode = 0;
			LxString twMsg;

			if (ExtractErrorDetail(outJson, &twCode, twMsg)) {
				if (twCode == 89)
					return LX_ERROR_TWITTER_AUTH;
				if (twCode == 32)
					return (SceInt32)0xA0000306;
			}
		}
		return (SceInt32)0xA0000301;
	}
	return (bodyRet < 0) ? bodyRet : 0;
}

SceInt32 LxTwitterApiClient::GetConfiguration(LxVariant &outJson)
{
	paf::map<LxString, LxString> params;
	LxMultipartForm emptyForm;

	return CallEndpoint(outJson, "help/configuration", params, "GET", NULL, emptyForm);
}

SceInt32 LxTwitterApiClient::VerifyCredentials(LxVariant &outJson)
{
	paf::map<LxString, LxString> params;
	LxMultipartForm emptyForm;

	return CallEndpoint(outJson, "account/verify_credentials", params, "GET", NULL, emptyForm);
}

SceInt32 LxTwitterApiClient::PostTweet(LxVariant &outJson, const char *statusText,
				       const LxTweetOptions &options)
{
	if (!options.mediaPath.Empty()) {
		LxMultipartForm multipart;

		if (options.inReplyToStatusId != 0) {
			LxString replyKey("in_reply_to_status_id");
			LxString replyVal = LxUInt64ToString(options.inReplyToStatusId);

			multipart.AddTextField(replyKey, replyVal);
		}
		if (options.hasLocation) {
			LxString latKey("lat");
			LxString latVal = LxFormatString("%f", options.latitude);

			multipart.AddTextField(latKey, latVal);
			LxString lonKey("long");
			LxString lonVal = LxFormatString("%f", options.longitude);

			multipart.AddTextField(lonKey, lonVal);
		}
		if (statusText != NULL && statusText[0] != '\0') {
			LxString statusKey("status");
			LxString statusVal(statusText);

			multipart.AddTextField(statusKey, statusVal);
		}
		LxString mediaKey("media[]");
		const char *dot = sce_paf_strrchr(options.mediaPath.CStr(), '.');
		const char *mime = (dot != NULL) ? LxGetMimeTypeForExtension(dot + 1) : NULL;
		LxString mimeStr(mime != NULL ? mime : "");

		multipart.AddFileField(mediaKey, options.mediaPath, mimeStr);

		paf::map<LxString, LxString> emptyParams;

		return CallEndpoint(outJson, "statuses/update_with_media", emptyParams, "POST",
				    NULL, multipart);
	}

	paf::map<LxString, LxString> params;

	params[LxString("status")] = LxString(statusText != NULL ? statusText : "");
	if (options.inReplyToStatusId != 0) {
		LxString replyKey("in_reply_to_status_id");
		LxString replyVal = LxUInt64ToString(options.inReplyToStatusId);

		params[replyKey] = replyVal;
	}
	if (options.hasLocation) {
		LxString latKey("lat");
		LxString latVal = LxFormatString("%f", options.latitude);

		params[latKey] = latVal;
		LxString lonKey("long");
		LxString lonVal = LxFormatString("%f", options.longitude);

		params[lonKey] = lonVal;
	}

	LxMultipartForm emptyForm;

	return CallEndpoint(outJson, "statuses/update", params, "POST", NULL, emptyForm);
}

bool LxTwitterApiClient::ExtractErrorDetail(const LxVariant &json, SceInt32 *outCode,
					    LxString &outMessage)
{
	const LxVariant &errors = LxVariantGetMember(json, LxString("errors"));

	if (errors.m_type == LxVariant::TYPE_LIST && errors.m_value.listVal != NULL &&
	    errors.m_value.listVal->size() != 0) {
		const LxVariant &first = errors.m_value.listVal->front();

		if (first.m_type == LxVariant::TYPE_MAP) {
			const LxVariant &codeVar = LxVariantGetMember(first, LxString("code"));
			const LxVariant &msgVar = LxVariantGetMember(first, LxString("message"));

			if (outCode != NULL) {
				*outCode = (codeVar.m_type == LxVariant::TYPE_INT64)
						   ? (SceInt32)codeVar.m_value.intVal
						   : 0;
			}
			if (msgVar.m_type == LxVariant::TYPE_STRING &&
			    msgVar.m_value.strVal != NULL) {
				outMessage = *msgVar.m_value.strVal;
				return true;
			}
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
