/*
 * AK8963: AKM's magnetometer (image 02), on the I2C bus.
 *
 * As the AK8975's driver: a chain of steps, each started by the end of the bus
 * operation before it (step_). Boot reads the id (WIA): another device answers
 * otherwise, and the boot ends without an error and without the device. Then it powers
 * the device down, reads its id and its fuse ROM's sensitivity adjustments, and runs
 * the self test (the internal magnetic field, read once DRDY rises). Reboot starts
 * from a soft reset instead of the id. A measurement is a single one, read when DRDY
 * rises; ResetAndMeasure resets the device first.
 */

#if MOTION_IMAGE == 2

#include "AK8963.h"

/* the registers */
enum {
	AK8963_WIA	= 0x00,
	AK8963_INFO	= 0x01,
	AK8963_HXL	= 0x03,
	AK8963_HYL	= 0x05,
	AK8963_HZL	= 0x07,
	AK8963_ST2	= 0x09,
	AK8963_CNTL1	= 0x0A,
	AK8963_CNTL2	= 0x0B,
	AK8963_ASTC	= 0x0C,
	AK8963_ASAX	= 0x10,
	AK8963_ASAY	= 0x11,
	AK8963_ASAZ	= 0x12,
};

/* WIA: the device's id */
#define AK8963_DEVICE_ID	0x48

/* CNTL1's modes, with BIT (16-bit output) */
enum {
	AK8963_MODE_POWER_DOWN	= 0x10,
	AK8963_MODE_SINGLE	= 0x11,
	AK8963_MODE_SELF_TEST	= 0x18,
	AK8963_MODE_FUSE_ROM	= 0x1F,
};

/* CNTL2: SRST */
#define AK8963_SOFT_RESET	0x01

/* ST2: HOFL, BITM */
#define AK8963_ST2_OVERFLOW	0x08
#define AK8963_ST2_16BIT	0x10

/* the waits, in milliseconds, after a soft reset */
#define AK8963_RESET_WAIT	3

static const u8 powerDownRegs[2] = { AK8963_ASTC, AK8963_CNTL1 };
static const u8 powerDownValues[2] = { 0, AK8963_MODE_POWER_DOWN };
static const u8 idRegs[2] = { AK8963_WIA, AK8963_INFO };

/* the three axes' measurement */
static const u8 measurementRegs[3] = { AK8963_HXL, AK8963_HYL, AK8963_HZL };
static const u8 sensitivityRegs[3] = { AK8963_ASAX, AK8963_ASAY, AK8963_ASAZ };

/* the self test's range per axis (the data sheet's, at 16 bits) */
static const struct {
	s16 min;
	s16 max;
} selfTestRange[3] = {
	{ -200, 200 },
	{ -200, 200 },
	{ -3200, -800 },
};

AK8963::AK8963(I2cRegIf *i2c, ExtiHandler *drdy)
	: i2c_(i2c), drdy_(drdy), state_(0)
{
}

void AK8963::Boot(u8 *info, Done::Func func, void *arg)
{
	state_ = 1;
	info_ = (AK8963Info *)info;
	done_.Set(func, arg);
	drdy_->Disable();
	SetDetecting();
	ReadByte(AK8963_WIA, &AK8963::OnReadId);
}

void AK8963::OnReadId(s32 result)
{
	state_ = 2;
	if (result != 0) {
		FinishBoot(result);
	} else if (ByteData() == AK8963_DEVICE_ID) {
		info_->id[0] = AK8963_DEVICE_ID;
		SetPresent();
		WriteBytes(powerDownRegs, powerDownValues, 2, &AK8963::OnPowerDown);
	} else {
		done_(0);
	}
}

void AK8963::Reboot(u8 *info, Done::Func func, void *arg)
{
	state_ = 3;
	info_ = (AK8963Info *)info;
	done_.Set(func, arg);
	drdy_->Disable();
	SetBooting();
	WriteByte(AK8963_CNTL2, AK8963_SOFT_RESET, &AK8963::OnSoftReset);
}

void AK8963::OnSoftReset(s32 result)
{
	if (result != 0)
		FinishBoot(result);
	else
		timer_.Start(AK8963_RESET_WAIT, ResetWaitCallback, this);
}

void AK8963::ResetWaitCallback(void *arg)
{
	static_cast<AK8963 *>(arg)->OnResetWait(0);
}

void AK8963::OnResetWait(s32 result)
{
	if (result != 0)
		FinishBoot(result);
	else
		WriteBytes(powerDownRegs, powerDownValues, 2, &AK8963::OnPowerDown);
}

void AK8963::OnPowerDown(s32 result)
{
	state_ = 4;
	if (result != 0)
		FinishBoot(result);
	else
		ReadBytes(idRegs, info_->id, 2, &AK8963::OnReadInfo);
}

void AK8963::OnReadInfo(s32 result)
{
	state_ = 5;
	if (result != 0)
		FinishBoot(result);
	else
		WriteByte(AK8963_CNTL1, AK8963_MODE_FUSE_ROM, &AK8963::OnFuseRomMode);
}

void AK8963::OnFuseRomMode(s32 result)
{
	state_ = 6;
	if (result != 0)
		FinishBoot(result);
	else
		ReadBytes(sensitivityRegs, info_->sensitivity, 3, &AK8963::OnReadSensitivity);
}

void AK8963::OnReadSensitivity(s32 result)
{
	state_ = 7;
	if (result != 0)
		FinishBoot(result);
	else
		WriteByte(AK8963_CNTL1, AK8963_MODE_POWER_DOWN, &AK8963::OnFuseRomExit);
}

void AK8963::OnFuseRomExit(s32 result)
{
	static const u8 regs[2] = { AK8963_ASTC, AK8963_CNTL1 };
	static const u8 values[2] = { 0x40, AK8963_MODE_SELF_TEST };	/* ASTC: SELF */

	state_ = 8;
	if (result != 0) {
		FinishBoot(result);
	} else {
		drdy_->ClearPending();
		drdy_->Start(1, SelfTestReadyCallback, this);
		WriteBytes(regs, values, 2, &AK8963::OnSelfTestStart);
	}
}

void AK8963::FinishBoot(s32 result)
{
	result_ = result;
	ClearBooting();
	if (result != 0)
		SetError(AK8963_STATUS_FAILED);
	done_(result);
}

void AK8963::ResetAndMeasure(u8 *data, Done::Func func, void *arg)
{
	data_ = data;
	measured_.Set(func, arg);
	WriteByte(AK8963_CNTL2, AK8963_SOFT_RESET, &AK8963::OnMeasureReset);
}

void AK8963::OnMeasureReset(s32 result)
{
	if (result != 0)
		measured_(result);
	else
		timer_.Start(AK8963_RESET_WAIT, MeasureResetWaitCallback, this);
}

void AK8963::MeasureResetWaitCallback(void *arg)
{
	static_cast<AK8963 *>(arg)->OnMeasureResetWait(0);
}

void AK8963::OnMeasureResetWait(s32 result)
{
	if (result != 0) {
		measured_(result);
	} else {
		WriteByte(AK8963_CNTL1, AK8963_MODE_SINGLE, &AK8963::OnMeasureStart);
		drdy_->ClearPending();
		drdy_->Start(1, MeasureReadyCallback, this);
	}
}

void AK8963::Measure(u8 *data, Done::Func func, void *arg)
{
	data_ = data;
	measured_.Set(func, arg);
	WriteByte(AK8963_CNTL1, AK8963_MODE_SINGLE, &AK8963::OnMeasureStart);
	drdy_->ClearPending();
	drdy_->Start(1, MeasureReadyCallback, this);
}

void AK8963::OnMeasureStart(s32 result)
{
	if (result != 0) {
		drdy_->Disable();
		measured_(result);
	}
}

void AK8963::OnSelfTestStart(s32 result)
{
	state_ = 9;
	if (result != 0)
		FinishBoot(result);
}

void AK8963::SelfTestReadyCallback(void *arg, s8 level)
{
	static_cast<AK8963 *>(arg)->OnSelfTestReady(level);
}

void AK8963::OnSelfTestReady(s8 level)
{
	state_ = 10;
	drdy_->Disable();
	ReadHalfwords(measurementRegs, (u8 *)info_->selfTest, 3, &AK8963::OnReadSelfTest);
}

void AK8963::OnReadSelfTest(s32 result)
{
	state_ = 11;
	if (result != 0)
		FinishBoot(result);
	else
		ReadByte(AK8963_ST2, &AK8963::OnReadSelfTestStatus);
}

void AK8963::OnReadSelfTestStatus(s32 result)
{
	static const u8 regs[2] = { AK8963_ASTC, AK8963_CNTL1 };
	static const u8 values[2] = { 0, AK8963_MODE_POWER_DOWN };

	state_ = 12;
	if (result != 0) {
		FinishBoot(result);
		return;
	}
	if ((ByteData() & (AK8963_ST2_16BIT | AK8963_ST2_OVERFLOW)) == AK8963_ST2_16BIT) {
		if (!CheckSelfTest())
			SetError(AK8963_STATUS_SELF_TEST_RANGE);
	} else {
		SetError(AK8963_STATUS_SELF_TEST_ERROR);
	}
	WriteBytes(regs, values, 2, &AK8963::OnSelfTestEnd);
}

void AK8963::OnSelfTestEnd(s32 result)
{
	state_ = 13;
	if (result != 0)
		FinishBoot(result);
	else
		FinishBoot(0);
}

/* the self test's values, adjusted by the fuse ROM's sensitivity, in the range */
bool AK8963::CheckSelfTest()
{
	s16 value[3];
	s16 adjustment[3];
	bool result = true;

	for (u8 i = 0; i < 3; i++) {
		adjustment[i] = (info_->sensitivity[i] - 128) * 5000 / 128 + 10000;
		value[i] = info_->selfTest[i] * adjustment[i] / 10000;
		if (value[i] < selfTestRange[i].min || selfTestRange[i].max < value[i])
			result = false;
	}
	return result;
}

void AK8963::MeasureReadyCallback(void *arg, s8 level)
{
	static_cast<AK8963 *>(arg)->OnMeasureReady(level);
}

void AK8963::OnMeasureReady(s8 level)
{
	drdy_->Disable();
	ReadHalfwords(measurementRegs, data_ + 1, 3, &AK8963::OnReadMeasurement);
}

void AK8963::OnReadMeasurement(s32 result)
{
	if (result != 0)
		measured_(result);
	else
		ReadByte(AK8963_ST2, &AK8963::OnReadMeasureStatus);
}

void AK8963::OnReadMeasureStatus(s32 result)
{
	if (result != 0) {
		measured_(result);
	} else {
		*data_ = ByteData() >> 3;
		measured_(0);
	}
}

void AK8963::StepCallback(void *arg, s32 result)
{
	static_cast<AK8963 *>(arg)->Next(result);
}

void AK8963::WriteByte(u8 reg, u8 value, Step step)
{
	step_ = step;
	i2c_->WriteByte(reg, value, StepCallback, this);
}

void AK8963::ReadByte(u8 reg, Step step)
{
	step_ = step;
	i2c_->ReadByte(reg, StepCallback, this);
}

void AK8963::SetTransfer(const u8 *regs, u8 *buffer, u32 count, Step step)
{
	regs_ = regs;
	buffer_ = buffer;
	count_ = count;
	step_ = step;
}

void AK8963::WriteBytes(const u8 *regs, const u8 *values, u32 count, Step step)
{
	SetTransfer(regs, (u8 *)values, count, step);
	i2c_->WriteByte(*regs, *values, WriteCallback, this);
}

void AK8963::WriteCallback(void *arg, s32 result)
{
	static_cast<AK8963 *>(arg)->OnWrite(result);
}

void AK8963::OnWrite(s32 result)
{
	if (result != 0) {
		(this->*step_)(result);
		return;
	}
	if (--count_ == 0) {
		(this->*step_)(result);
		return;
	}
	regs_++;
	buffer_++;
	i2c_->WriteByte(*regs_, *buffer_, WriteCallback, this);
}

void AK8963::ReadBytes(const u8 *regs, u8 *buffer, u32 count, Step step)
{
	SetTransfer(regs, buffer, count, step);
	i2c_->ReadByte(*regs, ReadCallback, this);
}

void AK8963::ReadCallback(void *arg, s32 result)
{
	static_cast<AK8963 *>(arg)->OnRead(result);
}

void AK8963::OnRead(s32 result)
{
	if (result != 0) {
		(this->*step_)(result);
		return;
	}
	u8 data = i2c_->ByteData();

	*buffer_++ = data;
	if (--count_ != 0) {
		regs_++;
		i2c_->ReadByte(*regs_, ReadCallback, this);
		return;
	}
	(this->*step_)(result);
}

void AK8963::ReadHalfwords(const u8 *regs, u8 *buffer, u32 count, Step step)
{
	SetTransfer(regs, buffer, count, step);
	i2c_->ReadHalfword(*regs, ReadHalfwordCallback, this);
}

void AK8963::ReadHalfwordCallback(void *arg, s32 result)
{
	static_cast<AK8963 *>(arg)->OnReadHalfword(result);
}

void AK8963::OnReadHalfword(s32 result)
{
	if (result != 0) {
		(this->*step_)(result);
		return;
	}
	u16 data = i2c_->HalfwordData();

	*(u16 *)buffer_ = data;
	buffer_ += 2;
	if (--count_ != 0) {
		regs_++;
		i2c_->ReadHalfword(*regs_, ReadHalfwordCallback, this);
		return;
	}
	(this->*step_)(result);
}

void AK8963::SetError(u8 flags)
{
	info_->status |= flags;
}

void AK8963::AbortBoot()
{
	drdy_->Disable();
	drdy_->ClearPending();
	done_.Set(IgnoreDone, this);
}

void AK8963::AbortMeasure()
{
	drdy_->Disable();
	drdy_->ClearPending();
	measured_.Set(IgnoreDone, this);
}

#endif
