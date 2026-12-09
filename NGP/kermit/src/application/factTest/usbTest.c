/*
 * NGP/kermit/src/application/factTest/usbTest.c
 *
 * USB Ethernet DHCP ping test & USB-Serial Jig activation commands for
 * Sony's SDK 4.00 PlayStation Vita factory test application.
 */

#include "factTest.h"

#define USB_ERR_INVALID_ARG   ((int)0x80EE8401)
#define USB_ERR_NOT_UART_IF   ((int)0x80EE8404)
#define USB_ERR_ETHER_NOT_RDY ((int)0x80410113)
#define USB_ERR_ALREADY_ACT   ((int)0x80010078)

static int s_usbDevSerialActive = 0;

int pdTestUsbEtherPing(const char *title)
{
	SceUInt8 ipBuf[8];
	int ret, tries, finRet;

	pdTestDisplayMessage(title, "Connect cable & Press circle button");
	pdTestWaitKeyCtrlDefault(1);

	ret = pdLibNetInit();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibNetInit : 0x%08x\n", "usbTest.c", 70, ret);
		goto show_result;
	}
	pdDbgPrint("%s:%d: debug: pdLibNetInit() passed\n", "usbTest.c", 73);

	for (tries = 30; tries > 0; --tries) {
		ret = pdLibNetEtherIfUpDhcp(ipBuf);
		if (ret != USB_ERR_ETHER_NOT_RDY)
			break;
		pdDbgPrint("%s:%d: debug: Not ready (%08x)\n", "usbTest.c", 79, ret);
		sceKernelDelayThread(1000000);
	}
	if (tries == 0) {
		pdDbgPrint("%s:%d: error: pdLibNetEtherIfUpDhcp() Timeout! nResult=0x%08x\n",
		           "usbTest.c", 92, USB_ERR_ETHER_NOT_RDY);
		finRet = pdLibNetFinalize();
		if (finRet < 0)
			pdDbgPrint("%s:%d: error: pdLibNetFinalize : 0x%08x\n", "usbTest.c", 125, finRet);
		else
			pdDbgPrint("%s:%d: debug: pdLibNetFinalize() passed\n", "usbTest.c", 127);
		goto show_result;
	}

	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibNetEtherIfUpDhcp : 0x%08x\n", "usbTest.c", 83, ret);
	} else {
		int pingCnt;
		int downRet;
		pdTestDisplayMessage(title, "Connected and Running...");
		for (pingCnt = 3; pingCnt > 0; --pingCnt) {
			ret = pdTestPingHost();
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdTestPingOnce : 0x%08x\n", "usbTest.c", 102, ret);
				break;
			}
			pdDbgPrint("%s:%d: debug: pdTestPingOnce() OK\n", "usbTest.c", 105);
		}
		if (pingCnt == 0) {
			ret = 0;
			pdDbgPrint("%s:%d: debug: ping test passed\n", "usbTest.c", 109);
		}
		downRet = pdLibNetEtherIfDownDhcp();
		if (downRet < 0)
			pdDbgPrint("%s:%d: error: pdLibNetEtherIfDownDhcp : 0x%08x\n", "usbTest.c", 116, downRet);
		else
			pdDbgPrint("%s:%d: debug: pdLibNetEtherIfDownDhcp() passed\n", "usbTest.c", 118);
	}

	finRet = pdLibNetFinalize();
	if (finRet < 0)
		pdDbgPrint("%s:%d: error: pdLibNetFinalize : 0x%08x\n", "usbTest.c", 125, finRet);
	else
		pdDbgPrint("%s:%d: debug: pdLibNetFinalize() passed\n", "usbTest.c", 127);

show_result:
	pdTestDisplayResultWait(title, ret);
	return ret;
}

int pdTestUsbCmdDevSerialInit(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "usbTest.c", 153);
		return USB_ERR_INVALID_ARG;
	}
	if (g_factInfo.jigPacketIfType != 1) {
		ret = USB_ERR_NOT_UART_IF;
		pdDbgPrint("%s:%d: error: I/F in not UART\n", "usbTest.c", 158);
	} else if (s_usbDevSerialActive != 0) {
		ret = 0;
	} else {
		ret = SceUsbDevSerial_DAE5C362(1);
		if (ret == USB_ERR_ALREADY_ACT) {
			ret = 0;
			pdDbgPrint("%s:%d: error: Already Activated\n", "usbTest.c", 170);
		} else if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceUsbDevSerialInit() failed. (%08x)\n", "usbTest.c", 173, ret);
		} else {
			s_usbDevSerialActive = 1;
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestUsbCmdDevSerialFinalize(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "usbTest.c", 200);
		return USB_ERR_INVALID_ARG;
	}
	if (g_factInfo.jigPacketIfType != 1) {
		ret = USB_ERR_NOT_UART_IF;
		pdDbgPrint("%s:%d: error: I/F in not UART\n", "usbTest.c", 205);
	} else if (s_usbDevSerialActive != 0) {
		ret = SceUsbDevSerial_9F497D4E();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: sceUsbDevSerialFinalize() failed. (%08x)\n", "usbTest.c", 217, ret);
		s_usbDevSerialActive = 0;
	} else {
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

int pdTestUsbDeviceCheck(void)
{
	return pdTestUsbEtherPing("USB-Ether");
}

int pdTestUsbJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                    SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 prm[16];
	SceUInt32 prmLen = (SceUInt32)inLen;
	int ret;

	(void)outBuf;
	if (inBuf != SCE_NULL && inLen > 0u && inLen <= sizeof(prm))
		memcpy(prm, inBuf, inLen);

	if (cmd == 0x0600)
		ret = pdTestUsbCmdDevSerialInit(prm, &prmLen);
	else if (cmd == 0x0601)
		ret = pdTestUsbCmdDevSerialFinalize(prm, &prmLen);
	else
		ret = USB_ERR_INVALID_ARG;

	if (outLen != SCE_NULL)
		*outLen = prmLen;
	return ret;
}
