/*
 * Paths of video files: "drive:/dir/.../name.ext" split into its parts.
 */
#include <std/ctype.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

#include "videoprofiler_error.h"
#include "videoprofiler_file.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_path.h"

const char *const VideoProfilerPath::s_drives[] = {
	"ux0:", "empr0:", "lm", "mtp0:", "cache0:", "photo0:", "video0:", NULL
};

const char *const VideoProfilerPath::s_sidecarExtensions[] = { NULL };

int VideoProfilerPath::Clear()
{
	if (m_path != NULL) {
		delete[] m_path;
		m_path = NULL;
	}
	if (m_fullPath != NULL) {
		delete[] m_fullPath;
		m_fullPath = NULL;
	}
	if (m_normalized != NULL) {
		delete[] m_normalized;
		m_normalized = NULL;
	}
	if (m_directory != NULL) {
		delete[] m_directory;
		m_directory = NULL;
	}
	if (m_directories != NULL) {
		delete[] m_directories;
		m_directories = NULL;
	}
	m_drive = NULL;
	m_name = NULL;
	m_extension = NULL;
	m_state = VIDEO_PROFILER_PATH_INVALID;
	return 0;
}

/*
 * Copies path with its slashes made separators and the drive followed by two of them,
 * recording how many of the two path left out.
 */
int VideoProfilerPath::Normalize(char *path, char **normalized)
{
	for (const char *const *drive = s_drives;; drive++) {
		if (*drive == NULL)
			return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		if (sce_paf_strncmp(*drive, path, sce_paf_strlen(*drive)) == 0)
			break;
	}

	SceSize length = sce_paf_strlen(path);
	if (length > VIDEO_PROFILER_PATH_MAX)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	for (SceSize i = 0; i < length; i++) {
		if (path[i] == '/' || path[i] == '\\')
			path[i] = m_separator;
	}

	char *colon = sce_paf_strchr(path, m_driveSeparator);
	if (colon == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	char *rest = colon + 1;
	char *next = rest;
	char c = *next;
	int slashes = 0;
	do {
		if (c != m_separator || c == '\0')
			break;
		slashes++;
		c = *++next;
	} while (slashes < 3);
	if (c == '\0')
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	if (rest != path) {
		switch (slashes) {
		case 0:
			m_omittedSlashes = 2;
			break;
		case 1:
			m_omittedSlashes = 1;
			break;
		case 2:
			m_omittedSlashes = 0;
			break;
		default:
			return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		}
	}

	int size = length + m_omittedSlashes + 1;
	const char *tail = rest + slashes;
	*normalized = (char *)_ZnajPN3paf6memory13HeapAllocatorE(size, VideoProfilerGetHeap());
	if (*normalized == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;

	int driveLength = 0;
	if (path < rest)
		driveLength = rest - path - 1;
	sce_paf_strncpy(*normalized, path, driveLength);
	(*normalized)[driveLength] = m_driveSeparator;
	(*normalized)[driveLength + 1] = m_separator;
	(*normalized)[driveLength + 2] = m_separator;
	sce_paf_strncpy(*normalized + driveLength + 3, tail, size - driveLength - 4);
	(*normalized)[size - 1] = '\0';
	return 0;
}

/* splits m_normalized into drive, directories, name and extension */
inline int VideoProfilerPath::Split()
{
	int length = sce_paf_strlen(m_normalized);
	char *start = m_normalized;
	char *end = start + length;
	char *next = start;
	char c = *next;
	int parent = 0;
	int colons = 0;
	int directoryCount = 0;
	char *nameStart = NULL;
	char *lastSeparator = NULL;
	char *dot = NULL;
	char *firstDirectory = NULL;
	char *extension = NULL;
	char *colon = NULL;

	if (c == '\0')
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	do {
		if (next >= end)
			break;
		if (c == m_driveSeparator) {
			if (++colons == 1) {
				int run = 0;

				colon = next;
				while (next < end && next[1] == m_separator) {
					next++;
					run++;
				}
				if (run >= 3)
					return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
				firstDirectory = next + 1;
				nameStart = next + 1;
			}
		} else if (c == m_separator) {
			int run = 0;

			directoryCount++;
			while (next < end && next[1] == m_separator) {
				next++;
				run++;
			}
			if (run >= 3)
				return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
			lastSeparator = next;
			nameStart = next + 1;
		} else if (c == m_extensionSeparator) {
			if (next[1] == m_extensionSeparator && next[2] == m_separator)
				parent = 1;
			dot = next;
			extension = next + 1;
		}
		c = *++next;
	} while (c != '\0');

	if (colons != 1)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (directoryCount > VIDEO_PROFILER_PATH_MAX_DEPTH || parent == 1)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (extension != NULL && extension <= lastSeparator) {
		extension = NULL;
		dot = NULL;
	}

	m_drive = m_normalized != colon ? start : NULL;
	if (colon != NULL)
		*colon = '\0';
	if (m_directories != NULL) {
		delete[] m_directories;
		m_directories = NULL;
	}
	m_directoryCount = directoryCount;
	if (directoryCount > 0) {
		m_directories = (char **)_ZnajPN3paf6memory13HeapAllocatorE(directoryCount * sizeof(char *),
							     VideoProfilerGetHeap());
		if (m_directories == NULL)
			return VIDEO_PROFILER_ERROR_NO_MEMORY;

		int total = 0;
		char *directory = firstDirectory;
		int i = 0;
		do {
			m_directories[i] = directory;

			char *separator = sce_paf_strchr(directory, m_separator);
			if (separator != NULL) {
				int run = 0;

				*separator = '\0';
				char *limit = m_normalized + length;
				while (separator < limit && separator[1] == m_separator) {
					separator++;
					run++;
				}
				if (run >= 3)
					return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
				total += sce_paf_strlen(m_directories[i]);
				directory = separator + 1;
			}
			i++;
		} while (i < directoryCount);

		if (m_directory != NULL) {
			delete[] m_directory;
			m_directory = NULL;
		}
		int size = directoryCount + total + 1;
		if (size > VIDEO_PROFILER_PATH_MAX)
			return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		m_directory = (char *)_ZnajPN3paf6memory13HeapAllocatorE(size, VideoProfilerGetHeap());
		if (m_directory == NULL)
			return VIDEO_PROFILER_ERROR_NO_MEMORY;
		sce_paf_memset(m_directory, 0, size);
		for (int i = 0; i < directoryCount; i++) {
			const char *name = m_directories[i];

			sce_paf_strncat(m_directory, name, sce_paf_strlen(name));
			sce_paf_strncat(m_directory, &m_separator, 1);
		}
		m_directory[size - 1] = '\0';
	}

	m_name = NULL;
	m_extension = NULL;
	if (nameStart == dot) {
		/* ".name": all name */
		if (extension != NULL)
			m_name = nameStart;
	} else {
		if (nameStart == end)
			return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		m_name = nameStart;
		if (dot != NULL)
			*dot = '\0';
		m_extension = extension;
	}
	m_state = VIDEO_PROFILER_PATH_VALID;
	return 0;
}

void VideoProfilerPath::Set(const char *path)
{
	m_state = 0;
	if (path == NULL)
		return;

	SceSize size = sce_paf_strlen(path) + 1;
	if (size > VIDEO_PROFILER_PATH_MAX)
		return;
	if (m_path != NULL) {
		delete[] m_path;
		m_path = NULL;
	}
	m_path = (char *)_ZnajPN3paf6memory13HeapAllocatorE(size, VideoProfilerGetHeap());
	if (m_path == NULL)
		return;
	sce_paf_strncpy(m_path, path, size);
	m_path[size - 1] = '\0';
	if (m_normalized != NULL) {
		delete[] m_normalized;
		m_normalized = NULL;
	}
	if (Normalize(m_path, &m_normalized) == 0)
		Split();

	if (m_state != VIDEO_PROFILER_PATH_VALID)
		Clear();
}

VideoProfilerPath::VideoProfilerPath(const char *path)
	: m_path(NULL), m_fullPath(NULL), m_normalized(NULL), m_drive(NULL), m_directory(NULL),
	  m_directories(NULL), m_name(NULL), m_extension(NULL), m_driveSeparator(':'),
	  m_separator('/'), m_extensionSeparator('.'), m_directoryCount(-1),
	  m_state(VIDEO_PROFILER_PATH_INVALID), m_omittedSlashes(0)
{
	Set(path);
}

VideoProfilerPath::~VideoProfilerPath()
{
	Clear();
}

const char *VideoProfilerPath::GetPath()
{
	if (m_state != VIDEO_PROFILER_PATH_VALID)
		return NULL;
	if (m_fullPath == NULL && MakePath(NULL, NULL, &m_fullPath) != 0)
		return NULL;
	return m_fullPath;
}

const char *VideoProfilerPath::GetDrive()
{
	if (m_state == VIDEO_PROFILER_PATH_VALID)
		return m_drive;
	return NULL;
}

const char *VideoProfilerPath::GetDirectory()
{
	if (m_state == VIDEO_PROFILER_PATH_VALID)
		return m_directory;
	return NULL;
}

/* the index'th directory, from 1 */
const char *VideoProfilerPath::GetDirectoryAt(int index)
{
	if (m_state != VIDEO_PROFILER_PATH_VALID)
		return NULL;
	if (index <= 0 || m_directoryCount < index)
		return NULL;
	if (m_directories == NULL)
		return NULL;
	return m_directories[index - 1];
}

const char *VideoProfilerPath::GetName()
{
	if (m_state == VIDEO_PROFILER_PATH_VALID)
		return m_name;
	return NULL;
}

const char *VideoProfilerPath::GetExtension()
{
	if (m_state == VIDEO_PROFILER_PATH_VALID)
		return m_extension;
	return NULL;
}

int VideoProfilerPath::GetDirectoryCount()
{
	if (m_state == VIDEO_PROFILER_PATH_VALID)
		return m_directoryCount;
	return 0;
}

int VideoProfilerPath::CheckState()
{
	if (m_state == VIDEO_PROFILER_PATH_VALID)
		return 0;
	return VIDEO_PROFILER_ERROR_FAILED;
}

/* the path again, with drive and extension replaced unless NULL; *path is new[]ed */
int VideoProfilerPath::MakePath(const char *drive, const char *extension, char **path)
{
	if (m_state != VIDEO_PROFILER_PATH_VALID)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (path == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	if (drive == NULL)
		drive = GetDrive();
	if (extension == NULL)
		extension = GetExtension();
	const char *directory = GetDirectory();
	const char *name = GetName();

	int driveLength = 1;
	if (drive != NULL)
		driveLength = sce_paf_strlen(drive) - m_omittedSlashes + 3;
	int directoryLength = 0;
	if (directory != NULL)
		directoryLength = sce_paf_strlen(directory) + 1;
	int nameLength = 0;
	if (name != NULL)
		nameLength = sce_paf_strlen(name);
	int extensionLength = 0;
	if (extension != NULL)
		extensionLength = sce_paf_strlen(extension) + 1;

	int size = driveLength + directoryLength + nameLength + extensionLength + 1;
	if (size > VIDEO_PROFILER_PATH_MAX)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	*path = (char *)_ZnajPN3paf6memory13HeapAllocatorE(size, VideoProfilerGetHeap());
	if (*path == NULL)
		return VIDEO_PROFILER_ERROR_NO_MEMORY;
	sce_paf_memset(*path, 0, size);

	if (drive != NULL) {
		int length = sce_paf_strlen(drive);

		sce_paf_strncat(*path, drive, length);
		char *end = *path + length;
		switch (m_omittedSlashes) {
		case 0:
			sce_paf_snprintf(end, 4, "%c%c%c", m_driveSeparator, m_separator, m_separator);
			break;
		case 1:
			sce_paf_snprintf(end, 3, "%c%c", m_driveSeparator, m_separator);
			break;
		case 2:
			sce_paf_snprintf(end, 2, "%c", m_driveSeparator);
			break;
		}
	} else if (directory != NULL || name != NULL) {
		sce_paf_snprintf(*path, 2, "%c", m_separator);
	}
	if (directory != NULL)
		sce_paf_strncat(*path, directory, sce_paf_strlen(directory));
	if (name != NULL)
		sce_paf_strncat(*path, name, sce_paf_strlen(name));
	if (extension != NULL) {
		sce_paf_strncat(*path, &m_extensionSeparator, 1);
		sce_paf_strncat(*path, extension, sce_paf_strlen(extension));
	}
	(*path)[size - 1] = '\0';
	return 0;
}

bool VideoProfilerPath::Exists()
{
	VideoProfilerFileStat stat;

	if (g_videoProfilerFileGetstat(GetPath(), &stat) != 0)
		return false;
	return true;
}
