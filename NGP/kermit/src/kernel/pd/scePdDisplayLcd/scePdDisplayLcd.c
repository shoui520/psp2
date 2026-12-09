/*
 * ScePdDisplayLcd - Factory peripheral diagnostic LCD display kernel wrapper (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include "pd_common.h"

#define LCD_I2C_BUS            1
#define LCD_I2C_ADDR_WRITE     0xC8
#define LCD_I2C_ADDR_READ      0xC9
#define LCD_REG_BUF_MAX        128U

typedef struct ScePdLcdI2cRegPair {
	SceUInt8 reg;
	SceUInt8 val;
} ScePdLcdI2cRegPair;

extern int sceKernelDelayThread(SceUInt32 usec);
extern void *memset(void *dst, int val, size_t n);

extern int SceLcdForDriver_1A0A7519(void);
extern int SceLcdForDriver_223C8375(SceUInt32 cmd, void *buf, SceUInt32 size);
extern int SceLcdForDriver_3A6D6AC3(void);
extern int SceLcdForDriver_5127FB5E(SceUInt32 cmd, const void *buf, SceUInt32 size);
extern int SceLcdForDriver_581D3A87(SceUInt32 brightness);
extern int SceLcdForDriver_5F4124AB(void);
extern int SceLcdForDriver_6A08623C(void);
extern int SceLcdForDriver_C0A2A6EA(void);
extern int SceLcdForDriver_E03E120B(SceUInt16 *out0, SceUInt16 *out1);

extern int sceI2cMasterTransmit(int bus, int addr, const void *buf, SceSize size);
extern int sceI2cMasterTransmitReceive(int bus, int txAddr, const void *txBuf, SceSize txSize,
				       int rxAddr, void *rxBuf, SceSize rxSize);

extern int ScePervasiveForDriver_07F2A738(void);
extern int ScePervasiveForDriver_7B16F900(int arg0);
extern int ScePervasiveForDriver_91C80C41(int head, int clk);
extern int ScePervasiveForDriver_A85BF98A(int arg0);
extern int scePervasiveIftuDsiClkGateEnable(int head, int mask);
extern int ScePervasiveForDriver_E92E28FF(void);
extern int scePervasiveIftuDsiResetDisable(int head, int mask);

extern int sceIftuEnable(int bus);
extern int SceIftuForDriver_0FCBF457(int a0, int a1);
extern int sceIftuDisable(int bus);
extern int SceIftuForDriver_D64F4C6B(int a0, int a1);
extern int sceIftuSetOutputFormat(int bus, int width, int height, int format, int flags);

extern int sceGpioSetPortMode(int bus, int port, int mode);
extern int sceGpioPortClear(int bus, int port);

extern int SceDsiForDriver_4DF9E924(int head);
extern int sceDsiStartMaster(int head);
extern int SceDsiForDriver_97BFEA76(int head, int mode);
extern int sceDsiStartDisplay(int head, int mode);

static const ScePdLcdI2cRegPair g_lcdI2cInitSeq[] = {
	{ 0x01U, 0x11U },
	{ 0x03U, 0x01U },
	{ 0x04U, 0x00U },
	{ 0x05U, 0xFFU },
	{ 0x06U, 0x06U },
	{ 0x07U, 0x72U },
	{ 0xFFU, 0xFFU },
};

int module_start(SceSize argc, const void *args)
{
	int retry;

	for (retry = 11; retry > 0; retry--) {
		if (SceLcdForDriver_581D3A87(0x10000U) >= 0)
			break;
		sceKernelDelayThread(100000U);
	}
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdDisplayLcdForDriver_BCA03318(SceUInt16 *out0, SceUInt16 *out1)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceLcdForDriver_E03E120B(out0, out1);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcdForDriver_2CC3F05C(SceUInt32 cmd, void *buf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (buf == NULL || size > LCD_REG_BUF_MAX)
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		res = SceLcdForDriver_223C8375(cmd, buf, size);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcdForDriver_D4AE9E42(SceUInt32 cmd, const void *buf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (buf == NULL || size > LCD_REG_BUF_MAX)
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		res = SceLcdForDriver_5127FB5E(cmd, buf, size);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcdForDriver_FABCCC80(SceUInt32 brightness)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceLcdForDriver_581D3A87(brightness);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcdForDriver_E9AFAD32(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceLcdForDriver_3A6D6AC3();

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcdForDriver_D88BD01D(const SceUInt8 *reg, const SceUInt8 *val)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 txBuf[2];
	int res;

	txBuf[0] = *reg;
	txBuf[1] = *val;
	res = sceI2cMasterTransmit(LCD_I2C_BUS, LCD_I2C_ADDR_WRITE, txBuf, sizeof(txBuf));

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcdForDriver_E786B6C1(const void *txBuf, void *rxBuf)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceI2cMasterTransmitReceive(
		LCD_I2C_BUS, LCD_I2C_ADDR_READ, txBuf, 4U,
		LCD_I2C_ADDR_READ, rxBuf, 4U);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_3744DFA9(int mode)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (mode == 0)
		res = SceLcdForDriver_1A0A7519();
	else if (mode == 1)
		res = SceLcdForDriver_5F4124AB();
	else
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_FC79287D(void)
{
	SceUInt32 state = sceSyscallEnter();

	ScePervasiveForDriver_A85BF98A(2);
	ScePervasiveForDriver_7B16F900(2);
	sceGpioPortClear(0, 0);
	sceGpioPortClear(1, 7);

	sceSyscallLeave(state);
	return 0;
}

int ScePdDisplayLcd_BCC3AB80(void)
{
	SceUInt32 state = sceSyscallEnter();

	sceGpioPortClear(0, 0);
	sceGpioPortClear(1, 7);

	sceSyscallLeave(state);
	return 0;
}

int ScePdDisplayLcd_953AA13B(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceGpioSetPortMode(0, 0, 0);

	if (res >= 0)
		res = sceGpioSetPortMode(1, 7, 0);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_5A4B8C90(void)
{
	SceUInt32 state = sceSyscallEnter();
	int buses[2] = { 0, 1 };
	int res;

	res = SceDsiForDriver_97BFEA76(0, 0);
	if (res >= 0) {
		int clk = SceDsiForDriver_4DF9E924(0);
		res = ScePervasiveForDriver_91C80C41(0, clk);
	}
	if (res >= 0)
		res = scePervasiveIftuDsiClkGateEnable(0, 0x0F);
	if (res >= 0)
		res = scePervasiveIftuDsiResetDisable(0, 0x07);
	if (res >= 0)
		res = sceDsiStartMaster(0);
	if (res >= 0)
		res = sceIftuSetOutputFormat(buses[0], 960, 544, 32, 0);
	if (res >= 0)
		res = sceIftuSetOutputFormat(buses[1], 960, 544, 32, 0);
	if (res >= 0)
		res = sceIftuEnable(0);
	if (res >= 0)
		res = sceIftuEnable(1);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_9AEBB186(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceDsiStartDisplay(0, 0);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_F938830D(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res;

	if (SceLcdForDriver_6A08623C() == 0) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = SceLcdForDriver_C0A2A6EA();
		if (res >= 0) {
			const ScePdLcdI2cRegPair *p;
			for (p = g_lcdI2cInitSeq; p->reg != 0xFFU; p++) {
				SceUInt8 txBuf[2];
				txBuf[0] = p->reg;
				txBuf[1] = p->val;
				res = sceI2cMasterTransmit(LCD_I2C_BUS, LCD_I2C_ADDR_WRITE, txBuf, sizeof(txBuf));
				if (res < 0)
					break;
			}
		}
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_C13E25E8(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceIftuDisable(0);

	if (res >= 0)
		res = sceIftuDisable(1);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_2958FE1B(void)
{
	SceUInt32 state = sceSyscallEnter();
	int res = ScePervasiveForDriver_07F2A738();

	if (res >= 0)
		res = ScePervasiveForDriver_E92E28FF();
	if (res >= 0)
		res = SceIftuForDriver_D64F4C6B(4, 0);
	if (res >= 0)
		res = SceIftuForDriver_0FCBF457(4, 0);

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_85F30B78(SceUInt16 *userOut0, SceUInt16 *userOut1)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt16 out0 = 0;
	SceUInt16 out1 = 0;
	int res = SceLcdForDriver_E03E120B(&out0, &out1);

	if (res >= 0)
		res = sceKernelCopyToUser(userOut0, &out0, sizeof(out0));
	if (res >= 0)
		res = sceKernelCopyToUser(userOut1, &out1, sizeof(out1));

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_D643156F(SceUInt32 cmd, void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[LCD_REG_BUF_MAX];
	int res;

	memset(buf, 0, sizeof(buf));
	if (userBuf == NULL || size > sizeof(buf)) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = SceLcdForDriver_223C8375(cmd, buf, size);
		if (res >= 0)
			res = sceKernelCopyToUser(userBuf, buf, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_5E483AEC(SceUInt32 cmd, const void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[LCD_REG_BUF_MAX];
	int res;

	memset(buf, 0, sizeof(buf));
	if (userBuf == NULL || size > sizeof(buf)) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		res = sceKernelCopyFromUser(buf, userBuf, size);
		if (res >= 0)
			res = SceLcdForDriver_5127FB5E(cmd, buf, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_37A15123(const SceUInt8 *userReg, const SceUInt8 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 txBuf[2] = { 0, 0 };
	int res = sceKernelCopyFromUser(&txBuf[0], userReg, 1U);

	if (res >= 0)
		res = sceKernelCopyFromUser(&txBuf[1], userVal, 1U);
	if (res >= 0)
		res = sceI2cMasterTransmit(LCD_I2C_BUS, LCD_I2C_ADDR_WRITE, txBuf, sizeof(txBuf));

	sceSyscallLeave(state);
	return res;
}

int ScePdDisplayLcd_64CE6FAA(const SceUInt8 *userReg, SceUInt8 *userVal)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 reg = 0;
	SceUInt8 val = 0;
	int res = sceKernelCopyFromUser(&reg, userReg, 1U);

	if (res >= 0)
		res = sceI2cMasterTransmitReceive(
			LCD_I2C_BUS, LCD_I2C_ADDR_READ, &reg, 1U,
			LCD_I2C_ADDR_READ, &val, 1U);
	if (res >= 0)
		res = sceKernelCopyToUser(userVal, &val, 1U);

	sceSyscallLeave(state);
	return res;
}
