/*
 * I2c: an I2C port, its interrupts (the event's and the error's, each a virtual
 * method) and the DMA channels that send and receive its data.
 */
#ifndef I2C_H
#define I2C_H

extern "C" {
#include "stm32f10x_lib.h"
}
#include "Dma.h"
#if MOTION_IMAGE == 2
#include <intrinsics.h>
#endif

/* the errors SR1 reports, in the order they are looked for */
enum {
	I2C_ERROR_BUS		= 401,	/* BERR */
	I2C_ERROR_ARBITRATION	= 402,	/* ARLO */
	I2C_ERROR_ACK		= 403,	/* AF */
	I2C_ERROR_OVERRUN	= 404,	/* OVR */
	I2C_ERROR_PEC		= 405,	/* PECERR */
	I2C_ERROR_TIMEOUT	= 406,	/* TIMEOUT */
	I2C_ERROR_SMBALERT	= 407,	/* SMBALERT */
};

/* a port's registers and interrupts (vector numbers) */
struct I2cPortInfo {
	I2C_TypeDef *regs;
	s8 eventIrq;
	s8 errorIrq;
};

extern const I2cPortInfo i2cPorts[2];

#if MOTION_IMAGE == 2
/* a port's pins, driven as GPIO to free the bus: the clock's, the data's */
struct I2cPinInfo {
	GPIO_TypeDef *sclPort;
	u16 sclPin;
	GPIO_TypeDef *sdaPort;
	u16 sdaPin;
};

extern const I2cPinInfo i2cPins[2];
#endif

/* each port's DMA channels: transmit, receive */
extern const s8 i2cDmaChannels[2][2];

class I2cPort {
public:
	I2cPort(s8 port)
	{
		port_ = port;
		regs_ = i2cPorts[port].regs;
	}

	virtual void IsrEvent() {}
	virtual void IsrError() {}

protected:
	s8 port_;
	I2C_TypeDef *regs_;
};

class I2c : public I2cPort {
public:
	I2c(s8 port)
		: I2cPort(port), tx_(i2cDmaChannels[port][0]), rx_(i2cDmaChannels[port][1])
	{
	}

	void Init(const I2C_InitTypeDef *init, u8 eventPreemption, u8 eventSub,
		  u8 errorPreemption, u8 errorSub, u32 txPriority, u32 rxPriority);
#if MOTION_IMAGE != 0
	void Reinit(const I2C_InitTypeDef *init);
	void DeInit();
#endif
	s32 GetError();

	/* the event and error interrupts */
	void EnableEventIt()
	{
		I2C_ITConfig(regs_, I2C_IT_EVT | I2C_IT_ERR, ENABLE);
	}

	/* and the buffer's */
	void EnableBufferIt()
	{
		I2C_ITConfig(regs_, I2C_IT_BUF | I2C_IT_EVT | I2C_IT_ERR, ENABLE);
	}

	void DisableBufferIt()
	{
		I2C_ITConfig(regs_, I2C_IT_BUF, DISABLE);
	}

	void DisableIt()
	{
		I2C_ITConfig(regs_, I2C_IT_BUF | I2C_IT_EVT | I2C_IT_ERR, DISABLE);
	}

#if MOTION_IMAGE == 2
	void Disable();
#else
	void Disable()
	{
		I2C_Cmd(regs_, DISABLE);
	}
#endif

	void Reset()
	{
		I2C_Cmd(regs_, DISABLE);
		I2C_Cmd(regs_, ENABLE);
	}

	void ClearStatus()
	{
		regs_->SR1 = 0;
	}

	void DmaSend(void *buf, u16 size, Request::Done::Func func, void *arg)
	{
		I2C_DMACmd(regs_, ENABLE);
		tx_.Start(buf, size, func, arg);
	}

	void DmaReceive(void *buf, u16 size, Request::Done::Func func, void *arg)
	{
		I2C_DMACmd(regs_, ENABLE);
		rx_.Start(buf, size, func, arg);
	}

protected:
	DmaNormal tx_;
	DmaNormal rx_;

private:
	void InitPort(const I2C_InitTypeDef *init, u8 eventPreemption, u8 eventSub,
		      u8 errorPreemption, u8 errorSub);
#if MOTION_IMAGE != 0
	void ReinitPort(const I2C_InitTypeDef *init);
#endif
	void InitDma(u8 preemption, u8 sub, u32 txPriority, u32 rxPriority);
	static void IsrEventCallback(void *arg);
	static void IsrErrorCallback(void *arg);
#if MOTION_IMAGE == 2
	void ResetPort();
	void ReleasePins();
	void RestorePins();
	void RecoverBus();

	void SclLow()
	{
		GPIO_WriteBit(i2cPins[port_].sclPort, i2cPins[port_].sclPin, Bit_RESET);
	}

	void SclHigh()
	{
		GPIO_WriteBit(i2cPins[port_].sclPort, i2cPins[port_].sclPin, Bit_SET);
	}

	bool SdaHigh()
	{
		return GPIO_ReadInputDataBit(i2cPins[port_].sdaPort, i2cPins[port_].sdaPin) != 0;
	}

	/* half a clock cycle */
	void Delay()
	{
		for (u16 i = 0; i < 1; i++)
			__no_operation();
	}
#endif
};

#endif
