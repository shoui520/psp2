/*
 * ScePdUart - Factory peripheral diagnostic UART kernel driver (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include <stdarg.h>
#include "pd_common.h"

#define SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW  0x1020D006U
#define SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_IO  0x20100806U
#define SCE_KERNEL_ERROR_WAIT_TIMEOUT       ((int)0x80028005U)

#define UART_PORT_COUNT                     7U
#define UART_RING_CAPACITY                  0x10010U
#define UART_RING_ALLOC_SIZE                0x21000U
#define UART_TX_TIMEOUT_US                  60000000U

#define SCE_PD_UART_ERROR_OVERFLOW          ((int)0x80EE3002U)
#define SCE_PD_UART_ERROR_INTR_BASE         ((int)0x80EE3010U)
#define SCE_PD_UART_ERROR_PARITY            ((int)0x80EE3012U)
#define SCE_PD_UART_ERROR_FRAMING           ((int)0x80EE3014U)
#define SCE_PD_UART_ERROR_OVERRUN           ((int)0x80EE3018U)
#define SCE_PD_UART_ERROR_BREAK             ((int)0x80EE3030U)

typedef struct SceKernelAllocMemBlockKernelOpt {
	SceSize size;
	SceUInt32 flags;
	SceUInt32 attr;
	SceUInt32 vaddr;
	SceUInt32 paddr;
	SceSize alignment;
	SceUInt32 extraLow;
	SceUInt32 extraHigh;
	SceUInt32 mirrorBlockid;
	SceUID pid;
	SceUInt32 reserved[12];
} SceKernelAllocMemBlockKernelOpt;

typedef struct ScePdUartRegs {
	volatile SceUInt32 reg00;
	volatile SceUInt32 enable;         /* +0x04 */
	volatile SceUInt32 pad08[2];
	volatile SceUInt32 mode10;         /* +0x10 */
	volatile SceUInt32 pad14[3];
	volatile SceUInt32 lineCtrl;       /* +0x20 */
	volatile SceUInt32 pad24;
	volatile SceUInt32 status;         /* +0x28 */
	volatile SceUInt32 pad2C;
	volatile SceUInt32 flowCtrl;       /* +0x30 */
	volatile SceUInt32 pad34[3];
	volatile SceUInt32 timeoutCtrl;    /* +0x40 */
	volatile SceUInt32 pad44[3];
	volatile SceUInt32 intrMask;       /* +0x50 */
	volatile SceUInt32 intrClear;      /* +0x54 */
	volatile SceUInt32 intrStatus;     /* +0x58 */
	volatile SceUInt32 pad5C;
	volatile SceUInt32 fifoCtrl;       /* +0x60 */
	volatile SceUInt32 fifoReset;      /* +0x64 */
	volatile SceUInt32 fifoCount;      /* +0x68 */
	volatile SceUInt32 pad6C;
	volatile SceUInt32 txData;         /* +0x70 */
	volatile SceUInt32 pad74;
	volatile SceUInt32 rxData;         /* +0x78 */
} ScePdUartRegs;

typedef struct ScePdUartConfig {
	SceUInt32 baudDiv;
	SceUInt32 dataBits;
	SceUInt32 stopBits;
	SceUInt32 parity;
	SceUInt32 flowCtrl;
} ScePdUartConfig;

typedef struct ScePdUartPort {
	SceUID evf;                        /* +0x00 */
	SceUID mtxTx;                      /* +0x04 */
	SceUID mtxRx;                      /* +0x08 */
	SceUID ioMemUid;                   /* +0x0C */
	SceUInt32 irq;                     /* +0x10 */
	int isOpen;                        /* +0x14 */
	SceSize ioSize;                    /* +0x18 */
	ScePdUartConfig cfg;               /* +0x1C */
	SceUID ringMemUid;                 /* +0x30 */
	SceUInt16 *ringBuf;                /* +0x34 */
	SceUInt32 ringCapacity;            /* +0x38 */
	SceUInt32 ringRead;                /* +0x3C */
	SceUInt32 ringWrite;               /* +0x40 */
	int ringOverflow;                  /* +0x44 */
	ScePdUartRegs *regs;               /* +0x48 */
} ScePdUartPort;

extern SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type,
					      SceSize size, SceKernelAllocMemBlockKernelOpt *opt);
extern int sceKernelGetMemBlockBase(SceUID uid, void **base);
extern int sceKernelFreeMemBlock(SceUID uid);

extern int sceKernelCpuSuspendIntr(void);
extern void sceKernelCpuResumeIntr(int state);
extern void sceKernelSpinlockLowLock(SceUInt32 *lock);
extern void sceKernelSpinlockLowUnlock(SceUInt32 *lock);

extern void *memset(void *dst, int val, size_t n);
extern int snprintf(char *buf, size_t size, const char *fmt, ...);
extern int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
extern size_t strnlen(const char *s, size_t maxlen);

extern SceUID sceKernelCreateMutex(const char *name, SceUInt32 attr, int initCount, void *opt);
extern int sceKernelDeleteMutex(SceUID uid);
extern int sceKernelLockMutex(SceUID uid, int lockCount, SceUInt32 *timeout);
extern int sceKernelUnlockMutex(SceUID uid, int unlockCount);
extern SceUID sceKernelCreateEventFlag(const char *name, SceUInt32 attr, SceUInt32 bits, void *opt);
extern int sceKernelDeleteEventFlag(SceUID uid);
extern int sceKernelSetEventFlag(SceUID uid, SceUInt32 bits);
extern int sceKernelWaitEventFlagCB(SceUID uid, SceUInt32 bits, SceUInt32 mode,
				    SceUInt32 *outBits, SceUInt32 *timeout);

extern int sceKernelRegisterIntrHandler(SceUInt32 irq, const char *name, SceUInt32 attr,
					int (*handler)(int, void *), void *userData,
					int priority, int targetCpu, void *opt);
extern int sceKernelReleaseIntrHandler(SceUInt32 irq);
extern int sceKernelEnableIntr(SceUInt32 irq);
extern int sceKernelDisableIntr(SceUInt32 irq);

extern int scePervasiveShutdownSubsystem(int port);
extern int ScePervasiveForDriver_A7CE7DCC(int port);
extern int ScePervasiveForDriver_EFD084D8(int port);
extern int ScePervasiveForDriver_34537B12(void);
extern int ScePervasiveForDriver_4B99558F(void);

extern int sceSysconNvsWriteData(SceUInt32 addr, const void *buf, SceSize size);
extern int sceSysconGetMultiCnInfo(SceUInt32 *outInfo);
extern int sceSysconSetMultiCnPort(SceUInt32 port);
extern int SceSysconForDriver_B1F88B11(int enable);
extern SceUInt32 sceSysconGetHardwareInfo(void);
extern int SceSysconForDriver_E7893732(int mode);

extern int sceKernelRegisterSysEventHandler(const char *name, int (*handler)(int, int, void *), void *opt);

static const SceUInt32 g_parityBits[4] = { 0x08U, 0x18U, 0x38U, 0x28U };
static const SceUInt32 g_uartPaddr[UART_PORT_COUNT] = {
	0xE2030000U, 0xE2040000U, 0xE2050000U, 0xE2060000U,
	0xE2070000U, 0xE2080000U, 0xE2090000U,
};

static SceUInt32 g_powerState;
static SceUID g_clkGenMemUid;
static SceSize g_clkGenSize;
static volatile SceUInt32 *g_clkGenRegs;
static ScePdUartPort g_uartPorts[UART_PORT_COUNT];
static SceUInt32 g_powerStateLock;

static inline void uartDsb(void)
{
	__asm__ volatile ("dsb sy" ::: "memory");
}

static void ringPushSample(ScePdUartPort *port, SceUInt16 sample)
{
	int intr = sceKernelCpuSuspendIntr();
	SceUInt32 writeIdx = port->ringWrite;
	SceUInt32 cap = port->ringCapacity;
	SceUInt32 readIdx = port->ringRead;
	SceUInt32 nextWrite = writeIdx + 1U;
	SceUInt32 fullIdx;

	if (nextWrite >= cap)
		nextWrite = 0U;
	fullIdx = ((int)readIdx <= 0) ? (cap - 1U) : (readIdx - 1U);
	if (writeIdx == fullIdx) {
		port->ringOverflow = 1;
	} else {
		port->ringBuf[writeIdx] = sample;
		port->ringWrite = nextWrite;
	}
	sceKernelCpuResumeIntr(intr);
}

static int configureUartHw(SceUInt32 portIdx, const ScePdUartConfig *cfg)
{
	ScePdUartPort *port = &g_uartPorts[portIdx];
	ScePdUartRegs *regs = port->regs;
	SceUInt32 parityBits = 0;

	if ((cfg->parity - 1U) <= 3U)
		parityBits = g_parityBits[cfg->parity - 1U];

	if (portIdx < UART_PORT_COUNT)
		g_clkGenRegs[portIdx] = cfg->baudDiv;

	regs->lineCtrl = cfg->dataBits | cfg->stopBits | parityBits;
	regs->mode10 = 1U;
	regs->flowCtrl = cfg->flowCtrl & 3U;
	regs->fifoCtrl = 0x303U;
	regs->timeoutCtrl = 10U;
	regs->intrMask = 0U;
	regs->fifoReset = 0x10001U;
	uartDsb();

	port->cfg = *cfg;
	return 0;
}

static int uartIntrHandler(int irq, void *userData)
{
	ScePdUartPort *port = (ScePdUartPort *)userData;
	ScePdUartRegs *regs = port->regs;
	SceUInt32 status = regs->intrStatus;
	SceUInt32 cnt;
	SceUInt32 i;

	if ((status & 1U) != 0U) {
		cnt = regs->fifoCount & 0x3FU;
		for (i = 0; i < cnt; i++)
			ringPushSample(port, (SceUInt16)regs->rxData);
		while ((regs->status & 1U) != 0U)
			ringPushSample(port, (SceUInt16)regs->rxData);
	}
	if ((status & 0x40U) != 0U) {
		cnt = regs->fifoCount & 0x3FU;
		for (i = 0; i < cnt; i++)
			ringPushSample(port, (SceUInt16)regs->rxData);
	}

	sceKernelSetEventFlag(port->evf, status);
	regs->intrClear = status;
	return -1;
}

static int decodeRxIntrError(SceUInt32 bits)
{
	SceUInt32 err = 0;

	if ((bits & 0x08U) != 0U)
		err = 2U;
	else if ((bits & 0x20U) != 0U)
		err = 1U;
	if ((bits & 0x04U) != 0U)
		err = 4U;
	if ((bits & 0x02U) != 0U)
		return SCE_PD_UART_ERROR_OVERRUN;
	return (int)(err | (SceUInt32)SCE_PD_UART_ERROR_INTR_BASE);
}

static int decodeRxSampleError(SceUInt16 sample)
{
	if ((sample & 0x100U) != 0U)
		return SCE_PD_UART_ERROR_FRAMING;
	if ((sample & 0x200U) != 0U)
		return SCE_PD_UART_ERROR_PARITY;
	return SCE_PD_UART_ERROR_BREAK;
}

int ScePdUartForDriver_0ED99E6F(SceUInt32 portMode);

static int uartSysEventHandler(int resume, int eventId, void *userData)
{
	SceUInt32 i;

	if (resume == 1) {
		if (eventId != 0x10007)
			return 0;
		for (i = 0; i < UART_PORT_COUNT; i++) {
			ScePdUartPort *port = &g_uartPorts[i];
			ScePdUartConfig savedCfg = port->cfg;

			if (port->isOpen != 1)
				continue;

			scePervasiveShutdownSubsystem((int)i);
			ScePervasiveForDriver_A7CE7DCC((int)i);
			ScePervasiveForDriver_EFD084D8((int)i);
			if (i == 5U)
				ScePervasiveForDriver_34537B12();

			{
				SceUInt32 state = sceSyscallEnter();
				port->regs->fifoReset = 0x10001U;
				uartDsb();
				sceSyscallLeave(state);
			}

			port->ringRead = 0U;
			port->ringWrite = 0U;
			port->ringOverflow = 0;
			sceKernelEnableIntr(port->irq);
			configureUartHw(i, &savedCfg);

			port->regs->intrClear = 0x77FU;
			port->regs->intrMask = 0U;
			port->regs->enable = 1U;
			uartDsb();

			if (i == 0U && (sceSysconGetHardwareInfo() & 8U) == 0U)
				ScePdUartForDriver_0ED99E6F(1U);
		}
		g_powerState = 2U;
	} else if (resume == 0) {
		if (eventId == 0x200) {
			sceKernelSpinlockLowLock(&g_powerStateLock);
			g_powerState = 1U;
			sceKernelSpinlockLowUnlock(&g_powerStateLock);

			if ((sceSysconGetHardwareInfo() & 8U) != 0U) {
				SceSysconForDriver_E7893732(3);
			} else {
				SceUInt32 state = sceSyscallEnter();
				if (SceSysconForDriver_B1F88B11(0) >= 0)
					sceSysconSetMultiCnPort(0U);
				sceSyscallLeave(state);
			}
		} else if (eventId == 0x4007) {
			if (g_uartPorts[5].isOpen == 1)
				ScePervasiveForDriver_4B99558F();
		}
	}

	return 0;
}

int module_start(SceSize argc, const void *args)
{
	SceKernelAllocMemBlockKernelOpt opt;
	char nameBuf[32];
	void *base = NULL;
	SceUInt32 i;
	SceUInt32 j;

	g_powerState = 0U;
	g_powerStateLock = 0U;

	for (i = 0; i < UART_PORT_COUNT; i++) {
		SceUID uid;

		memset(&g_uartPorts[i], 0, sizeof(g_uartPorts[i]));
		memset(nameBuf, 0, sizeof(nameBuf));
		snprintf(nameBuf, sizeof(nameBuf) - 1U, "ScePdUart%d", (int)i);

		memset(&opt, 0, sizeof(opt));
		opt.size = sizeof(opt);
		opt.attr = 2U;
		opt.paddr = g_uartPaddr[i];
		uid = sceKernelAllocMemBlockForKernel(
			nameBuf, SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_IO, 0x10000U, &opt);
		if (uid < 0) {
			for (j = 0; j < i; j++)
				sceKernelFreeMemBlock(g_uartPorts[j].ioMemUid);
			return SCE_KERNEL_START_NO_RESIDENT;
		}
		sceKernelGetMemBlockBase(uid, &base);
		g_uartPorts[i].ioMemUid = uid;
		g_uartPorts[i].isOpen = 0;
		g_uartPorts[i].ioSize = 0x10000U;
		g_uartPorts[i].ringCapacity = UART_RING_CAPACITY;
		g_uartPorts[i].ringRead = 0U;
		g_uartPorts[i].ringWrite = 0U;
		g_uartPorts[i].ringOverflow = 0;
		g_uartPorts[i].regs = (ScePdUartRegs *)base;
	}

	memset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	opt.attr = 2U;
	opt.paddr = 0xE3105000U;
	g_clkGenMemUid = sceKernelAllocMemBlockForKernel(
		"ScePdUartClkGen", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_IO, 0x1000U, &opt);
	if (g_clkGenMemUid < 0) {
		for (i = 0; i < UART_PORT_COUNT; i++)
			sceKernelFreeMemBlock(g_uartPorts[i].ioMemUid);
		return SCE_KERNEL_START_NO_RESIDENT;
	}

	sceKernelGetMemBlockBase(g_clkGenMemUid, &base);
	g_clkGenSize = 0x1000U;
	g_clkGenRegs = (volatile SceUInt32 *)base;
	for (i = 0; i < UART_PORT_COUNT; i++)
		g_uartPorts[i].irq = 0xE0U + i;

	if (sceKernelRegisterSysEventHandler("ScePdUart", uartSysEventHandler, NULL) < 0)
		return SCE_KERNEL_START_NO_RESIDENT;
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdUartForDriver_4DC8A35B(SceUInt32 portIdx, const ScePdUartConfig *userCfg)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdUartPort *port = &g_uartPorts[portIdx];
	ScePdUartConfig cfg;
	char nameBuf[32];
	void *ringBase = NULL;
	int res = 0;

	if (port->isOpen != 1) {
		if (userCfg != NULL) {
			cfg = *userCfg;
		} else {
			cfg.baudDiv = 0x1001AU;
			cfg.dataBits = 3U;
			cfg.stopBits = 0U;
			cfg.parity = 0U;
			cfg.flowCtrl = 0U;
		}

		res = sceKernelAllocMemBlockForKernel(
			"UART-RingBuff", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
			UART_RING_ALLOC_SIZE, NULL);
		if (res >= 0) {
			port->ringMemUid = res;
			sceKernelGetMemBlockBase(res, &ringBase);
			port->ringBuf = (SceUInt16 *)ringBase;

			scePervasiveShutdownSubsystem((int)portIdx);
			ScePervasiveForDriver_A7CE7DCC((int)portIdx);
			ScePervasiveForDriver_EFD084D8((int)portIdx);
			if (portIdx == 5U)
				ScePervasiveForDriver_34537B12();

			memset(nameBuf, 0, sizeof(nameBuf));
			snprintf(nameBuf, sizeof(nameBuf) - 1U, "ScePdUart%d_MtxTx", (int)portIdx);
			res = sceKernelCreateMutex(nameBuf, 0, 0, NULL);
			port->mtxTx = res;
			if (res >= 0) {
				snprintf(nameBuf, sizeof(nameBuf) - 1U, "ScePdUart%d_MtxRx", (int)portIdx);
				res = sceKernelCreateMutex(nameBuf, 0, 0, NULL);
				port->mtxRx = res;
			}
			if (res >= 0) {
				snprintf(nameBuf, sizeof(nameBuf) - 1U, "ScePdUart%d_Evtf", (int)portIdx);
				res = sceKernelCreateEventFlag(nameBuf, 0, 0, NULL);
				port->evf = res;
			}
			if (res >= 0) {
				res = sceKernelRegisterIntrHandler(
					port->irq, nameBuf, 0, uartIntrHandler,
					port, 0xA0, 15, NULL);
			}
			if (res >= 0)
				res = sceKernelEnableIntr(port->irq);
			if (res >= 0)
				res = configureUartHw(portIdx, &cfg);
			if (res >= 0) {
				port->regs->intrClear = 0x77FU;
				port->regs->intrMask = 0U;
				port->regs->enable = 1U;
				uartDsb();
				port->isOpen = 1;
			}
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdUartForDriver_8AD31702(SceUInt32 portIdx)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdUartPort *port = &g_uartPorts[portIdx];

	if (port->isOpen == 1) {
		sceKernelDisableIntr(port->irq);
		sceKernelReleaseIntrHandler(port->irq);
		sceKernelDeleteMutex(port->mtxTx);
		sceKernelDeleteMutex(port->mtxRx);
		sceKernelDeleteEventFlag(port->evf);
		sceKernelFreeMemBlock(port->ringMemUid);
		if (portIdx == 5U)
			ScePervasiveForDriver_4B99558F();
		port->isOpen = 0;
	}

	sceSyscallLeave(state);
	return 0;
}

int ScePdUartForDriver_7950225E(void)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 i;

	for (i = 0; i < UART_PORT_COUNT; i++)
		ScePdUartForDriver_8AD31702(i);
	for (i = 0; i < UART_PORT_COUNT; i++)
		sceKernelFreeMemBlock(g_uartPorts[i].ioMemUid);
	sceKernelFreeMemBlock(g_clkGenMemUid);

	sceSyscallLeave(state);
	return 0;
}

int ScePdUartForDriver_990D481F(SceUInt32 portIdx)
{
	SceUInt32 state = sceSyscallEnter();
	int intr = sceKernelCpuSuspendIntr();
	ScePdUartPort *port = &g_uartPorts[portIdx];

	port->ringRead = 0U;
	port->ringWrite = 0U;
	port->ringOverflow = 0;
	sceKernelCpuResumeIntr(intr);
	sceSyscallLeave(state);
	return 0;
}

int ScePdUartForDriver_F9DA2086(SceUInt32 portIdx, SceUInt32 resetBits)
{
	SceUInt32 state = sceSyscallEnter();

	g_uartPorts[portIdx].regs->fifoReset = resetBits;
	uartDsb();

	sceSyscallLeave(state);
	return 0;
}

int ScePdUartForDriver_7FD48FCE(SceUInt32 portIdx, const SceUInt8 *buf, SceUInt32 size)
{
	ScePdUartPort *port = &g_uartPorts[portIdx];
	ScePdUartRegs *regs = port->regs;
	SceUInt32 sent = 0;
	int res;

	if (buf == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	res = sceKernelLockMutex(port->mtxTx, 1, NULL);
	if (res < 0)
		return res;

	while ((regs->status & 0x100U) == 0U)
		;

	if (size == 0U) {
		res = 0;
	} else {
		while (sent < size) {
			SceUInt32 remain = size - sent;
			SceUInt32 fifoThresh;
			SceUInt32 space;
			SceUInt32 chunk;
			SceUInt32 i;
			SceUInt32 outBits = 0;
			SceUInt32 timeout = UART_TX_TIMEOUT_US;

			if (remain > 16U)
				fifoThresh = 0x303U;
			else if (remain > 8U)
				fifoThresh = 0x203U;
			else if (remain > 4U)
				fifoThresh = 0x103U;
			else
				fifoThresh = 0x003U;

			regs->fifoCtrl = fifoThresh;
			uartDsb();

			space = 32U - ((regs->fifoCount >> 8) & 0x3FU);
			chunk = (remain < space) ? remain : space;
			for (i = 0; i < chunk; i++)
				regs->txData = buf[sent + i];
			sent += chunk;

			res = sceKernelWaitEventFlagCB(port->evf, 0x700U, 5U, &outBits, &timeout);
			if (res < 0)
				break;
			if ((outBits & 0x400U) != 0U) {
				res = -1024;
				break;
			}
		}
		if (res >= 0)
			res = (int)sent;
	}

	if (res >= 0) {
		while ((regs->status & 0x200U) == 0U)
			;
	}

	sceKernelUnlockMutex(port->mtxTx, 1);
	return res;
}

int ScePdUartForDriver_06183DD4(SceUInt32 portIdx, SceUInt8 *buf, int size, SceUInt32 *timeoutPtr)
{
	ScePdUartPort *port = &g_uartPorts[portIdx];
	SceUInt32 initTimeout = (timeoutPtr != NULL) ? *timeoutPtr : 0U;
	int received = 0;
	int res;

	if (buf == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	res = sceKernelLockMutex(port->mtxRx, 1, NULL);
	if (res < 0)
		return res;

	while (received < size) {
		int intr = sceKernelCpuSuspendIntr();
		SceUInt32 readIdx = port->ringRead;
		SceUInt32 nextRead = readIdx + 1U;
		SceUInt16 sample;

		if (nextRead >= port->ringCapacity)
			nextRead = 0U;

		if (port->ringWrite != readIdx) {
			if (port->ringOverflow == 1) {
				sceKernelCpuResumeIntr(intr);
				received = SCE_PD_UART_ERROR_OVERFLOW;
				break;
			}
			sample = port->ringBuf[readIdx];
			port->ringRead = nextRead;
			sceKernelCpuResumeIntr(intr);
		} else {
			SceUInt32 outBits = 0;
			SceUInt32 waitTimeout = initTimeout;
			int waitRes;

			sceKernelCpuResumeIntr(intr);
			if (timeoutPtr != NULL) {
				waitRes = sceKernelWaitEventFlagCB(port->evf, 0x46FU, 5U, &outBits, &waitTimeout);
				*timeoutPtr = waitTimeout;
			} else {
				waitRes = sceKernelWaitEventFlagCB(port->evf, 0x46FU, 5U, &outBits, NULL);
			}
			if (waitRes < 0) {
				if (waitRes != SCE_KERNEL_ERROR_WAIT_TIMEOUT)
					received = waitRes;
				break;
			}
			if ((outBits & 0x42EU) != 0U) {
				received = decodeRxIntrError(outBits);
				break;
			}

			intr = sceKernelCpuSuspendIntr();
			readIdx = port->ringRead;
			nextRead = readIdx + 1U;
			if (nextRead >= port->ringCapacity)
				nextRead = 0U;
			if (port->ringWrite == readIdx || port->ringOverflow == 1) {
				sceKernelCpuResumeIntr(intr);
				continue;
			}
			sample = port->ringBuf[readIdx];
			port->ringRead = nextRead;
			sceKernelCpuResumeIntr(intr);
		}

		if ((sample & 0x700U) != 0U) {
			received = decodeRxSampleError(sample);
			break;
		}
		buf[received++] = (SceUInt8)sample;
	}

	sceKernelUnlockMutex(port->mtxRx, 1);
	return received;
}

int ScePdUartForDriver_98B0C557(SceUInt32 *outInfo)
{
	return sceSysconGetMultiCnInfo(outInfo);
}

int ScePdUartForDriver_0ED99E6F(SceUInt32 portMode)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (portMode <= 2U) {
		res = sceSysconSetMultiCnPort(portMode);
		if (res >= 0)
			res = SceSysconForDriver_B1F88B11(1);
	} else if (portMode == 0x8000U) {
		res = SceSysconForDriver_B1F88B11(0);
		if (res >= 0)
			res = sceSysconSetMultiCnPort(0U);
	} else {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdUart_7041E9BB(void)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 val;

	sceKernelSpinlockLowLock(&g_powerStateLock);
	val = g_powerState;
	sceKernelSpinlockLowUnlock(&g_powerStateLock);

	sceSyscallLeave(state);
	return (int)val;
}

int ScePdUart_2723FC97(SceUInt32 val)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (val > 2U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		sceKernelSpinlockLowLock(&g_powerStateLock);
		g_powerState = val;
		sceKernelSpinlockLowUnlock(&g_powerStateLock);
		res = 0;
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdUartForDriver_7139C998(SceUInt32 portIdx, const char *fmt, ...)
{
	char buf[512];
	va_list ap;
	size_t len;

	memset(buf, 0, sizeof(buf));
	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf) - 1U, fmt, ap);
	va_end(ap);
	len = strnlen(buf, sizeof(buf) - 1U);
	return ScePdUartForDriver_7FD48FCE(portIdx, (const SceUInt8 *)buf, (SceUInt32)len);
}

int ScePdUartForDriver_262020C0(SceUInt32 portIdx, SceUInt8 *buf, int maxLen)
{
	ScePdUartPort *port = &g_uartPorts[portIdx];
	int count = 0;
	int ch = 0;

	if (buf == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	if (maxLen <= 0)
		return 0;

	while (count < maxLen) {
		int res = sceKernelLockMutex(port->mtxRx, 1, NULL);
		if (res < 0)
			return res;

		for (;;) {
			int intr = sceKernelCpuSuspendIntr();
			SceUInt32 readIdx = port->ringRead;
			SceUInt32 nextRead = readIdx + 1U;
			SceUInt16 sample;

			if (nextRead >= port->ringCapacity)
				nextRead = 0U;

			if (port->ringWrite != readIdx) {
				if (port->ringOverflow == 1) {
					sceKernelCpuResumeIntr(intr);
					sceKernelUnlockMutex(port->mtxRx, 1);
					return SCE_PD_UART_ERROR_OVERFLOW;
				}
				sample = port->ringBuf[readIdx];
				port->ringRead = nextRead;
				sceKernelCpuResumeIntr(intr);

				if ((sample & 0x700U) != 0U) {
					sceKernelUnlockMutex(port->mtxRx, 1);
					return decodeRxSampleError(sample);
				}
				ch = (int)(SceUInt8)sample;
				break;
			}

			sceKernelCpuResumeIntr(intr);
			{
				SceUInt32 outBits = 0;
				res = sceKernelWaitEventFlagCB(port->evf, 0x46FU, 5U, &outBits, NULL);
				if (res < 0) {
					if (res == SCE_KERNEL_ERROR_WAIT_TIMEOUT)
						break;
					sceKernelUnlockMutex(port->mtxRx, 1);
					return res;
				}
				if ((outBits & 0x42EU) != 0U) {
					sceKernelUnlockMutex(port->mtxRx, 1);
					return decodeRxIntrError(outBits);
				}
			}
		}

		sceKernelUnlockMutex(port->mtxRx, 1);
		if (ch == '\r' || ch == '\n')
			break;
		buf[count++] = (SceUInt8)ch;
	}

	return count;
}

int ScePdUart_8ACB80C1(int enable)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 val = (enable != 0) ? 0xFFU : 0x00U;
	int res = sceSysconNvsWriteData(0x481U, &val, 1U);

	sceSyscallLeave(state);
	return res;
}

int ScePdUart_8F9978AC(SceUInt32 portIdx, const void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	void *kbuf = NULL;
	SceUID uid;
	int res;

	if (userBuf == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		uid = sceKernelAllocMemBlockForKernel(
			"UART-SendData", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
			(size + 0xFFFU) & ~0xFFFU, NULL);
		if (uid < 0) {
			res = uid;
		} else {
			sceKernelGetMemBlockBase(uid, &kbuf);
			res = sceKernelCopyFromUser(kbuf, userBuf, size);
			if (res >= 0)
				res = ScePdUartForDriver_7FD48FCE(portIdx, (const SceUInt8 *)kbuf, size);
			sceKernelFreeMemBlock(uid);
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdUart_96172F5C(SceUInt32 portIdx, void *userBuf, int size, SceUInt32 *userTimeout)
{
	SceUInt32 state = sceSyscallEnter();
	void *kbuf = NULL;
	SceUInt32 timeout = 0;
	SceUInt32 *timeoutPtr = NULL;
	SceUID uid;
	int res;

	if (userBuf == NULL) {
		sceSyscallLeave(state);
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	uid = sceKernelAllocMemBlockForKernel(
		"UART-RecvData", SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
		((SceUInt32)size + 0xFFFU) & ~0xFFFU, NULL);
	if (uid < 0) {
		sceSyscallLeave(state);
		return uid;
	}

	sceKernelGetMemBlockBase(uid, &kbuf);
	res = 0;
	if (userTimeout != NULL) {
		res = sceKernelCopyFromUser(&timeout, userTimeout, sizeof(timeout));
		if (res >= 0)
			timeoutPtr = &timeout;
	}
	if (res >= 0)
		res = ScePdUartForDriver_06183DD4(portIdx, (SceUInt8 *)kbuf, size, timeoutPtr);
	if (res >= 0) {
		int copyRes = sceKernelCopyToUser(userBuf, kbuf, (SceSize)size);
		if (copyRes < 0) {
			res = copyRes;
		} else if (timeoutPtr != NULL) {
			copyRes = sceKernelCopyToUser(userTimeout, &timeout, sizeof(timeout));
			if (copyRes < 0)
				res = copyRes;
		}
	}

	sceKernelFreeMemBlock(uid);
	sceSyscallLeave(state);
	return res;
}

int ScePdUart_41B1EB51(SceUInt32 portIdx, const ScePdUartConfig *userCfg)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdUartConfig cfg;
	int res;

	if (userCfg == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceKernelCopyFromUser(&cfg, userCfg, sizeof(cfg));
		if (res >= 0)
			res = ScePdUartForDriver_4DC8A35B(portIdx, &cfg);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdUart_7DD853FC(SceUInt32 *userInfo)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt32 info;
	int res;

	if (userInfo == NULL) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = ScePdUartForDriver_98B0C557(&info);
		if (res >= 0)
			res = sceKernelCopyToUser(userInfo, &info, sizeof(info));
	}

	sceSyscallLeave(state);
	return res;
}
