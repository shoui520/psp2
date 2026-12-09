/*
 * The inputs: three groups of port bits sampled by task 3 (event flag 2, bit 0x0008) at each
 * tick of the scan timer, debounced and dispatched to the handlers their bits list; seven
 * pins watched for a level held long enough (the pin monitors); the two buttons' presses
 * counted and decoded (with the keys held with them); and the external interrupts' edges.
 */
#pragma sfr
#pragma DI
#pragma EI

#include <stddef.h>
#include <string.h>

#include "ernie.h"
#include "adc.h"
#include "analog.h"
#include "board.h"
#include "charge.h"
#include "chip.h"
#include "config.h"
#include "eventlog.h"
#include "input.h"
#include "inputbits.h"
#include "inputreq.h"
#include "kernel.h"
#include "motion.h"
#include "param.h"
#include "powerreq.h"
#include "serial.h"
#include "serial1.h"
#include "serial2.h"
#include "serialauth.h"
#include "sleepfactor.h"
#include "state.h"
#include "task.h"
#include "task5.h"
#include "timer.h"
#include "touch.h"

/* a port bit watched by the RTC's interrupt: state follows the level once two ticks agree */
struct LevelMonitor {
	unsigned char	last;
	unsigned char	now;
	unsigned char	state;
	unsigned char	enable;
};

/* a button's presses (the pin monitor's handler counts them) */
struct ButtonPress {
	unsigned char	count;		/* presses */
	unsigned char	keys;		/* the keys held at the second press */
	unsigned char	result;		/* the keys of the press reported */
	unsigned char	reserved;
#if FW_SINCE(0x00090203)	/* 0x00090009 has no press times */
	unsigned char	time1;		/* presses for the first report (byte 0x2e of NVS area
					   1, at least 3) */
	unsigned char	time2;		/* presses for the second (byte 0x2f, at least 3) */
#endif
#if FW_SINCE(0x00080302)	/* 0x00080003 counts in any state */
	unsigned int	state;		/* the system state the presses were counted in */
#endif
};

extern unsigned char getResetCause(void);

/* task 3's event flag: the slim sets it through task3SetFlag */
#if SOURCE_0103
#define INPUT_SET_FLAG(flag, pattern)	task3SetFlag(flag, pattern)
#else
#define INPUT_SET_FLAG(flag, pattern)	set_flg(flag, pattern)
#endif

#define INPUT_SCAN_RTC_TIMER	TIMER_RTC(0x16)
#if ANALOG_THERMISTOR
/* DOL-1002's thermistor's: a reading every two ticks */
#define INPUT_THERMISTOR_TIMER	TIMER_RTC(0x21)
#endif

void intp1Enable(unsigned char enable);
void intp2Enable(unsigned char enable);
void intp13Enable(unsigned char enable);
void intp11Enable(unsigned char enable);
void intp7Enable(unsigned char enable);
void intp4Enable(unsigned char enable);
void intp3Enable(unsigned char enable);
void intp10Enable(unsigned char enable);
void intp8Enable(unsigned char enable);
void inputKeysOpen(void);
void inputKeysClose(void);
void sampleInputs1(void);
void sampleInputs2(void);
void sampleInputs3(void);
void inputGroupUpdate(unsigned char *raw, unsigned char *state, struct InputGroup *group);
void pinMonitorPoll(void);
unsigned char input1Bit5Active(void);
#if FW_SINCE(0x00090006)
unsigned char input1Bit0Active(void);
#endif
unsigned char input1Bit3Active(void);
void pinMonitor1Set(struct PinConfig *config);
void pinMonitor1Enable(unsigned char enable);
void button2Held(void);
void pinMonitor0Set(struct PinConfig *config);
void pinMonitor0Enable(unsigned char enable);
int button1Reset(void);
int button1State(void);
int button1SetState(unsigned int state);
int button2Reset(void);
unsigned int button2State(void);
int button2SetState(unsigned int state);
unsigned char button2Keys(void);
unsigned char keysBothButtons(unsigned char *keys);
unsigned char keysButtonsOnly(unsigned char *keys);
unsigned char button1Keys(void);
void button1Held(void);
void pinMonitor2Set(struct PinConfig *config);
void pinMonitor2Enable(unsigned char enable);
void pinMonitor2Expired(void);
void pinMonitor3Set(struct PinConfig *config);
void pinMonitor3Enable(unsigned char enable);
void pinMonitor3Expired(void);
void pinMonitor4Set(struct PinConfig *config);
void pinMonitor4Enable(unsigned char enable);
void pinMonitor4Expired(void);
void pinMonitor5Set(struct PinConfig *config);
void pinMonitor5Enable(unsigned char enable);
void pinMonitor5Expired(void);
void pinMonitor6Set(struct PinConfig *config);
void pinMonitor6Enable(unsigned char enable);
void pinMonitor6Expired(void);
#if !FW_SINCE(0x0100060B)
void input1Bit2Low(void);
void input1Bit2High(void);
#endif
void inputMultiCnChanged(void);
#if FW_SINCE(0x00090006)
void input1Bit0Changed(void);
#endif
void inputScanHold(unsigned int ticks);
void inputScanTimer(void);
#if SOURCE_0103
void inputInit(void);
void inputPowerOff(void);
void inputStateOff(void);
void inputSuspend(void);
void inputStateSuspend(void);
void inputResumePrepare(void);
void inputResumeOpen(void);
void inputCut(void);
void inputStateCut(void);
void inputShutdown(void);
void inputStateShutdown(void);
void inputReset(void);
void inputScanRtcTimer(void);
void inputStateReset(void);
#if BOARD_EVENT_LOG || BOARD_DOL1001
void inputLogButton1(unsigned char event);
void inputLogButton2(unsigned char event);
#else
#define inputLogButton1(event)
#define inputLogButton2(event)
#endif
#endif
void levelMonitor2Poll(void);
void input1Bit3Changed(void);
void levelMonitor1Start(void);
void levelMonitor2Start(void);
void inputShutdownMark(void);
void inputScanMode1(unsigned int interval);
void inputScanMode2(unsigned int interval);
void input1Bit7Changed(void);
void inputNone(void);
#if ANALOG_THERMISTOR
void inputThermistorTimer(void);
#endif
#if FW_SINCE(0x01000306)
unsigned char button2HoldDone(void);
#endif

unsigned int inputReserved;
#if SOURCE_0103
unsigned int analogInput10Ticks;		/* the RTC's ticks at analog input 0x0010's last start */
#endif
unsigned char scanCount;			/* the scan's ticks */
#if INPUT_MEASURE
struct InputMeasure inputMeasure;
#endif
#if ANALOG_THERMISTOR
unsigned char inputThermistorRequest;		/* inputThermistorTimer's: the next scan starts the
						   thermistor's conversions */
#endif
unsigned char coldStart;			/* the reset cause's high nibble was 0 */
unsigned char inputShutdownMarked;			/* set by inputShutdownMark */
#if SOURCE_0103
unsigned char inputStateNext;			/* the transition inputStateRun runs (task 3) */
#endif
#if INPUT_0104
unsigned char inputTouchPending;		/* inputTouchRequest's: bit 0 a panel opened, bit 1
						   closed (inputTouchRun) */
#endif
#if INPUT_MEASURE
unsigned char inputCalibrationCommand;		/* inputCalibrationRequest's, run by task 3 */
unsigned char inputCalibrationData[0x21];
unsigned int inputCalibrationLength;
#endif
struct InputKeys inputKeys;
struct LevelMonitor levelMonitor1;		/* P11.4 (the slim's P13.7), reports 0x61 */
struct LevelMonitor levelMonitor2;		/* P12.0 (the slim's P3.1), reports 0x42 */
struct InputGroup inputGroup1;
struct InputGroup inputGroup2;
struct InputGroup inputGroup3;
struct InputHandler inputHandlerWake2;
#if !FW_SINCE(0x0100060B)
struct InputHandler inputHandler1Bit2Low;
struct InputHandler inputHandler1Bit2High;
#endif
struct InputHandler inputHandlerSerial2Request;
#if BOARD_INPUT3_LINK
struct InputHandler inputHandlerSerial2Link;
#endif
struct InputHandler inputHandlerSerial1;
#if !SOURCE_0103	/* the slim's group 3 bit 2 has none */
struct InputHandler inputHandler3Bit2;
#endif
struct InputHandler inputHandlerMultiCn;
struct InputHandler inputHandlerWake1;
struct InputHandler inputHandlerCharge;
#if FW_SINCE(0x00090502)
struct InputHandler inputHandler1Bit7;
#endif
struct InputHandler inputHandler1Bit3;
#if FW_SINCE(0x00090006)	/* 0x00080504 has no input 1 bit 0 handler */
struct InputHandler inputHandler1Bit0;
#endif
#if FW_SINCE(0x0100060B) && INPUT_BITS2_HANDLERS
struct InputHandler powerInputHandler;		/* group 2's bit 0, with the BBMC's */
#endif
#if !SOURCE_0103
struct InputDelays inputDelays;
#endif
struct InputScan inputScan;
struct PinMonitors pinMonitors;
#if FW_SINCE(0x00090203)
unsigned char intp11Level;			/* P7.7 at its last edge (INTP11) */
#endif

__sreg unsigned char inputRaw1;
__sreg unsigned char inputRaw2;
__sreg unsigned char inputRaw3;
__sreg unsigned char inputState1;
__sreg unsigned char inputState2;
__sreg unsigned char inputState3;

/* the buttons' presses: near data since 0x01000107 */
#if FW_SINCE(0x01000107)
#define BUTTON_NEAR	__near
#else
#define BUTTON_NEAR
#endif
/* a hold time from the parameters, at least 3; 0x00090206 takes its low bits (0x2e five, 0x2f six) */
#if FW_SINCE(0x00090804)
#define BUTTON_TIME(value, bits)	((value) >= 4 ? (value) : 3)
#else
#define BUTTON_TIME(value, bits)	(((value) & (bits)) >= 4 ? (value) & (bits) : 3)
#endif
BUTTON_NEAR struct ButtonPress buttonPress1;	/* pin monitor 0 (P11.5) */
BUTTON_NEAR struct ButtonPress buttonPress2;	/* pin monitor 1 (P4.6) */
#if FW_SINCE(0x01000306)
__near unsigned char holdTicks;			/* RTC ticks P4.6 held with P11.5 */
__near unsigned char holdReached;		/* holdTicks reached buttonPress2.time2 + 1 */
#endif

#if SOURCE_0103
/* the slim's power transitions run in task 3 (event flag 2, bit 0x0400): the caller names one */
void inputStateRequest(unsigned char state)
{
	inputStateNext = state;
	task3SetFlag(2, 0x0400);
}

void inputStateRun(void)
{
	switch (inputStateNext) {
	case 0:
		inputInit();
		break;
#if INPUT_MEASURE
	case INPUT_STATE_ON:
		inputStateOn();
		break;
#endif
	case INPUT_STATE(1):
		inputPowerOff();
		break;
	case INPUT_STATE(2):
		inputStateOff();
		break;
	case INPUT_STATE(3):
		inputSuspend();
		break;
	case INPUT_STATE(4):
		inputStateSuspend();
		break;
	case INPUT_STATE(5):
		inputResumePrepare();
		break;
	case INPUT_STATE(6):
		inputResumeOpen();
		break;
	case INPUT_STATE(7):
		inputCut();
		break;
	case INPUT_STATE(8):
		inputStateCut();
		break;
	case INPUT_STATE(9):
		inputShutdown();
		break;
	case INPUT_STATE(10):
		inputStateShutdown();
		break;
	case INPUT_STATE(11):
		inputReset();
		break;
	case INPUT_STATE(12):
		inputStateReset();
		break;
	}
	if (stateGet() & 0x8000)
		powerReady(3);
}

#if INPUT_0104
/* a panel opened (mask bit 0) or closed (bit 1) by task 3 (inputTouchRun), waited for up to
   timeout ticks (in steps of four): 0x80 when it was not done in time. Only USS-1002's 0x0105
   calls it (request 8's 0x08d0) */
unsigned char inputTouchRequest(unsigned char mask, unsigned char timeout)
{
	unsigned char steps;

	dis_dsp();
	inputTouchPending |= mask;
	ena_dsp();
	task3SetFlag(2, 0x1000);
	if (timeout == 0)
		return 0;
	steps = (unsigned char)(timeout + 4 - 1) >> 2;
	while (steps-- != 0) {
		dly_tsk(1);
		if (!(inputTouchPending & mask))
			return 0;
	}
	return 0x80;
}

/* task 3's event 0x1000 (which it does not wait for) */
void inputTouchRun(void)
{
	unsigned char pending;

	pending = inputTouchPending;
	if (pending & 1)
		touchOpen(1);
	if (pending & 2)
		touchClose(1);
	dis_dsp();
	inputTouchPending &= ~pending;
	ena_dsp();
}
#endif

#if INPUT_MEASURE
/* the analog sticks' calibration asked by serial1's commands: run by task 3 (event 0x2000,
   inputCalibrationRun), answered on the serial link. 0x81 while one is running */
unsigned char inputCalibrationRequest(unsigned char command, unsigned char *data,
				      unsigned int length)
{
	dis_dsp();
	if (inputCalibrationCommand != 0) {
		ena_dsp();
		return 0x81;
	}
	inputCalibrationCommand = command;
	inputCalibrationLength = length;
	memcpy(inputCalibrationData, data, length);
	ena_dsp();
	task3SetFlag(2, 0x2000);
	return 0;
}

/* task 3's event 0x2000 */
void inputCalibrationRun(void)
{
	unsigned char status = 0;
	unsigned char length = 0;
	unsigned char *data = NULL;

	switch (inputCalibrationCommand) {
	case INPUT_CALIBRATION_SET:
		if (inputCalibrationLength == 1) {
			switch (inputCalibrationData[0]) {
			case 0:
				analogCalibrationReset();
				break;
			case 1:
				analogCalibrationReset();
				analogCalibrationSave();
				break;
			case 3:
				analogCalibrationDefault();
				break;
			case 2:
				analogCalibrationDefault();
				analogCalibrationSave();
				break;
			default:
				status = 0x33;
				break;
			}
		} else {
			status = 0x32;
		}
		break;
	case INPUT_CALIBRATION_READ:
		if (inputCalibrationLength == 0) {
			analogStoreRead(inputCalibrationData, 0, inputCalibrationLoaded);
			return;
		}
		status = 0x32;
		break;
	case INPUT_CALIBRATION_WRITE:
		if (inputCalibrationLength == 0x10) {
			analogStoreWrite(inputCalibrationData, 0, inputCalibrationStored);
			return;
		}
		status = 0x32;
		break;
	}
	inputCalibrationAnswer(status, data, length);
}

/* the request's answer: the serial link's, and the next request may come */
void inputCalibrationAnswer(unsigned char status, unsigned char *data, unsigned char length)
{
	serial.command |= 0x8000;
	serial.status = status;
	serial.data = data;
	serial.dataLength = length;
	serialSetAnswer(SERIAL_ANSWER);
	serialPostAnswer();
	dis_dsp();
	inputCalibrationCommand = 0;
	ena_dsp();
}

/* analogStoreRead's: the calibration read into the request's data, 0xe2 when it failed */
void inputCalibrationLoaded(unsigned char command, unsigned char result)
{
	unsigned char status = 0;
	unsigned char length = 0x10;
	unsigned char *data = inputCalibrationData;

	if (result) {
		status = 0xe2;
		data = NULL;
		length = 0;
	}
	inputCalibrationAnswer(status, data, length);
}

/* analogStoreWrite's */
void inputCalibrationStored(unsigned char command, unsigned char result)
{
	unsigned char status = 0;

	if (result)
		status = 0xe2;
	inputCalibrationAnswer(status, NULL, 0);
}
#endif

void inputInit(void)
{
	struct TimerHandler timer;
	struct PinConfig config;

#if !INPUT_0104
	inputReserved = 0;
#endif
	if ((getResetCause() & 0xf0) == 0)
		coldStart = 1;
	PM3.0 = 1;
#if BOARD_DOL1001
	PM3.1 = 0;
	P3.1 = 0;
	PM6.5 = 1;
#else
	PM1.7 = 0;
	P1.7 = 0;
	PM12.0 = 1;
	analogInput10Init();
#endif
	intp1Enable(0);
	intp13Enable(0);
	intp7Enable(0);
#if BOARD_DOL1001
	intp8Enable(0);
#endif
	intp11Enable(0);
	intp11Level = 1;
	inputRaw1 = 0xff;
	inputState1 = 0xff;
	inputGroup1.prev = 0xff;
	inputGroup1.changed = 0;
	inputGroup1.pending = 0xa1;
	inputGroup1.enable = 0xfb;	/* bit 2 is not watched */
	inputGroup1.bits = inputBits1;
	inputGroup1.count = inputBits1Count;
	inputRaw2 = 0;
	inputState2 = 0;
	inputGroup2.prev = 0;
	inputGroup2.changed = 0;
	inputGroup2.pending = 0;
	inputGroup2.enable = 0x0f;
	inputGroup2.bits = inputBits2;
	inputGroup2.count = inputBits2Count;
#if INPUT_0104
	inputRaw3 = 0;
	inputState3 = 0;
	inputGroup3.prev = 0;
	inputGroup3.changed = 0;
	inputGroup3.pending = 0x02;
	inputGroup3.enable = 0x03;
#else
	inputRaw3 = 0x04;
	inputState3 = 0x04;
	inputGroup3.prev = 0x04;
	inputGroup3.changed = 0;
	inputGroup3.pending = 0x26;
	inputGroup3.enable = 0x3f;
#endif
	inputGroup3.bits = inputBits3;
	inputGroup3.count = inputBits3Count;
	inputHandlerWake2.type = 1;
	inputHandlerWake2.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerWake2.handler = stateInputWake2;
	inputHandlerSerial2Request.type = 0;
	inputHandlerSerial2Request.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerSerial2Request.handler = inputNone;
	inputHandlerSerial2Link.type = 0;
	inputHandlerSerial2Link.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerSerial2Link.handler = inputNone;
	inputHandlerSerial1.type = 1;
	inputHandlerSerial1.edges = INPUT_EDGE_HIGH;
	inputHandlerSerial1.handler = SERIAL1_INPUT_HANDLER;
	inputHandlerMultiCn.type = 1;
	inputHandlerMultiCn.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerMultiCn.handler = inputMultiCnChanged;
	inputHandlerWake1.type = 1;
	inputHandlerWake1.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerWake1.handler = stateInputWake1;
	/* the charge's and bit 7's handlers stay type 0 */
	inputHandler1Bit3.type = 1;
	inputHandler1Bit3.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandler1Bit3.handler = input1Bit3Changed;
	inputHandler1Bit0.type = 1;
	inputHandler1Bit0.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandler1Bit0.handler = input1Bit0Changed;
#if INPUT_BITS2_HANDLERS
	powerInputHandler.type = 0;
	powerInputHandler.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	powerInputHandler.handler = powerInputChanged;
#endif
	config.reload = 0x40;
	config.handler = button1Held;
	pinMonitor0Set(&config);
	pinMonitor0Enable(0);
	button1Reset();
	config.reload = 0x40;
	config.handler = button2Held;
	pinMonitor1Set(&config);
	pinMonitor1Enable(0);
	button2Reset();
	config.reload = 3;
	config.handler = pinMonitor2Expired;
	pinMonitor2Set(&config);
	pinMonitor2Enable(0);
	inputKeys.state = 0;
	inputKeys.events = 0;
#if ANALOG_THERMISTOR
	inputThermistorRequest = 0;
	analogThermistorInit();
#endif
	inputShutdownMarked = 0;
	levelMonitor1.enable = 0;
	levelMonitor2.enable = 0;
	touchClearPanels();
#if ANALOG_LIMITS
	analogAxesReset();
#endif
	scanCount = 0;
	analogInput10Ticks = 0;
	inputScan.mode = 0;
	inputScan.interval = 0;
	inputScan.hold = 0;
	timer.handler = inputScanTimer;
	timerSetHandler(INPUT_SCAN_TIMER, &timer);
	timer.handler = inputScanRtcTimer;
	timerSetHandler(INPUT_SCAN_RTC_TIMER, &timer);
#if ANALOG_THERMISTOR
	timer.handler = inputThermistorTimer;
	timerSetHandler(INPUT_THERMISTOR_TIMER, &timer);
	timerStart(INPUT_THERMISTOR_TIMER, 2);
#endif
#if INPUT_MEASURE
	memset(&inputMeasure, 0, sizeof(inputMeasure));
	inputMeasure.only5 = 0;
	inputScanMode1(1);
	adcOpenForBoard();
#endif
#if INPUT_0104
	inputTouchPending = 0;
#endif
}
#else
void inputInit(void)
{
	struct TimerHandler timer;
	struct PinConfig config;

	inputReserved = 0;
#if FW_SINCE(0x01000104)
	if ((getResetCause() & 0xf0) == 0)
		coldStart = 1;
#if BOARD_INPUTS_102603
	PM3.0 = 1;
	PM3.1 = 1;
	PM6.7 = 0;
	P6.7 = 0;
#elif SOURCE_0102	/* 0x00801000's WLAN line on P1.7 (BOARD_WLAN_LINE), P12.0 an input */
	PM3.0 = 1;
	PM1.7 = 0;
	P1.7 = 0;
	PM12.0 = 1;
#else
	PM3.0 = 1;
	PM3.1 = 0;
	P3.1 = 0;
	PM6.7 = 1;
#endif
#elif FW_SINCE(0x00090804)
	/* before 0x01000104 every start is cold, and the settings' wlanLine picks the WLAN's
	   line: P3.1 driven low, or P6.7 (0x00090206 and 0x00090502 set neither here) */
	coldStart = 1;
	if (configGet()->CONFIG_WLAN_LINE) {
		PM3.0 = 1;
		PM3.1 = 0;
		P3.1 = 0;
		PM6.7 = 1;
	} else {
		PM3.0 = 1;
		PM3.1 = 1;
		PM6.7 = 0;
		P6.7 = 0;
	}
#elif FW_SINCE(0x00090502)
	coldStart = 1;
#endif
	intp1Enable(0);
	intp2Enable(0);
	intp13Enable(0);
	intp7Enable(0);
	intp4Enable(0);
	intp3Enable(0);
	intp10Enable(0);
	intp8Enable(0);
	intp11Enable(0);
#if FW_SINCE(0x00090203)
	intp11Level = 1;
#endif
#if FW_SINCE(0x00090006)
	inputRaw1 = 0xff;
	inputState1 = 0xff;
	inputGroup1.prev = 0xff;
	inputGroup1.changed = 0;
	inputGroup1.pending = 0xa1;
#else
	/* 0x00080504: bit 0 has no handler (and no pending report) */
	inputRaw1 = 0xfe;
	inputState1 = 0xfe;
	inputGroup1.prev = 0xfe;
	inputGroup1.changed = 0;
#if FW_SINCE(0x00080302)
	inputGroup1.pending = 0xa0;
#else
	inputGroup1.pending = 0x20;	/* 0x00080003: nor bit 7 */
#endif
#endif
#if FW_SINCE(0x0100060B)
	inputGroup1.enable = 0xfb;	/* bit 2 is not watched */
#elif !FW_SINCE(0x00090006)
	inputGroup1.enable = 0xfe;	/* 0x00080504: bit 0 is not watched */
#else
	inputGroup1.enable = 0xff;
#endif
	inputGroup1.bits = inputBits1;
	inputGroup1.count = inputBits1Count;
	inputRaw2 = 0;
	inputState2 = 0;
	inputGroup2.prev = 0;
	inputGroup2.changed = 0;
	inputGroup2.pending = 0;
	inputGroup2.enable = 0x0f;
	inputGroup2.bits = inputBits2;
	inputGroup2.count = inputBits2Count;
	inputRaw3 = 0x04;
	inputState3 = 0x04;
	inputGroup3.prev = 0x04;
	inputGroup3.changed = 0;
#if BOARD_INPUT3_PINS && ERNIE_BOARD != 0x00406000 && (!BOARD_INPUTS_102603 || HW_IRT001) && \
    FW_SINCE(0x00090203)	/* 0x00601000: PCH-1000's, with the pins; 0x00090009 dispatches bit 1 (intp11Low) */
	inputGroup3.pending = 0x24;
	inputGroup3.enable = 0x3d;
#else
	inputGroup3.pending = 0x26;
	inputGroup3.enable = 0x3f;
#endif
	inputGroup3.bits = inputBits3;
	inputGroup3.count = inputBits3Count;
	inputHandlerWake2.type = 1;
	inputHandlerWake2.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerWake2.handler = stateInputWake2;
#if !FW_SINCE(0x0100060B)
	inputHandler1Bit2Low.type = 1;
	inputHandler1Bit2Low.edges = INPUT_EDGE_LOW;
	inputHandler1Bit2Low.handler = input1Bit2Low;
	inputHandler1Bit2High.type = 1;
	inputHandler1Bit2High.edges = INPUT_EDGE_HIGH;
	inputHandler1Bit2High.handler = input1Bit2High;
#endif
#if BOARD_SERIAL2
	inputHandlerSerial2Request.type = 1;
#if FW_SINCE(0x01000104)
	inputHandlerSerial2Request.edges = INPUT_EDGE_HIGH;
#else
	inputHandlerSerial2Request.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
#endif
	inputHandlerSerial2Request.handler = serial2InputRequest;
#if BOARD_INPUT3_LINK
	inputHandlerSerial2Link.type = 1;
	inputHandlerSerial2Link.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerSerial2Link.handler = serial2InputLink;
#endif
#else
	inputHandlerSerial2Request.type = 0;
	inputHandlerSerial2Request.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerSerial2Request.handler = inputNone;
	inputHandlerSerial2Link.type = 0;
	inputHandlerSerial2Link.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerSerial2Link.handler = inputNone;
#endif
	inputHandlerSerial1.type = 1;
#if FW_SINCE(0x00090502)
	inputHandlerSerial1.edges = INPUT_EDGE_HIGH;
#else
	inputHandlerSerial1.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
#endif
	inputHandlerSerial1.handler = SERIAL1_INPUT_HANDLER;
	inputHandlerMultiCn.type = 1;
	inputHandlerMultiCn.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerMultiCn.handler = inputMultiCnChanged;
	inputHandler3Bit2.type = 1;
	inputHandler3Bit2.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandler3Bit2.handler = serialAuthInput;
	inputHandlerWake1.type = 1;
	inputHandlerWake1.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandlerWake1.handler = stateInputWake1;
	inputHandlerCharge.type = 1;
	inputHandlerCharge.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
#if FW_SINCE(0x0100060B)
	inputHandlerCharge.handler = chargeUpdateLater;
#else
	inputHandlerCharge.handler = chargeUpdateSoon;
#endif
#if FW_SINCE(0x00090502)
	inputHandler1Bit7.type = 1;
	inputHandler1Bit7.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandler1Bit7.handler = input1Bit7Changed;
#endif
	inputHandler1Bit3.type = 1;
	inputHandler1Bit3.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandler1Bit3.handler = input1Bit3Changed;
#if FW_SINCE(0x00090006)
	inputHandler1Bit0.type = 1;
	inputHandler1Bit0.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	inputHandler1Bit0.handler = input1Bit0Changed;
#endif
#if FW_SINCE(0x0100060B) && INPUT_BITS2_HANDLERS
	powerInputHandler.type = 0;
	powerInputHandler.edges = INPUT_EDGE_LOW | INPUT_EDGE_HIGH;
	powerInputHandler.handler = powerInputChanged;
#endif
	config.reload = 0x40;
	config.handler = button1Held;
	pinMonitor0Set(&config);
	pinMonitor0Enable(0);
	button1Reset();
	config.reload = 0x40;
	config.handler = button2Held;
	pinMonitor1Set(&config);
	pinMonitor1Enable(0);
	button2Reset();
	config.reload = 3;
	config.handler = pinMonitor4Expired;
	pinMonitor4Set(&config);
	pinMonitor4Enable(0);
	config.reload = 3;
	config.handler = pinMonitor3Expired;
	pinMonitor3Set(&config);
	pinMonitor3Enable(0);
	config.reload = 3;
	config.handler = pinMonitor2Expired;
	pinMonitor2Set(&config);
	pinMonitor2Enable(0);
	config.reload = 3;
	config.handler = pinMonitor5Expired;
	pinMonitor5Set(&config);
	pinMonitor5Enable(0);
	config.reload = 0;
	config.handler = pinMonitor6Expired;
	pinMonitor6Set(&config);
	pinMonitor6Enable(0);
#if BOARD_TOUCH_RESET
	inputDelays.flag40 = 0;
	inputDelays.flag80 = 0;
#endif
#if BOARD_MOTION
	inputDelays.motionInfo = 0;
#endif
	inputDelays.analog80 = 0;
	inputDelays.latchOn = 0;
	inputKeys.state = 0;
	inputKeys.events = 0;
#if FW_SINCE(0x00090502)
	inputShutdownMarked = 0;
	levelMonitor1.enable = 0;
	levelMonitor2.enable = 0;
#endif
#if FW_SINCE(0x00080502)	/* 0x00080307 leaves the scan as it is and has no RTC timer */
	inputScan.mode = 0;
	inputScan.interval = 0;
	inputScan.hold = 0;
	timer.handler = inputScanTimer;
	timerSetHandler(INPUT_SCAN_TIMER, &timer);
	timerSetHandler(INPUT_SCAN_RTC_TIMER, &timer);
#else
	timer.handler = inputScanTimer;
	timerSetHandler(INPUT_SCAN_TIMER, &timer);
#endif
}
#endif

#if INPUT_MEASURE
/* the slim's 0x0105, state 1 (stateOnEnter): the ADC closed, the scan in mode 2, and the next
   measure of five runs only */
void inputStateOn(void)
{
	adcCloseForBoard();
	inputScanMode2(1);
	inputMeasure.only5 = 1;
}
#endif

void inputResumePrepare(void)
{
	intp1Enable(0);
	intp13Enable(0);
#if (BOARD_INTP11 || BOARD_102603 || ERNIE_BOARD == 0x00406000 || FW_0302) && !FW_SINCE(0x00090203)	/* 0x00102603's does nothing; PCH-1000's 0x00090007 has it */
	intp11Enable(0);
#endif
#if FW_0302
	/* 0x00080302: none of the wake inputs */
#elif SOURCE_0103
	intp7Enable(0);
#if BOARD_DOL1001
	intp8Enable(0);
#endif
#elif FW_SINCE(0x00080302)	/* 0x00080003 leaves the other interrupts as they are */
	intp2Enable(0);
	intp7Enable(0);
	intp4Enable(0);
	intp3Enable(0);
	intp10Enable(0);
	intp8Enable(0);
#endif
#if !FW_SINCE(0x00080502)
	inputScan.hold = 0;
	inputScan.interval = 1;
	timerStart(INPUT_SCAN_TIMER, 1);
#else
	inputScanMode1(1);
#endif
}

void inputResumeOpen(void)
{
	union PowerRequest mode;

	inputKeysOpen();
#if SOURCE_0104
	touchOpen(0);
#else
	touchOpen();
#endif
	mode = *stateGetWakeupFactor();
	if (!mode.bits.notify)
		analogCalibrationLoad();
#if FW_SINCE(0x0100010B)
	analogInit();
#endif
	adcOpenForBoard();
#if FW_0302
	/* no line on P12.7 */
#elif BOARD_INPUTS_102603 && !FW_SINCE(0x00090502)
	P127 = 1;
#elif BOARD_INPUTS_102603
	P12 |= 0x80;
#endif
	inputGroup1.pending |= 0x08;
#if (BOARD_INPUTS_102603 || (!FW_SINCE(0x00090502) && BOARD_IS(0x00411000))) && \
    !(HW_IRT001 && !FW_SINCE(0x00090502))
#if (HW_102603 || FW_0302) && !FW_SINCE(0x00090206)
	inputDelays.analog80 = 0x1c;	/* 0x00102603's 0x00090009 and 0x00102403's 0x00090204 start channel 8 */
#else
	inputDelays.latchOn = 0x1c;
#endif
#endif
#if BOARD_MOTION
	if (elmoVersion0() == 0xff)
		motionOpen();
	motion.status = 0;
	motion.info[0].value = 0;
	motion.info[1].value = 0;
#endif
	inputRequestInit();
	return;
}

#if !FW_SINCE(0x00090502)
/* 0x00090206: no wake from INTP10 at power-off; the multi-connector off */
void inputPowerOff(void)
{
#if SOURCE_0104
	touchClose(0);
#else
	touchClose();
#endif
#if BOARD_MOTION
	motionClose();
#endif
	adcCloseForBoard();
	inputKeysClose();
	boardMultiCnOutputOff();
#if BOARD_INPUTS_102603 && !FW_0302	/* 0x00080302's P5.4 is the button */
	P127 = 0;
	P5.4 = 0;
#endif
	analogLatchInit();
}
#elif SOURCE_0103
/* the slim reads the wake mask and wakes from nothing at power-off */
void inputPowerOff(void)
{
#if STATE_WAKE_HIGH
	/* DOL-1002: the wake factor's bit from the state */
	if (!(unsigned char)stateGetWakeBit(2)) {
#elif !INPUT_MEASURE	/* the slim's 0x0105 reads no mask */
	unsigned long flags;

	flags = stateGetWakeMask();
#if BOARD_DOL1001
	if ((flags & 0x00000004) == 0) {
#endif
#endif
#if BOARD_DOL1001
		intp7Enable(1);
		if (!P3.0) {
			pinMonitor2Enable(1);
			pinMonitors.pin[2].last = 0;
			inputScanHold(0x1a);
		}
	}
#endif
#if SOURCE_0104
	touchClose(0);
#else
	touchClose();
#endif
	inputKeysClose();
	analogStop();
	adcCloseForBoard();
}
#else
void inputPowerOff(void)
{
#if FW_SINCE(0x00090804)	/* 0x00090502: no wake from INTP10 at power-off */
	unsigned long flags;

	flags = stateGetWakeMask();
	if ((flags & 0x00010000) == 0) {
		intp10Enable(1);
		if (!BOARD_MONITOR5_PIN) {
			pinMonitor5Enable(1);
			pinMonitors.pin[5].last = 0;
			inputScanHold(0x1a);
		}
	}
#endif
#if SOURCE_0104
	touchClose(0);
#else
	touchClose();
#endif
#if BOARD_MOTION
	motionClose();
#endif
#if FW_SINCE(0x0100010B)
	inputKeysClose();
	analogStop();
	adcCloseForBoard();
#if BOARD_INPUTS_102603
#if HW_IRT001
	P127 = 0;
#else
	P12 &= (unsigned char)~0x80;
#endif
	P5.4 = 0;
#endif
#else
	adcCloseForBoard();
	inputKeysClose();
#if BOARD_INPUTS_102603
#if HW_IRT001
	P127 = 0;
#else
	P12 &= (unsigned char)~0x80;
#endif
	P5.4 = 0;
#endif
#endif
	analogLatchInit();
	return;
}
#endif

void inputStateOff(void)
{
#if !FW_SINCE(0x00080302)
	/* 0x00080003: the scan at its fastest, no wake interrupts */
	inputScan.interval = 1;
	inputScan.hold = 0;
	timerStart(INPUT_SCAN_TIMER, inputScan.interval);
}
#elif SOURCE_0103
#if !BOARD_DOL1001
	intp7Enable(0);
#endif
	intp13Enable(1);
	intp1Enable(1);
#if BOARD_DOL1001
	if (coldStart && !P4.6)
#else
	if (coldStart && !P7.6)
#endif
		inputScanHold(0x754);
	else
		inputScanMode2(1);
	coldStart = 0;
}
#elif FW_0302
	/* 0x00080302: no wake inputs, the scan back to every tick */
	inputScan.interval = 1;
	inputScan.hold = 0;
	timerStart(INPUT_SCAN_TIMER, inputScan.interval);
}
#else
	intp7Enable(0);
	intp4Enable(0);
	intp3Enable(0);
#if !FW_SINCE(0x00090502)
	/* 0x00090206: INTP10 off, no cold-start hold */
	intp10Enable(0);
#if !FW_SINCE(0x00090006) && BOARD_OFF_WAKE
	/* 0x00080504: INTP1 on too, and scan mode 2 whatever P4.6 */
	intp1Enable(1);
	intp13Enable(1);
	intp11Enable(1);
#if !FW_SINCE(0x00080502)
	/* 0x00080307: the one scan timer, slowed down */
	inputScan.interval = 0x7d;
	inputScan.hold = 0;
	timerStart(INPUT_SCAN_TIMER, inputScan.interval);
#else
	inputScanMode2(1);
#endif
#elif BOARD_OFF_WAKE
	intp13Enable(1);
#if BOARD_INTP11	/* not PCH-1000's 0x00090007 */
	intp11Enable(1);
#endif
	if (!BOARD_BUTTON2_PIN)
		inputScanMode1(1);
	else {
		intp1Enable(1);
		inputScanMode2(1);
	}
#elif HW_IS(0x00102403) && !FW_SINCE(0x00080502)
	/* 0x00080307: the one scan timer, at the fast rate */
	inputScan.interval = 1;
	inputScan.hold = 0;
	timerStart(INPUT_SCAN_TIMER, inputScan.interval);
#else
	inputScanMode1(1);
#endif
#elif BOARD_OFF_WAKE
#if !FW_SINCE(0x00090804)
	intp10Enable(0);	/* 0x00090502's INTP10 is still off here */
#endif
	intp13Enable(1);
	intp1Enable(1);
#if BOARD_INTP11
	intp11Enable(1);
#endif
	if (coldStart && !BOARD_BUTTON2_PIN)
		inputScanHold(0x754);
	else
		inputScanMode2(1);
#else
	inputScanMode1(1);
#endif
#if FW_SINCE(0x00090502)
	coldStart = 0;
#endif
}
#endif

void inputShutdown(void)
{
#if SOURCE_0104
	touchClose(0);
#else
	touchClose();
#endif
#if BOARD_MOTION
	motionClose();
#endif
#if FW_SINCE(0x0100010B)
	inputKeysClose();
	analogStop();
	adcCloseForBoard();
#else
	adcCloseForBoard();
	inputKeysClose();
#if !FW_SINCE(0x00090502)
	boardMultiCnOutputOff();	/* 0x00090206 turns the multi-connector off here */
#endif
#endif
#if !FW_SINCE(0x00080302)
	/* 0x00080003 clears level monitor 1 here: its inputStateShutdown starts none */
	levelMonitor1.last = 0;
	levelMonitor1.now = 0;
	levelMonitor1.state = 0;
#endif
}

void inputStateShutdown(void)
{
#if FW_SINCE(0x00080302)
	levelMonitor1Start();
#endif
#if FW_SINCE(0x00090502)	/* 0x00090206 has no mark */
	inputShutdownMark();
#endif
	timerStop(INPUT_SCAN_TIMER);
#if FW_SINCE(0x00080502)	/* 0x00080307 has one scan timer */
	timerStop(INPUT_SCAN_RTC_TIMER);
#endif
}

void inputCut(void)
{
#if SOURCE_0104
	touchClose(0);
#else
	touchClose();
#endif
#if BOARD_MOTION
	motionClose();
#endif
#if FW_SINCE(0x0100010B)
	inputKeysClose();
	analogStop();
	adcCloseForBoard();
#else
	adcCloseForBoard();
	inputKeysClose();
#if !FW_SINCE(0x00090502)
	boardMultiCnOutputOff();	/* 0x00090206 turns the multi-connector off here */
#endif
#endif
#if !FW_SINCE(0x00080302)
	/* 0x00080003 has no inputStateCut: level monitor 2 and the scan started here */
	levelMonitor2.last = 0;
	levelMonitor2.now = 0;
	levelMonitor2.state = 0;
	inputScan.interval = 1;
	timerStart(INPUT_SCAN_TIMER, 1);
#endif
}

#if FW_SINCE(0x00080302)
void inputStateCut(void)
{
	levelMonitor2Start();
	levelMonitor1Start();
#if !FW_SINCE(0x00080502)
	inputScan.interval = 1;
	timerStart(INPUT_SCAN_TIMER, 1);
#else
	inputScanMode2(1);
#endif
}
#endif

#if FW_0302
/* 0x00080302: no wake inputs to arm */
void inputSuspend(void)
{
	touchClose();
#if BOARD_MOTION
	motionClose();
#endif
	adcCloseForBoard();
	inputKeysClose();
}
#else
void inputSuspend(void)
{
#if STATE_WAKE_BITS
	/* DOL-1002 and the slim's 0x0105: the wake factors' bits from the state */
	if (!(unsigned char)stateGetWakeBit(2)) {
		intp7Enable(1);
		if (!P3.0) {
			pinMonitor2Enable(1);
			pinMonitors.pin[2].last = 0;
			inputScanHold(0x1a);
		}
	}
#if STATE_WAKE_HIGH
	if (!(unsigned char)stateGetWakeBit(0x1e))
		intp8Enable(1);
#endif
#elif FW_SINCE(0x00080302)	/* 0x00080003 wakes from nothing here */
	unsigned long flags;

	flags = stateGetWakeMask();
#endif
#if SOURCE_0103
#if !STATE_WAKE_BITS
	if ((flags & 0x00000004) == 0) {
		intp7Enable(1);
		if (!P3.0) {
			pinMonitor2Enable(1);
			pinMonitors.pin[2].last = 0;
			inputScanHold(0x1a);
		}
	}
#endif
#if BOARD_DOL1001 && !STATE_WAKE_HIGH
	if ((flags & 0x40000000) == 0)
		intp8Enable(1);
#endif
#elif !FW_SINCE(0x00080302)
#elif !FW_SINCE(0x00090502)
	/* 0x00090206 turns a pin's interrupt on only while the pin is high: a low pin is
	   monitored at once, and its interrupt turns itself off at the edge */
	if ((flags & 0x00000004) == 0) {
		if (!P3.0) {
			pinMonitor4Enable(1);
			pinMonitors.pin[4].last = 0;
#if FW_SINCE(0x00080502)	/* 0x00080307 holds nothing */
			inputScanHold(0x1a);
#endif
		} else
			intp3Enable(1);
	}
	if ((flags & 0x00000020) == 0) {
		if (!P3.1) {
			pinMonitor3Enable(1);
			pinMonitors.pin[3].last = 0;
#if FW_SINCE(0x00080502)	/* 0x00080307 holds nothing */
			inputScanHold(0x1a);
#endif
		} else
			intp4Enable(1);
	}
	if ((flags & 0x00000008) == 0) {
#if BOARD_INPUTS_102603
		if (!P14.1) {
			pinMonitor2Enable(1);
			pinMonitors.pin[2].last = 0;
#if FW_SINCE(0x00080502)	/* 0x00080307 holds nothing */
			inputScanHold(0x1a);
#endif
		} else
			intp7Enable(1);
#endif
	}
	if ((flags & 0x00010000) == 0) {
		if (!BOARD_MONITOR5_PIN) {
			pinMonitor5Enable(1);
			pinMonitors.pin[5].last = 0;
#if FW_SINCE(0x00080502)	/* 0x00080307 holds nothing */
			inputScanHold(0x1a);
#endif
		} else
			intp10Enable(1);
	}
#else
	if ((flags & 0x00000004) == 0) {
		intp3Enable(1);
		if (!P3.0) {
			pinMonitor4Enable(1);
			pinMonitors.pin[4].last = 0;
			inputScanHold(0x1a);
		}
	}
#if BOARD_PIN3_102603 || !FW_SINCE(0x00090804)
	if ((flags & 0x00000020) == 0) {
		intp4Enable(1);
		if (!P3.1) {
			pinMonitor3Enable(1);
			pinMonitors.pin[3].last = 0;
			inputScanHold(0x1a);
		}
	}
#elif !FW_SINCE(0x01000104)
	/* before 0x01000104 P3.1 wakes too, unless it drives the WLAN's line */
	if ((flags & 0x00000020) == 0 && configGet()->CONFIG_WLAN_LINE == 0) {
		intp4Enable(1);
		if (!P3.1) {
			pinMonitor3Enable(1);
			pinMonitors.pin[3].last = 0;
			inputScanHold(0x1a);
		}
	}
#endif
	if ((flags & 0x00000008) == 0) {
#if BOARD_INPUTS_102603
		intp7Enable(1);
		if (!P14.1) {
			pinMonitor2Enable(1);
			pinMonitors.pin[2].last = 0;
			inputScanHold(0x1a);
		}
#endif
	}
	if ((flags & 0x00010000) == 0) {
		intp10Enable(1);
		if (!BOARD_MONITOR5_PIN) {
			pinMonitor5Enable(1);
			pinMonitors.pin[5].last = 0;
			inputScanHold(0x1a);
		}
	}
#endif
#if SOURCE_0104
	touchClose(0);
#else
	touchClose();
#endif
#if BOARD_MOTION
	motionClose();
#endif
#if FW_SINCE(0x0100010B)
	inputKeysClose();
	analogStop();
	adcCloseForBoard();
#if BOARD_INPUTS_102603
#if HW_IRT001
	P127 = 0;
#else
	P12 &= (unsigned char)~0x80;
#endif
#endif
#else
	adcCloseForBoard();
	inputKeysClose();
#if BOARD_INPUTS_102603
#if HW_IRT001 || (HW_IS(0x00102403) && !FW_SINCE(0x00080502))
	P127 = 0;
#else
	P12 &= (unsigned char)~0x80;
#endif
#endif
#endif
#if !STATE_WAKE_BITS	/* DOL-1002's and the slim's 0x0105 end in a jump to adcCloseForBoard */
	return;
#endif
}
#endif	/* FW_0302 */

void inputStateSuspend(void)
{
#if !FW_SINCE(0x00080307)
	/* 0x00080003 and 0x00080302: no wake inputs, as inputStateOff: the scan back to every tick */
	inputScan.interval = 1;
	inputScan.hold = 0;
	timerStart(INPUT_SCAN_TIMER, inputScan.interval);
#elif BOARD_OFF_WAKE
	intp1Enable(1);
	intp13Enable(1);
#if BOARD_INTP11 && !FW_SINCE(0x00090203)
	intp11Enable(1);
#endif
#if !FW_SINCE(0x00080502)
	/* 0x00080307: the one scan timer, slowed down after a hold */
	inputScan.interval = 0x7d;
	inputScanHold(0x1a);
	inputScan.hold = 0;
	timerStart(INPUT_SCAN_TIMER, inputScan.interval);
#else
	inputScanMode2(1);
#endif
#elif HW_IS(0x00102403) && !FW_SINCE(0x00080502)
	/* 0x00080307: the one scan timer, at the fast rate */
	inputScan.interval = 1;
	inputScan.hold = 0;
	timerStart(INPUT_SCAN_TIMER, inputScan.interval);
#else
	inputScanMode1(1);
#endif
}

void inputReset(void)
{
#if SOURCE_0104
	touchDisable(0);
	touchDisable(1);
#else
	touchDisable0();
	touchDisable1();
#endif
#if BOARD_MOTION
	motionStop();
#endif
#if FW_SINCE(0x0100010B) || !FW_SINCE(0x00080502)
	analogStop();
#else
	analogSetMode(0);
#endif
#if !SOURCE_0103
	analogLatchOff();
#endif
}

#if SOURCE_0103
void inputStateReset(void)
{
#if SOURCE_0104
	touchDisable(0);
	touchDisable(1);
#else
	touchDisable0();
	touchDisable1();
#endif
	analogStop();
}
#endif

#if !SOURCE_0103 && !SOURCE_0102	/* the slim's are USS-1001's port code (uss1001.c) */
/* P5.0-3, P8 and P11.2-3 inputs with their pull-ups (the keys button1Keys reads) */
void inputKeysOpen(void)
{
#if FW_0302
	/* 0x00080302: the ports as boardPortInit left them */
#else
	PU5 = BOARD_KEYS_P5 | PU5;
	PM5 = 0x0f | PM5;
	PU8 = 0xff;
	PM8 = 0xff;
	PU11 = 0x0c | PU11;
	PM11 = 0x0c | PM11;
#endif
}

/* and back to outputs at 0 */
void inputKeysClose(void)
{
#if FW_0302
	/* 0x00080302: the ports as boardPortInit left them */
#else
	P5 = (unsigned char)~BOARD_KEYS_P5 & P5;
	PM5 = (unsigned char)~BOARD_KEYS_P5 & PM5;
	P8 = 0;
	PM8 = 0;
	P11 = 0xf3 & P11;
	PM11 = 0xf3 & PM11;
#endif
}
#endif

/* task 3's mask 0x0008 (the scan's tick): the inputs sampled and dispatched */
#if SOURCE_0103
/* the slim's: also in states 0x0200 and 0x0400, and the groups' new states logged */
void inputProcess(void)
{
	unsigned int keys;
	unsigned int events;

	events = inputKeys.events;
	switch (stateGet() & 0x7fff) {
	case 0x0020:
		if (touch.rate == 0 && (events & 0x000c))
			touchStartFrame();
	case 0x0004:
	case 0x0008:
	case 0x0200:
	case 0x0400:
		sampleInputs1();
		sampleInputs2();
		sampleInputs3();
#if BOARD_EVENT_LOG
		if (inputGroup1.changed || inputGroup2.changed || inputGroup3.changed) {
			eventLogInput[0] = inputState1;
			eventLogInput[1] = inputState2;
			eventLogInput[2] = inputState3;
			eventLogInput[3] = 0;
			eventLogRecord(3, 1, eventLogInput, 4);
		}
#endif
		pinMonitorPoll();
#if INPUT_MEASURE
	case 0x0002:
		keys = events & 0x00f2;	/* the slim's 0x0105: and key 0x0080 */
#elif INPUT_0104
		keys = events & 0x0072;	/* DOL-1002: and key 0x0040 */
#else
		keys = events & 0x0032;
#endif
		if (keys != 0)
			analogStart(keys);
		break;
	case 0x0800:
		levelMonitor2Poll();
		break;
	case 0x0010:
		break;
	}
}
#else
void inputProcess(void)
{
	unsigned int keys;
	unsigned int events;

	events = inputKeys.events;
	switch (stateGet() & 0x7fff) {
	case 0x0020:
#if !FW_SINCE(0x00090006)	/* 0x00080504 reads the panels' identity here */
		if (events & 0x0100)
			touchIdentify0();
		if (events & 0x0200)
			touchIdentify1();
#endif
#if BOARD_MOTION
		if (events & 0x0400)
			motionInfoPoll();
#endif
		if (touch.rate == 0 && (events & 0x000c))
			touchStartFrame();
	case 0x0004:
	case 0x0008:
		sampleInputs1();
		sampleInputs2();
		sampleInputs3();
		pinMonitorPoll();
		keys = events & 0x00e3;
		if (keys != 0)
			analogStart(keys);
		break;
	case 0x0800:
		levelMonitor2Poll();
		break;
	case 0x0010:
		break;
	}
}
#endif

void sampleInputs1(void)
{
#if BOARD_INPUTS_102603
	inputRaw1.1 = P4.7;
#endif
#if BOARD_DOL1001
	/* DOL-1001: the fat board's P4.6 and P2.0; bits 3 and 6 have no pin, held high */
	inputRaw1.3 = 1;
	inputRaw1.4 = P4.6;
	inputRaw1.5 = P2.0;
	inputRaw1.6 = 1;
#elif SOURCE_0103
	inputRaw1.3 = P6.6;
	inputRaw1.4 = P7.6;
	inputRaw1.6 = P7.4;
#else
	inputRaw1.3 = BOARD_INPUT1_BIT3_PIN;
	inputRaw1.4 = BOARD_BUTTON2_PIN;
	inputRaw1.5 = BOARD_INPUT1_BIT5_PIN;
	inputRaw1.6 = BOARD_BUTTON1_PIN;
#endif
#if BOARD_INPUT1_BIT7_POLL && !BOARD_DOL1001
	inputRaw1.7 = BOARD_INPUT1_BIT7_PIN;
#endif
#if !BOARD_INPUTS_102603 && !SOURCE_0103 && !SOURCE_0102
	if (stateGet() == 0x0020)
		inputRaw1.0 = P11.0;
#endif
#if INPUT_MEASURE
	/* the slim's 0x0105: bit 3 rising from low is not an edge */
	if (inputRaw1.3 && !(inputGroup1.prev & 0x08))
		inputGroup1.prev |= 0x08;
#endif
	inputGroupUpdate(&inputRaw1, &inputState1, &inputGroup1);
#if FW_SINCE(0x00080302)
	if (inputGroup1.changed) {
	}
	sleepFactorSet4(inputState1.4 ? 0 : 1);
	sleepFactorSet7(inputState1.6 ? 0 : 1);
#else
	/* 0x00080003: the bits' complements, of which the setters keep bit 0 */
	sleepFactorSet4(~(unsigned char)inputState1.4);
	sleepFactorSet7(~(unsigned char)inputState1.6);
#endif
}

void sampleInputs2(void)
{
#if BOARD_BBMC	/* group 2: the 3G modem's lines */
	inputRaw2.2 = BOARD_INPUT2_BIT2_PIN;
	inputRaw2.1 = BOARD_INPUT2_BIT1_PIN;
	inputRaw2.0 = BOARD_INPUT2_BIT0_PIN;
	inputRaw2.3 = BOARD_INPUT2_BIT3_PIN;
	inputGroupUpdate(&inputRaw2, &inputState2, &inputGroup2);
	if (inputGroup2.changed) {
	}
#endif
}

void sampleInputs3(void)
{
#if !INPUT_0104	/* DOL-1002's samples nothing */
#if BOARD_INPUTS_102603 && (!HW_IRT001 || !FW_SINCE(0x00080302))
	inputRaw3.0 = P7.3;
	inputRaw3.1 = P7.2;
#elif BOARD_INPUT3_PINS
	inputRaw3.0 = P7.3;
#if BOARD_INPUT3_LINK
	inputRaw3.1 = P7.7;
#endif
#endif
#if SOURCE_0102	/* 0x00801000's */
	inputRaw3.0 = P0.4;
	inputRaw3.1 = P4.6;
#endif
#if BOARD_INPUT3_PORT2
	inputRaw3.2 = P2.3;
	inputRaw3.3 = P2.7;
	inputRaw3.4 = P2.5;
#endif
#if BOARD_INPUTS_102603 && !HW_IRT001
	inputRaw3.5 = P2.1;
#endif
	inputGroupUpdate(&inputRaw3, &inputState3, &inputGroup3);
#if FW_SINCE(0x00080302)	/* 0x00080003 does not look */
	if (inputGroup3.changed) {
	}
#endif
#endif
}

/* a sample debounced (a mask changes when two samples agree) and the changed and pending bits
   dispatched, lowest first */
void inputGroupUpdate(unsigned char *raw, unsigned char *state, struct InputGroup *group)
{
	unsigned char stable;
	unsigned char handled;
	unsigned char mask;
	unsigned char i;
	unsigned char j;
	unsigned char bitCount;
	unsigned char handlerCount;
	struct InputHandler *handler;

	stable = ~(group->prev ^ *raw);
	group->changed = (*state ^ *raw) & stable;
	*state ^= group->changed;
	group->prev = *raw;
	group->changed |= group->pending & stable;
	group->changed &= group->enable;
	if (group->changed != 0) {
		mask = 0x01;
		handled = 0;
		bitCount = group->count();
		for (i = 0; i < bitCount; i++) {
			if (group->changed & mask) {
				group->pending &= ~mask;
				if (group->bits[i].handlers != NULL) {
					handler = group->bits[i].handlers[0];
					handlerCount = group->bits[i].count();
					for (j = 0; j < handlerCount; ) {
						if (handler->type == 1) {
							if (((handler->edges & INPUT_EDGE_LOW) && !(*state & mask)) ||
							    ((handler->edges & INPUT_EDGE_HIGH) && (*state & mask)))
								handler->handler();
						}
						j++;
						handler = group->bits[i].handlers[j];
					}
				}
				handled |= mask;
			}
			if (group->changed == handled)
				break;
			mask <<= 1;
		}
	}
}

/* each running pin monitor: its handler called once the level held its reload ticks, the
   monitor stopped when the level changes */
#if SOURCE_0103
/* the slim's: P7.4 (monitor 0), P7.6 (1) and P3.0 (monitor 2, mask bit 0x10); DOL-1001's: no pin
   (held high), P4.6 and P3.0 */
void pinMonitorPoll(void)
{
	unsigned char level;

	if (pinMonitors.mask != 0) {
		if (pinMonitors.mask & 0x01) {
#if BOARD_DOL1001
			level = 1;
#else
			level = P7.4;
#endif
			if (pinMonitors.pin[0].last == level) {
				if (pinMonitors.pin[0].count-- == 0) {
					pinMonitor0Enable(0);
					pinMonitors.pin[0].config.handler();
				}
			} else {
				pinMonitor0Enable(0);
			}
			pinMonitors.pin[0].last = level;
		}
		if (pinMonitors.mask & 0x02) {
#if BOARD_DOL1001
			level = P4.6;
#else
			level = P7.6;
#endif
			if (pinMonitors.pin[1].last == level) {
				if (pinMonitors.pin[1].count-- == 0) {
					pinMonitor1Enable(0);
					pinMonitors.pin[1].config.handler();
				}
			} else {
				pinMonitor1Enable(0);
			}
			pinMonitors.pin[1].last = level;
		}
		if (pinMonitors.mask & 0x10) {
			level = P3.0;
			if (pinMonitors.pin[2].last == level) {
				if (pinMonitors.pin[2].count-- == 0) {
					pinMonitor2Enable(0);
					pinMonitors.pin[2].config.handler();
				}
			} else {
				pinMonitor2Enable(0);
			}
			pinMonitors.pin[2].last = level;
		}
	}
}
#else
void pinMonitorPoll(void)
{
	unsigned char level;

	if (pinMonitors.mask != 0) {
		if (pinMonitors.mask & 0x01) {
			level = BOARD_BUTTON1_PIN;
			if (pinMonitors.pin[0].last == level) {
				if (pinMonitors.pin[0].count-- == 0) {
					pinMonitor0Enable(0);
					pinMonitors.pin[0].config.handler();
				}
			} else {
				pinMonitor0Enable(0);
			}
			pinMonitors.pin[0].last = level;
		}
		if (pinMonitors.mask & 0x02) {
			level = BOARD_BUTTON2_PIN;
			if (pinMonitors.pin[1].last == level) {
				if (pinMonitors.pin[1].count-- == 0) {
					pinMonitor1Enable(0);
					pinMonitors.pin[1].config.handler();
				}
			} else {
				pinMonitor1Enable(0);
			}
			pinMonitors.pin[1].last = level;
		}
		if (pinMonitors.mask & 0x04) {
#if BOARD_INPUTS_102603
			level = P14.1;
			if (pinMonitors.pin[2].last == level) {
				if (pinMonitors.pin[2].count-- == 0) {
					pinMonitor2Enable(0);
					pinMonitors.pin[2].config.handler();
				}
			} else {
				pinMonitor2Enable(0);
#if !FW_SINCE(0x00090502) && FW_SINCE(0x00080307)	/* 0x00080003 and 0x00080302: the interrupt stays off */
				intp7Enable(1);
#endif
			}
			pinMonitors.pin[2].last = level;
#endif
		}
		if (pinMonitors.mask & 0x08) {
#if BOARD_PIN3_102603 || !FW_SINCE(0x00090804)
			level = P3.1;
			if (pinMonitors.pin[3].last == level) {
				if (pinMonitors.pin[3].count-- == 0) {
					pinMonitor3Enable(0);
					pinMonitors.pin[3].config.handler();
				}
			} else {
				pinMonitor3Enable(0);
#if !FW_SINCE(0x00090502) && FW_SINCE(0x00080307)	/* 0x00080003 and 0x00080302: the interrupt stays off */
				intp4Enable(1);
#endif
			}
			pinMonitors.pin[3].last = level;
#elif !FW_SINCE(0x01000104)
			if (configGet()->CONFIG_WLAN_LINE == 0) {
				level = P3.1;
				if (pinMonitors.pin[3].last == level) {
					if (pinMonitors.pin[3].count-- == 0) {
						pinMonitor3Enable(0);
						pinMonitors.pin[3].config.handler();
					}
				} else {
					pinMonitor3Enable(0);
				}
				pinMonitors.pin[3].last = level;
			}
#endif
		}
		if (pinMonitors.mask & 0x10) {
			level = P3.0;
			if (pinMonitors.pin[4].last == level) {
				if (pinMonitors.pin[4].count-- == 0) {
					pinMonitor4Enable(0);
					pinMonitors.pin[4].config.handler();
				}
			} else {
				pinMonitor4Enable(0);
#if !FW_SINCE(0x00090502) && FW_SINCE(0x00080307)	/* 0x00080003 and 0x00080302: the interrupt stays off */
				intp3Enable(1);
#endif
			}
			pinMonitors.pin[4].last = level;
		}
		if (pinMonitors.mask & 0x20) {
			level = BOARD_MONITOR5_PIN;
			if (pinMonitors.pin[5].last == level) {
				if (pinMonitors.pin[5].count-- == 0) {
					pinMonitor5Enable(0);
					pinMonitors.pin[5].config.handler();
				}
			} else {
				pinMonitor5Enable(0);
#if !FW_SINCE(0x00090502) && FW_SINCE(0x00080307)	/* 0x00080003 and 0x00080302: the interrupt stays off */
				intp10Enable(1);
#endif
			}
			pinMonitors.pin[5].last = level;
		}
#if !BOARD_INPUTS_102603 && FW_SINCE(0x00090502)
		if (pinMonitors.mask & 0x40) {
			level = BOARD_MONITOR6_PIN;
			if (pinMonitors.pin[6].last == level) {
				if (pinMonitors.pin[6].count-- == 0) {
					pinMonitor6Enable(0);
					pinMonitors.pin[6].config.handler();
				}
			} else {
				pinMonitor6Enable(0);
			}
			pinMonitors.pin[6].last = level;
		}
#endif
	}
}
#endif

unsigned char input1Bit4Active(void)
{
	return !inputState1.4;
}

unsigned char input1Bit6Active(void)
{
	return !inputState1.6;
}

#if !SOURCE_0103
unsigned char input1Bit1Active(void)
{
	return !inputState1.1;
}
#endif

#if !FW_SINCE(0x0100060B)
unsigned char input1Bit2Active(void)
{
	return !inputState1.2;
}
#endif

unsigned char input1Bit5Active(void)
{
#if SOURCE_0103 && !BOARD_DOL1001
	/* the slim's: something on the multi-connector (neither nothing nor 0xfe) */
	return analogGetMultiCn() != 0 && analogGetMultiCn() != 0xfe;
#else
	return !inputState1.5;
#endif
}

#if FW_SINCE(0x00090006)
unsigned char input1Bit0Active(void)
{
	return !inputState1.0;
}

#endif
unsigned char input1Bit3Active(void)
{
	return !inputState1.3;
}

unsigned char input3Bit0High(void)
{
	return inputState3.0 != 0;
}

#if !SOURCE_0103	/* the slim has none */
unsigned char input3Bit2Active(void)
{
	return !inputState3.2;
}
#endif

#if !INPUT_0104	/* not in DOL-1002 */
unsigned char input3Bit5High(void)
{
	return inputState3.5 != 0;
}
#endif

unsigned char intp11Low(void)
{
#if BOARD_INTP11_LEVEL
	return intp11Level == 0;
#else
	return inputState3.1 == 0;
#endif
}

int input2Bit0Get(void)
{
	return (unsigned char)inputState2.0;
}

int input2Bit1Get(void)
{
	return (unsigned char)inputState2.1;
}

#if BOARD_MOTION
void inputMotionInfoLater(void)
{
	inputDelays.motionInfo = 0x10;
}
#endif

#if BOARD_TOUCH_RESET
void inputFlag40Later(void)
{
	inputDelays.flag40 = 9;
}

void inputFlag80Later(void)
{
	inputDelays.flag80 = 9;
}
#endif

/*
 * The external interrupts' edge, mask and request bits: 0x00801000's 0x0102 has no INTP2, 4 and 7
 * lines (their bits written to boardDummyPin) and takes pin monitors 5 and 6 on INTP2 and INTP7
 */
#if SOURCE_0102
#define INTP2_EGP	boardDummyPin
#define INTP2_EGN	boardDummyPin
#define INTP2_MK	boardDummyPin
#define INTP2_IF	boardDummyPin
#define INTP4_EGP	boardDummyPin
#define INTP4_EGN	boardDummyPin
#define INTP4_MK	boardDummyPin
#define INTP4_IF	boardDummyPin
#define INTP7_EGP	boardDummyPin
#define INTP7_EGN	boardDummyPin
#define INTP7_MK	boardDummyPin
#define INTP7_IF	boardDummyPin
#define MONITOR5_EGP	EGP0.2
#define MONITOR5_EGN	EGN0.2
#define MONITOR5_MK	PMK2
#define MONITOR5_IF	PIF2
#define MONITOR6_EGP	EGP0.7
#define MONITOR6_EGN	EGN0.7
#define MONITOR6_MK	PMK7
#define MONITOR6_IF	PIF7
#else
#define INTP2_EGP	EGP0.2
#define INTP2_EGN	EGN0.2
#define INTP2_MK	PMK2
#define INTP2_IF	PIF2
#define INTP4_EGP	EGP0.4
#define INTP4_EGN	EGN0.4
#define INTP4_MK	PMK4
#define INTP4_IF	PIF4
#define INTP7_EGP	EGP0.7
#define INTP7_EGN	EGN0.7
#define INTP7_MK	PMK7
#define INTP7_IF	PIF7
#define MONITOR5_EGP	EGP1.2		/* INTP10 */
#define MONITOR5_EGN	EGN1.2
#define MONITOR5_MK	PMK10
#define MONITOR5_IF	PIF10
#define MONITOR6_EGP	EGP1.0		/* INTP8 */
#define MONITOR6_EGN	EGN1.0
#define MONITOR6_MK	PMK8
#define MONITOR6_IF	PIF8
#endif

#if !SOURCE_0103	/* not in the slim's */
/* the external interrupts: on (an edge chosen per pin) or off */
void intp2Enable(unsigned char enable)
{
	if (enable == 0) {
		INTP2_EGP = 0;
		INTP2_EGN = 0;
		INTP2_MK = 1;
		INTP2_IF = 0;
	}
#if BOARD_INPUTS_102603
	else {
		INTP2_EGP = 1;
		INTP2_EGN = 0;
		INTP2_IF = 0;
		INTP2_MK = 0;
	}
#endif
}
#endif

void intp1Enable(unsigned char enable)
{
#if (SOURCE_0103 || SOURCE_0102) && !BOARD_DOL1001	/* the slim's and 0x00801000's INTP10 */
	if (enable == 0) {
		EGP1.2 = 0;
		EGN1.2 = 0;
		MK2L.7 = 1;
		IF2L.7 = 0;
	} else {
		EGP1.2 = 0;
		EGN1.2 = 1;
		IF2L.7 = 0;
		MK2L.7 = 0;
	}
#else
	if (enable == 0) {
		EGP0.1 = 0;
		EGN0.1 = 0;
		PMK1 = 1;
		PIF1 = 0;
	} else {
		EGP0.1 = 0;
		EGN0.1 = 1;
		PIF1 = 0;
		PMK1 = 0;
	}
#endif
}

void pinMonitor1Set(struct PinConfig *config)
{
	pinMonitors.pin[1].config = *config;
	pinMonitors.pin[1].count = 0;
}

void pinMonitor1Enable(unsigned char enable)
{
	if (enable == 0) {
		pinMonitors.mask &= ~0x02;
	} else {
#if FW_SINCE(0x0100060B)
		pinMonitors.pin[1].last = 0;
#else
		pinMonitors.pin[1].last = P4.6;
#endif
		pinMonitors.pin[1].count = pinMonitors.pin[1].config.reload;
		pinMonitors.mask |= 0x02;
	}
}

/* pin monitor 1's handler (P4.6 held): its presses counted with the key read at the second */
#if !FW_SINCE(0x01000107)
/* before 0x01000107 the system state is checked first, and pressAnyState does not exist */
#if !FW_SINCE(0x00090203)
/* 0x00090009: no press times in the parameters; key 1 held for the sixth tick is a press */
void button2Held(void)
{
	STATE_TRANSITION_EVENT

	buttonPress2.count++;
#if FW_SINCE(0x00080302)
	if (stateGet() != button2State()) {
		button2SetState(0);
	} else
#endif
	if (buttonPress2.count < 2) {
		pinMonitor1Enable(1);
	} else if (buttonPress2.count == 2) {
		inputKeysOpen();
		dly_tsk(3);
		buttonPress2.keys = button2Keys();
		pinMonitor1Enable(1);
	} else if (buttonPress2.keys == button2Keys()) {
		switch (buttonPress2.keys) {
		case 1:
			if (buttonPress2.count == 6) {
				buttonPress2.result = buttonPress2.keys;
				STATE_TRANSITION(0x14);
			} else {
				pinMonitor1Enable(1);
			}
			break;
		}
	} else {
		buttonPress2.result = buttonPress2.keys;
		STATE_TRANSITION(0x14);
	}
}
#else
void button2Held(void)
{
	unsigned char value;
	STATE_TRANSITION_EVENT

	buttonPress2.count++;
	if (stateGet() != button2State()) {
		button2SetState(0);
	} else if (buttonPress2.count < 2) {
		pinMonitor1Enable(1);
	} else if (buttonPress2.count == 2) {
		inputKeysOpen();
		dly_tsk(3);
		buttonPress2.keys = button2Keys();
		pinMonitor1Enable(1);
		paramRead(0x2e, 1, &value);
		buttonPress2.time1 = BUTTON_TIME(value, 0x1f);
		paramRead(0x2f, 1, &value);
		buttonPress2.time2 = BUTTON_TIME(value, 0x3f);
	} else if (buttonPress2.keys == button2Keys()) {
		switch (buttonPress2.keys) {
		case 1:
		case 2:
			if (buttonPress2.count == buttonPress2.time1) {
				buttonPress2.result = buttonPress2.keys;
				STATE_TRANSITION(0x14);
				pinMonitor1Enable(1);
			} else if (buttonPress2.count == buttonPress2.time2) {
				buttonPress2.result = 2;
				STATE_TRANSITION(0x31);
			} else {
				pinMonitor1Enable(1);
			}
			break;
		}
	} else if (buttonPress2.count >= buttonPress2.time1) {
		buttonPress1.keys = 1;
		buttonPress2.result = buttonPress2.keys;
		STATE_TRANSITION(0x14);
	}
}
#endif
#else
void button2Held(void)
{
	STATE_TRANSITION_EVENT
	unsigned int state;
	unsigned char value;
#if FW_SINCE(0x01000306)
	union PowerRequest mode;
#endif

	buttonPress2.count++;
	state = stateGet();
	if (buttonPress2.count < 2) {
		pinMonitor1Enable(1);
#if FW_SINCE(0x0100060B)
		if (buttonPress2.count == 1)
			inputKeysOpen();
#endif
	} else if (buttonPress2.count == 2) {
#if !FW_SINCE(0x0100060B)
		inputKeysOpen();
		dly_tsk(3);
#endif
		buttonPress2.keys = button2Keys();
		pinMonitor1Enable(1);
		paramRead(0x2e, 1, &value);
		buttonPress2.time1 = BUTTON_TIME(value, 0x1f);
		paramRead(0x2f, 1, &value);
		buttonPress2.time2 = BUTTON_TIME(value, 0x3f);
#if SOURCE_0103
		inputLogButton2(0);
#endif
	} else if (buttonPress2.keys == button2Keys()) {
		switch (buttonPress2.keys) {
		case 1:
		case 2:
#if FW_SINCE(0x01000306)
			mode = *stateGetWakeupFactor();
			if (buttonPress2.count == buttonPress2.time1) {
				if (state != button2State() && !mode.bits.notify &&
				    !configGet()->pressAnyState) {
#else
			if (buttonPress2.count == buttonPress2.time1) {
				if (state != button2State() && !configGet()->pressAnyState) {
#endif
					button2SetState(0);
					return;
				}
#if BOARD_DOL1001
				/* DOL-1001: in state 4, transition 0x20 after a cold start of cause
				   0x32, else 0x1f */
				if (state == 0x0004) {
					buttonPress2.result = buttonPress2.keys;
					if ((getResetCause() & 0xf0) == 0 && stateGetCause() == 0x32) {
						STATE_TRANSITION(0x20);
						inputLogButton2(0x20);
					} else {
						STATE_TRANSITION(0x1f);
						inputLogButton2(0x1f);
					}
				}
#else
				buttonPress2.result = buttonPress2.keys;
				STATE_TRANSITION(0x14);
#if SOURCE_0103
				inputLogButton2(0x14);
#endif
#endif
				pinMonitor1Enable(1);
#if FW_SINCE(0x01000306)
			} else if (buttonPress2.count == buttonPress2.time2 || button2HoldDone()) {
				if (state != button2State() && state != 0x0008 && !mode.bits.notify &&
				    !configGet()->pressAnyState) {
#else
			} else if (buttonPress2.count == buttonPress2.time2) {
				if (state != button2State() && state != 0x0008 &&
				    !configGet()->pressAnyState) {
#endif
					button2SetState(0);
					return;
				}
				buttonPress2.result = 2;
#if SOURCE_0103	/* after a cause 0x18 (the slim's), transition 0x68 */
				if (stateGetCause() == 0x18)
					STATE_TRANSITION(0x68);
				else
					STATE_TRANSITION(0x31);
				inputLogButton2(0x31);
#else
				STATE_TRANSITION(0x31);
#endif
			} else {
				pinMonitor1Enable(1);
			}
			break;
		}
	} else if (buttonPress2.count >= buttonPress2.time1) {
		if (state != button2State() && !configGet()->pressAnyState) {
			button2SetState(0);
			return;
		}
		buttonPress1.keys = 1;
		buttonPress2.result = buttonPress2.keys;
		STATE_TRANSITION(0x14);
#if SOURCE_0103
		inputLogButton2(0x14);
#endif
	}
}
#endif

void intp13Enable(unsigned char enable)
{
#if BOARD_DOL1001
	/* DOL-1001: nothing (its INTP8 is powerJobOn's, INTP13 intp8Enable's) */
#elif FW_0302
	/* 0x00080302: nothing */
#elif SOURCE_0103 || SOURCE_0102	/* the slim's and 0x00801000's INTP8 */
	if (enable == 0) {
		EGP1.0 = 0;
		EGN1.0 = 0;
		MK2L.5 = 1;
		IF2L.5 = 0;
	} else {
		EGP1.0 = 0;
		EGN1.0 = 1;
		IF2L.5 = 0;
		MK2L.5 = 0;
	}
#else
	if (enable == 0) {
		EGP13 = 0;
		EGN13 = 0;
		MK0H.7 = 1;
		IF0H.7 = 0;
	} else {
		EGP13 = 0;
		EGN13 = 1;
		IF0H.7 = 0;
		MK0H.7 = 0;
	}
#endif
}

void intp11Enable(unsigned char enable)
{
#if BOARD_INTP11
	if (enable == 0) {
		EGP1.3 = 0;
		EGN1.3 = 0;
		PMK11 = 1;
		PIF11 = 0;
	} else {
		EGP1.3 = 1;
#if BOARD_INTP11_LEVEL
		EGN1.3 = 1;
#else
		EGN1.3 = 0;
#endif
		PIF11 = 0;
		PMK11 = 0;
	}
#endif
}

void pinMonitor0Set(struct PinConfig *config)
{
	pinMonitors.pin[0].config = *config;
	pinMonitors.pin[0].count = 0;
}

void pinMonitor0Enable(unsigned char enable)
{
	if (enable == 0) {
		pinMonitors.mask &= ~0x01;
	} else {
#if FW_SINCE(0x0100060B)
		pinMonitors.pin[0].last = 0;
#else
		pinMonitors.pin[0].last = BOARD_BUTTON1_PIN;
#endif
		pinMonitors.pin[0].count = pinMonitors.pin[0].config.reload;
		pinMonitors.mask |= 0x01;
	}
}

int button1Reset(void)
{
	if (pinMonitors.mask & 0x01)
		return 1;
	buttonPress1.count = 0;
	buttonPress1.keys = 0;
	buttonPress1.result = 0;
#if FW_SINCE(0x00080302)
	button1SetState(stateGet());
#endif
	return 0;
}

int button1Result(void)
{
	return buttonPress1.result;
}

#if FW_SINCE(0x00080302)
int button1State(void)
{
	return buttonPress1.state;
}

int button1SetState(unsigned int state)
{
	buttonPress1.state = state;
	return 0;
}
#endif

int button2Reset(void)
{
	if (pinMonitors.mask & 0x02)
		return 1;
	buttonPress2.count = 0;
	buttonPress2.keys = 0;
	buttonPress2.result = 0;
#if FW_SINCE(0x00080302)
	button2SetState(stateGet());
#endif
	return 0;
}

int button2Result(void)
{
	return buttonPress2.result;
}

#if FW_SINCE(0x00080302)
unsigned int button2State(void)
{
	return buttonPress2.state;
}

int button2SetState(unsigned int state)
{
	buttonPress2.state = state;
	return 0;
}
#endif

unsigned char button2Keys(void)
{
	unsigned char keys;

	keys = 0;
#if BOARD_DOL1001
	keys++;		/* DOL-1001 has no pin: released */
#else
#if SOURCE_0103
	if (P7.4)
#else
	if (BOARD_BUTTON1_PIN)
#endif
		keys++;
#endif
	return keys;
}

unsigned char keysComboA9(unsigned char *keys)
{
	return keys[0] == 0xff && keys[1] == 0xa9;
}

unsigned char keysBothButtons(unsigned char *keys)
{
	return (~keys[1] & 0x10) && (~keys[1] & 0x40);
}

unsigned char keysButtonsOnly(unsigned char *keys)
{
	return keys[0] == 0xff && keys[1] == 0xaf;
}

/* the keys held: P8, P5.0-3 and the two buttons */
unsigned char button1Keys(void)
{
	unsigned char result;
	unsigned char keys[2];

#if BOARD_DOL1001
	/* DOL-1001: no keys, its one button on P4.6 */
	keys[0] = 0xff;
	keys[1] = !P4.6 ? (unsigned char)0xbf : (unsigned char)0xff;
#else
	keys[0] = P8;
#endif
#if BOARD_DOL1001
#elif SOURCE_0103	/* the slim's keys on P7, its buttons P7.4 and P7.6 */
	keys[1] = (P7 & 0x5f) | 0xa0;
#elif SOURCE_0102	/* 0x00801000: the slim's keys, masked as the fat's */
	keys[1] = (0x5f & P7) | 0xa0;
#elif FW_0302	/* the button on P5.4, with the keys */
	keys[1] = (0x1f & P5) | ((!P4.6 ? (unsigned char)0xbf : (unsigned char)0xff) & 0xe0);
#else
	keys[1] = (0x0f & P5) | ((!P11.5 ? (unsigned char)0xef : (unsigned char)0xff) &
				 (!P4.6 ? (unsigned char)0xbf : (unsigned char)0xff) & 0xf0);
#endif
	result = 0;
	if (keysBothButtons(keys) && stateGet() == 0x0004)
		result = 3;
	else if (keysButtonsOnly(keys))
		result = 2;
	else
		result = 1;
	return result;
}

/* pin monitor 0's handler (P11.5 held) */
#if !FW_SINCE(0x00090203)
/* 0x00090009: no press times in the parameters; held to the sixth tick, both buttons a press
   (0x0b), button 1 alone 0x13 (not in state 0x0020), and to the 0x14th both keys 2 a press of
   button 2 too (0x31, with the keys closed); other keys 0x13 at once */
void button1Held(void)
{
	STATE_TRANSITION_EVENT
#if FW_SINCE(0x00080302)
	unsigned char value;
#endif

	buttonPress1.count++;
#if FW_SINCE(0x00080302)
	if (stateGet() != button1State()) {
		button1SetState(0);
	} else
#endif
	if (buttonPress1.count < 2) {
		pinMonitor0Enable(1);
	} else if (buttonPress1.count == 2) {
		inputKeysOpen();
		dly_tsk(3);
		buttonPress1.keys = button1Keys();
		pinMonitor0Enable(1);
	} else if (buttonPress1.keys == button1Keys()) {
		switch (buttonPress1.keys) {
		case 2:
			if (buttonPress1.count == 0x14) {
				buttonPress1.result = buttonPress1.keys;
				buttonPress2.result = buttonPress1.keys;
				inputKeysClose();
#if FW_SINCE(0x00080302)
				value = STATE_TRANSITION_NOMASK(0x31);
				if (value != 0)
					;
#else
				STATE_TRANSITION_NOMASK(0x31);
#endif
			} else {
				pinMonitor0Enable(1);
			}
			break;
		case 3:
			if (buttonPress1.count == 6) {
				buttonPress1.result = buttonPress1.keys;
				STATE_TRANSITION(0x0b);
			} else {
				pinMonitor0Enable(1);
			}
			break;
		case 1:
			if (buttonPress1.count == 6) {
				if (stateGet() != 0x0020) {
					buttonPress1.result = buttonPress1.keys;
					STATE_TRANSITION(0x13);
				}
			} else {
				pinMonitor0Enable(1);
			}
			break;
		}
	} else if (stateGet() != 0x0020) {
#if FW_0302
		buttonPress1.keys = 1;
		buttonPress1.result = buttonPress1.keys;
#else
		buttonPress1.result = buttonPress1.keys = 1;
#endif
		STATE_TRANSITION(0x13);
	}
}
#else
void button1Held(void)
{
	unsigned char value;
	STATE_TRANSITION_EVENT
#if !FW_SINCE(0x01000104)
	unsigned int state;	/* before 0x01000104 kept, never used */
#endif

	buttonPress1.count++;
#if FW_SINCE(0x01000107)
	if (stateGet() != button1State() && !configGet()->pressAnyState) {
#else
	if (stateGet() != button1State()) {
#endif
		button1SetState(0);
	} else if (buttonPress1.count < 2) {
		pinMonitor0Enable(1);
#if FW_SINCE(0x0100060B)
		if (buttonPress1.count == 1)
			inputKeysOpen();
#endif
	} else if (buttonPress1.count == 2) {
#if !FW_SINCE(0x0100060B)
		inputKeysOpen();
		dly_tsk(3);
#endif
		buttonPress1.keys = button1Keys();
		pinMonitor0Enable(1);
		paramRead(0x2e, 1, &value);
		buttonPress1.time1 = BUTTON_TIME(value, 0x1f);
		paramRead(0x2f, 1, &value);
		buttonPress1.time2 = BUTTON_TIME(value, 0x3f);
#if SOURCE_0103
		inputLogButton1(0);
#endif
	} else if (buttonPress1.keys == button1Keys()) {
		switch (buttonPress1.keys) {
		case 3:
			if (buttonPress1.count == buttonPress1.time1) {
				buttonPress1.result = buttonPress1.keys;
				STATE_TRANSITION(0x0b);
#if SOURCE_0103
				inputLogButton1(0x0b);
#endif
			} else {
				pinMonitor0Enable(1);
			}
			break;
		}
	}
}
#endif

void intp7Enable(unsigned char enable)
{
#if SOURCE_0103	/* the slim's INTP3 */
	if (enable == 0) {
		EGP0.3 = 0;
		EGN0.3 = 0;
		MK0L.5 = 1;
		IF0L.5 = 0;
	} else {
		EGP0.3 = 0;
		EGN0.3 = 1;
		IF0L.5 = 0;
		MK0L.5 = 0;
	}
#else
	if (enable == 0) {
		INTP7_EGP = 0;
		INTP7_EGN = 0;
		INTP7_MK = 1;
		INTP7_IF = 0;
	}
#if BOARD_INPUTS_102603
	else {
		INTP7_EGP = 0;
		INTP7_EGN = 1;
		INTP7_IF = 0;
		INTP7_MK = 0;
	}
#endif
#endif
}

void pinMonitor2Set(struct PinConfig *config)
{
	pinMonitors.pin[2].config = *config;
	pinMonitors.pin[2].count = 0;
}

void pinMonitor2Enable(unsigned char enable)
{
#if SOURCE_0103	/* P3.0, mask bit 0x10 */
	if (enable == 0)
		pinMonitors.mask &= ~0x10;
	else {
		pinMonitors.pin[2].last = 0;
		pinMonitors.pin[2].count = pinMonitors.pin[2].config.reload;
		pinMonitors.mask |= 0x10;
	}
#else
	if (enable == 0)
		pinMonitors.mask &= ~0x04;
#if BOARD_INPUTS_102603
	else {
		pinMonitors.pin[2].last = P14.1;
		pinMonitors.pin[2].count = pinMonitors.pin[2].config.reload;
		pinMonitors.mask |= 0x04;
	}
#endif
#endif
}

void pinMonitor2Expired(void)
{
#if SOURCE_0103
	stateTransition(2);
	inputLogTransition(2);
#elif BOARD_INPUTS_102603
	STATE_TRANSITION_EVENT
	STATE_TRANSITION(3);
#endif
}

#if BOARD_DOL1001
/* DOL-1001: INTP13 on its rising edge (the fat models' intp13Enable's lines) */
void intp8Enable(unsigned char enable)
{
	if (enable == 0) {
		EGP13 = 0;
		EGN13 = 0;
		MK0H.7 = 1;
		IF0H.7 = 0;
	} else {
		EGP13 = 1;
		EGN13 = 0;
		IF0H.7 = 0;
		MK0H.7 = 0;
	}
}
#endif

#if !SOURCE_0103	/* the slim has pin monitors 0-2 only */
void intp4Enable(unsigned char enable)
{
	if (enable == 0) {
		INTP4_EGP = 0;
		INTP4_EGN = 0;
		INTP4_MK = 1;
		INTP4_IF = 0;
	}
#if BOARD_PIN3_102603 || !FW_SINCE(0x00090804)
	else {
		INTP4_EGP = 0;
		INTP4_EGN = 1;
		INTP4_IF = 0;
		INTP4_MK = 0;
	}
#elif !FW_SINCE(0x01000104)
	/* before 0x01000104 P3.1's falling edge, unless P3.1 drives the WLAN's line */
	else if (configGet()->CONFIG_WLAN_LINE == 0) {
		INTP4_EGP = 0;
		INTP4_EGN = 1;
		INTP4_IF = 0;
		INTP4_MK = 0;
	}
#endif
}

void pinMonitor3Set(struct PinConfig *config)
{
	pinMonitors.pin[3].config = *config;
	pinMonitors.pin[3].count = 0;
}

void pinMonitor3Enable(unsigned char enable)
{
	if (enable == 0)
		pinMonitors.mask &= ~0x08;
#if BOARD_PIN3_102603 || !FW_SINCE(0x00090804)
	else {
		pinMonitors.pin[3].last = P3.1;
		pinMonitors.pin[3].count = pinMonitors.pin[3].config.reload;
		pinMonitors.mask |= 0x08;
	}
#elif !FW_SINCE(0x01000104)
	else if (configGet()->CONFIG_WLAN_LINE == 0) {
		pinMonitors.pin[3].last = P3.1;
		pinMonitors.pin[3].count = pinMonitors.pin[3].config.reload;
		pinMonitors.mask |= 0x08;
	}
#endif
}

void pinMonitor3Expired(void)
{
	STATE_TRANSITION_EVENT
	STATE_TRANSITION(5);
}

void intp3Enable(unsigned char enable)
{
	if (enable == 0) {
		EGP0.3 = 0;
		EGN0.3 = 0;
		PMK3 = 1;
		PIF3 = 0;
	} else {
		EGP0.3 = 0;
		EGN0.3 = 1;
		PIF3 = 0;
		PMK3 = 0;
	}
}

void pinMonitor4Set(struct PinConfig *config)
{
	pinMonitors.pin[4].config = *config;
	pinMonitors.pin[4].count = 0;
}

void pinMonitor4Enable(unsigned char enable)
{
	if (enable == 0) {
		pinMonitors.mask &= ~0x10;
	} else {
#if FW_SINCE(0x0100060B)
		pinMonitors.pin[4].last = 0;
#else
		pinMonitors.pin[4].last = P3.0;
#endif
		pinMonitors.pin[4].count = pinMonitors.pin[4].config.reload;
		pinMonitors.mask |= 0x10;
	}
}

void pinMonitor4Expired(void)
{
	STATE_TRANSITION_EVENT
	STATE_TRANSITION(2);
}

void intp10Enable(unsigned char enable)
{
	if (enable == 0) {
		MONITOR5_EGP = 0;
		MONITOR5_EGN = 0;
		MONITOR5_MK = 1;
		MONITOR5_IF = 0;
	} else {
		MONITOR5_EGP = 0;
		MONITOR5_EGN = 1;
		MONITOR5_IF = 0;
		MONITOR5_MK = 0;
	}
}

void pinMonitor5Set(struct PinConfig *config)
{
	pinMonitors.pin[5].config = *config;
	pinMonitors.pin[5].count = 0;
}

void pinMonitor5Enable(unsigned char enable)
{
	if (enable == 0) {
		pinMonitors.mask &= ~0x20;
	} else {
#if FW_SINCE(0x0100060B)
		pinMonitors.pin[5].last = 0;
#else
		pinMonitors.pin[5].last = P7.6;
#endif
		pinMonitors.pin[5].count = pinMonitors.pin[5].config.reload;
		pinMonitors.mask |= 0x20;
	}
}

void pinMonitor5Expired(void)
{
	STATE_TRANSITION_EVENT
	STATE_TRANSITION(0x10);
	return;
}

void intp8Enable(unsigned char enable)
{
	if (enable == 0) {
		MONITOR6_EGP = 0;
		MONITOR6_EGN = 0;
		MONITOR6_MK = 1;
		MONITOR6_IF = 0;
	}
#if !BOARD_INPUTS_102603 && FW_SINCE(0x00090502)	/* 0x00090206 never enables it */
	else {
		MONITOR6_EGP = 1;
		MONITOR6_EGN = 0;
		MONITOR6_IF = 0;
		MONITOR6_MK = 0;
	}
#endif
}

void pinMonitor6Set(struct PinConfig *config)
{
	pinMonitors.pin[6].config = *config;
	pinMonitors.pin[6].count = 0;
}

void pinMonitor6Enable(unsigned char enable)
{
	if (enable == 0) {
		pinMonitors.mask &= ~0x40;
	}
#if !BOARD_INPUTS_102603 && FW_SINCE(0x00090502)	/* 0x00090206 never enables it */
	else {
#if FW_SINCE(0x0100060B)
		pinMonitors.pin[6].last = 1;
#else
		pinMonitors.pin[6].last = P7.4;
#endif
		pinMonitors.pin[6].count = pinMonitors.pin[6].config.reload;
		pinMonitors.mask |= 0x40;
	}
#endif
}

void pinMonitor6Expired(void)
{
#if FW_SINCE(0x00090502)	/* 0x00090206's does nothing */
	task6SetFlag(6, 0x0200);
#endif
}
#endif

#if !FW_SINCE(0x0100060B)
void input1Bit2Low(void)
{
}

void input1Bit2High(void)
{
}
#endif

void inputMultiCnChanged(void)
{
#if !FW_SINCE(0x00080302)
	sleepFactorSet5(~(unsigned char)inputState1.5);	/* as sampleInputs1's */
#elif !FW_SINCE(0x00080502)
	/* 0x00080307: the sleep factor from the pin first, none cleared after */
	sleepFactorSet5(inputState1.5 ? 0 : 1);
#endif
	if (input1Bit5Active() == 1) {
#if !FW_SINCE(0x0100010B)
		if (stateGet() != 0x0020) {
			adcOpenForBoard();
			inputScanHold(0x1a);
		}
#endif
		analogMultiCnStart();
	} else {
#if FW_SINCE(0x0100010B)
		analogMultiCnStop();
#endif
#if !FW_SINCE(0x00080302)
		powerDeviceSetPending(0x20);	/* 0x00080003: both */
		powerDeviceSetPending(2);
#else
		powerDeviceSetPending(BOARD_INPUTS_102603 && !SOURCE_0103 ? 2 : 0x20);
#endif
#if FW_SINCE(0x00080502)
		sleepFactorSet5(0);
#endif
		analogMultiCnInit();
	}
#if FW_SINCE(0x00090502)	/* 0x00090206 wakes no task */
	INPUT_SET_FLAG(2, 0x0100);
#endif
#if INPUT_MEASURE	/* the slim's 0x0105 calls the setter and returns */
	return;
#endif
}

#if FW_SINCE(0x00090006)
void input1Bit0Changed(void)
{
#if !BOARD_INPUTS_102603 && !SOURCE_0103 && !SOURCE_0102	/* empty on 0x00801000 too */
	if (input1Bit0Active() == 1) {
		sleepFactorSet15(1);
	} else {
		powerDeviceSetPending(2);
		sleepFactorSet15(0);
	}
#if FW_SINCE(0x00090502)
	INPUT_SET_FLAG(2, 0x0100);
#endif
#endif
}
#endif

/* timer 3 run ticks times first (the inputs held at a power-on) */
void inputScanHold(unsigned int ticks)
{
	DI();
#if !FW_SINCE(0x00080502)
	{	/* 0x00080307: the hold set, the one timer started */
		inputScan.hold = ticks;
		timerStart(INPUT_SCAN_TIMER, 1);
	}
	EI();
}
#else
#if FW_SINCE(0x00090804)
	if (inputScan.hold < ticks) {
#else
	{	/* 0x00090206 holds it again, however long it was held */
#endif
		timerStop(INPUT_SCAN_RTC_TIMER);
		inputScan.hold = ticks;
#if SOURCE_0103
		scanCount = 0;
#endif
		timerStart(INPUT_SCAN_TIMER, 1);
	}
	EI();
}
#endif

/* the scan timer's handler (timers 3 and 0x16): the key bits latched, task 3 woken and the
   timer restarted, the delays counted down */
#if SOURCE_0103
/* the slim's: analog input 0x0010 started every configured interval (and at every tick in
   state 0x20), the sticks latched at every tick, the keys every second, inputs 0x0010 and
   0x0020 every fourth; mode 2 is the RTC's timer, inputScanRtcTimer */
void inputScanTimer(void)
{
	unsigned char count;
	unsigned char toggled;
#if INPUT_MEASURE
	unsigned char ask5;
	unsigned char ask1;
	unsigned char ask3;
#endif
#if BOARD_USS1001
	unsigned int ticks;
#endif

	inputKeys.events = 0;
	count = scanCount++;
	toggled = count ^ scanCount;
#if BOARD_USS1001
	if (stateGet() != 0x20) {
		timerGetRtcTicks(&ticks);
		if (ticks - analogInput10Ticks >= configGet()->analogInput10Interval) {
			analogInput10Ticks = ticks;
			analogStart10();
		}
	} else
		analogStart10();
#endif
#if ANALOG_THERMISTOR
	if (inputThermistorRequest == 1) {
		inputThermistorRequest = 0;
		analogThermistorStart();
	}
	inputKeys.events |= inputKeys.state & 0x0042;
#elif INPUT_MEASURE
	inputKeys.events |= inputKeys.state & 0x0042;
#else
	inputKeys.events |= inputKeys.state & 0x0002;
#endif
	if (toggled & 0x02)
		inputKeys.events |= inputKeys.state & 0x000c;
	if (toggled & 0x04)
		inputKeys.events |= inputKeys.state & 0x0030;
#if INPUT_MEASURE
	/* the runs asked since the last tick: each starts ANI7-ANI9 (analogStart80) for two
	   ticks, every 25 ticks */
	DI();
	ask5 = inputMeasure.ask5;
	inputMeasure.ask5 = 0;
	EI();
	ask1 = inputMeasure.ask1;
	inputMeasure.ask1 = 0;
	ask3 = inputMeasure.ask3;
	inputMeasure.ask3 = 0;
	if (inputMeasure.only5 && ask5 == 1 || !inputMeasure.only5 && ask3 == 1 ||
	    !inputMeasure.only5 && ask1 == 1) {
		if (ask5 == 1)
			inputMeasure.runs = 5;
		else if (ask3 == 1)
			inputMeasure.runs = 3;
		else
			inputMeasure.runs = 1;
		inputMeasure.wait = 0;
		inputMeasure.count[0] = 0;
		inputMeasure.count[1] = 0;
		inputMeasure.count[2] = 0;
		inputMeasure.sum[0] = 0;
		inputMeasure.sum[1] = 0;
		inputMeasure.sum[2] = 0;
	}
	if (inputMeasure.runs != 0) {
		if (inputMeasure.wait == 0) {
			inputMeasure.runs--;
			inputMeasure.step = 2;
			inputMeasure.wait = 0x19;
			if (inputMeasure.runs == 0)
				inputMeasure.done = 1;
		}
		inputMeasure.wait--;
	}
	if (inputMeasure.step != 0) {
		inputMeasure.step--;
		analogStart80();
		inputKeys.events |= inputKeys.state & 0x0080;
	}
#endif
	task3ISetFlag(0x0008);
	if (inputScan.hold != 0) {
		inputScan.hold--;
		timerStart(INPUT_SCAN_TIMER, 1);
	} else if (inputScan.mode == 2) {
		timerStart(INPUT_SCAN_RTC_TIMER, 0);
	} else {
		timerStart(INPUT_SCAN_TIMER, inputScan.interval);
	}
}

/* the RTC's (scan mode 2): every input latched at each of its ticks */
void inputScanRtcTimer(void)
{
#if BOARD_USS1001
	unsigned int ticks;
#endif

	inputKeys.events = 0;
#if BOARD_USS1001
	if (stateGet() != 0x20) {
		timerGetRtcTicks(&ticks);
		if (ticks - analogInput10Ticks >= configGet()->analogInput10Interval) {
			analogInput10Ticks = ticks;
			analogStart10();
		}
	} else
		analogStart10();
#endif
#if INPUT_0104
	inputKeys.events |= inputKeys.state & 0x007e;
#else
	inputKeys.events |= inputKeys.state & 0x003e;
#endif
	task3ISetFlag(0x0008);
	timerStart(INPUT_SCAN_RTC_TIMER, 0);
}
#elif !FW_SINCE(0x00090006)
/* 0x00080504: the delays first, and the touch panels' two report events 0x0100 and 0x0200
   (inputProcess identifies the panels on them) */
void inputScanTimer(void)
{
	unsigned char toggled;

	inputKeys.events = 0;
#if HW_102603 || FW_0302	/* 0x00102603's 0x00080502: channel 8 started after inputResumeOpen's delay */
	if (inputDelays.analog80 != 0) {
		if (--inputDelays.analog80 == 0)
			analogStart80();
	}
#endif
	if (inputDelays.motionInfo != 0) {
		if (--inputDelays.motionInfo == 0)
			motionInfoStart();
	}
	if (inputDelays.flag40 != 0) {
		if (--inputDelays.flag40 == 0)
			inputKeys.events |= 0x0100;
	}
	if (inputDelays.flag80 != 0) {
		if (--inputDelays.flag80 == 0)
			inputKeys.events |= 0x0200;
	}
	if (inputDelays.latchOn != 0) {
		if (--inputDelays.latchOn == 0)
			analogLatchOn();
	}
	toggled = scanCount++ ^ scanCount;
	inputKeys.events |= inputKeys.state & 0x0402;
	if (toggled & 0x02)
		inputKeys.events |= inputKeys.state & 0x000c;
	if (toggled & 0x04)
		inputKeys.events |= inputKeys.state & 0x00a1;
#if !FW_SINCE(0x00080502)
	iset_flg(2, 0x0008);
	if (inputScan.hold != 0) {
		inputScan.hold--;
		timerStart(INPUT_SCAN_TIMER, 1);
	} else {
		timerStart(INPUT_SCAN_TIMER, inputScan.interval);
	}
#else
	task3SetFlag(2, 0x0008);
	if (inputScan.hold != 0) {
		inputScan.hold--;
		timerStart(INPUT_SCAN_TIMER, 1);
	} else if (inputScan.mode == 2) {
		timerStart(INPUT_SCAN_RTC_TIMER, inputScan.interval);
	} else {
		timerStart(INPUT_SCAN_TIMER, inputScan.interval);
	}
#endif
}
#else
void inputScanTimer(void)
{
	unsigned char toggled;

	inputKeys.events = 0;
	toggled = scanCount++ ^ scanCount;
#if FW_SINCE(0x0100060B)
	inputKeys.events |= inputKeys.state & 0x0002;
#else
	inputKeys.events |= inputKeys.state & 0x0402;
#endif
	if (toggled & 0x02)
		inputKeys.events |= inputKeys.state & 0x000c;
	if (toggled & 0x04)
		inputKeys.events |= inputKeys.state & 0x00a1;
	task3SetFlag(2, 0x0008);
	if (inputScan.hold != 0) {
		inputScan.hold--;
		timerStart(INPUT_SCAN_TIMER, 1);
	} else if (inputScan.mode == 2) {
		timerStart(INPUT_SCAN_RTC_TIMER, inputScan.interval);
	} else {
		timerStart(INPUT_SCAN_TIMER, inputScan.interval);
	}
#if BOARD_ANALOG_CHANNEL8
	if (inputDelays.analog80 != 0) {
		if (--inputDelays.analog80 == 0)
			analogStart80();
	}
#endif
#if BOARD_MOTION
	if (inputDelays.motionInfo != 0) {
		if (--inputDelays.motionInfo == 0)
			motionInfoStart();
	}
#endif
#if BOARD_TOUCH_RESET
	if (inputDelays.flag40 != 0) {
		if (--inputDelays.flag40 == 0)
			task3SetFlag(2, 0x0040);
	}
	if (inputDelays.flag80 != 0) {
		if (--inputDelays.flag80 == 0)
			task3SetFlag(2, 0x0080);
	}
#endif
	if (inputDelays.latchOn != 0) {
		if (--inputDelays.latchOn == 0)
			analogLatchOn();
	}
}
#endif

#if FW_SINCE(0x00080302)
#define LEVEL_MONITOR_ON(monitor)	((monitor).enable != 0)
#else
#define LEVEL_MONITOR_ON(monitor)	1	/* 0x00080003's monitors always run */
#endif

/* the RTC's interrupt (state 0x0010 or 0x0800): P11.4 */
void levelMonitor1Poll(void)
{
	STATE_TRANSITION_EVENT
	if (LEVEL_MONITOR_ON(levelMonitor1)) {
#if (SOURCE_0103 || SOURCE_0102) && !BOARD_DOL1001
		levelMonitor1.now = P13.7;
#else
		levelMonitor1.now = P11.4;
#endif
		if (levelMonitor1.state != levelMonitor1.now && levelMonitor1.last == levelMonitor1.now) {
			levelMonitor1.state = levelMonitor1.now;
			if (levelMonitor1.state != 0) {
				STATE_TRANSITION(0x61);
#if SOURCE_0103
				inputLogTransition(0x61);
#endif
#if !FW_SINCE(0x00090502) && FW_SINCE(0x00080302)
				levelMonitor1.enable = 0;
#endif
			}
		}
		levelMonitor1.last = levelMonitor1.now;
	}
}

/* task 3 in state 0x0800: P12.0 */
void levelMonitor2Poll(void)
{
	STATE_TRANSITION_EVENT
	if (LEVEL_MONITOR_ON(levelMonitor2)) {
#if (SOURCE_0103 || SOURCE_0102) && !BOARD_DOL1001
		levelMonitor2.now = P3.1;
#else
		levelMonitor2.now = P12.0;
#endif
		if (levelMonitor2.state != levelMonitor2.now && levelMonitor2.last == levelMonitor2.now) {
			levelMonitor2.state = levelMonitor2.now;
			if (levelMonitor2.state != 0) {
				STATE_TRANSITION(0x42);
#if SOURCE_0103
				inputLogTransition(0x42);
#endif
#if !FW_SINCE(0x00090502) && FW_SINCE(0x00080302)
				levelMonitor2.enable = 0;
#endif
			}
		}
		levelMonitor2.last = levelMonitor2.now;
	}
}

/* the RTC's interrupt (state 0x0010), after a shutdown is marked: P14.5 (IRS-1001: P7.5) as input 1's bit 7 */
#if FW_SINCE(0x00090502)
void input1Bit7Poll(void)
{
#if BOARD_INPUT1_BIT7_POLL && !BOARD_DOL1001
	STATE_TRANSITION_EVENT

	if (inputShutdownMarked != 0) {
		inputRaw1.7 = BOARD_INPUT1_BIT7_PIN;
		if (inputState1.7 != inputRaw1.7 && (inputGroup1.prev & 0x80) == (inputRaw1 & 0x80)) {
			inputState1.7 = inputRaw1.7;
			if (!inputState1.7)
				STATE_TRANSITION(0x62);
		}
		if (inputRaw1.7)
			inputGroup1.prev |= 0x80;
		else
			inputGroup1.prev &= ~0x80;
	}
#endif
}
#endif

unsigned char levelMonitor2Low(void)
{
	return levelMonitor2.state == 0;
}

unsigned char levelMonitor1High(void)
{
	return levelMonitor1.state == 1;
}

void input1Bit3Changed(void)
{
#if SOURCE_0103
	if (input1Bit3Active() != 1)
		powerDeviceSetPending(8);
#else
	if (input1Bit3Active() == 1) {
		if (stateGet() == 0x0020)
			inputDelays.latchOn = 0x40;
	} else {
		powerDeviceSetPending(8);
		analogLatchInit();
	}
#endif
#if FW_SINCE(0x00090502)	/* 0x00090206 wakes no task */
	INPUT_SET_FLAG(2, 0x0100);
#endif
#if INPUT_MEASURE	/* the slim's 0x0105 calls the setter and returns */
	return;
#endif
}

void inputNone(void)
{
}

#if FW_SINCE(0x00080302)	/* 0x00080003 has none of these: its inputShutdown and inputCut
				   clear the monitors */
unsigned char input1Bit7Active(void)
{
#if BOARD_DOL1001	/* DOL-1001's: never */
	return 0;
#elif SOURCE_0103	/* the slim's: the charger's VBUS */
	return chargeVbusActive();
#else
	return !inputState1.7;
#endif
}

void levelMonitor1Start(void)
{
	levelMonitor1.last = 0;
	levelMonitor1.now = 0;
	levelMonitor1.state = 0;
	levelMonitor1.enable = 1;
}

void levelMonitor2Start(void)
{
	levelMonitor2.last = 0;
	levelMonitor2.now = 0;
	levelMonitor2.state = 0;
	levelMonitor2.enable = 1;
}
#endif

#if FW_SINCE(0x00090502)	/* 0x00090206 marks no shutdown */
void inputShutdownMark(void)
{
	inputShutdownMarked = 1;
}
#endif

#if FW_SINCE(0x00080502)	/* 0x00080307 sets the scan in place */
/* the scan on timer 3 every interval */
void inputScanMode1(unsigned int interval)
{
	DI();
	if (inputScan.mode != 1) {
		timerStop(INPUT_SCAN_RTC_TIMER);
		inputScan.mode = 1;
		inputScan.interval = interval;
		inputScan.hold = 0;
#if SOURCE_0103
		scanCount = 0;
#endif
		timerStart(INPUT_SCAN_TIMER, interval);
	}
	EI();
	return;
}

/* the scan on timer 0x16 every interval */
void inputScanMode2(unsigned int interval)
{
	DI();
	if (inputScan.mode != 2) {
		timerStop(INPUT_SCAN_TIMER);
		inputScan.mode = 2;
		inputScan.interval = interval;
		timerStart(INPUT_SCAN_RTC_TIMER, interval);
	}
	EI();
	return;
}
#endif

#if FW_SINCE(0x00090502)	/* 0x00090206 has no input 1 bit 7 */
void input1Bit7Changed(void)
{
	INPUT_SET_FLAG(2, 0x0100);
	return;
}
#endif

#if FW_SINCE(0x01000104)
void inputChanged(void)
{
	INPUT_SET_FLAG(2, 0x0100);
#if !INPUT_MEASURE	/* the slim's 0x0105 jumps to the setter */
	return;
#endif
}
#endif

#if FW_SINCE(0x01000306)
unsigned char button2HoldReached(unsigned char ticks)
{
	return ticks == buttonPress2.time2 + 1;
}

unsigned char button2HoldDone(void)
{
	return holdReached == 1;
}

void button2HoldReset(void)
{
	unsigned char value;

	holdTicks = 0;
	holdReached = 0;
	paramRead(0x2f, 1, &value);
	buttonPress2.time2 = BUTTON_TIME(value, 0x3f);
}
#endif

#if BOARD_EVENT_LOG || BOARD_DOL1001
/* the slim's event log (kind 3): a button's event with its keys and presses (code 3; DOL-1001's
   records nothing) */
void inputLogButton1(unsigned char event)
{
#if BOARD_EVENT_LOG
	eventLogInput[0] = 1;
	eventLogInput[1] = event;
	eventLogInput[2] = buttonPress1.keys;
	eventLogInput[3] = buttonPress1.count;
	eventLogRecord(3, 3, eventLogInput, 4);
#endif
}

void inputLogButton2(unsigned char event)
{
#if BOARD_EVENT_LOG
	eventLogInput[0] = 2;
	eventLogInput[1] = event;
	eventLogInput[2] = buttonPress2.keys;
	eventLogInput[3] = buttonPress2.count;
	eventLogRecord(3, 3, eventLogInput, 4);
#endif
}

#endif

#if SOURCE_0103
/* a transition the inputs ask (code 4; DOL-1001's records nothing) */
void inputLogTransition(unsigned char transition)
{
#if BOARD_EVENT_LOG
	eventLogInput[0] = transition;
	eventLogRecord(3, 4, eventLogInput, 1);
#endif
}
#endif

#if ANALOG_THERMISTOR
/* every two ticks: the next scan starts the thermistor's conversions */
void inputThermistorTimer(void)
{
	inputThermistorRequest = 1;
	inputScanHold(3);
	timerStart(INPUT_THERMISTOR_TIMER, 2);
}
#endif
