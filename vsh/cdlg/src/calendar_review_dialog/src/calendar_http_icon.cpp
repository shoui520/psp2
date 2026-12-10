/*
 * Sony CalendarCore HTTP icon download result container (0x8105454c..0x81054d3a).
 */
#include "calendar_nsx_types.h"
#include "cal_core_const.h"

CalendarHttpDownloadResult::CalendarHttpDownloadResult(uint16_t calendarId,
						       const paf::string &url)
	: m_calendarId(calendarId)
	, m_url(url)
	, m_width(64)
	, m_height(64)
	, m_extraObj(NULL)
	, m_data(NULL)
	, m_size(0)
{
}

CalendarHttpDownloadResult::~CalendarHttpDownloadResult()
{
	if (m_extraObj != NULL)
		delete m_extraObj;
	if (m_data != NULL) {
		delete[] m_data;
		m_data = NULL;
		m_size = 0;
	}
}

bool CalendarHttpDownloadResult::SetBuffer(uint8_t *data, SceSize size)
{
	if (data == NULL || size == 0)
		return false;
	if (m_data != NULL)
		delete[] m_data;
	m_data = data;
	m_size = size;
	return true;
}

uint8_t *CalendarHttpDownloadResult::GetBuffer(SceSize *outSize)
{
	*outSize = m_size;
	return m_data;
}
