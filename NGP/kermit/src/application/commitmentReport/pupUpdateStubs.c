/*
 * NGP/kermit/src/application/commitmentReport/pupUpdateStubs.c
 *
 * commitmentReport callback implementations for shared ../factTest/pupUpdate.c
 * (0x8100295C..0x810029C4).
 */

#include "commitmentReport.h"

/* 0x8100295C */
int pdTestPupCheckPreCond(const char *confPath)
{
	(void)confPath;
	return 0;
}

/* 0x81002964 */
void pdTestPupConfigReset(void)
{
}

/* 0x81002968 */
int pdTestPupConfigEvalAuto(SceUInt8 *outCfg)
{
	(void)outCfg;
	return 0;
}

/* 0x81002970 */
int pdTestPupConfigCheckCurrentProcessId(SceUInt8 procId)
{
	(void)procId;
	return 1;
}

/* 0x81002978 */
int pdTestPupConfigWriteProcessIds(void)
{
	return 0;
}

/* 0x81002980 */
int pdTestPupConfigCheckTouchPins(void)
{
	return 0;
}

/* 0x81002990 */
int pdTestPupConfigShowError(const char *title, int errCode, int waitFlag)
{
	(void)title;
	(void)errCode;
	(void)waitFlag;
	return 0;
}

/* 0x81002998 */
int pdTestPupUpdateDisplaySwitch(int toUpdater, int restartMode)
{
	(void)restartMode;
	if (toUpdater != 0)
		return commitDisplayTerm();
	return commitDisplayInit();
}

/* 0x810029B4 */
int pdTestPupUpdateDisplaySetTitle(int isAuto)
{
	(void)isAuto;
	return pdLibUpdaterDispSetTitle("Manufacturing Updater\n(by commitment Command)");
}
