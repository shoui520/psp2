/*
 * PmlMainThreadNotifier: posts events to the main thread call queue.
 */
#include "party_member_list_internal.h"

using namespace paf::common;
using namespace paf::thread;

/* ---- PmlMainThreadNotifier ---- */

struct PmlMainThreadDispatchItem {
	PmlMainThreadNotifier *notifier;
	SharedPtr<const PmlCloneable> event;

	PmlMainThreadDispatchItem(PmlMainThreadNotifier *n, SharedPtr<const PmlCloneable> ev)
		: notifier(n), event(ev)
	{
	}
};

PmlMainThreadNotifier::PmlMainThreadNotifier()
{
}

PmlMainThreadNotifier::~PmlMainThreadNotifier()
{
}

void PmlMainThreadNotifier::OnMainThreadEvent(PmlEvent *event)
{
	(void)event;
}

void PmlMainThreadNotifier::WaitEmpty()
{
	CallQueue::main_thread_callqueue.WaitEmpty();
}

PmlResult PmlMainThreadNotifier::PostEvent(PmlEvent *event)
{
	PmlResult res;
	PmlMainThreadDispatchItem *item =
		new PmlMainThreadDispatchItem(this, event->Clone());
	CallQueue::main_thread_callqueue.Enqueue(NULL, DispatchCallback, item);
	return res;
}

void PmlMainThreadNotifier::DispatchCallback(void *arg)
{
	PmlMainThreadDispatchItem *item = (PmlMainThreadDispatchItem *)arg;
	item->notifier->OnMainThreadEvent((PmlEvent *)item->event.get());
	delete item;
}
