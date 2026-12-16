/*
 * SceStoreCheckoutPlugin: PlayStation Mobile (PSM) content ID & package hash helpers
 * (0x81030C50..0x810312D3).
 */
#include "checkout_psm.h"
#include <std/stdio.h>
#include <std/string.h>
#include <stdint.h>

extern "C" int sceHmacSha1Digest(const void *key, uint32_t keyLen, const void *data, uint32_t dataLen, void *digest);

paf::string CheckoutPsmExtractTitleId(const char *contentId)
{
	paf::string str(contentId);
	size_t firstDash = str.find('-');
	if (firstDash == paf::string::npos)
		return paf::string("");

	size_t start = firstDash + 1;
	size_t secondDash = str.find('-', start);
	if (secondDash == paf::string::npos)
		return paf::string("");

	if (secondDash - start != 12)
		return paf::string("");

	return str.substr(start, secondDash - start);
}

paf::string CheckoutPsmHashTitleId(const char *titleId)
{
	uint8_t key[64] = {
		0x5A, 0xE4, 0xE1, 0x6B, 0x21, 0x42, 0x90, 0xE1, 0x43, 0x66, 0xE5, 0xB6, 0x53, 0xC4, 0xE3, 0xC3,
		0xE6, 0x9E, 0x49, 0x56, 0x51, 0x0E, 0xAD, 0xD6, 0x6A, 0xCB, 0x37, 0xA0, 0x77, 0xE0, 0x68, 0x6E,
		0x08, 0x6F, 0x8B, 0xAB, 0x50, 0x30, 0xE3, 0xD8, 0x24, 0x07, 0xF0, 0x1B, 0x67, 0x6C, 0xB8, 0x03,
		0x7D, 0xF2, 0x0D, 0x14, 0x20, 0xC0, 0x8A, 0x91, 0xA2, 0x14, 0x1A, 0x3F, 0xE5, 0xDC, 0x06, 0x3C,
	};

	uint8_t digest[20];
	char formatted[24];
	if (titleId != NULL && sce_paf_strlen(titleId) == 12 &&
	    sceHmacSha1Digest(key, sizeof(key), titleId, 12, digest) == 0 &&
	    sce_paf_snprintf(formatted, 22, "%s_%02X%02X%02X%02X", titleId,
			     digest[0], digest[1], digest[2], digest[3]) == 21) {
		return paf::string(formatted);
	}
	return paf::string("");
}

paf::string CheckoutPsmGetTitlePrefix(const char *titleId)
{
	paf::string str(titleId);
	return str.substr(0, 4);
}

int CheckoutPsmIsInTitleList(const char *contentId, const char *titleList)
{
	paf::string titleId = CheckoutPsmExtractTitleId(contentId);
	if (titleId.empty())
		return 0;

	paf::string remaining(titleList);
	while (!remaining.empty()) {
		size_t comma = remaining.find(',');
		paf::string token = remaining.substr(0, comma);
		if (!token.empty() && sce_paf_strncmp(titleId.c_str(), token.c_str(), token.size()) == 0)
			return 1;
		if (comma == paf::string::npos)
			break;
		remaining = remaining.substr(comma + 1, paf::string::npos);
	}
	return 0;
}

bool CheckoutPsmIsNonBaseContent(const char *contentId)
{
	paf::string str(contentId);
	size_t firstDash = str.find('-');
	if (firstDash == paf::string::npos)
		return false;

	size_t secondDash = str.find('-', firstDash + 1);
	if (secondDash == paf::string::npos)
		return false;

	size_t start = secondDash + 1;
	size_t thirdDash = str.find('-', start);
	if (thirdDash == paf::string::npos)
		str = str.substr(start, paf::string::npos);
	else
		str = str.substr(start, thirdDash - start);

	return !(str == "0000000000000000");
}
