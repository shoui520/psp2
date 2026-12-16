#include "stitcher.h"
#include "stitch_core_imports.h"

class SceStitchAdapter {
public:
	SceStitchAdapter()
		: m_initialized(false)
		, m_stitcher(false)
	{
	}

	virtual ~SceStitchAdapter() {}

	static SceStitchAdapter *GetInstance()
	{
		if (s_instance == NULL) {
			s_instance = new SceStitchAdapter();
			s_instance->m_initialized = true;
		}
		return s_instance;
	}

	static void DeleteInstance()
	{
		if (s_instance != NULL) {
			delete s_instance;
			s_instance = NULL;
		}
	}

	int StartStitching(bool isPortrait, int captureMode)
	{
		if (!m_initialized) {
			return -1;
		}
		int ret = -1;
		StitcherParam param;
		param = m_stitcher.GetParam();
		param.m_waveCorrectKind = isPortrait ? 1 : 0;
		m_stitcher.SetParam(param);

		int cropPriority;
		if (captureMode == 0) {
			cropPriority = 2;
		} else if (captureMode == 1) {
			cropPriority = 1;
		} else {
			cropPriority = 0;
		}

		bool isFull360 = false;
		if (captureMode == 3) {
			int guideCount = 0;
			SceStitcherCoreAdapter_8DBE8E7B(&ret, &guideCount);
			if (ret == 0) {
				int photoCount = 0;
				SceStitcherCoreAdapter_19FC4CE6(&ret, &photoCount);
				if (ret == 0) {
					isFull360 = (guideCount == photoCount);
				}
			}
		}

		m_stitcher.StartStitching(isFull360, cropPriority);
		return ret;
	}

	__attribute__((noinline)) int GetStitchStatus(StitcherStatusOut *outStatus)
	{
		int ret = -1;
		if (m_initialized) {
			ret = 0;
			outStatus->m_progress = m_stitcher.GetProgress();
			int state = m_stitcher.GetState();
			if (state == 7 || state == 8) {
				outStatus->m_isFinished = true;
				int photoCount = 0;
				SceStitcherCoreAdapter_19FC4CE6(&ret, &photoCount);
				int usedCount = m_stitcher.GetUsedImageCount();
				outStatus->m_droppedCount = photoCount - usedCount;
			} else if (state == 9) {
				outStatus->m_isFinished = true;
				outStatus->m_progress = -1;
			}
			if (state == 3) {
				outStatus->m_isCancelled = true;
			}
		}
		return ret;
	}

	bool m_initialized;
	Stitcher m_stitcher;

private:
	static SceStitchAdapter *s_instance;
};

SceStitchAdapter *SceStitchAdapter::s_instance = NULL;

extern "C" {

// stitch_prx 0x894EFD73
int SceStitchAdapter_9E96CA23(int *outRet)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	inst->m_initialized = true;
	*outRet = 0;
	return 0;
}

// stitch_prx 0x176A9ED5
int SceStitchAdapter_500D9D98(int *outRet)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	inst->m_initialized = false;
	SceStitchAdapter::DeleteInstance();
	*outRet = 0;
	return 0;
}

// stitch_prx 0x20AD5448
int SceStitchAdapter_17FE8653(int *outRet)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	if (inst->m_initialized) {
		inst->m_stitcher.CancelStitching();
	}
	*outRet = 0;
	return 0;
}

// stitch_prx 0x7FF51713
void SceStitchAdapter_1ED1764A(int *outRet)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	int ret = -1;
	if (inst->m_initialized) {
		if (inst->m_stitcher.GetState() == 3 || inst->m_stitcher.IsBusy(false)) {
			ret = 1;
		} else {
			int photoCount = 0;
			SceStitcherCoreAdapter_19FC4CE6(&ret, &photoCount);
			if (ret == 0) {
				inst->m_stitcher.RegisterPhoto(photoCount - 1);
			}
		}
	}
	*outRet = ret;
}

// stitch_prx 0x389BF935
void SceStitchAdapter_EBE7744F(int *outRet)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	int ret = -1;
	if (inst->m_initialized) {
		if (inst->m_stitcher.GetState() == 3 || inst->m_stitcher.IsBusy(false)) {
			ret = 1;
		} else {
			int photoCount = 0;
			SceStitcherCoreAdapter_19FC4CE6(&ret, &photoCount);
			if (ret == 0 && photoCount != 0) {
				inst->m_stitcher.DeletePhoto(photoCount - 1);
			}
		}
	}
	*outRet = ret;
}

// stitch_prx 0xE1F72BA5
int SceStitchAdapter_E74CFAC8(int *outRet, bool isPortrait, int captureMode)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	int ret = inst->StartStitching(isPortrait, captureMode);
	*outRet = ret;
	return ret;
}

// stitch_prx 0xC4AA4F16
int SceStitchAdapter_8552C241(int *outRet, StitcherStatusOut *outStatus)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	int ret = inst->GetStitchStatus(outStatus);
	*outRet = ret;
	return ret;
}

// stitch_prx 0x641AFA50
int SceStitchAdapter_98FB5940(int *outRet, StitcherResultDataOut *outData)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	if (inst->m_initialized) {
		inst->m_stitcher.GetResultImage(
			&outData->m_buffer, &outData->m_width, &outData->m_height);
		inst->m_stitcher.GetSphereRatio(
			&outData->m_ratioX, &outData->m_ratioY, &outData->m_startPosRatio);
		if (outData->m_ratioX >= 0.999f) {
			outData->m_ratioX = 1.0f;
		}
	}
	*outRet = 0;
	return 0;
}

// stitch_prx 0x14E40564
int SceStitchAdapter_E5387BD3(int *outRet, StitcherPreviewImageOut *outImg)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	if (inst->m_initialized) {
		inst->m_stitcher.GetPreviewImage(
			outImg->m_isPreview,
			&outImg->m_buffer,
			&outImg->m_width,
			&outImg->m_height);
	}
	*outRet = 0;
	return 0;
}

// stitch_prx 0xB2F51DBA
int SceStitchAdapter_767869AD(int *outRet)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	if (inst->m_initialized) {
		inst->m_stitcher.Clear();
	}
	*outRet = -1;
	return -1;
}

// stitch_prx 0x0F42D1F9
void SceStitchAdapter_814E7792(int *outRet, bool pause)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	int ret = -1;
	if (inst->m_initialized) {
		inst->m_stitcher.SetPaused(pause);
		ret = 0;
	}
	*outRet = ret;
}

// stitch_prx 0x9B429E59
void SceStitchAdapter_00DED868(int *outRet)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	int ret = -1;
	if (inst->m_initialized) {
		inst->m_stitcher.SetPaused(true);
		inst->m_stitcher.WaitPaused();
		ret = 0;
	}
	*outRet = ret;
}

// stitch_prx 0xEF6F4C85
int SceStitchAdapter_B5BC5021(
	int *outRet, float *outRatioX, float *outRatioY, float *outStartPosRatio)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	inst->m_stitcher.GetSphereRatio(outRatioX, outRatioY, outStartPosRatio);
	if (*outRatioX >= 0.999f) {
		*outRatioX = 1.0f;
	}
	*outRet = 0;
	return 0;
}

// stitch_prx 0x7E6CCA28
void SceStitchAdapter_D75D9673(int *outRet, StitcherAngleResult *outResult)
{
	SceStitchAdapter *inst = SceStitchAdapter::GetInstance();
	StitcherAngleResult res = inst->m_stitcher.GetAngleResult();
	*outRet = 0;
	outResult->m_x = res.m_x;
	outResult->m_y = res.m_y;
	outResult->m_z = res.m_z;
}

} // extern "C"
