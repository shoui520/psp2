#define WP_TOUCH_SYS_IMPL
#define WP_NO_STATIC_SINGLETONS
#include "touch_sys.h"

TouchSys g_touchSys;

#include <math.h>
#include <string.h>

#include "sh_heap.h"
#include "sh_log.h"

#define TOUCH_SYS_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/control/touch/src/touch_sys.cpp"
#define SCE_TOUCH_PORT_FRONT 0
#define SCE_TOUCH_PORT_BACK 1
#define SCE_TOUCH_SAMPLING_STATE_START 1

void TouchPanel::updateTouchBuf()
{
	if (m_touch_buf_num != 0) {
		for (unsigned int i = 0; i < m_touch_buf_num; i++) {
			TouchSlot *slot = &m_touch_buf[i];
			bool found = false;
			for (unsigned int reportIndex = 0; reportIndex < m_touch_data.reportNum; reportIndex++) {
				if ((int)m_touch_data.report[reportIndex].id == (int)slot->m_id) {
					slot->m_frame_count++;
					int dx = (int)m_touch_data.report[reportIndex].x - (int)slot->m_x;
					slot->m_x = m_touch_data.report[reportIndex].x;
					slot->m_dx = dx;
					slot->m_force = m_touch_data.report[reportIndex].force;
					int dy = (int)m_touch_data.report[reportIndex].y - (int)slot->m_y;
					slot->m_y = m_touch_data.report[reportIndex].y;
					slot->m_dy = dy;
					found = true;
					break;
				}
			}
			if (found)
				continue;
			slot->m_last_frame = m_frame_no;
			m_history[m_history_pos++] = *slot;
			if ((int)m_history_num > 360) {
				TouchHistoryNode *node = m_history_head;
				if (node != NULL) {
					TouchHistoryNode *prev = node->m_prev;
					TouchHistoryNode *next = node->m_next;
					if (prev != NULL && next != NULL) {
						prev->m_next = next;
						next->m_prev = prev;
					} else if (prev != NULL) {
						if (next != NULL) {
							m_history_tail = NULL;
							m_history_head = NULL;
						} else {
							prev->m_next = NULL;
							m_history_tail = prev;
						}
					} else {
						m_history_head = next;
						next->m_prev = NULL;
					}
					void *nodePtr = node;
					ShHeap::getMyHeap(nodePtr)->free(nodePtr);
					m_history_num--;
				}
			}
			ShHeap *heap = &g_wpHeaps[4].mHeap;
			TouchHistoryNode *node = NULL;
			TouchHistoryNode *allocated = (TouchHistoryNode *)heap->allocate(sizeof(TouchHistoryNode), false);
			if (allocated != NULL) {
				node = allocated;
				node->m_prev = NULL;
				node->m_next = NULL;
				node->m_slot = *slot;
			}
			if (m_history_head == NULL) {
				m_history_head = node;
				node->m_prev = NULL;
				node->m_next = NULL;
				m_history_tail = m_history_head;
			} else {
				m_history_tail->m_next = node;
				node->m_prev = m_history_tail;
				node->m_next = NULL;
				m_history_tail = node;
			}
			m_history_num++;
			if (m_touch_ids[0] == (int)i)
				m_touch_ids[0] = -1;
			else if (m_touch_ids[1] == (int)i)
				m_touch_ids[1] = -1;
			slot->m_id = -1;
			slot->m_frame_count = 0;
			m_touch_buf_num--;
		}
	}
}

void TouchPanel::addTouches()
{
	for (unsigned int reportIndex = 0; reportIndex < m_touch_data.reportNum; reportIndex++) {
		const SceTouchReport *report = &m_touch_data.report[reportIndex];
		bool found = false;
		for (unsigned int i = 0; i < m_touch_buf_num; i++) {
			if ((int)report->id == (int)m_touch_buf[i].m_id) {
				found = true;
				break;
			}
		}
		if (found)
			continue;
		if ((int)m_touch_buf_num >= 6)
			wpHeapAssert("m_touch_buf_num < 6", TOUCH_SYS_SOURCE_FILE, 227);
		TouchSlot *slot = &m_touch_buf[m_touch_buf_num];
		unsigned int slotIndex = m_touch_buf_num;
		slot->m_id = (int16_t)report->id;
		slot->m_frame_count = 0;
		slot->m_start_x = report->x;
		slot->m_x = report->x;
		slot->m_start_y = report->y;
		slot->m_y = report->y;
		slot->m_matched = 0;
		slot->m_dx = 0;
		slot->m_dy = 0;
		slot->m_force = report->force;
		if (slotIndex == 1) {
			if (m_touch_ids[0] == -1)
				m_touch_ids[0] = 1;
			else if (m_touch_ids[1] == -1)
				m_touch_ids[1] = 1;
		} else if (slotIndex == 0) {
			if (m_touch_ids[0] == -1)
				m_touch_ids[0] = 0;
			else if (m_touch_ids[1] == -1)
				m_touch_ids[1] = 0;
		}
		m_touch_buf_num = slotIndex + 1;
	}
}

TouchPanel::TouchPanel()
{
	m_history_head = NULL;
	m_history_tail = NULL;
	m_history_num = 0;
}

TouchPanel::~TouchPanel()
{
}

void TouchPanel::initialize(unsigned int port)
{
	m_port = port;
	m_enabled = true;
	m_disabled = false;
	if (sceTouchGetPanelInfo(port, &m_panel_info) < 0)
		wpHeapAssert("0 <= err", TOUCH_SYS_SOURCE_FILE, 38);
	if (sceTouchSetSamplingState(m_port, SCE_TOUCH_SAMPLING_STATE_START) < 0)
		wpHeapAssert("0 <= err", TOUCH_SYS_SOURCE_FILE, 40);
	if (sceTouchEnableTouchForce(m_port) < 0)
		wpHeapAssert("0 <= err", TOUCH_SYS_SOURCE_FILE, 45);
	for (int i = 0; i < 6; i++) {
		m_touch_buf[i].m_id = -1;
		m_touch_buf[i].m_frame_count = 0;
		m_touch_buf[i].m_last_frame = 0;
		m_touch_buf[i].m_start_x = 0;
		m_touch_buf[i].m_start_y = 0;
		m_touch_buf[i].m_x = 0;
		m_touch_buf[i].m_y = 0;
		m_touch_buf[i].m_matched = 0;
		m_touch_buf[i].m_dx = 0;
		m_touch_buf[i].m_dy = 0;
	}
	m_touch_buf_num = 0;
	memset(m_history, 0, sizeof(m_history));
	m_history_pos = 0;
	m_touch_ids[0] = -1;
	m_touch_ids[1] = -1;
	m_frame_no = 0;
}

void TouchPanel::update()
{
	if (m_enabled) {
		if (sceTouchRead(m_port, &m_touch_data, 1) <= 0)
			wpHeapAssert("0 < n_touch", TOUCH_SYS_SOURCE_FILE, 112);
		m_history_pos = 0;
		updateTouchBuf();
		if (m_touch_buf_num != 0) {
			TouchSlot tmp[6];
			memcpy(tmp, m_touch_buf, sizeof(tmp));
			unsigned int dst = 0;
			for (unsigned int src = 0; src < 6; src++) {
				if (tmp[src].m_id >= 0) {
					m_touch_buf[dst] = tmp[src];
					if (src > dst) {
						if (m_touch_ids[0] == (int)src)
							m_touch_ids[0] = (int)dst;
						if (m_touch_ids[1] == (int)src)
							m_touch_ids[1] = (int)dst;
					}
					dst++;
				}
			}
			if (m_touch_buf_num < 6) {
				for (unsigned int i = m_touch_buf_num; i < 6; i++) {
					m_touch_buf[i].m_id = -1;
					m_touch_buf[i].m_frame_count = 0;
				}
			}
		}
		addTouches();
		m_frame_no++;
	}
}

int TouchPanel::isTouchInRect(unsigned short minX, unsigned short minY, unsigned short maxX, unsigned short maxY)
{
	if (m_disabled)
		return 0;
	for (unsigned int i = 0; i < m_touch_buf_num; i++) {
		if ((int)minX <= (int)m_touch_buf[i].m_x && (int)m_touch_buf[i].m_x < (int)maxX &&
		    (int)minY <= (int)m_touch_buf[i].m_y && (int)m_touch_buf[i].m_y < (int)maxY)
			return 1;
	}
	return 0;
}

int TouchPanel::isNewTouchInRect(unsigned short minX, unsigned short minY, unsigned short maxX, unsigned short maxY)
{
	if (m_disabled)
		return 0;
	for (unsigned int i = 0; i < m_touch_buf_num; i++) {
		if (m_touch_buf[i].m_frame_count == 0 &&
		    (int)minX <= (int)m_touch_buf[i].m_x && (int)m_touch_buf[i].m_x < (int)maxX &&
		    (int)minY <= (int)m_touch_buf[i].m_y && (int)m_touch_buf[i].m_y < (int)maxY)
			return 1;
	}
	return 0;
}

int TouchPanel::getHistoryInRect(TouchSlot *out, unsigned short minX, unsigned short minY,
				 unsigned short maxX, unsigned short maxY, unsigned int frameSpan)
{
	if (m_disabled)
		return 0;
	for (unsigned int i = 0; i < m_history_pos; i++) {
		TouchSlot *hist = &m_history[i];
		if (frameSpan == 0 || frameSpan >= m_frame_no - hist->m_last_frame) {
			if ((int)minX <= (int)hist->m_x && (int)hist->m_x < (int)maxX &&
			    (int)minY <= (int)hist->m_y && (int)hist->m_y < (int)maxY &&
			    (int)minX <= (int)hist->m_start_x && (int)hist->m_start_x < (int)maxX &&
			    (int)minY <= (int)hist->m_start_y && (int)hist->m_start_y < (int)maxY) {
				if (out != NULL)
					*out = *hist;
				return (unsigned short)hist->m_id < 0x80 ? 1 : 0;
			}
		}
	}
	return 0;
}

int TouchPanel::getHistoryMoved(TouchSlot *out, unsigned short minX, unsigned short minY,
				unsigned short maxX, unsigned short maxY, unsigned short dist, int frameSpan)
{
	if (m_disabled)
		return 0;
	for (unsigned int i = 0; i < m_history_pos; i++) {
		TouchSlot *hist = &m_history[i];
		if (frameSpan == 0 || (int)hist->m_frame_count < frameSpan) {
			if ((int)minX <= (int)hist->m_start_x && (int)hist->m_start_x < (int)maxX &&
			    (int)minY <= (int)hist->m_start_y && (int)hist->m_start_y < (int)maxY) {
				int dx = (int)hist->m_x - (int)hist->m_start_x;
				int dy = (int)hist->m_y - (int)hist->m_start_y;
				if ((int)dist * (int)dist < dx * dx + dy * dy) {
					if (out != NULL)
						*out = *hist;
					return 1;
				}
			}
		}
	}
	return 0;
}

int TouchPanel::getHistoryDrift(TouchSlot *out, unsigned short minX, unsigned short minY,
				unsigned short maxX, unsigned short maxY, unsigned short dist)
{
	if (m_disabled)
		return 0;
	for (unsigned int i = 0; i < m_history_pos; i++) {
		TouchSlot *hist = &m_history[i];
		if ((int)minX <= (int)hist->m_start_x && (int)hist->m_start_x < (int)maxX &&
		    (int)minY <= (int)hist->m_start_y && (int)hist->m_start_y < (int)maxY &&
		    (int)dist * (int)dist < hist->m_dx * hist->m_dx + hist->m_dy * hist->m_dy) {
			if (out != NULL)
				*out = *hist;
			return 1;
		}
	}
	return 0;
}

int TouchPanel::matchHistory(unsigned short minX, unsigned short minY, unsigned short maxX,
			     unsigned short maxY, unsigned int frameSpan)
{
	if (m_disabled)
		return 0;
	for (unsigned int i = 0; i < m_history_pos; i++) {
		TouchSlot *hist = &m_history[i];
		if ((int)minX <= (int)hist->m_x && (int)hist->m_x < (int)maxX &&
		    (int)minY <= (int)hist->m_y && (int)hist->m_y < (int)maxY &&
		    (int)minX <= (int)hist->m_start_x && (int)hist->m_start_x < (int)maxX &&
		    (int)minY <= (int)hist->m_start_y && (int)hist->m_start_y < (int)maxY) {
			unsigned short histId = (unsigned short)hist->m_id;
			if (histId >= 0x80)
				return 0;
			TouchSlot *candidate = NULL;
			for (unsigned int nodeIndex = 0; nodeIndex < m_history_num; nodeIndex++) {
				TouchHistoryNode *node = m_history_tail;
				for (unsigned int step = 0; step < nodeIndex; step++) {
					if (node == NULL)
						break;
					node = node->m_prev;
				}
				if (node == NULL)
					break;
				if ((unsigned short)node->m_slot.m_id == histId) {
					candidate = &node->m_slot;
				} else if (node->m_slot.m_matched == 0 &&
					   (frameSpan == 0 || frameSpan >= m_frame_no - node->m_slot.m_last_frame) &&
					   (int)minX <= (int)node->m_slot.m_x && (int)node->m_slot.m_x < (int)maxX &&
					   (int)minY <= (int)node->m_slot.m_y && (int)node->m_slot.m_y < (int)maxY &&
					   (int)minX <= (int)node->m_slot.m_start_x && (int)node->m_slot.m_start_x < (int)maxX &&
					   (int)minY <= (int)node->m_slot.m_start_y && (int)node->m_slot.m_start_y < (int)maxY) {
					candidate->m_matched = 1;
					node->m_slot.m_matched = 1;
					return 1;
				}
			}
			return 0;
		}
	}
	return 0;
}

int TouchPanel::getPinchScale(float *out)
{
	if (m_disabled)
		return 0;
	if (m_touch_ids[0] == -1 || m_touch_ids[1] == -1)
		return 0;
	const TouchSlot *firstSlot = &m_touch_buf[m_touch_ids[0]];
	const TouchSlot *secondSlot = &m_touch_buf[m_touch_ids[1]];
	float startDx = (float)((int)secondSlot->m_start_x - (int)firstSlot->m_start_x);
	float startDy = (float)((int)secondSlot->m_start_y - (int)firstSlot->m_start_y);
	float startDist = sqrtf(startDx * startDx + startDy * startDy);
	float dx = (float)((int)secondSlot->m_x - (int)firstSlot->m_x);
	float dy = (float)((int)secondSlot->m_y - (int)firstSlot->m_y);
	float dist = sqrtf(dx * dx + dy * dy);
	*out = dist / startDist;
	return 1;
}

int TouchPanel::getCurrentTouches(TouchSlot **out, unsigned int *num)
{
	*out = NULL;
	*num = 0;
	if (m_disabled)
		return 0;
	if (m_touch_buf_num == 0)
		return 0;
	*out = m_touch_buf;
	*num = m_touch_buf_num;
	return 1;
}

int TouchPanel::getTouchById(TouchSlot *out, int id)
{
	for (unsigned int i = 0; i < m_touch_buf_num; i++) {
		if ((int)m_touch_buf[i].m_id == id) {
			if (out != NULL)
				*out = m_touch_buf[i];
			return 1;
		}
	}
	return 0;
}

int TouchPanel::getHistoryById(TouchSlot *out, int id)
{
	for (unsigned int i = 0; i < 6; i++) {
		if ((int)m_history[i].m_id == id) {
			*out = m_history[i];
			return 1;
		}
	}
	return 0;
}

void TouchSys::initialize()
{
	m_panels[0].initialize(SCE_TOUCH_PORT_FRONT);
	m_panels[1].initialize(SCE_TOUCH_PORT_BACK);
}

void TouchSys::update()
{
	m_panels[0].update();
	m_panels[1].update();
}

TouchPanel *TouchSys::getPanel(int index)
{
	return &m_panels[index];
}

void TouchSys::setDisabled(bool disabled)
{
	m_panels[0].m_disabled = disabled;
	m_panels[1].m_disabled = disabled;
}
