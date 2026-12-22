#include <stddef.h>
#include <common/main_thread_call_list.h>
#include "tel_set_main_thread_dispatcher.h"

namespace telephony {
namespace settings {

namespace {

struct MainThreadEventItem {
	TelSetMainThreadDispatcher *dispatcher;
	paf::common::SharedPtr<TelObject> event;

	MainThreadEventItem(TelSetMainThreadDispatcher *d,
			    paf::common::SharedPtr<TelObject> e)
		: dispatcher(d), event(e)
	{
	}
};

} /* namespace */

/* 0x810F618C / 0x810F619A */
TelSetMainThreadDispatcher::~TelSetMainThreadDispatcher()
{
}

/* 0x810F61AE */
int TelSetMainThreadDispatcher::PostMainThread(const TelEventInfo &event)
{
	if (&paf::thread::CallQueue::main_thread_callqueue != NULL) {
		MainThreadEventItem *item =
			new MainThreadEventItem(this, event.Clone());

		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			NULL, OnMainThreadCallback, item);
	}
	return 0;
}

/* 0x810F62F6 */
void TelSetMainThreadDispatcher::OnMainThreadCallback(void *arg)
{
	MainThreadEventItem *item = static_cast<MainThreadEventItem *>(arg);

	if (item != NULL) {
		if (item->dispatcher != NULL) {
			item->dispatcher->OnMainThreadEvent(
				static_cast<const TelEventInfo *>(item->event.get()));
		}
		delete item;
	}
}

} /* namespace settings */
} /* namespace telephony */
