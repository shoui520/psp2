/*
 * UART4 on SAU2 (channel 0 sends, channel 1 receives; TxD4 P9.4, RxD4 P9.3): opened at one of
 * uart4Bauds' speeds, and read and written through uart4's ring buffers. The updater's, the
 * application's without the dispatch lock.
 */
#if ERNIE_HW >= 0x00800000	/* CHIP_RL78: USS-1001's vectors are in vectors_rl78.asm (#pragma comes first) */
#define UART4_INTERRUPT	__interrupt
#else
#pragma interrupt INTSRE1 uart4ErrorInterrupt
#pragma interrupt INTSR4 uart4ReceiveInterrupt
#pragma interrupt INTST4 uart4SendInterrupt
#define UART4_INTERRUPT
#endif
#pragma sfr

#include "ernie.h"
#include "board.h"
#include "chip.h"
#include "serial.h"
#include "uart.h"
#include "uart4.h"
#include "timer.h"
#include "updater.h"

#if SOURCE_0102
/* 0x00801000: the port on UART1 (SAU0's channels 2 and 3, TxD1 P0.2, RxD1 P0.3), as its
   application's (app/uart4.c) */
#define UART4_TX_DATA	SDR02
#define UART4_RX_DATA	SDR03
#define UART4_TX_STATUS	SSR02
#define UART4_RX_STATUS	SSR03
#define UART4_RX_CLEAR	SIR03
#else
#define UART4_TX_DATA	SDR20
#define UART4_RX_DATA	SDR21
#define UART4_TX_STATUS	SSR20
#define UART4_RX_STATUS	SSR21
#define UART4_RX_CLEAR	SIR21
#endif
#if CHIP_RL78
/* USS-1001: TxD4 on P9.2, RxD4 on P9.3 without a pull-up, the error interrupt UART4's own */
#define UART4_SREIF	SREIF4
#define UART4_SREMK	SREMK4
#else
#define UART4_SREIF	SREIF1
#define UART4_SREMK	SREMK1
#endif

/* uart4Open's speeds */
struct Uart4Baud {
	unsigned char	baud;
	unsigned char	prescaler;
	unsigned char	divisor;
	unsigned char	reserved;
};

/* a channel's speed: SPS's prescaler, SDR's divisor and the channels' SCR */
struct Uart4Config {
	unsigned char	prescaler;
	unsigned char	divisor;
	unsigned int	scr;
};

unsigned char uart4Rx[0x80];
unsigned char uart4Tx[0x80];

#if SOURCE_0102
/* 0x00801000's: uart.c's, the speeds UART3 has too */
extern const struct Uart4Baud __far uartBauds[4];
#else
static const struct Uart4Baud __far uart4Bauds[4] = {
	{ 0, 4, 0x19 },
	{ 1, 4, 0x0c },
	{ 2, 3, 0x0c },
	{ 3, 1, 0x11 },
};
#endif

#if SOURCE_0102
/* opens UART1 at one of uartBauds' speeds (38400 bit/s when none is baud); SAU0 is shared */
int uart4Open(unsigned char baud)
{
	unsigned char i;
	struct Uart4Config config = { 3, 0x0c, 0x0097 };

	for (i = 0; i < 4; i++) {
		if (uartBauds[i].baud == baud) {
			config.prescaler = uartBauds[i].prescaler;
			config.divisor = uartBauds[i].divisor;
			break;
		}
	}
	PM0.3 = 1;
	PM0.2 = 1;
	uart4Close();
	if (!SAU0EN)
		SAU0EN = 1;
	uart4.txBuffer = uart4Tx;
	uart4.rxBuffer = uart4Rx;
	uart4.txMask = sizeof(uart4Tx) - 1;
	uart4.rxMask = sizeof(uart4Rx) - 1;
	uart4.rxWrite = 0;
	uart4.rxRead = 0;
	uart4.txWrite = 0;
	uart4.txRead = 0;
	SPS0L = SPS0L & 0x0f | config.prescaler << 4;
	SMR02 = 0x8023;
	SMR03 = 0x8122;
	SCR02 = config.scr | 0x8000;
	SCR03 = config.scr | 0x4400;
	SDR03 = (unsigned int)config.divisor << 9;
	SDR02 = (unsigned int)config.divisor << 9;
	SOL0 = 0;
	SOE0L.2 = 0;
	SO0 |= 0x0c0c;
	SOE0L.2 = 1;
	SIR02L = 0;
	SIR03L = 0x07;
	PU0.3 = 1;
	PM0.3 = 1;
	P0.2 = 1;
	PM0.2 = 0;
	NFEN0.2 = 1;
	STIF1 = 0;
	SRIF1 = 0;
	SREIF1 = 0;
	STMK1 = 0;
	SRMK1 = 0;
	SREMK1 = 0;
	SS0L.2 = 1;
	SS0L.3 = 1;
	return 0;
}

/* SAU0 stays on: its other channels are the CSIs' */
void uart4Disable(void)
{
}

/* stops UART1 and leaves TxD1 high */
void uart4Close(void)
{
	STMK1 = 1;
	SRMK1 = 1;
	SREMK1 = 1;
	STIF1 = 0;
	SRIF1 = 0;
	SREIF1 = 0;
	uartStopTx(1);
	uartStopRx(1);
	uart4Disable();
	PU0.3 = 1;
	PM0.3 = 1;
	P0.2 = 1;
	PM0.2 = 0;
}
#else
/* opens UART4 at one of uart4Bauds' speeds (38400 bit/s when none is baud) */
int uart4Open(unsigned char baud)
{
	unsigned char i;
	struct Uart4Config config = { 3, 0x0c, 0x0097 };

	for (i = 0; i < 4; i++) {
		if (uart4Bauds[i].baud == baud) {
			config.prescaler = uart4Bauds[i].prescaler;
			config.divisor = uart4Bauds[i].divisor;
			break;
		}
	}
	PM93 = 1;
#if CHIP_RL78
	PM9.2 = 1;
#else
	PM94 = 1;
#endif
	uart4Close();
	SAU2EN = 1;
	uart4.txBuffer = uart4Tx;
	uart4.rxBuffer = uart4Rx;
	uart4.txMask = sizeof(uart4Tx) - 1;
	uart4.rxMask = sizeof(uart4Rx) - 1;
	uart4.rxWrite = 0;
	uart4.rxRead = 0;
	uart4.txWrite = 0;
	uart4.txRead = 0;
	SPS2L = config.prescaler << 4 | config.prescaler;
	SMR20 = 0x0023;
	SMR21 = 0x0122;
	SCR20 = config.scr | 0x8000;
	SCR21 = config.scr | 0x4400;
	SDR21 = (unsigned int)config.divisor << 9;
	SDR20 = (unsigned int)config.divisor << 9;
	SOL2 = 0;
#if CHIP_RL78
	SOE20 = 0;
	SO2 = 0x0f0f;
	SOE20 = 1;
#else
	SOE2L.0 = 0;
	SO2 = 0x0f0f;
	SOE2L.0 = 1;
#endif
	SIR20L = 0;
	SIR21L = 0x07;
#if CHIP_RL78
	PM93 = 1;
	P9.2 = 1;
	PM9.2 = 0;
#else
	PU93 = 1;
	PM93 = 1;
	P94 = 1;
	PM94 = 0;
#endif
	NFEN0.4 = 1;
	STIF4 = 0;
	SRIF4 = 0;
	UART4_SREIF = 0;
	STMK4 = 0;
	SRMK4 = 0;
	UART4_SREMK = 0;
#if CHIP_RL78
	SS20 = 1;
	SS21 = 1;
#else
	SS2L.0 = 1;
	SS2L.1 = 1;
#endif
	return 0;
}

void uart4StopTx(void)
{
	ST2L = 0x01;
#if CHIP_RL78
	SOE20 = 0;
#else
	SOE2L.0 = 0;
#endif
}

void uart4StopRx(void)
{
	ST2L = 0x02;
}

void uart4Disable(void)
{
	SAU2EN = 0;
}

/* stops UART4 and leaves TxD4 high */
void uart4Close(void)
{
	STMK4 = 1;
	SRMK4 = 1;
	UART4_SREMK = 1;
	STIF4 = 0;
	SRIF4 = 0;
	UART4_SREIF = 0;
	uart4StopTx();
	uart4StopRx();
	uart4Disable();
#if CHIP_RL78
	PM93 = 1;
	P9.2 = 1;
	PM9.2 = 0;
#else
	PU93 = 1;
	PM93 = 1;
	P94 = 1;
	PM94 = 0;
#endif
}
#endif

/* takes up to size bytes received; their count */
unsigned char uart4Read(unsigned char *buf, unsigned char size)
{
	unsigned char length;
	unsigned char count;
	unsigned char i;
	struct UartPort *p = &uart4;

	count = p->rxWrite - p->rxRead & p->rxMask;
	length = count < size ? count : size;
	for (i = 0; i < length; i++) {
		*buf++ = p->rxBuffer[p->rxRead];
		p->rxRead = p->rxRead + 1 & p->rxMask;
	}
	return length;
}

/* queues up to size bytes to send, and starts sending when the channel is idle; their count */
unsigned char uart4Write(unsigned char *buf, unsigned char size)
{
	unsigned char length;
	unsigned char space;
	unsigned char i;
	struct UartPort *p = &uart4;
	unsigned char data;

	space = p->txRead - 1 - p->txWrite & p->txMask;
	length = space < size ? space : size;
	for (i = 0; i < length; i++) {
		p->txBuffer[p->txWrite] = *buf++;
		p->txWrite = p->txWrite + 1 & p->txMask;
	}
	if (!(UART4_TX_STATUS & 0x0040)) {
		data = p->txBuffer[p->txRead];
		p->txRead = p->txRead + 1 & p->txMask;
		UART4_TX_DATA = data;
	}
	return length;
}

UART4_INTERRUPT void uart4ErrorInterrupt(void)
{
	unsigned char status;

	status = UART4_RX_DATA;	/* the byte in error, dropped */
	status = UART4_RX_STATUS;
	UART4_RX_CLEAR = status & 0x07;
}

#if CHIP_RL78 && !SOURCE_0102	/* 0x00801000's: the other boards' forms */
/* USS-1001: UART4 the host's serial link (serial.c's), as UART3 on the other boards (uart.c):
   with the log out, the port's timeout runs again, else timer SERIAL_TIMER */
UART4_INTERRUPT void uart4ReceiveInterrupt(void)
{
	struct UartPort *p = &uart4;
	unsigned char data;

	data = UART4_RX_DATA;
	if ((uart4.rxWrite + 1 & uart4.rxMask) != uart4.rxRead) {
		uart4.rxBuffer[uart4.rxWrite] = data;
		uart4.rxWrite = uart4.rxWrite + 1 & uart4.rxMask;
#if BOARD_USS1001 && SOURCE_0104	/* the slim's 0x0105 asks serial.c */
		if (serialGetMode() == 3) {
#else
		if (serial.mode == 3) {
#endif
			if (p->timeout.flgid != 0)
				timerStart(p->timeout.timer, p->timeout.timeout);
#if BOARD_USS1001 && SOURCE_0104
		} else if (serialGetMode() == 1)
#else
		} else
#endif
			timerStart(SERIAL_TIMER, 2);
	}
}

/* the next byte queued, or, with none left, event 0x33 */
UART4_INTERRUPT void uart4SendInterrupt(void)
{
	struct UartPort *p = &uart4;

	if (p->txWrite - p->txRead & p->txMask) {
		UART4_TX_DATA = p->txBuffer[p->txRead];
		p->txRead = p->txRead + 1 & p->txMask;
#if BOARD_USS1001 && SOURCE_0104	/* the slim's 0x0105: in mode 1 only */
	} else if (serialGetMode() == 1)
#else
	} else
#endif
		updEventSet(0x33);
}
#else
UART4_INTERRUPT void uart4ReceiveInterrupt(void)
{
#if SOURCE_0103
	struct UartPort *p = &uart4;	/* the PS TV's: set, and never read */
#endif
	unsigned char data;

	data = UART4_RX_DATA;
	if ((uart4.rxWrite + 1 & uart4.rxMask) != uart4.rxRead) {
		uart4.rxBuffer[uart4.rxWrite] = data;
		uart4.rxWrite = uart4.rxWrite + 1 & uart4.rxMask;
		timerStart(SERIAL4_TIMER, 2);
	}
}

/* the next byte queued, or, with none left, event 2 */
UART4_INTERRUPT void uart4SendInterrupt(void)
{
	struct UartPort *p = &uart4;

	if (p->txWrite - p->txRead & p->txMask) {
		UART4_TX_DATA = p->txBuffer[p->txRead];
		p->txRead = p->txRead + 1 & p->txMask;
	} else
		updEventSet(2);
}
#endif
