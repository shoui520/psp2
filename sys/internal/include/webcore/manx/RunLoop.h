#ifndef MANX_RUNLOOP_H
#define MANX_RUNLOOP_H

namespace Manx {

class RunLoop {
public:
	class Function {
	public:
		virtual ~Function() {}
		virtual void call() = 0;
	};

	class Timer {
	public:
		virtual ~Timer() {}
		virtual void startOneShot(double interval) = 0;
		virtual void startRepeating(double interval) = 0;
		virtual void stop() = 0;
		virtual bool isActive() = 0;
	};

	virtual ~RunLoop() {}
	virtual Timer *createTimer(Function *function) = 0;
	virtual void quit() = 0;

	static bool init();
	static RunLoop *current();
	static void run();
	static void poll();
};

} // namespace Manx

#endif /* MANX_RUNLOOP_H */
