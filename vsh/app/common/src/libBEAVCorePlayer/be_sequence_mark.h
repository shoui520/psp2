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

typedef struct BeSequenceMark {
	int number;			/* one more than the mark queued before it */
	int param;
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
	/* Queues a new mark carrying param; *number is its number. */
	bool Add(int param, int *number);
	bool Remove(BeSequenceMark *mark);

	BeSequenceMark *m_head;
	BeSequenceMark *m_tail;
};

#endif
