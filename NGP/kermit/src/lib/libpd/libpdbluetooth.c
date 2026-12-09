/*
 * NGP/kermit/src/lib/libpd/libpdbluetooth.c
 *
 * Bluetooth factory diagnostic controller (power/config, event thread,
 * registry wipe, inquiry, pairing, wake-on, DUT mode) over SceBt.
 */

#include "libpd.h"

#define PD_BT_ERR_PARAM          ((int)0x80EE9B01)
#define PD_BT_ERR_STATE          ((int)0x80EE9B03)
#define PD_BT_ERR_THREAD_CREATE  ((int)0x80EE9B04)
#define PD_BT_ERR_THREAD_START   ((int)0x80EE9B05)
#define PD_BT_ERR_THREAD_DEL     ((int)0x80EE9B06)
#define PD_BT_ERR_THREAD_WAIT    ((int)0x80EE9B07)
#define PD_BT_ERR_REG_GET        ((int)0x80EE9B0B)
#define PD_BT_ERR_REG_DEL        ((int)0x80EE9B0C)
#define PD_BT_ERR_INQ_START      ((int)0x80EE9B11)
#define PD_BT_ERR_INQ_STOP       ((int)0x80EE9B12)
#define PD_BT_ERR_INQ_OVERFLOW   ((int)0x80EE9B13)
#define PD_BT_ERR_ALREADY_INIT   ((int)0x80EE9B1A)
#define PD_BT_ERR_STATUS_TEST    ((int)0x80EE9B1B)
#define PD_BT_ERR_CFG_TIMEOUT1   ((int)0x80EE9B1C)
#define PD_BT_ERR_CFG_TIMEOUT2   ((int)0x80EE9B1D)
#define PD_BT_ERR_PAIR_TIMEOUT   ((int)0x80EE9B23)
#define PD_BT_ERR_UNPAIR_TIMEOUT ((int)0x80EE9B24)

#define PD_BT_MAX_INQ_DEVS       99

typedef struct PdBtInquiryDev {
	SceUInt64 bdAddr;
	SceUInt32 devClass;
	SceUInt8  rssi;
	char      name[121];
	SceUInt8  pad[2];
} PdBtInquiryDev;

typedef struct PdBtEvent {
	SceUInt8  type;
	SceUInt8  status;
	SceUInt16 reserved;
	SceUInt32 devClass;
	SceUInt64 bdAddr;
	SceUInt8  extra[32];
} PdBtEvent;

static SceUID            s_btThreadId = 0;
static SceUID            s_btCbId = -1;
static SceUID            s_btDelEvfId = -1;
static SceUID            s_btDelSemaId = -1;
static PdBtErrorCallback s_btErrCb = SCE_NULL;
static int               s_btState = 0;
static int               s_btSubState = 0;
static int               s_btLastErr = 0;
static int               s_btRunning = 0;
static SceUInt64         s_btTargetAddr = 0;
static SceUInt64         s_btLastTestAddr = 0;
static int               s_btConnectedCnt = 0;
static int               s_btInqCount = 0;
static PdBtInquiryDev    s_btInqList[PD_BT_MAX_INQ_DEVS];
static SceUInt8          s_btRegBuf[0x2000];

static int bt_delete_all_registry(void)
{
	SceUInt timeout = 10000000u;
	int ret, i;

	PD_LOG_DBG("libpdbluetooth.c", 972, "libBtDeleteAllRegistry\n");
	sceKernelWaitSema(s_btDelSemaId, 1, SCE_NULL);

	if (s_btTargetAddr != 0u) {
		SceUInt32 lo = (SceUInt32)(s_btTargetAddr & 0xFFFFFFFFu);
		SceUInt32 hi = (SceUInt32)(s_btTargetAddr >> 32);
		if (sceBtStartDisconnect(lo, hi) >= 0) {
			ret = sceKernelWaitEventFlagCB(s_btDelEvfId, 1u, 5u, SCE_NULL, &timeout);
			if (ret < 0) {
				PD_LOG_ERR("libpdbluetooth.c", 984, "sceKernelWaitEventFlagCB(), ret=0x%08x\n", ret);
				sceKernelSignalSema(s_btDelSemaId, 1);
				return ret;
			}
		}
	}

	memset(s_btRegBuf, 0, sizeof(s_btRegBuf));
	do {
		ret = sceBtGetRegisteredInfo(0, 0, s_btRegBuf, 32);
		if (ret != (int)0x802F0001)
			break;
		sceKernelDelayThreadCB(500000);
	} while (1);

	if (ret < 0) {
		s_btLastErr = ret;
		sceKernelSignalSema(s_btDelSemaId, 1);
		return PD_BT_ERR_REG_GET;
	}

	for (i = 0; i < 32 && i < ret; ++i) {
		SceUInt64 addr = 0;
		memcpy(&addr, &s_btRegBuf[i * 256], sizeof(addr));
		if (addr != 0u) {
			int delRet = sceBtDeleteRegisteredInfo((SceUInt32)(addr & 0xFFFFFFFFu), (SceUInt32)(addr >> 32));
			if (delRet < 0) {
				s_btLastErr = delRet;
				PD_LOG_DBG("libpdbluetooth.c", 1011, "sceBtDeleteRegisteredInfo 0x%8x\n", delRet);
				sceKernelSignalSema(s_btDelSemaId, 1);
				return PD_BT_ERR_REG_DEL;
			}
		}
	}

	sceKernelSignalSema(s_btDelSemaId, 1);
	return SCE_OK;
}

static int bt_process_events(void)
{
	PdBtEvent ev;
	char nameBuf[124];

	while (sceBtReadEvent(&ev, 1) > 0) {
		SceUInt32 lo = (SceUInt32)(ev.bdAddr & 0xFFFFFFFFu);
		SceUInt32 hi = (SceUInt32)(ev.bdAddr >> 32);
		switch (ev.type) {
		case 1: /* Inquiry result */
			memset(nameBuf, 0, sizeof(nameBuf));
			if (sceBtGetDeviceName(lo, hi, nameBuf) >= 0) {
				int idx;
				if (nameBuf[0] == '\0')
					strcpy(nameBuf, "<NO NAME>");
				if (s_btState != 8 && s_btTargetAddr == ev.bdAddr && s_btSubState != 1)
					s_btSubState = 3;
				for (idx = 0; idx < s_btInqCount; ++idx) {
					if (s_btInqList[idx].bdAddr == ev.bdAddr)
						break;
				}
				if (idx == s_btInqCount) {
					if (s_btInqCount >= PD_BT_MAX_INQ_DEVS) {
						s_btLastErr = PD_BT_ERR_INQ_OVERFLOW;
						s_btState = 1;
						s_btSubState = 1;
						PD_LOG_ERR("libpdbluetooth.c", 1376, "inquiry buffer overflow\n");
						break;
					}
					s_btInqList[s_btInqCount++].bdAddr = ev.bdAddr;
				}
				s_btInqList[idx].devClass = ev.devClass;
				s_btInqList[idx].rssi     = ev.status;
				memcpy(s_btInqList[idx].name, nameBuf, 121u);
			}
			break;
		case 2: /* Inquiry complete */
			sceKernelSetEventFlag(s_btDelEvfId, 2u);
			break;
		case 3: /* PIN request */
			if (s_btState != 8) {
				if (s_btState == 3 && s_btSubState != 1)
					s_btSubState = 6;
				sceBtReplyPinCode(lo, hi, "0000", 4u);
			}
			break;
		case 4: /* User confirmation */
			if (s_btState != 8)
				sceBtReplyUserConfirmation(lo, hi, 1);
			break;
		case 5: /* Connected / pairing result */
			if (s_btState != 8 && (ev.status == 0u || ev.status == 5u)) {
				s_btLastTestAddr = ev.bdAddr;
				++s_btConnectedCnt;
				s_btState = 1;
				s_btSubState = 8;
			}
			break;
		case 6: /* Disconnected */
			sceKernelSetEventFlag(s_btDelEvfId, 1u);
			if (s_btState == 6) {
				s_btState = 1;
				s_btSubState = 0;
			}
			break;
		default:
			break;
		}
	}
	return SCE_OK;
}

static int bt_event_callback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId; (void)notifyCount; (void)notifyArg; (void)common;
	bt_process_events();
	return 0;
}

static int bt_check_thread(SceSize args, void *argp)
{
	(void)args; (void)argp;
	s_btCbId = sceKernelCreateCallback("pdLibBtCb", 0, bt_event_callback, SCE_NULL);
	if (s_btCbId >= 0)
		sceBtRegisterCallback(s_btCbId, 0, 0xFFFF, 0xFFFF);

	while (s_btRunning) {
		bt_process_events();
		sceKernelDelayThreadCB(10000);
	}

	if (s_btCbId >= 0) {
		sceBtUnregisterCallback(s_btCbId);
		sceKernelDeleteCallback(s_btCbId);
		s_btCbId = -1;
	}
	sceKernelExitThread(0);
	return 0;
}

int pdLibBluetoothOnOff(int on, int mode)
{
	int ret, cnt;

	if ((SceUInt32)on > 1u || (SceUInt32)(mode - 2) > 1u) {
		s_btLastErr = PD_BT_ERR_PARAM;
		s_btState = 1;
		s_btSubState = 1;
		PD_LOG_ERR("libpdbluetooth.c", 114, "sceBtSetConfiguration 0x%08x\n", 0);
		return s_btLastErr;
	}

	ret = sceBtSetConfiguration(on);
	if (ret < 0) {
		s_btLastErr = ret;
		s_btState = 1;
		s_btSubState = 1;
		PD_LOG_ERR("libpdbluetooth.c", 124, "sceBtSetConfiguration 0x%08x\n", ret);
		return ret;
	}
	for (cnt = 0; cnt < 1000; ++cnt) {
		int cur = sceBtGetConfiguration() & 0x79;
		if (on == 0 ? (cur == 0) : (cur == 9))
			break;
		sceKernelDelayThread(10000);
	}
	if (cnt >= 1000) {
		s_btState = 1; s_btSubState = 1; s_btLastErr = PD_BT_ERR_CFG_TIMEOUT1;
		return PD_BT_ERR_CFG_TIMEOUT1;
	}

	ret = sceBtSetConfiguration(mode);
	if (ret < 0) {
		s_btLastErr = ret;
		s_btState = 1;
		s_btSubState = 1;
		PD_LOG_ERR("libpdbluetooth.c", 156, "sceBtSetConfiguration 0x%08x\n", ret);
		return ret;
	}
	for (cnt = 0; cnt < 1000; ++cnt) {
		int cur = sceBtGetConfiguration() & 0x72;
		if (mode == 2 ? (cur == 0) : (cur == 2))
			return SCE_OK;
		sceKernelDelayThread(10000);
	}
	s_btState = 1; s_btSubState = 1; s_btLastErr = PD_BT_ERR_CFG_TIMEOUT2;
	return PD_BT_ERR_CFG_TIMEOUT2;
}

int pdLibBluetoothInit(PdBtErrorCallback errCb)
{
	int ret;

	if (s_btThreadId > 0) {
		s_btLastErr = PD_BT_ERR_ALREADY_INIT;
		s_btState = 1;
		s_btSubState = 1;
		return PD_BT_ERR_ALREADY_INIT;
	}

	ret = pdLibBluetoothOnOff(1, 2);
	if (ret < 0) {
		PD_LOG_ERR("libpdbluetooth.c", 216, "pdLibBluetoothOnOff 0x%08x\n", ret);
		return ret;
	}

	s_btTargetAddr = 0;
	s_btLastTestAddr = 0;
	s_btConnectedCnt = 0;
	s_btInqCount = 0;
	s_btCbId = -1;
	s_btDelEvfId = -1;
	memset(s_btInqList, 0, sizeof(s_btInqList));

	s_btDelEvfId = sceKernelCreateEventFlag("pdBtDelEvent", 0, 0, SCE_NULL);
	if (s_btDelEvfId < 0) {
		s_btLastErr = s_btDelEvfId;
		PD_LOG_ERR("libpdbluetooth.c", 240, "sceKernelCreateEventFlag 0x%x\n", s_btDelEvfId);
		return s_btDelEvfId;
	}

	s_btRunning = 1;
	s_btThreadId = sceKernelCreateThread("libBtCheckThread", bt_check_thread,
	                                     0x10000100, 0x1000u, 0, 0x70000, SCE_NULL);
	if (s_btThreadId < 0) {
		s_btLastErr = s_btThreadId;
		s_btThreadId = 0;
		return PD_BT_ERR_THREAD_CREATE;
	}

	ret = sceKernelStartThread(s_btThreadId, 0, SCE_NULL);
	if (ret < 0) {
		sceKernelDeleteThread(s_btThreadId);
		s_btThreadId = 0;
		return PD_BT_ERR_THREAD_START;
	}

	s_btErrCb = errCb;
	while (s_btCbId < 0) {
		sceKernelDelayThreadCB(1000);
		if (s_btSubState == 1)
			return s_btLastErr;
	}

	s_btState = 1;
	s_btDelSemaId = sceKernelCreateSema("BT Del", 0, 1, 1, SCE_NULL);
	if (s_btDelSemaId < 0) {
		s_btLastErr = s_btDelSemaId;
		return s_btDelSemaId;
	}
	return SCE_OK;
}

int pdLibBluetoothTerm(SceUInt32 timeoutMs)
{
	int regRet = SCE_OK;
	SceUInt timeout = timeoutMs * 1000u;

	s_btState = 2;
	if (s_btSubState != 1) {
		regRet = bt_delete_all_registry();
		if (regRet < 0)
			PD_LOG_ERR("libpdbluetooth.c", 316, "libBtDeleteAllRegistry(), ret=0x%08x\n", regRet);
	}
	if (s_btDelSemaId >= 0) {
		sceKernelDeleteSema(s_btDelSemaId);
		s_btDelSemaId = -1;
	}
	if (s_btThreadId > 0) {
		s_btRunning = 0;
		int wret = sceKernelWaitThreadEndCB(s_btThreadId, SCE_NULL, &timeout);
		if (wret < 0) {
			PD_LOG_ERR("libpdbluetooth.c", 330, "sceKernelWaitThreadEndCB 0x%x\n", wret);
			return PD_BT_ERR_THREAD_WAIT;
		}
		int dret = sceKernelDeleteThread(s_btThreadId);
		if (dret < 0) {
			PD_LOG_ERR("libpdbluetooth.c", 337, "sceKernelDeleteThread 0x%x\n", dret);
			return PD_BT_ERR_THREAD_DEL;
		}
		s_btThreadId = 0;
	}

	s_btErrCb = SCE_NULL;
	s_btTargetAddr = 0;
	s_btLastTestAddr = 0;
	if (s_btDelEvfId >= 0) {
		int eret = sceKernelDeleteEventFlag(s_btDelEvfId);
		s_btDelEvfId = -1;
		if (eret < 0)
			return eret;
	}
	s_btState = 0;
	s_btSubState = 0;
	return (regRet < 0) ? regRet : SCE_OK;
}

int pdLibBluetoothGetBdAddressTest(SceUInt64 *outAddr)
{
	if (outAddr == SCE_NULL)
		return PD_BT_ERR_PARAM;
	return sceBtGetStatusForTest(0, outAddr, 8u);
}

int pdLibBluetoothPairingTest(SceUInt64 targetAddr, SceUInt32 timeoutMs)
{
	SceUInt32 ticks = timeoutMs / 100u;
	SceUInt32 i;
	int ret;

	if (s_btState != 1)
		return PD_BT_ERR_STATE;

	s_btInqCount = 0;
	memset(s_btInqList, 0, sizeof(s_btInqList));
	if (s_btSubState == 8 || s_btSubState == 4)
		return SCE_OK;
	if (targetAddr == 0u) {
		s_btLastErr = PD_BT_ERR_PARAM;
		return PD_BT_ERR_PARAM;
	}

	s_btTargetAddr = targetAddr;
	ret = bt_delete_all_registry();
	if (ret < 0) {
		PD_LOG_ERR("libpdbluetooth.c", 599, "libBtDeleteAllRegistry 0x%x\n", ret);
		return ret;
	}

	s_btState = 5;
	s_btSubState = 0;
	sceBtStartConnect((SceUInt32)(targetAddr & 0xFFFFFFFFu), (SceUInt32)(targetAddr >> 32));

	for (i = 0; i < ticks; ++i) {
		sceKernelDelayThreadCB(100000);
		if (s_btState == 1 && s_btSubState == 8)
			return SCE_OK;
	}

	s_btLastErr = PD_BT_ERR_PAIR_TIMEOUT;
	s_btState = 1;
	s_btSubState = 1;
	PD_LOG_ERR("libpdbluetooth.c", 621, "maxTimeout 0x%x\n", PD_BT_ERR_PAIR_TIMEOUT);
	return PD_BT_ERR_PAIR_TIMEOUT;
}

int pdLibBluetoothTargetDeviceTest(int enable)
{
	int ret;
	if (s_btState != 1)
		return PD_BT_ERR_STATE;
	ret = bt_delete_all_registry();
	if (ret < 0)
		return ret;
	ret = sceBtSetInquiryScan(enable);
	if (ret < 0) {
		s_btLastErr = ret;
		return ret;
	}
	s_btState = (enable == 1) ? 7 : 1;
	if (s_btSubState != 4 && s_btSubState != 8)
		s_btSubState = 0;
	return ret;
}

int pdLibBluetoothGetLastTestBdAddr(SceUInt64 *outAddr)
{
	if (outAddr == SCE_NULL)
		return PD_BT_ERR_PARAM;
	*outAddr = s_btLastTestAddr;
	return SCE_OK;
}

int pdLibBluetoothGetConnectedDeviceCounterTest(int *outCnt)
{
	if (outCnt == SCE_NULL)
		return PD_BT_ERR_PARAM;
	*outCnt = s_btConnectedCnt;
	return SCE_OK;
}

int pdLibBtInit(void)
{
	return pdLibBluetoothInit(SCE_NULL);
}

int pdLibBtTerm(void)
{
	return pdLibBluetoothTerm(10000u);
}

int pdLibBtInquiry(void *outResults, int maxCount, SceUInt32 timeoutSec)
{
	int ret;
	(void)maxCount;

	if (s_btState != 1 && s_btState != 8)
		return PD_BT_ERR_STATE;
	s_btInqCount = 0;
	memset(s_btInqList, 0, sizeof(s_btInqList));
	ret = sceBtStartInquiry();
	if (ret < 0)
		return PD_BT_ERR_INQ_START;
	s_btState = 8;
	s_btSubState = 2;
	sceKernelDelayThreadCB(timeoutSec * 1000000u);
	sceBtStopInquiry();
	s_btState = 1;
	s_btSubState = 0;
	if (outResults != SCE_NULL && s_btInqCount > 0)
		memcpy(outResults, s_btInqList, (size_t)s_btInqCount * sizeof(PdBtInquiryDev));
	return s_btInqCount;
}
