/*
 * SceStoreCheckoutPlugin: HTTP URI escaping helpers
 * (0x8101524A..0x8101591D).
 */
#ifndef STORE_CHECKOUT_URL_H
#define STORE_CHECKOUT_URL_H

#include <std/string>

paf::string CheckoutEscapeUriComponent(const paf::string &input);
paf::string CheckoutEscapeUriPath(const paf::string &path, const paf::string &delims, const paf::string &skipDelims);
paf::string CheckoutEscapeUrl(const paf::string &url);
paf::string CheckoutBase64Decode(const paf::string &encoded);

#endif
