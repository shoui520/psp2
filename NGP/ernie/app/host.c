/*
 * The host link: the frames the host (the main processor) exchanges with the syscon over SPI
 * (CSI00, csi.c). Each frame starts on the host's interrupt (INTP5): the
 * first two bytes go both ways, then the host's command (its word, a length, the data and a
 * checksum) and the syscon's answer to the frame before (the link's status, a length, a
 * result, the data and a checksum). A command is handled at once from the command table, or,
 * with bit 7 of its first byte set, given to a request (hostRequests) that a task answers;
 * the host then polls the request for its answer. Task hostTask runs the frames from event
 * flag 1, and pauses the link when the host keeps it busy too long.
 */
#pragma rtos_task hostTask
#pragma rtos_interrupt INTP5 hostInterrupt
#pragma sfr
#pragma NOP
#pragma inline

#include <stddef.h>
#include <string.h>

#include "ernie.h"
#include "battery.h"
#include "bbmc.h"
#include "board.h"
#include "chip.h"
#include "command.h"
#include "config.h"
#include "configreq.h"
#include "csi.h"
#include "dma.h"
#include "dtc.h"
#include "handshake.h"
#include "host.h"
#include "inputreq.h"
#include "kernel.h"
#include "powerreq.h"
#include "sleepfactor.h"
#include "tau.h"
#include "updatereq.h"
#include "watchdog.h"

#define MIN(a, b)		((a) < (b) ? (a) : (b))

/* a frame's command word */
#define FRAME_COMMAND(frame)	(*(unsigned int *)(frame))

/* hostLink.state: an odd state waits for the end of a transfer (event flag 1, bit 0x0002) */
#define HOST_IDLE		0x02
#define HOST_START		0x04
#define HOST_HEADER		0x06
#define HOST_DATA		0x08
#define HOST_END		0x0a
#define HOST_ABORT		0x80

/* a command handler: the answer's data to out, its length to *length; returns the result */
typedef unsigned char (*HostCommandHandler)(unsigned char *out, unsigned char *length);

/* a command: its handler (type 0) or its HostStream (type 1) */
struct HostCommand {
	unsigned int	command;
	HostCommandHandler handler;
	unsigned char	type;
};



struct HostLink hostLink;

/* the pause the link takes when the host keeps it busy too long */
static struct {
	unsigned int	frameEnd;	/* TCR02 at the end of the last frame */
	unsigned int	frameStart;	/* TCR02 at the start of this one */
	unsigned int	busyTime;	/* the frames' time since the link was last idle */
#if FW_SINCE(0x01000306)
	unsigned int	busyLimit;	/* the busy time before a pause */
	unsigned int	idleLimit;	/* the idle time that clears the busy time */
	unsigned int	pause;		/* the pause, in ticks */
#endif
	unsigned char	streaming;	/* a stream's answer goes on in the next frame */
} hostThrottle;

/* before 0x01000306 the limits are fixed (later the configuration's, with these defaults) */
#if FW_SINCE(0x01000306)
#define HOST_BUSY_LIMIT		hostThrottle.busyLimit
#define HOST_IDLE_LIMIT		hostThrottle.idleLimit
#define HOST_PAUSE		hostThrottle.pause
#else
#define HOST_BUSY_LIMIT		1250L
#define HOST_IDLE_LIMIT		62
#define HOST_PAUSE		1
#endif

unsigned char hostCommandNull(unsigned char *out, unsigned char *length);
unsigned char hostCommandSleepFactor(unsigned char *out, unsigned char *length);
unsigned char hostCommandRequests(unsigned char *out, unsigned char *length);

#if BOARD_USS1001 && SOURCE_0104
/* the slim's 0x0105 (USS-1002): its revision first, ahead of the tables */
static const char hostRevision[] = "$Rev: 10808 $";
#elif !FW_SINCE(0x00080302)
/* 0x00080003's: also ahead of the tables */
static const char hostRevision[] = "$Rev: 1441 $";
#endif

/* the commands, in order: all of them, and those taken before handshakeUnlocked11 allows the rest */
static const struct HostCommand hostCommands[] = {
	{ 0x0000, hostCommandNull, 0 },
	{ 0x0001, hostCommandErnieVersion, 0 },
	{ 0x0002, hostCommandTimeStamp, 0 },
	{ 0x0003, hostCommandSleepFactor, 0 },
	{ 0x0004, hostCommandRequests, 0 },
	{ 0x0005, hostCommandHardwareInfo, 0 },
#if SOURCE_0103
	{ 0x0006, hostCommand0006, 0 },
#endif
	{ 0x0010, hostCommandWakeupFactor, 0 },
	{ 0x0011, hostCommandClock, 0 },
	{ 0x0012, hostCommandAlarm, 0 },
	{ 0x0013, hostCommand0013, 0 },	/* 0x00080504: a stub */
	{ 0x0014, hostCommandPins, 0 },
#if FW_SINCE(0x0100060B)
	{ 0x0015, hostCommand0015, 0 },
#endif
	{ 0x0100, hostCommandControlsInfo, 0 },
	{ 0x0101, hostCommandControlsAnalog, 0 },
	{ 0x0102, hostCommand0102, 0 },
	{ 0x0103, hostCommandMultiCnInfo, 0 },
#if FW_SINCE(0x00090203)	/* 0x00090009: no command for both sets of axes */
	{ 0x0104, hostCommandControlsAnalogBoth, 0 },
#endif
	{ 0x0111, hostCommandAnalog, 0 },
	{ 0x0112, hostCommand0112, 0 },
#if FW_SINCE(0x00090203)
	{ 0x0113, hostCommandAnalogBoth, 0 },
#endif
#if FW_SINCE(0x0100060B)
	{ 0x0120, hostCommand0120, 0 },
#endif
#if SOURCE_0103
	{ 0x0130, hostCommand0130, 0 },
#endif
#if SOURCE_0104
	{ 0x0131, hostCommand0131, 0 },
#endif
	{ 0x0300, (HostCommandHandler)&hostStream0300, 1 },
	{ 0x0301, (HostCommandHandler)&hostStream0301, 1 },
	{ 0x0302, (HostCommandHandler)&hostStream0302, 1 },
#if BOARD_USS1001 && SOURCE_0104
	{ 0x0303, hostCommand0303, 0 },
#endif
#if BOARD_MOTION
	{ 0x0400, (HostCommandHandler)&hostStream0400, 1 },
#endif
	{ 0x0800, hostCommandPowerStatus, 0 },
	{ 0x0801, hostCommand0801, 0 },
#if !FW_SINCE(0x0100060B)
	{ 0x0802, hostCommandBatteryRemainCapOld, 0 },
	{ 0x0803, hostCommandBatteryVoltOld, 0 },
#endif
#if SOURCE_0103
	{ 0x0804, hostCommand0804, 0 },
	{ 0x0805, hostCommand0805, 0 },
	{ 0x0806, hostCommand0806, 0 },
	{ 0x0807, hostCommand0807, 0 },
	{ 0x0820, hostCommand0820, 0 },
	{ 0x0821, hostCommand0821, 0 },
	{ 0x0822, hostCommand0822, 0 },
	{ 0x0840, hostCommand0840, 0 },
	{ 0x0841, hostCommand0841, 0 },
	{ 0x0842, hostCommand0842, 0 },
	{ 0x0843, hostCommand0843, 0 },
#else
	{ 0x0804, hostCommand0804, 0 },
#endif
	{ 0x0900, hostCommandBatteryRemainCap, 0 },
	{ 0x0901, hostCommandBatteryVolt, 0 },
#if FW_SINCE(0x00090006)
	{ 0x0902, hostCommandBatteryLifePercent, 0 },
#endif
#if SOURCE_0104
	{ 0x0903, hostCommand0903, 0 },
#endif
#if BATTERY_GAUGE
	{ 0x0904, hostCommand0904, 0 },
#endif
#if FW_SINCE(0x0100060B)
	{ 0x0a00, hostCommand0a00, 0 },
#endif
	{ 0x1100, hostCommandErnieDlVersion, 0 },
#if FW_SINCE(0x00080502)	/* 0x00080307 has no settings */
	{ 0x1300, hostCommandConfigVersions, 0 },
#endif
#if SOURCE_0103 || SOURCE_0102
	{ 0x1310, hostCommand1310, 0 },
#endif
};

#if FW_SINCE(0x00080502)	/* 0x00080307 has no handshake: every command is taken */
static const struct HostCommand hostBaseCommands[] = {
	{ 0x0000, hostCommandNull, 0 },
	{ 0x0001, hostCommandErnieVersion, 0 },
	{ 0x0002, hostCommandTimeStamp, 0 },
	{ 0x0004, hostCommandRequests, 0 },
	{ 0x0005, hostCommandHardwareInfo, 0 },
#if SOURCE_0103
	{ 0x0006, hostCommand0006, 0 },
#endif
	{ 0x0010, hostCommandWakeupFactor, 0 },
#if HOST_WATCHDOG
	{ 0x0013, hostCommand0013, 0 },
#endif
#if SOURCE_0104
	{ 0x0131, hostCommand0131, 0 },
#endif
#if SOURCE_0103
	{ 0x0806, hostCommand0806, 0 },
#endif
	{ 0x1100, hostCommandErnieDlVersion, 0 },
#if FW_SINCE(0x00090903)
	{ 0x1101, hostCommandUpdaterProgress, 0 },
#endif
	{ 0x1300, hostCommandConfigVersions, 0 },
};
#endif

#if BOARD_USS1001 && SOURCE_0104
#elif !FW_SINCE(0x00080302)
#elif FW_SINCE(0x0100060B)
static const char hostRevision[] = "$Rev: 4066 $";
#elif FW_SINCE(0x00090903)
static const char hostRevision[] = "$Rev: 2579 $";
#elif FW_SINCE(0x00080502)
static const char hostRevision[] = "$Rev: 1800 $";
#else
static const char hostRevision[] = "$Rev: 1344 $";
#endif

int hostStep(FLGPTN flgptn);
int hostFrameBegin(void);
int hostFrameCommand(void);
unsigned char hostFrameData(void);
int hostFrameFinish(void);
int hostRequestSendCommandHigh(void);
int hostThrottleFrameEnd(void);
int hostDispatch(unsigned int command, unsigned char *out, unsigned char *length);
struct HostRequest *hostFindRequest(unsigned char id);
unsigned char hostChecksum(unsigned char *data, unsigned char length);
int hostAnswerPending(void);
unsigned char hostPollRequests(void);

unsigned int hostCommandCount(void)
{
	return sizeof(hostCommands) / sizeof(hostCommands[0]);
}

#if FW_SINCE(0x00080502)
unsigned int hostBaseCommandCount(void)
{
	return sizeof(hostBaseCommands) / sizeof(hostBaseCommands[0]);
}
#endif

void hostIntInit(void)
{
	EGP0.5 = 1;
}

void hostIntEnable(void)
{
	PIF5 = 0;
	PMK5 = 0;
}

void hostIntDisable(void)
{
	PMK5 = 1;
}

#if FW_SINCE(0x00090903)
void hostIntCancel(void)
{
	PMK5 = 1;
	clr_flg(1, ~0x0001);
}
#endif

/* the host starts a frame */
void hostInterrupt(void)
{
	iset_flg(1, 0x0001);
}

int hostInit(void)
{
	hostLink.frameSize = 0x20;
	hostLink.config.size = 0;
#if FW_SINCE(0x01000104)
	hostLink.config.level = 0;
#endif
	hostLink.position = 0;
	hostLink.requestActive = 0;
	hostLink.tx = hostLink.txBuffer;
	hostLink.rx = hostLink.rxBuffer;
	hostLink.frameMax = 0x80;
	hostLink.state = HOST_IDLE;
	hostLink.flags.value = 0;
#if SOURCE_0103
	hostLink.closing = 0;
#endif
	hostThrottle.frameEnd = 0;
	hostThrottle.frameStart = 0;
	hostThrottle.busyTime = 0;
	hostThrottle.streaming = 0;
#if FW_SINCE(0x01000306)
	hostThrottle.busyLimit = configGet()->hostBusyLimit;
	hostThrottle.idleLimit = configGet()->hostIdleLimit;
	hostThrottle.pause = configGet()->hostPause;
#endif
#if FW_SINCE(0x00080502)	/* 0x00080307's TAU0 is on since hdwinit */
	tau0PowerOn();
#endif
	TMR02 = 0x8000;
	TDR02 = 0xffff;
	TMMK02 = 1;
	TS0L = 0x04;
	return 0;
}

unsigned char hostSetLinkConfig(struct HostLinkConfig config)
{
	unsigned char ret;

	ret = 1;
#if FW_SINCE(0x01000104)
	if (config.level >= 2) {
		ret = 1;
	} else
#endif
	{
		switch (config.size) {
		case 0:
			hostLink.config = config;
			hostLink.frameSize = 0x20;
			ret = 0;
			break;
		case 1:
			hostLink.config = config;
			hostLink.frameSize = 0x40;
			ret = 0;
			break;
		case 2:
			hostLink.config = config;
			hostLink.frameSize = 0x80;
			ret = 0;
			break;
		default:
			ret = 1;
			break;
		}
	}
	return ret;
}

#if FW_SINCE(0x01000104)
int hostGetLinkConfig(struct HostLinkConfig *config)
{
	memcpy(config, &hostLink.config, sizeof(hostLink.config));
	return 0;
}

int hostGetLinkSize(unsigned char *size)
{
	*size = hostLink.config.size;
	return 0;
}

int hostGetLinkLevel(unsigned int *level)
{
	*level = hostLink.config.level;
	return 0;
}
#endif

/* a step of the frames: flgptn's bits 0x0001 a frame starts, 0x0002 a transfer ended,
   0x0004 the host aborted the frame */
int hostStep(FLGPTN flgptn)
{
	unsigned int idle;

	if (flgptn & 0x0001) {
		if (hostLink.state == HOST_IDLE)
			hostLink.state = HOST_START;
		clr_flg(1, ~0x0001);
		hostThrottle.frameStart = TCR02;
		idle = hostThrottle.frameEnd - hostThrottle.frameStart;
		if (HOST_IDLE_LIMIT < idle)
			hostThrottle.busyTime = 0;
#if FW_SINCE(0x01000306)
		if (HOST_BUSY_LIMIT < hostThrottle.busyTime) {
#else
		if (hostThrottle.busyTime > HOST_BUSY_LIMIT) {
#endif
			if (hostThrottle.streaming == 0) {
				dly_tsk(HOST_PAUSE);
				hostThrottle.frameStart = TCR02;
				hostThrottle.busyTime = 0;
			}
		}
	} else if (flgptn & 0x0002) {
		if (hostLink.state & 1)
			hostLink.state++;
		clr_flg(1, ~0x0002);
	} else if (flgptn & 0x0004) {
		if (hostLink.state & 1)
			hostLink.state = HOST_ABORT;
		clr_flg(1, ~0x0004);
	}
	switch (hostLink.state) {
	case 0:
	case HOST_IDLE:
		break;
	case HOST_START:
		hostFrameBegin();
		hostLink.state = HOST_HEADER;
	case HOST_HEADER:
		hostFrameCommand();
		hostLink.state++;
	case HOST_DATA:
		if (hostFrameData())
			hostLink.state++;
	case HOST_END:
		hostFrameFinish();
		hostLink.state = HOST_IDLE;
		break;
	case 0x18:
		hostRequestSendCommandHigh();
		hostLink.state++;
		break;
	case 0x1a:
		hostThrottleFrameEnd();
		hostLink.state = HOST_IDLE;
		break;
	case HOST_ABORT:
	default:
		csiCancel();
		hostFrameFinish();
		hostLink.state = HOST_IDLE;
		break;
	}
	return 0;
}

#if SOURCE_0103
/* the slim's: a command's request answers at once unless it is busy (an error with status 0x39,
   any other state with status 1); the others take the state, a busy or failed one goes back to
   taking commands */
void hostRequestSetState(struct HostRequest *request, unsigned char state)
{
	if (request != NULL) {
		switch (request->event) {
		case HOST_EVENT_COMMAND:
			switch (state) {
			case HOST_REQUEST_BUSY:
				request->state = state;
				return;
			case HOST_REQUEST_ERROR:
				request->status = 0x39;
				break;
			case HOST_REQUEST_IDLE:
			case HOST_REQUEST_RECEIVE:
			default:
				request->status = 1;
				break;
			}
			request->answerLength = 0;
			dis_dsp();
			request->state = HOST_REQUEST_ANSWER;
			hostLink.flags.bits.answer = 1;
			ena_dsp();
			break;
		case HOST_EVENT_NONE:
		case HOST_EVENT_ANSWERED:
		default:
			switch (state) {
			case HOST_REQUEST_IDLE:
			case HOST_REQUEST_RECEIVE:
				request->state = state;
				break;
			case HOST_REQUEST_BUSY:
			case HOST_REQUEST_ERROR:
				request->state = HOST_REQUEST_RECEIVE;
				break;
			default:
				request->state = 0x80;
				break;
			}
			break;
		}
	}
}
#else
void hostRequestSetState(struct HostRequest *request, unsigned char state)
{
	if (request != NULL) {
		switch (state) {
		case HOST_REQUEST_IDLE:
		case HOST_REQUEST_RECEIVE:
		case HOST_REQUEST_BUSY:
			request->state = state;
			break;
		case HOST_REQUEST_ERROR:
			request->answerLength = 0;
			request->status = 0x39;
			request->state = state;
			break;
		default:
			request->state = 0x80;
			break;
		}
	}
}

#endif

void hostRequestSetStateChecked(struct HostRequest *request, unsigned char state)
{
	if (request != NULL) {
		switch (state) {
		case HOST_REQUEST_IDLE:
		case HOST_REQUEST_RECEIVE:
		case 3:
			request->state = state;
			break;
		default:
			request->state = 0x80;
			break;
		}
	}
}

/* 0x0100060D's answers (0x00801000's source predates them) */
#define HOST_ANSWER_060D	(FW_SINCE(0x0100060D) && !SOURCE_0102)

/* the answer to a request: HOST_REQUEST_ANSWER with its status and length,
   HOST_REQUEST_ERROR, or HOST_REQUEST_UNKNOWN (since 0x0100060D every state answers: an error
   with status 0x39, any other state with status 1; the request's state is set with dispatching
   disabled) */
void hostRequestAnswer(struct HostRequest *request, unsigned char state,
		       unsigned char status, unsigned char length)
{
	if (request != NULL) {
		switch (state) {
		case HOST_REQUEST_ANSWER:
#if BOARD_USS1001 && SOURCE_0104
			if (status != 0)	/* the slim's 0x0105: no answer data with an error */
				length = 0;
#endif
			request->answerLength = length;
			request->status = status;
			break;
		case HOST_REQUEST_UNKNOWN:
			request->answerLength = 0;
			request->status = 0x3f;
#if FW_SINCE(0x00080302)	/* 0x00080003 leaves the state unknown */
			state = HOST_REQUEST_ANSWER;
#endif
			break;
		case HOST_REQUEST_ERROR:
			request->answerLength = 0;
			request->status = 0x39;
#if HOST_ANSWER_060D
			state = HOST_REQUEST_ANSWER;
#endif
			break;
		default:
			request->answerLength = 0;
#if HOST_ANSWER_060D
			request->status = 1;
			state = HOST_REQUEST_ANSWER;
#else
			state = HOST_REQUEST_ERROR;
#endif
			break;
		}
#if HOST_ANSWER_060D
		dis_dsp();
#endif
		request->state = state;
		hostLink.flags.bits.answer = 1;
#if HOST_ANSWER_060D
		ena_dsp();
#endif
	}
}

#if !SOURCE_0103
/* a request's answer is ready (state: the request's state) */
void hostRequestAnswerReady(unsigned char *state)
{
#if HOST_ANSWER_060D
	dis_dsp();
#endif
	*state = HOST_REQUEST_ANSWER;
	hostLink.flags.bits.answer = 1;
#if HOST_ANSWER_060D
	ena_dsp();
#endif
}
#endif

/* the frame's first two bytes: the link's status and flags out, the command's word in */
int hostFrameBegin(void)
{
	hostLink.rx[0] = sleepFactorSnapshot() | hostLink.flags.value;
	hostLink.flags.bits.overflow = 0;
	hostLink.flags.bits.checksum = 0;
	HOST_READY = 1;
	P90 = 0;
	HOST_FRAME = 0;
	csiTransferWait(hostLink.tx, 2, hostLink.rx, 2);
	hostLink.position = 2;
	return 0;
}

/* the command's word is in: the answer (to a command, at once; to a poll, the request's) */
int hostFrameCommand(void)
{
	char result;
	unsigned char length;
	struct HostRequest *request;

	length = 0;
	if ((FRAME_COMMAND(hostLink.tx) & 0x80) ? 0 : 1) {
		result = hostDispatch(FRAME_COMMAND(hostLink.tx), hostLink.rx + 4, &length);
		if (result >= 0)
			hostLink.rx[3] = result;
		else
			hostLink.rx[3] = 0x3f;
		hostLink.rx[2] = length + 2;
#if HOST_WATCHDOG
		watchdogKick();
#endif
	} else {
		request = hostFindRequest(hostLink.tx[1]);
		if (request != NULL) {
			hostLink.requestActive = 1;
			hostLink.request = request;
			switch (request->state) {
			case HOST_REQUEST_ANSWER:
				if (request->command == FRAME_COMMAND(hostLink.tx)) {
					length = MIN(hostLink.frameSize - 5,
						     request->answerLength - request->offset);
					memcpy(hostLink.rx + 4, request->answer + request->offset, length);
					request->offset += length;
					if (request->answerLength == request->offset)
						hostLink.rx[3] = request->status & 0x3f;
					else
						hostLink.rx[3] = request->status & 0x3f | 0x40;
				} else {
					hostLink.requestMismatch = 1;
					hostLink.rx[3] = 0x82;
				}
				hostLink.rx[2] = length + 2;
		#if HOST_WATCHDOG
		watchdogKick();
#endif
				break;
			case HOST_REQUEST_IDLE:
				hostLink.rx[3] = 0x3e;
				hostLink.rx[2] = 2;
				break;
			case HOST_REQUEST_RECEIVE:
				hostLink.rx[3] = 0x80;
				hostLink.rx[2] = 2;
		#if HOST_WATCHDOG
		watchdogKick();
#endif
				break;
			case HOST_REQUEST_BUSY:
				if (request->command == FRAME_COMMAND(hostLink.tx)) {
					hostLink.rx[3] = 0x81;
				} else {
					hostLink.requestMismatch = 1;
					hostLink.rx[3] = 0x82;
				}
				hostLink.rx[2] = 2;
		#if HOST_WATCHDOG
		watchdogKick();
#endif
				break;
			case HOST_REQUEST_ERROR:
				hostLink.rx[3] = 0x83;
				hostLink.rx[2] = 2;
				break;
			default:
				hostLink.rx[3] = 0x84;
				hostLink.rx[2] = 2;
				break;
			}
		} else {
			hostLink.rx[3] = 0x3f;
			hostLink.flags.bits.overflow = 1;
			hostLink.rx[2] = 2;
		}
	}
	length += 2;
	csiTransferDmaWait(hostLink.tx + hostLink.position, hostLink.rx + hostLink.position, length);
	hostLink.rx[hostLink.rx[2] + 2] = hostChecksum(hostLink.rx, hostLink.rx[2] + 2);
	hostLink.position += length;
#if BOARD_USS1001
	/* the slim's DTC moves all but the last byte in; that one is read as the transfer ends */
	while (!CSIIF00)
		NOP();
	csiRelease();
	dtcStop(0);
	*(hostLink.tx + hostLink.position - 1) = SIO00;
#else
	while (DST0)
		NOP();
	csiRelease();
	dma0End();
	dma1End();
#endif
	length = 1;
	if ((hostLink.rx[2] & 1) == 0)
		length++;
	csiTransferWait(hostLink.tx + hostLink.position, length, hostLink.rx + hostLink.position, length);
	hostLink.position += length;
	return 0;
}

/* the rest of the command; 0 when the answer was the longer */
unsigned char hostFrameData(void)
{
#if FW_SINCE(0x0100060B)
	unsigned int length;
#else
	unsigned char length;
#endif

	if (hostLink.tx[2] <= hostLink.rx[2])
		return 0;
#if FW_SINCE(0x0100060B)
	length = (unsigned int)hostLink.tx[2] + 3;
#else
	length = hostLink.tx[2] + 3;
#endif
	if (hostLink.frameSize < length) {
		hostLink.flags.bits.overflow = 1;
		length = hostLink.frameSize;
	}
	length -= hostLink.position;
	if ((hostLink.tx[2] & 1) == 0)
		length++;
	csiTransferWait(hostLink.tx + hostLink.position, length, NULL, 0);
	hostLink.position += length;
	return 1;
}

/* the frame is over: the command checked and given to the request it polled */
int hostFrameFinish(void)
{
	unsigned char sum;
	unsigned char notify;
	unsigned char length;
	struct HostRequest *request;

	notify = 0;
	P90 = 1;
	HOST_FRAME = 1;
	sum = hostChecksum(hostLink.tx, hostLink.tx[2] + 2);
	if (hostLink.tx[hostLink.tx[2] + 2] != sum)
		hostLink.flags.bits.checksum = 1;
	if (hostLink.requestActive == 1) {
		request = hostLink.request;
		if (hostLink.requestMismatch == 1) {
			/* the command was not the request's */
		}
#if FW_SINCE(0x00090203)
		else if (!hostLink.flags.bits.checksum) {
#else
		else {	/* 0x00090009 passes on a frame whose checksum failed too */
#endif
			switch (request->state) {
			case HOST_REQUEST_RECEIVE:
				length = MIN(request->size, hostLink.tx[2] - 1);
				request->command = FRAME_COMMAND(hostLink.tx);
				request->length = length;
				request->offset = 0;
				memcpy(request->data, hostLink.tx + 3, length);
				request->event = HOST_EVENT_COMMAND;
				notify = 1;
				break;
			case HOST_REQUEST_ANSWER:
				if (request->answerLength == request->offset) {
					request->event = HOST_EVENT_ANSWERED;
					request->offset = 0;
					notify = 1;
				}
				break;
			case HOST_REQUEST_BUSY:
				break;
			case HOST_REQUEST_IDLE:
				break;
			case HOST_REQUEST_ERROR:
				request->event = HOST_EVENT_ANSWERED;
				request->offset = 0;
				notify = 1;
				break;
			}
			if (notify && request->notify != NULL) {
				request->notify();
#if SOURCE_0103
				if (hostLink.closing) {
					/* hostCloseRequests closed the link: the request takes no more */
					request->event = HOST_EVENT_CLOSE;
					request->notify();
				}
#endif
				if (hostAnswerPending() == 0)
					hostLink.flags.bits.answer = 0;
			}
		}
	}
	hostLink.position = 0;
	hostLink.requestActive = 0;
	hostLink.requestMismatch = 0;
	hostLink.frameCount++;
	hostThrottle.frameEnd = TCR02;
	hostThrottle.busyTime += hostThrottle.frameStart - hostThrottle.frameEnd;
	return 0;
}

int hostRequestSendCommandHigh(void)
{
	struct HostRequest *request;

	request = hostLink.request;
	if (request != NULL)
		csiTransfer(NULL, 0, (unsigned char *)&request->command + 1, 1);
	return 0;
}

int hostThrottleFrameEnd(void)
{
	P90 = 1;
	HOST_FRAME = 1;
	hostThrottle.frameEnd = TCR02;
	hostThrottle.busyTime += hostThrottle.frameStart - hostThrottle.frameEnd;
	return 0;
}

/* a command from the table; returns the result, -1 if there is no such command */
int hostDispatch(unsigned int command, unsigned char *out, unsigned char *length)
{
	unsigned int low;
	unsigned int middle;
	unsigned int high;
	const struct HostCommand *entry;
#if FW_SINCE(0x00080502)
	const struct HostCommand *table;
#endif
	unsigned char n;
	struct HostStream *stream;

	low = 0;
#if !FW_SINCE(0x00080502)
	high = hostCommandCount();
#else
	if (handshakeUnlocked11()) {
		high = hostCommandCount();
		table = hostCommands;
	} else {
		high = hostBaseCommandCount();
		table = hostBaseCommands;
	}
#endif
	while (low < high) {
		middle = (low + high) / 2;
#if !FW_SINCE(0x00080502)
		entry = &hostCommands[middle];
#else
		entry = &table[middle];
#endif
		if (entry->command == command) {
			if (entry->type == 0)
				return entry->handler(out, length) & 0x3f;
			stream = (struct HostStream *)entry->handler;
			if (stream->offset == 0) {
				switch (stream->state) {
				case 1:
					return 0x3a;
				default:
					return 0x3e;
				case 3:
					stream->block = stream->first;
					stream->prepare();
					break;
				}
			}
			n = MIN(hostLink.frameSize - 5, stream->length - stream->offset);
			memcpy(hostLink.rx + 4, stream->blocks[stream->block] + stream->offset, n);
			*length = n;
			stream->offset += n;
			if (stream->length == stream->offset) {
				stream->block = 0xff;
				stream->offset = 0;
				hostThrottle.streaming = 0;
				return 0;
			}
			hostThrottle.streaming = 1;
			return 0x40;
		}
		if (command < entry->command)
			high = middle;
		else if (entry->command < command)
			low = middle + 1;
	}
#if FW_SINCE(0x00080302)	/* 0x00080003 has no handshake */
	if (!handshakeUnlocked11())
		handshakeRefuse();
#endif
	return -1;
}

struct HostRequest *hostFindRequest(unsigned char id)
{
	unsigned int i;
	unsigned int count;
	struct HostRequest * const *p;

	p = hostRequests;
	count = hostRequestCount();
	for (i = 0; i < count; i++) {
		if ((*p)->id == id)
			return *p;
		p++;
	}
	return NULL;
}

unsigned char hostChecksum(unsigned char *data, unsigned char length)
{
	unsigned char sum;

	sum = 0;
	while (length--)
		sum += *data++;
	return ~sum;
}

/* 1 if a request's answer is ready */
int hostAnswerPending(void)
{
	unsigned int i;
	unsigned int count;
	struct HostRequest * const *p;

	p = hostRequests;
	count = hostRequestCount();
	for (i = 0; i < count; i++) {
		if ((*p)->state == HOST_REQUEST_ANSWER)
			return 1;
		p++;
	}
	return 0;
}

/* command 0x0000: no data (the host's poll for the link's status) */
unsigned char hostCommandNull(unsigned char *out, unsigned char *length)
{
	out = out;		/* not used */
	*length = 0;
	return 0;
}

/* command 0x0003: the sleep factor */
unsigned char hostCommandSleepFactor(unsigned char *out, unsigned char *length)
{
	unsigned long factor;

	factor = sleepFactorGet();
	sleepFactorAcknowledge();
	memcpy(out, &factor, sizeof(factor));
	*length = 4;
	return 0;
}

/* command 0x0004: the sleep factor, then the command of every request taking or
   handling one (bit 15: handling) */
unsigned char hostCommandRequests(unsigned char *out, unsigned char *length)
{
	unsigned int i;
	unsigned int count;
	struct HostRequest *request;
	unsigned long factor;

	factor = sleepFactorGet();
	sleepFactorAcknowledge();
	memcpy(out, &factor, sizeof(factor));
	out += 4;
	*length = 4;
	count = hostRequestCount();
	for (i = 0; i < count; i++) {
		request = hostRequests[i];
		if (request->state & 0x06) {
			*(unsigned int *)out = request->command |
					       (request->state == HOST_REQUEST_BUSY ? 0x8000 : 0);
			out += 2;
			*length += 2;
		}
	}
	return 0;
}

/* the requests' answers taken while the link was paused; 1 if a request is busy */
unsigned char hostPollRequests(void)
{
	unsigned char busy;
	unsigned char notify;
	unsigned int i;
	unsigned int count;
	struct HostRequest * const *p;

	busy = 0;
	notify = 0;
	p = hostRequests;
	count = hostRequestCount();
	for (i = 0; i < count; i++) {
		switch ((*p)->state) {
		case HOST_REQUEST_RECEIVE:
			break;
		case HOST_REQUEST_ANSWER:
			(*p)->event = HOST_EVENT_ANSWERED;
			(*p)->offset = 0;
			notify = 1;
			break;
		case HOST_REQUEST_BUSY:
			busy = 1;
			break;
		case HOST_REQUEST_IDLE:
			break;
		case HOST_REQUEST_ERROR:
			(*p)->event = HOST_EVENT_ANSWERED;
			(*p)->offset = 0;
			notify = 1;
			break;
		}
#if SOURCE_0103
		/* the slim's: the event is cleared, and the answers checked once all are polled */
		if (notify && (*p)->notify != NULL)
			(*p)->notify();
		(*p)->event = HOST_EVENT_NONE;
		p++;
	}
	if (hostAnswerPending() == 0)
		hostLink.flags.bits.answer = 0;
#else
		if (notify && (*p)->notify != NULL) {
			(*p)->notify();
			if (hostAnswerPending() == 0)
				hostLink.flags.bits.answer = 0;
		}
		p++;
	}
#endif
	return busy;
}

#if SOURCE_0103
/* the slim's, as the link comes up (powerResume): every request takes commands again
   (HOST_EVENT_OPEN, told through its notify handler) */
int hostOpenRequests(void)
{
	unsigned int i;
	unsigned int count;
	struct HostRequest * const *p;

	p = hostRequests;
	count = hostRequestCount();
	dis_dsp();
	for (i = 0; i < count; i++) {
		(*p)->event = HOST_EVENT_OPEN;
		if ((*p)->notify != NULL)
			(*p)->notify();
		p++;
	}
	ena_dsp();
	return 0;
}
#endif

#if SOURCE_0103
/* the slim's: the requests waiting for a command take none any more (HOST_EVENT_CLOSE, told
   through their notify handlers); then, every 13 ticks and up to tries times more, whether an
   answer to a command is still to go out. Nonzero while one is */
unsigned char hostCloseRequests(unsigned char tries)
{
	unsigned int i;
	unsigned int count;
	unsigned char busy;
	struct HostRequest * const *p;

	hostLink.closing = 1;
	count = hostRequestCount();
	dis_dsp();
	for (i = 0, p = hostRequests; i < count; i++, p++) {
		if (((*p)->event == HOST_EVENT_ANSWERED || (*p)->event == HOST_EVENT_NONE) &&
		    (*p)->state == HOST_REQUEST_RECEIVE) {
			(*p)->event = HOST_EVENT_CLOSE;
			if ((*p)->notify != NULL)
				(*p)->notify();
		}
	}
	ena_dsp();
	p = hostRequests;
	do {
		dly_tsk(13);
		busy = 0;
		dis_dsp();
		for (i = 0, p = hostRequests; i < count; i++, p++) {
			if ((*p)->event == HOST_EVENT_COMMAND && (*p)->state == HOST_REQUEST_ANSWER)
				busy = 1;
		}
		ena_dsp();
	} while (tries-- != 0 && busy);
	return busy;
}
#endif

/* the link's task: event flag 1's bits 0x0007 run the frames (hostStep), 0x0080 pauses the
   link, 0x0100 polls the requests, 0x0040 resumes the link */
void hostTask(VP_INT exinf)
{
	FLGPTN flgptn;
	unsigned char paused;

	paused = 0;
	for (;;) {
		wai_flg(1, 0xffff, TWF_ORW, &flgptn);
		if (flgptn & 0x0080) {
			clr_flg(1, ~0x0080);
			paused = 1;
			hostIntDisable();
			csiClose();
			csiOpenMsb();
			HOST_READY = 0;
		} else if (flgptn & 0x0100) {
			clr_flg(1, ~0x0100);
			dly_tsk(200);
			if (hostPollRequests())
				;
		} else if (flgptn & 0x0040) {
			clr_flg(1, ~0x0040);
			paused = 0;
			csiClose();
			csiOpenLsb();
#if FW_SINCE(0x00080302)	/* 0x00080003 polls nothing on the resume */
			if (hostPollRequests())
				;
#endif
			hostIntEnable();
			HOST_READY = 1;
		}
		switch (paused) {
		case 0:
			if (flgptn & 0x0007)
				hostStep(flgptn);
			break;
		case 1:
			if (flgptn & 0x0002)
				clr_flg(1, ~0x0002);
			if (flgptn & 0x0020)
				clr_flg(1, ~0x0020);
			break;
		}
	}
}
