/*
 * NGP/kermit/src/application/factTest/processCommand.c
 *
 * Factory process-jump & pre-check Jig commands for Sony's SDK 4.00
 * PlayStation Vita factory test application.
 */

#include "factTest.h"

#define PROC_ERR_INVALID_ARG  ((int)0x80EE8401)
#define PROC_ERR_UNSUPPORTED  ((int)0x80EE8472)

int pdTestProcessCmdJump(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "processCommand.c", 58);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 1u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "processCommand.c", 65, (long)*prmLen);
		*prmLen = 0;
		return PROC_ERR_INVALID_ARG;
	}

	ret = pdTestValidateCommandId(prmBuf[0]);
	if (ret >= 0) {
		if (prmBuf[0] == 0xFFu) {
			g_factJigStopFlag = 1;
		} else {
			FactCmdList headWrapper;
			pdDbgPrint("%s:%d: debug: factInfo.current_commandNum : %d\n",
			           "processCommand.c", 83, g_factInfo.cmdIndex);
			pdDbgPrint("%s:%d: debug: factInfo.commandNum : %d\n",
			           "processCommand.c", 84, g_factInfo.cmdCount);
			pdDbgPrint("%s:%d: debug: factInfo.next_interface : 0x%02x\n",
			           "processCommand.c", 85, g_factInfo.next_interface);
			pdDbgPrint("%s:%d: debug: factInfo.current_interface : 0x%02x\n",
			           "processCommand.c", 86, g_factInfo.current_interface);

			headWrapper.head = g_factInfo.cmdHead;
			headWrapper.tail = g_factInfo.cmdTail;
			ret = insertCommandList(&headWrapper, prmBuf[0]);
			g_factInfo.cmdHead = headWrapper.head;
			g_factInfo.cmdTail = headWrapper.tail;
			if (ret >= 0) {
				FactCmdList nextWrapper;
				nextWrapper.head = g_factInfo.cmdHead;
				nextWrapper.tail = g_factInfo.cmdTail;
				ret = insertCommandList(&nextWrapper, 15u);
				g_factInfo.cmdHead = nextWrapper.head;
				g_factInfo.cmdTail = nextWrapper.tail;
				if (ret >= 0) {
					g_factJigStopFlag = 1;
					g_factInfo.cmdCount += 2;
				}
			}
		}
	}

	*prmLen = 0;
	return ret;
}

int pdTestProcessCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "processCommand.c", 118);
		return PROC_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n", "processCommand.c", 125, (long)*prmLen);
		ret = PROC_ERR_INVALID_ARG;
	} else {
		ret = PROC_ERR_UNSUPPORTED;
	}
	*prmLen = 0;
	return ret;
}

int preCheckFactTest(void)
{
	return 0;
}

int pdTestDispatchProcessCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                             SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 prm[16];
	SceUInt32 prmLen = (SceUInt32)inLen;
	int ret;
	(void)outBuf;

	if (inBuf != SCE_NULL && inLen > 0u && inLen <= sizeof(prm))
		memcpy(prm, inBuf, inLen);
	if (cmd == 0x3000)
		ret = pdTestProcessCmdJump(prm, &prmLen);
	else if (cmd == 0x3001)
		ret = pdTestProcessCmdUnsupported(prm, &prmLen);
	else
		ret = PROC_ERR_INVALID_ARG;
	if (outLen != SCE_NULL)
		*outLen = prmLen;
	return ret;
}
