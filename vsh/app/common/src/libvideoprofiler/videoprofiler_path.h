/*
 * Paths of video files: "drive:/dir/.../name.ext" split into its parts, and the layouts of
 * the recorders' folders (MPE_ROOT, MP_ROOT) with the files kept beside each video.
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_PATH_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_PATH_H

#include <scetypes.h>

#define VIDEO_PROFILER_PATH_MAX		1024
#define VIDEO_PROFILER_PATH_MAX_DEPTH	6

/* the state a path is in after Set */
#define VIDEO_PROFILER_PATH_INVALID	-1
#define VIDEO_PROFILER_PATH_VALID	1

class VideoProfilerPathBase {
public:
	virtual ~VideoProfilerPathBase() {}
	virtual const char *GetPath() = 0;
	virtual const char *GetDrive() = 0;
	virtual const char *GetDirectory() = 0;
	virtual const char *GetDirectoryAt(int index) = 0;
	virtual const char *GetName() = 0;
	virtual const char *GetExtension() = 0;
	virtual int GetFolderNumber() = 0;
	virtual int GetFileNumber() = 0;
	virtual int GetDirectoryCount() = 0;
	virtual int CheckState() = 0;
	virtual int MakePath(const char *drive, const char *extension, char **path) = 0;
	virtual const char *const *GetSidecarExtensions() = 0;
	virtual int GetState() = 0;
};

class VideoProfilerPath : public VideoProfilerPathBase {
public:
	VideoProfilerPath(const char *path);
	virtual ~VideoProfilerPath();
	virtual const char *GetPath();
	virtual const char *GetDrive();
	virtual const char *GetDirectory();
	virtual const char *GetDirectoryAt(int index);
	virtual const char *GetName();
	virtual const char *GetExtension();
	virtual int GetFolderNumber() { return -1; }
	virtual int GetFileNumber() { return -1; }
	virtual int GetDirectoryCount();
	virtual int CheckState();
	virtual int MakePath(const char *drive, const char *extension, char **path);
	virtual const char *const *GetSidecarExtensions() { return s_sidecarExtensions; }
	virtual int GetState() { return m_state; }

	int Clear();
	int Normalize(char *path, char **normalized);
	void Set(const char *path);
	bool Exists();

	static const char *const s_drives[];
	static const char *const s_sidecarExtensions[];

protected:
	int Split();

	char *m_path;			/* as given */
	char *m_fullPath;		/* built back by GetPath */
	char *m_normalized;		/* with "://" after the drive; split in place */
	char *m_drive;
	char *m_directory;		/* the directories, each ending in a separator */
	char **m_directories;
	char *m_name;
	char *m_extension;
	char m_driveSeparator;
	char m_separator;
	char m_extensionSeparator;
	int m_directoryCount;
	int m_state;
	int m_omittedSlashes;		/* how many of "//" the drive was written without */
};

class VideoProfilerTpgPath : public VideoProfilerPath {
public:
	VideoProfilerTpgPath(const char *path);
	virtual ~VideoProfilerTpgPath() {}
	virtual const char *const *GetSidecarExtensions() { return s_sidecarExtensions; }

	static const char *const s_sidecarExtensions[];
};

class VideoProfilerJpgPath : public VideoProfilerPath {
public:
	VideoProfilerJpgPath(const char *path);
	virtual ~VideoProfilerJpgPath() {}
	virtual const char *const *GetSidecarExtensions() { return s_sidecarExtensions; }

	static const char *const s_sidecarExtensions[];
};

/* MPE_ROOT/<folder><model>EV01/MA<kind>??<file>.MGV, with MLST lists and MSF files */
class VideoProfilerMpePath : public VideoProfilerPath {
public:
	VideoProfilerMpePath(const char *path);
	virtual ~VideoProfilerMpePath();
	virtual int GetFolderNumber() { return m_folderNumber; }
	virtual int GetFileNumber() { return m_fileNumber; }
	virtual const char *const *GetSidecarExtensions() { return s_sidecarExtensions; }

	void Parse();
	void ClearInfo();
	int GetMglPath(char *path);
	int GetGlPath(char *path);
	int GetListPath(char *path, char index);
	int GetPreviousListPath(char *path);
	int GetCurrentListPath(char *path);
	int GetNextListPath(char *path);
	int GetMsfPath(char *path, SceUInt32 number);
	int GetSecondaryMsfPath(char *path);
	int GetPrimaryMsfPath(char *path);
	int SetListIndex(char index);
	int SetPrimaryMsf(int number);
	int SetSecondaryMsf(int number);
	int GetListIndex();
	int GetPrimaryMsf();
	int GetSecondaryMsf();

	static const char *const s_sidecarExtensions[];

private:
	int m_fileNumber;
	int m_folderNumber;
	char m_folderName[6];		/* the model letter and "EV01" */
	char m_namePrefix[6];
	char *m_rootPath;		/* up to and including "MPE_ROOT" */
	signed char m_listIndex;	/* 0..15, the MLST file in use */
	signed char m_previousListIndex;
	int m_primaryMsf;
	int m_secondaryMsf;
};

class VideoProfilerM4tPath : public VideoProfilerPath {
public:
	VideoProfilerM4tPath(const char *path);
	virtual ~VideoProfilerM4tPath() {}
	virtual const char *const *GetSidecarExtensions() { return s_sidecarExtensions; }

	static const char *const s_sidecarExtensions[];
};

class VideoProfilerSrtPath : public VideoProfilerPath {
public:
	VideoProfilerSrtPath(const char *path);
	virtual ~VideoProfilerSrtPath() {}
	virtual const char *const *GetSidecarExtensions() { return s_sidecarExtensions; }

	static const char *const s_sidecarExtensions[];
};

/* MP_ROOT/<folder><model>NV01/M<A|4><kind>??<file>.MP4 */
class VideoProfilerMpPath : public VideoProfilerPath {
public:
	VideoProfilerMpPath(const char *path);
	virtual ~VideoProfilerMpPath();
	virtual int GetFolderNumber() { return m_folderNumber; }
	virtual int GetFileNumber() { return m_fileNumber; }
	virtual const char *const *GetSidecarExtensions() { return s_sidecarExtensions; }

	void Parse();
	void ClearInfo();

	static const char *const s_sidecarExtensions[];

private:
	int m_fileNumber;
	int m_folderNumber;
	char m_folderName[6];
	char m_namePrefix[6];
};

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_PATH_H */
