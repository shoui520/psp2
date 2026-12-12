/*
 * The events the frame buffer components send about the frames that come back from the
 * decoder. The class names are ours.
 */
#ifndef BE_FRAMEBUF_EVENT_H
#define BE_FRAMEBUF_EVENT_H

#include "be_mem.h"
#include "be_event.h"

/* The data of BE_EVENT_LASTFRAME_DECODED. */
class BeLastFrameData {
public:
	BeLastFrameData()
	{
		flag = false;
	}

	virtual ~BeLastFrameData() {}

	bool flag;			/* true from the video frame buffer, false from the audio one */
};

/* The stream's last frame came back from the decoder. */
class BeLastFrameEvent : public BeEvent {
public:
	BeLastFrameEvent()
	{
		m_id = BE_EVENT_LASTFRAME_DECODED;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeLastFrameData m_data;
};

/* The data of BE_EVENT_DECFRAMES_OUT. */
class BeDecFramesData {
public:
	BeDecFramesData()
	{
		count = 0;
	}

	virtual ~BeDecFramesData() {}

	int count;			/* the frames queued on the output port */
};

/* A decoded frame went out on the output port. */
class BeDecFramesEvent : public BeEvent {
public:
	BeDecFramesEvent()
	{
		m_id = BE_EVENT_DECFRAMES_OUT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeDecFramesData m_data;
};

#endif
