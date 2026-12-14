/*
 * The Marlin DRM of a protected MP4 (SceVideoProfilerDrmMnv): a client of SceLibMarlin's
 * service holding the licence and the opened contents, and the DRM on top of it, which reads
 * the licence from MLN_ROOT/LICENSE/<content id>.MNL, checks its period against the secure
 * clock and decrypts the tracks' samples in place.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_DRM_MNV_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_DRM_MNV_H

#include <scetypes.h>
#include <rtc.h>
#include <thread/thread.h>
#include <vsh/app/common/src/libFflMp4/fflmp4.h>
#include <vsh/app/common/include/marlin/marlin.h>

#include "videoprofiler_drm.h"
#include "videoprofiler_path.h"

/* what the client's calls report besides SceLibMarlin's own results */
#define VIDEO_PROFILER_MARLIN_OK			0
#define VIDEO_PROFILER_MARLIN_ERROR_NO_MEMORY		2
#define VIDEO_PROFILER_MARLIN_ERROR_STATE		3	/* not in the state the call needs */
#define VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT		4
#define VIDEO_PROFILER_MARLIN_ERROR_INTERNAL		5
#define VIDEO_PROFILER_MARLIN_LICENSE_INVALID		23
#define VIDEO_PROFILER_MARLIN_LICENSE_NOT_GRANTED	24
#define VIDEO_PROFILER_MARLIN_LICENSE_CONDITIONAL	29	/* granted on the conditions it lists */
#define VIDEO_PROFILER_MARLIN_LICENSE_UNSUPPORTED	68
#define VIDEO_PROFILER_MARLIN_LICENSE_OUT_OF_PERIOD	69

/* the client's states */
#define VIDEO_PROFILER_MARLIN_STATE_ERROR		(-100)
#define VIDEO_PROFILER_MARLIN_STATE_INITIALIZED		1
#define VIDEO_PROFILER_MARLIN_STATE_CONTEXT		2	/* a service context is open */
#define VIDEO_PROFILER_MARLIN_STATE_LICENSE		3	/* the licence is set */
#define VIDEO_PROFILER_MARLIN_STATE_EVALUATED		4	/* and granted: contents can be decrypted */

#define VIDEO_PROFILER_MARLIN_CONTENT_MAX		50

/* SceLibMarlin's results kept for the licence, its rights and its evaluation */
#define VIDEO_PROFILER_MARLIN_RIGHTS_LICENSE		0
#define VIDEO_PROFILER_MARLIN_RIGHTS_RIGHTS		1
#define VIDEO_PROFILER_MARLIN_RIGHTS_EVALUATION		2
#define VIDEO_PROFILER_MARLIN_RIGHTS_COUNT		3

class VideoProfilerMarlinClient {
public:
	/* a protected track's content, opened from its 'sinf' */
	struct Content {
		int id;			/* -1: free */
		void *data;
		SceSize size;
		MlnTrackProtection protection;
	};

	struct Rights {
		int result;
		MlnRightsInfo *rights;
	};

	static void Free(void *ptr);
	static void *Allocate(SceSize size);
	void ClearRightsCache();
	void ResetContents();
	void InitContext();
	VideoProfilerMarlinClient(SceSize memorySize, SceSize secureMemorySize, bool initialize);
	bool IsContentOpen(int index);
	bool CloseContent(int index, int *error);
	void CloseAllContents();
	bool FreeRights(MlnRightsInfo *rights, int *error);
	void ClearRights();
	bool CloseContext(int *error);
	void Finalize();
	virtual ~VideoProfilerMarlinClient();
	static void operator delete(void *ptr);
	static void *operator new(size_t size);
	bool OpenContext(int *error);
	bool SetLicense(SceSize size, void *data, int *error);
	bool GetLicense(MlnRightsInfo **rights, int *error);
	bool GetRights(MlnRightsInfo **rights, int *error);
	bool Evaluate(MlnRightsInfo **rights, int *error);
	bool Evaluate(int *error);
	bool Decrypt(int index, SceSize size, void *buffer, SceSize *decrypted, int *error);
	bool VerifyContent(int index, int *error);
	bool CreateBuffer(SceSize size, const void *data, MlnBuffer **buffer, int *error) __attribute__((noinline));
	bool FreeBuffer(MlnBuffer *buffer, int *error);
	bool OpenContent(SceSize size, const void *data, int *index, int *error);
	bool VerifyContents(int *error);

	int m_value;
	int m_state;			/* VIDEO_PROFILER_MARLIN_STATE_* */
	MlnServiceSession m_session;
	MlnServiceContext m_context;
	int m_contentCount;
	Content m_contents[VIDEO_PROFILER_MARLIN_CONTENT_MAX];
	Rights m_rights[VIDEO_PROFILER_MARLIN_RIGHTS_COUNT];

	static int s_initCount;
	static void *s_memory;
	static void *s_secureMemory;
};

/* what a licence's rights constrain, as ticks */
struct VideoProfilerMarlinConstraints {
	SceUInt32 idFlags;		/* bit 0: bound to ids, bit 1: a licence status needed */
	SceUInt32 timeFlags;		/* VIDEO_PROFILER_MARLIN_TIME_* */
	SceUInt32 deviceFlags;		/* bit 0: the trusted clock needed */
	SceRtcTick notBefore[2];
	SceRtcTick notAfter[2];
	int notLongerThan;		/* minutes */
};

#define VIDEO_PROFILER_MARLIN_TIME_NOT_BEFORE		0x1
#define VIDEO_PROFILER_MARLIN_TIME_NOT_AFTER		0x2
#define VIDEO_PROFILER_MARLIN_TIME_NOT_LONGER_THAN	0x4
#define VIDEO_PROFILER_MARLIN_TIME_NOT_BEFORE_2		0x8

/* the licence period, and the secure clock against the system time when it was read */
struct VideoProfilerMarlinPeriod {
	SceUInt64 notBefore;
	SceUInt64 notAfter;
	SceUInt64 secureTick;
	SceUInt64 systemTime;
};

class VideoProfilerDrmMnv : public VideoProfilerDrm {
public:
	VideoProfilerDrmMnv(const char *path, VideoProfilerMp4FflHndl *handle);
	virtual ~VideoProfilerDrmMnv();
	virtual int OpenCipher(int track, int *cipher);
	int Unlock();
	int Lock();
	bool CheckActivation();
	virtual int Decrypt(int cipher, SceSize size, SceSize *decrypted, void *buffer);
	virtual int CloseCipher(int cipher);
	int TickToDateTime(SceDateTime *time, SceRtcTick *tick);
	int GetCurrentSecureTick(SceRtcTick *tick);
	void GetPeriod(VideoProfilerMarlinConstraints *constraints, SceUInt64 *notBefore,
		       SceUInt64 *notAfter);
	int DateTimeToTick(SceDateTime *time, SceRtcTick *tick);
	void MarlinDateToTick(SceRtcTick *tick, MlnDateTime *date);
	int GetConstraints(MlnRightsInfo *rights, VideoProfilerMarlinConstraints *constraints);
	int CheckLicense(VideoProfilerMarlinConstraints *constraints, int *reason);
	int LoadLicense(const char *path);
	virtual int GetLicenseInfo(VideoProfilerDrmLicenseInfo *info);
	void ApplyOutputControl(MlnOutputControl *control, VideoProfilerDrmLicenseFlags *flags);
	int GetOutputControls(MlnRightsInfo *rights, VideoProfilerDrmLicenseFlags *flags);
	virtual int GetLicenseFlags(VideoProfilerDrmLicenseFlags *flags);
	virtual int IsSecureTickRequired(int *required)
	{
		*required = 1;
		return 0;
	}
	virtual int GetSecureTick(SceRtcTick *tick);
	void ClearFile();
	bool LoadAccountId();
	int EvaluateLicense();
	int OpenContents();
	int MakeLicensePath(const char *path, const char *contentId, char *licensePath, int size);
	int GetContentId(char *contentId, int size);
	int SetFile();
	int CreateClient(SceSize memorySize, SceSize secureMemorySize, bool initialize);
	virtual int Open(int mode);
	void DestroyClient();
	void CloseLicense();
	virtual int Close();
	int GetCurrentTick(SceRtcTick *tick);
	int AddYears(SceRtcTick *tick, int years);
	int ConvertUtcToLocalTime(SceRtcTick *utc, SceRtcTick *localTime);

private:
	VideoProfilerM4tPath *m_path;
	FflMp4File *m_file;
	struct {
		VideoProfilerMarlinClient *client;
		VideoProfilerMarlinPeriod period;
	} m_license;
	char *m_licensePath;
	bool m_hasAccountId;
	SceUInt32 m_decryptCount;
	char m_accountId[8];
	paf::thread::Mutex m_mutex;
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_DRM_MNV_H */
