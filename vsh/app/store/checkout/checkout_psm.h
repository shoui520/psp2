/*
 * SceStoreCheckoutPlugin: PlayStation Mobile (PSM) content ID & package hash helpers
 * (0x81030C50..0x810312D3).
 */
#ifndef STORE_CHECKOUT_PSM_H
#define STORE_CHECKOUT_PSM_H

#include <std/string>

paf::string CheckoutPsmExtractTitleId(const char *contentId);
paf::string CheckoutPsmHashTitleId(const char *titleId);
paf::string CheckoutPsmGetTitlePrefix(const char *titleId);
int CheckoutPsmIsInTitleList(const char *contentId, const char *titleList);
bool CheckoutPsmIsNonBaseContent(const char *contentId);

#endif
