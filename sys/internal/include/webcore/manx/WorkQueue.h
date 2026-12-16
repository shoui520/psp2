#ifndef MANX_WORK_QUEUE_H
#define MANX_WORK_QUEUE_H

#include <manx/Pipe.h>

namespace Manx {

class WorkQueue {
public:
	class Function {
	public:
		virtual ~Function() {}
		virtual void call() const = 0;
	};

	virtual bool startThread() = 0;
	virtual void destroy() = 0;
	virtual void dispatchAfterDelay(Function *function, double delay) = 0;
	virtual void registerSocketEventHandler(Pipe::Handle socket, Function *function) = 0;
	virtual void unregisterSocketEventHandler(Pipe::Handle socket) = 0;
	virtual ~WorkQueue() {}

	static WorkQueue *create(const char *name);
};

} // namespace Manx

#endif /* MANX_WORK_QUEUE_H */
