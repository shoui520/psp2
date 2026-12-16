#ifndef STITCH_CONFIG_H
#define STITCH_CONFIG_H

#include <stdint.h>

struct StitcherConfig {
	uint8_t m_enableDebug;
	uint8_t m_enableLog;
	uint8_t m_reservedAlignA[2];
	float m_captureInterval;
	float m_gyroThreshold;
	float m_accelThreshold;
	uint8_t m_enableAutoCapture;
	uint8_t m_reservedAlignB[3];
	int m_gridCols;
	int m_gridRows;
	int m_patchSize;
	int m_octaveCount;
	uint8_t m_enableFeatureFilter;
	uint8_t m_enableMotionFilter;
	uint8_t m_enableExposureComp;
	uint8_t m_reservedAlignC;
	float m_fovHorizontal;
	float m_fovVertical;
	float m_blendWeightsPrimary[8];
	float m_blendWeightsSecondary[8];
	int m_minFeatures;
	int m_maxNeighbors;
	float m_guideAngleThreshold;
	uint8_t m_enableSaveDebug;
	uint8_t m_enableGuideCheck;
	char m_dirPath[256];
	uint8_t m_enableGpuWarp;
	uint8_t m_enableGpuBlend;
	float m_colorGainR;
	float m_colorBiasG;
	float m_colorBiasB;
	float m_colorGainA;
	int m_outputWidth;
	int m_outputHeight;
	int m_outputTileHeight;
	uint8_t m_enableSeamFind;
	uint8_t m_reservedAlignD[3];
	int m_seamMode;
	int m_ransacMaxIter;
	int m_ransacSubIter;
	float m_ransacReprojThreshold;
	int m_ransacUseRefine;
	float m_scaleFactor;
	int m_pyramidLevels;

	StitcherConfig();
	~StitcherConfig() {}
	static StitcherConfig *GetInstance();
};

#endif /* STITCH_CONFIG_H */
