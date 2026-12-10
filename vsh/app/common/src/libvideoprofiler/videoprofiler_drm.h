/*
 * A protected video's DRM: opens the cipher of an encrypted track, decrypts its samples in
 * place and reports the licence. The MagicGate one (SceVideoDrmMgv) works through SceMgVideo
 * and the MPE_ROOT licence files; the Marlin one (SceVideoProfilerDrmMnv) through SceLibMarlin,
 * the MLN_ROOT licence files and the secure clock.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_DRM_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_DRM_H

#include <scetypes.h>
#include <rtc.h>

class VideoProfilerMp4FflHndl;

/* a licence's period, as GetLicenseInfo reports it */
struct VideoProfilerDrmLicenseInfo {
	int drmType;
	int status;			/* VIDEO_PROFILER_DRM_LICENSE_* */
	SceDateTime startTime;
	bool hasStartTime;
	SceDateTime endTime;
	bool hasEndTime;
	SceUInt32 remainingSeconds;
	bool hasRemainingSeconds;
	SceUInt32 playCount;
	bool hasPlayCount;
	bool hasSecondPeriod;		/* a second time window: MGV's second end time, Marlin's second not-before date */
};

#define VIDEO_PROFILER_DRM_TYPE_MNV			1
#define VIDEO_PROFILER_DRM_TYPE_MGV			2

#define VIDEO_PROFILER_DRM_LICENSE_VALID		0
#define VIDEO_PROFILER_DRM_LICENSE_BEFORE_PERIOD	2
#define VIDEO_PROFILER_DRM_LICENSE_EXPIRED		3
#define VIDEO_PROFILER_DRM_LICENSE_CLOCK_REQUIRED	4
#define VIDEO_PROFILER_DRM_LICENSE_ACTIVATED		8	/* bound to this console's account */
#define VIDEO_PROFILER_DRM_LICENSE_NOT_ACTIVATED	9
#define VIDEO_PROFILER_DRM_LICENSE_INVALID		10
#define VIDEO_PROFILER_DRM_LICENSE_DENIED		11
#define VIDEO_PROFILER_DRM_LICENSE_UNSUPPORTED		12

/* a licence's output controls, as GetLicenseFlags reports them */
struct VideoProfilerDrmLicenseFlags {
	int moveAllowed;
	int copyControl;		/* 0: copy free, 2: copy once, 1: otherwise */
	int analogProtection;
	int constrainedImage;
	int digitalOnly;
	bool digitalOutputAllowed;
	bool analogOutputAllowed;
};

/* the DRM modes Open takes */
#define VIDEO_PROFILER_DRM_MODE_INFO		0
#define VIDEO_PROFILER_DRM_MODE_PLAY		1
#define VIDEO_PROFILER_DRM_MODE_CLOSED		2

class VideoProfilerDrmInterface {
public:
	virtual ~VideoProfilerDrmInterface() {}
	virtual int GetMode() = 0;
	virtual int OpenCipher(int track, int *cipher) = 0;
	virtual int Decrypt(int cipher, SceSize size, SceSize *decrypted, void *buffer) = 0;
	virtual int CloseCipher(int cipher) = 0;
	virtual int GetLicenseInfo(VideoProfilerDrmLicenseInfo *info) = 0;
	virtual int GetLicenseFlags(VideoProfilerDrmLicenseFlags *flags) = 0;
	virtual int IsSecureTickRequired(int *required) = 0;
	virtual int GetSecureTick(SceRtcTick *tick) = 0;
	virtual int Open(int mode) = 0;
	virtual int Close() = 0;
};

class VideoProfilerDrm : public VideoProfilerDrmInterface {
public:
	virtual int GetMode() { return m_mode; }
	virtual int GetProtectionData(SceUInt32 trackId, void **data, SceSize *size);

protected:
	VideoProfilerMp4FflHndl *m_handle;
	int m_mode;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_DRM_H */
