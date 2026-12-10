/*
 * The update's commands in the updater, and the dispatch of the host's. The host sends the
 * application's image a segment (a 1 KiB flash block) at a time: 0x1180 the segment, 0x1181
 * its data in pieces, 0x1182 its programming (the data AES-128-CBC decrypted with the PS Dev
 * Wiki's "Ernie Update AES128CBC Key" for the PHAT boards, then written), then 0x1184 the
 * SHA-1 of every segment programmed, checked from the main loop, and 0x1183 the reboot. A
 * mode the application started (handshakeUnlocked11) takes every command; the others only those an
 * update needs.
 */
#pragma sfr
#pragma EI
#pragma NOP

#include <string.h>
#include "chip.h"
#include "ernie.h"
#include "battery.h"
#include "board.h"
#include "charge.h"
#include "config.h"
#include "cookie.h"
#include "elmo.h"
#include "keepram.h"
#if SOURCE_0103
#include "led.h"
#endif
#include "nvs.h"
#include "powerseq.h"
#include "scratchpad.h"
#include "serial.h"
#include "serial1.h"
#include "sleepfactor.h"
#include "snvs.h"
#include "watchdog.h"
#include "aes.h"
#include "sha1.h"
#include "version.h"
#include "updater.h"

/* the flash self-programming library (ernie/lib) */
extern void FSL_Open(void);
extern unsigned char FSL_Init(unsigned char *descriptor);
extern unsigned char FSL_Init_cont(unsigned char *descriptor);
extern unsigned char FSL_ModeCheck(void);
extern unsigned char FSL_BlankCheck(unsigned char block);
extern unsigned char FSL_Erase(unsigned char block);
extern unsigned char FSL_IVerify(unsigned int block);
extern unsigned char FSL_Write(unsigned long address, unsigned char words);
extern unsigned char fslSetSecurityFlagSwap(void);
extern void FSL_Close(void);
extern unsigned char fslDataBuffer[];		/* the library's data buffer (main.c) */

/* 0x0090 and 0x0091's data: where in the scratch pad, and how many bytes */
struct ScratchPadRange {
	unsigned int	offset;
	unsigned char	size;
	unsigned char	data;		/* 0x0091's first byte */
};

#if SOURCE_0103 || UPD_0127
/* the PS TV's (and the factory's) 0x0081's data: the clock */
struct UpdClockData {
	unsigned long	clock;
};

/* and 0x0082's: the alarm (only none, 0xffffffff), and its mode */
struct UpdAlarmData {
	unsigned long	alarm;
	unsigned char	mode;
};
#endif

/* the handlers' parameters: since 0x0100060D each slow command's handler is called from
   hostSlowCommands with the frame and the queued command */
#if FW_SINCE(0x0100060D)
#define UPD_SLOW_PARAMS	struct HostCommandFrame *rx, struct HostSlowCommand *slow
#define UPD_RX		rx
#else
#define UPD_SLOW_PARAMS	struct HostSlowCommand *slow
#define UPD_RX		(&hostRx)
#endif

int kermitCmdNoImprement(UPD_SLOW_PARAMS);
int kermitCmdNoService(struct HostSlowCommand *slow);
int kermitCmdChecksumError(struct HostSlowCommand *slow);
int updaterSetSegment(UPD_SLOW_PARAMS);
int updaterWriteData(UPD_SLOW_PARAMS);
int updaterExecProgramming(UPD_SLOW_PARAMS);
int updaterExecFinalize(UPD_SLOW_PARAMS);
int updaterReboot(UPD_SLOW_PARAMS);
int hostCommandErnieDlVersion(void);
int hostCommandUpdaterProgress(void);
int hostCommandNull(void);
int hostCommandErnieVersion(void);
int hostCommandTimeStamp(void);
int hostCommandSleepFactor(void);
int hostCommandRequests(void);
int hostCommandHardwareInfo(void);
int hostCommandWakeupFactor(void);
int hostCommandClock(void);
int hostCommand0013(void);
int hostCommandControlsInfo(void);
int hostCommandSetLinkConfig(UPD_SLOW_PARAMS);
int hostCommandReadScratchPad(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandWriteScratchPad(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandWatchdogStart(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandWatchdogStop(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandWatchdogKick(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandHandshake(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandCtrlHostOutputViaDongle(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandTransition(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandErnieShutdown(UPD_SLOW_PARAMS);
#if FW_SINCE(0x0100060D)
int hostCommandSnvsHandshake(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSnvs00D1(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSnvsRead(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSnvsWrite(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
#endif
int UiSetMultiCnPort(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandCtrlWirelessPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int powerCtrlDeviceReset(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int ctrlVoltage(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int powerCtrlLED(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandCtrlSdPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandCtrlAccPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandCtrlRMRPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandCtrlMultiCnPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandPowerStatus(void);
int hostCommandBatteryRemainCap(void);
int hostCommandBatteryVolt(void);
int hostCommandBatteryLifePercent(void);
int hostCommandBatteryGetFullCap(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandBatteryGetFullCap2(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandNvs1080(UPD_SLOW_PARAMS);
int hostCommandNvsFormat(UPD_SLOW_PARAMS);
int hostCommandNvsReadData(UPD_SLOW_PARAMS);
int hostCommandNvsWriteData(UPD_SLOW_PARAMS);
int hostCommandSerialUnlock(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSerialLock(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSerialRestart(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSerialRead(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSerialWrite(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
int hostCommandSerialWriteOrSend(struct HostCommandFrame *rx, struct HostSlowCommand *slow);
#if FW_SINCE(0x0100060D)
int updaterCheckSignature(UPD_SLOW_PARAMS);
int hostCommandMultiCnInfo(void);
#endif
#if SOURCE_0103 || UPD_0127
/* the PS TV's (and some of them the factory's) */
int hostCommand0006(void);
int hostCommandAlarm(void);
int hostCommand0015(void);
int hostCommand0130(void);
#if SOURCE_0104
int hostCommand0131(void);
int hostCommand0903(void);
#endif
int hostCommandSetClock(UPD_SLOW_PARAMS);
int hostCommandSetAlarm(UPD_SLOW_PARAMS);
int hostCommand01B0(UPD_SLOW_PARAMS);
int hostCommandCtrlHdmiCecPower(UPD_SLOW_PARAMS);
int hostCommand0806(void);
int hostCommand0820(void);
int hostCommand0821(void);
int hostCommand0822(void);
int hostCommand08C5(UPD_SLOW_PARAMS);
#endif
unsigned char powerResult(unsigned char result);
unsigned char batteryResult(unsigned char result);
int flSetSegment(unsigned char segment);
unsigned long flChecksum(void);
void flImageCheck(struct HostSlowCommand *slow);
int flHashCheck(unsigned char *digest);
int flDecrypt(void);
int flProg(void);
void flReboot(void);
#if BOARD_USS1001 || SOURCE_0102
/* the slim's (and 0x00801000's): the boot flag inverted by the application's flash.c */
#include "flash.h"
#define flBootClusterSwap	flashInvertBootFlag
#elif SOURCE_0103
/* the PS TV's swap is the application's flash.c's */
#include "flash.h"
#define flBootClusterSwap	flashBootClusterSwap
#elif FW_SINCE(0x0100060D)
unsigned char flBootClusterSwap(void);
#else
int flBootClusterSwap(void);
#endif

/* the key and IV of the update images: the PS Dev Wiki's "Ernie Update AES128CBC Key" of the
   board's type (ERNIE_HW's bits 16-23) */
#if HW_FAMILY == 0x007
/* "0x70/0x72 (PSTV)" */
const unsigned char updaterCryptoKey[16] = {
	0x67, 0xc3, 0x42, 0x53, 0xa7, 0xde, 0x13, 0x51,
	0x7e, 0xc9, 0x03, 0xfe, 0x11, 0x19, 0xc0, 0x4c,
};

const unsigned char updaterCryptoIv[AES_BLOCK_SIZE] = {
	0xdb, 0x30, 0x26, 0x73, 0xd6, 0x9f, 0x0d, 0x51,
	0x3a, 0x63, 0x5e, 0x68, 0xa4, 0x70, 0xf9, 0xc1,
};
#elif HW_FAMILY == 0x008
/* "0x80/0x82 (PS Vita SLIM)" */
const unsigned char updaterCryptoKey[16] = {
	0x52, 0x3b, 0xeb, 0x53, 0xfc, 0xb9, 0x5d, 0xc7,
	0x72, 0xaa, 0x1b, 0xfb, 0x0a, 0x96, 0xcd, 0x10,
};

const unsigned char updaterCryptoIv[AES_BLOCK_SIZE] = {
	0x38, 0x5d, 0x67, 0xe5, 0x0c, 0xe7, 0x66, 0x9e,
	0xcd, 0x17, 0x1f, 0xe5, 0x76, 0x81, 0x43, 0x43,
};
#elif UPD_0127 && HW_IS(0x00601000)
/* "0x60 (PHAT)": 0x00601000's factory updater (the other IRS-1001 boards' carry the key below) */
const unsigned char updaterCryptoKey[16] = {
	0x8c, 0x9e, 0xd3, 0x90, 0x8c, 0x41, 0x43, 0xae,
	0x02, 0x85, 0x57, 0x94, 0xc0, 0x25, 0xbe, 0x1a,
};

const unsigned char updaterCryptoIv[AES_BLOCK_SIZE] = {
	0xc8, 0x5a, 0xe1, 0x57, 0x6d, 0x5e, 0x20, 0x5f,
	0xe8, 0x04, 0x35, 0x73, 0xf5, 0x5f, 0x4e, 0x11,
};
#else
/* "0x10/0x30/0x31/0x40/0x41 (PHAT)" */
const unsigned char updaterCryptoKey[16] = {
	0x12, 0xb5, 0x40, 0x8f, 0xd1, 0x89, 0xe2, 0x23,
	0xb6, 0x18, 0x90, 0xf4, 0x88, 0x53, 0x60, 0x08,
};

const unsigned char updaterCryptoIv[AES_BLOCK_SIZE] = {
	0x82, 0xd6, 0x52, 0x8a, 0x87, 0xbc, 0x55, 0xb3,
	0x8e, 0xf2, 0x9a, 0x45, 0x73, 0x0e, 0xf1, 0x30,
};
#endif

#if FW_SINCE(0x0100060D)
/* the lowest NVS offset the host may read or write (0x1082, 0x1083), as the application's */
const unsigned int nvsHostOffsetMin = BOARD_NVS_HOST_OFFSET_MIN;

/* the commands' handlers; unlocked: taken only once handshakeUnlocked11 (0: in any mode) */
struct HostFastEntry {
	unsigned int	command;
	unsigned char	unlocked;
	int		(*handler)(void);
};

struct HostSlowEntry {
	unsigned int	command;
	unsigned char	unlocked;
	int		(*handler)(UPD_SLOW_PARAMS);
};

#if SOURCE_0103
/* the PS TV's: the application's commands 0x0006, 0x0012, 0x0015, 0x0130, 0x0806, 0x0820-0x0822,
   0x0081, 0x0082, 0x01b0, 0x0886 and 0x08c5 too; the slim's 0x0105 0x0903 and 0x0131 */
#if SOURCE_0104
#define HOST_FAST_TABLE	27
#else
#define HOST_FAST_TABLE	25
#endif
#define HOST_SLOW_TABLE	45

const struct HostFastEntry hostFastTable[HOST_FAST_TABLE] = {
	{ 0x0000, 0, hostCommandNull },
	{ 0x0001, 0, hostCommandErnieVersion },
	{ 0x0002, 0, hostCommandTimeStamp },
	{ 0x0003, 1, hostCommandSleepFactor },
	{ 0x0004, 0, hostCommandRequests },
	{ 0x0005, 0, hostCommandHardwareInfo },
	{ 0x0006, 0, hostCommand0006 },
	{ 0x0010, 0, hostCommandWakeupFactor },
	{ 0x0011, 1, hostCommandClock },
	{ 0x0012, 1, hostCommandAlarm },
	{ 0x0013, 0, hostCommand0013 },
	{ 0x0015, 1, hostCommand0015 },
	{ 0x0800, 1, hostCommandPowerStatus },
	{ 0x0806, 0, hostCommand0806 },
	{ 0x0820, 0, hostCommand0820 },
	{ 0x0821, 0, hostCommand0821 },
	{ 0x0822, 0, hostCommand0822 },
	{ 0x0900, 1, hostCommandBatteryRemainCap },
	{ 0x0901, 1, hostCommandBatteryVolt },
	{ 0x0902, 1, hostCommandBatteryLifePercent },
#if SOURCE_0104
	{ 0x0903, 1, hostCommand0903 },
#endif
	{ 0x1100, 0, hostCommandErnieDlVersion },
	{ 0x1101, 1, hostCommandUpdaterProgress },
	{ 0x0100, 1, hostCommandControlsInfo },
	{ 0x0103, 1, hostCommandMultiCnInfo },
	{ 0x0130, 1, hostCommand0130 },
#if SOURCE_0104
	{ 0x0131, 0, hostCommand0131 },
#endif
};

const struct HostSlowEntry hostSlowTable[HOST_SLOW_TABLE] = {
	{ 0x0080, 0, hostCommandSetLinkConfig },
	{ 0x0081, 1, hostCommandSetClock },
	{ 0x0082, 1, hostCommandSetAlarm },
	{ 0x0083, 0, hostCommandWatchdogStart },
	{ 0x0084, 0, hostCommandWatchdogStop },
	{ 0x0085, 0, hostCommandWatchdogKick },
	{ 0x00c1, 1, hostCommandErnieShutdown },
	{ 0x0090, 1, hostCommandReadScratchPad },
	{ 0x0091, 1, hostCommandWriteScratchPad },
	{ 0x00a0, 0, hostCommandHandshake },
	{ 0x00b2, 1, hostCommandCtrlHostOutputViaDongle },
	{ 0x00c0, 0, hostCommandTransition },
	{ 0x00d0, 1, hostCommandSnvsHandshake },
	{ 0x00d1, 1, hostCommandSnvs00D1 },
	{ 0x00d2, 1, hostCommandSnvsRead },
	{ 0x00d3, 1, hostCommandSnvsWrite },
	{ 0x0190, 1, UiSetMultiCnPort },
	{ 0x01b0, 1, hostCommand01B0 },
	{ 0x0886, 1, hostCommandCtrlHdmiCecPower },
	{ 0x0888, 1, hostCommandCtrlSdPower },
	{ 0x0889, 1, hostCommandCtrlAccPower },
	{ 0x0891, 1, powerCtrlLED },
	{ 0x088f, 1, powerCtrlDeviceReset },
	{ 0x088e, 1, ctrlVoltage },
	{ 0x089b, 1, hostCommandCtrlRMRPower },
	{ 0x089c, 1, hostCommandCtrlMultiCnPower },
	{ 0x08c5, 1, hostCommand08C5 },
	{ 0x0982, 1, hostCommandBatteryGetFullCap },
	{ 0x098a, 1, hostCommandBatteryGetFullCap2 },
	{ 0x1080, 1, hostCommandNvs1080 },
	{ 0x1081, 1, hostCommandNvsFormat },
	{ 0x1082, 1, hostCommandNvsReadData },
	{ 0x1083, 1, hostCommandNvsWriteData },
	{ 0x1180, 1, updaterSetSegment },
	{ 0x1181, 1, updaterWriteData },
	{ 0x1182, 1, updaterExecProgramming },
	{ 0x1183, 1, updaterReboot },
	{ 0x1184, 1, updaterExecFinalize },
	{ 0x1185, 1, updaterCheckSignature },
	{ 0x2080, 1, hostCommandSerialUnlock },
	{ 0x2081, 1, hostCommandSerialLock },
	{ 0x2082, 1, hostCommandSerialRestart },
	{ 0x2083, 1, hostCommandSerialRead },
	{ 0x2084, 1, hostCommandSerialWrite },
	{ 0x2085, 1, hostCommandSerialWriteOrSend },
};
#else
#if UPD_0127	/* the IRS-1001 boards' factory updater: and 0x0012, 0x0015, 0x0081, 0x0082, 0x0886 and
		   0x08c5, as the PS TV's */
#define HOST_FAST_TABLE	19
#define HOST_SLOW_TABLE	44
#else
#define HOST_FAST_TABLE	17
#define HOST_SLOW_TABLE	40
#endif

const struct HostFastEntry hostFastTable[HOST_FAST_TABLE] = {
	{ 0x0000, 0, hostCommandNull },
	{ 0x0001, 0, hostCommandErnieVersion },
	{ 0x0002, 0, hostCommandTimeStamp },
	{ 0x0003, 1, hostCommandSleepFactor },
	{ 0x0004, 0, hostCommandRequests },
	{ 0x0005, 0, hostCommandHardwareInfo },
	{ 0x0010, 0, hostCommandWakeupFactor },
	{ 0x0011, 1, hostCommandClock },
#if UPD_0127
	{ 0x0012, 1, hostCommandAlarm },
#endif
	{ 0x0013, 0, hostCommand0013 },
#if UPD_0127
	{ 0x0015, 1, hostCommand0015 },
#endif
	{ 0x0800, 1, hostCommandPowerStatus },
	{ 0x0900, 1, hostCommandBatteryRemainCap },
	{ 0x0901, 1, hostCommandBatteryVolt },
	{ 0x0902, 1, hostCommandBatteryLifePercent },
	{ 0x1100, 0, hostCommandErnieDlVersion },
	{ 0x1101, 1, hostCommandUpdaterProgress },
	{ 0x0100, 1, hostCommandControlsInfo },
	{ 0x0103, 1, hostCommandMultiCnInfo },
};

const struct HostSlowEntry hostSlowTable[HOST_SLOW_TABLE] = {
	{ 0x0080, 0, hostCommandSetLinkConfig },
#if UPD_0127
	{ 0x0081, 1, hostCommandSetClock },
	{ 0x0082, 1, hostCommandSetAlarm },
#endif
	{ 0x0083, 0, hostCommandWatchdogStart },
	{ 0x0084, 0, hostCommandWatchdogStop },
	{ 0x0085, 0, hostCommandWatchdogKick },
	{ 0x00c1, 1, hostCommandErnieShutdown },
	{ 0x0090, 1, hostCommandReadScratchPad },
	{ 0x0091, 1, hostCommandWriteScratchPad },
	{ 0x00a0, 0, hostCommandHandshake },
	{ 0x00b2, 1, hostCommandCtrlHostOutputViaDongle },
	{ 0x00c0, 0, hostCommandTransition },
	{ 0x00d0, 1, hostCommandSnvsHandshake },
	{ 0x00d1, 1, hostCommandSnvs00D1 },
	{ 0x00d2, 1, hostCommandSnvsRead },
	{ 0x00d3, 1, hostCommandSnvsWrite },
	{ 0x0190, 1, UiSetMultiCnPort },
#if UPD_0127
	{ 0x0886, 1, hostCommandCtrlHdmiCecPower },
#endif
	{ 0x0888, 1, hostCommandCtrlSdPower },
	{ 0x0889, 1, hostCommandCtrlAccPower },
	{ 0x0891, 1, powerCtrlLED },
	{ 0x088f, 1, powerCtrlDeviceReset },
	{ 0x088e, 1, ctrlVoltage },
	{ 0x089b, 1, hostCommandCtrlRMRPower },
	{ 0x089c, 1, hostCommandCtrlMultiCnPower },
#if UPD_0127
	{ 0x08c5, 1, hostCommand08C5 },
#endif
	{ 0x0982, 1, hostCommandBatteryGetFullCap },
	{ 0x098a, 1, hostCommandBatteryGetFullCap2 },
	{ 0x1080, 1, hostCommandNvs1080 },
	{ 0x1081, 1, hostCommandNvsFormat },
	{ 0x1082, 1, hostCommandNvsReadData },
	{ 0x1083, 1, hostCommandNvsWriteData },
	{ 0x1180, 1, updaterSetSegment },
	{ 0x1181, 1, updaterWriteData },
	{ 0x1182, 1, updaterExecProgramming },
	{ 0x1183, 1, updaterReboot },
	{ 0x1184, 1, updaterExecFinalize },
	{ 0x1185, 1, updaterCheckSignature },
	{ 0x2080, 1, hostCommandSerialUnlock },
	{ 0x2081, 1, hostCommandSerialLock },
	{ 0x2082, 1, hostCommandSerialRestart },
	{ 0x2083, 1, hostCommandSerialRead },
	{ 0x2084, 1, hostCommandSerialWrite },
	{ 0x2085, 1, hostCommandSerialWriteOrSend },
};
#endif
#endif

/* the updater's state, in one block as Sony's image has it (updater.lk) */
unsigned char updMode;		/* updModeChange's */
unsigned char updReset;		/* started from the reset vector (main), not by the application */
unsigned char updVersion[4];	/* the running application's version */
char updBuild[12];		/* and its build time, digits only */
unsigned char updImageChecked;		/* 0x1184 found the image's digest right */
unsigned char updProgrammed;
#if SOURCE_0103 || SOURCE_0102
/* the PS TV's and 0x00801000's: the segment decrypted into the application's configuration
   bank buffer (flash.c's configBuffer), which configFlashWrite programs */
unsigned int updSegment;
unsigned char *updPlain;
#else
unsigned char updSegment;
unsigned char updPlain[0x400];		/* the segment decrypted */
#endif
unsigned char updCipher[0x400];
unsigned char updReceived[UPD_SEGMENTS];
SHA1Context updSha;
unsigned char updHash[SHA1HashSize];
unsigned long updShaW[SHA1WordsSize];
unsigned char updShaBlock[SHA1BlockSize];
unsigned long updRoundKeys[44];		/* AES-128: (nr + 1) * nb words */
unsigned char updIv[AES_BLOCK_SIZE];
unsigned long updLoops;		/* the main loop's rounds */
union UpdEvents updEvents;
unsigned int buttonPowerHeld;	/* the polls P11.5 has been held low */
unsigned int buttonPsHeld;	/* and P4.6 */
unsigned long buttonPolls;
unsigned int buttonShortTime;	/* buttonPoll's times, in polls */
unsigned int buttonHoldTime1;
unsigned int buttonHoldTime2;
struct AesKey updKey;
union UpdInput updInput;
unsigned char updProgress;
#if FW_SINCE(0x0100060D)
unsigned char updMultiCn;
#endif
#if !UPD_0127	/* the IRS-1001 boards' factory updater logs nothing */
char logBuffer[0x80];		/* logPrintf's */
#endif

unsigned char updaterInit(void)
{
	updImageChecked = 0;
	buttonPowerHeld = 0;
	buttonPsHeld = 0;
	buttonPolls = 0;
	updInput.value = 0;
	updEvents.value = 0;
	updSegment = 4;
	updLoops = 0;
#if FW_SINCE(0x0100060D)
	updMultiCn = 0xff;
#endif
#if SOURCE_0103 || SOURCE_0102
	updPlain = (unsigned char *)&configBuffer;
#endif
	return 0;
}

/* expands the update key, copies its IV and resets the image's digest */
int updaterDecryptInit(void)
{
	unsigned char result;
#if UPD_SLIM || SOURCE_0102	/* the slim updater's (and 0x00801000's) frame: seven bytes nothing reads */
	unsigned char unused[7];
#endif

	memset(updHash, 0, sizeof(updHash));
	result = (unsigned char)SHA1Reset((SHA1Context __near *)&updSha,
					  (unsigned char __near *)updShaBlock,
					  (unsigned long __near *)updShaW);
	if (result != 0)
		return 1;
	updKey.w = updRoundKeys;
	updKey.nb = 4;
	updKey.nk = 4;
	result = (unsigned char)aesKeyExpansion((const unsigned long *)updaterCryptoKey,
						(struct AesKey __near *)&updKey);
	memcpy(updIv, updaterCryptoIv, AES_BLOCK_SIZE);
	memset(updReceived, 0, sizeof(updReceived));
	updProgrammed = 0;
	updProgress = 0;
}

#if FW_SINCE(0x0100060D)
/* the fast commands (bit 7 clear), answered in the same frame */
unsigned int hostCommandFast(unsigned int command)
{
	unsigned char result;
	unsigned char i;
	unsigned char unlocked = 1;

	unlocked = handshakeUnlocked11();
	for (i = 0; i < HOST_FAST_TABLE; i++) {
		if (hostFastTable[i].command == command) {
			if (hostFastTable[i].unlocked == 0)
				unlocked = 1;
			break;
		}
	}
	if (unlocked) {
		if (i < HOST_FAST_TABLE)
			result = hostFastTable[i].handler();
		else
			result = 0x3f;
	} else {
		result = 0x3e;
		updEventSet(0x16);
	}
	return result;
}

/* a queued command (bit 7 set), from its frame; 0x14 when its handler runs from the main loop */
unsigned int hostCommandSlow(unsigned int command, struct HostSlowCommand *slow)
{
	unsigned char result;
	unsigned char i;
	unsigned char unlocked = 1;
	struct HostCommandFrame *rx;

	if (slow == NULL)
		return 10;
	if (hostLink.statusBit1)
		return (unsigned char)kermitCmdChecksumError(slow);
	rx = &hostRx;
	unlocked = handshakeUnlocked11();
	for (i = 0; i < HOST_SLOW_TABLE; i++) {
		if (hostSlowTable[i].command == command) {
			if (hostSlowTable[i].unlocked == 0)
				unlocked = 1;
			break;
		}
	}
	if (unlocked) {
		if (i < HOST_SLOW_TABLE)
			result = hostSlowTable[i].handler(rx, slow);
		else
			result = kermitCmdNoImprement(rx, slow);
	} else {
		result = kermitCmdNoService(slow);
		updEventSet(0x16);
	}
	return result;
}
#else
/* the fast commands (bit 7 clear), answered in the same frame */
unsigned char hostCommandFast(unsigned int command)
{
	unsigned char result;

	if (!handshakeUnlocked11()) {
		switch (command) {
		case 0x0000:
			result = hostCommandNull();
			break;
		case 0x0001:
			result = hostCommandErnieVersion();
			break;
		case 0x0002:
			result = hostCommandTimeStamp();
			break;
		case 0x0004:
			result = hostCommandRequests();
			break;
		case 0x0005:
			result = hostCommandHardwareInfo();
			break;
		case 0x0010:
			result = hostCommandWakeupFactor();
			break;
		case 0x0013:
			result = hostCommand0013();
			break;
		case 0x1100:
			result = hostCommandErnieDlVersion();
			break;
		default:
			result = 0x3e;
			updEventSet(0x16);
			break;
		}
		return result;
	}
	switch (command) {
	case 0x0000:
		result = hostCommandNull();
		break;
	case 0x0001:
		result = hostCommandErnieVersion();
		break;
	case 0x0002:
		result = hostCommandTimeStamp();
		break;
	case 0x0003:
		result = hostCommandSleepFactor();
		break;
	case 0x0004:
		result = hostCommandRequests();
		break;
	case 0x0005:
		result = hostCommandHardwareInfo();
		break;
	case 0x0010:
		result = hostCommandWakeupFactor();
		break;
	case 0x0011:
		result = hostCommandClock();
		break;
	case 0x0013:
		result = hostCommand0013();
		break;
	case 0x0800:
		result = hostCommandPowerStatus();
		break;
	case 0x0900:
		result = hostCommandBatteryRemainCap();
		break;
	case 0x0901:
		result = hostCommandBatteryVolt();
		break;
	case 0x0902:
		result = hostCommandBatteryLifePercent();
		break;
	case 0x1100:
		result = hostCommandErnieDlVersion();
		break;
	case 0x1101:
		result = hostCommandUpdaterProgress();
		break;
	case 0x0100:
		result = hostCommandControlsInfo();
		break;
	default:
		result = 0x3f;
		break;
	}
	return result;
}

/* a queued command (bit 7 set), from its frame; 0x14 when its handler runs from the main loop */
unsigned char hostCommandSlow(unsigned int command, struct HostSlowCommand *slow)
{
	unsigned char result;
	struct HostCommandFrame *rx;

	if (slow == NULL)
		return 10;
	if (hostLink.statusBit1)
		return (unsigned char)kermitCmdChecksumError(slow);
	rx = &hostRx;
	if (!handshakeUnlocked11()) {
		switch (command) {
		case 0x80:
			result = hostCommandSetLinkConfig(slow);
			break;
		case 0x83:
			result = hostCommandWatchdogStart(rx, slow);
			break;
		case 0x84:
			result = hostCommandWatchdogStop(rx, slow);
			break;
		case 0x85:
			result = hostCommandWatchdogKick(rx, slow);
			break;
		case 0xa0:
			result = hostCommandHandshake(rx, slow);
			break;
		case 0xc0:
			result = hostCommandTransition(rx, slow);
			break;
		default:
			result = kermitCmdNoService(slow);
			updEventSet(0x16);
			break;
		}
		return result;
	}
	switch (command) {
	case 0x80:
		result = hostCommandSetLinkConfig(slow);
		break;
	case 0x83:
		result = hostCommandWatchdogStart(rx, slow);
		break;
	case 0x84:
		result = hostCommandWatchdogStop(rx, slow);
		break;
	case 0x85:
		result = hostCommandWatchdogKick(rx, slow);
		break;
	case 0xc1:
		result = hostCommandErnieShutdown(slow);
		break;
	case 0x90:
		result = hostCommandReadScratchPad(rx, slow);
		break;
	case 0x91:
		result = hostCommandWriteScratchPad(rx, slow);
		break;
	case 0xa0:
		result = hostCommandHandshake(rx, slow);
		break;
	case 0xb2:
		result = hostCommandCtrlHostOutputViaDongle(rx, slow);
		break;
	case 0xc0:
		result = hostCommandTransition(rx, slow);
		break;
	case 0x190:
		result = UiSetMultiCnPort(rx, slow);
		break;
	case 0x888:
		result = hostCommandCtrlSdPower(rx, slow);
		break;
	case 0x889:
		result = hostCommandCtrlAccPower(rx, slow);
		break;
	case 0x891:
		result = powerCtrlLED(rx, slow);
		break;
	case 0x88f:
		result = powerCtrlDeviceReset(rx, slow);
		break;
	case 0x88e:
		result = ctrlVoltage(rx, slow);
		break;
	case 0x89b:
		result = hostCommandCtrlRMRPower(rx, slow);
		break;
	case 0x89c:
		result = hostCommandCtrlMultiCnPower(rx, slow);
		break;
	case 0x982:
		result = hostCommandBatteryGetFullCap(rx, slow);
		break;
	case 0x98a:
		result = hostCommandBatteryGetFullCap2(rx, slow);
		break;
	case 0x1080:
		result = hostCommandNvs1080(slow);
		break;
	case 0x1081:
		result = hostCommandNvsFormat(slow);
		break;
	case 0x1082:
		result = hostCommandNvsReadData(slow);
		break;
	case 0x1083:
		result = hostCommandNvsWriteData(slow);
		break;
	case 0x1180:
		result = updaterSetSegment(slow);
		break;
	case 0x1181:
		result = updaterWriteData(slow);
		break;
	case 0x1182:
		result = updaterExecProgramming(slow);
		break;
	case 0x1183:
		result = updaterReboot(slow);
		break;
	case 0x1184:
		result = updaterExecFinalize(slow);
		break;
	case 0x2080:
		result = hostCommandSerialUnlock(rx, slow);
		break;
	case 0x2081:
		result = hostCommandSerialLock(rx, slow);
		break;
	case 0x2082:
		result = hostCommandSerialRestart(rx, slow);
		break;
	case 0x2083:
		result = hostCommandSerialRead(rx, slow);
		break;
	case 0x2084:
		result = hostCommandSerialWrite(rx, slow);
		break;
	case 0x2085:
		result = hostCommandSerialWriteOrSend(rx, slow);
		break;
	default:
		result = kermitCmdNoImprement(slow);
		break;
	}
	return result;
}
#endif

int kermitCmdNoImprement(UPD_SLOW_PARAMS)
{
	slow->answer.length = 2;
	slow->answer.result = 0x3f;
	UPD_LOG(("kermitCmdNoImprement: %04Xh\r\n", slow->command));
	return 1;
}

int kermitCmdNoService(struct HostSlowCommand *slow)
{
	slow->answer.length = 2;
	slow->answer.result = 0x3e;
	UPD_LOG(("kermitCmdNoService: %04Xh\r\n", slow->command));
	return 5;
}

/* the frame's checksum was wrong */
int kermitCmdChecksumError(struct HostSlowCommand *slow)
{
	slow->answer.length = 2;
	slow->answer.result = 0x3d;
	return 2;
}

/* 0x1180: the segment whose data comes next */
int updaterSetSegment(UPD_SLOW_PARAMS)
{
	unsigned char *data;
	unsigned char error;

	data = UPD_RX->data;
	error = flSetSegment(data[0]);
	slow->answer.length = 2;
#if FW_SINCE(0x0100060D)
	slow->answer.result = error;
#else
	slow->answer.result = error == 0 ? 0 : 4;
#endif
	return 0;
}

/* 0x1181: a piece of the segment's data, at its offset */
int updaterWriteData(UPD_SLOW_PARAMS)
{
	unsigned char *data;
	unsigned int offset;

	data = UPD_RX->data;
	((unsigned char __near *)&offset)[0] = data[0];
	((unsigned char __near *)&offset)[1] = data[1];
#if FW_SINCE(0x0100060D)
	if (updImageChecked)	/* no data once 0x1184 found the image right */
		slow->answer.result = 6;
#if SOURCE_0103 || SOURCE_0102
	else if (hostLink.frameSize - 7 < data[2])	/* the PS TV's and 0x00801000's: two bytes more kept back */
#else
	else if (hostLink.frameSize - 5 < data[2])
#endif
#else
	if (hostLink.frameSize - 5 < data[2])
#endif
		slow->answer.result = 0x3c;
	else if (offset + data[2] > 0x400)
		slow->answer.result = 0x3c;
	else {
		memcpy(&updCipher[offset], &data[3], data[2]);
		slow->answer.result = 0;
	}
	slow->answer.length = 2;
	return 0;
}

/* 0x1182: programs the segment, when sum is the complement of its data's sum */
int updaterExecProgramming(UPD_SLOW_PARAMS)
{
	unsigned char *data;
	unsigned long sum;
	unsigned char result;
	unsigned char error;

	data = UPD_RX->data;
	((unsigned char __near *)&sum)[0] = data[0];
	((unsigned char __near *)&sum)[1] = data[1];
	((unsigned char __near *)&sum)[2] = data[2];
	((unsigned char __near *)&sum)[3] = data[3];
	UPD_LOG(("FlProg: block=%03d,sum=%08lX ", updSegment, sum));
	UPD_LOG(("[S"));
#if FW_SINCE(0x0100060D)
	if (updImageChecked)	/* nothing programmed once 0x1184 found the image right */
		result = 6;
	else if (sum == flChecksum()) {
#else
	if (sum == flChecksum()) {
#endif
		UPD_LOG(("D"));
		error = flDecrypt();
		UPD_LOG(("P"));
		if (error)
			result = 2;
		else {
#if SOURCE_0103 || SOURCE_0102
			/* the PS TV's and 0x00801000's: the application's flash.c programs the block */
			error = configFlashWrite((unsigned long)updSegment << 10);
			updProgrammed = 1;
#else
			error = flProg();
#endif
			switch (error) {
			case 0x00:
				result = 0x00;
				break;
			case 0x01:
				result = 0x01;
				break;
			case 0x05:
				result = 0x05;
				break;
			case 0x10:
				result = 0x10;
				break;
			case 0x1a:
				result = 0x1a;
				break;
			case 0x1b:
				result = 0x1b;
				break;
			case 0x1c:
				result = 0x1c;
				break;
			case 0x1f:
			default:
				result = 0x20;
				break;
			}
		}
	} else {
		UPD_LOG(("FlChksum: Error %08X Block=%02d\r\n", sum, updSegment));
		result = 3;
	}
	slow->answer.length = 2;
	slow->answer.result = result;
	UPD_LOG(("]\r\n"));
	return 0;
}

/* 0x1184: the image's digest, checked from the main loop (flImageCheck) */
int updaterExecFinalize(UPD_SLOW_PARAMS)
{
#if UPD_SLIM || SOURCE_0102	/* the slim updater's (and 0x00801000's) frame: two bytes nothing reads */
	unsigned int unused;
#endif
	unsigned int i;
	unsigned int count;

	if (updImageChecked) {
		slow->answer.length = 2;
		slow->answer.result = 6;
		return 0;
	}
	if (slow->state == 0) {
#if UPD_SLIM || SOURCE_0102	/* the slim updater's (and 0x00801000's): the index cleared first */
		for (i = 0, count = 0; i < UPD_SEGMENTS; i++)
#else
		count = 0;
		for (i = 0; i < UPD_SEGMENTS; i++)
#endif
			if (updReceived[i])
				count++;
#if FW_SINCE(0x0100060D)
		if (count == 0) {	/* no segment programmed */
			slow->answer.length = 2;
			slow->answer.result = 0x24;
			return 0;
		}
#endif
#if UPD_SLIM || SOURCE_0102
		/* the slim's (and 0x00801000's): written as if segment were a byte (offsets 0, 1 and 2), so the word
		   segment is 0 and segmentDone takes the count; segmentCount is left as it was */
		((unsigned char *)&slow->hash)[0] = 0;
		((unsigned char *)&slow->hash)[1] = 0;
		((unsigned char *)&slow->hash)[2] = count;
#else
		slow->hash.segment = 0;
		slow->hash.segmentDone = 0;
		slow->hash.segmentCount = count;
#endif
		slow->handler = flImageCheck;
		slow->state = 1;
		memcpy(&slow->frame, &hostRx, sizeof(slow->frame));
		updProgress = 0;
	}
	return 0x14;
}

/* 0x1183: run mode 0x72ba reboots, 0x9a54 is taken */
int updaterReboot(UPD_SLOW_PARAMS)
{
	unsigned char *data;

	data = UPD_RX->data;
	slow->answer.result = 9;
	if (data[0] == 0xba && data[1] == 0x72) {
		powerOff();
		flReboot();
	} else if (data[0] == 0x54 && data[1] == 0x9a)
		slow->answer.result = 0;
#if FW_SINCE(0x0100060D)
	else if (data[0] == 0x2e && data[1] == 0x15)
		slow->answer.result = 0;
#endif
	else
		slow->answer.result = 0x3c;
	slow->answer.length = 2;
	return 0;
}

#if FW_SINCE(0x0100060D)
/* 0x1185: the image's signature, taken without a check */
int updaterCheckSignature(UPD_SLOW_PARAMS)
{
	slow->answer.result = 0;
	slow->answer.length = 2;
	return 0;
}
#endif

/* 0x1100 (sceSysconGetErnieDLVersion) */
int hostCommandErnieDlVersion(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
#if SOURCE_0103
	getErnieDlVersion(answer->data);
#else
	memcpy(answer->data, APP_VERSION_INFO->dlVersion, 4);
#endif
	answer->result = 0;
	return 0;
}

/* 0x1101: the image check's progress in percent */
int hostCommandUpdaterProgress(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
	answer->data[0] = updProgress;
	answer->data[1] = 0;
	answer->data[2] = 0;
	answer->data[3] = 0;
	answer->result = 0;
	return 0;
}

/* 0x0000 */
int hostCommandNull(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 2;
	answer->result = 0;
	return 0;
}

/* 0x0001 (sceSysconGetErnieVersion): the application's */
int hostCommandErnieVersion(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
#if SOURCE_0103
	getErnieVersion(answer->data);
#else
	memcpy(answer->data, updVersion, 4);
#endif
	answer->result = 0;
	return 0;
}

/* 0x0002 (sceSysconGetTimeStamp): the application's build, as 12 digits */
int hostCommandTimeStamp(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 14;
#if SOURCE_0103
	getTimeStamp(answer->data);
#else
	memcpy(answer->data, updBuild, 12);
#endif
	answer->result = 0;
	return 0;
}

/* 0x0003 (sceSysconGetSleepFactor) */
int hostCommandSleepFactor(void)
{
	struct HostAnswerFrame *answer;
	unsigned long factor;

	answer = &hostTx;
	answer->length = 6;
	factor = sleepFactorGet();
	answer->data[0] = ((unsigned char __near *)&factor)[0];
	answer->data[1] = ((unsigned char __near *)&factor)[1];
	answer->data[2] = ((unsigned char __near *)&factor)[2];
	answer->data[3] = ((unsigned char __near *)&factor)[3];
	answer->result = 0;
	sleepFactorAcknowledge();
	return 0;
}

/* 0x0004: the sleep factor, then the slow commands queued (bit 15: not run yet) */
int hostCommandRequests(void)
{
	struct HostAnswerFrame *answer;
#if BOARD_USS1001 && SOURCE_0104	/* the slim's 0x0105: byte counters, as host.c's */
	unsigned char i;
	unsigned char n;
#else
	int i;
	unsigned int n;
#endif
	unsigned int command;
	unsigned long factor;

	answer = &hostTx;
	factor = sleepFactorGet();
	answer->data[0] = ((unsigned char __near *)&factor)[0];
	answer->data[1] = ((unsigned char __near *)&factor)[1];
	answer->data[2] = ((unsigned char __near *)&factor)[2];
	answer->data[3] = ((unsigned char __near *)&factor)[3];
	answer->length = 6;
	answer->result = 0;
	sleepFactorAcknowledge();
	n = 4;
	for (i = 0; i < HOST_SLOW_COMMANDS; i++) {
		command = hostSlowCommands[i].command;
		if (command != 0) {
			if (hostSlowCommands[i].state == HOST_SLOW_QUEUED)
				command |= 0x8000;
			answer->data[n++] = (unsigned char)(command & 0xff);
			answer->data[n++] = (unsigned char)(command >> 8);
			answer->length += 2;
		}
	}
	return 0;
}

/* 0x0005 (sceSysconGetHardwareInfo): the application's */
int hostCommandHardwareInfo(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
#if SOURCE_0103
	getHardwareInfo(answer->data);
#else
	answer->data[0] = APP_VERSION_INFO->hardwareInfo[0];
	answer->data[1] = APP_VERSION_INFO->hardwareInfo[1];
	answer->data[2] = APP_VERSION_INFO->hardwareInfo[2];
	answer->data[3] = APP_VERSION_INFO->hardwareInfo[3];
#endif
	answer->result = 0;
	return 0;
}

#if SOURCE_0103
/* 0x0006: the hardware info 2 (version.c) */
int hostCommand0006(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 18;
	getHardwareInfo2(answer->data);
	answer->result = 0;
	return 0;
}
#endif

/* 0x0010 (sceSysconGetWakeupFactor): none */
int hostCommandWakeupFactor(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 4;
	answer->data[0] = 0;
	answer->data[1] = 0;
	answer->result = 0;
	return 0;
}

/* 0x0011 (sceSysconGetClock) */
int hostCommandClock(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
	answer->data[0] = ((unsigned char __far *)&keepRam.clock)[0];
	answer->data[1] = ((unsigned char __far *)&keepRam.clock)[1];
	answer->data[2] = ((unsigned char __far *)&keepRam.clock)[2];
	answer->data[3] = ((unsigned char __far *)&keepRam.clock)[3];
	answer->result = 0;
	return 0;
}

#if SOURCE_0103 || UPD_0127	/* and the factory's */
/* 0x0012: the alarm, always none (0xffffffff), and its mode with link level 1 */
int hostCommandAlarm(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->data[0] = 0xff;
	answer->data[1] = 0xff;
	answer->data[2] = 0xff;
	answer->data[3] = 0xff;
	if (hostLink.config.level == 1) {
		answer->data[4] = 0;
		answer->length = 7;
	} else
		answer->length = 6;
	answer->result = 0;
	return 0;
}
#endif

/* 0x0013: the host's watchdog's setting */
int hostCommand0013(void)
{
	struct HostAnswerFrame *answer;
	union Watchdog setting;

	answer = &hostTx;
	watchdogGet(&setting);
	answer->length = 4;
	answer->data[0] = setting.bytes.timeout;
	answer->data[1] = setting.bytes.mode;
	answer->result = 0;
	return 0;
}

#if SOURCE_0103 || UPD_0127	/* and the factory's */
/* 0x0015: what the settings say of the off state (sleepfactor.c) */
int hostCommand0015(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	sleepFactorGetOffInfo(answer->data);
	answer->length = 6;
	answer->result = 0;
	return 0;
}
#endif

#if SOURCE_0103 || SOURCE_0102

/* 0x0100 (sceSysconGetControlsInfo): the PS TV's, only P4.6 */
int hostCommandControlsInfo(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
#if SOURCE_0102	/* 0x00801000's: the slim's buttons, the constants first */
	answer->data[0] = P8;
	answer->data[1] = (0x5f & P7) | 0xa0;
	answer->data[2] = (3 & P5) | 0xfc;
#elif UPD_SLIM	/* the slim's buttons, as buttonPoll reads them */
	answer->data[0] = P8;
	answer->data[1] = P7 & 0x5f | 0xa0;
	answer->data[2] = P5 & 3 | 0xfc;
#else
	answer->data[0] = 0xff;
	answer->data[1] = !P4.6 ? (unsigned char)0xbf : (unsigned char)0xff;
	answer->data[2] = 0xff;
#endif
	answer->data[3] = 0x74;
	answer->result = 0;
	return 0;
}
#else
/* 0x0100 (sceSysconGetControlsInfo): the buttons, as controlsReadButtons in the application */
int hostCommandControlsInfo(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
	answer->data[0] = P8;
	answer->data[1] = (0x0f & P5) | ((!P11.5 ? (unsigned char)0xef : (unsigned char)0xff) &
					 (!P4.6 ? (unsigned char)0xbf : (unsigned char)0xff) & 0xf0);
	answer->data[2] = (P11 >> 2 & 3) | 0xfc;
	answer->data[3] = 0x74;
	answer->result = 0;
	return 0;
}
#endif

#if FW_SINCE(0x0100060D)
/* 0x0103: the multi connector, what is there (updMultiCn) and its output */
int hostCommandMultiCnInfo(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
	answer->data[0] = (unsigned char)(input1Bit5Active() ? 0x80 : 0);
	answer->data[1] = updMultiCn;
	answer->data[2] = boardGetMultiCnOutput();
	answer->data[3] = 0;
	answer->result = 0;
	return 0;
}
#endif

#if SOURCE_0103
/* 0x0130: none */
int hostCommand0130(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 6;
	answer->data[0] = 0;
#if UPD_SLIM	/* the slim's: the multi connector's state and output */
	answer->data[1] = updMultiCn;
	switch (boardGetMultiCnOutput()) {
	case 0:
		answer->data[2] = 0;
		break;
	case 1:
		answer->data[2] = 1;
		break;
	case 2:
		answer->data[2] = 2;
		break;
	case 3:
		answer->data[2] = 3;
		break;
	default:
		answer->data[2] = 0xff;
		break;
	}
#else
	answer->data[1] = 0;
	answer->data[2] = 0;
#endif
	answer->data[3] = 0;
	answer->result = 0;
	return 0;
}
#endif

#if SOURCE_0104
/* 0x0131: one zero byte (the application's, inputreq.c) */
int hostCommand0131(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 3;
	answer->data[0] = 0;
	answer->result = 0;
	return 0;
}
#endif

/* a slow command's answer, its address taken from its first field (as Sony's code does) */
#define SLOW_ANSWER(slow)	((struct HostAnswerFrame *)&(slow)->answer.status)

/* 0x0080: the link's settings, the frame size by the first byte */
#if FW_SINCE(0x0100060D)
int hostCommandSetLinkConfig(UPD_SLOW_PARAMS)
{
	union {
		unsigned int	value;
		struct UpdHostLinkConfig config;
	} word;
	unsigned char *data;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	data = rx->data;
	word.value = (unsigned int)data[1] << 8 | data[0];
	answer->result = 0x20;
	answer->length = 2;
	if (hostRx.length == 3) {
		if (word.config.level >= 2)
			return 0;
		switch (word.config.size) {
		case 0:
			answer->result = 0;
			hostLink.config = word.config;
			hostLink.frameSize = 0x20;
			break;
		case 1:
			answer->result = 0;
			hostLink.config = word.config;
			hostLink.frameSize = 0x40;
			break;
		case 2:
			answer->result = 0;
			hostLink.config = word.config;
			hostLink.frameSize = 0x80;
			break;
		}
	}
	return 0;
}

#if SOURCE_0103 || UPD_0127	/* and the factory's */
/* 0x0081 (sceSysconSetClock) */
int hostCommandSetClock(UPD_SLOW_PARAMS)
{
	struct UpdClockData data;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	data = *(struct UpdClockData *)rx->data;
	if (hostRx.length == 5) {
		setClock(data.clock);
		answer->result = 0;
	} else
		answer->result = 0x3b;
	answer->length = 2;
	return 0;
}

/* 0x0082 (the alarm): only none taken */
int hostCommandSetAlarm(UPD_SLOW_PARAMS)
{
	struct UpdAlarmData data;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	data = *(struct UpdAlarmData *)rx->data;
	switch (rx->length) {
	case 5:
	case 6:
		if (data.alarm == 0xffffffffUL)
			answer->result = 0;
		else
			answer->result = 0x3c;
		break;
	default:
		answer->result = 0x3b;
		break;
	}
	answer->length = 2;
	return 0;
}
#endif
#else
int hostCommandSetLinkConfig(struct HostSlowCommand *slow)
{
	unsigned int value;
	unsigned char *data;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	data = hostRx.data;
	value = (unsigned int)data[1] << 8 | data[0];
	answer->result = 0x20;
	answer->length = 2;
	if (hostRx.length == 3) {
		switch (value) {
		case 0:
			answer->result = 0;
			hostLink.frameSize = 0x20;
			break;
		case 1:
			answer->result = 0;
			hostLink.frameSize = 0x40;
			break;
		case 2:
			answer->result = 0;
			hostLink.frameSize = 0x80;
			break;
		}
	}
	return 0;
}
#endif

/* 0x0090 (sceSysconReadScratchPad) */
int hostCommandReadScratchPad(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	struct ScratchPadRange range;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	range = *(struct ScratchPadRange *)rx->data;
	answer->length = 2;
	answer->result = 2;
	if (rx->length == 4) {
		if (scratchPadRead(range.offset, range.size, answer->data) == 0) {
			answer->length += range.size;
			answer->result = 0;
		}
	} else
		answer->result = 0x3b;
	return 0;
}

/* 0x0091 (sceSysconWriteScratchPad) */
int hostCommandWriteScratchPad(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	struct ScratchPadRange range;
	struct HostAnswerFrame *answer;
	unsigned char *data;

	answer = SLOW_ANSWER(slow);
	range = *(struct ScratchPadRange *)rx->data;
	data = &rx->data[3];
	answer->length = 2;
	answer->result = 2;
	if (rx->length >= 5) {
		if (scratchPadWrite(range.offset, range.size, data) == 0)
			answer->result = 0;
	} else
		answer->result = 0x3b;
	return 0;
}

/* 0x0083: the host's watchdog set and started */
int hostCommandWatchdogStart(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	union Watchdog *setting;
	unsigned char result;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	setting = (union Watchdog *)rx->data;
	watchdogSet(setting);
	result = watchdogStart();
	answer->length = 2;
	answer->result = result;
	return 0;
}

/* 0x0084: and stopped */
int hostCommandWatchdogStop(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char result;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	result = watchdogStop();
	answer->length = 2;
	answer->result = result;
	return 0;
}

/* 0x0085: and kicked */
int hostCommandWatchdogKick(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char result;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	result = watchdogKick();
	answer->length = 2;
	answer->result = result;
	return 0;
}

/* 0x00a0: the host's 0x28 bytes go to the handshake, which answers in their place */
int hostCommandHandshake(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	struct HostAnswerFrame *answer;
	unsigned char buf[0x28];
	unsigned char error;

	answer = SLOW_ANSWER(slow);
	memcpy(buf, rx->data, sizeof(buf));
	error = handshakeCommand(buf);
	memcpy(answer->data, buf, sizeof(buf));
	answer->length = 0x2a;
	if (error == 0)
		answer->result = 0;
	else
		answer->result = 0x10;
	return 0;
}

#if SOURCE_0103
/* the PS TV's multi connector: the dongle's lines on (2) and off (3), as the application's */
unsigned char dongleOutputOn(void)
{
	return boardSetMultiCnOutput(2);
}

unsigned char dongleOutputOff(void)
{
	return boardSetMultiCnOutput(3);
}

/* 0x00b2 (sceSysconCtrlHostOutputViaDongle) */
int hostCommandCtrlHostOutputViaDongle(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	if (rx->length == 2) {
		if (!boardMultiCnIsDongle())
			answer->result = 4;
		else if (rx->data[0] == 0)
			answer->result = dongleOutputOff();
		else if (serialGetState() != 0 && serialGetState() != 1)
			answer->result = 5;
		else
			answer->result = dongleOutputOn();
	} else
		answer->result = 0x3b;
	answer->length = 2;
	return 0;
}
#else
/* 0x00b2 (sceSysconCtrlHostOutputViaDongle) */
int hostCommandCtrlHostOutputViaDongle(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	struct HostAnswerFrame *answer;
	unsigned char result;

	answer = SLOW_ANSWER(slow);
	if (rx->length == 2) {
		if (!boardMultiCnIsDongle())
			answer->result = 4;
		else if (rx->data[0] == 0) {
			boardSetMultiCnOutput(BOARD_MULTICN_HOST);
			result = powerMultiCnOff();
			answer->result = result;
		} else if (serialGetState() != 0 && serialGetState() != 1)
			answer->result = 5;
		else {
			boardSetMultiCnOutput(BOARD_MULTICN_DONGLE);
			result = powerMultiCnOn();
			answer->result = result;
		}
	} else
		answer->result = 0x3b;
	answer->length = 2;
	return 0;
}
#endif

/* 0x00c0: a transition; only 0 (event 0x1e) */
int hostCommandTransition(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char *data;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	data = rx->data;
	answer->length = 2;
	if (data[0] == 0) {
		updEventSet(0x1e);
		answer->result = 0;
	} else
		answer->result = 0x3e;
	return 0;
}

/* 0x00c1 (sceSysconErnieShutdown): 0 events 0x1f, 1 event 0x20 */
int hostCommandErnieShutdown(UPD_SLOW_PARAMS)
{
	unsigned char *data;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	data = UPD_RX->data;
	answer->result = 6;
	answer->length = 2;
	if (hostRx.length == 2) {
		if (data[0] == 0) {
			answer->result = 0;
			updEventSet(0x1f);
		} else if (data[0] == 1) {
			answer->result = 0;
			updEventSet(0x20);
		} else
			answer->result = 0x3c;
	}
	return 0;
}

#if FW_SINCE(0x0100060D)
/* 0x00d0: the handshake before the SNVS; its 0x28 bytes are answered back */
int hostCommandSnvsHandshake(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char result;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	if (hostRx.length == 0x29) {
		memcpy(answer->data, rx->data, 0x28);
		result = snvsHandshake(answer->data);
		if (result != 0)
			result = 0x12;
		answer->result = result;
		answer->length = 0x2a;
	} else {
		answer->result = 2;
		answer->length = 2;
	}
	return 0;
}

int hostCommandSnvs00D1(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char result;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	result = snvsLock(answer->data);
	answer->result = result;
	answer->length = 2;
	return 0;
}

/* 0x00d2 (sceSysconSnvsReadData) */
int hostCommandSnvsRead(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char result;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	if (snvsUnlocked() == 0) {
		answer->result = 0x11;
		answer->length = 2;
	} else {
		result = snvsRead(rx->data, answer->data);
		answer->result = result;
		answer->length = 0x32;
	}
	return 0;
}

/* 0x00d3 (sceSysconSnvsWriteData) */
int hostCommandSnvsWrite(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char result;
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	if (snvsUnlocked() == 0) {
		answer->result = 0x11;
		answer->length = 2;
	} else {
		result = snvsWrite(rx->data, answer->data);
		answer->result = result;
		answer->length = 0x12;
	}
	return 0;
}
#endif

/* 0x0190: the multi connector's output */
#if SOURCE_0103
/* 0x0190: the PS TV's multi connector, 0 the dongle's lines, 1 the host's, any other off */
int UiSetMultiCnPort(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 3) {
		switch (rx->data[0]) {
		case 0:
			error = boardSetMultiCnOutput(3);
			break;
		case 1:
			error = boardSetMultiCnOutput(2);
			break;
		default:
			error = boardSetMultiCnOutput(0xff);
			break;
		}
		if (error)
			slow->answer.result = 0x3c;
		else
			slow->answer.result = 0;
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}

#if UPD_SLIM
/* 0x01b0, the slim's: the multi connector's output, 0 and 1 set, 2 the dongle's lines on (in
   serial state 0 or 1), 3 off */
int hostCommand01B0(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	if (rx->length == 3) {
		switch (rx->data[0]) {
		case 0:
			boardSetMultiCnOutput(0);
			slow->answer.result = 0;
			break;
		case 1:
			boardSetMultiCnOutput(1);
			slow->answer.result = 0;
			break;
		case 2:
			if (boardMultiCnIsDongle()) {
				if (serialGetState() != 0 && serialGetState() != 1)
					slow->answer.result = 5;
				else
					slow->answer.result = dongleOutputOn();
			} else
				slow->answer.result = 4;
			break;
		case 3:
			if (boardMultiCnIsDongle())
				slow->answer.result = dongleOutputOff();
			else
				slow->answer.result = 4;
			break;
		default:
			slow->answer.result = 0x3c;
			break;
		}
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}
#else
/* 0x01b0: taken, nothing done */
int hostCommand01B0(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	slow->answer.result = 0;
	slow->answer.length = 2;
	return 0;
}
#endif
#else
int UiSetMultiCnPort(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 3) {
		error = boardSetMultiCnOutput(rx->data[0]);
		if (error)
			slow->answer.result = 0x3c;
		else
			slow->answer.result = 0;
	} else
		slow->answer.result = 0x3b;
	UPD_LOG((" UiSetMultiCnPort(%02X): %x\r\n", rx->data[0], error));
	slow->answer.length = 2;
	return 0;
}
#endif

/* 0x088a (sceSysconCtrlWirelessPower), which the dispatch does not take */
int hostCommandCtrlWirelessPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0]) {
			error = powerOnWlan();
			UPD_LOG((" powerOnWlan:%d\r\n", error));
		} else {
			error = powerOffWlan();
			UPD_LOG((" powerOffWlan:%d\r\n", error));
		}
		slow->answer.result = error == 0 ? 0 : 1;
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}

/* 0x088f (sceSysconCtrlDeviceReset): data[1] the devices, data[0] their reset line */
int powerCtrlDeviceReset(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	if (rx->length == 3) {
		UPD_LOG((" powerCtrlDeviceReset(%02X,%02X)\r\n", rx->data[0], rx->data[1]));
#if SOURCE_0102
		/* 0x00801000's: the slim's lines, bit 1 on P6.3 */
		if (rx->data[1] & 0x02)
			P6.3 = rx->data[0];
		if (rx->data[1] & 0x04)
			P4.2 = rx->data[0];
		if (rx->data[1] & 0x08)
			P4.1 = rx->data[0];
		if (rx->data[1] & 0x10)
			P0.5 = rx->data[0];
#elif BOARD_USS1001
		/* the slim's lines */
#if SOURCE_0104	/* 0x0105: none for bit 1 */
		if (rx->data[1] & 0x02) {
		}
#else
		if (rx->data[1] & 0x02)
			P6.5 = rx->data[0];
#endif
		if (rx->data[1] & 0x04)
			P4.2 = rx->data[0];
		if (rx->data[1] & 0x08)
			P4.1 = rx->data[0];
		if (rx->data[1] & 0x10)
			P0.5 = rx->data[0];
#elif SOURCE_0103
		/* the PS TV has none of the three: its stand-in */
		if (rx->data[1] & 0x02)
			boardDummyPin = rx->data[0];
		if (rx->data[1] & 0x04)
			boardDummyPin = rx->data[0];
		if (rx->data[1] & 0x08)
			boardDummyPin = rx->data[0];
#else
		if (rx->data[1] & 0x02)
			P6.3 = rx->data[0];
		if (rx->data[1] & 0x04)
			P0.5 = rx->data[0];
		if (rx->data[1] & 0x08)
			P0.6 = rx->data[0];
#endif
#if !BOARD_USS1001 && !SOURCE_0102
		if (rx->data[1] & 0x10)
			P13.1 = rx->data[0];
#endif
		slow->answer.result = 0;
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}

/* 0x088e (sceSysconCtrlVoltage): regulator DD1-DD4 to a level below 0x40, trimmed */
int ctrlVoltage(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char result;
	unsigned char regulator;
	unsigned char level;
	unsigned char trim;

	if (rx->length == 3) {
		switch (rx->data[0]) {
		case 1:
			regulator = 0x81;
			UPD_LOG(("[pwr] Kr->Er CtrlVoltage DD1:%02x\r\n", rx->data[1]));
			break;
		case 2:
			regulator = 0x82;
			UPD_LOG(("[pwr] Kr->Er CtrlVoltage DD2:%02x\r\n", rx->data[1]));
			break;
		case 3:
			regulator = 0x83;
			UPD_LOG(("[pwr] Kr->Er CtrlVoltage DD3:%02x\r\n", rx->data[1]));
			break;
		case 4:
			regulator = 0x84;
			UPD_LOG(("[pwr] Kr->Er CtrlVoltage DD4:%02x\r\n", rx->data[1]));
			break;
		default:
			/* the result is not answered: the answer's stays */
			result = 3;
			goto done;
		}
#if BOARD_USS1001 || SOURCE_0102
		/* the slim's (and 0x00801000's), as the application's: 0x3c-0x7b */
		if (rx->data[1] < 0x3c || rx->data[1] >= 0x7c) {
#elif SOURCE_0103
		/* the PS TV's, as the application's: the level tested against a lowest of 0 too */
		if (rx->data[1] < 0 || rx->data[1] >= 0x40) {
#else
		if (rx->data[1] >= 0x40) {
#endif
			UPD_LOG(("[pwr] ctrlVoltage: error %02x,%02x\r\n", rx->data[0], rx->data[1]));
			slow->answer.result = 3;
		} else {
#if BOARD_DOL1001
			/* DOL-1001's: the resume's trims */
			if (regulator == 0x84)
				trim = configGet()->resumeTrim84;
			else
				trim = configGet()->resumeTrim;
#else
			trim = configGet()->voltageTrim;
#if BOARD_USS1001 && SOURCE_0104
			/* the slim's 0x0105: DD4 one step above it */
			if (regulator == 0x84)
				trim++;
#endif
#endif
			level = levelTrim(rx->data[1], trim);
			UPD_LOG(("[pwr] Er->El %02x\r\n", level));
			result = powerSetVoltage(regulator, level);
			slow->answer.result = result == 0 ? 0 : 1;
		}
	} else
		slow->answer.result = 0x3b;
done:
	slow->answer.length = 2;
	return 0;
}

/* 0x0891 (sceSysconCtrlLED): data[0] 0x40-0x08 the LEDs, 0x80 on */
#if UPD_SLIM
/* the slim's: 0x40 the power LED's PWM (its brightness cleared first), then 0x20 the Elmo's LED
   register 0xa5's bit 14, kept once written */
int powerCtrlLED(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;
	unsigned int led;

	slow->answer.result = 0;
	if (rx->length == 2) {
		if (rx->data[0] & 0x40) {
			if (rx->data[0] & 0x80) {
				powerLedSetBrightness(0);
				error = powerLedSetPwm(1);
			} else
				error = powerLedSetPwm(0);
			if (error != 0) {
				slow->answer.result = powerResult(error);
				goto done;
			}
		}
		if (rx->data[0] & 0x38) {
			led = elmoLed;
			if (rx->data[0] & 0x20) {
				if (rx->data[0] & 0x80)
					led |= 0x4000;
				else
					led &= ~0x4000;
			}
			elmoCommand[0] = 0xa5;
			elmoCommand[1] = ((unsigned char *)&led)[1];
			elmoCommand[2] = (unsigned char)led;
			error = elmoWrite(elmoCommand, 3);
			if (error == 0)
				elmoLed = led;
			slow->answer.result = powerResult(error);
		}
	} else
		slow->answer.result = 0x3b;
done:
	slow->answer.length = 2;
	return 0;
}
#elif SOURCE_0103
/* the PS TV's: taken, nothing set */
int powerCtrlLED(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char *data;

	slow->answer.result = 0;
	slow->answer.length = 2;
	return 0;
}
#elif FW_SINCE(0x0100060D)
int powerCtrlLED(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		/* 0x40: register 0xa6's bit 15 alone, register 0x60 cleared before it is set */
		if (rx->data[0] & 0x40) {
			if (rx->data[0] & 0x80) {
				elmoCommand[0] = 0x60;
				elmoCommand[1] = 0;
				elmoCommand[2] = 0;
				elmoWrite(elmoCommand, 3);
				elmoRegA6 |= 0x8000;
			} else
				elmoRegA6 &= ~0x8000;
			elmoCommand[0] = 0xa6;
			elmoCommand[1] = ((unsigned char *)&elmoRegA6)[1];
			elmoCommand[2] = (unsigned char)elmoRegA6;
			error = elmoWrite(elmoCommand, 3);
			slow->answer.result = powerResult(error);
			goto done;
		}
		/* the others: register 0xa5's bits */
		if (rx->data[0] & 0x20) {
			if (rx->data[0] & 0x80)
				elmoLed |= 0x4000;
			else
				elmoLed &= ~0x4000;
		}
#if !SOURCE_0102	/* 0x00801000's: the 0x20 LED alone */
		if (rx->data[0] & 0x10) {
			if (rx->data[0] & 0x80)
				elmoLed |= 0x2000;
			else
				elmoLed &= ~0x2000;
		}
		if (rx->data[0] & 0x08) {
			if (rx->data[0] & 0x80)
				elmoLed |= 0x1000;
			else
				elmoLed &= ~0x1000;
		}
#endif
		elmoCommand[0] = 0xa5;
		elmoCommand[1] = ((unsigned char *)&elmoLed)[1];
		elmoCommand[2] = (unsigned char)elmoLed;
		error = elmoWrite(elmoCommand, 3);
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
done:
	slow->answer.length = 2;
	return 0;
}
#else
int powerCtrlLED(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0] & 0x40) {
			if (rx->data[0] & 0x80)
				elmoLed |= 0x8000;
			else
				elmoLed &= ~0x8000;
		}
		if (rx->data[0] & 0x20) {
			if (rx->data[0] & 0x80)
				elmoLed |= 0x4000;
			else
				elmoLed &= ~0x4000;
		}
		if (rx->data[0] & 0x10) {
			if (rx->data[0] & 0x80)
				elmoLed |= 0x2000;
			else
				elmoLed &= ~0x2000;
		}
		if (rx->data[0] & 0x08) {
			if (rx->data[0] & 0x80)
				elmoLed |= 0x1000;
			else
				elmoLed &= ~0x1000;
		}
		elmoCommand[0] = 0xa5;
		elmoCommand[1] = ((unsigned char *)&elmoLed)[1];
		elmoCommand[2] = (unsigned char)elmoLed;
		error = elmoWrite(elmoCommand, 3);
		slow->answer.result = powerResult(error);
		UPD_LOG((" powerCtrlLED(%02X) : %x\r\n", rx->data[0], error));
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}
#endif

#if SOURCE_0103 || UPD_0127
/* 0x0886: HDMI CEC's power, data[0] on or off */
#if (UPD_SLIM && !SOURCE_0104) || UPD_0127
/* the slim's 0x0103 and the IRS-1001 boards' factory updater's: taken, nothing set */
int hostCommandCtrlHdmiCecPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char __near *data;

	slow->answer.result = 0;
	slow->answer.length = 2;
	return 0;
}
#else
int hostCommandCtrlHdmiCecPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0])
			error = powerHdmiCecOn();
		else
			error = powerHdmiCecOff();
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}
#endif
#endif

/* 0x0888 (sceSysconCtrlSdPower): data[0] on or off */
int hostCommandCtrlSdPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0])
			error = powerSdOn();
		else
			error = powerSdOff();
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}

/* 0x0889 (sceSysconCtrlAccPower): data[0] on or off */
int hostCommandCtrlAccPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0])
			error = powerAccOn();
		else
			error = powerAccOff();
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}

/* 0x089b (sceSysconCtrlRMRPower): data[0] on or off */
int hostCommandCtrlRMRPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0])
			error = powerRmrOn();
		else
			error = powerRmrOff();
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}

/* 0x089c (sceSysconCtrlMultiCnPower): data[0] on or off */
int hostCommandCtrlMultiCnPower(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0])
			error = powerMultiCnOn();
		else
			error = powerMultiCnOff();
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}

#if FW_SINCE(0x0100060D)
/* the charge LED through the Cookie's register 3: data[0] 0 off, 1 the Cookie's, 2 on (no
   command of the table runs it) */
#if SOURCE_0103 && !UPD_SLIM
/* the PS TV's: taken, nothing set */
int hostCommandCtrlChargeLed(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	slow->answer.result = 0;
	slow->answer.length = 2;
	return 0;
}
#else
int hostCommandCtrlChargeLed(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 2) {
		if (rx->data[0] == 0) {
			cookieCtrlReg3Mode(1);
			error = cookieCtrlReg3Bit2(0);
		} else if (rx->data[0] == 1) {
			error = cookieCtrlReg3Mode(0);
		} else if (rx->data[0] == 2) {
			cookieCtrlReg3Mode(1);
			error = cookieCtrlReg3Bit2(1);
		}
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}
#endif
#endif

/* 0x0800 (sceSysconGetPowerStatus) */
int hostCommandPowerStatus(void)
{
	struct HostAnswerFrame *answer;
#if BOARD_USS1001 && SOURCE_0104
	union PowerStatus status;
#endif

	answer = &hostTx;
#if BOARD_USS1001 && SOURCE_0104
	/* the slim's 0x0105: from a copy */
	status.value = powerStatus.value;
	answer->length = 6;
	answer->data[0] = status.byte[0];
	answer->data[1] = status.byte[1];
	answer->data[2] = status.byte[2];
	answer->data[3] = status.byte[3];
#elif SOURCE_0103 || SOURCE_0102
	answer->length = 6;		/* the PS TV's (and 0x00801000's): four bytes */
	answer->data[0] = powerStatus.byte[0];
	answer->data[1] = powerStatus.byte[1];
	answer->data[2] = powerStatus.byte[2];
	answer->data[3] = powerStatus.byte[3];
#else
	answer->length = 4;
	answer->data[0] = powerStatus.byte[0];
	answer->data[1] = powerStatus.byte[1];
#endif
	answer->result = 0;
	return 0;
}

#if SOURCE_0103
/* 0x0806: bit 0 P7.4 low */
int hostCommand0806(void)
{
	struct HostAnswerFrame *answer;
	unsigned char value;

	answer = &hostTx;
	value = 0;
	answer->length = 3;
#if UPD_SLIM	/* the slim's: no line, refused (0x3f) */
	answer->result = 0x3f;
#else
	if (!P7.4)
		value |= 1;
	answer->result = 0;
#endif
	answer->data[0] = value;
	return 0;
}

/* 0x0820: the power LED's host blink ended */
int hostCommand0820(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
#if BOARD_USS1001
	/* the slim's power LED flags: the host's blink */
	powerLedClearFlags(POWER_LED_FLAG_HOST_BLINK);
#else
	POWER_LED_END(POWER_LED_MODE_HOST_BLINK, POWER_LED_EVENT_HOST_BLINK_END);
#endif
	answer->length = 2;
	answer->result = 0;
	return 0;
}

/* 0x0821 and 0x0822: the power LED's host blink, by blink 0 or 1 */
int hostCommand0821(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	powerLedLoadBlink(0);
#if BOARD_USS1001
	powerLedSetFlags(POWER_LED_FLAG_HOST_BLINK);
#else
	POWER_LED_START(POWER_LED_MODE_HOST_BLINK, POWER_LED_EVENT_HOST_BLINK);
#endif
	answer->length = 2;
	answer->result = 0;
	return 0;
}

int hostCommand0822(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	powerLedLoadBlink(1);
#if BOARD_USS1001
	powerLedSetFlags(POWER_LED_FLAG_HOST_BLINK);
#else
	POWER_LED_START(POWER_LED_MODE_HOST_BLINK, POWER_LED_EVENT_HOST_BLINK);
#endif
	answer->length = 2;
	answer->result = 0;
	return 0;
}

#endif

#if SOURCE_0103 || UPD_0127
/* 0x08c5: the USB's power, data[0] on or off (taken with a length of 1) */
#if UPD_SLIM || UPD_0127
/* the slim's and the factory's: refused (0x3e) */
int hostCommand08C5(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char __near *data;

	slow->answer.result = 0x3e;
	slow->answer.length = 2;
	return 0;
}
#else
int hostCommand08C5(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char error;

	if (rx->length == 1) {
#if BOARD_USS1001
		/* the slim's: the SD card's power */
		if (rx->data[0])
			error = powerSdOn();
		else
			error = powerSdOff();
#else
		if (rx->data[0])
			error = powerUsbOn();
		else
			error = powerUsbOff();
#endif
		slow->answer.result = powerResult(error);
	} else
		slow->answer.result = 0x3b;
	slow->answer.length = 2;
	return 0;
}
#endif
#endif

/* 0x0900 (sceSysconGetBatteryRemainCap) */
int hostCommandBatteryRemainCap(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 4;
	answer->data[0] = (unsigned char)(charge.batteryRemainCap & 0xff);
	answer->data[1] = (unsigned char)(charge.batteryRemainCap >> 8);
	answer->result = 0;
	return 0;
}

/* 0x0901 (sceSysconGetBatteryVolt) */
int hostCommandBatteryVolt(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 4;
	answer->data[0] = (unsigned char)(charge.batteryVolt & 0xff);
	answer->data[1] = (unsigned char)(charge.batteryVolt >> 8);
	answer->result = 0;
	return 0;
}

/* 0x0902 (sceSysconGetBatteryLifePercent) */
int hostCommandBatteryLifePercent(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 4;
	answer->data[0] = (unsigned char)(charge.batteryLifePercent & 0xff);
	answer->data[1] = (unsigned char)(charge.batteryLifePercent >> 8);
	answer->result = 0;
	return 0;
}

#if SOURCE_0104
/* 0x0903: the battery temperature's settings in force (the application's, powerreq.c) */
int hostCommand0903(void)
{
	struct HostAnswerFrame *answer;

	answer = &hostTx;
	answer->length = 4;
	answer->data[0] = chargeCommand0903[0];
	answer->data[1] = chargeCommand0903[1];
	answer->result = 0;
	return 0;
}
#endif

/* 0x0982: the battery's register 0x3c */
int hostCommandBatteryGetFullCap(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
#if !(BOARD_USS1001 && SOURCE_0104)
	static const unsigned char reg = 0x3c;
#endif
	unsigned char error;

	slow->answer.length = 4;
	if (rx->length == 1) {
#if BOARD_USS1001 && SOURCE_0104	/* the slim's 0x0105: battery.c's reader */
		error = batteryReadFullCap((unsigned int *)slow->answer.data);
#else
		error = batteryRead((unsigned char *)&reg, slow->answer.data, 2);
#endif
		slow->answer.result = batteryResult(error);
	} else
		slow->answer.result = 0x3b;
	return 0;
}

/* 0x098a: the battery's register 0x12 */
int hostCommandBatteryGetFullCap2(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
#if !(BOARD_USS1001 && SOURCE_0104)
	static const unsigned char reg = 0x12;
#endif
	unsigned char error;

	slow->answer.length = 4;
	if (rx->length == 1) {
#if BOARD_USS1001 && SOURCE_0104	/* the slim's 0x0105: battery.c's reader */
		error = batteryReadFullCap2((unsigned int *)slow->answer.data);
#else
		error = batteryRead((unsigned char *)&reg, slow->answer.data, 2);
#endif
		slow->answer.result = batteryResult(error);
	} else
		slow->answer.result = 0x3b;
	return 0;
}

/* 0x1080: the NVS's */
int hostCommandNvs1080(UPD_SLOW_PARAMS)
{
	unsigned char *data;

	data = UPD_RX->data;
	slow->answer.length = 2;
	slow->answer.result = 0;
	return 0;
}

/* 0x1081: formats the NVS, data[0] 0x55 */
int hostCommandNvsFormat(UPD_SLOW_PARAMS)
{
	unsigned char *data;
	unsigned char result;

	data = UPD_RX->data;
	if (data[0] == 0x55) {
		result = nvsFormat();
		slow->answer.result = result;
	} else
		slow->answer.result = 0x3c;
	slow->answer.length = 2;
	return 0;
}

/* 0x1082 (sceSysconNvsReadData): the offset, the size */
int hostCommandNvsReadData(UPD_SLOW_PARAMS)
{
	unsigned char *data;
	unsigned int offset;
	unsigned char result;

	if (hostRx.length != 4) {
		slow->answer.length = 2;
		slow->answer.result = 0x3b;
		return 0;
	}
	data = UPD_RX->data;
	offset = (unsigned int)data[1] << 8 | data[0];
#if FW_SINCE(0x0100060D)
	if (offset >= nvsHostOffsetMin)
		result = nvsRead(offset, data[2], slow->answer.data, 0);
	else
		result = 0x3c;
#else
	result = nvsRead(offset, data[2], slow->answer.data, 0);
#endif
	if (result == 0) {
		slow->answer.length = data[2] + 2;
		slow->answer.result = 0;
	} else {
		slow->answer.length = 2;
		slow->answer.result = result;
	}
	return 0;
}

/* 0x1083 (sceSysconNvsWriteData): the offset, the size, the data */
int hostCommandNvsWriteData(UPD_SLOW_PARAMS)
{
	unsigned char *data;
	unsigned int offset;
	unsigned char result;

	if (hostRx.length < 5) {
		slow->answer.length = 2;
		slow->answer.result = 0x3b;
		return 0;
	}
	data = UPD_RX->data;
	offset = (unsigned int)data[1] << 8 | data[0];
#if FW_SINCE(0x0100060D)
	if (offset >= nvsHostOffsetMin)
		result = nvsWrite(offset, data[2], &data[3], 0);
	else
		result = 0x3c;
#else
	result = nvsWrite(offset, data[2], &data[3], 0);
#endif
	slow->answer.length = 2;
	slow->answer.result = result;
	return 0;
}

/* 0x2080: unlocks the serial link */
int hostCommandSerialUnlock(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char *data;		/* not used */
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	answer->length = 2;
	answer->result = serialUnlock(1);
	return 0;
}

/* 0x2081: locks it */
int hostCommandSerialLock(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	struct HostAnswerFrame *answer;

	answer = SLOW_ANSWER(slow);
	answer->length = 2;
	answer->result = serialLock(1);
	return 0;
}

/* 0x2082: restarts it, text (0) or binary (1), at speed 2 or 3 */
int hostCommandSerialRestart(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char *data;
	struct HostAnswerFrame *answer;
	unsigned char state;

	answer = SLOW_ANSWER(slow);
	data = rx->data;
	if (hostRx.length != 5) {
		slow->answer.length = 2;
		slow->answer.result = 2;
		return 0;
	}
	state = serialGetState();
	if (state != 0 && state != 1) {
		slow->answer.length = 2;
		slow->answer.result = 1;
		return 0;
	}
	if (data[0] == 0)
		serialStart(1);
	else if (data[0] == 1)
		serialStart(SERIAL_BINARY | 1);
	else {
		slow->answer.length = 2;
		slow->answer.result = 3;
		return 0;
	}
	if (data[1] == 0 || data[1] == 1) {
		answer->length = 2;
		slow->answer.result = serialReopen(data[1] += 2);
	} else {
		slow->answer.length = 2;
		slow->answer.result = 3;
	}
	return 0;
}

/* 0x2083: reads mode 1's buffer: the offset, the size */
int hostCommandSerialRead(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char *data;
	struct HostAnswerFrame *answer;
	unsigned char result;

	answer = SLOW_ANSWER(slow);
	data = rx->data;
	if (hostRx.length != 3) {
		slow->answer.length = 2;
		slow->answer.result = 2;
		return 0;
	}
	result = serial1BufferRead(data[0], data[1], slow->answer.data);
	sleepFactorSet25(0);
	if (result != 0) {
		slow->answer.length = 2;
		slow->answer.result = result;
	} else {
		slow->answer.length = data[1] + 2;
		slow->answer.result = result;
	}
	return 0;
}

/* 0x2084: writes the buffer, and sends what was written */
int hostCommandSerialWrite(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char *data;
	struct HostAnswerFrame *answer;
	unsigned char result;

	answer = SLOW_ANSWER(slow);
	data = rx->data;
	if (hostRx.length < 4) {
		slow->answer.length = 2;
		slow->answer.result = 2;
		return 0;
	}
	result = serial1BufferWrite(data[0], data[1], &data[2]);
	if (serialGetState() == SERIAL_RECEIVE) {
#if FW_SINCE(0x0100060D)
		result = serial1BufferRead(data[0], data[1], serial.buffer);
#else
		memcpy(serial.buffer, &serial1Buffer[data[0]], data[1]);
#endif
		serial.command = SERIAL_REQUEST_FRAME;
		serial.status = 0;
		serial.length = data[1];
		updEventSet(0x35);
		slow->answer.length = 2;
		slow->answer.result = 0;
	} else {
		slow->answer.length = 2;
		slow->answer.result = 5;
	}
	return 0;
}

/* 0x2085: data[0] 0 writes the buffer, 1 sends its bytes */
int hostCommandSerialWriteOrSend(struct HostCommandFrame *rx, struct HostSlowCommand *slow)
{
	unsigned char *data;
	struct HostAnswerFrame *answer;
	unsigned char result;

	answer = SLOW_ANSWER(slow);
	data = rx->data;
	if (hostRx.length < 4) {
		slow->answer.length = 2;
		slow->answer.result = 2;
		return 0;
	}
	if (data[0] == 0) {
		result = serial1BufferWrite(data[1], data[2], &data[3]);
		slow->answer.length = 2;
		slow->answer.result = result;
	} else if (data[0] == 1) {
		if (serialGetState() == SERIAL_RECEIVE) {
#if FW_SINCE(0x0100060D)
			result = serial1BufferRead(data[1], data[2], serial.buffer);
#else
			memcpy(serial.buffer, &serial1Buffer[data[1]], data[2]);
#endif
			serial.command = SERIAL_REQUEST_FRAME;
			serial.status = 0;
			serial.length = data[2];
			updEventSet(0x35);
			slow->answer.length = 2;
			slow->answer.result = 0;
		} else {
			slow->answer.length = 2;
			slow->answer.result = 5;
		}
	} else {
		slow->answer.length = 2;
		slow->answer.result = 3;
	}
	return 0;
}

/* the Elmo's and the Cookie's errors as the host's results */
unsigned char powerResult(unsigned char result)
{
	unsigned char status;

	switch (result) {
	case 0:
		status = 0;
		break;
	case 0x10:
		status = 0x21;
		break;
	case 1:
	case 2:
	case 4:
		status = 0x22;
		break;
	default:
		status = 1;
		break;
	}
	return status;
}

/* the battery's errors as the host's results */
unsigned char batteryResult(unsigned char result)
{
	unsigned char status;

	switch (result) {
	case 0:
		status = 0;
		break;
	case 0x10:
		status = 0x21;
		break;
	case 1:
	case 2:
	case 4:
		status = 0x22;
		break;
	default:
		status = 1;
		break;
	}
	return status;
}

/*
 * The update's flash module: the segment's buffers, its checksum and decryption, its
 * programming, and the image's digest. Segments 0-3 (boot cluster 0) are written to 4-7
 * (boot cluster 1), which the boot cluster swap then puts in their place; 0xe0 is written
 * to 0xd4, and 0xe1-0xed (the updater's own) are refused.
 */
#if FW_SINCE(0x0100060D)
#define FL_SEGMENT_ERROR	4
#else
#define FL_SEGMENT_ERROR	1
#endif

int flSetSegment(unsigned char segment)
{
#if FW_SINCE(0x0100060D)
	if (updImageChecked)
		return 6;
#endif
#if UPD_SLIM || SOURCE_0102
	/* the slim's (and 0x00801000's): 384 segments, the last two (0xfe, 0xff) the settings' at
	   0x5f800 */
	if (segment >= UPD_SEGMENTS)
		return FL_SEGMENT_ERROR;
	if (segment < 4)
		segment += 4;
#if SOURCE_0104	/* 0x0105: from 0xd5 on */
	if (segment >= 0xd5)
#else
	if (segment >= 0xfe)
#endif
		updSegment = (unsigned int)segment + 0x80;
	else
		updSegment = segment;
#else
	if (segment >= 0x100)
		return FL_SEGMENT_ERROR;
	if (segment == 0xe0)
#if SOURCE_0103
		segment = 0xd0;		/* the PS TV's */
#else
		segment = 0xd4;
#endif
	else if (segment > 0xe0 && segment < 0xee)
		return FL_SEGMENT_ERROR;
	if (segment < 4)
		segment += 4;
	updSegment = segment;
#endif
#if SOURCE_0103 || SOURCE_0102
	updReceived[updSegment] = 1;
	memset(updPlain, 0, 0x400);
#else
	updReceived[segment] = 1;
	memset(updPlain, 0, sizeof(updPlain));
#endif
	memset(updCipher, 0, sizeof(updCipher));
	UPD_LOG(("Segment: %d\r\n", segment));
	return 0;
}

/* the complement of the sum of the segment's ciphertext */
unsigned long flChecksum(void)
{
	unsigned long sum;
	unsigned char *data;
	unsigned int i;

	sum = 0;
	data = updCipher;
	for (i = 0; i < sizeof(updCipher); i++)
		sum += *data++;
	if (0)
		UPD_LOG(("\r\nImgChksum=%08ld\r\n", sum));
	return ~sum;
}

/*
 * 0x1184's handler, from the main loop: hashes two programmed segments a call, then checks
 * the digest, takes the image's version and swaps the boot clusters
 */
void flImageCheck(struct HostSlowCommand *slow)
{
	unsigned char *digest;
	struct HostSlowHash *hash;
	unsigned int segment;
	unsigned char count;
	unsigned char result;
#if FW_SINCE(0x0100060D)
	unsigned char updateCount;
#endif

	count = 2;
	hash = &slow->hash;
	for (segment = hash->segment; segment < UPD_SEGMENTS; segment++) {
		if (updReceived[segment]) {
			if (count-- == 0) {
				hash->segment = segment;
				return;
			}
			UPD_LOG(("SHA1 digesting(%d)\r", segment));
#if UPD_060D_FORMS
			WDTE = 0xac;
#endif
			result = SHA1Input((SHA1Context __near *)&updSha,
					   (const unsigned char *)((unsigned long)segment << 10), 0x400);
			if (result != 0) {
				UPD_LOG(("\nsha1update error%d\r\n", result));
				slow->answer.result = 8;
				goto done;
			}
			hash->segmentDone++;
			updProgress = (unsigned int)hash->segmentDone * 100 / (unsigned int)hash->segmentCount;
		}
	}
	digest = slow->frame.data;
	result = flHashCheck(digest);
	if (result == 0) {
		memcpy(updVersion, IMAGE_VERSION_INFO->version, 4);
#if SOURCE_0103
		copyTimeStamp(updBuild, (const char __far *)(IMAGE_VERSION_INFO + 1));
#else
		timeStampDigits(updBuild, (const char __far *)(IMAGE_VERSION_INFO + 1));
#endif
		if (flBootClusterSwap() == 0) {
			updImageChecked = 1;
#if FW_SINCE(0x0100060D)
			/* the syscon log's record 4 (NVS 0x09, one byte) counts the updates, to 0xff */
			result = nvsRead(0x09, 1, &updateCount, 1);
			if (result == 0 && updateCount != 0xff) {
				updateCount++;
				nvsWrite(0x09, 1, &updateCount, 1);
			}
#endif
			slow->answer.result = 0;
		} else {
			slow->answer.result = 7;
			EI();
		}
	} else
		slow->answer.result = 8;
done:
	slow->answer.length = 2;
	slow->state = HOST_SLOW_DONE;
}

/* the image's SHA-1 against digest's */
int flHashCheck(unsigned char *digest)
{
	unsigned char result;
	unsigned char hash[SHA1HashSize];

	result = 0;
	result = SHA1Result((SHA1Context __near *)&updSha, (unsigned char __near *)hash);
	if (result != 0) {
		UPD_LOG(("\nsha1result error\r\n"));
		return 2;
	}
	result = memcmp(hash, digest, SHA1HashSize);
	UPD_LOG(("\nImage HashCheck %02X %02X %02X %02X... %s\n\r", digest[0], digest[1],
		  digest[2], digest[3], result == 0 ? "OK" : "NG"));
	return result;
}

/* the segment AES-128-CBC decrypted, the IV chained from its last ciphertext block */
int flDecrypt(void)
{
	aesCbcDecrypt((const unsigned char __near *)updCipher, (unsigned char __near *)updPlain,
		      (struct AesKey __near *)&updKey, updIv, sizeof(updCipher));
	memcpy(updIv, &updCipher[sizeof(updCipher) - AES_BLOCK_SIZE], AES_BLOCK_SIZE);
	return 0;
}

/* programs the segment: erased if not blank, written 0x40 words at a time, verified */
#if !SOURCE_0103 && !SOURCE_0102
int flProg(void)
{
	unsigned char result;
	unsigned int i;
	int tries;

	tries = 1;
	FSL_Open();
	result = FSL_Init(fslDataBuffer);
	while (result == 0x1f)
		result = FSL_Init_cont(fslDataBuffer);
	result = FSL_ModeCheck();
	if (result == 0) {
		result = FSL_BlankCheck(updSegment);
		if (result == 0x1b) {
			do
				result = FSL_Erase(updSegment);
			while (result == 0x1f);
		}
		updProgrammed = 1;
		do {
			if (result == 0) {
				for (i = 0; i < 0x100; i += 0x40) {
					memcpy(fslDataBuffer, &updPlain[i << 2], 0x100);
					if (0)
						UPD_LOG(("\r\nFP FADR=%06lX SADR=%06lX\r\n",
							  ((unsigned long)updSegment << 10) + (i << 2),
							  (unsigned long)&updPlain[i << 2]));
					do
						result = FSL_Write(((unsigned long)updSegment << 10) +
								   (i << 2), 0x40);
					while (result == 0x1f);
					if (result != 0)
						goto close;
				}
				do
					result = FSL_IVerify(updSegment);
				while (result == 0x1f);
				if (tries != 0 && result == 0x1b)
					result = FSL_Erase(updSegment);
			}
		} while (tries-- != 0 && result != 0);
	}
close:
	FSL_Close();
	if (result != 0)
		UPD_LOG(("FlProg: Error=%02Xh Block=%02d\r\n", result, updSegment));
	return result;
}
#endif

/* 0x1183's reboot: an illegal instruction resets the chip */
void flReboot(void)
{
	UPD_LOG(("ErnieRebooting\r\n"));
#asm
	EXTRN	_cstart
	DB	0FFH
	BR	!!_cstart
#endasm
	while (1)
		NOP();
}

#if !SOURCE_0103 && !SOURCE_0102
/* swaps the boot clusters, so the image's cluster 1 boots */
#if FW_SINCE(0x0100060D)
unsigned char flBootClusterSwap(void)
#else
int flBootClusterSwap(void)
#endif
{
	unsigned char result;

	FSL_Open();
	result = FSL_Init(fslDataBuffer);
	if (result == 0) {
		result = FSL_ModeCheck();
		if (result == 0)
			result = fslSetSecurityFlagSwap();
	}
	FSL_Close();
	UPD_LOG(("Boot Cluster Swap %d %s\r\n", result, result == 0 ? "OK" : "NG"));
	return result;
}
#endif
