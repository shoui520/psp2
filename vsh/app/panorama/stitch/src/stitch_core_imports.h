#ifndef STITCH_CORE_IMPORTS_H
#define STITCH_CORE_IMPORTS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*StitchCoreThreadEntry)(void *arg);
typedef int (*StitchCoreKernelThreadEntry)(unsigned int args, void *argp);

struct StitchCoreThreadArg {
	void *m_userArg;
};

struct StitchCorePhotoRenderInfo {
	void *m_data;
	int m_width;
	int m_height;
	int m_reserved[19];
};

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
class StitchCoreNeighborAttitude {
public:
	StitchCoreNeighborAttitude() : m_pan(0.0f), m_tilt(0.0f), m_roll(0.0f) {}
	virtual ~StitchCoreNeighborAttitude() {}

	float m_pan;
	float m_tilt;
	float m_roll;
};

class StitchCoreFeaturePoint {
public:
	StitchCoreFeaturePoint() : m_x(0.0f), m_y(0.0f) {}
	virtual ~StitchCoreFeaturePoint() {}

	float m_x;
	float m_y;
};

class StitchCoreAngle {
public:
	StitchCoreAngle() : m_x(0.0f), m_y(0.0f), m_z(0.0f) {}
	StitchCoreAngle(float x, float y, float z) : m_x(x), m_y(y), m_z(z) {}
	virtual ~StitchCoreAngle() {}

	float m_x;
	float m_y;
	float m_z;
};

class StitchCoreMatchPoint {
public:
	StitchCoreMatchPoint() : m_srcX(0.0f), m_srcY(0.0f), m_dstX(0.0f), m_dstY(0.0f) {}
	virtual ~StitchCoreMatchPoint() {}

	float m_srcX;
	float m_srcY;
	float m_dstX;
	float m_dstY;
};

class StitchCoreFgcpInputParam {
public:
	StitchCoreFgcpInputParam() : m_fov(0.0f), m_width(0), m_height(0), m_overlap(0.0f) {}
	virtual ~StitchCoreFgcpInputParam() {}

	float m_fov;
	int m_width;
	int m_height;
	StitchCoreAngle m_srcAngle;
	StitchCoreAngle m_dstAngle;
	float m_overlap;
};

class StitchCoreRansacConfig {
public:
	StitchCoreRansacConfig() : m_matchThreshold(0.0f), m_maxIter(0), m_inlierThreshold(0.0f), m_reserved(0) {}
	virtual ~StitchCoreRansacConfig() {}

	float m_matchThreshold;
	int m_maxIter;
	float m_inlierThreshold;
	int m_reserved;
};
#else
struct StitchCoreMatchPoint {
	void *m_vtable;
	float m_srcX;
	float m_srcY;
	float m_dstX;
	float m_dstY;
};

struct StitchCoreFgcpInputParam {
	float m_fov;
	int m_width;
	int m_height;
	void *m_srcVtable;
	float m_srcYaw;
	float m_srcPitch;
	float m_srcRoll;
	void *m_dstVtable;
	float m_dstYaw;
	float m_dstPitch;
	float m_dstRoll;
	float m_overlap;
};

struct StitchCoreRansacConfig {
	void *m_vtable;
	float m_matchThreshold;
	int m_maxIter;
	float m_inlierThreshold;
	int m_reserved;
};
#endif

#ifdef __cplusplus
extern "C" {
#endif

int SceStitcherCoreAdapter_476F753B(const char *msg);
int StitcherCoreAdapter_StitchingDataAccessLock(int *outRet, int flags);
int StitcherCoreAdapter_StitchingDataAccessUnlock(int *outRet);
void SceStitcherCoreAdapter_D164056C(int *outRet, int *target, int value, int *outPrev);
int StitcherCoreAdapter_StitchingSetEventFlag(int *outRet, unsigned int bits);
int StitcherCoreAdapter_StitchingWaitEventFlag(int *outRet, unsigned int bits, unsigned int *outBits);
int StitcherCoreAdapter_RequestThread(
	int *outRet, int *outSerialId, StitchCoreThreadEntry entry, void *arg, int priority);
int SceStitcherCoreAdapter_8ED706E2(int *outRet, int serialId, bool removeImmediately);
int StitcherCoreAdapter_ClearThreads(int *outRet);
int SceStitcherCoreAdapter_A4D4FDCD(
	int *outRet, int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry);
int StitcherCoreAdapter_JoinThread(
	int *outRet, int serialId, int *outExitStatus, bool *outCancelled, bool removeEntry);
int StitcherCoreAdapter_NotifyFinishedThread(int *outRet, int serialId, int exitStatus);
int StitcherCoreAdapter_PauseThreads(int *outRet, bool pause, bool waitIdle);
void SceStitcherCoreAdapter_6D03CAC7(
	int *outRet, const StitchCoreThreadArg *argIn, StitchCoreKernelThreadEntry entry);
void StitcherCoreAdapter_TryDeleteStitchingThread(int *outRet, int *stat, unsigned int *timeout);
void SceStitcherCoreAdapter_8AD25381(
	int *outRet, const StitchCoreThreadArg *argIn, StitchCoreKernelThreadEntry entry);
void SceStitcherCoreAdapter_8811F96F(int *outRet);
int StitcherCoreAdapter_DelayThread(int *outRet, unsigned int delay);
void SceStitcherCoreAdapter_9D240188(
	int *outRet, const StitchCoreThreadArg *argIn, StitchCoreKernelThreadEntry entry);
void SceStitcherCoreAdapter_2F537A22(int *outRet, int *stat, unsigned int *timeout);
int SceStitcherCoreAdapter_8DBE8E7B(int *outRet, int *outCount);
int SceStitcherCoreAdapter_593F5A6A(int *outRet);
int SceStitcherCoreAdapter_19FC4CE6(int *outRet, int *outCount);
void SceStitcherCoreAdapter_450EB218(int *outRet, int index, StitchCorePhotoRenderInfo *outInfo);
int SceStitcherCoreAdapter_44481BED(int *outRet, int index, float *yaw, float *pitch, float *roll);
int StitcherCoreAdapter_NM_AddImage(int *outRet, int id, const StitchCoreNeighborAttitude *att);
int StitcherCoreAdapter_NM_IsNeighbor(int *outRet, bool *outResult, int idA, int idB);
int StitcherCoreAdapter_NM_GetNeighborCount(int *outRet, int id, int *outCount);
int StitcherCoreAdapter_LFD_GenerateControlPoints(
	int *outRet,
	unsigned int imageIdx,
	void *imageData,
	uint32_t width,
	uint32_t height,
	uint32_t maxFeatures,
	uint32_t *outCount,
	StitchCoreFeaturePoint *outPoints);
int StitcherCoreAdapter_LFD_RemoveImages(
	int *outRet,
	unsigned int keepCount,
	const unsigned int *keepIndices,
	unsigned int removeCount,
	const unsigned int *removeIndices);
int StitcherCoreAdapter_LFD_GenerateMatchingPoints(
	int *outRet,
	const StitchCoreRansacConfig *config,
	int srcIdx,
	int dstIdx,
	uint32_t maxMatches,
	uint32_t *outCount,
	StitchCoreMatchPoint *outMatches,
	float *outHomography);
int SceStitcherCoreAdapter_656EA906(int *outRet);
void StitcherCoreAdapter_FGCP_GenerateControlPoints(
	int *outRet,
	const StitchCoreFgcpInputParam *param,
	int mode,
	int *outCount,
	StitchCoreMatchPoint *outMatches,
	float *outHomography);
void StitcherCoreAdapter_CS_Create(int *outRet, void **outShader);
void StitcherCoreAdapter_CS_Release(int *outRet, void *shader);
int StitcherCoreAdapter_CS_Lock(int *outRet, bool lock);
int StitcherCoreAdapter_CS_ExecuteBackwardShader(
	int *outRet,
	void *shader,
	const float *krInv,
	const void *outSize,
	const void *topLeft,
	const void *imageSize,
	float scale);
void StitcherCoreAdapter_CS_GetBackwordShaderOutputBuffer(
	int *outRet, void *shader, void **outBuf);
int SceStitcherCoreAdapter_2D87FCD6(
	int *outRet, const void *srcData, uint32_t width, uint32_t height, void **outPtr);
int SceStitcherCoreAdapter_8CFAF204(
	int *outRet, const void *srcData, uint32_t width, uint32_t height, void **outPtr);
void SceStitcherCoreAdapter_A8F0FCA4(int *outRet, size_t size, void **outPtr);

#ifdef __cplusplus
}
#endif

#endif // STITCH_CORE_IMPORTS_H
