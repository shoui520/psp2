/* Transport engine layout from its constructor and sequence-mark producer.
 * The engine's other state is still being recovered. Names inferred from use.
 */
#ifndef BE_TS_ENGINE_H
#define BE_TS_ENGINE_H

#include "be_player_engine.h"
#include "be_sequence_mark.h"

class BeTsEngine : public BePlayerEngine {
public:
	bool QueueSequenceMark();

	void *m_listenerInterfaces[2];
	void *m_playback;
	char m_eventQueueAndLocks[120];
	int m_sequenceValue;		/* the arrived mark's value, set by the demultiplexer */
	char m_sequenceState[25];
	bool m_markPending;
	BeSequenceMarkList m_marks;
	bool m_sequenceActive;
	BePlayerEngineParam m_params;
	char m_transportState[8];
	int m_defaultSequenceValue;	/* the value of a mark whose source gives none */
	char m_pipelineState[64];
	void *m_pipeline;
	char m_componentState[400];
};

#endif
