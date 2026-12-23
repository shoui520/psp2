#ifndef TEL_SETTINGS_IPC_EXT_H
#define TEL_SETTINGS_IPC_EXT_H

#include <scetypes.h>

int sceTelephonyInternalSetFlightMode(int enable);
int sceTelephonyInternalChangeSmsMessageStatus(SceUInt64 messageId, int status);
int sceTelephonyInternalGetComFirmRev(char *rev);

#endif /* TEL_SETTINGS_IPC_EXT_H */
