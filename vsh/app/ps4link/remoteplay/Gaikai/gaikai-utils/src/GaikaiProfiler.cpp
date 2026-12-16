#include "GaikaiProfiler.h"
#include "GaikaiTimer.h"
#include "Thread.h"

#include <math.h>
#include <vector>

struct MpscNode {
	MpscNode *volatile next;
	GaikaiProfilerEvent *data;
};

class MpscEventQueue {
public:
	MpscEventQueue()
	{
		m_stub.next = NULL;
		m_head = &m_stub;
		m_tail = &m_stub;
	}

	~MpscEventQueue()
	{
		MpscNode *node = pop();
		while (node != NULL) {
			delete node;
			node = pop();
		}
	}

	void push(MpscNode *node)
	{
		node->next = NULL;
		MpscNode *prev;
		do {
			prev = m_head;
		} while (__sync_val_compare_and_swap(&m_head, prev, node) != prev);
		prev->next = node;
	}

	MpscNode *pop()
	{
		MpscNode *tail = m_tail;
		MpscNode *next = tail->next;
		if (tail == &m_stub) {
			if (next == NULL) {
				return NULL;
			}
			m_tail = next;
			tail = next;
			next = next->next;
		}
		if (next != NULL) {
			m_tail = next;
			return tail;
		}
		MpscNode *head = m_head;
		if (tail != head) {
			return NULL;
		}
		push(&m_stub);
		next = tail->next;
		if (next != NULL) {
			m_tail = next;
			return tail;
		}
		return NULL;
	}

	MpscNode *volatile m_head;
	MpscNode *m_tail;
	MpscNode m_stub;
};

static MpscEventQueue s_eventQueue;

struct ProfilerCleanup {
	ProfilerCleanup()
	{
		GaikaiThread::registerEndCallback(GaikaiProfiler::onThreadExit, false);
	}

	~ProfilerCleanup()
	{
		MpscNode *node = s_eventQueue.pop();
		while (node != NULL) {
			GaikaiProfilerEvent *ev = node->data;
			delete node;
			delete ev;
			node = s_eventQueue.pop();
		}
	}
};

static ProfilerCleanup s_profilerCleanup;
static bool s_profilerEnabled = false;
__thread GaikaiProfiler *g_tlsProfiler = NULL;

static const char *const s_categoryNames[26] = {
	"Category_VideoFrameLifetime",
	"Category_VideoTimeBetweenFrames",
	"Category_VideoFrameNalusComplete",
	"Category_VideoFecCorrection",
	"Category_VideoConcealedFrames",
	"Category_VideoFrameQueue",
	"Category_VideoDecoderFrameQueue",
	"Category_VideoSubmitToDecoder",
	"Category_VideoDecode",
	"Category_VideoDecodedPictureDrop",
	"Category_VideoYUVCopy",
	"Category_VideoTextureCopy",
	"Category_VideoRender",
	"Category_GraphicsPreRender",
	"Category_GraphicsPresent",
	"Category_AudioFrameLifetime",
	"Category_AudioTimeBetweenFrames",
	"Category_AudioFrameNalusComplete",
	"Category_AudioFecCorrection",
	"Category_AudioConcealedFrames",
	"Category_AudioFrameQueue",
	"Category_AudioDecoderFrameQueue",
	"Category_AudioSubmitToDecoder",
	"Category_AudioDecode",
	"Category_AudioBufferCopy",
	"Category_AudioRender"
};

static float eventToFloat(const GaikaiProfilerEvent *ev)
{
	switch (ev->valueType) {
	case GaikaiProfilerEvent::TYPE_TIME_US:
		return (float)GaikaiTimer::convertTicks(ev->value.timeUs, GaikaiTimer::UNIT_MILLISECONDS);
	case GaikaiProfilerEvent::TYPE_UINT32:
		return (float)ev->value.uint32Val;
	case GaikaiProfilerEvent::TYPE_INT32:
		return (float)ev->value.int32Val;
	case GaikaiProfilerEvent::TYPE_FLOAT:
		return ev->value.floatVal;
	case GaikaiProfilerEvent::TYPE_INT64:
		return (float)ev->value.int64Val;
	default:
		return 0.0f;
	}
}

GaikaiProfiler::GaikaiProfiler()
{
	EventStack *stack = new EventStack();
	if (stack != NULL) {
		stack->count = 0;
	}
	m_stack = stack;
}

GaikaiProfiler::~GaikaiProfiler()
{
	delete m_stack;
	m_stack = NULL;
}

GaikaiProfiler *GaikaiProfiler::getThreadInstance()
{
	if (g_tlsProfiler == NULL) {
		g_tlsProfiler = new GaikaiProfiler();
	}
	return g_tlsProfiler;
}

GaikaiProfiler *GaikaiProfiler::getInstance()
{
	if (g_tlsProfiler == NULL) {
		g_tlsProfiler = new GaikaiProfiler();
	}
	return g_tlsProfiler;
}

void GaikaiProfiler::releaseInstance()
{
	if (g_tlsProfiler != NULL) {
		delete g_tlsProfiler;
		g_tlsProfiler = NULL;
	}
}

void GaikaiProfiler::onThreadExit(GaikaiThread *thread)
{
	(void)thread;
	releaseInstance();
}

void GaikaiProfiler::setEnabled(bool enabled)
{
	s_profilerEnabled = enabled;
}

bool GaikaiProfiler::isEnabled()
{
	return s_profilerEnabled;
}

const char *GaikaiProfiler::getCategoryName(int category)
{
	if (category < Category_Count) {
		return s_categoryNames[category];
	}
	return "Category_Invalid";
}

void GaikaiProfiler::beginScope(int category, int frameId)
{
	if (!s_profilerEnabled) {
		return;
	}
	uint64_t now = GaikaiTimer::getSystemTimeUs();
	if (m_stack->count < 4096) {
		int idx = m_stack->count++;
		m_stack->entries[idx].category = category;
		m_stack->entries[idx].startTimeUs = now;
		m_stack->entries[idx].frameId = frameId;
	}
}

void GaikaiProfiler::endScope()
{
	if (!s_profilerEnabled) {
		return;
	}
	if (m_stack->count <= 0) {
		return;
	}
	int idx = --m_stack->count;
	int category = m_stack->entries[idx].category;
	uint64_t startTime = m_stack->entries[idx].startTimeUs;
	int frameId = m_stack->entries[idx].frameId;
	uint64_t elapsed = GaikaiTimer::getSystemTimeUs() - startTime;

	GaikaiProfilerEvent *ev = new GaikaiProfilerEvent();
	if (ev != NULL) {
		ev->frameId = frameId;
		ev->valueType = GaikaiProfilerEvent::TYPE_TIME_US;
		ev->category = (uint8_t)category;
		ev->flags = 0;
	}
	ev->value.timeUs = elapsed;

	MpscNode *node = new MpscNode();
	node->next = NULL;
	node->data = ev;
	s_eventQueue.push(node);
}

void GaikaiProfiler::markEvent(uint8_t category, int frameId)
{
	if (!s_profilerEnabled) {
		return;
	}
	GaikaiProfilerEvent *ev = new GaikaiProfilerEvent();
	if (ev != NULL) {
		ev->frameId = frameId;
		ev->valueType = GaikaiProfilerEvent::TYPE_TIME_US;
		ev->category = category;
		ev->flags = 0;
	}
	ev->flags |= 1;
	ev->value.timeUs = GaikaiTimer::getSystemTimeUs();

	MpscNode *node = new MpscNode();
	node->data = ev;
	node->next = NULL;
	s_eventQueue.push(node);
}

void GaikaiProfiler::recordTime(uint8_t category, int frameId, int64_t timeUs)
{
	if (!s_profilerEnabled) {
		return;
	}
	GaikaiProfilerEvent *ev = new GaikaiProfilerEvent();
	if (ev != NULL) {
		ev->frameId = frameId;
		ev->valueType = GaikaiProfilerEvent::TYPE_TIME_US;
		ev->category = category;
		ev->flags = 0;
	}
	ev->value.int64Val = timeUs;

	MpscNode *node = new MpscNode();
	node->next = NULL;
	node->data = ev;
	s_eventQueue.push(node);
}

void GaikaiProfiler::recordInt64(uint8_t category, int frameId, int64_t value)
{
	if (!s_profilerEnabled) {
		return;
	}
	GaikaiProfilerEvent *ev = new GaikaiProfilerEvent();
	if (ev != NULL) {
		ev->frameId = frameId;
		ev->category = category;
		ev->flags = 0;
		ev->valueType = GaikaiProfilerEvent::TYPE_INT64;
	}
	ev->value.int64Val = value;

	MpscNode *node = new MpscNode();
	node->next = NULL;
	node->data = ev;
	s_eventQueue.push(node);
}

void GaikaiProfiler::recordUint32(uint8_t category, int frameId, uint32_t value)
{
	if (!s_profilerEnabled) {
		return;
	}
	GaikaiProfilerEvent *ev = new GaikaiProfilerEvent();
	if (ev != NULL) {
		ev->frameId = frameId;
		ev->category = category;
		ev->flags = 0;
		ev->valueType = GaikaiProfilerEvent::TYPE_UINT32;
	}
	ev->value.uint32Val = value;

	MpscNode *node = new MpscNode();
	node->data = ev;
	node->next = NULL;
	s_eventQueue.push(node);
}

void GaikaiProfiler::recordInt32(uint8_t category, int frameId, int32_t value)
{
	if (!s_profilerEnabled) {
		return;
	}
	GaikaiProfilerEvent *ev = new GaikaiProfilerEvent();
	if (ev != NULL) {
		ev->frameId = frameId;
		ev->category = category;
		ev->flags = 0;
		ev->valueType = GaikaiProfilerEvent::TYPE_INT32;
	}
	ev->value.int32Val = value;

	MpscNode *node = new MpscNode();
	node->data = ev;
	node->next = NULL;
	s_eventQueue.push(node);
}

void GaikaiProfiler::recordFloat(uint8_t category, int frameId, float value)
{
	if (!s_profilerEnabled) {
		return;
	}
	GaikaiProfilerEvent *ev = new GaikaiProfilerEvent();
	if (ev != NULL) {
		ev->frameId = frameId;
		ev->category = category;
		ev->flags = 0;
		ev->valueType = GaikaiProfilerEvent::TYPE_FLOAT;
	}
	ev->value.floatVal = value;

	MpscNode *node = new MpscNode();
	node->data = ev;
	node->next = NULL;
	s_eventQueue.push(node);
}

GaikaiProfilerAggregator::GaikaiProfilerAggregator()
	: m_completedFrames(0)
{
}

GaikaiProfilerAggregator::~GaikaiProfilerAggregator()
{
	clearCompleted();
	for (std::list<GaikaiProfilerEvent *>::iterator it = m_pendingEvents.begin();
		it != m_pendingEvents.end(); ++it) {
		delete *it;
	}
	m_pendingEvents.clear();

	for (int i = 0; i < GaikaiProfiler::Category_Count; ++i) {
		for (std::map<int, GaikaiProfilerEvent *>::iterator it = m_openEvents[i].begin();
			it != m_openEvents[i].end(); ++it) {
			delete it->second;
		}
		m_openEvents[i].clear();
	}
}

void GaikaiProfilerAggregator::clearCompleted()
{
	for (std::list<GaikaiProfilerEvent *>::iterator it = m_completedEvents.begin();
		it != m_completedEvents.end(); ++it) {
		delete *it;
	}
	m_completedEvents.clear();
	m_completedFrames = 0;
}

bool GaikaiProfilerAggregator::processEvents()
{
	int count = 0;
	for (;;) {
		MpscNode *node = s_eventQueue.pop();
		if (node == NULL) {
			break;
		}
		GaikaiProfilerEvent *ev = node->data;
		delete node;
		m_pendingEvents.push_back(ev);
		++count;
	}
	if (count <= 0) {
		return false;
	}

	std::list<GaikaiProfilerEvent *>::iterator it = m_pendingEvents.begin();
	while (it != m_pendingEvents.end()) {
		GaikaiProfilerEvent *ev = *it;
		int cat = ev->category;
		if ((ev->flags & 1) == 0) {
			m_completedEvents.push_back(ev);
		} else {
			std::map<int, GaikaiProfilerEvent *>::iterator found = m_openEvents[cat].find(ev->frameId);
			if (found != m_openEvents[cat].end()) {
				GaikaiProfilerEvent *startEv = found->second;
				if (startEv->category == cat) {
					ev->value.timeUs -= startEv->value.timeUs;
					if (cat == 0) {
						++m_completedFrames;
					}
					delete startEv;
					m_openEvents[cat].erase(found);
					m_completedEvents.push_back(ev);
				}
			} else {
				m_openEvents[cat][ev->frameId] = ev;
			}
		}
		it = m_pendingEvents.erase(it);
	}
	return true;
}

bool GaikaiProfilerAggregator::computeSummary(GaikaiProfilerSummary *summary)
{
	if (m_completedEvents.empty()) {
		return false;
	}

	for (int i = 0; i < GaikaiProfiler::Category_Count; ++i) {
		summary->stats[i].category = i;
		summary->stats[i].minFrameId = 9999999;
		summary->stats[i].maxFrameId = -9999999;
		summary->stats[i].count = 0;
		summary->stats[i].average = 0.0f;
		summary->stats[i].stdDev = 0.0f;
		summary->stats[i].minValue = 9999999.0f;
		summary->stats[i].maxValue = -9999999.0f;
		summary->minFrames[i].frameId = 0;
		summary->maxFrames[i].frameId = 0;
		for (int j = 0; j < GaikaiProfiler::Category_Count; ++j) {
			summary->minFrames[i].values[j] = -1.0f;
			summary->maxFrames[i].values[j] = -1.0f;
		}
	}

	std::vector<float> samples[GaikaiProfiler::Category_Count];

	for (std::list<GaikaiProfilerEvent *>::iterator it = m_completedEvents.begin();
		it != m_completedEvents.end(); ++it) {
		GaikaiProfilerEvent *ev = *it;
		int cat = ev->category;
		float val = eventToFloat(ev);

		GaikaiProfilerCategoryStats &st = summary->stats[cat];
		++st.count;
		st.average += val;
		if (val < st.minValue) {
			st.minValue = val;
			summary->minFrames[cat].frameId = ev->frameId;
		}
		if (val > st.maxValue) {
			st.maxValue = val;
			summary->maxFrames[cat].frameId = ev->frameId;
		}
		if (ev->frameId < st.minFrameId) {
			st.minFrameId = ev->frameId;
		}
		if (ev->frameId > st.maxFrameId) {
			st.maxFrameId = ev->frameId;
		}
		samples[cat].push_back(val);
	}

	for (int i = 0; i < GaikaiProfiler::Category_Count; ++i) {
		if (summary->stats[i].count > 0) {
			float mean = summary->stats[i].average / (float)summary->stats[i].count;
			summary->stats[i].average = mean;
			double sumSq = 0.0;
			int n = (int)samples[i].size();
			for (int j = 0; j < n; ++j) {
				sumSq += pow((double)(samples[i][j] - mean), 2);
			}
			summary->stats[i].stdDev = (float)sqrt(sumSq / (double)(unsigned int)n);
		}
	}

	for (std::list<GaikaiProfilerEvent *>::iterator it = m_completedEvents.begin();
		it != m_completedEvents.end(); ++it) {
		GaikaiProfilerEvent *ev = *it;
		for (int i = 0; i < GaikaiProfiler::Category_Count; ++i) {
			bool evIsVideo = (ev->category <= 14);
			bool catIsVideo = (i <= 14);
			if (evIsVideo == catIsVideo) {
				if (ev->frameId == summary->minFrames[i].frameId) {
					summary->minFrames[i].values[ev->category] = eventToFloat(ev);
				}
				if (ev->frameId == summary->maxFrames[i].frameId) {
					summary->maxFrames[i].values[ev->category] = eventToFloat(ev);
				}
			}
		}
	}

	return true;
}

struct ProfilerNodeHolder {
	uint32_t header[2];
	const void *vtable;
	ProfilerNodeHolder();
};

static const void *const s_profilerNodeVtable[2] = { 0, 0 };

ProfilerNodeHolder::ProfilerNodeHolder()
	: vtable(s_profilerNodeVtable)
{
}
