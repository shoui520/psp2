/*
 * The marks a player queues on its stream for the demultiplexer: each is numbered, carries one
 * value of the player's and goes from new to arrived (the stream reached it) to demultiplexing
 * (every output stream still owes its sequence descriptor), after which it is dropped.
 *
 * The class, member and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_SEQUENCE_MARK_H
#define BE_SEQUENCE_MARK_H

#include <stdint.h>
#include <scetypes.h>

/* BeSequenceMark::state */
#define BE_SEQUENCE_MARK_NEW		0
#define BE_SEQUENCE_MARK_ARRIVED	1
#define BE_SEQUENCE_MARK_DEMUXING	2

/*
 * What a mark's queuer tells the demultiplexer of the stream from the mark on: the time stamp
 * offset its PES times take and the values the engine keeps for it. The player's host implements
 * it; BECore only calls it.
 */
class BeSequenceMarkSource {
public:
	virtual ~BeSequenceMarkSource() {}
	/* a slot BECore never calls */
	virtual void Reserved() = 0;
	virtual bool GetRange(int number, int *first, int *last) = 0;
	virtual bool GetPtsOffset(int number, SceInt64 *offset) = 0;
	virtual bool GetValue(int number, int *value) = 0;
};

typedef struct BeSequenceMark {
	int number;			/* one more than the mark queued before it */
	BeSequenceMarkSource *source;	/* 0 for the marks the engine queues itself */
	int state;
	struct BeSequenceMark *next;
} BeSequenceMark;

class BeSequenceMarkList {
public:
	BeSequenceMarkList();
	bool Flush();
	void Clear();
	virtual ~BeSequenceMarkList();
	bool Reset();
	/* Drops every mark in state. */
	bool RemoveByState(int state);
	/* The first mark in state, or 0. */
	BeSequenceMark *FindByState(int state);
	/* Queues a new mark carrying source; *number is its number. */
	bool Add(BeSequenceMarkSource *source, int *number);
	bool Remove(BeSequenceMark *mark);

	BeSequenceMark *m_head;
	BeSequenceMark *m_tail;
};

#endif
