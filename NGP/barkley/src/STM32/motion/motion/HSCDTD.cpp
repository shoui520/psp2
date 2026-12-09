/*
 * HSCDTD: Alps's magnetometer (image 02), on the I2C bus.
 *
 * As the AKM drivers: a chain of steps, each started by the end of the bus operation
 * before it (step_). Boot reads the id (WIA and INFO): another device answers
 * otherwise, and the boot ends without an error and without the device. The variant
 * found selects the registers and the values of every later step. The device is made
 * active, then the self test asks the STB register for its idle answer, starts the
 * test and expects the test's answer and the idle one again, and the device is put in
 * standby. Reboot starts from a soft reset and reads the id again. A measurement is a
 * forced single one, read when DRDY rises; ResetAndMeasure resets the device and
 * writes its configuration first.
 */

#if MOTION_IMAGE == 2

#include "HSCDTD.h"

/* the registers (variant 2's names; variant 1 has its STB at 0x0B) */
enum {
	HSCDTD_STB	= 0x0C,
	HSCDTD_INFO	= 0x0D,
	HSCDTD_WIA	= 0x0F,
	HSCDTD_OUTX	= 0x10,
	HSCDTD_OUTY	= 0x12,
	HSCDTD_OUTZ	= 0x14,
	HSCDTD_STAT	= 0x16,		/* variant 1's */
	HSCDTD_STATUS2	= 0x1A,		/* variant 1's */
	HSCDTD_CTRL1	= 0x1B,
	HSCDTD_CTRL2	= 0x1C,
	HSCDTD_CTRL3	= 0x1D,
	HSCDTD_CTRL4	= 0x1E,
};

/* WIA: the device's id */
#define HSCDTD_DEVICE_ID	0x49

/* INFO, read as a halfword, little endian */
#define HSCDTD_INFO_TYPE_1	0x5445
#define HSCDTD_INFO_TYPE_2	0x1511

/* STB's answers: idle, and while the self test runs */
#define HSCDTD_STB_IDLE		0x55
#define HSCDTD_STB_TEST		0xAA

/* the result of a measurement of a device whose variant is not known */
#define HSCDTD_ERROR_TYPE	902

/* the waits, in milliseconds */
#define HSCDTD_RESET_WAIT	4
#define HSCDTD_MODE_WAIT	3
#define HSCDTD_SELF_TEST_WAIT	4

static const u8 measurementRegs[3] = { HSCDTD_OUTX, HSCDTD_OUTY, HSCDTD_OUTZ };
static const u8 idRegs[3] = { HSCDTD_WIA, HSCDTD_INFO, HSCDTD_INFO + 1 };

/* per variant: CTRL3's self test command, STB's address, CTRL1 active, CTRL1 standby */
static const u8 selfTestCommand[HSCDTD_TYPES] = { 0, 0x20, 0x10 };
static const u8 stbRegs[HSCDTD_TYPES] = { 0, 0x0B, HSCDTD_STB };
static const u8 activeMode[HSCDTD_TYPES] = { 0, 0xEE, 0x9A };
static const u8 standbyMode[HSCDTD_TYPES] = { 0, 0x6E, 0x1A };

/* the measurements' configuration, per variant */
static const u8 configRegs1[2] = { HSCDTD_CTRL2, HSCDTD_CTRL1 };
static const u8 configValues1[2] = { 0xFF, 0xEE };
static const u8 configRegs2[3] = { HSCDTD_CTRL2, HSCDTD_CTRL4, HSCDTD_CTRL1 };
static const u8 configValues2[3] = { 0x0C, 0x90, 0x9A };
static const u8 *const configRegs[HSCDTD_TYPES] = { 0, configRegs1, configRegs2 };
static const u8 *const configValues[HSCDTD_TYPES] = { 0, configValues1, configValues2 };
static const u8 configCount[HSCDTD_TYPES] = { 0, 2, 3 };

/* CTRL3's force (a single measurement) and soft reset, per variant */
static const u8 forceCommand[HSCDTD_TYPES] = { 0, 0x40, 0x40 };
static const u8 resetCommand[HSCDTD_TYPES] = { 0, 0x80, 0x80 };

HSCDTD::HSCDTD(I2cRegIf *i2c, ExtiHandler *drdy)
	: i2c_(i2c), drdy_(drdy), state_(0)
{
	ClearId();
}

void HSCDTD::Boot(u8 *info, Done::Func func, void *arg)
{
	state_ = 1;
	info_ = (HSCDTDInfo *)info;
	done_.Set(func, arg);
	drdy_->Disable();
	SetDetecting();
	ReadBytes(idRegs, id_, 3, &HSCDTD::OnReadId);
}

void HSCDTD::OnReadId(s32 result)
{
	state_ = 2;
	if (result != 0) {
		FinishBoot(result);
	} else if (id_[0] == HSCDTD_DEVICE_ID) {
		info_->id[1] = Type();
		if (info_->id[1] == HSCDTD_TYPE_NONE) {
			done_(0);
		} else {
			info_->id[0] = id_[0];
			SetPresent();
			WriteByte(HSCDTD_CTRL1, activeMode[Type()], &HSCDTD::OnActive);
		}
	} else {
		done_(0);
	}
}

void HSCDTD::Reboot(u8 *info, Done::Func func, void *arg)
{
	state_ = 3;
	info_ = (HSCDTDInfo *)info;
	done_.Set(func, arg);
	drdy_->Disable();
	SetBooting();
	WriteByte(HSCDTD_CTRL3, resetCommand[Type()], &HSCDTD::OnSoftReset);
}

void HSCDTD::OnSoftReset(s32 result)
{
	if (result != 0)
		FinishBoot(result);
	else
		timer_.Start(HSCDTD_RESET_WAIT, ResetWaitCallback, this);
}

void HSCDTD::ResetWaitCallback(void *arg)
{
	static_cast<HSCDTD *>(arg)->OnResetWait(0);
}

void HSCDTD::OnResetWait(s32 result)
{
	if (result != 0)
		FinishBoot(result);
	else
		ReadBytes(idRegs, id_, 3, &HSCDTD::OnReadInfo);
}

void HSCDTD::OnReadInfo(s32 result)
{
	state_ = 4;
	if (result != 0) {
		info_->id[1] = Type();
		FinishBoot(result);
	} else {
		if (Type() == HSCDTD_TYPE_NONE)
			FinishBoot(HSCDTD_ERROR_TYPE);
		WriteByte(HSCDTD_CTRL1, activeMode[Type()], &HSCDTD::OnActive);
	}
}

void HSCDTD::FinishBoot(s32 result)
{
	result_ = result;
	ClearBooting();
	if (result != 0)
		SetError(HSCDTD_STATUS_FAILED);
	done_(result);
}

void HSCDTD::OnActive(s32 result)
{
	state_ = 10;
	if (result != 0)
		FinishBoot(result);
	else
		timer_.Start(HSCDTD_MODE_WAIT, ActiveWaitCallback, this);
}

void HSCDTD::OnSelfTestStart(s32 result)
{
	state_ = 11;
	ReadByte(stbRegs[Type()], &HSCDTD::OnReadSelfTestIdle);
}

void HSCDTD::OnReadSelfTestIdle(s32 result)
{
	state_ = 20;
	if (result != 0) {
		FinishBoot(result);
	} else if (ByteData() == HSCDTD_STB_IDLE) {
		WriteByte(HSCDTD_CTRL3, selfTestCommand[Type()], &HSCDTD::OnSelfTestCommand);
	} else {
		SetError(HSCDTD_STATUS_SELF_TEST);
		info_->selfTestStep = 1;
		FinishBoot(0);
	}
}

void HSCDTD::OnSelfTestCommand(s32 result)
{
	state_ = 21;
	if (result != 0)
		FinishBoot(result);
	else
		timer_.Start(HSCDTD_SELF_TEST_WAIT, SelfTestWaitCallback, this);
}

void HSCDTD::SelfTestWaitCallback(void *arg)
{
	static_cast<HSCDTD *>(arg)->OnSelfTestWait(0);
}

void HSCDTD::OnSelfTestWait(s32 result)
{
	state_ = 22;
	ReadByte(stbRegs[Type()], &HSCDTD::OnReadSelfTestResponse);
}

void HSCDTD::OnReadSelfTestResponse(s32 result)
{
	state_ = 23;
	if (result != 0) {
		FinishBoot(result);
	} else if (ByteData() == HSCDTD_STB_TEST) {
		ReadByte(stbRegs[Type()], &HSCDTD::OnReadSelfTestEnd);
	} else {
		SetError(HSCDTD_STATUS_SELF_TEST);
		info_->selfTestStep = 2;
		FinishBoot(0);
	}
}

void HSCDTD::OnReadSelfTestEnd(s32 result)
{
	state_ = 24;
	if (result != 0) {
		FinishBoot(result);
	} else if (ByteData() == HSCDTD_STB_IDLE) {
		if (IsType1())
			WriteByte(HSCDTD_CTRL1, standbyMode[Type()], &HSCDTD::OnStandby);
		else
			WriteByte(HSCDTD_CTRL1, standbyMode[Type()], &HSCDTD::OnStandby);
	} else {
		SetError(HSCDTD_STATUS_SELF_TEST);
		info_->selfTestStep = 3;
		FinishBoot(0);
	}
}

void HSCDTD::ActiveWaitCallback(void *arg)
{
	static_cast<HSCDTD *>(arg)->OnSelfTestStart(0);
}

void HSCDTD::OnStandby(s32 result)
{
	state_ = 40;
	if (result != 0)
		FinishBoot(result);
	else
		timer_.Start(HSCDTD_MODE_WAIT, StandbyWaitCallback, this);
}

void HSCDTD::StandbyWaitCallback(void *arg)
{
	static_cast<HSCDTD *>(arg)->OnStandbyWait(0);
}

void HSCDTD::OnStandbyWait(s32 result)
{
	state_ = 41;
	FinishBoot(0);
}

void HSCDTD::ResetAndMeasure(u8 *data, Done::Func func, void *arg)
{
	data_ = data;
	measured_.Set(func, arg);
	if (Type() == HSCDTD_TYPE_NONE)
		measured_(HSCDTD_ERROR_TYPE);
	WriteByte(HSCDTD_CTRL3, resetCommand[Type()], &HSCDTD::OnMeasureReset);
}

void HSCDTD::OnMeasureReset(s32 result)
{
	if (result != 0)
		measured_(result);
	else
		timer_.Start(HSCDTD_RESET_WAIT, MeasureResetWaitCallback, this);
}

void HSCDTD::MeasureResetWaitCallback(void *arg)
{
	static_cast<HSCDTD *>(arg)->OnMeasureResetWait(0);
}

void HSCDTD::OnMeasureResetWait(s32 result)
{
	if (result != 0)
		measured_(result);
	else
		WriteBytes(configRegs[Type()], configValues[Type()], configCount[Type()],
			   &HSCDTD::OnMeasureConfig);
}

void HSCDTD::OnMeasureConfig(s32 result)
{
	if (result != 0)
		measured_(result);
	else
		timer_.Start(HSCDTD_MODE_WAIT, MeasureConfigWaitCallback, this);
}

void HSCDTD::MeasureConfigWaitCallback(void *arg)
{
	static_cast<HSCDTD *>(arg)->OnMeasureConfigWait(0);
}

void HSCDTD::OnMeasureConfigWait(s32 result)
{
	WriteByte(HSCDTD_CTRL3, forceCommand[Type()], &HSCDTD::OnMeasureStart);
	drdy_->ClearPending();
	drdy_->Start(1, MeasureReadyCallback, this);
}

void HSCDTD::Measure(u8 *data, Done::Func func, void *arg)
{
	data_ = data;
	measured_.Set(func, arg);
	if (Type() == HSCDTD_TYPE_NONE)
		measured_(HSCDTD_ERROR_TYPE);
	WriteByte(HSCDTD_CTRL3, forceCommand[Type()], &HSCDTD::OnMeasureStart);
	drdy_->ClearPending();
	drdy_->Start(1, MeasureReadyCallback, this);
}

void HSCDTD::OnMeasureStart(s32 result)
{
	if (result != 0) {
		drdy_->Disable();
		measured_(result);
	}
}

void HSCDTD::MeasureReadyCallback(void *arg, s8 level)
{
	static_cast<HSCDTD *>(arg)->OnMeasureReady(level);
}

void HSCDTD::OnMeasureReady(s8 level)
{
	drdy_->Disable();
	ReadHalfwords(measurementRegs, data_ + 1, 3, &HSCDTD::OnReadMeasurement);
}

void HSCDTD::OnReadMeasurement(s32 result)
{
	if (result != 0)
		measured_(result);
	else if (IsType1())
		ReadByte(HSCDTD_STAT, &HSCDTD::OnReadMeasureStatus);
	else
		measured_(0);
}

void HSCDTD::OnReadMeasureStatus(s32 result)
{
	if (result != 0) {
		measured_(result);
		return;
	}
	*data_ = ByteData();
	if (*data_ != 0)
		ReadByte(HSCDTD_STATUS2, &HSCDTD::OnReadMeasureEnd);
	else
		measured_(0);
}

void HSCDTD::OnReadMeasureEnd(s32 result)
{
	if (result != 0)
		measured_(result);
	else
		measured_(0);
}

void HSCDTD::StepCallback(void *arg, s32 result)
{
	static_cast<HSCDTD *>(arg)->Next(result);
}

void HSCDTD::WriteByte(u8 reg, u8 value, Step step)
{
	step_ = step;
	i2c_->WriteByte(reg, value, StepCallback, this);
}

void HSCDTD::ReadByte(u8 reg, Step step)
{
	step_ = step;
	i2c_->ReadByte(reg, StepCallback, this);
}

void HSCDTD::SetTransfer(const u8 *regs, u8 *buffer, u32 count, Step step)
{
	regs_ = regs;
	buffer_ = buffer;
	count_ = count;
	step_ = step;
}

void HSCDTD::WriteBytes(const u8 *regs, const u8 *values, u32 count, Step step)
{
	SetTransfer(regs, (u8 *)values, count, step);
	i2c_->WriteByte(*regs, *values, WriteCallback, this);
}

void HSCDTD::WriteCallback(void *arg, s32 result)
{
	static_cast<HSCDTD *>(arg)->OnWrite(result);
}

void HSCDTD::OnWrite(s32 result)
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

void HSCDTD::ReadBytes(const u8 *regs, u8 *buffer, u32 count, Step step)
{
	SetTransfer(regs, buffer, count, step);
	i2c_->ReadByte(*regs, ReadCallback, this);
}

void HSCDTD::ReadCallback(void *arg, s32 result)
{
	static_cast<HSCDTD *>(arg)->OnRead(result);
}

void HSCDTD::OnRead(s32 result)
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

void HSCDTD::ReadHalfwords(const u8 *regs, u8 *buffer, u32 count, Step step)
{
	SetTransfer(regs, buffer, count, step);
	i2c_->ReadHalfword(*regs, ReadHalfwordCallback, this);
}

void HSCDTD::ReadHalfwordCallback(void *arg, s32 result)
{
	static_cast<HSCDTD *>(arg)->OnReadHalfword(result);
}

void HSCDTD::OnReadHalfword(s32 result)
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

void HSCDTD::SetError(u8 flags)
{
	info_->status |= flags;
}

void HSCDTD::AbortBoot()
{
	drdy_->Disable();
	drdy_->ClearPending();
	done_.Set(IgnoreDone, this);
}

void HSCDTD::AbortMeasure()
{
	drdy_->Disable();
	drdy_->ClearPending();
	measured_.Set(IgnoreDone, this);
}

/* the variant, from INFO */
u8 HSCDTD::Type()
{
	u16 info = id_[1] | id_[2] << 8;

	if (info == HSCDTD_INFO_TYPE_1)
		return HSCDTD_TYPE_1;
	if (info == HSCDTD_INFO_TYPE_2)
		return HSCDTD_TYPE_2;
	return HSCDTD_TYPE_NONE;
}

bool HSCDTD::IsType1()
{
	return info_->id[1] == HSCDTD_TYPE_1;
}

#endif
