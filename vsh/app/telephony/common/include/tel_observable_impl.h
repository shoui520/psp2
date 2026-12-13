/*
 * tel_observable_impl.h: the observer list an interface derived from
 * TelObservableInterface gets. Sony's build carries one copy of these
 * functions per interface, each with its own vtable. A translation unit that
 * defines TEL_OBSERVABLE_IMPL_NOINLINE_CTOR calls the constructor out of line,
 * as TelNetCtrlAdapter's does; TEL_OBSERVABLE_IMPL_NOINLINE_DTOR does the same with
 * the destructor, as SceTelReg's GUI action base does.
 */
#ifndef TEL_OBSERVABLE_IMPL_H
#define TEL_OBSERVABLE_IMPL_H

#include "tel_common.h"

namespace telephony {
namespace gui {
namespace common {

template <class Interface>
class TelObservableImpl : public Interface {
public:
	/* the common mutex name: SceTelReg's pages take it */
#ifdef TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
	__attribute__((noinline))
#endif
	TelObservableImpl() : m_observerMutex("SceTelCmnObservable", 0), m_notifying(false)
	{
		if (m_observers.capacity() < 16)
			m_observers.reserve(16);
	}
#ifdef TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
	__attribute__((noinline))
#endif
	explicit TelObservableImpl(const char *mutexName)
		: m_observerMutex(mutexName, 0), m_notifying(false)
	{
		if (m_observers.capacity() < 16)
			m_observers.reserve(16);
	}
#ifdef TEL_OBSERVABLE_IMPL_NOINLINE_DTOR
	__attribute__((noinline))
#endif
	virtual ~TelObservableImpl() {}

	virtual void AddObserver(TelObserver *observer)
	{
		m_observerMutex.Lock();
		m_observers.push_back(observer);
		m_observerMutex.Unlock();
	}

	virtual void RemoveObserver(TelObserver *observer)
	{
		m_observerMutex.Lock();
		for (paf::vector<TelObserver *>::iterator it = m_observers.begin();
		     it != m_observers.end(); ) {
			if (*it == observer)
				it = m_observers.erase(it);
			else
				++it;
		}
		m_observerMutex.Unlock();
	}

	virtual void NotifyObservers(const TelEventInfo &event)
	{
		m_observerMutex.Lock();
		m_notifying = true;
		for (paf::vector<TelObserver *>::iterator it = m_observers.begin();
		     it != m_observers.end(); ++it)
			(*it)->OnNotify(event);
		m_notifying = false;
		m_observerMutex.Unlock();
	}

protected:
	paf::vector<TelObserver *> m_observers;
	paf::thread::RMutex m_observerMutex;
	bool m_notifying;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_OBSERVABLE_IMPL_H */
