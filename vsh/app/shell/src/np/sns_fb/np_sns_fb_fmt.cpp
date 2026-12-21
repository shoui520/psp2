/*
 * np_sns_fb_fmt.cpp
 * JSON string escaping and Video Unlimited / attachment formatters for SceNpSnsFb
 * (3.650.011-CEX: 0x8133CD68..0x8133DAEB).
 */
#include "np_sns_fb_internal.h"
#include "../../../plugins.h"
#include <common/char_encoding.h>

static __attribute__((always_inline)) const char *jsonEscapeChar(int ch)
{
	switch (ch) {
	case '"':  return "\\\"";
	case '\\': return "\\\\";
	case '/':  return "\\/";
	case '\b': return "\\b";
	case '\f': return "\\f";
	case '\n': return "\\n";
	case '\r': return "\\r";
	case '\t': return "\\t";
	default:   return NULL;
	}
}

__attribute__((noinline)) int npSnsFbJsonEscape(const char *src, char *dst, int dstSize, int *outLen)
{
	int written = 0;

	while (*src != '\0') {
		const char *esc = jsonEscapeChar(*src);
		int len = 1;
		if (esc != NULL) {
			len = static_cast<int>(sceClibStrnlen(esc, 0x7FFFFFFFu));
		}
		if (dst != NULL) {
			if (dstSize - written < len + 1) {
				return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
			}
			if (esc != NULL) {
				sceClibMemcpy_safe(dst + written, esc, len);
			} else {
				dst[written] = *src;
			}
			dst[written + len] = '\0';
		}
		written += len;
		src++;
	}
	if (outLen != NULL) {
		*outLen = written;
	}
	return 0;
}

static const unsigned int kPurchaseMsgHashes[3][3] = {
	/* mediaType == 0 */ { 0x0F573462u, 0x9553B3F9u, 0x272A5FCDu },
	/* mediaType == 1 */ { 0x93A35CCDu, 0x9194BFEBu, 0x12194889u },
	/* mediaType == 2 */ { 0x39B84BCBu, 0xD84B37B5u, 0x0B682F67u },
};

int npSnsFbFormatPurchaseAttachment(paf::string *outJson, const char *title, int reserved,
				    int isHd, const char *imageUrl, int mediaType, int isRent)
{
	(void)reserved;
	if (title == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	if (mediaType < 0 || mediaType > 2) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int variant = (isHd != 0) ? 2 : ((isRent != 0) ? 1 : 0);
	paf::Plugin *plugin = paf::Plugin::Find("livearea_plugin");
	if (plugin == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	paf::IDParam id(kPurchaseMsgHashes[mediaType][variant]);
	paf::wstring fmt(plugin->GetString(id));
	paf::wstring wTitle;
	paf::string sTitle(title);
	paf::common::Utf8ToUtf16(sTitle, &wTitle, 0);
	paf::wstring formatted = shellFormatText(fmt.c_str(), wTitle.c_str());

	char *buf = static_cast<char *>(sce::Np::SnsFb::snsFbMalloc(0x800));
	if (buf == NULL) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(buf, 0, 0x800);
	int outLen = 0;
	paf::string utf8Msg;
	paf::common::Utf16ToUtf8(formatted, &utf8Msg);
	npSnsFbJsonEscape(utf8Msg.c_str(), buf, 0x800, &outLen);
	paf::string escapedMsg(buf);

	if (imageUrl != NULL) {
		npSnsFbJsonEscape(imageUrl, buf, 0x800, &outLen);
		paf::string escapedImg(buf);
		sceClibSnprintf(buf, 0x800,
				"{\"name\":\"%s\",\"media\":[{\"href\":\"%s\",\"src\":\"%s\",\"type\":\"image\"}]}",
				escapedMsg.c_str(), escapedImg.c_str(), escapedImg.c_str());
	} else {
		sceClibSnprintf(buf, 0x800, "{\"name\":\"%s\"}", escapedMsg.c_str());
	}
	*outJson = buf;
	sce::Np::SnsFb::snsFbFree(buf);
	return 0;
}

int npSnsFbFormatActionLinks(paf::string *outJson, int *outHasLinks, int enable)
{
	bool hasLinks = (enable == 1);
	*outHasLinks = hasLinks ? 1 : 0;
	if (!hasLinks) {
		return 0;
	}
	char *buf = static_cast<char *>(sce::Np::SnsFb::snsFbMalloc(0x100));
	if (buf == NULL) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(buf, 0, 0x100);
	int outLen = 0;
	npSnsFbJsonEscape("Video Unlimited", buf, 0x100, &outLen);
	paf::string escapedText(buf);
	npSnsFbJsonEscape("http://www.sonyentertainmentnetwork.com/video-unlimited",
			  buf, 0x100, &outLen);
	paf::string escapedHref(buf);
	sceClibMemset(buf, 0, 0x100);
	sceClibSnprintf(buf, 0xFF, "[{\"text\":\"%s\",\"href\":\"%s\"}]",
			escapedText.c_str(), escapedHref.c_str());
	*outJson = buf;
	sce::Np::SnsFb::snsFbFree(buf);
	return 0;
}

int npSnsFbFormatRatingAttachment(paf::string *outJson, const char *title,
				  const char *imageUrl, unsigned int rating)
{
	if (title == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	unsigned int hash = (rating == 1) ? 0xBDEE67BAu : 0x65771825u;
	paf::Plugin *plugin = paf::Plugin::Find("livearea_plugin");
	if (plugin == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	paf::IDParam id(hash);
	paf::wstring fmt(plugin->GetString(id));
	paf::wstring wTitle;
	paf::string sTitle(title);
	paf::common::Utf8ToUtf16(sTitle, &wTitle, 0);
	paf::wstring formatted;
	if (rating == 1) {
		formatted = shellFormatText(fmt.c_str(), wTitle.c_str());
	} else {
		paf::wstring wRating(L"");
		if (rating <= 5) {
			char numBuf[8];
			sce_paf_memset(numBuf, 0, sizeof(numBuf));
			sceClibSnprintf(numBuf, sizeof(numBuf), "%u", rating);
			paf::string sRating(numBuf);
			paf::common::Utf8ToUtf16(sRating, &wRating, 0);
		}
		formatted = shellFormatText(fmt.c_str(), wTitle.c_str(), wRating.c_str());
	}

	char *buf = static_cast<char *>(sce::Np::SnsFb::snsFbMalloc(0x800));
	if (buf == NULL) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sceClibMemset(buf, 0, 0x800);
	int outLen = 0;
	paf::string utf8Msg;
	paf::common::Utf16ToUtf8(formatted, &utf8Msg);
	npSnsFbJsonEscape(utf8Msg.c_str(), buf, 0x800, &outLen);
	paf::string escapedMsg(buf);

	if (imageUrl != NULL) {
		npSnsFbJsonEscape(imageUrl, buf, 0x800, &outLen);
		paf::string escapedImg(buf);
		sceClibSnprintf(buf, 0x800,
				"{\"name\":\"%s\",\"media\":[{\"href\":\"%s\",\"src\":\"%s\",\"type\":\"image\"}]}",
				escapedMsg.c_str(), escapedImg.c_str(), escapedImg.c_str());
	} else {
		sceClibSnprintf(buf, 0x800, "{\"name\":\"%s\"}", escapedMsg.c_str());
	}
	*outJson = buf;
	sce::Np::SnsFb::snsFbFree(buf);
	return 0;
}

int npSnsFbFormatRatingActionLinks(paf::string *outJson, int *outHasLinks, int enable)
{
	return npSnsFbFormatActionLinks(outJson, outHasLinks, enable);
}
