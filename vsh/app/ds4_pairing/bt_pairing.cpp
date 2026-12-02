/*
 * DualShock 4 Bluetooth pairing state machine: clears previously registered DualShock 4 entries,
 * runs an inquiry for "Wireless Controller" (device class 0x2508), connects and verifies VID/PID,
 * and monitors controller ports until the new DualShock 4 becomes active.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/string.h>
#include "bt_pairing.h"

/*
 * SceCtrl and SceBt user calls and structures (sys/internal/include/ctrl/ and bt/ use C11
 * _Static_assert which does not compile as C++03; sceBtUnregisterCallback takes no arguments
 * in Sony's internal header).
 */
struct SceCtrlPortInfo {
	SceUInt8 port[5];
	SceUInt8 reserved[11];
};

struct SceBtEvent {
	uint8_t id;
	uint8_t status;
	uint16_t reserved;
	uint32_t argument;
	uint64_t mac;
};

struct SceBtRegisteredInfo {
	uint64_t mac;
	uint32_t bt_class;
	uint32_t profiles;
	uint32_t flags;
	uint16_t vid;
	uint16_t pid;
	uint16_t version;
	uint8_t primary;
	uint8_t reservedIdentity[5];
	char name[128];
	uint8_t reserved[96];
};

extern "C" {
int sceCtrlGetControllerPortInfo(SceCtrlPortInfo *info);
int sceBtRegisterCallback(SceUID callback, uint64_t eventMask);
int sceBtUnregisterCallback(void);
int sceBtReadEvent(SceBtEvent *events, int maxCount);
int sceBtStartInquiry(void);
int sceBtStopInquiry(void);
int sceBtGetDeviceName(uint64_t deviceAddress, char *buffer);
int sceBtStartConnect(uint64_t deviceAddress);
int sceBtStartDisconnect(uint64_t deviceAddress);
int sceBtReplyPinCode(uint64_t deviceAddress, unsigned char *code, SceSize length);
int sceBtReplyUserConfirmation(uint64_t deviceAddress, int accepted);
int sceBtGetRegisteredInfo(uint64_t deviceAddress, void *buffer, int maxCount);
int sceBtDeleteRegisteredInfo(uint64_t deviceAddress);
}

enum {
	CTRL_TYPE_DS4 = 8,
	BT_MAX_REGISTERED = 32,
	BT_EVENT_BUF_COUNT = 2,
	BT_EVENT_MASK_PAIRING = 0x7E,
	BT_EVENT_INQUIRY_RESULT = 1,
	BT_EVENT_INQUIRY_STOPPED = 2,
	BT_EVENT_PIN_CODE_REQUEST = 3,
	BT_EVENT_USER_CONFIRMATION_REQUEST = 4,
	BT_EVENT_CONNECT_RESULT = 5,
	BT_EVENT_DISCONNECT_RESULT = 6,
	BT_CLASS_DS4 = 0x2508,
	BT_VID_SONY = 0x054C,
	BT_PID_DS4_V1 = 0x05C4,
	BT_PID_DS4_V2 = 0x09CC,
	BT_ERROR_EVENT_BUSY = (int)0x802F0C04,
	BT_ERROR_INQUIRY_UNAVAILABLE = (int)0x802F1503,
	BT_ERROR_REGISTERED_FULL = (int)0x802F3401
};

static SceUID g_btCallbackId;
static uint64_t g_targetMac;
static int g_initialDs4Count;
static uint32_t g_statusMessageHash = DS4_MSG_INITIAL;
static Ds4PairingResult g_result = { DS4_PAIRING_STATUS_PENDING, -1, "" };

static inline void setPairingResult(int status, int error, const char *detail)
{
	if (g_result.status == DS4_PAIRING_STATUS_PENDING) {
		g_result.status = status;
		g_result.error = error;
		if (detail != NULL) {
			sce_paf_strncpy(g_result.detail, detail, sizeof(g_result.detail) - 1);
			g_result.detail[sizeof(g_result.detail) - 1] = '\0';
		} else {
			g_result.detail[0] = '\0';
		}
	}
}

static inline void failPairing(int status, int error, const char *detail)
{
	setPairingResult(status, error, detail);
	g_statusMessageHash = DS4_MSG_ERROR;
	sceBtUnregisterCallback();
}

static inline int countConnectedDs4(void)
{
	SceCtrlPortInfo info;
	int ret = sceCtrlGetControllerPortInfo(&info);
	if (ret < 0) {
		failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
		return ret;
	}
	int count = 0;
	for (int i = 0; i < 5; i++) {
		if (info.port[i] == CTRL_TYPE_DS4)
			count++;
	}
	return count;
}

static inline bool isDs4InquiryDevice(const char *name, uint32_t btClass)
{
	return sce_paf_strcmp(name, "Wireless Controller") == 0 && btClass == BT_CLASS_DS4;
}

static inline bool isDs4VidPid(uint16_t vid, uint16_t pid)
{
	return vid == BT_VID_SONY && (pid == BT_PID_DS4_V1 || pid == BT_PID_DS4_V2);
}

static int deleteRegisteredDs4Devices(void)
{
	SceBtRegisteredInfo infos[BT_MAX_REGISTERED];
	int count = sceBtGetRegisteredInfo(0, infos, BT_MAX_REGISTERED);
	if (count < 0)
		return count;

	for (int i = 0; i < count; i++) {
		if (isDs4VidPid(infos[i].vid, infos[i].pid)) {
			sceBtDeleteRegisteredInfo(infos[i].mac);
		}
	}
	return 0;
}

static int btEventCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	(void)common;

	SceBtEvent events[BT_EVENT_BUF_COUNT];
	int count;

	do {
		count = sceBtReadEvent(events, BT_EVENT_BUF_COUNT);
		for (int i = 0; i < count; i++) {
			switch (events[i].id) {
			case BT_EVENT_INQUIRY_RESULT: {
				char name[121] = { 0 };
				int ret = sceBtGetDeviceName(events[i].mac, name);
				if (ret < 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
					return 1;
				}
				if (isDs4InquiryDevice(name, events[i].argument)) {
					ret = sceBtStopInquiry();
					if (ret < 0) {
						failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
						return 1;
					}
					g_targetMac = events[i].mac;
				}
				break;
			}
			case BT_EVENT_INQUIRY_STOPPED: {
				int ret = sceBtStartConnect(g_targetMac);
				if (ret < 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
					return 1;
				}
				g_statusMessageHash = DS4_MSG_CONNECTING;
				break;
			}
			case BT_EVENT_PIN_CODE_REQUEST: {
				int ret = sceBtReplyPinCode(g_targetMac, NULL, 0);
				if (ret < 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
					return 1;
				}
				failPairing(DS4_PAIRING_STATUS_ERROR, 0, "PinCode was sent");
				return 1;
			}
			case BT_EVENT_USER_CONFIRMATION_REQUEST: {
				int ret = sceBtReplyUserConfirmation(g_targetMac, 1);
				if (ret < 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
					return 1;
				}
				break;
			}
			case BT_EVENT_CONNECT_RESULT: {
				if (events[i].status != 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, events[i].status,
						    "Connection result: FAIL");
					return 1;
				}
				if (events[i].argument == 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, 0, NULL);
					return 1;
				}
				if ((events[i].argument & 0x80000000U) != 0) {
					if ((int)events[i].argument == BT_ERROR_REGISTERED_FULL)
						failPairing(DS4_PAIRING_STATUS_REGISTERED_FULL,
							    events[i].status,
							    "Connection result: FAIL");
					else
						failPairing(DS4_PAIRING_STATUS_ERROR,
							    events[i].status,
							    "Connection result: FAIL");
					return 1;
				}
				SceBtRegisteredInfo info;
				int ret = sceBtGetRegisteredInfo(g_targetMac, &info, 1);
				if (ret != 1) {
					failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
					return 1;
				}
				if (isDs4VidPid(info.vid, info.pid)) {
					g_statusMessageHash = DS4_MSG_WAITING_PORT;
					return 1;
				}
				ret = sceBtStartDisconnect(g_targetMac);
				if (ret < 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
					return 1;
				}
				return 0;
			}
			case BT_EVENT_DISCONNECT_RESULT: {
				int ret = sceBtDeleteRegisteredInfo(g_targetMac);
				if (ret < 0) {
					failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
					return 1;
				}
				failPairing(DS4_PAIRING_STATUS_ERROR, 0, "VID and PID mismatch");
				return 1;
			}
			default:
				break;
			}
		}
	} while (count >= BT_EVENT_BUF_COUNT || count == BT_ERROR_EVENT_BUSY);

	return 0;
}

int ds4PairingInit(void)
{
	SceBtRegisteredInfo infos[BT_MAX_REGISTERED];
	int ret = deleteRegisteredDs4Devices();
	if (ret < 0) {
		failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
		return ret;
	}

	ret = countConnectedDs4();
	if (ret < 0) {
		failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
		return ret;
	}
	g_initialDs4Count = ret;

	ret = sceBtGetRegisteredInfo(0, infos, BT_MAX_REGISTERED);
	if (ret < 0) {
		failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
		return ret;
	}
	if (ret == BT_MAX_REGISTERED) {
		failPairing(DS4_PAIRING_STATUS_REGISTERED_FULL, 0, NULL);
		return -1;
	}

	ret = sceKernelCreateCallback("SceDs4PairingBtEvent", 0, btEventCallback, NULL);
	if (ret < 0) {
		failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
		return ret;
	}
	g_btCallbackId = ret;

	ret = sceBtRegisterCallback(g_btCallbackId, BT_EVENT_MASK_PAIRING);
	if (ret < 0) {
		failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
		return ret;
	}
	return 0;
}

int ds4PairingStartInquiry(void)
{
	int ret = sceBtStartInquiry();
	if (ret < 0) {
		if (ret == BT_ERROR_INQUIRY_UNAVAILABLE)
			failPairing(DS4_PAIRING_STATUS_BT_UNAVAILABLE, ret, NULL);
		else
			failPairing(DS4_PAIRING_STATUS_ERROR, ret, NULL);
		return ret;
	}
	g_statusMessageHash = DS4_MSG_SEARCHING;
	return 0;
}

void ds4PairingPoll(void)
{
	sceKernelCheckCallback();
	if (g_statusMessageHash == DS4_MSG_WAITING_PORT) {
		int count = countConnectedDs4();
		if (count < 0) {
			failPairing(DS4_PAIRING_STATUS_ERROR, count, NULL);
		} else if (count > g_initialDs4Count) {
			setPairingResult(DS4_PAIRING_STATUS_SUCCESS, 0, NULL);
			g_statusMessageHash = DS4_MSG_SUCCESS;
			sceBtUnregisterCallback();
		}
	}
}

void ds4PairingFini(void)
{
}

uint32_t ds4PairingGetStatusHash(void)
{
	return g_statusMessageHash;
}

int ds4PairingGetResult(Ds4PairingResult *out)
{
	if (out != NULL)
		*out = g_result;
	return g_result.status;
}
