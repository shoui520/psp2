/*
 * SceStoreCheckoutPlugin: 3G/telephony download-limit query helpers
 * (0x81015958..0x81015A03).
 */
#ifndef STORE_CHECKOUT_TELEPHONY_H
#define STORE_CHECKOUT_TELEPHONY_H

#include <stdint.h>

int CheckoutTelephonyInit();
int CheckoutTelephonyTerm();
int64_t CheckoutTelephonyGetDownloadLimit();
bool CheckoutTelephonyIsLimited();

#endif
