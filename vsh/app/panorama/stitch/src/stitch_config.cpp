#include "stitch_config.h"
#include <string.h>

static const char kDefaultDirPath[256] = "";

StitcherConfig::StitcherConfig()
{
	m_enableSaveDebug = 0;
	m_enableExposureComp = 0;
	m_enableMotionFilter = 0;
	m_enableFeatureFilter = 0;
	m_enableAutoCapture = 0;
	m_enableLog = 0;
	m_enableDebug = 0;
	m_captureInterval = 0.5f;
	m_gyroThreshold = 0.1f;
	m_accelThreshold = 0.1f;
	m_gridCols = 9;
	m_gridRows = 5;
	m_patchSize = 13;
	m_octaveCount = 3;
	m_fovHorizontal = 30.0f;
	m_fovVertical = 40.0f;
	m_minFeatures = 8;
	m_maxNeighbors = 10;
	m_guideAngleThreshold = 0.001f;
	m_enableGuideCheck = 1;

	memset(m_dirPath, 0, sizeof(m_dirPath));
	for (int i = 0; i < 256; ++i) {
		m_dirPath[i] = kDefaultDirPath[i];
	}

	m_enableGpuWarp = 1;
	m_enableGpuBlend = 0;
	m_outputHeight = 960;
	m_outputTileHeight = 225;
	m_enableSeamFind = 0;
	m_seamMode = 0;
	m_ransacMaxIter = 1000;
	m_ransacSubIter = 1000;
	m_ransacReprojThreshold = 10.0f;
	m_ransacUseRefine = 1;
	m_scaleFactor = 1.2f;
	m_pyramidLevels = 9;

	m_blendWeightsPrimary[0] = 1.0f;
	m_blendWeightsPrimary[1] = 1.0f;
	m_blendWeightsPrimary[2] = 0.0f;
	m_blendWeightsPrimary[3] = 1.0f;
	m_blendWeightsPrimary[4] = 1.0f;
	m_blendWeightsPrimary[5] = 1.0f;
	m_blendWeightsPrimary[6] = 1.0f;
	m_blendWeightsPrimary[7] = 1.0f;

	m_blendWeightsSecondary[0] = 0.6f;
	m_blendWeightsSecondary[1] = 0.6f;
	m_blendWeightsSecondary[2] = 0.6f;
	m_blendWeightsSecondary[3] = 0.0f;
	m_blendWeightsSecondary[4] = 0.6f;
	m_blendWeightsSecondary[5] = 0.6f;
	m_blendWeightsSecondary[6] = 1.0f;
	m_blendWeightsSecondary[7] = 1.0f;

	m_colorGainR = 1.0f;
	m_colorBiasG = 0.0f;
	m_colorBiasB = 0.0f;
	m_colorGainA = 1.0f;
	m_outputWidth = 1920;
}

StitcherConfig *StitcherConfig::GetInstance()
{
	static StitcherConfig s_instance;
	return &s_instance;
}
