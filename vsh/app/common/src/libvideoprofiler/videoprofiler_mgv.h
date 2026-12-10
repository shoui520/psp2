/*
 * MagicGate protected video (.MGV under MPE_ROOT). The binder (SceVideoMgvBinder) keeps the
 * licence files of a folder in memory: the $GL/MGL keyring record, the MLST list and the
 * primary and secondary MSF files, and binds them in SceMgVideo to get the content key. The
 * DRM (SceVideoDrmMgv) opens the record stream and the track ciphers over it.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MGV_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MGV_H

#include <scetypes.h>
#include <thread/thread.h>
#include <mgvideo/mgvideo.h>

#include "videoprofiler_drm.h"
#include "videoprofiler_path.h"

/* the licence files' sizes */
#define VIDEO_PROFILER_MGV_MSF_SIZE		0x4000
#define VIDEO_PROFILER_MGV_LIST_SIZE		16048
#define VIDEO_PROFILER_MGV_GL_SIZE		4672
#define VIDEO_PROFILER_MGV_GL_BACKUP_SIZE	4688
#define VIDEO_PROFILER_MGV_KEY_SIZE		64

#define VIDEO_PROFILER_MGV_PATH_MAX		64
#define VIDEO_PROFILER_MGV_DRIVE_MAX		16
#define VIDEO_PROFILER_MGV_LIST_COUNT		16
#define VIDEO_PROFILER_MGV_FOLDER_BASE		100

/* the binder's results */
#define VIDEO_PROFILER_MGV_OK			0
#define VIDEO_PROFILER_MGV_NO_DRIVE		1
#define VIDEO_PROFILER_MGV_NOT_OPENED		2
#define VIDEO_PROFILER_MGV_NOT_PENDING		3	/* nothing to update */
#define VIDEO_PROFILER_MGV_READ_ERROR		4
#define VIDEO_PROFILER_MGV_WRITE_ERROR		5
#define VIDEO_PROFILER_MGV_NO_MEMORY		6
#define VIDEO_PROFILER_MGV_DRIVER_ERROR		7
#define VIDEO_PROFILER_MGV_MEDIA_ERROR		8
#define VIDEO_PROFILER_MGV_LICENSE_ERROR	10
#define VIDEO_PROFILER_MGV_SAVE_ERROR		11
#define VIDEO_PROFILER_MGV_UPDATE_ERROR		17
#define VIDEO_PROFILER_MGV_NO_MEMORY_CARD	22

/* the binder's states */
#define VIDEO_PROFILER_MGV_STATE_INVALID	-1
#define VIDEO_PROFILER_MGV_STATE_CREATED	0
#define VIDEO_PROFILER_MGV_STATE_OPENED		1
#define VIDEO_PROFILER_MGV_STATE_LOADED		2
#define VIDEO_PROFILER_MGV_STATE_BOUND		3

/* the start of a $GL or MGL keyring record */
struct VideoProfilerMgvGlHeader {
	SceUInt8 reserved[8];
	SceUInt8 secondaryMsf[4];	/* big endian */
};

/* the start of an MLST list */
struct VideoProfilerMgvListHeader {
	SceUInt8 reserved[48];
	SceUInt8 primaryMsf[4];		/* big endian */
};

/* what SceMgVideo's playback query gives for a licence */
struct VideoProfilerMgvKey {
	SceRtcTick currentTick;
	SceRtcTick startTick;
	SceRtcTick endTick;
	SceUInt8 reserved[5];
	SceUInt8 moveAllowed : 1;
	SceUInt8 copyControl : 2;
	SceUInt8 : 5;
	SceUInt8 analogProtection : 2;
	SceUInt8 constrainedImage : 1;
	SceUInt8 : 5;
	SceUInt8 digitalOutputAllowed : 1;
	SceUInt8 analogOutputAllowed : 1;
	SceUInt8 : 6;
	SceRtcTick startTick2;
	SceRtcTick endTick2;
	SceUInt32 playCount;
	SceUInt8 reservedTail[12];
};

class VideoProfilerMgvBinder {
public:
	VideoProfilerMgvBinder(VideoProfilerPathBase *path);
	~VideoProfilerMgvBinder();

	void ClearBuffers();
	int Open();
	int Close();
	int RemoveFile(const char *path);
	int RemoveGl(VideoProfilerMpePath *path);
	int WriteFile(const char *path, const void *data, SceSize size);
	int WriteMgl(VideoProfilerMpePath *path, const MgVideoUserBuffer *buffer);
	int ReadFile(const char *path, void *buffer, SceSize *size);
	int LoadSecondaryMsf(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer);
	int LoadGl(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer);
	int LoadMgl(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer);
	int LoadPrimaryMsf(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer);
	int LoadCurrentList(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer);
	int LoadLicense();
	int Bind(int *result, int mode);
	int GetKey(VideoProfilerMgvKey *key, int *result, int mode);
	int RemovePreviousList(VideoProfilerMpePath *path);
	int WriteGl(VideoProfilerMpePath *path, const MgVideoUserBuffer *buffer);
	int WritePrimaryMsf(VideoProfilerMpePath *path, const MgVideoUserBuffer *buffer);
	int WriteNextList(VideoProfilerMpePath *path, const MgVideoUserBuffer *buffer);
	int CheckOpened();
	int Update();
	MgVideoUserBuffer *GetGl();
	MgVideoUserBuffer *GetList();
	MgVideoUserBuffer *GetPrimaryMsf();
	MgVideoUserBuffer *GetSecondaryMsf();

	static int s_handle;
	static int s_listIndex;
	static char s_drive[VIDEO_PROFILER_MGV_DRIVE_MAX];
	static int s_listFolder;

private:
	int m_state;
	int m_result;
	VideoProfilerMpePath *m_path;
	SceUInt32 m_reserved;
	MgVideoUserBuffer m_workBuffer;
	MgVideoUserBuffer m_secondaryMsf;
	MgVideoUserBuffer m_primaryMsf;
	MgVideoUserBuffer m_list;
	VideoProfilerMgvKey m_key;
	MgVideoUserBuffer m_gl;
	MgVideoUserBuffer m_glBackup;
	SceUInt32 m_reservedTail[2];
	paf::thread::RMutex m_mutex;
};

class VideoProfilerDrmMgv : public VideoProfilerDrm {
public:
	VideoProfilerDrmMgv(const char *path, VideoProfilerMp4FflHndl *handle);
	virtual ~VideoProfilerDrmMgv();
	virtual int OpenCipher(int track, int *cipher);
	virtual int Decrypt(int cipher, SceSize size, SceSize *decrypted, void *buffer);
	virtual int CloseCipher(int cipher);
	virtual int GetLicenseInfo(VideoProfilerDrmLicenseInfo *info);
	virtual int GetLicenseFlags(VideoProfilerDrmLicenseFlags *flags);
	virtual int IsSecureTickRequired(int *required)
	{
		*required = 0;
		return 0;
	}
	virtual int GetSecureTick(SceRtcTick *tick) { return VIDEO_PROFILER_ERROR_NOT_SUPPORTED; }
	virtual int Open(int mode);
	virtual int Close();

private:
	int m_state;
	VideoProfilerMpePath *m_path;
	int m_stream;
	VideoProfilerMgvBinder *m_binder;
	int m_bindResult;
	paf::thread::RMutex m_mutex;
};

extern int g_videoProfilerMagicGateAvailable;

int VideoProfilerConvertMgVideoError(int error);
bool VideoProfilerIsMagicGateAvailable(void);
int VideoProfilerGetMagicGateId(char *id);
int VideoProfilerChangeEmprDrive(const char *path, const char *drive, char **made);
int VideoProfilerConvertMgvResult(int result);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MGV_H */
