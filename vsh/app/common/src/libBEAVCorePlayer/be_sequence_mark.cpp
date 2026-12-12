/*
 * The marks a player queues on its stream: see be_sequence_mark.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include "be_sequence_mark.h"

BeSequenceMarkList::BeSequenceMarkList()
{
	m_tail = 0;
	m_head = 0;
}

bool BeSequenceMarkList::Flush()
{
	Clear();
	return true;
}

void BeSequenceMarkList::Clear()
{
	BeSequenceMark *mark;
	BeSequenceMark *next;

	if (m_head != 0) {
		for (mark = m_head; mark != 0; mark = next) {
			next = mark->next;
			delete mark;
		}
		m_head = 0;
		m_tail = 0;
	}
}

BeSequenceMarkList::~BeSequenceMarkList()
{
	Clear();
}

bool BeSequenceMarkList::Reset()
{
	Clear();
	return true;
}

bool BeSequenceMarkList::RemoveByState(int state)
{
	BeSequenceMark *mark;
	BeSequenceMark *next;
	BeSequenceMark *previous = 0;

	for (mark = m_head; mark != 0; mark = next) {
		next = mark->next;
		if (mark->state == state) {
			if (previous != 0) {
				previous->next = next;
				if (mark == m_tail)
					m_tail = previous;
			} else if (m_head == mark) {
				m_head = next;
			}
			delete mark;
			mark = previous;
		}
		previous = mark;
	}
	return true;
}

BeSequenceMark *BeSequenceMarkList::FindByState(int state)
{
	BeSequenceMark *mark;

	for (mark = m_head; mark != 0; mark = mark->next) {
		if (mark->state == state)
			return mark;
	}
	return 0;
}

bool BeSequenceMarkList::Add(BeSequenceMarkSource *source, int *number)
{
	BeSequenceMark *mark = new BeSequenceMark();
	int markNumber;

	if (mark == 0)
		return false;
	mark->next = 0;
	mark->source = source;
	mark->state = BE_SEQUENCE_MARK_NEW;
	if (m_tail != 0) {
		markNumber = m_tail->number + 1;
		m_tail->next = mark;
		mark->number = markNumber;
		m_tail = mark;
	} else {
		m_head = mark;
		m_tail = mark;
		markNumber = 0;
		mark->number = 0;
	}
	*number = markNumber;
	return true;
}

bool BeSequenceMarkList::Remove(BeSequenceMark *mark)
{
	BeSequenceMark *current;
	BeSequenceMark *next;
	BeSequenceMark *previous = 0;

	for (current = m_head; current != 0; current = next) {
		next = current->next;
		if (current == mark) {
			if (previous != 0)
				previous->next = next;
			if (m_head == current)
				m_head = next;
			if (m_tail == current)
				m_tail = previous;
			delete current;
			return true;
		}
		previous = current;
	}
	return false;
}
