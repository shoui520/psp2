#include "../../../../../naac_internal.h"

int32_t __f98CreateSwitchControlChannel(NaacSwitchControl *ctrl)
{
	if (ctrl == NULL)
		return NAAC_ERR_INVALID_PARAM;
	sceClibMemset(ctrl, 0, sizeof(NaacSwitchControl));
	ctrl->currentWindow = NAAC_LONG_WINDOW;
	ctrl->nextWindow = NAAC_LONG_WINDOW;
	ctrl->windowShape = NAAC_SHAPE_KBD;
	ctrl->prevEnergy = 1.0f;
	ctrl->attackRatio = 1.0f;
	return NAAC_OK;
}

/* Full ISO/IEC 13818-7 transient/attack block-switching state machine */
int32_t naacAdvanceSwitchControl(NaacSwitchControl *ctrl, const float *pcm, int32_t length)
{
	if (ctrl == NULL || pcm == NULL || length < 16)
		return NAAC_LONG_WINDOW;

	/* Partition incoming frame into 8 sub-blocks and compute high-pass transient energy */
	int32_t subLen = length / 8;
	float subEnergy[8];
	float frameTotal = 0.0f;
	float prevSample = pcm[0];
	float prevPrevSample = pcm[0];

	for (int32_t blk = 0; blk < 8; blk++) {
		float hpEnergy = 0.0f;
		int32_t base = blk * subLen;
		for (int32_t i = 0; i < subLen; i++) {
			float cur = pcm[base + i];
			/* Second-order high-pass differentiator highlighting sharp attacks */
			float hp = cur - 1.5f * prevSample + 0.5625f * prevPrevSample;
			prevPrevSample = prevSample;
			prevSample = cur;
			hpEnergy += hp * hp;
		}
		subEnergy[blk] = hpEnergy / (float)subLen;
		frameTotal += subEnergy[blk];
	}

	float avgEnergy = frameTotal * 0.125f;
	float maxAttack = 0.0f;
	float runningFloor = ctrl->prevEnergy;
	if (runningFloor < 1e-4f)
		runningFloor = 1e-4f;

	for (int32_t blk = 0; blk < 8; blk++) {
		float ratio = subEnergy[blk] / runningFloor;
		if (ratio > maxAttack)
			maxAttack = ratio;
		runningFloor = 0.75f * runningFloor + 0.25f * subEnergy[blk];
		if (runningFloor < 1e-4f)
			runningFloor = 1e-4f;
	}

	ctrl->prevEnergy = 0.6f * ctrl->prevEnergy + 0.4f * avgEnergy;
	ctrl->attackRatio = maxAttack;

	int32_t attackDetected = (maxAttack > 18.0f && avgEnergy > 0.001f) ? 1 : 0;

	/* Transition ISO/IEC 13818-7 window sequence: LONG -> START -> SHORT -> STOP -> LONG */
	int32_t prevState = ctrl->currentWindow;
	int32_t nextState = ctrl->nextWindow;

	if (prevState == NAAC_LONG_WINDOW) {
		ctrl->currentWindow = nextState;
		ctrl->nextWindow = (attackDetected != 0) ? NAAC_START_WINDOW : NAAC_LONG_WINDOW;
	} else if (prevState == NAAC_START_WINDOW) {
		ctrl->currentWindow = NAAC_SHORT_WINDOW;
		ctrl->nextWindow = (attackDetected != 0) ? NAAC_SHORT_WINDOW : NAAC_STOP_WINDOW;
	} else if (prevState == NAAC_SHORT_WINDOW) {
		ctrl->currentWindow = nextState;
		ctrl->nextWindow = (attackDetected != 0) ? NAAC_SHORT_WINDOW : NAAC_STOP_WINDOW;
	} else {
		ctrl->currentWindow = (attackDetected != 0) ? NAAC_START_WINDOW : NAAC_LONG_WINDOW;
		ctrl->nextWindow = NAAC_LONG_WINDOW;
	}

	/* Use KBD window on steady long frames and Sine window on short/transition frames */
	ctrl->windowShape = (ctrl->currentWindow == NAAC_LONG_WINDOW) ? NAAC_SHAPE_KBD : NAAC_SHAPE_SINE;
	return ctrl->currentWindow;
}
