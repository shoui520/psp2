/*
 * HSCDTD: Alps's magnetometer (image 02), on the I2C bus, in either of the two variants
 * its INFO register tells apart: its id, its self test (the STB register's answers)
 * and its forced single measurements. A soft reset (CTRL3) brings it back after the
 * MCU's STOP mode, and starts the measurements after a reset.
 *
 * Sony's name for the class is not in the image (its messages call it MagnSensor);
 * this one is the device's.
 */
#ifndef HSCDTD_H
#define HSCDTD_H

#include "stm32f10x_type.h"
#include "Callback.h"
#include "Gpio.h"
#include "I2cRegIf.h"
#include "Timer.h"

/* what Boot reads of the device (DeviceInfo's magInfo) */
struct HSCDTDInfo {
	u8 id[2];			/* WIA, the variant (HSCDTD_TYPE_*) */
	u8 reserved[3];
	u8 status;			/* HSCDTD_STATUS_* */
	u8 selfTestStep;		/* the self test's answer that was wrong: 1, 2, 3 */
	u8 reserved2;
};

/* HSCDTDInfo's status */
enum {
	HSCDTD_STATUS_BOOTING		= 1 << 0,
	HSCDTD_STATUS_FAILED		= 1 << 1,
	HSCDTD_STATUS_SELF_TEST		= 1 << 3,	/* STB's answer is wrong */
	HSCDTD_STATUS_ABSENT		= 1 << 7,	/* WIA not read yet */
};

/* the variants, from INFO */
enum {
	HSCDTD_TYPE_NONE,
	HSCDTD_TYPE_1,			/* INFO 0x5445 */
	HSCDTD_TYPE_2,			/* INFO 0x1511 */
	HSCDTD_TYPES,
};

class HSCDTD {
public:
	typedef Callback<void (s32)> Done;

	HSCDTD(I2cRegIf *i2c, ExtiHandler *drdy);
	void Boot(u8 *info, Done::Func func, void *arg);
	void Reboot(u8 *info, Done::Func func, void *arg);
	void ResetAndMeasure(u8 *data, Done::Func func, void *arg);
	void Measure(u8 *data, Done::Func func, void *arg);
	void AbortBoot();
	void AbortMeasure();
	u8 Type();			/* HSCDTD_TYPE_*, from the INFO register */

	void Enable()
	{
		i2c_->Enable();
	}

	void Disable()
	{
		i2c_->Disable();
	}

	void Select()
	{
		i2c_->SetAddress(0x0C << 1);
	}

private:
	typedef void (HSCDTD::*Step)(s32 result);

	void OnReadId(s32 result);
	void OnSoftReset(s32 result);
	static void ResetWaitCallback(void *arg);
	void OnResetWait(s32 result);
	void OnReadInfo(s32 result);
	void FinishBoot(s32 result);
	void OnActive(s32 result);
	void OnSelfTestStart(s32 result);
	void OnReadSelfTestIdle(s32 result);
	void OnSelfTestCommand(s32 result);
	static void SelfTestWaitCallback(void *arg);
	void OnSelfTestWait(s32 result);
	void OnReadSelfTestResponse(s32 result);
	void OnReadSelfTestEnd(s32 result);
	void OnStandby(s32 result);
	static void StandbyWaitCallback(void *arg);
	void OnStandbyWait(s32 result);
	static void ActiveWaitCallback(void *arg);
	void OnMeasureReset(s32 result);
	static void MeasureResetWaitCallback(void *arg);
	void OnMeasureResetWait(s32 result);
	void OnMeasureConfig(s32 result);
	static void MeasureConfigWaitCallback(void *arg);
	void OnMeasureConfigWait(s32 result);
	void OnMeasureStart(s32 result);
	static void MeasureReadyCallback(void *arg, s8 level);
	void OnMeasureReady(s8 level);
	void OnReadMeasurement(s32 result);
	void OnReadMeasureStatus(s32 result);
	void OnReadMeasureEnd(s32 result);
	static void StepCallback(void *arg, s32 result);
	void WriteByte(u8 reg, u8 value, Step step);
	void ReadByte(u8 reg, Step step);
	void SetTransfer(const u8 *regs, u8 *buffer, u32 count, Step step);
	void WriteBytes(const u8 *regs, const u8 *values, u32 count, Step step);
	static void WriteCallback(void *arg, s32 result);
	void OnWrite(s32 result);
	void ReadBytes(const u8 *regs, u8 *buffer, u32 count, Step step);
	static void ReadCallback(void *arg, s32 result);
	void OnRead(s32 result);
	void ReadHalfwords(const u8 *regs, u8 *buffer, u32 count, Step step);
	static void ReadHalfwordCallback(void *arg, s32 result);
	void OnReadHalfword(s32 result);
	void SetError(u8 flags);
	bool IsType1();

	/* Boot's: the device not found yet */
	void SetDetecting()
	{
		info_->status = HSCDTD_STATUS_ABSENT | HSCDTD_STATUS_BOOTING;
		info_->selfTestStep = 0;
		info_->reserved2 = 0;
	}

	void SetBooting()
	{
		info_->status = HSCDTD_STATUS_BOOTING;
		info_->selfTestStep = 0;
		info_->reserved2 = 0;
	}

	void SetPresent()
	{
		info_->status &= ~HSCDTD_STATUS_ABSENT;
	}

	void ClearBooting()
	{
		info_->status &= ~HSCDTD_STATUS_BOOTING;
	}

	void ClearId()
	{
		id_[0] = 0;
		id_[1] = 0;
		id_[2] = 0;
	}

	u8 ByteData()
	{
		return i2c_->ByteData();
	}

	void Next(s32 result)
	{
		(this->*step_)(result);
	}

	static void IgnoreDone(void *arg, s32 result) {}

	I2cRegIf *i2c_;
	ExtiHandler *drdy_;
	u32 reserved_;
	u8 *data_;			/* Measure's: the status, then X, Y, Z */
	Done done_;
	Done measured_;
	u32 reserved2_[2];
	HSCDTDInfo *info_;
	u8 id_[3];			/* WIA, INFO (two bytes) */
	Timer timer_;			/* the waits after a reset or a mode change */
	u8 reserved3_;
	s8 state_;			/* the boot's step */
	s32 result_;
	Step step_;			/* called when the bus operation ends */
	u32 reserved4_[2];
	const u8 *regs_;		/* a transfer of several registers */
	u8 *buffer_;
	u32 count_;
};

#endif
