#pragma once

#include <stdint.h>

#include "sh_heap.h"

// SceTouchPanelInfo / SceTouchReport / SceTouchData layouts are verbatim
// from SDK 0.996 target/include/touch.h (Release 00.996.070).

typedef struct SceTouchPanelInfo {
	int16_t minAaX;
	int16_t minAaY;
	int16_t maxAaX;
	int16_t maxAaY;
	int16_t minDispX;
	int16_t minDispY;
	int16_t maxDispX;
	int16_t maxDispY;
	uint8_t minForce;
	uint8_t maxForce;
	uint8_t rsv[30];
} SceTouchPanelInfo;

typedef struct SceTouchReport {
	uint8_t id;
	uint8_t force;
	int16_t x;
	int16_t y;
	int8_t rsv[8];
	uint16_t info;
} SceTouchReport;

typedef struct SceTouchData {
	uint64_t timeStamp;
	uint32_t status;
	uint32_t reportNum;
	SceTouchReport report[8];
} SceTouchData;

extern "C" int sceTouchGetPanelInfo(unsigned int port, SceTouchPanelInfo *pPanelInfo);
extern "C" int sceTouchSetSamplingState(unsigned int port, unsigned int state);
extern "C" int sceTouchEnableTouchForce(unsigned int port);
extern "C" int sceTouchRead(unsigned int port, SceTouchData *pData, unsigned int nBufs);

struct TouchSlot {
	int16_t m_id;
	uint32_t m_frame_count;
	uint32_t m_last_frame;
	int16_t m_start_x;
	int16_t m_start_y;
	int16_t m_x;
	int16_t m_y;
	uint8_t m_matched;
	int32_t m_dx;
	int32_t m_dy;
	uint8_t m_force;
};

struct TouchHistoryNode {
	TouchHistoryNode *m_prev;
	TouchHistoryNode *m_next;
	TouchSlot m_slot;
};

class TouchSys;

class TouchPanel {
public:
	TouchPanel();
	virtual ~TouchPanel();

	void initialize(unsigned int port);
	void update();
	virtual int isTouchInRect(unsigned short minX, unsigned short minY, unsigned short maxX, unsigned short maxY);
	virtual int isNewTouchInRect(unsigned short minX, unsigned short minY, unsigned short maxX, unsigned short maxY);
	virtual int getHistoryInRect(TouchSlot *out, unsigned short minX, unsigned short minY,
				     unsigned short maxX, unsigned short maxY, unsigned int frameSpan);
	virtual int getHistoryMoved(TouchSlot *out, unsigned short minX, unsigned short minY,
				    unsigned short maxX, unsigned short maxY, unsigned short dist, int frameSpan);
	virtual int getHistoryDrift(TouchSlot *out, unsigned short minX, unsigned short minY,
				    unsigned short maxX, unsigned short maxY, unsigned short dist);
	virtual int matchHistory(unsigned short minX, unsigned short minY, unsigned short maxX,
				 unsigned short maxY, unsigned int frameSpan);
	virtual int getPinchScale(float *out);
	virtual int getCurrentTouches(TouchSlot **out, unsigned int *num);
	int getTouchById(TouchSlot *out, int id);
	int getHistoryById(TouchSlot *out, int id);
	const SceTouchPanelInfo &getPanelInfo() const { return m_panel_info; }

private:
	friend class TouchSys;
	void updateTouchBuf();
	void addTouches();

	bool m_enabled;
	bool m_disabled;
	unsigned int m_port;
	SceTouchPanelInfo m_panel_info;
	SceTouchData m_touch_data;
	unsigned int m_frame_no;
	TouchSlot m_touch_buf[6];
	unsigned int m_touch_buf_num;
	TouchSlot m_history[6];
	unsigned int m_history_pos;
	TouchHistoryNode *m_history_head;
	TouchHistoryNode *m_history_tail;
	unsigned int m_history_num;
	int m_touch_ids[2];
};

class TouchSys {
public:
	__attribute__((always_inline)) TouchSys() {}
	~TouchSys() {}
	void initialize();
	void update();
	TouchPanel *getPanel(int index);
	void setDisabled(bool disabled);
	void setPanelEnabled(int index, bool enabled) { m_panels[index].m_enabled = enabled; }

private:
	TouchPanel m_panels[2];
};

#if !defined(WP_NO_STATIC_SINGLETONS) && !defined(WP_TOUCH_SYS_IMPL)
static TouchSys *const s_wpTouchSysRef = &WpStaticSingleton<TouchSys>::s_instance;
#endif
