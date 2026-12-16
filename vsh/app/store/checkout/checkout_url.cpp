/*
 * SceStoreCheckoutPlugin: HTTP URI escaping helpers
 * (0x8101524A..0x8101591D).
 */
#include "checkout_url.h"
#include <std/string.h>
#include <stdint.h>
#include <libhttp.h>
#include <libbase64.h>

extern "C" const char *sce_paf_strpbrk(const char *s, const char *accept);

paf::string CheckoutEscapeUriComponent(const paf::string &input)
{
	unsigned int require;
	if (sceHttpUriEscape(NULL, &require, 0x20000U, input.c_str()) != 0)
		return paf::string("");

	char *buf = new char[require]();
	sceHttpUriEscape(buf, &require, 0x20000U, input.c_str());
	paf::string out(buf, require - 1);
	delete[] buf;
	return out;
}

paf::string CheckoutEscapeUriPath(const paf::string &path, const paf::string &delims, const paf::string &skipDelims)
{
	paf::string result;
	paf::string segment;

	for (int pos = 0; pos <= static_cast<int>(path.size()); ) {
		const char *hit = sce_paf_strpbrk(path.c_str() + pos, delims.c_str());
		int nextPos = (hit != NULL) ? static_cast<int>(hit - path.c_str()) : -1;
		if (nextPos == -1)
			nextPos = static_cast<int>(path.size());

		segment = path.substr(pos, nextPos - pos);
		if (!segment.empty()) {
			if (nextPos != static_cast<int>(path.size()) &&
			    skipDelims.find(path.c_str()[nextPos]) != paf::string::npos) {
				result.append(segment);
			} else {
				result.append(CheckoutEscapeUriComponent(segment));
			}
		}
		result.append(1, path.c_str()[nextPos]);
		pos = nextPos + 1;
	}

	return result;
}

paf::string CheckoutEscapeUrl(const paf::string &url)
{
	if (url.empty())
		return paf::string("");

	paf::string result;
	unsigned int require = 0;
	if (sceHttpUriParse(NULL, url.c_str(), NULL, &require, 0x20000U) < 0)
		return paf::string("");

	void *pool = sce_paf_malloc(require);
	if (pool == NULL)
		return paf::string("");

	SceHttpUriElement elem;
	if (sceHttpUriParse(&elem, url.c_str(), pool, &require, 0x20000U) < 0) {
		sce_paf_free(pool);
		return paf::string("");
	}

	result = elem.scheme;
	result.append("://");
	result.append(elem.hostname);
	result.append(CheckoutEscapeUriPath(paf::string(elem.path), paf::string("/&=?"), paf::string("=")));
	sce_paf_free(pool);
	return result;
}

paf::string CheckoutBase64Decode(const paf::string &encoded)
{
	size_t decodedLen = SCE_BASE64_DEC_BUF_SIZE(encoded.size());
	paf::string result;
	result.resize(decodedLen, '\0');
	sceBase64Decoder(const_cast<char *>(result.c_str()), encoded.c_str(), encoded.size());
	return result;
}
