/* The pad's keys and sticks, which move and zoom the page. */
#ifndef GAME_MANUAL_MANUAL_INPUT_H
#define GAME_MANUAL_MANUAL_INPUT_H

#include <stdint.h>
#include <scetypes.h>
#include <inputdevice/inputlistener.h>
#include <widget/core/uiinputlistener.h>

class ManualViewer;

class ManualPadListener : public paf::inputdevice::InputListener {
public:
	ManualPadListener(ManualViewer *viewer, const bool &focusEnabled);
	virtual ~ManualPadListener();

	virtual void OnUpdate(const paf::inputdevice::Data *data);

	/* what became of the keys, given in keys */
	enum KeyEvent {
		KEY_EVENT_NONE = 0,
		KEY_EVENT_PRESS = 1,
		KEY_EVENT_REPEAT = 2,
		KEY_EVENT_RELEASE = 3
	};

	int32_t GetKeyEvent(const paf::inputdevice::Data *data, uint32_t *keys);

	ManualViewer *m_viewer;
	bool m_focusEnabled;
	SceUInt64 m_time;
	uint32_t m_repeatCount;
	uint32_t m_keys;
};

class ManualStickListener : public paf::ui::UIInputGestureListener {
public:
	ManualStickListener(paf::ui::Environment *env, ManualViewer *viewer,
			    const bool &focusEnabled);
	virtual ~ManualStickListener();

	virtual void OnUpdate(const paf::inputdevice::Data *data);

	ManualViewer *m_viewer;
	bool m_focusEnabled;
	SceUInt64 m_upTime;
	SceUInt64 m_downTime;
	SceUInt64 m_rightTime;
	SceUInt64 m_leftTime;
	uint32_t m_upCount;
	uint32_t m_downCount;
	uint32_t m_rightCount;
	uint32_t m_leftCount;
};

#endif
