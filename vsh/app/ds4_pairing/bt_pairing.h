/*
 * DualShock 4 Bluetooth pairing state machine interface (internal to SceDs4Pairing).
 */
#ifndef DS4_PAIRING_BT_PAIRING_H
#define DS4_PAIRING_BT_PAIRING_H

#include <stdint.h>

enum Ds4PairingStatus {
	DS4_PAIRING_STATUS_PENDING = -1,
	DS4_PAIRING_STATUS_SUCCESS = 0,
	DS4_PAIRING_STATUS_ERROR = 0x104,
	DS4_PAIRING_STATUS_BT_UNAVAILABLE = 0x105,
	DS4_PAIRING_STATUS_REGISTERED_FULL = 0x106,
	DS4_PAIRING_STATUS_TIMEOUT = 0x107
};

enum Ds4PairingMessageHash {
	DS4_MSG_INITIAL = 0x4681512B,
	DS4_MSG_SEARCHING = 0x5E72CAB8,
	DS4_MSG_CONNECTING = 0x6B2C7B1E,
	DS4_MSG_WAITING_PORT = 0x632B6733,
	DS4_MSG_SUCCESS = 0x805BECA6,
	DS4_MSG_ERROR = 0x9CF77A1E
};

struct Ds4PairingResult {
	int status;
	int error;
	char detail[256];
};

int ds4PairingInit(void);
int ds4PairingStartInquiry(void);
void ds4PairingPoll(void);
void ds4PairingFini(void);
uint32_t ds4PairingGetStatusHash(void);
int ds4PairingGetResult(Ds4PairingResult *out);

#endif
