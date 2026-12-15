/*
 * The kinds of video path, each with the files kept beside its videos, and the layouts of
 * the recorders' folders (MPE_ROOT, MP_ROOT).
 */
#include <std/ctype.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

#include "videoprofiler_error.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_path.h"

/* sce_paf_look_ctype_table's bits */
#define CTYPE_UPPER	0x01
#define CTYPE_LOWER	0x02
#define CTYPE_DIGIT	0x04
#define CTYPE_ALNUM	(CTYPE_UPPER | CTYPE_LOWER | CTYPE_DIGIT)

const char *const VideoProfilerTpgPath::s_sidecarExtensions[] = {
	"TPG", "TSQ", "TEP", "ETH", "MTD", "ESB", "RSM", "M4T", NULL
};

VideoProfilerTpgPath::VideoProfilerTpgPath(const char *path) : VideoProfilerPath(path)
{
}

const char *const VideoProfilerJpgPath::s_sidecarExtensions[] = { "JPG", "THM", "M4T", NULL };

VideoProfilerJpgPath::VideoProfilerJpgPath(const char *path) : VideoProfilerPath(path)
{
}

const char *const VideoProfilerMpePath::s_sidecarExtensions[] = {
	"MGL", "$GL", "RSM", "SRT", "M4T", NULL
};

void VideoProfilerMpePath::Parse()
{
	ClearInfo();
	if (m_state <= 0)
		return;
	m_state = 0;

	const char *root = sce_paf_private_strtok(m_path, "MPE_ROOT");
	if (root == NULL)
		return;
	SceSize size = root - m_path + 1;
	if (size > VIDEO_PROFILER_PATH_MAX)
		return;
	m_rootPath = (char *)_ZnajPN3paf6memory13HeapAllocatorE(size, VideoProfilerGetHeap());
	sce_paf_strncpy(m_rootPath, m_path, size);
	m_rootPath[size - 1] = '\0';

	if (m_directoryCount != 2)
		return;
	if (sce_paf_strncmp(m_directories[0], "MPE_ROOT", 8) != 0)
		return;

	char number[4];
	sce_paf_strncpy(number, m_directories[1], 4);
	number[3] = '\0';
	int folder = sce_paf_atoi(number);
	if (folder < 100 || folder > 131)
		return;

	const char *folderName = m_directories[1];
	char model = folderName[3];
	switch (model) {
	case 'A':
	case 'M':
		break;
	default:
		return;
	}
	const char *suffix = folderName + 4;
	if (sce_paf_strncasecmp(suffix, "EV01", 5) != 0)
		return;
	if (m_name[0] != 'M' || m_name[1] != 'A')
		return;
	char expected = 'A';
	if (m_directories[1][3] == 'M')
		expected = '4';
	if (expected != m_name[1])
		return;

	char kind = m_name[2];
	if (kind != 'V' && kind != 'S' && kind != 'Q')
		return;
	char c = m_name[3];
	if ((sce_paf_look_ctype_table(c) & CTYPE_ALNUM) == 0 && c != '_')
		return;
	if ((sce_paf_look_ctype_table(m_name[4]) & CTYPE_DIGIT) == 0)
		return;
	int file = sce_paf_atoi(m_name + 5);
	if (file <= 0 || file > 999)
		return;
	if (sce_paf_strncasecmp(m_extension, "MGV", 3) != 0)
		return;

	m_folderNumber = folder;
	m_folderName[0] = model;
	sce_paf_strncpy(&m_folderName[1], suffix, 5);
	m_folderName[5] = '\0';
	sce_paf_strncpy(m_namePrefix, m_name, 6);
	m_namePrefix[5] = '\0';
	m_fileNumber = file;
	m_state = VIDEO_PROFILER_PATH_VALID;
}

VideoProfilerMpePath::VideoProfilerMpePath(const char *path)
	: VideoProfilerPath(path), m_fileNumber(-1), m_folderNumber(-1), m_rootPath(NULL)
{
	Parse();
}

void VideoProfilerMpePath::ClearInfo()
{
	sce_paf_memset(m_folderName, 0, sizeof(m_folderName));
	sce_paf_memset(m_namePrefix, 0, sizeof(m_namePrefix));
}

VideoProfilerMpePath::~VideoProfilerMpePath()
{
	ClearInfo();
	m_fileNumber = -1;
	m_folderNumber = -1;
	if (m_rootPath != NULL) {
		delete[] m_rootPath;
		m_rootPath = NULL;
	}
}

int VideoProfilerMpePath::GetMglPath(char *path)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	char *made = NULL;
	int ret = MakePath(NULL, "MGL", &made);
	if (ret == 0)
		sce_paf_strncpy(path, made, 0x2F);
	if (made != NULL)
		delete[] made;
	return ret;
}

int VideoProfilerMpePath::GetGlPath(char *path)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	char *made = NULL;
	int ret = MakePath(NULL, "$GL", &made);
	if (ret == 0)
		sce_paf_strncpy(path, made, 0x2F);
	if (made != NULL)
		delete[] made;
	return ret;
}

int VideoProfilerMpePath::GetListPath(char *path, char index)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	sce_paf_snprintf(path, 0x2F, "%s:%s/%s/MLST%03d%1X.MSF", m_drive, m_directories[0],
			 m_directories[1], m_folderNumber, index);
	return 0;
}

int VideoProfilerMpePath::GetPreviousListPath(char *path)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (m_previousListIndex < 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	sce_paf_snprintf(path, 0x2F, "%s:%s/%s/MLST%03d%1X.MSF", m_drive, m_directories[0],
			 m_directories[1], m_folderNumber, m_previousListIndex);
	return 0;
}

int VideoProfilerMpePath::GetCurrentListPath(char *path)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	sce_paf_snprintf(path, 0x2F, "%s:%s/%s/MLST%03d%1X.MSF", m_drive, m_directories[0],
			 m_directories[1], m_folderNumber, m_listIndex);
	return 0;
}

/* moves to the next of the sixteen lists, after the last the first */
int VideoProfilerMpePath::GetNextListPath(char *path)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;

	signed char next = 0;
	m_previousListIndex = m_listIndex;
	if (m_listIndex != 15)
		next = m_listIndex + 1;
	m_listIndex = next;
	sce_paf_snprintf(path, 0x2F, "%s:%s/%s/MLST%03d%1X.MSF", m_drive, m_directories[0],
			 m_directories[1], m_folderNumber, next);
	return 0;
}

int VideoProfilerMpePath::GetMsfPath(char *path, SceUInt32 number)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	sce_paf_snprintf(path, 0x2F, "%s:/%s/%08X.MSF", m_drive, m_directories[0], number);
	return 0;
}

int VideoProfilerMpePath::GetSecondaryMsfPath(char *path)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	sce_paf_snprintf(path, 0x2F, "%s:/%s/%08X.MSF", m_drive, m_directories[0],
			 m_secondaryMsf);
	return 0;
}

int VideoProfilerMpePath::GetPrimaryMsfPath(char *path)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	sce_paf_snprintf(path, 0x2F, "%s:/%s/%08X.MSF", m_drive, m_directories[0], m_primaryMsf);
	return 0;
}

/* -1 for none */
int VideoProfilerMpePath::SetListIndex(char index)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (index != -1 && (index < 0 || index > 15))
		return VIDEO_PROFILER_ERROR_NOT_READY;
	m_listIndex = index;
	return 0;
}

int VideoProfilerMpePath::SetPrimaryMsf(int number)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (number < 0)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	m_primaryMsf = number;
	return 0;
}

int VideoProfilerMpePath::SetSecondaryMsf(int number)
{
	if (m_state <= 0)
		return VIDEO_PROFILER_ERROR_NOT_READY;
	if (number < 0)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	m_secondaryMsf = number;
	return 0;
}

int VideoProfilerMpePath::GetListIndex()
{
	return m_listIndex;
}

int VideoProfilerMpePath::GetPrimaryMsf()
{
	return m_primaryMsf;
}

int VideoProfilerMpePath::GetSecondaryMsf()
{
	return m_secondaryMsf;
}

const char *const VideoProfilerM4tPath::s_sidecarExtensions[] = { "M4T", NULL };

VideoProfilerM4tPath::VideoProfilerM4tPath(const char *path) : VideoProfilerPath(path)
{
}

const char *const VideoProfilerSrtPath::s_sidecarExtensions[] = {
	"JPG", "THM", "RSM", "SRT", "M4T", NULL
};

VideoProfilerSrtPath::VideoProfilerSrtPath(const char *path) : VideoProfilerPath(path)
{
}

const char *const VideoProfilerMpPath::s_sidecarExtensions[] = {
	"THM", "RSM", "SRT", "M4T", NULL
};

void VideoProfilerMpPath::Parse()
{
	ClearInfo();
	if (m_state != VIDEO_PROFILER_PATH_VALID)
		return;
	m_state = 0;
	if (m_directoryCount != 2)
		return;
	if (sce_paf_strncmp(m_directories[0], "MP_ROOT", 7) != 0)
		return;

	char number[4];
	sce_paf_strncpy(number, m_directories[1], 4);
	number[3] = '\0';
	int folder = sce_paf_atoi(number);
	if (folder < 100 || folder > 999)
		return;

	const char *folderName = m_directories[1];
	char model = folderName[3];
	switch (model) {
	case 'A':
	case 'M':
		break;
	default:
		return;
	}
	const char *suffix = folderName + 4;
	if (sce_paf_strncasecmp(suffix, "NV01", 5) != 0)
		return;
	if (m_name[0] != 'M')
		return;
	char series = m_name[1];
	switch (series) {
	case '4':
	case 'A':
		break;
	default:
		return;
	}
	char expected = 'A';
	if (m_directories[1][3] == 'M')
		expected = '4';
	if (expected != series)
		return;

	char kind = m_name[2];
	if (series == '4') {
		if (kind != 'V')
			return;
	} else if (kind != 'V' && kind != 'S' && kind != 'Q') {
		return;
	}
	char c = m_name[3];
	if ((sce_paf_look_ctype_table(c) & CTYPE_ALNUM) == 0 && c != '_')
		return;
	if ((sce_paf_look_ctype_table(m_name[4]) & CTYPE_DIGIT) == 0)
		return;
	int file = sce_paf_atoi(m_name + 5);
	if (file <= 0 || file > 999)
		return;
	if (sce_paf_strncasecmp(m_extension, "MP4", 3) != 0)
		return;

	m_folderNumber = folder;
	m_folderName[0] = model;
	sce_paf_strncpy(&m_folderName[1], suffix, 5);
	m_folderName[5] = '\0';
	sce_paf_strncpy(m_namePrefix, m_name, 6);
	m_namePrefix[5] = '\0';
	m_fileNumber = file;
	m_state = VIDEO_PROFILER_PATH_VALID;
}

VideoProfilerMpPath::VideoProfilerMpPath(const char *path)
	: VideoProfilerPath(path), m_fileNumber(-1), m_folderNumber(-1)
{
	Parse();
}

void VideoProfilerMpPath::ClearInfo()
{
	sce_paf_memset(m_folderName, 0, sizeof(m_folderName));
	sce_paf_memset(m_namePrefix, 0, sizeof(m_namePrefix));
}

VideoProfilerMpPath::~VideoProfilerMpPath()
{
	ClearInfo();
}
