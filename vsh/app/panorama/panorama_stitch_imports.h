/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): SceStitcherCoreAdapter and SceStitchAdapter imports.
 */
#ifndef PANORAMA_STITCH_IMPORTS_H
#define PANORAMA_STITCH_IMPORTS_H

#include <stdint.h>

struct StitchGuideTransformOut {
	float m_mvp[16];
	float m_euler[3];
	uint32_t m_flags;
};

struct StitchPhotoRenderInfo {
	void *m_imageBase;
	int m_width;
	int m_height;
	float m_mvp[16];
	float m_euler[3];
};

struct StitchStatusOut {
	bool m_isFinished;
	bool m_isCancelled;
	int m_progress;
	int m_droppedCount;
};

struct StitchResultDataOut {
	void *m_buffer;
	int m_width;
	int m_height;
	float m_ratioX;
	float m_ratioY;
	float m_startPosRatio;
};

struct StitchPreviewImageOut {
	bool m_isPreview;
	void *m_buffer;
	int m_width;
	int m_height;
};

#ifdef __cplusplus
class StitchEulerOffset {
public:
	StitchEulerOffset() : m_x(0.0f), m_y(0.0f), m_z(0.0f) {}
	StitchEulerOffset(float x, float y, float z) : m_x(x), m_y(y), m_z(z) {}
	virtual ~StitchEulerOffset() {}

	float m_x;
	float m_y;
	float m_z;
};

extern "C" {
#endif

/* SceStitcherCoreAdapter */
int SceStitcherCoreAdapter_004BF1EE(int *outRet, uint32_t *outWidth, uint32_t *outHeight,
				    void **outBase);
int SceStitcherCoreAdapter_19FC4CE6(int *outRet, int *outCount);
int SceStitcherCoreAdapter_3A34578A(int *outRet, uint8_t *outOrientation);
void SceStitcherCoreAdapter_450EB218(int *outRet, int index, StitchPhotoRenderInfo *outInfo);
void SceStitcherCoreAdapter_50849597(int *outRet, float *outX, float *outY, float *outZ);
void stitch_core_prx_42718086(int *outRet, bool isWideMode, int mode);
int SceStitcherCoreAdapter_7838B1AD(int *outRet, bool enable);
int SceStitcherCoreAdapter_7FAEBC6B(int *outRet, void **outBuf, int *outWidth, int *outHeight);
int SceStitcherCoreAdapter_88C5F67B(int *outRet, bool *outReady);
#ifdef __cplusplus
int SceStitcherCoreAdapter_8A15829F(int *outRet, const StitchEulerOffset *offset);
#endif
int SceStitcherCoreAdapter_8DBE8E7B(int *outRet, int *outCount);
int SceStitcherCoreAdapter_9C24AB83(int *outRet);
int SceStitcherCoreAdapter_C910E308(int *outRet, unsigned int index,
				    StitchGuideTransformOut *outTransform);
int SceStitcherCoreAdapter_D2398A5A(int *outRet);
int SceStitcherCoreAdapter_F4A7A167(int *outRet);

/* SceStitchAdapter */
void SceStitchAdapter_00DED868(int *outRet);
int SceStitchAdapter_17FE8653(int *outRet);
void SceStitchAdapter_1ED1764A(int *outRet);
int SceStitchAdapter_767869AD(int *outRet);
void SceStitchAdapter_814E7792(int *outRet, bool pause);
int SceStitchAdapter_8552C241(int *outRet, StitchStatusOut *outStatus);
int SceStitchAdapter_98FB5940(int *outRet, StitchResultDataOut *outData);
int SceStitchAdapter_B5BC5021(int *outRet, float *outRatioX, float *outRatioY,
			      float *outStartPosRatio);
int SceStitchAdapter_E5387BD3(int *outRet, StitchPreviewImageOut *outImg);
int SceStitchAdapter_E74CFAC8(int *outRet, bool isPortrait, int captureMode);
void SceStitchAdapter_EBE7744F(int *outRet);

#ifdef __cplusplus
}
#endif

#endif /* PANORAMA_STITCH_IMPORTS_H */
