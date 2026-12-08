/*
 * Shared event-server listener map base used by SceShell's ShellEventServer,
 * PowerManageEventServer, and telephony::TelGeneralLogicMediator (vtable 0x8151D950).
 */
#ifndef SHELL_EVENT_SERVER_H
#define SHELL_EVENT_SERVER_H

#include <stddef.h>
#include <scetypes.h>
#include <std/list>
#include <std/map>
#include "shell.h"

/* a listener: its callback and the argument it was added with */
class ShellEventListener {
public:
	ShellEventListener(ShellEventCallback callback, void *arg)
		: callback(callback), arg(arg), removed(false)
	{
	}

	virtual ~ShellEventListener()
	{
	}

	virtual int Notify(int code, const void *data, SceSize size)
	{
		callback(code, data, size, arg);
		return 0;
	}

	ShellEventCallback callback;
	void *arg;
	bool removed;
};

/* the listeners of one event code */
class ShellEventListenerList {
public:
	typedef paf::list<ShellEventListener *> Listeners;

	ShellEventListenerList() : sending(false)
	{
	}

	virtual ~ShellEventListenerList()
	{
		while (listeners.size() != 0) {
			Listeners::iterator first = listeners.begin();

			if (*first != NULL)
				delete *first;
			listeners.erase(first);
		}
	}

	ShellEventListener *Find(ShellEventListener *listener)
	{
		for (Listeners::iterator it = listeners.begin(); it != listeners.end(); ++it) {
			if (*it == listener)
				return *it;
		}
		return NULL;
	}

	ShellEventListener *Find(ShellEventCallback callback, void *arg)
	{
		for (Listeners::iterator it = listeners.begin(); it != listeners.end(); ++it) {
			ShellEventListener *listener = *it;

			if (listener->callback == callback && listener->arg == arg)
				return listener;
		}
		return NULL;
	}

	void Add(ShellEventListener *listener)
	{
		if (Find(listener) == NULL)
			listeners.push_back(listener);
	}

	Listeners listeners;
	bool sending;
};

/* the listener lists by event code */
class ShellEventServerBase {
public:
	typedef paf::map<int, ShellEventListenerList *> ListenerMap;

	ShellEventServerBase()
	{
	}

	virtual ~ShellEventServerBase()
	{
		while (lists.size() != 0) {
			ListenerMap::iterator it = lists.begin();

			if (it->second != NULL)
				delete it->second;
			lists.erase(it);
		}
	}

	ListenerMap lists;
};

#endif /* SHELL_EVENT_SERVER_H */
