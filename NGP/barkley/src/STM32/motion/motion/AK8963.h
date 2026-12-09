/*
 * AK8963: AKM's magnetometer (image 02), on the I2C bus in its 16-bit output mode: its
 * id, its fuse ROM, its self test and its single measurements. A soft reset (CNTL2)
 * brings it back after the MCU's STOP mode.
 */
#ifndef AK8963_H
#define AK8963_H

#include "stm32f10x_type.h"
#include "Callback.h"
#include "Gpio.h"
#include "I2cRegIf.h"
#include "Timer.h"

/* what Boot reads of the device (DeviceInfo's magInfo) */
struct AK8963Info {
	u8 id[2];			/* WIA, INFO */
	u8 sensitivity[3];		/* the fuse ROM's ASAX, ASAY, ASAZ */
	u8 status;			/* AK8963_STATUS_* */
	s16 selfTest[3];		/* the self test's measurement */
};

/* AK8963Info's status */
enum {
	AK8963_STATUS_BOOTING		= 1 << 0,
	AK8963_STATUS_FAILED		= 1 << 1,
	AK8963_STATUS_SELF_TEST_ERROR	= 1 << 2,	/* ST2: not 16 bits, or an overflow */
	AK8963_STATUS_SELF_TEST_RANGE	= 1 << 3,	/* outside the data sheet's range */
	AK8963_STATUS_ABSENT		= 1 << 7,	/* WIA not read yet */
};

class AK8963 {
public:
	typedef Callback<void (s32)> Done;

	AK8963(I2cRegIf *i2c, ExtiHandler *drdy);
	void Boot(u8 *info, Done::Func func, void *arg);
	void Reboot(u8 *info, Done::Func func, void *arg);
	void ResetAndMeasure(u8 *data, Done::Func func, void *arg);
	void Measure(u8 *data, Done::Func func, void *arg);
	void AbortBoot();
	void AbortMeasure();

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
	typedef void (AK8963::*Step)(s32 result);

	void OnReadId(s32 result);
	void OnSoftReset(s32 result);
	static void ResetWaitCallback(void *arg);
	void OnResetWait(s32 result);
	void OnPowerDown(s32 result);
	void OnReadInfo(s32 result);
	void OnFuseRomMode(s32 result);
	void OnReadSensitivity(s32 result);
	void OnFuseRomExit(s32 result);
	void FinishBoot(s32 result);
	void OnMeasureReset(s32 result);
	static void MeasureResetWaitCallback(void *arg);
	void OnMeasureResetWait(s32 result);
	void OnMeasureStart(s32 result);
	void OnSelfTestStart(s32 result);
	static void SelfTestReadyCallback(void *arg, s8 level);
	void OnSelfTestReady(s8 level);
	void OnReadSelfTest(s32 result);
	void OnReadSelfTestStatus(s32 result);
	void OnSelfTestEnd(s32 result);
	bool CheckSelfTest();
	static void MeasureReadyCallback(void *arg, s8 level);
	void OnMeasureReady(s8 level);
	void OnReadMeasurement(s32 result);
	void OnReadMeasureStatus(s32 result);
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

	/* Boot's: the device not found yet */
	void SetDetecting()
	{
		info_->status = AK8963_STATUS_ABSENT | AK8963_STATUS_BOOTING;
	}

	void SetBooting()
	{
		info_->status = AK8963_STATUS_BOOTING;
	}

	void SetPresent()
	{
		info_->status &= ~AK8963_STATUS_ABSENT;
	}

	void ClearBooting()
	{
		info_->status &= ~AK8963_STATUS_BOOTING;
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
	u8 *data_;			/* Measure's: ST2 >> 3, then HX, HY, HZ */
	Done done_;
	Done measured_;
	u32 reserved2_[2];
	AK8963Info *info_;
	Timer timer_;			/* the waits after a soft reset */
	s8 state_;			/* the boot's step */
	s32 result_;
	Step step_;			/* called when the bus operation ends */
	u32 reserved3_[2];
	const u8 *regs_;		/* a transfer of several registers */
	u8 *buffer_;
	u32 count_;
};

#endif
