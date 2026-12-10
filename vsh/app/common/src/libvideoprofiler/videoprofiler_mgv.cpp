/*
 * SceVideoMgvBinder and SceVideoDrmMgv: MagicGate protected video over SceMgVideo.
 */
#include <std/string.h>
#include <memory/heap_allocator.h>
#include <vshbridge/vshbridge.h>

#include "videoprofiler_error.h"
#include "videoprofiler_file.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mgv.h"
#include "videoprofiler_mp4_ffl_hndl.h"
#include "videoprofiler_os.h"

int VideoProfilerMgvBinder::s_handle = -1;
int VideoProfilerMgvBinder::s_listIndex = VIDEO_PROFILER_MGV_LIST_COUNT - 1;
int g_videoProfilerMagicGateAvailable = -1;
char VideoProfilerMgvBinder::s_drive[VIDEO_PROFILER_MGV_DRIVE_MAX];
int VideoProfilerMgvBinder::s_listFolder;

static SceUInt32 ReadBigEndian32(const SceUInt8 *data)
{
	return (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
}

VideoProfilerMgvBinder::VideoProfilerMgvBinder(VideoProfilerPathBase *path)
	: m_state(VIDEO_PROFILER_MGV_STATE_INVALID), m_result(1), m_path(NULL),
	  m_mutex("SceVideoMgvBinder", 0)
{
	if (!VideoProfilerIsMagicGateAvailable())
		return;

	m_workBuffer.data = NULL;
	m_secondaryMsf.data = NULL;
	m_primaryMsf.data = NULL;
	m_list.data = NULL;
	m_gl.data = NULL;
	m_glBackup.data = NULL;
	if (path == NULL)
		return;

	const char *name = path->GetPath();
	if (name == NULL)
		return;

	m_path = new (VideoProfilerGetHeap()) VideoProfilerMpePath(name);
	if (m_path == NULL)
		return;

	if (m_path->GetState() > 0) {
		m_workBuffer.data = g_videoProfilerMemalign(16, VIDEO_PROFILER_MGV_MSF_SIZE);
		m_secondaryMsf.data = g_videoProfilerMemalign(16, VIDEO_PROFILER_MGV_MSF_SIZE);
		m_primaryMsf.data = g_videoProfilerMemalign(16, VIDEO_PROFILER_MGV_MSF_SIZE);
		m_list.data = g_videoProfilerMemalign(16, VIDEO_PROFILER_MGV_LIST_SIZE);
		m_gl.data = g_videoProfilerMemalign(16, VIDEO_PROFILER_MGV_GL_SIZE);
		m_glBackup.data = g_videoProfilerMemalign(16, VIDEO_PROFILER_MGV_GL_BACKUP_SIZE);
		if (m_path != NULL && m_workBuffer.data != NULL && m_secondaryMsf.data != NULL &&
		    m_primaryMsf.data != NULL && m_list.data != NULL && m_gl.data != NULL &&
		    m_glBackup.data != NULL)
			m_state = VIDEO_PROFILER_MGV_STATE_CREATED;
	} else if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
}

VideoProfilerMgvBinder::~VideoProfilerMgvBinder()
{
	if (m_workBuffer.data != NULL)
		g_videoProfilerFree(m_workBuffer.data);
	if (m_secondaryMsf.data != NULL)
		g_videoProfilerFree(m_secondaryMsf.data);
	if (m_primaryMsf.data != NULL)
		g_videoProfilerFree(m_primaryMsf.data);
	if (m_list.data != NULL)
		g_videoProfilerFree(m_list.data);
	if (m_gl.data != NULL)
		g_videoProfilerFree(m_gl.data);
	if (m_glBackup.data != NULL)
		g_videoProfilerFree(m_glBackup.data);
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
	m_state = VIDEO_PROFILER_MGV_STATE_INVALID;
}

void VideoProfilerMgvBinder::ClearBuffers()
{
	sce_paf_memset(m_workBuffer.data, 0, VIDEO_PROFILER_MGV_MSF_SIZE);
	m_workBuffer.size = VIDEO_PROFILER_MGV_MSF_SIZE;
	sce_paf_memset(m_secondaryMsf.data, 0, VIDEO_PROFILER_MGV_MSF_SIZE);
	m_secondaryMsf.size = VIDEO_PROFILER_MGV_MSF_SIZE;
	sce_paf_memset(m_primaryMsf.data, 0, VIDEO_PROFILER_MGV_MSF_SIZE);
	m_primaryMsf.size = VIDEO_PROFILER_MGV_MSF_SIZE;
	sce_paf_memset(m_list.data, 0, VIDEO_PROFILER_MGV_LIST_SIZE);
	m_list.size = VIDEO_PROFILER_MGV_LIST_SIZE;
	sce_paf_memset(m_gl.data, 0, VIDEO_PROFILER_MGV_GL_SIZE);
	m_gl.size = VIDEO_PROFILER_MGV_GL_SIZE;
}

int VideoProfilerMgvBinder::Open()
{
	if (m_state < VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_MGV_NOT_OPENED;
	if (!VideoProfilerFileIsMemoryCardPresent())
		return VIDEO_PROFILER_MGV_NO_MEMORY_CARD;

	ClearBuffers();
	int ret = VIDEO_PROFILER_MGV_OK;
	const char *drive = m_path->GetDrive();
	if (drive == NULL || sce_paf_strlen(drive) == 0)
		return VIDEO_PROFILER_MGV_NO_DRIVE;

	if (sce_paf_strncasecmp(s_drive, drive, sizeof(s_drive)) != 0) {
		SceMgVideo_D6EE7B53(s_handle);
		s_handle = SceMgVideo_C62CA5A7(0, 0, 0);
		if (s_handle < 0)
			return VIDEO_PROFILER_MGV_DRIVER_ERROR;
		if (sceMgVideoInitializeKeyring(s_handle) < 0)
			return VIDEO_PROFILER_MGV_MEDIA_ERROR;
		sce_paf_memset(s_drive, 0, sizeof(s_drive));
		sce_paf_strncpy(s_drive, drive, sizeof(s_drive));
	}
	m_state = VIDEO_PROFILER_MGV_STATE_OPENED;
	return ret;
}

int VideoProfilerMgvBinder::Close()
{
	if (m_state <= VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_MGV_NOT_OPENED;

	ClearBuffers();
	m_state = VIDEO_PROFILER_MGV_STATE_CREATED;
	return VIDEO_PROFILER_MGV_OK;
}

int VideoProfilerMgvBinder::RemoveFile(const char *path)
{
	int ret = g_videoProfilerFileRemove(path);
	if (ret != 0)
		return ret;
	return 0;
}

int VideoProfilerMgvBinder::RemoveGl(VideoProfilerMpePath *path)
{
	char glPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	if (m_state <= VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	int ret = path->GetGlPath(glPath);
	if (ret == 0)
		ret = RemoveFile(glPath);
	return ret;
}

int VideoProfilerMgvBinder::WriteFile(const char *path, const void *data, SceSize size)
{
	paf::File *file;

	RemoveFile(path);
	int ret = g_videoProfilerFileOpen(path, "w", &file);
	if (ret == 0) {
		int written = 0;
		int writeRet = g_videoProfilerFileWrite(file, data, size, &written);
		g_videoProfilerFileClose(file);
		if (writeRet != 0 || written != size)
			ret = VIDEO_PROFILER_ERROR_INTERNAL;
	}
	return ret;
}

int VideoProfilerMgvBinder::WriteMgl(VideoProfilerMpePath *path, const MgVideoUserBuffer *buffer)
{
	char mglPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetMglPath(mglPath);
	if (ret == 0)
		ret = WriteFile(mglPath, buffer->data, buffer->size);
	return ret;
}

int VideoProfilerMgvBinder::ReadFile(const char *path, void *buffer, SceSize *size)
{
	VideoProfilerFileStat stat;
	paf::File *file;
	int readSize;

	if (g_videoProfilerFileGetstat(path, &stat) != 0 || stat.size > *size)
		return VIDEO_PROFILER_ERROR_INTERNAL;
	if (g_videoProfilerFileOpen(path, "r", &file) != 0)
		return VIDEO_PROFILER_ERROR_INTERNAL;

	sce_paf_memset(buffer, 0, *size);
	int ret = VIDEO_PROFILER_ERROR_INTERNAL;
	if (g_videoProfilerFileRead(file, buffer, *size, &readSize) == 0) {
		ret = 0;
		*size = readSize;
	}
	g_videoProfilerFileClose(file);
	return ret;
}

int VideoProfilerMgvBinder::LoadSecondaryMsf(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer)
{
	char msfPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetSecondaryMsfPath(msfPath);
	if (ret == 0) {
		buffer->size = VIDEO_PROFILER_MGV_MSF_SIZE;
		ret = ReadFile(msfPath, buffer->data, &buffer->size);
		if (ret == 0 && buffer->size > VIDEO_PROFILER_MGV_MSF_SIZE)
			ret = VIDEO_PROFILER_ERROR_INTERNAL;
	}
	return ret;
}

int VideoProfilerMgvBinder::LoadGl(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer)
{
	char glPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetGlPath(glPath);
	if (ret == 0) {
		buffer->size = VIDEO_PROFILER_MGV_GL_SIZE;
		ret = ReadFile(glPath, buffer->data, &buffer->size);
		if (ret == 0) {
			if (buffer->size <= VIDEO_PROFILER_MGV_GL_SIZE) {
				const VideoProfilerMgvGlHeader *header =
					static_cast<const VideoProfilerMgvGlHeader *>(buffer->data);
				path->SetSecondaryMsf(ReadBigEndian32(header->secondaryMsf));
			} else {
				ret = VIDEO_PROFILER_ERROR_INTERNAL;
			}
		}
	}
	return ret;
}

int VideoProfilerMgvBinder::LoadMgl(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer)
{
	char mglPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetMglPath(mglPath);
	if (ret == 0) {
		buffer->size = VIDEO_PROFILER_MGV_GL_SIZE;
		ret = ReadFile(mglPath, buffer->data, &buffer->size);
		if (ret == 0) {
			if (buffer->size <= VIDEO_PROFILER_MGV_GL_SIZE) {
				const VideoProfilerMgvGlHeader *header =
					static_cast<const VideoProfilerMgvGlHeader *>(buffer->data);
				path->SetSecondaryMsf(ReadBigEndian32(header->secondaryMsf));
			} else {
				ret = VIDEO_PROFILER_ERROR_INTERNAL;
			}
		}
	}
	return ret;
}

int VideoProfilerMgvBinder::LoadPrimaryMsf(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer)
{
	char msfPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetPrimaryMsfPath(msfPath);
	if (ret == 0) {
		buffer->size = VIDEO_PROFILER_MGV_MSF_SIZE;
		ret = ReadFile(msfPath, buffer->data, &buffer->size);
		if (ret == 0 && buffer->size > VIDEO_PROFILER_MGV_MSF_SIZE)
			ret = VIDEO_PROFILER_ERROR_INTERNAL;
	}
	return ret;
}

int VideoProfilerMgvBinder::LoadCurrentList(VideoProfilerMpePath *path, MgVideoUserBuffer *buffer)
{
	char listPath[VIDEO_PROFILER_MGV_PATH_MAX + 1] = {0};

	int ret = path->GetCurrentListPath(listPath);
	if (ret == 0) {
		buffer->size = VIDEO_PROFILER_MGV_LIST_SIZE;
		ret = ReadFile(listPath, buffer->data, &buffer->size);
		if (ret == 0) {
			if (buffer->size <= VIDEO_PROFILER_MGV_LIST_SIZE) {
				const VideoProfilerMgvListHeader *header =
					static_cast<const VideoProfilerMgvListHeader *>(buffer->data);
				path->SetPrimaryMsf(ReadBigEndian32(header->primaryMsf));
			} else {
				ret = VIDEO_PROFILER_ERROR_INTERNAL;
			}
		}
	}
	return ret;
}

/* finds the newest list of the folder whose record SceMgVideo takes, newest first */
int VideoProfilerMgvBinder::LoadLicense()
{
	if (m_state <= VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_MGV_NOT_OPENED;
	if (m_state >= VIDEO_PROFILER_MGV_STATE_LOADED)
		return VIDEO_PROFILER_MGV_OK;

	ClearBuffers();
	int folder = m_path->GetFolderNumber() - VIDEO_PROFILER_MGV_FOLDER_BASE;
	int ret = VIDEO_PROFILER_MGV_OK;
	int index = VIDEO_PROFILER_MGV_LIST_COUNT - 1;
	int listIndex;
	do {
		listIndex = index;
		if (s_listFolder == folder)
			listIndex = (s_listIndex + index + 1) & (VIDEO_PROFILER_MGV_LIST_COUNT - 1);
		m_path->SetListIndex(listIndex);

		int err = LoadCurrentList(m_path, &m_list);
		if (err != 0) {
			if (err != VIDEO_PROFILER_ERROR_INTERNAL)
				break;
			continue;
		}
		if (LoadPrimaryMsf(m_path, &m_primaryMsf) != 0)
			continue;

		int record = sceMgVideoLoadRecord(s_handle, folder, &m_list, &m_primaryMsf);
		if (record >= 0) {
			s_listFolder = folder;
			s_listIndex = listIndex;
			break;
		}
		if (record == SCE_MGVIDEO_ERROR_NO_MEDIA || record == SCE_MGVIDEO_ERROR_MEDIA_CHANGED) {
			ret = VIDEO_PROFILER_MGV_MEDIA_ERROR;
			break;
		}
		if (record == SCE_MGVIDEO_ERROR_RECORD_ERROR) {
			ret = VIDEO_PROFILER_MGV_NO_MEMORY_CARD;
			break;
		}
		ret = VIDEO_PROFILER_MGV_LICENSE_ERROR;
	} while (--index >= 0);

	m_state = VIDEO_PROFILER_MGV_STATE_LOADED;
	if (ret != VIDEO_PROFILER_MGV_OK) {
		m_path->SetListIndex(-1);
		ClearBuffers();
	}
	return ret;
}

/* binds the keyring record: the MGL one first, then the $GL one left by an update */
int VideoProfilerMgvBinder::Bind(int *result, int mode)
{
	if (m_state <= VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_MGV_NOT_OPENED;
	if (result != NULL)
		*result = SCE_MGVIDEO_ERROR_NOT_SUPPORTED;

	int ret = LoadLicense();
	if (ret == VIDEO_PROFILER_MGV_MEDIA_ERROR)
		return VIDEO_PROFILER_MGV_MEDIA_ERROR;
	if (ret != VIDEO_PROFILER_MGV_OK)
		return VIDEO_PROFILER_MGV_LICENSE_ERROR;

	int attempt = 0;
	MgVideoUserBuffer gl;
	gl.data = NULL;
	ret = VIDEO_PROFILER_MGV_NO_MEMORY_CARD;
	m_result = SCE_MGVIDEO_ERROR_NOT_SUPPORTED;
	do {
		if (attempt == 0) {
			sce_paf_memset(m_gl.data, 0, VIDEO_PROFILER_MGV_GL_SIZE);
			if (LoadMgl(m_path, &m_gl) != 0)
				continue;
		} else {
			if (LoadGl(m_path, &gl) != 0)
				break;
			sce_paf_memset(m_gl.data, 0, VIDEO_PROFILER_MGV_GL_SIZE);
			sce_paf_memcpy(m_gl.data, gl.data, VIDEO_PROFILER_MGV_GL_SIZE);
			m_gl.size = gl.size;
		}
		if (LoadSecondaryMsf(m_path, &m_secondaryMsf) != 0)
			continue;

		int err = sceMgVideoQueryPlayback(s_handle, &m_key, sizeof(m_key), &m_gl, mode);
		if (err >= 0) {
			int handle = s_handle;
			int folder = m_path->GetFolderNumber() - VIDEO_PROFILER_MGV_FOLDER_BASE;
			int file = m_path->GetFileNumber();
			int stream = sceMgVideoOpenRecordStream(handle, folder, file, &m_gl, &m_list,
								&m_primaryMsf);
			sceMgVideoCloseRecordStream(stream);
			err = stream;
			if (stream >= 0)
				err = 0;
			ret = VIDEO_PROFILER_MGV_OK;
			m_state = VIDEO_PROFILER_MGV_STATE_BOUND;
		}
		m_result = err;
		if (err == 0 || err == SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED)
			break;
	} while (++attempt < 2);

	if (result != NULL)
		*result = m_result;
	if (gl.data != NULL)
		g_videoProfilerFree(gl.data);
	if (m_result == 0) {
		if (attempt == 0) {
			RemoveGl(m_path);
		} else if (attempt == 1) {
			WriteMgl(m_path, &m_gl);
			RemoveGl(m_path);
		}
	}
	return ret;
}

int VideoProfilerMgvBinder::GetKey(VideoProfilerMgvKey *key, int *result, int mode)
{
	if (m_state <= VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_MGV_NOT_OPENED;

	int ret = VIDEO_PROFILER_MGV_OK;
	if (m_state >= VIDEO_PROFILER_MGV_STATE_BOUND || (ret = Bind(result, mode)) == 0)
		sce_paf_memcpy(key, &m_key, sizeof(m_key));
	if (result != NULL)
		*result = m_result;
	return ret;
}

int VideoProfilerMgvBinder::RemovePreviousList(VideoProfilerMpePath *path)
{
	char listPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	if (m_state <= VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	int ret = path->GetPreviousListPath(listPath);
	if (ret == 0)
		ret = RemoveFile(listPath);
	return ret;
}

int VideoProfilerMgvBinder::WriteGl(VideoProfilerMpePath *path, const MgVideoUserBuffer *buffer)
{
	char glPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetGlPath(glPath);
	if (ret == 0)
		ret = WriteFile(glPath, buffer->data, buffer->size);
	return ret;
}

int VideoProfilerMgvBinder::WritePrimaryMsf(VideoProfilerMpePath *path,
					     const MgVideoUserBuffer *buffer)
{
	char msfPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetPrimaryMsfPath(msfPath);
	if (ret == 0)
		ret = WriteFile(msfPath, buffer->data, buffer->size);
	return ret;
}

int VideoProfilerMgvBinder::WriteNextList(VideoProfilerMpePath *path,
					   const MgVideoUserBuffer *buffer)
{
	char listPath[VIDEO_PROFILER_MGV_PATH_MAX + 1];

	int ret = path->GetNextListPath(listPath);
	if (ret == 0)
		ret = WriteFile(listPath, buffer->data, buffer->size);
	return ret;
}

int VideoProfilerMgvBinder::CheckOpened()
{
	if (m_state > VIDEO_PROFILER_MGV_STATE_CREATED)
		return VIDEO_PROFILER_MGV_OK;
	return VIDEO_PROFILER_MGV_NOT_OPENED;
}

/* a licence whose period has not started yet: has SceMgVideo update the files, then binds again */
int VideoProfilerMgvBinder::Update()
{
	if (m_state < VIDEO_PROFILER_MGV_STATE_BOUND)
		return VIDEO_PROFILER_MGV_NOT_OPENED;

	int folder = m_path->GetFolderNumber();
	int file = m_path->GetFileNumber();
	int ret;
	m_mutex.Lock();
	if (m_result == SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED) {
		ret = CheckOpened();
		if (ret == VIDEO_PROFILER_MGV_OK) {
			m_gl.size = VIDEO_PROFILER_MGV_GL_SIZE;
			int size = sceMgVideoUpdatePlayback(s_handle,
					folder - VIDEO_PROFILER_MGV_FOLDER_BASE, file, &m_gl,
					&m_secondaryMsf, &m_list, &m_primaryMsf, NULL, NULL);
			if (size >= 0) {
				if (size > 0)
					m_gl.size = size;
				if (WriteNextList(m_path, &m_list) != 0) {
					ret = VIDEO_PROFILER_MGV_WRITE_ERROR;
				} else if (WritePrimaryMsf(m_path, &m_primaryMsf) != 0) {
					ret = VIDEO_PROFILER_MGV_WRITE_ERROR;
				} else if (WriteGl(m_path, &m_gl) != 0) {
					ret = VIDEO_PROFILER_MGV_WRITE_ERROR;
				} else if (sceMgVideoSaveKeyring(s_handle) != 0) {
					ret = VIDEO_PROFILER_MGV_SAVE_ERROR;
				} else {
					MgVideoUserBuffer gl;
					gl.data = g_videoProfilerMemalign(16, VIDEO_PROFILER_MGV_MSF_SIZE);
					gl.size = VIDEO_PROFILER_MGV_GL_SIZE;
					if (gl.data == NULL) {
						ret = VIDEO_PROFILER_MGV_NO_MEMORY;
					} else if (LoadGl(m_path, &gl) != 0) {
						ret = VIDEO_PROFILER_MGV_READ_ERROR;
					} else if (WriteMgl(m_path, &gl) != 0) {
						ret = VIDEO_PROFILER_MGV_WRITE_ERROR;
					} else {
						g_videoProfilerFree(gl.data);
						RemoveGl(m_path);
						RemovePreviousList(m_path);
						m_state = VIDEO_PROFILER_MGV_STATE_OPENED;
						ret = Bind(NULL, 1);
					}
				}
			} else {
				ret = VIDEO_PROFILER_MGV_UPDATE_ERROR;
			}
		}
	} else {
		ret = VIDEO_PROFILER_MGV_NOT_PENDING;
	}
	m_mutex.Unlock();
	return ret;
}

MgVideoUserBuffer *VideoProfilerMgvBinder::GetGl()
{
	if (m_state >= VIDEO_PROFILER_MGV_STATE_BOUND)
		return &m_gl;
	return NULL;
}

MgVideoUserBuffer *VideoProfilerMgvBinder::GetList()
{
	if (m_state >= VIDEO_PROFILER_MGV_STATE_LOADED)
		return &m_list;
	return NULL;
}

MgVideoUserBuffer *VideoProfilerMgvBinder::GetPrimaryMsf()
{
	if (m_state >= VIDEO_PROFILER_MGV_STATE_LOADED)
		return &m_primaryMsf;
	return NULL;
}

MgVideoUserBuffer *VideoProfilerMgvBinder::GetSecondaryMsf()
{
	if (m_state >= VIDEO_PROFILER_MGV_STATE_BOUND)
		return &m_secondaryMsf;
	return NULL;
}

VideoProfilerDrmMgv::VideoProfilerDrmMgv(const char *path, VideoProfilerMp4FflHndl *handle)
	: m_state(-1), m_path(NULL), m_stream(-1), m_binder(NULL), m_bindResult(-1),
	  m_mutex("SceVideoDrmMgv", 0)
{
	if (!VideoProfilerIsMagicGateAvailable())
		return;

	m_path = new (VideoProfilerGetHeap()) VideoProfilerMpePath(path);
	if (m_path == NULL)
		return;

	if (m_path->GetState() <= 0) {
		if (m_path != NULL) {
			delete m_path;
			m_path = NULL;
		}
		return;
	}
	m_handle = handle;
	m_mode = VIDEO_PROFILER_DRM_MODE_CLOSED;
	m_state = 0;
}

VideoProfilerDrmMgv::~VideoProfilerDrmMgv()
{
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
	m_state = -1;
}

int VideoProfilerDrmMgv::OpenCipher(int track, int *cipher)
{
	if (cipher == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	*cipher = -1;
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_mode != VIDEO_PROFILER_DRM_MODE_PLAY)
		return VIDEO_PROFILER_ERROR_FAILED;

	void *protection = NULL;
	SceSize protectionSize = 0;
	int ret = VIDEO_PROFILER_ERROR_FAILED;
	m_mutex.Lock();
	int status = m_binder->Update();
	if (status != VIDEO_PROFILER_MGV_OK && status != VIDEO_PROFILER_MGV_NOT_PENDING) {
		ret = VideoProfilerConvertMgvResult(status);
		m_mutex.Unlock();
	} else {
		if (status == VIDEO_PROFILER_MGV_OK) {
			Close();
			ret = Open(m_mode);
		}
		if (status != VIDEO_PROFILER_MGV_NOT_PENDING && ret != 0) {
			m_mutex.Unlock();
			if (protection != NULL)
				g_videoProfilerFree(protection);
			return ret;
		}
		m_mutex.Unlock();
		m_handle->Lock();
		FflMp4TrackHeader header;
		if (SceLibFflMp4_14900E0E(m_handle->GetFile(), track, &header) >= 0) {
			ret = GetProtectionData(header.track_id, &protection, &protectionSize);
			m_handle->Unlock();
			if (ret == 0) {
				int opened = sceMgVideoOpenCipher(m_stream,
						static_cast<const MgVideoBoxHeader *>(protection),
						protectionSize);
				if (opened >= 0) {
					ret = 0;
					*cipher = opened;
				} else {
					ret = VideoProfilerConvertMgVideoError(opened);
				}
			}
		}
	}
	if (protection != NULL)
		g_videoProfilerFree(protection);
	return ret;
}

int VideoProfilerDrmMgv::Decrypt(int cipher, SceSize size, SceSize *decrypted, void *buffer)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_mode != VIDEO_PROFILER_DRM_MODE_PLAY)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (buffer == NULL || cipher < 0)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int ret = sceMgVideoDecryptBuffer(cipher, buffer, buffer, size);
	if (ret < 0)
		return VideoProfilerConvertMgVideoError(ret);
	*decrypted = ret;
	return 0;
}

int VideoProfilerDrmMgv::CloseCipher(int cipher)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_mode != VIDEO_PROFILER_DRM_MODE_PLAY)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (cipher < 0)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	int err = sceMgVideoCloseCipher(cipher);
	int ret = 0;
	if (err < 0)
		return VideoProfilerConvertMgVideoError(err);
	return ret;
}

static SceUInt32 RemainingSeconds(const SceRtcTick *now, const SceRtcTick *end)
{
	SceUInt64 seconds = (end->tick - now->tick) / 1000000;
	return seconds < 0xFFFFFFFF ? seconds : 0xFFFFFFFF;
}

int VideoProfilerDrmMgv::GetLicenseInfo(VideoProfilerDrmLicenseInfo *info)
{
	VideoProfilerMgvKey key;
	SceRtcTick now;
	SceRtcTick end;

	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	info->drmType = VIDEO_PROFILER_DRM_TYPE_MGV;
	info->status = VIDEO_PROFILER_DRM_LICENSE_VALID;
	sce_paf_memset(&info->startTime, 0, sizeof(info->startTime));
	sce_paf_memset(&info->endTime, 0, sizeof(info->endTime));
	info->hasStartTime = false;
	info->hasEndTime = false;
	info->hasRemainingSeconds = false;
	info->remainingSeconds = 0;
	info->playCount = 0;
	info->hasPlayCount = false;
	info->hasSecondPeriod = false;
	sce_paf_memset(&key, 0, sizeof(key));
	if (m_binder->GetKey(&key, NULL, 1) == 0) {
		sce_paf_memset(&now, 0, sizeof(now));
		if (key.currentTick.tick != 0)
			now = key.currentTick;
		if (key.startTick.tick != 0) {
			if (VideoProfilerSetTick(&info->startTime, &key.startTick) != 0) {
				info->status = VIDEO_PROFILER_DRM_LICENSE_INVALID;
				return 0;
			}
			info->hasStartTime = true;
		}
		if (key.startTick2.tick != 0) {
			if (VideoProfilerSetTick(&info->startTime, &key.startTick2) != 0) {
				info->status = VIDEO_PROFILER_DRM_LICENSE_INVALID;
				return 0;
			}
			info->hasStartTime = true;
		}
		sce_paf_memset(&end, 0, sizeof(end));
		if (key.endTick.tick != 0) {
			if (VideoProfilerSetTick(&info->endTime, &key.endTick) != 0) {
				info->status = VIDEO_PROFILER_DRM_LICENSE_INVALID;
				return 0;
			}
			info->hasEndTime = true;
			end = key.endTick;
			if (now.tick != 0 && now.tick < key.endTick.tick) {
				info->remainingSeconds = RemainingSeconds(&now, &key.endTick);
				info->hasRemainingSeconds = true;
			}
		}
		if (key.endTick2.tick != 0 &&
		    (key.endTick.tick == 0 || key.endTick2.tick < key.endTick.tick)) {
			if (VideoProfilerSetTick(&info->endTime, &key.endTick2) != 0) {
				info->status = VIDEO_PROFILER_DRM_LICENSE_INVALID;
				return 0;
			}
			info->hasEndTime = true;
			if (now.tick != 0 && now.tick < key.endTick2.tick) {
				info->remainingSeconds = RemainingSeconds(&now, &key.endTick2);
				info->hasRemainingSeconds = true;
			}
		}
		info->playCount = key.playCount;
		if (key.playCount != 0)
			info->hasPlayCount = true;
		if (key.endTick2.tick != 0)
			info->hasSecondPeriod = true;
	}

	int result = m_bindResult;
	if (result == 0) {
		if (key.digitalOutputAllowed)
			info->status = VIDEO_PROFILER_DRM_LICENSE_VALID;
	} else if (result == SCE_MGVIDEO_ERROR_POLICY_DENIED) {
		info->status = VIDEO_PROFILER_DRM_LICENSE_DENIED;
	} else if (result == SCE_MGVIDEO_ERROR_CLOCK_REQUIRED) {
		info->status = VIDEO_PROFILER_DRM_LICENSE_CLOCK_REQUIRED;
	} else if (result == SCE_MGVIDEO_ERROR_BEFORE_PLAY_PERIOD) {
		info->status = VIDEO_PROFILER_DRM_LICENSE_BEFORE_PERIOD;
	} else if (result == SCE_MGVIDEO_ERROR_EXPIRED) {
		info->status = VIDEO_PROFILER_DRM_LICENSE_EXPIRED;
	} else if (result == SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED) {
		if (now.tick != 0) {
			if (info->hasStartTime && key.startTick.tick > now.tick)
				info->status = VIDEO_PROFILER_DRM_LICENSE_BEFORE_PERIOD;
			else if (info->hasEndTime && key.endTick.tick < now.tick)
				info->status = VIDEO_PROFILER_DRM_LICENSE_EXPIRED;
		} else {
			info->status = VIDEO_PROFILER_DRM_LICENSE_CLOCK_REQUIRED;
		}
	} else if (result < SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED) {
		info->status = VIDEO_PROFILER_DRM_LICENSE_INVALID;
	}
	return 0;
}

int VideoProfilerDrmMgv::GetLicenseFlags(VideoProfilerDrmLicenseFlags *flags)
{
	VideoProfilerMgvKey key;

	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (flags == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	sce_paf_memset(&key, 0, sizeof(key));
	if (m_binder->GetKey(&key, NULL, 1) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;

	sce_paf_memset(flags, 0, sizeof(*flags));
	flags->moveAllowed = key.moveAllowed;
	switch (key.copyControl) {
	case 0:
		flags->copyControl = 0;
		break;
	case 2:
		flags->copyControl = 2;
		break;
	default:
		flags->copyControl = 1;
		break;
	}
	flags->analogProtection = key.analogProtection;
	flags->constrainedImage = key.constrainedImage;
	if (key.digitalOutputAllowed)
		flags->digitalOutputAllowed = true;
	if (key.analogOutputAllowed)
		flags->analogOutputAllowed = true;
	flags->digitalOnly = 0;
	return 0;
}

int VideoProfilerDrmMgv::Open(int mode)
{
	if (!VideoProfilerFileIsMemoryCardPresent())
		return VIDEO_PROFILER_ERROR_FAILED;
	if (m_path == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (m_state < 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_state > 0)
		return 0;

	int ret = VIDEO_PROFILER_ERROR_FAILED;
	if (m_binder != NULL) {
		delete m_binder;
		m_binder = NULL;
	}
	m_binder = new (VideoProfilerGetHeap()) VideoProfilerMgvBinder(m_path);
	if (m_binder == NULL || m_binder->Open() != VIDEO_PROFILER_MGV_OK) {
		Close();
		return ret;
	}
	if (m_binder->Bind(&m_bindResult, 1) != VIDEO_PROFILER_MGV_OK) {
		ret = VIDEO_PROFILER_ERROR_LICENSE;
		Close();
		return ret;
	}
	if (mode == VIDEO_PROFILER_DRM_MODE_PLAY) {
		int file = m_path->GetFileNumber();
		int folder = m_path->GetFolderNumber();
		m_stream = sceMgVideoOpenRecordStream(VideoProfilerMgvBinder::s_handle,
				folder - VIDEO_PROFILER_MGV_FOLDER_BASE, file, m_binder->GetGl(),
				m_binder->GetList(), m_binder->GetSecondaryMsf());
		if (m_stream < 0) {
			ret = VideoProfilerConvertMgVideoError(m_stream);
			if (ret != 0) {
				Close();
				return ret;
			}
		}
	}
	m_mode = mode;
	m_state = 1;
	return 0;
}

int VideoProfilerDrmMgv::Close()
{
	int ret = 0;
	if (m_mode == VIDEO_PROFILER_DRM_MODE_PLAY && m_stream >= 0) {
		int err = sceMgVideoCloseRecordStream(m_stream);
		if (err < 0)
			ret = VideoProfilerConvertMgVideoError(err);
		m_stream = -1;
	}
	if (m_binder != NULL) {
		m_binder->Close();
		if (m_binder != NULL) {
			delete m_binder;
			m_binder = NULL;
		}
	}
	m_state = 0;
	return ret;
}

int VideoProfilerConvertMgVideoError(int error)
{
	switch (error) {
	case 0:
	case SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED:
		return 0;
	case SCE_MGVIDEO_ERROR_INVALID_ARGUMENT:
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	case SCE_MGVIDEO_ERROR_NO_MEMORY:
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	case SCE_MGVIDEO_ERROR_INTERNAL:
	case SCE_MGVIDEO_ERROR_NO_MEDIA:
	case SCE_MGVIDEO_ERROR_MEDIA_CHANGED:
	case SCE_MGVIDEO_ERROR_MEDIA_WRITE_ERROR:
	case SCE_MGVIDEO_ERROR_MEDIA_READ_ERROR:
	case SCE_MGVIDEO_ERROR_MEDIA_CORRUPT:
	case SCE_MGVIDEO_ERROR_MEDIA_FULL:
	case SCE_MGVIDEO_ERROR_MEDIA_NOT_SUPPORTED:
		return VIDEO_PROFILER_ERROR_INTERNAL;
	case SCE_MGVIDEO_ERROR_NOT_INITIALIZED:
	case SCE_MGVIDEO_ERROR_INVALID_STATE:
	case SCE_MGVIDEO_ERROR_AUTH_MISMATCH:
	case SCE_MGVIDEO_ERROR_INVALID_RECORD:
	case SCE_MGVIDEO_ERROR_REVOKED:
	case SCE_MGVIDEO_ERROR_UNSUPPORTED_FORMAT:
	case SCE_MGVIDEO_ERROR_POLICY_DENIED:
	case SCE_MGVIDEO_ERROR_COUNT_EXCEEDED ... SCE_MGVIDEO_ERROR_PERIOD_NOT_STARTED - 1:
		return VIDEO_PROFILER_ERROR_LICENSE;
	case SCE_MGVIDEO_ERROR_CLOCK_REQUIRED:
		return VIDEO_PROFILER_ERROR_CLOCK_REQUIRED;
	case SCE_MGVIDEO_ERROR_BEFORE_PLAY_PERIOD:
		return VIDEO_PROFILER_ERROR_BEFORE_PLAY_PERIOD;
	case SCE_MGVIDEO_ERROR_EXPIRED:
		return VIDEO_PROFILER_ERROR_LICENSE_EXPIRED;
	case SCE_MGVIDEO_ERROR_NOT_SUPPORTED:
	default:
		return VIDEO_PROFILER_ERROR_FAILED;
	}
}

bool VideoProfilerIsMagicGateAvailable(void)
{
	int available = g_videoProfilerMagicGateAvailable;
	if (available == -1) {
		int cex = vshSblAimgrIsCEX();
		int dex = vshSblAimgrIsDEX();
		int allowed = vshSblQafMgrIsAllowLoadMagicGate();
		available = 0;
		if (cex == 1 || dex == 1 || allowed == 1)
			available = 1;
		g_videoProfilerMagicGateAvailable = available;
	}
	return available == 1;
}

/* the memory card's MagicGate file group, in hex */
int VideoProfilerGetMagicGateId(char *id)
{
	MgVideoFileGroupInfo group;
	int ret = 0;

	if (!VideoProfilerIsMagicGateAvailable())
		return VIDEO_PROFILER_ERROR_NOT_SUPPORTED;
	if (id == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (!VideoProfilerFileIsMemoryCardPresent())
		return VIDEO_PROFILER_ERROR_NO_DEVICE;

	int handle = SceMgVideo_C62CA5A7(0, 0, 0);
	if (handle >= 0) {
		int err = SceMgVideo_18D553EB(handle, &group, sizeof(group));
		if (err >= 0) {
			sce_paf_memset(id, 0, sizeof(group.identity) * 2 + 1);
			const SceUInt8 *byte = reinterpret_cast<const SceUInt8 *>(&group.identity);
			for (SceUInt32 i = 0; i < sizeof(group.identity); i++, byte++, id += 2) {
				int high = *byte >> 4;
				int low = *byte & 0xF;
				id[0] = high <= 9 ? high + '0' : high + 'A' - 10;
				id[1] = low <= 9 ? low + '0' : low + 'A' - 10;
			}
		} else {
			ret = VideoProfilerConvertMgVideoError(err);
		}
	} else {
		ret = VideoProfilerConvertMgVideoError(handle);
	}
	if (handle >= 0)
		SceMgVideo_D6EE7B53(handle);
	return ret;
}

/* an "empr0:" path made over another drive */
int VideoProfilerChangeEmprDrive(const char *path, const char *drive, char **made)
{
	const char *found = sce_paf_private_strtok(path, "empr0:");
	if (found == NULL || found != path)
		return VIDEO_PROFILER_ERROR_TOO_LARGE;

	VideoProfilerPath emprPath(path);
	return emprPath.MakePath(drive, NULL, made);
}

int VideoProfilerConvertMgvResult(int result)
{
	int ret;
	switch (result) {
	case VIDEO_PROFILER_MGV_OK:
	case VIDEO_PROFILER_MGV_NOT_PENDING:
	case VIDEO_PROFILER_MGV_UPDATE_ERROR:
	case 19:
		ret = 0;
		break;
	case VIDEO_PROFILER_MGV_NOT_OPENED:
		ret = VIDEO_PROFILER_ERROR_NOT_READY;
		break;
	case VIDEO_PROFILER_MGV_READ_ERROR:
	case VIDEO_PROFILER_MGV_WRITE_ERROR:
		ret = VIDEO_PROFILER_ERROR_INTERNAL;
		break;
	case VIDEO_PROFILER_MGV_NO_MEMORY:
		ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
		break;
	case VIDEO_PROFILER_MGV_DRIVER_ERROR:
	case VIDEO_PROFILER_MGV_MEDIA_ERROR:
	case 9:
	case VIDEO_PROFILER_MGV_LICENSE_ERROR:
	case VIDEO_PROFILER_MGV_SAVE_ERROR:
	case 12:
	case 13:
	case 14:
	case 16:
		ret = VIDEO_PROFILER_ERROR_LICENSE;
		break;
	case 15:
		ret = VIDEO_PROFILER_ERROR_CLOCK_REQUIRED;
		break;
	default:
		ret = VIDEO_PROFILER_ERROR_FAILED;
		break;
	}
	return ret;
}
