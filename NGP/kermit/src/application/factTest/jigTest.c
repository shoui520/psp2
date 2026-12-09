/*
 * NGP/kermit/src/application/factTest/jigTest.c
 *
 * Jig communication interface management (UART / USB / Ethernet),
 * test station pre-hooks, and packet command receive/dispatch/reply loop.
 */

#include "factTest.h"

static int s_packetOpened = 0;
static SceUInt8 s_activeIface = FACT_IF_NONE;
static SceUInt32 s_activeStationMode = 0;

int pdTestPacketOpen(SceUInt8 iface)
{
	int ret;

	PD_LOG_DBG("jigTest.c", 44, "pdTestPacketOpen(iface=%u)\n", (unsigned)iface);
	if (s_packetOpened)
		pdTestPacketClose();

	if (iface == FACT_IF_ETHER) {
		ret = pdLibNetInit();
		if (ret < 0)
			PD_LOG_ERR("jigTest.c", 52, "pdLibNetInit() = 0x%08x\n", ret);
	}

	ret = pdLibJigPacketOpen((int)iface);
	if (ret < 0) {
		PD_LOG_ERR("jigTest.c", 65, "pdLibJigPacketOpen(%u) = 0x%08x\n", (unsigned)iface, ret);
		return ret;
	}

	s_packetOpened = 1;
	s_activeIface = iface;
	return pdTestDisplayInterfaceState(1);
}

int pdTestPacketClose(void)
{
	int ret = 0;

	if (!s_packetOpened)
		return 0;

	ret = pdLibJigPacketClose();
	if (s_activeIface == FACT_IF_ETHER)
		pdLibNetTerm();

	s_packetOpened = 0;
	s_activeIface = FACT_IF_NONE;
	return ret;
}

int pdTestDisplayInterfaceState(int state)
{
	const char *ifName = "NONE";
	char msg[64];

	switch (s_activeIface) {
	case FACT_IF_UART:  ifName = "UART";  break;
	case FACT_IF_USB:   ifName = "USB";   break;
	case FACT_IF_ETHER: ifName = "ETHER"; break;
	case FACT_IF_AUTO:  ifName = "AUTO";  break;
	default: break;
	}

	snprintf(msg, sizeof(msg), "Interface: %s (%s)", ifName, state ? "OPEN" : "READY");
	return pdTestDisplayMessage("JIG MODE", msg);
}

int pdTestJigPreSmt(void)        { s_activeStationMode = 0x02; return pdTestDisplayMessage("SMT TEST", "Waiting for Jig..."); }
int pdTestJigPreFatp(void)       { s_activeStationMode = 0x03; return pdTestDisplayMessage("FATP TEST", "Waiting for Jig..."); }
int pdTestJigPreIdWrite(void)    { s_activeStationMode = 0x04; return pdTestDisplayMessage("ID WRITE", "Waiting for Jig..."); }
int pdTestJigPreAging(void)      { s_activeStationMode = 0x05; return pdTestDisplaySweep2(); }
int pdTestJigPreRf(void)         { s_activeStationMode = 0x07; return pdTestDisplayMessage("RF / BT / WLAN", "Waiting for Jig..."); }
int pdTestJigPreCamera(void)     { s_activeStationMode = 0x09; return pdTestDisplayMessage("CAMERA TEST", "Waiting for Jig..."); }
int pdTestJigPreTouchAudio(void) { s_activeStationMode = 0x0A; return pdTestDisplayMessage("TOUCH / AUDIO", "Waiting for Jig..."); }
int pdTestJigPreProcess(void)    { s_activeStationMode = 0x0B; return pdTestDisplayMessage("PROCESS CMD", "Waiting for Jig..."); }
int pdTestJigPreDolce1(void)     { s_activeStationMode = 0x11; return pdTestDisplayMessage("DOLCE TEST 1", "Waiting for Jig..."); }
int pdTestJigPreDolce2(void)     { s_activeStationMode = 0x12; return pdTestDisplayMessage("DOLCE TEST 2", "Waiting for Jig..."); }
int pdTestJigPreIntg(void)       { s_activeStationMode = 0x0F; return pdTestDisplayMessage("INTG CMD", "Waiting for Jig..."); }
int pdTestJigPreNoop(void)       { s_activeStationMode = 0x18; return 0; }

void pdTestJigCmdLoop(SceUInt32 modeArg, SceInt32 *outErr, SceUInt16 *outDetail)
{
	SceUInt8 rxBuf[1024];
	SceUInt8 txBuf[1024];
	int ret;

	if (outErr != SCE_NULL)
		*outErr = 0;
	if (outDetail != SCE_NULL)
		*outDetail = 0xFFFFu;

	PD_LOG_DBG("jigTest.c", 210, "pdTestJigCmdLoop(modeArg=%u, station=0x%02x) start\n",
	           (unsigned)modeArg, (unsigned)s_activeStationMode);

	for (;;) {
		SceUInt16 cmd = 0;
		SceUInt32 rxLen = sizeof(rxBuf);
		SceSize txLen = 0;
		SceUInt16 status;

		memset(rxBuf, 0, sizeof(rxBuf));
		memset(txBuf, 0, sizeof(txBuf));

		ret = pdLibJigPacketRecv(&cmd, rxBuf, &rxLen, 5000);
		if (ret < 0) {
			if (outErr != SCE_NULL)
				*outErr = ret;
			break;
		}

		/* Command 0x00FF terminates the current jig session */
		if (cmd == 0x00FFu) {
			pdLibJigPacketSend(cmd, 0, SCE_NULL, 0);
			break;
		}

		if (modeArg == 2u) {
			ret = pdTestDispatchIdWriteCmd(cmd, rxBuf, (SceSize)rxLen, txBuf, &txLen);
		} else if (s_activeStationMode == 0x0Bu) {
			ret = pdTestDispatchProcessCmd(cmd, rxBuf, (SceSize)rxLen, txBuf, &txLen);
		} else if (s_activeStationMode == 0x0Fu) {
			ret = pdTestDispatchIntgCmd(cmd, rxBuf, (SceSize)rxLen, txBuf, &txLen);
		} else {
			ret = pdTestDispatchTestCmd(cmd, rxBuf, (SceSize)rxLen, txBuf, &txLen);
		}

		if (ret < 0 && outErr != SCE_NULL) {
			*outErr = ret;
			if (outDetail != SCE_NULL)
				*outDetail = cmd;
		}

		status = (ret < 0) ? (SceUInt16)(ret & 0xFFFFu) : 0u;
		pdLibJigPacketSend(cmd, status, txBuf, (SceUInt32)txLen);
	}
}
