/*
 * The A/D converter (app/adc.c): channels 11-15 (ANI11-ANI15), converted one after another
 * by INTAD into adcResults, which then sets event flag 2's bit 0x0004.
 */
#ifndef ERNIE_ADC_H
#define ERNIE_ADC_H

#include "ernie.h"
#include "board.h"

/* 0x00411000 starts from channel 8, 0x00315200 (no channel 8) from channel 9, DOL-1002 from
   channel 10; the slim (and 0x00801000) converts ANI2-ANI6, channel 2 first */
#define ADC_SLIM_CHANNELS	(BOARD_USS1001 || SOURCE_0102)
#if ADC_SLIM_CHANNELS
#define ADC_FIRST_CHANNEL	0x02
#elif HW_IRT001
#define ADC_FIRST_CHANNEL	0x09
#elif BOARD_IS(0x00411000)
#define ADC_FIRST_CHANNEL	0x08
#elif BOARD_DOL1002
#define ADC_FIRST_CHANNEL	0x0a	/* DOL-1002's: ANI10 too */
#else
#define ADC_FIRST_CHANNEL	0x0b
#endif
/* the slim's 0x0105 (USS-1002): ANI2-ANI9, each converted a request's number of times and
   averaged (struct AdcRequest) */
#define ADC_AVERAGE		(BOARD_USS1001 && SOURCE_0104)
#if ADC_AVERAGE
#define ADC_CHANNELS		8
#elif ADC_SLIM_CHANNELS
#define ADC_CHANNELS		5
#define ADC_START_END		0x07	/* adcStart's search stops there, adcInterrupt's at 0x10 */
#else
#define ADC_CHANNELS		(0x10 - ADC_FIRST_CHANNEL)
#define ADC_START_END		0x10
#endif
#define ADC_RESULT_MASK		0xffc0	/* ADCR: the result in its 10 high bits */

/* adcStart's mask: bit 0 for channel 8 up to bit 7 for channel 15 (the slim's: bit 0 for
   channel 2) */
#if ADC_SLIM_CHANNELS
#define ADC_CHANNEL_BIT(channel)	(1 << ((channel) - 2))
#else
#define ADC_CHANNEL_BIT(channel)	(1 << ((channel) - 8))
#endif

#if ADC_AVERAGE
/* what adcStart converts: the channels of mask (bit 0 for channel 2), each conversions[] times
   (0 as 1), after skip conversions thrown away */
struct AdcRequest {
	unsigned int	mask;
	unsigned char	conversions[ADC_CHANNELS];
	unsigned char	skip;
};

extern __near unsigned long adcResults[ADC_CHANNELS];	/* the sums, then the averages */
extern __near unsigned char adcCounts[ADC_CHANNELS];	/* the conversions added */
#else
extern __near unsigned int adcResults[ADC_CHANNELS];	/* channel 15 first (the slim's: 2) */
#endif

extern void adcOpen(void);
extern void adcClose(void);
#if (defined(ERNIE_UPDATER)) && ADC_AVERAGE
extern unsigned int adcRead(unsigned int channel, unsigned char count);
#elif defined(ERNIE_UPDATER)
extern unsigned int adcRead(unsigned int channel);
#endif
#if ADC_AVERAGE
extern unsigned char adcStart(const struct AdcRequest *request);
#else
extern unsigned char adcStart(unsigned char mask, int skip);
#endif
extern void adcOpenForBoard(void);
extern void adcCloseForBoard(void);

#endif
