/*
 * ScePhotoExport lightweight performance timer (recording per-stage microsecond deltas).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <libkernel/libkernel.h>
#include "photo_export.h"

PhotoExportPerfTimer::PhotoExportPerfTimer(const char *name)
	: m_name(name),
	  m_startTime(0),
	  m_endTime(0),
	  m_lastMarkTime(0)
{
	sce_paf_memset(m_laps, 0, sizeof(m_laps));
}

PhotoExportPerfTimer::~PhotoExportPerfTimer()
{
}

void PhotoExportPerfTimer::Start()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	m_startTime = now;
	m_lastMarkTime = now;
}

void PhotoExportPerfTimer::End()
{
	m_endTime = sceKernelGetProcessTimeWide();
}

void PhotoExportPerfTimer::Mark(uint32_t slot)
{
	if (slot < 10) {
		SceUInt64 now = sceKernelGetProcessTimeWide();
		m_laps[slot] = now - m_lastMarkTime;
		m_lastMarkTime = now;
	}
}

void PhotoExportPerfTimer::Print()
{
}
