#include "naac_front.h"

#define CB_MIN(a, b)	((a) < (b) ? (a) : (b))
#define CB_MAX_BARC	24.0f
#define CB_MIN_SPREAD	0.00001f
#define CB_MIN_ENERGY	1.0e-20f
#define CB_MAX(a, b)	((a) > (b) ? (a) : (b))

static inline float lineToBarc(SceInt32 line, float halfRate, float lines)
{
	float frequency = halfRate * (float)line / lines;
	float high = atanf(frequency * 0.00013333333f);
	float low = atanf(frequency * 0.00076f);

	return high * (high * 3.5f) + low * 13.3f;
}

static int CalculateBarcCbWidthVal(CbParam *cb, const PsyParam *param)
{
	float halfRate = param->sampleRate * 0.5f;
	float lines = (float)param->lines;
	float prevBarc, barc;
	SceInt32 start = 0, line = 0, numCb = 0, sum;
	int k;

	prevBarc = lineToBarc(0, halfRate, lines);
	cb->mergeSfb = 0;
	do {
		line++;
		barc = lineToBarc(line, halfRate, lines);
		if (barc - prevBarc > 0.33333334f) {
			cb->width[numCb] = line - start;
			cb->offset[numCb] = start;
			if (line - start == 1)
				cb->barc[numCb] = CB_MIN(prevBarc, CB_MAX_BARC);
			else
				cb->barc[numCb] = CB_MIN((barc + prevBarc) * 0.5f, CB_MAX_BARC);
			numCb++;
			start = line;
			prevBarc = barc;
		}
	} while (line < param->lastLine && numCb < CB_MAX_BANDS);
	if (numCb < CB_MAX_BANDS && param->lastLine - start > 0) {
		while (line < param->lines) {
			barc = lineToBarc(line, halfRate, lines);
			if (barc - prevBarc > 0.33333334f)
				break;
			line++;
		}
		cb->width[numCb] = line - start;
		cb->offset[numCb] = start;
		if (line - start == 1)
			cb->barc[numCb] = CB_MIN(prevBarc, CB_MAX_BARC);
		else
			cb->barc[numCb] = CB_MIN((barc + prevBarc) * 0.5f, CB_MAX_BARC);
		numCb++;
	}
	cb->numCb = numCb;
	if (numCb > CB_MAX_BANDS)
		return __f98ReportError("../../aacEnc/core/psych/enc/common/cb_param.c", 165, "CalculateBarcCbWidthVal",
					"MAX_CB too small");

	cb->lowCb = 0;
	cb->lowCbLine = 0;
	cb->offset[numCb] = param->lines;
	for (k = 0, sum = 0; k < cb->numCb; k++) {
		if (sum + cb->width[k] >= param->lowLine)
			break;
		sum += cb->width[k];
	}
	cb->lowCb = k;
	cb->lowCbLine = sum;
	cb->highCbLine = 0;
	for (k = 0, sum = 0; k < cb->numCb; k++) {
		if (sum + cb->width[k] >= param->highLine)
			break;
		sum += cb->width[k];
	}
	cb->highCbLine = sum;
	return 0;
}

static int CalculateFixedBarcCbWidthVal(CbParam *cb, const PsyParam *param)
{
	const SfbParam *sfb = param->sfbParam;
	float halfRate = param->sampleRate * 0.5f;
	float lines = (float)param->lines;
	float prevBarc = 0.0f;
	SceInt32 start = 0, line = 0, numCb = 0, sfbIndex = 0, sum;
	int k;

	cb->mergeSfb = sfb->count;
	while (sfbIndex < sfb->count) {
		SceInt32 end = sfb->offset[sfbIndex + 1];
		float barcEnd = lineToBarc(end, halfRate, lines);
		float barcStart = lineToBarc(start, halfRate, lines);
		SceInt32 bands = 1;
		SceInt32 bandWidth;

		sfbIndex++;
		if (barcEnd - barcStart >= 0.333f) {
			bandWidth = end - start;
			while (barcEnd - barcStart > (float)bands * 0.333f) {
				do
					bands++;
				while ((end - start) % bands != 0);
				bandWidth = (end - start) / bands;
				if (bandWidth == 1)
					break;
			}
		} else {
			while (end < param->lines) {
				if (lineToBarc(end + sfb->width[sfbIndex], halfRate, lines) - barcStart >= 0.333f)
					break;
				if (cb->mergeSfb == sfb->count)
					cb->mergeSfb = sfbIndex - 1;
				end = sfb->offset[sfbIndex + 1];
				sfbIndex++;
			}
			bandWidth = end - start;
		}
		start = end;
		if (bandWidth == 1) {
			for (k = 0; k < bands; k++) {
				cb->width[numCb] = 1;
				cb->offset[numCb] = line;
				cb->barc[numCb] = CB_MIN(prevBarc, CB_MAX_BARC);
				line++;
				numCb++;
				prevBarc = lineToBarc(line, halfRate, lines);
			}
		} else {
			for (k = 0; k < bands; k++) {
				SceInt32 bandStart = line;
				float barc;

				line += bandWidth;
				barc = lineToBarc(line, halfRate, lines);
				cb->width[numCb] = bandWidth;
				cb->offset[numCb] = bandStart;
				cb->barc[numCb] = CB_MIN((barc + prevBarc) * 0.5f, CB_MAX_BARC);
				prevBarc = barc;
				numCb++;
			}
		}
	}
	cb->numCb = numCb;
	cb->offset[numCb] = param->lines;
	if (numCb > CB_MAX_BANDS)
		return __f98ReportError("../../aacEnc/core/psych/enc/common/cb_param.c", 376,
					"CalculateFixedBarcCbWidthVal", "MAX_CB too small");

	cb->lowCb = 0;
	cb->line1500Hz = 0;
	cb->lowCbLine = 0;
	for (k = 0, sum = 0; k < cb->numCb; k++) {
		if (sum + cb->width[k] >= param->lowLine)
			break;
		sum += cb->width[k];
		if (cb->line1500Hz + cb->width[k] < param->line1500Hz)
			cb->line1500Hz += cb->width[k];
	}
	cb->lowCb = k;
	cb->lowCbLine = sum;
	if (cb->line1500Hz + cb->width[k] < param->lowLine)
		cb->line1500Hz += cb->width[k];
	cb->highCbLine = 0;
	for (k = 0, sum = 0; k < cb->numCb; k++) {
		if (sum + cb->width[k] >= param->highLine)
			break;
		sum += cb->width[k];
	}
	cb->highCbLine = sum;
	return 0;
}

float SpreadingFunction(SceInt32 from, SceInt32 to, const float *barc, SceInt32 noLowSpread, SceInt32 model,
			float lowSlope, float highSlope)
{
	float distance = barc[to] - barc[from];
	float extra = 0.0f;
	float shifted, level;

	if (distance >= 0.0f) {
		distance *= highSlope;
	} else {
		if (noLowSpread != 0)
			return 0.0f;
		distance *= lowSlope;
	}
	if (model == 0 && distance >= 0.5f && distance <= 2.5f) {
		float t = distance - 0.5f;

		extra = 8.0f * (t * t - (t + t));
	}
	shifted = distance + 0.474f;
	level = 15.811f + 7.5f * shifted - 17.5f * __builtin_sqrtf(1.0f + shifted * shifted);
	if (level <= -100.0f)
		return 0.0f;
	return powf(10.0f, (extra + level) * 0.1f);
}

static int CalculateSpreadingFunction(CbParam *cb, NaacWork *memory, SceInt32 isShort, const PsyTuning *tuning)
{
	float *values;
	int from, to;

	cb->spreadTotal = 0;
	for (to = 0; to < cb->numCb; to++) {
		CbSpreading *spreading = &cb->spreading[to];
		int first = 1;

		spreading->count = 0;
		for (from = 0; from < cb->numCb; from++) {
			float value = SpreadingFunction(from, to, cb->barc, tuning->noLowSpread, tuning->spreadModel,
							tuning->lowSlope, tuning->highSlope);

			if (first == 1) {
				if (value <= CB_MIN_SPREAD)
					continue;
				spreading->first = from;
			}
			first = 0;
			if (value < CB_MIN_SPREAD)
				break;
			spreading->count++;
		}
		cb->spreadTotal += spreading->count;
	}

	switch (isShort) {
	case 0:
		cb->spreadStorage = memory->longSpreading;
		break;
	case 1:
		cb->spreadStorage = memory->shortSpreading;
		break;
	default:
		cb->spreadStorage = NULL;
		break;
	}
	if (cb->spreadStorage == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/common/cb_param.c", 600,
					"CalculateSpreadingFunction", "out of memory");

	values = cb->spreadStorage;
	for (to = 0; to < cb->numCb; to++) {
		CbSpreading *spreading = &cb->spreading[to];
		int k;

		spreading->values = values;
		for (k = 0; k < spreading->count; k++) {
			from = spreading->first + k;
			if (to != 0 && from == 0)
				*values++ = 0.0f;
			else
				*values++ = SpreadingFunction(from, to, cb->barc, tuning->noLowSpread, tuning->spreadModel,
							      tuning->lowSlope, tuning->highSlope);
		}
	}
	return 0;
}

#define CB_SPREAD_OVERLAP	0.0f

SceInt32 __f98CreateCbParam(CbParam *cb, NaacWork *memory, SceInt32 isShort, PsyParam *param,
			    SceInt32 fixedWidths, SceInt32 noBarkWeight)
{
	PsyTuning *tuning = &param->tuning;
	SceInt32 err, numCb;
	int k, from, to;

	if (fixedWidths != 0)
		err = CalculateFixedBarcCbWidthVal(cb, param);
	else
		err = CalculateBarcCbWidthVal(cb, param);
	if (err != 0)
		return err;

	for (k = 1; k < cb->numCb; k++)
		if (cb->barc[k] - cb->barc[k - 1] <= 0.333f)
			break;
	cb->numSpacedCb = k;
	tuning->maxSfb = CB_MIN(tuning->maxSfb, cb->numCb);
	numCb = cb->numCb;
	for (k = 0; k < numCb; k++) {
		cb->barkWeight[k] = tuning->barkWeight[(int)cb->barc[k]];
		cb->preEchoRatio[k] = tuning->preEchoRatio[(int)cb->barc[k]];
		cb->thresholdQuiet[k] = powf(10.0f, (tuning->quietLevel[(int)cb->barc[k]] - tuning->quietOffset) * 0.1f) *
					16888.0f * (float)cb->width[k];
	}
	if (noBarkWeight != 0)
		naacSetFloat(cb->barkWeight, cb->numCb, 0.0f);

	err = CalculateSpreadingFunction(cb, memory, isShort, tuning);
	if (err != 0)
		return err;

	cb->maxCb = tuning->maxSfb >= 0 ? tuning->maxSfb : cb->numCb;
	for (k = 0; k < cb->numCb; k++)
		cb->minSnr[k] = tuning->minSnr[(int)cb->barc[k]] / 100.0f;
	for (to = 0; to < cb->numCb; to++) {
		float sum = 0.0f;

		for (from = 0; from < cb->numCb; from++)
			sum += SpreadingFunction(from, to, cb->barc, tuning->noLowSpread, tuning->spreadModel,
						 tuning->lowSlope, tuning->highSlope);
		cb->spreadNorm[to] = 1.0f / (sum * (1.0f + CB_SPREAD_OVERLAP * (float)cb->numCb));
	}
	for (k = 0; k < cb->numCb; k++)
		cb->limit[k] = tuning->limitOffset + cb->barc[k] * tuning->limitSlope;
	if (tuning->limitSlope > 0.0f) {
		for (k = 0; k < cb->numCb; k++)
			if (cb->limit[k] < tuning->limit)
				cb->limit[k] = tuning->limit;
	} else {
		for (k = 0; k < cb->numCb; k++)
			if (cb->limit[k] > tuning->limit)
				cb->limit[k] = tuning->limit;
	}
	if (tuning->fixedLimitStart >= 0)
		for (k = tuning->fixedLimitStart; k < tuning->fixedLimitEnd; k++)
			cb->limit[k] = tuning->fixedLimit;
	return err;
}

void __f98MapShortToLongCb(SceInt32 numCb, const SceInt32 *shortOffset, const SceInt32 *longOffset, SceInt32 *map)
{
	SceInt32 longCb = 0;
	int cb;

	for (cb = 0; cb < numCb; cb++) {
		while (8 * shortOffset[cb] > longOffset[longCb])
			longCb++;
		map[cb] = longCb;
	}
}

void __f98PreEchoControl(const float *threshold, const float *lastThreshold, const float *olderThreshold,
			 const float *ratio, SceInt32 numCb, float *result, float minRatio, float olderRatio)
{
	int k;

	for (k = 0; k < numCb; k++) {
		float value = threshold[k];
		float last = ratio[k] * lastThreshold[k];
		float older = olderThreshold[k] * olderRatio;
		float floor = threshold[k] * minRatio;

		if (value > last)
			value = last;
		if (value > older)
			value = older;
		if (floor > value)
			value = floor;
		result[k] = value;
	}
}

void __f98CalcThreshold(const CbParam *cb, const float *tonality, const float *energy, float *threshold,
			float noiseSnr)
{
	int k;

	for (k = 0; k < cb->maxCb; k++) {
		float snr = noiseSnr + tonality[k] * (cb->limit[k] - noiseSnr);
		float factor, value;

		if (cb->barkWeight[k] > snr)
			snr = cb->barkWeight[k];
		factor = expf(snr * -0.23025851f);
		value = energy[k] * cb->spreadNorm[k] * factor;
		threshold[k] = cb->thresholdQuiet[k] > value ? cb->thresholdQuiet[k] : value;
	}
	for (; k < cb->numCb; k++) {
		float value = energy[k] * cb->spreadNorm[k] * cb->minSnr[k];

		threshold[k] = cb->thresholdQuiet[k] > value ? cb->thresholdQuiet[k] : value;
	}
}

void __f98SpreadEnergy(const float *energy, const float *tonalEnergy, SceInt32 numCb, const CbSpreading *spreading,
		       float *spreadEnergy, float *spreadTonalEnergy)
{
	int to, k;

	if (tonalEnergy != NULL) {
		for (to = 0; to < numCb; to++) {
			const CbSpreading *band = &spreading[to];
			float sum = CB_MIN_ENERGY;
			float tonalSum = 0.0f;

			for (k = 0; k < band->count; k++) {
				sum += band->values[k] * energy[band->first + k];
				tonalSum += band->values[k] * tonalEnergy[band->first + k];
			}
			spreadEnergy[to] = sum;
			spreadTonalEnergy[to] = tonalSum;
		}
	} else {
		for (to = 0; to < numCb; to++) {
			const CbSpreading *band = &spreading[to];
			float sum = CB_MIN_ENERGY;

			for (k = 0; k < band->count; k++)
				sum += energy[band->first + k] * band->values[k];
			spreadEnergy[to] = sum;
		}
	}
}

void __f98CalcTonality(const float *energy, const float *tonalEnergy, SceInt32 numCb, float *tonality)
{
	int k;

	for (k = 0; k < numCb; k++) {
		tonality[k] = tonalEnergy[k] / energy[k];
		if (tonality[k] > 0.5f)
			tonality[k] = 0.5f;
		else if (tonality[k] < 0.05f)
			tonality[k] = 0.05f;
		tonality[k] = naacLogf(NAAC_LOG_E, tonality[k] + tonality[k]) * -0.4342945f;
	}
}

void __f98CalcBandEnergy(const float *spectrum, const float *lineWeight, SceInt32 numCb, SceInt32 lowCb,
			 const SceInt32 *width, float *energy, float *tonalEnergy, float tonalFactor)
{
	int band, k, line = 0;

	for (band = 0; band < lowCb; band++) {
		float sum = spectrum[2 * line] * spectrum[2 * line];
		float weighted = sum * lineWeight[line];

		for (k = 1; k < width[band]; k++) {
			float power = spectrum[2 * (line + k)] * spectrum[2 * (line + k)];

			sum += power;
			weighted += power * lineWeight[line + k];
		}
		line += width[band];
		energy[band] = sum + sum;
		tonalEnergy[band] = weighted + weighted;
	}
	for (; band < numCb; band++) {
		float sum = spectrum[2 * line] * spectrum[2 * line];

		for (k = 1; k < width[band]; k++)
			sum += spectrum[2 * (line + k)] * spectrum[2 * (line + k)];
		line += width[band];
		energy[band] = sum + sum;
		tonalEnergy[band] = (sum + sum) * tonalFactor;
	}
}

#define LW_LONG_WINDOW		15
#define LW_SHORT_WINDOW		5
#define LW_MIN_MAGNITUDE	1.17549435e-38f
#define LW_DEFAULT_WEIGHT	0.4f

static inline float lineMagnitude(const float *spectrum, SceInt32 line)
{
	float power = spectrum[2 * line] * spectrum[2 * line];

	return __builtin_sqrtf(power + power);
}

void __f98CalcLineWeight(SceInt32 blockType, const float *spectrum, SceInt32 line1500Hz, SceInt32 lowCbLine,
			 SceInt32 highCbLine, SceInt32 weightMode, float *lineWeight, float tonalFactor)
{
	float magnitude[LW_LONG_WINDOW];
	SceInt32 window = blockType == BLOCK_SHORT ? LW_SHORT_WINDOW : LW_LONG_WINDOW;
	SceInt32 center = window >> 1;
	SceInt32 count = lowCbLine - window;
	SceInt32 line, i;

	for (i = 0; i < window - 1; i++)
		magnitude[i] = lineMagnitude(spectrum, i);

	if (count > 0) {
		SceInt32 end;
		float first, sum;

		for (line = 0; line < count; line++) {
			float centerMagnitude, predicted, ratio, weight;

			magnitude[window - 1] = lineMagnitude(spectrum, line + window - 1);
			centerMagnitude = magnitude[center];
			predicted = centerMagnitude + (magnitude[window - 1] + magnitude[0]) * -0.5f;
			if (centerMagnitude <= LW_MIN_MAGNITUDE)
				centerMagnitude = LW_MIN_MAGNITUDE;
			for (i = 0; i < window - 1; i++)
				magnitude[i] = magnitude[i + 1];
			ratio = predicted / centerMagnitude;
			weight = 1.0f;
			if (ratio >= 0.0f && (ratio - 1.0f) * (ratio - 1.0f) <= 1.0f)
				weight = (ratio - 1.0f) * (ratio - 1.0f);
			lineWeight[center + line] = weight;
		}
		first = lineWeight[center];
		for (i = 0; i < center; i++)
			lineWeight[i] = first;
		end = count + center;
		sum = 0.0f;
		for (i = end - 3; i < end; i++)
			sum += lineWeight[i];
		sum *= 1.0f / 3.0f;
		for (i = end; i < lowCbLine; i++)
			lineWeight[i] = sum;
	} else {
		for (i = 0; i < lowCbLine; i++)
			lineWeight[i] = LW_DEFAULT_WEIGHT;
	}
}

void __f98CalcSfbDistortion(SceInt32 sfbCount, const float *sfbEnergy, const float *sfbThreshold, float *sfbDistortion)
{
	int sfb;

	for (sfb = 0; sfb < sfbCount; sfb++)
		sfbDistortion[sfb] = sfbThreshold[sfb] + sfbThreshold[sfb];
	for (sfb = 0; sfb < sfbCount; sfb++)
		if (sfbEnergy[sfb] == 0.0f)
			sfbDistortion[sfb] = 1.0f;
}

SceInt32 __f98RealFft(float *data, SceInt32 length)
{
	float theta, cosStep, sinStep, wr, wi;
	float first, second;
	int i, j;

	__f98ComplexFft(data, length / 2, -1);
	first = data[0];
	second = data[1];
	data[1] = 0.0f;
	data[0] = first + second;
	theta = (float)(2.0 * NAAC_PI / (double)length);
	cosStep = naacTrigf(NAAC_TRIG_COS, theta);
	sinStep = naacTrigf(NAAC_TRIG_SIN, theta);
	wr = 1.0f;
	wi = 0.0f;
	for (i = 2, j = length - 2; i != j; i += 2, j -= 2) {
		float evenRe, evenIm, oddRe, oddIm, diffIm, next;

		next = sinStep * wr + cosStep * wi;
		wr = cosStep * wr - sinStep * wi;
		wi = next;
		evenRe = (data[j] + data[i]) * 0.5f;
		evenIm = (data[j + 1] + data[i + 1]) * 0.5f;
		diffIm = evenIm - data[j + 1];
		oddRe = wr * evenIm + wi * (data[j] - evenRe);
		oddIm = -(wi * evenIm) + wr * (data[j] - evenRe);
		data[i] = oddRe + evenRe;
		data[j] = evenRe - oddRe;
		data[i + 1] = oddIm + diffIm;
		data[j + 1] = oddIm - diffIm;
	}
	return 1;
}

#define MDCT_SQRT_HALF	0.70710677f

static inline SceInt32 fastMdct(const float *input, float *output, SceInt32 length, const SceInt32 *bitReverse,
				const float *twiddle, const float *preTwiddle, const float *postTwiddle)
{
	SceInt32 quarter = length / 4;
	SceInt32 half = length / 2;
	SceInt32 i, j, step;

	for (i = 0; i < quarter; i++) {
		SceInt32 k = bitReverse[i];
		float sum = (input[3 * quarter + k] + input[3 * quarter - 1 - k]) * twiddle[k];
		float diff = (input[quarter + k] - input[quarter - 1 - k]) * twiddle[quarter + k];
		float odd = (sum - diff) * postTwiddle[i];

		output[4 * i + 2] = odd;
		output[4 * i] = (sum + diff) + odd;
	}
	for (step = 4; step < half; step *= 2) {
		const float *factor = preTwiddle + step / 4 - 1;
		float *block = output;

		for (; factor < preTwiddle + quarter; factor += step / 2) {
			float w = *factor;

			for (j = 0; j < step; j += 4) {
				float upper = block[j + step];
				float upperNext = block[j + step + 2];

				block[j + step] = w * (block[j] - upper);
				block[j + step + 2] = w * (block[j + 2] - upperNext);
				block[j] += upper;
				block[j + 2] += upperNext;
			}
			for (j = 0; j < step; j += 2)
				block[j] += block[2 * step - 2 - j];
			block += 2 * step;
		}
	}
	for (j = 0; j < half; j += 2) {
		float lower = output[j];
		float upper = output[j + half];

		output[j + half] = (lower - upper) * MDCT_SQRT_HALF;
		output[j] = upper + lower;
	}
	for (j = 0; j < half; j += 2)
		output[j] += output[length - 2 - j];
	return 1;
}

SceInt32 __f98Mdct(const float *input, float *output, SceInt32 length, const SceInt32 *bitReverse,
		   const float *twiddle, const float *preTwiddle, const float *postTwiddle)
{
	if (length == 2 * MDCT_LONG_LENGTH)
		return fastMdct(input, output, 2 * MDCT_LONG_LENGTH, bitReverse, twiddle, preTwiddle, postTwiddle);
	if (length == 2 * MDCT_SHORT_LENGTH)
		return fastMdct(input, output, 2 * MDCT_SHORT_LENGTH, bitReverse, twiddle, preTwiddle, postTwiddle);
	return 0;
}

