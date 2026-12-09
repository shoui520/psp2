/*
 * The host link in the updater: Kermit's frames over CSI00, polled. Each frame starts with
 * the command and the status byte exchanged, then the length, then the data and checksum. A
 * command whose bit 7 is clear is answered in the same frame (hostCommandFast); one with bit
 * 7 set is queued (hostSlowCommands): its first frame answers 0x80, it runs from the main
 * loop (hostSlowRun), and a later frame with the same command takes its answer. The log
 * goes out on UART3, through the multi connector.
 */
#pragma sfr
#pragma DI
#pragma EI
#pragma NOP

#include <stdarg.h>
#include <string.h>
#include "chip.h"
#include "ernie.h"
#include "board.h"
#include "sleepfactor.h"
#include "serial.h"
#include "watchdog.h"
#include "updater.h"


/* the frame's status byte */
#define HOST_STATUS_CHECKSUM	0x02	/* the last command's checksum was wrong */
#define HOST_STATUS_ALWAYS	0x48
#define HOST_STATUS_SLOW	0x20	/* slow commands are queued */

/* the answers' result bytes the link gives itself */
#define HOST_RESULT_QUEUED	0x80	/* the slow command was queued */
#define HOST_RESULT_RUNNING	0x81	/* and is not done yet */
#define HOST_RESULT_FULL	0x82	/* no free queue entry */
#define HOST_RESULT_UNKNOWN	0x3f

/* the host link's two output lines: set while a frame is polled, and low until its answer
   is sent (USS-1001: P9.6 and P1.5) */
#if CHIP_RL78
#define HOST_ACTIVE		P9.6
#define HOST_READY		P1.5
#else
#define HOST_ACTIVE		P5.6
#define HOST_READY		P5.7
#endif

struct HostCommandFrame hostRx;
struct HostAnswerFrame hostTx;
struct HostSlowCommand hostSlowCommands[HOST_SLOW_COMMANDS];
struct UpdHostLink hostLink;

int hostOpen(void)
{
	hostLink.statusBit1 = 0;
	memset(hostSlowCommands, 0, sizeof(hostSlowCommands));
	hostLink.statusBit5 = 0;
	hostLink.resetWait = 0x150;
	csiOpen();
	return 0;
}

int hostClose(void)
{
	HOST_ACTIVE = 0;
	HOST_READY = 0;
	csiClose();
	return 0;
}

/* a frame, while the host holds P1.6 */
/* the most an answer's frame holds: the slim's 0x0105 compares it as a byte */
#if BOARD_USS1001 && SOURCE_0104
#define HOST_ANSWER_MAX		((unsigned char)(hostLink.frameSize - 3))
#else
#define HOST_ANSWER_MAX		(hostLink.frameSize - 3)
#endif

unsigned char hostPoll(void)
{
	unsigned char size;
	unsigned char queued;
	unsigned int timeout;
	struct HostSlowCommand *slow;
	unsigned char result;

	queued = 0;
	timeout = 0x1000;
	slow = NULL;
	HOST_ACTIVE = 1;
	P90 = 0;
	HOST_READY = 0;
#if BOARD_USS1001 && SOURCE_0104
	/* the slim's 0x0105: no bit 3 */
	hostTx.status = sleepFactorSnapshot() | (hostLink.statusBit1 ? HOST_STATUS_CHECKSUM : 0) |
			(hostLink.statusBit5 ? HOST_STATUS_SLOW : 0) | 0x40;
#else
	hostTx.status = sleepFactorSnapshot() | (hostLink.statusBit1 ? HOST_STATUS_CHECKSUM : 0) |
			0x08 | (hostLink.statusBit5 ? HOST_STATUS_SLOW : 0) | 0x40;
#endif
	hostTx.reserved = 0;
	csiTransferPoll((unsigned char *)&hostRx.command, &hostTx.status, 2);
	if (hostRx.command & 0x0080 ? 0 : 1) {
		result = hostCommandFast(hostRx.command);
		if (result) {
			hostTx.length = 2;
			hostTx.result = result;
		}
		if (result != HOST_RESULT_UNKNOWN)
			watchdogKick();
	} else if ((slow = hostSlowFind(hostRx.command)) != NULL) {
		if (slow->state == HOST_SLOW_QUEUED) {
			UPD_LOG((" SlowCmd %04X exe resume\r\n", slow->command));
			hostTx.length = 2;
			hostTx.result = HOST_RESULT_RUNNING;
		} else {
#if !SOURCE_0103	/* the PS TV's has not even the test */
			if (slow->command != 0x1181)
				UPD_LOG((" SlowCmd %04X exesta=%d tag=%x\r\n", slow->command,
					  slow->state, slow->answer.result));
#endif
			memcpy(&hostTx.length, &slow->answer.length, sizeof(slow->answer) - 2);
			hostSlowFree(slow);
		}
		hostLink.statusBit5 = hostSlowPending();
	} else if ((slow = hostSlowAlloc(hostRx.command)) != NULL) {
		hostTx.length = 2;
		hostTx.result = HOST_RESULT_QUEUED;
		queued = 1;
	} else {
		UPD_LOG((" Slowcmd no free queue %04X\r\n", slow->command));
		hostTx.length = 2;
		hostTx.result = HOST_RESULT_FULL;
	}
	csiTransferPoll(&hostRx.length, &hostTx.length, 1);
	size = HOST_ANSWER_MAX > hostTx.length ? hostTx.length : HOST_ANSWER_MAX;
	hostTx.data[size - 2] = hostChecksum(&hostTx.status, size + 2);
	size = (hostTx.length < hostRx.length ? hostRx.length : hostTx.length) < HOST_ANSWER_MAX ?
	       (hostTx.length < hostRx.length ? hostRx.length : hostTx.length) : HOST_ANSWER_MAX;
	if (!(size & 1))
		size++;
	csiTransferPoll(hostRx.data, &hostTx.result, size);
	P90 = 1;
	HOST_READY = 1;
	while (P1.6 && timeout--)
		;
#if FW_SINCE(0x0100060D)
	hostLink.statusBit1 = hostChecksum((unsigned char *)&hostRx.command, hostRx.length + 2) ==
			      hostRx.data[hostRx.length - 1] ? 0 : 1;
#else
	hostLink.statusBit1 = hostChecksum((unsigned char *)&hostRx.command, hostRx.length + 2) !=
			      hostRx.data[hostRx.length - 1] ? 1 : 0;
#endif
	if (queued) {
		result = hostCommandSlow(hostRx.command, slow);
		if (result != 0x14)
			hostLink.statusBit5 = 1;
		if (result != 1)
			watchdogKick();
	}
	return 0;
}

/* exchanges count bytes on CSI00, polled */
int csiTransferPoll(unsigned char *rx, unsigned char *tx, unsigned char count)
{
	if (!count)
		return 0;
	while (count--) {
		SIO00 = *tx++;
		do {
			NOP();
		} while (SSR00 & 0x0040);
		*rx++ = SIO00;
	}
	return 0;
}

/* sends count bytes on UART3, polled */
/* the slim's 0x0105 writes SAU2's channel 0 (its UART4's) */
#if BOARD_USS1001 && SOURCE_0104
#define HOST_POLL_SDR		SDR20
#define HOST_POLL_SSR		SSR20
#else
#define HOST_POLL_SDR		SDR12
#define HOST_POLL_SSR		SSR12
#endif

int uart3WritePoll(unsigned char *data, unsigned char count)
{
	while (count--) {
		HOST_POLL_SDR = *data++;
		do {
			NOP();
		} while (HOST_POLL_SSR & 0x0040);
	}
	return 0;
}

#if !SOURCE_0103 && !UPD_0127	/* the PS TV's and the IRS-1001 boards' factory one log nothing */
/* in serial mode 3 (the log) only: the multi connector switched to the host while it is sent */
void logPrintf(const char *format, ...)
{
	int length;
	va_list ap;
	struct {
		unsigned char	output:2;
		unsigned char	reserved:6;
	} multiCn;

	if (serial.mode != 3)
		return;
	va_starttop(ap, format);
	length = vsprintf(logBuffer, format, ap);
	va_end(ap);
	multiCn.output = P13.0 ? BOARD_MULTICN_DONGLE : BOARD_MULTICN_HOST;
	boardSetMultiCnOutput(BOARD_MULTICN_HOST);
	DI();
	uart3WritePoll((unsigned char *)logBuffer, length);
	EI();
	boardSetMultiCnOutput(multiCn.output);
}
#endif

unsigned char hostChecksum(unsigned char *data, unsigned char length)
{
	unsigned char sum;

	sum = 0;
	while (length--)
		sum += *data++;
	return ~sum;
}

#if !SOURCE_0103	/* the PS TV's: copyTimeStamp (version.c) */
/* the digits of a Subversion $Date$, "$Date:: yyyy-mm-dd hh:mm", as yyyymmddhhmm */
int timeStampDigits(char *digits, const char *stamp)
{
	unsigned char index[12] = { 8, 9, 10, 11, 13, 14, 16, 17, 19, 20, 22, 23 };
	unsigned char i;

	for (i = 0; i < 12; i++)
		digits[i] = stamp[index[i]];
	return 0;
}
#endif

/* the slow commands' index: the slim's 0x0105 counts in a char */
#if BOARD_USS1001 && SOURCE_0104
#define HOST_SLOW_INDEX		unsigned char
#else
#define HOST_SLOW_INDEX		int
#endif

struct HostSlowCommand *hostSlowFind(unsigned int command)
{
	HOST_SLOW_INDEX i;

	for (i = 0; i < HOST_SLOW_COMMANDS; i++)
		if (hostSlowCommands[i].command == command)
			return &hostSlowCommands[i];
	return NULL;
}

struct HostSlowCommand *hostSlowAlloc(unsigned int command)
{
	HOST_SLOW_INDEX i;
	struct HostSlowCommand *slow;

	for (i = 0; i < HOST_SLOW_COMMANDS; i++) {
		slow = &hostSlowCommands[i];
		if (!slow->command) {
			slow->command = command;
			return slow;
		}
	}
	return NULL;
}

int hostSlowFree(struct HostSlowCommand *slow)
{
	if (slow != NULL) {
		memset(slow, 0, sizeof(*slow));
		return 0;
	}
	return 1;
}

unsigned char hostSlowPending(void)
{
	HOST_SLOW_INDEX i;

	for (i = 0; i < HOST_SLOW_COMMANDS; i++)
		if (hostSlowCommands[i].command)
			return 1;
	return 0;
}

/* the queued slow commands' handlers run */
void hostSlowRun(void)
{
	HOST_SLOW_INDEX i;
	struct HostSlowCommand *slow;

	for (i = 0; i < HOST_SLOW_COMMANDS; i++) {
		slow = &hostSlowCommands[i];
		if (slow->command && slow->state == HOST_SLOW_QUEUED && slow->handler != NULL) {
			slow->handler(slow);
			if (slow->state == HOST_SLOW_DONE)
				hostLink.statusBit5 = 1;
		}
	}
}
