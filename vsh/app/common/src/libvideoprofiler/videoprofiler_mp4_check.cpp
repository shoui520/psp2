/*
 * A scan of an MP4 file's top-level box headers: whether it starts with ftyp, and whether its
 * moov comes before its mdat.
 */
#include <std/string.h>

#include "videoprofiler_byte_order.h"
#include "videoprofiler_error.h"
#include "videoprofiler_file.h"
#include "videoprofiler_mp4_check.h"

/* what the scan has seen */
#define MP4_SCAN_FTYP		0x00000002
#define MP4_SCAN_MOOV		0x00000004
#define MP4_SCAN_MFRA		0x00000010
#define MP4_SCAN_MDAT		0x00000020
#define MP4_SCAN_MOOF		0x00000040
#define MP4_SCAN_INVALID	0x80000000

int VideoProfilerScanMp4(const char *path, SceUInt64 fileSize, SceUInt64,
			 VideoProfilerMp4Scan *scan)
{
	if (path == NULL || scan == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	paf::File *file = NULL;
	int ret = g_videoProfilerFileHooks.open(path, "r", &file);
	if (ret != 0)
		return ret;

	SceUInt64 offset = 0;
	int found = 0;
	for (SceUInt64 next = 8;; next = offset + 8) {
		struct {
			char size[4];
			char type[4];
		} header;
		int readSize;

		if (next > fileSize) {
			ret = 0;
			break;
		}
		ret = g_videoProfilerFileHooks.read(file, &header, sizeof(header), &readSize);
		if (ret != 0) {
			if (readSize == 0)
				ret = 0;
			break;
		}
		if (readSize < 8)
			break;
		offset += readSize;

		if (sce_paf_strncmp(header.type, "ftyp", 4) == 0) {
			if (found != 0) {
				found |= MP4_SCAN_INVALID;
				break;
			}
			found |= MP4_SCAN_FTYP;
		}
		if (found == 0) {
			found |= MP4_SCAN_INVALID;
			break;
		}

		SceUInt32 size = 0;
		VideoProfilerReverseBytes(&size, header.size, 4);
		SceUInt64 boxSize = size;
		SceUInt64 bodySize = boxSize - 8;
		if (boxSize == 1) {
			if (offset + 8 > fileSize) {
				ret = 0;
				break;
			}
			ret = g_videoProfilerFileHooks.read(file, &boxSize, sizeof(boxSize), &readSize);
			if (ret != 0)
				break;
			offset += readSize;
			if (offset > fileSize)
				break;
			boxSize = boxSize << 32 | boxSize >> 32;
			bodySize = size - 16;
		} else if (boxSize == 0) {
			break;
		}

		if (sce_paf_strncmp(header.type, "mdat", 4) == 0) {
			found |= MP4_SCAN_MDAT;
			if ((found & MP4_SCAN_MOOV) == 0)
				break;
		} else if (sce_paf_strncmp(header.type, "moov", 4) == 0) {
			scan->moovSize = boxSize;
			found |= MP4_SCAN_MOOV;
		} else if (sce_paf_strncmp(header.type, "mfra", 4) == 0) {
			found |= MP4_SCAN_MFRA;
		} else if (sce_paf_strncmp(header.type, "moof", 4) == 0) {
			found |= MP4_SCAN_MOOF;
			break;
		}

		offset += bodySize;
		if (offset > fileSize) {
			ret = 0;
			break;
		}
		SceInt64 position;
		ret = g_videoProfilerFileHooks.seek(file, bodySize, VIDEO_PROFILER_SEEK_CUR, &position);
		if (ret != 0)
			break;
	}
	g_videoProfilerFileHooks.close(file);
	if (ret != 0)
		return ret;

	if (found & MP4_SCAN_INVALID)
		scan->layout = VIDEO_PROFILER_MP4_LAYOUT_INVALID;
	else if (found == 0)
		scan->layout = VIDEO_PROFILER_MP4_LAYOUT_NONE;
	else if (found & MP4_SCAN_MDAT) {
		if (found & MP4_SCAN_MOOV)
			scan->layout = VIDEO_PROFILER_MP4_LAYOUT_MOOV_FIRST;
		else
			scan->layout = VIDEO_PROFILER_MP4_LAYOUT_MDAT_FIRST;
	} else {
		scan->layout = VIDEO_PROFILER_MP4_LAYOUT_NONE;
	}
	return 0;
}

int VideoProfilerGetMp4Layout(const char *path, SceUInt64 fileSize, SceUInt64 reserved,
			      int *layout)
{
	VideoProfilerMp4Scan scan;

	int ret = VideoProfilerScanMp4(path, fileSize, reserved, &scan);
	if (ret == 0)
		*layout = scan.layout;
	return ret;
}

int SceVideoProfiler_7CA0C5D0(void *first, void *second, void *third)
{
	if (first != NULL && second != NULL && third != NULL)
		return 0;
	return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
}
